// gears-nx-installer (2026-12-02, the user: "can the .iso's SHA-256 be faster?"): SHA-256 for hash_worker.js, as a
// standalone WebAssembly module (no imports, no JS glue). FIPS 180-4. JavaScript gave about 180 MB/s; this is fed the
// disc image 16 MB at a time through one fixed buffer:
//   sha_buffer() -> where to copy a chunk;  sha_init();  sha_update(length) per chunk;  sha_final() -> the 32 bytes.
#include <stdint.h>
#include <string.h>

#define CHUNK (16u << 20)

static uint8_t buffer[CHUNK];
static uint8_t tail[64];
static uint32_t tail_length;
static uint64_t length;
static uint32_t v[8];
static uint8_t digest[32];

static const uint32_t K[64] = {
  0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
  0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
  0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
  0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
  0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
  0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
  0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
  0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void blocks(const uint8_t *p, uint32_t count) {
  uint32_t w[64];
  while (count--) {
    for (int i = 0; i < 16; i++, p += 4) w[i] = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
      uint32_t s1 = ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = v[0], b = v[1], c = v[2], d = v[3], e = v[4], f = v[5], g = v[6], h = v[7];
    for (int i = 0; i < 64; i++) {
      uint32_t t1 = h + (ROR(e, 6) ^ ROR(e, 11) ^ ROR(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
      uint32_t t2 = (ROR(a, 2) ^ ROR(a, 13) ^ ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    v[0] += a; v[1] += b; v[2] += c; v[3] += d; v[4] += e; v[5] += f; v[6] += g; v[7] += h;
  }
}

static void feed(const uint8_t *p, uint32_t n) {
  length += n;
  if (tail_length) {
    uint32_t take = 64 - tail_length < n ? 64 - tail_length : n;
    memcpy(tail + tail_length, p, take);
    tail_length += take;
    p += take;
    n -= take;
    if (tail_length < 64) return;
    blocks(tail, 1);
    tail_length = 0;
  }
  blocks(p, n / 64);
  memcpy(tail, p + (n & ~63u), n & 63u);
  tail_length = n & 63u;
}

__attribute__((export_name("sha_buffer"))) uint8_t *sha_buffer(void) { return buffer; }

__attribute__((export_name("sha_init"))) void sha_init(void) {
  static const uint32_t start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                    0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  memcpy(v, start, sizeof(v));
  tail_length = 0;
  length = 0;
}

__attribute__((export_name("sha_update"))) void sha_update(uint32_t n) { feed(buffer, n <= CHUNK ? n : CHUNK); }

__attribute__((export_name("sha_final"))) uint8_t *sha_final(void) {
  uint64_t bits = length * 8;
  uint8_t pad[72] = {0x80};
  uint32_t n = ((tail_length + 9 + 63) & ~63u) - tail_length;
  for (int i = 0; i < 8; i++) pad[n - 1 - i] = (uint8_t)(bits >> (8 * i));
  feed(pad, n);
  for (int i = 0; i < 8; i++) {
    digest[4 * i] = (uint8_t)(v[i] >> 24);
    digest[4 * i + 1] = (uint8_t)(v[i] >> 16);
    digest[4 * i + 2] = (uint8_t)(v[i] >> 8);
    digest[4 * i + 3] = (uint8_t)v[i];
  }
  return digest;
}
