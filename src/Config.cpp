#include "Config.h"
#include <windows.h>
#include "Logger.h"
#include <filesystem>
#include <format>
#include <fstream>
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using ordered_json = nlohmann::ordered_json;

ConfigManager& ConfigManager::Get()
{
	static ConfigManager instance;
	return instance;
}

ConfigManager::ConfigManager()
{
	char exePath[MAX_PATH] = { 0 };
	GetModuleFileNameA(NULL, exePath, MAX_PATH);
	fs::path p(exePath);
	m_configPath = (p.parent_path() / "brownturbo-scoreboard.json").string();

	EnsureDefaultsExist();
	Load();
}

void ConfigManager::EnsureDefaultsExist()
{
	if (fs::exists(m_configPath))
		return;

	Save();
}

void ConfigManager::Load()
{
	if (!fs::exists(m_configPath)) {
		EnsureDefaultsExist();
		return;
	}

	try {
		std::ifstream file(m_configPath);
		if (!file.is_open()) {
			ClientLog(LogLevel::Error, std::format("Failed to open configuration JSON '{}' for reading", m_configPath));
			return;
		}

		nlohmann::json cfgJSON = nlohmann::json::parse(file, nullptr, true, true);
		file.close();

		// [General]
		if (cfgJSON.contains("General") && cfgJSON["General"].is_object()) {
			const auto& gen = cfgJSON["General"];
			m_config.debugMode = gen.value("DebugMode", m_config.debugMode);
			m_config.logToFile = gen.value("LogToFile", m_config.logToFile);
			m_config.toggleKey = gen.value("ToggleKey", m_config.toggleKey);
			m_config.holdToShow = gen.value("HoldToShow", m_config.holdToShow);
			m_config.enableWelcomeMessage = gen.value("EnableWelcomeMessage", m_config.enableWelcomeMessage);
		}

		// [Appearance]
		if (cfgJSON.contains("Appearance") && cfgJSON["Appearance"].is_object()) {
			const auto& app = cfgJSON["Appearance"];
			m_config.windowWidth = app.value("WindowWidth", m_config.windowWidth);
			m_config.windowHeight = app.value("WindowHeight", m_config.windowHeight);
			m_config.windowAlpha = app.value("WindowAlpha", m_config.windowAlpha);
			m_config.showCountryFlags = app.value("ShowCountryFlags", m_config.showCountryFlags);
			m_config.showPingIndicators = app.value("ShowPingIndicators", m_config.showPingIndicators);
			m_config.defaultSortColumn = app.value("DefaultSortColumn", m_config.defaultSortColumn);
			m_config.defaultSortAscending = app.value("DefaultSortAscending", m_config.defaultSortAscending);
		}

		// [Networking]
		if (cfgJSON.contains("Networking") && cfgJSON["Networking"].is_object()) {
			const auto& net = cfgJSON["Networking"];
			m_config.scoresUpdateIntervalMs = net.value("ScoresUpdateIntervalMs", m_config.scoresUpdateIntervalMs);
			m_config.periodicSyncWithPlayerPool = net.value("PeriodicSyncWithPlayerPool", m_config.periodicSyncWithPlayerPool);
			m_config.allowPlayerClickOnDoubleClick = net.value("AllowPlayerClickOnDoubleClick", m_config.allowPlayerClickOnDoubleClick);
			m_config.autoDetectCountry = net.value("AutoDetectCountry", m_config.autoDetectCountry);
			m_config.defaultCountryCode = net.value("DefaultCountryCode", m_config.defaultCountryCode);
		}

		SetClientDebugMode(m_config.debugMode);
		SetLogToFile(m_config.logToFile);
		ClientLog(LogLevel::Info, std::format("Loaded JSON configuration from '{}' (DebugMode: {}, ToggleKey: {:#x})", m_configPath, m_config.debugMode, m_config.toggleKey));
	} catch (const std::exception& ex) {
		ClientLog(LogLevel::Error, std::format("Failed to parse configuration JSON '{}': {}", m_configPath, ex.what()));
	}
}

void ConfigManager::Save()
{
	ordered_json cfgJSON;

	cfgJSON["General"]["DebugMode"] = m_config.debugMode;
	cfgJSON["General"]["LogToFile"] = m_config.logToFile;
	cfgJSON["General"]["ToggleKey"] = m_config.toggleKey;
	cfgJSON["General"]["HoldToShow"] = m_config.holdToShow;
	cfgJSON["General"]["EnableWelcomeMessage"] = m_config.enableWelcomeMessage;

	cfgJSON["Appearance"]["WindowWidth"] = m_config.windowWidth;
	cfgJSON["Appearance"]["WindowHeight"] = m_config.windowHeight;
	cfgJSON["Appearance"]["WindowAlpha"] = m_config.windowAlpha;
	cfgJSON["Appearance"]["ShowCountryFlags"] = m_config.showCountryFlags;
	cfgJSON["Appearance"]["ShowPingIndicators"] = m_config.showPingIndicators;
	cfgJSON["Appearance"]["DefaultSortColumn"] = m_config.defaultSortColumn;
	cfgJSON["Appearance"]["DefaultSortAscending"] = m_config.defaultSortAscending;

	cfgJSON["Networking"]["ScoresUpdateIntervalMs"] = m_config.scoresUpdateIntervalMs;
	cfgJSON["Networking"]["PeriodicSyncWithPlayerPool"] = m_config.periodicSyncWithPlayerPool;
	cfgJSON["Networking"]["AllowPlayerClickOnDoubleClick"] = m_config.allowPlayerClickOnDoubleClick;
	cfgJSON["Networking"]["AutoDetectCountry"] = m_config.autoDetectCountry;
	cfgJSON["Networking"]["DefaultCountryCode"] = m_config.defaultCountryCode;

	std::ofstream file(m_configPath);
	if (file.is_open()) {
		file << cfgJSON.dump(4) << "\n";
		file.close();
		ClientLog(LogLevel::Info, std::format("Saved JSON configuration to '{}'", m_configPath));
	} else {
		ClientLog(LogLevel::Error, std::format("Failed to open '{}' for writing", m_configPath));
	}
}
