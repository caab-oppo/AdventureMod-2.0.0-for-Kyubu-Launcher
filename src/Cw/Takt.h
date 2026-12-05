#pragma once
// ============================================================================
// Cw/Takt.h -- Bausteine und ihr Takt.
//
// Ein Baustein (Haendler, Bergdorf, GemForge ...) erbt von Cw::Baustein,
// meldet sich einmal mit Cw::Anmelden an und bekommt fertige Aufrufe:
//   OnInitialize    einmal im ersten Spielbild (Client)
//   OnGameTick      jedes Bild (Client, Spielthread)
//   OnZoneGenerated direkt nachdem eine Zone fertig erzeugt wurde (Client)
// Server.exe: Cw::Takt::ImServerTakt(fn) je Welt-Takt, im Hauptthread des
// Servers INNERHALB der Weltsperre (Wesen duerfen gelesen und geaendert werden).
// ============================================================================
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
#include <functional>

namespace cube { class GameController; class World; class Zone; }

namespace Cw {
	class Baustein {
	public:
		virtual ~Baustein() {}
		virtual const char* Name() const { return "Baustein"; }
		virtual void OnInitialize(cube::GameController* gc) {}
		virtual void OnGameTick(cube::GameController* gc) {}
		virtual void OnZoneGenerated(cube::GameController* gc, cube::World* world, int zone_x, int zone_y, cube::Zone* zone) {}
	};
	void Anmelden(Baustein* b);      // Besitz bleibt beim Aufrufer (statische Objekte)

	namespace Takt {
		// ---- Client ----
		void InstalliereZonenMeldung();                       // Aufrufstelle von GenerateZone (0x46ACD1) -> OnZoneGenerated
		void Bild(cube::GameController* gc);                  // OnInitialize (einmal) + OnGameTick aller Bausteine
		// fn wird jedes Bild mit dem Direct3D-Geraet (IDirect3DDevice9*) gerufen, kurz vor Present (kyubu render.overlay)
		void BeiBild(void (*fn)(void* device, uint32_t breite, uint32_t hoehe));
		const char* AktuellerBaustein();
		void Zeiten(std::vector<std::pair<std::string, double>>& out);   // ms je Baustein (gleitend)

		// ---- Server.exe ----
		typedef void (*ServerFn)(void* world, int dtMs);
		bool InstalliereServerTakt();                         // Hook auf cube::World::update (nur Server.exe)
		void ImServerTakt(ServerFn f);
		void* ServerWelt();                                   // zuletzt getaktete Welt (nullptr vor dem ersten Takt)
		uint32_t ServerSamen();                               // World+0x800164
		std::string ServerStatus();

		// ---- Wesen einer Welt (World+4 = std::map<int64, Creature*>), nur im Takt; leitet an Cw::Wesen::Jedes weiter ----
		void JedesWesen(void* world, const std::function<void(int64_t id, uint8_t* creature)>& f);
	}
}
