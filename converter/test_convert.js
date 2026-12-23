/* node test_convert.js cdi.bin saturn-disc-with-boot-code tested-build.bin : compares every part with the tested build */
const fs = require('fs'), D = require('./disc.js'), S = require('./saturn.js'), [,, cdi, boot, want, out] = process.argv;
const open = f => { const h = fs.openSync(f); return { read: async (o, n) => { const b = Buffer.alloc(n), k = fs.readSync(h, b, 0, n, o); return new Uint8Array(b.buffer, b.byteOffset, k); } }; };
const kit = JSON.parse(fs.readFileSync(__dirname + '/kit.json')), un = s => new Uint8Array(Buffer.from(s, 'base64'));
kit.program = un(kit.program); kit.skeleton = kit.skeleton.map(([s, b]) => [s, un(b)]);
(async () => {
  const w = fs.openSync(want), o = out && fs.openSync(out, 'w'); let at = 0; const bad = []; const t = Date.now();
  const r = await S.convertToSaturn(open(cdi), open(boot), kit, b => { const x = Buffer.alloc(b.length); fs.readSync(w, x, 0, x.length, at); if (Buffer.compare(x, Buffer.from(b.buffer, b.byteOffset, b.length))) for (let i = 0; i < b.length; i += 2352) if (Buffer.compare(x.subarray(i, i + 2352), Buffer.from(b.buffer, b.byteOffset + i, 2352))) bad.push((at + i) / 2352); if (o) fs.writeSync(o, b); at += b.length; }, () => {});
  console.log('bytes', at, 'expected', fs.fstatSync(w).size, 'crc', r.crc, 'as tested', r.asTested, 'seconds', (Date.now() - t) / 1000);
  /* only the intro's sky, the last pictures in the program file, may differ: its 256 colours are chosen by a different method */
  const prog = kit.files.find(f => f[0] === '0TETRIS.BIN'), end = prog[1] + Math.ceil(prog[2] / 2048), other = bad.filter(n => n < end - 44 || n >= end);
  console.log('sectors that differ:', bad.length - other.length, 'in the sky,', other.length, 'elsewhere'); if (other.length || !r.asTested) process.exit(1);
})().catch(e => { console.error(e); process.exit(1); });
