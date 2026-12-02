// Renders a scene with the WebAssembly build and writes raw RGBA, to compare with the host render.
//   node tools/wasm_frame.mjs scenes/home.json out/wasm.rgba 800 480 1 200
import { readFileSync, writeFileSync } from 'node:fs';
import createTn from '../build-wasm/tn.js';
const [scene, out, w, h, glass, ms] = process.argv.slice(2);
const tn = await createTn();
const str = s => tn.stringToNewUTF8(s);
if (!tn._tnw_create(+w, +h, +glass)) throw new Error('create failed');
tn._tnw_set_time(9, 41, 3, 2, 11);
if (!tn._tnw_load(str(readFileSync(scene, 'utf8')))) throw new Error(tn.UTF8ToString(tn._tnw_error()));
for (let t = 0; t < +ms; t += 8) tn._tnw_step(8);
const p = tn._tnw_pixels();
writeFileSync(out, tn.HEAPU8.slice(p, p + w * h * 4));
console.log('wrote', out);
