// System interface for the libretro platform layer.
// Union of the declarations the engine expects from the native Win32 and
// POSIX platform headers, so that both the _WIN32 and non-_WIN32 code paths
// in the engine compile against it.

#ifndef __I_SYSTEM__
#define __I_SYSTEM__

#include <ctype.h>
#ifndef _WIN32
#include <dirent.h>
#endif

#include <thread>
#include <algorithm>
#include "basics.h"
#include "tarray.h"
#include "zstring.h"
#include "utf8.h"

struct WadStuff;
struct FStartupSelectionInfo;

#ifndef SHARE_DIR
#define SHARE_DIR "/usr/local/share/"
#endif

void I_DetectOS(void);
void CalculateCPUSpeed(void);

// Return a seed value for the RNG.
unsigned int I_MakeRNGSeed();

void I_StartFrame(void);
void I_StartTic(void);

// Print a console string
void I_PrintStr(const char *str);

// Set the title string of the startup window
void I_SetIWADInfo();

// Pick from multiple IWADs to use
bool HoldingQueryKey(const char* key);
bool I_PickIWad(bool showwin, FStartupSelectionInfo& info);

// Store front paths (unused by the core, always empty)
TArray<FString> I_GetSteamPath();
TArray<FString> I_GetGogPaths();
TArray<FString> I_GetBethesdaPath();

// The ini could not be saved at exit
bool I_WriteIniFailed(const char* filename);

class FGameTexture;
bool I_SetCursor(FGameTexture *);

#ifdef _WIN32
#ifdef _WIN64
typedef long long WLONG_PTR;
#elif _MSC_VER
typedef _W64 long WLONG_PTR;
#else
typedef long WLONG_PTR;
#endif

FString I_GetLongPathName(const FString &shortpath);

#ifndef MAX_PATH
#define MAX_PATH 260
#endif
#ifndef PATH_MAX
#define PATH_MAX 260
#endif
#endif

inline int I_GetNumaNodeCount() { return 1; }
inline int I_GetNumaNodeThreadCount(int numaNode) { return std::max<int>(std::thread::hardware_concurrency(), 1); }
inline void I_SetThreadNumaNode(std::thread &thread, int numaNode) { }

FString I_GetCWD();
bool I_ChDir(const char* path);
void I_OpenShellFolder(const char*);
bool I_IsDarkMode();

#endif
