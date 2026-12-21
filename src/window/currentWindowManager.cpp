#include <iostream>
#include <ranges>
#include <string>

#include "appEvents.hpp"
#include "appState.hpp"
#include "builtinBackends.hpp"
#include "currentWindowManager.hpp"
#include "logger.hpp"
#include "validateAndUpdateWindow.hpp"
#include "windowUtilities.hpp"

#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>
#include <vector>

CurrentWindowManager::CurrentWindowManager() { registerBuiltinBackends(); }

CurrentWindowManager::~CurrentWindowManager()
{
	running = false;
	if (windowPollingThread.joinable())
	{
		windowPollingThread.join();
	}
}

/*
	Runs the window polling loop on a seperate thread
*/
void CurrentWindowManager::run()
{
	if (windowPollingThread.joinable())
	{
		running = false;
		windowPollingThread.join();
	}
	running = true;
	windowPollingThread = std::thread(&CurrentWindowManager::getCurrentWindow_Loop, this);
}

/*
	Returns if the current window name qualifies as a Jetbrains IDE or not
*/
bool CurrentWindowManager::isJetbrainsIDE(std::string &windowName)
{
	std::string lowerWindowName = windowName;

	// Convert windowName to lowercase
	std::transform(lowerWindowName.begin(), lowerWindowName.end(), lowerWindowName.begin(),
				   [](unsigned char c) { return std::tolower(c); });

	if (lowerWindowName.contains("jetbrains") || lowerWindowName.contains("clion") ||
		lowerWindowName.contains("goland") || lowerWindowName.contains("datagrip") ||
		lowerWindowName.contains("idea64") || lowerWindowName.contains("rider") ||
		lowerWindowName.contains("phpstorm") || lowerWindowName.contains("pycharm") ||
		lowerWindowName.contains("rubymine") || lowerWindowName.contains("rustrover") ||
		lowerWindowName.contains("webstorm"))
	{
		return true;
	}

	return false;
}

/*
	Temporarily stops the HPR window tracking loop and sets the state to AFK
*/
void CurrentWindowManager::stopTracking()
{
	if (running)
	{
		{
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			AppState::state.currentWindow = "AFK";
		}

		running = false;

		if (windowPollingThread.joinable())
			windowPollingThread.join();
	}
}

/*
	(Re)Starts the HPR window tracking loop
*/
void CurrentWindowManager::startTracking()
{
	if (windowPollingThread.joinable())
		return;
	if (!running)
		run();
}

/*
	The loop which gets the active window/title/pid and updates all the maps in AppState::state
*/
void CurrentWindowManager::getCurrentWindow_Loop()
{
	auto lastTimestamp = std::chrono::steady_clock::now(); // Get the tick's time
	window = getCurrentWindow();
	previousWindow = window;

	// Record initial arrival so the first app session can be counted
	{
		std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
		auto nowSystem = std::chrono::system_clock::now();
		uint64_t t = std::chrono::duration_cast<std::chrono::milliseconds>(nowSystem.time_since_epoch()).count();
		AppState::state.switchHistory[{"Unknown", window}].push_back(t);
	}
	while (running)
	{
		project = "";
    	tab = "";
		int pollInterval = AppState::configManager.getConfig("poll-interval", 50);
		window = getCurrentWindow();

		std::string lowerWindowName = window;

		// Convert windowName to lowercase
		std::transform(lowerWindowName.begin(), lowerWindowName.end(), lowerWindowName.begin(),
					   [](unsigned char c) { return std::tolower(c); });

		if (window.contains("SCRIPT"))
		{
			{
				std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
				AppState::state.currentWindow = window;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(pollInterval));
			continue;
		}
		if (window.contains("Unknown67"))
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(pollInterval));
			continue;
		}

		std::string title = getCurrentTitle();
		{
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			AppState::state.currentTitle = title;
		}

		if (lowerWindowName.contains("code") || lowerWindowName.contains("vscode") ||
			lowerWindowName.contains("visual studio code") || isJetbrainsIDE(lowerWindowName))
		{
			project = getCurrentTitle();
			// std::cout << "Jetbrain: " << project << std::endl;
		}

		// title
		else if (lowerWindowName.contains("chrome") || lowerWindowName.contains("chromium") ||
				 lowerWindowName.contains("edge") || lowerWindowName.contains("firefox") ||
				 lowerWindowName.contains("brave") || lowerWindowName.contains("zen") ||
				 lowerWindowName.contains("helium"))
		{
			tab = getCurrentTitle();
		}

		else
		{
			tab = "";
			project = "";
		}

		if (project.contains("Unknown67")) // vecause "unknown" may be contained
										   // in titles as actual strings
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(pollInterval));
			continue;
		}

		bool windowChanged = false;
		std::string emitPrevWindow;
		std::string emitCurrWindow;
		std::string pid = getCurrentPid();

		bool trackApp;
		bool trackTab;
		bool trackProject;

		std::chrono::nanoseconds elapsed;
		{
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			trackApp = AppState::state.trackApp;
			trackTab = AppState::state.trackTab;
			trackProject = AppState::state.trackProject;
		}

		{
			// Update current window in the AppState
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			AppState::state.currentWindow = window;

			auto now = std::chrono::steady_clock::now(); // get time now
			elapsed = now - lastTimestamp;
			lastTimestamp = now;

			if (trackApp)
			{
				if (previousWindow != window)
				{
					// This means window was changed
					// FromWindow = previousWindow, ToWindow = window

					windowChanged = true;
					emitPrevWindow = previousWindow;
					emitCurrWindow = window;

					auto nowSystem = std::chrono::system_clock::now();
					uint64_t t =
						std::chrono::duration_cast<std::chrono::milliseconds>(nowSystem.time_since_epoch()).count();

					AppState::state.switchHistory[{previousWindow, window}].push_back(t);

					previousWindow = window;
				}

				AppState::state.previousWindow = previousWindow;

				AppState::state.timeLog_PerApp[window] +=
					std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
				AppState::state.appNamePid[window] = pid;
			}

			if(trackTab)
			{
				std::string lowerTabName = tab;
				// Convert tab to lowercase
				std::transform(lowerTabName.begin(), lowerTabName.end(), lowerTabName.begin(),
						   [](unsigned char c) { return std::tolower(c); });

				if (!tab.empty() &&
				(lowerTabName.contains("chrome") || lowerTabName.contains("chromium") ||
					lowerTabName.contains("edge") || lowerTabName.contains("firefox") ||
					lowerTabName.contains("brave") || lowerTabName.contains("zen")    ||
					lowerTabName.contains("helium")))
				{
					AppState::state.currentTab = tab;
					AppState::state.timeLog_PerTab[tab] +=
						std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
				}
			}				

			if (trackProject)
			{
				std::string lowerProjectName = project;
				// Convert project to lowercase
				std::transform(lowerProjectName.begin(), lowerProjectName.end(), lowerProjectName.begin(),
							[](unsigned char c) { return std::tolower(c); });

				

				if (!project.empty() && (lowerProjectName.contains(" - visual studio code") ||
										lowerProjectName.contains(" - vscodium")))
				{
					AppState::state.timeLog_PerProject[project] +=
						std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
				}

				if (!project.empty() && lowerProjectName.contains(" \xe2\x80\x93 ")) //em dash
				{
					// because jetbrain dont put
					// ide name in title
					// std::cout << "Detected: " << lowerProjectName << std::endl;
					// fuck need to do this
					AppState::state.timeLog_PerProject["jetbrains: " + project] +=
						std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count();
				}
			}

		}

		if (windowChanged)
		{
			EventHub::emit(Event::WINDOW_CHANGED, WindowChangedData{emitPrevWindow, emitCurrWindow});
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(pollInterval));
	}
}

// A singular function to return name of currently active window. Does platform specific
// calling and validating automatically
std::string CurrentWindowManager::getCurrentWindow()
{

	if (!activeBackend)
		return "No backend";

	std::string curr = activeBackend->getCurrentWindow();
	return validateAndUpdateWindow_Cross(curr);
}

// A singular function to return PID of currently active window.
std::string CurrentWindowManager::getCurrentPid()
{

	if (!activeBackend)
		return "No backend";

	std::string curr = activeBackend->getCurrentPid();
	return curr;
}

// A singular function to return title of currently active window. Does platform specific
// calling and validating automatically
std::string CurrentWindowManager::getCurrentTitle()
{
	if (!activeBackend)
		return "No backend";

	std::string curr = activeBackend->getCurrentTitle();
	return validateAndUpdateWindow_Cross(curr);
}

/*
	Sets the active window tracking backend by doing a series of checks
*/
void CurrentWindowManager::detectAndSetBackend()
{
	activeBackend = nullptr;
#ifdef __linux__

	std::string cmd = "echo $XDG_CURRENT_DESKTOP";

	std::string xdg = runSystemCommand(cmd);

	currentPlatform = xdg;

	Logger::log("XDG_CURRENT_DESKTOP = '" + xdg + "'");
	Logger::log("Detected platform = '" + currentPlatform + "'");
#endif

#ifdef _WIN32
	currentPlatform = "Windows";
#endif
#ifdef __APPLE__
	currentPlatform = "Apple";
#endif

	Logger::log("Detected environment: " + currentPlatform);

	bool allowCustom = AppState::configManager.getConfig("allow-custom-backends", false);

	for (auto &backend : std::views::reverse(registeredBackends))
	{
		if (!backend.matchesEnvironment(currentPlatform))
			continue;
		bool isNative = backend.nativeBackend;
		if (!allowCustom && !isNative)
		{
			continue;
		}

		Logger::log("Trying backend: " + backend.name);
		backend.initialize();
		activeBackend = &backend;

		Logger::log("Selected backend: " + backend.name);
		return;
	}
	Logger::log("Failed to find usable backend");

	Logger::log("Failed to find usable backend");
}