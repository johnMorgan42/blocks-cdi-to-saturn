/* Turns what disc.js found into a Sega Saturn disc. */
'use strict';
if (typeof module !== 'undefined') Object.assign(globalThis, require('./disc.js'));
function palette(rgb, n = 256) {
  const o = new Uint8Array(4*n);
  for (let i = 0; i < n; i++) if (3*i + 3 <= rgb.length) { o[4*i+1] = level(rgb[3*i+2]); o[4*i+2] = level(rgb[3*i+1]); o[4*i+3] = level(rgb[3*i]); }
    else { o[4*i+1] = o[4*i+2] = o[4*i+3] = level(0); }
  return o;
}
/* 256 colours by median cut, then error-diffusion dithering. Whole numbers only, so every computer gets the same answer. */
function reduce(px, w, h) {
  const n = w*h, order = new Uint32Array(n).map((_, i) => i); let boxes = [[0, n]];
  const span = ([a, b]) => { let best = [-1, 0]; for (let c = 0; c < 3; c++) { let lo = 255, hi = 0; for (let i = a; i < b; i++) { const v = px[3*order[i] + c]; if (v < lo) lo = v; if (v > hi) hi = v; } if (hi - lo > best[0]) best = [hi - lo, c]; } return best; };
  let info = boxes.map(b => [...b, ...span(b)]);
  while (info.length < 256) {
    let k = 0, top = -1; info.forEach((b, i) => { const s = b[2] * Math.floor(Math.sqrt(b[1] - b[0])); if (b[1] - b[0] > 1 && s > top) { top = s; k = i; } });
    if (top <= 0) break;
    const [a, b, , c] = info[k], part = Array.from(order.subarray(a, b)).sort((p, q) => px[3*p + c] - px[3*q + c] || p - q); order.set(part, a);
    const m = (a + b) >> 1; info.splice(k, 1, [a, m, ...span([a, m])], [m, b, ...span([m, b])]);
  }
  const pal = new Uint8Array(768); info.forEach(([a, b], i) => { for (let c = 0; c < 3; c++) { let s = 0; for (let j = a; j < b; j++) s += px[3*order[j] + c]; pal[3*i + c] = Math.round(s / (b - a)); } });
  const out = new Uint8Array(n), count = info.length; let cur = new Int32Array(3*(w + 2)), nxt = new Int32Array(3*(w + 2));
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const v = [0, 1, 2].map(c => Math.max(0, Math.min(255, px[3*(y*w + x) + c] + ((cur[3*(x+1) + c] + 8) >> 4)))); let best = 0, bd = 1e9;
      for (let i = 0; i < count; i++) { const r = v[0] - pal[3*i], g = v[1] - pal[3*i+1], b = v[2] - pal[3*i+2], d = r*r + g*g + b*b; if (d < bd) { bd = d; best = i; } }
      out[y*w + x] = best;
      for (let c = 0; c < 3; c++) { const e = v[c] - pal[3*best + c]; cur[3*(x+2) + c] += 7*e; nxt[3*x + c] += 3*e; nxt[3*(x+1) + c] += 5*e; nxt[3*(x+2) + c] += e; }
    }
    [cur, nxt] = [nxt, cur]; nxt.fill(0);
  }
  return { out, pal };
}
async function makeArt(cd) {            // same order as the list in assets.h
  const items = [], add = (bytes, size) => items.push({ bytes, size: size || bytes.length }), pack = (g, m) => { const x = member(cd.art, g, m); add(x.bytes, x.size); };
  const pal = (g, m) => { const x = member(cd.art, g, m); add(palette(unpack(x.bytes, x.size).subarray(6))); };
  for (let k = 0; k < 10; k++) {
    pack(5 + k, 0); pal(5 + k, 1); pack(5 + k, 2);
    const at = cd.video + SCENE[k][0]; add(palette(bank(await cd.data(at, 3), 94)));
    add(firstPicture(await cd.raw(at, 60)));
  }
  for (let m = 0; m < 8; m++) pack(4, 2 + m);
  for (let m = 0; m < 10; m++) pack(4, 10 + m);
  pack(4, 20); pack(4, 21); pal(4, 22); for (let m = 0; m < 10; m++) pack(4, 23 + m);
  pack(15, 0); pal(15, 1); for (let m = 2; m < 6; m++) pack(15, m);
  pack(3, 4); pack(16, 0); pal(16, 1); pack(3, 0); for (let m = 3; m < 9; m++) pack(16, m);
  const s = reduce(sky(await cd.data(cd.video + INTRO[0] + 1, 45), 16, 352), 352, 240), sp = new Uint8Array(1024);
  for (let i = 0; i < 256; i++) { sp[4*i+1] = s.pal[3*i+2]; sp[4*i+2] = s.pal[3*i+1]; sp[4*i+3] = s.pal[3*i]; }
  add(s.out); add(sp);
  const q = bank(await cd.data(cd.video + INTRO[0], 1), 614), t = q.slice(0, 3); q.copyWithin(0, 246, 249); q.set(t, 246); add(palette(q));     // colour 82 is the see-through one
  const table = new Uint8Array(8*items.length), body = []; let at = table.length;
  items.forEach((x, i) => { const gap = -at & 3; if (gap) { body.push(new Uint8Array(gap)); at += gap; } put32(table, 8*i, at); put32(table, 8*i + 4, x.size); body.push(x.bytes); at += x.bytes.length; });
  return join([table, ...body]);
}
/* One chunk per picture: header, the music due by then, then the picture. The layout is described in the game's source. */
function repack(d, n, key) {
  const { music, pictures } = readStream(d, n, key), out = []; let slots = 0, total = 0;
  for (const { time, bytes: f } of pictures) {
    const due = Math.max(0, Math.trunc((time - 1) / 8) + 1 - slots), size = Math.ceil((32 + 2304*due + f.length) / 2048), o = new Uint8Array(size * 2048); let q = 32;
    for (let j = 0; j < due; j++, slots++, q += 2304) if (music[slots]) o.set(music[slots], q);
    if (key) for (let k = 0; k < f.length; k++) { const c = f[k] & 127, run = f[k] & 128; f[k] = run | (c === key ? 0 : c || key); if (run) k++; }     // the count after a run is not a colour
    o.set(f, q); o.set(ascii('FRAM')); put32(o, 4, time); put16(o, 8, size); put16(o, 10, due); put32(o, 12, total * 2);
    total += size; out.push(o);
  }
  out[out.length - 1][15] |= 1; return join(out);
}
async function scoreMusic(cd) {
  const blocks = await scoreBlocks(cd), out = []; let n = 0;
  const blank = new Uint8Array(480); for (let i = 0; i < 480; i += 2) blank[i] = 128;
  for (let j = 0; j < blocks.length; j += 3) {
    const b = blocks.slice(j, j + 3), size = Math.ceil((32 + 2304*b.length + 480) / 2048), o = new Uint8Array(size * 2048);
    o.set(ascii('FRAM')); put32(o, 4, 8*j + 8); put16(o, 8, size); put16(o, 10, b.length); put32(o, 12, n*2 + (j + 3 >= blocks.length ? 1 : 0));
    o.set(join([...b, blank]), 32); out.push(o); n += size;
  }
  return join(out);
}
/* 2048-byte sectors to raw ones, with the disc's error-correction codes */
const F2 = new Uint8Array(256), B2 = new Uint8Array(256), EDC = new Uint32Array(256);
for (let i = 0; i < 256; i++) { const j = (i << 1) ^ (i & 128 ? 0x11D : 0); let e = i; F2[i] = j; B2[(i ^ j) & 255] = i; for (let k = 0; k < 8; k++) e = (e >>> 1) ^ (e & 1 ? 0xD8018001 : 0); EDC[i] = e >>> 0; }
function rawSectors(d, at) {
  const n = d.length / 2048, o = new Uint8Array(n * RAW), bcd = v => ((v / 10 | 0) << 4) | v % 10;
  const ecc = (s, major, minor, mul, inc, to) => { const all = major*minor; for (let m = 0; m < major; m++) { let ix = (m >> 1)*mul + (m & 1), a = 0, b = 0; for (let i = 0; i < minor; i++) { const t = o[s + 12 + ix]; ix += inc; if (ix >= all) ix -= all; a ^= t; b ^= t; a = F2[a]; } a = B2[F2[a] ^ b]; o[s + to + m] = a; o[s + to + major + m] = a ^ b; } };
  for (let i = 0; i < n; i++) {
    const s = i*RAW, t = at + i + 150; let e = 0;
    o.fill(255, s + 1, s + 11); o[s+12] = bcd(t / 4500 | 0); o[s+13] = bcd((t / 75 | 0) % 60); o[s+14] = bcd(t % 75); o[s+15] = 1;
    o.set(d.subarray(i*2048, i*2048 + 2048), s + 16);
    for (let k = s; k < s + 2064; k++) e = (e >>> 8) ^ EDC[(e ^ o[k]) & 255];
    o[s+2064] = e; o[s+2065] = e >>> 8; o[s+2066] = e >>> 16; o[s+2067] = e >>> 24;
    ecc(s, 86, 24, 2, 86, 2076); ecc(s, 52, 43, 86, 88, 2248);
  }
  return o;
}
/* Sega's start-up code: 3,328 bytes that every Saturn disc carries and the console insists on.
   It is Sega's copyright, so it is not in this file: we copy it from a disc the user has. */
const BOOT_HASH = '96b8ea48819cfa589f24c40aa149c224c420dccf38b730f00156efe25c9bbc8f', BOOT_SIZE = 3328;
async function findBootCode(file) {
  const b = await file.read(0, 1 << 20);
  for (let i = 0; i + BOOT_SIZE <= b.length; i += 2) if (b[i] === 0x4F && b[i+1] === 0x22 && b[i+2] === 0x7F && b[i+3] === 0xDC && sha256(b.subarray(i, i + BOOT_SIZE)) === BOOT_HASH) return b.slice(i, i + BOOT_SIZE);
  /* raw images have other bytes between the 2048-byte pieces: take those out and look again */
  if (b[0] === 0 && b[1] === 255 && b[11] === 0) { const at = b[15] === 2 ? 24 : 16, d = join(Array.from({ length: 16 }, (_, i) => b.subarray(i*RAW + at, i*RAW + at + 2048))), c = d.slice(256, 256 + BOOT_SIZE); if (sha256(c) === BOOT_HASH) return c; }
  throw new ConvertError('No Saturn start-up code was found in that file. Please choose track 1 of a Saturn game, as a .bin or .iso file.');
}
/* kit = { program, skeleton: [[sector, bytes]...], files: [[name, sector, size]...], sectors, crc }: our own program and disc layout */
async function convertToSaturn(disc, bootFile, kit, emit, progress) {
  progress(0, 'Checking your files'); const boot = await findBootCode(bootFile), cd = await openDisc(disc);
  progress(.01, 'Unpacking the pictures'); const made = {};
  made['0TETRIS.BIN'] = async () => join([kit.program, await makeArt(cd)]);
  SCENE.forEach(([at, n], k) => { made[`SCENE${k}.STR`] = async () => repack(await cd.raw(cd.video + at, n), n, 0); });
  made['SCENE10.STR'] = () => scoreMusic(cd); made['SCENE11.STR'] = async () => repack(await cd.raw(cd.video + INTRO[0], INTRO[1]), INTRO[1], 82);
  let at = 0, crc = 0; const send = d => { for (let i = 0; i < d.length; i += 2048*4096) { const r = rawSectors(d.subarray(i, i + 2048*4096), at); crc = crc32(r, crc); at += r.length / RAW; emit(r); progress(.02 + .98*at/kit.sectors, 'Converting the video and music'); } };
  const fill = to => { while (at < to) { const n = Math.min(4096, to - at), d = new Uint8Array(n * 2048); for (const [s, b] of kit.skeleton) if (s >= at && s < at + n) d.set(b, (s - at) * 2048); if (at === 0) d.set(boot, 256); send(d); } };
  for (const [name, start, size] of [...kit.files].sort((a, b) => a[1] - b[1])) {
    fill(start); const d = await made[name]();
    if (d.length !== size) throw new ConvertError(`Something unexpected came out of the disc image (${name}). The image may be damaged.`);
    const whole = new Uint8Array(Math.ceil(size / 2048) * 2048); whole.set(d); send(whole);
  }
  fill(kit.sectors);
  return { crc, asTested: crc === kit.crc };
}
if (typeof module !== 'undefined') module.exports = { makeArt, repack, scoreMusic, rawSectors, findBootCode, convertToSaturn };
