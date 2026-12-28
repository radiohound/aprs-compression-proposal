#!/usr/bin/env python3
"""Compare the C and Python references on local TNC2 files without printing packets."""
from collections import Counter
from pathlib import Path
import subprocess
import sys

from hb3_py import hb3


def check(path):
    packets = [p for p in path.read_bytes().split(b'\n') if p and not p.startswith(b'#')]
    counts = Counter()
    for start in range(0, len(packets), 10000):
        batch = packets[start:start+10000]
        result = subprocess.run(['build/hb3_test', 'gen'], input=b'\n'.join(batch) + b'\n',
                                stdout=subprocess.PIPE, check=True)
        rows = result.stdout.splitlines()[1:]
        if len(rows) != len(batch):
            raise ValueError(f'{path.name}: incomplete C output')
        for idx, (pkt, row) in enumerate(zip(batch, rows), start+1):
            encoded, text = row.split()
            if bytes.fromhex(text.decode()) != pkt:
                raise ValueError(f'{path.name} packet {idx}: C input changed')
            frame = hb3.encode(pkt)
            if encoded != (frame.hex().encode() if frame else b'-'):
                raise ValueError(f'{path.name} packet {idx}: codec mismatch')
            if not frame:
                counts['refused'] += 1
                continue
            if hb3.decode(frame) != pkt:
                raise ValueError(f'{path.name} packet {idx}: decode mismatch')
            counts['roundtrip'] += 1
            counts['direct' if hb3._parse(frame)['dest_code'] is not None else 'escape'] += 1
            counts['text_bytes'] += len(pkt) + 3
            counts['frame_bytes'] += len(frame)
    print(path.name, len(packets), dict(counts), flush=True)


if __name__ == '__main__':
    for filename in sys.argv[1:]:
        check(Path(filename))
