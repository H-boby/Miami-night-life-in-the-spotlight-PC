#pragma once
#include "game/GameData.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace miami {

enum class ScreenMode {
    Title,
    CharacterCreate,
    Playing,
    Dialogue,
    PhoneMenu,
    ShopMenu,
    PauseMenu
};

enum class SocialAction {
    Talk,
    Compliment,
    Joke,
    Flirt,
    Criticise,
    Gift,
    Steal
};

struct CharacterAppearance {
    std::string gender = "Male"; // Male / Female
    std::string name = "Alex";
    std::string birthdate = "06/15";
    int skinTone = 1;
    int haircut = 0;
    int hairColor = 1;
    int topStyle = 0;
    int topColor = 2;
    int bottomStyle = 0;
    int bottomColor = 0;
    int shoesStyle = 0;
    int shoeColor = 0;
};

struct PlayerStats {
    int money = 120;
    int energy = 85;       // 0..100
    int hunger = 80;       // 0..100 (100 = full)
    int hygiene = 90;      // 0..100
    int health = 90;       // 0..100
    int charisma = 15;     // 0..100
    int cuteness = 15;     // 0..100
    int culture = 10;      // 0..100
    int humour = 12;       // 0..100
    int kindness = 15;     // 0..100
    int selfEsteem = 20;   // 0..100
    int fitness = 15;      // 0..100
    int dance = 10;        // 0..100
    int socialLevel = 10;  // 0..100
    int jetsetLevel = 5;   // 0..100
    int criminality = 0;   // 0..100
    int craziness = 5;     // 0..100
};

struct NpcRelation {
    std::string npcId;
    int points = 0;        // 0..100 (30+ = Buddy/2 stars, 60+ = Friends, 85+ = In love)
    bool hasPhoneNumber = false;
    bool romance = false;
};

struct GameState {
    ScreenMode screen = ScreenMode::Title;
    CharacterAppearance appearance;
    PlayerStats stats;

    std::string currentRoomId = "living_room";
    float playerX = 320.0f;
    float playerY = 220.0f;
    float moveSpeed = 165.0f;
    bool hasClickTarget = false;
    float targetX = 320.0f;
    float targetY = 220.0f;

    int day = 1;
    int hour = 9;
    int minute = 0;
    int rentDue = 250;

    std::unordered_map<std::string, NpcRelation> relations;
    std::unordered_map<std::string, bool> completedMissions;
    std::string activeDialogueSpeaker;
    std::string activeDialogueText;
    std::string activeNpcId;
    std::string statusBanner;
    float statusTimer = 0.0f;
    std::string desiredAmbiance;
    std::vector<std::string> pendingSfx;

    void initNewGame(const GameData& data);
    void update(float dt, float moveAxisX, float moveAxisY, const GameData& data);
    void advanceTime(int minutes);

    const ObjectDef* findNearestObject(const GameData& data, float maxDist = 52.0f) const;
    const NpcDef* findNearestNpc(const GameData& data, float maxDist = 58.0f) const;

    bool interactNearest(const GameData& data);
    void enterRoom(const std::string& roomId, const GameData& data);
    void performSocialAction(const std::string& npcId, SocialAction action, const GameData& data);
    bool buyShopItem(int shopIndex, const GameData& data);

    int countFriends() const;
    int appearanceScore() const;
    void checkMissions(const GameData& data);
    void setStatus(const std::string& msg, float seconds = 4.0f);
};

} // namespace miami
