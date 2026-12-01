#include "ScoreboardComponent.h"
#include <amx/amx.h>
#include <limits>
#include <pawn-natives/NativeFunc.hpp>

#undef SCRIPT_API__DEFAULT_RETURN_cell
#define SCRIPT_API__DEFAULT_RETURN_cell(...) return (std::numeric_limits<cell>::min)()
#undef SCRIPT_API__DEFAULT_RETURN_float
#define SCRIPT_API__DEFAULT_RETURN_float(...) return (std::numeric_limits<float>::quiet_NaN)()

SCRIPT_API(IsGeoIPDatabaseLoaded, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsGeoIPDatabaseLoaded called without a loaded ScoreboardComponent");
		}
		return false;
	}
	return comp->isDatabaseLoaded();
}

SCRIPT_API(ReloadGeoIPDatabase, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ReloadGeoIPDatabase called without a loaded ScoreboardComponent");
		}
		return false;
	}
	return comp->reloadDatabase();
}

SCRIPT_API(GetPlayerScoreboardCountryStatus, int(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetPlayerScoreboardCountryStatus called without a loaded ScoreboardComponent");
		}
		return static_cast<int>(ScoreboardProtocol::CountryStatus::Unavailable);
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId)) {
		core->logLn(LogLevel::Warning, "[Scoreboard] SetPlayerScoreboardEnabled: player %d not found", playerId);
		return static_cast<int>(ScoreboardProtocol::CountryStatus::Unavailable);
	}
	return static_cast<int>(comp->getPlayerCountryStatus(static_cast<uint16_t>(playerId)));
}

SCRIPT_API(GetPlayerScoreboardCountryCode, bool(IPlayer& player, std::string& code, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetPlayerScoreboardCountryCode called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	std::string res;
	if (comp->getPlayerCountryCode(static_cast<uint16_t>(playerId), res)) {
		code = res;
		return true;
	}
	return false;
}

SCRIPT_API(GetPlayerScoreboardCountryName, bool(IPlayer& player, std::string& name, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetPlayerScoreboardCountryName called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	std::string res;
	if (comp->getPlayerCountryName(static_cast<uint16_t>(playerId), res)) {
		name = res;
		return true;
	}
	return false;
}

SCRIPT_API(SetPlayerScoreboardCountry, bool(IPlayer& player, const std::string& code, const std::string& name))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardCountry called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerCountry(static_cast<uint16_t>(playerId), code, name);
}

SCRIPT_API(ShowPlayerScoreboard, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ShowPlayerScoreboard called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->showPlayerScoreboard(static_cast<uint16_t>(playerId));
}

SCRIPT_API(HidePlayerScoreboard, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] HidePlayerScoreboard called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->hidePlayerScoreboard(static_cast<uint16_t>(playerId));
}

SCRIPT_API(TogglePlayerScoreboard, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] TogglePlayerScoreboard called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->togglePlayerScoreboard(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardDisabled, bool(IPlayer& player, bool disabled))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardDisabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardDisabled(static_cast<uint16_t>(playerId), disabled);
}

SCRIPT_API(IsPlayerScoreboardDisabled, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsPlayerScoreboardDisabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->isPlayerScoreboardDisabled(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardEnabled, bool(IPlayer& player, int enabledValue))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	const bool enabled = enabledValue != 0;
	if (core) {
		core->logLn(LogLevel::Message, "[Scoreboard] native SetPlayerScoreboardEnabled(playerid=%u, raw_enabled=%d, enabled=%d)", static_cast<unsigned>(playerId), enabledValue, enabled ? 1 : 0);
	}
	return comp->setPlayerScoreboardEnabled(playerId, enabled);
}

SCRIPT_API(IsPlayerScoreboardEnabled, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsPlayerScoreboardEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->isPlayerScoreboardEnabled(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardTitle, bool(IPlayer& player, const std::string& title))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardTitle(static_cast<uint16_t>(playerId), title);
}

SCRIPT_API(GetPlayerScoreboardTitle, bool(IPlayer& player, std::string& title, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetPlayerScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	std::string res;
	if (comp->getPlayerScoreboardTitle(static_cast<uint16_t>(playerId), res)) {
		title = res;
		return true;
	}
	return false;
}

SCRIPT_API(ResetPlayerScoreboardTitle, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ResetPlayerScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->resetPlayerScoreboardTitle(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardFlagsVisible, bool(IPlayer& player, bool visible))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardFlagsVisible called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardFlagsVisible(static_cast<uint16_t>(playerId), visible);
}

SCRIPT_API(ArePlayerScoreboardFlagsVisible, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ArePlayerScoreboardFlagsVisible called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->arePlayerScoreboardFlagsVisible(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardHoldMode, bool(IPlayer& player, bool hold))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardHoldMode called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardHoldMode(static_cast<uint16_t>(playerId), hold);
}

SCRIPT_API(IsPlayerScoreboardHoldMode, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsPlayerScoreboardHoldMode called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->isPlayerScoreboardHoldMode(static_cast<uint16_t>(playerId));
}

SCRIPT_API(HidePlayerScoreboardRow, bool(IPlayer& player, int targetid, bool hide))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] HidePlayerScoreboardRow called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->hidePlayerScoreboardRow(static_cast<uint16_t>(playerId), static_cast<uint16_t>(targetid), hide);
}

SCRIPT_API(IsPlayerScoreboardRowHidden, bool(IPlayer& player, int targetid))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsPlayerScoreboardRowHidden called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->isPlayerScoreboardRowHidden(static_cast<uint16_t>(playerId), static_cast<uint16_t>(targetid));
}

SCRIPT_API(ClearPlayerScoreboardHiddenRows, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ClearPlayerScoreboardHiddenRows called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->clearPlayerScoreboardHiddenRows(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardHostname, bool(IPlayer& player, const std::string& hostname))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardHostname(static_cast<uint16_t>(playerId), hostname);
}

SCRIPT_API(GetPlayerScoreboardHostname, bool(IPlayer& player, std::string& hostname, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetPlayerScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	std::string res;
	if (comp->getPlayerScoreboardHostname(static_cast<uint16_t>(playerId), res)) {
		hostname = res;
		return true;
	}
	return false;
}

SCRIPT_API(ResetPlayerScoreboardHostname, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ResetPlayerScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->resetPlayerScoreboardHostname(static_cast<uint16_t>(playerId));
}

SCRIPT_API(RefreshPlayerScoreboard, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] RefreshPlayerScoreboard called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->refreshPlayerScoreboard(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetPlayerScoreboardClickEnabled, bool(IPlayer& player, bool enabled))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetPlayerScoreboardClickEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->setPlayerScoreboardClickEnabled(static_cast<uint16_t>(playerId), enabled);
}

SCRIPT_API(IsPlayerScoreboardClickEnabled, bool(IPlayer& player))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsPlayerScoreboardClickEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	const uint16_t playerId = static_cast<uint16_t>(player.getID());
	if (!core->getPlayers().get(playerId))
        return false;
	return comp->isPlayerScoreboardClickEnabled(static_cast<uint16_t>(playerId));
}

SCRIPT_API(SetDefaultScoreboardClickEnabled, bool(bool enabled))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardClickEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardClickEnabled(enabled);
}

SCRIPT_API(IsDefaultScoreboardClickEnabled, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsDefaultScoreboardClickEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->isDefaultScoreboardClickEnabled();
}

SCRIPT_API(SetDefaultScoreboardDisabled, bool(bool disabled))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardDisabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardDisabled(disabled);
}

SCRIPT_API(IsDefaultScoreboardDisabled, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsDefaultScoreboardDisabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->isDefaultScoreboardDisabled();
}

SCRIPT_API(SetDefaultScoreboardEnabled, bool(bool enabled))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
	if (core) {
		core->logLn(LogLevel::Message, "[Scoreboard] native SetDefaultScoreboardEnabled(enabled=%d)", enabled ? 1 : 0);
	}
	return comp->setDefaultScoreboardEnabled(enabled);
}

SCRIPT_API(IsDefaultScoreboardEnabled, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsDefaultScoreboardEnabled called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->isDefaultScoreboardEnabled();
}

SCRIPT_API(SetDefaultScoreboardFlagsVisible, bool(bool visible))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardFlagsVisible called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardFlagsVisible(visible);
}

SCRIPT_API(AreDefaultScoreboardFlagsVisible, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] AreDefaultScoreboardFlagsVisible called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->areDefaultScoreboardFlagsVisible();
}

SCRIPT_API(SetDefaultScoreboardHoldMode, bool(bool hold))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardHoldMode called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardHoldMode(hold);
}

SCRIPT_API(IsDefaultScoreboardHoldMode, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] IsDefaultScoreboardHoldMode called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->isDefaultScoreboardHoldMode();
}

SCRIPT_API(SetDefaultScoreboardTitle, bool(const std::string& title))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardTitle(title);
}

SCRIPT_API(GetDefaultScoreboardTitle, bool(std::string& title, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetDefaultScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
	std::string res;
	if (comp->getDefaultScoreboardTitle(res)) {
		title = res;
		return true;
	}
	return false;
}

SCRIPT_API(ResetDefaultScoreboardTitle, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ResetDefaultScoreboardTitle called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->resetDefaultScoreboardTitle();
}

SCRIPT_API(SetDefaultScoreboardHostname, bool(const std::string& hostname))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] SetDefaultScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->setDefaultScoreboardHostname(hostname);
}

SCRIPT_API(GetDefaultScoreboardHostname, bool(std::string& hostname, int len))
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] GetDefaultScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
	std::string res;
	if (comp->getDefaultScoreboardHostname(res)) {
		hostname = res;
		return true;
	}
	return false;
}

SCRIPT_API(ResetDefaultScoreboardHostname, bool())
{
	ScoreboardComponent* comp = ScoreboardComponent::compo;
	ICore* core = ScoreboardComponent::core_;
	if (!comp) {
		if (core) {
			core->logLn(LogLevel::Error, "[Scoreboard] ResetDefaultScoreboardHostname called without a loaded ScoreboardComponent");
		}
		return false;
	}
    return comp->resetDefaultScoreboardHostname();
}
