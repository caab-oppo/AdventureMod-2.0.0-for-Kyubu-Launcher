import struct
import math
import random

def create_cub_file(filename, grid, width=128, depth=128, height=128):
    """Speichert das 3D-Grid als hochauflösende .cub Datei (128x128x128)."""
    with open(filename, 'wb') as f:
        f.write(struct.pack('<I', width))
        f.write(struct.pack('<I', depth))
        f.write(struct.pack('<I', height))
        for z in range(height):
            for y in range(depth):
                for x in range(width):
                    if (x, y, z) in grid:
                        r, g, b = grid[(x, y, z)]
                        f.write(struct.pack('<BBB', r, g, b))
                    else:
                        f.write(struct.pack('<BBB', 0, 0, 0))

def add_box(grid, x1, y1, z1, x2, y2, z2, color):
    for x in range(min(x1, x2), max(x1, x2) + 1):
        for y in range(min(y1, y2), max(y1, y2) + 1):
            for z in range(min(z1, z2), max(z1, z2) + 1):
                if 0 <= x < 128 and 0 <= y < 128 and 0 <= z < 128:
                    grid[(x, y, z)] = color

def add_cylinder_z(grid, cx, cy, z1, z2, r, color, hollow=False):
    for z in range(z1, z2 + 1):
        for x in range(int(cx-r), int(cx+r+1)):
            for y in range(int(cy-r), int(cy+r+1)):
                dist = (x-cx)**2 + (y-cy)**2
                if dist <= r**2:
                    if hollow and dist < (r-2)**2: continue
                    if 0 <= x < 128 and 0 <= y < 128 and 0 <= z < 128:
                        grid[(x, y, z)] = color

def add_cylinder_y(grid, cx, cz, y1, y2, r, color, hollow=False):
    for y in range(y1, y2 + 1):
        for x in range(int(cx-r), int(cx+r+1)):
            for z in range(int(cz-r), int(cz+r+1)):
                dist = (x-cx)**2 + (z-cz)**2
                if dist <= r**2:
                    if hollow and dist < (r-2)**2: continue
                    if 0 <= x < 128 and 0 <= y < 128 and 0 <= z < 128:
                        grid[(x, y, z)] = color

def add_cylinder_x(grid, cy, cz, x1, x2, r, color, hollow=False):
    for x in range(x1, x2 + 1):
        for y in range(int(cy-r), int(cy+r+1)):
            for z in range(int(cz-r), int(cz+r+1)):
                dist = (y-cy)**2 + (z-cz)**2
                if dist <= r**2:
                    if hollow and dist < (r-2)**2: continue
                    if 0 <= x < 128 and 0 <= y < 128 and 0 <= z < 128:
                        grid[(x, y, z)] = color

def add_thick_line(grid, x1, y1, z1, x2, y2, z2, color):
    """Erzeugt dicke Ketten/Seile."""
    steps = int(max(abs(x2-x1), abs(y2-y1), abs(z2-z1)))
    if steps == 0: return
    for i in range(steps + 1):
        t = i / steps
        cx, cy, cz = x1 + t * (x2 - x1), y1 + t * (y2 - y1), z1 + t * (z2 - z1)
        for dx in range(-1, 2):
            for dy in range(-1, 2):
                for dz in range(-1, 2):
                    if 0 <= cx+dx < 128 and 0 <= cy+dy < 128 and 0 <= cz+dz < 128:
                        grid[(int(cx+dx), int(cy+dy), int(cz+dz))] = color

def add_gear(grid, cx, cz, y_pos, r, color):
    """Zahnrad entlang der Y-Achse"""
    add_cylinder_y(grid, cx, cz, y_pos, y_pos+2, r, color, hollow=True)
    add_cylinder_y(grid, cx, cz, y_pos, y_pos+2, int(r*0.3), color) # Nabe
    # Speichen
    add_box(grid, cx-2, y_pos, cz-r, cx+2, y_pos+2, cz+r, color)
    add_box(grid, cx-r, y_pos, cz-2, cx+r, y_pos+2, cz+2, color)

def apply_weathering(grid, weather_color):
    if not weather_color: return
    for (x, y, z), color in list(grid.items()):
        # Schnee/Sand/Moos nur auf Flächen > Z=7 (Laufweg bleibt frei!)
        if (x, y, z+1) not in grid and random.random() < 0.4:
            if 7 < z < 127: 
                grid[(x, y, z+1)] = weather_color
        # Verwitterung an den Wänden
        if random.random() < 0.05 and z > 7:
            grid[(x, y, z)] = weather_color

def build_base_architecture(grid, theme):
    c1, c2, acc = theme['stone1'], theme['stone2'], theme['accent']
    
    # 1. Mehrstufiges Monumental-Fundament
    add_box(grid, 2, 2, 0, 125, 125, 3, c1)
    add_box(grid, 6, 6, 4, 121, 121, 5, c2)
    add_box(grid, 10, 10, 6, 117, 117, 7, c1)
    
    # 2. Runic Floor Pattern (Schachbrettmuster im Laufweg)
    for x in range(12, 116, 4):
        for y in range(12, 116, 4):
            if (x//4 + y//4) % 2 == 0:
                add_box(grid, x, y, 7, x+3, y+3, 7, c2)

    # 3. Vier gigantische, verzierte Säulen (16x16 Blöcke dick)
    corners = [(20, 20), (20, 107), (107, 20), (107, 107)]
    for cx, cy in corners:
        add_box(grid, cx-10, cy-10, 8, cx+10, cy+10, 14, c2) # Säulen-Basis
        add_box(grid, cx-8, cy-8, 15, cx+8, cy+8, 22, c1)    # Fuß
        add_box(grid, cx-6, cy-6, 23, cx+6, cy+6, 100, c1)   # Hauptschaft
        
        # Gold/Akzent-Ringe
        add_box(grid, cx-7, cy-7, 45, cx+7, cy+7, 49, acc)
        add_box(grid, cx-7, cy-7, 75, cx+7, cy+7, 79, acc)
        
        add_box(grid, cx-10, cy-10, 101, cx+10, cy+10, 110, c2) # Kapitell
        
        # Feuerschalen am Fuß jeder Säule
        add_box(grid, cx-3, cy-12, 8, cx+3, cy-9, 13, theme['metal'])
        add_box(grid, cx-2, cy-11, 14, cx+2, cy-10, 16, theme['fire'])

    # 4. Gewölbtes Zwergen-Dach (Stufenpyramide)
    add_box(grid, 4, 4, 111, 123, 123, 113, c1)
    add_box(grid, 12, 12, 114, 115, 115, 117, c2)
    add_box(grid, 22, 22, 118, 105, 105, 121, c1)
    add_box(grid, 22, 22, 119, 105, 105, 120, acc) # Dach-Zierleiste
    add_cylinder_z(grid, 64, 64, 122, 125, 25, c2)
    add_cylinder_z(grid, 64, 64, 126, 127, 15, acc) # Krone

# ==========================================
# GEBÄUDE 1: DIE GIGANTISCHE SCHMIEDE
# ==========================================
def build_forge(theme):
    grid = {}
    build_base_architecture(grid, theme)
    
    # Lava-Kanäle im Boden (Laufweg-Schutz mit Gittern)
    add_box(grid, 58, 12, 4, 70, 116, 6, theme['fire'])
    add_box(grid, 12, 58, 4, 116, 70, 6, theme['fire'])
    # Gitterbrücken über der Lava
    for y in range(40, 88, 8): add_box(grid, 58, y, 7, 70, y+1, 7, theme['metal'])
    for x in range(40, 88, 8): add_box(grid, x, 58, 7, x+1, 70, 7, theme['metal'])
    
    # Riesiger Schmelztiegel
    add_cylinder_z(grid, 64, 64, 8, 45, 24, theme['stone1'], hollow=True)
    add_cylinder_z(grid, 64, 64, 8, 43, 20, theme['fire']) 
    add_cylinder_z(grid, 64, 64, 8, 15, 26, theme['stone2']) # Basis
    
    # Halteketten vom Dach zum Tiegel
    add_thick_line(grid, 64, 40, 45, 64, 12, 110, theme['metal'])
    add_thick_line(grid, 64, 88, 45, 64, 116, 110, theme['metal'])
    
    # Gigantischer Amboss
    add_box(grid, 90, 50, 8, 115, 78, 20, theme['metal']) # Basis
    add_box(grid, 95, 55, 21, 110, 73, 26, theme['metal']) # Taille
    add_box(grid, 85, 47, 27, 120, 81, 35, theme['metal']) # Amboss-Fläche
    add_box(grid, 70, 58, 27, 84, 70, 32, theme['metal']) # Horn
    
    # Hammer auf dem Amboss
    add_thick_line(grid, 100, 50, 45, 100, 80, 36, theme['wood']) # Stiel
    add_box(grid, 95, 75, 36, 105, 85, 42, theme['stone2']) # Hammerkopf

    apply_weathering(grid, theme['weather'])
    return grid

# ==========================================
# GEBÄUDE 2: DIE RIESIGE WEBEREI
# ==========================================
def build_weavery(theme):
    grid = {}
    build_base_architecture(grid, theme)
    
    # Gewaltiger Webrahmen
    add_box(grid, 30, 95, 8, 38, 110, 85, theme['wood']) # Linker Pfeiler
    add_box(grid, 90, 95, 8, 98, 110, 85, theme['wood']) # Rechter Pfeiler
    
    add_cylinder_x(grid, 102, 75, 30, 98, 8, theme['metal']) # Obere Rolle
    add_cylinder_x(grid, 102, 25, 30, 98, 8, theme['metal']) # Untere Rolle
    
    # Bannerstoff mit Zwergen-Muster
    for z in range(25, 76):
        y_pos = 102 - int((z - 25) * 0.8)
        add_box(grid, 38, y_pos, z, 90, y_pos+1, z, theme['accent'])
        # Muster
        if (z % 10) < 3:
            add_box(grid, 38, y_pos, z, 90, y_pos+1, z, theme['fire'])
        if 55 < x < 73 and 40 < z < 60: # Zentrales Logo
            add_box(grid, 55, y_pos, z, 73, y_pos+2, z, theme['stone1'])
            
    # Massive Garnspulen auf Halterungen
    add_box(grid, 15, 30, 8, 25, 45, 20, theme['stone2'])
    add_cylinder_x(grid, 37, 25, 12, 28, 10, theme['wood'])
    add_cylinder_x(grid, 37, 25, 15, 25, 11, theme['accent']) # Garn
    
    add_box(grid, 103, 30, 8, 113, 45, 20, theme['stone2'])
    add_cylinder_x(grid, 37, 25, 100, 116, 10, theme['wood'])
    add_cylinder_x(grid, 37, 25, 103, 113, 11, theme['fire'])

    apply_weathering(grid, theme['weather'])
    return grid

# ==========================================
# GEBÄUDE 3: DAS RIESIGE SÄGEWERK
# ==========================================
def build_sawmill(theme):
    grid = {}
    build_base_architecture(grid, theme)
    
    # Fließband / Holz-Rollen für den Stamm
    add_box(grid, 45, 10, 8, 83, 118, 15, theme['stone2'])
    for y in range(15, 115, 12):
        add_cylinder_x(grid, y, 16, 45, 83, 3, theme['metal'])
    
    # Gigantisches, rotierendes Sägeblatt
    add_cylinder_y(grid, 64, 30, 58, 62, 25, theme['metal'], hollow=True)
    add_cylinder_y(grid, 64, 30, 58, 62, 10, theme['metal']) # Nabe
    # Sägezähne
    for angle in range(0, 360, 15):
        rad = math.radians(angle)
        px = 64 + int(math.cos(rad) * 26)
        pz = 30 + int(math.sin(rad) * 26)
        add_box(grid, px-2, 59, pz-2, px+2, 61, pz+2, theme['accent'])

    # Zahnräder an der Seite
    add_gear(grid, 95, 30, 60, 18, theme['stone1'])
    add_gear(grid, 95, 65, 60, 14, theme['stone2'])

    # Halterungs-Arme
    add_box(grid, 60, 55, 30, 68, 70, 90, theme['wood'])
    add_box(grid, 60, 65, 30, 95, 70, 38, theme['wood'])
    
    # Ein extrem dicker Baumstamm
    add_cylinder_y(grid, 64, 30, 10, 55, 12, theme['wood']) # Bereits zersägt (flacher)
    add_box(grid, 52, 10, 30, 76, 55, 42, (0,0,0)) # Schnittkante wegschneiden
    
    add_cylinder_y(grid, 64, 30, 65, 118, 12, theme['wood']) # Noch ganz
    add_cylinder_y(grid, 64, 30, 65, 118, 10, theme['stone2']) # Jahresringe (Farbe entfremdet)

    apply_weathering(grid, theme['weather'])
    return grid

# ==========================================
# THEMES
# ==========================================
themes = [
    {
        "name": "Erebor", 
        "stone1": (45, 45, 45), "stone2": (30, 30, 30), "accent": (255, 200, 0),
        "wood": (80, 50, 30), "metal": (100, 100, 100), "fire": (255, 80, 0),
        "weather": None 
    },
    {
        "name": "Moria", 
        "stone1": (80, 85, 80), "stone2": (60, 65, 60), "accent": (70, 75, 70),
        "wood": (50, 45, 40), "metal": (60, 70, 60), "fire": (20, 20, 20),
        "weather": (50, 90, 50) 
    },
    {
        "name": "Eisenberge", 
        "stone1": (90, 100, 110), "stone2": (60, 70, 85), "accent": (150, 180, 210),
        "wood": (60, 55, 55), "metal": (130, 140, 150), "fire": (50, 150, 255),
        "weather": (240, 250, 255) 
    },
    {
        "name": "Orocarni", 
        "stone1": (210, 170, 120), "stone2": (180, 140, 90), "accent": (200, 50, 30),
        "wood": (130, 90, 60), "metal": (160, 110, 60), "fire": (255, 130, 0), 
        "weather": (230, 190, 140) 
    },
    {
        "name": "Glitzergrotte", 
        "stone1": (20, 20, 25), "stone2": (10, 10, 15), "accent": (0, 255, 255),
        "wood": (50, 30, 50), "metal": (80, 70, 90), "fire": (255, 0, 255),
        "weather": (0, 150, 150) 
    }
]

print("Die Hämmer fallen! Generiere hochdetaillierte 128x128x128 Modelle...")
for t in themes:
    print(f"-> {t['name']}...")
    create_cub_file(f"Zwergen_Schmiede_{t['name']}.cub", build_forge(t))
    create_cub_file(f"Zwergen_Weberei_{t['name']}.cub", build_weavery(t))
    create_cub_file(f"Zwergen_Saegewerk_{t['name']}.cub", build_sawmill(t))

print("\nErledigt! Khazâd ai-mênu! Die gewaltigen Hallen stehen bereit.")
input("Drücke Enter...")