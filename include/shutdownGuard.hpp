#pragma once

#include <atomic>
#include <chrono>
#include <csignal>
#include <thread>

#include "logger.hpp"

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace ShutdownGuard
{

inline volatile sig_atomic_t g_shutdownRequested = 0;
inline std::atomic<bool> g_watchdogArmed{false};
inline std::atomic<bool> g_shutdownComplete{false};

inline void forceTerminate(int exitCode = 0)
{
#ifdef _WIN32
	TerminateProcess(GetCurrentProcess(), static_cast<UINT>(exitCode));
#else
	_exit(exitCode);
#endif
}

inline void armWatchdog(int timeoutMs = 1500)
{
	g_watchdogArmed.store(false);
	g_shutdownComplete.store(false);
	bool expected = false;
	if (!g_watchdogArmed.compare_exchange_strong(expected, true))
	{
		return;
	}

	std::thread(
		[timeoutMs]()
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(timeoutMs));
			if (!g_shutdownComplete.load())
			{
				Logger::log("HPR failed to shutdown gracefully, forcing termination");
				forceTerminate(0);
			}
		})
		.detach();
}

struct CompletionScope
{
	~CompletionScope() { g_shutdownComplete.store(true); }
};

#ifndef _WIN32
inline void posixSignalHandler(int signum)
{
	if (signum == SIGTERM || signum == SIGINT)
	{
		// Second signal: force immediate exit with no locks or allocations.
		if (g_shutdownRequested)
		{
			_exit(128 + signum);
		}
		g_shutdownRequested = 1;
	}
}

inline void installSignalHandlers()
{
	struct sigaction action = {};
	action.sa_handler = posixSignalHandler;
	sigemptyset(&action.sa_mask);
	action.sa_flags = 0;

	sigaction(SIGTERM, &action, nullptr);
	sigaction(SIGINT, &action, nullptr);
}
#endif

} // namespace ShutdownGuard
