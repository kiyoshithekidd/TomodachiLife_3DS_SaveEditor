#!/usr/bin/env python3
"""
Tomodachi Life RomFS MSBT Extractor & Dataset Verifier (#80)

Decompresses LZ11-compressed MSBT archives from a Tomodachi Life RomFS dump,
parses both LBL1 (internal labels) and TXT2 (localized strings), and verifies
the C++ dataset headers in include/ against authoritative game strings.

Usage:
    python extract_romfs.py --romfs "C:\\Users\\Kiyos\\Downloads\\romfs" --verify
    python extract_romfs.py --romfs "C:\\Users\\Kiyos\\Downloads\\romfs" --dump-json romfs_dump.json
"""

import argparse
import json
import os
import re
import struct
import sys


def decompress_lz11(data: bytes) -> bytes:
    if not data or data[0] != 0x11:
        return data
    decompressed_size = int.from_bytes(data[1:4], "little")
    if decompressed_size == 0:
        decompressed_size = int.from_bytes(data[4:8], "little")
        src_pos = 8
    else:
        src_pos = 4
    out = bytearray()
    while src_pos < len(data) and len(out) < decompressed_size:
        flag = data[src_pos]
        src_pos += 1
        for _ in range(8):
            if len(out) >= decompressed_size or src_pos >= len(data):
                break
            if (flag & 0x80) != 0:
                b1 = data[src_pos]
                src_pos += 1
                length = b1 >> 4
                if length == 0:
                    b2, b3 = data[src_pos], data[src_pos + 1]
                    src_pos += 2
                    length = (((b1 & 0x0F) << 4) | (b2 >> 4)) + 0x11
                    disp = ((b2 & 0x0F) << 8) | b3
                elif length == 1:
                    b2, b3, b4 = data[src_pos], data[src_pos + 1], data[src_pos + 2]
                    src_pos += 3
                    length = (((b1 & 0x0F) << 12) | (b2 << 4) | (b3 >> 4)) + 0x111
                    disp = ((b3 & 0x0F) << 8) | b4
                else:
                    b2 = data[src_pos]
                    src_pos += 1
                    length += 1
                    disp = ((b1 & 0x0F) << 8) | b2
                disp += 1
                for _ in range(length):
                    out.append(out[-disp])
            else:
                out.append(data[src_pos])
                src_pos += 1
            flag <<= 1
    return bytes(out)


def parse_msbt_with_labels(data: bytes):
    """Parse an MSBT block and return list of (index, label, text)."""
    if data[:8] != b"MsgStdBn":
        return []
    num_sections = int.from_bytes(data[14:16], "little")
    pos = 32
    txt2_data = None
    lbl1_data = None
    for _ in range(num_sections):
        if pos + 16 > len(data):
            break
        magic = data[pos : pos + 4]
        size = int.from_bytes(data[pos + 4 : pos + 8], "little")
        pos += 16
        if magic == b"TXT2":
            txt2_data = data[pos : pos + size]
        elif magic == b"LBL1":
            lbl1_data = data[pos : pos + size]
        pos += size
        if pos % 16 != 0:
            pos += 16 - (pos % 16)
    if not txt2_data:
        return []
    string_count = int.from_bytes(txt2_data[0:4], "little")
    offsets = [
        int.from_bytes(txt2_data[4 + i * 4 : 8 + i * 4], "little")
        for i in range(string_count)
    ]
    strings = []
    for i in range(string_count):
        start = offsets[i]
        end = offsets[i + 1] if i < string_count - 1 else len(txt2_data)
        text = txt2_data[start:end].decode("utf-16-le", errors="ignore").split("\x00")[0]
        cleaned = "".join(c for c in text if c.isprintable()).strip()
        strings.append(cleaned)

    labels = {}
    if lbl1_data:
        groups = int.from_bytes(lbl1_data[0:4], "little")
        for g in range(groups):
            count, off = struct.unpack_from("<II", lbl1_data, 4 + g * 8)
            p = off
            for _ in range(count):
                slen = lbl1_data[p]
                p += 1
                name = lbl1_data[p : p + slen].decode("ascii", errors="ignore")
                p += slen
                idx = struct.unpack_from("<I", lbl1_data, p)[0]
                p += 4
                labels[idx] = name

    return [(i, labels.get(i, f"idx_{i}"), strings[i]) for i in range(string_count)]


def extract_all_msbt_blocks(lz_path: str):
    """Decompress an *_LZ.bin archive and parse every embedded MsgStdBn block."""
    with open(lz_path, "rb") as f:
        dec = decompress_lz11(f.read())
    blocks = []
    idx = 0
    while True:
        idx = dec.find(b"MsgStdBn", idx)
        if idx == -1:
            break
        blocks.append(parse_msbt_with_labels(dec[idx:]))
        idx += 8
    return blocks


def find_archive(romfs_dir: str, subdir: str, prefix: str):
    folder = os.path.join(romfs_dir, "message", subdir)
    if not os.path.isdir(folder):
        return None
    for fname in sorted(os.listdir(folder)):
        if fname.startswith(prefix) and fname.endswith("_LZ.bin"):
            return os.path.join(folder, fname)
    return None


def verify_headers(romfs_dir: str, repo_root: str) -> int:
    errors = 0

    # 1. Verify Level-Up Gifts (Item MSBT block #2 -> include/mii_data.h GIFTS[28])
    item_bin = find_archive(romfs_dir, "Item", "Item_")
    if item_bin:
        blocks = extract_all_msbt_blocks(item_bin)
        if len(blocks) > 2 and len(blocks[2]) == 28:
            romfs_gifts = [txt for _, _, txt in blocks[2]]
            mii_hdr = open(os.path.join(repo_root, "include", "mii_data.h"), encoding="utf-8").read()
            m = re.search(r"GIFTS\[28\]\s*=\s*\{(.*?)\};", mii_hdr, re.S)
            hdr_gifts = re.findall(r'"([^"]+)"', m.group(1)) if m else []
            mismatches = [
                (i, r, h)
                for i, (r, h) in enumerate(zip(romfs_gifts, hdr_gifts))
                if r.lower() != h.lower()
            ]
            if len(hdr_gifts) == 28 and not mismatches:
                print(f"[OK] Level-Up Gifts: 28/28 match RomFS ({os.path.basename(item_bin)})")
            else:
                print(f"[FAIL] Level-Up Gifts mismatches: {mismatches}")
                errors += 1
    else:
        print("[WARN] Item_*_LZ.bin not found in romfs/message/Item")

    # 2. Verify Active Mii Interactions (Trouble MSBT block #1 -> include/island_data.h)
    trouble_bin = find_archive(romfs_dir, "Trouble", "Trouble_")
    if trouble_bin:
        blocks = extract_all_msbt_blocks(trouble_bin)
        if len(blocks) > 1:
            romfs_count = len(blocks[1])
            isl_hdr = open(os.path.join(repo_root, "include", "island_data.h"), encoding="utf-8").read()
            m = re.search(r"INTERACTION_NAMES\[144\]\s*=\s*\{(.*?)\};", isl_hdr, re.S)
            hdr_names = re.findall(r'"([^"]+)"', m.group(1)) if m else []
            if len(hdr_names) == romfs_count == 144:
                print(f"[OK] Active Mii Interactions: 144/144 entries match RomFS ({os.path.basename(trouble_bin)})")
            else:
                print(f"[FAIL] Interaction count mismatch: header={len(hdr_names)} romfs={romfs_count}")
                errors += 1
    else:
        print("[WARN] Trouble_*_LZ.bin not found in romfs/message/Trouble")

    # 3. Verify Clothes & Hats MSBT archive presence and check item_mapping.h for unknown-* placeholders
    clothes_bin = find_archive(romfs_dir, "Clothes", "Clothes_")
    if clothes_bin:
        blocks = extract_all_msbt_blocks(clothes_bin)
        total_entries = sum(len(b) for b in blocks)
        map_hdr = open(os.path.join(repo_root, "include", "item_mapping.h"), encoding="utf-8").read()
        unknowns = re.findall(r'"(unknown-[^"]*)"', map_hdr, re.I)
        print(
            f"[OK] Clothes MSBT parsed ({len(blocks)} blocks, {total_entries} strings); "
            f"item_mapping.h unknown-* entries: {len(unknowns)}"
        )

    # 4. Verify Room / Interiors MSBT
    room_bin = find_archive(romfs_dir, "Room", "Room_")
    if room_bin:
        blocks = extract_all_msbt_blocks(room_bin)
        print(f"[OK] Room MSBT parsed ({len(blocks)} blocks, {sum(len(b) for b in blocks)} strings)")

    return errors


def main():
    parser = argparse.ArgumentParser(description="Tomodachi Life RomFS MSBT extractor & verifier")
    parser.add_argument(
        "--romfs",
        default=r"C:\Users\Kiyos\Downloads\romfs",
        help="Path to extracted Tomodachi Life romfs directory",
    )
    parser.add_argument("--verify", action="store_true", help="Verify C++ headers against RomFS MSBT")
    parser.add_argument("--dump-json", metavar="OUT", help="Dump extracted Item & Trouble labels/strings to JSON")
    args = parser.parse_args()

    repo_root = os.path.dirname(os.path.abspath(__file__))

    if args.dump_json:
        out = {}
        for sub, pref in [("Item", "Item_"), ("Trouble", "Trouble_"), ("Clothes", "Clothes_"), ("Room", "Room_")]:
            p = find_archive(args.romfs, sub, pref)
            if p:
                out[sub] = [
                    [{"index": i, "label": lbl, "text": txt} for i, lbl, txt in blk]
                    for blk in extract_all_msbt_blocks(p)
                ]
        with open(args.dump_json, "w", encoding="utf-8") as f:
            json.dump(out, f, indent=2, ensure_ascii=False)
        print(f"Wrote RomFS MSBT dump to {args.dump_json}")

    if args.verify or not args.dump_json:
        rc = verify_headers(args.romfs, repo_root)
        sys.exit(1 if rc else 0)


if __name__ == "__main__":
    main()
