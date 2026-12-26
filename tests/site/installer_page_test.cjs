// SPDX-License-Identifier: MPL-2.0
// The built install page (app/build/installer/install/index.html) pressed through in Chrome, against a simulated FM-1:
// the running firmware's part is played here, and the part that writes is felucca-bsp's real update loader
// (base/bsp/tests/ldr_pipe.c) with this firmware's app slot, on a file for the flash. Afterwards that file must hold
// the package's app and art, and the boot head, the panel calibration and the saves must be as they were.
//   node tests/site/installer_page_test.cjs [SHOTS_DIR]     (after tools/release_package.py and tools/installer_site.py;
//                      needs playwright, and Chrome: CHROME=its path when playwright has none of its own)
const { spawn, execFileSync } = require("child_process");
const fs = require("fs"), http = require("http"), os = require("os"), path = require("path");
const { chromium } = require("playwright");
const ROOT = path.resolve(__dirname, "../.."), SITE = path.join(ROOT, "app/build/installer"), BASE = path.join(ROOT, "base");
const TMP = fs.mkdtempSync(path.join(os.tmpdir(), "eo-inst-")), SHOTS = process.argv[2];
const END = 0x9F000, CAL = 0xDC000, SAVES = 0xFC000;
let fails = 0;
const check = (ok, what) => { console.log(`${what.padEnd(88)} ${ok ? "ok" : "FAIL"}`); if (!ok) fails++; };

// the loader's test program, with the app slot of this firmware
const pipe = path.join(TMP, "ldr_pipe"), src = path.join(TMP, "ldr_pipe.c");
let c = fs.readFileSync(path.join(BASE, "bsp/tests/ldr_pipe.c"), "utf8");
const range = "(off >= 0x4000u && n <= 0x97000u - off && off <= 0x97000u)";
if (!c.includes(range)) throw new Error("ldr_pipe.c has changed");
c = c.replace(range, "(off >= 0x4000u && n <= FL_APP_END - off && off <= FL_APP_END)")
  .replace("../chip/ota.c", path.join(BASE, "bsp/chip/ota.c")).replace("../loader/ldr_core.c", path.join(BASE, "bsp/loader/ldr_core.c"));
fs.writeFileSync(src, c);
execFileSync("cc", ["-std=c11", "-D_DEFAULT_SOURCE", "-O1", "-w", "-DLDR_FAST_CHUNK=4096u", "-DOTA_FRAME_MAX=4200u",
  `-DFL_APP_END=${END}u`, "-DLDR_SLOT_SWITCH=1", "-I" + path.join(BASE, "bsp/chip"), src, "-o", pipe]);

const server = http.createServer((q, r) => {
  let f = path.join(SITE, decodeURIComponent(new URL(q.url, "http://x").pathname));
  if (f.endsWith("/")) f += "index.html";
  if (!fs.existsSync(f)) { r.writeHead(404); return r.end(); }
  r.writeHead(200, { "content-type": f.endsWith(".html") ? "text/html" : "application/octet-stream" });
  r.end(fs.readFileSync(f));
});

const fm1ota = path.join(TMP, "fm1ota.mjs");
fs.writeFileSync(path.join(TMP, "fm1ports.js"), fs.readFileSync(path.join(BASE, "web/fm1ports.js")));
fs.writeFileSync(path.join(TMP, "package.json"), '{"type":"module"}');
fs.writeFileSync(fm1ota, fs.readFileSync(path.join(BASE, "web/fm1ota.js")));

async function scenario(browser, url, label, { from, cut }) {
  const { pack7, unpack7, resPayload } = await import(fm1ota);
  const flash = path.join(TMP, label + ".nor");
  execFileSync(pipe, ["init", flash, path.join(TMP, "x.img")]);
  const before = fs.readFileSync(flash);
  const page = await browser.newPage({ viewport: { width: 760, height: 1100 } });
  const errors = [];
  page.on("pageerror", (e) => errors.push(String(e)));
  let mode = "app", id = from, proc = null, killed = false, reads = 0, resAsked = 0;
  const port = (on) => page.evaluate((s) => window.__port(s), on);
  const tx = (b) => page.evaluate((d) => window.__rx(d), Array.from(b)).catch(() => {});
  const ident = (s) => {
    const t = [...s].map((x) => x.charCodeAt(0));
    return [0xF0, ...pack7([0, 0x59, 0x11, 0, 0, 0, ...t, ...new Array(28 - t.length).fill(0)]), 0xF7];
  };
  const request = (addr, len) => {
    const u = [0, 0x59, 0x30, 8, 0, 0, 0, addr & 255, (addr >>> 8) & 255, (addr >>> 16) & 255, (addr >>> 24) & 255, len & 255, len >> 8, 0];
    let s = 0;
    for (let i = 6; i < 14; i++) s += u[i];
    tx([0xF0, ...pack7([...u, ~s & 255]), 0xF7]);
  };
  function startLoader() {
    mode = "loader";
    proc = spawn(pipe, ["run", flash], { env: { ...process.env, LDR_PIPE_TRY_MS: "3000" } });
    proc.stdin.on("error", () => {});
    let buf = [];
    proc.stdout.on("data", (d) => {
      for (const x of d) {
        if (x === 0xF0) buf = [];
        buf.push(x);
        if (x === 0xF7) {
          if (cut && !killed && ++reads > 60) { killed = true; proc.kill("SIGKILL"); return; }
          tx(buf);
        }
      }
    });
    proc.on("exit", async (code) => {
      await port(false);
      if (code === 0) { mode = "app"; id = PRODUCT; setTimeout(() => port(true), 500); }
      else if (killed) setTimeout(() => { reads = -1e9; startLoader(); port(true); }, 4000);   // (plugged in again)
    });
  }
  const steps = [[0, 64], [0x400, 512]];
  let step = 0;
  await page.exposeFunction("__tx", (b) => {
    if (mode === "loader") { proc.stdin.write(Buffer.from(b)); return; }
    if (mode !== "app") return;
    const hex = b.map((x) => x.toString(16).padStart(2, "0")).join("");
    if (hex === "f0003245000000407ff7") { tx(ident(id === PRODUCT ? id.slice(0, 8) : id)); return; }
    if (hex === "f000324508000040007e01f7") { if (id === PRODUCT) tx(ident(id)); return; }
    if (hex === "f02224357ff7") { step = 0; request(...steps[0]); return; }
    const u = unpack7(b.slice(1, -1));
    if (u[1] !== 0x59) return;
    if (u[2] === 0x44) { resAsked++; request(0xC0000000, 8); return; }        // the loader wrote the art already: "I have it"
    if (u[2] === 0x30) {
      if (++step < steps.length) request(...steps[step]);
      else if (step === steps.length) request(0xE0000000, 8);
      else if (!resAsked) { mode = "off"; port(false).then(() => setTimeout(() => { startLoader(); port(true); }, 500)); }
    }
  });
  await page.addInitScript(() => {
    const input = { name: "FM-1", state: "connected", open: async () => {}, onmidimessage: null };
    const output = { name: "FM-1", state: "connected", open: async () => {}, send: (b) => {
      if (output.state !== "connected") throw new Error("gone");
      window.__tx(Array.from(b)); } };
    window.__port = (on) => { input.state = output.state = on ? "connected" : "disconnected"; };
    window.__rx = (d) => input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(d), target: input });
    navigator.requestMIDIAccess = async () => ({ inputs: new Map([["i", input]]), outputs: new Map([["o", output]]) });
  });
  await page.goto(url + "/install/");
  await page.waitForSelector("#go:not([disabled])");
  if (SHOTS && !cut) await page.screenshot({ path: path.join(SHOTS, "page.png"), fullPage: true });
  const press = async () => {
    await page.click("#go");
    if (SHOTS && !cut) await page.screenshot({ path: path.join(SHOTS, "ask.png") });
    if (!(await page.isDisabled("#confirmgo"))) check(false, `${label}: Install waits for the backup box`);
    await page.check("#bakok");
    await page.click("#confirmgo");
  };
  const text = () => page.evaluate(() => document.getElementById("status").textContent + document.getElementById("alert").textContent);
  const until = async (re, ms) => { const e = Date.now() + ms; let t = ""; while (Date.now() < e) { t = await text(); if (re.test(t)) return t; await new Promise((r) => setTimeout(r, 200)); } return t; };
  await press();
  if (cut) {
    const t = await until(/lost|Stopped|not found/, 60000);
    check(/Replug|replug/.test(t), `${label}: the page says to replug ("${t}")`);
    await new Promise((r) => setTimeout(r, 4500));
    await press();
    await until(/Writing|Restarting|Done/, 20000);        // (past the first try's message)
  }
  const last = await until(/^Done, with|^Error|refused|not |lost|Stopped/, 60000);
  check(/^Done, with/.test(last), `${label}: "${last}"`);
  const after = fs.readFileSync(flash), same = (a, b, lo, hi) => a.subarray(lo, hi).equals(b.subarray(lo, hi));
  const bin = fs.readFileSync(path.join(SITE, "firmware", PKG)), logical = Buffer.concat([...Array(20).keys()].map((i) => bin.subarray(i * 48, i * 48 + 47)).concat(bin.subarray(960)));
  // (each page of the app is stored under the FM-1's own key; the loader's own check of what it wrote covers the key)
  check(same(logical.subarray(0x400), after, 0x4000, END), `${label}: the app area holds the package's app`);
  const res = fs.readFileSync(path.join(SITE, "firmware", PKG.replace(".fwsc", "-res.bin")));
  resPayload(new Uint8Array(res));
  check(after.subarray(END, END + res.length).equals(res), `${label}: the art region holds the art and words`);
  check(same(before, after, 0, 0x4000), `${label}: the boot head is untouched`);
  check(same(before, after, CAL, 0xE0000), `${label}: the panel calibration is untouched`);
  check(same(before, after, SAVES, 0xFF000), `${label}: the saves are untouched`);
  check(!errors.length, `${label}: no script errors ${errors.join("; ")}`);
  if (SHOTS && !cut) await page.screenshot({ path: path.join(SHOTS, "done.png"), fullPage: true });
  await page.close();
}

const PKG = fs.readdirSync(path.join(SITE, "firmware")).find((f) => f.endsWith(".fwsc"));
const PRODUCT = /"product": "([^"]+)"/.exec(fs.readFileSync(path.join(SITE, "install/index.html"), "utf8"))[1];
server.listen(0, async () => {
  const url = `http://localhost:${server.address().port}`;
  const browser = await chromium.launch({ executablePath: process.env.CHROME || undefined });
  try {
    await Promise.all([
      scenario(browser, url, "from M-VAVE's V16", { from: "FM-1_016" }),
      scenario(browser, url, "from a dev build", { from: "FM-1_2900" }),
      scenario(browser, url, "cut off, then resumed", { from: "FM-1_016", cut: true }),
    ]);
  } catch (e) { check(false, String(e && e.stack || e)); }
  await browser.close();
  server.close();
  console.log(fails ? "installer page test FAILED" : "installer page test passed");
  process.exit(fails ? 1 : 0);
});
