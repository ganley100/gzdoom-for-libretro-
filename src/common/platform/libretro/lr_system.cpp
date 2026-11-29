/*
** lr_system.cpp
** System services for the libretro core: logging, errors, timing, misc.
*/

#include <chrono>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

#ifdef _WIN32
#include <direct.h>
#else
#include <unistd.h>
#endif

#include "lr_core.h"

#include "c_cvars.h"
#include "cmdlib.h"
#include "i_interface.h"
#include "i_system.h"
#include "printf.h"
#include "st_start.h"
#include "version.h"

extern FString sys_ostype;

double PerfToSec, PerfToMillisec;
bool PerfAvailable;

CVAR(String, queryiwad_key, "shift", CVAR_GLOBALCONFIG | CVAR_ARCHIVE);
CVAR(Bool, con_printansi, false, CVAR_GLOBALCONFIG | CVAR_ARCHIVE);
CVAR(Bool, con_4bitansi, false, CVAR_GLOBALCONFIG | CVAR_ARCHIVE);

void I_DetectOS()
{
#if defined(_WIN32)
	sys_ostype = "Windows (libretro)";
#elif defined(__APPLE__)
	sys_ostype = "macOS (libretro)";
#else
	sys_ostype = "Linux (libretro)";
#endif
}

void I_SetIWADInfo()
{
}

void I_ShowFatalError(const char *message)
{
	lr::Log(RETRO_LOG_ERROR, "[gzdoom] Fatal error: %s\n", message);

	if (lr::environ_cb)
	{
		retro_message msg;
		msg.msg = message;
		msg.frames = 60 * 10;
		lr::environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &msg);
	}
}

void CalculateCPUSpeed()
{
	// The engine uses this only for profiling statistics.
	PerfAvailable = false;
	PerfToSec = PerfToMillisec = 0.;
}

void I_PrintStr(const char *cp)
{
	// Strip the engine's color escape codes (0x1c + color character).
	std::string out;
	for (const char* p = cp; *p; p++)
	{
		if (*p == 0x1c)
		{
			if (p[1] == '[')
			{
				const char* end = strchr(p, ']');
				if (!end) break;
				p = end;
			}
			else if (p[1]) p++;
			continue;
		}
		if (*p == 0x1d || *p == 0x1e || *p == 0x1f) continue;
		out += *p;
	}
	if (out.empty()) return;
	lr::Log(RETRO_LOG_INFO, "%s", out.c_str());
}

bool HoldingQueryKey(const char* key)
{
	return false;
}

bool I_PickIWad(bool showwin, FStartupSelectionInfo& info)
{
	// No launcher window: take the engine's default choice.
	return true;
}

bool I_WriteIniFailed(const char* filename)
{
	lr::Log(RETRO_LOG_WARN, "[gzdoom] Could not write %s\n", filename);
	return false;
}

TArray<FString> I_GetSteamPath() { return TArray<FString>(); }
TArray<FString> I_GetGogPaths() { return TArray<FString>(); }
TArray<FString> I_GetBethesdaPath() { return TArray<FString>(); }

#ifdef _WIN32
FString I_GetLongPathName(const FString &shortpath)
{
	return shortpath;
}
#endif

bool I_SetCursor(FGameTexture *)
{
	return false;
}

FString I_GetCWD()
{
	char buffer[4096];
#if defined(GZ_UWP)
	// UWP apps have no current directory; use the program directory.
	return progdir;
#elif defined(_WIN32)
	if (!_getcwd(buffer, sizeof(buffer))) return "";
	FString ret = buffer;
	ret.Substitute("\\", "/");
	return ret;
#else
	if (!getcwd(buffer, sizeof(buffer))) return "";
	return buffer;
#endif
}

bool I_ChDir(const char* path)
{
#if defined(GZ_UWP)
	return false;
#elif defined(_WIN32)
	return _chdir(path) == 0;
#else
	return chdir(path) == 0;
#endif
}

unsigned int I_MakeRNGSeed()
{
	std::random_device rd;
	unsigned int seed = rd();
	seed ^= (unsigned int)std::chrono::high_resolution_clock::now().time_since_epoch().count();
	return seed;
}

void I_OpenShellFolder(const char* folder)
{
	Printf("Folder: %s\n", folder);
}

bool I_IsDarkMode()
{
	return true;
}

// The ZWidget UI (launcher/error windows) is not built into the core.
void InitWidgetResources(const char* basewad) {}
void CloseWidgetResources() {}
