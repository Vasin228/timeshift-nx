// gears-nx-installer (2026-12-02, the user: show the SHA-256 of what is chosen): the SHA-256 of a whole file (the disc
// image, several GB) off the page's thread, 16 MB at a time, with its progress. In: { file }. Out: { progress } (0-1),
// then { hash } or { error }. wasm/sha256.wasm (wasm/src/sha256) does the rounds, about 1.5 times as fast as
// lib/sha256.js, which stays as the fallback for a browser that cannot load it.
import { Sha256 } from './lib/sha256.js';

const CHUNK = 16 << 20;

async function wasmHasher() {
  try {
    const { instance } = await WebAssembly.instantiateStreaming(fetch('./wasm/sha256.wasm'), {});
    const x = instance.exports;
    const at = x.sha_buffer();
    x.sha_init();
    return {
      update(bytes) {
        new Uint8Array(x.memory.buffer, at, bytes.length).set(bytes);
        x.sha_update(bytes.length);
      },
      hex() {
        const d = x.sha_final();
        return Array.from(new Uint8Array(x.memory.buffer, d, 32), (b) => b.toString(16).padStart(2, '0')).join('');
      },
    };
  } catch {
    return null;
  }
}

onmessage = async ({ data }) => {
  const { file } = data;
  try {
    const hash = (await wasmHasher()) || new Sha256();
    let shown = -1;
    for (let at = 0; at < file.size; at += CHUNK) {
      hash.update(new Uint8Array(await file.slice(at, Math.min(at + CHUNK, file.size)).arrayBuffer()));
      const percent = Math.floor((100 * Math.min(at + CHUNK, file.size)) / file.size);
      if (percent !== shown) {
        shown = percent;
        postMessage({ progress: percent / 100 });
      }
    }
    postMessage({ hash: hash.hex() });
  } catch (error) {
    postMessage({ error: error.message || String(error) });
  }
};
