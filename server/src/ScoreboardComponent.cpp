#if defined(_MSC_VER)
#pragma warning(disable : 4820 4625 5026 4626 5027 4464 4365 4514 5045)
#endif

#include "ScoreboardComponent.h"

#include <pawn-natives/NativeFunc.hpp>
#define PAWN_NATIVES_HAS_FUNC
#include <Server/Components/Pawn/Impl/pawn_impl.hpp>

#include "pluginconfig.h"

ScoreboardComponent* ScoreboardComponent::compo = nullptr;
ICore* ScoreboardComponent::core_ = nullptr;
IPawnComponent* ScoreboardComponent::pawn_component_ = nullptr;

StringView ScoreboardComponent::componentName() const { return "BrownTurbo-Scoreboard"; }

SemanticVersion ScoreboardComponent::componentVersion() const
{
	return SemanticVersion(PLUGIN_VERSION_MAJOR, PLUGIN_VERSION_MINOR, PLUGIN_VERSION_PATCH, PLUGIN_VERSION_BUILD);
}

void ScoreboardComponent::onLoad(ICore* c)
{
	core_ = c;
	compo = this;

	core_->logLn(LogLevel::Message, " ");
	core_->logLn(LogLevel::Message, " =======================================================================");
	core_->logLn(LogLevel::Message, "  Scoreboard by Zorono loaded!");
	core_->logLn(LogLevel::Message, " =======================================================================");
	core_->logLn(LogLevel::Message, " ");

	loadDatabase();
}

void ScoreboardComponent::onInit(IComponentList* components)
{
	StringView name = componentName();
	pawn_component_ = components->queryComponent<IPawnComponent>();
	if (!pawn_component_) {
		core_->logLn(LogLevel::Error, "Error loading component %s: Pawn component not loaded", name.data());
		return;
	}

	core_->getEventDispatcher().addEventHandler(this);
	core_->getPlayers().getPlayerConnectDispatcher().addEventHandler(this);

	setAmxFunctions(pawn_component_->getAmxFunctions());
	setAmxLookups(core_);
	setAmxLookups(components);

	if (pawn_component_) {
		pawn_component_->getEventDispatcher().addEventHandler(this);
		AMX_EXPORTS_DTA = const_cast<void**>(pawn_component_->getAmxFunctions().data());
	}
	core_->addPerRPCInEventHandler<ScoreboardProtocol::RpcId>(this);
}

void ScoreboardComponent::onReady()
{
	if (!isDatabaseLoaded()) {
		loadDatabase();
	}
	core_->logLn(LogLevel::Message, "[Scoreboard] onReady: Initialized with database status: %s", isDatabaseLoaded() ? "Loaded" : "Not Loaded");
	core_->logLn(LogLevel::Message, "[Scoreboard] onReady: compo=%s core_=%s pawn_component_=%s", compo == this ? "this" : (compo ? "OTHER" : "null"), core_ ? "set" : "null", pawn_component_ ? "set" : "null");
}

void ScoreboardComponent::onAmxLoad(IPawnScript& script)
{
	AMX* amx = static_cast<AMX*>(script.GetAMX());
	if (amx != nullptr) {
		pawn_natives::AmxLoad(amx);
	}
}

void ScoreboardComponent::onAmxUnload(IPawnScript& script)
{
	/* */
}

void ScoreboardComponent::onPlayerConnect(IPlayer& peer)
{
	if (!core_)
		return;

	const uint16_t playerId = static_cast<uint16_t>(peer.getID());
	Country country = resolvePlayerCountry(peer);
	{
		std::lock_guard<std::mutex> lock(countriesMutex);
		countries[playerId] = country;
	}
	if (peer.getNetworkData().network) {
		broadcastCountry(*peer.getNetworkData().network, playerId, country);
	}

	auto& players = core_->getPlayers();
	const auto bounds = players.bounds();
	const size_t lowest = bounds.first;
	const size_t highest = bounds.second;
	if (highest >= lowest) {
		std::vector<std::pair<uint16_t, Country>> snapshot;
		for (size_t id = lowest; id <= highest; ++id) {
			IPlayer* existingPeer = players.get(static_cast<int>(id));
			if (!existingPeer || existingPeer == &peer)
				continue;

			const uint16_t existingId = static_cast<uint16_t>(existingPeer->getID());
			std::lock_guard<std::mutex> lock(countriesMutex);
			auto it = countries.find(existingId);
			if (it != countries.end()) {
				snapshot.emplace_back(existingId, it->second);
			}
		}
		for (const auto& [existingId, existingCountry] : snapshot) {
			sendCountry(peer, existingId, existingCountry);
		}
	}

	// Initialize scoreboard defaults. Preserve clientReady if ClientReady won the race
	// and arrived before this connect handler.
	bool alreadyClientReady = false;
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		auto existingState = playerStates.find(playerId);
		PlayerScoreboardState state;
		alreadyClientReady = existingState != playerStates.end() && existingState->second.clientReady;
		state.clientReady = alreadyClientReady;
		state.enabledOverrideSet = existingState != playerStates.end() && existingState->second.enabledOverrideSet;
		state.disabled = globalDefaults.disabled;
		state.enabled = state.enabledOverrideSet ? existingState->second.enabled : globalDefaults.enabled;
		state.flagsVisible = globalDefaults.flagsVisible;
		state.holdMode = globalDefaults.holdMode;
		state.playerClickEnabled = globalDefaults.playerClickEnabled;
		state.titleOverride = globalDefaults.titleOverride;
		state.hostnameOverride = globalDefaults.hostnameOverride;
		playerStates[playerId] = std::move(state);
	}

	// Normal path: ASI will request a full sync via ClientReady.
	// If the handshake already arrived, push the freshly initialized defaults now.
	if (alreadyClientReady) {
		pushScoreboardState(peer);
	}
}

void ScoreboardComponent::onPlayerDisconnect(IPlayer& peer, PeerDisconnectReason)
{
	uint16_t pid = static_cast<uint16_t>(peer.getID());
	{
		std::lock_guard<std::mutex> lock(countriesMutex);
		countries.erase(pid);
	}
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates.erase(pid);
	}
}

bool ScoreboardComponent::onReceive(IPlayer& peer, NetworkBitStream& bs)
{
	uint8_t action = 0;
	uint8_t peerVersion = 0;
	uint16_t targetId = 0;
	switch (ScoreboardProtocol::ReadHeader(bs, action, peerVersion)) {
	case ScoreboardProtocol::HeaderError::None:
		break;
	case ScoreboardProtocol::HeaderError::VersionMismatch:
		if (core_) {
			core_->logLn(LogLevel::Warning, "Scoreboard: player %u runs protocol v%u, server expects v%u - rebuild/update both together", static_cast<unsigned>(peer.getID()), static_cast<unsigned>(peerVersion), static_cast<unsigned>(ScoreboardProtocol::Version));
		}
		return false;
	default:
		if (core_) {
			core_->logLn(LogLevel::Warning, "Scoreboard: received truncated RPC header from player %u", static_cast<unsigned>(peer.getID()));
		}
		return false;
	}

	const uint16_t playerId = static_cast<uint16_t>(peer.getID());

	if (action == static_cast<uint8_t>(ScoreboardProtocol::Action::ClientReady)) {
		bool firstReady = false;
		{
			std::lock_guard<std::mutex> lock(scoreboardStateMutex);
			auto& state = playerStates[playerId];
			firstReady = !state.clientReady;
			state.clientReady = true;
		}

		pushScoreboardState(peer);

		if (firstReady && pawn_component_) {
			if (core_) {
				core_->logLn(LogLevel::Message, "Scoreboard: player %u ASI client ready (protocol v%u)", static_cast<unsigned>(playerId), static_cast<unsigned>(peerVersion));
			}
			auto callReady = [playerId](IPawnScript* script) {
				if (script && script->IsLoaded()) {
					script->Call("OnPlayerScoreboardReady", DefaultReturnValue_False, static_cast<cell>(playerId));
				}
			};
			callReady(pawn_component_->mainScript());
			for (IPawnScript* script : pawn_component_->sideScripts()) {
				callReady(script);
			}
		}
		return false;
	}

	if (action != static_cast<uint8_t>(ScoreboardProtocol::Action::ClickPlayer))
		return false;
	if (!bs.Read(targetId)) {
		if (core_) {
			core_->logLn(LogLevel::Warning, "Scoreboard: received malformed player-click RPC from player %u", static_cast<unsigned>(playerId));
		}
		return false;
	}

	IPlayer* target = core_->getPlayers().get(static_cast<int>(targetId));
	if (!target)
		return false;

	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		auto state = playerStates.find(playerId);
		if (state == playerStates.end() || !state->second.clientReady || state->second.disabled || !state->second.playerClickEnabled)
			return false;
	}

	if (!pawn_component_)
		return false;

	auto callCallback = [playerId, targetId](IPawnScript* script) {
		if (script && script->IsLoaded()) {
			script->Call("OnPlayerClickScoreboardPlayer", DefaultReturnValue_False, static_cast<cell>(playerId), static_cast<cell>(targetId));
		}
	};
	callCallback(pawn_component_->mainScript());
	for (IPawnScript* script : pawn_component_->sideScripts()) {
		callCallback(script);
	}
	return false;
}

static std::string sqliteText(sqlite3_stmt* statement, int column)
{
	const unsigned char* text = sqlite3_column_text(statement, column);
	return text ? reinterpret_cast<const char*>(text) : std::string();
}

static int64_t sqliteInteger(sqlite3_stmt* statement, int column)
{
	if (sqlite3_column_type(statement, column) == SQLITE_INTEGER)
		return sqlite3_column_int64(statement, column);

	const std::string value = sqliteText(statement, column);
	int64_t parsed = 0;
	const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
	return result.ec == std::errc() && result.ptr == value.data() + value.size() ? parsed : 0;
}

static void maskNetwork(IpAddress& address, unsigned prefix)
{
	const unsigned length = address.ipv6 ? 16 : 4;
	const unsigned fullBytes = prefix / 8;
	const unsigned remBits = prefix % 8;
	if (fullBytes < length && remBits > 0) {
		const uint8_t mask = static_cast<uint8_t>(~((1u << (8 - remBits)) - 1u));
		address.bytes[fullBytes] &= mask;
	}
	for (unsigned i = (remBits > 0 ? fullBytes + 1 : fullBytes); i < length; ++i) {
		address.bytes[i] = 0;
	}
	for (unsigned i = length; i < 16; ++i) {
		address.bytes[i] = 0;
	}
}

static bool parseCidr(const std::string& cidr, bool ipv6, IpAddress& address, uint8_t& prefix)
{
	const auto slash = cidr.find('/');
	if (slash == std::string::npos)
		return false;

	const std::string ipText = cidr.substr(0, slash);
	const std::string prefixText = cidr.substr(slash + 1);
	unsigned prefixValue = 0;
	const auto prefixResult = std::from_chars(prefixText.data(), prefixText.data() + prefixText.size(), prefixValue);
	if (prefixResult.ec != std::errc() || prefixResult.ptr != prefixText.data() + prefixText.size())
		return false;

	const unsigned maxPrefix = ipv6 ? 128 : 32;
	if (prefixValue > maxPrefix)
		return false;

	address.ipv6 = ipv6;
	address.bytes.fill(0);
	const int family = ipv6 ? AF_INET6 : AF_INET;
	if (inet_pton(family, ipText.c_str(), address.bytes.data()) != 1)
		return false;

	maskNetwork(address, prefixValue);
	prefix = static_cast<uint8_t>(prefixValue);
	return true;
}

static bool blockLess(const GeoBlock& lhs, const GeoBlock& rhs)
{
	if (lhs.network.ipv6 != rhs.network.ipv6)
		return !lhs.network.ipv6 && rhs.network.ipv6;
	if (lhs.network.bytes != rhs.network.bytes)
		return lhs.network.bytes < rhs.network.bytes;
	return lhs.prefix > rhs.prefix;
}

static bool sameBlockKey(const GeoBlock& lhs, const GeoBlock& rhs)
{
	return lhs.network.ipv6 == rhs.network.ipv6 && lhs.network.bytes == rhs.network.bytes && lhs.prefix == rhs.prefix;
}

static bool parseAddress(const PeerAddress& peerAddress, IpAddress& address)
{
	PeerAddress::AddressString text;
	if (!PeerAddress::ToString(peerAddress, text))
		return false;

	address.ipv6 = peerAddress.ipv6;
	const int family = address.ipv6 ? AF_INET6 : AF_INET;
	if (inet_pton(family, text.data(), address.bytes.data()) != 1)
		return false;

	const bool ipv4Mapped = address.ipv6 && std::all_of(address.bytes.begin(), address.bytes.begin() + 10, [](uint8_t byte) {
		return byte == 0;
	}) && address.bytes[10] == 0xFF
		&& address.bytes[11] == 0xFF;
	if (ipv4Mapped) {
		std::copy(address.bytes.begin() + 12, address.bytes.end(), address.bytes.begin());
		std::fill(address.bytes.begin() + 4, address.bytes.end(), 0);
		address.ipv6 = false;
	}
	return true;
}

static std::vector<uint8_t> serializeProtocolMessage(ScoreboardProtocol::Action action, const std::vector<uint8_t>& extra = {})
{
	std::vector<uint8_t> payload;
	payload.reserve(ScoreboardProtocol::HeaderSize + extra.size());
	ScoreboardProtocol::AppendHeader(payload, action);
	payload.insert(payload.end(), extra.begin(), extra.end());
	return payload;
}

static std::vector<uint8_t> serializeCountry(uint16_t playerId, const Country& country)
{
	const auto nameLength = static_cast<uint8_t>(
		std::min<size_t>(country.name.size(), UINT8_MAX));
	std::vector<uint8_t> extra;
	extra.reserve(static_cast<size_t>(6) + nameLength);
	extra.push_back(static_cast<uint8_t>(playerId & 0xFF));
	extra.push_back(static_cast<uint8_t>((playerId >> 8) & 0xFF));
	extra.push_back(static_cast<uint8_t>(country.status));
	extra.push_back(country.code.size() == ScoreboardProtocol::CountryCodeLength
			? static_cast<uint8_t>(country.code[0])
			: static_cast<uint8_t>('-'));
	extra.push_back(country.code.size() == ScoreboardProtocol::CountryCodeLength
			? static_cast<uint8_t>(country.code[1])
			: static_cast<uint8_t>('-'));
	extra.push_back(nameLength);
	extra.insert(extra.end(), country.name.begin(), country.name.begin() + nameLength);
	return serializeProtocolMessage(ScoreboardProtocol::Action::PlayerCountry, extra);
}

static Span<uint8_t> bitSpan(std::vector<uint8_t>& payload)
{
	return Span<uint8_t>(payload.data(), payload.size() * 8);
}

void ScoreboardComponent::loadDatabase()
{
	std::error_code error;
	const std::filesystem::path absolutePath = std::filesystem::absolute(std::filesystem::path("scriptfiles/GeoIP/GeoLite-Country.db"), error);
	if (error) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: cannot resolve database path: %s", error.message().c_str());
		return;
	}

	sqlite3* database = nullptr;
	const int openStatus = sqlite3_open_v2(
		absolutePath.string().c_str(), &database, SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, nullptr);
	if (openStatus != SQLITE_OK) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: failed to open SQLite database '%s': %s", absolutePath.string().c_str(), database ? sqlite3_errmsg(database) : sqlite3_errstr(openStatus));
		if (database)
			sqlite3_close(database);
		return;
	}

	const bool locationsLoaded = loadLocations(database);
	const bool ipv4Loaded = loadBlocks(database, "\"Blocks-IPv4\"", false);
	const bool ipv6Loaded = loadBlocks(database, "\"Blocks-IPv6\"", true);
	const int closeStatus = sqlite3_close(database);
	if (!locationsLoaded || !ipv4Loaded || !ipv6Loaded || closeStatus != SQLITE_OK || blocks.empty()) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: database '%s' is missing required GeoLite tables or could not be closed cleanly", absolutePath.string().c_str());
		locations.clear();
		blocks.clear();
		return;
	}

	std::sort(blocks.begin(), blocks.end(), blockLess);
	blocks.erase(std::unique(blocks.begin(), blocks.end(), sameBlockKey), blocks.end());
	core_->logLn(LogLevel::Message, "Scoreboard GeoIP: loaded SQLite database '%s' (%u IPv4/IPv6 blocks, %u locations)", absolutePath.string().c_str(), static_cast<unsigned>(blocks.size()), static_cast<unsigned>(locations.size()));
}

bool ScoreboardComponent::loadLocations(sqlite3* database)
{
	sqlite3_stmt* statement = nullptr;
	const char* sql = "SELECT geoname_id, country_iso_code, country_name FROM \"Locations\" WHERE locale_code = 'en'";
	int status = sqlite3_prepare_v2(database, sql, -1, &statement, nullptr);
	if (status != SQLITE_OK) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: failed to read Locations table: %s", sqlite3_errmsg(database));
		return false;
	}

	while ((status = sqlite3_step(statement)) == SQLITE_ROW) {
		const int64_t geonameId = sqliteInteger(statement, 0);
		std::string code = sqliteText(statement, 1);
		std::string name = sqliteText(statement, 2);
		if (geonameId > 0 && code.size() == ScoreboardProtocol::CountryCodeLength && !name.empty()) {
			std::transform(code.begin(), code.end(), code.begin(),
				[](unsigned char value) {
					return static_cast<char>(std::toupper(value));
				});
			locations[geonameId] = {
				ScoreboardProtocol::CountryStatus::Country,
				std::move(code),
				std::move(name)
			};
		}
	}

	const int finalizeStatus = sqlite3_finalize(statement);
	if (status != SQLITE_DONE || finalizeStatus != SQLITE_OK) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: error while reading Locations table: %s",
			sqlite3_errmsg(database));
		return false;
	}
	return !locations.empty();
}

bool ScoreboardComponent::loadBlocks(sqlite3* database, const char* table, bool ipv6)
{
	const std::string sql = std::string("SELECT network, geoname_id, registered_country_geoname_id FROM ") + table;
	sqlite3_stmt* statement = nullptr;
	int status = sqlite3_prepare_v2(database, sql.c_str(), -1, &statement, nullptr);
	if (status != SQLITE_OK) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: failed to read %s: %s", table, sqlite3_errmsg(database));
		return false;
	}

	size_t loaded = 0;
	while ((status = sqlite3_step(statement)) == SQLITE_ROW) {
		const std::string cidr = sqliteText(statement, 0);
		GeoBlock block;
		if (!parseCidr(cidr, ipv6, block.network, block.prefix))
			continue;
		block.geonameId = sqliteInteger(statement, 1);
		block.registeredCountryGeonameId = sqliteInteger(statement, 2);
		blocks.push_back(std::move(block));
		++loaded;
	}

	const int finalizeStatus = sqlite3_finalize(statement);
	if (status != SQLITE_DONE || finalizeStatus != SQLITE_OK) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: error while reading %s: %s", table, sqlite3_errmsg(database));
		return false;
	}
	if (loaded == 0) {
		core_->logLn(LogLevel::Error, "Scoreboard GeoIP: %s contains no valid CIDR blocks", table);
		return false;
	}
	return true;
}

bool ScoreboardComponent::lookupPlayerCountry(const IPlayer& peer, Country& country)
{
	IpAddress address;
	if (!parseAddress(peer.getNetworkData().networkID.address, address))
		return false;

	const int maxPrefix = address.ipv6 ? 128 : 32;
	for (int prefix = maxPrefix; prefix >= 0; --prefix) {
		GeoBlock key;
		key.network = address;
		key.prefix = static_cast<uint8_t>(prefix);
		maskNetwork(key.network, static_cast<unsigned>(prefix));
		auto it = std::lower_bound(blocks.begin(), blocks.end(), key, blockLess);
		if (it == blocks.end() || !sameBlockKey(*it, key))
			continue;

		auto location = locations.find(it->geonameId);
		if (location == locations.end() || location->second.code.empty())
			location = locations.find(it->registeredCountryGeonameId);
		if (location != locations.end() && !location->second.code.empty()) {
			country = location->second;
			return true;
		}
	}
	return false;
}

static bool isPrivateOrLocalAddress(const PeerAddress& address)
{
	const auto isPrivateIPv4 = [](const uint8_t* bytes) {
		const uint8_t first = bytes[0];
		const uint8_t second = bytes[1];
		return first == 0 || first == 10 || first == 127 || (first == 100 && second >= 64 && second <= 127) || (first == 169 && second == 254) || (first == 172 && second >= 16 && second <= 31) || (first == 192 && second == 168) || (first == 192 && second == 0 && bytes[2] == 0) || (first == 192 && second == 0 && bytes[2] == 2) || (first == 198 && (second == 18 || second == 19)) || (first == 198 && second == 51 && bytes[2] == 100) || (first == 203 && second == 0 && bytes[2] == 113) || first >= 224;
	};

	if (!address.ipv6) {
		return isPrivateIPv4(reinterpret_cast<const uint8_t*>(&address.v4));
	}

	const uint8_t* bytes = address.v6.bytes;
	const bool ipv4Mapped = std::all_of(bytes, bytes + 10, [](uint8_t byte) {
		return byte == 0;
	}) && bytes[10] == 0xFF
		&& bytes[11] == 0xFF;
	if (ipv4Mapped)
		return isPrivateIPv4(bytes + 12);

	const bool unspecified = std::all_of(bytes, bytes + 16, [](uint8_t byte) {
		return byte == 0;
	});
	const bool loopback = std::all_of(bytes, bytes + 15, [](uint8_t byte) {
		return byte == 0;
	}) && bytes[15] == 1;
	const bool uniqueLocal = (bytes[0] & 0xFE) == 0xFC;
	const bool linkLocal = bytes[0] == 0xFE && (bytes[1] & 0xC0) == 0x80;
	const bool multicast = bytes[0] == 0xFF;
	const bool ipv4Compatible = std::all_of(bytes, bytes + 12, [](uint8_t byte) {
		return byte == 0;
	});
	return unspecified || loopback || uniqueLocal || linkLocal || multicast || ipv4Compatible;
}

Country ScoreboardComponent::resolvePlayerCountry(const IPlayer& peer)
{
	Country country;
	const PeerAddress& address = peer.getNetworkData().networkID.address;
	if (isPrivateOrLocalAddress(address)) {
		country.status = ScoreboardProtocol::CountryStatus::LocalOrPrivateAddress;
		country.name = "Local or private network";
		country.code = "--";
	} else if (!lookupPlayerCountry(peer, country)) {
		country.status = ScoreboardProtocol::CountryStatus::Unavailable;
		country.name = "Country unavailable";
		country.code = "--";
	}
	return country;
}

void ScoreboardComponent::sendCountry(IPlayer& recipient, uint16_t playerId, const Country& country)
{
	auto payload = serializeCountry(playerId, country);
	if (!recipient.sendRPC(ScoreboardProtocol::RpcId, bitSpan(payload), 0) && core_) {
		core_->logLn(LogLevel::Warning, "Scoreboard GeoIP: failed to send country for player %u to player %u",
			static_cast<unsigned>(playerId), static_cast<unsigned>(recipient.getID()));
	}
}

void ScoreboardComponent::broadcastCountry(INetwork& network, uint16_t playerId, const Country& country)
{
	auto payload = serializeCountry(playerId, country);
	if (!network.broadcastRPC(ScoreboardProtocol::RpcId, bitSpan(payload), 0) && core_) {
		core_->logLn(LogLevel::Warning, "Scoreboard GeoIP: failed to broadcast country for player %u",
			static_cast<unsigned>(playerId));
	}
}

void ScoreboardComponent::onFree(IComponent* component)
{
	if (component == pawn_component_)
		pawn_component_ = nullptr;
	if (component == this) {
		core_->getEventDispatcher().removeEventHandler(this);
		core_->getPlayers().getPlayerConnectDispatcher().removeEventHandler(this);
		core_->removePerRPCInEventHandler<ScoreboardProtocol::RpcId>(this);
        compo = nullptr;
	}
}

void ScoreboardComponent::reset() { }

void ScoreboardComponent::free() { delete this; }

void ScoreboardComponent::onTick(Microseconds elapsed, TimePoint now)
{
    /* */
}

// ============================================================================
// Database & Lookup Methods
// ============================================================================

bool ScoreboardComponent::isDatabaseLoaded() const
{
	std::lock_guard<std::mutex> lock(countriesMutex);
	return !blocks.empty() && !locations.empty();
}

bool ScoreboardComponent::reloadDatabase()
{
	loadDatabase();
	return isDatabaseLoaded();
}

ScoreboardProtocol::CountryStatus ScoreboardComponent::getPlayerCountryStatus(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(countriesMutex);
	auto it = countries.find(playerId);
	if (it != countries.end()) {
		return it->second.status;
	}
	return ScoreboardProtocol::CountryStatus::Unavailable;
}

bool ScoreboardComponent::getPlayerCountryCode(uint16_t playerId, std::string& outCode)
{
	std::lock_guard<std::mutex> lock(countriesMutex);
	auto it = countries.find(playerId);
	if (it != countries.end()) {
		outCode = it->second.code;
		return true;
	}
	return false;
}

bool ScoreboardComponent::getPlayerCountryName(uint16_t playerId, std::string& outName)
{
	std::lock_guard<std::mutex> lock(countriesMutex);
	auto it = countries.find(playerId);
	if (it != countries.end()) {
		outName = it->second.name;
		return true;
	}
	return false;
}

bool ScoreboardComponent::setPlayerCountry(uint16_t playerId, const std::string& code, const std::string& name)
{
	Country country;
	country.status = ScoreboardProtocol::CountryStatus::Country;
	country.code = code;
	country.name = name;
	{
		std::lock_guard<std::mutex> lock(countriesMutex);
		countries[playerId] = country;
	}
	if (core_) {
		IPlayer* player = core_->getPlayers().get(static_cast<int>(playerId));
		if (player && player->getNetworkData().network) {
			broadcastCountry(*player->getNetworkData().network, playerId, country);
		}
	}
	return true;
}

// ============================================================================
// Scoreboard Protocol RPC Helpers
// ============================================================================

bool ScoreboardComponent::sendScoreboardControl(IPlayer& player, ScoreboardProtocol::Action action, const std::vector<uint8_t>& extra)
{
	auto payload = serializeProtocolMessage(action, extra);
	const bool ok = player.sendRPC(ScoreboardProtocol::RpcId, bitSpan(payload), 0);
	if (!ok && core_) {
		core_->logLn(LogLevel::Warning, "Scoreboard: sendRPC(action=%u) to player %u returned false", static_cast<unsigned>(action), static_cast<unsigned>(player.getID()));
	}
	return ok;
}

bool ScoreboardComponent::sendScoreboardControl(uint16_t playerId, ScoreboardProtocol::Action action, const std::vector<uint8_t>& extra)
{
	if (!core_)
		return false;
	IPlayer* player = core_->getPlayers().get(static_cast<int>(playerId));
	if (!player) {
		core_->logLn(LogLevel::Warning, "Scoreboard: action %u failed: player id %u not found", static_cast<unsigned>(action), static_cast<unsigned>(playerId));
		return false;
	}
	return sendScoreboardControl(*player, action, extra);
}

void ScoreboardComponent::pushScoreboardState(IPlayer& peer)
{
	const uint16_t playerId = static_cast<uint16_t>(peer.getID());

	PlayerScoreboardState state;
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		auto it = playerStates.find(playerId);
		if (it != playerStates.end()) {
			state = it->second;
		} else {
			state.disabled = globalDefaults.disabled;
			state.enabled = globalDefaults.enabled;
			state.flagsVisible = globalDefaults.flagsVisible;
			state.holdMode = globalDefaults.holdMode;
			state.playerClickEnabled = globalDefaults.playerClickEnabled;
			state.titleOverride = globalDefaults.titleOverride;
			state.hostnameOverride = globalDefaults.hostnameOverride;
		}
	}

	const auto stringPayload = [](const std::string& value) {
		std::vector<uint8_t> extra;

		const auto len = static_cast<uint8_t>(
			std::min<size_t>(value.size(), 255));

		extra.reserve(static_cast<size_t>(len) + 1);

		extra.push_back(len);

		extra.insert(
			extra.end(),
			value.begin(),
			value.begin() + len);

		return extra;
	};

	// 1. Scoreboard TAB restriction.
	const bool disabledSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetDisabled,
		{ static_cast<uint8_t>(state.disabled ? 1 : 0) });

	// 2. Country flags visibility.
	const bool flagsSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetFlagsVisible,
		{ static_cast<uint8_t>(state.flagsVisible ? 1 : 0) });

	// 3. Hold-to-show mode.
	const bool holdSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetHoldMode,
		{ static_cast<uint8_t>(state.holdMode ? 1 : 0) });

	// 4. Player clicking.
	const bool clickSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetPlayerClickEnabled,
		{ static_cast<uint8_t>(state.playerClickEnabled ? 1 : 0) });

	// 5. Scoreboard title.
	const bool titleSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetTitle,
		stringPayload(state.titleOverride));

	// 6. Hostname override.
	const bool hostnameSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetHostname,
		stringPayload(state.hostnameOverride));

	// 7. Clear previous hidden rows on the client.
	const bool clearHiddenSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::ClearHidden);

	// 8. Reconstruct hidden rows.
	bool hiddenRowsSent = true;

	for (const uint16_t targetId : state.hiddenTargets) {

		const bool rowSent = sendScoreboardControl(
			peer,
			ScoreboardProtocol::Action::SetPlayerHidden,
			{ static_cast<uint8_t>(targetId & 0xFF),
				static_cast<uint8_t>((targetId >> 8) & 0xFF),
				1 });

		hiddenRowsSent = hiddenRowsSent && rowSent;
	}

	/*
	 * 9. Enable/disable the custom scoreboard.
	 *
	 * Send this LAST, after transmitting the complete configuration.
	 */
	const bool enabledSent = sendScoreboardControl(
		peer,
		ScoreboardProtocol::Action::SetEnabled,
		{ static_cast<uint8_t>(state.enabled ? 1 : 0) });

	// Check whether all RPC transmissions succeeded.
	const bool allSent = disabledSent && flagsSent && holdSent && clickSent && titleSent && hostnameSent && clearHiddenSent && hiddenRowsSent && enabledSent;

	if (core_) {

		core_->logLn(
			allSent ? LogLevel::Message : LogLevel::Warning,
			"Scoreboard: full state sync to player %u "
			"(enabled=%d, disabled=%d, all_rpc_sent=%d)",

			static_cast<unsigned>(playerId),
			state.enabled ? 1 : 0,
			state.disabled ? 1 : 0,
			allSent ? 1 : 0);
	}
}

// ============================================================================
// Scoreboard Control - Per Player
// ============================================================================

bool ScoreboardComponent::isPlayerUsingScoreboard(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	return it != playerStates.end() && it->second.clientReady;
}

bool ScoreboardComponent::showPlayerScoreboard(uint16_t playerId)
{
	if (!isPlayerUsingScoreboard(playerId) || !isPlayerScoreboardEnabled(playerId))
		return false;
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::Show);
}

bool ScoreboardComponent::hidePlayerScoreboard(uint16_t playerId)
{
	if (!isPlayerUsingScoreboard(playerId))
		return false;
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::Hide);
}

bool ScoreboardComponent::togglePlayerScoreboard(uint16_t playerId)
{
	if (!isPlayerUsingScoreboard(playerId) || !isPlayerScoreboardEnabled(playerId))
		return false;
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::Toggle);
}

bool ScoreboardComponent::setPlayerScoreboardDisabled(uint16_t playerId, bool disabled)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].disabled = disabled;
	}
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetDisabled, { static_cast<uint8_t>(disabled ? 1 : 0) });
}

bool ScoreboardComponent::isPlayerScoreboardDisabled(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	return (it != playerStates.end()) ? it->second.disabled : globalDefaults.disabled;
}

bool ScoreboardComponent::setPlayerScoreboardEnabled(uint16_t playerId, bool enabled)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		auto& state = playerStates[playerId];
		state.enabled = enabled;
		state.enabledOverrideSet = true;
	}
	const bool rpcSent = sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetEnabled, { static_cast<uint8_t>(enabled ? 1 : 0) });
	const bool stored = isPlayerScoreboardEnabled(playerId);
	if (core_) {
		core_->logLn(stored == enabled ? LogLevel::Message : LogLevel::Error, "Scoreboard: SetPlayerScoreboardEnabled(player=%u, requested=%d, stored=%d, rpc_sent=%d)", static_cast<unsigned>(playerId), enabled ? 1 : 0, stored ? 1 : 0, rpcSent ? 1 : 0);
	}
	return stored == enabled;
}

bool ScoreboardComponent::isPlayerScoreboardEnabled(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	return (it != playerStates.end()) ? it->second.enabled : globalDefaults.enabled;
}

bool ScoreboardComponent::setPlayerScoreboardTitle(uint16_t playerId, const std::string& title)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].titleOverride = title;
	}
	std::vector<uint8_t> extra;
	uint8_t len = static_cast<uint8_t>(std::min<size_t>(title.size(), 255));
	extra.push_back(len);
	extra.insert(extra.end(), title.begin(), title.begin() + len);
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetTitle, extra);
}

bool ScoreboardComponent::getPlayerScoreboardTitle(uint16_t playerId, std::string& outTitle)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	if (it != playerStates.end()) {
		outTitle = it->second.titleOverride;
		return true;
	}
	outTitle = globalDefaults.titleOverride;
	return !outTitle.empty();
}

bool ScoreboardComponent::resetPlayerScoreboardTitle(uint16_t playerId)
{
	return setPlayerScoreboardTitle(playerId, "");
}

bool ScoreboardComponent::setPlayerScoreboardFlagsVisible(uint16_t playerId, bool visible)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].flagsVisible = visible;
	}
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetFlagsVisible, { static_cast<uint8_t>(visible ? 1 : 0) });
}

bool ScoreboardComponent::arePlayerScoreboardFlagsVisible(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	return (it != playerStates.end()) ? it->second.flagsVisible : globalDefaults.flagsVisible;
}

bool ScoreboardComponent::setPlayerScoreboardHoldMode(uint16_t playerId, bool hold)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].holdMode = hold;
	}
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetHoldMode, { static_cast<uint8_t>(hold ? 1 : 0) });
}

bool ScoreboardComponent::isPlayerScoreboardHoldMode(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	return (it != playerStates.end()) ? it->second.holdMode : globalDefaults.holdMode;
}

bool ScoreboardComponent::hidePlayerScoreboardRow(uint16_t playerId, uint16_t targetId, bool hide)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		if (hide) {
			playerStates[playerId].hiddenTargets.insert(targetId);
		} else {
			playerStates[playerId].hiddenTargets.erase(targetId);
		}
	}
	std::vector<uint8_t> extra;
	extra.push_back(static_cast<uint8_t>(targetId & 0xFF));
	extra.push_back(static_cast<uint8_t>((targetId >> 8) & 0xFF));
	extra.push_back(static_cast<uint8_t>(hide ? 1 : 0));
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetPlayerHidden, extra);
}

bool ScoreboardComponent::isPlayerScoreboardRowHidden(uint16_t playerId, uint16_t targetId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	if (it != playerStates.end()) {
		return it->second.hiddenTargets.find(targetId) != it->second.hiddenTargets.end();
	}
	return false;
}

bool ScoreboardComponent::clearPlayerScoreboardHiddenRows(uint16_t playerId)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].hiddenTargets.clear();
	}
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::ClearHidden);
}

bool ScoreboardComponent::setPlayerScoreboardHostname(uint16_t playerId, const std::string& hostname)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].hostnameOverride = hostname;
	}
	std::vector<uint8_t> extra;
	uint8_t len = static_cast<uint8_t>(std::min<size_t>(hostname.size(), 255));
	extra.push_back(len);
	extra.insert(extra.end(), hostname.begin(), hostname.begin() + len);
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetHostname, extra);
}

bool ScoreboardComponent::getPlayerScoreboardHostname(uint16_t playerId, std::string& outHostname)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	if (it != playerStates.end()) {
		outHostname = it->second.hostnameOverride;
		return true;
	}
	outHostname = globalDefaults.hostnameOverride;
	return !outHostname.empty();
}

bool ScoreboardComponent::resetPlayerScoreboardHostname(uint16_t playerId)
{
	return setPlayerScoreboardHostname(playerId, "");
}

bool ScoreboardComponent::refreshPlayerScoreboard(uint16_t playerId)
{
	if (!isPlayerUsingScoreboard(playerId))
		return false;
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::Refresh);
}

bool ScoreboardComponent::setPlayerScoreboardClickEnabled(uint16_t playerId, bool enabled)
{
	{
		std::lock_guard<std::mutex> lock(scoreboardStateMutex);
		playerStates[playerId].playerClickEnabled = enabled;
	}
	return sendScoreboardControl(playerId, ScoreboardProtocol::Action::SetPlayerClickEnabled, { static_cast<uint8_t>(enabled ? 1 : 0) });
}

bool ScoreboardComponent::isPlayerScoreboardClickEnabled(uint16_t playerId)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	auto it = playerStates.find(playerId);
	if (it != playerStates.end()) {
		return it->second.playerClickEnabled;
	}
	return globalDefaults.playerClickEnabled;
}

// ============================================================================
// Scoreboard Control - Global Defaults
// ============================================================================

bool ScoreboardComponent::setDefaultScoreboardDisabled(bool disabled)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.disabled = disabled;
	return true;
}

bool ScoreboardComponent::isDefaultScoreboardDisabled() const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	return globalDefaults.disabled;
}

bool ScoreboardComponent::setDefaultScoreboardEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.enabled = enabled;
	return true;
}

bool ScoreboardComponent::isDefaultScoreboardEnabled() const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	return globalDefaults.enabled;
}

bool ScoreboardComponent::setDefaultScoreboardFlagsVisible(bool visible)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.flagsVisible = visible;
	return true;
}

bool ScoreboardComponent::areDefaultScoreboardFlagsVisible() const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	return globalDefaults.flagsVisible;
}

bool ScoreboardComponent::setDefaultScoreboardHoldMode(bool hold)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.holdMode = hold;
	return true;
}

bool ScoreboardComponent::isDefaultScoreboardHoldMode() const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	return globalDefaults.holdMode;
}

bool ScoreboardComponent::setDefaultScoreboardClickEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.playerClickEnabled = enabled;
	return true;
}

bool ScoreboardComponent::isDefaultScoreboardClickEnabled() const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	return globalDefaults.playerClickEnabled;
}

bool ScoreboardComponent::setDefaultScoreboardTitle(const std::string& title)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.titleOverride = title;
	return true;
}

bool ScoreboardComponent::getDefaultScoreboardTitle(std::string& outTitle) const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	outTitle = globalDefaults.titleOverride;
	return !outTitle.empty();
}

bool ScoreboardComponent::resetDefaultScoreboardTitle()
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.titleOverride.clear();
	return true;
}

bool ScoreboardComponent::setDefaultScoreboardHostname(const std::string& hostname)
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.hostnameOverride = hostname;
	return true;
}

bool ScoreboardComponent::getDefaultScoreboardHostname(std::string& outHostname) const
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	outHostname = globalDefaults.hostnameOverride;
	return !outHostname.empty();
}

bool ScoreboardComponent::resetDefaultScoreboardHostname()
{
	std::lock_guard<std::mutex> lock(scoreboardStateMutex);
	globalDefaults.hostnameOverride.clear();
	return true;
}

COMPONENT_ENTRY_POINT()
{
	return new ScoreboardComponent();
}
