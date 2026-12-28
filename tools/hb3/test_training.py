"""A text shared across stations cannot leak across the station holdout."""
import hashlib
import json
from pathlib import Path
from subprocess import run
from sys import executable
from tempfile import TemporaryDirectory


def station(held):
    for i in range(1000):
        name = f'N0A{i}'.encode()
        if (int(hashlib.md5(name).hexdigest(), 16) % 10 < 3) == held:
            return name


def train(root, reverse):
    train_src, test_src = station(False), station(True)
    rows = [train_src + b'>APLRG1:shared', train_src + b'>APLRG1:train',
            test_src + b'>APLRT1:shared', test_src + b'>OTHER:excluded']
    if reverse:
        rows.reverse()
    files = [root / name for name in ('a', 'b')]
    for path, pair in zip(files, (rows[:2], rows[2:])):
        path.write_bytes(b'\n'.join(pair) + b'\n')
    model, held, meta = (root / name for name in ('out.c', 'held', 'meta.json'))
    run([executable, 'tools/hybrid/train_layout_model.py', '--mode', 'info',
         '--lora', *files, '--holdout', '0.3', '--min-count', '1',
         '--out', model, '--test-out', held, '--manifest', meta], check=True)
    data = json.loads(meta.read_text())
    assert data['train'] == data['test'] == 1
    assert data['capture_destination_prefix'] == 'APL'
    assert data['table_sha256'] == hashlib.sha256(model.read_bytes()).hexdigest()
    assert held.read_bytes() == b':shared\n'
    return model.read_bytes()


with TemporaryDirectory() as directory:
    assert train(Path(directory), False) == train(Path(directory), True)
