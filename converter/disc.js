/* Reads the CD-i disc. The same whatever system the result is for: each target has its
   own file (saturn.js) that turns what this finds into a disc for that system.
   Runs in a browser worker and in Node. A disc is { read(offset, length) -> Promise<Uint8Array> }. */
'use strict';

class ConvertError extends Error {}
const be32 = (b, p) => ((b[p] << 24) | (b[p+1] << 16) | (b[p+2] << 8) | b[p+3]) >>> 0;
const be16 = (b, p) => (b[p] << 8) | b[p+1];
const put32 = (b, p, v) => { b[p] = v >>> 24; b[p+1] = v >>> 16; b[p+2] = v >>> 8; b[p+3] = v; };
const put16 = (b, p, v) => { b[p] = v >>> 8; b[p+1] = v; };
function join(parts) {
  const o = new Uint8Array(parts.reduce((n, p) => n + p.length, 0)); let at = 0;
  for (const p of parts) { o.set(p, at); at += p.length; }
  return o;
}
const ascii = s => Uint8Array.from(s, c => c.charCodeAt(0));

function sha256(m) {
  const K = [], H = []; let n = 2;
  for (; K.length < 64; n++) { let p = true; for (let i = 2; i * i <= n; i++) if (n % i === 0) { p = false; break; }
    if (p) { if (H.length < 8) H.push((Math.sqrt(n) % 1 * 4294967296) | 0); K.push((Math.cbrt(n) % 1 * 4294967296) | 0); } }
  const b = new Uint8Array(((m.length + 72) >> 6) << 6); b.set(m); b[m.length] = 128;
  put32(b, b.length - 4, m.length * 8); put32(b, b.length - 8, Math.floor(m.length / 536870912));
  const w = new Int32Array(64), r = (x, k) => (x >>> k) | (x << (32 - k));
  for (let p = 0; p < b.length; p += 64) {
    for (let i = 0; i < 64; i++) w[i] = i < 16 ? be32(b, p + 4*i) : w[i-16] + w[i-7] + (r(w[i-15], 7) ^ r(w[i-15], 18) ^ (w[i-15] >>> 3)) + (r(w[i-2], 17) ^ r(w[i-2], 19) ^ (w[i-2] >>> 10));
    let [a, c, d, e, f, g, h, k] = H;
    for (let i = 0; i < 64; i++) {
      const t = (k + (r(f, 6) ^ r(f, 11) ^ r(f, 25)) + ((f & g) ^ (~f & h)) + K[i] + w[i]) | 0, u = ((r(a, 2) ^ r(a, 13) ^ r(a, 22)) + ((a & c) ^ (a & d) ^ (c & d))) | 0;
      k = h; h = g; g = f; f = (e + t) | 0; e = d; d = c; c = a; a = (t + u) | 0;
    }
    [a, c, d, e, f, g, h, k].forEach((v, i) => { H[i] = (H[i] + v) | 0; });
  }
  return H.map(v => (v >>> 0).toString(16).padStart(8, '0')).join('');
}
const CRC = (() => { const t = new Uint32Array(1024); for (let i = 0; i < 256; i++) { let c = i; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xEDB88320 : c >>> 1; t[i] = c; }
  for (let i = 0; i < 256; i++) for (let j = 1; j < 4; j++) t[j*256 + i] = (t[(j-1)*256 + i] >>> 8) ^ t[t[(j-1)*256 + i] & 255]; return t; })();
function crc32(b, c = 0) {
  c = ~c; let i = 0; const n = b.length & ~3;
  for (; i < n; i += 4) { c ^= b[i] | (b[i+1] << 8) | (b[i+2] << 16) | (b[i+3] << 24); c = CRC[768 + (c & 255)] ^ CRC[512 + ((c >>> 8) & 255)] ^ CRC[256 + ((c >>> 16) & 255)] ^ CRC[c >>> 24]; }
  for (; i < b.length; i++) c = (c >>> 8) ^ CRC[(c ^ b[i]) & 255];
  return ~c >>> 0;
}

const RAW = 2352;
const ART_HASH = '6cb3942af8e301e520884626713697115dfa539e60c14ef949bd4ac0d2bd29a3';          // tells us it is the edition this was written for
async function openDisc(disc) {
  const first = await disc.read(0, 16);
  if (first.length < 16 || first[0] !== 0 || first[1] !== 255 || first[11] !== 0) throw new ConvertError('That file is not a raw disc image. Please choose the large .bin file. ISO and CHD files will not work.');
  if (first[15] !== 2 || first[12] !== 0 || first[13] !== 2 || first[14] !== 0) throw new ConvertError('That is a disc image, but not a complete CD-i one.');
  const raw = async (at, n) => { const b = await disc.read(at * RAW, n * RAW); if (b.length !== n * RAW) throw new ConvertError('The disc image ends too early. It may be damaged or only partly copied.'); return b; };
  const data = async (at, n) => { const b = await raw(at, n), o = new Uint8Array(n * 2048); for (let i = 0; i < n; i++) o.set(b.subarray(i*RAW + 24, i*RAW + 2072), i * 2048); return o; };
  const wrong = () => new ConvertError('That CD-i disc is not the one this converter understands. It needs Tetris for Philips CD-i, the "USA, Europe" edition.');
  const pvd = await data(16, 1);
  if (String.fromCharCode(...pvd.subarray(1, 6)) !== 'CD-I ') throw wrong();
  const root = be32(await data(be32(pvd, 148), 1), 2), head = await data(root, 1), dir = await data(root, Math.max(1, be32(head, 14) >> 11)), files = {};
  for (let i = 0; i < dir.length;) {
    const n = dir[i]; if (!n) { i = ((i >> 11) + 1) << 11; continue; }
    files[String.fromCharCode(...dir.subarray(i + 33, i + 33 + dir[i+32]))] = { at: be32(dir, i + 6), size: be32(dir, i + 14) }; i += n;
  }
  if (!files['BTetris0.rtb'] || !files['RLV.rtf'] || !files['RTA.rtf']) throw wrong();
  const art = await data(files['BTetris0.rtb'].at, 399);
  if (sha256(art) !== ART_HASH) throw wrong();
  return { raw, data, art, video: files['RLV.rtf'].at, audio: files['RTA.rtf'].at };
}
function unpack(x, size) {
  const o = new Uint8Array(size); let p = 0, at = 0;
  while (at < size) {
    let b = x[p++], k = b >> 4, n, q;
    if (k < 2) { n = (b & 31) + 1; while (n--) o[at++] = x[p++]; continue; }
    if (k === 2) { at += (b & 15) + 1; continue; }
    if (k === 3) { n = (b & 15) + 3; while (n--) o[at++] = x[p]; p++; continue; }
    if (k < 8) { n = (b & 7) + 2; q = ((b >> 3) & 7) + 1; }
    else if (k === 8 || k === 14) { b = b << 8 | x[p++]; n = (b & 63) + 3; q = ((b >> 6) & 63) + (k === 8 ? 1 : 0); }
    else if (k === 9) { b = b << 8 | x[p++]; n = (b & 3) + 3; q = ((b >> 2) & 1023) + 1; }
    else if (k === 10) { n = be16(x, p); p += 2; q = (b & 15) + 1; }
    else if (k === 11 || k === 15) { b = b << 16 | be16(x, p); p += 2; n = (b & 1023) + 4; q = ((b >> 10) & 1023) + (k === 11 ? 1 : 0); }
    else { n = (b & 3) + 2; q = (b >> 2) & 7; }
    let s = at - q;
    if (k >= 12) while (n--) o[at++] = o[--s]; else while (n--) o[at++] = o[s++];
  }
  return o;
}
function member(art, g, m) {            // still packed, with its unpacked size
  const list = be32(art, 24 + 16*g), size = be32(art, list + 16*m + 4), at = be32(art, list + 16*m + 8); let end = art.length;
  for (let i = 0; i < 19; i++) {
    const n = be32(art, 16 + 16*i) & 255, o = be32(art, 24 + 16*i);
    if (o > at) end = Math.min(end, o);
    for (let j = 0; j < n; j++) { const k = be32(art, o + 16*j + 8); if (k > at) end = Math.min(end, k); }
  }
  return { bytes: art.subarray(at, end), size };
}
const SCENE = [[0,19586],[19586,20213],[39799,20228],[60027,23068],[83095,19587],[102682,20226],[122908,20263],[143171,20171],[163342,20211],[183553,20022]];
const INTRO = [203575, 1608];

const level = v => Math.max(0, Math.min(255, Math.floor((v - 16) * 255 / 219)));        // CD-i video levels to full range
const bank = (h, at) => { const o = new Uint8Array(384); for (let i = 0; i < 128; i++) { const p = at + 4*i + (i > 63 ? 4 : 0); o.set(h.subarray(p + 1, p + 4), 3*i); } return o; };      // 128 RGB colours from a scene's header
function firstPicture(b) {              // the first picture among 60 raw sectors
  const parts = [];
  for (let i = 0; i < 60 && parts.length < 12; i++) { const s = b[i*RAW + 18]; if (s & 2 && !(s & 8)) parts.push(b.subarray(i*RAW + 24, i*RAW + 2348)); }
  const d = join(parts); let p = 0, y = 0; while (y < 240) { if (d[p] < 128) p++; else { if (!d[p+1]) y++; p += 2; } }
  return d.slice(0, p);
}
const DELTA = [0,1,4,9,16,27,44,79,128,177,212,229,240,247,252,255];
function sky(d, left, width) {          // the intro's still sky, 24-bit delta coding: RGB for columns left to left+width
  const px = new Uint8Array(width*240*3); let o = 0;
  for (let y = 0; y < 240; y++) {
    let Y = 0x90, U = 128, V = 128; const L = [], C = [];
    for (let x = 0; x < 384; x += 2) { const a = d[y*384 + x], c = d[y*384 + x + 1]; U = (U + DELTA[a >> 4]) & 255; L.push(Y = (Y + DELTA[a & 15]) & 255); V = (V + DELTA[c >> 4]) & 255; L.push(Y = (Y + DELTA[c & 15]) & 255); C.push([U - 128, V - 128]); }
    C.push(C[C.length - 1]);
    for (let x = left; x < left + width; x++) {
      let [u, v] = C[x >> 1]; if (x & 1) { u = (u + C[(x >> 1) + 1][0]) / 2; v = (v + C[(x >> 1) + 1][1]) / 2; }
      for (const k of [L[x] + 1.371*v, L[x] - .698*v - .336*u, L[x] + 1.732*u]) px[o++] = level(Math.trunc(k));
    }
  }
  return px;
}
/* The pictures and music of one scene, from its n raw sectors. music[j] is 107 ms of the original
   4-bit ADPCM. A picture's time counts sectors (1/75 s) from the start of the music. "lead" is for the
   intro, whose pictures start before its music. */
function readStream(d, n, lead) {
  const music = [], pictures = []; let a0 = -1, len = 0, p = 0, y = 0;
  for (let i = 0; i < n; i++) if (d[i*RAW + 18] & 4) { if (a0 < 0) a0 = lead ? i % 8 : i; if ((i - a0) % 8) throw new ConvertError('The music on this disc image is not where it should be.'); music[(i - a0) / 8] = d.subarray(i*RAW + 24, i*RAW + 2328); }
  const f = new Uint8Array(2324 * 32);
  for (let i = 0; i < n; i++) {
    const s = i * RAW; if (!(d[s + 18] & 2)) continue;
    if (!len) { let z = true; for (let k = s + 24; k < s + 2348 && z; k++) z = !d[k]; if (z) continue; p = y = 0; }     // blank filler between pictures
    if (len === f.length) throw new ConvertError('A picture on this disc image is damaged.');
    f.set(d.subarray(s + 24, s + 2348), len); len += 2324;
    while (y < 240 && p < len) { if (f[p] < 128) p++; else { if (p + 1 >= len) break; if (!f[p+1]) y++; p += 2; } }
    if (y === 240) { pictures.push({ time: i + 1 - a0, bytes: f.slice(0, p) }); len = 0; }
  }
  if (!pictures.length) throw new ConvertError('No video was found where it should be on this disc image.');
  return { music, pictures };
}
async function scoreBlocks(cd) {        // every eighth sector of this stretch of RTA.rtf belongs to the high score tune
  const d = await cd.raw(cd.audio + 20162, 6577), blocks = [];
  for (let i = 0; i < 6577; i += 8) { if (d[i*RAW + 17] !== 2 || !(d[i*RAW + 18] & 4)) throw new ConvertError('The high score music is not where it should be on this disc image.'); blocks.push(d.subarray(i*RAW + 24, i*RAW + 2328)); }
  while (!blocks[blocks.length - 1].some(v => v)) blocks.pop();
  return blocks;
}
/* An uncompressed zip around the finished parts */
function zipParts(files, when = new Date(2026, 11, 23, 12)) {
  const date = ((when.getFullYear() - 1980) << 9) | ((when.getMonth() + 1) << 5) | when.getDate(), time = when.getHours() << 11, le = (v, n) => Uint8Array.from({ length: n }, (_, i) => Math.floor(v / 2**(8*i)) & 255), out = [], dir = []; let at = 0;
  for (const f of files) {
    const name = new TextEncoder().encode(f.name), common = join([le(20, 2), le(0, 2), le(0, 2), le(time, 2), le(date, 2), le(f.crc, 4), le(f.size, 4), le(f.size, 4), le(name.length, 2), le(0, 2)]), head = join([le(0x04034B50, 4), common, name]);
    dir.push(join([le(0x02014B50, 4), le(20, 2), common, le(0, 2), le(0, 2), le(0, 2), le(0, 4), le(at, 4), name])); out.push(head, ...f.parts); at += head.length + f.size;
  }
  const d = join(dir); out.push(d, join([le(0x06054B50, 4), le(0, 4), le(files.length, 2), le(files.length, 2), le(d.length, 4), le(at, 4), le(0, 2)])); return out;
}
if (typeof module !== 'undefined') module.exports = { ConvertError, RAW, be16, be32, put16, put32, join, ascii, sha256, crc32, openDisc, unpack, member, SCENE, INTRO, level, bank, firstPicture, sky, readStream, scoreBlocks, zipParts };
