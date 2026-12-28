"""Decode the three TTGO/Heltec transmissions from the two-relay test."""
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent / "tools/hb3/hb3_py"))
import hb3

frames = [
    "3cff0320822966f07000091100b45a3e4c41434633205445535420434841494e2041",
    "3cff0328822966f07000a02b8a85781100b45a3e4c41434633205445535420434841494e204138481a2481",
    "3cff0328822966f07000802b8a8578a00c67ea4c00b45a3e4c41434633205445535420434841494e204138481a245144082283",
]
paths = ["WIDE1-1,WIDE2-1", "GENATX*,WIDE2-1", "GENATX,BALEST*"]
tuples = [(0, bytes.fromhex("38481a24")), (1, bytes.fromhex("51440822"))]
for hop, raw in enumerate(frames):
    frame = bytes.fromhex(raw)
    packet = f"F4MLV-2>APLRG1,{paths[hop]}:>LACF3 TEST CHAIN A".encode()
    if hb3.decode(frame) != packet or hb3._parse(frame)["tuples"] != tuples[:hop]:
        sys.exit(f"Unexpected result at hop {hop}")
    print(len(frame), packet.decode(), tuples[:hop])
