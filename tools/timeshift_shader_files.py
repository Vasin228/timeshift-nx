#!/usr/bin/env python3
"""Generate TimeShift shader records.json from extracted Xbox 360 game files (or zip).

Emits a minimal set-cover of 'raw' (SHADERS_cache/local/*.sdrc) and 'ts_pak'
(paks360/*.s3dpak kind==4 entries) records for lib/sources.js.
"""
import argparse
import hashlib
import json
import os
import struct
import zipfile
import zlib
from pathlib import Path


def parse_directory_relaxed(data: bytes) -> list[dict]:
    count = struct.unpack_from('<I', data)[0]
    if not 0 < count < 100000:
        raise ValueError(f'Invalid resource count: {count}')
    cursor = 4
    entries = []
    for _ in range(count):
        offset, size, length = struct.unpack_from('<3I', data, cursor)
        cursor += 12
        name = data[cursor:cursor + length].decode('ascii', errors='replace')
        cursor += length
        kind, _r0, _r1 = struct.unpack_from('<3I', data, cursor)
        cursor += 12
        entries.append(dict(name=name, offset=offset, size=size, kind=kind))
    return entries


def validate_container(buf: bytes, start: int = 0) -> bytes | None:
    if start + 36 > len(buf):
        return None
    flags, virtual, physical, _, ct, dt, shader_off, r0, r1 = struct.unpack_from('>9I', buf, start)
    if (flags & 0xFFFFFF00) != 0x102A1100 or r0 != 0 or r1 != 0:
        return None
    if virtual < 36 or virtual > 0x10000 or physical == 0 or physical > 0x100000:
        return None
    total = virtual + physical
    if start + total > len(buf):
        return None
    if ct >= virtual or dt >= virtual or shader_off < 36 or shader_off + 24 > virtual:
        return None
    code_offset, code_size = struct.unpack_from('>2I', buf, start + shader_off)
    if code_size == 0 or code_size % 12 != 0 or code_offset + code_size > physical:
        return None
    return buf[start:start + total]


def iter_game_sources(game_dir: Path | None, zip_path: Path | None):
    if zip_path is not None:
        zp = zipfile.ZipFile(zip_path)
        for name in sorted(zp.namelist()):
            low = name.lower()
            if 'switch/timeshift/game/' in low:
                rel = name.split('switch/timeshift/game/', 1)[1]
            else:
                rel = name
            if low.endswith('.sdrc') or low.endswith('.s3dpak'):
                yield rel, zp.read(name)
        return
    for root, _, files in os.walk(game_dir):
        for fn in sorted(files):
            low = fn.lower()
            if low.endswith('.sdrc') or low.endswith('.s3dpak'):
                p = Path(root) / fn
                yield p.relative_to(game_dir).as_posix(), p.read_bytes()


def scan_records(game_dir: Path | None, zip_path: Path | None) -> list[dict]:
    candidates = []
    all_shas = set()

    for rel, raw in iter_game_sources(game_dir, zip_path):
        low = rel.lower()
        if low.endswith('.sdrc'):
            c_list = []
            pos = 0
            while True:
                hit = raw.find(b'\x10\x2a\x11', pos)
                if hit == -1 or hit + 36 > len(raw):
                    break
                c = validate_container(raw, hit)
                if c is not None:
                    sha = hashlib.sha256(c).hexdigest()
                    c_list.append((sha, hit, len(c), 0))
                    all_shas.add(sha)
                    pos = hit + len(c)
                else:
                    pos = hit + 1
            if c_list:
                candidates.append({
                    'codec': 'raw',
                    'file': rel,
                    'offset': 0,
                    'stored': len(raw),
                    'size': len(raw),
                    '_raw_containers': c_list,
                })
        elif low.endswith('.s3dpak'):
            cnt = struct.unpack_from('<I', raw, 0)[0]
            offs = list(struct.unpack_from(f'<{cnt}I', raw, 4)) + [len(raw)]
            data = bytearray()
            c_spans = []
            for i in range(cnt):
                a, b = offs[i], offs[i + 1]
                dec = zlib.decompress(raw[a:b])
                c_spans.append((a, b - a, len(data), len(dec)))
                data.extend(dec)
            data_b = bytes(data)
            for e in parse_directory_relaxed(data_b):
                if e['kind'] != 4:
                    continue
                blob = data_b[e['offset']:e['offset'] + e['size']]
                nb, _, _ = struct.unpack_from('<3I', blob, 0)
                cur = 12
                tables = []
                for _ in range(nb):
                    comp_len, ecnt = struct.unpack_from('<2I', blob, cur)
                    cur += 8
                    table = [struct.unpack_from('<QI', blob, cur + i * 12) for i in range(ecnt)]
                    cur += ecnt * 12
                    tables.append((comp_len, table))
                c_list = []
                batches_info = []
                for bi, (comp_len, table) in enumerate(tables):
                    boff = cur
                    dec_b = zlib.decompress(blob[cur:cur + comp_len])
                    cur += comp_len
                    batches_info.append([boff, comp_len, len(dec_b)])
                    p2 = 0
                    for _, sz in table:
                        c = validate_container(dec_b, p2)
                        if c is not None and len(c) == sz:
                            sha = hashlib.sha256(c).hexdigest()
                            c_list.append((sha, p2, sz, bi))
                            all_shas.add(sha)
                        p2 += sz
                if not c_list:
                    continue
                s0, s1 = e['offset'], e['offset'] + e['size']
                ch = [c for c in c_spans if c[2] < s1 and c[2] + c[3] > s0]
                candidates.append({
                    'codec': 'ts_pak',
                    'file': rel,
                    'offset': ch[0][0],
                    'stored': sum(c[1] for c in ch),
                    'size': e['size'],
                    'skip': s0 - ch[0][2],
                    'chunks': [c[1] for c in ch],
                    '_batches_all': batches_info,
                    '_raw_containers': c_list,
                })

    # Greedy set cover: minimize compressed bytes read per newly discovered unique container
    uncovered = set(all_shas)
    out_records = []
    while uncovered:
        best_idx = -1
        best_score = -1.0
        for idx, rec in enumerate(candidates):
            new_shas = {c[0] for c in rec['_raw_containers']} & uncovered
            if not new_shas:
                continue
            score = len(new_shas) / max(1, rec['stored'])
            if score > best_score:
                best_score = score
                best_idx = idx
        rec = dict(candidates[best_idx])
        kept = []
        for sha, loc, clen, bi in rec.pop('_raw_containers'):
            if sha in uncovered:
                uncovered.remove(sha)
                kept.append((sha, loc, clen, bi))
        if rec['codec'] == 'raw':
            rec['containers'] = [{'at': loc, 'length': clen, 'sha256': sha} for sha, loc, clen, _ in kept]
        else:
            batches_all = rec.pop('_batches_all')
            used_bis = sorted({bi for _, _, _, bi in kept})
            bi_off = {}
            acc = 0
            batches = []
            for bi in used_bis:
                bi_off[bi] = acc
                boff, blen, dec_len = batches_all[bi]
                batches.append([boff, blen])
                acc += dec_len
            rec['batches'] = batches
            rec['containers'] = [{'at': bi_off[bi] + loc, 'length': clen, 'sha256': sha}
                                 for sha, loc, clen, bi in kept]
        out_records.append(rec)
    return out_records


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', type=Path, default=None)
    ap.add_argument('--zip', type=Path, default=None)
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()
    records = scan_records(args.game, args.zip)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(json.dumps(records, indent=2) + '\n', encoding='utf-8')
    tot_c = sum(len(r['containers']) for r in records)
    tot_b = sum(r['stored'] for r in records)
    print(f'Wrote {len(records)} records, {tot_c} containers, {tot_b:,} compressed bytes -> {args.out}')


if __name__ == '__main__':
    main()
