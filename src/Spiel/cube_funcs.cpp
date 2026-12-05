#include "Vorgaben.h"   // zuerst: Vorgaben fuer Windows-Koepfe (Katalogbau ohne -D)
#include "cube_funcs.h"
#include "Cw.h"
#include <windows.h>
#include <iostream>

cube_funcs* cube_funcs::_instance = nullptr;
cube_funcs* cube_funcs::instance() {
	if (_instance == nullptr) {
		_instance = new cube_funcs();
	}
	return _instance;
}

cube_funcs::cube_funcs() {
	ImageBase = (uint32_t)GetModuleHandleA(NULL);
	chatwidget_print = (chatwidget_print_t)(Cw::AdrOff(0x3AB30));
	vec3_int64_fom_vec3_float = (vec3_int64_fom_vec3_float_t)(Cw::AdrOff(0x2C460));
	world_getzone = (world_getzone_t)(Cw::AdrOff(0x34D10));
	world_getblock = (world_getblock_t)(Cw::AdrOff(0x2F7E0));
	world_setblock = (world_setblock_t)(Cw::AdrOff(0x4E7A0));
	speech_get_localization_from_dict = (speech_get_localization_from_dict_t)(Cw::AdrOff(0x80E00));
	generate_rare_creature_name = (generate_rare_creature_name_t)(Cw::AdrOff(0x1A0ED0));
}
