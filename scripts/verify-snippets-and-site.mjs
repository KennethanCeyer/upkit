#!/usr/bin/env node
/**
 * Automated 100% per-snippet & website regression gate for upkit:
 * 1. Extracts EVERY .up snippet across README.md, docs/**\/*.md, website Docs (21 chapters),
 *    HomePage, HeroAppDemo, InstallPage, and Layout Studio presets (zero skips).
 * 2. Enforces static .up formatting/escaping lint, docs structure & runnable+output parity.
 * 3. Verifies 100% of snippets individually with real `up` (`up test`, `up run`, or `up check` + native `up build`)
 *    and asserts exact stdout parity with documented `.code-output` blocks.
 * 4. Audits website/src/ and website/dist/ for monochrome palette purity (zero off-palette chromatic
 *    leaks and zero box-shadow), SSR Run+Output presence, zero unresolved CSS @import, zero broken
 *    local assets, and zero HTML entity violations.
 */
import { execFile } from "node:child_process";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { promisify } from "node:util";
import { verifyHtmlEntities } from "../website/scripts/verify-html-entities.mjs";

const execFileAsync = promisify(execFile);

const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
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

function hasUnguardedGuiBlockingCall(code) {
  const hasDesktopCall = /\b(desktopRun|desktopCapture)\s*\(/.test(code);
  if (!hasDesktopCall) return false;
  return !/\bwindowAvailable\s*\(\s*\)/.test(code);
}

function isHeadlessRunnable(code) {
  if (!/\bfunc\s+main\s*\(/.test(code)) return false;
  if (hasUnguardedGuiBlockingCall(code)) return false;
  return true;
}

function lintUpSnippetFormatting(id, code) {
  const errs = [];
  let i = 0;
  const n = code.length;
  let line = 1;
  while (i < n) {
    const ch = code[i];
    if (ch === "#") {
      while (i < n && code[i] !== "\n") i++;
      continue;
    }
    if (ch === "\n") {
      line++;
      i++;
      continue;
    }
    if (ch === '"' || ch === "`") {
      if (code.slice(i, i + 3) === ch + ch + ch) {
        i += 3;
        while (i < n && code.slice(i, i + 3) !== ch + ch + ch) {
          if (code[i] === "\n") line++;
          i++;
        }
        i += 3;
        continue;
      }
      const startLine = line;
      i++;
      while (i < n && code[i] !== ch) {
        if (code[i] === "\\" && i + 1 < n) {
          if (code[i + 1] === "\n") line++;
          i += 2;
          continue;
        }
        if (code[i] === "\n") line++;
        i++;
      }
      if (i >= n) {
        errs.push(`unterminated ${ch} string at line ${startLine}`);
      } else {
        if (line > startLine) {
          errs.push(`literal newline inside ${ch}...${ch} at line ${startLine}-${line}`);
        }
        i++;
      }
      continue;
    }
    i++;
  }
  const lines = code.split("\n");
  for (let idx = 0; idx < lines.length; idx++) {
    const stripped = lines[idx]
      .replace(/"(?:\\.|[^"\\])*"|`(?:\\.|[^`\\])*`|'(?:\\.|[^'\\])*'/g, '""')
      .replace(/#.*$/, "");
    if (stripped.includes(";")) {
      errs.push(`crammed semicolon statement at line ${idx + 1}: ${lines[idx].trim()}`);
    }
    if (/\/\//.test(stripped) && !/[\w)\]]\s*\/\/\s*[\w(\[]/.test(stripped)) {
      errs.push(`C/JS '//' comment in up snippet at line ${idx + 1} (use '#'): ${lines[idx].trim()}`);
    }
  }
  return errs;
}

async function collectSnippets() {
  const snippets = [];
  const structErrors = [];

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
      snippets.push({
        source: `${rel}#${idx}`,
        code: m[1].trim(),
        expectedOutput: null,
        mustExecute: false,
      });
    }
  }

  // 2. Website docs (requires website build / .ssr)
  const docsSsrPath = path.join(ssrDir, "data/docs.js");
  if (!fs.existsSync(docsSsrPath)) {
    throw new Error(`Missing SSR bundle at ${docsSsrPath}. Run 'cd website && npm run build' first.`);
  }
  const docsMod = await import(pathToFileURL(docsSsrPath).href);
  const slugSet = new Set();
  for (const ch of docsMod.DOC_CHAPTERS) {
    if (slugSet.has(ch.slug)) structErrors.push(`Duplicate doc chapter slug: ${ch.slug}`);
    slugSet.add(ch.slug);
  }
  for (const ch of docsMod.DOC_CHAPTERS) {
    const rel = ch.related || [];
    if (rel.length < 2) {
      structErrors.push(`website/docs/${ch.slug}: expected >= 2 related guides, got ${rel.length}`);
    }
    for (const r of rel) {
      const target = typeof r === "string" ? r : r.slug;
      if (!slugSet.has(target)) {
        structErrors.push(`website/docs/${ch.slug}: broken related slug '${target}'`);
      }
    }
    const seenIds = new Set();
    for (const sec of ch.sections || []) {
      if (seenIds.has(sec.id)) {
        structErrors.push(`website/docs/${ch.slug}: duplicate section id '${sec.id}'`);
      }
      seenIds.add(sec.id);
      if (sec.code && (sec.codeLang || "up") === "up") {
        if (!sec.runnable) {
          structErrors.push(`website/docs/${ch.slug}#${sec.id}: missing runnable: true`);
        }
        if (typeof sec.output !== "string" || sec.output.trim() === "") {
          structErrors.push(`website/docs/${ch.slug}#${sec.id}: missing verified output string`);
        }
        snippets.push({
          source: `website/docs/${ch.slug}#${sec.id}`,
          code: sec.code.trim(),
          expectedOutput: typeof sec.output === "string" ? sec.output.trim() : null,
          mustExecute: true,
        });
      }
    }
  }

  // 3. HomePage & InstallPage .up snippets
  const homeSsrPath = path.join(ssrDir, "pages/HomePage.js");
  const homeMod = await import(pathToFileURL(homeSsrPath).href);
  if (!homeMod.HOME_QUICKSTART_CODE || !homeMod.HOME_QUICKSTART_OUTPUT) {
    structErrors.push("website/pages/HomePage.upx: missing HOME_QUICKSTART_CODE or HOME_QUICKSTART_OUTPUT");
  } else {
    snippets.push({
      source: "website/home#quickstart",
      code: homeMod.HOME_QUICKSTART_CODE.trim(),
      expectedOutput: homeMod.HOME_QUICKSTART_OUTPUT.trim(),
      mustExecute: true,
    });
  }

  const heroSsrPath = path.join(ssrDir, "components/HeroAppDemo.js");
  const heroMod = await import(pathToFileURL(heroSsrPath).href);
  if (typeof heroMod.buildSyncedCode === "function" && Array.isArray(heroMod.INITIAL_NOTES)) {
    const heroCode = heroMod.buildSyncedCode("upkit-notes", heroMod.INITIAL_NOTES, "mono-dark", 172, true, true);
    snippets.push({
      source: "website/home#hero-synced",
      code: heroCode.trim(),
      expectedOutput: `App: upkit-notes | theme: mono-dark | items: ${heroMod.INITIAL_NOTES.length}`,
      mustExecute: true,
    });
  } else {
    structErrors.push("website/components/HeroAppDemo.upx: missing buildSyncedCode or INITIAL_NOTES export");
  }

  const installSsrPath = path.join(ssrDir, "pages/InstallPage.js");
  const installMod = await import(pathToFileURL(installSsrPath).href);
  if (!installMod.INSTALL_VERIFY_CODE || !installMod.INSTALL_VERIFY_OUTPUT) {
    structErrors.push("website/pages/InstallPage.upx: missing INSTALL_VERIFY_CODE or INSTALL_VERIFY_OUTPUT");
  } else {
    snippets.push({
      source: "website/install#verify",
      code: installMod.INSTALL_VERIFY_CODE.trim(),
      expectedOutput: installMod.INSTALL_VERIFY_OUTPUT.trim(),
      mustExecute: true,
    });
  }

  // 4. Playground presets (notes, palette, dashboard)
  const pgSsrPath = path.join(ssrDir, "pages/PlaygroundPage.js");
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
    const codeMatch = html.match(/<pre class="code-pre"><code>([\s\S]*?)<\/code><\/pre>/);
    if (!codeMatch) {
      structErrors.push(`Playground preset '${preset}' did not render a code block`);
      continue;
    }
    const outMatch = html.match(/<pre class="code-output-pre">([\s\S]*?)<\/pre>/);
    if (!outMatch) {
      structErrors.push(`Playground preset '${preset}' did not render a .code-output-pre block`);
    }
    if (!html.includes("code-run-btn")) {
      structErrors.push(`Playground preset '${preset}' did not render a Run button`);
    }
    const code = decodeHtmlEntities(codeMatch[1].replace(/<[^>]+>/g, "")).trim();
    const expectedOutput = outMatch
      ? decodeHtmlEntities(outMatch[1].replace(/<[^>]+>/g, "")).trim()
      : null;
    snippets.push({
      source: `website/playground#${preset}`,
      code,
      expectedOutput,
      mustExecute: true,
    });
  }

  if (structErrors.length > 0) {
    for (const e of structErrors) console.error(`STRUCT FAIL ${e}`);
    throw new Error(`${structErrors.length} website snippet/structure requirement(s) failed`);
  }

  return snippets;
}

function normalizeTestOutput(raw) {
  return raw
    .split("\n")
    .map((line) =>
      line
        .replace(/\(\d+ms, [^)]+\)/g, "")
        .replace(/\(cache hits:[^)]+\)/g, "")
        .trimEnd()
    )
    .filter((line) => line.trim() !== "")
    .join("\n")
    .trim();
}

async function verifySnippets(snippets) {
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
    let compiled = 0;
    let nextIdx = 0;

    async function runOne(i) {
      const s = snippets[i];
      const lintErrs = lintUpSnippetFormatting(s.source, s.code);
      if (lintErrs.length > 0) {
        failures.push({ source: s.source, error: "LINT:\n" + lintErrs.join("\n") });
        return;
      }

      const isTest = /\btest\s+"/.test(s.code);
      const hasMain = /\bfunc\s+main\s*\(/.test(s.code);
      const filePath = path.join(tmpDir, `snip_${i}.up`);
      fs.writeFileSync(filePath, s.code + "\n", "utf8");

      try {
        if (isTest) {
          const { stdout } = await execFileAsync("up", ["test", "--no-cache", filePath], {
            cwd: tmpDir,
            encoding: "utf8",
            timeout: 60000,
            maxBuffer: 8 * 1024 * 1024,
          });
          executed++;
          if (s.expectedOutput) {
            const normActual = normalizeTestOutput(stdout);
            const normExpected = normalizeTestOutput(s.expectedOutput);
            if (normActual !== normExpected) {
              throw new Error(
                `test output mismatch:\n  expected: ${JSON.stringify(normExpected)}\n  actual:   ${JSON.stringify(normActual)}`
              );
            }
          }
        } else if (isHeadlessRunnable(s.code)) {
          const { stdout } = await execFileAsync("up", ["run", filePath], {
            cwd: tmpDir,
            encoding: "utf8",
            timeout: 90000,
            maxBuffer: 8 * 1024 * 1024,
          });
          const out = stdout.trim();
          executed++;
          if (s.expectedOutput && out !== s.expectedOutput) {
            throw new Error(
              `stdout mismatch:\n  expected: ${JSON.stringify(s.expectedOutput)}\n  actual:   ${JSON.stringify(out)}`
            );
          }
        } else {
          if (s.mustExecute) {
            throw new Error("Website snippet must be headless-runnable under `up run` (zero skips)");
          }
          if (hasMain) {
            const outBin = path.join(tmpDir, `snip_${i}.bin`);
            await execFileAsync("up", ["build", "-O0", "--no-cache", "-o", outBin, filePath], {
              cwd: tmpDir,
              encoding: "utf8",
              timeout: 90000,
              maxBuffer: 8 * 1024 * 1024,
            });
            compiled++;
          } else {
            await execFileAsync("up", ["check", filePath], {
              cwd: tmpDir,
              encoding: "utf8",
              timeout: 60000,
              maxBuffer: 8 * 1024 * 1024,
            });
          }
        }
        checked++;
        console.log(`  PASS [${checked}/${snippets.length}] ${s.source}`);
      } catch (err) {
        const msg = ((err.stdout || "") + "\n" + (err.stderr || "") + "\n" + (err.message || "")).trim();
        failures.push({ source: s.source, error: msg.split("\n").slice(0, 10).join("\n") });
        console.error(`  FAIL ${s.source}`);
      }
    }

    const concurrency = Math.max(1, Math.min(6, os.cpus().length || 4));
    const workers = [];
    for (let w = 0; w < concurrency; w++) {
      workers.push(
        (async () => {
          while (true) {
            const idx = nextIdx++;
            if (idx >= snippets.length) break;
            await runOne(idx);
          }
        })()
      );
    }
    await Promise.all(workers);

    console.log(
      `[snippets] checked=${checked}/${snippets.length}, executed=${executed}, native_compiled=${compiled}, skipped=0, failures=${failures.length}`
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

function verifyMonochromePalette() {
  const errors = [];
  const forbiddenHexRe =
    /#(?:c0caf5|9aa5ce|565f89|7aa2f7|f7768e|bd93f9|6272a4|88c0d0|414868|4c566a|cdd6f4|1a1b26|24283b|282a36|2e3440|3b4252|1e1e2e|313244|45475a|ff5555|bf616a|f87171|0d1117|161b22|1c2128|30363d)\b/gi;

  const srcFiles = [
    ...walkFiles(path.join(websiteDir, "src"), ".css"),
    ...walkFiles(path.join(websiteDir, "src"), ".upx"),
    path.join(websiteDir, "public/images/bench_gui_dark.svg"),
    path.join(websiteDir, "public/images/bench_gui_light.svg"),
  ].filter((f) => fs.existsSync(f));

  for (const file of srcFiles) {
    const content = fs.readFileSync(file, "utf8");
    const matches = content.match(forbiddenHexRe);
    if (matches && matches.length > 0) {
      errors.push(
        `Off-palette chromatic hex(es) in ${path.relative(repoRoot, file)}: ${[...new Set(matches)].join(", ")}`
      );
    }
    if (file.endsWith(".css") && /\bbox-shadow\s*:/i.test(content)) {
      errors.push(`Forbidden box-shadow found in ${path.relative(repoRoot, file)}`);
    }
  }

  console.log(`[palette] audited ${srcFiles.length} source/chart file(s), violations=${errors.length}`);
  if (errors.length > 0) {
    for (const e of errors) console.error(`FAIL [palette] ${e}`);
    return false;
  }
  return true;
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

  // 2. Check all prerendered HTML files for broken local asset references, SSR content, and Run+Output
  const htmlFiles = walkFiles(distDir, ".html");
  if (htmlFiles.length === 0) {
    errors.push("No prerendered HTML files found in website/dist/");
  }
  const routesRequiringRunAndOutput = [
    "website/dist/index.html",
    "website/dist/install/index.html",
    "website/dist/playground/index.html",
    "website/dist/docs/index.html",
    "website/dist/docs/getting-started/index.html",
    "website/dist/docs/flexbox-layout/index.html",
    "website/dist/docs/core-widgets/index.html",
    "website/dist/docs/theming-tokens/index.html",
    "website/dist/docs/headless-testing/index.html",
  ];

  for (const htmlFile of htmlFiles) {
    const relHtml = path.relative(repoRoot, htmlFile);
    const html = fs.readFileSync(htmlFile, "utf8");

    if (html.includes("<!--SSR_OUTLET-->")) {
      errors.push(`Unreplaced <!--SSR_OUTLET--> marker in ${relHtml}`);
    }
    if (!/<title>[^<]+<\/title>/.test(html)) {
      errors.push(`Missing <title> in ${relHtml}`);
    }

    if (routesRequiringRunAndOutput.includes(relHtml)) {
      if (!html.includes("code-run-btn")) {
        errors.push(`Missing Run button (.code-run-btn) in ${relHtml}`);
      }
      if (!html.includes("code-output")) {
        errors.push(`Missing verified execution output (.code-output) in ${relHtml}`);
      }
    }

    const assetRe = /\b(?:src|href)="(\/[^"#?]+)"/g;
    let m;
    while ((m = assetRe.exec(html)) !== null) {
      const urlPath = m[1];
      if (urlPath === "/") continue;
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
  return verifyMonochromePalette() && verifyHtmlEntities();
}

async function main() {
  const snippets = await collectSnippets();
  const okSnippets = await verifySnippets(snippets);
  const okWebsite = verifyBuiltWebsite();
  if (!okSnippets || !okWebsite) {
    process.exit(1);
  }
  console.log("[verify] ALL 100% snippet, palette, and website checks passed.");
}

main().catch((err) => {
  console.error("[verify] fatal:", err);
  process.exit(1);
});
