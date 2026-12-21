/**************************************************************************
 * Human Pattern Recorder -HPR
 * Copyright © 2026 Plexescor
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * A compiled, offline, zero-account activity tracker.
 * Watches your active window. Builds your history. Never phones home.
 *
 * This [https://github.com/plexescor/HPR-Deprecated] 
 * Started as SDL3 + ImGui with a comment that said
 * "//Sorry!" in the middle of code.
 * It runs Doom now. I don't fully understand how I got here.
 *
 * Built solo. If it's been useful, a ko-fi helps:
 * https://ko-fi.com/plexescor
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License v3.
 * See <https://www.gnu.org/licenses/>
 *
 **************************************************************************/
#include "HPR.hpp"
#include "HPRInterpreter.hpp"
#include "app-window.h"
#include "appState.hpp"
#include "autostartManager.hpp"
#include "configManager.hpp"
#include "currentWindowManager.hpp"
#include "databaseManager.hpp"
#include "extensionApiStub.hpp"
#include "extensionManager.hpp"
#include "limitsManager.hpp"
#include "linuxUtilities.hpp"
#include "shutdownGuard.hpp"
#include "singleInstance.hpp"
#include "telemetryManager.hpp"
#include "timelineManager.hpp"
#include "updateManager.hpp"

#include "windowUtilities.hpp"
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <mutex>
#include <print>
#include <string_view>

#ifdef __linux__
#include <dbus/dbus.h>
#endif

#ifdef _WIN32
#include <windows.h>
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nShowCmd)
#else
int main(int argc, char *argv[])
#endif
{
#ifndef _WIN32
	std::filesystem::path devExtensionFile;
	bool devOnlyMode = false;

	if (argc >= 2 && std::string_view(argv[1]) == "new")
	{
		std::string extName;
		bool includeGlobals = false;
		bool includeLegacy = false;
		for (int i = 2; i < argc; ++i)
		{
			std::string_view arg(argv[i]);
			if (arg == "--no-prefix")
			{
				includeGlobals = true;
			}
			else if (arg == "--legacy")
			{
				includeLegacy = true;
			}
			else if (extName.empty())
			{
				extName = arg;
			}
			else
			{
				std::println(stderr, "Usage: hpr new <extension-name> [--no-prefix] [--legacy]");
				return 1;
			}
		}
		if (extName.empty())
		{
			std::println(stderr, "Usage: hpr new <extension-name> [--no-prefix] [--legacy]");
			return 1;
		}
		return ExtensionApiStub::createExtensionScaffold(extName, includeGlobals, includeLegacy);
	}

	if (argc >= 2 && std::string_view(argv[1]) == "refresh")
	{
		bool forceGlobals = false;
		bool forceLegacy = false;
		for (int i = 2; i < argc; ++i)
		{
			std::string_view arg(argv[i]);
			if (arg == "--no-prefix")
			{
				forceGlobals = true;
			}
			else if (arg == "--legacy")
			{
				forceLegacy = true;
			}
			else
			{
				std::println(stderr, "Usage: hpr refresh [--no-prefix] [--legacy]");
				return 1;
			}
		}
		return ExtensionApiStub::refreshExtensionStub(std::filesystem::current_path(), forceGlobals, forceLegacy);
	}

	if (argc >= 2 && std::string_view(argv[1]) == "run")
	{
		for (int i = 2; i < argc; ++i)
		{
			std::string_view arg(argv[i]);
			if (arg == "--only")
			{
				devOnlyMode = true;
			}
			else if (devExtensionFile.empty())
			{
				devExtensionFile = arg;
			}
			else
			{
				std::println(stderr, "Usage: hpr run <lua-file> [--only]");
				return 1;
			}
		}

		if (devExtensionFile.empty())
		{
			std::println(stderr, "Usage: hpr run <lua-file> [--only]");
			return 1;
		}

		if (!std::filesystem::exists(devExtensionFile) || !std::filesystem::is_regular_file(devExtensionFile))
		{
			std::println(stderr, "Error: Extension file not found: '{}'", devExtensionFile.string());
			return 1;
		}

		devExtensionFile = std::filesystem::weakly_canonical(devExtensionFile);
		std::println("Running HPR with dev extension '{}' ({})", devExtensionFile.string(),
					 devOnlyMode ? "only this extension" : "along with installed extensions");
	}
#endif

	std::string renderingBackend =
    	AppState::configManager.getConfig<std::string>("rendering-backend", "skia-software");

	auto setBackend = [](const char* val) 
	{
		#ifdef _WIN32
			_putenv_s("SLINT_BACKEND", val);
		#else
			setenv("SLINT_BACKEND", val, 1);
		#endif
	};

	if (renderingBackend == "skia-software") setBackend("winit-skia-software");
	else if (renderingBackend == "femtovg") setBackend("winit-femtovg");
	else if (renderingBackend == "femtovg-wgpu") setBackend("winit-femtovg-wgpu");
    
	
	#ifdef __linux__
	dbus_threads_init_default();
	#endif
	//In debug mode, dont care about multiple instances
	#ifdef NDEBUG
		if (!SingleInstance::getInstance().checkAndNotify())
		{
#ifndef _WIN32
			if (!devExtensionFile.empty())
			{
				std::println(stderr, "HPR is already running. Close it first before using 'hpr run'.");
				return 1;
			}
#endif
			return 0;
		}
	#endif

	bool isAutostart = AutostartManager::isEnabled();
	AppState::configManager.setConfig("autostart", isAutostart);

	// Destroyed last after all managers finish teardown so the watchdog stays armed during joins.
	ShutdownGuard::CompletionScope shutdownCompletionScope;

#ifndef _WIN32
	std::unique_ptr<ExtensionManager> extPtr =
		!devExtensionFile.empty() ? std::make_unique<ExtensionManager>(devExtensionFile, devOnlyMode)
								  : std::make_unique<ExtensionManager>();
#else
	std::unique_ptr<ExtensionManager> extPtr = std::make_unique<ExtensionManager>();
#endif
	ExtensionManager &ext = *extPtr;
	AppState::extManager = &ext;

	DatabaseManager dbm;
	dbm.run();
	ext.dbManager = &dbm;
	ext.run();

	#ifdef __linux__
		LinuxInitialiser linuxInit;
	#endif

	{
		std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
		AppState::state.trackApp = AppState::configManager.getConfig<bool>("track-apps", true);
		AppState::state.trackTab = AppState::configManager.getConfig<bool>("track-browser", true);
		AppState::state.trackProject = AppState::configManager.getConfig<bool>("track-projects", true);
	}

	LimitsManager lim;
	lim.run();
	AppState::limitsManager = &lim;

	UpdateManager upd;
	upd.run();
	AppState::updateManager = &upd;

	bool trueHeadless = AppState::configManager.getConfig("true-headless-mode", false);
	if (trueHeadless)
	{
		TelemetryManager::init();

		CurrentWindowManager cwm;

		ext.dbManager = &dbm;
		ext.currentWindowManager = &cwm;
		ext.app = nullptr;
		ext.updateManager = &upd;
		#ifdef __linux__
			ext.linuxInit = &linuxInit;
		#endif

		cwm.detectAndSetBackend();
		cwm.run();

		// block main thread indefinitely
		std::mutex mtx;
		std::unique_lock<std::mutex> lck(mtx);
		std::condition_variable cv;
		cv.wait(lck);

		SingleInstance::getInstance().shutdown();
		return 0;
	}

	TimelineManager tlm;
	tlm.run();

	TelemetryManager::init();


	// Check for hardware-acceleration flag
	if (!AppState::configManager.getConfig("hardware-acceleration", true))
	{
		#ifdef _WIN32
			_putenv_s("SLINT_BACKEND", "winit-software");
		#else
			setenv("SLINT_BACKEND", "winit-software", 1);
		#endif
	}

	CurrentWindowManager cwm;

	// If not to use interpreter, use inbuilt ui
	if (!AppState::configManager.getConfig("use-interpreter", false))
	{
		HPR app(&ext);

		SingleInstance::getInstance().onShow([&]() { app.show(); });

		// GIVE EXTENSION MANAGER FULL ACCESS TO EVERY OBJECT PRESENT
		ext.dbManager = &dbm;
		ext.currentWindowManager = &cwm;
		ext.app = &app;
		ext.updateManager = &upd;
		#ifdef __linux__
			ext.linuxInit = &linuxInit;
		#endif

		cwm.detectAndSetBackend();
		
		cwm.run();

		app.run(); // blocking call, run on main
	}
	// use custom gui
	else
	{
		HPRInterpreter app(&ext);

		SingleInstance::getInstance().onShow([&]() { app.show(); });

		// GIVE EXTENSION MANAGER FULL ACCESS TO EVERY OBJECT PRESENT
		#ifdef NDEBUG
			ext.dbManager = &dbm;
		#endif
		ext.currentWindowManager = &cwm;
		ext.interpreterApp = &app;
		ext.updateManager = &upd;

		cwm.detectAndSetBackend();
		cwm.run();

		app.run(); // blocking call, run on main
	}

	#ifdef NDEBUG
		SingleInstance::getInstance().shutdown();
	#endif
	return 0;
}
