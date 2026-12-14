/*
 * upkit_term_ux.h - Interactive power-user terminal UX engine shared by Win32 & Linux:
 *   1. Cursor-anchored rounded-box cropped inline images + WYSIWYG Backspace/Delete removal
 *   2. Drag & Shift+Arrow selection across text and multiple inline images
 *   3. Alt+C / Alt+V / Ctrl+Insert / Shift+Insert / Right-click copy & paste
 *   4. Alt+Shift+V Clipboard History (newest on top, text + multi-image support)
 *   5. Ctrl+Click URL and local file path detection & OS opener
 *   6. Ctrl+F terminal content search with match highlights
 *   7. Ctrl+Shift+F fzf-style fuzzy command history search
 *   8. Built-in Fish/zsh-style live ghost Auto-Suggestion (Right-Arrow to accept)
 */
#ifndef UPKIT_TERM_UX_H
#define UPKIT_TERM_UX_H

#include <math.h>

#define UP_INLINE_THUMB_W 76
#define UP_INLINE_THUMB_H 42
#define UP_INLINE_THUMB_R 7

static void up_img_clone(UpInlineImage* dst, const UpInlineImage* src) {
    memset(dst, 0, sizeof(*dst));
    if (!src || !src->active || !src->bgra || src->width <= 0 || src->height <= 0) return;
    size_t bytes = (size_t)src->width * (size_t)src->height * 4;
    dst->bgra = (uint32_t*)malloc(bytes);
    if (!dst->bgra) return;
    memcpy(dst->bgra, src->bgra, bytes);
    dst->active = 1;
    dst->width = src->width;
    dst->height = src->height;
    dst->anchor_row = src->anchor_row;
    dst->anchor_col = src->anchor_col;
    snprintf(dst->caption, sizeof(dst->caption), "%s", src->caption);
}

static void up_img_free(UpInlineImage* img) {
    if (!img) return;
    if (img->bgra) { free(img->bgra); img->bgra = NULL; }
    img->active = 0;
}

/* Produce a crisp center-cropped, rounded-corner premultiplied ARGB thumbnail for cursor-anchored display */
static uint32_t* up_make_rounded_thumb(const UpInlineImage* src, int tw, int th, int radius, uint32_t border_rgb) {
    if (!src || !src->bgra || src->width <= 0 || src->height <= 0) return NULL;
    uint32_t* out = (uint32_t*)calloc((size_t)tw * (size_t)th, sizeof(uint32_t));
    if (!out) return NULL;

    double src_ar = (double)src->width / (double)src->height;
    double dst_ar = (double)tw / (double)th;
    double crop_w = (double)src->width, crop_h = (double)src->height;
    double crop_x = 0.0, crop_y = 0.0;
    if (src_ar > dst_ar) {
        crop_w = (double)src->height * dst_ar;
        crop_x = ((double)src->width - crop_w) * 0.5;
    } else {
        crop_h = (double)src->width / dst_ar;
        crop_y = ((double)src->height - crop_h) * 0.5;
    }

    uint8_t br = (uint8_t)((border_rgb >> 16) & 0xFF);
    uint8_t bg = (uint8_t)((border_rgb >> 8) & 0xFF);
    uint8_t bb = (uint8_t)(border_rgb & 0xFF);

    for (int y = 0; y < th; y++) {
        for (int x = 0; x < tw; x++) {
            double fx = x + 0.5, fy = y + 0.5;
            double dx = fabs(fx - tw * 0.5) - (tw * 0.5 - radius);
            double dy = fabs(fy - th * 0.5) - (th * 0.5 - radius);
            double ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
            double in_d = dx > dy ? dx : dy;
            if (in_d > 0) in_d = 0;
            double sdf = sqrt(ox * ox + oy * oy) + in_d - radius;
            double alpha = 0.5 - sdf;
            if (alpha <= 0.0) continue;
            if (alpha > 1.0) alpha = 1.0;

            int sx = (int)(crop_x + ((double)x / (double)tw) * crop_w);
            int sy = (int)(crop_y + ((double)y / (double)th) * crop_h);
            if (sx < 0) sx = 0; if (sx >= src->width) sx = src->width - 1;
            if (sy < 0) sy = 0; if (sy >= src->height) sy = src->height - 1;
            uint32_t sp = src->bgra[sy * src->width + sx];
            uint8_t r = (uint8_t)((sp >> 16) & 0xFF);
            uint8_t g = (uint8_t)((sp >> 8) & 0xFF);
            uint8_t b = (uint8_t)(sp & 0xFF);

            if (sdf > -1.4) { r = br; g = bg; b = bb; }
            uint8_t al = (uint8_t)(alpha * 255.0);
            uint8_t pr = (uint8_t)((r * al) / 255);
            uint8_t pg = (uint8_t)((g * al) / 255);
            uint8_t pb = (uint8_t)((b * al) / 255);
            out[y * tw + x] = ((uint32_t)al << 24) | ((uint32_t)pr << 16) | ((uint32_t)pg << 8) | pb;
        }
    }
    return out;
}

static void up_make_sample_image_variant(UpInlineImage* img, const char* caption, int variant) {
    up_make_sample_image(img, caption);
    if (variant == 1 && img->bgra) {
        /* Distinct minimalist accent card for multi-image testing */
        for (int y = 0; y < img->height; y++) {
            for (int x = 0; x < img->width; x++) {
                uint32_t col = 0xFF141820u;
                if (x == 0 || x == img->width - 1 || y == 0 || y == img->height - 1) col = 0xFF3B82F6u;
                else {
                    int dx = x - img->width / 2, dy = y - img->height / 2;
                    int d2 = dx * dx + dy * dy;
                    if (d2 >= 1600 && d2 <= 2500) col = 0xFF60A5FAu;
                    else if (d2 <= 400) col = 0xFFF4F4F5u;
                }
                img->bgra[y * img->width + x] = col;
            }
        }
    }
}

/* Add an inline image anchored right at the pane's current cursor position */
static int up_pane_add_image_at_cursor(UpPane* p, const UpInlineImage* src) {
    if (!p || !src || !src->active) return -1;
    if (p->img_count >= UP_MAX_INLINE_IMGS) {
        up_img_free(&p->imgs[0]);
        for (int i = 1; i < p->img_count; i++) p->imgs[i - 1] = p->imgs[i];
        p->img_count--;
    }
    int idx = p->img_count++;
    up_img_clone(&p->imgs[idx], src);
    p->imgs[idx].anchor_row = p->vt.cur_row;
    p->imgs[idx].anchor_col = p->vt.cur_col;
    /* Advance cursor visually past the inline chip so multiple pasted images sit cleanly side-by-side */
    p->vt.cur_col += 10;
    if (p->vt.cur_col >= p->vt.cols - 4) {
        p->vt.cur_col = 0;
        up_vt_newline(&p->vt);
    }
    return idx;
}

/* WYSIWYG removal: remove an inline image on the current cursor row when pressing Backspace or Delete */
static int up_pane_remove_image_at_cursor(UpPane* p, int is_delete) {
    if (!p || p->img_count <= 0) return 0;
    int target = -1;
    for (int i = p->img_count - 1; i >= 0; i--) {
        if (!p->imgs[i].active) continue;
        if (p->imgs[i].anchor_row == p->vt.cur_row) {
            int ac = p->imgs[i].anchor_col;
            if (!is_delete && ac <= p->vt.cur_col && p->vt.cur_col <= ac + 12) { target = i; break; }
            if (is_delete && p->vt.cur_col <= ac + 2 && p->vt.cur_col >= ac - 2) { target = i; break; }
        }
    }
    if (target < 0) return 0;
    int restored_col = p->imgs[target].anchor_col;
    up_img_free(&p->imgs[target]);
    for (int i = target + 1; i < p->img_count; i++) p->imgs[i - 1] = p->imgs[i];
    p->img_count--;
    if (p->vt.cur_col > restored_col) p->vt.cur_col = restored_col;
    return 1;
}

/* Selection helpers */
static void up_sel_norm(const UpPane* p, int* r0, int* c0, int* r1, int* c1) {
    if (p->sel_r0 < p->sel_r1 || (p->sel_r0 == p->sel_r1 && p->sel_c0 <= p->sel_c1)) {
        *r0 = p->sel_r0; *c0 = p->sel_c0; *r1 = p->sel_r1; *c1 = p->sel_c1;
    } else {
        *r0 = p->sel_r1; *c0 = p->sel_c1; *r1 = p->sel_r0; *c1 = p->sel_c0;
    }
}

static int up_cell_in_selection(const UpPane* p, int r, int c) {
    if (!p || !p->sel_active) return 0;
    int r0, c0, r1, c1;
    up_sel_norm(p, &r0, &c0, &r1, &c1);
    if (r < r0 || r > r1) return 0;
    if (r == r0 && r == r1) return (c >= c0 && c <= c1);
    if (r == r0) return c >= c0;
    if (r == r1) return c <= c1;
    return 1;
}

static int up_img_in_selection(const UpPane* p, const UpInlineImage* img) {
    if (!p || !p->sel_active || !img || !img->active) return 0;
    for (int k = 0; k < 10; k++) {
        if (up_cell_in_selection(p, img->anchor_row, img->anchor_col + k)) return 1;
    }
    return 0;
}

static void up_sel_extend_shift_arrow(UpPane* p, int dr, int dc) {
    if (!p) return;
    if (!p->sel_active) {
        p->sel_active = 1;
        p->sel_r0 = p->sel_r1 = p->vt.cur_row;
        p->sel_c0 = p->sel_c1 = p->vt.cur_col;
    }
    p->sel_r1 += dr;
    p->sel_c1 += dc;
    if (p->sel_r1 < 0) p->sel_r1 = 0;
    if (p->sel_r1 >= p->vt.rows) p->sel_r1 = p->vt.rows - 1;
    if (p->sel_c1 < 0) p->sel_c1 = 0;
    if (p->sel_c1 >= p->vt.cols) p->sel_c1 = p->vt.cols - 1;
}

/* Push new entry to top of Clipboard History (newest at index 0) */
static void up_clip_push(const char* text, const UpInlineImage* imgs, int img_count) {
    if ((!text || !text[0]) && img_count <= 0) return;
    /* Drop oldest if full */
    if (g_app.clip_count >= UP_MAX_CLIP_HIST) {
        for (int j = 0; j < g_app.clip_history[UP_MAX_CLIP_HIST - 1].img_count; j++) {
            up_img_free(&g_app.clip_history[UP_MAX_CLIP_HIST - 1].imgs[j]);
        }
        g_app.clip_count = UP_MAX_CLIP_HIST - 1;
    }
    for (int i = g_app.clip_count; i > 0; i--) {
        g_app.clip_history[i] = g_app.clip_history[i - 1];
    }
    UpClipEntry* e = &g_app.clip_history[0];
    memset(e, 0, sizeof(*e));
    e->in_use = 1;
    if (text && text[0]) snprintf(e->text, sizeof(e->text), "%s", text);
    int nc = img_count > UP_MAX_CLIP_IMGS ? UP_MAX_CLIP_IMGS : img_count;
    for (int j = 0; j < nc; j++) {
        up_img_clone(&e->imgs[j], &imgs[j]);
    }
    e->img_count = nc;
    time_t now = time(NULL);
    struct tm* tmv = localtime(&now);
    if (tmv) snprintf(e->time_label, sizeof(e->time_label), "%02d:%02d:%02d", tmv->tm_hour, tmv->tm_min, tmv->tm_sec);
    else snprintf(e->time_label, sizeof(e->time_label), "now");
    g_app.clip_count++;
}

/* Extract selected text + multi-images from active pane into Clipboard History */
static int up_sel_copy(UpPane* p, char* out_text, size_t out_cap) {
    if (out_text && out_cap > 0) out_text[0] = '\0';
    if (!p || !p->sel_active) return 0;
    int r0, c0, r1, c1;
    up_sel_norm(p, &r0, &c0, &r1, &c1);

    char buf[2048];
    size_t pos = 0;
    for (int r = r0; r <= r1 && r < p->vt.rows && pos + 2 < sizeof(buf); r++) {
        int cs = (r == r0) ? c0 : 0;
        int ce = (r == r1) ? c1 : (p->vt.cols - 1);
        int last_ink = cs - 1;
        for (int c = cs; c <= ce && c < p->vt.cols; c++) {
            uint32_t ch = p->vt.cells[r * UP_VT_MAX_COLS + c].ch;
            if (ch != ' ' && ch != 0) last_ink = c;
        }
        for (int c = cs; c <= last_ink && pos + 2 < sizeof(buf); c++) {
            uint32_t ch = p->vt.cells[r * UP_VT_MAX_COLS + c].ch;
            buf[pos++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
        }
        if (r < r1) buf[pos++] = '\n';
    }
    buf[pos] = '\0';

    UpInlineImage picked[UP_MAX_CLIP_IMGS];
    int nimgs = 0;
    for (int i = 0; i < p->img_count && nimgs < UP_MAX_CLIP_IMGS; i++) {
        if (up_img_in_selection(p, &p->imgs[i])) {
            picked[nimgs++] = p->imgs[i];
        }
    }
    if (pos == 0 && nimgs == 0) return 0;
    up_clip_push(buf, picked, nimgs);
    if (out_text && out_cap > 0) snprintf(out_text, out_cap, "%s", buf);
    p->sel_active = 0;
    return 1;
}

static void up_clip_paste_entry(UpPane* p, int hist_idx) {
    if (!p || hist_idx < 0 || hist_idx >= g_app.clip_count) return;
    UpClipEntry* e = &g_app.clip_history[hist_idx];
    for (int j = 0; j < e->img_count; j++) {
        up_pane_add_image_at_cursor(p, &e->imgs[j]);
    }
    if (e->text[0] && p->sid > 0) {
        upkit_pty_write(p->sid, e->text);
    }
}

/* URL & File Path detection at cell (row, col) for Ctrl+Click */
static int up_is_token_sep(uint32_t ch) {
    return ch <= 32 || ch == '"' || ch == '\'' || ch == '<' || ch == '>' || ch == '(' || ch == ')' || ch == '[' || ch == ']';
}

static int up_detect_link_at_cell(const UpVt* vt, int row, int col, int* out_c0, int* out_c1, char* out_url, size_t cap) {
    if (!vt || !vt->cells || row < 0 || row >= vt->rows || col < 0 || col >= vt->cols) return 0;
    const UpCell* rcells = &vt->cells[row * UP_VT_MAX_COLS];
    if (up_is_token_sep(rcells[col].ch)) return 0;
    int c0 = col, c1 = col;
    while (c0 > 0 && !up_is_token_sep(rcells[c0 - 1].ch)) c0--;
    while (c1 + 1 < vt->cols && !up_is_token_sep(rcells[c1 + 1].ch)) c1++;
    char tok[512];
    int n = 0;
    for (int c = c0; c <= c1 && n < (int)sizeof(tok) - 1; c++) {
        uint32_t ch = rcells[c].ch;
        tok[n++] = (ch >= 32 && ch < 127) ? (char)ch : ' ';
    }
    tok[n] = '\0';
    while (n > 0 && (tok[n - 1] == '.' || tok[n - 1] == ',' || tok[n - 1] == ';' || tok[n - 1] == ':')) {
        tok[--n] = '\0';
        c1--;
    }
    int is_url = (strncmp(tok, "https://", 8) == 0 || strncmp(tok, "http://", 7) == 0 || strncmp(tok, "file://", 7) == 0);
    int is_win_path = (n >= 3 && isalpha((unsigned char)tok[0]) && tok[1] == ':' && (tok[2] == '\\' || tok[2] == '/'));
    int is_posix_path = (n >= 2 && ((tok[0] == '/' && isalnum((unsigned char)tok[1])) || strncmp(tok, "~/", 2) == 0 || strncmp(tok, "./", 2) == 0));
    if (!is_url && !is_win_path && !is_posix_path) return 0;
    if (out_c0) *out_c0 = c0;
    if (out_c1) *out_c1 = c1;
    if (out_url && cap > 0) snprintf(out_url, cap, "%s", tok);
    return 1;
}

static void up_open_link_or_path(const char* target, int dry_run) {
    if (!target || !target[0]) return;
    snprintf(g_app.last_opened_link, sizeof(g_app.last_opened_link), "%s", target);
    if (dry_run) return;
#if defined(UPKIT_WINDOWS)
    ShellExecuteA(NULL, "open", target, NULL, NULL, SW_SHOWNORMAL);
#else
    char cmd[640];
    snprintf(cmd, sizeof(cmd), "xdg-open '%s' >/dev/null 2>&1 &", target);
    (void)system(cmd);
#endif
}

/* Terminal Content Search (Ctrl+F) */
static void up_search_recompute(const UpPane* p) {
    g_app.search_hit_count = 0;
    if (!p || !p->vt.cells || g_app.search_len <= 0) return;
    char qlow[128];
    for (int i = 0; i < g_app.search_len && i < 127; i++) qlow[i] = (char)tolower((unsigned char)g_app.search_query[i]);
    qlow[g_app.search_len] = '\0';
    int qlen = g_app.search_len;

    for (int r = 0; r < p->vt.rows && g_app.search_hit_count < UP_MAX_SEARCH_HITS; r++) {
        char row_str[UP_VT_MAX_COLS + 1];
        for (int c = 0; c < p->vt.cols; c++) {
            uint32_t ch = p->vt.cells[r * UP_VT_MAX_COLS + c].ch;
            row_str[c] = (ch >= 32 && ch < 127) ? (char)tolower((unsigned char)ch) : ' ';
        }
        row_str[p->vt.cols] = '\0';
        const char* cur = row_str;
        while ((cur = strstr(cur, qlow)) != NULL && g_app.search_hit_count < UP_MAX_SEARCH_HITS) {
            int c0 = (int)(cur - row_str);
            g_app.search_hits[g_app.search_hit_count].row = r;
            g_app.search_hits[g_app.search_hit_count].col_start = c0;
            g_app.search_hits[g_app.search_hit_count].col_end = c0 + qlen - 1;
            g_app.search_hit_count++;
            cur += qlen;
        }
    }
    if (g_app.search_active_idx >= g_app.search_hit_count) g_app.search_active_idx = 0;
}

static int up_cell_search_match(int r, int c) {
    if (!g_app.search_open || g_app.search_hit_count <= 0) return 0;
    for (int i = 0; i < g_app.search_hit_count; i++) {
        if (g_app.search_hits[i].row == r && c >= g_app.search_hits[i].col_start && c <= g_app.search_hits[i].col_end) {
            return (i == g_app.search_active_idx) ? 2 : 1;
        }
    }
    return 0;
}

/* Command History + fzf-style Fuzzy Search (Ctrl+Shift+F) + Built-in Auto-Suggestion */
static void up_cmd_history_seed_if_empty(void) {
    if (g_app.cmd_hist_count > 0) return;
    static const char* seeds[] = {
        "git status --short",
        "git log --oneline -n 10",
        "docker ps --format 'table {{.Names}}\\t{{.Status}}'",
        "ls -la",
        "pwd",
        NULL
    };
    for (int i = 0; seeds[i] != NULL && g_app.cmd_hist_count < UP_MAX_CMD_HIST; i++) {
        snprintf(g_app.cmd_history[g_app.cmd_hist_count++], 256, "%s", seeds[i]);
    }
}

static void up_cmd_history_add(const char* cmd) {
    if (!cmd) return;
    while (*cmd == ' ') cmd++;
    if (!cmd[0]) return;
    /* Deduplicate if already exists */
    for (int i = 0; i < g_app.cmd_hist_count; i++) {
        if (strcmp(g_app.cmd_history[i], cmd) == 0) {
            char tmp[256];
            snprintf(tmp, sizeof(tmp), "%s", g_app.cmd_history[i]);
            for (int j = i; j > 0; j--) memcpy(g_app.cmd_history[j], g_app.cmd_history[j - 1], 256);
            memcpy(g_app.cmd_history[0], tmp, 256);
            return;
        }
    }
    if (g_app.cmd_hist_count >= UP_MAX_CMD_HIST) g_app.cmd_hist_count = UP_MAX_CMD_HIST - 1;
    for (int i = g_app.cmd_hist_count; i > 0; i--) memcpy(g_app.cmd_history[i], g_app.cmd_history[i - 1], 256);
    snprintf(g_app.cmd_history[0], 256, "%s", cmd);
    g_app.cmd_hist_count++;
}

/* Subsequence fuzzy score (fzf style: consecutive matches and word boundaries score higher) */
static int up_fuzzy_score(const char* query, const char* cand) {
    if (!query || !query[0]) return 100;
    int score = 0, qi = 0, streak = 0;
    for (int ci = 0; cand[ci] && query[qi]; ci++) {
        if (tolower((unsigned char)cand[ci]) == tolower((unsigned char)query[qi])) {
            streak++;
            score += 10 + streak * 5;
            if (ci == 0 || cand[ci - 1] == ' ' || cand[ci - 1] == '-' || cand[ci - 1] == '/') score += 12;
            qi++;
        } else {
            streak = 0;
        }
    }
    return query[qi] == '\0' ? score : -1;
}

static void up_fzf_recompute(void) {
    up_cmd_history_seed_if_empty();
    int scores[UP_MAX_CMD_HIST];
    g_app.fzf_match_count = 0;
    for (int i = 0; i < g_app.cmd_hist_count; i++) {
        int sc = up_fuzzy_score(g_app.fzf_query, g_app.cmd_history[i]);
        if (sc >= 0) {
            g_app.fzf_indices[g_app.fzf_match_count] = i;
            scores[g_app.fzf_match_count] = sc;
            g_app.fzf_match_count++;
        }
    }
    /* Insertion sort by fuzzy score descending */
    for (int i = 1; i < g_app.fzf_match_count; i++) {
        int idx = g_app.fzf_indices[i], sc = scores[i], j = i - 1;
        while (j >= 0 && scores[j] < sc) {
            g_app.fzf_indices[j + 1] = g_app.fzf_indices[j];
            scores[j + 1] = scores[j];
            j--;
        }
        g_app.fzf_indices[j + 1] = idx;
        scores[j + 1] = sc;
    }
    if (g_app.fzf_sel >= g_app.fzf_match_count) g_app.fzf_sel = 0;
}

/* Built-in live Auto-Suggestion: returns ghost suffix for the user's current typed prefix */
static const char* up_pane_autosuggest(const UpPane* p) {
    if (!p || p->cur_input_len <= 0) return "";
    up_cmd_history_seed_if_empty();
    for (int i = 0; i < g_app.cmd_hist_count; i++) {
        const char* h = g_app.cmd_history[i];
        if (strncmp(h, p->cur_input, (size_t)p->cur_input_len) == 0 && (int)strlen(h) > p->cur_input_len) {
            return h + p->cur_input_len;
        }
    }
    return "";
}

static void up_pane_track_char_input(UpPane* p, const char* utf8) {
    if (!p || !utf8 || !utf8[0]) return;
    unsigned char b = (unsigned char)utf8[0];
    if (b == '\r' || b == '\n') {
        if (p->cur_input_len > 0) {
            p->cur_input[p->cur_input_len] = '\0';
            up_cmd_history_add(p->cur_input);
            up_mem_record("input", p->cur_input);
        }
        p->cur_input_len = 0;
        p->cur_input[0] = '\0';
        return;
    }
    if (b == 3 || b == 21) { /* Ctrl+C / Ctrl+U */
        p->cur_input_len = 0;
        p->cur_input[0] = '\0';
        return;
    }
    if (b == 8 || b == 127) {
        if (p->cur_input_len > 0) p->cur_input[--p->cur_input_len] = '\0';
        return;
    }
    if (b >= 32) {
        size_t n = strlen(utf8);
        if (p->cur_input_len + (int)n < (int)sizeof(p->cur_input) - 1) {
            memcpy(p->cur_input + p->cur_input_len, utf8, n);
            p->cur_input_len += (int)n;
            p->cur_input[p->cur_input_len] = '\0';
        }
    }
}

/* --- Inline @ Command IntelliSense & Auto-Suggestion (directly at cursor, no modal panel) --- */
typedef struct {
    char cmd[64];
    char desc[96];
} UpAtCompletion;

static int up_at_build_completions(const char* typed, UpAtCompletion* out, int max_out) {
    if (!typed || !out || max_out <= 0) return 0;
    const char* p = typed;
    while (*p == ' ') p++;
    if (*p != '@') return 0;

    /* Special sub-completion: "@theme <prefix>" suggests all 45 built-in themes live! */
    if (strncmp(p, "@theme ", 7) == 0) {
        const char* sub = p + 7;
        while (*sub == ' ') sub++;
        size_t slen = strlen(sub);
        int n = 0;
        for (int i = 0; i < g_app.theme_count && n < max_out; i++) {
            if (slen == 0 || strncmp(g_app.themes[i].id, sub, slen) == 0 || strstr(g_app.themes[i].id, sub) != NULL) {
                snprintf(out[n].cmd, sizeof(out[n].cmd), "@theme %s", g_app.themes[i].id);
                snprintf(out[n].desc, sizeof(out[n].desc), "%s (%s)", g_app.themes[i].name, g_app.themes[i].is_dark ? "dark" : "light");
                n++;
            }
        }
        return n;
    }

    /* Special sub-completion: "@tab <shell>" suggests discovered shells */
    if (strncmp(p, "@tab ", 5) == 0) {
        const char* sub = p + 5;
        while (*sub == ' ') sub++;
        size_t slen = strlen(sub);
        int n = 0;
        for (int i = 0; i < g_app.shell_count && n < max_out; i++) {
            if (slen == 0 || strncmp(g_app.shells[i].id, sub, slen) == 0) {
                snprintf(out[n].cmd, sizeof(out[n].cmd), "@tab %s", g_app.shells[i].id);
                snprintf(out[n].desc, sizeof(out[n].desc), "Open %s tab", g_app.shells[i].name);
                n++;
            }
        }
        return n;
    }

    static const UpAtCompletion builtins[] = {
        { "@config",          "Open Settings drawer (themes, app icon, font)" },
        { "@theme brogrammer","Apply color theme (45 built-in + .colortheme)" },
        { "@themes",          "List all installed color themes" },
        { "@split h",         "Split active pane right (horizontal)" },
        { "@split v",         "Split active pane down (vertical)" },
        { "@tab",             "Open a new terminal tab" },
        { "@agent approve",   "Enable local LLM agent (gemma3:1b + 5s memory)" },
        { "@ ",               "Ask local LLM agent (guardrail + blue aura)" },
        { "@agent decline",   "Decline local LLM agent installation" },
        { "@agent stop",      "Stop active agent operation" }
    };
    int nb = (int)(sizeof(builtins) / sizeof(builtins[0]));
    size_t plen = strlen(p);
    int n = 0;
    for (int i = 0; i < nb && n < max_out; i++) {
        if (plen <= 1 || strncmp(builtins[i].cmd, p, plen) == 0 || strstr(builtins[i].cmd, p + 1) != NULL) {
            out[n++] = builtins[i];
        }
    }
    return n;
}

static const char* up_at_inline_ghost(const UpPane* p, char* buf, size_t cap) {
    if (!p || !p->inline_at_active || p->inline_at_len <= 0) return "";
    UpAtCompletion list[12];
    int n = up_at_build_completions(p->inline_at_buf, list, 12);
    if (n <= 0) return "";
    int sel = (p->inline_at_sel >= 0 && p->inline_at_sel < n) ? p->inline_at_sel : 0;
    const char* trimmed = p->inline_at_buf;
    while (*trimmed == ' ') trimmed++;
    size_t tl = strlen(trimmed);
    if (strncmp(list[sel].cmd, trimmed, tl) == 0 && strlen(list[sel].cmd) > tl) {
        snprintf(buf, cap, "%s", list[sel].cmd + tl);
        return buf;
    }
    return "";
}

static int up_is_whitespace_only(const char* s, int len) {
    for (int i = 0; i < len; i++) {
        if (s[i] != ' ' && s[i] != '\t') return 0;
    }
    return 1;
}

#endif /* UPKIT_TERM_UX_H */
