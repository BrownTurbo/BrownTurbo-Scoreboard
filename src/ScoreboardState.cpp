#include "ScoreboardState.h"
#include "Config.h"

ScoreboardState& ScoreboardState::Get()
{
	static ScoreboardState instance;
	return instance;
}

ScoreboardState::ScoreboardState()
{
	ResetToDefaults();
}

bool ScoreboardState::IsDisabled() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_disabled;
}

void ScoreboardState::SetDisabled(bool disabled)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_disabled = disabled;
}

bool ScoreboardState::IsEnabled() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_enabled;
}

void ScoreboardState::SetEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_enabled = enabled;
}

bool ScoreboardState::IsHoldMode() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_holdMode;
}

void ScoreboardState::SetHoldMode(bool hold)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_holdMode = hold;
}

bool ScoreboardState::AreFlagsVisible() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_flagsVisible;
}

void ScoreboardState::SetFlagsVisible(bool visible)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_flagsVisible = visible;
}

bool ScoreboardState::IsPlayerClickEnabled() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_playerClickEnabled;
}

void ScoreboardState::SetPlayerClickEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_playerClickEnabled = enabled;
}

std::string ScoreboardState::GetTitleOverride() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_titleOverride;
}

void ScoreboardState::SetTitleOverride(const std::string& title)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_titleOverride = title;
}

std::string ScoreboardState::GetHostnameOverride() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_hostnameOverride;
}

void ScoreboardState::SetHostnameOverride(const std::string& host)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hostnameOverride = host;
}

bool ScoreboardState::IsPlayerHidden(uint16_t playerId) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_hiddenPlayers.find(playerId) != m_hiddenPlayers.end();
}

void ScoreboardState::SetPlayerHidden(uint16_t playerId, bool hidden)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (hidden) {
		m_hiddenPlayers.insert(playerId);
	} else {
		m_hiddenPlayers.erase(playerId);
	}
}

void ScoreboardState::ClearHiddenPlayers()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hiddenPlayers.clear();
}

void ScoreboardState::ResetToDefaults()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	const auto& cfg = ConfigManager::Get().Config();
	m_disabled = false;
	m_enabled = false;
	m_holdMode = cfg.holdToShow;
	m_flagsVisible = cfg.showCountryFlags;
	m_playerClickEnabled = cfg.allowPlayerClickOnDoubleClick;
	m_titleOverride.clear();
	m_hostnameOverride.clear();
	m_hiddenPlayers.clear();
}
