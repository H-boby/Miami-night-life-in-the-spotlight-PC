#include "game/GameData.hpp"
#include "engine/JsonLite.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>

namespace miami {

bool GameData::loadStrings(const std::string& assetsDir, const std::string& lang) {
    std::string path = assetsDir + "/text/strings_" + lang + ".json";
    std::ifstream ifs(path);
    if (!ifs.is_open() && lang != "en") {
        path = assetsDir + "/text/strings_en.json";
        ifs.open(path);
    }
    if (!ifs.is_open()) return false;

    std::ostringstream ss;
    ss << ifs.rdbuf();
    auto root = json::parse(ss.str());
    if (!root.isArray()) return false;

    strings_.clear();
    const auto& arr = root.asArray();
    strings_.reserve(arr.size());
    for (const auto& item : arr) {
        strings_.push_back(item.asString());
    }
    return !strings_.empty();
}

bool GameData::loadDecodedWorld(const std::string& assetsDir) {
    rawRooms_.clear();
    rawNpcs_.clear();
    catalogSummary_ = CatalogSummary{};

    // 1. Load 40 rooms from rooms_13bar.json
    {
        std::ifstream ifs(assetsDir + "/data/rooms_13bar.json");
        if (!ifs.is_open()) return false;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        auto root = json::parse(ss.str());
        if (!root.isArray()) return false;
        for (const auto& rVal : root.asArray()) {
            RawRoomLayout rl;
            rl.roomIndex = rVal.get("room_index").asInt();
            rl.byteSize = rVal.get("byte_size").asInt();
            for (const auto& oVal : rVal.get("objects").asArray()) {
                RawRoomObject ro;
                ro.tag = oVal.get("tag").asInt();
                ro.objId = oVal.get("obj_id").asInt();
                ro.x = oVal.get("x").asInt();
                ro.y = oVal.get("y").asInt();
                rl.objects.push_back(ro);
            }
            rawRooms_.push_back(std::move(rl));
        }
    }

    // 2. Load 4.bar catalogs (59 NPCs, 55 objects, 19 shops) from catalogs_4bar.json
    {
        std::ifstream ifs(assetsDir + "/data/catalogs_4bar.json");
        if (!ifs.is_open()) return false;
        std::ostringstream ss;
        ss << ifs.rdbuf();
        auto root = json::parse(ss.str());
        if (!root.isObject()) return false;

        for (const auto& nVal : root.get("npcs").asArray()) {
            DecodedNpcTemplate nt;
            nt.npcIndex = nVal.get("npc_index").asInt();
            nt.strHint = nVal.get("str_hint").asInt();
            for (const auto& t : nVal.get("topics").asArray()) {
                nt.topics.push_back(t.asInt());
            }
            rawNpcs_.push_back(std::move(nt));
        }
        catalogSummary_.npcTemplateCount = static_cast<int>(rawNpcs_.size());
        catalogSummary_.objectDefCount   = static_cast<int>(root.get("objects").asArray().size());
        catalogSummary_.shopCount        = static_cast<int>(root.get("shops").asArray().size());
    }
    return !rawRooms_.empty();
}

const std::string& GameData::str(int index) const {
    static const std::string empty;
    if (index < 0 || static_cast<size_t>(index) >= strings_.size()) return empty;
    return strings_[static_cast<size_t>(index)];
}

const RoomDef* GameData::findRoom(const std::string& id) const {
    for (const auto& r : rooms_) {
        if (r.id == id) return &r;
    }
    return nullptr;
}

void GameData::buildWorldDatabase() {
    rooms_.clear();
    npcs_.clear();
    missions_.clear();
    shopItems_.clear();

    // Helper to add a room
    auto addRoom = [&](RoomDef r) {
        rooms_.push_back(std::move(r));
    };

    // 16 Core Story & Gameplay Rooms (indices 0..15)
    addRoom({"living_room", 143, "Living room", 640, 384, 0x3D2E28FF, 0x6B4C3EFF, "SEQ_APARTMENT_LOOP", {
        {"door_bedroom", 144, "Bedroom", 110, 80, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 2, "bedroom"},
        {"door_bathroom", 145, "Bathroom", 520, 80, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 2, "bathroom"},
        {"door_street", 155, "Collins Av.", 320, 340, "Go Outside", 0, 0,0,0,0,0,0,0,0,0,0, 5, "collins_av"},
        {"fridge", 113, "Fridge", 180, 120, "Eat", 10, -10, +5, +35, 0,0,0,0,0,0,0, 20, ""},
        {"tv", 106, "TV", 320, 120, "Comedy show", 0, 0, +8, 0, 0, 0, 0, 0, +1, +2, 0, 30, ""},
        {"stereo", 111, "Stereo", 440, 130, "Dance", 0, 0, -5, -5, -2, 0, +1, +3, 0, 0, 0, 30, ""},
        {"computer", 112, "Computer", 240, 240, "Work", 0, +60, -15, -10, 0, 0, 0, 0, +2, 0, 0, 60, ""}
    }, {"bedroom", "bathroom", "collins_av"}});

    addRoom({"bedroom", 144, "Bedroom", 640, 384, 0x2E2A3EFF, 0x4E4668FF, "SEQ_ROOM_LOOP", {
        {"door_living", 143, "Living room", 520, 320, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 2, "living_room"},
        {"bed", 105, "Bed", 200, 140, "Sleep", 0, 0, +65, -10, -5, 0, 0, 0, 0, 0, 0, 240, ""},
        {"closet", 140, "Closet", 380, 110, "Clothes", 0, 0, 0, 0, 0, +2, 0, 0, 0, 0, 0, 10, ""}
    }, {"living_room"}});

    addRoom({"bathroom", 145, "Bathroom", 640, 384, 0x253B45FF, 0x3D6273FF, "SEQ_ROOM_LOOP", {
        {"door_living", 143, "Living room", 120, 320, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 2, "living_room"},
        {"shower", 110, "Shower", 220, 120, "Shower", 0, 0, +5, 0, +50, +1, 0, 0, 0, 0, 0, 20, ""},
        {"sink", 108, "Sink", 360, 110, "Wash hands", 0, 0, 0, 0, +15, 0, 0, 0, 0, 0, 0, 10, ""},
        {"toilet", 107, "Toilet", 480, 130, "Urinate", 0, 0, 0, 0, -2, 0, 0, 0, 0, 0, 0, 5, ""}
    }, {"living_room"}});

    addRoom({"collins_av", 155, "Collins Av.", 640, 384, 0x2C2C34FF, 0x1E3A5FFF, "SEQ_STREETS", {
        {"door_home", 97, "Home", 100, 120, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "living_room"},
        {"door_manor", 157, "The Manor", 260, 110, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "the_manor"},
        {"door_autobar", 150, "Auto Bar", 420, 110, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "auto_bar"},
        {"door_beach", 154, "Sport Beach", 560, 220, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 10, "sport_beach"},
        {"door_wash", 161, "Wash. Ave.", 320, 350, "Go", 0, 0,0,0,0,0,0,0,0,0,0, 10, "wash_ave"},
        {"door_back", 156, "Back street", 560, 110, "Go", 0, 0,0,0,0,0,0,0,0,0,0, 5, "back_street"}
    }, {"living_room", "the_manor", "auto_bar", "sport_beach", "wash_ave", "back_street"}});

    addRoom({"the_manor", 157, "The Manor", 640, 384, 0x20152EFF, 0x621B5AFF, "SEQ_DELANO_LOOP", {
        {"door_collins", 155, "Collins Av.", 110, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "collins_av"},
        {"door_vip", 162, "VIP room", 520, 110, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "vip_room"},
        {"dj_booth", 130, "DJ", 320, 105, "Dance", 0, 0, -12, -5, -5, +2, +1, +4, 0, 0, 0, 45, ""},
        {"bar_drinks", 95, "Drink", 180, 130, "Drink", 15, -15, +5, +5, 0, +1, 0, 0, 0, +1, 0, 15, ""}
    }, {"collins_av", "vip_room"}});

    addRoom({"vip_room", 162, "VIP room", 640, 384, 0x2B1928FF, 0x8F2D56FF, "SEQ_DELANO_BALCONY_LOOP", {
        {"door_manor", 157, "The Manor", 110, 330, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "the_manor"},
        {"hot_tub", 139, "Hot Tub", 360, 150, "Soak", 0, 0, +20, 0, +25, +3, 0, 0, 0, 0, 0, 40, ""}
    }, {"the_manor"}});

    addRoom({"auto_bar", 150, "Auto Bar", 640, 384, 0x352922FF, 0x7A4B2AFF, "SEQ_RESTAURANT_LOOP", {
        {"door_collins", 155, "Collins Av.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "collins_av"},
        {"dishes_job", 126, "Dishes", 200, 130, "Work", 0, +150, -25, -15, -10, 0, 0, 0, 0, 0, +1, 120, ""},
        {"burger_buy", 23, "Burger", 420, 130, "Buy food", 18, -18, +10, +45, 0, 0, 0, 0, 0, 0, 0, 20, ""}
    }, {"collins_av"}});

    addRoom({"sport_beach", 154, "Sport Beach", 640, 384, 0xD4B475FF, 0x2185B8FF, "SEQ_BEACH", {
        {"door_collins", 155, "Collins Av.", 90, 220, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 10, "collins_av"},
        {"door_sunny", 173, "Sunny Beach", 550, 220, "Go", 0, 0,0,0,0,0,0,0,0,0,0, 10, "sunny_beach"},
        {"gym_weights", 31, "Work out", 300, 160, "Work out", 0, 0, -20, -15, -12, +1, +5, 0, 0, 0, 0, 60, ""},
        {"tan_spot", 41, "Tan", 440, 240, "Tan", 0, 0, +5, 0, 0, +2, 0, 0, 0, 0, 0, 30, ""}
    }, {"collins_av", "sunny_beach"}});

    addRoom({"sunny_beach", 173, "Sunny Beach", 640, 384, 0xDEC080FF, 0x2B95CCFF, "SEQ_BEACH", {
        {"door_sport", 154, "Sport Beach", 90, 220, "Back", 0, 0,0,0,0,0,0,0,0,0,0, 10, "sport_beach"},
        {"ice_cream", 25, "Ice cream", 340, 160, "Buy food", 8, -8, +8, +18, 0, 0, 0, 0, 0, 0, 0, 15, ""}
    }, {"sport_beach"}});

    addRoom({"wash_ave", 161, "Wash. Ave.", 640, 384, 0x2A2D38FF, 0x2A4E6CFF, "SEQ_STREETS", {
        {"door_collins", 155, "Collins Av.", 320, 40, "Go", 0, 0,0,0,0,0,0,0,0,0,0, 10, "collins_av"},
        {"door_romeo", 167, "Romeo Hotel", 140, 140, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "romeo_hotel"},
        {"door_salon", 172, "Salon", 490, 140, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "salon"},
        {"door_library", 176, "Library", 140, 290, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "library"},
        {"door_museum", 175, "Museum", 320, 290, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "museum"},
        {"door_police", 169, "Police station", 490, 290, "Enter", 0, 0,0,0,0,0,0,0,0,0,0, 5, "police_station"}
    }, {"collins_av", "romeo_hotel", "salon", "library", "museum", "police_station"}});

    addRoom({"romeo_hotel", 167, "Romeo Hotel", 640, 384, 0x3A2424FF, 0x8C3B3BFF, "SEQ_DELANO_LOOP", {
        {"door_wash", 161, "Wash. Ave.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "wash_ave"},
        {"podium", 141, "Podium", 320, 120, "Work", 0, +250, -25, -10, -5, +3, 0, 0, 0, 0, 0, 90, ""}
    }, {"wash_ave"}});

    addRoom({"salon", 172, "Salon", 640, 384, 0x3D2E3DFF, 0x9C528BFF, "SEQ_DELANO_LOOP", {
        {"door_wash", 161, "Wash. Ave.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "wash_ave"},
        {"hair_salon", 131, "Hair salon", 240, 130, "Haircut", 45, -45, 0, 0, +10, +4, 0, 0, 0, 0, 0, 30, ""},
        {"groom", 38, "Groom/Make up", 400, 130, "Style hair", 30, -30, 0, 0, +10, +3, 0, 0, 0, 0, 0, 25, ""}
    }, {"wash_ave"}});

    addRoom({"library", 176, "Library", 640, 384, 0x2B241DFF, 0x5C4835FF, "SEQ_LIBRARY", {
        {"door_wash", 161, "Wash. Ave.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "wash_ave"},
        {"books", 52, "Read", 280, 140, "Read", 0, 0, -10, -5, 0, 0, 0, 0, +5, 0, 0, 45, ""}
    }, {"wash_ave"}});

    addRoom({"museum", 175, "Museum", 640, 384, 0x2E2E35FF, 0x6E6E7AFF, "SEQ_MUSEUM", {
        {"door_wash", 161, "Wash. Ave.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "wash_ave"},
        {"statue", 132, "Statue", 240, 140, "View", 0, 0, -5, 0, 0, 0, 0, 0, +3, 0, +1, 20, ""},
        {"painting", 135, "Painting", 400, 140, "View", 0, 0, -5, 0, 0, 0, 0, 0, +3, 0, 0, 20, ""}
    }, {"wash_ave"}});

    addRoom({"police_station", 169, "Police station", 640, 384, 0x242A36FF, 0x3B4D6BFF, "SEQ_POLICE_LOOP", {
        {"door_wash", 161, "Wash. Ave.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "wash_ave"},
        {"door_jail", 168, "Jail", 480, 120, "Go to jail", 0, 0,0,0,0,0,0,0,0,0,0, 5, "jail"}
    }, {"wash_ave", "jail"}});

    addRoom({"jail", 168, "Jail", 640, 384, 0x1D1E22FF, 0x3B3E47FF, "SEQ_JAIL_LOOP", {
        {"door_police", 169, "Police station", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 15, "police_station"}
    }, {"police_station"}});

    // Remaining 24 decoded rooms from 13.bar[16..39] & strings[147..181]
    const char* extraRoomIds[24] = {
        "down_street", "garden", "up_street", "mens_room", "landlord", "manor_hall",
        "back_street", "ladies_room", "washroom", "kitchen", "down_street_2", "restaurant",
        "mansion_living", "mansion_garden", "balcony", "savage_beach", "vip_beach",
        "mansion_bedroom", "mansion_bath", "up_street_2", "club_lounge", "rooftop", "penthouse", "studio"
    };
    const int extraStrIdx[24] = {
        147, 148, 149, 151, 152, 153,
        156, 158, 159, 160, 163, 164,
        165, 166, 170, 171, 174,
        177, 178, 180, 157, 170, 143, 130
    };
    for (int i = 0; i < 24; ++i) {
        RoomDef r;
        r.id = extraRoomIds[i];
        r.stringIndex = extraStrIdx[i];
        r.fallbackName = str(extraStrIdx[i]).empty() ? r.id : str(extraStrIdx[i]);
        r.floorColor = 0x272636FF + static_cast<uint32_t>((i * 0x050307) & 0x1F1F1F) * 0x100u;
        r.wallColor  = 0x423E5EFF;
        r.ambianceTrack = (i % 3 == 0) ? "sfx_crowd_outdoor" : "SEQ_STREETS";
        r.connectedRooms = {"collins_av"};
        r.objects.push_back({"door_collins", 155, "Collins Av.", 320, 340, "Exit", 0, 0,0,0,0,0,0,0,0,0,0, 5, "collins_av"});

        // Populate up to 6 decoded objects from rawRooms_[16 + i] when available
        size_t rawIdx = static_cast<size_t>(16 + i);
        if (rawIdx < rawRooms_.size()) {
            int added = 0;
            for (const auto& ro : rawRooms_[rawIdx].objects) {
                if (added >= 6) break;
                float ox = std::max(80.0f, std::min(560.0f, static_cast<float>(ro.x)));
                float oy = std::max(100.0f, std::min(280.0f, static_cast<float>(ro.y)));
                int nameIdx = 103 + (std::abs(ro.objId) % 38); // Map objId to recovered object strings 103..140
                r.objects.push_back({
                    "obj_" + std::to_string(i) + "_" + std::to_string(added),
                    nameIdx, "Object", ox, oy, "Use",
                    0, 0, +2, 0, 0, +1, 0, 0, +1, 0, 0, 10, ""
                });
                ++added;
            }
        }
        addRoom(std::move(r));
    }

    // Build all 59 NPCs from 4/02.bin (catalogs_4bar.json) + core named Miami NPCs
    const char* coreNames[12] = {
        "David", "Melody", "Christelle", "Albert", "Amanda", "Carlos",
        "Jessica", "Marcus", "Elena", "Tony", "Sophia", "Derek"
    };
    const char* coreRooms[10] = {
        "the_manor", "the_manor", "romeo_hotel", "auto_bar", "library",
        "sport_beach", "sunny_beach", "salon", "museum", "collins_av"
    };
    const uint32_t npcColors[6] = {
        0x3A86FFFF, 0xFF006EFF, 0x8338ECFF, 0xFB5607FF, 0x06D6A0FF, 0xFFD166FF
    };

    size_t npcCount = rawNpcs_.empty() ? 59 : rawNpcs_.size();
    for (size_t i = 0; i < npcCount; ++i) {
        NpcDef n;
        n.id = "npc_" + std::to_string(i);
        if (i == 0) n.id = "david";
        else if (i == 1) n.id = "melody";
        else if (i == 2) n.id = "christelle";
        else if (i == 3) n.id = "albert";
        else if (i == 4) n.id = "amanda";

        n.name = (i < 12) ? coreNames[i] : ("Miami VIP #" + std::to_string(i + 1));
        n.homeRoom = (i < 10) ? coreRooms[i] : rooms_[i % rooms_.size()].id;
        n.role = (i == 2) ? "Talent Agent" : (i == 3 ? "Auto Bar Manager" : "Miami Local");
        n.bio = "A familiar face in Miami's nightlife and social scene.";
        n.preferredTopicIdx = (i < rawNpcs_.size() && !rawNpcs_[i].topics.empty())
            ? rawNpcs_[i].topics[0] : (83 + static_cast<int>(i % 7));
        n.minAppearanceRequired = (i == 2) ? 35 : 0;
        n.coatColor = npcColors[i % 6];
        n.spawnX = 160.0f + static_cast<float>((i * 67) % 320);
        n.spawnY = 140.0f + static_cast<float>((i * 43) % 140);
        npcs_.push_back(std::move(n));
    }

    // Build 19 Shop / Catalog items (grounded in 4/06.bin & 3.bar clothing/item strings)
    const char* shopNames[19] = {
        "T-shirt", "Silk Shirt", "Designer Jacket", "Beach Tank", "Club Blazer",
        "Linen Pants", "Designer Jeans", "Evening Skirt", "Tailored Shorts", "Sneakers",
        "Loafers", "Heels", "Sunglasses", "Gold Watch", "Cologne",
        "Vitamins", "Flowers", "Jewelry", "VIP Ticket"
    };
    for (int i = 0; i < 19; ++i) {
        shopItems_.push_back({
            i, shopNames[i], 20 + i * 15, 1 + (i % 4), 1 + ((i + 1) % 3)
        });
    }

    // Original story progression missions grounded in 3.bar text
    missions_ = {
        {"m1_dishes", "Earn Your Keep",
         "Work a dishwashing shift at Auto Bar on Collins Av. to earn $150.",
         150, 0, 0, 50, 5},
        {"m2_manor_friend", "Nightlife Debut",
         "Visit The Manor on Collins Av. and make your first friend (2 stars).",
         0, 1, 0, 100, 15},
        {"m3_romeo_contract", "Life in the Spotlight",
         "Raise your Charisma/Appearance to 35 and sign your contract at Romeo Hotel.",
         0, 0, 35, 300, 30},
        {"m4_redecorate", "Miami Penthouse",
         "Save up $2,000 to spruce up your place before throwing your big party.",
         2000, 0, 0, 500, 50}
    };
}

} // namespace miami
