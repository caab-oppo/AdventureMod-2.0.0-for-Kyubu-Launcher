#!/usr/bin/env python3
"""Mechanische Umstellung alter AdventureMod-Quellen auf das AdventureSDK (Cw).
Aufruf: portiere.py <datei> [...]  (schreibt die Dateien neu)
Ersetzt nur eindeutige Muster; alles Weitere erledigt der Baustein selbst."""
import re, sys

ERSETZE = [
    # Absturzschutz
    (r'__try\b', 'CW_TRY'),
    (r'__except\s*\(\s*EXCEPTION_EXECUTE_HANDLER\s*\)', 'CW_EXCEPT'),
    # Adressen (Host)
    (r'\bHost::ReOff\b', 'Cw::AdrOff'), (r'\bHost::ReSrv\b', 'Cw::AdrSrv'), (r'\bHost::Re\b', 'Cw::Adr'),
    (r'\bHost::IsServer\b', 'Cw::IstServer'), (r'\bHost::Name\b', 'Cw::SeitenName'), (r'\bHost::Base\b', 'Cw::Basis'),
    (r'\bHost::Un\b', 'Cw::CubeAdr'), (r'\bHost::HostVa\b', 'Cw::HostAdr'), (r'\bHost::Has\b', 'Cw::HatAdr'),
    (r'\bHost::MappedCount\b', 'Cw::AdrTabelleBelegt'), (r'\bHost::TableSize\b', 'Cw::AdrTabelleGroesse'),
    # Hooks (Patch)
    (r'\bPatch::HookPtr\b', 'Cw::Hook::FunktionPtr'), (r'\bPatch::Hook\b', 'Cw::Hook::Funktion'),
    (r'\bPatch::(WritePtr|Write|VerifyPtr|Verify|Read|BytesPtr|Bytes|CallPtr|Call|JmpPtr|Jmp|VTable|Cave|Emit|Rel32|Report|Count|Get|Entry|ConflictCount|RemoveVa|Remove|K_[A-Z]+|S_[A-Z]+|F_[A-Z]+)\b', r'Cw::Hook::\1'),
    # Schalter, Ablage
    (r'\bModSwitches::', 'Cw::Schalter::'), (r'\bModDb::', 'Cw::Ablage::'),
    # Spiel-Hilfen
    (r'\bGame::ChatLine\b', 'Cw::Spiel::Chat'), (r'\bGame::PlayerLevel\b', 'Cw::Spiel::SpielerLevel'),
    (r'\bGame::GenerationSeedOfGc\b', 'Cw::Spiel::ErzeugungsSamenGc'), (r'\bGame::GenerationSeed\b', 'Cw::Spiel::ErzeugungsSamen'),
    (r'\bGame::UserSeed\b', 'Cw::Spiel::SpielerSamen'), (r'\bGame::kGcWorld\b', 'Cw::Spiel::kGcWorld'),
    (r'\bUtil::Trim\b', 'Cw::Trim'), (r'\bUtil::FloorDiv\b', 'Cw::FloorDiv'),
    # Takt (Framework, ServerCore)
    (r'\bAdventureFramework::IAdventureMod\b', 'Cw::Baustein'), (r'\bAdventureFramework::RegisterMod\b', 'Cw::Anmelden'),
    (r'\bAdventureFramework::GetTickTimings\b', 'Cw::Takt::Zeiten'), (r'\bAdventureFramework::CurrentModName\b', 'Cw::Takt::AktuellerBaustein'),
    (r'\bServerCore::OnTick\b', 'Cw::Takt::ImServerTakt'), (r'\bServerCore::World\b', 'Cw::Takt::ServerWelt'),
    (r'\bServerCore::WorldSeed\b', 'Cw::Takt::ServerSamen'), (r'\bServerCore::ForEachCreature\b', 'Cw::Takt::JedesWesen'),
    (r'\bServerCore::TickFn\b', 'Cw::Takt::ServerFn'), (r'\bServerCore::GateActive\b', 'Cw::Netz::Aktiv'),
    (r'\bServerCore::kProtocol\b', 'Cw::Netz::kProtokoll'), (r'\bServerCore::Status\b', 'Cw::Takt::ServerStatus'),
    # Netz
    (r'\bModNet::', 'Cw::Netz::'), (r'\bChatLineEnd\b', 'Cw::ChatZeilenEnde'),
    # Leistung (CrashLogger)
    (r'\bCrashLogger::PerfBeat\b', 'Cw::Leistung::Herzschlag'), (r'\bCrashLogger::PerfCount\b', 'Cw::Leistung::Zaehle'),
    (r'\bCrashLogger::PerfZoneGen\b', 'Cw::Leistung::ZonenErzeugung'), (r'\bCrashLogger::PerfZonePlace\b', 'Cw::Leistung::ZonenSetzen'),
    (r'\bCrashLogger::PerfPublishText\b', 'Cw::Leistung::Bericht'), (r'\bCrashLogger::QueryAddrSpace\b', 'Cw::Leistung::FrageAdressraum'),
    (r'\bCrashLogger::AddrSpace\b', 'Cw::Leistung::Adressraum'), (r'\bCrashLogger::ExeIsLargeAddressAware\b', 'Cw::Leistung::ExeHat4GB'),
    (r'\bCrashLogger::(BEAT_[A-Z]+|PC_[A-Z_]+)\b', r'Cw::Leistung::\1'),
    (r'\bCrashLogger::WriteLog\b', 'Cw::LogDatei'),
    # MSVC -> portabel
    (r'\b_snprintf\b', 'snprintf'),
    (r'#include\s*[<"]Windows\.h[>"]', '#include <windows.h>'),
]
ENTFERNE_INCLUDES = ['"Host.h"', '"Patch.h"', '"ModSwitches.h"', '"ModDb.h"', '"GameApi.h"', '"Util.h"', '"ChatLine.h"',
                     '"AdventureModFramework.h"', '"ServerCore.h"', '"ModNet.h"', '"CrashLogger.h"', '"cwsdk.h"',
                     '"framework.h"', '"CubeModRegistry.h"', '"MinHook.h"', '"../cwsdk/cwsdk.h"']

def sprintf_s(text):
    out = []; i = 0
    while True:
        j = text.find('sprintf_s(', i)
        if j < 0 or (j > 0 and (text[j-1].isalnum() or text[j-1] == '_')):
            if j < 0: out.append(text[i:]); break
            out.append(text[i:j+10]); i = j + 10; continue
        out.append(text[i:j]); k = j + 10; depth = 0; args = []; cur = ''; instr = False
        while k < len(text):
            c = text[k]
            if instr:
                cur += c
                if c == '\\': cur += text[k+1]; k += 2; continue
                if c == '"': instr = False
            elif c == '"': instr = True; cur += c
            elif c in '([{': depth += 1; cur += c
            elif c in ')]}':
                if depth == 0: args.append(cur); break
                depth -= 1; cur += c
            elif c == ',' and depth == 0: args.append(cur); cur = ''
            else: cur += c
            k += 1
        a0 = args[0].strip(); a1 = args[1].strip() if len(args) > 1 else ''
        if a1.startswith('"') or a1.startswith('L"'):
            out.append('snprintf(%s, sizeof(%s),%s)' % (args[0], a0, ','.join(args[1:])))
        else:
            out.append('snprintf(%s)' % ','.join(args))
        i = k + 1
    return ''.join(out)

def portiere(text):
    text = sprintf_s(text)
    for a, b in ERSETZE:
        text = re.sub(a, b, text)
    lines = text.split('\n'); out = []; first_inc = None
    for i, l in enumerate(lines):
        s = l.strip()
        if s.startswith('#include') and any(x in s for x in ENTFERNE_INCLUDES):
            if first_inc is None: first_inc = len(out); out.append('#include "Cw.h"')
            continue
        out.append(l)
    return '\n'.join(out)

if __name__ == '__main__':
    for p in sys.argv[1:]:
        t = open(p, encoding='latin-1').read()
        n = portiere(t)
        open(p, 'w', encoding='latin-1').write(n)
        print('umgestellt:', p)
