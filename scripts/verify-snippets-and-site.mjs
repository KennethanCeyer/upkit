#!/usr/bin/env node
/**
 * Automated regression gate for upkit snippets & built website assets:
 * 1. Extracts every ```up code block across README.md, docs/, website docs,
 *    and Layout Studio presets, and verifies each with `up check` / `up test`
 *    plus `up run` for headless `func main()` snippets.
 * 2. Audits website/dist/ for zero unresolved CSS @import directives,
 *    zero broken local asset references, and valid SSR HTML across all routes.
 */
import { execFileSync } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { pathToFileURL } from "node:url";
import { verifyHtmlEntities } from "../website/scripts/verify-html-entities.mjs";

const repoRoot = path.resolve(path.dirname(new URL(import.meta.url).pathname), "..");
const websiteDir = path.join(repoRoot, "website");
const distDir = path.join(websiteDir, "dist");
const ssrDir = path.join(websiteDir, ".ssr");

function walkFiles(dir, extFilter) {
  const out = [];
  if (!fs.existsSync(dir)) return out;
  for (const ent of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, ent.name);
    if (ent.isDirectory()) {
      out.push(...walkFiles(full, extFilter));
    } else if (!extFilter || full.endsWith(extFilter)) {
      out.push(full);
    }
  }
  return out.sort();
}

function decodeHtmlEntities(s) {
  return s
    .replaceAll("&lt;", "<")
    .replaceAll("&gt;", ">")
    .replaceAll("&quot;", '"')
    .replaceAll("&#x27;", "'")
    .replaceAll("&#39;", "'")
    .replaceAll("&amp;", "&");
}

function isHeadlessRunnable(code) {
  if (!/\bfunc\s+main\s*\(/.test(code)) return false;
  // Skip snippets that open an interactive OS window, capture GUI, or require optional JSC FTL lib
  if (/\b(desktopRun|desktopCapture|trayCreate|setWindowIcon|FastJsRuntime)\b/.test(code)) {
    return false;
  }
  return true;
}

async function collectSnippets() {
  const snippets = [];

  // 1. Markdown docs & README
  const mdFiles = [
    path.join(repoRoot, "README.md"),
    ...walkFiles(path.join(repoRoot, "docs"), ".md"),
  ];
  for (const file of mdFiles) {
    const rel = path.relative(repoRoot, file);
    const text = fs.readFileSync(file, "utf8");
    const re = /```up\n([\s\S]*?)```/g;
    let m;
    let idx = 0;
    while ((m = re.exec(text)) !== null) {
      idx++;
      snippets.push({ source: `${rel}#${idx}`, code: m[1].trim() });
    }
  }

  // 2. Website docs & Playground presets (requires website build / .ssr)
  const docsSsrPath = path.join(ssrDir, "data/docs.js");
  if (fs.existsSync(docsSsrPath)) {
    const docsMod = await import(pathToFileURL(docsSsrPath).href);
    for (const ch of docsMod.DOC_CHAPTERS) {
      for (const sec of ch.sections) {
        if (sec.code && (sec.codeLang || "up") === "up") {
          snippets.push({
            source: `website/docs/${ch.slug}#${sec.id}`,
            code: sec.code.trim(),
          });
        }
      }
    }
  }

  const pgSsrPath = path.join(ssrDir, "pages/PlaygroundPage.js");
  if (fs.existsSync(pgSsrPath)) {
    const React = (
      await import(pathToFileURL(path.join(websiteDir, "node_modules/react/index.js")).href)
    ).default;
    const { renderToString } = await import(
      pathToFileURL(path.join(websiteDir, "node_modules/react-dom/server.node.js")).href
    );
    const { PlaygroundPage } = await import(pathToFileURL(pgSsrPath).href);
    for (const preset of ["notes", "palette", "dashboard"]) {
      const html = renderToString(
        React.createElement(PlaygroundPage, { initialPreset: preset, appTheme: "dark" })
      );
      const m = html.match(/<pre class="code-pre"><code>([\s\S]*?)<\/code><\/pre>/);
      if (!m) {
        throw new Error(`Playground preset '${preset}' did not render a code block`);
      }
      const code = decodeHtmlEntities(m[1].replace(/<[^>]+>/g, "")).trim();
      snippets.push({ source: `website/playground#${preset}`, code });
    }
  }

  return snippets;
}

function verifySnippets(snippets) {
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), "upkit-snip-verify-"));
  try {
    fs.writeFileSync(
      path.join(tmpDir, "upkg.toml"),
      `[package]\nname = "upkit-snippet-verify"\nversion = "0.1.0"\n\n[dependencies]\nupkit = "${repoRoot}"\n`,
      "utf8"
    );

    const failures = [];
    let checked = 0;
    let executed = 0;

    for (let i = 0; i < snippets.length; i++) {
      const s = snippets[i];
      const isTest = /\btest\s+"/.test(s.code);
      const filePath = path.join(tmpDir, `snip_${i}.up`);
      fs.writeFileSync(filePath, s.code + "\n", "utf8");

      try {
        if (isTest) {
          execFileSync("up", ["test", "--no-cache", filePath], {
            cwd: tmpDir,
            encoding: "utf8",
            stdio: "pipe",
          });
          executed++;
        } else {
          execFileSync("up", ["check", filePath], {
            cwd: tmpDir,
            encoding: "utf8",
            stdio: "pipe",
          });
          if (isHeadlessRunnable(s.code)) {
            execFileSync("up", ["run", filePath], {
              cwd: tmpDir,
              encoding: "utf8",
              stdio: "pipe",
            });
            executed++;
          }
        }
        checked++;
      } catch (err) {
        const msg = ((err.stdout || "") + "\n" + (err.stderr || "")).trim();
        failures.push({ source: s.source, error: msg.split("\n").slice(0, 8).join("\n") });
      }
    }

    console.log(
      `[snippets] checked=${checked}/${snippets.length}, executed=${executed}, failures=${failures.length}`
    );
    if (failures.length > 0) {
      for (const f of failures) {
        console.error(`FAIL ${f.source}:\n${f.error}\n`);
      }
      return false;
    }
    return true;
  } finally {
    fs.rmSync(tmpDir, { recursive: true, force: true });
  }
}

function verifyBuiltWebsite() {
  if (!fs.existsSync(distDir)) {
    console.error(`[website] dist/ not found at ${distDir}. Run 'cd website && npm run build' first.`);
    return false;
  }

  const errors = [];

  // 1. Check all built CSS files for unresolved @import rules
  const cssFiles = walkFiles(distDir, ".css");
  if (cssFiles.length === 0) {
    errors.push("No built CSS files found in website/dist/");
  }
  for (const cssFile of cssFiles) {
    const content = fs.readFileSync(cssFile, "utf8");
    const imports = content.match(/@import\s+[^;]+;/g) || [];
    if (imports.length > 0) {
      errors.push(
        `Unresolved CSS @import in ${path.relative(repoRoot, cssFile)}: ${imports.join(", ")}`
      );
    }
  }

  // 2. Check all prerendered HTML files for broken local asset references & SSR content
  const htmlFiles = walkFiles(distDir, ".html");
  if (htmlFiles.length === 0) {
    errors.push("No prerendered HTML files found in website/dist/");
  }
  for (const htmlFile of htmlFiles) {
    const relHtml = path.relative(repoRoot, htmlFile);
    const html = fs.readFileSync(htmlFile, "utf8");

    if (html.includes("<!--SSR_OUTLET-->")) {
      errors.push(`Unreplaced <!--SSR_OUTLET--> marker in ${relHtml}`);
    }
    if (!/<title>[^<]+<\/title>/.test(html)) {
      errors.push(`Missing <title> in ${relHtml}`);
    }

    // Verify every local asset referenced in src="/..." or href="/..." (excluding route links)
    const assetRe = /\b(?:src|href)="(\/[^"#?]+)"/g;
    let m;
    while ((m = assetRe.exec(html)) !== null) {
      const urlPath = m[1];
      if (urlPath === "/") continue;
      // Check if it looks like a static asset (has file extension)
      if (/\.[a-zA-Z0-9]+$/.test(urlPath)) {
        const target = path.join(distDir, urlPath.replace(/^\/+/, ""));
        if (!fs.existsSync(target)) {
          errors.push(`Missing static asset '${urlPath}' referenced in ${relHtml}`);
        }
      }
    }
  }

  console.log(
    `[website] verified ${cssFiles.length} CSS file(s) and ${htmlFiles.length} HTML route(s), errors=${errors.length}`
  );
  if (errors.length > 0) {
    for (const e of errors) console.error(`FAIL [website] ${e}`);
    return false;
  }
  return verifyHtmlEntities();
}

async function main() {
  const snippets = await collectSnippets();
  const okSnippets = verifySnippets(snippets);
  const okWebsite = verifyBuiltWebsite();
  if (!okSnippets || !okWebsite) {
    process.exit(1);
  }
  console.log("[verify] ALL snippet and website checks passed.");
}

main().catch((err) => {
  console.error("[verify] fatal:", err);
  process.exit(1);
});
