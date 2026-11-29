// Globals that engine code references under _WIN32 and which the native
// Win32 platform layer normally defines. The libretro core has no console
// window, message pump or stdout handle of its own.
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

bool FancyStdOut = false;
HANDLE StdOut = nullptr;
bool win32EnableInput = true;

void I_GetWindowEvent()
{
}
#endif
