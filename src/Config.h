#pragma once
#include <cstdint>
#include <string>

struct PluginConfig {
	// [General]
	bool debugMode = false;
	bool logToFile = true;
	uint32_t toggleKey = 0x09; // VK_TAB
	bool holdToShow = true; // native SA-MP fidelity (hold key); false = toggle
	bool enableWelcomeMessage = true;

	// [Appearance]
	float windowWidth = 840.0f;
	float windowHeight = 620.0f;
	float windowAlpha = 0.96f;
	bool showCountryFlags = true;
	bool showPingIndicators = true;
	int defaultSortColumn = 3; // 0=ID, 1=Country, 2=Name, 3=Score, 4=Ping
	bool defaultSortAscending = false;

	// [Networking]
	uint32_t scoresUpdateIntervalMs = 1000;
	bool periodicSyncWithPlayerPool = true;
	bool allowPlayerClickOnDoubleClick = true;
	bool autoDetectCountry = true;
	std::string defaultCountryCode = "US";
};

class ConfigManager {
public:
	static ConfigManager& Get();

	void Load();
	void Save();

	const PluginConfig& Config() const { return m_config; }
	PluginConfig& Config() { return m_config; }

	const std::string& GetConfigPath() const { return m_configPath; }
	const std::string& GetJsonPath() const { return m_configPath; }
	const std::string& GetIniPath() const { return m_configPath; }

private:
	ConfigManager();
	void EnsureDefaultsExist();

	PluginConfig m_config;
	std::string m_configPath;
};
