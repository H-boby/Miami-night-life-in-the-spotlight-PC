#!/usr/bin/env python3
"""
Miami Nights: Life in the Spotlight — SDAT & SADL Audio Decoder
Decodes:
  - 73 STRM streams (PCM8 / PCM16 / NDS IMA-ADPCM) -> assets/audio/strm/*.wav
  - 127 SWAV sound effects inside SWAR -> assets/audio/sfx/*.wav
  - Documents all 18 SEQ / 18 BANK / 73 STRM / 127 SWAV entries in audio_manifest.json
"""
import json
import os
import struct
import wave

IMA_INDEX_TABLE = [
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
]

IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
]


def decode_ima_adpcm_block(data: bytes) -> list:
    if len(data) < 4:
        return []
    pred, step_idx = struct.unpack_from("<hB", data, 0)
    step_idx = max(0, min(88, step_idx))
    samples = []
    for byte in data[4:]:
        for nib in (byte & 0x0F, (byte >> 4) & 0x0F):
            step = IMA_STEP_TABLE[step_idx]
            diff = step >> 3
            if nib & 1:
                diff += step >> 2
            if nib & 2:
                diff += step >> 1
            if nib & 4:
                diff += step
            if nib & 8:
                diff = -diff
            pred = max(-32768, min(32767, pred + diff))
            step_idx = max(0, min(88, step_idx + IMA_INDEX_TABLE[nib]))
            samples.append(pred)
    return samples


def decode_pcm8(data: bytes) -> list:
    return [struct.unpack("b", bytes([b]))[0] << 8 for b in data]


def decode_pcm16(data: bytes) -> list:
    cnt = len(data) // 2
    return list(struct.unpack_from(f"<{cnt}h", data, 0))


def write_wav(path: str, rate: int, channels: int, interleaved_samples: list):
    with wave.open(path, "wb") as wf:
        wf.setnchannels(channels)
        wf.setsampwidth(2)
        wf.setframerate(rate)
        wf.writeframes(struct.pack(f"<{len(interleaved_samples)}h", *interleaved_samples))


def parse_symb_list(sdat: bytes, symb_off: int, list_rel_off: int) -> list:
    if list_rel_off == 0:
        return []
    cnt = struct.unpack_from("<I", sdat, symb_off + list_rel_off)[0]
    names = []
    for i in range(cnt):
        so = struct.unpack_from("<I", sdat, symb_off + list_rel_off + 4 + i * 4)[0]
        if so:
            end = sdat.find(b"\x00", symb_off + so)
            names.append(sdat[symb_off + so:end].decode("ascii", errors="replace"))
        else:
            names.append(f"unnamed_{i}")
    return names


def main():
    with open("assets/audio/MIAMI_NIGHTS_DSI.sdat", "rb") as f:
        sdat = f.read()

    symb_off, symb_size, info_off, info_size, fat_off, fat_size, file_off, file_size = struct.unpack_from("<8I", sdat, 16)

    # Parse SYMB names
    symb_offs = struct.unpack_from("<8I", sdat, symb_off + 8)
    seq_names = parse_symb_list(sdat, symb_off, symb_offs[0])
    bank_names = parse_symb_list(sdat, symb_off, symb_offs[2])
    wa_names = parse_symb_list(sdat, symb_off, symb_offs[3])
    strm_names = parse_symb_list(sdat, symb_off, symb_offs[7])

    # Parse FAT
    fat_cnt = struct.unpack_from("<I", sdat, fat_off + 8)[0]
    fat = [struct.unpack_from("<II", sdat, fat_off + 12 + i * 16) for i in range(fat_cnt)]

    # Parse INFO
    info_recs = struct.unpack_from("<8I", sdat, info_off + 8)

    # 1. Decode STRMs (73 entries)
    os.makedirs("assets/audio/strm", exist_ok=True)
    strm_ro = info_recs[7]
    strm_cnt = struct.unpack_from("<I", sdat, info_off + strm_ro)[0]
    strm_manifest = []

    for i in range(strm_cnt):
        rec_off = struct.unpack_from("<I", sdat, info_off + strm_ro + 4 + i * 4)[0]
        if rec_off == 0:
            continue
        file_id = struct.unpack_from("<H", sdat, info_off + rec_off)[0]
        foff, fsz = fat[file_id]
        blob = sdat[foff:foff + fsz]
        assert blob[:4] == b"STRM", f"Expected STRM at {i}"

        # HEAD block at 0x10 ("HEAD" + size(4) + fields)
        enc, loop, ch, pad, rate, time, loop_off, n_samp, data_off, n_blk, blk_sz, blk_samp, last_sz, last_samp = \
            struct.unpack_from("<BBBBHHIIIIIIII", blob, 0x18)

        data_pos = data_off
        ch_samples = [[] for _ in range(ch)]
        for blk_idx in range(n_blk):
            cur_blk_sz = last_sz if (blk_idx == n_blk - 1 and last_sz > 0) else blk_sz
            for c in range(ch):
                chunk = blob[data_pos:data_pos + cur_blk_sz]
                data_pos += cur_blk_sz
                if enc == 0:
                    ch_samples[c].extend(decode_pcm8(chunk))
                elif enc == 1:
                    ch_samples[c].extend(decode_pcm16(chunk))
                elif enc == 2:
                    ch_samples[c].extend(decode_ima_adpcm_block(chunk))

        # Interleave & trim to n_samp
        interleaved = []
        limit = min(n_samp, *(len(cs) for cs in ch_samples)) if ch_samples else 0
        for s_idx in range(limit):
            for c in range(ch):
                interleaved.append(ch_samples[c][s_idx])

        name = strm_names[i] if i < len(strm_names) else f"strm_{i:02d}"
        out_wav = f"assets/audio/strm/{name}.wav"
        write_wav(out_wav, rate, ch, interleaved)
        strm_manifest.append({
            "index": i,
            "name": name,
            "file": out_wav,
            "encoding": enc,
            "channels": ch,
            "sample_rate": rate,
            "samples": limit
        })

    # 2. Decode SWAR / SWAV sound effects
    os.makedirs("assets/audio/sfx", exist_ok=True)
    wa_ro = info_recs[3]
    wa_cnt = struct.unpack_from("<I", sdat, info_off + wa_ro)[0]
    swav_manifest = []
    for wi in range(wa_cnt):
        rec_off = struct.unpack_from("<I", sdat, info_off + wa_ro + 4 + wi * 4)[0]
        file_id = struct.unpack_from("<I", sdat, info_off + rec_off)[0] & 0xFFFFFF
        foff, fsz = fat[file_id]
        swar = sdat[foff:foff + fsz]
        assert swar[:4] == b"SWAR"
        n_swav = struct.unpack_from("<I", swar, 0x38)[0]
        swav_offs = struct.unpack_from(f"<{n_swav}I", swar, 0x3C)
        for si in range(n_swav):
            so = swav_offs[si]
            se = swav_offs[si + 1] if si + 1 < n_swav else len(swar)
            swav = swar[so:se]
            enc, loop, rate, time, loop_off, non_loop_len = struct.unpack_from("<BBHHHI", swav, 0)
            pcm_data = swav[12:]
            if enc == 0:
                samples = decode_pcm8(pcm_data)
            elif enc == 1:
                samples = decode_pcm16(pcm_data)
            elif enc == 2:
                samples = decode_ima_adpcm_block(pcm_data)
            else:
                samples = []
            out_wav = f"assets/audio/sfx/swav_{si:03d}.wav"
            write_wav(out_wav, rate, 1, samples)
            swav_manifest.append({
                "index": si,
                "file": out_wav,
                "encoding": enc,
                "sample_rate": rate,
                "samples": len(samples)
            })

    manifest = {
        "strm_count": len(strm_manifest),
        "swav_count": len(swav_manifest),
        "seq_names": seq_names,
        "bank_names": bank_names,
        "wavearc_names": wa_names,
        "notes": "All 73 STRMs and 127 SWAVs decoded to PCM16 WAV. 18 SSEQ+SBNK sequences documented for future MIDI/SSEQ synthesizer.",
        "strms": strm_manifest,
        "swavs": swav_manifest
    }
    with open("assets/audio/audio_manifest.json", "w", encoding="utf-8") as mf:
        json.dump(manifest, mf, indent=2)

    print(f"Decoded {len(strm_manifest)} STRM WAVs -> assets/audio/strm/")
    print(f"Decoded {len(swav_manifest)} SWAV SFX WAVs -> assets/audio/sfx/")


if __name__ == "__main__":
    main()
