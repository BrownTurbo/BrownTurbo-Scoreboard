#include "PluginNetworking.h"
#include "Logger.h"
#include "PluginGUI.h"
#include "SAMPAdapter.h"
#include "ScoreboardProtocol.h"
#include "ScoreboardState.h"
#include <format>
#include <string>

template <typename T>
static bool readWithSize(RakNet::BitStream& bs, std::string& str)
{
	T size {};
	if (!bs.Read(size) || bs.GetNumberOfUnreadBits() < static_cast<int>(size) * 8) {
		return false;
	}
	str.assign(size, '\0');
	return size == 0 || bs.Read(str.data(), size);
}

PluginNetworking::PluginNetworking(PlayerTracker& tracker)
	: playerTracker(tracker)
{
}

bool PluginNetworking::onJoinClient(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 137 || !bs)
		return true; // RPC_ServerJoin = 137

	uint16_t playerId;
	uint32_t color;
	uint8_t isNpc;
	std::string nickname;

	if (!bs->Read(playerId) || !bs->Read(color) || !bs->Read(isNpc)) {
		ClientLog(LogLevel::Warning, "RPC_ServerJoin (137): malformed BitStream");
		return true;
	}
	if (!readWithSize<uint8_t>(*bs, nickname)) {
		ClientLog(LogLevel::Warning, "RPC_ServerJoin (137): malformed nickname");
		return true;
	}

	ClientLog(LogLevel::Debug, std::format("RPC_ServerJoin (137): Player ID {} ('{}', Color: {:#010x}, NPC: {})", playerId, nickname, color, isNpc != 0));

	playerTracker.AddPlayer(playerId, nickname, color, isNpc != 0);
	auto countryIt = pendingCountries.find(playerId);
	if (countryIt != pendingCountries.end()) {
		playerTracker.SetPlayerGeoIPCountry(playerId, countryIt->second.code, countryIt->second.name, countryIt->second.isLocalAddress);
		pendingCountries.erase(countryIt);
	}
	return true;
}

bool PluginNetworking::onQuitClient(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 138 || !bs)
		return true; // RPC_ServerQuit = 138

	uint16_t playerId;
	uint8_t reason;
	if (!bs->Read(playerId) || !bs->Read(reason)) {
		ClientLog(LogLevel::Warning, "RPC_ServerQuit (138): malformed BitStream");
		return true;
	}

	ClientLog(LogLevel::Debug, std::format("RPC_ServerQuit (138): Player ID {} (Reason: {})", playerId, reason));
	playerTracker.RemovePlayer(playerId);
	pendingCountries.erase(playerId);
	return true;
}

bool PluginNetworking::onUpdateScoresPings(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 155 || !bs)
		return true; // RPC_UpdateScoresPingsIPs = 155

	int count = 0;

	// SA-MP encodes each entry as a fixed 10-byte player ID, score, and ping.
	// Player IP addresses are not included in this RPC.
	while (bs->GetNumberOfUnreadBits() >= (16 + 32 + 32)) {
		uint16_t playerId;
		int32_t score;
		uint32_t ping;

		if (!bs->Read(playerId) || !bs->Read(score) || !bs->Read(ping))
			break;

		playerTracker.UpdateScoreAndPing(playerId, score, ping);
		++count;
	}

	ClientLog(LogLevel::Trace, std::format("RPC_UpdateScoresPingsIPs (155): Updated {} player records", count));
	return true;
}

bool PluginNetworking::onScoreboardRpc(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != ScoreboardProtocol::RpcId || !bs)
		return true;

	uint8_t actionByte = 0;
	uint8_t peerVersion = 0;

	switch (ScoreboardProtocol::ReadHeader(*bs, actionByte, peerVersion)) {
	case ScoreboardProtocol::HeaderError::None:
		break;
	case ScoreboardProtocol::HeaderError::VersionMismatch:
		ClientLog(LogLevel::Warning, std::format("RPC_ScoreboardProtocol ({}): server speaks protocol v{}, this plugin speaks v{} - update both together",
			static_cast<unsigned>(ScoreboardProtocol::RpcId), static_cast<unsigned>(peerVersion), static_cast<unsigned>(ScoreboardProtocol::Version)));
		return false;
	default:
		ClientLog(LogLevel::Warning, std::format("RPC_ScoreboardProtocol ({}): truncated message header", static_cast<unsigned>(ScoreboardProtocol::RpcId)));
		return false;
	}

	auto action = static_cast<ScoreboardProtocol::Action>(actionByte);
	if (action == ScoreboardProtocol::Action::PlayerCountry) {
		uint16_t playerId = 0;
		uint8_t countryStatus = 0;
		char countryCode[ScoreboardProtocol::CountryCodeLength] {};
		uint8_t countryNameLength = 0;
		if (!bs->Read(playerId) || !bs->Read(countryStatus) || !bs->Read(countryCode, ScoreboardProtocol::CountryCodeLength) || !bs->Read(countryNameLength) || bs->GetNumberOfUnreadBits() < static_cast<int>(countryNameLength) * 8) {
			ClientLog(LogLevel::Warning, "RPC_ScoreboardProtocol: malformed player-country message");
			return false;
		}

		if (countryStatus < static_cast<uint8_t>(ScoreboardProtocol::CountryStatus::Country) || countryStatus > static_cast<uint8_t>(ScoreboardProtocol::CountryStatus::Unavailable)) {
			ClientLog(LogLevel::Warning, "RPC_ScoreboardProtocol: invalid country status");
			return false;
		}

		std::string name(countryNameLength, '\0');
		if (!bs->Read(name.data(), countryNameLength)) {
			ClientLog(LogLevel::Warning, "RPC_ScoreboardProtocol: truncated player-country message");
			return false;
		}

		std::string code(countryCode, ScoreboardProtocol::CountryCodeLength);
		const bool isLocalAddr = countryStatus == static_cast<uint8_t>(ScoreboardProtocol::CountryStatus::LocalOrPrivateAddress);
		if (countryStatus == static_cast<uint8_t>(ScoreboardProtocol::CountryStatus::Country) && (code[0] < 'A' || code[0] > 'Z' || code[1] < 'A' || code[1] > 'Z')) {
			ClientLog(LogLevel::Warning, "RPC_ScoreboardProtocol: invalid country code");
			return false;
		}
		if (countryStatus != static_cast<uint8_t>(ScoreboardProtocol::CountryStatus::Country)) {
			code = "--";
		}
		if (name.empty()) {
			name = isLocalAddr ? "Local or private network" : "Unknown";
		}

		PlayerRecord player;
		if (playerTracker.GetPlayer(playerId, player)) {
			playerTracker.SetPlayerGeoIPCountry(playerId, code, name, isLocalAddr);
		} else if (pendingCountries.contains(playerId) || pendingCountries.size() < 1004) {
			pendingCountries[playerId] = { std::move(code), std::move(name), isLocalAddr };
		}
		return false;
	}

	switch (action) {
	case ScoreboardProtocol::Action::Show: {
		ClientLog(LogLevel::Debug, "RPC_ScoreboardControl: Action::Show");
		PluginGUI::RequestOpenScoreboard();
		break;
	}
	case ScoreboardProtocol::Action::Hide: {
		ClientLog(LogLevel::Debug, "RPC_ScoreboardControl: Action::Hide");
		PluginGUI::RequestCloseScoreboard();
		break;
	}
	case ScoreboardProtocol::Action::Toggle: {
		ClientLog(LogLevel::Debug, "RPC_ScoreboardControl: Action::Toggle");
		PluginGUI::RequestToggleScoreboard();
		break;
	}
	case ScoreboardProtocol::Action::SetDisabled: {
		uint8_t disabled = 0;
		if (bs->Read(disabled)) {
			ScoreboardState::Get().SetDisabled(disabled != 0);
			ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetDisabled = {}", disabled != 0));
			if (disabled) {
				PluginGUI::RequestCloseScoreboard();
			}
		}
		break;
	}
	case ScoreboardProtocol::Action::SetEnabled: {
		uint8_t enabled = 0;
		if (bs->Read(enabled)) {
			ClientLog(LogLevel::Info, std::format("RPC_ScoreboardControl: SetEnabled = {}", enabled != 0));
			PluginGUI::RequestSetEnabled(enabled != 0);
		}
		break;
	}
	case ScoreboardProtocol::Action::SetTitle: {
		uint8_t len = 0;
		if (bs->Read(len)) {
			std::string title(len, '\0');
			if (len == 0 || bs->Read(title.data(), len)) {
				ScoreboardState::Get().SetTitleOverride(title);
				ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetTitle = '{}'", title));
			}
		}
		break;
	}
	case ScoreboardProtocol::Action::SetFlagsVisible: {
		uint8_t visible = 1;
		if (bs->Read(visible)) {
			ScoreboardState::Get().SetFlagsVisible(visible != 0);
			ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetFlagsVisible = {}", visible != 0));
		}
		break;
	}
	case ScoreboardProtocol::Action::SetHoldMode: {
		uint8_t holdMode = 0;
		if (bs->Read(holdMode)) {
			ScoreboardState::Get().SetHoldMode(holdMode != 0);
			ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetHoldMode = {}", holdMode != 0));
		}
		break;
	}
	case ScoreboardProtocol::Action::SetPlayerHidden: {
		uint16_t targetId = 0;
		uint8_t hidden = 1;
		if (bs->Read(targetId) && bs->Read(hidden)) {
			ScoreboardState::Get().SetPlayerHidden(targetId, hidden != 0);
			playerTracker.SetPlayerHidden(targetId, hidden != 0);
			ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetPlayerHidden: {} -> {}", targetId, hidden != 0));
		}
		break;
	}
	case ScoreboardProtocol::Action::ClearHidden: {
		ScoreboardState::Get().ClearHiddenPlayers();
		playerTracker.ClearHiddenPlayers();
		ClientLog(LogLevel::Debug, "RPC_ScoreboardControl: ClearHidden");
		break;
	}
	case ScoreboardProtocol::Action::SetHostname: {
		uint8_t len = 0;
		if (bs->Read(len)) {
			std::string host(len, '\0');
			if (len == 0 || bs->Read(host.data(), len)) {
				ScoreboardState::Get().SetHostnameOverride(host);
				playerTracker.SetHostnameOverride(host);
				ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetHostname = '{}'", host));
			}
		}
		break;
	}
	case ScoreboardProtocol::Action::Refresh: {
		ClientLog(LogLevel::Debug, "RPC_ScoreboardControl: Refresh");
		SAMPAdapter::RequestScoresUpdate();
		SAMPAdapter::SynchronizePlayerPool(playerTracker);
		break;
	}
	case ScoreboardProtocol::Action::SetPlayerClickEnabled: {
		uint8_t enabled = 1;
		if (bs->Read(enabled)) {
			ScoreboardState::Get().SetPlayerClickEnabled(enabled != 0);
			ClientLog(LogLevel::Debug, std::format("RPC_ScoreboardControl: SetPlayerClickEnabled = {}", enabled != 0));
		}
		break;
	}
	default:
		ClientLog(LogLevel::Warning, std::format("RPC_ScoreboardControl: unknown action {}", actionByte));
		break;
	}
	return false;
}

bool PluginNetworking::onSetPlayerColor(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 72 || !bs)
		return true; // RPC_SetPlayerColor = 72

	uint16_t playerId;
	uint32_t color;
	if (!bs->Read(playerId) || !bs->Read(color)) {
		ClientLog(LogLevel::Warning, "RPC_SetPlayerColor (72): malformed BitStream");
		return true;
	}

	ClientLog(LogLevel::Trace, std::format("RPC_SetPlayerColor (72): Player ID {} -> Color: {:#010x}", playerId, color));
	playerTracker.UpdateColor(playerId, color);
	return true;
}

bool PluginNetworking::onSetPlayerName(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 11 || !bs)
		return true; // RPC_SetPlayerName = 11

	uint16_t playerId;
	uint8_t success;
	if (!bs->Read(playerId))
		return true;
	std::string newName;
	if (!readWithSize<uint8_t>(*bs, newName) || !bs->Read(success)) {
		ClientLog(LogLevel::Warning, "RPC_SetPlayerName (11): malformed BitStream");
		return true;
	}

	if (success) {
		ClientLog(LogLevel::Debug, std::format("RPC_SetPlayerName (11): Player ID {} name changed to '{}'", playerId, newName));
		playerTracker.UpdateName(playerId, newName);
	}
	return true;
}

bool PluginNetworking::onInitGame(unsigned char& id, RakNet::BitStream* bs)
{
	if (id != 139 || !bs)
		return true; // RPC_InitGame = 139
	RakNet::BitStream copy(bs->GetData(), bs->GetNumberOfBytesUsed(), false);

	bool bZoneNames, bUseCJWalk, bAllowWeapons, bLimitGlobalChatRadius;
	float fGlobalChatRadius;
	bool bStuntBonus;
	float fNametagDrawDist;
	bool bDisableEnterExits, bNameTagLOS, bManualVehicleEngineAndLight;
	int32_t nSpawnsAvailable;
	uint16_t myPlayerId = 0xFFFF;

	if (copy.Read(bZoneNames) && copy.Read(bUseCJWalk) && copy.Read(bAllowWeapons) && copy.Read(bLimitGlobalChatRadius) && copy.Read(fGlobalChatRadius) && copy.Read(bStuntBonus) && copy.Read(fNametagDrawDist) && copy.Read(bDisableEnterExits) && copy.Read(bNameTagLOS) && copy.Read(bManualVehicleEngineAndLight) && copy.Read(nSpawnsAvailable) && copy.Read(myPlayerId)) {
		playerTracker.SetLocalPlayer(myPlayerId, "You");
		ClientLog(LogLevel::Info, std::format("RPC_InitGame (139): Local player assigned ID {}", myPlayerId));
	}

	// Skip remaining fields to read hostname:
	bool bShowMarkers;
	int32_t nMarkersMode;
	uint8_t hour, minute, weather;
	float fGravity;
	bool bLanMode;
	int32_t nDeathMoney;
	bool bInstagib;

	if (copy.Read(bShowMarkers) && copy.Read(nMarkersMode) && copy.Read(hour) && copy.Read(minute) && copy.Read(weather) && copy.Read(fGravity) && copy.Read(bLanMode) && copy.Read(nDeathMoney) && copy.Read(bInstagib)) {
		std::string hostname;
		if (!readWithSize<uint8_t>(copy, hostname)) {
			ClientLog(LogLevel::Warning, "RPC_InitGame (139): malformed hostname");
			return true;
		}
		if (!hostname.empty()) {
			playerTracker.SetServerHostname(hostname);
			ClientLog(LogLevel::Info, std::format("RPC_InitGame (139): Server Hostname '{}'", hostname));
		}
	}

	PluginGUI::RequestStateSync();
	return true;
}

bool PluginNetworking::onConnectionAccept(Packet* p)
{
	if (!p || p->length == 0)
		return true;
	uint8_t packetId = p->data[0];
	if (packetId == 34) { // ID_CONNECTION_REQUEST_ACCEPTED
		ClientLog(LogLevel::Info, "Packet 34 (ID_CONNECTION_REQUEST_ACCEPTED): Resetting player records");
		playerTracker.Clear();
		pendingCountries.clear();
		ScoreboardState::Get().ResetToDefaults();
		PluginGUI::RequestCloseScoreboard();
		PluginGUI::RequestSetEnabled(false);
	}
	return true;
}
