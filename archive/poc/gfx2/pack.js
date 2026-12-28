// Runs the three scenes once, keeps each finished state as a (compressed) memory picture and puts everything into one page.
const fs = require("fs"), zlib = require("zlib"), path = require("path"), D = path.join(__dirname, "dist");
const wasm = fs.readFileSync(path.join(D, "poc.wasm")), mod = new WebAssembly.Module(wasm);
const states = [], shots = [];
const frame = (e, on) => {
  e.gfx2(on); const out = Buffer.alloc(240 * 240 * 2);
  for (let s = 0; s < 15; s++) { e.render(s); Buffer.from(e.memory.buffer, e.strip_ptr(), 7680).copy(out, s * 7680); }
  return out;
};
for (let n = 0; n < 3; n++) {
  const e = new WebAssembly.Instance(mod, {}).exports;
  const t = Date.now(); e.setup(n); for (let k = 0; k < 150; k++) e.tick(16); e.hold_cam();
  states.push(zlib.gzipSync(Buffer.from(e.memory.buffer).subarray(0, e.heap_end()), { level: 9 }).toString("base64"));
  shots.push([frame(e, 0), frame(e, 1)]);
  const time = on => { e.gfx2(on); const a = process.hrtime.bigint(); for (let k = 0; k < 200; k++) for (let s = 1; s < 14; s++) e.render(s); return Number(process.hrtime.bigint() - a) / 200e6; };
  time(0); time(1);
  console.log(`scene ${n}: set up in ${Date.now() - t} ms, state ${states[n].length} b64, map frame before ${time(0).toFixed(3)} ms, after ${time(1).toFixed(3)} ms`);
}
shots.forEach((p, n) => p.forEach((b, k) => fs.writeFileSync(path.join(D, `s${n}${"ba"[k]}.565`), b)));
const tpl = path.join(__dirname, "page.html");
if (fs.existsSync(tpl)) {
  const html = fs.readFileSync(tpl, "utf8").replace("__WASM__", zlib.gzipSync(wasm, { level: 9 }).toString("base64")).replace("__STATES__", JSON.stringify(states));
  fs.writeFileSync(path.join(D, "index.html"), html); console.log("index.html", html.length, "bytes; wasm", wasm.length);
}
