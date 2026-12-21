#include "uiEventBridge.hpp"
#include "HPRInterpreter.hpp"
#include "appEvents.hpp"
#include "appState.hpp"
#include "extensionManager.hpp"
#include "limitsManager.hpp"
#include "logger.hpp"
#include "netUtilities.hpp"
#include "slint-interpreter.h"
#include "telemetryManager.hpp"
#include "updateManager.hpp"
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <thread>
#include <vector>

// Slint stuff
#include "app-window.h"
#include <slint.h>

#ifdef _WIN32
#include <windows.h>
#endif

namespace
{
const std::string FIREBASE_HOST = "humanpatternrecorder-default-rtdb.firebaseio.com";

struct DonorEntryData
{
	std::string name;
	std::string date;
	double amount = 0.0;
	int index = 0;
};

struct PreviousGoalData
{
	std::string month;
	double total = 0.0;
	double received = 0.0;
	int index = 0;
};

struct DonationPayload
{
	double total = 0.0;
	double received = 0.0;
	std::string currency = "$";
	std::string message;
	std::string currentMonth;
	std::string errorMsg;
	std::vector<DonorEntryData> donors;
	std::vector<PreviousGoalData> previousGoals;
};

bool extractJsonNumber(const std::string &json, const std::string &key, double &outVal)
{
	std::string needle = "\"" + key + "\"";
	size_t pos = json.find(needle);
	if (pos == std::string::npos)
		return false;
	pos = json.find(':', pos + needle.size());
	if (pos == std::string::npos)
		return false;
	++pos;
	while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
		++pos;
	char *endPtr = nullptr;
	double val = std::strtod(json.c_str() + pos, &endPtr);
	if (endPtr == json.c_str() + pos)
		return false;
	outVal = val;
	return true;
}

bool extractJsonString(const std::string &json, const std::string &key, std::string &outVal)
{
	std::string needle = "\"" + key + "\"";
	size_t pos = json.find(needle);
	if (pos == std::string::npos)
		return false;
	pos = json.find(':', pos + needle.size());
	if (pos == std::string::npos)
		return false;
	++pos;
	while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos])))
		++pos;
	if (pos >= json.size() || json[pos] != '"')
		return false;
	++pos;
	std::string result;
	while (pos < json.size() && json[pos] != '"')
	{
		if (json[pos] == '\\' && pos + 1 < json.size())
		{
			char next = json[++pos];
			switch (next)
			{
			case 'n': result.push_back('\n'); break;
			case 'r': result.push_back('\r'); break;
			case 't': result.push_back('\t'); break;
			case '"': result.push_back('"'); break;
			case '\\': result.push_back('\\'); break;
			case '/': result.push_back('/'); break;
			default: result.push_back(next); break;
			}
		}
		else
		{
			result.push_back(json[pos]);
		}
		++pos;
	}
	outVal = std::move(result);
	return true;
}

void extractDonors(const std::string &json, std::vector<DonorEntryData> &outDonors)
{
	outDonors.clear();
	std::string needle = "\"donors\"";
	size_t pos = json.find(needle);
	if (pos == std::string::npos)
		return;
	pos = json.find('{', pos + needle.size());
	if (pos == std::string::npos)
		return;

	// Find matching closing brace for the "donors" object
	size_t endPos = pos + 1;
	int depth = 1;
	bool inString = false;
	while (endPos < json.size() && depth > 0)
	{
		char c = json[endPos];
		if (inString)
		{
			if (c == '\\' && endPos + 1 < json.size())
				++endPos;
			else if (c == '"')
				inString = false;
		}
		else
		{
			if (c == '"')
				inString = true;
			else if (c == '{')
				++depth;
			else if (c == '}')
				--depth;
		}
		++endPos;
	}
	if (depth != 0)
		return;

	const std::string donorsObj = json.substr(pos + 1, (endPos - 1) - (pos + 1));

	// Iterate each child "{ ... }" entry inside donorsObj
	size_t cursor = 0;
	while (cursor < donorsObj.size())
	{
		size_t objStart = donorsObj.find('{', cursor);
		if (objStart == std::string::npos)
			break;
		size_t objEnd = objStart + 1;
		int objDepth = 1;
		bool objInStr = false;
		while (objEnd < donorsObj.size() && objDepth > 0)
		{
			char c = donorsObj[objEnd];
			if (objInStr)
			{
				if (c == '\\' && objEnd + 1 < donorsObj.size())
					++objEnd;
				else if (c == '"')
					objInStr = false;
			}
			else
			{
				if (c == '"')
					objInStr = true;
				else if (c == '{')
					++objDepth;
				else if (c == '}')
					--objDepth;
			}
			++objEnd;
		}
		if (objDepth != 0)
			break;

		std::string entryJson = donorsObj.substr(objStart, objEnd - objStart);
		DonorEntryData entry;
		extractJsonString(entryJson, "name", entry.name);
		extractJsonString(entryJson, "date", entry.date);
		extractJsonNumber(entryJson, "amount", entry.amount);
		double idxVal = 0.0;
		extractJsonNumber(entryJson, "index", idxVal);
		entry.index = static_cast<int>(idxVal);
		if (!entry.name.empty())
			outDonors.push_back(std::move(entry));

		cursor = objEnd;
	}

	std::sort(outDonors.begin(), outDonors.end(),
			  [](const DonorEntryData &a, const DonorEntryData &b)
			  { return a.index > b.index; });
}

std::string stripNestedJsonObjects(const std::string &json)
{
	std::string out;
	out.reserve(json.size());
	int depth = 0;
	bool inString = false;
	for (size_t i = 0; i < json.size(); ++i)
	{
		char c = json[i];
		if (inString)
		{
			if (depth <= 1)
				out.push_back(c);
			if (c == '\\' && i + 1 < json.size())
			{
				++i;
				if (depth <= 1)
					out.push_back(json[i]);
			}
			else if (c == '"')
			{
				inString = false;
			}
			continue;
		}
		if (c == '"')
		{
			inString = true;
			if (depth <= 1)
				out.push_back(c);
		}
		else if (c == '{')
		{
			++depth;
			if (depth == 1)
				out.push_back(c);
		}
		else if (c == '}')
		{
			if (depth == 1)
				out.push_back(c);
			if (depth > 0)
				--depth;
		}
		else if (depth <= 1)
		{
			out.push_back(c);
		}
	}
	return out;
}

void extractPreviousGoals(const std::string &json, std::vector<PreviousGoalData> &outGoals)
{
	outGoals.clear();
	std::string needle = "\"previousGoals\"";
	size_t pos = json.find(needle);
	if (pos == std::string::npos)
		return;
	pos = json.find('{', pos + needle.size());
	if (pos == std::string::npos)
		return;

	size_t endPos = pos + 1;
	int depth = 1;
	bool inString = false;
	while (endPos < json.size() && depth > 0)
	{
		char c = json[endPos];
		if (inString)
		{
			if (c == '\\' && endPos + 1 < json.size())
				++endPos;
			else if (c == '"')
				inString = false;
		}
		else
		{
			if (c == '"')
				inString = true;
			else if (c == '{')
				++depth;
			else if (c == '}')
				--depth;
		}
		++endPos;
	}
	if (depth != 0)
		return;

	const std::string goalsObj = json.substr(pos + 1, (endPos - 1) - (pos + 1));

	size_t cursor = 0;
	while (cursor < goalsObj.size())
	{
		size_t objStart = goalsObj.find('{', cursor);
		if (objStart == std::string::npos)
			break;
		size_t objEnd = objStart + 1;
		int objDepth = 1;
		bool objInStr = false;
		while (objEnd < goalsObj.size() && objDepth > 0)
		{
			char c = goalsObj[objEnd];
			if (objInStr)
			{
				if (c == '\\' && objEnd + 1 < goalsObj.size())
					++objEnd;
				else if (c == '"')
					objInStr = false;
			}
			else
			{
				if (c == '"')
					objInStr = true;
				else if (c == '{')
					++objDepth;
				else if (c == '}')
					--objDepth;
			}
			++objEnd;
		}
		if (objDepth != 0)
			break;

		std::string entryJson = goalsObj.substr(objStart, objEnd - objStart);
		PreviousGoalData entry;
		extractJsonString(entryJson, "month", entry.month);
		extractJsonNumber(entryJson, "totalAmount", entry.total);
		extractJsonNumber(entryJson, "receivedAmount", entry.received);
		double idxVal = 0.0;
		extractJsonNumber(entryJson, "index", idxVal);
		entry.index = static_cast<int>(idxVal);
		if (!entry.month.empty())
			outGoals.push_back(std::move(entry));

		cursor = objEnd;
	}

	std::sort(outGoals.begin(), outGoals.end(),
			  [](const PreviousGoalData &a, const PreviousGoalData &b)
			  { return a.index > b.index; });
}

DonationPayload fetchDonationPayload()
{
	DonationPayload data;
	auto response = NativeNet::httpGet(FIREBASE_HOST, "/donation.json", true, {});
	const std::string &body = response.first;
	int status = response.second;

	if (status != 200 || body.empty() || body == "null")
	{
		data.errorMsg = "Could not load donation data (offline or unavailable).";
		return data;
	}

	const std::string topLevel = stripNestedJsonObjects(body);
	bool hasTotal = extractJsonNumber(topLevel, "totalAmount", data.total);
	bool hasReceived = extractJsonNumber(topLevel, "receivedAmount", data.received);
	extractJsonString(topLevel, "currency", data.currency);
	extractJsonString(topLevel, "message", data.message);
	extractJsonString(topLevel, "currentMonth", data.currentMonth);
	extractDonors(body, data.donors);
	extractPreviousGoals(body, data.previousGoals);
	if (!hasTotal || !hasReceived)
	{
		data.errorMsg = "Donation data format is invalid.";
	}
	return data;
}


std::string jsonEscape(const std::string &input)
{
	std::string output = "";
	for (char c : input)
	{
		if (c == '"')
			output += "\\\"";
		else if (c == '\\')
			output += "\\\\";
		else if (c == '\b')
			output += "\\b";
		else if (c == '\f')
			output += "\\f";
		else if (c == '\n')
			output += "\\n";
		else if (c == '\r')
			output += "\\r";
		else if (c == '\t')
			output += "\\t";
		else if (static_cast<unsigned char>(c) < 32)
		{
			std::ostringstream ss;
			ss << "\\u" << std::setfill('0') << std::setw(4) << std::hex << (int)c;
			output += ss.str();
		}
		else
		{
			output += c;
		}
	}
	return output;
}

/*
	Converts slint's keycodes to normalized keycodes
*/
std::string normalizeKey(const std::string &key)
{
	if (key == "\u0011" || key == "up")
		return "up";
	if (key == "\u0012" || key == "down")
		return "down";
	if (key == "\u0013" || key == "left")
		return "left";
	if (key == "\u0014" || key == "right")
		return "right";
	if (key == " " || key == "space")
		return "space";
	if (key == "\r" || key == "\n" || key == "enter" || key == "return")
		return "enter";
	if (key == "\u001b" || key == "escape" || key == "esc")
		return "escape";
	if (key == "\t" || key == "tab")
		return "tab";
	if (key == "\u0008" || key == "\b" || key == "backspace")
		return "backspace";
	if (key == "\u007f" || key == "delete" || key == "del")
		return "delete";
	if (key == "\u0010" || key == "shift")
		return "shift";
	if (key == "\u0015" || key == "control" || key == "ctrl")
		return "control";
	if (key == "\u0016" || key == "alt")
		return "alt";
	return key;
}
} // namespace

// CONSTRUCTOR FOR *COMPILED* UI
UiEventBridge::UiEventBridge(slint::ComponentHandle<MainWindow> &ui, ExtensionManager *extMgr,
							 HPRInterpreter *interpreter)
{
	if (extMgr)
		this->extManager = extMgr;

	if (interpreter)
		this->interpreter = interpreter;

	auto mgr = extManager ? extManager : AppState::extManager;
	if (mgr)
	{
		mgr->compiledUiWeak = ui;
		ui->on_uiPopupButtonClicked_S(
			[mgr](int btn)
			{
				if (mgr->currentPopupCallback)
				{
					auto cb = mgr->currentPopupCallback;
					mgr->currentPopupCallback = nullptr;
					cb(btn);
				}

				std::lock_guard<std::mutex> lock(mgr->queueMutex);
				if (!mgr->popupQueue.empty())
				{
					mgr->showNextPopup_Unlocked();
				}
				else
				{
					mgr->isPopupActive = false;
				}
			});
	}

	// Connect to event hub
	init();

	ui->on_loadHistoricalData_Singular(
		[](slint::SharedString dateFromUi)
		{
			// convert to cpp string
			std::string requestedDate = std::string(dateFromUi);

			// Emit the signal that we need to load data
			EventHub::emit(Event::LOAD_DATABASE_SINGULAR, DatabaseDate_Singular{requestedDate});
		});

	ui->on_loadHistoricalData_Number(
		[](int days, slint::SharedString mode)
		{
			std::string modeStr = std::string(mode);
			// Emit the signal that we need to load data
			EventHub::emit(Event::LOAD_DATABASE_NUMBER, DatabaseDate_Number{days, modeStr});
		});

	ui->on_loadHistoricalData_Range(
		[](slint::SharedString dateFrom, slint::SharedString dateTo, slint::SharedString mode)
		{
			std::string dateFromStr = std::string(dateFrom);
			std::string dateToStr = std::string(dateTo);
			std::string modeStr = std::string(mode);
			// Emit the signal that we need to load data
			EventHub::emit(Event::LOAD_DATABASE_RANGE, DatabaseDate_Range{dateFromStr, dateToStr, modeStr});
		});

	ui->on_loadLiveData(
		[this]()
		{
			// No need for event hub
			this->showLiveData();
		});

	ui->on_tabViewClicked([this]() { this->tabViewClicked(); });

	ui->on_siteViewClicked([this]() { this->siteViewClicked(); });

	ui->on_rawViewClicked([this]() { this->rawViewClicked(); });

	ui->on_filterViewClicked([this]() { this->filterViewClicked(); });

	if (extManager)
	{
		ui->on_refreshExtensions([this]() { std::thread([this]() { extManager->refresh(); }).detach(); });
		ui->on_disableExtension(
			[this](slint::SharedString author, slint::SharedString name)
			{
				std::thread([this, auth = std::string(author), nm = std::string(name)]()
							{ extManager->unloadExtension(auth, nm); })
					.detach();
			});
		ui->on_reloadExtension(
			[this](slint::SharedString author, slint::SharedString name)
			{
				std::thread([this, auth = std::string(author), nm = std::string(name)]()
							{ extManager->reloadExtension(auth, nm); })
					.detach();
			});
		ui->on_actionExtension([this](slint::SharedString author, slint::SharedString name)
							   { extManager->callActionFunction(std::string(author), std::string(name)); });
	}

	// no need to do shit in compiled mode

	// if (interpreter)
	// {
	//     ui->on_reloadUi([this]()
	//     {
	//         slint::invoke_from_event_loop([this]()
	//         {
	//             this->interpreter->reload();
	//         });
	//     });
	// }

	ui->on_setLimit(
		[](slint::SharedString appName, int minutes)
		{
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			if (AppState::limitsManager)
			{
				AppState::limitsManager->setLimit(std::string(appName), minutes);
			}
		});

	ui->on_setGoal(
		[](slint::SharedString appName, int minutes)
		{
			std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
			if (AppState::limitsManager)
			{
				AppState::limitsManager->setGoal(std::string(appName), minutes);
			}
		});

	ui->on_setConfig(
		[this](slint::SharedString paramName, slint::SharedString value)
		{
			std::string param = std::string(paramName);
			std::string val = std::string(value);
			AppState::configManager.setConfig(param, val);

			if (param == "track-apps")
				appTrackingToggled(val == "true");
			else if (param == "track-browser")
				browserTrackingToggled(val == "true");
			else if (param == "track-projects")
				projectTrackingToggled(val == "true");
		});

	ui->on_dismissContinentPrompt(
		[]()
		{
			AppState::configManager.setConfig("continent-prompt-answered", std::string("true"));
			AppState::configManager.markContinentPromptAnswered();
			Logger::log("[Demographics] User dismissed continent prompt.");
		});

	ui->on_submitContinentPrompt(
		[](slint::SharedString continent)
		{
			AppState::configManager.setConfig("continent-prompt-answered", std::string("true"));
			AppState::configManager.markContinentPromptAnswered();
			std::string continentStr = std::string(continent);
			Logger::log("[Demographics] User submitted continent: " + continentStr);
			std::thread([continentStr]() { TelemetryManager::sendDemographicContinent(continentStr); }).detach();
		});

	ui->on_loadInsights(
		[this]()
		{
			int days = AppState::configManager.getConfig("pattern-days", 7);
			std::thread([days]() { EventHub::emit(Event::LOAD_PATTERNS_DATA, PatternDataRequest{days}); }).detach();
		});

	ui->on_openKofi(
		[this]()

		{
// Open webbrowser
#ifdef _WIN32
			ShellExecuteA(nullptr, "open", "https://ko-fi.com/Plexescor", nullptr, nullptr, SW_SHOWNORMAL);
#else
			int lol = system("xdg-open https://ko-fi.com/Plexescor &");
#endif
		});

	auto compiledDonationWeak = slint::ComponentWeakHandle<MainWindow>(ui);
	ui->on_fetchDonationInfo(
		[compiledDonationWeak]()
		{
			if (auto handle = compiledDonationWeak.lock())
			{
				(*handle)->set_donationLoading_S(true);
				(*handle)->set_donationError_S("");
			}

			std::thread(
				[compiledDonationWeak]()
				{
					DonationPayload data = fetchDonationPayload();
					slint::invoke_from_event_loop(
						[compiledDonationWeak, data]()
						{
							if (auto handle = compiledDonationWeak.lock())
							{
								(*handle)->set_donationLoading_S(false);
								if (!data.errorMsg.empty())
								{
									(*handle)->set_donationError_S(slint::SharedString(data.errorMsg));
									return;
								}
								(*handle)->set_donationError_S("");
								(*handle)->set_donationTotal_S(static_cast<float>(data.total));
								(*handle)->set_donationReceived_S(static_cast<float>(data.received));
								(*handle)->set_donationCurrency_S(slint::SharedString(data.currency));
								(*handle)->set_donationMessage_S(slint::SharedString(data.message));
								(*handle)->set_donationCurrentMonth_S(slint::SharedString(data.currentMonth));

								auto donorsModel = std::make_shared<slint::VectorModel<DonorEntry>>();
								for (const auto &d : data.donors)
								{
									DonorEntry row;
									row.name = slint::SharedString(d.name);
									row.amount = static_cast<float>(d.amount);
									row.date = slint::SharedString(d.date);
									row.index = d.index;
									donorsModel->push_back(row);
								}
								(*handle)->set_donationDonors_S(donorsModel);

								auto prevGoalsModel = std::make_shared<slint::VectorModel<PreviousGoalEntry>>();
								for (const auto &g : data.previousGoals)
								{
									PreviousGoalEntry row;
									row.month = slint::SharedString(g.month);
									row.total_amount = static_cast<float>(g.total);
									row.received_amount = static_cast<float>(g.received);
									row.index = g.index;
									prevGoalsModel->push_back(row);
								}
								(*handle)->set_donationPreviousGoals_S(prevGoalsModel);
							}
						});
				})
				.detach();
		});

	ui->on_openReleases(
		[this]()
		{
// Open webbrowser
#ifdef _WIN32
			ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR/releases", nullptr, nullptr,
						  SW_SHOWNORMAL);
#else
			int lol = system("xdg-open https://github.com/plexescor/HPR/releases &");
#endif
		});

	ui->on_openIssues(
		[this]()
		{
// Open webbrowser
#ifdef _WIN32
			ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR/issues", nullptr, nullptr, SW_SHOWNORMAL);
#else
			int lol = system("xdg-open https://github.com/plexescor/HPR/issues &");
#endif
		});
	ui->on_openHprStore(
		[this]()
		{
			std::string text =
				"HPR-Store: Official Extension & Theme Store Manager for HPR\n"
				"Browse, install, update, and manage extensions and custom UI themes directly inside HPR.\n"
				"Requires HPR v0.9.7+ and 'Allow Extensions to Load Native Libraries' setting enabled.\n"
				"Would you like to open the HPR-Store repository page to download and install it?";
			auto mgr = extManager ? extManager : AppState::extManager;
			if (mgr)
			{
				mgr->showUiPopup(text, "CANCEL", "OPEN STORE", false,
								 [](int btn)
								 {
									 if (btn == 1)
									 {
#ifdef _WIN32
										 ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR-Store",
													   nullptr, nullptr, SW_SHOWNORMAL);
#else
							int idc = system("xdg-open https://github.com/plexescor/HPR-Store &");
#endif
									 }
								 });
			}
		});

	ui->on_updateHprClicked(
		[]()
		{
			if (AppState::updateManager)
			{
				AppState::updateManager->promptUserForUpdate();
			}
		});

	ui->on_start_drag(
		[]()
		{
#ifdef _WIN32
			HWND hwnd = FindWindowW(nullptr, L"HPR");
			if (hwnd)
			{
				ReleaseCapture();
				SendMessage(hwnd, WM_SYSCOMMAND, 0xF012, 0);
				PostMessage(hwnd, WM_LBUTTONUP, 0, 0);
			}
#endif
		});

	slint::ComponentWeakHandle<MainWindow> weak_ui(ui);
	ui->on_minimize_window(
		[weak_ui]()
		{
			if (auto handle = weak_ui.lock())
			{
				(*handle)->hide();
			}
		});

	ui->on_close_window(
		[weak_ui]()
		{
			if (auto handle = weak_ui.lock())
			{
				(*handle)->hide();
			}
		});

	ui->on_gainedFocus(
		[weak_ui]()
		{
			if (auto handle = weak_ui.lock())
			{
				(*handle)->window().request_redraw();
			}	
		}
	);

	ui->on_miscKeyPressed_S(
		[this](slint::SharedString key)
		{
			std::string k = std::string(key);
			std::string normalized = normalizeKey(k);
			Logger::log("[UIEventBridge] miscKeyPressed_S (compiled): '" + k + "' -> '" + normalized + "'");
			EventHub::emit("MISC_KEY_PRESSED", CppValue(CppValue::Type::String, normalized));
		});

	ui->on_miscKeyReleased_S(
		[this](slint::SharedString key)
		{
			std::string k = std::string(key);
			std::string normalized = normalizeKey(k);
			Logger::log("[UIEventBridge] miscKeyReleased_S (compiled): '" + k + "' -> '" + normalized + "'");
			EventHub::emit("MISC_KEY_RELEASED", CppValue(CppValue::Type::String, normalized));
		});

	// ui->on_themeSelected([this](slint::SharedString themeName)
	// {
	//     themeName = std::string(themeName);
	//     std::string path;
	//     path = AppState::themeManager.getPathByName(opt_name.value());
	//     this->interpreter->reload();
	// });

	// ui->on_themeApply([this](slint::SharedString themeName)
	// {
	//     themeName = std::string(themeName);
	//     std::string path;
	//     path = AppState::themeManager.getPathByName(opt_name.value());
	//     this->interpreter->reload();
	// });

	ui->on_openUrl(
		[](slint::SharedString url)
		{
			std::string urlStr = std::string(url);
#ifdef _WIN32
			ShellExecuteA(nullptr, "open", urlStr.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
			std::string cmd = "xdg-open " + urlStr + " &";
			int idc = system(cmd.c_str());
#endif
		});

	ui->on_sendFeedback(
		[weak_ui](slint::SharedString email, slint::SharedString message)
		{
			std::thread(
				[weak_ui, emailStr = std::string(email), msgStr = std::string(message)]()
				{
					auto now = std::chrono::system_clock::now();
					uint64_t ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

#ifdef _WIN32
					std::string osStr = "Windows";
					std::string compStr = "";
#else
					std::string osStr = "Linux";
					const char *xdg = std::getenv("XDG_CURRENT_DESKTOP");
					std::string compStr = xdg ? xdg : "Unknown";
#endif

					std::string body = "{\"email\":\"" + jsonEscape(emailStr) + "\",\"message\":\"" +
									   jsonEscape(msgStr) + "\",\"timestamp\":" + std::to_string(ts) +
									   ",\"version\":\"" + jsonEscape(AppState::APP_VERSION) + "\",\"os\":\"" +
									   jsonEscape(osStr) + "\"";
					if (!compStr.empty())
					{
						body += ",\"compositor\":\"" + jsonEscape(compStr) + "\"";
					}
					body += "}";

					std::map<std::string, std::string> headers = {{"Content-Type", "application/json"}};

					auto response = NativeNet::httpPost(FIREBASE_HOST, "/feedback.json", body, true, headers);
					bool success = response.second >= 200 && response.second < 300;
					std::string errMsg = success ? "" : "HTTP error " + std::to_string(response.second);

					slint::invoke_from_event_loop(
						[weak_ui, success, errMsg]()
						{
							if (auto handle = weak_ui.lock())
							{
								(*handle)->set_is_sending_feedback(false);
								(*handle)->set_feedbackSuccess(success);
								(*handle)->set_feedbackErrorMsg(slint::SharedString(errMsg));
								(*handle)->set_showFeedbackResultPrompt(true);
								if (success)
								{
									(*handle)->set_feedbackMessage("");
								}
							}
						});
				})
				.detach();
		});
}

// CONSTRUCTOR FOR *INTERPRETED* UI
UiEventBridge::UiEventBridge(slint::ComponentHandle<slint::interpreter::ComponentInstance> &ui,
							 ExtensionManager *extMgr, HPRInterpreter *interpreter)
{
	if (extMgr)
		this->extManager = extMgr;

	if (interpreter)
		this->interpreter = interpreter;

	auto mgr = extManager ? extManager : AppState::extManager;
	if (mgr)
	{
		mgr->interpretedUiWeak = ui;
		ui->set_callback("uiPopupButtonClicked_S",
						 [mgr](auto args) -> slint::interpreter::Value
						 {
							 if (args.size() > 0)
							 {
								 auto opt_btn = args[0].to_number();
								 if (opt_btn.has_value())
								 {
									 int btn = static_cast<int>(opt_btn.value());
									 if (mgr->currentPopupCallback)
									 {
										 auto cb = mgr->currentPopupCallback;
										 mgr->currentPopupCallback = nullptr;
										 cb(btn);
									 }

									 std::lock_guard<std::mutex> lock(mgr->queueMutex);
									 if (!mgr->popupQueue.empty())
									 {
										 mgr->showNextPopup_Unlocked();
									 }
									 else
									 {
										 mgr->isPopupActive = false;
									 }
								 }
							 }
							 return slint::interpreter::Value();
						 });
	}

	// Connect to event hub
	init();

	ui->set_callback("loadHistoricalData_Singular",
					 [](auto args) -> slint::interpreter::Value
					 {
						 // args is std::span<const slint::interpreter::Value>
						 if (args.size() > 0)
						 {
							 // Safely convert the interpreter value to an optional
							 // SharedString
							 auto opt_str = args[0].to_string();

							 if (opt_str.has_value())
							 {
								 // Dereference the optional to get the SharedString,
								 // then cast to std::string
								 std::string requestedDate = std::string(opt_str.value());

								 EventHub::emit(Event::LOAD_DATABASE_SINGULAR, DatabaseDate_Singular{requestedDate});
							 }
						 }
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("loadHistoricalData_Number",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 1)
						 {
							 auto opt_days = args[0].to_number();
							 auto opt_mode = args[1].to_string();
							 if (opt_days.has_value() && opt_mode.has_value())
							 {
								 int days = static_cast<int>(opt_days.value());
								 std::string modeStr = std::string(opt_mode.value());

								 EventHub::emit(Event::LOAD_DATABASE_NUMBER, DatabaseDate_Number{days, modeStr});
							 }
						 }
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("loadHistoricalData_Range",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 2)
						 {
							 auto opt_dateFrom = args[0].to_string();
							 auto opt_dateTo = args[1].to_string();
							 auto opt_mode = args[2].to_string();
							 if (opt_dateFrom.has_value() && opt_dateTo.has_value() && opt_mode.has_value())
							 {
								 std::string dateFromStr = std::string(opt_dateFrom.value());
								 std::string dateToStr = std::string(opt_dateTo.value());
								 std::string modeStr = std::string(opt_mode.value());

								 EventHub::emit(Event::LOAD_DATABASE_RANGE,
												DatabaseDate_Range{dateFromStr, dateToStr, modeStr});
							 }
						 }
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("loadLiveData",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 // No need for event hub
						 this->showLiveData();
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("tabViewClicked",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 // No need for event hub
						 this->tabViewClicked();
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("siteViewClicked",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 // No need for event hub
						 this->siteViewClicked();
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("rawViewClicked",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 // No need for event hub
						 this->rawViewClicked();
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("filterViewClicked",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 // No need for event hub
						 this->filterViewClicked();
						 return slint::interpreter::Value(); // void return
					 });

	if (interpreter)
	{
		ui->set_callback("reloadUi",
						 [this](auto args) -> slint::interpreter::Value
						 {
							 slint::invoke_from_event_loop(
								 [this]()
								 {
									 std::string savedTheme =
										 AppState::configManager.getConfig("custom-theme", std::string("Default"));
									 std::string path = "";
									 if (savedTheme != "Default" &&
										 AppState::themeManager.availableThemes_Bare.contains(savedTheme))
									 {
										 path = AppState::themeManager.availableThemes_Bare[savedTheme];
									 }
									 this->interpreter->reload(path);
								 });
							 return slint::interpreter::Value(); // void return
						 });
	}

	if (extManager)
	{
		ui->set_callback("refreshExtensions",
						 [this](auto args) -> slint::interpreter::Value
						 {
							 std::thread([this]() { extManager->refresh(); }).detach();
							 return slint::interpreter::Value();
						 });

		ui->set_callback(
			"disableExtension",
			[this](auto args) -> slint::interpreter::Value
			{
				if (args.size() > 1)
				{
					auto opt_author = args[0].to_string();
					auto opt_name = args[1].to_string();
					if (opt_author.has_value() && opt_name.has_value())
					{
						std::thread([this, auth = std::string(opt_author.value()), nm = std::string(opt_name.value())]()
									{ extManager->unloadExtension(auth, nm); })
							.detach();
					}
				}
				return slint::interpreter::Value();
			});

		ui->set_callback(
			"reloadExtension",
			[this](auto args) -> slint::interpreter::Value
			{
				if (args.size() > 1)
				{
					auto opt_author = args[0].to_string();
					auto opt_name = args[1].to_string();
					if (opt_author.has_value() && opt_name.has_value())
					{
						std::thread([this, auth = std::string(opt_author.value()), nm = std::string(opt_name.value())]()
									{ extManager->reloadExtension(auth, nm); })
							.detach();
					}
				}
				return slint::interpreter::Value();
			});

		ui->set_callback("actionExtension",
						 [this](auto args) -> slint::interpreter::Value
						 {
							 if (args.size() > 1)
							 {
								 auto opt_author = args[0].to_string();
								 auto opt_name = args[1].to_string();
								 if (opt_author.has_value() && opt_name.has_value())
								 {
									 extManager->callActionFunction(std::string(opt_author.value()),
																	std::string(opt_name.value()));
								 }
							 }
							 return slint::interpreter::Value();
						 });
	}

	ui->set_callback("setLimit",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 1)
						 {
							 auto opt_name = args[0].to_string();
							 auto opt_mins = args[1].to_number();
							 if (opt_name.has_value() && opt_mins.has_value())
							 {
								 std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
								 if (AppState::limitsManager)
								 {
									 AppState::limitsManager->setLimit(std::string(opt_name.value()),
																	   (int)opt_mins.value());
								 }
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("setGoal",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 1)
						 {
							 auto opt_name = args[0].to_string();
							 auto opt_mins = args[1].to_number();
							 if (opt_name.has_value() && opt_mins.has_value())
							 {
								 std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
								 if (AppState::limitsManager)
								 {
									 AppState::limitsManager->setGoal(std::string(opt_name.value()),
																	  (int)opt_mins.value());
								 }
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("setConfig",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 1)
						 {
							 auto opt_name = args[0].to_string();
							 auto opt_val = args[1].to_string();
							 if (opt_name.has_value() && opt_val.has_value())
							 {
								 std::string param = std::string(opt_name.value());
								 std::string val = std::string(opt_val.value());
								 AppState::configManager.setConfig(param, val);
								 
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback(
		"dismissContinentPrompt",
		[](auto args) -> slint::interpreter::Value
		{
			AppState::configManager.setConfig("continent-prompt-answered", std::string("true"));
			AppState::configManager.markContinentPromptAnswered();
			Logger::log("[Demographics] User dismissed continent prompt.");
			return slint::interpreter::Value();
		});

	ui->set_callback(
		"submitContinentPrompt",
		[](auto args) -> slint::interpreter::Value
		{
			if (args.size() > 0)
			{
				auto opt_continent = args[0].to_string();
				if (opt_continent.has_value())
				{
					std::string continentStr = std::string(opt_continent.value());
					AppState::configManager.setConfig("continent-prompt-answered", std::string("true"));
					AppState::configManager.markContinentPromptAnswered();
					Logger::log("[Demographics] User submitted continent: " + continentStr);
					std::thread([continentStr]() { TelemetryManager::sendDemographicContinent(continentStr); }).detach();
				}
			}
			return slint::interpreter::Value();
		});

	ui->set_callback(
		"loadInsights",
		[this](auto args) -> slint::interpreter::Value
		{
			int days = AppState::configManager.getConfig("pattern-days", 7);
			std::thread([days]() { EventHub::emit(Event::LOAD_PATTERNS_DATA, PatternDataRequest{days}); }).detach();
			return slint::interpreter::Value();
		});

	ui->set_callback("refreshThemes",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 AppState::themeManager.reload();
						 return slint::interpreter::Value();
					 });

	ui->set_callback("themeSelected",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 0)
						 {
							 auto opt_name = args[0].to_string();
							 if (opt_name.has_value() && this->interpreter)
							 {
								 std::string themeName = std::string(opt_name.value());
								 if (auto mm = this->interpreter->getModelManager())
								 {
									 mm->setSelectedTheme(themeName);
								 }
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("themeApply",
					 [this](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 0)
						 {
							 auto opt_name = args[0].to_string();
							 if (opt_name.has_value() && this->interpreter)
							 {
								 std::string themeName = std::string(opt_name.value());
								 std::string themePath = "";
								 for (const auto &[key, path] : AppState::themeManager.availableThemes)
								 {
									 if (key.first == themeName)
									 {
										 themePath = path;
										 break;
									 }
								 }
								 if (!themePath.empty())
								 {
									 this->interpreter->reload(themePath);
									 AppState::configManager.setConfig("custom-theme", themeName);
								 }
								 else if (themeName == "Default" || themeName == "default")
								 {
									 this->interpreter->reload("");
									 AppState::configManager.setConfig("custom-theme", std::string("Default"));
								 }
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("openKofi",
					 [this](auto args) -> slint::interpreter::Value

					 {
// open browser
#ifdef _WIN32
						 ShellExecuteA(nullptr, "open", "https://ko-fi.com/Plexescor", nullptr, nullptr, SW_SHOWNORMAL);
#else
            int idc = system("xdg-open https://ko-fi.com/Plexescor &");
#endif
						 return slint::interpreter::Value(); // void return
					 });

	auto interpDonationWeak = slint::ComponentWeakHandle<slint::interpreter::ComponentInstance>(ui);
	ui->set_callback("fetchDonationInfo",
					 [interpDonationWeak](auto args) -> slint::interpreter::Value
					 {
						 if (auto handle = interpDonationWeak.lock())
						 {
							 (*handle)->set_property("donationLoading_S", true);
							 (*handle)->set_property("donationError_S", slint::SharedString(""));
						 }

						 std::thread(
							 [interpDonationWeak]()
							 {
								 DonationPayload data = fetchDonationPayload();
								 slint::invoke_from_event_loop(
									 [interpDonationWeak, data]()
									 {
										 if (auto handle = interpDonationWeak.lock())
										 {
											 (*handle)->set_property("donationLoading_S", false);
											 if (!data.errorMsg.empty())
											 {
												 (*handle)->set_property("donationError_S",
																		 slint::SharedString(data.errorMsg));
												 return;
											 }
											 (*handle)->set_property("donationError_S", slint::SharedString(""));
											 (*handle)->set_property("donationTotal_S", data.total);
											 (*handle)->set_property("donationReceived_S", data.received);
											 (*handle)->set_property("donationCurrency_S",
																	 slint::SharedString(data.currency));
											 (*handle)->set_property("donationMessage_S",
																	 slint::SharedString(data.message));
											 (*handle)->set_property("donationCurrentMonth_S",
																	 slint::SharedString(data.currentMonth));

											 auto donorsModel =
												 std::make_shared<slint::VectorModel<slint::interpreter::Value>>();
											 for (const auto &d : data.donors)
											 {
												 slint::interpreter::Struct row;
												 row.set_field("name", slint::SharedString(d.name));
												 row.set_field("amount", d.amount);
												 row.set_field("date", slint::SharedString(d.date));
												 row.set_field("index", static_cast<double>(d.index));
												 donorsModel->push_back(row);
											 }
											 (*handle)->set_property("donationDonors_S",
																	 slint::interpreter::Value(donorsModel));

											 auto prevGoalsModel =
												 std::make_shared<slint::VectorModel<slint::interpreter::Value>>();
											 for (const auto &g : data.previousGoals)
											 {
												 slint::interpreter::Struct row;
												 row.set_field("month", slint::SharedString(g.month));
												 row.set_field("total-amount", g.total);
												 row.set_field("received-amount", g.received);
												 row.set_field("index", static_cast<double>(g.index));
												 prevGoalsModel->push_back(row);
											 }
											 (*handle)->set_property("donationPreviousGoals_S",
																	 slint::interpreter::Value(prevGoalsModel));
										 }
									 });
							 })
							 .detach();
						 return slint::interpreter::Value();
					 });

	ui->set_callback("openReleases",
					 [this](auto args) -> slint::interpreter::Value
					 {
// open browser
#ifdef _WIN32
						 ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR/releases", nullptr, nullptr,
									   SW_SHOWNORMAL);
#else
            int idc = system("xdg-open https://github.com/plexescor/HPR/releases &");
#endif
						 return slint::interpreter::Value(); // void return
					 });

	ui->set_callback("openIssues",
					 [this](auto args) -> slint::interpreter::Value
					 {
// open browser
#ifdef _WIN32
						 ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR/issues", nullptr, nullptr,
									   SW_SHOWNORMAL);
#else
            int idc = system("xdg-open https://github.com/plexescor/HPR/issues &");
#endif
						 return slint::interpreter::Value(); // void return
					 });
	ui->set_callback("start_drag",
					 [](auto args) -> slint::interpreter::Value
					 {
#ifdef _WIN32
						 HWND hwnd = FindWindowW(nullptr, L"HPR");
						 if (hwnd)
						 {
							 ReleaseCapture();
							 SendMessage(hwnd, WM_SYSCOMMAND, 0xF012, 0);
							 PostMessage(hwnd, WM_LBUTTONUP, 0, 0);
						 }
#endif
						 return slint::interpreter::Value();
					 });

	slint::ComponentWeakHandle<slint::interpreter::ComponentInstance> weak_ui(ui);
	ui->set_callback("minimize_window",
					 [weak_ui](auto args) -> slint::interpreter::Value
					 {
						 if (auto handle = weak_ui.lock())
						 {
							 (*handle)->hide();
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("close_window",
					 [weak_ui](auto args) -> slint::interpreter::Value
					 {
						 if (auto handle = weak_ui.lock())
						 {
							 (*handle)->hide();
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("miscKeyPressed_S",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 0)
						 {
							 auto opt_key = args[0].to_string();
							 if (opt_key.has_value())
							 {
								 std::string k = std::string(opt_key.value());
								 std::string normalized = normalizeKey(k);
								 Logger::log("[UIEventBridge] miscKeyPressed_S (interpreted): '" + k + "' -> '" +
											 normalized + "'");
								 EventHub::emit("MISC_KEY_PRESSED", CppValue(CppValue::Type::String, normalized));
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("miscKeyReleased_S",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 0)
						 {
							 auto opt_key = args[0].to_string();
							 if (opt_key.has_value())
							 {
								 std::string k = std::string(opt_key.value());
								 std::string normalized = normalizeKey(k);
								 Logger::log("[UIEventBridge] miscKeyReleased_S (interpreted): '" + k + "' -> '" +
											 normalized + "'");
								 EventHub::emit("MISC_KEY_RELEASED", CppValue(CppValue::Type::String, normalized));
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback("openUrl",
					 [](auto args) -> slint::interpreter::Value
					 {
						 if (args.size() > 0)
						 {
							 auto opt_url = args[0].to_string();
							 if (opt_url.has_value())
							 {
								 std::string urlStr = std::string(opt_url.value());
#ifdef _WIN32
								 ShellExecuteA(nullptr, "open", urlStr.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
                    std::string cmd = "xdg-open " + urlStr + " &";
                    int idc = system(cmd.c_str());
#endif
							 }
						 }
						 return slint::interpreter::Value();
					 });

	ui->set_callback(
		"openHprStore",
		[this](auto) -> slint::interpreter::Value
		{
			std::string text =
				"HPR-Store: Official Extension & Theme Store Manager for HPR\n"
				"Browse, install, update, and manage extensions and custom UI themes directly inside HPR.\n"
				"Requires HPR v0.9.7+ and 'Allow Extensions to Load Native Libraries' setting enabled.\n"
				"Would you like to open the HPR-Store repository page to download and install it?";
			auto mgr = extManager ? extManager : AppState::extManager;
			if (mgr)
			{
				mgr->showUiPopup(text, "CANCEL", "OPEN STORE", false,
								 [](int btn)
								 {
									 if (btn == 1)
									 {
#ifdef _WIN32
										 ShellExecuteA(nullptr, "open", "https://github.com/plexescor/HPR-Store",
													   nullptr, nullptr, SW_SHOWNORMAL);
#else
									 int idc = system("xdg-open https://github.com/plexescor/HPR-Store &");
#endif
									 }
								 });
			}
			return slint::interpreter::Value();
		});

	ui->set_callback(
		"updateHprClicked",
		[](auto) -> slint::interpreter::Value
		{
			if (AppState::updateManager)
			{
				AppState::updateManager->promptUserForUpdate();
			}
			return slint::interpreter::Value();
		});
	
	slint::ComponentWeakHandle<slint::interpreter::ComponentInstance> weakUi(ui);

	ui->set_callback(
		"gainedFocus",
		[weakUi](auto) -> slint::interpreter::Value
		{
			if (auto handle = weakUi.lock())
			{
				(*handle)->window().request_redraw();
			}
			return slint::interpreter::Value();
    });

	ui->set_callback(
		"sendFeedback",
		[weak_ui](auto args) -> slint::interpreter::Value
		{
			if (args.size() > 1)
			{
				auto opt_email = args[0].to_string();
				auto opt_msg = args[1].to_string();
				if (opt_email.has_value() && opt_msg.has_value())
				{
					std::string email = std::string(*opt_email);
					std::string msg = std::string(*opt_msg);

					std::thread(
						[weak_ui, email, msg]()
						{
							auto now = std::chrono::system_clock::now();
							uint64_t ts =
								std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

#ifdef _WIN32
							std::string osStr = "Windows";
							std::string compStr = "";
#else
							std::string osStr = "Linux";
							const char *xdg = std::getenv("XDG_CURRENT_DESKTOP");
							std::string compStr = xdg ? xdg : "Unknown";
#endif

							std::string body = "{\"email\":\"" + jsonEscape(email) + "\",\"message\":\"" +
											   jsonEscape(msg) + "\",\"timestamp\":" + std::to_string(ts) +
											   ",\"version\":\"" + jsonEscape(AppState::APP_VERSION) + "\",\"os\":\"" +
											   jsonEscape(osStr) + "\"";
							if (!compStr.empty())
							{
								body += ",\"compositor\":\"" + jsonEscape(compStr) + "\"";
							}
							body += "}";

							std::map<std::string, std::string> headers = {{"Content-Type", "application/json"}};

							auto response = NativeNet::httpPost(FIREBASE_HOST, "/feedback.json", body, true, headers);
							bool success = response.second >= 200 && response.second < 300;
							std::string errMsg = success ? "" : "HTTP status " + std::to_string(response.second);

							slint::invoke_from_event_loop(
								[weak_ui, success, errMsg]()
								{
									if (auto handle = weak_ui.lock())
									{
										(*handle)->set_property("is-sending-feedback",
																slint::interpreter::Value(false));
										(*handle)->set_property("feedbackSuccess", slint::interpreter::Value(success));
										(*handle)->set_property("feedbackErrorMsg",
																slint::interpreter::Value(slint::SharedString(errMsg)));
										(*handle)->set_property("showFeedbackResultPrompt",
																slint::interpreter::Value(true));
										if (success)
										{
											(*handle)->set_property("feedbackMessage",
																	slint::interpreter::Value(slint::SharedString("")));
										}
									}
								});
						})
						.detach();
				}
			}
			return slint::interpreter::Value();
		});
}

UiEventBridge::~UiEventBridge()
{
	EventHub::disconnect(Event::HISTORY_LOADED_SINGULAR, loadDbSingularId);
	EventHub::disconnect(Event::HISTORY_LOADED_NUMBER, loadDbNumberId);
	EventHub::disconnect(Event::HISTORY_LOADED_RANGE, loadDbRangeId);
}

/*
	Initialiases the UiEventBridge and connects to various EventHub events
*/
void UiEventBridge::init()
{
	// -----------------------Connecting to the Event Hub
	// ----------------------------------------
	loadDbSingularId = EventHub::connect(Event::HISTORY_LOADED_SINGULAR,
										 [this](EventData data) { this->showHistoricalDataSingular(); });

	loadDbNumberId =
		EventHub::connect(Event::HISTORY_LOADED_NUMBER, [this](EventData data) { this->showHistoricalDataNumber(); });

	loadDbRangeId =
		EventHub::connect(Event::HISTORY_LOADED_RANGE, [this](EventData data) { this->showHistoricalDataRange(); });
}

/*
	Shows the already loaded single-day's historical data
*/
void UiEventBridge::showHistoricalDataSingular()
{
	// Make the current app state historical
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.currentView = AppState::CurrentView::HISTORICAL_SINGULAR;
}

/*
	Shows the already loaded N-Number of days' historical data
*/
void UiEventBridge::showHistoricalDataNumber()
{
	// Make the current app state historical
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.currentView = AppState::CurrentView::HISTORICAL_NUMBER;
}

/*
	Shows the already loaded range of days' historical data
*/
void UiEventBridge::showHistoricalDataRange()
{
	// Make the current app state historical
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.currentView = AppState::CurrentView::HISTORICAL_RANGE;
}

/*
	Shows the live (present) data
*/
void UiEventBridge::showLiveData()
{
	EventHub::emit(Event::LOAD_LIVE_DATA); // Tell everyone we need live data, so they can
										   // prepare it before we switch the view
	// Make the current app state live
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.currentView = AppState::CurrentView::LIVE;
}

/*
	Switch to detailed Tab-View in the browser usage breakdown panel in the Ui
*/
void UiEventBridge::tabViewClicked()
{
	// Make the current app state live
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.useTabView = true;
}

/*
	Switch to aliased and categorized Site-View in the browser usage breakdown panel in the Ui
*/
void UiEventBridge::siteViewClicked()
{
	// Make the current app state live
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.useTabView = false;
}

/*
	Switch to aliased and parsed filtered-View in the project usage breakdown panel in the Ui
*/
void UiEventBridge::filterViewClicked()
{
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.isRawProjectView = false;
}

/*
	Switch to raw, unaliased Raw-View in the project usage breakdown panel in the Ui
*/
void UiEventBridge::rawViewClicked()
{
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.isRawProjectView = true;
}

/*
	Toggles the tracking of Apps
*/
void UiEventBridge::appTrackingToggled(bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.trackApp = enabled;
}

/*
	Toggles the tracking of Browser Tabs
*/
void UiEventBridge::browserTrackingToggled(bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.trackTab = enabled;
}

/*
	Toggles the tracking of Projects
*/
void UiEventBridge::projectTrackingToggled(bool enabled)
{
	std::lock_guard<std::recursive_mutex> lock(AppState::stateMutex);
	AppState::state.trackProject = enabled;
}