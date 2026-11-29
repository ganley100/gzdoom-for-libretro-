/*
** lr_paths.cpp
** File locations for the libretro core. Everything the engine writes goes
** under <frontend save dir>/gzdoom/, so it works inside sandboxes (UWP).
*/

#include <cstdlib>
#ifdef _WIN32
#include <stdlib.h>
#endif

#include "lr_core.h"

#include "cmdlib.h"
#include "i_specialpaths.h"
#include "version.h"

extern bool netgame;

static FString UserDir()
{
	FString path = lr::saveDir.c_str();
	path.Substitute("\\", "/");
	if (path.IsNotEmpty() && path.Back() != '/') path += '/';
	path += "gzdoom/";
	CreatePath(path.GetChars());
	return path;
}

FString GetUserFile(const char *file)
{
	return UserDir() + file;
}

FString M_GetAppDataPath(bool create)
{
	FString path = UserDir() + "appdata";
	if (create) CreatePath(path.GetChars());
	return path;
}

FString M_GetCachePath(bool create)
{
	FString path = UserDir() + "cache";
	if (create) CreatePath(path.GetChars());
	return path;
}

FString M_GetAutoexecPath()
{
	return GetUserFile("autoexec.cfg");
}

FString M_GetConfigPath(bool for_reading)
{
	return GetUserFile(GAMENAMELOWERCASE ".ini");
}

FString M_GetScreenshotsPath()
{
	return UserDir() + "screenshots/";
}

FString M_GetSavegamesPath()
{
	FString path = UserDir() + "savegames/";
	if (netgame) path << "netgame/";
	return path;
}

FString M_GetDocumentsPath()
{
	return UserDir();
}

FString M_GetDemoPath()
{
	return UserDir() + "demo/";
}

FString M_GetNormalizedPath(const char* path)
{
#ifdef _WIN32
	char buffer[4096];
	if (!_fullpath(buffer, path, sizeof(buffer))) return path;
	FString result = buffer;
	result.Substitute("\\", "/");
	return result;
#else
	char *actualpath = realpath(path, nullptr);
	if (!actualpath) return path;
	FString fullpath = actualpath;
	free(actualpath);
	return fullpath;
#endif
}
