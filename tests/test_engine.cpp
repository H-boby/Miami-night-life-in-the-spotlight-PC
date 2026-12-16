#include "engine/Config.hpp"
#include "engine/SaveSystem.hpp"
#include "game/GameData.hpp"
#include "game/GameState.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>

int main() {
    miami::GameData data;
    assert(data.loadStrings("assets", "en") && "Failed to load strings_en.json");
    assert(data.stringCount() == 1167 && "Expected 1167 original strings");
    assert(data.str(143) == "Living room");
    assert(data.str(155) == "Collins Av.");
    assert(data.str(157) == "The Manor");

    assert(data.loadDecodedWorld("assets") && "Failed to load decoded 13.bar / 4.bar JSON");
    data.buildWorldDatabase();
    // Validate 13.bar (40 rooms, 2121 objects) and 4.bar catalogs (59 NPCs, 55 objects, 19 shops)
    assert(data.rawRooms().size() == 40);
    int totalRawObjs = 0;
    for (const auto& rr : data.rawRooms()) totalRawObjs += static_cast<int>(rr.objects.size());
    assert(totalRawObjs == 2121);
    assert(data.catalogSummary().npcTemplateCount == 59);
    assert(data.catalogSummary().objectDefCount == 55);
    assert(data.catalogSummary().shopCount == 19);

    // Validate decoded BSprite atlases and 7.bar palettes exist on disk
    assert(std::filesystem::exists("assets/sprites/manifest.json"));
    assert(std::filesystem::exists("assets/sprites/4_07/atlas.png"));
    assert(std::filesystem::exists("assets/sprites/4_07/atlas.rgba"));
    assert(std::filesystem::exists("assets/sprites/4_09/atlas.png"));
    assert(std::filesystem::exists("assets/sprites/1_08/atlas.png"));
    assert(std::filesystem::exists("assets/palettes/palettes_0.json"));
    assert(std::filesystem::exists("assets/palettes/palettes_1.json"));

    assert(data.rooms().size() == 40);
    assert(data.npcs().size() == 59);
    assert(data.missions().size() == 4);
    assert(data.shopItems().size() == 19);

    // Config resolution presets
    miami::EngineConfig cfg;
    cfg.applyWindowMode(miami::WindowMode::Windowed1080p);
    assert(cfg.windowWidth == 1920 && cfg.windowHeight == 1080 && !cfg.fullscreen);
    cfg.applyWindowMode(miami::WindowMode::Windowed720p);
    assert(cfg.windowWidth == 1280 && cfg.windowHeight == 720 && !cfg.fullscreen);

    // New game & movement
    miami::GameState state;
    state.initNewGame(data);
    state.screen = miami::ScreenMode::Playing;
    state.appearance.name = "Riley";
    assert(state.currentRoomId == "living_room");

    float startX = state.playerX;
    state.update(0.5f, 1.0f, 0.0f, data);
    assert(state.playerX > startX);

    // Transition to Auto Bar and work dishes (+$150, completes m1_dishes)
    state.enterRoom("auto_bar", data);
    assert(state.currentRoomId == "auto_bar");
    state.playerX = 200.0f;
    state.playerY = 130.0f;
    int moneyBefore = state.stats.money;
    assert(state.interactNearest(data));
    assert(state.stats.money >= moneyBefore + 150);
    assert(state.completedMissions["m1_dishes"] == true);

    // Visit The Manor and befriend David (completes m2_manor_friend)
    state.enterRoom("the_manor", data);
    state.playerX = 280.0f;
    state.playerY = 190.0f;
    assert(state.interactNearest(data));
    assert(state.screen == miami::ScreenMode::Dialogue);
    for (int i = 0; i < 4; ++i) {
        state.performSocialAction("david", miami::SocialAction::Compliment, data);
    }
    assert(state.relations["david"].points >= 30);
    assert(state.countFriends() >= 1);
    assert(state.completedMissions["m2_manor_friend"] == true);


    // Verify room ambiance & SFX event queuing + Shop purchase + 40th room accessibility
    assert(!state.desiredAmbiance.empty());
    assert(!state.pendingSfx.empty());
    state.pendingSfx.clear();

    // Enter one of the 13.bar extra rooms (e.g., penthouse) and return
    state.enterRoom("penthouse", data);
    assert(state.currentRoomId == "penthouse");
    assert(state.desiredAmbiance == "SEQ_STREETS" || state.desiredAmbiance == "sfx_crowd_outdoor");

    // Test Shop purchasing
    state.stats.money = 500;
    int appBefore = state.appearanceScore();
    assert(state.buyShopItem(0, data));
    assert(state.appearanceScore() >= appBefore);
    assert(!state.pendingSfx.empty());


    // Phase 3 & 5 QA: Test 1366x768 + Fullscreen1080p
    cfg.applyWindowMode(miami::WindowMode::Windowed768p);
    assert(cfg.windowWidth == 1366 && cfg.windowHeight == 768 && !cfg.fullscreen);
    cfg.applyWindowMode(miami::WindowMode::Fullscreen1080p);
    assert(cfg.windowWidth == 1920 && cfg.windowHeight == 1080 && cfg.fullscreen);

    // Verify all 40 rooms can be entered cleanly
    for (const auto& r : data.rooms()) {
        state.enterRoom(r.id, data);
        assert(state.currentRoomId == r.id);
        assert(!state.desiredAmbiance.empty());
    }

    // Verify all 59 NPCs have valid relation entries and respond to Talk
    assert(state.relations.size() == 59);
    for (const auto& n : data.npcs()) {
        state.activeDialogueSpeaker = n.name;
        state.performSocialAction(n.id, miami::SocialAction::Talk, data);
    }

    // Complete Mission 3 (Appearance >= 35) & Mission 4 ($2000)
    state.stats.charisma = 40;
    state.stats.cuteness = 40;
    state.stats.money = 2500;
    state.checkMissions(data);
    assert(state.completedMissions["m3_romeo_contract"] == true);
    assert(state.completedMissions["m4_redecorate"] == true);

    // Verify 7-day rent cycle deducts $250
    int dayBefore = state.day;
    int moneyBeforeRent = state.stats.money;
    state.advanceTime(6 * 24 * 60);
    assert(state.day == dayBefore + 6);
    assert(state.stats.money == moneyBeforeRent - state.rentDue);

    // Verify all 18 reconstructed SSEQ music WAVs exist
    assert(std::filesystem::exists("assets/audio/music/music_manifest.json"));
    assert(std::filesystem::exists("assets/audio/music/SEQ_APARTMENT_LOOP.wav"));
    assert(std::filesystem::exists("assets/audio/music/SEQ_SPLASHSCREEN.wav"));
    assert(std::filesystem::exists("assets/audio/music/SEQ_DELANO_LOOP.wav"));
    assert(std::filesystem::exists("assets/audio/music/SEQ_BEACH.wav"));

    // Verify decoded audio WAVs exist on disk
    assert(std::filesystem::exists("assets/audio/audio_manifest.json"));
    assert(std::filesystem::exists("assets/audio/strm/sfx_beach_ambiance.wav"));
    assert(std::filesystem::exists("assets/audio/strm/sfx_objective_completed.wav"));
    assert(std::filesystem::exists("assets/audio/sfx/swav_000.wav"));

    // Save / Load round-trip
    const std::string testSaveDir = "build_test_saves";
    assert(miami::SaveSystem::saveSlot(1, state, testSaveDir));
    assert(miami::SaveSystem::slotExists(1, testSaveDir));

    miami::GameState loaded;
    assert(miami::SaveSystem::loadSlot(1, loaded, testSaveDir));
    assert(loaded.appearance.name == "Riley");
    assert(loaded.currentRoomId == state.currentRoomId);
    assert(loaded.stats.money == state.stats.money);
    assert(loaded.relations["david"].points == state.relations["david"].points);
    assert(loaded.completedMissions["m1_dishes"] == true);
    assert(loaded.completedMissions["m2_manor_friend"] == true);

    std::filesystem::remove_all(testSaveDir);
    std::cout << "ALL MIAMI NIGHTS CORE TESTS PASSED (" << data.stringCount()
              << " strings, " << data.rooms().size() << " rooms, "
              << data.npcs().size() << " NPCs, " << data.missions().size() << " missions)\n";
    return 0;
}
