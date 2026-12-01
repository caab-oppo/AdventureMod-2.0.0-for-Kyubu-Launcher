# Mehrfach-Herstellen (Serie): Bedienung, Ursachenanalyse der Taste, Protokollzeilen

> **Stand 2.1.0:** Die Serie läuft nur noch an den großen Stationen (Große Säge, Esse, Webeinheit, Braueinheit): Herstellen startet dort fortlaufend Durchgänge zu je 5 Stück, `Entf` oder Weggehen beendet sie, ohne Text im Spiel. An den normalen Stationen sind Umschalt + Herstellen, Strg+Umschalt+H, `/serie` und die Hinweiszeile abgeschaltet (Schalter `kNormaleSerie` in `AdventureMod/05_Spiel/BatchActions.cpp`). Die folgende Beschreibung gilt für den abgeschalteten Teil.

Stand 2026-12-01. Code: `AdventureMod/05_Spiel/BatchActions.cpp/.h`, Takt: `AdventureMod/01_Kern/Spieltakt.cpp`, SDK: `Cw::Befehle` (Chatbefehle, Tastenhörer), `Cw::Anzeige` (Hinweiszeile).

## 1. Wie wird bedient?

1. Umschalt halten und im Herstellfenster die native Herstelltaste drücken: Die native Runde startet wie immer, danach übernimmt die Serie sie als erste Runde und stellt so viele Runden her, wie Zutaten und Tragegrenze erlauben (50, mit UnlimitedItemStacks 999). Erkannt wird der Übergang des Fortschritts (GC+0x1000E78) von -1 auf 0 im Spieltakt, solange Umschalt gehalten wird oder höchstens 150 ms vorher gehalten wurde.
2. Strg+Umschalt+H startet dieselbe Serie ohne Mausklick; läuft eine Serie, bricht die Taste sie ab.
3. Chat: `/serie [n]` (Aliase `/batch`, `/herstellen`), `/serie stop`.
4. Unten Mitte steht, solange das Herstellfenster offen ist, die Hinweiszeile (Cw::Anzeige, Ecke `UntenMitte`, 12 px, 96 px über dem Rand). Während einer Serie steht darüber der Stand "Serie 12/50 (+14 Stueck)". Am Ende kommt die Abschlussmeldung im Chat ("n von m Runden hergestellt ...").
5. Mehrspieler wie Einzelspieler (Regel 14): Es gibt keine Abfrage des Netzzustands (Begründung im Kommentar von BatchActions.cpp). Nicht im Mehrspieler getestet.

## 2. Welche Protokollzeilen zeigen, ob etwas ankommt?

| Zeile | Bedeutung |
|---|---|
| `[Serie] Chatbefehle ... angemeldet` | Befehlsverteiler steht |
| `[Serie] Tastenhoerer Strg+Umschalt+H (WM_KEYDOWN) angemeldet` | Hook auf handleKeyDown steht |
| `[Serie] Takt laeuft (Spieler vorhanden) ...` | `BatchActions::Frame` wird im Spieltakt gerufen (einmal) |
| `[Serie] Herstellfenster geoeffnet / geschlossen (... Fokus-Widget ..., Chatzeile ..., Fortschritt ...)` | Fensterwechsel, mit Fokus-Widget (muss 0 sein) und Chatzustand |
| `[Serie] Taste erkannt: Strg+Umschalt+H (Tastaturabfrage im Spieltakt / Fensternachricht WM_KEYDOWN ...)` | Taste angekommen, auf welchem Weg |
| `[Serie] Umschalt + Herstellen erkannt ...` | Übergang -1 -> 0 bei gehaltener Umschalttaste |
| `[Serie] Start ...`, `Runde n von m fertig ...`, `n von m Runden hergestellt ...` | Ablauf |

Fehlt nach dem Öffnen des Herstellfensters `Herstellfenster geoeffnet`, wird der Takt nicht gerufen (kyubu render.overlay). Fehlt nach Strg+Umschalt+H jede Zeile `Taste erkannt`, kommt weder die Abfrage noch die Fensternachricht an (dann ist die Taste vom System oder von einem anderen Programm belegt).

## 3. Ursachenanalyse: Warum kam die Taste nicht an?

Geprüft am Code und an `Cube.exe` (Disassembly, 2026-12-01). Ein einzelner Defekt, der die Taste sicher verhindert, wurde NICHT gefunden. Gesichert ist:

1. Der Spieltakt hängt nicht am Herstellfenster. `Spieltakt()` läuft je Bild (kyubu `render.overlay`) und braucht nur `gc && gc->local_player`. Das Herstellfenster (GC+0x800AD4) gehört nicht zu den fünf Menübildschirmen (GC+0x800880/890/888/894/88C), die `NativeUi::PlayRaw` und `handleKeyDown` (0x47E1EA..0x47E270) prüfen.
2. `GetAsyncKeyState` ist unabhängig von DirectInput. Das Spiel legt die Tastatur mit `SetCooperativeLevel(hwnd, 0xA)` an (0x4C8EB9..0x4C8EC4: nicht exklusiv, Hintergrund), liest sie mit `GetDeviceState` (0x4C91E9) und nimmt sie damit weder dem System noch anderen Abfragen weg.
3. Der Fokus: `KeyAny` prüft nur, dass das Vordergrundfenster zum Prozess gehört, das LAB-Fenster nicht vorne ist und kein Eingabefenster (`NativeUi::Typing`) offen ist. Das gilt im Herstellfenster genauso wie für F9 und F10.
4. Fokus-Widget: `Key()` (mit `PlayInput`) würde im Herstellfenster nur ausfallen, wenn Engine+0xCC gesetzt ist. Gesetzt wird es ausschließlich von Textfeldern (`Engine::setFocus` 0x659DF0, nur zwei Aufrufer: 0x6380EE räumt es bei Enter, 0x63846F setzt es beim Mausklick auf ein Textfeld). Das Herstellfenster hat nach dem Code kein Textfeld. Die Serie nimmt ohnehin `KeyAny`, nicht `Key`.
5. Chatzeile: `ChatOffen` liest ChatWidget+0x180 (GC+0x800A14), das Byte wird nur von Enter gesetzt (0x47E710) und beim Absenden gelöscht. Bei offenem Herstellfenster ist es nicht von selbst wahr. Chatten geht bei offenem Herstellfenster: `handleKeyDown` bricht nur bei einem der fünf Menübildschirme oder gesetztem Fokus-Widget ab (0x47E1FC..0x47E283), Enter öffnet die Zeile sonst (0x47E708..0x47E717).
6. Der Chatbefehl braucht nur Enter bei offener Zeile; er wird im Hook auf `handleKeyDown` vor allen Prüfungen des Spiels gefragt.

Folgerung: Im Protokoll fehlte jede `[Serie]`-Zeile, weil weder Befehl noch Taste je eine Serie anforderten (jede Ablehnung wird protokolliert). Wahrscheinlich wurde im Herstellfenster etwas anderes erwartet (sichtbare Bedienung, "50 auf einmal"); die Taste allein war unsichtbar. Möglich, aber ohne Spielprotokoll nicht zu belegen: ein Programm oder System, das Strg+Umschalt+H belegt (Tastaturlayout-Umschaltung Strg+Umschalt, Aufnahme- oder Overlay-Software), oder das LAB-Fenster vorn. Deshalb:

* zweiter, von `GetAsyncKeyState` unabhängiger Weg (Tastenhörer im Hook auf `handleKeyDown`, `Cw::Befehle::MeldeTaste`), der WM_KEYDOWN des Spiels sieht, auch bei offenem Herstellfenster, Menüs und Fokus-Widget;
* jede erkannte Taste steht im Protokoll, ebenso Takt, Fensterwechsel (mit Fokus-Widget und Chatzustand) und Umschalt-Start;
* sichtbare Bedienung im Fenster (Hinweiszeile, Umschalt + Herstellen).

## 4. Offene Punkte

1. Die Position der Hinweiszeile (96 px über dem unteren Rand, zentriert) ist nicht im Spiel gesehen; sie kann die Schnellleiste berühren. Wert `Stil::rand` in `BatchActions::Hinweis`.
2. Umschalt + Herstellen: Das Spiel startet beim Drücken schon die native Runde; die Serie übernimmt sie. Hält der Spieler die native Taste weiter, startet das Spiel die nächsten Runden selbst; die Serie erkennt Runden dann über den Bestand und übernimmt sie.
3. Mehrspieler nicht im Spiel getestet.

## Große Stationen (2026-12-01)

In den Höfen der drei Werkhöfe der Zwergenstadt stehen vier große Stationen aus `Cw::Grossstationen`: die Esse bei der Schmiede, die Große Säge beim Sägewerk sowie die Webeinheit und die Braueinheit bei der Weberei. Jede enthält eine native Station (Ofen, Säge, Webstuhl, Lagerfeuer), die wie gewohnt mit [R] geöffnet wird. Nachdem dort einmal hergestellt wurde, arbeitet `BatchActions` in Stapeln zu je fünf Runden weiter. Die Runden eines Stapels laufen in wenigen Bildern durch, zwischen zwei Stapeln liegt eine Sekunde. Beendet wird die Serie mit [Entf], durch Schließen des Fensters, durch Weggehen (mehr als 9 Blöcke) oder wenn Zutaten oder Tragegrenze erreicht sind. Nach [Entf] startet sie erst nach erneutem Öffnen wieder.
