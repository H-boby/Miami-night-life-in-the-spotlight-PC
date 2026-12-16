#!/usr/bin/env python3
"""
Miami Nights: Life in the Spotlight — 13.bar (40 Rooms) & 4.bar (NPCs/Objects/Shops) Decoder
Decodes:
  - 13.bar[0..39]: 40 room layouts (tagged int16 records: pos += 1 + tag * 2)
  - 4.bar[2]: 59 NPC/character templates (stats, appearance, topic preferences)
  - 4.bar[5]: 55 object/action definitions
  - 4.bar[6]: 19 shop/catalog entries
"""
import glob
import json
import os
import struct


def decode_13bar():
    files = sorted(glob.glob("assets/raw_bar/13/*.bin"))
    rooms = []
    for idx, p in enumerate(files):
        with open(p, "rb") as f:
            b = f.read()
        if len(b) == 0:
            rooms.append({"room_index": idx, "byte_size": 0, "objects": []})
            continue
        assert b[0] == 0, f"Unexpected compression in {p}"
        pos = 1
        objs = []
        while pos < len(b):
            tag = b[pos]
            pos += 1
            words = list(struct.unpack_from(f"<{tag}h", b, pos))
            pos += tag * 2
            obj_id = words[0] if len(words) > 0 else 0
            x = words[1] if len(words) > 1 else 0
            y = words[2] if len(words) > 2 else 0
            objs.append({
                "tag": tag,
                "obj_id": obj_id,
                "x": x,
                "y": y,
                "extra": words[3:]
            })
        assert pos == len(b), f"13/{idx:02d}.bin parse mismatch: {pos} != {len(b)}"
        rooms.append({
            "room_index": idx,
            "byte_size": len(b),
            "objects": objs
        })
    return rooms


def parse_offset_table(path: str):
    with open(path, "rb") as f:
        b = f.read()
    assert b[0] == 0
    cnt = b[1]
    offs = struct.unpack_from(f"<{cnt}H", b, 2)
    records = []
    for i in range(cnt):
        s = offs[i]
        e = offs[i + 1] if i + 1 < cnt else len(b)
        records.append(b[s:e])
    return records


def decode_4bar():
    # 4/02.bin: 59 NPC / character definitions
    npc_recs = parse_offset_table("assets/raw_bar/4/02.bin")
    npcs = []
    for idx, rec in enumerate(npc_recs):
        # First 2 bytes: string/portrait ID, tail contains liked/disliked topic string IDs (83..94)
        str_hint = rec[0]
        # Extract topic string IDs from the tail (bytes in range 83..94)
        tail = list(rec[-14:])
        topics = [t for t in tail if 83 <= t <= 94]
        npcs.append({
            "npc_index": idx,
            "str_hint": str_hint,
            "byte_len": len(rec),
            "topics": topics,
            "raw_head": list(rec[:24])
        })

    # 4/05.bin: 55 object interaction definitions
    obj_recs = parse_offset_table("assets/raw_bar/4/05.bin")
    objects = []
    for idx, rec in enumerate(obj_recs):
        n_actions = rec[1] if len(rec) > 1 else 0
        objects.append({
            "object_index": idx,
            "n_actions": n_actions,
            "byte_len": len(rec),
            "raw": list(rec)
        })

    # 4/06.bin: 19 shop / catalog entries
    shop_recs = parse_offset_table("assets/raw_bar/4/06.bin")
    shops = []
    for idx, rec in enumerate(shop_recs):
        shops.append({
            "shop_index": idx,
            "byte_len": len(rec),
            "raw": list(rec)
        })

    return {"npcs": npcs, "objects": objects, "shops": shops}


def main():
    os.makedirs("assets/data", exist_ok=True)
    rooms = decode_13bar()
    with open("assets/data/rooms_13bar.json", "w", encoding="utf-8") as rf:
        json.dump(rooms, rf, indent=2)
    total_objs = sum(len(r["objects"]) for r in rooms)
    print(f"Decoded {len(rooms)} rooms ({total_objs} placed objects) -> assets/data/rooms_13bar.json")

    catalogs = decode_4bar()
    with open("assets/data/catalogs_4bar.json", "w", encoding="utf-8") as cf:
        json.dump(catalogs, cf, indent=2)
    print(f"Decoded 4.bar: {len(catalogs['npcs'])} NPCs, {len(catalogs['objects'])} object defs, {len(catalogs['shops'])} shops -> assets/data/catalogs_4bar.json")


if __name__ == "__main__":
    main()
