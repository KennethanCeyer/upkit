#!/usr/bin/env node
/**
 * Single Canonical Brand Asset Generator for upkit.
 *
 * Generates ALL 4 brand surfaces from one canonical pictorial emblem geometry
 * (native split-pane desktop window) and one Roboto Mono half-block wordmark
 * so they never drift apart:
 *   1. README Light & Dark SVG logos: docs/assets/logo_light.svg, docs/assets/logo_dark.svg
 *   2. Website Header emblem component: website/src/components/UpkitMark.upx
 *   3. Adaptive Favicon & Touch Icons: website/public/favicon.svg, website/public/favicon-32x32.png, website/public/apple-touch-icon.png
 *   4. Open Graph / Twitter Card image (1200x630): website/public/og-image.png
 *
 * Usage:
 *   node scripts/gen-brand-assets.mjs
 */

import fs from "node:fs";
import path from "node:path";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const repoRoot = path.resolve(__dirname, "..");

// ---------------------------------------------------------------------------
// 1. Canonical Brand Specification (Single Source of Truth)
// ---------------------------------------------------------------------------

const PALETTE = {
  light: {
    bg: "#ffffff",
    primary: "#0a0a0a",
    secondary: "#6e6e6e",
    hairline: "#e5e5e5",
  },
  dark: {
    bg: "#000000",
    primary: "#ffffff",
    secondary: "#8c8c8c",
    hairline: "#262626",
  },
};

// Canonical 24x24 pictorial emblem: native split-pane desktop window.
// Primary ink: outer window frame + titlebar divider.
// Secondary ink: sidebar split divider + minimal workspace content lines.
const EMBLEM = {
  viewBox: "0 0 24 24",
  strokeWidthPrimary: "2",
  strokeWidthSecondary: "1.8",
  primaryRects: [
    { x: "2.5", y: "3.5", width: "19", height: "17", rx: "2.5" },
  ],
  primaryPaths: [
    { d: "M2.5 8.5H21.5" },
  ],
  secondaryPaths: [
    { d: "M9 8.5V20.5", linecap: null },
    { d: "M12.25 12.5H18.25", linecap: "round" },
    { d: "M12.25 16.25H16", linecap: "round" },
  ],
};

// Canonical 6-row half-block wordmark for "UPKIT" (37 cols, Roboto Mono).
const WORDMARK_ROWS = [
  "██   ██  ██████▄  ██   ██  ██  ██████",
  "██   ██  ██   ██  ██  ██   ██    ██  ",
  "██   ██  ██████▀  ████▀    ██    ██  ",
  "██   ██  ██       ████▄    ██    ██  ",
  "██   ██  ██       ██  ██   ██    ██  ",
  " ▀███▀   ██       ██   ██  ██    ██  ",
];

const OG_SUMMARY = "Cross-platform native GUI toolkit in up for Linux, Windows, and macOS.";
const SITE_HOST = "upkit.uplang.dev";

// ---------------------------------------------------------------------------
// 2. SVG & Component Builders
// ---------------------------------------------------------------------------

function renderEmblemGroup(primaryStroke, secondaryStroke, transform, extraStrokeScale = 1) {
  const swP = (Number(EMBLEM.strokeWidthPrimary) * extraStrokeScale).toFixed(2).replace(/\.?0+$/, "");
  const swS = (Number(EMBLEM.strokeWidthSecondary) * extraStrokeScale).toFixed(2).replace(/\.?0+$/, "");
  const lines = [];
  lines.push(`  <g transform="${transform}" fill="none">`);
  for (const r of EMBLEM.primaryRects) {
    lines.push(
      `    <rect x="${r.x}" y="${r.y}" width="${r.width}" height="${r.height}" rx="${r.rx}" stroke="${primaryStroke}" stroke-width="${swP}" />`
    );
  }
  for (const item of EMBLEM.primaryPaths) {
    lines.push(
      `    <path d="${item.d}" stroke="${primaryStroke}" stroke-width="${swS}" />`
    );
  }
  for (const item of EMBLEM.secondaryPaths) {
    const lc = item.linecap ? ` stroke-linecap="${item.linecap}"` : "";
    lines.push(
      `    <path d="${item.d}" stroke="${secondaryStroke}" stroke-width="${swS}"${lc} />`
    );
  }
  lines.push(`  </g>`);
  return lines.join("\n");
}

function buildReadmeLogoSvg(theme) {
  const c = PALETTE[theme];
  const width = 508;
  const height = 132;
  const fontSize = 15;
  const lineHeight = 14.625; // 0.975 * fontSize for seamless half-block fusion
  const startY = 34.5;
  const wordmarkX = 144;

  const textLines = WORDMARK_ROWS.map((row, idx) => {
    const y = (startY + idx * lineHeight).toFixed(3).replace(/\.?0+$/, "");
    return `  <text x="${wordmarkX}" y="${y}" class="g" fill="${c.primary}" xml:space="preserve">${row}</text>`;
  }).join("\n");

  // Emblem scaled 3.8x (91.2px) and vertically centered: (132 - 91.2) / 2 = 20.4
  const emblemGroup = renderEmblemGroup(c.primary, c.secondary, "translate(28 20.4) scale(3.8)");

  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${width} ${height}" width="${width}" height="${height}" role="img" aria-label="upkit logo">
  <style>
    @import url('https://fonts.googleapis.com/css2?family=Roboto+Mono:wght@400;500;700&amp;display=swap');
    .g { font-family: 'Roboto Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; font-size: ${fontSize}px; font-weight: 500; white-space: pre; }
  </style>
  <rect width="${width}" height="${height}" fill="${c.bg}" />
${emblemGroup}
${textLines}
</svg>
`;
}

function buildFaviconSvg() {
  const primaryRects = EMBLEM.primaryRects
    .map(
      (r) =>
        `  <rect class="p" x="${r.x}" y="${r.y}" width="${r.width}" height="${r.height}" rx="${r.rx}" stroke-width="${EMBLEM.strokeWidthPrimary}" />`
    )
    .join("\n");
  const primaryPaths = EMBLEM.primaryPaths
    .map(
      (item) =>
        `  <path class="p" d="${item.d}" stroke-width="${EMBLEM.strokeWidthSecondary}" />`
    )
    .join("\n");
  const secondaryPaths = EMBLEM.secondaryPaths
    .map((item) => {
      const lc = item.linecap ? ` stroke-linecap="${item.linecap}"` : "";
      return `  <path class="s" d="${item.d}" stroke-width="${EMBLEM.strokeWidthSecondary}"${lc} />`;
    })
    .join("\n");

  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${EMBLEM.viewBox}" fill="none" role="img" aria-label="upkit">
  <style>
    .p { stroke: ${PALETTE.light.primary}; }
    .s { stroke: ${PALETTE.light.secondary}; }
    @media (prefers-color-scheme: dark) {
      .p { stroke: ${PALETTE.dark.primary}; }
      .s { stroke: ${PALETTE.dark.secondary}; }
    }
  </style>
${primaryRects}
${primaryPaths}
${secondaryPaths}
</svg>
`;
}

function buildUpkitMarkUpx() {
  const primaryRects = EMBLEM.primaryRects
    .map(
      (r) =>
        `        <rect x="${r.x}" y="${r.y}" width="${r.width}" height="${r.height}" rx="${r.rx}" stroke="currentColor" strokeWidth="${EMBLEM.strokeWidthPrimary}" />`
    )
    .join("\n");
  const primaryPaths = EMBLEM.primaryPaths
    .map(
      (item) =>
        `        <path d="${item.d}" stroke="currentColor" strokeWidth="${EMBLEM.strokeWidthSecondary}" />`
    )
    .join("\n");
  const secondaryPaths = EMBLEM.secondaryPaths
    .map((item) => {
      const lc = item.linecap ? ` strokeLinecap="${item.linecap}"` : "";
      return `        <path d="${item.d}" stroke="var(--text-tertiary)" strokeWidth="${EMBLEM.strokeWidthSecondary}"${lc} />`;
    })
    .join("\n");

  return `// Auto-generated by scripts/gen-brand-assets.mjs from the canonical upkit emblem geometry.
export func UpkitMark() {
    return <svg viewBox="${EMBLEM.viewBox}" width="24" height="24" fill="none" aria-hidden="true">
${primaryRects}
${primaryPaths}
${secondaryPaths}
    </svg>
}
`;
}

function buildSquareIconHtml(size) {
  const c = PALETTE.dark;
  const target = size * 0.68;
  const scale = Number((target / 24).toFixed(5));
  const offset = Number(((size - 24 * scale) / 2).toFixed(2));
  const emblemGroup = renderEmblemGroup(c.primary, c.secondary, `translate(${offset} ${offset}) scale(${scale})`);
  return `<!doctype html>
<html>
<head>
<meta charset="utf-8" />
<style>
  * { margin: 0; padding: 0; box-sizing: border-box; }
  html, body { width: ${size}px; height: ${size}px; background: ${c.bg}; overflow: hidden; }
</style>
</head>
<body>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ${size} ${size}" width="${size}" height="${size}">
  <rect width="${size}" height="${size}" fill="${c.bg}" />
${emblemGroup}
</svg>
</body>
</html>`;
}

function buildOgImageHtml() {
  const c = PALETTE.dark;
  const fontSize = 26;
  const lineHeight = 25.35; // 0.975 * 26
  const startY = 226;
  const wordmarkX = 288;

  const textLines = WORDMARK_ROWS.map((row, idx) => {
    const y = (startY + idx * lineHeight).toFixed(2).replace(/\.?0+$/, "");
    return `  <text x="${wordmarkX}" y="${y}" class="wm" fill="${c.primary}" xml:space="preserve">${row}</text>`;
  }).join("\n");

  // Emblem scaled 6.0x (144px) aligned with the 6-row wordmark block (y ~ 204..348)
  const emblemGroup = renderEmblemGroup(c.primary, c.secondary, "translate(104 204) scale(6.0)");

  return `<!doctype html>
<html>
<head>
<meta charset="utf-8" />
<link rel="preconnect" href="https://fonts.googleapis.com" />
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin />
<link href="https://fonts.googleapis.com/css2?family=Plus+Jakarta+Sans:wght@400;500;600&family=Roboto+Mono:wght@400;500;700&display=swap" rel="stylesheet" />
<style>
  * { margin: 0; padding: 0; box-sizing: border-box; }
  html, body { width: 1200px; height: 630px; background: ${c.bg}; overflow: hidden; }
  .wm { font-family: 'Roboto Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; font-size: ${fontSize}px; font-weight: 500; white-space: pre; }
  .summary { font-family: 'Plus Jakarta Sans', -apple-system, BlinkMacSystemFont, sans-serif; font-size: 26px; font-weight: 400; letter-spacing: -0.015em; }
  .meta { font-family: 'Roboto Mono', ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; font-size: 18px; font-weight: 400; }
</style>
</head>
<body>
<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1200 630" width="1200" height="630">
  <rect width="1200" height="630" fill="${c.bg}" />
${emblemGroup}
${textLines}
  <text x="108" y="424" class="summary" fill="${c.secondary}">${OG_SUMMARY}</text>
  <line x1="108" y1="518" x2="1092" y2="518" stroke="${c.hairline}" stroke-width="1" />
  <text x="108" y="558" class="meta" fill="${c.primary}">${SITE_HOST}</text>
  <text x="1092" y="558" class="meta" fill="${c.secondary}" text-anchor="end">Apache-2.0</text>
</svg>
</body>
</html>`;
}

// ---------------------------------------------------------------------------
// 3. Playwright Loader & PNG Renderer
// ---------------------------------------------------------------------------

async function loadPlaywright() {
  const candidates = [
    "playwright",
    "playwright-core",
    "/tmp/pw-runner/node_modules/playwright/index.js",
    "/tmp/pw-runner/node_modules/playwright-core/index.js",
  ];
  const req = createRequire(import.meta.url);
  for (const mod of candidates) {
    try {
      return req(mod);
    } catch {
      // try next candidate
    }
  }
  throw new Error(
    "Playwright not found. Install playwright or set NODE_PATH to a Playwright installation."
  );
}

async function renderPng(browser, html, width, height, outPath) {
  const page = await browser.newPage({ viewport: { width, height }, deviceScaleFactor: 1 });
  await page.setContent(html, { waitUntil: "networkidle" });
  await page.evaluate(() => document.fonts.ready);
  await page.screenshot({ path: outPath, type: "png" });
  await page.close();
}

// ---------------------------------------------------------------------------
// 4. Main
// ---------------------------------------------------------------------------

async function main() {
  const outputs = {
    logoLight: path.join(repoRoot, "docs", "assets", "logo_light.svg"),
    logoDark: path.join(repoRoot, "docs", "assets", "logo_dark.svg"),
    upkitMark: path.join(repoRoot, "website", "src", "components", "UpkitMark.upx"),
    faviconSvg: path.join(repoRoot, "website", "public", "favicon.svg"),
    favicon32: path.join(repoRoot, "website", "public", "favicon-32x32.png"),
    appleTouchIcon: path.join(repoRoot, "website", "public", "apple-touch-icon.png"),
    ogImage: path.join(repoRoot, "website", "public", "og-image.png"),
  };

  for (const filePath of Object.values(outputs)) {
    fs.mkdirSync(path.dirname(filePath), { recursive: true });
  }

  fs.writeFileSync(outputs.logoLight, buildReadmeLogoSvg("light"), "utf8");
  fs.writeFileSync(outputs.logoDark, buildReadmeLogoSvg("dark"), "utf8");
  fs.writeFileSync(outputs.upkitMark, buildUpkitMarkUpx(), "utf8");
  fs.writeFileSync(outputs.faviconSvg, buildFaviconSvg(), "utf8");

  console.log("[brand] wrote SVG and UPX assets:");
  console.log("  -", path.relative(repoRoot, outputs.logoLight));
  console.log("  -", path.relative(repoRoot, outputs.logoDark));
  console.log("  -", path.relative(repoRoot, outputs.upkitMark));
  console.log("  -", path.relative(repoRoot, outputs.faviconSvg));

  const pw = await loadPlaywright();
  const browser = await pw.chromium.launch({ headless: true });
  try {
    await renderPng(browser, buildSquareIconHtml(32), 32, 32, outputs.favicon32);
    await renderPng(browser, buildSquareIconHtml(180), 180, 180, outputs.appleTouchIcon);
    await renderPng(browser, buildOgImageHtml(), 1200, 630, outputs.ogImage);
  } finally {
    await browser.close();
  }

  console.log("[brand] rendered PNG assets:");
  console.log("  -", path.relative(repoRoot, outputs.favicon32));
  console.log("  -", path.relative(repoRoot, outputs.appleTouchIcon));
  console.log("  -", path.relative(repoRoot, outputs.ogImage));
}

main().catch((err) => {
  console.error("[brand] fatal:", err);
  process.exit(1);
});
