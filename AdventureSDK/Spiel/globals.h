#pragma once
#include <windows.h>

namespace cube {
	void InitGlobals();
	extern float* gravity;
	extern HWND* hwnd;
	extern bool* input_enabled;
};
