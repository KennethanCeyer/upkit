#!/usr/bin/env python3
"""Generate up-style 960x520 2x2 log-scale Light and Dark SVG benchmark charts from benchmarks/results.json."""

import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RESULTS_PATH = ROOT / "benchmarks/results.json"
ASSETS_DIR = ROOT / "docs/assets"

ORDER = ["upkit", "gtk3_c", "sdl2_c", "webkit2gtk_c", "tkinter_py", "pygame_py", "chromium_node"]

PANELS = [
    ("cold_start_ms", "cold start (1f)", "ms"),
    ("redraw_60f_ms", "render 60 frames", "ms"),
    ("peak_rss_mb", "peak memory", "MB"),
    ("footprint_mb", "app + runtime size", "MB"),
]

def format_tick(exp: int) -> str:
    if exp == -2: return "0.01"
    if exp == -1: return "0.1"
    if exp == 0: return "1"
    if exp == 1: return "10"
    if exp == 2: return "100"
    if exp == 3: return "1k"
    if exp == 4: return "10k"
    return f"1e{exp}"

def format_val(val: float, unit: str) -> str:
    if unit == "ms":
        if val >= 1000.0:
            return f"{val / 1000.0:.2f} s"
        return f"{val:.1f} ms"
    if val < 1.0:
        return f"{val:.2f} MB"
    if val < 10.0:
        return f"{val:.2f} MB"
    return f"{val:.1f} MB"

def render_svg(data: dict, theme: str) -> str:
    is_dark = theme == "dark"
    if is_dark:
        card_bg = "#0d1117"
        card_stroke = "#30363d"
        text_main = "#f3f4f6"
        text_muted = "#8b949e"
        grid_color = "#161b22"
        axis_color = "#e5e7eb"
        up_fill = "#f3f4f6"
        up_stroke = "#f3f4f6"
        bar_a = "#161b22"
        bar_b = "#1c2128"
        bar_stroke = "#d1d5db"
    else:
        card_bg = "#ffffff"
        card_stroke = "#e5e7eb"
        text_main = "#111111"
        text_muted = "#6b7280"
        grid_color = "#f3f4f6"
        axis_color = "#111111"
        up_fill = "#111111"
        up_stroke = "#111111"
        bar_a = "#ffffff"
        bar_b = "#f7f7f8"
        bar_stroke = "#1f2937"

    toolkits = data["toolkits"]
    offsets = [(36, 74), (496, 74), (36, 298), (496, 298)]
    axis_x = 82.0
    plot_right = 356.0
    plot_w = plot_right - axis_x

    lines = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="960" height="520" viewBox="0 0 960 520" role="img" aria-label="GUI Toolkit Benchmarks">',
        "  <defs>",
        "    <style>",
        "      @import url('https://fonts.googleapis.com/css2?family=Plus+Jakarta+Sans:wght@400;600;700&amp;display=swap');",
        f"      text {{ font-family: 'Plus Jakarta Sans', 'Gilroy', -apple-system, BlinkMacSystemFont, sans-serif; fill: {text_main}; }}",
        "      .title { font-size: 20px; font-weight: 700; letter-spacing: -0.3px; }",
        f"      .unit {{ font-size: 12px; font-weight: 700; fill: {text_muted}; }}",
        "      .panel { font-size: 13px; font-weight: 700; }",
        f"      .lbl {{ font-size: 11px; font-weight: 400; fill: {text_muted}; }}",
        f"      .lbl-up {{ font-size: 11px; font-weight: 700; fill: {text_main}; }}",
        f"      .val {{ font-size: 10.5px; font-weight: 400; fill: {text_muted}; }}",
        f"      .val-up {{ font-size: 10.5px; font-weight: 700; fill: {text_main}; }}",
        f"      .tick {{ font-size: 10px; font-weight: 400; fill: {text_muted}; }}",
        "    </style>",
        "  </defs>",
        f'  <rect x="1" y="1" width="958" height="518" rx="20" ry="20" fill="{card_bg}" stroke="{card_stroke}" stroke-width="2"/>',
        '  <text x="36" y="46" class="title">GUI Toolkit Benchmarks</text>',
        '  <text x="924" y="44" text-anchor="end" class="unit">lower is better (log scale)</text>',
    ]

    for idx, (metric, panel_title, unit) in enumerate(PANELS):
        ox, oy = offsets[idx]
        vals = [toolkits[k][metric] for k in ORDER if k in toolkits and toolkits[k][metric] > 0]
        min_v = min(vals)
        max_v = max(vals)

        min_exp = int(math.floor(math.log10(min_v)))
        max_exp = int(math.ceil(math.log10(max_v)))
        if max_exp - min_exp < 2:
            max_exp = min_exp + 2
        span_exp = float(max_exp - min_exp)

        lines.append(f'  <g transform="translate({ox},{oy})">')
        lines.append(f'    <text x="0" y="14" class="panel">{panel_title}</text>')

        # Decade gridlines & ticks
        for e in range(min_exp, max_exp + 1):
            frac = (e - min_exp) / span_exp
            gx = axis_x + frac * plot_w
            lines.append(f'    <line x1="{gx:.1f}" y1="26" x2="{gx:.1f}" y2="178.0" stroke="{grid_color}" stroke-width="2"/>')
            lines.append(f'    <text x="{gx:.1f}" y="194.0" text-anchor="middle" class="tick">{format_tick(e)}</text>')

        # Y-axis spine
        lines.append(f'    <line x1="{axis_x:.0f}" y1="26" x2="{axis_x:.0f}" y2="178.0" stroke="{axis_color}" stroke-width="2" stroke-linecap="round"/>')

        for row_i, key in enumerate(ORDER):
            if key not in toolkits:
                continue
            item = toolkits[key]
            val = float(item[metric])
            y_bar = 30.0 + row_i * 21.0
            y_txt = 40.5 + row_i * 21.0

            ratio = (math.log10(max(val, 1e-6)) - min_exp) / span_exp
            ratio = max(0.03, min(0.96, ratio))
            bw = ratio * plot_w

            is_up = key == "upkit"
            lbl_cls = "lbl-up" if is_up else "lbl"
            val_cls = "val-up" if is_up else "val"
            b_fill = up_fill if is_up else (bar_a if row_i % 2 == 0 else bar_b)
            b_stroke = up_stroke if is_up else bar_stroke

            lines.append(f'    <text x="{axis_x - 10:.0f}" y="{y_txt:.1f}" text-anchor="end" class="{lbl_cls}">{item["label"]}</text>')
            lines.append(f'    <rect x="{axis_x:.0f}" y="{y_bar:.1f}" width="{bw:.1f}" height="14.0" rx="4.5" ry="4.5" fill="{b_fill}" stroke="{b_stroke}" stroke-width="2"/>')
            lines.append(f'    <text x="{axis_x + bw + 8:.1f}" y="{y_txt:.1f}" class="{val_cls}">{format_val(val, unit)}</text>')

        lines.append("  </g>")

    lines.append("</svg>")
    return "\n".join(lines) + "\n"

def main():
    data = json.loads(RESULTS_PATH.read_text(encoding="utf-8"))
    for theme in ("dark", "light"):
        svg = render_svg(data, theme)
        out = ASSETS_DIR / f"bench_gui_{theme}.svg"
        out.write_text(svg, encoding="utf-8")
        print(f"Wrote {out} ({len(svg)} bytes)")

if __name__ == "__main__":
    main()
