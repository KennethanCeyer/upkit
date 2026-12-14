// benchmarks/apps/chromium_node/main.mjs - Electron-class Node.js + Chromium GUI window benchmark
import { createRequire } from 'node:module';
import path from 'node:path';
import os from 'node:os';
const require = createRequire(import.meta.url);
let playwrightMod;
for (const cand of [
  process.env.PLAYWRIGHT_PATH || '',
  'playwright',
  path.join(os.homedir(), '.npm-global/lib/node_modules/playwright'),
]) {
  if (!cand) continue;
  try { playwrightMod = require(cand); break; } catch {}
}
const { chromium } = playwrightMod;

const frames = Math.max(1, parseInt(process.argv[2] || '1', 10));

const html = `<!doctype html><html><body style="margin:0;display:flex;height:100vh;background:#111;color:#eee;font-family:sans-serif">
<div style="width:220px;border-right:1px solid #333;padding:8px">
${Array.from({ length: 12 }, (_, i) => `<div>Document ${String(i + 1).padStart(2, '0')}.md</div>`).join('')}
</div><pre style="flex:1;padding:16px;margin:0">Chromium Node.js GUI benchmark payload</pre></body></html>`;

const browser = await chromium.launch({ headless: true, args: ['--no-sandbox', '--disable-gpu'] });
const page = await browser.newPage({ viewport: { width: 800, height: 520 } });
await page.setContent(html, { waitUntil: 'load' });
for (let f = 0; f < frames; f++) {
  await page.evaluate(() => new Promise((r) => requestAnimationFrame(() => r(document.body.offsetHeight))));
}
await browser.close();
console.log(`CHROMIUM_NODE_BENCH_OK ${frames}`);
