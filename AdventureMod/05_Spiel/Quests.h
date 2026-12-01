#pragma once
//
// Quests.h -- Questsystem (Grundbaustein des Nutzers 2026-10-31, lauffaehig gemacht 2026-11-02)
// ---------------------------------------------------------------
// Ablauf: Freundliche Dorf-/Stadtbewohner (Feindlichkeit 3, Volk 0..15, keine Haendler, nicht Koenig/Hueterin) geben
// mit [R] einen Auftrag: Jagd (X Feinde besiegen), Erkundung (Ort erreichen), Saeuberung (am Ort X Feinde) oder
// Kopfgeld (am Ort den Anfuehrer). Ziele erscheinen auf der Karte (M) und oben rechts im Bild. Belohnung: Muenzen
// (Kupfer-Guthaben des Inventars), Erfahrung (das Spiel steigt selbst im Level auf), bei Saeuberung/Kopfgeld Platin.
// Alles laeuft auf dem Spielthread (Quests::Tick aus main.cpp). Speicher: Save\AdventureMod.db, je Welt und Charakter.
// Chat: "/quest", "/quest list", "/quest abbrechen", "/quest test" (Hook auf GameController::handleKeyDown 0x47E1B0).
//
#include <cstdint>
#include <string>
#include <vector>
#include "Cw.h"

namespace Quests {

    enum class QuestType : uint8_t {
        KillMobs = 0,        // X feindliche Wesen besiegen (irgendwo)
        ExploreLocation = 1, // markierten Ort erreichen
        ClearLocation = 2,   // markierten Ort aufsuchen und dort X Feinde besiegen
        KillBoss = 3         // markierten Ort aufsuchen und den Anfuehrer besiegen
    };

    enum class QuestState : uint8_t {
        Available = 0,
        Active = 1,
        ReadyToTurnIn = 2,
        Completed = 3
    };

    struct QuestMarkerInfo {
        int64_t worldX = 0, worldY = 0, worldZ = 0;   // Bloecke * 65536
        std::wstring label;
        uint32_t colorRgb = 0xFFD700;
        bool isReturnNpc = false;
    };

    struct QuestData {
        uint32_t id = 0;
        uint64_t giverNpcGuid = 0;
        std::wstring giverName;
        int64_t giverX = 0, giverY = 0, giverZ = 0;

        QuestType type = QuestType::KillMobs;
        QuestState state = QuestState::Available;

        std::wstring title, description, targetLocationName;

        int32_t targetRace = -1;
        std::wstring targetMobName;
        int32_t requiredCount = 1;
        int32_t currentCount = 0;

        int64_t targetX = 0, targetY = 0, targetZ = 0;
        float targetRadiusBlocks = 28.0f;

        int32_t rewardCopper = 500;     // Kupfer (100 = 1 Silber, 10000 = 1 Gold)
        int32_t rewardXp = 100;
        int32_t rewardPlatinum = 0;
        bool requireReturnToNpc = false;
        uint32_t seq = 0;               // Vorlage (Name/Titel werden beim Laden daraus neu gebildet)
    };

    cube::GameController* GetGameController();
    void Init();                                   // Chat-Hook setzen (einmal, Spielthread)
    void Tick(cube::GameController* gc);           // je Bild auf dem Spielthread
    bool HandleChatCommand(cube::GameController* gc, const std::wstring& message);
    std::vector<QuestMarkerInfo> GetActiveQuestMarkers();
    std::wstring GetHudOverlayText(cube::Creature* player);
    void DrawHud(cube::GameController* gc, int w, int h);   // aktive Auftraege oben rechts (Schrift des Spiels)
    bool SaveQuests();
    bool LoadQuests();
    bool RunSelfTests();
    std::string Status();

} // namespace Quests
