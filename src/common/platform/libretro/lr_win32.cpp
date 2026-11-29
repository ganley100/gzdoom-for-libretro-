// Globals that engine code references under _WIN32 and which the native
// Win32 platform layer normally defines. The libretro core has no console
// window, message pump or stdout handle of its own.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "c_cvars.h"

bool FancyStdOut = false;
HANDLE StdOut = nullptr;
bool win32EnableInput = true;

void I_GetWindowEvent()
{
}

// Settings of the native Win32 input and video code that shared engine code
// refers to on Windows. They have no effect in the core.
CVAR(Int, in_mouse, 0, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
CVAR(Bool, joy_dinput, true, CVAR_GLOBALCONFIG | CVAR_ARCHIVE | CVAR_NOINITCALL)
CVAR(Bool, joy_xinput, true, CVAR_GLOBALCONFIG | CVAR_ARCHIVE | CVAR_NOINITCALL)
CVAR(Bool, joy_ps2raw, true, CVAR_GLOBALCONFIG | CVAR_ARCHIVE | CVAR_NOINITCALL)
CVAR(Bool, vr_enable_quadbuffered, false, CVAR_ARCHIVE | CVAR_GLOBALCONFIG | CVAR_NOINITCALL)
#endif
