/*
** lr_main.cpp
** libretro entry points for GZDoom.
**
** GZDoom's main loop (D_DoomLoop) never returns, so the engine is run as a
** coroutine on the frontend's thread: retro_run() switches into the engine,
** which runs until it has rendered one frame and then yields back.
*/

#include <clocale>
#include <filesystem>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "lr_core.h"
#include "lr_coroutine.h"

#include "cmdlib.h"
#include "engineerrors.h"
#include "i_interface.h"
#include "i_system.h"
#include "m_argv.h"
#include "printf.h"
#include "version.h"

// Engine entry point (d_main.cpp)
int GameMain();

// Globals the native platform layers normally define.
FArgs *Args;
FString sys_ostype;

namespace lr
{
	retro_environment_t environ_cb;
	retro_video_refresh_t video_cb;
	retro_audio_sample_batch_t audio_batch_cb;
	retro_input_poll_t input_poll_cb;
	retro_input_state_t input_state_cb;
	retro_log_printf_t log_cb;

	retro_hw_render_callback hw_render;
	bool usingGLES;

	int videoWidth = 1280, videoHeight = 720;

	std::string systemDir, saveDir;

	static std::string contentPath;
	static std::vector<std::string> argStorage;

	static bool contextReady;
	static bool gameStarted;
	static bool gameFinished;
	static bool shutdownRequested;
	static bool frameWasPresented;

	// The engine's call stack can get deep (ZScript VM, node builder, ...).
	static constexpr size_t GameStackSize = 64u << 20;

	void Log(retro_log_level level, const char* fmt, ...)
	{
		char buffer[4096];
		va_list ap;
		va_start(ap, fmt);
		vsnprintf(buffer, sizeof(buffer), fmt, ap);
		va_end(ap);
		if (log_cb) log_cb(level, "%s", buffer);
		else fputs(buffer, stderr);
	}

	bool ShutdownRequested() { return shutdownRequested; }

	void PresentFrame()
	{
		if (!InGameCoroutine()) return;
		video_cb(RETRO_HW_FRAME_BUFFER_VALID, videoWidth, videoHeight, 0);
		frameWasPresented = true;
		YieldToFrontend();
	}

	static std::string JoinPath(const std::string& dir, const char* name)
	{
		std::string out = dir;
		if (!out.empty() && out.back() != '/' && out.back() != '\\') out += '/';
		out += name;
		return out;
	}

	static std::string ToLower(std::string str)
	{
		for (auto& c : str) c = (char)tolower((unsigned char)c);
		return str;
	}

	// Finds a file in dir whose name matches (case-insensitively), e.g. DOOM2.WAD.
	static std::string FindFileNoCase(const std::string& dir, const char* name)
	{
		std::error_code ec;
		for (auto& entry : std::filesystem::directory_iterator(std::filesystem::u8path(dir), ec))
		{
			if (!entry.is_regular_file(ec)) continue;
			if (ToLower(entry.path().filename().u8string()) == name)
				return entry.path().u8string();
		}
		return "";
	}

	// For a mod (PWAD/PK3), pick the game it runs on. Doom II comes first
	// since most gameplay mods (e.g. Brutal Doom) are made for it.
	static std::string FindIwadForMod(const std::string& modPath)
	{
		static const char* preferred[] = {
			"doom2.wad", "plutonia.wad", "tnt.wad", "doom.wad", "doomu.wad", "doom1.wad",
			"freedoom2.wad", "freedoom1.wad", "heretic.wad", "hexen.wad", "strife1.wad",
		};
		std::vector<std::string> dirs;
		auto slash = modPath.find_last_of("/\\");
		if (slash != std::string::npos) dirs.push_back(modPath.substr(0, slash));
		dirs.push_back(JoinPath(systemDir, "gzdoom"));
		for (auto name : preferred)
			for (auto& dir : dirs)
			{
				auto found = FindFileNoCase(dir, name);
				if (!found.empty()) return found;
			}
		return "";
	}

	static void GameEntry()
	{
		// Build a command line from the loaded content.
		argStorage.clear();
		argStorage.push_back("gzdoom");
		if (!contentPath.empty())
		{
			// IWADs (doom.wad, doom2.wad, freedoom1.wad, ...) are loaded with -iwad.
			// PWADs/mods are loaded with -file, letting the engine pick an IWAD.
			std::string lower = contentPath;
			for (auto& c : lower) c = (char)tolower((unsigned char)c);
			auto slash = lower.find_last_of("/\\");
			std::string base = slash == std::string::npos ? lower : lower.substr(slash + 1);
			static const char* iwads[] = {
				"doom.wad", "doom1.wad", "doom2.wad", "plutonia.wad", "tnt.wad", "doomu.wad",
				"freedoom1.wad", "freedoom2.wad", "freedm.wad", "heretic.wad", "heretic1.wad",
				"hexen.wad", "strife1.wad", "chex.wad", "chex3.wad", "hacx.wad", "harm1.wad",
				"doom_complete.pk3", "doom2bfg.wad", "doombfg.wad", "bfgdoom.wad", "bfgdoom2.wad",
			};
			bool isIwad = false;
			for (auto name : iwads) if (base == name) isIwad = true;
			if (!isIwad)
			{
				std::string iwad = FindIwadForMod(contentPath);
				if (!iwad.empty())
				{
					Log(RETRO_LOG_INFO, "[gzdoom] Using IWAD %s for %s\n", iwad.c_str(), contentPath.c_str());
					argStorage.push_back("-iwad");
					argStorage.push_back(iwad);
				}
				else
				{
					Log(RETRO_LOG_WARN, "[gzdoom] No IWAD found next to the mod or in system/gzdoom\n");
				}
			}
			argStorage.push_back(isIwad ? "-iwad" : "-file");
			argStorage.push_back(contentPath);
		}

		std::vector<char*> argv;
		for (auto& a : argStorage) argv.push_back(a.data());
		Args = new FArgs((int)argv.size(), argv.data());

		// gzdoom.pk3, lights.pk3, brightmaps.pk3, soundfonts etc. live in <system>/gzdoom/
		progdir = JoinPath(systemDir, "gzdoom/").c_str();

		setlocale(LC_ALL, "C");

		Log(RETRO_LOG_INFO, "[gzdoom] Starting %s %s\n", GAMENAME, GetVersionString());

		int result = -1;
		try
		{
			result = GameMain();
		}
		catch (const std::exception& e)
		{
			Log(RETRO_LOG_ERROR, "[gzdoom] Unhandled exception: %s\n", e.what());
		}
		catch (...)
		{
			Log(RETRO_LOG_ERROR, "[gzdoom] Unhandled exception\n");
		}
		Log(RETRO_LOG_INFO, "[gzdoom] Engine exited with code %d\n", result);

		gameFinished = true;
		// Never return from the coroutine entry.
		for (;;) YieldToFrontend();
	}

	static void ContextReset()
	{
		contextReady = true;
	}

	static void ContextDestroy()
	{
		// GL objects are gone at this point; the engine cannot recover from
		// that yet, so the frontend must not destroy the context mid-game.
		contextReady = false;
	}

	static bool SetupHardwareContext()
	{
		memset(&hw_render, 0, sizeof(hw_render));
		hw_render.context_reset = ContextReset;
		hw_render.context_destroy = ContextDestroy;
		hw_render.depth = true;
		hw_render.stencil = true;
		hw_render.bottom_left_origin = true;
		hw_render.cache_context = true;

		// Preferred: desktop OpenGL 3.3 core (Windows/Linux, and Mesa's
		// OpenGL-on-D3D12 build of RetroArch on Xbox Series X|S).
		hw_render.context_type = RETRO_HW_CONTEXT_OPENGL_CORE;
		hw_render.version_major = 3;
		hw_render.version_minor = 3;
		if (environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw_render))
		{
			usingGLES = false;
			Log(RETRO_LOG_INFO, "[gzdoom] Using OpenGL 3.3 core context\n");
			return true;
		}

		// Fallback: OpenGL ES (RetroArch's ANGLE build, e.g. on Xbox One).
		static const retro_hw_context_type glesTypes[] = { RETRO_HW_CONTEXT_OPENGLES3, RETRO_HW_CONTEXT_OPENGLES2 };
		for (auto type : glesTypes)
		{
			hw_render.context_type = type;
			hw_render.version_major = type == RETRO_HW_CONTEXT_OPENGLES3 ? 3 : 2;
			hw_render.version_minor = 0;
			if (environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw_render))
			{
				usingGLES = true;
				Log(RETRO_LOG_INFO, "[gzdoom] Using OpenGL ES %d context\n", hw_render.version_major);
				return true;
			}
		}

		Log(RETRO_LOG_ERROR, "[gzdoom] Frontend provides neither OpenGL 3.3 core nor OpenGL ES; set the video driver to gl/glcore\n");
		return false;
	}
}

using namespace lr;

extern "C" void* lr_gl_get_proc_address(const char* name)
{
	return hw_render.get_proc_address ? (void*)hw_render.get_proc_address(name) : nullptr;
}

//==========================================================================
//
// libretro API
//
//==========================================================================

RETRO_API unsigned retro_api_version(void) { return RETRO_API_VERSION; }

RETRO_API void retro_set_environment(retro_environment_t cb)
{
	environ_cb = cb;

	retro_log_callback logging;
	if (cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging))
		log_cb = logging.log;

	// Starting the core without content shows nothing useful, so require it.
	bool noGame = false;
	cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &noGame);
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
RETRO_API void retro_set_audio_sample(retro_audio_sample_t) {}
RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
RETRO_API void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
RETRO_API void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }

RETRO_API void retro_init(void)
{
	const char* dir = nullptr;
	if (environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &dir) && dir)
		systemDir = dir;
	else
		systemDir = ".";

	dir = nullptr;
	if (environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &dir) && dir)
		saveDir = dir;
	else
		saveDir = systemDir;

	InitInput();
}

RETRO_API void retro_deinit(void)
{
	DestroyGameCoroutine();
}

RETRO_API void retro_get_system_info(struct retro_system_info *info)
{
	memset(info, 0, sizeof(*info));
	info->library_name = "GZDoom";
	info->library_version = GetVersionString();
	info->valid_extensions = "wad|iwad|pwad|pk3|ipk3|pk7|zip|7z|deh|bex";
	info->need_fullpath = true;
	info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info *info)
{
	memset(info, 0, sizeof(*info));
	info->geometry.base_width = videoWidth;
	info->geometry.base_height = videoHeight;
	info->geometry.max_width = videoWidth;
	info->geometry.max_height = videoHeight;
	info->geometry.aspect_ratio = (float)videoWidth / (float)videoHeight;
	info->timing.fps = 60.0;
	info->timing.sample_rate = 44100.0;
}

RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device) {}

RETRO_API void retro_reset(void)
{
	// TODO: map to a "restart" console command once the console is reachable.
}

RETRO_API bool retro_load_game(const struct retro_game_info *game)
{
	retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
	environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);

	if (!SetupHardwareContext())
		return false;

	contentPath = (game && game->path) ? game->path : "";

	if (!CreateGameCoroutine(GameEntry, GameStackSize))
	{
		Log(RETRO_LOG_ERROR, "[gzdoom] Failed to create engine coroutine\n");
		return false;
	}
	return true;
}

RETRO_API bool retro_load_game_special(unsigned, const struct retro_game_info*, size_t) { return false; }

RETRO_API void retro_unload_game(void)
{
	// TODO: unwind the engine cleanly (throw CExitEvent inside the coroutine).
	shutdownRequested = true;
}

RETRO_API void retro_run(void)
{
	if (gameFinished)
	{
		environ_cb(RETRO_ENVIRONMENT_SHUTDOWN, nullptr);
		return;
	}
	if (!contextReady)
	{
		video_cb(nullptr, videoWidth, videoHeight, 0);
		return;
	}

	PollInput();

	frameWasPresented = false;
	gameStarted = true;
	SwitchToGame();

	// The engine yields without presenting while loading or when it exits.
	if (!frameWasPresented)
		video_cb(nullptr, videoWidth, videoHeight, 0);
}

RETRO_API unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }

RETRO_API void *retro_get_memory_data(unsigned) { return nullptr; }
RETRO_API size_t retro_get_memory_size(unsigned) { return 0; }

RETRO_API size_t retro_serialize_size(void) { return 0; }
RETRO_API bool retro_serialize(void*, size_t) { return false; }
RETRO_API bool retro_unserialize(const void*, size_t) { return false; }

RETRO_API void retro_cheat_reset(void) {}
RETRO_API void retro_cheat_set(unsigned, bool, const char*) {}
