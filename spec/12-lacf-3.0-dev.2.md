# LACF 3.0.0-dev.2 • candidate for interoperability tests

Local proposal by F4MLV, 14 December 2026. No release, permanent allocation
or RF validation is implied. Based on [PR 3](https://github.com/radiohound/aprs-compression-proposal/pull/3)
at `02bbb1c` and the [9 November review](https://github.com/radiohound/aprs-compression-proposal/pull/3#issuecomment-6747881691).
This amendment takes precedence over [spec 12 dev.1](12-lacf-3.0-dev-byte-plan.md)
for the sections below. The old diagrams, worked bytes, timings, tests and
`*_v1.txt` vectors describe dev.1 only. Use `*_v2.txt` on this branch.

## Dispatch and integrity

Keep `3C FF 01` for text, `3C FF 02` for native draft 0, `3C FF 03` for
LACF 3. The CRC distinguishes the two experimental revisions on the same
type. Configure both endpoints for dev.2 and never retry dev.1 after a CRC error.

Compute CRC-16/X-25 in this exact order, byte for byte.

1. `3C FF 03`, then one byte containing `header & 07`, then the full byte V.
2. All four capability bytes if present.
3. Encoded source, destination byte including bit r and any escaped address.
4. Encoded position block if present, L only for kinds 2 and 3, then the
   payload or plain bytes through the end of content.

Store low byte first at the existing CRC location. Exclude the CRC itself,
path and RXT. A relay preserves the protected bytes and the CRC. The CRC
cannot establish that two stations use the same tables.

## Addresses and limits

Use the [trial list](../tools/hybrid/tables/tocall_dev2.txt) with SHA-256
`56e2ed174c38f6f2d83c40467b700d89fd82369c5879aefdd1e03c2b8a430de1`.
Retain just the first two exact strings from the experiment, 0 APLRG1 and
1 APLRT1. This small baseline exercises direct codes and the escape.
Code 126 is invalid. Code 127 introduces an address element. Send every
other destination via 127. Keep bit r zero on send and ignore it on receipt.
After adoption a code cannot be reassigned. Send a newly allocated code only
when explicitly enabled for a network whose receivers know it.
Registry governance and independent corpus measurements remain open.

| Field | Sender and receiver | Relay |
|---|---|---|
| LoRa frame | 255 bytes maximum, reject overflow | First omit own tuple, then abstain if still too long |
| TNC2 information | 0–255 bytes, no NUL | Preserve exactly |
| Text address | 1–31 bytes, no NUL or TNC2 delimiters | Preserve spelling |
| Source and destination | Reject any asterisk, including in an escape | Same checks before forwarding |
| Path | 0–15 elements. Preserve unusual asterisks as literal text | Abstain on overflow or ambiguous asterisks |
| Compact WIDE | n = 1–7, N = 0 for no suffix or 1–n, reject other binary values | No interpretation of malformed aliases as a repeat request |
| PPM | L = 1–255, nonempty canonical payload, payload size + 1 strictly below L | Check size even without the model |
| RXT | 1–7 tuples when present, indices 0–6 counted from zero, strictly increasing and within the path, bytes below 128 | Keep earlier tuples with their elements. No new tuple if unmeasured or index above 6 |

This replaces the dev.1 rule for [non-compliant WIDE paths](12-lacf-3.0-dev-byte-plan.md#non-compliant-wide-paths).
Preserve strings such as `WIDE1-2`, `WIDE8-1` and `WIDE01-1` verbatim as text.
No relay policy may treat them as repeat requests. Invalid compact binary
values still cause rejection. The reference functions `hb3_path_ok()` (C)
and `path_ok()` (Python) check TNC2 address syntax. Callers must check
forwarding eligibility separately. In both versions `WIDE7-7` is a valid
compact alias (`0x3f`). The built-in relay policy acts only on `WIDE1-1`,
`WIDE2-1` and `WIDE2-2`.

All path elements through the last starred element are used. Consider only
the next element, or the first element if none is starred. Abstain if
there is no next element or if the relay's own callsign, including its
SSID, appears anywhere in the used part, even without its own star.

A station making its own packet may fall back to type 01 only if permitted
and it fits. A relay keeps the received format. It need not understand a
missing model or an unassigned destination to validate the front and CRC.
It must check the payload whenever the required model is available. If
routing policy requires an unknown destination, abstain. Never retry a
failed payload check as an opaque relay.

## Advisory capability word

Proposed packing for review, four bytes most significant first. Model and
power each take one previously spare bit. The five model bits in V stay
unchanged. Unrecognized advisory fields are ignored individually on receipt
and relayed unchanged. They never trigger radio or path changes.

| Bits | Field | Encoding |
|---|---|---|
| 31–29 | Role | 0 transmit only, 1 listens, 2 digipeater, 5 iGate and digipeater. Others reserved |
| 28–23 | One supported model | 0–31 exact model, 32 plain only, 33–63 reserved |
| 22–20 | Receive SF | SF minus 5 |
| 19–18 | Receive BW | 0–3 for 62.5, 125, 250, 500 kHz |
| 17–16 | Receive CR | 0–3 for 4/5 through 4/8 |
| 15–9 | Configured transmit power | 0 unknown, 1–127 for −63 through +63 dBm, code = dBm + 64 |
| 8–4 | Receive frequency ID | 0 unannounced, 1 = 433.775, 2 = 439.9125, 3 = 434.855 MHz, others reserved |
| 3–0 | Spare | Send zero |

An origin may advertise on startup and configuration change, then on its
own traffic at intervals of one to six hours. No periodic traffic is
required from silent stations. A relay never adds its own capability word.

## Models and remaining decisions

Keep experimental model 0 unchanged. SHA-256 of the two files in
`tools/hybrid/tables/` follows.

| File | SHA-256 |
|---|---|
| model_hybridB_info_native.c | `440a1ec2e00e4b7d25320708864eb4d6411f7ab546b4d92bdbda3e90490dc270` |
| model_hybridB_comment.c | `d1262b44c3fb184a558c9f09688e1aa5da0e41362fc62f5c3edc7c526079eaf5` |

For this trial retain one pair. Future allocations require fresh numbers,
table hashes, training parameters and provenance, test vectors and an
independent gain measurement. First upgrade receivers, then enable senders
by exact advertisement or operator choice. Fall back to plain when unsure.
Retire a model only after senders have migrated. The overlap duration and
memory budget remain open before production.

Keep the existing binary RXT values. 93 means unmeasured, the other values
90–127 unknown. Preserve the proposed SNR 89 as unmeasured. Keep these
distinct from an absent tuple. Omit an incomplete tuple in text conversion.
No new text notation or frequency-offset range pending agreement with Jon.

## Test anchors and reproducibility

F4MLV approved this capability packing for experiments on 14 December.
Role 5, model 31, SF12, BW125, CR 4/5, −9 dBm, frequency ID 3 yields
`AF F4 6E 30`. A plain frame for `N0CALL>APLRG1:>ok` is
`3C FF 03 00 80 59 94 A6 2C 00 00 05 16 3E 6F 6B`.
Adding the literal path element `WIDE1-2` changes the header to `10`
and inserts `C7 57 49 44 45 31 2D 32` after the destination.
The two CRC bytes remain `05 16`.

Run `make hb3-crosscheck` from the repository root with the checked-in
vectors. Regenerate with `make hb3-vectors` and compare the seven
`test/vectors_hb3*_v2.txt` files. Use `python3 tools/hb3/check_capture.py FILE...`
for local, newline-delimited TNC2 captures. It compares both implementations
and prints only counts and sizes. See the host test report in
[English](../docs/tests/2026-12-14/LACF_3_DEV2_en.md) or
[French](../docs/tests/2026-12-14/LACF_3_DEV2_fr.md).

For future training, `tools/hybrid/train_layout_model.py --manifest FILE`
records the capture filter, parameters, input hashes and output hash.
The default APL prefix reproduces the previous selection and can be
overridden with `--dest-prefix`. The selection for a production model
remains open. For deduplicated texts, exclude a text from training if
any source is held out. Apply a source boost once if any training source
matches. Files of raw texts lack station identities and cannot be split by
station. No model was retrained for this trial.
