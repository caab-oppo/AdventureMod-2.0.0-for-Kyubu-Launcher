#!/usr/bin/env python3
"""Packt oder entpackt den Inhaltsordner (assets/strukturen) fuer das Repository.

Damit das Repository unter den Grenzen des Katalogs bleibt (Dateizahl, Groesse), liegt der Inhalt gepackt vor.
Der Mod liest beide Formen (src/09_Lab/LabStructure.cpp, LoadCub):
  * .cub mit Kopf "CUBZ": int32 sx, sy, sz, dann Laeufe aus uint16 Anzahl und 3 Byte Farbe (sonst roh wie bisher).
  * Sammeldatei <Ordner>.pak ("CWPK", Version 1) fuer die .cub-Dateien eines Ordners, z. B. Mobs/Teile.pak.
    Aufbau: "CWPK", uint32 Anzahl, je Eintrag uint16 Namenslaenge, Name (relativ, mit '\\'), uint32 Versatz,
    uint32 Laenge; danach die Dateien. Lose Dateien haben im Spiel Vorrang.

Ausserdem schreibt "packen" die Liste _inhalt.txt (je Zeile "<Groesse> <CRC32> <Pfad>"). Ist der Mod als .zip in
mods/ installiert, packt er den Inhalt anhand dieser Liste in seinen Datenordner aus (src/Cw/Kern.cpp, InhaltOrdner).

Aufruf:
  strukturen_packen.py packen   <ordner>   .cub verdichten, Mobs/Teile in Mobs/Teile.pak sammeln, Liste schreiben
  strukturen_packen.py entpacken <ordner>  Sammeldateien aufloesen, .cub wieder roh (zum Bearbeiten im LAB)
  strukturen_packen.py liste    <ordner>   nur die Liste _inhalt.txt neu schreiben
"""
import os, struct, sys, zlib

SAMMELN = ["Mobs/Teile"]          # Ordner, deren .cub in <Ordner>.pak gesammelt werden


def verdichten(roh):
    if roh[:4] == b"CUBZ" or len(roh) < 12:
        return roh
    sx, sy, sz = struct.unpack("<3i", roh[:12])
    n = sx * sy * sz
    daten = roh[12:12 + 3 * n]
    if len(daten) != 3 * n:
        return roh
    teile = [b"CUBZ", roh[:12]]
    i = 0
    while i < n:
        farbe = daten[3 * i:3 * i + 3]
        j = i + 1
        while j < n and j - i < 65535 and daten[3 * j:3 * j + 3] == farbe:
            j += 1
        teile.append(struct.pack("<H", j - i) + farbe)
        i = j
    neu = b"".join(teile)
    return neu if len(neu) < len(roh) else roh


def entdichten(daten):
    if daten[:4] != b"CUBZ":
        return daten
    sx, sy, sz = struct.unpack("<3i", daten[4:16])
    n = sx * sy * sz
    aus = bytearray()
    pos = 16
    while pos + 5 <= len(daten) and len(aus) < 3 * n:
        anzahl = struct.unpack("<H", daten[pos:pos + 2])[0]
        aus += daten[pos + 2:pos + 5] * anzahl
        pos += 5
    return struct.pack("<3i", sx, sy, sz) + bytes(aus[:3 * n])


def packen(wurzel):
    vorher = nachher = 0
    for ordner, _, dateien in os.walk(wurzel):
        for d in dateien:
            if d.lower().endswith(".cub"):
                p = os.path.join(ordner, d)
                roh = open(p, "rb").read()
                neu = verdichten(roh)
                vorher += len(roh); nachher += len(neu)
                if neu is not roh:
                    open(p, "wb").write(neu)
    for rel in SAMMELN:
        quelle = os.path.join(wurzel, *rel.split("/"))
        if not os.path.isdir(quelle):
            continue
        eintraege = []
        for ordner, _, dateien in os.walk(quelle):
            for d in sorted(dateien):
                if d.lower().endswith(".cub"):
                    p = os.path.join(ordner, d)
                    name = os.path.relpath(p, quelle).replace("/", "\\")
                    eintraege.append((name, open(p, "rb").read(), p))
        if not eintraege:
            continue
        kopf = b"CWPK" + struct.pack("<I", len(eintraege))
        laenge_kopf = len(kopf) + sum(2 + len(n.encode("utf-8")) + 8 for n, _, _ in eintraege)
        index, versatz = [], laenge_kopf
        for name, daten, _ in eintraege:
            nb = name.encode("utf-8")
            index.append(struct.pack("<H", len(nb)) + nb + struct.pack("<II", versatz, len(daten)))
            versatz += len(daten)
        with open(quelle + ".pak", "wb") as f:
            f.write(kopf + b"".join(index) + b"".join(d for _, d, _ in eintraege))
        for _, _, p in eintraege:
            os.remove(p)
        for ordner, unter, dateien in sorted(os.walk(quelle), key=lambda t: -len(t[0])):
            if not os.listdir(ordner):
                os.rmdir(ordner)
        print(f"{rel}.pak: {len(eintraege)} Dateien")
    print(f".cub: {vorher / 1048576:.1f} MiB -> {nachher / 1048576:.1f} MiB")
    liste(wurzel)


def liste(wurzel):
    zeilen = []
    for ordner, _, dateien in os.walk(wurzel):
        for d in dateien:
            p = os.path.join(ordner, d)
            rel = os.path.relpath(p, wurzel).replace(os.sep, "/")
            if rel == "_inhalt.txt":
                continue
            daten = open(p, "rb").read()
            zeilen.append(f"{len(daten)} {zlib.crc32(daten) & 0xFFFFFFFF:08x} {rel}")
    zeilen.sort(key=lambda z: z.split(" ", 2)[2])
    with open(os.path.join(wurzel, "_inhalt.txt"), "w", newline="\n") as f:
        f.write("\n".join(zeilen) + "\n")
    print(f"_inhalt.txt: {len(zeilen)} Dateien")


def entpacken(wurzel):
    for ordner, _, dateien in os.walk(wurzel):
        for d in dateien:
            p = os.path.join(ordner, d)
            if d.lower().endswith(".pak"):
                daten = open(p, "rb").read()
                if daten[:4] != b"CWPK":
                    continue
                anzahl = struct.unpack("<I", daten[4:8])[0]
                pos, ziel = 8, p[:-4]
                for _ in range(anzahl):
                    l = struct.unpack("<H", daten[pos:pos + 2])[0]; pos += 2
                    name = daten[pos:pos + l].decode("utf-8"); pos += l
                    versatz, laenge = struct.unpack("<II", daten[pos:pos + 8]); pos += 8
                    aus = os.path.join(ziel, *name.split("\\"))
                    os.makedirs(os.path.dirname(aus), exist_ok=True)
                    open(aus, "wb").write(entdichten(daten[versatz:versatz + laenge]))
                os.remove(p)
                print(f"{os.path.relpath(p, wurzel)}: {anzahl} Dateien entpackt")
    for ordner, _, dateien in os.walk(wurzel):
        for d in dateien:
            if d.lower().endswith(".cub"):
                p = os.path.join(ordner, d)
                daten = open(p, "rb").read()
                if daten[:4] == b"CUBZ":
                    open(p, "wb").write(entdichten(daten))


if __name__ == "__main__":
    if len(sys.argv) != 3 or sys.argv[1] not in ("packen", "entpacken", "liste"):
        print(__doc__); sys.exit(1)
    {"packen": packen, "entpacken": entpacken, "liste": liste}[sys.argv[1]](sys.argv[2])
