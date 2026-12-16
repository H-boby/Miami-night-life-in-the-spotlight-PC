#!/usr/bin/env python3
"""
Miami Nights: Life in the Spotlight — SSEQ + SBNK Music Reconstructor
Parses all 18 SSEQ sequences and 18 SBNK instrument banks from MIAMI_NIGHTS_DSI.sdat,
binds original SWAV samples from WAVEARC[0], and renders each track to Stereo PCM16 WAV
in assets/audio/music/<SEQ_NAME>.wav.
"""
import json
import math
import os
import struct
import wave

SAMPLE_RATE = 22050
MAX_SECONDS = 32.0


def load_swav_samples():
    """Load the 127 decoded SWAV WAVs (mono int16) + their native sample rates."""
    swavs = []
    for i in range(127):
        path = f"assets/audio/sfx/swav_{i:03d}.wav"
        with wave.open(path, "rb") as wf:
            rate = wf.getframerate()
            frames = wf.readframes(wf.getnframes())
            cnt = len(frames) // 2
            samples = list(struct.unpack(f"<{cnt}h", frames))
            swavs.append((rate, samples))
    return swavs


def parse_sbnk(blob: bytes) -> dict:
    """Parse Nintendo DS SBNK instrument bank."""
    assert blob[:4] == b"SBNK"
    n_inst = struct.unpack_from("<I", blob, 0x38)[0]
    insts = {}
    for i in range(n_inst):
        rec = struct.unpack_from("<I", blob, 0x3C + i * 4)[0]
        f_type = rec & 0xFF
        off = rec >> 8
        if f_type == 0 or off == 0:
            continue
        if f_type in (1, 2, 3, 4):
            swav_id, wa_id, base_note, att, dec, sus, rel, pan = struct.unpack_from("<HHBBBBBB", blob, off)
            insts[i] = ("single", (swav_id, base_note, pan))
        elif f_type == 16:  # Drumset
            lo, hi = blob[off], blob[off + 1]
            entries = {}
            p = off + 2
            for note in range(lo, hi + 1):
                if p + 12 > len(blob):
                    break
                # 2-byte unknown/type + 10-byte NoteParam
                swav_id, wa_id, base_note, att, dec, sus, rel, pan = struct.unpack_from("<HHBBBBBB", blob, p + 2)
                entries[note] = (swav_id, base_note, pan)
                p += 12
            insts[i] = ("drum", entries)
        elif f_type == 17:  # Keysplit
            regions = list(blob[off:off + 8])
            entries = []
            p = off + 8
            prev = -1
            for r in regions:
                if r == 0 or r == prev:
                    continue
                prev = r
                if p + 12 > len(blob):
                    break
                swav_id, wa_id, base_note, att, dec, sus, rel, pan = struct.unpack_from("<HHBBBBBB", blob, p + 2)
                entries.append((r, (swav_id, base_note, pan)))
                p += 12
            insts[i] = ("split", entries)
    return insts


def read_varlen(data: bytes, pos: int):
    val = 0
    for _ in range(4):
        if pos >= len(data):
            break
        b = data[pos]
        pos += 1
        val = (val << 7) | (b & 0x7F)
        if not (b & 0x80):
            break
    return val, pos


def read_u24(data: bytes, pos: int):
    return data[pos] | (data[pos + 1] << 8) | (data[pos + 2] << 16)


def parse_sseq_events(seq_data: bytes, start_off: int = 0):
    """Parse SSEQ track bytecode into timed note events across opened tracks."""
    tracks = {0: start_off}
    events = []  # (time_sec, prog, note, vel, dur_sec, pan)

    # First pass on track 0 to discover OpenTrack (0x93) and tempo (0xE1)
    tempo_bpm = 120.0
    max_ticks = int(MAX_SECONDS * 48 * (tempo_bpm / 60.0))

    active_tracks = [0]
    visited_tracks = set()

    while active_tracks:
        tid = active_tracks.pop(0)
        if tid in visited_tracks or tid not in tracks:
            continue
        visited_tracks.add(tid)

        pos = tracks[tid]
        tick = 0
        prog = 0
        vol = 100
        pan = 64
        transpose = 0
        call_stack = []
        loops_taken = 0
        steps = 0

        while pos < len(seq_data) and tick < max_ticks and steps < 20000:
            steps += 1
            op = seq_data[pos]
            pos += 1

            if op < 0x80:
                vel = seq_data[pos] if pos < len(seq_data) else 100
                pos += 1
                dur, pos = read_varlen(seq_data, pos)
                t_sec = tick / (48.0 * (tempo_bpm / 60.0))
                d_sec = max(0.05, min(4.0, dur / (48.0 * (tempo_bpm / 60.0))))
                if t_sec < MAX_SECONDS:
                    events.append((t_sec, prog, op + transpose, (vel * vol) / 16129.0, d_sec, pan))
            elif op == 0x80:  # Rest
                wait, pos = read_varlen(seq_data, pos)
                tick += wait
            elif op == 0x81:  # Program change
                p, pos = read_varlen(seq_data, pos)
                prog = p & 0x7F
            elif op == 0x93:  # Open track
                sub_id = seq_data[pos]
                sub_off = read_u24(seq_data, pos + 1)
                pos += 4
                if sub_id not in tracks:
                    tracks[sub_id] = sub_off
                    active_tracks.append(sub_id)
            elif op == 0x94:  # Jump
                target = read_u24(seq_data, pos)
                pos += 3
                if loops_taken < 1 and target < pos:
                    loops_taken += 1
                    pos = target
                else:
                    break
            elif op == 0x95:  # Call
                target = read_u24(seq_data, pos)
                pos += 3
                call_stack.append(pos)
                pos = target
            elif op == 0xA0:  # Random (skip)
                pos += 5
            elif op == 0xA1:  # Variable
                pos += 3
            elif op == 0xA2:  # If
                pass
            elif 0xB0 <= op <= 0xBD:
                pos += 3
            elif op == 0xC0:  # Pan
                pan = seq_data[pos]; pos += 1
            elif op == 0xC1:  # Volume
                vol = seq_data[pos]; pos += 1
            elif op == 0xC2:  # Master Vol
                pos += 1
            elif op == 0xC3:  # Transpose
                transpose = struct.unpack("b", bytes([seq_data[pos]]))[0]
                pos += 1
            elif 0xC4 <= op <= 0xCF:
                pos += 1
            elif 0xD0 <= op <= 0xDF:
                pos += 2
            elif op == 0xE0:
                pos += 2
            elif op == 0xE1:  # Tempo
                tempo_bpm = max(40.0, min(240.0, float(struct.unpack_from("<H", seq_data, pos)[0])))
                max_ticks = int(MAX_SECONDS * 48 * (tempo_bpm / 60.0))
                pos += 2
            elif op == 0xE2:
                pos += 2
            elif op == 0xE3:
                pos += 2
            elif op == 0xFC:  # Loop end
                pass
            elif op == 0xFD:  # Return
                if call_stack:
                    pos = call_stack.pop()
                else:
                    break
            elif op == 0xFE:  # Alloc tracks
                pos += 2
            elif op == 0xFF:  # End of track
                break
            else:
                break

    return events


def lookup_inst(bank: dict, prog: int, note: int):
    entry = bank.get(prog)
    if not entry:
        return None
    kind, data = entry
    if kind == "single":
        return data
    if kind == "drum":
        return data.get(note)
    if kind == "split":
        for limit, param in data:
            if note <= limit:
                return param
        return data[-1][1] if data else None
    return None


def render_track(events: list, bank: dict, swavs: list, master_vol: float) -> list:
    total_frames = int(MAX_SECONDS * SAMPLE_RATE)
    buf_l = [0.0] * total_frames
    buf_r = [0.0] * total_frames

    for t_sec, prog, note, gain, dur_sec, pan in events:
        param = lookup_inst(bank, prog, note)
        if not param:
            continue
        swav_id, base_note, inst_pan = param
        if swav_id >= len(swavs):
            continue
        swav_rate, swav_pcm = swavs[swav_id]
        if not swav_pcm:
            continue

        pitch_ratio = (swav_rate / SAMPLE_RATE) * (2.0 ** ((note - base_note) / 12.0))
        start_frame = int(t_sec * SAMPLE_RATE)
        dur_frames = min(int(dur_sec * SAMPLE_RATE), total_frames - start_frame)
        if dur_frames <= 0:
            continue

        p_norm = ((pan if pan != 64 else inst_pan) / 127.0)
        g_l = gain * master_vol * (1.0 - p_norm * 0.5) * 0.35
        g_r = gain * master_vol * (0.5 + p_norm * 0.5) * 0.35

        src_len = len(swav_pcm)
        src_pos = 0.0
        fade_len = min(256, dur_frames // 4 + 1)

        for i in range(dur_frames):
            idx = int(src_pos)
            if idx >= src_len:
                break
            env = 1.0
            if i > dur_frames - fade_len:
                env = (dur_frames - i) / float(fade_len)
            s = (swav_pcm[idx] / 32768.0) * env
            buf_l[start_frame + i] += s * g_l
            buf_r[start_frame + i] += s * g_r
            src_pos += pitch_ratio

    # Soft-clip & interleave
    out = []
    for i in range(total_frames):
        l = max(-1.0, min(1.0, buf_l[i]))
        r = max(-1.0, min(1.0, buf_r[i]))
        out.append(int(l * 32767.0))
        out.append(int(r * 32767.0))
    return out


def main():
    with open("assets/audio/MIAMI_NIGHTS_DSI.sdat", "rb") as f:
        sdat = f.read()

    symb_off, _, info_off, _, fat_off, _, _, _ = struct.unpack_from("<8I", sdat, 16)
    fat_cnt = struct.unpack_from("<I", sdat, fat_off + 8)[0]
    fat = [struct.unpack_from("<II", sdat, fat_off + 12 + i * 16) for i in range(fat_cnt)]
    info_recs = struct.unpack_from("<8I", sdat, info_off + 8)
    symb_offs = struct.unpack_from("<8I", sdat, symb_off + 8)

    # Parse SEQ names
    seq_ro_sym = symb_offs[0]
    seq_cnt_sym = struct.unpack_from("<I", sdat, symb_off + seq_ro_sym)[0]
    seq_names = []
    for i in range(seq_cnt_sym):
        so = struct.unpack_from("<I", sdat, symb_off + seq_ro_sym + 4 + i * 4)[0]
        end = sdat.find(b"\x00", symb_off + so)
        seq_names.append(sdat[symb_off + so:end].decode("ascii", errors="replace"))

    # Parse all 18 SBNKs
    bnk_ro = info_recs[2]
    bnk_cnt = struct.unpack_from("<I", sdat, info_off + bnk_ro)[0]
    banks = {}
    for i in range(bnk_cnt):
        ro = struct.unpack_from("<I", sdat, info_off + bnk_ro + 4 + i * 4)[0]
        file_id = struct.unpack_from("<H", sdat, info_off + ro)[0]
        foff, fsz = fat[file_id]
        banks[i] = parse_sbnk(sdat[foff:foff + fsz])

    swavs = load_swav_samples()
    os.makedirs("assets/audio/music", exist_ok=True)

    # Render all 18 SSEQs
    seq_ro = info_recs[0]
    seq_cnt = struct.unpack_from("<I", sdat, info_off + seq_ro)[0]
    rendered = []

    for i in range(seq_cnt):
        ro = struct.unpack_from("<I", sdat, info_off + seq_ro + 4 + i * 4)[0]
        file_id, unk, bank_id, vol, cpr, ppr, ply = struct.unpack_from("<HHHBBBB", sdat, info_off + ro)
        foff, fsz = fat[file_id]
        blob = sdat[foff:foff + fsz]
        data_off = struct.unpack_from("<I", blob, 0x18)[0]
        seq_data = blob[data_off:]

        events = parse_sseq_events(seq_data, 0)
        pcm = render_track(events, banks.get(bank_id, {}), swavs, vol / 127.0)
        name = seq_names[i] if i < len(seq_names) else f"SEQ_{i:02d}"
        out_wav = f"assets/audio/music/{name}.wav"
        with wave.open(out_wav, "wb") as wf:
            wf.setnchannels(2)
            wf.setsampwidth(2)
            wf.setframerate(SAMPLE_RATE)
            wf.writeframes(struct.pack(f"<{len(pcm)}h", *pcm))
        rendered.append({"index": i, "name": name, "bank_id": bank_id, "events": len(events), "file": out_wav})
        print(f"  Rendered {name:28s} (bank={bank_id:2d}, events={len(events):4d}) -> {out_wav}")

    with open("assets/audio/music/music_manifest.json", "w", encoding="utf-8") as mf:
        json.dump(rendered, mf, indent=2)
    print(f"Successfully reconstructed {len(rendered)}/18 original SSEQ+SBNK music tracks!")


if __name__ == "__main__":
    main()
