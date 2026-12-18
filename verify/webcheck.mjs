// The same run as webcheck.c, in the WebAssembly build (node verify/webcheck.mjs frames buttons.txt).
import { readFileSync } from "node:fs";
const [frames = "100", btn] = process.argv.slice(2);
const buttons = btn ? readFileSync(btn, "utf8").split("\n") : [];
const { instance } = await WebAssembly.instantiate(readFileSync(new URL("../web/space-travel.wasm", import.meta.url)), {});
const ex = instance.exports;
ex.web_start();
const out = [];
for (let f = 0; f < Number(frames); f++) {
  const b = buttons[f] ? parseInt(buttons[f], 8) : 0;
  const c = ex.web_frame(b);
  const n = ex.web_render(f & 1);
  const it = new Int32Array(ex.memory.buffer, ex.web_items(), n * 5);
  let sum = 0;
  for (let i = 0; i < n * 5; i++) sum = (Math.imul(sum, 31) + (it[i] >>> 0)) >>> 0;
  out.push(`${f} ${c >>> 0} ${n} ${sum}`);
}
console.log(out.join("\n"));
