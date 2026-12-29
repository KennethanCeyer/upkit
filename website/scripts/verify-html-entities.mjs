#!/usr/bin/env node
/**
 * Build-time HTML entity verification guard for upkit website:
 * Ensures zero literal or double-escaped HTML entities across:
 *   1. Source .upx files (website/src/**\/*.upx)
 *   2. Built client & SSR JS bundles (website/dist/**\/*.js, website/.ssr/**\/*.js)
 *   3. Built prerendered HTML files (website/dist/**\/*.html) — zero double-escaped
 *      entities, zero literal entities in JSON-LD scripts, and zero residual entities
 *      after single HTML decoding of visible text nodes.
 */
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const websiteDir = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const srcDir = path.join(websiteDir, "src");
const distDir = path.join(websiteDir, "dist");
const ssrDir = path.join(websiteDir, ".ssr");

const NAMED_OR_NUM_ENTITY_RE =
  /&(?:amp|lt|gt|quot|apos|nbsp|mdash|ndash|rarr|larr|uarr|darr|times|divide|plusmn|copy|reg|trade|bull|hellip|middot|lsquo|rsquo|ldquo|rdquo|laquo|raquo|#[0-9]{2,6}|#x[0-9a-fA-F]{2,6});/g;

const DOUBLE_ESCAPED_ENTITY_RE =
  /&amp;(?:amp|lt|gt|quot|apos|nbsp|mdash|ndash|rarr|larr|uarr|darr|times|divide|plusmn|copy|reg|trade|bull|hellip|middot|lsquo|rsquo|ldquo|rdquo|laquo|raquo|#[0-9]{2,6}|#x[0-9a-fA-F]{2,6});/g;

function walkFiles(dir, ext) {
  const out = [];
  if (!fs.existsSync(dir)) return out;
  for (const ent of fs.readdirSync(dir, { withFileTypes: true })) {
    const full = path.join(dir, ent.name);
    if (ent.isDirectory()) {
      out.push(...walkFiles(full, ext));
    } else if (!ext || full.endsWith(ext)) {
      out.push(full);
    }
  }
  return out.sort();
}

function lineColOf(text, index) {
  const prefix = text.slice(0, index);
  const lines = prefix.split("\n");
  return `${lines.length}:${lines[lines.length - 1].length + 1}`;
}

function snippetOf(text, index, len) {
  const start = Math.max(0, index - 28);
  const end = Math.min(text.length, index + len + 28);
  return text.slice(start, end).replace(/\s+/g, " ").trim();
}

function decodeHtmlOnce(str) {
  return str
    .replaceAll("&lt;", "<")
    .replaceAll("&gt;", ">")
    .replaceAll("&quot;", '"')
    .replaceAll("&#x27;", "'")
    .replaceAll("&#39;", "'")
    .replaceAll("&apos;", "'")
    .replaceAll("&amp;", "&");
}

function auditFilesRegex(files, regex, kind, violations) {
  for (const file of files) {
    const rel = path.relative(websiteDir, file);
    const content = fs.readFileSync(file, "utf8");
    regex.lastIndex = 0;
    let m;
    while ((m = regex.exec(content)) !== null) {
      violations.push({
        kind,
        file: rel,
        loc: lineColOf(content, m.index),
        match: m[0],
        snippet: snippetOf(content, m.index, m[0].length),
      });
      if (violations.length >= 50) return;
    }
  }
}

function auditHtmlFiles(htmlFiles, violations) {
  for (const file of htmlFiles) {
    const rel = path.relative(websiteDir, file);
    const html = fs.readFileSync(file, "utf8");

    // 1. Check raw HTML for any double-escaped entity (&amp;amp;, &amp;lt;, &amp;#x27;, etc.)
    DOUBLE_ESCAPED_ENTITY_RE.lastIndex = 0;
    let m;
    while ((m = DOUBLE_ESCAPED_ENTITY_RE.exec(html)) !== null) {
      violations.push({
        kind: "html-double-escaped",
        file: rel,
        loc: lineColOf(html, m.index),
        match: m[0],
        snippet: snippetOf(html, m.index, m[0].length),
      });
    }

    // 2. Check JSON-LD script blocks for raw HTML entities
    const jsonLdRe = /<script\s+type="application\/ld\+json">([\s\S]*?)<\/script>/gi;
    while ((m = jsonLdRe.exec(html)) !== null) {
      const body = m[1];
      NAMED_OR_NUM_ENTITY_RE.lastIndex = 0;
      let em;
      while ((em = NAMED_OR_NUM_ENTITY_RE.exec(body)) !== null) {
        violations.push({
          kind: "html-jsonld-entity",
          file: rel,
          loc: lineColOf(html, m.index + em.index),
          match: em[0],
          snippet: snippetOf(body, em.index, em[0].length),
        });
      }
    }

    // 3. Check decoded visible text nodes for any residual HTML entity
    const withoutScripts = html
      .replace(/<script\b[^>]*>[\s\S]*?<\/script>/gi, " ")
      .replace(/<style\b[^>]*>[\s\S]*?<\/style>/gi, " ");
    const textOnly = withoutScripts.replace(/<[^>]+>/g, " ");
    const decodedText = decodeHtmlOnce(textOnly);
    NAMED_OR_NUM_ENTITY_RE.lastIndex = 0;
    while ((m = NAMED_OR_NUM_ENTITY_RE.exec(decodedText)) !== null) {
      violations.push({
        kind: "html-visible-entity",
        file: rel,
        loc: "text",
        match: m[0],
        snippet: snippetOf(decodedText, m.index, m[0].length),
      });
    }
  }
}

export function verifyHtmlEntities() {
  const upxFiles = walkFiles(srcDir, ".upx");
  const distJsFiles = walkFiles(distDir, ".js");
  const ssrJsFiles = walkFiles(ssrDir, ".js");
  const htmlFiles = walkFiles(distDir, ".html");

  if (htmlFiles.length === 0 || distJsFiles.length === 0) {
    throw new Error(
      `Built website artifacts missing in ${distDir} (js=${distJsFiles.length}, html=${htmlFiles.length}). Run 'npm run build' first.`
    );
  }

  const violations = [];
  auditFilesRegex(upxFiles, NAMED_OR_NUM_ENTITY_RE, "source-upx-entity", violations);
  auditFilesRegex(distJsFiles, NAMED_OR_NUM_ENTITY_RE, "dist-js-entity", violations);
  auditFilesRegex(ssrJsFiles, NAMED_OR_NUM_ENTITY_RE, "ssr-js-entity", violations);
  auditHtmlFiles(htmlFiles, violations);

  console.log(
    `[entities] audited ${upxFiles.length} .upx, ${distJsFiles.length} dist .js, ${ssrJsFiles.length} .ssr .js, ${htmlFiles.length} .html -> violations=${violations.length}`
  );

  if (violations.length > 0) {
    for (const v of violations) {
      console.error(`FAIL [${v.kind}] ${v.file}:${v.loc} found '${v.match}' in: ${v.snippet}`);
    }
    return false;
  }
  return true;
}

if (import.meta.url === `file://${process.argv[1]}`) {
  try {
    const ok = verifyHtmlEntities();
    if (!ok) process.exit(1);
  } catch (err) {
    console.error(`[entities] fatal: ${err.message}`);
    process.exit(1);
  }
}
