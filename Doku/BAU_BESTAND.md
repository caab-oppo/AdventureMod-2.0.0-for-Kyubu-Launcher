# Bestandsaufnahme der Bauwerks-Platzierung (Vorbereitung Cw::Bau)

Stand: 2026-12-01, reine Leseanalyse, am Code wurde nichts geändert. Alle Pfade relativ zu `<Projektwurzel>/AdventureMod/`, Zeilennummern beziehen sich auf den gelesenen Stand. Kürzel: BM = `02_Welt/BiomeMod.cpp`, MV = `03_Bauwerke/MountainVillage.cpp`, BD = `03_Bauwerke/Bergdorf.cpp`, LB = `09_Lab/LabBridge.cpp`.

Was nicht geprüft wurde oder unsicher ist, steht ausdrücklich als "unklar" oder "nicht belegt" da.

---

## 0. Aufrufkette und Reihenfolge

Alle Mod-Bauwerke der Normalwelt entstehen im Zonen-Thread im Hook `BM::Hook_SunCall` (BM:2062). Das ist der Aufruf `0x5EDE84` am Ende der nativen `generateBiomeContent`. Zu diesem Zeitpunkt stehen native Häuser, Bäume, Wege und Objekte der Zone schon in der noch unveröffentlichten Zone (Kommentar BM:1889 und BM:1211 ff.).

```
Hook_SunCall(w, x0, y0, x1, y1, margin, zone)                          BM:2062
 1. Aether-Welt (Name "Aether-...")      -> Aether::ZoneRealm, dann Return   BM:2065
 2. Showcase-Welt (Spielersamen == 33)   -> Showcase::ZoneSEH, dann Return   BM:2071
 3. Wildlife::OnZoneSpawns (Tiere am Spawn, kein Bauwerk)                    BM:2076
 4. wenn !g_zoneObjOn: nur ZoneBergdorf                                      BM:2078
 5. wenn g_zoneObjOn: ZonePlaceAllSEH                                        BM:2079
      ZonePlaceAll (BM:2043), feste Reihenfolge:
      a) ZoneSplit::OnZone          Stücke von Bauwerken der Nachbarzonen
      b) ZoneCitySEH                Elfen-/Zwergenstadt
      c) ZoneBergdorf               Bergdorf
      d) Skills::ZoneObjects        Runensteine
      e) pl = {}, ReadZoneBlock     Sperrdaten der Zone
      f) ZoneSpawnTempleSEH         Tempel am Weltspawn
      g) ZoneSmallTemples           kleine Tempel
      h) ZoneAetherPortal           Portal in die Himmelswelt
      i) ZoneDungeons               Dungeon-Baukasten
      j) ZoneModelsPlace            LAB-Zonenmodelle (Dungeon, Baum, Blume, Sammelbar)
      k) ZoneBigTrees               Hangbäume
      l) ZoneBiomePlants            Biompflanzen
 6. ScrubCitySEH (feindliche Spawns in Stadtzonen löschen)                   BM:2085
 7. original A_SUN (Sonnenlicht)                                             BM:2086
```

Nur die Schritte e) bis l) teilen sich die Liste `pl` (Typ `std::vector<Placed>`) und den `ZoneBlock blk`. Stadt, Bergdorf, Runensteine und `ZoneSplit::OnZone` laufen außerhalb dieser Liste und tauchen nie in `pl` auf.

Nach der Zonenerzeugung (Spielthread, nur Client) kommen noch drei Nachläufer, die mit der Zone nichts zu tun haben und keine Konfliktprüfung gegen `pl` machen (Abschnitt 17 bis 19): gemerkte LAB-Platzierungen (LB:746), Biom-Dungeons und Minen (BM:2242, BM:2284), nachgesetzte ZoneSplit-Stücke (`ZoneSplit::Tick`).

Persistenz: Das Spiel regeneriert Zonen aus dem Samen. Jedes Mod-Bauwerk wird bei jeder Zonenerzeugung neu gerechnet und gestempelt. Dauerhaft gespeichert sind nur Hilfsdateien (Runensteine, Tempelfunde, Orte für F9, LAB-Platzierungen, Server-Bauten), nie die Blöcke selbst (Kommentar MV:20 ff., LB:566 ff., Aether.h).

---

## 1. Gemeinsame Bausteine

### 1.1 Samen

| Funktion | Datei:Zeile | Quelle | Verwendet von |
|---|---|---|---|
| `Cw::Spiel::ErzeugungsSamen(world)` | `AdventureSDK/Cw/Spiel.cpp:51` | `World+0x800188` (`kWorldGenSeed`), 15 Bit, 0..32767 | alle Platzierungen der Normalwelt (BM, City, Bergdorf, Dungeons, Temples) |
| `Cw::Spiel::SpielerSamen(world)` | `AdventureSDK/Cw/Spiel.cpp:57` | `World+0x800164` (`kWorldUserSeed`), eingegebener Samen | Aether (`ZoneRealm` liest ihn direkt, Aether.cpp:912), Showcase (`IsShowcase`, `==33`) |
| `MV::ZoneHash` | MV:674 | `gc+0x2E4+0x800188`, also ebenfalls der 15-Bit-Wert | Bergdorf-Raster |

Folge: Zwei Welten mit gleichem 15-Bit-Wert haben identische Orte aller Mod-Bauwerke. Hilfsdateien je Welt (Runensteine, Tempelfunde) hängen an demselben 15-Bit-Wert (Temples.cpp:95 ff. nennt das als bekannte Einschränkung).

### 1.2 Hash- und Zufallsfunktionen (vollständige Liste)

Alle Placement-Hashes sind reine Funktionen von (Samen, Koordinaten, Salz). Es gibt kein `rand()`, keinen Zeitbezug in den Ortsformeln (geprüft per grep in BM, Aether, Dungeons, Bergdorf, City, Temples, CityModels, Skills, ZoneSplit; `GetTickCount` kommt nur bei Mob-Stufen und Aether-Test vor).

| Name | Signatur | Datei:Zeile | Körper |
|---|---|---|---|
| `BiomeGen::Hash` | `uint32_t Hash(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0)` | `02_Welt/BiomeGen.cpp:20`, Deklaration `BiomeGen.h:25` | siehe unten (A) |
| `CityModels::Hash` | `uint32_t Hash(int x, int y, int z, uint32_t s)` | `03_Bauwerke/CityModels.cpp:16`, `.h:64` | siehe unten (B) |
| `Dungeons::Hash` (statisch) | `uint32_t Hash(uint32_t a, uint32_t b, uint32_t c, uint32_t d)` | `03_Bauwerke/Dungeons.cpp:87` | siehe unten (C) |
| `Dungeons::Rng` | `struct Rng { uint32_t s; Next(); Range(int n); }` | `Dungeons.cpp:91` | LCG `s = s*1664525u + 1013904223u`, Ausgabe `Hash(s, 0x51u, 0x7u, 0x3u)` (C) |
| `Aether::H` (statisch) | `uint32_t H(uint32_t a, uint32_t b, uint32_t c, uint32_t d)` | `02_Welt/Aether.cpp:32` | siehe unten (D) |
| `Aether::U01`, `Fnv` | `float U01(uint32_t h)`, `uint32_t Fnv(const std::string&)` | `Aether.cpp:36`, `:37` | `(h & 0xFFFFFF) / 16777215.0f`; FNV-1a 32 |
| `MV::ZoneHash` | `uint32_t ZoneHash(cube::GameController* gc, int zx, int zy)` | `MV:674` | siehe unten (E) |
| `Bergdorf::VillageHash` | `uint32_t VillageHash(uint32_t seed, int zx, int zy)` | `BD:349` | `CityModels::Hash(zx, zy, 0xB3D0F, seed ^ 0x5EEDB3u)` |
| `BauMathe::U` | `float U(uint32_t h)` | `03_Bauwerke/BauMathe.h:8` | `(h & 0xFFFFFF) / 16777215.0f` |
| `BiomeGen::Rng` | `Next()` xorshift32 (`s ^= s<<13; s ^= s>>17; s ^= s<<5`), `Range`, `Unit` | `BiomeGen.cpp:30` ff. | für Pflanzen-/Baumformen, nicht für Orte |
| `BiomeMod::NameSalt` | `uint32_t NameSalt(const std::string& file)` | BM:1086 | FNV-1a 32 über den kleingeschriebenen Dateinamen (Biom-Salz) |
| Dungeon-Salz | in `LoadDef` | `Dungeons.cpp:219` | FNV-1a 32 über den Ordnernamen (Groß-/Kleinschreibung bleibt, anders als bei Biomen) |
| Zonenmodell-Salz | in `ReloadZoneModels` | BM:3287 ff. | `fh` = FNV-1a 32 über kleingeschriebenen Dateinamen; `salt = BiomeGen::Hash(0x2A0D3u, fh)` |
| Showcase-Zonenrauschen | in `WriteFlat` | `Showcase.cpp:203` | `lx*73856093 ^ ly*19349663 ^ zx*83492791 ^ zy` (nur Farbe) |
| `Wildlife::Hash` | `Hash(a,b,c)` | `04_Wesen/Wildlife.cpp:93` | nur Tiere, kein Bauwerk |

Körper:

(A) `BiomeGen::Hash`
```cpp
uint32_t h = 0x811C9DC5u;
uint32_t v[4] = { a, b, c, d };
for (int i = 0; i < 4; i++) {
    uint32_t k = v[i] * 0xCC9E2D51u; k = (k << 15) | (k >> 17); k *= 0x1B873593u;
    h ^= k; h = (h << 13) | (h >> 19); h = h * 5 + 0xE6546B64u;
}
h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
return h;
```
(B) `CityModels::Hash`
```cpp
uint32_t h = s ^ (uint32_t)x * 0x8DA6B343u ^ (uint32_t)y * 0xD8163841u ^ (uint32_t)z * 0xCB1AB31Fu;
h ^= h >> 13; h *= 0x85EBCA6Bu; h ^= h >> 16; h *= 0xC2B2AE35u; h ^= h >> 15;
return h;
```
(C) `Dungeons::Hash`
```cpp
uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ c * 0xC2B2AE35u ^ d * 0x27D4EB2Fu;
h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
```
(D) `Aether::H`
```cpp
uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u ^ (c + 0x165667B1u) * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;
h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
```
(E) `MV::ZoneHash`
```cpp
uint32_t seed = *(uint32_t*)((uint8_t*)gc + 0x2E4 + 0x800188);          // bei SEH-Fehler 0
uint32_t h = (uint32_t)(zx * 73856093) ^ (uint32_t)(zy * 19349663) ^ (seed * 83492791u);
h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
return h;
```
Falle: In (E) ist `zx * 73856093` ein vorzeichenbehaftetes `int`-Produkt (Überlauf, in C++ formal undefiniert, MSVC rechnet modulo 2^32). Für Bitgenauigkeit muss die Rechnung mit `uint32_t`-Arithmetik nachgebaut werden, das Ergebnis ist identisch.

Falle: Drei verschiedene Hash-Familien (A, B/C/D) und zwei Argument-Reihenfolgen. In (A) steht der Samen an Stelle `c` oder `d`, in (B) an Stelle `s` (letztes Argument), bei `City::ResolveKind` aber als `Hash(cx, cy, 7, seed)`. Nicht vereinheitlichen, ohne die Reihenfolge je Aufrufer festzuhalten.

### 1.3 Gelände- und Konflikthilfen in BM

| Name | Zeile | Verhalten |
|---|---|---|
| `Dom DominantRaw(world, x, y)` | BM:175 | Nachbau von `World_getRegionCellPtr` 0x5EF040: 3x3 Zellen um (x,y), Perlin-Verschiebung, liefert Biom-ID `id`, Gewicht `w` und Zellmitte `px,py` der nächsten Zelle dieses Bioms. Fehlt eine der Zellen im Gitter (`nullptr`), kommt `{0,0}` zurück. Bei Spalten ausschließlich über `g_cell[]` (Biom je Zelle). |
| `Dominant` (mit Spaltenspeicher) | BM:318 | gleicher Wert, aber je Thread zwischengespeichert (nur für Hooks) |
| `InPlain(on, radius, rim, d, x, y, margin)` | BM:347 | `dx² + dy² < (radius + rim + margin)²` mit (dx,dy) zur Zellmitte `d.px,d.py` |
| `ZoneSurface(zone, x, y, &z, &t)` | BM:1246 -> `Cw::Welt::ZoneOberflaeche` (`AdventureSDK/Cw/Welt.cpp:87`) | oberster nicht-leerer Voxel der Säule (ab Säulenoberkante - 1 abwärts, höchstens 400 tief). `false` bei Wasser (Typ 2), bei Lesefehler. Liefert auch Gebäude-/Stamm-/Laubblöcke (Typ 6/7/8/11) als "Oberfläche". |
| `IsGround(t)` | BM:1206 | `t & 0x1F` in {4 Gras/Erde, 9 Sand, 10 Schnee, 12 Lavaboden} |
| `FootprintClear(zone, zx, zy, x0,y0,x1,y1, step)` | BM:1893 | auf die Zone gekürzt, jede `step`-te Spalte: `ZoneSurface` muss gelingen (also kein Wasser) und Typ nicht 6, 7, 8 oder 11. Liefert `false` bei leerem Rechteck. |
| `struct Placed {x, y, half, spacing, x0, y0, x1, y1, box}` | BM:1252 | Eintrag der Zonenliste `pl` |
| `Conflicts(pl, x, y, half, spacing, box, bx0..by1)` | BM:1253 | je Eintrag `sp = max(spacing, p.spacing)`. Ist einer von beiden eine Box: Rechtecke, jeweils um `sp` vergrößert, dürfen sich nicht überlappen (`ax0 - sp < p.x1 && ax1 + sp > p.x0 && ...`; ist das eigene Objekt keine Box, wird `x ± half` als Rechteck genommen). Sonst Kreisabstand: `need = max(sp, (int)(0.7f * (half + p.half)))`, Konflikt bei `dx² + dy² < need²` |
| `ZoneBlock {zoneBlocked, sites}` + `ReadZoneBlock` | BM:1268, :1276 | siehe 1.4 |
| `NearSite(blk, x, y, half)` | BM:1289 | Konflikt, wenn Abstand zu einem Eintrag aus `blk.sites` kleiner als `90 + half` |

### 1.4 Sperrdaten je Zone (`ReadZoneBlock`, BM:1276)

* `zoneBlocked = (RecordKindRaw(world, zx, zy) != 0)`. Das ist das Zonen-Datensatzbyte der nativen Region (`Region + 0x18 + ((zx&63)*64 + (zy&63))*0x10`): 1 Stadtviertel, 3 große Dungeon-Zone, 4 Portal (BM:473 ff.).
* Danach, nur wenn `cube::GetGameController()` nicht null ist: für alle 9 Zonen `zx±1, zy±1` ergibt `MountainVillage::IsVillageSiteZone` true, wird `zoneBlocked = true`. Das ist die rohe Rasterprüfung ohne Biomfilter, Meer- oder Belegungsprüfung. Es sperrt also auch dann 3x3 Zonen, wenn am Standort gar kein Bergdorf gebaut wird.
* `sites`: alle nativen Ortseinträge (Kind 1..15) der EIGENEN Region `(zx>>6, zy>>6)`, deren Punkt weniger als 248 Blöcke (`128 + 120`) in x und y von der Zonenmitte entfernt liegt.

Lücken, die schon heute existieren:
1. `sites` liest nur die eigene Region. Liegt die Zone am Rand einer Region (zx&63 oder zy&63 gleich 0 oder 63), werden native Orte der Nachbarregion nie gesehen.
2. Auf dem Server liefert `GetGameController()` null (`AdventureSDK/Spiel/cube.cpp:27`), die 3x3-Bergdorfsperre entfällt dort. Siehe Abschnitt 20.
3. Ortseinträge, die der Mod per `ApplySites` auf Typ 0 gesetzt hat (Biom schaltet native Orte ab), zählen nicht mehr als Sperre. Das ist gewollt, hängt aber davon ab, dass `Hook_Region` den Eintrag schon bereinigt hat (siehe 15).

### 1.5 Schalter und Einstellungen, die Platzierung steuern

| Schalter | Wo gelesen | Wirkung |
|---|---|---|
| `zonenobjekte` (`g_zoneObjOn`, Vorgabe an) | BM:2724, Hook BM:2079, LAB-Haken BM:3389 | aus: `ZonePlaceAll` läuft nicht. Bergdorf trotzdem (BM:2078). Gilt für neu erzeugte Zonen. |
| `kleine_blumen` (`g_smallOn`) | BM:2725 | nur Zonenmodelle der Art Blume mit `smallScale > 0` |
| `zonen_teiler` (`g_splitOn`) | BM:2726 | Zonenmodelle (Baum, Blume) dürfen über Zonengrenzen |
| `bergdorf` | `BD:942` | Bergdorf gesamt |
| `stadt_zaeune`, `stadt_bewohner` | BM:2727, :2728 | nur Zäune und Bewohner, nicht die Orte |
| `netz_aether_aus` | `Aether.cpp:141` | im Mehrspieler keine Portale |
| `netz_lab_bauten`, `netz_lokale_bauten_aus` | LabNet.cpp:47, `LabBridge::NetBuildsOnly` | LAB-Bauten im Mehrspieler |
| `netz_tempelfunde` | Temples.cpp:109 | nur Fundverwaltung |
| Biom-Datei (`.biom`) | `HookDef`, BM:80 ff. | `enabled`, `share`, `city`, `cityRadius`, `plainOn`, `plainRadius`, `plainRim`, `bergdorf`, `slopeTrees`, `plantDensity`, `siteMask`, `dungeonChance`, `mineShare` |
| `aether.cfg` | `Aether.h` (Settings) | `on`, `portalGrid` (8), `portalPct` (40), Inselwerte, Titanenwerte |
| `Strukturen\Dungeons\<Name>\dungeon.txt` | Dungeons.cpp | `aktiv`, `anteil`, `gebiet`, `lage=berg` und weitere |
| `Strukturen\Zonenmodelle\*.zmod` | BM:3263 ff. | je Modell `enabled`, `kind`, `density`, `area`, `spacing`, `hMin/hMax`, `slope*`, `ground`, `uneven`, `foundation`, `rotate` |

Es gibt keinen eigenen Schalter für kleine Tempel und für Hangbäume (letztere nur über `slopeTrees` im Biom).

---

## 2. Elfenstadt und Zwergenstadt (City.cpp)

### 2.1 Ortsformel
* Eingang: `BM::ZoneCity` (BM:1853) ruft `BM::CitySites(world, zx, zy, out[9], 9)` (BM:1824).
* `CitySites`: Zonenmitte `x = zx*256+128`, `y = zy*256+128`; Zellbereich `x0 = Div16k(x - 0x4000) .. x1 = Div16k(x + 0x4000)` (wie `DominantRaw`, `Div16k(v) = (v + ((v>>31) & 0x3FFF)) >> 14`, BM:173), analog y. Für jede Zelle `(cx, cy)` mit `0 <= c <= 1023`:
  * `id = g_cell[cx*1024+cy]` (Biom der Zelle; erzeugt in `DecideCell`, BM:382, siehe 2.1a), `id` in 1..15
  * `b = hs->d[id-1]`; Bedingung: `used && enabled && plainOn && city > 0 && plainRadius >= 200`
  * Zellmitte `(px, py)` = `Zellzeiger + 0 / + 4` (ints) aus dem Weltgitter `world + W_CELLGRID`, `CellPtrRaw` (BM:1815). Ist der Zellzeiger null: Zelle wird übersprungen.
  * `kind = City::ResolveKind(b.city, seed, px, py)` (City.cpp:45):
    ```cpp
    if (kind == RANDOM) return (Hash(cx, cy, 7, seed) & 1) ? ELF : DWARF;   // CityModels::Hash(int,int,int,uint32_t)
    return (kind == ELF || kind == DWARF) ? kind : NONE;                    // 1 ELF, 2 DWARF, 3 RANDOM
    ```
  * `radius = max(150, min(R, plainRadius - 20))` mit `R = cityRadius > 0 ? cityRadius : plainRadius - 30` (float)
  * Der Plan wird schon angelegt, wenn die Zone höchstens `radius + 512` vom Zentrum entfernt ist (`City::ZoneTouches(wide, zx, zy)`, City.cpp:1493: Abstand Zone-nächster-Punkt zu Mitte `<= radius + 14`).
* Samen: `ErzeugungsSamen(world)`. Ausgabe: `City::Site {kind, cx, cy, radius, seed, biome}`.
* (2.1a) Das Biom jeder Zelle: `Hook_Cell` (BM:437) -> `AssignCellRaw` (BM:424) -> `DecideCell(hs, seed, cx, cy, elev, isStart, &T, &H, &lava)` (BM:382). Reihenfolge: (1) von Hand erzwungene Zelle (`hs->forced`, je Weltsamen), (2) Würfeln je Biom: `Hash(cx, cy, seed, 0xB10E0000u ^ h.salt) % 100 >= h.share` -> Biom raus; unter den Gewinnern kleinster `key = Hash(cx, cy, seed, 0x5E1EC700u ^ h.salt)` (Gleichstand: kleineres Salz). Nicht für Startzelle, nur Land (`elev >= 1`), Klimabedingung `Eligible`. (3) native Klassen mit `Hash(cx, cy, seed, 0xA71F0000u ^ h.salt) % 100 >= share`. Zellmitte und `elev` kommen vom Spiel bzw. `SeedScout::region_site_calc` (offline: `BM::OfflineCell`, BM:2780).
* Die Stadtmitte ist die Zellmitte der Klimazelle des Bioms, nicht die Zonenmitte. Mehrere Zonen sehen dieselbe Stadt.

### 2.2 Grundriss und Zonengrenzen
* Kreis um `(cx, cy)` mit `radius` (>= 150, meist 300 bis 500). Bauwerke (`Piece`) sind Rechtecke mit Höhe aus dem Modell; Gesamtplan: Wegeschicht als 256x256xh-Struktur je Zone, dazu alle Gebäude.
* Bauaufträge (kein Absuchen von Nachbarn zur Laufzeit): `City::Register(gc, site)` -> `GetPlan` baut beim ersten Aufruf den Plan (`BuildElf` City.cpp:1006, `BuildDwarf` :1236) und `RegisterOrders` (City.cpp:1425) trägt den Plan in `g_orders[GKey(zx,zy)]` ein für: alle Zonen im Kreis `R + 30` (`nächster Punkt <= r`), alle Zonen, die die Hülle (±2) eines `Piece` berühren, und alle Zonen der Brückenhüllen (±3).
* `City::ZonePlans(zx, zy, out, maxN)` (City.cpp:1484) fragt `g_orders` ab. Das ist die Antwort auf "steht in dieser Zone eine Stadt". Sie ist die Grundlage aller anderen Ausschlüsse "keine Stadt".
* `StampZone` (City.cpp:2259) setzt je Zone: Wegeschicht (+ bei Elfen Brückenschicht), alle Gebäude, deren Grundfläche die Zone berührt, danach `CheckZone` (Prüfschleife mit Nachsetzen, City.cpp:2225), Viertelobjekte, Felder, Gärten, Brückengeländer. Gebäude über Zonengrenzen werden von `StampPiece` (City.cpp:2090) auf den Teil der Zone zugeschnitten und mit der unteren Ecke in der Zone gesetzt (`placeStructure` baut sonst nichts). Das ist unabhängig von `ZoneSplit.cpp`.

### 2.3 Geländeabhängigkeit
* Bodenhöhe `zg` (BM:1863 ff.): Punkt der Zone, der der Stadtmitte am nächsten liegt (`ZoneSurface`), notfalls bis 8 Schritte Richtung Zonenmitte (nur innerhalb des Stadtkreises). Kein Treffer: `zg = INT_MIN`.
* `City::StampZone`: `InterlockedCompareExchange(&p->zg, zg, LONG_MIN)`: die erste Zone, die einen Messwert liefert, legt `zg` für die GANZE Stadt fest. Ist `zg` für die Stadt noch unbekannt und diese Zone hat keinen Messwert, wird die Zone übersprungen (`c_noGround`, City.cpp:2266).
* Die Eignung des Geländes (Ebene, Biom, Wasser) wird NICHT geprüft. Die Stadt steht auf der "freien Ebene" des Bioms (`plainOn`, flaches Gelände, das das Biom selbst erzeugt). Die Ortsentscheidung kommt also vor jeder Geländeprüfung.
* Daten aus Nachbarzonen werden nicht gebraucht, außer dem gemeinsamen Wert `zg` (siehe oben, reihenfolgeabhängig).
* Der Plan hängt zusätzlich von Dateien ab: Modellgrößen aus `Strukturen\Stadt\*.cub` (`EnsureModels` City.cpp:209, `LoadTemples`, `LoadChestnuts`) und den Baumsätzen des Bioms (`CityTreesFor` BM:1763, `CityPlantsFor`, `CityAnimalsFor`). Der Plan-Schlüssel `PlanKey` (City.cpp:321) enthält Samen, Mitte, Art und Radius, nicht die Dateistände.

### 2.4 Ausschlüsse und Konflikte
* Aktiv geprüft wird gegen nichts (kein `pl`, kein `NearSite`, kein Gelände). Die Stadt hat heute faktisch Vorrang vor allem anderen und verdrängt:
  * Bergdorf (`City::ZonePlans(...) > 0` -> Skip, BD:719)
  * kleine Tempel (BM:1906), Spawn-Tempel (BM:1963), Portale (BM:1998), Dungeons (BM:2027): alle mit `City::ZonePlans(zx, zy, cs, 2) > 0 -> return`
  * Zonenmodelle, Hangbäume, Biompflanzen: kein direkter Stadtcheck. Sie weichen nur indirekt über `InPlain` des Bioms (`ZoneModelsPlace` BM:1697, BigTrees BM:1311, Plants BM:2174), denn jede Stadt steht definitionsgemäß in der Ebene ihres Bioms.
* Natives: Es gibt keine Prüfung gegen native Gebäude. Natives wird nur durch `ApplySites` abgeschaltet (Abschnitt 15, Abstand 160 um die Ebene) und `ScrubZoneSpawns` entfernt feindliche Spawns (City.cpp:2702).
* Determinismus: Plan und Aufträge sind aus Samen, Zellmitte und Dateien berechnet, unabhängig von der Zonenreihenfolge. Ausnahmen: `zg` (erste Zone gewinnt) und die Frage, ob die Zellzeiger zum Zeitpunkt der Zone schon existieren (`CellPtrRaw` null = keine Stadt, BM:1838). Siehe Abschnitt 20.

### 2.5 Stempeln und Nachlauf
* Stempeln: `LabBridge::StampInPlace` (Wegeschicht, LB:398) und `StampPrepared`/`StampModelPtr` (Gebäude) = native `placeStructure` (Kultur 1: Markerfarben werden Türen, Fenster, Laternen, Möbel; Lichtblöcke mit Blocktyp 0x0D). Objekte (Marktstände, Lagerfeuer, Zäune): `City::PushObject` (City.cpp:2029, natives 0x188-Objekt, Vektor `Zone+0x0C`). Pflanzen: `PushPropRaw` (Liste `Zone+4`).
* Nachlauf: Landeplatz meldet sich über `g_landPending` an `AirshipTaxi` (City.cpp:2300, `City::Tick`), Bewohner (Spielthread `PopulateTick`, Server `ServerElfResidents`), Händlerposten (`AddExternalPost`), Hochelfenkönig und Tempelhüter (`KingTick`, `ServerStoryTick`), feindliche Wesen fernhalten (`CityGuardTick`, `ScrubZoneSpawns`).
* `Tracking::Note(T_CITY, KindName, cx, cy, zg, seed)` (BM:1874, für jede Zone mit Auftrag, Tracking fasst Doppelte im Umkreis 48 zusammen).
* Netz: kein eigenes Paket für Städte, Server und Client erzeugen sie jeweils aus dem Samen. Mehrspieler: Bewohner kommen vom Server.

### 2.6 Client, Server, Schalter
* Beide, über denselben Hook. Im Server wird `gc = nullptr` übergeben (BM:1855), `EnsureModels` und `Register` arbeiten ohne GameController.
* Schalter: `zonenobjekte`; Biom: `city`, `cityRadius`, `plainOn`, `plainRadius`, `enabled`; `stadt_zaeune`, `stadt_bewohner` nur für Dekor und Bewohner.

---

## 3. Tempel am Weltspawn (Spawn-Tempel)

1. Ortsformel: `BM::ZoneSpawnTemple` (BM:1957). Weltspawn aus `World+0x8000F0/+0x8000F4` (float, `W_SPAWN`, im Konstruktor fest 8396928.0 = 0x4B002080). `spx = (int)sx`, `spy = (int)sy`. Nur Zonen mit `|(spx>>8) - zx| <= 1` und `|(spy>>8) - zy| <= 1` werden angesehen. `City::SpawnTempleZone` (City.cpp:2777) legt die Tempelmitte auf `(spx, spy + 36)` (`kSpawnTempleOff`) und baut nur, wenn diese Mitte in der aktuellen Zone liegt. Kein Hash, kein Samen. Modell `g_m[M_TEMPLE_E]` (`Strukturen\Stadt\Tempel_Elfen.cub`, ohne Kugel, höchstens 240 x 240).
2. Ausdehnung: Rechteck `sx x sy` (Modellgröße), `ox = clamp(cx0 - sx/2, X0+2, X0+254-sx)`, entsprechend `oy`. Immer ganz in der Zone. Das Modell ist 36 Blöcke nördlich des Spawns, nur bei Klemmung verschoben.
3. Gelände: 5 x 5 Messpunkte (`ZoneSurface`), höchster Punkt `zmax` zählt, mindestens 5 Treffer (Wasser/Wasserfläche = kein Tempel). `bz = zmax + 1`, Fundament nach unten (`StampPiece` -> `StampPrepared(.., fundament=1, culture=1)`). Prüfung nach der Ortsentscheidung.
4. Ausschlüsse: nur `City::ZonePlans > 0 -> return`. Kein `Conflicts`, kein `NearSite`, kein `zoneBlocked`, kein `FootprintClear`. Er steht als Erster in `pl`, also gewinnt er gegen alles Spätere.
5. Stempeln: native `placeStructure` per `StampPiece`. Nachlauf: `g_stX/g_stY/g_stZ` für den Tempelhüter (`City::Tick`, Server `ServerStoryTick`). Kein `Tracking::Note`.
6. Beide. Schalter: `zonenobjekte`. Das Modell muss vorhanden sein (sonst kein Tempel).

---

## 4. Bergdorf (Bergdorf.cpp, Standort aus MountainVillage.cpp)

### 4.1 Ortsformel
* Raster `MV::IsVillageZoneRaw(gc, zx, zy)` (MV:691), Konstanten `kCellZones = 44`, `kJitterZones = 2`:
  ```cpp
  int cgx = FloorDiv(zx, 44), cgy = FloorDiv(zy, 44);
  uint32_t h = ZoneHash(gc, cgx * 2 + 12345, cgy * 2 - 6789);
  int jx = (int)(h % 5) - 2;                 // h % (2*kJitterZones+1)
  int jy = (int)((h >> 8) % 5) - 2;
  chosenX = cgx * 44 + 22 + jx;  chosenY = cgy * 44 + 22 + jy;
  return zx == chosenX && zy == chosenY;
  ```
  Gleiche Rechnung steht doppelt in `MV::VillageZoneForCell` (MV:708). Samen: `gc+0x2E4+0x800188` (15 Bit). Die Dorfmitte ist die Zonenmitte (`zx*256+128`, `zy*256+128`).
* Eingang: `BM::ZoneBergdorf` (BM:2038): `MV::IsVillageSiteZone` und Filter `BM::VillageFilterFn(gc, zx, zy)` (BM:1049), dann `Bergdorf::ZoneStamp(world, zone, zx, zy, allowed)` (BD:940), das nochmals `Schalter "bergdorf"` und das Raster prüft.
* Biomfilter `VillageFilterFn`: kein Satz oder keine Biomdaten -> true; `d = DominantRaw(Zonenmitte)`; `d.id == 0 || d.w < 0.5` -> true; Biom nicht `used/enabled` -> true; `InPlain(..., margin 400)` -> false; sonst `h.bergdorf`.
* Ausrichtung/Plan: `h = VillageHash(seed, zx, zy)` (BD:349), `Orient(p, h % 4)`, `MakePlan(h, p)` (BD:369). Häuser: `Hash(tries, 17, 0x4A05E, h)` und `Hash(nh, tries, 0xD0F, h)` (BD:405 ff.), bis 14 Häuser aus 420 Versuchen. Alles deterministisch, aber der Plan wird bei jeder Zone neu berechnet.

### 4.2 Grundriss
Kreis mit Radius `kR = 92` (Dorfplan), Terrasse `kRT = 118` plus `kBlend = 8` Übergang (= 126 < 128): das Dorf liegt immer vollständig in der EINEN Zone. Landeturm bei u = 46 (Radius 12, Höhe 42 über dem Deck). Kein Zonenübergriff, kein ZoneSplit.

### 4.3 Geländeabhängigkeit (alle Prüfungen NACH der Ortsentscheidung, nur Daten der eigenen Zone)
`BD::StampImpl` (BD:713):
1. Ozean: `SeedScout::region_site_calc(seed, cx/0x4000, cy/0x4000).elev < 1` -> Skip (`c_skipOcean`). Weltberechnung, keine Zonendaten.
2. Stadt: `City::ZonePlans(zx, zy, cs, 2) > 0` -> Skip.
3. Native Inhalte der Zone (`NativeContentRaw`, BD:76): `Zone+0x3C/+0x40` Gebäudeliste nicht leer oder mehr als 8 Objekte (0x188 Byte, `Zone+0x0C/+0x10`) -> Skip.
4. Terrain lesen (Säulen, `ReadSurface` BD:675, Bäume und Laub zählen als Luft), Deckhöhe = Median der Oberfläche im Radius 92 (Raster 3), Wasseranteil `water*5 > samples` (mehr als 20 %) oder `samples < 100` oder `hs.size() < 100` oder `deck < 6` -> Skip (`c_skipWater`).
5. Bodenart: häufigste von Gras/Sand/Schnee bestimmt Farbe und Typ der Dorffläche.
6. Das Dorf schreibt die Säulen der Zone neu (Terrasse, Stützmauer, Hangabtrag) und verändert damit das Gelände.

### 4.4 Ausschlüsse und Konflikte
* Weicht: Stadt-Zone, native Inhalte der Zone, Ozean, Wasser.
* Verdrängt: über `zoneBlocked` (3x3 Zonen um den rohen Rasterpunkt, nur Client) alles Weitere in `pl` (kleine Tempel, Portal, Dungeons, Zonenmodelle, Hangbäume, Biompflanzen). Nicht verdrängt: Spawn-Tempel und Runensteine.
* Deterministisch bezüglich der Zonenreihenfolge, solange `NativeContentRaw` nur den nativen Zustand sieht: In `ZonePlaceAll` läuft `ZoneBergdorf` direkt nach `ZoneCity`; wo eine Stadt ist, entfällt das Dorf ohnehin. Beachte `ZoneSplit::OnZone` (läuft davor): es schreibt nur Blöcke, keine Objekte, `NativeContentRaw` bleibt unberührt.

### 4.5 Stempeln und Nachlauf
* Stempeln: Säulen direkt (`Cw::Welt::SaeuleSetzen`, `PutColumnRaw`), Häuser `LabBridge::StampInPlace(.., culture 1)` (BD:862), Objekte `City::PushObject` (BD:871), Pflanzen `PushPlantRaw` (Liste `Zone+4`, BD:888), `FixPlantsRaw` (vorhandene Pflanzen auf neue Oberfläche).
* Bewohner als native Spawn-Datensätze: `Dungeons::AddSpawn` (Rasse 2/3/9/10 im Wechsel, Feindlichkeit 3, Leine 30), bis 10 Häuser (BD:897 ff.).
* Feindfrei: `City::ScrubCircle(zone, cx, cy, kRT + 12)` und `City::AddGuardCircle(cx, cy, kRT + 16)` (BD:892).
* Register `g_villages` (BD:906) für `Bergdorf::Tick` (Spielthread, BD:951): Taxi-Posten `AirshipTaxi::AddLandingPost`, Händler `SpawnMerchantAt`, Doppelte nach Welt/Samen gefiltert. Händler am Laden: `City::AddExternalPost(0, ...)` (BD:865).
* `Tracking::Note(T_VILLAGE, "Bergdorf", cx, cy, deck, seed)` (BD:921).

### 4.6 Client, Server, Schalter
Beide (BM:2038 nutzt `world - GC_WORLD` als scheinbaren `gc`, `ZoneHash` liest nur `world+0x800188`, auch im Server brauchbar). `Bergdorf::Tick` nur Client. Schalter `bergdorf`, Biom `bergdorf`, `plainOn` (margin 400). `zonenobjekte` aus: Bergdorf wird trotzdem gebaut (BM:2078).

---

## 5. MountainVillage / Lufthafen (Unterschied zu Bergdorf)

| Merkmal | `MountainVillage.cpp` (alter Weg) | `Bergdorf.cpp` (heutiger Weg) |
|---|---|---|
| Auslöser | Taste STRG+0 (`Spieltakt.cpp:349`, auch LAB `F_Village` `LabWindow.cpp:252`): `MV::BuildAtPlayer` (MV:576) baut 50 Blöcke in Blickrichtung. Der automatische Weg (`OnZoneGenerated` MV:1722, proaktive Warteschlange `g_pending` ab MV:1843) ist mit `kLegacyLiveBuild = false` (MV:687) vollständig abgeschaltet. | automatisch mit der Zone (BM:2038) |
| Standortraster | nur noch als `IsVillageZoneRaw` und `VillageZoneForCell` weiterverwendet (Filter, Sperre, Tracker, Taxi-Ziele `NextVillageInDirection`) | benutzt dasselbe Raster |
| Bauweise | Blockwarteschlange `g_queue` über `World::SetBlock` (`Cw::Welt::BlockSetzen`) im Spielthread, `kBlocksPerFrame = 3000`, danach Remesh der Dorf-Chunks (`UpdateVillageChunks`). Plan `PlanBuild` (MV:453) mit Turm und Platte (Radius 80) | Säulen und `placeStructure` im Zonen-Thread vor Sonnenlicht und Ortsindex |
| Persistenz | nicht persistent: Kommentar MV:20 "Cube World regeneriert Zonen aus dem Seed -> unsere SetBlock-Aenderungen gehen beim Neuladen verloren". Gedacht war ein Marker (`PlaceVillageMarker` MV:806, `ScanZoneMarker` MV:788) mit Wiederaufbau; er wird nur im abgeschalteten Weg (MV:1917) gesetzt. `PersistMarkerAtPlayer` (STRG+M, MV:2010) ist ein Test. Nicht belegt, dass er überlebt. | wird bei jeder Zonenerzeugung neu gerechnet, daher "persistent" im Sinne des Samens |
| Mehrspieler | `BuildAtPlayer` wird mit `Cw::Netz::BlockLocalEdit("Dorfbau")` gesperrt (nur lokale Welt) | läuft im Server mit der Zone |
| Prüfungen | alter Weg: Ozean, `SeedScout::NearStructure(.., 400)`, `NearNativeStructure` (Zone und 8 Nachbarn, native Typen 52..55), Spieler in der Nähe | Ozean, Stadt, native Inhalte der EIGENEN Zone, Wasseranteil |
| Landeplatz | Turm mit Taxi-Händler (`OnVillageBuilt`) | Landeturm + `AirshipTaxi::AddLandingPost` (BD:970) |
| Weitere Funktionen im Modul | Lab-Hilfen (`LabReadBlock/LabPutBlock`, `LabReplaceMarkersBox`, `LabCreateObjects` usw.), F9-Tracker `AppendTracking`, `NextVillageInDirection`, `VillageFilter`-Hook | keine |

Ergebnis: "MountainVillage" ist heute nur noch Rasterlieferant, Hilfsfunktionsbibliothek (Block lesen/setzen, Objekte anlegen) und Handbau per Taste. Der Lufthafen steckt als Landeturm im Bergdorf.

---

## 6. Runensteine (Skills.cpp)

1. Ortsformel: keine. Die Positionen sind vom Spieler gesetzt. Datei je Welt `AdventureMod_runensteine_<%08X Seed>.txt` (Seed = `GC+0x2E4+0x800188`) mit Zeilen `x y z Name` (`Skills.cpp:261`), geladen von `EnsureStones` (:279), gespeichert in `SaveStonesLocked`.
2. Ausdehnung: ein Objekt (Typ 0x2D, Halbmaße 1.4 x 1.0 x 1.5), Mitte `x+0.5, y+0.5`, Fuß `z`. Zone: `(st.x >> 8) == zx && (st.y >> 8) == zy`.
3. Gelände: keine Prüfung bei der Erzeugung. Die Prüfung "fester Boden mit 3 freien Blöcken darüber" (`LandingZ`, :241) gilt nur für das Teleportziel.
4. Ausschlüsse: keine, nicht in `pl`, kein `zoneBlocked`.
5. Stempeln: `City::PushObject(zone, 0x2D, ...)` (Skills.cpp:286) bei jeder Zonenerzeugung. Ablegen/Aufheben im Spiel: `LabCreateObjects` bzw. Skala 0 + Neuvermaschen (`HideStoneRaw` :289). Nachlauf: Teleportauswahl in `Skills::Tick`.
6. `ZonePlaceAll` -> Client und Server (die Datei liegt im jeweiligen Prozessordner über `Cw::Ablage`). Läuft nur bei `zonenobjekte`. Nicht in Aether- und Showcase-Welten.

---

## 7. Kleine Tempel (ZoneSmallTemples, Temples.cpp)

### 7.1 Ortsformel (BM:1903)
```cpp
const int G = 3;
gx = floor(zx / 3), gy = floor(zy / 3)                         // gleiche Rechnung für negative Werte (BM:1909)
h  = Hash(gx, gy, 0x7E3B1E5u, seed);                           // BiomeGen::Hash
Zone gewählt nur wenn  zx == gx*3 + (int)(h % 3)  &&  zy == gy*3 + (int)((h >> 4) % 3)
Rasterfeld bekommt nur wenn  Hash(gx, gy, 0x3070u, seed) % 100 < 30
für k = 0..5:  hk = Hash(h, k, 0x51u);
   vPre = hk % nV                                              // nV = Temples::VariantCount()
   ModelSize(vPre) -> sx, sy, sz (Vorabgröße)
   ox = x0 + 6 + hk % max(1, 256 - 12 - sx)
   oy = y0 + 6 + (hk >> 9) % max(1, 256 - 12 - sy)
```
Samen `ErzeugungsSamen`. Ausgabe: linke untere Ecke `ox, oy`, Modellvariante `v` (siehe 7.3), keine Drehung.

### 7.2 Ausdehnung
Rechteck `sx x sy` des endgültigen Modells (`Temples::ModelSize(v)`, 64 x 64 x 64 vorgesehen), ganz in der Zone (`ox + sx > x0 + 256 -> Versuch verwerfen`). Höhe `sz`.

### 7.3 Gelände (nach der Ortsentscheidung)
* 3 x 3 Messpunkte mit `ZoneSurfaceRGB` (Typ und Farbe der Mitte): alle müssen gelingen (kein Wasser), `zmax - zmin <= 6`.
* Art nach Boden/Biom (BM:1930 ff.), `key` = erster Treffer:
  1. `t == 10` oder Biomname (klein) enthält "schnee", "kalt", "frost" -> `Schnee`
  2. `t == 9` oder "wueste", "kristall" -> `Wueste`
  3. "pilz", "pastell" oder (`rgb[2] > rgb[1]` und `rgb[0] > rgb[1]`) -> `Pastell`
  4. "sumpf", "dschungel" oder (`g > r + 70 && g > 110`) -> `Dschungel`
  5. `r > g + 10` -> `Herbst`
  6. sonst `Standard`
  Biomname nur, wenn `Dominant(world, cx, cy)` Gewicht `>= 0.5` hat.
* `v = VariantByName(key)`, Rückfall `Standard`, dann `vPre`. In `Temples.cpp:27` sind nur die 5 Namen Standard, Dschungel, Herbst, Schnee, Wueste geladen; `Pastell` fehlt in `kNames`, `key = "Pastell"` fällt also immer auf `Standard` zurück.
* Zusatzprüfung (Abschnitt 7.4) auf der endgültigen Größe.
* Z-Höhe: `(zmin + zmax) / 2 + 1`.
* Abhängig von geladenen Dateien: `nV` und die Vorabgröße der Variante `vPre` gehen in die Ortsformel ein. Wer andere oder weniger Modelldateien hat, bekommt andere Plätze.

### 7.4 Ausschlüsse (in dieser Reihenfolge)
1. `!g_on`, kein Zonenpointer, `blk.zoneBlocked`
2. `City::ZonePlans(zx, zy, cs, 2) > 0`
3. `Conflicts(pl, cx, cy, max(sx,sy)/2, 10, true, ox, oy, ox+sx, oy+sy)` mit Vorabgröße (nur Spawn-Tempel steht schon in `pl`)
4. nach Artwahl: `NearSite(blk, ox+sx/2, oy+sy/2, max(sx,sy)/2)` oder `!FootprintClear(zone, zx, zy, ox-2, oy-2, ox+sx+2, oy+sy+2, 3)` (Bauwerk/Stamm/Laub/Weg/Wasser) -> `c_templeBusy++`, nächster Versuch
Höchstens ein Tempel je Zone (`return` nach dem ersten Erfolg). Reihenfolgeunabhängig innerhalb der Zone; zwischen den Zonen gibt es keine Absprache (G=3 sichert den Abstand von mindestens einer Zone nur statistisch nicht: die gewählten Zonen zweier Nachbarfelder können benachbart sein).

### 7.5 Stempeln und Nachlauf
`Temples::Stamp(zone, v, ox, oy, z, seed)` (Temples.cpp:73): `LabBridge::StampPrepared(p, ox, oy, z, rot 0, fundament 1, culture 0, zone)` (native placeStructure), Eintrag in `g_sites` (Kugelmitte aus dem Modell), `Tracking::Note(T_TEMPLE, "Tempel", ...)`, und ein Runenstein-Objekt `0x2D` unter der Kugel (`City::PushObject(.., z+1, ..)`, ohne Partner). Danach `pl.push_back(Placed{cx, cy, max(sx,sy)/2, 10, ox, oy, ox+sx, oy+sy, true})`. Nachlauf: Fund per [R] an der Kugel (Spielthread `Temples::Tick`), im Mehrspieler Fundstand im Server (`CH_TEMPLE_*`).

### 7.6 Client/Server
Beide (`ZonePlaceAll`). Kein eigener Schalter. Das Modell muss geladen sein (`nV > 0`). Fundverwaltung hängt an `netz_tempelfunde`.

---

## 8. Aether-Portal in der Normalwelt (ZoneAetherPortal)

### 8.1 Ortsformel (BM:1996)
```cpp
G, pct = Aether::PortalParams()          // Vorgabe 8 und 40 (aether.cfg portal_raster, portal_anteil); false = Aether aus
gx = floor(zx / G), gy = floor(zy / G)
h  = Hash(gx, gy, 0xAE7B0E1u, seed)      // BiomeGen::Hash
Zone gewählt nur wenn  zx == gx*G + (int)(h % G)  &&  zy == gy*G + (int)((h >> 4) % G)
Rasterfeld nur wenn   (h >> 9) % 100 < pct
für k = 0..7:  hk = Hash(h, k, 0xA1u)
   ox = x0 + 12 + hk % 228,   oy = y0 + 12 + (hk >> 9) % 228
```
`PortalParams` (Aether.cpp:141) liefert `false`, wenn `s.on == 0`, im Server oder wenn im Mehrspieler (`ClientLinked`) der Schalter `netz_aether_aus` (Vorgabe an) gilt.
Dieselbe Rasterwahl gibt es als Vorhersage für den Seed-Rechner: `BM::AetherPortalCandidates` (BM:1980) mit Ozeanausschluss über `SeedScout::region_site(...).elev < 1` (das macht die echte Platzierung NICHT).

### 8.2 Ausdehnung
Sockel 8 x 5 (x: ox..ox+7, y: oy..oy+4), Rahmen 8 hoch (`Aether::StampPortal`, Aether.cpp:780). Immer ganz in der Zone (Rand 12).

### 8.3 Gelände
Messpunkte (3 x 3): `(ox + 7*i/2, oy + 4*j/2)` für i, j in 0..2 (also x-Offsets 0, 3, 7; y-Offsets 0, 2, 4). Alle müssen `ZoneSurface` und `IsGround` bestehen, `zmax - zmin <= 1`. Sockelhöhe `zmax + 1`. Nach der Ortsentscheidung.

### 8.4 Ausschlüsse
`blk.zoneBlocked`, `City::ZonePlans > 0`, `Conflicts(pl, ox+4, oy+2, 6, 10, true, ox, oy, ox+8, oy+5)`, `NearSite(blk, ox+4, oy+2, 6)`, `!FootprintClear(zone, zx, zy, ox-2, oy-2, ox+10, oy+7, 2)`. In `pl` stehen zu dem Zeitpunkt nur Spawn-Tempel und kleiner Tempel. Je Zone höchstens ein Portal (`return`).

### 8.5 Stempeln
`StampPortal`: Sockel (`StampInPlace`, Kultur 0, Fundament 0) und Rahmen als Lichtblöcke (`StampInPlaceFlags(.., 0x0D)`), `g_portals` für `Aether::Tick`. `pl.push_back(Placed{ox+4, oy+2, 6, 10, ox, oy, ox+8, oy+5, true})`. `Tracking::Note(T_DUNGEON, "Aether-Portal", ...)`. Teleportfunktion im Spielthread (`Aether::Tick`).

### 8.6 Client/Server
Nur Einzelspieler-Client. Im Server und im verbundenen Mehrspieler-Client erzeugt `PortalParams() == false` keine Portale. Schalter `netz_aether_aus` und Aether `an`.

---

## 9. Titanen-Inseln und Statuen (Himmelswelt, Aether.cpp)

Gilt nur in Welten, deren Name mit "Aether-" beginnt (`IsAetherWorld`, Aether.cpp:157). `Hook_SunCall` baut jede Zone dort selbst (`ZoneRealm`, Aether.cpp:910) und kehrt zurück; `ZonePlaceAll` läuft dort nie.

### 9.1 Titanen (Voxel in den Säulen)
* Ortsformel `TitanSiteOf(seed, gx, gy, S, t)` (Aether.cpp:189), `seed = (uint32_t)SpielerSamen` (User-Seed, nicht der 15-Bit-Wert), Inselraster `C = S.isleScale` (170):
  ```cpp
  h = H(seed, gx, gy, 0xC311u);
  leere Zelle:   (int)((h >> 10) % 100) >= S.isleDensity
  kein Titan:    (int)(H(h, 0x7174u, seed, 3u) % 100) >= S.titanPct          // 7
  sx = (int)((gx + 0.15f + 0.7f*U01(h)) * C),  sy = (int)((gy + 0.15f + 0.7f*U01(h >> 5)) * C)
  verworfen, wenn hypot(sx-kCX, sy-kCY) < 900 oder hypot(sx-kDX, sy-kDY) < 500
  t.h = H(h, 0x7E3u, seed, 9u);  t.rot = t.h % 4;  ty = (t.h >> 4) % 10;  type = ty<6 ? 0 : ty<8 ? 1 : 2   // oder S.titanType
  t.top = max(floorZ+40, min(400, (int)ChainTop(...) + (int)((h >> 17) % 17u) - 8 + 4))
  ```
  Konstanten: `kCX = kCY = 0x800000 + 128`, `kDX = kCX + 1100`, `kDY = kCY` (Aether.cpp:40).
* Ausdehnung: Plattform Radius `kTitanR = 100`, flach `kTitanFlat = 88`; `TitanSitesNear` (Aether.cpp:550) sucht alle Orte, deren Plattform (+140) das Zonenrechteck berührt; `AddFeatures` (Aether.cpp:563) schreibt je Zone nur die eigenen Säulen (`add` verwirft Koordinaten außerhalb). Zonenübergreifend durch Wiederberechnung in jeder Zone (kein ZoneSplit). `TitanVoxels` puffert je Thread 3 Bauten.
* Gelände: die Insel IST das Gelände (Inselfeld `IslandAt`, Voronoi mit Domain-Warp). Es gibt keine Prüfung gegen anderes.
* Konflikte: Titanenbauten werden zuerst geschrieben, Bäume/Wolken überschreiben nur Luft (Kommentar Aether.cpp:569). Das Ergebnis ist rein von Samen, Koordinaten und Einstellungen abhängig, deterministisch.
* Nachlauf: Truhen mit legendärer Beute (`City::PushObject(zone, 0x0A, ..)` + `FillTitanChestRaw`, Aether.cpp:921), geplünderte Truhen aus Datei `IsLooted`; Titanen als Wesen im Spielthread (`SpawnTitan`, `Aether::Tick`).

### 9.2 Wiederbelebungsstatuen
`PlaceStatue(seed, zone, zx, zy, prefX, prefY)` (Aether.cpp:891): in jeder Zone mit `((zx + zy) & 1) == 0`, immer in der Ankunftszone. 160 Versuche: `h = H(seed, zx*977 + k, zy, 0x57A7u)`, `lx = 8 + h % 240`, `ly = 8 + (h >> 8) % 240`; Boden muss Gras (Typ 4) sein und 5 x 5 gleich hoch; nächster Punkt zur Vorzugsposition (`zonenmitte` oder `kCX+12, kCY`). Stempeln: `City::PushObject(zone, 0x00, x+0.5, y+0.5, z+1, orient, 2, 2, 8)` mit `orient = H(x, y, 3, 4) & 3`.

### 9.3 Portal, Ankunft, Bronze-Dungeon
Rückportal `StampPortal(zone, kCX-4, kCY-2, ArriveTop+1, seed, true)` in der Ankunftszone; Bronze-Dungeon bei `(kDX, kDY)` mit `LabBridge::StampInPlace` (Aether.cpp:932).

### 9.4 Client/Server
Himmelswelt nur Einzelspieler (Aether.cpp:141 ff., Meldung "nur im Einzelspieler" Aether.cpp:1154). `Hook_SunCall` ist im Server zwar installiert, dort gibt es aber keine "Aether-"-Welt.

---

## 10. Dungeons (Baukasten, Dungeons.cpp)

### 10.1 Ortsformel
`Dungeons::ZonePlace(world, zone, zx, zy, seed, surf, free, ...)` (Dungeons.cpp:912), gerufen aus `BM::ZoneDungeons` (BM:2025). Für jede geladene Definition `d` in der Reihenfolge von `g_defs` (Ordnerliste `FindFirstFile`, `Dungeons::Reload`, Dungeons.cpp:222), die `enabled` und `share > 0` ist:
```cpp
if ((float)(Hash(zx, zy, seed, d.salt) % 10000u) >= d.share * 100.0f) continue;      // share in % (2 Nachkommastellen)
lseed = Hash(zx, zy, seed, d.salt ^ 0x5EEDu);                                           // Grundrisssamen
Generate(d, lseed, L)  (Raum-Baukasten, Dungeons.cpp:~377, Rng{seed})
W = L.bx1 - L.bx0,  D = L.by1 - L.by0;  W > 248 || D > 248 -> weiter
Ebene (lage != berg), t = 0..9:
   h  = Hash(zx, zy, t, seed ^ d.salt ^ 0xD0u)
   ox = zx*256 + 4 + h % max(1, 249 - W),  oy = zy*256 + 4 + (h >> 12) % max(1, 249 - D)
Berg (lage=berg), t = 0..39: gleiche Formel mit Salz ... ^ 0xBE46u
```
`Dungeons::Hash` ist Variante (C) (Abschnitt 1.2), `d.salt` ist FNV-1a über den Ordnernamen. Samen `ErzeugungsSamen`. Der erste Dungeon der Liste, der einen gültigen Platz findet, gewinnt, danach `return` (ein Dungeon je Zone).

### 10.2 Ausdehnung
Rechteck `W x D` (bis 248, ganz in der Zone, 4 Rand), Höhe aus den Modulen (bis ~28 über Grund, Fundament/Tiefe bei `ebenen=frei`). Immer in EINER Zone (Dungeons.h:15). Hangdungeons: dazu ein Stollen bis 48 Scheiben ins Freie und eine Treppe bis 40 Stufen (innerhalb der Zone, `ground` liefert außerhalb false).

### 10.3 Gelände (nach der Ortswahl)
* `AreaOk` (Dungeons.cpp:873): `gebiet` = ueberall, vanilla (Biom 0 oder natives Biom), `biom:<Name>`; Biom über `BiomeMod::BiomeIdAt` (Gewicht >= 0.5) an der Rechteckmitte.
* Ebene: alle 8 Blöcke `surf`; Wasser -> Versuch verworfen; `d.ground` (Blocktyp) muss passen; `zmax - zmin <= d.uneven` (Vorgabe 12), Boden `zmax + 1`.
* Berg: `MountainSpot` (Dungeons.cpp:887) mit Hangfuss, Felsdecke und `berg_anteil %`.
* Keine Nachbarzonendaten (`ground` und `gt` lehnen Punkte außerhalb der Zone ab).

### 10.4 Ausschlüsse
`free(ox-4, oy-4, ox+W+4, oy+D+4)` = `!Conflicts(pl, cx, cy, half, 10, true, rect) && !NearSite(blk, cx, cy, half) && FootprintClear(zone, zx, zy, rect, 3)` (BM:2029). Vorab `blk.zoneBlocked` und `City::ZonePlans > 0`. In `pl` stehen Spawn-Tempel, kleiner Tempel, Portal. Pro Zone deterministisch.

### 10.5 Stempeln und Nachlauf
* Module, Fundament, Treppe, Stollen: `LabBridge::StampIntoZone` (Kultur 0). Licht: `StampInPlaceFlags(.., 0x0D)`.
* Inhalt aus Markerfarben: Monster/Boss/Vase als native Spawn-Datensätze (`PushSpawnRaw`, `MobLab::NewSpawnNative/Bare`, GUID wie das Spiel), Truhen als Objekt 0x0A (`City::PushObject` + `FillChestRaw`).
* `Tracking::Note(T_DUNGEON, name, ...)` (Dungeons.cpp:939/964).
* Rückgabe `x0,y0,x1,y1` -> `pl.push_back(Placed{mid, mid, max/2, 10, rect, true})` (BM:2035).

### 10.6 Client/Server
Beide (`Dungeons::Reload` im Server in `StartServer`, Einstieg.cpp:134). Schalter je Dungeon: `aktiv`, `anteil`; global `zonenobjekte`. LAB-Test `PlaceHere` nur Einzelspieler (`BlockLocalEdit`).

---

## 11. LAB-Zonenmodelle der Biome (ZoneModelsPlace, BM:1659)

Das sind `.zmod`-Dateien in `Strukturen\Zonenmodelle` (im LAB angelegt), Arten `ZM_DUNGEON`, `ZM_TREE`, `ZM_FLOWER`, `ZM_PICKUP`.

### 11.1 Ortsformel
Pro Zone: Schleife `kind` in {Dungeon, Baum, Blume, Sammelbar}, innerhalb jeder Art in Dateireihenfolge (`ListZoneModelFiles`, sortiert, BiomeGen.cpp:463), jedes aktive Modell `m` (gültiges `.cub`, `density > 0`):
```cpp
seed = ErzeugungsSamen
tries = d.density                                      // Baum/Blume/Sammelbar: Versuche je Zone
Dungeon: if (Hash(zx, zy, seed, m->salt ^ 0xD0u) % 100 >= d.density) continue;  tries = 6; nur 1 Treffer
für ti = 0..tries-1:
   h   = Hash(zx, zy, ti, seed ^ m->salt)
   rot = d.rotate ? (int)(Hash(h, 5) & 3) : 0;   W,D vertauscht bei rot & 1
   klein (Blume mit vegSlot oder Sammelbar): W = D = 1
   ox = x0 + 2 + h % max(1, 252 - W),  oy = y0 + 2 + (h >> 12) % max(1, 252 - D)
   Zonen-Teiler (g_splitOn, nicht klein, nicht Dungeon, nicht Sammelbar):
       ox = x0 + 4 + h % 248 - W/2,  oy = y0 + 4 + (h >> 12) % 248 - D/2        // Mitte irgendwo in der Zone
   cx = ox + W/2, cy = oy + D/2, half = max(W, D)/2
```
Salz je Modell: `Hash(0x2A0D3u, FNV-1a(klein geschriebener Dateiname))` (BM:3287).

### 11.2 Ausdehnung
Rechteck `W x D` (Modell, ggf. gedreht), Modell höchstens 250 x 250. Baum/Blume/Dungeon: ganz in der Zone. Mit Zonen-Teiler: darf über die Grenze ragen (Abschnitt 17). Kleine Blumen: 1 Block (Pflanzeneintrag, kein Voxelmodell). Limits: je Zone höchstens 40 je Modell und 80 kleine insgesamt.

### 11.3 Gelände (nach der Ortswahl, am Mittelpunkt `(cx, cy)`)
1. Biom: `Dom dm = DominantRaw(world, cx, cy)`; `ZoneModelAreaOk` (BM:1649): Biom-`an`-/`aus`-Listen, `area` = "vanilla" (kein Biom, Gewicht < 0.4 oder natives Biom), `biom:<datei>` (Gewicht >= 0.6), sonst überall.
2. Freie Ebene: `InPlain(b.plainOn, plainRadius, plainRim, dm, cx, cy, half)` -> verworfen (nur wenn `dm.id` und Biom `used/enabled`).
3. Boden: `ZoneSurface(cx, cy)` muss gelingen; `d.ground ? type == d.ground : IsGround(type)`; `hMin <= zc <= hMax`.
4. Steigung: Mittelpunkt ±3 in x und y, `slope = max(|ze-zw|, |zn-zs|) / 6`, in `[slopeMin, slopeMax]`.
5. Höhe `z`: Baum: tiefste Oberfläche unter dem Stamm (`cx±1, cy±1` und Mitte) + `zOffset`; Blume: `zc + 1 + zOffset`; Dungeon-Modell: alle 4 Blöcke über das Rechteck (außerhalb der Zone nicht messbar, übersprungen), `zmax - zmin <= d.uneven`, `z = zmax + 1 + zOffset`.

### 11.4 Ausschlüsse
Vorab `blk.zoneBlocked`. Je Versuch `Conflicts(pl, cx, cy, half, d.spacing, isBox, ox, oy, ox+W, oy+D) || NearSite(blk, cx, cy, half)`. `isBox` nur für Dungeon-Modelle. Kein `FootprintClear` (Bäume und Blumen dürfen auf nativen Häusern, Bäumen und Wegen stehen) und kein `City::ZonePlans` (Stadtausschluss nur indirekt über `InPlain`).

### 11.5 Stempeln und Nachlauf
* Baum/Dungeon/Blume als Blöcke: `LabBridge::StampIntoZone(model, ox, oy, z, rot, foundation, zone)` (Kultur 0). Über Zonengrenze: `ZoneSplit::Place` (Abschnitt 17) mit Kennung `id = (Hash(ox, oy, z, salt) << 32) ^ Hash(rot, salt, seed)`.
* Kleine Blume: `PushVegetationRaw` (Liste `Zone+4`, Tabellenplatz eines Pflanzenmodells, Skalierung `smallScale * (0.85 + 0.3 * (Hash(h,7) & 0xFF) / 255)`, Drehung `Hash(h,8) % 360`). Sammelbar: `PushItemDropRaw` (`Zone+0x30`).
* Nachlauf: Spielthread `BuildPendingSprites` baut die kleinen Pflanzenmodelle (nur Client, D3D). `pl.push_back(Placed{...})`; kein `Tracking::Note`. Zähler `m->placed`.

### 11.6 Client/Server
Beide, Gegenstands- und Sprite-Teile (`Hook_ItemIcon`, `Hook_ObjName`, `BuildPendingSprites`) nur im Client. Schalter: `zonenobjekte`, `kleine_blumen` (nur kleine Blumen), `zonen_teiler`, je Modell `enabled`, je Biom die An/Aus-Listen.

---

## 12. Große Bäume / Hangbäume (ZoneBigTrees, BM:1293)

1. Ortsformel: Vorprüfung: an den 5 Punkten (128,128), (16,16), (240,16), (16,240), (240,240) der Zone muss `DominantRaw` ein aktives Biom mit `slopeTrees > 0` liefern, sonst `return`. Dann `blk.zoneBlocked -> return`. Für `ti = 0..199`: `h = Hash(zx, zy, ti, seed ^ 0x7B16u)`, `x = x0 + 14 + h % 228`, `y = y0 + 14 + (h >> 8) % 228`. Biom `d = DominantRaw(x, y)` mit `d.w >= 0.6`, aktiv, `ti < b.slopeTrees`.
2. Ausdehnung: Baummodell `MakeBigTree(def, Hash(id, 100, var))`, `var = Hash(h,2) % 6` (`BigTreeFor` BM:1229, Cache je `(id, var, defVersion)`); Rechteck `ox = x - sx/2`, `oy = y - sy/2`, ganz in der Zone. Keine Drehung.
3. Gelände: `InPlain(.., margin 12)` -> weiter; `ZoneSurface` + `IsGround`; vier Nachbarpunkte (±3) müssen messbar sein; Steigung in `[0.2, 1.4]`; `snowLine > 0 && zc > snowLine - 35 -> weiter`. Stammfuß = tiefste Oberfläche unter `x±1, y±1`.
4. Ausschlüsse: `Conflicts(pl, x, y, 10, 14)` (Kreise, Abstand mindestens `max(14, 0.7*(10+p.half))`), `NearSite(blk, x, y, 10)`. Kein `FootprintClear`, kein Stadtcheck (nur über `InPlain`).
5. Stempeln: `LabBridge::StampIntoZone(st, ox, oy, zb, 0, 0, zone)`; `pl.push_back(Placed{x, y, hf, 14, x-hf, y-hf, x+hf, y+hf, false})`. Kein Nachlauf, kein Tracking.
6. Beide; Schalter nur biomseitig `slopeTrees`, global `zonenobjekte`.

Hinweis: Ein zweiter, von der Zonenerzeugung unabhängiger Baumweg existiert in `City` (Stadtbäume aus `CityTreesFor`). Nativ ausgedünnt werden Bäume in `Hook_Tree` (BM:1031) über `Hash(x, y, 0x7EEu) % 100 >= nativeTrees` (BM:1039), das ist die native Baumschleife, kein Bauwerk.

---

## 13. Biompflanzen (ZoneBiomePlants, BM:2154)

1. Ortsformel: für `i = 0..299`: `h = Hash(zx, zy, i, seed ^ 0x9A17u)`, `x = x0 + 4 + h % 248`, `y = y0 + 4 + (h >> 8) % 248`. `d = DominantRaw(x, y)` mit `d.w >= 0.55`, Biom aktiv, `i < def->plantDensity` (> 0). `kind = PickPlantKind(def, Hash(h, 1))` (BiomeGen.cpp:892, gewichtete Auswahl), Modell `PlantStructure(def, id, kind, Hash(h, 2))` (Cache `PlantKey{id, kind, h%8, defVersion}`, `MakePlant(def, kind, Hash(id, kind, var))`; bei `kind < 0` Datei `plantFiles[h % n]`).
2. Ausdehnung: Rechteck des Modells, Mitte `(x, y)`, ganz in der Zone (sonst verworfen). Drehung nur für quadratische Pflanzen: `Hash(h, 3) & 3`.
3. Gelände: `InPlain(.., margin 8)` -> weiter; `ZoneSurface` + `IsGround`; Fuß `z + 1`.
4. Ausschlüsse: `blk.zoneBlocked`, `Conflicts(pl, x, y, half, 2)`, `NearSite(blk, x, y, half)`. Kein `FootprintClear`.
5. Stempeln: `LabBridge::StampIntoZone(*st, ox, oy, z+1, rot, 0, zone)`; `pl.push_back(Placed{x, y, half, 2, ox, oy, ox+sx, oy+sy, false})`, Zähler `c_plants`.
6. Beide; biomseitig `plantDensity`, `plantWeight[]`, `fileWeight`, `plantFiles`; global `zonenobjekte`.

---

## 14. Gemerkte LAB-Platzierungen (LabBridge.cpp)

1. Ortsformel: keine, vom Spieler gesetzt. `LabBridge::PlaceNative` (LB:478) mit `PlaceOptions {x, y, z (untere Ecke), rot, typ, fundament, replaceMarkers, remember, fx}`. Gemerkt in Datei `Strukturen\platzierungen_<%08X Seed>.txt` (Zeile `name x y z drehung typ fundament marker`, `PlacementFile` LB:592, Seed = `ErzeugungsSamenGc`), Struktur selbst als `Strukturen\<name>.cub` (+ Meta + `.funk`).
2. Grundriss: Quader `w x d x sz` (w, d nach Drehung vertauscht), alle berührten Zonen (`FloorDiv(x, 256) .. FloorDiv(x+w-1, 256)`, `StampIntoZones` LB:306).
3. Gelände: keine Prüfung, die Struktur wird exakt an `(x, y, z)` gesetzt.
4. Ausschlüsse: keine. Das Bauwerk überschreibt alles (`placeStructure`, nur der Strukturquader).
5. Stempeln: native `placeStructure` je Zone (`CallPlaceSEH`, LB:166). Bei `typ == 0` danach `LabReplaceMarkersBox` (Marker -> Objekte), `ApplyFx` (Leuchtblöcke, Funktionsobjekte, Bewohnerposten), `RemeshBox`. Bei `typ != 0` native Markerlogik und `LabIndexObjectsFrom` (Ortsindex).
   Neu stempeln: `LabMod::OnZoneGenerated` (LB:746, Client, beliebiger Thread) merkt `(zx, zy)` vor, `Drain` -> `ProcessPendingZones` (LB:696, Spielthread, im nächsten Bild, 300 ms Verzögerung, bis 10 Versuche je Zone) stempelt jede passende Platzierung in diese Zone nach.
6. Client: ja. Server: nein über diesen Weg. Im Mehrspieler mit Mod-Server und `netz_lab_bauten`: `LabNet::TryOrder` schickt `typ 0`-Bauten als Auftrag an den Server (Datei im Serverordner). Der Server stempelt in `ServerTick` (LabNet.cpp:275): eine Zone gilt erst nach 3 s unter demselben Zeiger als fertig, höchstens 2 Stempel je Durchgang (1 Durchgang je Sekunde), mit `LabBridge::StampIntoZone(.., culture 0)`; Markerersatz und Funktionen fehlen auf dem Server-Weg. Client: `AddNetPlacement` (nur Speicher, `~net_`-Schlüssel, `NetBuildsOnly`). Lokale Platzierungen werden im Mehrspieler nicht neu gestempelt (LB:707).

---

## 15. Native Orte des Spiels

Die nativen Siedlungen und Dungeons erzeugt das Spiel selbst innerhalb von `generateBiomeContent`, VOR `Hook_SunCall`. Der Mod ändert nur, ob sie existieren.

1. Ortsformel: nicht im Mod. Das Spiel legt je Region (16384 Blöcke = 64 x 64 Zonen) bis 64 Ortseinträge an: `Region + 0x14018 + i*0x68` mit Typ `+0x18` (`1` Dorf, `2`..`15` Dungeon-/Ruinenarten, `10` Portal, `14` großer Dungeon), Position `+0x00/+0x08` (int64, >>16), Biomkennung `+0x20`. Daneben je Zone ein Datensatz `Region + 0x18 + idx*0x10`: `1` Stadtviertel, `3` Zone eines großen Dungeons, `4` Portal (BM:454, :473 ff.). Offline-Rechnung: `SeedScout::region_site*` (Seed-Rechner).
2. Eingriff des Mods: `Hook_Region` (BM:581), nach jeder neuen Region `ApplySites` (BM:515): `SiteAllowed(world, sr, kind)` (BM:494):
   ```cpp
   Dom d = DominantRaw(world, sr.x, sr.y);
   if (!d.id || d.w < 0.5) return true;
   const HookDef& h = hs->d[d.id-1];  if (!h.used || !h.enabled) return true;
   if (InPlain(h.plainOn, h.plainRadius, h.plainRim, d, sr.x, sr.y, 160.0f)) return false;     // freie Ebene
   return (h.siteMask & (1u << kind)) != 0;
   ```
   Verbotene Einträge werden auf Typ 0 gesetzt (`WriteSiteRaw`), der Originaltyp bleibt in `g_siteOrig`. Dasselbe für die Zonen-Datensätze (Typen 1, 3, 4 -> Ortsarten 1, 14, 10 über `RecordToSiteKind`, Mitte der Zone als Ortslage). `RefilterAll` (BM:573, Spielthread) filtert bestehende Regionen nach, wenn Biome geändert werden.
3. Ausdehnung: das Spiel entscheidet. Für die Mod-Bauwerke gilt der Sperrabstand `NearSite`: `90 + half` Blöcke um jeden Ortspunkt der eigenen Region, und `zoneBlocked`, wenn die Zone einen Datensatz `!= 0` trägt.
4. Gelände: nicht Sache des Mods.
5. Stempeln: nicht vom Mod. Der Mod zeichnet native Orte nur in F9 (`Tracking::T_NATIVE_*`).
6. Beide: `Hook_Region` und `Hook_Cell` sind in beiden Prozessen installiert (BM:2698 ff.). Schalter: Biom `siteMask`, `enabled`, `plainOn`.

Reihenfolgerisiko: Die Entscheidung in `SiteAllowed` hängt von `DominantRaw` ab. Fehlt eine der 3x3 Zellen im Gitter, liefert `DominantRaw` `{0,0}`, und der Ort bleibt erlaubt. Ob diese Zellen bei `Hook_Region` immer schon angelegt sind, wurde nicht geprüft. Wird ein Biom nach der Regionserzeugung angelegt oder geändert, greift erst `RefilterAll`.

---

## 16. Showcase (Testwelt "0033", Showcase.cpp)

1. Ortsformel: Platz = Zone. `IsShowcase`: `World+0x800164 == 33` (Spielersamen, Showcase.cpp:31). `SlotOf(zx, zy)`: `col = zx - (32800 - 2)`, `row = zy - (32800 + 1)`, gültig `0 <= col < 5` und `row >= 0`, `k = row * 5 + col`. Slot `k` des Katalogs `Slots()` (große Bauten allein, kleine zu viert). Titeltafel in Zone (32800, 32800). Katalog dynamisch aus Dateien (`Strukturen\Stadt\*.cub`, `Tempel_*.cub`, `Dungeons::Names()`, `Bergdorf::ModelAt` ...), die Plätze verschieben sich mit dem Dateistand.
2. Ausdehnung: große Bauten Mitte `(X0+128, Y0+132)`, kleine Viertel `(64,76), (192,76), (64,200), (192,200)`. Alles in der Zone. Titanen als Voxel über `Aether::ShowcaseTitan`.
3. Gelände: Zone wird komplett flach geschrieben (`WriteFlat`, Gras auf Höhe 40, Wege an den Rändern). Keine Prüfung.
4. Ausschlüsse: keine. `ZonePlaceAll` läuft in der Showcase-Welt nicht.
5. Stempeln: `StampInPlace` (Kultur je Eintrag), `Dungeons::PlaceInZone`, `Bergdorf::StampForced`, `Aether::StampPortal`, Namensschild aus Blöcken plus zwei Laternen (`City::PushObject 0x32`).
6. Beide (im Hook, daher auch im Server). Gebunden an Seed 33.

---

## 17. Querschnitt Zonenübergriff (ZoneSplit.cpp)

* Nutzer: nur `ZoneModelsPlace` für Baum- und Blumenmodelle (BM:1746), wenn `g_splitOn` und das Rechteck die Zonengrenze kreuzt (`ZoneSplit::Crosses`).
* `ZoneSplit::Place(zone, zx, zy, s, ox, oy, z, rot, fundament, culture, id)` (ZoneSplit.cpp:49): dreht das Bauwerk in Weltlage (`Rotate`), schneidet für jede berührte Zone das Stück aus (`Cut`), setzt das Stück der laufenden Zone sofort (`StampInPlace`) und merkt alle anderen in `g_parts[Zone]` vor (nur beim ersten Anmelden dieser `id`, `g_known`).
* `ZoneSplit::OnZone(zone, zx, zy)` (ZoneSplit.cpp:69, erster Schritt von `ZonePlaceAll`): setzt vorgemerkte Stücke der gerade erzeugten Zone (pro Zonenzeiger einmal).
* `ZoneSplit::Tick` (nur `Spieltakt.cpp:130`, also nur Client, Spielthread): setzt Stücke für bereits geladene Nachbarzonen nach (höchstens 4 je Durchgang, alle 500 ms) und vermascht neu.
* Alles nur im Speicher (`g_parts`, `g_known`), nichts persistent.
* Die Stücke der Nachbarzonen stehen nicht in deren `pl`: Die Nachbarzone kennt den Baumrand nicht und kann dort Bauten stellen.
* Keine Nachbarzonenprüfung des Geländes: Höhe `z` wird nur aus Punkten der eigenen Zone gemessen (BM:1738).

---

## 18. Biom-Dungeons und Minen (Spielthread, nicht in der Bauwerksliste, aber Bauwerke)

Diese zwei Arten stehen im Auftrag nicht, sind aber Platzierungen:

* `BM::PlaceZoneDungeon` (BM:2242): `ddef.dungeonChance` (Vorgabe 6 %). Ort: `Hash(zx, zy, seed, 0xD1u) % 100 >= chance -> nein`; Plan `MakeDungeon(ddef, Hash(zx, zy, seed, 0xD2u))`; Ecke `ox = x0 + 8 + hp % max(1, 240 - W)`, `oy = y0 + 8 + (hp >> 12) % max(1, 240 - D)` mit `hp = Hash(zx, zy, seed, 0xD3u)`. Voraussetzungen: Biom am Zonenmittelpunkt mit `w >= 0.75`, keine "Stadtzone" (`LabObjectCount > 12` = native Siedlung), keine Bergdorf-Rasterzone in der 3x3-Umgebung (`IsVillageSiteZone`), Oberfläche an allen Rasterpunkten (alle 4 Blöcke) fest, `zmax - zmin <= 24`, nicht in der Ebene. Kein `Conflicts`, kein `NearSite`, kein `FootprintClear`, kein `pl`.
* `BM::PlanZoneMines` (BM:2284): Stollen und Schächte per `World::SetBlock` (Luft und Holz), keine Prüfung gegen andere Bauwerke.
* Beides läuft in `StepZone` (BM:2344) auf dem Spielthread, nach Nähe zum Spieler (Zonenmitte höchstens 320 Blöcke, Zone samt 8 Nachbarn geladen, Auftragswarteschlange `g_queue`), mit Weltsperre (`StampLocked`). Nur Client.

---

## 19. Tabellarische Übersicht (Kurzform)

| Bauwerk | Entscheidung | Raster / Samen | Ausdehnung | Prüfung nach Ortswahl | Vorrang gegenüber `pl` | Client | Server |
|---|---|---|---|---|---|---|---|
| Elfen-/Zwergenstadt | Zellmitte der Biomzelle, `ResolveKind` | `Hash(cx,cy,7,seed)&1` (nur RANDOM) | Kreis 150+ | nur `zg` Messung | höchster, weicht niemandem | ja | ja |
| Spawn-Tempel | Weltspawn + (0, 36) | kein Hash | Modell | 5x5, >= 5 Landpunkte | steht zuerst in `pl` | ja | ja |
| Bergdorf | Raster 44, Jitter ±2 | `ZoneHash` | Kreis 126, 1 Zone | Ozean, Stadt, native Inhalte, Wasser | verdrängt `pl`-Arten per `zoneBlocked` (nur Client) | ja | ja (ohne 3x3-Sperre) |
| Runensteine | Spielerliste je Welt | Datei | 1 Objekt | keine | keiner | ja | ja |
| Kleine Tempel | Raster 3 x 3 Zonen, 30 % | `Hash(gx,gy,0x7E3B1E5,seed)` | Modell (~64) | 3x3, dz <= 6, Footprint, Art | nach Spawn-Tempel | ja | ja |
| Aether-Portal | Raster 8 x 8 Zonen, 40 % | `Hash(gx,gy,0xAE7B0E1,seed)` | 8 x 5 | 3x3, dz <= 1, Footprint | nach Tempeln | nur Einzelspieler | nein |
| Dungeon-Baukasten | je Definition `share` %, 10/40 Versuche | `Hash(zx,zy,seed,salt)` | bis 248 | Gebiet, Grund, `uneven`, Footprint | nach Portal | ja | ja |
| Zonenmodelle | `density` Versuche je Zone | `Hash(zx,zy,ti,seed^salt)` | Modell | Biom, Boden, Steigung, `uneven` | nach Dungeons, Reihenfolge Dungeon, Baum, Blume, Sammelbar | ja | ja |
| Hangbäume | 200 Versuche, `slopeTrees` | `Hash(zx,zy,ti,seed^0x7B16)` | Modell | Steigung 0.2..1.4, Schneegrenze | nach Modellen | ja | ja |
| Biompflanzen | 300 Versuche, `plantDensity` | `Hash(zx,zy,i,seed^0x9A17)` | Modell | Boden | zuletzt | ja | ja |
| Titanen / Statuen | Inselraster | `H(seed,gx,gy,0xC311)` | Plattform 100 | keine | nur Himmelswelt | Einzelspieler | nein |
| LAB-Platzierungen | Spielerliste | Datei | Quader | keine | überschreibt alles | ja | über LabNet |
| Showcase | Zone = Platz | `Seed 33` | Zone | keine | eigene Welt | ja | ja |
| Native Orte | Spiel | Spiel | Spiel | nur Abschaltung | Eingabe für `NearSite` | ja | ja |

---

## 20. Zusammenfassung

### 20.1 Heute implizite Vorrangreihenfolge (wer weicht wem)

Aus der festen Aufrufreihenfolge in `ZonePlaceAll` und den Prüfungen in den Bauwerken folgt (oben = höchster Vorrang):

1. Aether-Welt und Showcase-Welt: alleiniger Besitzer ihrer Zonen.
2. Native Orte des Spiels: stehen schon in der Zone. Der Mod kann sie nur über Biom-Einstellungen entfernen (`ApplySites`). Alle Mod-Bauwerke der `pl`-Gruppe weichen ihnen (`NearSite` 90 + half, `zoneBlocked`, teils `FootprintClear`). Stadt und Bergdorf prüfen nicht gegen `NearSite` (Bergdorf nur gegen "native Inhalte der Zone").
3. `ZoneSplit::OnZone`: Stücke aus Nachbarzonen werden ohne Prüfung gesetzt.
4. Stadt: ungeprüft, weicht nichts. Verdrängt jedes spätere Bauwerk in Zonen mit Auftrag (Tempel, Portal, Dungeon, Bergdorf), Zonenmodelle/Bäume/Pflanzen nur indirekt.
5. Bergdorf: weicht Stadt, nativen Inhalten der Zone, Ozean, Wasser. Verdrängt per `zoneBlocked` alle `pl`-Arten in 3 x 3 Zonen (nur Client).
6. Runensteine: ungeprüft, kommen immer.
7. Spawn-Tempel: weicht nur der Stadt. Nicht gegen `zoneBlocked`, `NearSite`, Footprint.
8. Kleine Tempel: weichen allem Vorigen (Stadt, `zoneBlocked`, Spawn-Tempel, native Orte, Bebauung).
9. Aether-Portal: weicht allem Vorigen inklusive Tempeln.
10. Dungeon-Baukasten: weicht allem Vorigen inklusive Portal.
11. Zonenmodelle (Dungeon, Baum, Blume, Sammelbar): weichen `pl` und `NearSite`, nicht der Bebauung (kein Footprint).
12. Hangbäume: weichen `pl`, `NearSite`.
13. Biompflanzen: weichen `pl`, `NearSite`.
14. Nachläufer auf dem Spielthread: Biom-Dungeons und Minen (ohne Konfliktprüfung), LAB-Platzierungen (überschreiben alles, auch spätere Zonenmodelle), nachgesetzte ZoneSplit-Stücke.

Es gibt keine zentrale Liste. Die Reihenfolge der Aufrufe ersetzt die Vorrangliste, und je Bauwerksart gelten andere Prüfungen (Abschnitt 1.3).

### 20.2 Stellen mit nicht-deterministischem oder reihenfolgeabhängigem Verhalten

1. Stadt-Bodenhöhe `zg` (City.cpp:2265): die zuerst erzeugte Zone mit Messwert legt die Höhe der ganzen Stadt fest. Eine Zone, die vor dem ersten Messwert dran ist, wird übersprungen (`c_noGround`) und nie nachgeholt.
2. `ZoneSplit`: Nachbarstücke werden nur im Client und nur nachträglich gesetzt (`Tick`); im Server nie (`Tick` nur im Spieltakt, `Spieltakt.cpp:130`), bereits geladene Nachbarzonen bleiben dort ohne Stück, bis sie neu erzeugt werden. Außerdem kennen die Nachbarzonen die Stücke nicht in ihrem `pl`.
3. `ReadZoneBlock`: im Server wird die 3x3-Bergdorfsperre nicht angewandt (`GetGameController()` = null). Client und Server entscheiden dort verschieden über kleine Tempel, Portale, Dungeons, Modelle, Hangbäume, Pflanzen in den 8 Nachbarzonen eines Bergdorfpunkts.
4. `ReadZoneBlock`: native Orte der Nachbarregion werden nie gesehen (Regionsrand), und die Sperre durch das Bergdorf gilt für den rohen Rasterpunkt, auch wenn dort kein Dorf entsteht (Biomfilter, Ozean, Wasser, native Inhalte).
5. Zellgitter lazy: `DominantRaw` und `CellPtrRaw` liefern bei nicht angelegten Zellen "kein Biom". Das betrifft `CitySites`, `VillageFilterFn`, alle Biomabfragen und `SiteAllowed`. Es hat sich dadurch in der Praxis wohl nicht gezeigt, ist aber nicht abgesichert.
6. Native Orte filtern: `ApplySites` läuft bei Regionserzeugung bzw. `RefilterAll`. Reihenfolge Biom laden zu Region anlegen bestimmt, welche Orte bleiben.
7. Biom-Dungeons und Minen: nach Spielernähe, Zonen-Warteschlange (`g_queue`, maximal 512, entfernt bei > 1600 Blöcken), ohne Konfliktprüfung. Das Ergebnis hängt davon ab, ob und wann der Spieler hinkommt.
8. LAB-Platzierungen (Client): im nächsten Bild nach der Zone, überschreiben beliebig, danach können Mod-Stücke (`ZoneSplit::Tick`) darüber liegen. Server: Verzögerung 3 s und Beschränkung auf 2 Stempel je Sekunde.
9. Dateiabhängige Eingaben (nicht reihenfolge-, aber umgebungsabhängig, Server und Client müssen identische Dateien haben): Temple-Modelle (`nV`, Größe von `vPre` gehen in die Ortsformel), Zonenmodelle (Größe in `ox, oy`), Dungeon-Definitionen (Listenreihenfolge aus `FindFirstFile`, "erster Treffer gewinnt"), Stadtmodelle (`g_m`, Baumsätze des Bioms), Showcase-Katalog.
10. Biom-IDs hängen an der Dateireihenfolge der `.biom`-Dateien (native zuerst, sonst alphabetisch, BiomeGen.cpp:377); Salze hängen am Dateinamen. Umbenennen verschiebt Biome und Orte. Das ist beabsichtigt dokumentiert (BM:1083).
11. Hash-Eingaben mit nicht stabilem Wert: `City::PlanKey` enthält den Radius (`(int)s.radius`); `g_plans` ist Sitzungsspeicher. Ändert sich eine Biom-Einstellung (cityRadius), entsteht ein zweiter Plan für dieselbe Stadt, `g_orders` enthält dann zwei Pläne.
12. `Placed`-Einträge der Zone stehen nur im Speicher der laufenden Zonenerzeugung. Zwei Zonen, die gleichzeitig in zwei Threads erzeugt werden, teilen sich keine Konfliktdaten (richtig so), `City::g_orders`/`g_plans` sind dagegen mit `Cw::Sperre` geschützt.

### 20.3 Client gegenüber Server (nicht gleich)

* Gleich: der Hook `Hook_SunCall` und `ZonePlaceAll` (Stadt, Bergdorf, Runensteine, Spawn-Tempel, kleine Tempel, Dungeons, Zonenmodelle, Hangbäume, Pflanzen, Showcase).
* Nur Client: Aether-Portale (`PortalParams`), Himmelswelt, LAB-Neustempeln (`LabMod`), `ZoneSplit::Tick`, Biom-Dungeons/Minen, 3x3-Bergdorfsperre, Sprites kleiner Pflanzen, Stadt-Bewohner außerhalb Mehrspieler.
* Nur Server: `LabNet::ServerTick`, `City::ServerStoryTick`, `Wildlife::ServerTick`.

### 20.4 Persistenz und Hilfsdateien

Dauerhaft: `AdventureMod_runensteine_<Seed>.txt`, `AdventureMod_tempel_<Seed>.txt` (Funde), `AdventureMod_orte_<Seed>.txt` (Tracking), `Strukturen\platzierungen_<Seed>.txt` (LAB), Serverdatei der LAB-Bauten, `aether.cfg`, `dungeon.txt`, `.biom`, `.zmod`. Alle 15-Bit-Seeds, nicht Welt-Namen (Kollisionsrisiko bei gleichem 15-Bit-Wert).

### 20.5 Folgerungen für Cw::Bau (nur Beobachtungen, keine Umsetzung)

1. Eine Liste je Zone wie `pl` existiert schon, aber sie ist nur eine Teilmenge der Bauwerke (Stadt, Bergdorf, Runensteine, Split-Stücke, Spielthread-Nachläufer fehlen). Eine neue Belegungsprüfung muss dafür deterministische Ersatzprüfungen liefern (zum Beispiel `City::ZonePlans` für Städte, `IsVillageSiteZone` für Bergdorf), weil `pl` nur während der Erzeugung der einen Zone lebt.
2. Bitgenau nachzubauen sind die Ortsformeln (Abschnitte 2 bis 13), die genaue Reihenfolge der Zahlenparameter in den Hash-Aufrufen und die Hash-Familie je Modul (Abschnitt 1.2). Prüfungen nach der Ortswahl sind zonenlokal (Ausnahmen: `zg`, ZoneSplit) und brauchen keine Nachbarzonendaten.
3. Entscheidend für "Vorrang": heute entscheidet allein die Aufrufreihenfolge (Abschnitt 0). Wird sie verändert, verändern sich Ergebnisse, sobald zwei Bauwerke in einer Zone konkurrieren.
4. Prüfen vor dem Umbau: (a) `ReadZoneBlock` auf dem Server (3x3-Sperre fehlt), (b) Lücke an Regionsrändern bei `sites`, (c) `zg` der Stadt, (d) die Zellgitter-Annahme in `DominantRaw`, (e) ob Dateistände von Client und Server übereinstimmen.
