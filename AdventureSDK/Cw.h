#pragma once
// ============================================================================
// Cw.h -- das AdventureSDK: die EINE Funktionsbibliothek des AdventureMod.
//
// Jeder Baustein bindet nur diese Datei ein. Sie bringt:
//   Cw/Kern      Verbindung zu kyubu, Seite (Client/Server), Ordner, Protokoll
//   Cw/Seh       Absturzschutz CW_TRY / CW_EXCEPT (statt __try/__except)
//   Cw/Adresse   Spieladressen fuer Cube.exe und Server.exe (Cw::Adr)
//   Cw/Hook      Eingriffe in den Spielcode (ueber kyubu)
//   Cw/Takt      Bausteine, Bild-Takt, Zonenmeldung, Server-Takt
//   Cw/Netz      Mod-Kanal zwischen Server und Client
//   Cw/Ablage    Speicher (Save\AdventureMod.db, Charakterdaten)
//   Cw/Schalter  Ein/Aus-Schalter und Zahlenwerte
//   Cw/Spiel     Chat, Spielerlevel, Weltsamen, kleine Hilfen
//   Cw/Befehle   Chatbefehle: ein Verteiler fuer alle Befehle (Enter), Tab-Vervollstaendigung, Chatzeile lesen/setzen/schliessen
//   Cw/Leistung  Messwerte
//   Cw/Hilfen    Sperre, sichere Speicherzugriffe, Dateien, Spielerposition
//   Cw/Wesen     Wesen-Map einer Welt, Wesen per GUID, Position und Zustand eines Wesens
//   Cw/Handel    Haendlerkatalog schreiben, Haendler einrichten, native Waren
//   Cw/Welt      Zonen, Saeulen, Bloecke, Boden suchen, Weltsperren, Chunks neu vermaschen
//   Cw/Oberflaeche  Widget-Knoten des Spiels (plasma::Node): Position, Sichtbarkeit, Name, Kinder, Klon, Text
//   Cw/Anzeige   Textbloecke an einer Fensterecke und freie Texte (kyubu ui_widgets): z. B. F9-Anzeige unten rechts
//   Cw/Minimap   Eingriff in die Minimap-Zeichnung des Spiels: eigene Markierungen im selben Bild, mit der Projektion der Minimap
//   Cw/Symbole   Pixelsymbole in einer Reihe unter einem Teil der Spieleranzeige (z. B. Effekte unter dem Erfahrungsbalken)
//   Cw/Inventar  Inventar einer Kreatur: Seiten lesen, Gegenstand geben, Gegenstand erzeugen
//   Cw/Bauteile  Bauteile fuer prozedurale Gebaeude (Quader, Wand, Dach, Rad, Schornstein ...), reine Rechnung
//   Cw/Gewaesser kuenstliche Wasserlaeufe (Muehlbach, Teich) als Geometrie
//   Cw/Stationen native Handwerksstationen (Ofen, Amboss, Spinnrad, Webstuhl, Saege, Werkbank ...)
//   Cw/Grossstationen grosse Stationen (Grosse Saege, Esse, Webeinheit, Braueinheit) mit Serienherstellung in 5er-Stapeln
//   Spiel/       Typen des Spiels (cube::GameController, cube::Creature ...)
// Regel: Was mehr als ein Baustein vom Spiel braucht, gehoert hierher.
// ============================================================================
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Spiel/cwsdk.h"
#include "Cw/Seh.h"
#include "Cw/Kern.h"
#include "Cw/Adresse.h"
#include "Cw/Hook.h"
#include "Cw/Takt.h"
#include "Cw/Netz.h"
#include "Cw/Ablage.h"
#include "Cw/Schalter.h"
#include "Cw/Spiel.h"
#include "Cw/Befehle.h"
#include "Cw/Leistung.h"
#include "Cw/Hilfen.h"
#include "Cw/Wesen.h"
#include "Cw/Handel.h"
#include "Cw/Welt.h"
#include "Cw/Oberflaeche.h"
#include "Cw/Anzeige.h"
#include "Cw/Symbole.h"
#include "Cw/Minimap.h"
#include "Cw/Inventar.h"
#include "Cw/Schiffe.h"
#include "Cw/Bau.h"
#include "Cw/Bauteile.h"
#include "Cw/Gewaesser.h"
#include "Cw/Stationen.h"
#include "Cw/Grossstationen.h"
