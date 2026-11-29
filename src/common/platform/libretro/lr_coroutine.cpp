#include <cstddef>
#include <cstdlib>
#include "lr_coroutine.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace lr
{
	static LPVOID frontendFiber;
	static LPVOID gameFiber;
	static bool convertedThread;
	static bool inGame;
	static CoroutineEntry gameEntry;

	static void WINAPI FiberProc(LPVOID)
	{
		gameEntry();
		// The entry must never return to here; keep yielding if it does.
		for (;;) YieldToFrontend();
	}

	bool CreateGameCoroutine(CoroutineEntry entry, size_t stackSize)
	{
		gameEntry = entry;
		gameFiber = CreateFiberEx(stackSize, stackSize, FIBER_FLAG_FLOAT_SWITCH, FiberProc, nullptr);
		return gameFiber != nullptr;
	}

	void DestroyGameCoroutine()
	{
		if (gameFiber) DeleteFiber(gameFiber);
		gameFiber = nullptr;
		if (convertedThread) ConvertFiberToThread();
		convertedThread = false;
		frontendFiber = nullptr;
	}

	void SwitchToGame()
	{
		if (!gameFiber) return;
		if (IsThreadAFiber())
		{
			frontendFiber = GetCurrentFiber();
		}
		else
		{
			frontendFiber = ConvertThreadToFiberEx(nullptr, FIBER_FLAG_FLOAT_SWITCH);
			convertedThread = true;
		}
		inGame = true;
		SwitchToFiber(gameFiber);
		inGame = false;
	}

	void YieldToFrontend()
	{
		if (frontendFiber) SwitchToFiber(frontendFiber);
	}

	bool InGameCoroutine() { return inGame; }
}

#else
#include <ucontext.h>

namespace lr
{
	static ucontext_t frontendContext;
	static ucontext_t gameContext;
	static void* gameStack;
	static bool created;
	static bool inGame;
	static CoroutineEntry gameEntry;

	static void ContextProc()
	{
		gameEntry();
		for (;;) YieldToFrontend();
	}

	bool CreateGameCoroutine(CoroutineEntry entry, size_t stackSize)
	{
		gameEntry = entry;
		gameStack = malloc(stackSize);
		if (!gameStack) return false;
		if (getcontext(&gameContext) != 0) return false;
		gameContext.uc_stack.ss_sp = gameStack;
		gameContext.uc_stack.ss_size = stackSize;
		gameContext.uc_link = nullptr;
		makecontext(&gameContext, ContextProc, 0);
		created = true;
		return true;
	}

	void DestroyGameCoroutine()
	{
		free(gameStack);
		gameStack = nullptr;
		created = false;
	}

	void SwitchToGame()
	{
		if (!created) return;
		inGame = true;
		swapcontext(&frontendContext, &gameContext);
		inGame = false;
	}

	void YieldToFrontend()
	{
		swapcontext(&gameContext, &frontendContext);
	}

	bool InGameCoroutine() { return inGame; }
}
#endif
