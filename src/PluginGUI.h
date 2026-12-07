#pragma once
#include <imgui.h>
#include "PlayerTracker.h"
#include <chrono>
#include <optional>
#include <string>

class PluginGUI {
public:
	PluginGUI(PlayerTracker& tracker);

	bool mainWindow;

	static void RequestOpenScoreboard();
	static void RequestCloseScoreboard();
	static void RequestToggleScoreboard();
	static void RequestSetEnabled(bool enabled);
	static void RequestStateSync();
	static PluginGUI* Instance();

	void init();
	void process();
	void ProcessPendingRequests();

	bool IsDisabled() const;
	void SetDisabled(bool disabled);
	bool SetEnabled(bool enabled);
	void SetTitleOverride(const std::string& title);
	void ClearTitleOverride();
	void SetFlagsVisibleOverride(std::optional<bool> show);
	void SetHoldModeOverride(std::optional<bool> hold);
	void SetPlayerClickEnabledOverride(std::optional<bool> enabled);
	bool EffectiveHoldToShow() const;
	bool EffectiveShowFlags() const;
	bool EffectivePlayerClickEnabled() const;
	void ResetServerOverrides();

	bool OpenScoreboard(bool force = false);
	void CloseScoreboard();
	void ToggleScoreboard();
	static bool IsOpen();
	static bool IsPlayerHiddenFromScoreboard(uint16_t playerId);

private:
	PlayerTracker& playerTracker;

	char searchBuffer[64];
	int sortColumn;
	bool sortAscending;
	std::chrono::system_clock::time_point lastUpdateRequest;

	void drawHeaderCard(const ImVec2& size);
	void drawTable(const ImVec2& size);
	void drawFooter();

	static ImU32 ARGBToImU32(uint32_t color);
};
