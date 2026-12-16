#include "game/GameState.hpp"
#include <algorithm>
#include <cmath>

namespace miami {

namespace {
int clampStat(int v, int lo = 0, int hi = 100) {
    return std::max(lo, std::min(hi, v));
}
} // namespace

void GameState::initNewGame(const GameData& data) {
    stats = PlayerStats{};
    currentRoomId = "living_room";
    playerX = 320.0f;
    playerY = 220.0f;
    hasClickTarget = false;
    day = 1;
    hour = 9;
    minute = 0;
    rentDue = 250;

    relations.clear();
    for (const auto& npc : data.npcs()) {
        relations[npc.id] = NpcRelation{npc.id, 10, false, false};
    }
    completedMissions.clear();
    for (const auto& m : data.missions()) {
        completedMissions[m.id] = false;
    }
    desiredAmbiance = "SEQ_SPLASHSCREEN";
    pendingSfx.push_back("sfx_action_menu_confirm");
    setStatus("Welcome to Miami! Explore your apartment or step out onto Collins Av.");
}

void GameState::setStatus(const std::string& msg, float seconds) {
    statusBanner = msg;
    statusTimer = seconds;
}

void GameState::advanceTime(int minutes) {
    minute += minutes;
    while (minute >= 60) {
        minute -= 60;
        hour += 1;
        // Gradual passive needs decay per hour
        stats.hunger = clampStat(stats.hunger - 3);
        stats.energy = clampStat(stats.energy - 2);
        stats.hygiene = clampStat(stats.hygiene - 1);
        if (hour >= 24) {
            hour -= 24;
            day += 1;
            // Rent check every 7 days
            if (day % 7 == 0) {
                if (stats.money >= rentDue) {
                    stats.money -= rentDue;
                    setStatus("Paid $" + std::to_string(rentDue) + " rent!");
                } else {
                    setStatus("You didn't pay your rent on time!!!");
                }
            }
        }
    }
}

void GameState::update(float dt, float moveAxisX, float moveAxisY, const GameData& data) {
    if (statusTimer > 0.0f) {
        statusTimer = std::max(0.0f, statusTimer - dt);
    }
    if (screen != ScreenMode::Playing) return;

    float vx = moveAxisX;
    float vy = moveAxisY;

    if (std::fabs(vx) > 0.05f || std::fabs(vy) > 0.05f) {
        hasClickTarget = false;
        float len = std::sqrt(vx * vx + vy * vy);
        if (len > 1.0f) { vx /= len; vy /= len; }
        playerX += vx * moveSpeed * dt;
        playerY += vy * moveSpeed * dt;
    } else if (hasClickTarget) {
        float dx = targetX - playerX;
        float dy = targetY - playerY;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 4.0f) {
            hasClickTarget = false;
        } else {
            playerX += (dx / dist) * moveSpeed * dt;
            playerY += (dy / dist) * moveSpeed * dt;
        }
    }

    const RoomDef* room = data.findRoom(currentRoomId);
    float maxW = room ? room->width : 640.0f;
    float maxH = room ? room->height : 384.0f;
    playerX = std::max(36.0f, std::min(maxW - 36.0f, playerX));
    playerY = std::max(64.0f, std::min(maxH - 28.0f, playerY));
}

const ObjectDef* GameState::findNearestObject(const GameData& data, float maxDist) const {
    const RoomDef* room = data.findRoom(currentRoomId);
    if (!room) return nullptr;
    const ObjectDef* best = nullptr;
    float bestD2 = maxDist * maxDist;
    for (const auto& obj : room->objects) {
        float dx = obj.x - playerX;
        float dy = obj.y - playerY;
        float d2 = dx * dx + dy * dy;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = &obj;
        }
    }
    return best;
}

const NpcDef* GameState::findNearestNpc(const GameData& data, float maxDist) const {
    const NpcDef* best = nullptr;
    float bestD2 = maxDist * maxDist;
    for (const auto& npc : data.npcs()) {
        if (npc.homeRoom != currentRoomId) continue;
        float dx = npc.spawnX - playerX;
        float dy = npc.spawnY - playerY;
        float d2 = dx * dx + dy * dy;
        if (d2 <= bestD2) {
            bestD2 = d2;
            best = &npc;
        }
    }
    return best;
}

void GameState::enterRoom(const std::string& roomId, const GameData& data) {
    const RoomDef* dest = data.findRoom(roomId);
    if (!dest) return;
    currentRoomId = roomId;
    playerX = dest->width * 0.5f;
    playerY = dest->height * 0.65f;
    hasClickTarget = false;
    if (!dest->ambianceTrack.empty()) desiredAmbiance = dest->ambianceTrack;
    pendingSfx.push_back("sfx_action_menu_confirm");
    const std::string& locName = dest->stringIndex >= 0 ? data.str(dest->stringIndex) : dest->fallbackName;
    setStatus("Entered " + (locName.empty() ? dest->fallbackName : locName), 2.5f);
}

bool GameState::interactNearest(const GameData& data) {
    // Prefer NPC if right next to one
    if (const NpcDef* npc = findNearestNpc(data)) {
        activeNpcId = npc->id;
        activeDialogueSpeaker = npc->name;
        if (npc->minAppearanceRequired > appearanceScore()) {
            activeDialogueText = data.str(710).empty()
                ? "Hello. When you improve your appearance (35), I'll have a job for you."
                : data.str(710);
        } else {
            activeDialogueText = "Hey " + appearance.name + "! Good to see you in Miami.";
        }
        screen = ScreenMode::Dialogue;
        return true;
    }

    if (const ObjectDef* obj = findNearestObject(data)) {
        if (!obj->targetRoom.empty()) {
            advanceTime(obj->minutesCost);
            enterRoom(obj->targetRoom, data);
            return true;
        }
        if (obj->cost > 0 && stats.money < obj->cost) {
            setStatus("Not enough money ($" + std::to_string(obj->cost) + " needed).");
            return false;
        }
        stats.money += obj->moneyDelta;
        stats.energy = clampStat(stats.energy + obj->energyDelta);
        stats.hunger = clampStat(stats.hunger + obj->hungerDelta);
        stats.hygiene = clampStat(stats.hygiene + obj->hygieneDelta);
        stats.charisma = clampStat(stats.charisma + obj->charismaDelta);
        stats.fitness = clampStat(stats.fitness + obj->fitnessDelta);
        stats.dance = clampStat(stats.dance + obj->danceDelta);
        stats.culture = clampStat(stats.culture + obj->cultureDelta);
        stats.humour = clampStat(stats.humour + obj->humourDelta);
        stats.kindness = clampStat(stats.kindness + obj->kindnessDelta);
        advanceTime(obj->minutesCost);

        const std::string& objName = obj->stringIndex >= 0 ? data.str(obj->stringIndex) : obj->fallbackName;
        if (obj->id == "dishes_job") pendingSfx.push_back("sfx_addaction_dishes");
        else if (obj->id == "computer") pendingSfx.push_back("sfx_addaction_computer");
        else if (obj->moneyDelta > 0) pendingSfx.push_back("sfx_reaction_money");
        else pendingSfx.push_back("sfx_stats_up");
        if (obj->id == "closet") screen = ScreenMode::ShopMenu;
        setStatus("Used " + (objName.empty() ? obj->fallbackName : objName) + " (" + obj->actionLabel + ")");
        checkMissions(data);
        return true;
    }
    return false;
}

void GameState::performSocialAction(const std::string& npcId, SocialAction action, const GameData& data) {
    auto it = relations.find(npcId);
    if (it == relations.end()) return;
    NpcRelation& rel = it->second;

    if (stats.hygiene < 25) {
        activeDialogueText = data.str(600).empty()
            ? "Go take a shower. Your stench is nauseating."
            : data.str(600);
        rel.points = clampStat(rel.points - 5);
        return;
    }

    switch (action) {
        case SocialAction::Talk:
            rel.points = clampStat(rel.points + 6);
            stats.socialLevel = clampStat(stats.socialLevel + 1);
            activeDialogueText = "We had a great chat!";
            break;
        case SocialAction::Compliment:
            rel.points = clampStat(rel.points + 8 + (stats.charisma / 20));
            stats.kindness = clampStat(stats.kindness + 2);
            activeDialogueText = "Aww, thank you! That's really sweet.";
            break;
        case SocialAction::Joke:
            rel.points = clampStat(rel.points + 5 + (stats.humour / 15));
            stats.humour = clampStat(stats.humour + 2);
            activeDialogueText = data.str(540).empty()
                ? "You're actually kind of funny. Keep it up."
                : data.str(540);
            break;
        case SocialAction::Flirt:
            if (rel.points >= 30 || stats.charisma >= 30) {
                rel.points = clampStat(rel.points + 12);
                if (rel.points >= 85) rel.romance = true;
                activeDialogueText = data.str(385).empty()
                    ? "Is it hot in here or is it just you?"
                    : data.str(385);
            } else {
                rel.points = clampStat(rel.points - 4);
                activeDialogueText = data.str(388).empty()
                    ? "You're moving way too fast for me."
                    : data.str(388);
            }
            break;
        case SocialAction::Criticise:
            rel.points = clampStat(rel.points - 10);
            stats.kindness = clampStat(stats.kindness - 2);
            activeDialogueText = "Watch what you say around me!";
            break;
        case SocialAction::Gift:
            if (stats.money >= 25) {
                stats.money -= 25;
                rel.points = clampStat(rel.points + 16);
                activeDialogueText = "Wow, a gift for me? You're amazing!";
            } else {
                activeDialogueText = "You need $25 to buy a gift.";
            }
            break;
        case SocialAction::Steal:
            stats.criminality = clampStat(stats.criminality + 10);
            if (stats.craziness >= 20) {
                stats.money += 40;
                rel.points = clampStat(rel.points - 20);
                activeDialogueText = "Hey! Did you just take my wallet?!";
            } else {
                rel.points = clampStat(rel.points - 25);
                activeDialogueText = "Security! They tried to steal from me!";
            }
            break;
    }

    pendingSfx.push_back((action == SocialAction::Criticise || action == SocialAction::Steal) ? "sfx_reaction_angry_boy" : "sfx_reaction_happy_girl");
    if (rel.points >= 45 && !rel.hasPhoneNumber) {
        rel.hasPhoneNumber = true;
        pendingSfx.push_back("sfx_friendship_levelup");
        setStatus("Got " + activeDialogueSpeaker + "'s phone number!");
    }
    advanceTime(10);
    checkMissions(data);
}

int GameState::countFriends() const {
    int count = 0;
    for (const auto& [id, rel] : relations) {
        if (rel.points >= 30) ++count;
    }
    return count;
}

int GameState::appearanceScore() const {
    return (stats.charisma + stats.cuteness) / 2;
}

void GameState::checkMissions(const GameData& data) {
    for (const auto& m : data.missions()) {
        if (completedMissions[m.id]) continue;
        bool ok = true;
        if (m.targetMoney > 0 && stats.money < m.targetMoney) ok = false;
        if (m.targetFriends > 0 && countFriends() < m.targetFriends) ok = false;
        if (m.targetAppearance > 0 && appearanceScore() < m.targetAppearance) ok = false;
        if (ok) {
            completedMissions[m.id] = true;
            stats.money += m.rewardMoney;
            stats.jetsetLevel = clampStat(stats.jetsetLevel + m.rewardJetset);
            pendingSfx.push_back("sfx_objective_completed");
            setStatus("Mission Complete: " + m.title + " (+$" + std::to_string(m.rewardMoney) + ")", 5.0f);
        }
    }
}


bool GameState::buyShopItem(int shopIndex, const GameData& data) {
    const auto& items = data.shopItems();
    if (shopIndex < 0 || static_cast<size_t>(shopIndex) >= items.size()) return false;
    const auto& item = items[static_cast<size_t>(shopIndex)];
    if (stats.money < item.price) {
        pendingSfx.push_back("sfx_action_menu_back");
        setStatus("Not enough money ($" + std::to_string(item.price) + " needed).");
        return false;
    }
    stats.money -= item.price;
    stats.charisma = clampStat(stats.charisma + item.charismaBonus);
    stats.cuteness = clampStat(stats.cuteness + item.cutenessBonus);
    pendingSfx.push_back("sfx_unlock_new_clothes");
    setStatus("Bought " + item.name + "! Appearance +" + std::to_string((item.charismaBonus + item.cutenessBonus) / 2));
    checkMissions(data);
    return true;
}

} // namespace miami
