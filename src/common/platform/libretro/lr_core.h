#pragma once

// State shared between the libretro platform layer source files.

#include <cstdint>
#include <string>
#include "libretro.h"

namespace lr
{
	extern retro_environment_t environ_cb;
	extern retro_video_refresh_t video_cb;
	extern retro_audio_sample_batch_t audio_batch_cb;
	extern retro_input_poll_t input_poll_cb;
	extern retro_input_state_t input_state_cb;
	extern retro_log_printf_t log_cb;

	extern retro_hw_render_callback hw_render;

	// True when the frontend gave us an OpenGL ES context (e.g. RetroArch's
	// ANGLE build on Xbox One); GZDoom then uses its GLES renderer.
	extern bool usingGLES;

	// Output resolution reported to the frontend.
	extern int videoWidth, videoHeight;

	// Frontend directories (always end with a path separator).
	extern std::string systemDir;   // contains gzdoom/ with gzdoom.pk3 etc.
	extern std::string saveDir;     // configs and savegames go to <saveDir>/gzdoom/

	// Called by the framebuffer at the end of each rendered frame: hands the
	// frame to the frontend and suspends the engine until the next retro_run().
	void PresentFrame();

	// Engine-side helpers.
	bool ShutdownRequested();

	void Log(retro_log_level level, const char* fmt, ...);

	// Input (lr_input.cpp)
	void InitInput();
	void PollInput();
}
