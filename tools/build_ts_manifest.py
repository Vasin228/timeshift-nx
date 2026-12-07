#!/usr/bin/env python3
"""Build release/manifest.json for TimeShift NX web installer."""
import argparse
import hashlib
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
from game_files import game_files


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while chunk := f.read(65536):
            h.update(chunk)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game', type=Path, required=True)
    ap.add_argument('--records', type=Path, required=True)
    ap.add_argument('--version', default='p310-notel')
    ap.add_argument('--edition', default='Xbox 360 disc')
    ap.add_argument('--release-dir', type=Path, default=HERE.parent / 'release')
    ap.add_argument('--game-json', type=Path, default=HERE.parent / 'game.json')
    args = ap.parse_args()

    rel = args.release_dir
    cfg = json.loads(args.game_json.read_text(encoding='utf-8'))
    records = json.loads(args.records.read_text(encoding='utf-8'))

    files = [
        {'path': 'pipeline_list.bin', 'source': 'pipeline_list.bin', 'with_cache': True,
         'sha256': sha256(rel / 'pipeline_list.bin')},
        {'path': 'timeshift.toml', 'source': 'timeshift.toml',
         'sha256': sha256(rel / 'timeshift.toml')},
    ]

    build = {
        'edition': args.edition,
        'xex_sha256': sha256(args.game / 'default.xex'),
        'nro': cfg['nro'],
        'nro_sha256': sha256(rel / cfg['nro']),
        'game_files': game_files(str(args.game), cfg.get('skip', [])),
        'shaders': {
            'image_sha256': [],
            'records': records,
        },
        'variants_sha256': sha256(rel / 'variants.txt'),
        'files': files,
    }

    manifest = {
        'version': args.version,
        'shader_common_sha256': sha256(rel / 'shader_common.h'),
        'builds': [build],
    }

    out_path = rel / 'manifest.json'
    out_path.write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8')
    print(f'Wrote {out_path} ({out_path.stat().st_size:,} bytes), '
          f'game_files={len(build["game_files"])}, records={len(records)}')


if __name__ == '__main__':
    main()
