#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_set>

class ScoreboardState {
public:
	static ScoreboardState& Get();

	bool IsDisabled() const;
	void SetDisabled(bool disabled);
	bool IsEnabled() const;
	void SetEnabled(bool enabled);

	bool IsHoldMode() const;
	void SetHoldMode(bool hold);

	bool AreFlagsVisible() const;
	void SetFlagsVisible(bool visible);

	bool IsPlayerClickEnabled() const;
	void SetPlayerClickEnabled(bool enabled);

	std::string GetTitleOverride() const;
	void SetTitleOverride(const std::string& title);

	std::string GetHostnameOverride() const;
	void SetHostnameOverride(const std::string& host);

	bool IsPlayerHidden(uint16_t playerId) const;
	void SetPlayerHidden(uint16_t playerId, bool hidden);
	void ClearHiddenPlayers();

	void ResetToDefaults();

private:
	ScoreboardState();

	mutable std::mutex m_mutex;
	bool m_disabled = false;
	bool m_enabled = false;
	bool m_holdMode = false;
	bool m_flagsVisible = true;
	bool m_playerClickEnabled = true;
	std::string m_titleOverride;
	std::string m_hostnameOverride;
	std::unordered_set<uint16_t> m_hiddenPlayers;
};
