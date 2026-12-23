/* Record the checksum of a correct result in kit.json, then put everything into one page. */
const fs = require('fs'), S = require('./saturn.js'), un = s => new Uint8Array(Buffer.from(s, 'base64'));
const open = f => { const h = fs.openSync(f); return { read: async (o, n) => { const b = Buffer.alloc(n), k = fs.readSync(h, b, 0, n, o); return new Uint8Array(b.buffer, b.byteOffset, k); } }; };
(async () => {
  const kit = JSON.parse(fs.readFileSync('kit.json')), [,, cdi, boot] = process.argv;
  kit.crc = (await S.convertToSaturn(open(cdi), open(boot), { ...kit, program: un(kit.program), skeleton: kit.skeleton.map(([s, b]) => [s, un(b)]) }, () => {}, () => {})).crc;
  fs.writeFileSync('kit.json', JSON.stringify(kit));
  const code = f => fs.readFileSync(f, 'utf8').split('\n').filter(l => !l.startsWith("if (typeof module")).join('\n').replace("'use strict';\n", ''), map = { '@DISC@': code('disc.js'), '@SATURN@': code('saturn.js'), '@KIT@': JSON.stringify(kit) };
  const page = fs.readFileSync('page.html', 'utf8').replace(/@(DISC|SATURN|KIT)@/g, m => map[m]);
  fs.writeFileSync('cdi-to-saturn.html', page); console.log('page', page.length, 'bytes, checksum', kit.crc);
})();
