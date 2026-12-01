# ZUSATZ: Pflichtenhefte der fünf kleinen Mods

Gegenstand: StutterFix.dll, UnlimitedItemStacks.dll, CreatureLevelDisplay.dll, PetFoodNamesMod.dll, MovingClouds.dll (alle in `<Arbeitsordner>/`).
Ziel: Ein anderer Entwickler kann jeden Mod Verhalten für Verhalten nachbauen.
Zielprogramm: `Cube.exe` (Build 2013-07-20, kyubu-Build `cube-0x51EA955E`), Ladeadresse 0x400000. Alle Adressen sind virtuelle Adressen (VA) bei dieser Basis, sofern nicht "RVA" dabeisteht. DLL-interne Adressen sind VA bei der bevorzugten DLL-Basis (jeweils angegeben).
Quelltext lag nicht vor. Alles ist aus dem Maschinencode abgeleitet (capstone, i686-w64-mingw32-objdump, pefile). Kennzeichnung: **[sicher]** direkt im Code gelesen, **[abgeleitet]** logisch gefolgert, **[unsicher]** Deutung ohne Beleg.

---------------------------------------------------------------------

## 0. Gemeinsame Befunde (gelten für alle fünf Mods)

### 0.1 Keine Verbindung zum CallbackManager [sicher]
* Keine der fünf DLLs importiert `CallbackManager.dll`, ruft `LoadLibrary`/`GetProcAddress` auf diese DLL auf oder enthält den Text "Callback", "CubeMod" oder "Launcher" (Zeichenkettensuche in allen fünf Dateien: 0 Treffer; die Importtabellen enthalten nur KERNEL32, msvcrt bzw. UCRT/VCRUNTIME, MSVCP140, bei MovingClouds zusätzlich WINMM).
* Die Mods sind also eigenständig. Der Launcher muss sie nur in den Prozess von `Cube.exe` laden (`LoadLibrary`), dann läuft `DllMain` mit `fdwReason == DLL_PROCESS_ATTACH (1)`. Es gibt keinen Initialisierungsexport, keinen Rückruf, keine Registrierung. (Der Launcher selbst lag nicht vor; "geladen per LoadLibrary" ist die einzige Ladeart, die mit dem Fehlen jedes Einstiegspunkts außer `DllMain` vereinbar ist [abgeleitet].)

### 0.2 Gemeinsames Muster: ein 5-Byte-Sprung auf Code in der DLL [sicher]
Alle Mods ändern `Cube.exe` ausschließlich im Speicher, in `DllMain` beim Attach, ohne Hilfsthread:
1. `base = GetModuleHandleA(NULL)` (immer 0x400000, die Zieladressen werden aber als `base + Offset` gebildet).
2. `VirtualProtect(Ziel, Länge, 0x40 /*PAGE_EXECUTE_READWRITE*/, &alt)`.
3. Byte 0xE9 an `Ziel`, danach `rel32 = Stub - (Ziel + 5)` (32 Bit, little endian).
4. Beim Mini-Muster (StutterFix, UnlimitedItemStacks, MovingClouds) werden genau 5 Byte geschrieben; bei CreatureLevelDisplay 8 Byte (5 + 3 mal 0x90), bei PetFoodNamesMod 10 Byte (5 + 5 mal 0x90).
5. `VirtualProtect(Ziel, Länge, alt, &tmp)` stellt den alten Schutz wieder her.
6. Rückgabewert von `DllMain` ist immer TRUE (eax = 1), für jeden `fdwReason`. Fehler von `VirtualProtect` werden nur bei PetFoodNamesMod geprüft (dort: kein Patch, aber trotzdem TRUE); sonst ignoriert.
7. `FlushInstructionCache` ruft nur PetFoodNamesMod auf. Die übrigen vier lassen den Befehls-Cache unberührt (auf x86 unkritisch).
8. Es gibt nirgends eine Rücknahme beim Entladen (kein Unhook bei `DLL_PROCESS_DETACH`).
9. Eine Prüfung, ob die Originalbytes stimmen (Build-Erkennung), gibt es nur bei PetFoodNamesMod. Die anderen vier patchen blind. Der Zielprozess ist nicht geprüft: In einer anderen exe (z. B. `Server.exe`) würden die festen Offsets fremden Code überschreiben.

### 0.3 Bauart der DLLs [sicher]
| DLL | Compiler | bevorzugte Basis | `DllMain` | Exporte |
|---|---|---|---|---|
| StutterFix | MinGW GCC 4.8/4.9 | 0x6EF40000 | RVA 0x1340 | nur `DllMain@12` |
| UnlimitedItemStacks | MinGW GCC 4.8/4.9 | 0x6CD80000 | RVA 0x1320 | nur `DllMain@12` |
| CreatureLevelDisplay | MSVC (VS 2015+, UCRT, `MSVCP140`) | 0x10000000 | RVA 0x1770 | keine |
| PetFoodNamesMod | MinGW GCC 13/15 | 0x6DB00000 | RVA 0x1610 | nur `DllMain@12` |
| MovingClouds | MinGW GCC 4.8/4.9, libstdc++ statisch | 0x68580000 | RVA 0x15F0 | `DllMain@12` und fünf `cube::GameController::*`-Exporte (siehe 5.7) |

Bei den MinGW-DLLs ist der PE-Einstieg (RVA 0x1060 bzw. 0x11F0 bei PetFoodNamesMod) der übliche `DllMainCRTStartup`; er ruft das eigentliche `DllMain` (obige RVA). Die Namen `libgcc_s_dw2-1.dll` und `libgcj-13.dll` in den Dateien gehören zur MinGW-Laufzeit (`__register_frame_info`), nicht zum Mod. CreatureLevelDisplay trägt den Pfad `D:\Dev\CubeWorld\Alpha\CreatureLevelDisplay\Release\CreatureLevelDisplay.pdb`.
Keine der DLLs legt einen Thread an (kein `CreateThread` in den Importen), keine liest oder schreibt Dateien (außer den unbenutzten `fopen`/`fread`-Importen der C++-Laufzeit in MovingClouds), keine liest eine Konfiguration.

### 0.4 Überblick
| Mod | Stelle in Cube.exe | Wirkung in einem Satz |
|---|---|---|
| StutterFix | 0x449A1C (in `cube::Database::set` 0x4499F0) | führt vor jedem Datenbankschreiben `PRAGMA synchronous=OFF;` aus |
| UnlimitedItemStacks | 0x43E4A0 (Funktion "kann der Spieler noch mehr davon tragen?") | Funktion liefert immer wahr, Stapelgrenzen entfallen |
| CreatureLevelDisplay | 0x49AE36 (`cube::GameController::lookAtNameSite`) | stellt der Artzeile im Namensschild "LV n " voran |
| PetFoodNamesMod | 0x599FDD (Epilog von `item_name` 0x598A50) | hängt an Namen von Gegenständen des Typs 0x14 " (Tiername)" an |
| MovingClouds | 0x4B1903 (Wolken/Himmelsgitter in der Renderfunktion) | verschiebt die Positionen mit Wind, Windrichtung dreht sich langsam |

Alle fünf wirken nur im Client (`Cube.exe`), siehe Abschnitt 6.

---------------------------------------------------------------------

## 1. StutterFix

### 1.1 Einstieg [sicher]
* DLL-Basis 0x6EF40000. `DllMain` (RVA 0x1340, VA 0x6EF41340): bei `fdwReason == 1`:
  * `base = GetModuleHandleA(0)` nach `[0x6EF45028]`
  * `[0x6EF45024] = base + 0x120760` (= 0x520760, Aufruf-Ziel für den Stub)
  * `[0x6EF45020] = base + 0x49A24` (= 0x449A24, Rücksprungadresse)
  * `Patch(base + 0x49A1C, 0x6EF412B0)` (Patchroutine RVA 0x12E0)
  * Rückgabe 1 (für jeden Grund).
* Kein Thread, kein Zeitgeber, kein `Sleep`, kein `timeBeginPeriod`. (Die Vermutung "Sleep/timeBeginPeriod" trifft für diesen Mod nicht zu: die Importe sind nur `GetModuleHandleA`, `VirtualProtect`, `VirtualQuery`, Kritische-Abschnitt-Funktionen, `LoadLibraryA`/`GetProcAddress`/`FreeLibrary`, `TlsGetValue`, `GetLastError`.)
* Keine CallbackManager-Rückrufe.

### 1.2 Änderung an Cube.exe [sicher]
Genau eine Stelle.

| Feld | Wert |
|---|---|
| Adresse | VA 0x449A1C (RVA 0x49A1C, Dateioffset 0x48E1C) |
| Länge | 5 Byte |
| Originalbytes (aus Cube.exe gelesen) | `56 8B 75 08 83` |
| Neue Bytes | `E9 8F 78 AF 6E` (Sprung nach 0x6EF412B0, gilt bei Ladung an der bevorzugten Basis 0x6EF40000; allgemein `rel32 = 0x6EF412B0 - 0x449A21`) |
| Rücksprung | 0x449A24 |

Originalcode um die Stelle (`cube::Database::set`, 0x4499F0, thiscall, `ecx` = Database, ret 0xC; Database hat bei +4 den `sqlite3*`):
```
004499F0 push ebp / mov ebp,esp / push ecx / push edi
004499F5 push 0 ; lea eax,[ebp-4] ; push eax ; push -1
004499FD mov edi,ecx
004499FF push 0x6FFB58            ; "SELECT 1 FROM blobs WHERE key = ?" (ASCII)
00449A04 push [edi+4]             ; sqlite3*
00449A07 call 0x526480            ; sqlite3_prepare (nicht benannt)
00449A0C add esp,0x14 ; test eax,eax ; je 0x449A1C   ; bei Erfolg weiter
...
00449A1C push esi                 <- Hook (5 Byte: 56 8B 75 08 83)
00449A1D mov esi,[ebp+8]          ; Schlüssel-std::string
00449A20 cmp dword [esi+0x14],0x10  ; (4 Byte, 83 7E 14 10; das erste Byte 0x83 wird überschrieben)
00449A24 jb 0x449A2A
```
Der Stub setzt den überschriebenen Teil (`push esi`, `mov esi,[ebp+8]`, `cmp [esi+0x14],0x10`) vollständig nach und springt auf 0x449A24 (`jb`), die letzten Bytes 0x449A21..0x449A23 bleiben im Original, werden aber nie ausgeführt.

Stub (DLL VA 0x6EF412B0, Bytes `6A 00 6A 00 6A 00 FF 35 00 20 F4 6E FF 77 04 FF 15 24 50 F4 6E 83 C4 14 56 8B 75 08 83 7E 14 10 FF 25 20 50 F4 6E`):
```
push 0 ; push 0 ; push 0          ; pzErrMsg=NULL, pArg=NULL, xCallback=NULL
push dword [0x6EF42000]           ; Zeiger auf "PRAGMA synchronous=OFF;"  (Zeiger steht bei 0x6EF42000 und zeigt auf 0x6EF42004)
push dword [edi+4]                ; sqlite3* der aktuellen Database (edi = this, im Original gesetzt in 0x4499FD)
call dword [0x6EF45024]           ; = 0x520760
add esp,0x14                      ; cdecl, 5 Argumente
push esi ; mov esi,[ebp+8] ; cmp dword [esi+0x14],0x10   ; nachgesetzte Originalbefehle
jmp dword [0x6EF45020]            ; = 0x449A24
```
* 0x520760 ist `sqlite3_exec(db, zSql, xCallback, pArg, pzErrMsg)` [abgeleitet: gleiche Aufrufform wie in `Database::open` 0x4497FA, wo es `CREATE TABLE blobs(key TEXT PRIMARY KEY, value BLOB);` ausführt; ruft `sqlite3SafetyCheckOk` 0x564F10 und das Prepare 0x527080]. kyubu hat für 0x520760 keinen Namen (nächster kyubu-Name davor: `sqlite3_close` 0x520620).
* Register: Der Stub zerstört `eax`, `ecx`, `edx` (cdecl-Aufruf); das ist unschädlich, weil der Originalcode danach `eax` neu setzt und `ecx` erst später neu lädt. `edi` (= this) und `esi` bleiben erhalten. Flags nicht gesichert (der folgende `jb` hängt vom nachgesetzten `cmp` ab).
* Der Rückgabewert von `sqlite3_exec` wird nicht ausgewertet.

### 1.3 Eigenes Laufzeitverhalten [sicher]
Kein eigener Takt. Der SQL-Befehl läuft synchron im aufrufenden (Spiel-)Thread bei jedem Aufruf von `cube::Database::set`, also vor jedem Schreiben eines Schlüssel-Wert-Paars in die `blobs`-Tabelle (alle `Database`-Objekte: `data*.db`, `characters.db`, `world_*.db`, `map_*.db`). Aufrufer sind u. a. `setBuffer` 0x4499C0 (0x4499DD).
Zweck/Wirkung: `synchronous=OFF` lässt SQLite nicht mehr auf `fsync` warten, dadurch entfallen die Ruckler beim Speichern. Da die Einstellung pro Verbindung gilt und nicht dauerhaft gespeichert wird, wird sie bei jedem `set` erneut gesetzt (idempotent). Der Mod setzt sie nicht bei `Database::open`, sondern erst beim ersten Schreibvorgang. Reine Lesepfade (`Database::get` 0x449810) sind nicht betroffen.
Reihenfolge im Aufruf: erst `sqlite3_prepare` für `SELECT 1 FROM blobs WHERE key = ?`, dann das PRAGMA, dann Weiterlauf (Prepared Statement liegt zu dem Zeitpunkt unausgeführt vor, das stört SQLite nicht).

### 1.4 Texte, Dateien, Konfiguration [sicher]
* Einzige Zeichenkette: `PRAGMA synchronous=OFF;` (ASCII, mit Nullbyte, DLL VA 0x6EF42004; der Zeiger darauf bei 0x6EF42000).
* Keine Dateien, keine Konfiguration.

### 1.5 Fehlerbehandlung, Grenzfälle
* Keine. Fehlschlag von `VirtualProtect` oder `sqlite3_exec` bleibt unbemerkt [sicher].
* Innerhalb einer offenen Transaktion hat `PRAGMA synchronous` laut SQLite keine Wirkung; ob Cube.exe um `set` Transaktionen legt, wurde nicht untersucht [unsicher].
* Datenverlustrisiko bei Absturz oder Stromausfall ist die bekannte Folge von `synchronous=OFF` (Journal bleibt an, Standardmodus von Cube.exe unverändert).

### 1.6 Client/Server
Nur Client: Adresse 0x449A1C gehört zu `Cube.exe`. Auf `Server.exe` nicht anwendbar (andere Adressen, kein Build-Check).

---------------------------------------------------------------------

## 2. UnlimitedItemStacks

### 2.1 Einstieg [sicher]
* DLL-Basis 0x6CD80000. `DllMain` RVA 0x1320 (VA 0x6CD81320): bei `fdwReason == 1`: `base = GetModuleHandleA(0)` nach `[0x6CD85020]`, dann `Patch(base + 0x3E4A0, 0x6CD812B0)` (Patchroutine RVA 0x12C0), Rückgabe 1.
* Kein Thread, kein Zeitgeber, keine CallbackManager-Rückrufe, keine Konfiguration.

### 2.2 Änderung an Cube.exe [sicher]
| Feld | Wert |
|---|---|
| Adresse | VA 0x43E4A0 (RVA 0x3E4A0, Dateioffset 0x3D8A0) |
| Länge | 5 Byte |
| Originalbytes | `55 8B EC 83 EC` (Funktionsanfang: `push ebp; mov ebp,esp; sub esp,8`) |
| Neue Bytes | `E9 0B 2E 94 6C` (Sprung nach 0x6CD812B0 bei bevorzugter DLL-Basis) |

Stub (DLL VA 0x6CD812B0, Bytes `B8 01 00 00 00 C2 04 00`):
```
mov eax,1
ret 4          ; ein Stapelargument, thiscall
```
Die Funktion 0x43E4A0 wird also vollständig ersetzt. Sie liefert immer `true` (al = 1, bei den Aufrufern wird `test al,al` geprüft) und räumt ein Argument ab. Der Rest der Originalfunktion bleibt unberührt im Speicher, wird aber nie erreicht (kein Sprung zielt in ihre Mitte [abgeleitet]).

### 2.3 Was die ersetzte Funktion ursprünglich tat [sicher aus dem Code, Name eigen]
Eigener Name: `player_can_hold_item(Creature* this = Spieler, ItemData* item) -> bool`, thiscall, ret 4. (kyubu hat keinen Namen; der nächste davor, `can_equip_item_class_site` 0x43E47C, ist eine andere Funktion.)
```
typ = item->type            ; Byte [item+0]
if typ == 0x01 or typ == 0x0B or typ == 0x14:
    n = 0
    if equal(this+0x11EC, item): n = *(int*)(this+0x11E8)   ; Gegenstand am Cursor samt Anzahl
    for each Beutel in vector (this+0x11DC .. +0x11E0), Stride 0xC (begin,end,cap):
        for each Platz (Stride 0x11C): if equal(Platz+4, item): n += *(int*)Platz
    if typ == 0x14 and n >= 1: return false
    if n >= 50 (0x32):         return false     ; nur für typ 1, 0x0B, (0x14 ist durch n>=1 schon beendet)
return true
```
* `equal` = 0x42F4A0 (thiscall, ret 4) vergleicht zwei ItemData vollständig: Bytes +0, +1, +0xC, +0xD, +0xE, dwords +4, +8, word +0x10, Aufrüstungszahl +0x114 und alle Aufrüstungen (je 8 Byte ab +0x14, Vergleich über 0x428940). Nur völlig gleiche Gegenstände zählen zusammen.
* Original-Grenzen also: **50 Stück** (Vergleich `cmp ebx,0x32; jge`) für die Typen 1 (Verbrauchsgut) und 0x0B; für Typ 0x14 gilt wegen `cmp ebx,1; jl` schon **1 Stück** als voll [sicher; die Bedeutung der Typen 0x0B und 0x14 wurde nicht geklärt. kyubu: Typ 1 ist ein Verbrauchsgut; ein Typ-0x14-Gegenstand entsteht im dritten Drop-Generator `item_generate_level_one` 0x5F79E0 mit Stufenwort 1 und einem zufälligen `sub_type`; siehe Abschnitt 4.3 zur Rolle von `sub_type`].
* Alle anderen Typen waren schon ohne Grenze (true).

### 2.4 Aufrufer, die vom Mod betroffen sind [sicher]
Alle Aufrufe sind `call 0x43E4A0` mit `ecx = [GameController + 0x8006D0]` (Spieler) und dem Zeiger auf die ItemData als einzigem Stapelargument:
| Stelle | Kontext |
|---|---|
| 0x470A15 (in `craft_item` 0x4709C0) | Herstellen: Ergebnis-Gegenstand. Bei Ablehnung: Text und Ton (siehe unten), Herstellen wird abgebrochen |
| 0x47DAAA | Herstell-Oberfläche: Rezeptzeile; Ablehnung steuert die Darstellung/Verfügbarkeit (genau nicht ausgewertet) |
| 0x497605 | Aufheben eines Bodengegenstands in der Steuerung: bei Ablehnung Meldung und Ton, kein Aufheben |
| 0x49973E | Hinweis/Anzeige zum Gegenstand in der Nähe (Farbe/Abstand der Anzeige hängt vom Ergebnis ab; genau nicht ausgewertet) [unsicher] |

Ablehnungstext des Spiels (nie mehr erreicht): `You can't carry more of these items.\n` (UTF-16, Cube.exe 0x7010B0), mit Ton 0x31 (`play_sound` 0x484350) beim Herstellen.

### 2.5 Texte, Dateien, Konfiguration
Keine eigenen Texte, Dateien oder Einstellungen. Die "Zahl" ist nicht konfigurierbar: es gibt keine neue Obergrenze, die Prüfung entfällt vollständig (keine Stapelgrenze 999 o. Ä.).

### 2.6 Fehlerbehandlung, Grenzfälle
* Keine eigene. Der Mod ändert nur die Entscheidung dieser einen Funktion. Weitere Grenzen im Spiel (Zahl der Beutelplätze, Datentyp der Stapelzahl) sind unberührt [sicher, soweit sichtbar]. Die Stapelzahl liegt als `int32` am Anfang jedes Beutelplatzes (Platzgröße 0x11C), ein Überlauf bei sehr großen Zahlen ist daher praktisch ausgeschlossen. Ob Speicherformat, Anzeige oder `inventory_add` 0x46EBE0 große Zahlen verkraften, wurde nicht untersucht [unsicher]. In `inventory_add` wurden keine festen Grenzwerte 50/99/100/255 gefunden.
* Wird 0x43E4A0 vom Spiel an weiteren Stellen als dem Aufrufern oben benutzt (z. B. über Funktionszeiger), wirkt der Patch auch dort; Kreuzverweise per Direktaufruf wurden vollständig gesucht (fünf Stellen, davon vier Funktionen).

### 2.7 Client/Server
Nur Client (0x43E4A0 liegt in `Cube.exe`). Ob der Server eine eigene Prüfung der Stapelgröße hat, wurde nicht untersucht; der Mod ändert ihn nicht [unsicher].

---------------------------------------------------------------------

## 3. CreatureLevelDisplay

### 3.1 Einstieg [sicher]
* MSVC-DLL, Basis 0x10000000 (ASLR-fähig, mit Relocations), PE-Einstieg RVA 0x2016 (CRT), `DllMain` bei VA 0x10001770 (stdcall, ret 0xC).
* Ablauf bei `fdwReason == 1` (Code: `sub [ebp+0xC],1; jne` überspringt alle anderen Gründe, Rückgabe immer 1):
  * `eax = GetModuleHandleW(NULL)` nach `[0x10004450]`
  * `edi = eax + 0x9AE36` (= 0x49AE36), `[0x1000444C] = eax + 0x9AE3D` (= 0x49AE3D, Rücksprung)
  * `VirtualProtect(edi, 8, 0x40, &alt)`
  * Schreibt `E9 rel32` mit Ziel 0x10001730, dann `90 90` (edi+5, edi+6) und `90` (edi+7)
  * `VirtualProtect(edi, 8, alt, &alt)`
* Keine Exporte, kein Thread, keine CallbackManager-Rückrufe.

### 3.2 Änderung an Cube.exe [sicher]
| Feld | Wert |
|---|---|
| Adresse | VA 0x49AE36 (RVA 0x9AE36, Dateioffset 0x9A236) = kyubu `cube::GameController::lookAtNameSite` |
| Länge | 8 Byte |
| Originalbytes | `C6 84 24 70 47 00 00 E5` = `mov byte ptr [esp+0x4770],0xE5` (SEH-Zustandsnummer der Funktion) |
| Neue Bytes | `E9 F5 68 B6 0F 90 90 90` (Sprung nach 0x10001730 bei bevorzugter DLL-Basis; allgemein `rel32 = 0x10001730 - 0x49AE3B`) |
| Rücksprung | 0x49AE3D (das letzte der drei NOPs, danach geht es bei 0x49AE3E mit `call 0x424BA0` weiter) |

Spielcode um die Stelle (in `cube::GameController::update`):
```
0049ADE0 call wstring_from_cstr(0x701740)         ; L"singular" (Formschlüssel), als Wertparameter auf dem Stapel für 0x480E00
0049ADE5 mov eax,[esp+0x48] ; mov eax,[eax]        ; eax = Creature* (Ziel des Namensschilds)
0049ADF9 push [eax+0x64]                           ; Artnummer (Entity-Typ) des Wesens
0049AE04 call 0x59AA60                             ; Name der Art (Rohname aus Tabelle, siehe Abschnitt 4)
0049AE20..28 call 0x480E00 (ecx = GameController+0x314, ret 0x20: out, Schlüssel = Rohname, Form "singular" als std::wstring-Wert) ; Textabruf/Übersetzung, liefert std::wstring*
0049AE2D push eax                                  ; [esp+4] = Zeiger auf die Artzeile (std::wstring)
0049AE2E lea eax,[esp+0xB80] ; push eax            ; [esp+0] = Ausgabestrom (std::wostream/wostringstream)
0049AE36 mov byte [esp+0x4770],0xE5                <- Hook
0049AE3E call 0x424BA0                             ; operator<<(wostream&, const wstring&) (eigene Deutung)
0049AE43 add esp,8
```
`0x424BA0` ist ein Stream-Einfügeoperator (greift über die Vtable auf Breite/Flags des Streams zu) [abgeleitet]. Nach der Rückkehr zerstört das Spiel seine eigenen Strings (0x593E50), der vom Mod gelieferte Zeiger wird vom Spiel nicht freigegeben.

Stub (DLL VA 0x10001730, Bytes):
```
push eax ; push ebx ; push ecx ; push edx ; push esi ; push edi ; push ebp ; push esp   ; 8 Pushes
mov eax,[esp+0x24]          ; = ursprüngliches [esp+4] = std::wstring* Artzeile
mov ebx,[esp+0x58]          ; = ursprüngliches [esp+0x38] = Zeiger auf Zeiger auf Creature
mov ebx,[ebx]               ; Creature*
push ebx ; push eax
call 0x10001170             ; stdcall (wstring* art, Creature* c), ret 8, liefert neuen std::wstring*
mov [esp+0x24],eax          ; ersetzt das Argument des Spiels (ursprüngliches [esp+4])
pop esp ; pop ebp ; pop edi ; pop esi ; pop edx ; pop ecx ; pop ebx ; pop eax
mov byte [esp+0x4770],0xE5  ; nachgesetzter Originalbefehl
jmp dword [0x1000444C]      ; 0x49AE3D
```
Alle Register außer den Flags bleiben erhalten. Der Hook kann nur bei diesem einen Aufruf des Spiels wirken.

### 3.3 Der eingeschleuste Code (0x10001170, RVA 0x1170) [sicher]
Eingabe: `art` (const std::wstring*, MSVC-2012-Layout des Spiels: 16-Byte-Puffer, Größe +0x10, Kapazität +0x14; die DLL (MSVC 2015+) liest und kopiert das Objekt strukturgleich) und `c` (Creature*).
```
level = *(int32_t*)(c + 0x190);               // Stufe des Wesens
s_art = copy(*art);                           // wcslen + Kopie
neu  = operator new(0x18);                     // ein std::wstring-Objekt (24 Byte), Speicher der DLL
txt  = std::to_wstring(level);                 // handgerolltes Dezimal, '-' vorangestellt bei negativen Werten
txt.insert(0, L"LV ");                         // 3 Zeichen
txt.append(1, L' ');                           // ein Leerzeichen
txt.append(s_art);                             // Originalartzeile dahinter
*neu = move(txt);                              // Inhalt nach "neu" verschoben
return neu;
```
Ergebnis: **`LV <Stufe> <ursprüngliche Artzeile>`**, z. B. `LV 12 Wolf` (Beispiel; die Artzeile selbst kommt vom Spiel, übersetzt durch 0x480E00).
* Die Stufe ist `Creature+0x190` (int32), dasselbe Feld, das kyubu als Stufe führt (`creature_damage_alt` liest `[esi+0x190]`).
* Es gibt keine Bedingung (keine Unterscheidung nach Feind, Haustier, Spieler oder Stufe 0) und keine Nullprüfung auf `c`. Der Hook wirkt für jedes Wesen, für das dieser Codepfad im Spiel durchlaufen wird.

### 3.4 Eigenes Laufzeitverhalten
Kein Takt, keine Zeitgeber, kein Thread. Läuft synchron an der Hookstelle, jedes Mal wenn das Spiel das Namensschild eines angesehenen Wesens zusammensetzt (vermutlich einmal pro Bild, solange ein Wesen anvisiert wird [unsicher]).

### 3.5 Texte [sicher]
* `LV ` (L"LV ", UTF-16: `4C 00 56 00 20 00 00 00`, DLL VA 0x10003150, 3 Zeichen) und ` ` (L" ", DLL VA 0x1000314C).
* Zusammengesetzt: `LV` + Leerzeichen + Dezimalzahl + Leerzeichen + Original. Keine Übersetzung, kein anderes Zahlenformat, keine Farbe.
* Daneben nur Standardmeldungen der C++-Laufzeit ("string too long", "bad allocation", ...).

### 3.6 Fehlerbehandlung, Grenzfälle
* Negative Stufe wird mit `-` ausgegeben (`LV -3 ...`). Stufe 0 gibt `LV 0 ...`.
* Speicherleck [sicher aus dem Code]: Das mit `operator new(0x18)` angelegte Ergebnisobjekt (und sein Zeichenpuffer, sobald der Text länger als 7 Zeichen ist, was fast immer zutrifft) wird nie freigegeben. Pro Aufruf gehen also rund 24 Byte plus Puffer verloren. Dass das Spiel den Zeiger nicht freigibt, ist aus dem Code der Aufrufstelle ersichtlich. Über viele Bilder summiert sich das; ein Nachbau sollte einen wiederverwendeten statischen `std::wstring` liefern, ändert damit aber das Speicherverhalten ("genau so wie er ist" wäre das Leck).
* Die DLL benutzt ihre eigene Laufzeit (UCRT-`malloc`), das Spiel gibt nichts davon frei, deshalb kein Heap-Mischen.
* Bei Speichermangel ruft die DLL die MSVC-Ausnahme `std::bad_alloc`/`_Xlength_error` (unbehandelt im Hook).

### 3.7 Client/Server
Nur Client (Namensschild, 0x49AE36 in `Cube.exe`).

---------------------------------------------------------------------

## 4. PetFoodNamesMod

### 4.1 Einstieg [sicher]
* DLL-Basis 0x6DB00000, PE-Einstieg RVA 0x11F0 (CRT), `DllMain` RVA 0x1610 (VA 0x6DB01610). Bei `fdwReason != 1`: Rückgabe 1, nichts weiter.
* Bei `fdwReason == 1`:
  1. `base = GetModuleHandleA(NULL)` nach `[0x6DB06030]`.
  2. **Signaturprüfung** an `esi = base + 0x199FDD` (0x599FDD): dword `[+0] == 0x64F44D8B`, dword `[+4] == 0x00000D89`, word `[+8] == 0x0000`, d. h. die Bytes `8B 4D F4 64 89 0D 00 00 00 00`. Stimmt eines nicht, kehrt die Funktion mit 1 zurück, ohne zu patchen.
  3. `[0x6DB0602C] = base + 0x199FE7` (= 0x599FE7, Rücksprungadresse).
  4. `VirtualProtect(0x599FDD, 10, 0x40, &alt)`. Bei Fehlschlag Rückgabe 1 ohne Patch.
  5. Schreibt `E9 rel32` (Ziel Stub 0x6DB01410), dann 5 mal `90` (Bytes +5..+9).
  6. `VirtualProtect(0x599FDD, 10, alt, &alt)`, danach `FlushInstructionCache(GetCurrentProcess(), 0x599FDD, 10)`.
  7. Rückgabe 1.
* Kein Thread, kein Zeitgeber (das `Sleep(1000)` im Code gehört zur MinGW-Sperre von `DllMainCRTStartup`), keine CallbackManager-Rückrufe, kein Export außer `DllMain@12`.

### 4.2 Änderung an Cube.exe [sicher]
| Feld | Wert |
|---|---|
| Adresse | VA 0x599FDD (RVA 0x199FDD, Dateioffset 0x1993DD), gemeinsamer Epilog von `item_name` (0x598A50, kyubu: `std::wstring* __thiscall item_name(World* this, std::wstring* out, const ItemData* item)`, ret 8) |
| Länge | 10 Byte |
| Originalbytes | `8B 4D F4 64 89 0D 00 00 00 00` = `mov ecx,[ebp-0xC]` und `mov fs:[0],ecx` (SEH-Kette abbauen) |
| Neue Bytes | `E9 2E 74 56 6D 90 90 90 90 90` (Sprung nach 0x6DB01410 bei bevorzugter DLL-Basis) |
| Rücksprung | 0x599FE7 (`pop ecx` des Epilogs) |

Im Spiel: Alle Wege von `item_name` laufen durch 0x599FDB (`mov eax,edi`, edi = `out`) und 0x599FDD; es gibt nur ein `ret` (0x599FF8). Beim Hook ist `eax` = `out` (`std::wstring*`), `[ebp+0xC]` = `item`, `[ebp-0x6A4]` = `this` (World, vom Spiel in 0x598A80 abgelegt).

Stub (DLL VA 0x6DB01410, Bytes `60 FF 75 0C 50 FF B5 5C F9 FF FF E8 20 00 00 00 83 C4 0C 61 8B 4D F4 64 89 0D 00 00 00 00 FF 25 2C 60 B0 6D`):
```
pusha
push [ebp+0xC]            ; arg3: ItemData* item
push eax                  ; arg2: std::wstring* out
push [ebp-0x6A4]          ; arg1: World* this
call 0x6DB01440           ; cdecl, Rückgabe ignoriert
add esp,0xC
popa
mov ecx,[ebp-0xC] ; mov fs:[0],ecx      ; nachgesetzte Originalbefehle
jmp dword [0x6DB0602C]    ; 0x599FE7
```

### 4.3 Der eingeschleuste Code (0x6DB01440, RVA 0x1440) [sicher]
Pseudocode `void hook(World* w, std::wstring* out, ItemData* item)`, cdecl, lokaler Puffer `wchar_t buf[0x100]` bei `esp+0x40` (Schreibgrenze `esp+0x23E`, also höchstens 255 Zeichen plus Endnull):
```
if (item->type != 0x14) return;                       // nur Gegenstände vom Typ 0x14 (Byte [item+0])
std::wstring tmp;                                      // lokal, Layout des Spiels
call 0x59AA60 (thiscall, ecx = w): (out=&tmp, id = item->sub_type)   // Byte [item+1]
if (tmp.size() == 0) { gib tmp-Puffer frei (falls Kapazität > 7); return; }   // Name unverändert
kopiere *out (Zeichen bis Endnull, aber höchstens bis buf-Ende) nach buf;
wenn noch Platz: hänge L' ' und L'(' an (aus der Zeichenkette L" (");
wenn noch Platz: hänge tmp an (Zeichen bis Endnull, aber nur solange Platz ist);
wenn noch Platz: hänge L')' an;
Endnull;
if (out->capacity > 7) operator_delete(out->ptr);      // 0x68D66E, Heap des Spiels
wstring_from_cstr(out, buf);                           // 0x40EB60, baut *out neu aus buf (ecx = out)
if (tmp.capacity > 7) operator_delete(tmp.ptr);
```
**Ergebnis: `<bisheriger Name> (<Name der Art zu sub_type>)`**.

Die aufgerufene Funktion 0x59AA60 (kyubu: kein Name; nächster davor `cube::World::computeLight` 0x59A0E0 ist es nicht) ist eigene Deutung `World::entityTypeName(std::wstring* out, int id)`: thiscall, ret 8; sucht `id` in einer std::map<int, wstring> bei `World+0x800104` (Knoten: Schlüssel +0x10, Wert +0x14, Links/Rechts +0/+8, Nil-Byte +0xD); bei Treffer wird der Wert nach `out` kopiert, sonst der leere String (Cube.exe 0x6FCCAC). Dieselbe Funktion nutzt das Spiel für Namen von Haustier-Gegenständen (Typ 0x13: `item_name` baut dort "Pet: " (UTF-16, 0x71D554) + Name zusammen) und für die Artzeile in 3.2.
Die Tabelle wird im World-Konstruktor (0x58EB00) bei 0x58EE44 bis 0x5901A4 aus festen Zeichenketten gefüllt und später nicht mehr geändert (einzige Schreiber: Konstruktor, Destruktor). Der Inhalt steht im Anhang A. Es sind **interne englische Rohnamen** (z. B. `SkullBull`, `SnowGolem`, `LemonFish`), keine übersetzten Anzeigenamen: der Mod ruft die Übersetzung 0x480E00 nicht auf (anders als 3.2).
* Ein Futter mit `sub_type` ohne Tabelleneintrag (95, 129 und alles über 155) behält seinen Namen.
* Deutung der Bedeutung: `sub_type` eines Typ-0x14-Gegenstands wird bei der Erzeugung (0x5F79E0) zufällig aus einer Liste bei `this+0x88..+0x8C` (Elemente zu 4 Byte, nur das untere Byte wird benutzt) gewählt; der Mod behandelt ihn als Tierart-Nummer und zeigt also die Tierart, zu der das Futter gehört [Deutung, unsicher; die Zugehörigkeit zur Entity-Tabelle ist sicher, weil der Mod genau diese Tabelle benutzt].

### 4.4 Texte [sicher]
Der Mod hat **keine eigene Futternamen-Liste**. Eigene Zeichen:
* ` (` aus L" (" bei DLL VA 0x6DB04044 (das erste Leerzeichen kommt als Sofortwert 0x20, `(` aus der Zeichenkette bei 0x6DB04046), und `)` als Sofortwert 0x29.
* Die Namen selbst kommen aus Cube.exe (Anhang A). Der "bisherige Name" ist, was `item_name` für Typ 0x14 sonst liefert; diese Namensbildung (allgemeiner Pfad ab 0x598C89) wurde nicht ausgewertet.
* Beispielhaft (nach Anhang A): sub_type 28 ergäbe `<Name> (Wolf)`, 33 `<Name> (Pig)`, 101 `<Name> (Dragon)`.

### 4.5 Fehlerbehandlung, Grenzfälle
* Signaturprüfung (siehe 4.1) schützt vor Build-Abweichungen: bei Nichtübereinstimmung kein Patch, kein Hinweis.
* Pufferbegrenzung: höchstens 255 Zeichen im lokalen Puffer; passt `)` oder ein Teil des Tiernamens nicht mehr, werden sie abgeschnitten (Name endet dann ohne `)`).
* Ein leerer ursprünglicher Name wird zu ` (<Name>)` (mit führendem Leerzeichen).
* Der Hook läuft bei **jedem** `item_name`-Aufruf (Tooltips, Listen usw.), verändert aber nur Typ 0x14. Er hängt jedes Mal genau einmal an den Inhalt von `out` an; `item_name` berechnet `out` bei jedem Aufruf frisch, deshalb entsteht kein doppeltes Suffix [abgeleitet].
* Speicher: Freigaben laufen über `operator_delete` des Spiels (0x68D66E), Zuweisung über `wstring_from_cstr` des Spiels, also kein Heap-Mischen und kein Leck.

### 4.6 Client/Server
Nur Client (reine Anzeige). `item_name` hat im Server keine hier relevante Wirkung [unsicher]; die Adresse 0x599FDD ist Cube.exe-spezifisch.

---------------------------------------------------------------------

## 5. MovingClouds

### 5.1 Einstieg [sicher]
* DLL-Basis 0x68580000. `DllMain` RVA 0x15F0 (VA 0x685815F0). Bei `fdwReason == 1`:
  1. `base = GetModuleHandleA(NULL)` nach `[0x6861F05C]` und `[0x685EC014]` (letzteres wird von den Exporten gebraucht).
  2. `[0x6861F058] = timeGetTime()` (Startzeit für das erste Zeitintervall).
  3. `[0x6861F040] = base + 0xB190B` (= 0x4B190B, Rücksprung).
  4. `Patch(base + 0xB1903, 0x685812B0)` (Patchroutine RVA 0x1590: `VirtualProtect(Ziel,5,0x40)`, `E9 rel32`, Schutz zurück).
  5. Rückgabe 1.
* Kein Thread, kein `timeBeginPeriod`, kein `Sleep`. (Importe mit Bezug zur Zeit: `timeGetTime` aus WINMM; `Sleep`, `CreateSemaphoreW` usw. gehören zur statisch gelinkten libstdc++/Win32-Threadschicht und werden vom Mod nicht benutzt.) `Cube.exe` selbst importiert `timeGetTime`, `timeBeginPeriod`, `timeEndPeriod`; die tatsächliche Auflösung von `timeGetTime` hängt davon ab [unsicher, vermutlich 1 ms].
* Keine CallbackManager-Rückrufe.

### 5.2 Änderung an Cube.exe [sicher]
| Feld | Wert |
|---|---|
| Adresse | VA 0x4B1903 (RVA 0xB1903, Dateioffset 0xB0D03) |
| Länge | 5 Byte |
| Originalbytes | `50 8D 8C 24 50` (Anfang der Befehle `push eax` und `lea ecx,[esp+0xE50]`; Rest `0E 00 00` bleibt, wird aber nie ausgeführt) |
| Neue Bytes | `E9 A8 F9 0C 68` (Sprung nach 0x685812B0 bei bevorzugter DLL-Basis) |
| Rücksprung | 0x4B190B (`call 0x42C4A0`) |

Spielcode (innerhalb der großen Renderfunktion, kyubu nennt nahebei `light_collect_site` 0x4B12E3 "in the render"; Schleife über ein Raster, äußere Zählervariable `[esp+0x44]` und innere `[esp+0x14]` laufen je von -6 bis 6, also bis zu 13 mal 13 Kacheln pro Bild, manche werden per Bedingung übersprungen (0x4B1A47)):
```
004B18CA push [edi+0x1E4] / [edi+0x1E0] / [edi+0x1DC] / [edi+0x1D8]   ; 4 Dwords (zwei int64: x und y der Spiel/Kamera-Position)
004B18E9 call 0x43B610   ; LongVector3-Konstruktor (this=ecx, 6 Dwords): (x, y, z=0)
004B18FE call 0x42C800   ; LongVector3::operator+ (out, rhs), ret 8: out = Kachelposition + (x,y,0)
004B1903 push eax        ; <- Hook; eax = Zeiger auf das Summen-LongVector3 (3 x int64: x, y, z)
004B1904 lea ecx,[esp+0xE50]
004B190B call 0x42C4A0   ; wandelt LongVector3 in FloatVector3 (jede Komponente mal 1/65536 = 1.52587890625e-05, Cube.exe 0x6FCD94)
```
Die Einheit der int64-Koordinaten ist also 1/65536 Block. Die Kachelpositionen werden vorher aus dem Raster gebildet (x-Anteil Index mal 200 Blöcke, y-Anteil (Index plus Parität) mal 100 Blöcke, z = 0; Zeilen 0x4B16E0..0x4B1730). Ohne Gewähr, dass es sich um Wolken handelt, ist das ein schichtenartiges Kachelgitter, das mit einer Rauschfunktion (0x4C0EF0) und Höhenabfragen arbeitet [abgeleitet; "Wolken" folgt dem Namen des Mods, nicht einem Text im Spiel; im Spiel und in kyubu kommt das Wort nicht vor].

Stub (DLL VA 0x685812B0, Bytes `60 50 FF 15 00 C0 5E 68 61 50 8D 8C 24 50 0E 00 00 FF 25 40 F0 61 68`):
```
pusha
push eax
call dword [0x685EC000]     ; Funktionszeiger in .data, Startwert 0x685812D0 (die Hauptfunktion unten)
popa
push eax                    ; nachgesetzter Originalbefehl
lea ecx,[esp+0xE50]         ; nachgesetzter Originalbefehl
jmp dword [0x6861F040]      ; 0x4B190B
```
Der Funktionszeiger `[0x685EC000]` wird im Mod nirgends sonst gesetzt [sicher: nur dieser Lesezugriff].

### 5.3 Die Hauptfunktion (0x685812D0, RVA 0x12D0) [sicher]
stdcall, ein Argument `v` (Zeiger auf `int64 v[3]` = x, y, z, 1/65536 Block), ret 4. Globale Zustände:

| Adresse | Typ | Anfangswert | Bedeutung |
|---|---|---|---|
| `0x685EC004` | float | **45.0** | Windrichtung in Grad |
| `0x6861F058` | uint32 | `timeGetTime()` bei DllMain | Zeitpunkt des letzten Aufrufs |
| `0x6861F050` (lo), `0x6861F054` (hi) | int64 | 0 | aufgelaufene Verschiebung in x (Kosinusanteil) |
| `0x6861F048` (lo), `0x6861F04C` (hi) | int64 | 0 | aufgelaufene Verschiebung in y (Sinusanteil) |

Konstanten (DLL .rdata): pi als double `3.1415926535` (0x685F30C0), `180.0f` (0x685F30C8), `32767.0f` (0x685F30CC), `1000.0f` (0x685F30D0). Im Code unmittelbar: Faktor 500 (`imul eax,ebp,0x1F4`), Teiler 100, Modul `0x7D00000` = 131 072 000 = 2000 Blöcke, Versatz `-0x3E80000` = -65 536 000 = -1000 Blöcke.

Ablauf bei **jedem Aufruf**:
```
now  = timeGetTime();                        // WINMM, Millisekunden
dt   = now - last;  last = now;              // uint32, Überlauf korrekt
D    = (double)(uint32_t)(dt * 500);         // 32-Bit-Produkt, dann als vorzeichenlose Zahl
rad  = (float)(3.1415926535 * angle / 180.0f);   // Gradmaß nach Bogenmaß, auf float gerundet
accX += (int64_t) trunc( cos((double)rad) * D ); // abgeschnitten Richtung 0 (FPU-Rundung RC=11)
accY += (int64_t) trunc( sin((double)rad) * D );

// Höhenzuschlag aus dem Abstand zum Ursprung, mit den Werten VOR der Verschiebung
sq   = x*x + y*y;                             // 64-Bit mit Überlauf (Produkte modulo 2^64)
dist = (int64_t)(sqrt((double)sq));           // abgeschnitten
v->z += dist / 100;                           // vorzeichenbehaftete Division (__divdi3)

v->x = (int64_t)(((uint64_t)(v->x + accX)) % 131072000ULL) - 65536000;   // __umoddi3 (vorzeichenlos)
v->y = (int64_t)(((uint64_t)(v->y + accY)) % 131072000ULL) - 65536000;

angle += (float)( (rand() / 32767.0f) * dt / 1000.0f );   // rand() aus msvcrt der DLL, 0..32767
return;
```
Belege: `cos` (Thunk 0x6859A490) steht für x, `sin` (0x6859A3C0) für y; `sqrt` 0x6859A3B0; `rand` 0x6859A3E0; `timeGetTime` 0x68581650; `__divdi3` 0x6858DAD0 (mit Vorzeichenbehandlung), `__umoddi3` 0x6858DD80 (ohne).

### 5.4 Wolkenbewegung: Werte, Geschwindigkeit, Zeitquelle
* **Zeitquelle:** `timeGetTime()` (ms), Differenz zum vorigen Aufruf der Funktion.
* **Geschwindigkeit:** 500 Einheiten je Millisekunde = 500 000 Einheiten je Sekunde = 500000 / 65536 = **7,6294 Blöcke je Sekunde**, Richtung (cos(Winkel), sin(Winkel)) in der x-y-Ebene des Spiels.
* **Anfangsrichtung:** 45 Grad.
* **Richtungsdrift:** pro Aufruf wächst der Winkel um `(rand()/32767) * dt/1000` Grad, also zufällig 0 bis 1 Grad je Sekunde (Erwartung 0,5 Grad je Sekunde), nie rückwärts, ohne Reduktion modulo 360. Ein voller Umlauf dauert im Mittel 12 Minuten.
* **Höhe:** `z += floor(sqrt(x^2 + y^2)) / 100` (in 1/65536 Block): 1 Prozent des waagerechten Abstands (der Eingabewerte vor der Verschiebung) wird auf die Höhe aufgeschlagen, z. B. bei 1000 Blöcken Abstand 10 Blöcke.
* **Umlaufbereich:** x und y werden nach der Addition der Drift als vorzeichenlose Zahl modulo 2000 Blöcke genommen und um 1000 Blöcke gesenkt, liegen also in [-1000, +1000) Blöcken.
* Die Funktion wird **je Kachel und Bild** aufgerufen (die Hookstelle sitzt in der Rasterschleife), nicht einmal je Bild. Folgen: Das erste Kachel-Aufruf eines Bildes sieht das volle Bildintervall `dt`, die weiteren meist `dt = 0` (gleiche Millisekunde, Auflösung des Zeitgebers); die Summe über alle Aufrufe bleibt die verstrichene Zeit. Die Drift (accX, accY) und der Winkel sind globale Zustände. Jede Kachel bekommt die zum Zeitpunkt ihres Aufrufs aufgelaufene Drift. `rand()` wird bei jedem Aufruf verbraucht.
* Der erste Aufruf sieht `dt` seit dem Laden der DLL (`last` wurde in `DllMain` gesetzt), also einen einmaligen Sprung der Drift um (Sekunden seit Laden) mal 7,63 Blöcke.

### 5.5 Deutung und Unsicheres zu 5.4
* [unsicher] Ob die Eingabe `v` absolute Weltkoordinaten oder auf die Kamera bezogene Koordinaten enthält, ist nicht belegt. Die Rechnung `(v + acc) mod 2000 - 1000` ist nur dann ein stetiger Umlauf, wenn `v` schon um +1000 Blöcke verschoben vorliegt oder nur dazu dient, die Kacheln in [-1000, 1000) zu halten; bei `v + acc < 0` liefert die vorzeichenlose Modulorechnung einen Sprung (2^64 ist kein Vielfaches von 131 072 000). Ein Nachbau muss diese Rechnung exakt wiederholen (`uint64`-Modulo, danach `- 65 536 000`), nicht "korrigieren", wenn er das Verhalten des Originals treffen soll.
* [unsicher] Große Beträge: ab |x|, |y| über etwa 3,0 Milliarden Einheiten (etwa 46 000 Blöcke) läuft `x*x + y*y` in 64 Bit über (negativer Wert, dann NaN beim Wurzelziehen, `fistp` liefert `0x8000000000000000`, `z` wird um einen sehr großen negativen Betrag verändert). Ob das im Spiel erreicht wird, ist unbekannt.
* Das bei jedem Aufruf neu berechnete `sin`/`cos` hängt von `angle` als float ab; `rad` wird dazu einmal auf float gerundet (Zwischenwerte auf der FPU, Rundung beim Speichern).

### 5.6 Texte, Dateien, Konfiguration
Keine Texte, keine Dateien, keine Konfiguration. Alle Konstanten sind fest im Code (Winkel 45 Grad in `.data`, sonst Sofortwerte). Es gibt keine Möglichkeit zur Laufzeit-Einstellung (der Funktionszeiger `[0x685EC000]` wäre der einzige Eingriffspunkt, wird aber vom Mod nicht verändert).

### 5.7 Exporte (nicht Teil des Wolkenverhaltens) [sicher als Bestand, Deutung unsicher]
Die DLL exportiert zusätzlich (Teil einer gemeinsamen Hilfsbibliothek; weder die Hauptfunktion noch `DllMain` rufen sie auf):
| Export | RVA | Wirkung (aus dem Code) |
|---|---|---|
| `_ZN4cube14GameController12PrintMessageEPw` | 0x1ACE0 | thiscall(this, wchar* text), ret 4: kopiert bis zu 0xFF Zeichen (wcsncpy) nach 0x6861F180, setzt Farbe (1,1,1,1) bei 0x6861F980, ruft `ASMPrintMessage` |
| `..PrintMessageEPwiii` | 0x1AD30 | wie oben, aber drei Ganzzahlen als Farbe: jeder Wert wird durch 255.0 (0x685F30D4) geteilt und nach 0x6861F980, +4, +8 geschrieben (die vierte Komponente bei +0xC bleibt unverändert), ret 0x10 |
| `..GetLocalPlayerEv` | 0x1AD90 | liefert `[this+0x39C]` |
| `..ASMPrintMessageEv` | 0x1ADA0 | baut mit `wstring_from_cstr` (Cube.exe base+0xEB60) einen std::wstring aus 0x6861F180 und übergibt ihn mit der Farbe an 0x43AB30 (ecx = `[GameController + 0x800A14]`, GameController-Zeiger = `[base + 0x36B1C8]` = 0x76B1C8), danach Destruktor 0x593E50; schreibt eine Chatzeile |
| `..GetBlockAtCrosshairEfb` | 0x1AE00 | Strahlverfolgung entlang der Blickrichtung ab der Spielerposition (`GetLocalPlayer` plus Felder `+0x10/+0x14`, Kamerawinkel bei `[this+0x1A4/0x1AC/0x1BC]`); Einzelheiten nicht ausgewertet |
Sie sind nur für andere Mods gedacht, die diese DLL laden würden [unsicher]. Für den Nachbau der Wolkenbewegung sind sie nicht nötig.

### 5.8 Fehlerbehandlung, Grenzfälle
* Keine Prüfung der Originalbytes, keine Fehlerbehandlung bei `VirtualProtect`.
* `dt * 500` ist ein 32-Bit-Produkt: bei `dt` über 8 589 934 ms (rund 2,4 Stunden zwischen zwei Aufrufen) läuft es über und wird abgeschnitten; nicht praxisrelevant.
* `timeGetTime` läuft nach etwa 49,7 Tagen über; die vorzeichenlose Differenz bleibt korrekt.
* Keine Synchronisation: Die Funktion läuft nur im Renderthread des Spiels.

### 5.9 Client/Server
Nur Client (Rendering). Keine Netzwerkwirkung; die Wolkenposition ist rein lokal.

---------------------------------------------------------------------

## 6. Client/Server und Gesamtbewertung

| Mod | Wirkungsort | Bemerkung |
|---|---|---|
| StutterFix | Client | Auch ein Server mit gleichem SQLite-Code hätte denselben Nutzen, aber Adressen und Hook sind nur für `Cube.exe` (Build 2013-07-20) |
| UnlimitedItemStacks | Client | Der Server kann eine eigene Prüfung haben [unsicher, nicht untersucht] |
| CreatureLevelDisplay | Client | rein Anzeige |
| PetFoodNamesMod | Client | rein Anzeige; als einziger mit Build-Prüfung |
| MovingClouds | Client | rein Rendering |

Für `Server.exe` wären andere Adressen nötig (kyubu führt `server-0x51EA94D5.toml`); keine der DLLs prüft den Prozess.

### 6.1 Ergänzte Adressnamen
(kyubu-Namen aus `<kyubu-Quellbaum>/symbols/cube-0x51EA955E.toml`; "eigen" = nicht in kyubu, von mir vergeben; "ungenau" = nächster kyubu-Name davor, gehört nicht zur Adresse)
| Adresse | Name |
|---|---|
| 0x4499F0 | `cube::Database::set` (kyubu) |
| 0x4497B0 | `cube::Database::open` (kyubu) |
| 0x520760 | eigen: `sqlite3_exec` |
| 0x526480 | eigen: `sqlite3_prepare` (SQLite 3.7.15.2) |
| 0x43E4A0 | eigen: `player_can_hold_item` (kyubu ungenau: `can_equip_item_class_site`) |
| 0x42F4A0 | eigen: `ItemData::equals` |
| 0x4709C0 | `craft_item` (kyubu) |
| 0x46EBE0 | `inventory_add` (kyubu) |
| 0x484350 | `play_sound` (kyubu) |
| 0x49AE36 | `cube::GameController::lookAtNameSite` (kyubu) |
| 0x424BA0 | eigen: `operator<<(wostream&, const wstring&)` |
| 0x480E00 | eigen: Textabruf/Übersetzung (kyubu ungenau: `load_character` 0x4806C0) |
| 0x59AA60 | eigen: `World::entityTypeName` (kyubu ungenau: `cube::World::computeLight`) |
| 0x598A50 | `item_name` (kyubu) |
| 0x5F79E0 | `item_generate_level_one` (kyubu, Kandidat) |
| 0x40EB60 | `wstring_from_cstr` (kyubu) |
| 0x68D66E | `operator_delete` (kyubu) |
| 0x593E50 | eigen: `std::wstring::~wstring` (kyubu ungenau) |
| 0x42C800 | eigen: `LongVector3::operator+` |
| 0x43B610 | eigen: `LongVector3::LongVector3(x,y,z)`, ret 0x18 |
| 0x42C4A0 | eigen: `LongVector3` nach `FloatVector3` (Faktor 1/65536) |
| 0x4C0EF0 | eigen: Rauschfunktion (double, double) -> float |
| 0x4B12E3 | `light_collect_site` (kyubu, gleiche Renderfunktion) |

### 6.2 Auf diese Weise überprüfbar
Hilfsskripte (nur Lesezugriff, unter `<Arbeitsordner>/werkzeug2/`): `sym.py` (kyubu-Tabelle), `callers.py` (Direktaufrufe suchen), `patches.py` (Originalbytes und neue Bytes aller Hooks), `nametab2.py` (Namenstabelle, Anhang A), `cld.asm`, `pfn.asm`, `mc_head.asm` (Disassembly).

---------------------------------------------------------------------

## Anhang A: Namenstabelle bei World+0x800104 (aus Cube.exe, Quelle für PetFoodNamesMod)

Format `sub_type = Rohname`. Gefüllt im World-Konstruktor 0x58EB00 (0x58EE44 bis 0x5901A4); fehlende Nummern: 95, 129 (und alles ab 156): dort liefert 0x59AA60 den leeren String, der Mod ändert nichts.

```
0=ElfMale 1=ElfFemale 2=HumanMale 3=HumanFemale 4=GoblinMale 5=GoblinFemale 6=Bullterrier
7=LizardmanMale 8=LizardmanFemale 9=DwarfMale 10=DwarfFemale 11=OrcMale 12=OrcFemale
13=FrogmanMale 14=FrogmanFemale 15=UndeadMale 16=UndeadFemale 17=Skeleton 18=OldMan
19=Collie 20=ShepherdDog 21=SkullBull 22=Alpaca 23=BrownAlpaca 24=Egg 25=Turtle 26=Terrier
27=ScottishTerrier 28=Wolf 29=Panther 30=Cat 31=BrownCat 32=WhiteCat 33=Pig 34=Sheep
35=Bunny 36=Porcupine 37=GreenSlime 38=PinkSlime 39=YellowSlime 40=BlueSlime 41=Frightener
42=SandHorror 43=Wizard 44=Bandit 45=Witch 46=Ogre 47=Rockling 48=Gnoll 49=PolarGnoll
50=Monkey 51=Gnobold 52=Insectoid 53=Hornet 54=InsectGuard 55=Crow 56=Chicken 57=Seagull
58=Parrot 59=Bat 60=Fly 61=Midge 62=Mosquito 63=PlainRunner 64=LeafRunner 65=SnowRunner
66=DesertRunner 67=Peacock 68=Frog 69=PlantCreature 70=RadishCreature 71=Onionling
72=DesertOnionling 73=Devourer 74=Duckbill 75=Crocodile 76=SpikeCreature 77=Anubis
78=Horus 79=Jester 80=Spectrino 81=Djinn 82=Minotaur 83=NomadMale 84=NomadFemale 85=Imp
86=Spitter 87=Mole 88=Biter 89=Koala 90=Squirrel 91=Raccoon 92=Owl 93=Penguin 94=Werewolf
96=Zombie 97=Vampire 98=Horse 99=Camel 100=Cow 101=Dragon 102=BarkBeetle 103=FireBeetle
104=SnoutBeetle 105=LemonBeetle 106=Crab 107=SeaCrab 108=Troll 109=DarkTroll 110=HellDemon
111=Golem 112=EmberGolem 113=SnowGolem 114=Yeti 115=Cyclops 116=Mammoth 117=Lich
118=RuneGiant 119=Saurian 120=Bush 121=SnowBush 122=SnowBerryBush 123=CottonPlant
124=Scrub 125=CobwebScrub 126=FireScrub 127=Ginseng 128=Cactus 130=ThornTree
131=GoldDeposit 132=IronDeposit 133=SilverDeposit 134=SandstoneDeposit 135=EmeraldDeposit
136=SapphireDeposit 137=RubyDeposit 138=DiamondDeposit 139=IceCrystalDeposit
140=Scarecrow 141=Aim 142=Dummy 143=Vase 144=Bomb 145=SapphireFish 146=LemonFish
147=Seahorse 148=Mermaid 149=Merman 150=Shark 151=Bumblebee 152=LanternFish 153=MawFish
154=Piranha 155=Blowfish
```
(154 Einträge; 62=Mosquito und 36=Porcupine werden zweimal gesetzt, mit demselben Text.)

---------------------------------------------------------------------

## Anhang B: Nachbau-Checkliste je Mod (Kurzfassung)

* **StutterFix:** Bei 0x449A1C 5 Byte durch `JMP stub` ersetzen. Stub: `sqlite3_exec(this->db(+4), "PRAGMA synchronous=OFF;", 0, 0, 0)` (0x520760, cdecl), danach `push esi; mov esi,[ebp+8]; cmp dword [esi+0x14],0x10; jmp 0x449A24`. Rückgabewert ignorieren.
* **UnlimitedItemStacks:** Bei 0x43E4A0 5 Byte durch `JMP stub`; Stub `mov eax,1; ret 4`.
* **CreatureLevelDisplay:** Bei 0x49AE36 8 Byte durch `JMP stub` und 3 NOPs; Stub rettet alle Register, ersetzt das Stapelargument `[esp+4]` (std::wstring*) durch einen neuen `std::wstring` `L"LV " + to_wstring(creature->level /*+0x190, int32*/) + L" " + alter Text`, stellt Register wieder her, führt `mov byte [esp+0x4770],0xE5` aus und springt auf 0x49AE3D. Creature kommt aus `**(Creature***)(esp+0x38)`.
* **PetFoodNamesMod:** Nur wenn die 10 Bytes bei 0x599FDD `8B 4D F4 64 89 0D 00 00 00 00` sind: durch `JMP stub` und 5 NOPs ersetzen; Stub `pusha`, `hook(this=[ebp-0x6A4], out=eax, item=[ebp+0xC])`, `popa`, die zwei Originalbefehle, `jmp 0x599FE7`. `hook`: bei `item->type == 0x14` den Tiernamen über 0x59AA60 holen und den Namen auf `Name + " (" + Tiername + ")"` setzen (Puffer 255 Zeichen, Freigabe mit 0x68D66E, Neuaufbau mit 0x40EB60); `FlushInstructionCache` aufrufen.
* **MovingClouds:** Bei 0x4B1903 5 Byte durch `JMP stub`; Stub `pusha; push eax; call F; popa; push eax; lea ecx,[esp+0xE50]; jmp 0x4B190B`. `F(int64 v[3])` wie in 5.3 (Zeitgeber `timeGetTime`, Geschwindigkeit 500 Einheiten je ms, Anfangswinkel 45, Winkeldrift `rand()/32767` Grad je Sekunde, Modulo 131 072 000 vorzeichenlos minus 65 536 000, Höhe plus Abstand/100).

## Anhang C: Unsicherheiten im Überblick
1. Bedeutung der Item-Typen 0x0B und 0x14 und die Rolle von `sub_type` bei Futter (Deutung "Tierart") nicht endgültig belegt.
2. Wirkung auf Aufrufer 0x47DAAA und 0x49973E (Oberfläche/Anzeige) nicht im Detail ausgewertet.
3. Ob das Raster in der Renderfunktion bei 0x4B1600..0x4B1A65 tatsächlich Wolken darstellt, ist nur aus dem Namen des Mods und der Gitterstruktur erschlossen; die Koordinatenbedeutung von `v` (absolut oder kamerabezogen) ist offen.
4. Wie oft CreatureLevelDisplay pro Sekunde läuft (und damit die Größe des Speicherlecks) hängt davon ab, wie oft das Spiel das Namensschild aufbaut.
5. Verhalten des Servers (Stapelgrenzen) und mögliche Transaktionen bei Datenbankschreibzugriffen nicht untersucht.
6. Der Launcher selbst wurde nicht betrachtet; dass keine der fünf DLLs den CallbackManager nutzt, ist aus den DLLs sicher.
