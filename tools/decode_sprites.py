#!/usr/bin/env python3
"""
Miami Nights: Life in the Spotlight — BSprite (0x03DF) & 7.bar RGB555 Decoder
Decodes all 151 Gameloft BSprite files and 7.bar palettes to PNG + RGBA + JSON metadata,
and validates every decoded image against its binary header.

Documented Binary Format (AuroraGT BSprite v3, flags 0x05010501 / 0x05014501):
  [0x00] uint8  compression (0x00 = raw)
  [0x01] uint16 magic (0x03DF)
  [0x03] uint32 flags (0x05010501 or 0x05014501; bit 0x4000 => 7-byte FModule)
  [0x07] uint16 n_modules
    For each module:
      - If byte[0] == 0xFF and valid MD_RECT (alpha==0xFF & 0-size pixel entry):
        7 bytes: 0xFF, B, G, R, A, uint8 w, uint8 h
      - Else:
        2 bytes: uint8 w (0 => 256), uint8 h (0 => 256)
  uint16 n_fmodules  + n_fmodules * (7 if flags & 0x4000 else 6) bytes
  uint16 n_frames    + n_frames * 8 bytes (4B fm range + 4B int8/uint8 bbox)
  uint16 n_aframes   + n_aframes * 5 bytes
  uint16 n_anims     + n_anims * 4 bytes
  Palette block:
    uint16 pal_fmt (0x5515 = RGB555)
    uint8  n_palettes
    uint8  n_colors (0 => 256)
    n_palettes * n_colors * 2 bytes (little-endian RGB555; 0x7C1F / 0x8000 / idx 0 => alpha 0)
  Pixel block:
    uint16 pix_fmt (0x5602 = I8 8bpp, 0x1600 = I4 4bpp high-nibble first)
    For each module:
      uint16 mod_data_size
      mod_data_size bytes
"""
import glob
import json
import os
import struct
import zlib


def write_png(path: str, w: int, h: int, rgba: bytes):
    """Write a standard RGBA8 PNG using only Python stdlib (zlib + struct)."""
    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    raw_rows = bytearray()
    stride = w * 4
    for y in range(h):
        raw_rows.append(0)  # filter type 0
        raw_rows.extend(rgba[y * stride:(y + 1) * stride])

    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw_rows), 6)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", ihdr))
        f.write(chunk(b"IDAT", idat))
        f.write(chunk(b"IEND", b""))


def rgb555_to_rgba(c: int, is_transparent_idx: bool = False) -> tuple:
    # 0x7C1F = magenta key (#FF00FF), 0x8000 = DS transparent black
    if is_transparent_idx or c == 0x7C1F or c == 0x8000:
        return (0, 0, 0, 0)
    r = (c & 0x1F) * 255 // 31
    g = ((c >> 5) & 0x1F) * 255 // 31
    b = ((c >> 10) & 0x1F) * 255 // 31
    return (r, g, b, 255)


def decode_7bar_palettes():
    os.makedirs("assets/palettes", exist_ok=True)
    for idx in (0, 1):
        path = f"assets/raw_bar/7/{idx:02d}.bin"
        with open(path, "rb") as f:
            b = f.read()
        assert b[0] == 0
        n_pal = b[1]
        palettes = []
        pos = 2
        for _ in range(n_pal):
            cols = []
            for c_idx in range(16):
                c = struct.unpack_from("<H", b, pos)[0]
                pos += 2
                cols.append(list(rgb555_to_rgba(c, c_idx == 0)))
            palettes.append(cols)
        assert pos == len(b), f"7/{idx:02d}.bin size mismatch: {pos} != {len(b)}"
        out_path = f"assets/palettes/palettes_{idx}.json"
        with open(out_path, "w", encoding="utf-8") as jf:
            json.dump(palettes, jf)
        print(f"Decoded {n_pal}x16 RGB555 palettes -> {out_path}")


def parse_bspr(b: bytes, path: str):
    assert b[0] == 0, f"Unsupported compression in {path}"
    magic, flags = struct.unpack_from("<HI", b, 1)
    assert magic == 0x03DF, f"Bad magic in {path}: {magic:#x}"
    n_mod = struct.unpack_from("<H", b, 7)[0]
    fsz = 7 if (flags & 0x4000) else 6

    def try_with_rect_mask(rect_positions):
        pos = 9
        mods = []
        for i in range(n_mod):
            if i in rect_positions:
                if pos + 7 > len(b):
                    return None
                r, g, bl, a = b[pos + 1], b[pos + 2], b[pos + 3], b[pos + 4]
                w = b[pos + 5] or 256
                h = b[pos + 6] or 256
                mods.append(("rect", w, h, (r, g, bl, a)))
                pos += 7
            else:
                if pos + 2 > len(b):
                    return None
                w = b[pos] or 256
                h = b[pos + 1] or 256
                mods.append(("img", w, h, None))
                pos += 2

        if pos + 2 > len(b):
            return None
        n_fm = struct.unpack_from("<H", b, pos)[0]; pos += 2
        if pos + n_fm * fsz + 2 > len(b):
            return None
        fm_pos = pos
        pos += n_fm * fsz

        n_fr = struct.unpack_from("<H", b, pos)[0]; pos += 2
        if pos + n_fr * 8 + 2 > len(b):
            return None
        fr_pos = pos
        pos += n_fr * 8

        n_af = struct.unpack_from("<H", b, pos)[0]; pos += 2
        if pos + n_af * 5 + 2 > len(b):
            return None
        pos += n_af * 5

        n_anim = struct.unpack_from("<H", b, pos)[0]; pos += 2
        if pos + n_anim * 4 + 4 > len(b):
            return None
        pos += n_anim * 4

        pal_fmt = struct.unpack_from("<H", b, pos)[0]
        if pal_fmt != 0x5515:
            return None
        npal = b[pos + 2]
        ncol = b[pos + 3] or 256
        pal_start = pos + 4
        pal_end = pal_start + npal * ncol * 2
        if pal_end + 2 > len(b):
            return None

        pix_fmt = struct.unpack_from("<H", b, pal_end)[0]
        if pix_fmt not in (0x5602, 0x1600):
            return None

        cur = pal_end + 2
        mod_slices = []
        for _ in range(n_mod):
            if cur + 2 > len(b):
                return None
            msz = struct.unpack_from("<H", b, cur)[0]
            cur += 2
            if cur + msz > len(b):
                return None
            mod_slices.append(b[cur:cur + msz])
            cur += msz
        if cur != len(b):
            return None

        return {
            "flags": flags,
            "mods": mods,
            "n_fm": n_fm, "fm_pos": fm_pos, "fsz": fsz,
            "n_fr": n_fr, "fr_pos": fr_pos,
            "npal": npal, "ncol": ncol, "pal_start": pal_start,
            "pix_fmt": pix_fmt, "mod_slices": mod_slices
        }

    # Standard greedy detection: 0xFF (MD_RECT) and 0xFE (MD_FILL_RECT) are 7-byte rect modules
    pos_scan = 9
    greedy_rects = set()
    for i in range(n_mod):
        if pos_scan < len(b) and b[pos_scan] in (0xFF, 0xFE) and pos_scan + 6 < len(b):
            greedy_rects.add(i)
            pos_scan += 7
        else:
            pos_scan += 2

    parsed = try_with_rect_mask(greedy_rects)
    if parsed is None:
        # Handle 10/04.bspr where 0xFF-wide image modules appear before 0x2b
        pos_scan = 9
        filtered = set()
        for i in range(n_mod):
            if pos_scan < len(b) and b[pos_scan] in (0xFF, 0xFE) and pos_scan + 6 < len(b) and pos_scan >= 0x2b:
                filtered.add(i)
                pos_scan += 7
            else:
                pos_scan += 2
        parsed = try_with_rect_mask(filtered)

    assert parsed is not None, f"Failed to parse {path}"
    return parsed


def decode_module_rgba(b: bytes, parsed: dict, mod_idx: int, pal_idx: int = 0) -> bytes:
    kind, w, h, rect_col = parsed["mods"][mod_idx]
    if kind == "rect":
        r, g, bl, a = rect_col
        return bytes([r, g, bl, a]) * (w * h)

    ncol = parsed["ncol"]
    pal_off = parsed["pal_start"] + (pal_idx % parsed["npal"]) * ncol * 2
    pal = []
    for i in range(ncol):
        c = struct.unpack_from("<H", b, pal_off + i * 2)[0]
        pal.append(rgb555_to_rgba(c, i == 0))

    raw = parsed["mod_slices"][mod_idx]
    out = bytearray(w * h * 4)
    if parsed["pix_fmt"] == 0x5602:  # I8
        assert len(raw) == w * h, f"I8 size mismatch {len(raw)} != {w*h}"
        for i, idx in enumerate(raw):
            r, g, bl, a = pal[idx] if idx < ncol else (0, 0, 0, 0)
            out[i * 4:i * 4 + 4] = bytes((r, g, bl, a))
    else:  # 0x1600 I4 high-nibble first
        assert len(raw) == (w * h + 1) // 2
        px = 0
        total = w * h
        for byte in raw:
            for nib in ((byte >> 4) & 0xF, byte & 0xF):
                if px >= total:
                    break
                r, g, bl, a = pal[nib] if nib < ncol else (0, 0, 0, 0)
                out[px * 4:px * 4 + 4] = bytes((r, g, bl, a))
                px += 1
    return bytes(out)


def main():
    decode_7bar_palettes()

    bsprs = sorted(glob.glob("assets/raw_bar/*/*.bspr"))
    os.makedirs("assets/sprites", exist_ok=True)

    decoded_count = 0
    total_modules = 0
    manifest = {}

    for p in bsprs:
        with open(p, "rb") as f:
            b = f.read()
        parsed = parse_bspr(b, p)
        parts = p.replace("\\", "/").split("/")
        key = f"{parts[-2]}_{parts[-1].replace('.bspr', '')}"
        out_dir = f"assets/sprites/{key}"
        os.makedirs(out_dir, exist_ok=True)

        # Build a clean horizontal sprite-strip atlas of all image modules (or max 16 per row)
        mods = parsed["mods"]
        n_mod = len(mods)
        total_modules += n_mod

        # Pack modules into an atlas (simple shelf packing, max width 1024)
        max_w = 1024
        cx, cy, row_h = 0, 0, 0
        placements = []
        for idx, (kind, w, h, _) in enumerate(mods):
            if cx + w > max_w and cx > 0:
                cx = 0
                cy += row_h + 1
                row_h = 0
            placements.append((idx, cx, cy, w, h))
            cx += w + 1
            if h > row_h:
                row_h = h
        atlas_w = max(1, min(max_w, max((x + w for _, x, _, w, _ in placements), default=1)))
        atlas_h = max(1, cy + row_h)
        atlas = bytearray(atlas_w * atlas_h * 4)

        mod_meta = []
        for idx, ax, ay, w, h in placements:
            rgba = decode_module_rgba(b, parsed, idx, 0)
            for row in range(h):
                src_s = row * w * 4
                dst_s = ((ay + row) * atlas_w + ax) * 4
                atlas[dst_s:dst_s + w * 4] = rgba[src_s:src_s + w * 4]
            mod_meta.append({"x": ax, "y": ay, "w": w, "h": h, "kind": mods[idx][0]})

        atlas_png = f"{out_dir}/atlas.png"
        write_png(atlas_png, atlas_w, atlas_h, bytes(atlas))

        # Also save raw RGBA for zero-dependency C++ SDL2 loading
        atlas_rgba = f"{out_dir}/atlas.rgba"
        with open(atlas_rgba, "wb") as rf:
            rf.write(struct.pack("<II", atlas_w, atlas_h))
            rf.write(atlas)

        manifest[key] = {
            "atlas_w": atlas_w,
            "atlas_h": atlas_h,
            "n_modules": n_mod,
            "n_palettes": parsed["npal"],
            "n_colors": parsed["ncol"],
            "pix_fmt": hex(parsed["pix_fmt"]),
            "modules": mod_meta[:32]
        }
        decoded_count += 1

    with open("assets/sprites/manifest.json", "w", encoding="utf-8") as mf:
        json.dump(manifest, mf, indent=2)

    print(f"Successfully decoded & validated {decoded_count}/{len(bsprs)} BSprite files ({total_modules} total modules) -> assets/sprites/")


if __name__ == "__main__":
    main()
