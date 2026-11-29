#pragma once

// Minimal cooperative coroutine used to run GZDoom's never-returning main
// loop inside libretro's "one call to retro_run() per frame" model.
//
// The engine runs on its own stack but on the *same OS thread* as the
// frontend, so the frontend's OpenGL context stays current for it.

namespace lr
{
	using CoroutineEntry = void (*)();

	// Creates the engine coroutine. It does not start running until the
	// first SwitchToGame() call.
	bool CreateGameCoroutine(CoroutineEntry entry, size_t stackSize);
	void DestroyGameCoroutine();

	// Frontend side: run the engine until it yields back.
	void SwitchToGame();

	// Engine side: hand control back to the frontend (end of frame).
	void YieldToFrontend();

	bool InGameCoroutine();
}
