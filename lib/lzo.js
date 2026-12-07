// gears-nx-installer: the LZO1X blocks of Gears of War's cooked packages (WarGame/CookedXenon/*.xxx, UE3 version 374),
// where the game keeps its shader caches. A record (gears-nx's tools/gears_shader_records.py) is a run of one stream's
// blocks; each block decodes on its own. From gears-nx's tools/ue3_xxx_expand.c, GPL-3.0.

// One block: src (csize bytes) -> out (usize bytes) at out[outAt...]. Throws when it does not decode to usize bytes
// using exactly its bytes.
function expandBlock(src, out, outAt, usize) {
  const csize = src.length;
  const end = outAt + usize;
  let ip = 0;
  let op = outAt;
  let state = 0;
  const fail = () => { throw new Error('an LZO block of a package did not decode'); };
  const need = (k) => { if (ip + k > csize) fail(); };
  const literals = (k) => {
    need(k);
    if (op + k > end) fail();
    out.set(src.subarray(ip, ip + k), op);
    op += k;
    ip += k;
  };
  const match = (dist, len) => {
    if (dist > op - outAt || op + len > end) fail();
    for (let i = 0; i < len; i++) out[op + i] = out[op - dist + i];
    op += len;
  };
  const extend = (len, add) => {
    need(1);
    while (src[ip] === 0) { len += 255; ip++; need(1); }
    return len + add + src[ip++];
  };
  need(1);
  if (src[0] > 17) {
    const n = src[0] - 17;
    ip = 1;
    literals(n);
    state = n >= 4 ? 4 : n;
  }
  for (;;) {
    need(1);
    const t = src[ip++];
    let n;
    if (t < 16) {
      if (state === 0) {
        const len = t === 0 ? extend(0, 15) : t;
        literals(len + 3);
        state = 4;
        continue;
      }
      need(1);
      if (state < 4) match(1 + (t >> 2) + (src[ip] << 2), 2);
      else match(1 + 0x800 + (t >> 2) + (src[ip] << 2), 3);
      ip++;
      n = t & 3;
    } else if (t >= 64) {
      need(1);
      match(1 + ((t >> 2) & 7) + (src[ip] << 3), (t >> 5) + 1);
      ip++;
      n = t & 3;
    } else if (t >= 32) {
      const len = (t & 31) === 0 ? extend(0, 31) : t & 31;
      need(2);
      const v = src[ip] | (src[ip + 1] << 8);
      ip += 2;
      match(1 + (v >> 2), len + 2);
      n = v & 3;
    } else {
      let dist = (t & 8) << 11;
      const len = (t & 7) === 0 ? extend(0, 7) : t & 7;
      need(2);
      const v = src[ip] | (src[ip + 1] << 8);
      ip += 2;
      dist += v >> 2;
      if (dist === 0) break;  // end of stream
      match(dist + 0x4000, len + 2);
      n = v & 3;
    }
    state = n;
    literals(n);
  }
  if (op !== end) fail();
}

// A record's stored bytes (its blocks one after another) -> their decoded bytes. blocks: [[compressed, uncompressed]].
export function expandBlocks(stored, blocks) {
  const out = new Uint8Array(blocks.reduce((n, b) => n + b[1], 0));
  let ip = 0;
  let op = 0;
  for (const [csize, usize] of blocks) {
    expandBlock(stored.subarray(ip, ip + csize), out, op, usize);
    ip += csize;
    op += usize;
  }
  return out;
}
