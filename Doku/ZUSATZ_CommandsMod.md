# ZUSATZ: Pflichtenheft CallbackManager.dll und CommandsMod.dll (Cube World Alpha)

Stand: 2026-12-01. Reine Leseanalyse (Disassembly mit capstone/pefile, Querverweise über Relokationen). Es gibt keinen Quelltext. Alle Angaben stammen aus dem Maschinencode der beiden DLLs und der Original-`Cube.exe`.

## 0. Konventionen und Sicherheitsstufen

* Spiel: `Cube.exe`, PE-Zeitstempel 0x51EA955E (2013-07-20 13:49:18 UTC), Ladeadresse 0x400000. Alle Spieladressen sind absolute VAs bei dieser Basis. Die DLLs addieren die Offsets zur Laufzeit zu `GetModuleHandleA(NULL)`, sind also ASLR-fest.
* kyubu-Symbole: Namen aus `<kyubu-Quellbaum>/symbols/cube-0x51EA955E.toml` (Build passt, gleicher Zeitstempel) und `mapping/types/*.toml`. Steht ein Name in Klammern mit "kyubu", gibt es dort eine Adresse. Namen mit "Vorschlag" sind von mir vergeben, weil kyubu die Adresse nicht benennt.
* Sicherheitsstufen: **[SICHER]** direkt im Code gelesen. **[WAHRSCHEINLICH]** aus Code plus kyubu-Doku geschlossen. **[UNKLAR]** nicht belegt.
* DLL-Adressen: Es gelten die bevorzugten Ladeadressen aus dem PE-Header (CallbackManager 0x6D9C0000, CommandsMod 0x69A80000). RVA = VA minus Basis.
* Beide DLLs sind mit MinGW (GCC 4.8.2/4.9.3) gebaut und binden libstdc++/libgcc statisch ein. Fast der gesamte `.text` ist Bibliothekscode. Der eigene Code ist winzig (CallbackManager RVA 0x12B0 bis 0x1A5F, CommandsMod RVA 0x12B0 bis 0x197F). Das wurde über Aufrufgraph und Relokationen geprüft: keine weiteren Verweise auf die Mod-Daten und Texte.
* Beide DLLs wurden 2018 gebaut (CallbackManager 2018-10-27, CommandsMod 2018-10-21, nach PE-Zeitstempel).

## 1. Gesamtablauf

1. Irgendein externer Lader (Injektor oder Mod-Lader, **[UNKLAR]** welcher, die `Cube.exe` importiert die DLLs nicht) lädt `CommandsMod.dll` in den Spielprozess.
2. `DllMain` (CommandsMod, RVA 0x1980) holt die Exe-Basis und startet bei `DLL_PROCESS_ATTACH` einen Thread mit Startadresse `RegisterCallbacks` (RVA 0x12B0).
3. Dieser Thread ruft `LoadLibraryA("CallbackManager.dll")`. Falls die DLL noch nicht geladen ist, läuft deren `DllMain`, die sechs Sprungpatches in `Cube.exe` schreibt (Abschnitt 2.3).
4. Der Thread ruft `GetProcAddress(h, "RegisterChatEventCallback")` und registriert `HandleMessage` (CommandsMod RVA 0x1520).
5. Danach wird jede Chatzeile, die der Spieler mit Enter abschickt, vor dem Senden an `HandleMessage` gegeben. Ergibt der Rückruf wahr, wird die Zeile verschluckt.

Keine Fehlerprüfung: Schlägt `LoadLibraryA` oder `GetProcAddress` fehl, wird ein Nullzeiger aufgerufen (Absturz). Es gibt keine Build- oder Bytes-Prüfung vor dem Patchen.

## 2. CallbackManager.dll

### 2.1 Eckdaten

* ImageBase 0x6D9C0000, Abschnitte `.text` RVA 0x1000, `.data` 0x15000, `.bss` 0x21000 (Größe 0x108).
* Importe: KERNEL32 (u.a. `VirtualProtect`, `GetModuleHandleA`), msvcrt (u.a. `memcpy`, `malloc`, `realloc`). Der eigene Code nutzt nur `GetModuleHandleA`, `VirtualProtect`, `memcpy` und Heap-Funktionen (für die Rückruflisten).
* Bei `DLL_PROCESS_ATTACH` (DllMain RVA 0x1770, stdcall @12, gibt immer 1 zurück): `base = GetModuleHandleA(NULL)`, in `.bss` RVA 0x21080 gespeichert, dann die sechs Hooks installiert. Bei anderen Gründen passiert nichts, es gibt kein Entfernen der Hooks.

### 2.2 Exporte

| Export | RVA | VA (Vorzugsbasis) | Aufrufkonvention / Signatur | Zweck |
|---|---|---|---|---|
| `DllMain@12` | 0x1770 | 0x6D9C1770 | stdcall | Hooks installieren |
| `RegisterChatEventCallback` | 0x1880 | 0x6D9C1880 | cdecl `void(bool(__stdcall*)(wchar_t* text, unsigned len))` | Chatzeile-Rückruf |
| `RegisterZoneDeleteCallback` | 0x18D0 | 0x6D9C18D0 | cdecl `void(void(__stdcall*)(Zone*))` | Zone wird gelöscht |
| `RegisterZoneLoadedCallback` | 0x1920 | 0x6D9C1920 | cdecl `void(void(__stdcall*)(Zone*))` | Zone wurde erzeugt |
| `RegisterPrimaryAttackAttemptCheckCallback` | 0x1970 | 0x6D9C1970 | cdecl `void(int(__stdcall*)(unsigned pressed))` | linke Maustaste, Hauptangriff |
| `RegisterAbilityAttackAttemptCheckCallback` | 0x19C0 | 0x6D9C19C0 | cdecl `void(int(__stdcall*)(unsigned pressed, unsigned slot))` | Fähigkeitenleiste |
| `RegisterDodgeAttemptCheckCallback` | 0x1A10 | 0x6D9C1A10 | cdecl `void(int(__stdcall*)(unsigned ebx))` | Ausweichrolle |
| `_Z15HandleChatEventPwj` | 0x1680 | 0x6D9C1680 | cdecl `bool HandleChatEvent(wchar_t*, unsigned)` | intern, vom Stub gerufen |
| `_Z16HandleZoneDeletej@4` | 0x1370 | | stdcall `void(unsigned)` | intern |
| `_Z16HandleZoneLoadedj@4` | 0x1300 | | stdcall `void(unsigned)` | intern |
| `_Z23HandleDodgeAttemptCheckj@4` | 0x13D0 | | stdcall `int(unsigned)` | intern |
| `_Z31HandlePrimaryAttackAttemptCheckj@4` | 0x1470 | | stdcall `int(unsigned)` | intern |
| `_Z31HandleAbilityAttackAttemptCheckjj@8` | 0x1500 | | stdcall `int(unsigned,unsigned)` | intern |
| `_Z16ASMHandleMessagev` | 0x12B0 | | nackter Stub | Hook 1 |
| `_Z19ASMHandleZoneLoadedv` | 0x1340 | | nackter Stub | Hook 2 |
| `_Z19ASMHandleZoneDeletev` | 0x13B0 | | nackter Stub | Hook 3 |
| `_Z10ASMM3Checkv` | 0x1420 | | nackter Stub | Hook 4 (Ausweichen) |
| `_Z10ASMM1Checkv` | 0x14C0 | | nackter Stub | Hook 5 (Hauptangriff) |
| `_Z17ASMAbilitiesCheckv` | 0x1570 | | nackter Stub | Hook 6 (Fähigkeiten) |

Die Handler werden über eine Zeigertabelle in `.data` (RVA 0x15000 bis 0x15014, im Image bereits mit den Zieladressen belegt) aufgerufen: `[0x15000]` HandleAbilityAttackAttemptCheck, `[0x15004]` HandlePrimaryAttackAttemptCheck, `[0x15008]` HandleDodgeAttemptCheck, `[0x1500C]` HandleZoneDelete, `[0x15010]` HandleZoneLoaded, `[0x15014]` HandleChatEvent. Die Stubs rufen sie mit `call dword ptr [0x6D9D50xx]`.

Es gibt keine Abmelde-Funktion. Jede `Register...`-Funktion hängt den Zeiger per `std::vector<void*>::push_back` hinten an (keine Duplikatprüfung, keine Sperre, keine Thread-Sicherheit). Rückrufe werden in Registrierreihenfolge aufgerufen.

### 2.3 Hook-Tabelle (alle sechs Patchstellen in Cube.exe)

Patchfunktion (RVA 0x1710, `patch(void* where, void* to)`): `VirtualProtect(where, 5, PAGE_EXECUTE_READWRITE=0x40, &alt)`, dann `where[0]=0xE9` und `*(int*)(where+1) = to - 5 - where`, dann `VirtualProtect(where, 5, alt, &tmp)`. Kein `FlushInstructionCache`, kein Prüfen der Originalbytes. Überschrieben werden immer genau 5 Bytes. Restbytes der Originalbefehle bleiben als unbenutzter Müll stehen, weil jeder Stub direkt hinter den ersetzten Befehl zurückspringt. Installationsreihenfolge wie unten (1 bis 6).

| Nr | Spieladresse | Originalbytes (komplette Befehle) | Stub | Rücksprung | Ort im Spiel |
|---|---|---|---|---|---|
| 1 | 0x47E61A | `83 BF CC 06 80 00 00` = `cmp dword ptr [edi+0x8006CC],0` (danach `74 2F` je 0x47E652) | ASMHandleMessage RVA 0x12B0 | 0x47E621 (das `je`) oder 0x47E6BF | `cube::GameController::onKeyDown` (kyubu 0x47E1B0), Enter-Zweig des Chats |
| 2 | 0x46ACD6 | `8B 0B 81 C1 44 0D 80 00` = `mov ecx,[ebx]` / `add ecx,0x800D44` | ASMHandleZoneLoaded RVA 0x1340 | 0x46ACDE (`call 0x59C480`) | `zone_loader_step` (kyubu 0x46A8A0), direkt nach `generateZone` |
| 3 | 0x624760 | `55 8B EC 56 8B F1` = `push ebp` / `mov ebp,esp` / `push esi` / `mov esi,ecx` | ASMHandleZoneDelete RVA 0x13B0 | 0x624766 (`call 0x624390`) | Scalar-deleting-Destruktor von `cube::Zone` (nur über Vtable 0x71E280 erreichbar) |
| 4 | 0x4A6CC3 | `F3 0F 11 74 24 18` `F3 0F 11 B4 24 80 00 00 00` = zwei `movss [esp+..],xmm6` (15 Bytes) | ASMM3Check RVA 0x1420 | 0x4A6CD2 (`test bl,bl`) | Spielerbewegung (Funktion ab 0x4A6B50, kyubu nennt sie "moveCharacter"), Ausweichrolle |
| 5 | 0x49BF7C | `80 7F 04 00 74 46` = `cmp byte ptr [edi+4],0` / `je 0x49BFC8` | ASMM1Check RVA 0x14C0 | 0x49BF82 (Taste gedrückt) oder 0x49BFC8 (nicht gedrückt) | `cube::GameController::update`, Hauptangriff vor `Creature::primaryAttack` (0x445410) |
| 6 | 0x49B635 | `80 7C 37 04 00` = `cmp byte ptr [edi+esi+4],0` (danach `0F 84 7A 07 00 00` je 0x49BDBA) | ASMAbilitiesCheck RVA 0x1570 | 0x49B63A (das `je`) | `cube::GameController::update`, Schleife über die Fähigkeitenleiste (kyubu `attackInputSite` 0x49B5B1) |

Bei Nr. 4 und Nr. 5 gilt: Die Stubs führen die überschriebenen Originalbefehle selbst aus (Nr. 4) bzw. ersetzen die Auswertung vollständig (Nr. 5, 6).

Rücksprungziele und Zeiger liegen in `.bss`: 0x21020 = 0x49B63A, 0x21030 = 0x49BFC8, 0x21034 = 0x49BF82, 0x21044 = 0x4A6CD2, 0x21054 = 0x624766, 0x21064 = 0x46ACDE, 0x21080 = Exe-Basis.

Rückruflisten (je drei Zeiger begin/end/capacity, `.bss`): Ability 0x21024/28/2C, Primary 0x21038/3C/40, Dodge 0x21048/4C/50, ZoneDelete 0x21058/5C/60, ZoneLoaded 0x21068/6C/70, Chat 0x21074/78/7C.

### 2.4 Die Hooks im Einzelnen

**Allgemein:** Alle Rückrufe sind `__stdcall` (Handler rechnen nach dem Aufruf `sub esp,N` für die vom Aufgerufenen entfernten Argumente). Erst werden alle registrierten Rückrufe aufgerufen, kein Kurzschluss.

#### Hook 1: Chat (ASMHandleMessage, RVA 0x12B0) [SICHER]

Spielkontext (`onKeyDown`, EDI = GameController, `[ebp+8]` = Taste): Ist das Chatfeld aktiv (`ChatWidget+0x180 != 0`, ChatWidget = `[GC+0x800A14]`) und die Taste Enter (0x0D) und der Text nicht leer (`ChatWidget+0x178` = Länge), wird der Text (`std::wstring` bei `ChatWidget+0x168`, MSVC2012-Layout: 16-Byte-Puffer, Länge +0x10, Kapazität +0x14) in einen `wostringstream` (bei `[ebp-0x140]`) kopiert und das erste Wort gelesen. Es folgen Vergleiche mit den eingebauten Befehlen:

| String | Adresse | Wirkung im Spiel |
|---|---|---|
| `/name` | 0x701040 | setzt den Spielernamen (`[player+0x1168]`) |
| `/connect` | 0x70104C | `client_connect` (kyubu 0x46FC50) |
| `/disconnect` | 0x701060 | `client_disconnect` (kyubu 0x4719F0) |
| `/namepet` | 0x701078 | Haustiername setzen, sonst Meldung "Pet name too long" (Farbe 1,0.2,0.2,1) |

Nur wenn das erste Wort keiner dieser vier Befehle ist, wird 0x47E61A erreicht. **Diese vier Befehle erreichen die Rückrufe also nie.** Danach: ist `GC+0x8006CC` (Socket, ungleich 0 = mit Server verbunden) gleich 0 (Einzelspieler), wird (Spieler-ID, Text) in die Liste `GC+0x1000E58` gelegt, sonst der Text in die Sendeliste `GC+0x1000E60` (unter Sperre `GC+0x2E4`-Welt). **[WAHRSCHEINLICH]** Deutung der beiden Listen.

Stub-Ablauf:
1. `eax = *(base+0x36B1C8)` (Spielcontroller-Zeiger `cube::game_controller`, 0x76B1C8), `eax = [eax+0x800A14]` (ChatWidget), `eax = [eax+0x178]` (Textlänge in Zeichen). `push eax` (zweites Argument `len`).
2. `push dword ptr [ebp-0x124]` (erstes Argument `text`). `[ebp-0x124]` ist `stringbuf+4` des `wostringstream`-Puffers bei `[ebp-0x128]`, also **[WAHRSCHEINLICH]** `_Gfirst`, der Anfang des Lesepuffers: eine Heap-Kopie des getippten Textes, die **nicht** nullterminiert ist (aus `0x40F3C0` abgeleitet: Kopie von `len*2` Bytes). Deshalb kopiert `HandleChatEvent` den Text in einen genullten Puffer.
3. `call HandleChatEvent` (cdecl). **Der Stub entfernt die beiden Argumente nicht vom Stack** (kein `add esp,8`): 8 Byte Stackleck, siehe 5.1.
4. `cmp eax,0`. Ungleich 0: `jmp base+0x7E6BF` (Zeile verschluckt). Gleich 0: Originalbefehl `cmp dword ptr [edi+0x8006CC],0` ausführen, `jmp base+0x7E621`.

Was "verschluckt" im Spiel bewirkt (0x47E6BF bis 0x47E6F5): Chattext auf "" setzen (`wstring_assign_cstr` 0x468000 mit leerem Wide-String 0x6FCCAC), Token-String und Stream zerstören, `ChatWidget+0x180 = 0` (Chat schließen). Es wird nichts gesendet und nichts lokal eingefügt. Das ist derselbe Ausgang wie nach `/connect`.

`HandleChatEvent` (RVA 0x1680):
1. 2048-Byte-Puffer auf dem Stack (0x200 Dwords) mit 0 füllen.
2. `memcpy(puffer, text, len*2)`. **Keine Längenprüfung**: ab 1024 Zeichen Stacküberlauf. Die Eingabelängenbegrenzung des ChatWidgets wurde nicht gefunden **[UNKLAR]**.
3. Für jeden registrierten Rückruf: `r = cb(puffer, len)`, nur das Low-Byte (`al`) zählt. Ergebnis = ODER über alle (bool).
4. Rückgabe `al`.

Der Rückruf bekommt also `wchar_t*` auf eine beschreibbare, nullterminierte (bei len < 1024) Kopie und die Länge in Zeichen. Rückgabe wahr = Zeile verschlucken. Für leere Zeilen (Länge 0) wird nicht aufgerufen. Läuft im Hauptthread (Tastaturbehandlung).

#### Hook 2: Zone geladen (ASMHandleZoneLoaded, RVA 0x1340) [SICHER bis auf Zeigerbedeutung]

Spielkontext: `zone_loader_step` (läuft im Zonen-Thread) ruft `cube::World::generateZone` (kyubu 0x5E4850, thiscall, zwei Stack-Argumente `zone_x`, `zone_y`, kyubu-Prototyp `void`) mit `ecx = *ebx + 0x2E4` (World). Der Hook sitzt direkt hinter dem Aufruf. Stub: `push eax,ebx,ecx,edx,edi,esi`, `push eax`, `call HandleZoneLoaded(eax)`, Register zurück, dann die beiden Originalbefehle (`mov ecx,[ebx]`, `add ecx,0x800D44`), `jmp 0x46ACDE`.

Argument ist EAX nach `generateZone`. Laut Epilog 0x5EE098 bis 0x5EE0B8 ist das `cube::Zone*` (die schon vorhandene Zone aus `getZone` 0x434D10, oder die neu gebaute in EDI), nur im Sonderfall fehlgeschlagener Allokation 0. **[WAHRSCHEINLICH]**, weil kyubu `generateZone` als `void` führt. Zone-Felder laut kyubu: `Zone+0x60 = zone_x`, `+0x64 = zone_y` (int32). Rückruf: `void __stdcall(Zone*)`. Wird je neu erzeugter Zone einmal im Zonen-Thread gerufen, ohne Sperre des Aufrufers.

#### Hook 3: Zone gelöscht (ASMHandleZoneDelete, RVA 0x13B0) [SICHER]

Stub am Anfang des Scalar-deleting-Destruktors (`ecx` = `this`, `[esp+4]` = Löschflag). Register sichern, `push ecx`, `call HandleZoneDelete(zone)`, Register zurück, die vier Originalbefehle (`push ebp; mov ebp,esp; push esi; mov esi,ecx`) nachbilden, `jmp 0x624766`. Rückruf `void __stdcall(Zone*)`, vor dem eigentlichen Zerstören der Zone. Thread: der, der die Zone löscht **[UNKLAR]**.

#### Hook 4: Ausweichrolle (ASMM3Check, RVA 0x1420) [SICHER]

Spielkontext (Funktion ab 0x4A6B50, EDI = GameController): `bl = GameController::vtable[1]()` (0x47F1D0, im Code `call [eax+4]` bei 0x4A6B89). Das ist die Prüfung "Eingabe blockiert": wahr, wenn Chat aktiv, Karte offen (`GC+0x8006E4`) oder andere Panels offen. Bei 0x4A6CD2: `test bl,bl; jne 0x4A6CF9` (Rolle verboten), sonst darf gerollt werden, wenn `[edi+0xA]` (mittlere Maustaste) gesetzt ist und die Ausdauer `[player+0x1194]` mindestens 0.25 (`[0x745D98]`) beträgt. (Laut kyubu-Atlas prüft das Spiel für die Rolle zusätzlich W `[edi+0xB]`, das wurde hier nicht nachgeprüft.)

Stub: führt die zwei `movss` aus, sichert EBX und EAX, ruft `HandleDodgeAttemptCheck(ebx)` mit dem **vollen** EBX (obere Bits unbestimmt), Ergebnis in EBX:
* `-1`: `ebx = 1` (Rolle gesperrt).
* `0`: alles unverändert.
* sonst: `ebx = 0` (Sperre aufgehoben; die Rolle erfolgt nur, wenn Taste und Ausdauer stimmen).

Gesamtergebnis = letzter Rückgabewert ungleich 0 aller Rückrufe. Quirk: Bei den Ergebnissen -1 und "sonst" werden `pop ebx; pop eax` in vertauschter Reihenfolge ausgeführt, EAX enthält danach den alten EBX. EAX wird laut 0x4A6CD2 ff. vor Gebrauch überschrieben **[WAHRSCHEINLICH harmlos]**.

#### Hook 5: Hauptangriff (ASMM1Check, RVA 0x14C0) [SICHER]

Spielkontext: `cube::GameController::update`. Davor wurde geprüft: Spielermodus ungleich 0x30 (`[player+0x68]`). Dann `cmp byte [edi+4],0` (linke Maustaste), bei gesetzt `call Creature::primaryAttack` (0x445410, `ecx` = Spieler). Der Stub liest `movzx eax, byte [edi+4]`, ruft `HandlePrimaryAttackAttemptCheck(pressed)`:
* `-1`: nach 0x49BFC8 (Angriff überspringen, "nicht gedrückt").
* `0`: Originalprüfung (`cmp byte [edi+4],0`): gedrückt nach 0x49BF82, sonst 0x49BFC8.
* sonst: nach 0x49BF82 (Angriff auslösen, auch ohne Taste).

Gesamtergebnis wieder letzter Wert ungleich 0.

#### Hook 6: Fähigkeiten (ASMAbilitiesCheck, RVA 0x1570) [SICHER]

Spielkontext: `GameController::update`, Schleife `esi = 1, 2, ...` über die Fähigkeitenleiste (`[edi+0x800814]`, `ModelVector::at` 0x468C60; leere Einträge werden übersprungen). Der Tastenzustand der Leiste liegt als Bytefeld ab `[edi+4+esi]`. Nach kyubu (`mapping/atlas/input.md`): `GC+6..+9` Tasten 1 bis 4, `GC+0xA` mittlere Maustaste, `GC+0xB` W; `GC+4` ist nach dem Code von Hook 5 die linke Maustaste, `GC+5` nach dieser Bytefolge vermutlich die rechte Maustaste **[UNKLAR]**. Der Slot-Index `esi` zählt ab 1, Slot 1 entspricht also `GC+5`. Der Stub ruft `HandleAbilityAttackAttemptCheck(pressed = byte [edi+esi+4], slot = esi)`. Rückruf `int __stdcall(unsigned pressed, unsigned slot)`:
* `-1`: ZF=1, die Fähigkeit wird übersprungen (nach 0x49BDBA).
* `0`: Originalprüfung `cmp byte [edi+esi+4],0`.
* sonst: ZF=0, Fähigkeit wird ausgelöst.

Gesamtergebnis: letzter Wert ungleich 0 aller Rückrufe (pro Schleifendurchlauf neu bestimmt).

### 2.5 Welche Rückrufe nutzt CommandsMod?

Nur `RegisterChatEventCallback` (mit `HandleMessage`). Die anderen fünf Register-Funktionen werden von CommandsMod nicht verwendet.

## 3. CommandsMod.dll

### 3.1 Eckdaten

* ImageBase 0x69A80000. Eigener Code RVA 0x12B0 bis 0x197F, Rest ist libstdc++.
* Exporte:

| Export | RVA | Konvention | Bedeutung |
|---|---|---|---|
| `DllMain@12` | 0x1980 | stdcall | `GetModuleHandleA(NULL)` nach `[0x69B20950]`; bei `DLL_PROCESS_ATTACH`: `CreateThread(0,0,RegisterCallbacks,0,0,0)`; gibt 1 zurück |
| `_Z17RegisterCallbacksv@0` | 0x12B0 | stdcall, aber `ret` ohne Argumentbereinigung | Thread: `LoadLibraryA`, `GetProcAddress`, `RegisterChatEventCallback(HandleMessage)`, Rückgabe 0 |
| `_Z13HandleMessagePwj@8` | 0x1520 | stdcall | der Chat-Rückruf `bool(wchar_t* msg, unsigned len)`; `len` wird ignoriert |
| `_Z12PrintMessagePw` | 0x1360 | cdecl | Text weiß ausgeben |
| `_Z12PrintMessagePwiii` | 0x13B0 | cdecl | Text mit Farbe (r,g,b je 0 bis 255) ausgeben |
| `_Z15ASMPrintMessagev` | 0x1300 | nackt | Übergabe an das ChatWidget (Abschnitt 3.3) |

* Statischer Initialisierer (Image 0x69AE7540): `std::ios_base::Init` (0x69B20954), setzt Farbe auf (1,1,1,1), registriert `atexit(0x12F0)`. Es gibt also schon vor dem ersten Aufruf die Farbe Weiß mit Alpha 1.

### 3.2 Globale Daten (CommandsMod `.bss`/`.data`)

| VA | RVA | Inhalt |
|---|---|---|
| 0x69B20040 | 0xA0040 | Objekt `std::wstring` (MSVC-Layout, nur vom Spiel gebaut und zerstört) |
| 0x69B20140 | 0xA0140 | Textpuffer `wchar_t[...]`, es werden höchstens 255 Zeichen kopiert |
| 0x69B20940 / 944 / 948 / 94C | 0xA0940 bis 0xA094C | Farbe als vier `float` (r, g, b, a), 0.0 bis 1.0 |
| 0x69B20950 | 0xA0950 | Exe-Basis |
| 0x69AEC004 / 008 / 00C | 0x6C004 bis 0x6C00C | Zeiger auf die drei Objekte oben (wstring, Textpuffer, Farbe), vom Linker gesetzt |

### 3.3 Ausgabeschicht (PrintMessage-Familie)

`PrintMessage(const wchar_t* msg)` (RVA 0x1360): `wcsncpy(0x69B20140, msg, 255)`, danach `r = g = b = a = 1.0f` und Sprung nach `ASMPrintMessage`. Beachte: Mehr als 255 Zeichen werden abgeschnitten, der Puffer bleibt nullterminiert, weil Zeichen 255 nie beschrieben wird. Durch das Setzen auf Weiß setzt ein einfacher Aufruf die Farbe immer zurück.

`PrintMessage(const wchar_t* msg, int r, int g, int b)` (RVA 0x13B0): `wcsncpy(...,255)`, dann `r' = r/255.0`, `g' = g/255.0`, `b' = b/255.0` (x87, als `float` gespeichert). **Alpha wird nicht angefasst** (bleibt, was der letzte einfache Aufruf oder der Initialisierer gesetzt hat, also 1.0). Das Spiel ignoriert Alpha sowieso (siehe unten). Die Werte laufen im Spiel durch `trunc(float * 255.0f)`: ich habe alle 256 Eingaben nachgerechnet, die Rundreise ist verlustfrei.

`ASMPrintMessage` (RVA 0x1300, ohne eigenen Stackrahmen, wird per `jmp` erreicht und kehrt direkt zum Aufrufer von `PrintMessage` zurück):
1. `ecx = [0x69AEC004]` (statisches wstring-Objekt), `push [0x69AEC008]` (Textpuffer), `call base+0xEB60`: `wstring_from_cstr` (kyubu 0x40EB60, thiscall, `ret 4`). Das Objekt wird neu konstruiert (nicht initialisiert vorausgesetzt).
2. `ecx = [*(base+0x36B1C8) + 0x800A14]` (ChatWidget), `push [0x69AEC00C]` (Farbzeiger), `push [0x69AEC004]` (wstring-Zeiger), `call base+0x3AB30`: **ChatWidget::addMessage(wstring*, float[4]*)** (Vorschlag, ohne kyubu-Name, thiscall, `ret 8`). Die Funktion wandelt r, g, b (nicht a) mit `trunc(x*255.0f)` in drei Bytes um und ruft `base+0x3A500` (ChatWidget::addLine(wstring*, byte[3]*), ret 8, Vorschlag).
3. `ecx = [0x69AEC004]`, `call base+0x193E50` (0x593E50, wstring-Tidy: gibt den Heap-Puffer frei, setzt Länge 0).

Sie wird synchron im Spielthread aus dem Chat-Rückruf heraus gerufen, es gibt keine Sperren. Der gemeinsame wstring/Puffer ist nicht wiedereintrittsfest.

**Verhalten von `addLine` im Spiel** (0x43A500, wichtig für das Verständnis der Zeilenumbrüche): Es gibt keinen automatischen Zeilenumbruch nach einer Nachricht. Der Text wird an die aktuelle letzte Zeile des Chats angehängt. Der Text wird bei jedem Leerzeichen (0x20), `'\n'` (0x0A) und `'\r'` (0x0D) in "Wörter" zerlegt, wobei jedes Trennzeichen als eigenes Ein-Zeichen-Element erhalten bleibt. Dann wird jedes Element gemessen (`0x65E720`, Leerzeichen fest 5 Pixel) und in die Zeilenliste (`ChatWidget+0x160`) einsortiert. Ein Element, das genau `"\n"` oder `"\r"` ist, legt eine **neue leere Zeile** an (0x43AA79). Zeilenumbruch bei Überlänge geschieht automatisch an der Widgetbreite. Das Spiel selbst beendet seine Meldungen ebenfalls mit `"\n"` (z.B. 0x701020 `"Connected.\n"`, 0x7010B0 `"You can't carry more of these items.\n"`, 0x701878 `"You receive a mana cube.\n"`).

### 3.4 Hilfsfunktionen für Ausgaben

* **PrintPrefixed(msg)** (RVA 0x1460), Ausgabe mit Präfix:
  1. `PrintMessage(L"[")` weiß
  2. `PrintMessage(L"CommandsMod", 255, 140, 0)` orange
  3. `PrintMessage(L"] ")` weiß (mit Leerzeichen)
  4. `PrintMessage(msg)` weiß
* **PrintHelpLine(cmd, desc)** (RVA 0x14C0), ohne Präfix:
  1. `PrintMessage(cmd, 50, 255, 127)` (Frühlingsgrün)
  2. `PrintMessage(L" - ")` weiß (wörtlich Leerzeichen, Bindestrich, Leerzeichen)
  3. `PrintMessage(desc)` weiß
  4. `PrintMessage(L"\n")` weiß

Jeder `PrintMessage`-Aufruf ist ein eigener `addLine`-Aufruf, die Teile eines Satzes stehen aber in derselben Chatzeile, weil kein Zeilenumbruch erzwungen wird.

### 3.5 HandleMessage, Ablauf (RVA 0x1520, stdcall `bool(wchar_t* msg, unsigned len)`, `ret 8`)

Pseudocode, 1:1 zum Code:

```
GC     = *(Controller**)0x76B1C8
player = *(Creature**)(GC + 0x39C)          // World+0xB8 = local_player, World bei GC+0x2E4
// player wird sofort gelesen, auch für /help (kein Nullprüfen)
if wcscmp(msg, L"/help")   == 0 { Hilfe;   return true }
if wcscmp(msg, L"/coords") == 0 { Koordinaten; return true }
if wcscmp(msg, L"/chunks") == 0 { Chunks;   return true }
if swscanf(msg, L"/tp %llu %llu %llu", &x,&y,&z) == 3     { player.pos = (x,y,z); "Teleporting.\n"; return true }
if swscanf(msg, L"/tpch %llu %llu",    &cx,&cy)  == 2     { player.pos.x = cx<<24; player.pos.y = cy<<24; "Teleporting.\n"; return true }
if swscanf(msg, L"/move %llu %llu %llu", &dx,&dy,&dz) == 3 { player.pos += (dx,dy,dz); "Teleporting.\n"; return true }
if swscanf(msg, L"/settime %d:%d", &h,&m) == 2 {
    *(int*)(GC + 0x800440) = h*3600000 + m*60000;
    swprintf(buf, L"Changing time to %d:%02d.\n", h%24, m%60);
    PrintPrefixed(buf); return true }
return false
```

Positionsfelder: `player+0x10` = `pos.x`, `+0x18` = `pos.y`, `+0x20` = `pos.z`, je `int64` (kyubu `cube::CreatureData.pos`, 65536 Einheiten je Block, 2^24 je Zone = 256 Blöcke, x Ost, y Nord, z oben). Zeit: `GC+0x800440` = `World+0x80015C` (kyubu `cube::World.time`, Millisekunden seit Mitternacht, 0 bis 86 400 000).

#### Parsing im Detail [SICHER]

* Vergleiche mit `wcscmp`: **exakt, Groß/Kleinschreibung zählt**, keine Argumente erlaubt. `"/help "`, `"/Help"`, `"/help 2"` sind keine Befehle, sie gehen als normaler Chat hinaus.
* Zahlen via `swscanf` der msvcrt (nicht MinGW): `%llu`/`%d`, nur Dezimal (kein `0x`, keine Gleitkommazahlen, kein Tausendertrenner). Führende Leerzeichen werden übersprungen, Vorzeichen `+`/`-` sind erlaubt. Ein Leerzeichen im Format steht für beliebig viele (auch null) Leerzeichen. Folglich: `"/tp5 6 7"` wird akzeptiert, und Text nach der letzten Zahl wird ignoriert (`"/tp 1 2 3 foo"` gilt).
* `%llu` mit negativem Eingabewert wird zu `2^64 - n` (Zweierkomplement). Dadurch wirken negative Werte bei `/move` als Subtraktion. **[WAHRSCHEINLICH]** (msvcrt-Verhalten, nicht getestet).
* Überlauf über 2^64 wird nicht erkannt. Zu wenige Zahlen (`"/tp 1 2"`) lassen `swscanf` einen Wert ungleich 3 liefern, der Befehl wird nicht erkannt und die Zeile geht als normaler Chat an alle. **Es gibt keine einzige Fehlermeldung oder Syntaxhilfe.**
* Reihenfolge der Prüfung ist wichtig: `/tp` vor `/tpch` (das Präfix von `/tpch ...` scheitert an `%llu`, weil auf `/tp` das Zeichen `c` folgt), dann `/tpch`, `/move`, `/settime`.
* `/settime`: `"%d:%d"`. Erlaubt `6:0`, `06:00`, `-1:5`; **nicht** `6 : 00` (Leerzeichen vor dem Doppelpunkt) und nicht `6.00`. Wertebereich nicht geprüft.
* `msg` ist die vom Callback-Manager angelegte Kopie, wird nicht verändert.
* Die Rückgabe `true` (EAX=1) verschluckt die Zeile, `false` (EAX=0) lässt sie normal laufen. Alle erkannten Befehle (auch `/help`) geben `true` zurück.

### 3.6 Alle Befehle

| Befehl | Syntax (Eingabe) | Wirkung |
|---|---|---|
| `/help` | genau `/help` | Hilfetext ausgeben (keine Seiten) |
| `/coords` | genau `/coords` | absolute Koordinaten ausgeben |
| `/chunks` | genau `/chunks` | Zone-Koordinaten ausgeben |
| `/tp` | `/tp <x> <y> <z>` (drei vorzeichenlose 64-Bit-Zahlen) | Spielerposition direkt setzen |
| `/tpch` | `/tpch <chunk x> <chunk y>` | Position auf Zonenecke setzen, z bleibt |
| `/move` | `/move <x> <y> <z>` | Position relativ verschieben |
| `/settime` | `/settime <hour>:<minute>` (`%d:%d`) | Tageszeit setzen |

Hinweis zu den Begriffen: "chunk" heißt im Mod eine Zone (256 mal 256 Blöcke, 2^24 Positionseinheiten je Achse). Das ist nicht der 32-Block-"Chunk" des Spiel-Renderers (kyubu `GC+0x2AC`).

#### /help [SICHER]

Ausgabereihenfolge (Farben in Klammern, w = weiß 255,255,255):

1. PrintPrefixed: `[` (w), `CommandsMod` (255,140,0), `] ` (w), `List of commands:\n` (w)
2. je eine PrintHelpLine (Befehl in 50,255,127, dann `" - "` w, Beschreibung w, `"\n"` w):

| Befehl (grün) | Beschreibung (weiß) |
|---|---|
| `/help` | `displays this` |
| `/coords` | `displays your absolute coordinates` |
| `/chunks` | `displays your coordinates in terms of chunks` |
| `/tp <x> <y> <z>` | `teleports you in terms of absolute coordinates` |
| `/tpch <chunk x> <chunk y>` | `teleports you in terms of chunks` |
| `/move <x> <y> <z>` | `teleports you with relative coordinates` |
| `/settime <hour>:<minute>` | `Sets the time of day` |

Es gibt keine Seiten, keine Argumente und keine Hilfe zu einzelnen Befehlen. Hilfezeilen tragen kein `[CommandsMod]`-Präfix.

#### /coords [SICHER]

Liest die drei `int64` `player+0x10`, `+0x18`, `+0x20` und gibt per `swprintf(buf, fmt, x, y, z)` aus (`swprintf` der msvcrt, ohne Längenangabe, Stackpuffer 261 Zeichen):

`World coordinates:\nX: %llu\nY: %llu\nZ: %llu\n`

Ausgabe über PrintPrefixed (Präfix orange, Rest weiß). Weil `%llu` benutzt wird, erscheinen negative Positionen als riesige vorzeichenlose Zahlen (die Welt liegt normalerweise im Positiven, **[WAHRSCHEINLICH]** kein Problem).

#### /chunks [SICHER]

`swprintf(buf, fmt, (uint32)(x >> 24), (uint32)(y >> 24), z)` (logische Verschiebung, 32-Bit-Ergebnis über `shrd`):

`Chunk coordinates:\nX: Chunk %u\nY: Chunk %u\nZ: %llu\n`

Das Z ist die absolute Höhe (volle Einheiten), nicht umgerechnet. Ausgabe über PrintPrefixed.

#### /tp [SICHER]

Schreibt (x,y,z) unverändert in `player+0x10/+0x18/+0x20`. Keine Prüfung des Wertebereichs, keine Umrechnung (Einheiten: 1 Block = 65536), kein Zurücksetzen von Geschwindigkeit, kein Nachladen von Terrain, kein Aufruf einer Spielfunktion. Ausgabe über PrintPrefixed: `Teleporting.\n`.

#### /tpch [SICHER]

`pos.x = cx << 24`, `pos.y = cy << 24` (64-Bit-Linksverschiebung, also die Zonenecke), `pos.z` bleibt. Keine Prüfung: Zonenindizes über 0xFFFF liegen außerhalb des Regionsfelds der World (`World+0xBC`, 1024 mal 1024 Einträge nach kyubu) und führen **[WAHRSCHEINLICH]** zu Zugriffen außerhalb. Ausgabe wie `/tp`.

#### /move [SICHER]

`pos.x += dx`, `pos.y += dy`, `pos.z += dz` (64-Bit `add/adc`, Überlauf wickelt um). Ausgabe wie `/tp`.

#### /settime [SICHER]

`*(int*)(GC + 0x800440) = h * 0x36EE80 + m * 0xEA60` (also `h*3 600 000 + m*60 000` ms), **ungekürzt und ohne Bereichsprüfung** (z.B. `30:00` oder negative Werte werden so gespeichert). Die Ausgabe zeigt dagegen `h % 24` und `m % 60` (vorzeichenbehaftete Division, Rest kann negativ sein): `Changing time to %d:%02d.\n`. Ausgabe über PrintPrefixed. Es wird kein Spielfunktionsaufruf verwendet, nur der direkte Schreibzugriff.

### 3.7 Was es in diesem Build nicht gibt (ausdrücklich belegt)

* **Kein Verlauf mit Pfeiltasten.** CommandsMod hakt keine Tasten, hat keinen Tastaturcode, keinen Speicher für vergangene Eingaben. Auch das ChatWidget des Spiels (Taste-Handler 0x43A0D0) kennt nur Enter, Backspace, Links 0x25, Rechts 0x27, Pos1 0x24, Ende 0x23, Entf 0x2E, aber **kein** Hoch/Runter (0x26/0x28).
* **Keine Dateien.** Der gesamte eigene Code ruft nur `wcsncpy`, `wcscmp`, `swscanf`, `swprintf`, `LoadLibraryA`, `GetProcAddress`, `GetModuleHandleA`, `CreateThread` (und in totem Code `VirtualProtect`). Es werden keine Pfade gelesen oder geschrieben, es gibt keine Konfiguration.
* **Keine Hilfeseiten, keine Parameter, keine Fehlermeldungen, keine Rechteprüfung, kein Serverteil.**
* **Toter Code** in CommandsMod: (a) RVA 0x1430, Funktion `SetTime(hour, min)` (schreibt dieselbe Formel nach `GC+0x800440`), (b) RVA 0x1920, eine Kopie der 5-Byte-Patchfunktion aus CallbackManager. Beide haben keine Aufrufer. Für den Nachbau nicht nötig.

### 3.8 Mehrspieler und Server

* Der Rückruf läuft vor der Verzweigung "verbunden oder nicht" (Hook 1 sitzt vor dem Test `GC+0x8006CC`). Die Befehle wirken deshalb gleich im Einzelspieler und als verbundener Client, und erkannte Befehle werden **nie an den Server gesendet**. Ein Servereigener `/help` ist dadurch nicht erreichbar. Unerkannte Zeilen (inkl. falsch getippter Befehle) gehen als normaler Chat an alle.
* Alle Wirkungen sind rein clientseitig (lokales Schreiben ins Spielspeicherabbild). Server.exe wird nicht gepatcht (andere Adressen, nur `Cube.exe` ist abgedeckt).
* `/tp`, `/tpch`, `/move`: Die Spielerkreatur eines Clients wird laut kyubu vom Netzwerk nie überschrieben (`GameController.player`), die Position wird dem Server mit den normalen Kreaturen-Updates gemeldet. Ob der Server sie annimmt, ist serverabhängig **[UNKLAR]**.
* `/settime`: kyubu vermerkt für `World.joined`, dass die Zeit eines verbundenen Clients die des Servers ist (kyubus eigener `world_time_set` wird dort abgelehnt). Der rohe Schreibzugriff des Mods wird dort **[WAHRSCHEINLICH]** bei der nächsten Serveraktualisierung überschrieben. Nicht getestet.

## 4. Bekannte Absturzursache: Chatzeilen mit '\n'

### 4.1 Wo '\n' entsteht (alle Stellen, [SICHER])

Jede Ausgabe des Mods enthält Zeilenenden:

| Stelle | Text (wörtlich, `\n` = Zeilenumbruch) | RVA des Strings |
|---|---|---|
| Hilfe-Kopf | `List of commands:\n` | 0x73128 |
| Hilfezeilen (7 Stück) | je eigener `PrintMessage(L"\n")` mit dem Einzelstring `\n` | 0x73118 |
| `/coords` | `World coordinates:\nX: %llu\nY: %llu\nZ: %llu\n` (vier `\n`, davon drei mitten im Text) | 0x733FC |
| `/chunks` | `Chunk coordinates:\nX: Chunk %u\nY: Chunk %u\nZ: %llu\n` | 0x73454 |
| `/tp`, `/tpch`, `/move` | `Teleporting.\n` | 0x734E2 |
| `/settime` | `Changing time to %d:%02d.\n` | 0x73568 |

(RVA relativ zur Image-Basis des CommandsMod, VA = 0x69A80000 + RVA. Die Strings liegen als UTF-16 in `.rdata`.)

### 4.2 Was das Spiel damit tut (Code gelesen)

Das Spiel nutzt `'\n'` selbst als Zeilenende-Token (siehe 3.3), und sein eigener Code gibt Meldungen mit angehängtem `"\n"` aus. `'\n'` allein kann in der Originalpipeline also nicht die Ursache sein. Die Pipeline ist:

1. `PrintMessage(w)` kopiert höchstens 255 Zeichen nach `0x69B20140`.
2. Das ASM-Stück baut daraus mit dem Spiel-Konstruktor `0x40EB60` einen MSVC-`std::wstring` im statischen Objekt `0x69B20040`.
3. `addMessage` (0x43AB30) und `addLine` (0x43A500) zerlegen am `'\n'` und legen eine neue leere Zeile in `ChatWidget+0x160` an.
4. Der wstring wird mit 0x593E50 freigegeben.

### 4.3 Hypothesen zur Absturzursache [UNKLAR, nicht bewiesen]

Statisch ließ sich kein Absturz allein durch `'\n'` in der Originalpipeline nachweisen. Plausible Auslöser, die beim Nachbau zu beachten sind:

1. **Fremder wstring**: Das Spiel erwartet das MSVC2012-Layout (16-Byte-Puffer, Länge +0x10, Kapazität +0x14, 24 Byte). Ein `std::wstring` aus MinGW/libstdc++ hat ein anderes Layout und stürzt in `addLine` beim Zerlegen und Freigeben ab, sobald der Text ein Trennzeichen enthält. Das Original umgeht das über den Spiel-eigenen Konstruktor 0x40EB60.
2. **Text mit `'\n'` als letztes Element**: Das Ende erzeugt eine neue leere letzte Zeile (0x43AA79). Alles, was später die erste Wortliste der letzten Zeile voraussetzt, könnte darauf stolpern. Im Original ist das der Normalfall (alle Meldungen enden so), also nur relevant, wenn der Nachbau eigenen Zeilencode benutzt.
3. **Mehrfach-`'\n'` in einem Aufruf** (Hilfe mit sieben Zeilen, `/coords`): gleiche Wirkung wie mehrere Einzelaufrufe (für jeden `'\n'` eine neue Zeile). Auch das ist im Original der Normalfall.
4. **Aufruf aus dem falschen Thread**: `PrintMessage` greift ohne Sperre auf `ChatWidget` zu und benutzt gemeinsame statische Objekte. Aus dem Zonen-Thread (Hooks 2 und 3) oder parallel gerufen ist das unsicher.
5. **Stackleck von Hook 1** (siehe 5.1): Es hängt nicht am Text und tritt bei jeder Zeile auf, kommt also als Ursache nur in Frage, wenn der Absturz nicht textabhängig ist (EBX kehrt mit falschem Wert zu USER32 zurück).

Empfehlung für den Nachbau: Texte nur über den Spiel-wstring-Konstruktor und `addMessage` ausgeben, im Hauptthread, mit demselben Aufbau wie im Original, und für Tests die Ausgabe jeweils mit und ohne `'\n'` vergleichen.

## 5. Auffälligkeiten und Risiken (für "genau so wie er ist" und für Verbesserungen)

### 5.1 Stackleck in Hook 1 [SICHER]

`ASMHandleMessage` legt zwei Argumente auf den Stack und ruft das cdecl-`HandleChatEvent`, aber es gibt kein `add esp,8` (weder im Pfad "verschluckt" noch im Pfad "durchlassen"). Folge: Im Epilog von `onKeyDown` (0x47E90C bis 0x47E927: `pop ecx; pop edi; pop esi; pop ebx; mov esp,ebp; pop ebp; ret 4`) lesen die vier `pop`-Befehle um 8 Byte verschoben. `ESP` und Rücksprungadresse bleiben richtig (wegen `mov esp,ebp`), aber **EBX, ESI und EDI sind danach verfälscht** (EDI = Textlänge, ESI = Cookiewert, EBX = der gesicherte EDI des Aufrufers). Der Aufrufer ist `window_proc` (kyubu 0x4C83F0, Aufruf `call [GC-Vtable+8]` bei 0x4C84CD): Er stellt nur EDI und ESI aus seinem eigenen Rahmen wieder her. Sein EDI ist 1 (`mov edi,1` im Prolog), und EBX sichert er nicht. EBX kommt also mit dem Wert 1 statt dem ursprünglichen zurück zu USER32. Ob das zu Instabilität führt, wurde nicht geprüft **[UNKLAR]**. Es trifft jede abgeschickte Zeile, die nicht mit einem der vier Spielbefehle beginnt, unabhängig vom Text. Beim Nachbau wäre `add esp,8` nach dem Aufruf die saubere Korrektur.

### 5.2 Weitere Risiken

* `HandleChatEvent` überläuft bei Textlänge über 1024 Zeichen den Stackpuffer.
* `HandleMessage` liest `player = [GC+0x39C]` vor jeder Prüfung und dereferenziert es bei `/coords`, `/chunks`, `/tp`, `/tpch`, `/move` ohne Nullprüfung (Chat existiert nur im Spiel, Spieler ist dann gesetzt).
* `RegisterCallbacks` läuft in einem eigenen Thread und kann zeitlich mit dem Spielstart und dem Patchen der Exe durch `CallbackManager.DllMain` überlappen (nicht atomare 5-Byte-Patches im laufenden Prozess).
* `RegisterCallbacks` ist als Thread-Startfunktion mit `ret` statt `ret 4` gebaut (harmlos, weil der Thread danach endet).
* Kein Prüfen, ob die `Cube.exe` wirklich Build 0x51EA955E ist. Bei einem anderen Build werden fremde Bytes überschrieben.
* Hook 4 (Ausweichrolle): die vertauschten `pop`-Befehle (siehe 2.4).
* Größe der Eingabe (`/tpch 70000 5`) und Werte ohne Prüfung (siehe 3.6).

## 6. Checkliste für einen originalgetreuen Nachbau

1. DLL mit Export `RegisterChatEventCallback` (cdecl) und Chat-Hook bei 0x47E61A wie in 2.4. Optional die fünf weiteren Hooks und Register-Funktionen (CommandsMod braucht sie nicht).
2. Chat-Rückruf `bool __stdcall HandleMessage(wchar_t* msg, unsigned len)`, Registrierung asynchron per Thread nach dem Laden ist nicht nötig, aber erlaubt.
3. Befehle exakt wie in 3.5 und 3.6: `wcscmp` für `/help`, `/coords`, `/chunks`, `swscanf`-Formate wörtlich `L"/tp %llu %llu %llu"`, `L"/tpch %llu %llu"`, `L"/move %llu %llu %llu"`, `L"/settime %d:%d"` in genau dieser Reihenfolge. Unerkanntes: `false` zurückgeben, keine Fehlermeldung.
4. Ausgabe wie in 3.3 und 3.4: Präfix `[` (weiß) `CommandsMod` (255,140,0) `] ` (weiß) dann Text weiß, Hilfebefehle in (50,255,127), `" - "` und Beschreibung weiß, danach `"\n"`.
5. Position: `player = *(Creature**)(GC+0x39C)`, `int64` bei `+0x10/+0x18/+0x20`. Zeit: `*(int32*)(GC+0x800440)` in Millisekunden.
6. Alle Texte wörtlich aus 3.6 und 4.1 übernehmen (`\n` am Ende gehört dazu).
7. Verhalten bewusst entscheiden, wo das Original fehlerhaft ist (Abschnitt 5). Wer "genau so wie er ist" baut, übernimmt Zeichenlimit 255, fehlende Fehlermeldungen und die Unprüfbarkeit der Zahlenbereiche.

## 7. Offene Punkte

* Welcher Lader die DLLs in den Prozess bringt (nicht aus den DLLs ersichtlich).
* Genaue Bedeutung von `[ebp-0x124]` (`_Gfirst`) im Chat-Hook (aus dem Spielcode erschlossen, nicht dynamisch geprüft).
* Maximale Länge der Chateingabe im Spiel.
* Ob im Mehrspielermodus Server Position und Zeit des Clients übernehmen oder zurücksetzen.
* Ursache des gemeldeten Absturzes mit `'\n'` (Hypothesen in 4.3, keine statisch beweisbare Stelle).
* Ob EAX bei Hook 2 immer ein gültiger `Zone*` ist (Epilogcode spricht dafür, kyubu führt die Funktion als `void`).
* Thread, in dem Hook 3 (Zone gelöscht) läuft.

## 8. Anhang

### 8.1 Verwendete Spielfunktionen und -felder

| Adresse / Offset | Bedeutung | kyubu-Name |
|---|---|---|
| 0x76B1C8 | Zeiger auf den GameController | `cube::game_controller` (globals.toml) |
| 0x47E1B0 | `onKeyDown` | `cube::GameController::onKeyDown` |
| 0x46A8A0 | Zonen-Lader | `zone_loader_step` |
| 0x5E4850 | Zone erzeugen | `cube::World::generateZone` |
| 0x434D10 | Zone suchen | `cube::World::getZone` |
| 0x6240F0 | Zone-Konstruktor | `cube::Zone::Zone` |
| 0x624390 / 0x624760 | Zone-Destruktor / Scalar-deleting (Hook 3) | ohne Adresse in kyubu |
| 0x445410 | Hauptangriff | `cube::Creature::primaryAttack` |
| 0x49B5B1 / 0x49BE99 | Fähigkeitenblock / Bogen-Loslassen | `attackInputSite`, `bowReleaseSite` |
| 0x4A6B50 | Spielerbewegung inkl. Ausweichrolle | ohne Symbol |
| 0x47F1D0 | GC-Vtable-Slot 1: Eingabe blockiert | ohne Symbol (Vorschlag `isInputBlocked`) |
| 0x40EB60 | wstring aus C-String | `wstring_from_cstr` |
| 0x468000 | wstring zuweisen | `wstring_assign_cstr` |
| 0x593E50 | wstring freigeben | ohne Symbol |
| 0x43AB30 / 0x43A500 | ChatWidget::addMessage / addLine | ohne Symbol (Vorschlag) |
| 0x43A0D0 | ChatWidget-Tastenbehandlung | ohne Symbol |
| 0x4393B0 | ChatWidget-Konstruktor | `cube::ChatWidget::ChatWidget` |
| 0x46FC50 / 0x4719F0 | Verbinden / Trennen | `client_connect`, `client_disconnect` |
| GC+0x39C | lokaler Spieler (`World+0xB8`) | `cube::World.local_player` |
| GC+0x2E4 | World (eingebettet) | `cube::GameController.world` |
| GC+0x800440 | Tageszeit ms (`World+0x80015C`) | `cube::World.time` |
| GC+0x8006CC | Socket (verbunden) | `cube::GameController.socket` |
| GC+0x8006D0 | Spieler (gleich wie `[GC+0x39C]`) | `cube::GameController.player` |
| GC+0x800A14 | ChatWidget-Zeiger | ohne Feldname |
| ChatWidget+0x168 / +0x178 / +0x180 / +0x188 | Eingabetext (wstring) / Länge / aktiv / Cursor | Offsets aus Code |
| GC+4 bis +0xB | Maus- und Tastenbytes (links, rechts, 1 bis 4, mitte, W) | kyubu input.md |
| Creature+0x10 / +0x18 / +0x20 | Position x / y / z (`int64`) | `cube::CreatureData.pos` |
| Zone+0x60 / +0x64 | Zonen-x / -y | `cube::Zone.zone_x` |

### 8.2 Hilfsskripte (`<Arbeitsordner>/werkzeug/`)

* `disdll.py DLL von bis` disassembliert einen DLL-Bereich (VA).
* `exe.py von bis`, `exea.py von bis` disassembliert `Cube.exe` (`exea.py` mit kyubu-Namen an Aufrufzielen).
* `sym.py ADR...` sucht das nächste kyubu-Symbol.
* `strs.py DLL` listet Strings (Narrow und Wide) mit Adressen.
* `info.py DLL` zeigt Abschnitte, Exporte und Importe.
* `xref.py DLL von bis` findet Verweise über Relokationen.
* `callgraph.py DLL von bis` listet Aufrufziele mit aufgelösten Import-Thunks.
