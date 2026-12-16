#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

namespace miami {

struct ObjectDef {
    std::string id;
    int stringIndex = -1; // Index in 3.bar string table
    std::string fallbackName;
    float x = 0.0f;
    float y = 0.0f;
    std::string actionLabel;
    int cost = 0;
    int moneyDelta = 0;
    int energyDelta = 0;
    int hungerDelta = 0;
    int hygieneDelta = 0;
    int charismaDelta = 0;
    int fitnessDelta = 0;
    int danceDelta = 0;
    int cultureDelta = 0;
    int humourDelta = 0;
    int kindnessDelta = 0;
    int minutesCost = 15;
    std::string targetRoom; // Non-empty if this object is a door/portal
};

struct RoomDef {
    std::string id;
    int stringIndex = -1;
    std::string fallbackName;
    float width = 640.0f;
    float height = 384.0f;
    uint32_t floorColor = 0x2B2838FF;
    uint32_t wallColor  = 0x4A3B5CFF;
    std::string ambianceTrack; // Original STRM audio track name
    std::vector<ObjectDef> objects;
    std::vector<std::string> connectedRooms;
};

struct NpcDef {
    std::string id;
    std::string name;
    std::string homeRoom;
    std::string role;
    std::string bio;
    int preferredTopicIdx = 83;
    int minAppearanceRequired = 0;
    uint32_t coatColor = 0xE85D75FF;
    float spawnX = 320.0f;
    float spawnY = 200.0f;
};

struct MissionDef {
    std::string id;
    std::string title;
    std::string description;
    int targetMoney = 0;
    int targetFriends = 0;
    int targetAppearance = 0;
    int rewardMoney = 0;
    int rewardJetset = 0;
};

struct ShopItemDef {
    int shopIndex = 0;
    std::string name;
    int price = 25;
    int charismaBonus = 2;
    int cutenessBonus = 2;
};

struct RawRoomObject {
    int tag = 0;
    int objId = 0;
    int x = 0;
    int y = 0;
};

struct RawRoomLayout {
    int roomIndex = 0;
    int byteSize = 0;
    std::vector<RawRoomObject> objects;
};

struct DecodedNpcTemplate {
    int npcIndex = 0;
    int strHint = 0;
    std::vector<int> topics;
};

struct CatalogSummary {
    int npcTemplateCount = 0;
    int objectDefCount = 0;
    int shopCount = 0;
};

class GameData {
public:
    bool loadStrings(const std::string& assetsDir, const std::string& lang = "en");
    bool loadDecodedWorld(const std::string& assetsDir);
    const std::string& str(int index) const;
    size_t stringCount() const { return strings_.size(); }

    void buildWorldDatabase();

    const std::vector<RoomDef>& rooms() const { return rooms_; }
    const RoomDef* findRoom(const std::string& id) const;
    const std::vector<NpcDef>& npcs() const { return npcs_; }
    const std::vector<MissionDef>& missions() const { return missions_; }
    const std::vector<ShopItemDef>& shopItems() const { return shopItems_; }
    const std::vector<RawRoomLayout>& rawRooms() const { return rawRooms_; }
    const CatalogSummary& catalogSummary() const { return catalogSummary_; }

private:
    std::vector<std::string> strings_;
    std::vector<RoomDef> rooms_;
    std::vector<NpcDef> npcs_;
    std::vector<MissionDef> missions_;
    std::vector<ShopItemDef> shopItems_;
    std::vector<RawRoomLayout> rawRooms_;
    std::vector<DecodedNpcTemplate> rawNpcs_;
    CatalogSummary catalogSummary_;
};

} // namespace miami
