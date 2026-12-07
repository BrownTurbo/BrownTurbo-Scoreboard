#ifndef SCOREBSVR_H
#define SCOREBSVR_H

#include <Impl/network_impl.hpp>
#include <Impl/pool_impl.hpp>
#include <amx/amx.h>
#include <bit>
#include <cstdint>
#include <cstring>

#include <RakNet/bitstream.hpp>
#include <Server/Components/Pawn/pawn.hpp>
#include <sdk.hpp>

#include "ScoreboardProtocol.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <sqlite3.h>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace Impl;

struct Country {
	ScoreboardProtocol::CountryStatus status = ScoreboardProtocol::CountryStatus::Unavailable;
	std::string code;
	std::string name;
};

struct IpAddress {
	bool ipv6 = false;
	std::array<uint8_t, 16> bytes {};
};

struct GeoBlock {
	IpAddress network;
	uint8_t prefix = 0;
	int64_t geonameId = 0;
	int64_t registeredCountryGeonameId = 0;
};

struct PlayerScoreboardState {
	bool clientReady = false;
	bool disabled = false;
	bool enabled = false;
	bool enabledOverrideSet = false;
	bool flagsVisible = true;
	bool holdMode = false;
	bool playerClickEnabled = true;
	std::string titleOverride;
	std::string hostnameOverride;
	std::unordered_set<uint16_t> hiddenTargets;
};

struct GlobalScoreboardDefaults {
	bool disabled = false;
	bool enabled = false;
	bool flagsVisible = true;
	bool holdMode = false;
	bool playerClickEnabled = true;
	std::string titleOverride;
	std::string hostnameOverride;
};

class ScoreboardComponent final : public IComponent,
							 public PawnEventHandler,
							 public CoreEventHandler,
							 public NetworkEventHandler,
							 public PlayerConnectEventHandler,
							 public NetworkInEventHandler,
							 public SingleNetworkInEventHandler {
public:
	PROVIDE_UID(0xFBE076EB9EA68EAC);

	StringView componentName() const override;
	SemanticVersion componentVersion() const override;

	void onLoad(ICore* c) override;
	void onInit(IComponentList* components) override;
	void onReady() override;
	void onAmxLoad(IPawnScript& script) override;
	void onAmxUnload(IPawnScript& script) override;
	void onTick(Microseconds elapsed, TimePoint now) override;
	void onFree(IComponent* component) override;
	void reset() override;
	void free() override;

	void onPlayerConnect(IPlayer& player) override;
	void onPlayerDisconnect(IPlayer& player, PeerDisconnectReason reason) override;
	bool onReceive(IPlayer& peer, NetworkBitStream& bs) override;

	// GeoIP database & lookup
	void loadDatabase();
	bool isDatabaseLoaded() const;
	bool reloadDatabase();

	ScoreboardProtocol::CountryStatus getPlayerCountryStatus(uint16_t playerId);
	bool getPlayerCountryCode(uint16_t playerId, std::string& outCode);
	bool getPlayerCountryName(uint16_t playerId, std::string& outName);
	bool setPlayerCountry(uint16_t playerId, const std::string& code, const std::string& name);

	// Scoreboard Control - Per Player
	bool isPlayerUsingScoreboard(uint16_t playerId);
	bool showPlayerScoreboard(uint16_t playerId);
	bool hidePlayerScoreboard(uint16_t playerId);
	bool togglePlayerScoreboard(uint16_t playerId);
	bool setPlayerScoreboardDisabled(uint16_t playerId, bool disabled);
	bool isPlayerScoreboardDisabled(uint16_t playerId);
	bool setPlayerScoreboardEnabled(uint16_t playerId, bool enabled);
	bool isPlayerScoreboardEnabled(uint16_t playerId);

	bool setPlayerScoreboardTitle(uint16_t playerId, const std::string& title);
	bool getPlayerScoreboardTitle(uint16_t playerId, std::string& outTitle);
	bool resetPlayerScoreboardTitle(uint16_t playerId);

	bool setPlayerScoreboardFlagsVisible(uint16_t playerId, bool visible);
	bool arePlayerScoreboardFlagsVisible(uint16_t playerId);

	bool setPlayerScoreboardHoldMode(uint16_t playerId, bool hold);
	bool isPlayerScoreboardHoldMode(uint16_t playerId);

	bool hidePlayerScoreboardRow(uint16_t playerId, uint16_t targetId, bool hide = true);
	bool isPlayerScoreboardRowHidden(uint16_t playerId, uint16_t targetId);
	bool clearPlayerScoreboardHiddenRows(uint16_t playerId);

	bool setPlayerScoreboardHostname(uint16_t playerId, const std::string& hostname);
	bool getPlayerScoreboardHostname(uint16_t playerId, std::string& outHostname);
	bool resetPlayerScoreboardHostname(uint16_t playerId);

	bool refreshPlayerScoreboard(uint16_t playerId);
	bool setPlayerScoreboardClickEnabled(uint16_t playerId, bool enabled);
	bool isPlayerScoreboardClickEnabled(uint16_t playerId);

	// Scoreboard Control - Global Defaults
	bool setDefaultScoreboardDisabled(bool disabled);
	bool isDefaultScoreboardDisabled() const;
	bool setDefaultScoreboardEnabled(bool enabled);
	bool isDefaultScoreboardEnabled() const;

	bool setDefaultScoreboardFlagsVisible(bool visible);
	bool areDefaultScoreboardFlagsVisible() const;

	bool setDefaultScoreboardHoldMode(bool hold);
	bool isDefaultScoreboardHoldMode() const;

	bool setDefaultScoreboardClickEnabled(bool enabled);
	bool isDefaultScoreboardClickEnabled() const;

	bool setDefaultScoreboardTitle(const std::string& title);
	bool getDefaultScoreboardTitle(std::string& outTitle) const;
	bool resetDefaultScoreboardTitle();

	bool setDefaultScoreboardHostname(const std::string& hostname);
	bool getDefaultScoreboardHostname(std::string& outHostname) const;
	bool resetDefaultScoreboardHostname();

	bool sendScoreboardControl(IPlayer& player, ScoreboardProtocol::Action action, const std::vector<uint8_t>& extra = {});
	bool sendScoreboardControl(uint16_t playerId, ScoreboardProtocol::Action action, const std::vector<uint8_t>& extra = {});
	void pushScoreboardState(IPlayer& peer);

	static ICore* core_;
	static ScoreboardComponent* compo;
	static IPawnComponent* pawn_component_;

private:
	mutable std::mutex countriesMutex;
	std::unordered_map<uint16_t, Country> countries;
	std::unordered_map<int64_t, Country> locations;
	std::vector<GeoBlock> blocks;

	mutable std::mutex scoreboardStateMutex;
	GlobalScoreboardDefaults globalDefaults;
	std::unordered_map<uint16_t, PlayerScoreboardState> playerStates;

	bool loadLocations(sqlite3* database);
	bool loadBlocks(sqlite3* database, const char* table, bool ipv6);
	bool lookupPlayerCountry(const IPlayer& peer, Country& country);
	Country resolvePlayerCountry(const IPlayer& peer);
	void sendCountry(IPlayer& recipient, uint16_t playerId, const Country& country);
	void broadcastCountry(INetwork& network, uint16_t playerId, const Country& country);

public:
	void** AMX_EXPORTS_DTA = nullptr;
};

#endif
