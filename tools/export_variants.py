#!/usr/bin/env python3
"""Export release/variants.txt for TimeShift from pipeline_list.bin + deko3d_glsl.bin (BDKG v1)."""
import argparse
import os
import struct
import sys
from pathlib import Path
import zstandard

def load_bdkg_v1(path: Path) -> dict[str, str]:
    data = path.read_bytes()
    magic, ver, count, dict_sz, table_off, data_off, _, _ = struct.unpack_from('<4s7I', data, 0)
    if magic != b'BDKG' or ver != 1:
        raise ValueError(f'Expected BDKG v1, got {magic} v{ver}')
    if dict_sz != 0:
        raise ValueError('Unexpected BDKG dictionary')
    dctx = zstandard.ZstdDecompressor()
    out = {}
    for i in range(count):
        e = table_off + 56 * i
        h, off, csize, size, stage = struct.unpack_from('<Q4I', data, e)
        raw = dctx.decompress(data[data_off + off:data_off + off + csize], max_output_size=size + 64)
        prefix = 'ps' if stage == 4 else 'vs'
        out[f'{prefix}_{h:016X}'] = raw.decode('utf-8')
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--tools', type=Path, default=Path(r'D:\Anti\timeshift-nx\upstream\sa2-nx\tools'))
    ap.add_argument('--list', type=Path, required=True)
    ap.add_argument('--bdkg', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    args = ap.parse_args()

    sys.path.insert(0, str(args.tools))
    import deko3d_variant_cache as vc

    shaders = load_bdkg_v1(args.bdkg)
    defaults_cache = {k: vc.spec_defaults(v) for k, v in shaders.items()}

    pipelines = vc.read_list(str(args.list), False, vc.ALPHA_GUESS)
    lines = []
    seen = set()
    for (vs_hash, ps_hash), spec in pipelines:
        vs_stem = f'vs_{vs_hash}'
        no_ps = ps_hash == '0000000000000000'
        ps_stem = None if no_ps else f'ps_{ps_hash}'
        vs_text = shaders.get(vs_stem)
        ps_text = None if no_ps else shaders.get(ps_stem)
        for prefix, h in (('vs', vs_hash), ('ps', ps_hash)):
            if h == '0000000000000000':
                continue
            stem = f'{prefix}_{h}'
            text = vs_text if prefix == 'vs' else ps_text
            if text is None:
                continue
            defs = defaults_cache[stem]
            sspec = vc.stage_spec(prefix, spec, vs_text, ps_text, not no_ps)
            sspecs = [sspec]
            if prefix == 'ps' and any(cid == 907 for cid, _ in defs):
                sspecs.append({**sspec, 907: 0})
            if prefix == 'ps' and any(cid == 908 for cid, _ in defs):
                sspecs += [{**s, 908: 0} for s in list(sspecs)]
            if prefix == 'ps' and any(cid == 910 for cid, _ in defs):
                sspecs += [{**s, 910: 1} for s in list(sspecs) if 908 not in s]
            if prefix == 'ps' and any(cid == 911 for cid, _ in defs):
                sspecs += [{**s, 911: 1} for s in list(sspecs) if 908 not in s and 910 not in s]
            for sp in sspecs:
                pairs = tuple((cid, sp[cid]) for cid, default in defs if cid in sp and sp[cid] != default)
                key = (stem, pairs)
                if key in seen:
                    continue
                seen.add(key)
                if pairs:
                    lines.append(f'{stem} ' + ','.join(f'{k}={v}' for k, v in pairs))
                else:
                    lines.append(stem)

    lines.sort()
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print(f'Exported {len(lines)} unique variants -> {args.out} ({args.out.stat().st_size:,} bytes)')


if __name__ == '__main__':
    main()
