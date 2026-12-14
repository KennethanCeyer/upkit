// benchmarks/apps/electron/main.js - Real Electron desktop BrowserWindow split-pane benchmark
const { app, BrowserWindow, ipcMain } = require('electron');

const targetFrames = Math.max(1, parseInt(process.env.BENCH_FRAMES || '1', 10));

app.disableHardwareAcceleration();
app.commandLine.appendSwitch('no-sandbox');
app.commandLine.appendSwitch('disable-gpu');
app.commandLine.appendSwitch('disable-dev-shm-usage');

const html = `<!doctype html><html><body style="margin:0;display:flex;height:100vh;background:#111113;color:#f4f4f5;font-family:sans-serif">
<div style="width:220px;border-right:1px solid #27272a;padding:8px">
${Array.from({ length: 12 }, (_, i) => `<div style="padding:4px 6px">Document ${String(i + 1).padStart(2, '0')}.md</div>`).join('')}
</div>
<pre style="flex:1;padding:16px;margin:0;font-family:monospace">Electron desktop GUI benchmark payload</pre>
<script>
  const target = ${targetFrames};
  let n = 0;
  function step() {
    n++;
    void document.body.offsetHeight;
    if (n >= target) {
      document.title = 'DONE:' + n;
    } else {
      requestAnimationFrame(step);
    }
  }
  requestAnimationFrame(step);
</script>
</body></html>`;

app.whenReady().then(() => {
  const win = new BrowserWindow({
    width: 800,
    height: 520,
    show: true,
    webPreferences: {
      nodeIntegration: false,
      contextIsolation: true,
    },
  });

  win.on('page-title-updated', (_ev, title) => {
    if (title.startsWith('DONE:')) {
      console.log(`ELECTRON_BENCH_OK ${targetFrames}`);
      app.quit();
    }
  });

  win.loadURL('data:text/html;charset=utf-8,' + encodeURIComponent(html));
});
