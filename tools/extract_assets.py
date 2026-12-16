#!/usr/bin/env python3
"""
Miami Nights: Life in the Spotlight (NDS/DSiWare KMEV) Asset Extractor
Extracts NitroFS files, 5-language string tables (3.bar), .bar subfiles,
SADL definitions, and WAV audio from shutter_sound_32730.wav & SDAT.
"""
import json
import os
import struct
import sys

ROM_PATH = "user_uploaded_files/ttl=63d/user_uploaded/Miami Nights - Life in the Spotlight! (Europe, Australia) (En,Fr,De,Es).nds"
OUT_DIR = "assets"


def parse_nitrofs(data: bytes):
    fnt_off, fnt_size = struct.unpack_from("<II", data, 0x40)
    fat_off, fat_size = struct.unpack_from("<II", data, 0x48)
    fat = [struct.unpack_from("<II", data, fat_off + i * 8) for i in range(fat_size // 8)]
    files = {}

    def walk(dir_id: int, prefix: str):
        idx = dir_id & 0xFFF
        sub_off, first_id, _ = struct.unpack_from("<IHH", data, fnt_off + idx * 8)
        pos = fnt_off + sub_off
        fid = first_id
        while True:
            hdr = data[pos]
            pos += 1
            if hdr == 0:
                break
            is_dir = (hdr & 0x80) != 0
            nlen = hdr & 0x7F
            name = data[pos:pos + nlen].decode("ascii", errors="replace")
            pos += nlen
            full = f"{prefix}/{name}" if prefix else name
            if is_dir:
                sub_id = struct.unpack_from("<H", data, pos)[0]
                pos += 2
                walk(sub_id, full)
            else:
                s, e = fat[fid]
                files[full] = data[s:e]
                fid += 1

    walk(0xF000, "")
    return files


def parse_bar(blob: bytes):
    cnt = struct.unpack_from("<I", blob, 0)[0]
    ends = struct.unpack_from(f"<{cnt}I", blob, 4)
    base = 4 + cnt * 4
    entries = []
    prev = 0
    for end in ends:
        entries.append(blob[base + prev:base + end])
        prev = end
    return entries


def parse_string_table(entry: bytes):
    # Byte 0: compression flag (0x00 = raw)
    if entry[0] != 0:
        raise ValueError(f"Unsupported string table compression: {entry[0]:#x}")
    cnt = struct.unpack_from("<I", entry, 1)[0]
    ends = struct.unpack_from(f"<{cnt}I", entry, 5)
    base = 5 + cnt * 4
    strings = []
    prev = 0
    for end in ends:
        raw = entry[base + prev:base + end]
        strings.append(raw.rstrip(b"\x00").decode("cp1252", errors="replace"))
        prev = end
    return strings


def main():
    if not os.path.exists(ROM_PATH):
        print(f"ERROR: ROM not found at {ROM_PATH}", file=sys.stderr)
        sys.exit(1)

    with open(ROM_PATH, "rb") as f:
        rom = f.read()

    os.makedirs(f"{OUT_DIR}/text", exist_ok=True)
    os.makedirs(f"{OUT_DIR}/audio", exist_ok=True)
    os.makedirs(f"{OUT_DIR}/raw_bar", exist_ok=True)
    os.makedirs(f"{OUT_DIR}/data", exist_ok=True)

    files = parse_nitrofs(rom)
    print(f"Parsed {len(files)} NitroFS files from ROM.")

    # 1. Extract string tables from 3.bar
    langs = ["en", "fr", "es", "de", "it"]
    bar3 = parse_bar(files["3.bar"])
    for i, lang in enumerate(langs):
        if i < len(bar3):
            strs = parse_string_table(bar3[i])
            out_json = f"{OUT_DIR}/text/strings_{lang}.json"
            with open(out_json, "w", encoding="utf-8") as jf:
                json.dump(strs, jf, ensure_ascii=False, indent=2)
            print(f"  Extracted {len(strs)} strings -> {out_json}")

    # 2. Extract audio files
    with open(f"{OUT_DIR}/audio/shutter_sound_32730.wav", "wb") as wf:
        wf.write(files["shutter_sound_32730.wav"])
    with open(f"{OUT_DIR}/audio/MIAMI_NIGHTS_DSI.sadl", "wb") as sf:
        sf.write(files["MIAMI_NIGHTS_DSI.sadl"])
    with open(f"{OUT_DIR}/audio/MIAMI_NIGHTS_DSI.sdat", "wb") as df:
        df.write(files["MIAMI_NIGHTS_DSI.sdat"])
    print("  Extracted audio: shutter_sound_32730.wav, MIAMI_NIGHTS_DSI.sadl, MIAMI_NIGHTS_DSI.sdat")

    # 3. Extract all .bar sub-entries into raw_bar/<n>/<idx>.bin
    total_sub = 0
    for i in range(20):
        name = f"{i}.bar"
        if name in files:
            sub_dir = f"{OUT_DIR}/raw_bar/{i}"
            os.makedirs(sub_dir, exist_ok=True)
            entries = parse_bar(files[name])
            for j, e in enumerate(entries):
                ext = "bspr" if len(e) >= 4 and e[:4] == b"\x00\xdf\x03\x01" else "bin"
                with open(f"{sub_dir}/{j:02d}.{ext}", "wb") as bf:
                    bf.write(e)
                total_sub += 1
    print(f"  Extracted {total_sub} sub-entries from 0.bar..19.bar into {OUT_DIR}/raw_bar/")


if __name__ == "__main__":
    main()
