#include "engine/SaveSystem.hpp"
#include "engine/JsonLite.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace miami {

namespace {
std::string slotPath(int slot, const std::string& saveDir) {
    return saveDir + "/slot_" + std::to_string(slot) + ".json";
}
} // namespace

bool SaveSystem::slotExists(int slot, const std::string& saveDir) {
    return std::filesystem::exists(slotPath(slot, saveDir));
}

bool SaveSystem::saveSlot(int slot, const GameState& state, const std::string& saveDir) {
    if (slot < 1 || slot > 3) return false;
    std::error_code ec;
    std::filesystem::create_directories(saveDir, ec);

    json::Object appObj{
        {"gender", state.appearance.gender},
        {"name", state.appearance.name},
        {"birthdate", state.appearance.birthdate},
        {"skinTone", state.appearance.skinTone},
        {"haircut", state.appearance.haircut},
        {"hairColor", state.appearance.hairColor},
        {"topStyle", state.appearance.topStyle},
        {"topColor", state.appearance.topColor},
        {"bottomStyle", state.appearance.bottomStyle},
        {"bottomColor", state.appearance.bottomColor},
        {"shoesStyle", state.appearance.shoesStyle},
        {"shoeColor", state.appearance.shoeColor}
    };

    json::Object statsObj{
        {"money", state.stats.money},
        {"energy", state.stats.energy},
        {"hunger", state.stats.hunger},
        {"hygiene", state.stats.hygiene},
        {"health", state.stats.health},
        {"charisma", state.stats.charisma},
        {"cuteness", state.stats.cuteness},
        {"culture", state.stats.culture},
        {"humour", state.stats.humour},
        {"kindness", state.stats.kindness},
        {"selfEsteem", state.stats.selfEsteem},
        {"fitness", state.stats.fitness},
        {"dance", state.stats.dance},
        {"socialLevel", state.stats.socialLevel},
        {"jetsetLevel", state.stats.jetsetLevel},
        {"criminality", state.stats.criminality},
        {"craziness", state.stats.craziness}
    };

    json::Object relsObj;
    for (const auto& [id, rel] : state.relations) {
        relsObj[id] = json::Object{
            {"points", rel.points},
            {"hasPhoneNumber", rel.hasPhoneNumber},
            {"romance", rel.romance}
        };
    }

    json::Object missionsObj;
    for (const auto& [id, done] : state.completedMissions) {
        missionsObj[id] = done;
    }

    json::Object root{
        {"version", 1},
        {"currentRoomId", state.currentRoomId},
        {"playerX", static_cast<double>(state.playerX)},
        {"playerY", static_cast<double>(state.playerY)},
        {"day", state.day},
        {"hour", state.hour},
        {"minute", state.minute},
        {"rentDue", state.rentDue},
        {"appearance", std::move(appObj)},
        {"stats", std::move(statsObj)},
        {"relations", std::move(relsObj)},
        {"missions", std::move(missionsObj)}
    };

    std::ofstream ofs(slotPath(slot, saveDir));
    if (!ofs.is_open()) return false;
    ofs << json::dump(json::Value(std::move(root)), 2);
    return ofs.good();
}

bool SaveSystem::loadSlot(int slot, GameState& state, const std::string& saveDir) {
    if (slot < 1 || slot > 3) return false;
    std::ifstream ifs(slotPath(slot, saveDir));
    if (!ifs.is_open()) return false;

    std::ostringstream ss;
    ss << ifs.rdbuf();
    auto root = json::parse(ss.str());
    if (!root.isObject()) return false;

    state.currentRoomId = root.get("currentRoomId").asString();
    state.playerX = static_cast<float>(root.get("playerX").asDouble(320.0));
    state.playerY = static_cast<float>(root.get("playerY").asDouble(220.0));
    state.day = root.get("day").asInt(1);
    state.hour = root.get("hour").asInt(9);
    state.minute = root.get("minute").asInt(0);
    state.rentDue = root.get("rentDue").asInt(250);

    const auto& app = root.get("appearance");
    if (app.isObject()) {
        state.appearance.gender = app.get("gender").asString();
        state.appearance.name = app.get("name").asString();
        state.appearance.birthdate = app.get("birthdate").asString();
        state.appearance.skinTone = app.get("skinTone").asInt(1);
        state.appearance.haircut = app.get("haircut").asInt(0);
        state.appearance.hairColor = app.get("hairColor").asInt(1);
        state.appearance.topStyle = app.get("topStyle").asInt(0);
        state.appearance.topColor = app.get("topColor").asInt(2);
        state.appearance.bottomStyle = app.get("bottomStyle").asInt(0);
        state.appearance.bottomColor = app.get("bottomColor").asInt(0);
        state.appearance.shoesStyle = app.get("shoesStyle").asInt(0);
        state.appearance.shoeColor = app.get("shoeColor").asInt(0);
    }

    const auto& st = root.get("stats");
    if (st.isObject()) {
        state.stats.money = st.get("money").asInt(120);
        state.stats.energy = st.get("energy").asInt(85);
        state.stats.hunger = st.get("hunger").asInt(80);
        state.stats.hygiene = st.get("hygiene").asInt(90);
        state.stats.health = st.get("health").asInt(90);
        state.stats.charisma = st.get("charisma").asInt(15);
        state.stats.cuteness = st.get("cuteness").asInt(15);
        state.stats.culture = st.get("culture").asInt(10);
        state.stats.humour = st.get("humour").asInt(12);
        state.stats.kindness = st.get("kindness").asInt(15);
        state.stats.selfEsteem = st.get("selfEsteem").asInt(20);
        state.stats.fitness = st.get("fitness").asInt(15);
        state.stats.dance = st.get("dance").asInt(10);
        state.stats.socialLevel = st.get("socialLevel").asInt(10);
        state.stats.jetsetLevel = st.get("jetsetLevel").asInt(5);
        state.stats.criminality = st.get("criminality").asInt(0);
        state.stats.craziness = st.get("craziness").asInt(5);
    }

    const auto& rels = root.get("relations");
    if (rels.isObject()) {
        for (const auto& [id, v] : rels.asObject()) {
            state.relations[id] = NpcRelation{
                id,
                v.get("points").asInt(10),
                v.get("hasPhoneNumber").asBool(false),
                v.get("romance").asBool(false)
            };
        }
    }

    const auto& ms = root.get("missions");
    if (ms.isObject()) {
        for (const auto& [id, v] : ms.asObject()) {
            state.completedMissions[id] = v.asBool(false);
        }
    }

    return true;
}

} // namespace miami
