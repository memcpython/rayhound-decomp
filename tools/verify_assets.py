#!/usr/bin/env python3
"""Verify locally supplied original game files without modifying or uploading them."""
import argparse
import hashlib
import json
from pathlib import Path

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root', type=Path, help='extracted original game folder')
    p.add_argument('--all', action='store_true', help='also verify original executable and demo replays')
    a = p.parse_args()
    manifest = json.loads((Path(__file__).resolve().parents[1] / 'research' / 'original_manifest.json').read_text(encoding='utf-8'))
    entries = manifest['assets'] + (manifest['replays'] + [manifest['executable']] if a.all else [])
    failures = 0
    for e in entries:
        f = a.root / e['file']
        if not f.is_file():
            print('MISSING', e['file']); failures += 1; continue
        size = e.get('bytes', e.get('size'))
        if f.stat().st_size != size or hashlib.sha256(f.read_bytes()).hexdigest() != e['sha256']:
            print('MISMATCH', e['file']); failures += 1
        else:
            print('OK', e['file'])
    print(f'{len(entries)-failures}/{len(entries)} files match the original manifest')
    return int(failures != 0)

if __name__ == '__main__':
    raise SystemExit(main())
