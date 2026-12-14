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
    /* Skip redundant memmove when pasting the same text repeatedly */
    if (g_app.clip_count > 0 && img_count <= 0 && g_app.clip_history[0].img_count == 0 &&
        text && text[0] && strncmp(g_app.clip_history[0].text, text, sizeof(g_app.clip_history[0].text) - 1) == 0 &&
        strlen(text) < sizeof(g_app.clip_history[0].text)) {
        return;
    }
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
        const UpCell* rrow = up_vt_row(&p->vt, r);
        if (!rrow) continue;
        int cs = (r == r0) ? c0 : 0;
        int ce = (r == r1) ? c1 : (p->vt.cols - 1);
        int last_ink = cs - 1;
        for (int c = cs; c <= ce && c < p->vt.cols; c++) {
            const UpCell* cell = &rrow[c];
            if (cell->width > 0 && cell->ch != ' ' && cell->ch != 0) last_ink = c;
        }
        for (int c = cs; c <= last_ink && pos + 16 < sizeof(buf); c++) {
            const UpCell* cell = &rrow[c];
            if (cell->width == 0) continue;
            char u8[20];
            int n = up_cell_to_utf8(cell, u8, sizeof(u8));
            if (n > 0) { memcpy(buf + pos, u8, (size_t)n); pos += (size_t)n; }
            else buf[pos++] = ' ';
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

/* Fast, safe terminal text paste with DEC 2004 Bracketed Paste Mode and CRLF normalization */
static void up_pane_paste_text(UpPane* p, const char* utf8) {
    if (!p || p->sid <= 0 || !utf8 || !utf8[0]) return;
    size_t slen = strlen(utf8);
    int bp = p->vt.bracketed_paste;
    char* out = (char*)malloc(slen + 32);
    if (!out) return;
    size_t pos = 0;
    if (bp) {
        memcpy(out + pos, "\x1b[200~", 6);
        pos += 6;
    }
    for (size_t i = 0; i < slen; i++) {
        /* Prevent embedded bracketed paste terminators from breaking out of paste mode */
        if (utf8[i] == 0x1B && i + 5 < slen &&
            (memcmp(utf8 + i, "\x1b[200~", 6) == 0 || memcmp(utf8 + i, "\x1b[201~", 6) == 0)) {
            i += 5;
            continue;
        }
        if (utf8[i] == '\r') {
            if (i + 1 < slen && utf8[i + 1] == '\n') i++;
            out[pos++] = bp ? '\n' : '\r';
        } else if (utf8[i] == '\n') {
            out[pos++] = bp ? '\n' : '\r';
        } else {
            out[pos++] = utf8[i];
        }
    }
    if (!bp) {
        /* When target shell has not enabled ?2004h, strip trailing newline so single-line
         * copies never auto-execute commands without user pressing Enter. */
        while (pos > 0 && (out[pos - 1] == '\r' || out[pos - 1] == '\n')) pos--;
    } else {
        memcpy(out + pos, "\x1b[201~", 6);
        pos += 6;
    }
    out[pos] = '\0';
    if (pos > 0) {
        p->vt.scroll_offset = 0;
        upkit_pty_write(p->sid, out);
    }
    free(out);
}

static void up_clip_paste_entry(UpPane* p, int hist_idx) {
    if (!p || hist_idx < 0 || hist_idx >= g_app.clip_count) return;
    UpClipEntry* e = &g_app.clip_history[hist_idx];
    for (int j = 0; j < e->img_count; j++) {
        up_pane_add_image_at_cursor(p, &e->imgs[j]);
    }
    if (e->text[0] && p->sid > 0) {
        up_pane_paste_text(p, e->text);
    }
}

/* Resolve visible VT row taking scrollback offset into account */
static const UpCell* up_vt_visible_row(const UpVt* vt, int screen_row, int* out_cols) {
    if (out_cols) *out_cols = 0;
    if (!vt || !vt->cells || screen_row < 0 || screen_row >= vt->rows) return NULL;
    int eff = screen_row - vt->scroll_offset;
    if (eff < 0) {
        int sb_idx = vt->sb_count + eff;
        return up_vt_sb_row(vt, sb_idx, out_cols);
    }
    if (eff >= vt->rows) return NULL;
    if (out_cols) *out_cols = vt->cols;
    return up_vt_row(vt, eff);
}

/* URL & File Path detection at cell (row, col) for Ctrl+Click and Hover Image Preview */
static int up_is_token_sep(uint32_t ch) {
    return ch <= 32 || ch == '"' || ch == '\'' || ch == '`' || ch == ',' || ch == ';' ||
           ch == '<' || ch == '>' || ch == '(' || ch == ')' || ch == '[' || ch == ']';
}

/* Trim trailing Korean/CJK particles or punctuation attached directly after an image extension
 * (e.g. "/tmp/sample_image_3.jpg에서" -> "/tmp/sample_image_3.jpg"). Returns 1 if valid image ext found. */
static int up_trim_image_ext_token(char* tok) {
    if (!tok || !tok[0]) return 0;
    static const char* exts[7] = { ".jpeg", ".webp", ".png", ".jpg", ".bmp", ".gif", ".ico" };
    size_t tlen = strlen(tok);
    for (size_t i = 0; i < tlen; i++) {
        if (tok[i] != '.') continue;
        for (int e = 0; e < 7; e++) {
            size_t elen = strlen(exts[e]);
            if (i + elen > tlen) continue;
            int match = 1;
            for (size_t k = 0; k < elen; k++) {
                if (tolower((unsigned char)tok[i + k]) != exts[e][k]) { match = 0; break; }
            }
            if (!match) continue;
            unsigned char after = (unsigned char)tok[i + elen];
            /* Valid end: NUL, ASCII punctuation, or non-ASCII UTF-8 particle (e.g. Korean 에서/을/를/의) */
            if (after == '\0' || after >= 0x80 ||
                after == '.' || after == ',' || after == ';' || after == ':' ||
                after == ')' || after == ']' || after == '}' || after == '!' || after == '?') {
                tok[i + elen] = '\0';
                return 1;
            }
        }
    }
    return 0;
}

static int up_is_image_ext(const char* p) {
    if (!p || !p[0]) return 0;
    char tmp[512];
    snprintf(tmp, sizeof(tmp), "%s", p);
    return up_trim_image_ext_token(tmp) && strlen(tmp) == strlen(p);
}

static int up_file_is_readable_regular(const char* p) {
    if (!p || !p[0]) return 0;
#if defined(UPKIT_WINDOWS)
    DWORD attr = GetFileAttributesA(p);
    return (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0) ? 1 : 0;
#else
    FILE* f = fopen(p, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
#endif
}

#if defined(UPKIT_WINDOWS)
/* Zero-spawn Windows Registry WSL distro cache (HKCU\Software\Microsoft\Windows\CurrentVersion\Lxss) */
static char g_win_wsl_distros[8][64];
static int  g_win_wsl_distro_count = 0;
static int  g_win_wsl_probed = 0;

static void up_win_discover_wsl_distros(void) {
    if (g_win_wsl_probed) return;
    g_win_wsl_probed = 1;
    g_win_wsl_distro_count = 0;
    HMODULE adv = LoadLibraryA("advapi32.dll");
    if (adv) {
        typedef LONG (WINAPI *fn_RegOpenKeyExA)(HKEY, LPCSTR, DWORD, REGSAM, PHKEY);
        typedef LONG (WINAPI *fn_RegQueryValueExA)(HKEY, LPCSTR, LPDWORD, LPDWORD, LPBYTE, LPDWORD);
        typedef LONG (WINAPI *fn_RegEnumKeyExA)(HKEY, DWORD, LPSTR, LPDWORD, LPDWORD, LPSTR, LPDWORD, PFILETIME);
        typedef LONG (WINAPI *fn_RegCloseKey)(HKEY);
        fn_RegOpenKeyExA pOpen = (fn_RegOpenKeyExA)GetProcAddress(adv, "RegOpenKeyExA");
        fn_RegQueryValueExA pQuery = (fn_RegQueryValueExA)GetProcAddress(adv, "RegQueryValueExA");
        fn_RegEnumKeyExA pEnum = (fn_RegEnumKeyExA)GetProcAddress(adv, "RegEnumKeyExA");
        fn_RegCloseKey pClose = (fn_RegCloseKey)GetProcAddress(adv, "RegCloseKey");
        if (pOpen && pQuery && pEnum && pClose) {
            HKEY hLxss = NULL;
            if (pOpen(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Lxss", 0, KEY_READ, &hLxss) == 0) {
                char def_guid[128] = {0};
                DWORD dsz = sizeof(def_guid) - 1;
                pQuery(hLxss, "DefaultDistribution", NULL, NULL, (LPBYTE)def_guid, &dsz);

                char others[8][64];
                int oc = 0;
                for (DWORD idx = 0; idx < 32; idx++) {
                    char sub[128];
                    DWORD ssz = sizeof(sub);
                    if (pEnum(hLxss, idx, sub, &ssz, NULL, NULL, NULL, NULL) != 0) break;
                    HKEY hSub = NULL;
                    if (pOpen(hLxss, sub, 0, KEY_READ, &hSub) == 0) {
                        char dname[64] = {0};
                        DWORD nsz = sizeof(dname) - 1;
                        if (pQuery(hSub, "DistributionName", NULL, NULL, (LPBYTE)dname, &nsz) == 0 && dname[0]) {
                            if (strcmp(dname, "docker-desktop") != 0 && strcmp(dname, "docker-desktop-data") != 0) {
                                if (def_guid[0] && _stricmp(sub, def_guid) == 0 && g_win_wsl_distro_count < 8) {
                                    snprintf(g_win_wsl_distros[g_win_wsl_distro_count++], 64, "%s", dname);
                                } else if (oc < 8) {
                                    snprintf(others[oc++], 64, "%s", dname);
                                }
                            }
                        }
                        pClose(hSub);
                    }
                }
                for (int i = 0; i < oc && g_win_wsl_distro_count < 8; i++) {
                    snprintf(g_win_wsl_distros[g_win_wsl_distro_count++], 64, "%s", others[i]);
                }
                pClose(hLxss);
            }
        }
    }
    if (g_win_wsl_distro_count == 0) {
        snprintf(g_win_wsl_distros[g_win_wsl_distro_count++], 64, "Ubuntu");
    }
}

/* Map a Linux/WSL path (e.g. "/tmp/a.jpg" or "/mnt/c/a.jpg") to a readable Windows path */
static int up_win_resolve_posix_or_wsl_path(const char* posix, char* out, size_t cap) {
    if (!posix || posix[0] != '/' || !out || cap < 32) return 0;
    if (strncmp(posix, "/mnt/", 5) == 0 && isalpha((unsigned char)posix[5]) && posix[6] == '/') {
        char cand[512];
        snprintf(cand, sizeof(cand), "%c:\\%s", (char)toupper((unsigned char)posix[5]), posix + 7);
        for (size_t i = 0; cand[i]; i++) if (cand[i] == '/') cand[i] = '\\';
        if (up_file_is_readable_regular(cand)) { snprintf(out, cap, "%s", cand); return 1; }
    }
    up_win_discover_wsl_distros();
    const char* prefixes[2] = { "\\\\wsl.localhost\\", "\\\\wsl$\\" };
    for (int p = 0; p < 2; p++) {
        for (int d = 0; d < g_win_wsl_distro_count; d++) {
            char cand[512];
            snprintf(cand, sizeof(cand), "%s%s%s", prefixes[p], g_win_wsl_distros[d], posix);
            for (size_t i = 2; cand[i]; i++) if (cand[i] == '/') cand[i] = '\\';
            if (up_file_is_readable_regular(cand)) {
                snprintf(out, cap, "%s", cand);
                return 1;
            }
        }
    }
    return 0;
}
#endif

/* Resolve a candidate local image path (file://, ~/, /mnt/c/..., WSL /tmp/..., C:\..., /abs/...) if it exists on disk */
static int up_resolve_local_image_path(const char* raw, char* out, size_t cap) {
    if (!raw || !raw[0] || !out || cap < 16) return 0;
    char clean[512];
    snprintf(clean, sizeof(clean), "%s", raw);
    const char* s = clean;
    if (strncmp(s, "http://", 7) == 0 || strncmp(s, "https://", 8) == 0) return 0;
    if (strncmp(s, "file://", 7) == 0) {
        s += 7;
#if defined(UPKIT_WINDOWS)
        if (s[0] == '/' && isalpha((unsigned char)s[1]) && s[2] == ':') s++;
#endif
    }
    char trimmed[512];
    snprintf(trimmed, sizeof(trimmed), "%s", s);
    if (!up_trim_image_ext_token(trimmed)) return 0;

    char cand[512];
    cand[0] = '\0';
    if (trimmed[0] == '~' && (trimmed[1] == '/' || trimmed[1] == '\\')) {
        char home[320];
        up_resolve_home_dir(home, sizeof(home));
        snprintf(cand, sizeof(cand), "%s%s", home, trimmed + 1);
    }
#if defined(UPKIT_WINDOWS)
    else if (trimmed[0] == '/') {
        if (up_win_resolve_posix_or_wsl_path(trimmed, out, cap)) return 1;
        snprintf(cand, sizeof(cand), "%s", trimmed);
    }
#endif
    else {
        snprintf(cand, sizeof(cand), "%s", trimmed);
    }

#if defined(UPKIT_WINDOWS)
    for (size_t i = 0; cand[i]; i++) if (cand[i] == '/') cand[i] = '\\';
#endif
    if (!up_file_is_readable_regular(cand)) return 0;
    snprintf(out, cap, "%s", cand);
    return 1;
}

/* LRU Cache for decoded local images (max 16 images so hover preview & inline render stay 0ms) */
#define UP_IMG_CACHE_CAP 16
typedef struct {
    int in_use;
    uint64_t stamp;
    char path[512];
    UpInlineImage img;
} UpImgCacheSlot;

static UpImgCacheSlot g_img_cache[UP_IMG_CACHE_CAP];
static uint64_t g_img_cache_clock = 0;

static const UpInlineImage* up_load_local_image_cached(const char* resolved_path) {
    if (!resolved_path || !resolved_path[0]) return NULL;
    for (int i = 0; i < UP_IMG_CACHE_CAP; i++) {
        if (g_img_cache[i].in_use && strcmp(g_img_cache[i].path, resolved_path) == 0) {
            g_img_cache[i].stamp = ++g_img_cache_clock;
            return g_img_cache[i].img.active ? &g_img_cache[i].img : NULL;
        }
    }
    int slot = -1;
    uint64_t oldest = (uint64_t)-1;
    for (int i = 0; i < UP_IMG_CACHE_CAP; i++) {
        if (!g_img_cache[i].in_use) { slot = i; break; }
        if (g_img_cache[i].stamp < oldest) { oldest = g_img_cache[i].stamp; slot = i; }
    }
    if (slot < 0) slot = 0;
    if (g_img_cache[slot].in_use) up_img_free(&g_img_cache[slot].img);
    memset(&g_img_cache[slot], 0, sizeof(UpImgCacheSlot));
    g_img_cache[slot].in_use = 1;
    g_img_cache[slot].stamp = ++g_img_cache_clock;
    snprintf(g_img_cache[slot].path, sizeof(g_img_cache[slot].path), "%s", resolved_path);

    if (g_app.on_decode_image_file) {
        UpInlineImage dec;
        memset(&dec, 0, sizeof(dec));
        if (g_app.on_decode_image_file(resolved_path, &dec) && dec.bgra && dec.width > 0 && dec.height > 0) {
            dec.active = 1;
            snprintf(dec.source_path, sizeof(dec.source_path), "%s", resolved_path);
            const char* base = strrchr(resolved_path, '/');
            const char* base2 = strrchr(resolved_path, '\\');
            if (base2 && (!base || base2 > base)) base = base2;
            snprintf(dec.caption, sizeof(dec.caption), "%s (%dx%d)", base ? (base + 1) : resolved_path, dec.width, dec.height);
            g_img_cache[slot].img = dec;
            return &g_img_cache[slot].img;
        }
    }
    return NULL;
}

/* Classify a VT row for smart local image path handling:
 *   0 = UP_IMG_LINE_NONE   (no existing local image paths)
 *   1 = UP_IMG_LINE_INLINE (ONLY local image paths separated by spaces/commas/semicolons -> render inline)
 *   2 = UP_IMG_LINE_LINK   (local image path(s) mixed with other text -> clickable link + hover preview + click overlay) */
#define UP_IMG_LINE_NONE   0
#define UP_IMG_LINE_INLINE 1
#define UP_IMG_LINE_LINK   2

static int up_classify_row_image_paths_ex(const UpVt* vt, int row, int use_scroll,
                                          char out_paths[][512], int out_cols[], int max_paths, int* out_count) {
    if (out_count) *out_count = 0;
    int rcols = 0;
    const UpCell* rcells = NULL;
    if (use_scroll) {
        rcells = up_vt_visible_row(vt, row, &rcols);
    } else if (vt && vt->cells && row >= 0 && row < vt->rows) {
        rcells = up_vt_row(vt, row);
        rcols = vt->cols;
    }
    if (!rcells || rcols <= 0) return UP_IMG_LINE_NONE;

    int img_cnt = 0;
    int non_img_tokens = 0;
    int c = 0;
    while (c < rcols) {
        while (c < rcols && (rcells[c].width == 0 || up_is_token_sep(rcells[c].ch))) c++;
        if (c >= rcols) break;
        int start_c = c;
        char tok[512];
        int n = 0;
        while (c < rcols && !up_is_token_sep(rcells[c].ch)) {
            if (rcells[c].width > 0 && n + 4 < (int)sizeof(tok)) {
                n += up_utf8_encode(rcells[c].ch, tok + n);
            }
            c++;
        }
        tok[n] = '\0';
        while (n > 0 && (tok[n - 1] == '.' || tok[n - 1] == ':')) tok[--n] = '\0';
        if (n == 0) continue;

        /* Check if token has trailing particle glued after extension (e.g. ".jpg에서") -> counts as mixed text! */
        char trimmed[512];
        snprintf(trimmed, sizeof(trimmed), "%s", tok);
        int had_ext = up_trim_image_ext_token(trimmed);
        int had_glued_text = had_ext && (strlen(trimmed) < strlen(tok));

        char resolved[512];
        if (had_ext && up_resolve_local_image_path(trimmed, resolved, sizeof(resolved))) {
            if (img_cnt < max_paths) {
                if (out_paths) snprintf(out_paths[img_cnt], 512, "%s", resolved);
                if (out_cols) out_cols[img_cnt] = start_c;
            }
            img_cnt++;
            if (had_glued_text) non_img_tokens++;
        } else {
            non_img_tokens++;
        }
    }
    if (out_count) *out_count = img_cnt < max_paths ? img_cnt : max_paths;
    if (img_cnt == 0) return UP_IMG_LINE_NONE;
    return (non_img_tokens == 0) ? UP_IMG_LINE_INLINE : UP_IMG_LINE_LINK;
}

static int up_classify_row_image_paths(const UpVt* vt, int row,
                                       char out_paths[][512], int out_cols[], int max_paths, int* out_count) {
    return up_classify_row_image_paths_ex(vt, row, 1, out_paths, out_cols, max_paths, out_count);
}

/* Scan pane VT rows when output changes: auto-render pure local image path lines inline (never mixed text lines!) */
static void up_scan_pane_inline_images(UpPane* p) {
    if (!p || !p->vt.cells) return;
    if (p->last_img_scan_gen == p->vt.gen) return;
    p->last_img_scan_gen = p->vt.gen;

    /* Remove stale auto-path images (preserve user-pasted clipboard images untouched) */
    int kept = 0;
    for (int i = 0; i < p->img_count; i++) {
        if (p->imgs[i].is_auto_path) {
            up_img_free(&p->imgs[i]);
        } else {
            if (kept != i) p->imgs[kept] = p->imgs[i];
            kept++;
        }
    }
    p->img_count = kept;

    for (int r = 0; r < p->vt.rows && p->img_count < UP_MAX_INLINE_IMGS; r++) {
        char paths[4][512];
        int cols[4];
        int cnt = 0;
        int kind = up_classify_row_image_paths_ex(&p->vt, r, 0, paths, cols, 4, &cnt);
        if (kind != UP_IMG_LINE_INLINE || cnt <= 0) continue;
        for (int k = 0; k < cnt && p->img_count < UP_MAX_INLINE_IMGS; k++) {
            const UpInlineImage* cached = up_load_local_image_cached(paths[k]);
            if (!cached || !cached->bgra) continue;
            UpInlineImage* dst = &p->imgs[p->img_count];
            memset(dst, 0, sizeof(*dst));
            up_img_clone(dst, cached);
            if (dst->active && dst->bgra) {
                dst->anchor_row = r;
                dst->anchor_col = k * 9; /* neat side-by-side spacing for comma/space-separated multi-paths */
                dst->is_auto_path = 1;
                snprintf(dst->source_path, sizeof(dst->source_path), "%s", paths[k]);
                p->img_count++;
            }
        }
    }
}

static void up_win_open_overlay_image(UpWindow* win, const char* resolved_path) {
    if (!win || !resolved_path || !resolved_path[0]) return;
    const UpInlineImage* cached = up_load_local_image_cached(resolved_path);
    if (!cached || !cached->bgra) return;
    up_img_free(&win->lightbox_overlay_img);
    up_img_clone(&win->lightbox_overlay_img, cached);
    if (win->lightbox_overlay_img.active && win->lightbox_overlay_img.bgra) {
        win->lightbox_use_overlay = 1;
        win->lightbox_open = 1;
        win->lightbox_zoom = 100;
        win->hover_img_active = 0;
    }
}

/* Write a valid 4x4 24-bit BMP file for cross-platform image-path E2E tests */
static int up_write_test_bmp(const char* path) {
    if (!path || !path[0]) return 0;
    uint8_t bmp[54 + 48];
    memset(bmp, 0, sizeof(bmp));
    bmp[0] = 'B'; bmp[1] = 'M';
    bmp[2] = (uint8_t)sizeof(bmp);
    bmp[10] = 54;
    bmp[14] = 40;
    bmp[18] = 4; bmp[22] = 4;
    bmp[26] = 1; bmp[28] = 24;
    for (int i = 0; i < 48; i += 3) { bmp[54 + i] = 240; bmp[54 + i + 1] = 130; bmp[54 + i + 2] = 59; }
    FILE* f = fopen(path, "wb");
    if (!f) return 0;
    size_t w = fwrite(bmp, 1, sizeof(bmp), f);
    fclose(f);
    return w == sizeof(bmp);
}

static int up_detect_link_at_cell(const UpVt* vt, int row, int col, int* out_c0, int* out_c1, char* out_url, size_t cap) {
    int rcols = 0;
    const UpCell* rcells = up_vt_visible_row(vt, row, &rcols);
    if (!rcells || col < 0 || col >= rcols) return 0;
    if (rcells[col].width == 0 && col > 0) col--;
    if (up_is_token_sep(rcells[col].ch)) return 0;
    int c0 = col, c1 = col;
    while (c0 > 0 && (rcells[c0 - 1].width == 0 || !up_is_token_sep(rcells[c0 - 1].ch))) c0--;
    while (c1 + 1 < rcols && (rcells[c1 + 1].width == 0 || !up_is_token_sep(rcells[c1 + 1].ch))) c1++;

    char tok[512];
    int byte_to_col[512];
    int n = 0;
    for (int c = c0; c <= c1 && n + 5 < (int)sizeof(tok); c++) {
        if (rcells[c].width == 0) continue;
        int w = up_utf8_encode(rcells[c].ch, tok + n);
        int end_c = c + (rcells[c].width > 1 ? 1 : 0);
        for (int b = 0; b < w; b++) byte_to_col[n + b] = end_c;
        n += w;
    }
    tok[n] = '\0';
    while (n > 0 && (tok[n - 1] == '.' || tok[n - 1] == ',' || tok[n - 1] == ';' || tok[n - 1] == ':')) {
        tok[--n] = '\0';
    }
    if (n <= 0) return 0;

    /* Trim Korean/CJK particles glued after image extension (e.g. "/tmp/a.jpg에서" -> "/tmp/a.jpg") */
    char img_tok[512];
    snprintf(img_tok, sizeof(img_tok), "%s", tok);
    if (up_trim_image_ext_token(img_tok)) {
        int new_n = (int)strlen(img_tok);
        if (new_n > 0 && new_n <= n) {
            int trim_c1 = byte_to_col[new_n - 1];
            /* Only match when cursor col is actually over the image path portion, not the Korean particle */
            if (col > trim_c1) return 0;
            memcpy(tok, img_tok, (size_t)new_n + 1);
            n = new_n;
            c1 = trim_c1;
        }
    } else if (n > 0) {
        c1 = byte_to_col[n - 1];
    }

    int is_url = (strncmp(tok, "https://", 8) == 0 || strncmp(tok, "http://", 7) == 0 || strncmp(tok, "file://", 7) == 0);
    int is_win_path = (n >= 3 && isalpha((unsigned char)tok[0]) && tok[1] == ':' && (tok[2] == '\\' || tok[2] == '/'));
    int is_posix_path = (n >= 2 && ((tok[0] == '/' && (isalnum((unsigned char)tok[1]) || (unsigned char)tok[1] >= 0x80 || tok[1] == '.' || tok[1] == '_')) ||
                                    strncmp(tok, "~/", 2) == 0 || strncmp(tok, "./", 2) == 0 || strncmp(tok, "../", 3) == 0));
    if (!is_url && !is_win_path && !is_posix_path) return 0;
    if (out_c0) *out_c0 = c0;
    if (out_c1) *out_c1 = c1;
    if (out_url && cap > 0) snprintf(out_url, cap, "%s", tok);
    return 1;
}

static void up_open_link_or_path(const char* target, int dry_run) {
    if (!target || !target[0]) return;
    char resolved[512];
    snprintf(resolved, sizeof(resolved), "%s", target);
#if defined(UPKIT_WINDOWS)
    if (target[0] == '/') {
        (void)up_win_resolve_posix_or_wsl_path(target, resolved, sizeof(resolved));
    }
#endif
    snprintf(g_app.last_opened_link, sizeof(g_app.last_opened_link), "%s", resolved);
    if (dry_run) return;
#if defined(UPKIT_WINDOWS)
    ShellExecuteA(NULL, "open", resolved, NULL, NULL, SW_SHOWNORMAL);
#else
    char cmd[640];
    snprintf(cmd, sizeof(cmd), "xdg-open '%s' >/dev/null 2>&1 &", resolved);
    (void)system(cmd);
#endif
}

/* Terminal Content Search (Ctrl+F) - Full UTF-8 & 2-column CJK/Hangul aware */
static void up_search_recompute(const UpPane* p) {
    g_app.search_hit_count = 0;
    if (!p || !p->vt.cells || g_app.search_input.len <= 0) return;
    char qlow[256];
    int qlen = g_app.search_input.len;
    if (qlen > 255) qlen = 255;
    for (int i = 0; i < qlen; i++) {
        unsigned char b = (unsigned char)g_app.search_input.buf[i];
        qlow[i] = (b < 128) ? (char)tolower(b) : (char)b;
    }
    qlow[qlen] = '\0';

    for (int r = 0; r < p->vt.rows && g_app.search_hit_count < UP_MAX_SEARCH_HITS; r++) {
        const UpCell* rrow = up_vt_row(&p->vt, r);
        if (!rrow) continue;
        char row_u8[UP_VT_MAX_COLS * 4 + 8];
        int byte_to_col[UP_VT_MAX_COLS * 4 + 8];
        int byte_to_endcol[UP_VT_MAX_COLS * 4 + 8];
        int blen = 0;
        for (int c = 0; c < p->vt.cols && blen + 16 < (int)sizeof(row_u8); c++) {
            const UpCell* cell = &rrow[c];
            if (cell->width == 0) continue;
            char u8[20];
            int n = up_cell_to_utf8(cell, u8, sizeof(u8));
            if (n <= 0) { u8[0] = ' '; n = 1; }
            int end_c = (cell->width == 2 && c + 1 < p->vt.cols) ? (c + 1) : c;
            for (int k = 0; k < n; k++) {
                unsigned char b = (unsigned char)u8[k];
                row_u8[blen] = (b < 128) ? (char)tolower(b) : (char)b;
                byte_to_col[blen] = c;
                byte_to_endcol[blen] = end_c;
                blen++;
            }
        }
        row_u8[blen] = '\0';
        const char* cur = row_u8;
        while ((cur = strstr(cur, qlow)) != NULL && g_app.search_hit_count < UP_MAX_SEARCH_HITS) {
            int boff = (int)(cur - row_u8);
            int bend = boff + qlen - 1;
            if (bend >= blen) bend = blen - 1;
            g_app.search_hits[g_app.search_hit_count].row = r;
            g_app.search_hits[g_app.search_hit_count].col_start = byte_to_col[boff];
            g_app.search_hits[g_app.search_hit_count].col_end = byte_to_endcol[bend];
            g_app.search_hit_count++;
            cur += qlen;
        }
    }
    if (g_app.search_active_idx >= g_app.search_hit_count) g_app.search_active_idx = 0;
}

static int up_cell_search_match(int search_open, int r, int c) {
    if (!search_open || g_app.search_hit_count <= 0) return 0;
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
        "git diff --stat HEAD~1",
        "docker ps --format 'table {{.Names}}\\t{{.Status}}'",
        "kubectl get pods -A",
        "rg --line-number TODO src/",
        "tail -f /var/log/syslog",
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
        int sc = up_fuzzy_score(g_app.fzf_input.buf, g_app.cmd_history[i]);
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

/* Built-in live Auto-Suggestion: returns ghost suffix ONLY when cursor is at clean end-of-line
 * (suppresses duplicate ghost when zsh-autosuggestions/fish already rendered text after cursor!) */
static const char* up_pane_autosuggest(const UpPane* p) {
    if (!p || p->cur_input_len <= 0 || !p->vt.cells || g_app.ime_active) return "";
    int r = p->vt.cur_row;
    int c = p->vt.cur_col;
    int disp_w = up_utf8_display_width(p->cur_input, p->cur_input_len);
    if (r < 0 || r >= p->vt.rows || c < disp_w || c >= p->vt.cols) return "";

    const UpCell* rrow = up_vt_row(&p->vt, r);
    if (!rrow) return "";
    /* 1. If shell (e.g. zsh-autosuggestions) or mid-line text already occupies cells at/after cursor, DO NOT overlap! */
    for (int k = 0; k < 3 && (c + k) < p->vt.cols; k++) {
        uint32_t ch = rrow[c + k].ch;
        if (ch > ' ') return "";
    }

    /* 2. Verify cells directly before cursor actually match p->cur_input (UTF-8 & wide-char safe) */
    int pos = 0, col_cur = c - disp_w;
    while (pos < p->cur_input_len) {
        uint32_t cp = up_utf8_decode_next(p->cur_input, p->cur_input_len, &pos);
        int cw = up_wcwidth(cp);
        if (cw <= 0) continue;
        if (col_cur < 0 || col_cur >= p->vt.cols) return "";
        if (rrow[col_cur].ch != cp) return "";
        col_cur += cw;
    }

    up_cmd_history_seed_if_empty();
    for (int i = 0; i < g_app.cmd_hist_count; i++) {
        const char* h = g_app.cmd_history[i];
        if (strncmp(h, p->cur_input, (size_t)p->cur_input_len) == 0 && (int)strlen(h) > p->cur_input_len) {
            return h + p->cur_input_len;
        }
    }
    return "";
}

static void up_pane_record_recent_cmd(UpPane* p, const char* cmd) {
    if (!p || !cmd) return;
    while (*cmd == ' ' || *cmd == '\t') cmd++;
    if (!cmd[0]) return;
    for (int i = 3; i > 0; i--) memcpy(p->recent_cmds[i], p->recent_cmds[i - 1], sizeof(p->recent_cmds[0]));
    snprintf(p->recent_cmds[0], sizeof(p->recent_cmds[0]), "%s", cmd);
    if (p->recent_cmd_count < 4) p->recent_cmd_count++;
    g_app.tab_namer_dirty = 1;
}

static void up_pane_track_char_input(UpPane* p, const char* utf8) {
    if (!p || !utf8 || !utf8[0]) return;
    unsigned char b = (unsigned char)utf8[0];
    if (b == '\r' || b == '\n') {
        if (p->cur_input_len > 0) {
            p->cur_input[p->cur_input_len] = '\0';
            up_cmd_history_add(p->cur_input);
            up_pane_record_recent_cmd(p, p->cur_input);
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
        if (p->cur_input_len > 0) {
            p->cur_input_len = up_utf8_prev_char(p->cur_input, p->cur_input_len);
            p->cur_input[p->cur_input_len] = '\0';
        }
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
        { "@agent",           "Activate local LLM agent (model picker & terms)" },
        { "@agent config",    "Configure agent guardrail & network block rules" },
        { "@config",          "Open Settings drawer (themes, app icon, font)" },
        { "@theme brogrammer","Apply color theme (45 built-in + .colortheme)" },
        { "@themes",          "List all installed color themes" },
        { "@split h",         "Split active pane right (horizontal)" },
        { "@split v",         "Split active pane down (vertical)" },
        { "@tab",             "Open a new terminal tab" },
        { "@ ",               "Ask local LLM agent (live stream + terminal control)" },
        { "@agent stop",      "Stop active streaming agent" }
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

/* --- Cross-Window Tab & Split-Pane Drag, Dock-to-Split, Tear-Off, and Merge Engine --- */
static const char* up_drop_zone_label(UpDropZone z) {
    switch (z) {
        case UP_DROP_LEFT:   return "Split Left";
        case UP_DROP_RIGHT:  return "Split Right";
        case UP_DROP_TOP:    return "Split Top";
        case UP_DROP_BOTTOM: return "Split Bottom";
        case UP_DROP_TABBAR: return "Move / Merge Tab";
        case UP_DROP_CENTER: return "Merge Tab";
        case UP_DROP_DETACH: return "New Window";
        default: return "";
    }
}

static void up_drag_cancel(void) {
    if (g_app.drag.active && g_app.drag.kind == UP_DRAG_TAB) {
        UpWindow* sw = up_win_at(g_app.drag.src_win_idx);
        if (sw && g_app.drag.src_tab_idx >= 0 && g_app.drag.src_tab_idx < sw->tab_count) {
            sw->active_tab = g_app.drag.src_tab_idx;
        }
    }
    memset(&g_app.drag, 0, sizeof(g_app.drag));
}

static void up_drag_begin_tab(int win_idx, int tab_idx, int cx, int cy) {
    UpWindow* w = up_win_at(win_idx);
    if (!w || tab_idx < 0 || tab_idx >= w->tab_count) return;
    memset(&g_app.drag, 0, sizeof(g_app.drag));
    g_app.drag.pending = 1;
    g_app.drag.kind = UP_DRAG_TAB;
    g_app.drag.src_win_idx = win_idx;
    g_app.drag.src_tab_idx = tab_idx;
    g_app.drag.src_pane_idx = -1;
    g_app.drag.prev_active_tab = w->active_tab;
    g_app.drag.start_x = cx;
    g_app.drag.start_y = cy;
    g_app.drag.dst_win_idx = -1;
    snprintf(g_app.drag.label, sizeof(g_app.drag.label), "%s", w->tabs[tab_idx].title);
    g_app.drag.icon_kind = w->tabs[tab_idx].icon_kind;
}

static void up_drag_begin_pane(int win_idx, int tab_idx, int pane_idx, int cx, int cy) {
    UpWindow* w = up_win_at(win_idx);
    if (!w || tab_idx < 0 || tab_idx >= w->tab_count) return;
    UpTab* t = &w->tabs[tab_idx];
    if (pane_idx < 0 || pane_idx >= t->pane_count || !t->panes[pane_idx]) return;
    memset(&g_app.drag, 0, sizeof(g_app.drag));
    g_app.drag.pending = 1;
    g_app.drag.kind = UP_DRAG_PANE;
    g_app.drag.src_win_idx = win_idx;
    g_app.drag.src_tab_idx = tab_idx;
    g_app.drag.src_pane_idx = pane_idx;
    g_app.drag.prev_active_tab = w->active_tab;
    g_app.drag.start_x = cx;
    g_app.drag.start_y = cy;
    g_app.drag.dst_win_idx = -1;
    snprintf(g_app.drag.label, sizeof(g_app.drag.label), "%s", t->panes[pane_idx]->title);
    g_app.drag.icon_kind = t->panes[pane_idx]->icon_kind;
}

static void up_drag_update(int dst_win_idx, int dst_cx, int dst_cy, int sx, int sy, int titlebar_h) {
    if (!g_app.drag.pending) return;
    g_app.drag.cur_screen_x = sx;
    g_app.drag.cur_screen_y = sy;
    g_app.drag.cur_client_x = dst_cx;
    g_app.drag.cur_client_y = dst_cy;

    if (!g_app.drag.active) {
        int dx = dst_cx - g_app.drag.start_x;
        int dy = dst_cy - g_app.drag.start_y;
        if (dst_win_idx == g_app.drag.src_win_idx && (dx * dx + dy * dy) < 64) return;
        g_app.drag.active = 1;
        /* When dragging a tab out of its own bar in a multi-tab window, reveal the sibling tab behind the drag */
        if (g_app.drag.kind == UP_DRAG_TAB) {
            UpWindow* sw = up_win_at(g_app.drag.src_win_idx);
            if (sw && sw->tab_count > 1 && sw->active_tab == g_app.drag.src_tab_idx) {
                int other = (g_app.drag.prev_active_tab != g_app.drag.src_tab_idx && g_app.drag.prev_active_tab >= 0 && g_app.drag.prev_active_tab < sw->tab_count)
                    ? g_app.drag.prev_active_tab
                    : (g_app.drag.src_tab_idx == 0 ? 1 : g_app.drag.src_tab_idx - 1);
                sw->active_tab = other;
            }
        }
    }

    UpWindow* dw = up_win_at(dst_win_idx);
    if (!dw) {
        g_app.drag.dst_win_idx = -1;
        g_app.drag.drop_zone = UP_DROP_DETACH;
        g_app.drag.preview_w = 0;
        g_app.drag.preview_h = 0;
        return;
    }

    g_app.drag.dst_win_idx = dst_win_idx;

    /* 1. Cursor in target window's titlebar -> Tab Reorder / Cross-Window Merge */
    if (dst_cy < titlebar_h) {
        g_app.drag.drop_zone = UP_DROP_TABBAR;
        int ins = dw->tab_count;
        int bar_x = 8;
        for (int i = 0; i < dw->tab_count; i++) {
            int mid = dw->tabs[i].tab_x + dw->tabs[i].tab_w / 2;
            if (dst_cx < mid) { ins = i; bar_x = dw->tabs[i].tab_x; break; }
            bar_x = dw->tabs[i].tab_x + dw->tabs[i].tab_w + 1;
        }
        g_app.drag.dst_tab_insert_idx = ins;
        g_app.drag.preview_x = bar_x - 1;
        g_app.drag.preview_y = 6;
        g_app.drag.preview_w = 3;
        g_app.drag.preview_h = titlebar_h - 8;
        return;
    }

    /* 2. Cursor in target window's viewport -> Positional Split Drop Zone (Left / Right / Top / Bottom / Center) */
    UpTab* dt = up_win_active_tab(dw);
    if (!dt || dt->pane_count <= 0) {
        g_app.drag.drop_zone = UP_DROP_TABBAR;
        g_app.drag.dst_tab_insert_idx = dw->tab_count;
        return;
    }
    int pi = 0;
    for (int i = 0; i < dt->pane_count; i++) {
        UpPane* p = dt->panes[i];
        if (p && p->rect_w > 0 && dst_cx >= p->rect_x && dst_cx < p->rect_x + p->rect_w &&
            dst_cy >= p->rect_y && dst_cy < p->rect_y + p->rect_h) {
            pi = i;
            break;
        }
    }
    UpPane* dp = dt->panes[pi];
    if (!dp || dp->rect_w <= 0) {
        g_app.drag.drop_zone = UP_DROP_CENTER;
        return;
    }
    g_app.drag.dst_pane_idx = pi;
    double rx = (double)(dst_cx - dp->rect_x) / (double)(dp->rect_w > 0 ? dp->rect_w : 1);
    double ry = (double)(dst_cy - dp->rect_y) / (double)(dp->rect_h > 0 ? dp->rect_h : 1);
    if (rx < 0.28) {
        g_app.drag.drop_zone = UP_DROP_LEFT;
        g_app.drag.preview_x = dp->rect_x + 4;
        g_app.drag.preview_y = dp->rect_y + 4;
        g_app.drag.preview_w = dp->rect_w / 2 - 6;
        g_app.drag.preview_h = dp->rect_h - 8;
    } else if (rx > 0.72) {
        g_app.drag.drop_zone = UP_DROP_RIGHT;
        g_app.drag.preview_x = dp->rect_x + dp->rect_w / 2 + 2;
        g_app.drag.preview_y = dp->rect_y + 4;
        g_app.drag.preview_w = dp->rect_w / 2 - 6;
        g_app.drag.preview_h = dp->rect_h - 8;
    } else if (ry < 0.28) {
        g_app.drag.drop_zone = UP_DROP_TOP;
        g_app.drag.preview_x = dp->rect_x + 4;
        g_app.drag.preview_y = dp->rect_y + 4;
        g_app.drag.preview_w = dp->rect_w - 8;
        g_app.drag.preview_h = dp->rect_h / 2 - 6;
    } else if (ry > 0.72) {
        g_app.drag.drop_zone = UP_DROP_BOTTOM;
        g_app.drag.preview_x = dp->rect_x + 4;
        g_app.drag.preview_y = dp->rect_y + dp->rect_h / 2 + 2;
        g_app.drag.preview_w = dp->rect_w - 8;
        g_app.drag.preview_h = dp->rect_h / 2 - 6;
    } else {
        g_app.drag.drop_zone = UP_DROP_CENTER;
        g_app.drag.preview_x = dp->rect_x + 6;
        g_app.drag.preview_y = dp->rect_y + 6;
        g_app.drag.preview_w = dp->rect_w - 12;
        g_app.drag.preview_h = dp->rect_h - 12;
    }
}

/* Remove a tab from w without destroying its live PTY panes */
static int up_win_extract_tab(UpWindow* w, int idx, UpTab* out) {
    if (!w || !out || idx < 0 || idx >= w->tab_count) return 0;
    *out = w->tabs[idx];
    for (int i = idx; i < w->tab_count - 1; i++) w->tabs[i] = w->tabs[i + 1];
    w->tab_count--;
    if (w->active_tab >= w->tab_count) w->active_tab = w->tab_count - 1;
    if (w->active_tab < 0) w->active_tab = 0;
    return 1;
}

/* Insert an existing UpTab (with live PTY panes) at slot ins in w */
static int up_win_insert_tab(UpWindow* w, int ins, const UpTab* tab) {
    if (!w || !tab || w->tab_count >= UP_MAX_TABS) return -1;
    if (!up_win_ensure_tab_cap(w, w->tab_count + 1)) return -1;
    if (ins < 0) ins = 0;
    if (ins > w->tab_count) ins = w->tab_count;
    for (int i = w->tab_count; i > ins; i--) w->tabs[i] = w->tabs[i - 1];
    w->tabs[ins] = *tab;
    w->tab_count++;
    up_win_activate_tab(w, ins);
    return ins;
}

/* Detach a single live UpPane from w->tabs[tab_idx] without destroying it */
static UpPane* up_win_extract_pane(UpWindow* w, int tab_idx, int pane_idx) {
    if (!w || tab_idx < 0 || tab_idx >= w->tab_count) return NULL;
    UpTab* t = &w->tabs[tab_idx];
    if (pane_idx < 0 || pane_idx >= t->pane_count) return NULL;
    UpPane* p = t->panes[pane_idx];
    up_tab_remove_pane_tree(t, p);
    for (int i = pane_idx; i < t->pane_count - 1; i++) t->panes[i] = t->panes[i + 1];
    t->pane_count--;
    if (t->pane_count == 0) {
        UpTab dummy;
        up_win_extract_tab(w, tab_idx, &dummy);
    } else if (t->active_pane_idx >= t->pane_count) {
        t->active_pane_idx = t->pane_count - 1;
    }
    return p;
}

static UpTab up_make_tab_from_pane(UpPane* p) {
    UpTab t;
    memset(&t, 0, sizeof(t));
    t.in_use = 1;
    t.id = ++g_app.next_id;
    snprintf(t.title, sizeof(t.title), "%s", p ? p->title : "Shell");
    t.icon_kind = p ? p->icon_kind : 0;
    t.panes[0] = p;
    t.pane_count = p ? 1 : 0;
    t.active_pane_idx = 0;
    up_tab_init_root_pane(&t, p);
    return t;
}

static int up_drag_finish(void) {
    if (!g_app.drag.pending) return 0;
    int was_active = g_app.drag.active;
    UpDragState d = g_app.drag;
    memset(&g_app.drag, 0, sizeof(g_app.drag));
    if (!was_active) return 0;

    UpWindow* sw = up_win_at(d.src_win_idx);
    if (!sw) return 0;

    /* 1. Tear off outside all windows -> Spawn brand-new native OS window with live PTY intact! */
    if (d.drop_zone == UP_DROP_DETACH) {
        if (d.kind == UP_DRAG_TAB && sw->tab_count <= 1) return 0;
        if (d.kind == UP_DRAG_PANE && sw->tab_count <= 1 && sw->tabs[0].pane_count <= 1) return 0;
        int nw_idx = up_win_alloc(sw->win_w, sw->win_h);
        if (nw_idx < 0) return 0;
        UpWindow* nw = &g_app.windows[nw_idx];
        UpTab moved;
        if (d.kind == UP_DRAG_TAB) {
            if (!up_win_extract_tab(sw, d.src_tab_idx, &moved)) { nw->in_use = 0; return 0; }
        } else {
            UpPane* p = up_win_extract_pane(sw, d.src_tab_idx, d.src_pane_idx);
            if (!p) { nw->in_use = 0; return 0; }
            moved = up_make_tab_from_pane(p);
        }
        up_win_insert_tab(nw, 0, &moved);
        sw->zoomed_pane_active = 0;
        if (g_app.on_spawn_window) {
            g_app.on_spawn_window(nw_idx, d.cur_screen_x - 90, d.cur_screen_y - 18, sw->win_w, sw->win_h);
        }
        if (sw->tab_count == 0 && g_app.on_close_window) g_app.on_close_window(d.src_win_idx);
        return 1;
    }

    UpWindow* dw = up_win_at(d.dst_win_idx);
    if (!dw) return 0;

    /* 2. Drop on Titlebar -> Reorder tab, promote split pane to tab, or merge across windows */
    if (d.drop_zone == UP_DROP_TABBAR || (d.drop_zone == UP_DROP_CENTER && sw != dw)) {
        int ins = (d.drop_zone == UP_DROP_TABBAR) ? d.dst_tab_insert_idx : dw->tab_count;
        if (d.kind == UP_DRAG_TAB) {
            if (sw == dw) {
                if (ins > d.src_tab_idx) ins--;
                UpTab moved;
                if (up_win_extract_tab(sw, d.src_tab_idx, &moved)) {
                    up_win_insert_tab(dw, ins, &moved);
                }
            } else if (dw->tab_count < UP_MAX_TABS) {
                UpTab moved;
                if (up_win_extract_tab(sw, d.src_tab_idx, &moved)) {
                    up_win_insert_tab(dw, ins, &moved);
                    g_app.active_win_idx = d.dst_win_idx;
                    if (sw->tab_count == 0 && g_app.on_close_window) g_app.on_close_window(d.src_win_idx);
                }
            }
        } else {
            if (dw->tab_count < UP_MAX_TABS) {
                UpPane* p = up_win_extract_pane(sw, d.src_tab_idx, d.src_pane_idx);
                if (p) {
                    UpTab nt = up_make_tab_from_pane(p);
                    up_win_insert_tab(dw, ins, &nt);
                    g_app.active_win_idx = d.dst_win_idx;
                    if (sw->tab_count == 0 && g_app.on_close_window) g_app.on_close_window(d.src_win_idx);
                }
            }
        }
        return 1;
    }

    /* 3. Drop on Center of same window -> restore tab or swap two split panes */
    if (d.drop_zone == UP_DROP_CENTER && sw == dw) {
        if (d.kind == UP_DRAG_TAB) {
            if (d.src_tab_idx >= 0 && d.src_tab_idx < sw->tab_count) sw->active_tab = d.src_tab_idx;
        } else if (d.kind == UP_DRAG_PANE) {
            UpTab* dt = up_win_active_tab(dw);
            if (dt && d.src_pane_idx >= 0 && d.src_pane_idx < dt->pane_count &&
                d.dst_pane_idx >= 0 && d.dst_pane_idx < dt->pane_count && d.src_pane_idx != d.dst_pane_idx) {
                UpPane* tmp = dt->panes[d.src_pane_idx];
                dt->panes[d.src_pane_idx] = dt->panes[d.dst_pane_idx];
                dt->panes[d.dst_pane_idx] = tmp;
                up_tab_swap_panes_tree(dt, dt->panes[d.src_pane_idx], dt->panes[d.dst_pane_idx]);
                dt->active_pane_idx = d.dst_pane_idx;
            }
        }
        return 1;
    }

    /* 4. Drop on Left / Right / Top / Bottom -> Dock into Horizontal or Vertical Split View! */
    if (d.drop_zone == UP_DROP_LEFT || d.drop_zone == UP_DROP_RIGHT ||
        d.drop_zone == UP_DROP_TOP  || d.drop_zone == UP_DROP_BOTTOM) {
        int vertical = (d.drop_zone == UP_DROP_TOP || d.drop_zone == UP_DROP_BOTTOM);
        int before = (d.drop_zone == UP_DROP_LEFT || d.drop_zone == UP_DROP_TOP);

        if (d.kind == UP_DRAG_TAB) {
            /* Guard: cannot dock a tab onto itself when it is the only tab in the same window */
            if (sw == dw && sw->tab_count <= 1) return 0;
            int target_tab_idx = dw->active_tab;
            if (sw == dw && target_tab_idx == d.src_tab_idx) return 0;
            UpTab moved;
            if (!up_win_extract_tab(sw, d.src_tab_idx, &moved)) return 0;
            if (sw == dw && d.src_tab_idx < target_tab_idx) target_tab_idx--;
            if (target_tab_idx < 0 || target_tab_idx >= dw->tab_count) target_tab_idx = 0;
            UpTab* dt = &dw->tabs[target_tab_idx];
            int tidx = (d.dst_pane_idx >= 0 && d.dst_pane_idx < dt->pane_count) ? d.dst_pane_idx : dt->active_pane_idx;
            UpPane* target_p = (tidx >= 0 && tidx < dt->pane_count) ? dt->panes[tidx] : NULL;
            char serr[160] = {0};
            if (!up_tab_can_split_pane(dw, dt, target_p, vertical, serr, sizeof(serr))) {
                /* Cannot split due to max panes / min size -> safely re-insert as normal tab + show toast */
                up_win_insert_tab(dw, dw->tab_count, &moved);
                up_win_show_toast(dw, serr);
                return 1;
            }
            for (int k = 0; k < moved.pane_count && dt->pane_count < UP_MAX_PANES; k++) {
                up_tab_split_leaf(dt, target_p, moved.panes[k], vertical, before);
                target_p = moved.panes[k];
                before = 0;
            }
            dw->active_tab = target_tab_idx;
            dw->zoomed_pane_active = 0;
            g_app.active_win_idx = d.dst_win_idx;
            if (sw->tab_count == 0 && g_app.on_close_window) g_app.on_close_window(d.src_win_idx);
            return 1;
        }

        if (d.kind == UP_DRAG_PANE) {
            UpTab* dt = up_win_active_tab(dw);
            if (!dt) return 0;
            if (sw == dw && d.src_tab_idx == dw->active_tab && dt->pane_count <= 1) return 0;
            int dst_tab_id = dt->id;
            UpPane* p = up_win_extract_pane(sw, d.src_tab_idx, d.src_pane_idx);
            if (!p) return 0;
            /* Re-locate destination tab by id in case tab array shifted */
            dt = NULL;
            for (int ti = 0; ti < dw->tab_count; ti++) {
                if (dw->tabs[ti].id == dst_tab_id) { dt = &dw->tabs[ti]; dw->active_tab = ti; break; }
            }
            if (!dt) dt = up_win_active_tab(dw);
            if (!dt || dt->pane_count >= UP_MAX_PANES) {
                UpTab fallback = up_make_tab_from_pane(p);
                up_win_insert_tab(dw, dw->tab_count, &fallback);
                return 1;
            }
            int adj_dst = d.dst_pane_idx;
            if (sw == dw && d.src_pane_idx < adj_dst) adj_dst--;
            if (adj_dst < 0) adj_dst = 0;
            if (adj_dst >= dt->pane_count) adj_dst = dt->pane_count - 1;
            UpPane* target_p = (adj_dst >= 0 && adj_dst < dt->pane_count) ? dt->panes[adj_dst] : NULL;
            char serr[160] = {0};
            if (!up_tab_can_split_pane(dw, dt, target_p, vertical, serr, sizeof(serr))) {
                UpTab fallback = up_make_tab_from_pane(p);
                up_win_insert_tab(dw, dw->tab_count, &fallback);
                up_win_show_toast(dw, serr);
                return 1;
            }
            up_tab_split_leaf(dt, target_p, p, vertical, before);
            dw->zoomed_pane_active = 0;
            g_app.active_win_idx = d.dst_win_idx;
            if (sw->tab_count == 0 && g_app.on_close_window) g_app.on_close_window(d.src_win_idx);
            return 1;
        }
    }
    return 0;
}

/* --- Real-Time Streaming Local LLM Agent (Ollama NDJSON Stream + Smart Local Fallback) --- */
static void up_sleep_ms(int ms) {
#if defined(UPKIT_WINDOWS)
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)(ms * 1000));
#endif
}

static void up_json_escape(const char* src, char* dst, size_t cap) {
    size_t j = 0;
    for (size_t i = 0; src && src[i] && j + 6 < cap; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') { dst[j++] = '\\'; dst[j++] = (char)c; }
        else if (c == '\n') { dst[j++] = '\\'; dst[j++] = 'n'; }
        else if (c == '\r') { dst[j++] = '\\'; dst[j++] = 'r'; }
        else if (c == '\t') { dst[j++] = '\\'; dst[j++] = 't'; }
        else if (c >= 32) { dst[j++] = (char)c; }
    }
    dst[j] = '\0';
}

/* Extract JSON string field "response":"..." from a single Ollama NDJSON line */
static int up_extract_json_response(const char* line, char* out, size_t cap) {
    const char* p = strstr(line, "\"response\":\"");
    if (!p) return 0;
    p += 12;
    size_t j = 0;
    while (*p && *p != '"' && j + 2 < cap) {
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'n') out[j++] = '\n';
            else if (*p == 'r') out[j++] = '\r';
            else if (*p == 't') out[j++] = '\t';
            else out[j++] = *p;
            p++;
        } else {
            out[j++] = *p++;
        }
    }
    out[j] = '\0';
    return j > 0;
}

/* Stream live tokens from local Ollama (127.0.0.1:11434/api/generate) when running */
static int up_agent_try_ollama_stream(const char* model, const char* prompt, char* full_out, size_t full_cap) {
    full_out[0] = '\0';
    char esc_prompt[3072];
    up_json_escape(prompt, esc_prompt, sizeof(esc_prompt));
    char body[4096];
    int blen = snprintf(body, sizeof(body),
        "{\"model\":\"%s\",\"prompt\":\"%s\",\"stream\":true}", model, esc_prompt);
    if (blen <= 0) return 0;

#if !defined(UPKIT_WINDOWS)
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return 0;
    struct timeval tv;
    tv.tv_sec = 0; tv.tv_usec = 350000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(11434);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) {
        close(fd);
        return 0;
    }
    /* Connected to local Ollama! Raise read timeout for live generation */
    tv.tv_sec = 15; tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    char req[4608];
    int rlen = snprintf(req, sizeof(req),
        "POST /api/generate HTTP/1.1\r\n"
        "Host: 127.0.0.1:11434\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n%s", blen, body);
    if (send(fd, req, (size_t)rlen, 0) <= 0) { close(fd); return 0; }

    char rbuf[1024], line[2048];
    size_t llen = 0, flen = 0;
    int got_any = 0, in_body = 0;
    ssize_t n;
    while (!g_app.agent_cancel_req && (n = recv(fd, rbuf, sizeof(rbuf) - 1, 0)) > 0) {
        for (ssize_t i = 0; i < n; i++) {
            char ch = rbuf[i];
            if (ch == '\n') {
                line[llen] = '\0';
                if (!in_body) {
                    if (llen == 0 || (llen == 1 && line[0] == '\r')) in_body = 1;
                } else {
                    char tok[512];
                    if (up_extract_json_response(line, tok, sizeof(tok))) {
                        got_any = 1;
                        up_hud_append(tok);
                        size_t tl = strlen(tok);
                        if (flen + tl < full_cap - 1) {
                            memcpy(full_out + flen, tok, tl);
                            flen += tl;
                            full_out[flen] = '\0';
                        }
                    }
                    if (strstr(line, "\"done\":true")) { close(fd); return got_any; }
                }
                llen = 0;
            } else if (llen + 1 < sizeof(line)) {
                line[llen++] = ch;
            }
        }
    }
    close(fd);
    return got_any;
#else
    /* Fast 120ms non-blocking loopback check on 127.0.0.1:11434 so offline failover is instant (<50ms) */
    {
        HMODULE ws = LoadLibraryA("ws2_32.dll");
        int alive = 0;
        if (ws) {
            typedef int (WINAPI *fn_WsaStart)(WORD, void*);
            typedef uintptr_t (WINAPI *fn_Sock)(int, int, int);
            typedef int (WINAPI *fn_Ioctl)(uintptr_t, long, unsigned long*);
            typedef int (WINAPI *fn_Conn)(uintptr_t, const void*, int);
            typedef int (WINAPI *fn_Sel)(int, void*, void*, void*, const void*);
            typedef int (WINAPI *fn_CloseS)(uintptr_t);
            typedef int (WINAPI *fn_GetOpt)(uintptr_t, int, int, char*, int*);
            fn_WsaStart pStart = (fn_WsaStart)GetProcAddress(ws, "WSAStartup");
            fn_Sock pSock = (fn_Sock)GetProcAddress(ws, "socket");
            fn_Ioctl pIoctl = (fn_Ioctl)GetProcAddress(ws, "ioctlsocket");
            fn_Conn pConnS = (fn_Conn)GetProcAddress(ws, "connect");
            fn_Sel pSel = (fn_Sel)GetProcAddress(ws, "select");
            fn_CloseS pCloseS = (fn_CloseS)GetProcAddress(ws, "closesocket");
            fn_GetOpt pOpt = (fn_GetOpt)GetProcAddress(ws, "getsockopt");
            if (pStart && pSock && pIoctl && pConnS && pSel && pCloseS) {
                char wsa_buf[512];
                pStart(0x0202, wsa_buf);
                uintptr_t s = pSock(2 /* AF_INET */, 1 /* SOCK_STREAM */, 6 /* IPPROTO_TCP */);
                if (s != (uintptr_t)-1) {
                    unsigned long nb = 1;
                    pIoctl(s, (long)0x8004667Eu /* FIONBIO */, &nb);
                    uint8_t sa[16] = { 2, 0, (uint8_t)(11434 >> 8), (uint8_t)(11434 & 0xFF), 127, 0, 0, 1 };
                    pConnS(s, sa, 16);
                    struct { unsigned int count; uintptr_t arr[64]; } wfds, efds;
                    wfds.count = 1; wfds.arr[0] = s;
                    efds.count = 1; efds.arr[0] = s;
                    struct { long tv_sec; long tv_usec; } tv = { 0, 120000 };
                    int sr = pSel(0, NULL, &wfds, &efds, &tv);
                    if (sr > 0 && wfds.count > 0 && efds.count == 0) {
                        int err = 0, elen = sizeof(err);
                        if (!pOpt || (pOpt(s, 0xFFFF /* SOL_SOCKET */, 0x1007 /* SO_ERROR */, (char*)&err, &elen) == 0 && err == 0)) {
                            alive = 1;
                        }
                    }
                    pCloseS(s);
                }
            }
            FreeLibrary(ws);
        }
        if (!alive) return 0;
    }
    /* Dynamic WinHTTP loopback stream to local Ollama 127.0.0.1:11434 (zero extra link libs) */
    HMODULE wh = LoadLibraryA("winhttp.dll");
    if (!wh) return 0;
    typedef void* (WINAPI *fn_Open)(const wchar_t*, DWORD, const wchar_t*, const wchar_t*, DWORD);
    typedef void* (WINAPI *fn_Connect)(void*, const wchar_t*, unsigned short, DWORD);
    typedef void* (WINAPI *fn_OpenReq)(void*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t**, DWORD);
    typedef BOOL  (WINAPI *fn_SetTimeouts)(void*, int, int, int, int);
    typedef BOOL  (WINAPI *fn_SendReq)(void*, const wchar_t*, DWORD, void*, DWORD, DWORD, DWORD_PTR);
    typedef BOOL  (WINAPI *fn_RecvResp)(void*, void*);
    typedef BOOL  (WINAPI *fn_ReadData)(void*, void*, DWORD, DWORD*);
    typedef BOOL  (WINAPI *fn_Close)(void*);
    fn_Open pOpen = (fn_Open)GetProcAddress(wh, "WinHttpOpen");
    fn_Connect pConn = (fn_Connect)GetProcAddress(wh, "WinHttpConnect");
    fn_OpenReq pReq = (fn_OpenReq)GetProcAddress(wh, "WinHttpOpenRequest");
    fn_SetTimeouts pTo = (fn_SetTimeouts)GetProcAddress(wh, "WinHttpSetTimeouts");
    fn_SendReq pSend = (fn_SendReq)GetProcAddress(wh, "WinHttpSendRequest");
    fn_RecvResp pRecv = (fn_RecvResp)GetProcAddress(wh, "WinHttpReceiveResponse");
    fn_ReadData pRead = (fn_ReadData)GetProcAddress(wh, "WinHttpReadData");
    fn_Close pClose = (fn_Close)GetProcAddress(wh, "WinHttpCloseHandle");
    if (!pOpen || !pConn || !pReq || !pSend || !pRecv || !pRead || !pClose) { FreeLibrary(wh); return 0; }

    void* hs = pOpen(L"upterm-agent/1.0", 1 /* NO_PROXY */, NULL, NULL, 0);
    if (!hs) { FreeLibrary(wh); return 0; }
    if (pTo) pTo(hs, 250, 350, 5000, 15000);
    void* hc = pConn(hs, L"127.0.0.1", 11434, 0);
    void* hr = hc ? pReq(hc, L"POST", L"/api/generate", NULL, NULL, NULL, 0) : NULL;
    int got_any = 0;
    if (hr && pSend(hr, L"Content-Type: application/json\r\n", (DWORD)-1, body, (DWORD)blen, (DWORD)blen, 0) && pRecv(hr, NULL)) {
        char rbuf[1024], line[2048];
        size_t llen = 0, flen = 0;
        DWORD nread = 0;
        while (!g_app.agent_cancel_req && pRead(hr, rbuf, sizeof(rbuf) - 1, &nread) && nread > 0) {
            for (DWORD i = 0; i < nread; i++) {
                char ch = rbuf[i];
                if (ch == '\n') {
                    line[llen] = '\0';
                    char tok[512];
                    if (up_extract_json_response(line, tok, sizeof(tok))) {
                        got_any = 1;
                        up_hud_append(tok);
                        size_t tl = strlen(tok);
                        if (flen + tl < full_cap - 1) {
                            memcpy(full_out + flen, tok, tl);
                            flen += tl;
                            full_out[flen] = '\0';
                        }
                    }
                    llen = 0;
                } else if (llen + 1 < sizeof(line)) {
                    line[llen++] = ch;
                }
            }
        }
    }
    if (hr) pClose(hr);
    if (hc) pClose(hc);
    pClose(hs);
    FreeLibrary(wh);
    return got_any;
#endif
}

static void up_agent_stream_text_paced(const char* text) {
    if (!text) return;
    size_t len = strlen(text);
    size_t pos = 0;
    while (pos < len && !g_app.agent_cancel_req) {
        size_t step = 6;
        if (pos + step > len) step = len - pos;
        char chunk[16];
        memcpy(chunk, text + pos, step);
        chunk[step] = '\0';
        up_hud_append(chunk);
        pos += step;
        up_sleep_ms(14);
    }
}

typedef struct {
    char question[512];
    char screen_snap[2048];
    int64_t target_sid;
    int is_windows;
} UpAgentJob;

static void up_agent_exec_guarded(UpAgentJob* job, const char* cmd) {
    if (!cmd || !cmd[0]) return;
    while (*cmd == ' ') cmd++;
    char reason[128];
    if (!up_guardrail_check(cmd, reason, sizeof(reason))) {
        char blk[320];
        snprintf(blk, sizeof(blk), "\n[GUARDRAIL BLOCKED] %s: %s\n(Adjust rules in @agent config)", reason, cmd);
        up_agent_stream_text_paced(blk);
        return;
    }
    if (!g_app.guard_allow_exec) {
        char dry[320];
        snprintf(dry, sizeof(dry), "\n[DRY-RUN] Suggested command: %s\n(Enable execution in @agent config)", cmd);
        up_agent_stream_text_paced(dry);
        return;
    }
    if (job->target_sid > 0) {
        char line[600];
        snprintf(line, sizeof(line), "%s\r", cmd);
        upkit_pty_write(job->target_sid, line);
        char done[320];
        snprintf(done, sizeof(done), "\n[EXECUTED] %s\n", cmd);
        up_agent_stream_text_paced(done);
    }
}

static void up_agent_run_job(UpAgentJob* job) {
    const char* model = g_app.agent_model_id[0] ? g_app.agent_model_id : g_agent_models[0].id;
    char hdr[128];
    snprintf(hdr, sizeof(hdr), "Agent (%s)  Streaming...", model);
    up_hud_set(hdr, "");

    /* 1. Build rich prompt with live terminal screen & 5s in-memory session context */
    char prompt[3584];
    snprintf(prompt, sizeof(prompt),
        "You are upterm's local terminal agent running on %s. "
        "Keep answers concise (2-4 lines). If a shell command should run in the user's active terminal, "
        "output it wrapped in <<RUN>>command<<END>>.\n"
        "Active terminal screen:\n%.900s\n"
        "Recent 5s session memory:\n%.500s\n"
        "User request: %s\n",
        job->is_windows ? "Windows PowerShell/WSL" : "Linux Shell",
        job->screen_snap, g_app.session_mem, job->question);

    char ollama_full[2048];
    int used_ollama = up_agent_try_ollama_stream(model, prompt, ollama_full, sizeof(ollama_full));
    g_app.agent_ollama_connected = used_ollama;

    if (used_ollama) {
        /* If Ollama emitted <<RUN>>cmd<<END>>, verify via guardrail and execute live in PTY */
        const char* s = strstr(ollama_full, "<<RUN>>");
        if (s) {
            s += 7;
            const char* e = strstr(s, "<<END>>");
            if (e && e > s && (size_t)(e - s) < 500) {
                char cmd[512];
                size_t cl = (size_t)(e - s);
                memcpy(cmd, s, cl); cmd[cl] = '\0';
                up_agent_exec_guarded(job, cmd);
            }
        }
    } else {
        /* Built-in real-time streaming CLI agent: inspects actual terminal screen + executes safe PTY actions */
        const char* q = job->question;
        char low[512];
        size_t i = 0;
        for (; q[i] && i < sizeof(low) - 1; i++) low[i] = (char)tolower((unsigned char)q[i]);
        low[i] = '\0';

        /* Extract last non-empty terminal line as observed context */
        char last_line[160] = "(empty screen)";
        const char* scan = job->screen_snap;
        while (*scan) {
            const char* nl = strchr(scan, '\n');
            size_t ll = nl ? (size_t)(nl - scan) : strlen(scan);
            while (ll > 0 && (scan[ll - 1] == ' ' || scan[ll - 1] == '\r')) ll--;
            if (ll > 0) {
                if (ll >= sizeof(last_line)) ll = sizeof(last_line) - 1;
                memcpy(last_line, scan, ll); last_line[ll] = '\0';
            }
            if (!nl) break;
            scan = nl + 1;
        }

        if (strncmp(low, "run ", 4) == 0) {
            up_agent_stream_text_paced("Inspecting requested command against active Guardrail rules...");
            up_agent_exec_guarded(job, q + 4);
        } else if (strncmp(low, "cd ", 3) == 0) {
            up_agent_stream_text_paced("Changing working directory in the active terminal session...");
            up_agent_exec_guarded(job, q);
        } else if (strstr(low, "rm -rf") || strstr(low, "drop table") || strstr(low, "curl ") || strstr(low, "wget ") || strstr(low, "tail -f")) {
            up_agent_stream_text_paced("Analyzing command safety against context-aware Guardrail...");
            up_agent_exec_guarded(job, q);
        } else if (strstr(low, "split")) {
            int vert = (strstr(low, "v") != NULL || strstr(low, "down") != NULL);
            up_agent_stream_text_paced(vert ? "Opening vertical split pane in current tab..." : "Opening horizontal split pane in current tab...");
            up_split_active_tab(vert, 80, 24);
        } else if (strstr(low, "tab")) {
            up_agent_stream_text_paced("Opening a new terminal tab with your default shell...");
            up_create_tab(g_app.default_shell, 110, 30);
        } else if (strstr(low, "git") || strstr(q, "깃") || strstr(low, "status")) {
            up_agent_stream_text_paced("Reading active pane context and checking repository status...");
            up_agent_exec_guarded(job, "git status --short");
        } else if (strstr(low, "ls") || strstr(low, "dir") || strstr(low, "files") || strstr(q, "파일") || strstr(q, "목록")) {
            up_agent_stream_text_paced("Listing files in the current terminal working directory...");
            up_agent_exec_guarded(job, job->is_windows ? "Get-ChildItem -Name" : "ls -la");
        } else if (strstr(low, "pwd") || strstr(low, "where") || strstr(q, "경로") || strstr(q, "어디") || strstr(q, "디렉")) {
            up_agent_stream_text_paced("Checking current working directory in the active shell...");
            up_agent_exec_guarded(job, "pwd");
        } else if (strstr(low, "history") || strstr(low, "memory") || strstr(q, "기억") || strstr(q, "기록")) {
            char mmsg[1024];
            snprintf(mmsg, sizeof(mmsg), "Ephemeral 5s session memory (%zu bytes):\n%.720s",
                g_app.session_mem_len, g_app.session_mem_len ? g_app.session_mem : "(no recent commands recorded yet)");
            up_agent_stream_text_paced(mmsg);
        } else {
            char reply[1024];
            snprintf(reply, sizeof(reply),
                "Observed terminal line: %s\n"
                "Session memory: %zu bytes (5s time-hinted, local-only).\n"
                "Request: %s\n"
                "Tip: Run `ollama run %s` locally for full open-weight LLM streaming, or try `@ git status`, `@ pwd`, `@ ls`, `@ cd <dir>`, `@ run <cmd>`.",
                last_line, g_app.session_mem_len, q, model);
            up_agent_stream_text_paced(reply);
        }
    }

    snprintf(hdr, sizeof(hdr), "Agent (%s)  %s  [Esc to close]", model,
        used_ollama ? "Ollama Live" : "Local Engine");
    up_agent_lock_ensure();
#if defined(UPKIT_WINDOWS)
    EnterCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_lock(&g_app.agent_lock);
#endif
    snprintf(g_app.agent_hud_title, sizeof(g_app.agent_hud_title), "%s", hdr);
#if defined(UPKIT_WINDOWS)
    LeaveCriticalSection(&g_app.agent_lock);
#else
    pthread_mutex_unlock(&g_app.agent_lock);
#endif
    g_app.agent_streaming = 0;
    g_app.agent_aura_ticks = 30;
    if (g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
}

#if defined(UPKIT_WINDOWS)
static DWORD WINAPI up_agent_worker_thread(LPVOID arg) {
    UpAgentJob* job = (UpAgentJob*)arg;
    if (job) { up_agent_run_job(job); free(job); }
    return 0;
}
#else
static void* up_agent_worker_thread(void* arg) {
    UpAgentJob* job = (UpAgentJob*)arg;
    if (job) { up_agent_run_job(job); free(job); }
    return NULL;
}
#endif

static void up_agent_start_stream(const char* question) {
    if (!question || !question[0]) return;
    UpPane* p = up_active_pane();
    UpAgentJob* job = (UpAgentJob*)calloc(1, sizeof(UpAgentJob));
    if (!job) return;
    snprintf(job->question, sizeof(job->question), "%s", question);
    if (p) {
        job->target_sid = p->sid;
#if defined(UPKIT_WINDOWS)
        EnterCriticalSection(&p->lock);
        up_vt_extract_text(&p->vt, job->screen_snap, sizeof(job->screen_snap));
        LeaveCriticalSection(&p->lock);
        job->is_windows = 1;
#else
        pthread_mutex_lock(&p->lock);
        up_vt_extract_text(&p->vt, job->screen_snap, sizeof(job->screen_snap));
        pthread_mutex_unlock(&p->lock);
        job->is_windows = 0;
#endif
    }
    g_app.agent_cancel_req = 0;
    g_app.agent_operating = 1;
    g_app.agent_streaming = 1;
    g_app.agent_aura_ticks = 0; /* stays glowing smoothly until stream ends */
#if defined(UPKIT_WINDOWS)
    HANDLE ht = CreateThread(NULL, 0, up_agent_worker_thread, job, 0, NULL);
    if (ht) CloseHandle(ht); else { up_agent_run_job(job); free(job); }
#else
    pthread_t th;
    if (pthread_create(&th, NULL, up_agent_worker_thread, job) == 0) pthread_detach(th);
    else { up_agent_run_job(job); free(job); }
#endif
}

/* --- Background Lightweight Local LLM Tab Auto-Namer (1 shared worker thread for all 256 tabs) --- */
static void up_tab_sanitize_title(const char* raw, char* out, size_t cap) {
    if (!out || cap == 0) return;
    out[0] = '\0';
    if (!raw) return;
    while (*raw && (*raw == ' ' || *raw == '\t' || *raw == '"' || *raw == '\'' || *raw == '\n' || *raw == '\r')) raw++;
    size_t j = 0;
    int words = 0, in_word = 0;
    for (size_t i = 0; raw[i] && j + 1 < cap && j < 22; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (c == '\r' || c == '\n' || c == '.' || c == ':' || c == '"' || c == '\'') break;
        if (c == ' ' || c == '\t') {
            if (in_word) {
                words++;
                if (words >= 3) break;
                out[j++] = ' ';
                in_word = 0;
            }
            continue;
        }
        if (c >= 32) {
            out[j++] = (char)c;
            in_word = 1;
        }
    }
    while (j > 0 && out[j - 1] == ' ') j--;
    out[j] = '\0';
}

/* Fast deterministic local summarizer fallback when local LLM is enabled but Ollama daemon is offline/busy */
static void up_tab_summarize_local_fallback(const char* recent_ctx, char* out, size_t cap) {
    out[0] = '\0';
    if (!recent_ctx || !recent_ctx[0]) return;
    /* Inspect newest command line first */
    const char* line = recent_ctx;
    while (*line == ' ' || *line == '\t') line++;
    char tok1[64] = {0}, tok2[64] = {0};
    int k = 0;
    const char* p = line;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && k < 60) tok1[k++] = *p++;
    tok1[k] = '\0';
    while (*p == ' ' || *p == '\t') p++;
    /* Skip flags like -v, --short to find meaningful subcommand/target */
    while (*p == '-') {
        while (*p && *p != ' ' && *p != '\t' && *p != '\n') p++;
        while (*p == ' ' || *p == '\t') p++;
    }
    k = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && k < 60) tok2[k++] = *p++;
    tok2[k] = '\0';

    /* Strip leading path from tok1/tok2 */
    const char* b1 = strrchr(tok1, '/');
    const char* b1w = strrchr(tok1, '\\');
    if (b1w && (!b1 || b1w > b1)) b1 = b1w;
    const char* n1 = b1 ? b1 + 1 : tok1;

    if (strcmp(n1, "cd") == 0 && tok2[0]) {
        const char* b2 = strrchr(tok2, '/');
        const char* b2w = strrchr(tok2, '\\');
        if (b2w && (!b2 || b2w > b2)) b2 = b2w;
        const char* dir = (b2 && b2[1]) ? (b2 + 1) : tok2;
        snprintf(out, cap, "dir %s", dir);
    } else if (strcmp(n1, "git") == 0 && tok2[0]) {
        snprintf(out, cap, "git %s", tok2);
    } else if (strcmp(n1, "docker") == 0 && tok2[0]) {
        snprintf(out, cap, "docker %s", tok2);
    } else if (strcmp(n1, "kubectl") == 0 && tok2[0]) {
        snprintf(out, cap, "k8s %s", tok2);
    } else if ((strcmp(n1, "npm") == 0 || strcmp(n1, "pnpm") == 0 || strcmp(n1, "yarn") == 0 || strcmp(n1, "cargo") == 0 || strcmp(n1, "go") == 0 || strcmp(n1, "up") == 0) && tok2[0]) {
        snprintf(out, cap, "%s %s", n1, tok2);
    } else if ((strcmp(n1, "python") == 0 || strcmp(n1, "python3") == 0 || strcmp(n1, "node") == 0) && tok2[0]) {
        const char* b2 = strrchr(tok2, '/');
        snprintf(out, cap, "%s %s", strcmp(n1, "python3") == 0 ? "py" : n1, (b2 && b2[1]) ? b2 + 1 : tok2);
    } else if (n1[0] && tok2[0]) {
        snprintf(out, cap, "%s %s", n1, tok2);
    } else if (n1[0]) {
        snprintf(out, cap, "%s", n1);
    }
    char clean[64];
    up_tab_sanitize_title(out, clean, sizeof(clean));
    snprintf(out, cap, "%s", clean);
}

/* Short non-streaming query to local Ollama (127.0.0.1:11434) for 1-3 word tab title */
static int up_tab_try_ollama_title(const char* model, const char* recent_ctx, char* out, size_t cap) {
    out[0] = '\0';
#if !defined(UPKIT_WINDOWS)
    char prompt[768], esc[1536], body[2048];
    snprintf(prompt, sizeof(prompt),
        "Name this terminal tab in 1-3 short words (no quotes, no punctuation) based on recent commands: %.360s",
        recent_ctx);
    up_json_escape(prompt, esc, sizeof(esc));
    int blen = snprintf(body, sizeof(body),
        "{\"model\":\"%s\",\"prompt\":\"%s\",\"stream\":false,\"options\":{\"num_predict\":12}}",
        model, esc);
    if (blen <= 0) return 0;

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return 0;
    struct timeval tv;
    tv.tv_sec = 0; tv.tv_usec = 250000;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(11434);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) != 0) { close(fd); return 0; }
    tv.tv_sec = 2; tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    char req[2560];
    int rlen = snprintf(req, sizeof(req),
        "POST /api/generate HTTP/1.1\r\nHost: 127.0.0.1:11434\r\nContent-Type: application/json\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
        blen, body);
    if (send(fd, req, (size_t)rlen, 0) <= 0) { close(fd); return 0; }
    char resp[4096];
    size_t got = 0;
    ssize_t n;
    while (got + 1 < sizeof(resp) && (n = recv(fd, resp + got, sizeof(resp) - 1 - got, 0)) > 0) got += (size_t)n;
    resp[got] = '\0';
    close(fd);

    char raw[128];
    if (up_extract_json_response(resp, raw, sizeof(raw))) {
        up_tab_sanitize_title(raw, out, cap);
        return out[0] != '\0';
    }
    return 0;
#else
    (void)model; (void)recent_ctx; (void)cap;
    return 0;
#endif
}

/* Scan unnamed tabs once and derive concise titles from recent commands when local LLM is installed/enabled */
static int up_tab_namer_run_once(void) {
    if (!g_app.agent_ready) return 0;
    const char* model = g_app.agent_model_id[0] ? g_app.agent_model_id : g_agent_models[0].id;
    int updated = 0;
    int64_t now = up_now_ms();
    for (int wi = 0; wi < UP_MAX_WINDOWS; wi++) {
        UpWindow* w = &g_app.windows[wi];
        if (!w->in_use || !w->tabs) continue;
        for (int ti = 0; ti < w->tab_count; ti++) {
            UpTab* t = &w->tabs[ti];
            if (t->custom_title || w->rename_tab_idx == ti) continue;
            if (t->pane_count <= 0) continue;
            UpPane* p = t->panes[t->active_pane_idx >= 0 && t->active_pane_idx < t->pane_count ? t->active_pane_idx : 0];
            if (!p || p->recent_cmd_count <= 0) continue;
            if (t->last_auto_ms > 0 && (now - t->last_auto_ms) < 2500 && strcmp(t->last_auto_sig, p->recent_cmds[0]) == 0) continue;
            if (strcmp(t->last_auto_sig, p->recent_cmds[0]) == 0) continue;

            char ctx[512] = "";
            for (int k = 0; k < p->recent_cmd_count; k++) {
                if (k > 0) strncat(ctx, " ; ", sizeof(ctx) - strlen(ctx) - 1);
                strncat(ctx, p->recent_cmds[k], sizeof(ctx) - strlen(ctx) - 1);
            }
            char title[64] = {0};
            if (!up_tab_try_ollama_title(model, ctx, title, sizeof(title))) {
                up_tab_summarize_local_fallback(ctx, title, sizeof(title));
            }
            if (title[0]) {
                snprintf(t->title, sizeof(t->title), "%s", title);
                snprintf(t->last_auto_sig, sizeof(t->last_auto_sig), "%s", p->recent_cmds[0]);
                t->auto_titled = 1;
                t->last_auto_ms = now;
                updated++;
            }
        }
    }
    if (updated > 0 && g_app.on_notify) g_app.on_notify(g_app.notify_userdata);
    return updated;
}

#if defined(UPKIT_WINDOWS)
static DWORD WINAPI up_tab_namer_worker(LPVOID arg) {
    (void)arg;
    while (!g_app.tab_namer_stop) {
        if (g_app.agent_ready && g_app.tab_namer_dirty) {
            g_app.tab_namer_dirty = 0;
            up_tab_namer_run_once();
        }
        Sleep(400);
    }
    return 0;
}
#else
static void* up_tab_namer_worker(void* arg) {
    (void)arg;
    while (!g_app.tab_namer_stop) {
        if (g_app.agent_ready && g_app.tab_namer_dirty) {
            g_app.tab_namer_dirty = 0;
            up_tab_namer_run_once();
        }
        usleep(400000);
    }
    return NULL;
}
#endif

static void up_tab_namer_start_worker(void) {
    if (g_app.tab_namer_started) return;
    g_app.tab_namer_stop = 0;
    g_app.tab_namer_started = 1;
#if defined(UPKIT_WINDOWS)
    g_app.tab_namer_thread = CreateThread(NULL, 0, up_tab_namer_worker, NULL, 0, NULL);
#else
    pthread_create(&g_app.tab_namer_thread, NULL, up_tab_namer_worker, NULL);
#endif
}

static void up_tab_namer_stop_worker(void) {
    if (!g_app.tab_namer_started) return;
    g_app.tab_namer_stop = 1;
#if defined(UPKIT_WINDOWS)
    if (g_app.tab_namer_thread) {
        WaitForSingleObject(g_app.tab_namer_thread, 800);
        CloseHandle(g_app.tab_namer_thread);
        g_app.tab_namer_thread = NULL;
    }
#else
    pthread_join(g_app.tab_namer_thread, NULL);
#endif
    g_app.tab_namer_started = 0;
}

static void up_agent_activate_selected(int run_pending) {
    int idx = (g_app.agent_model_sel >= 0 && g_app.agent_model_sel < UP_AGENT_MODEL_COUNT) ? g_app.agent_model_sel : 0;
    snprintf(g_app.agent_model_id, sizeof(g_app.agent_model_id), "%s", g_agent_models[idx].id);
    g_app.agent_ready = 1;
    g_app.agent_consent_open = 0;
    g_app.session_start_ms = up_now_ms();
    g_app.last_time_bucket = -1;
    g_app.tab_namer_dirty = 1;
    up_tab_namer_start_worker();
    if (run_pending && g_app.pending_question[0]) {
        char q[512];
        snprintf(q, sizeof(q), "%s", g_app.pending_question);
        g_app.pending_question[0] = '\0';
        up_agent_start_stream(q);
    } else {
        char msg[256];
        snprintf(msg, sizeof(msg),
            "Local LLM Agent activated (%s, %s).\n"
            "Ephemeral 5s session memory is enabled (local-only, cleared on exit).\n"
            "Use @agent config to review Guardrail & network access rules.",
            g_agent_models[idx].name, g_agent_models[idx].size);
        up_hud_set("Agent Ready", msg);
    }
}

/* =========================================================================
 * Pixel-Exact Procedural Cell Renderer for Box Drawing, Block Elements,
 * Braille Patterns, and Geometric Blocks (zero font-fallback misalignment!)
 * ========================================================================= */
typedef struct {
    int x0, y0, x1, y1; /* 0..1000 normalized cell space */
    int shade_pct;      /* 100 = solid fg; 25/50/75 = blended with bg */
} UpCellRect;

static void up_cell_rect_push(UpCellRect* out, int* n, int max_n, int x0, int y0, int x1, int y1, int shade) {
    if (*n >= max_n) return;
    out[*n].x0 = x0;
    out[*n].y0 = y0;
    out[*n].x1 = x1;
    out[*n].y1 = y1;
    out[*n].shade_pct = shade;
    (*n)++;
}

/* Returns >0 if cp is rendered procedurally (filled into out[0..ret-1]), 0 to use normal font glyph.
 * Note: U+2800 (blank Braille) returns -1 so caller skips font fallback and draws blank cleanly. */
static int up_decode_cell_glyph(uint32_t cp, UpCellRect* out, int max_n) {
    int n = 0;

    /* 1. Unicode Block Elements (U+2580..U+259F): pixel-exact seamless grid */
    if (cp >= 0x2580 && cp <= 0x259F) {
        switch (cp) {
            case 0x2580: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 500, 100); return n; /* ▀ */
            case 0x2581: up_cell_rect_push(out, &n, max_n, 0, 875, 1000, 1000, 100); return n; /* ▁ */
            case 0x2582: up_cell_rect_push(out, &n, max_n, 0, 750, 1000, 1000, 100); return n; /* ▂ */
            case 0x2583: up_cell_rect_push(out, &n, max_n, 0, 625, 1000, 1000, 100); return n; /* ▃ */
            case 0x2584: up_cell_rect_push(out, &n, max_n, 0, 500, 1000, 1000, 100); return n; /* ▄ */
            case 0x2585: up_cell_rect_push(out, &n, max_n, 0, 375, 1000, 1000, 100); return n; /* ▅ */
            case 0x2586: up_cell_rect_push(out, &n, max_n, 0, 250, 1000, 1000, 100); return n; /* ▆ */
            case 0x2587: up_cell_rect_push(out, &n, max_n, 0, 125, 1000, 1000, 100); return n; /* ▇ */
            case 0x2588: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 1000, 100); return n; /* █ */
            case 0x2589: up_cell_rect_push(out, &n, max_n, 0, 0, 875, 1000, 100); return n; /* ▉ */
            case 0x258A: up_cell_rect_push(out, &n, max_n, 0, 0, 750, 1000, 100); return n; /* ▊ */
            case 0x258B: up_cell_rect_push(out, &n, max_n, 0, 0, 625, 1000, 100); return n; /* ▋ */
            case 0x258C: up_cell_rect_push(out, &n, max_n, 0, 0, 500, 1000, 100); return n; /* ▌ */
            case 0x258D: up_cell_rect_push(out, &n, max_n, 0, 0, 375, 1000, 100); return n; /* ▍ */
            case 0x258E: up_cell_rect_push(out, &n, max_n, 0, 0, 250, 1000, 100); return n; /* ▎ */
            case 0x258F: up_cell_rect_push(out, &n, max_n, 0, 0, 125, 1000, 100); return n; /* ▏ */
            case 0x2590: up_cell_rect_push(out, &n, max_n, 500, 0, 1000, 1000, 100); return n; /* ▐ */
            case 0x2591: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 1000, 25); return n; /* ░ */
            case 0x2592: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 1000, 50); return n; /* ▒ */
            case 0x2593: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 1000, 75); return n; /* ▓ */
            case 0x2594: up_cell_rect_push(out, &n, max_n, 0, 0, 1000, 125, 100); return n; /* ▔ */
            case 0x2595: up_cell_rect_push(out, &n, max_n, 875, 0, 1000, 1000, 100); return n; /* ▕ */
            default: {
                /* Quadrant blocks U+2596..U+259F: TL=1, TR=2, BL=4, BR=8 */
                static const uint8_t qmask[10] = { 4, 8, 1, 13, 9, 7, 11, 2, 6, 14 };
                uint8_t m = qmask[cp - 0x2596];
                if (m & 1) up_cell_rect_push(out, &n, max_n, 0, 0, 500, 500, 100);
                if (m & 2) up_cell_rect_push(out, &n, max_n, 500, 0, 1000, 500, 100);
                if (m & 4) up_cell_rect_push(out, &n, max_n, 0, 500, 500, 1000, 100);
                if (m & 8) up_cell_rect_push(out, &n, max_n, 500, 500, 1000, 1000, 100);
                return n;
            }
        }
    }

    /* 2. Unicode Box Drawing (U+2500..U+257F): arms encoded as (up, right, down, left) weights: 0=none,1=light,2=heavy,3=double */
    if (cp >= 0x2500 && cp <= 0x257F) {
        int u = 0, r = 0, d = 0, l = 0;
        switch (cp) {
            case 0x2500: case 0x2504: case 0x2508: case 0x254C: l = r = 1; break; /* ─ */
            case 0x2501: case 0x2505: case 0x2509: case 0x254D: l = r = 2; break; /* ━ */
            case 0x2502: case 0x2506: case 0x250A: case 0x254E: u = d = 1; break; /* │ */
            case 0x2503: case 0x2507: case 0x250B: case 0x254F: u = d = 2; break; /* ┃ */
            case 0x250C: case 0x256D: r = d = 1; break; /* ┌ ╭ */
            case 0x250D: r = 2; d = 1; break;
            case 0x250E: r = 1; d = 2; break;
            case 0x250F: r = d = 2; break; /* ┏ */
            case 0x2510: case 0x256E: l = d = 1; break; /* ┐ ╮ */
            case 0x2511: l = 2; d = 1; break;
            case 0x2512: l = 1; d = 2; break;
            case 0x2513: l = d = 2; break; /* ┓ */
            case 0x2514: case 0x2570: u = r = 1; break; /* └ ╰ */
            case 0x2515: r = 2; u = 1; break;
            case 0x2516: r = 1; u = 2; break;
            case 0x2517: u = r = 2; break; /* ┗ */
            case 0x2518: case 0x256F: u = l = 1; break; /* ┘ ╯ */
            case 0x2519: l = 2; u = 1; break;
            case 0x251A: l = 1; u = 2; break;
            case 0x251B: u = l = 2; break; /* ┛ */
            case 0x251C: u = d = r = 1; break; /* ├ */
            case 0x251D: u = d = 1; r = 2; break;
            case 0x251E: u = 2; d = r = 1; break;
            case 0x251F: d = 2; u = r = 1; break;
            case 0x2520: u = d = 2; r = 1; break;
            case 0x2521: u = r = 2; d = 1; break;
            case 0x2522: d = r = 2; u = 1; break;
            case 0x2523: u = d = r = 2; break; /* ┣ */
            case 0x2524: u = d = l = 1; break; /* ┤ */
            case 0x2525: u = d = 1; l = 2; break;
            case 0x2526: u = 2; d = l = 1; break;
            case 0x2527: d = 2; u = l = 1; break;
            case 0x2528: u = d = 2; l = 1; break;
            case 0x2529: u = l = 2; d = 1; break;
            case 0x252A: d = l = 2; u = 1; break;
            case 0x252B: u = d = l = 2; break; /* ┫ */
            case 0x252C: l = r = d = 1; break; /* ┬ */
            case 0x252D: l = 2; r = d = 1; break;
            case 0x252E: r = 2; l = d = 1; break;
            case 0x252F: l = r = 2; d = 1; break;
            case 0x2530: d = 2; l = r = 1; break;
            case 0x2531: l = d = 2; r = 1; break;
            case 0x2532: r = d = 2; l = 1; break;
            case 0x2533: l = r = d = 2; break; /* ┳ */
            case 0x2534: l = r = u = 1; break; /* ┴ */
            case 0x2535: l = 2; r = u = 1; break;
            case 0x2536: r = 2; l = u = 1; break;
            case 0x2537: l = r = 2; u = 1; break;
            case 0x2538: u = 2; l = r = 1; break;
            case 0x2539: l = u = 2; r = 1; break;
            case 0x253A: r = u = 2; l = 1; break;
            case 0x253B: l = r = u = 2; break; /* ┻ */
            case 0x253C: u = r = d = l = 1; break; /* ┼ */
            case 0x254B: u = r = d = l = 2; break; /* ╋ */
            case 0x2550: l = r = 3; break; /* ═ */
            case 0x2551: u = d = 3; break; /* ║ */
            case 0x2552: r = 3; d = 1; break;
            case 0x2553: r = 1; d = 3; break;
            case 0x2554: r = d = 3; break; /* ╔ */
            case 0x2555: l = 3; d = 1; break;
            case 0x2556: l = 1; d = 3; break;
            case 0x2557: l = d = 3; break; /* ╗ */
            case 0x2558: r = 3; u = 1; break;
            case 0x2559: r = 1; u = 3; break;
            case 0x255A: r = u = 3; break; /* ╚ */
            case 0x255B: l = 3; u = 1; break;
            case 0x255C: l = 1; u = 3; break;
            case 0x255D: l = u = 3; break; /* ╝ */
            case 0x255E: u = d = 1; r = 3; break;
            case 0x255F: u = d = 3; r = 1; break;
            case 0x2560: u = d = r = 3; break; /* ╠ */
            case 0x2561: u = d = 1; l = 3; break;
            case 0x2562: u = d = 3; l = 1; break;
            case 0x2563: u = d = l = 3; break; /* ╣ */
            case 0x2564: l = r = 3; d = 1; break;
            case 0x2565: l = r = 1; d = 3; break;
            case 0x2566: l = r = d = 3; break; /* ╦ */
            case 0x2567: l = r = 3; u = 1; break;
            case 0x2568: l = r = 1; u = 3; break;
            case 0x2569: l = r = u = 3; break; /* ╩ */
            case 0x256A: l = r = 3; u = d = 1; break;
            case 0x256B: l = r = 1; u = d = 3; break;
            case 0x256C: u = r = d = l = 3; break; /* ╬ */
            case 0x2574: l = 1; break;
            case 0x2575: u = 1; break;
            case 0x2576: r = 1; break;
            case 0x2577: d = 1; break;
            case 0x2578: l = 2; break;
            case 0x2579: u = 2; break;
            case 0x257A: r = 2; break;
            case 0x257B: d = 2; break;
            case 0x257C: l = 1; r = 2; break;
            case 0x257D: u = 1; d = 2; break;
            case 0x257E: l = 2; r = 1; break;
            case 0x257F: u = 2; d = 1; break;
            default:
                if (cp >= 0x253D && cp <= 0x254A) { u = r = d = l = 1; break; }
                return 0;
        }
        /* Stroke half-thickness in 0..1000 cell units (light ~1px, heavy ~2px) */
        int hx_l = 440, hx_r = 560; /* light vertical bar x */
        int hy_t = 460, hy_b = 540; /* light horizontal bar y */
        int bhx_l = 380, bhx_r = 620;
        int bhy_t = 420, bhy_b = 580;
        /* Double line offsets */
        int dx0 = 300, dx1 = 420, dx2 = 580, dx3 = 700;
        int dy0 = 360, dy1 = 440, dy2 = 560, dy3 = 640;

        if (u == 1) up_cell_rect_push(out, &n, max_n, hx_l, 0, hx_r, (d || l || r) ? hy_b : 540, 100);
        else if (u == 2) up_cell_rect_push(out, &n, max_n, bhx_l, 0, bhx_r, bhy_b, 100);
        else if (u == 3) {
            up_cell_rect_push(out, &n, max_n, dx0, 0, dx1, (l == 3) ? dy1 : dy3, 100);
            up_cell_rect_push(out, &n, max_n, dx2, 0, dx3, (r == 3) ? dy1 : dy3, 100);
        }
        if (d == 1) up_cell_rect_push(out, &n, max_n, hx_l, hy_t, hx_r, 1000, 100);
        else if (d == 2) up_cell_rect_push(out, &n, max_n, bhx_l, bhy_t, bhx_r, 1000, 100);
        else if (d == 3) {
            up_cell_rect_push(out, &n, max_n, dx0, (l == 3) ? dy2 : dy0, dx1, 1000, 100);
            up_cell_rect_push(out, &n, max_n, dx2, (r == 3) ? dy2 : dy0, dx3, 1000, 100);
        }
        if (l == 1) up_cell_rect_push(out, &n, max_n, 0, hy_t, hx_r, hy_b, 100);
        else if (l == 2) up_cell_rect_push(out, &n, max_n, 0, bhy_t, bhx_r, bhy_b, 100);
        else if (l == 3) {
            up_cell_rect_push(out, &n, max_n, 0, dy0, (u == 3) ? dx1 : dx3, dy1, 100);
            up_cell_rect_push(out, &n, max_n, 0, dy2, (d == 3) ? dx1 : dx3, dy3, 100);
        }
        if (r == 1) up_cell_rect_push(out, &n, max_n, hx_l, hy_t, 1000, hy_b, 100);
        else if (r == 2) up_cell_rect_push(out, &n, max_n, bhx_l, bhy_t, 1000, bhy_b, 100);
        else if (r == 3) {
            up_cell_rect_push(out, &n, max_n, (u == 3) ? dx2 : dx0, dy0, 1000, dy1, 100);
            up_cell_rect_push(out, &n, max_n, (d == 3) ? dx2 : dx0, dy2, 1000, dy3, 100);
        }
        return n;
    }

    /* 3. Unicode Braille Patterns (U+2800..U+28FF): exact 2x4 dot matrix */
    if (cp >= 0x2800 && cp <= 0x28FF) {
        uint32_t bits = cp - 0x2800;
        if (bits == 0) return -1; /* Blank Braille: render nothing cleanly */
        static const uint8_t dot_col[8] = { 0, 0, 0, 1, 1, 1, 0, 1 };
        static const uint8_t dot_row[8] = { 0, 1, 2, 0, 1, 2, 3, 3 };
        for (int b = 0; b < 8; b++) {
            if (bits & (1u << b)) {
                int x0 = dot_col[b] ? 560 : 140;
                int y0 = 60 + dot_row[b] * 235;
                up_cell_rect_push(out, &n, max_n, x0, y0, x0 + 300, y0 + 165, 100);
            }
        }
        return n;
    }

    /* 4. Geometric square/block symbols commonly used in TUI status bars & logos */
    if (cp == 0x25A0) { up_cell_rect_push(out, &n, max_n, 100, 220, 900, 780, 100); return n; } /* ■ */
    if (cp == 0x25AA) { up_cell_rect_push(out, &n, max_n, 250, 340, 750, 660, 100); return n; } /* ▪ */
    if (cp == 0x25AC) { up_cell_rect_push(out, &n, max_n, 50, 340, 950, 660, 100); return n; }  /* ▬ */
    if (cp == 0x25AE) { up_cell_rect_push(out, &n, max_n, 200, 100, 800, 900, 100); return n; } /* ▮ */
    return 0;
}

#endif /* UPKIT_TERM_UX_H */
