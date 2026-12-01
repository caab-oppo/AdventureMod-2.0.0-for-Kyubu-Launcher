# Änderungen

Das Format folgt locker dem Muster von *Keep a Changelog*. Die Versionsnummer steht in `mod.toml`.

## 2.0.0, erster öffentlicher Stand

### Neu und umgebaut
* Umbau auf den Modlader **kyubu 1.1**. Der Mod wird als `mods\adventuremod\` geladen, ohne Einschleusen von DLLs. Er läuft in `Cube.exe` und in `Server.exe`; die Optionen stehen in `config.toml` und `kyubu\config\adventuremod.toml`.
* Neues **AdventureSDK** (Namensraum `Cw`) als einzige Schnittstelle zu Spiel und kyubu: Hooks mit Konfliktprüfung, Adressen, Takt, Netzkanal, Ablage, Welt, Wesen, Händler, Inventar, Oberfläche, Chatbefehle, Luftschiffe und Absturzschutz.
* Neuer gemeinsamer Platzierer **`Cw::Bau`** für alle Bauwerke (Städte, Bergdörfer, Tempel, Dungeons, Biom-Dungeons, Minen, Hangbäume, Biompflanzen, Aether-Portale, native Bauwerke, Zonenmodelle) mit Vorrangliste (`Strukturen/Bauvorrang.txt`), Belegungsprüfung und bitgenauen Ortsformeln (`Werkzeuge/formeltest.cpp`).
* Sechs **Zusatzmods** als Eigenentwicklung, einzeln abschaltbar im Mods-Menü: CommandsMod (mit Tab-Vervollständigung), StutterFix, UnlimitedItemStacks, CreatureLevelDisplay, MovingClouds, PetFoodNames.
* **F9-Anzeige** unten rechts im Bild (Koordinaten, Biom, angehakte Strukturen), gezeichnet über das Widget des SDK (`Cw::Anzeige`).
* Bau mit CMake und MinGW-w64 (i686), mit `CMakePresets.json`, Toolchain-Datei für Linux und MSYS2 sowie einem GitHub-Workflow.
* Skript `Werkzeuge/paket.sh` für das Release-Zip.

### Weiterhin enthalten
* Eigene Biome, Aether-Welt, Städte der Elfen und Zwerge, Bergdörfer mit Luftschiff-Taxi, Tempel, Dungeon-Baukasten.
* Tierwelt, Mob-Labor, Questsystem, wandernder Händler, GemForge, Skills, Gegenstände, Rezepte, LAB-Fenster (F10).
* Mehrspieler über `Server.exe`.
