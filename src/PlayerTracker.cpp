#include "PlayerTracker.h"
#include <windows.h>
#include "Config.h"
#include "FlagAtlas.h"
#include "SAMPAdapter.h"
#include <algorithm>
#include <cctype>

PlayerTracker::PlayerTracker()
{
	m_localPlayerCountry = DetectLocalCountry();
}

std::string PlayerTracker::DetectLocalCountry()
{
	const auto& cfg = ConfigManager::Get().Config();
	if (cfg.autoDetectCountry) {
		char buf[16] = { 0 };
		if (GetLocaleInfoA(LOCALE_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, buf, sizeof(buf)) > 0) {
			buf[0] = static_cast<char>(toupper(buf[0]));
			buf[1] = static_cast<char>(toupper(buf[1]));
			buf[2] = '\0';
			float u0, v0, u1, v1;
			if (GetFlagUV(buf, u0, v0, u1, v1)) {
				return std::string(buf);
			}
		}
	}
	return cfg.defaultCountryCode.empty() ? "US" : cfg.defaultCountryCode;
}

std::string PlayerTracker::DetectCountryFromName(const std::string& name)
{
	if (name.length() < 3)
		return "--";

	// Check tags: [XX], (XX), {XX}
	for (size_t i = 0; i + 3 < name.length(); ++i) {
		char open = name[i];
		if (open == '[' || open == '(' || open == '{') {
			char c1 = name[i + 1];
			char c2 = name[i + 2];
			char close = name[i + 3];
			if ((open == '[' && close == ']') || (open == '(' && close == ')') || (open == '{' && close == '}')) {
				char code[3] = { static_cast<char>(toupper(c1)), static_cast<char>(toupper(c2)), '\0' };
				float u0, v0, u1, v1;
				if (GetFlagUV(code, u0, v0, u1, v1)) {
					return std::string(code);
				}
			}
		}
	}

	// Check suffix: _XX or .XX
	if (name.length() >= 3) {
		size_t len = name.length();
		if (name[len - 3] == '_' || name[len - 3] == '.') {
			char code[3] = {
				static_cast<char>(toupper(name[len - 2])),
				static_cast<char>(toupper(name[len - 1])),
				'\0'
			};
			float u0, v0, u1, v1;
			if (GetFlagUV(code, u0, v0, u1, v1)) {
				return std::string(code);
			}
		}
	}

	return "--";
}

void PlayerTracker::SetLocalPlayer(uint16_t id, const std::string& name)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_localPlayerId = id;
	if (!name.empty())
		m_localPlayerName = name;

	PlayerRecord& rec = m_players[id];
	rec.id = id;
	rec.name = m_localPlayerName;
	rec.isLocal = true;
	rec.isNPC = false;
	if (SAMPAdapter::IsLocalServer()) {
		rec.isLocalAddress = true;
		rec.countryName = "Localhost";
		strncpy_s(rec.countryCode, "--", sizeof(rec.countryCode) - 1);
	} else if (!rec.hasGeoIPCountry) {
		strncpy_s(rec.countryCode, m_localPlayerCountry.c_str(), sizeof(rec.countryCode) - 1);
	}
}

void PlayerTracker::UpdateLocalStats(int32_t score, uint32_t ping, uint32_t color)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_localPlayerId != 0xFFFF) {
		PlayerRecord& rec = m_players[m_localPlayerId];
		rec.score = score;
		rec.ping = ping;
		if (color != 0)
			rec.color = color;
	}
}

void PlayerTracker::AddPlayer(uint16_t id, const std::string& name, uint32_t color, bool isNPC)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	const auto [playerIt, inserted] = m_players.try_emplace(id);
	PlayerRecord& rec = playerIt->second;
	rec.id = id;
	rec.name = name;
	rec.color = color;
	rec.isNPC = isNPC;
	rec.isLocal = (id == m_localPlayerId);
	if (SAMPAdapter::IsLocalServer()) {
		rec.isLocalAddress = true;
		rec.countryName = "Local or private network";
		strncpy_s(rec.countryCode, "--", sizeof(rec.countryCode) - 1);
	}

	if (!rec.hasGeoIPCountry && (inserted || rec.countryCode[0] == '\0' || strcmp(rec.countryCode, "--") == 0)) {
		if (rec.isLocal) {
			if (SAMPAdapter::IsLocalServer()) {
				rec.isLocalAddress = true;
				rec.countryName = "Localhost";
				strncpy_s(rec.countryCode, "--", sizeof(rec.countryCode) - 1);
			} else {
				strncpy_s(rec.countryCode, m_localPlayerCountry.c_str(), sizeof(rec.countryCode) - 1);
			}
		} else if (SAMPAdapter::IsLocalServer()) {
			rec.isLocalAddress = true;
			rec.countryName = "Local or private network";
			strncpy_s(rec.countryCode, "--", sizeof(rec.countryCode) - 1);
		} else {
			const auto& cfg = ConfigManager::Get().Config();
			if (cfg.autoDetectCountry) {
				std::string tagCountry = DetectCountryFromName(name);
				if (tagCountry == "--" && !cfg.defaultCountryCode.empty()) {
					tagCountry = cfg.defaultCountryCode;
				}
				strncpy_s(rec.countryCode, tagCountry.c_str(), sizeof(rec.countryCode) - 1);
			} else {
				std::string defCode = cfg.defaultCountryCode.empty() ? "--" : cfg.defaultCountryCode;
				strncpy_s(rec.countryCode, defCode.c_str(), sizeof(rec.countryCode) - 1);
			}
		}
	}
}

void PlayerTracker::RemovePlayer(uint16_t id)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_players.erase(id);
}

void PlayerTracker::Clear()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_players.clear();
	m_hiddenPlayers.clear();
	m_hostnameOverride.clear();
}

void PlayerTracker::UpdateScoreAndPing(uint16_t id, int32_t score, uint32_t ping)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_players.find(id);
	if (it != m_players.end()) {
		it->second.score = score;
		it->second.ping = ping;
	}
}

void PlayerTracker::UpdateColor(uint16_t id, uint32_t color)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_players.find(id);
	if (it != m_players.end()) {
		it->second.color = color;
	}
}

void PlayerTracker::UpdateName(uint16_t id, const std::string& name)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_players.find(id);
	if (it != m_players.end()) {
		it->second.name = name;
		if (!it->second.isLocal && !it->second.hasGeoIPCountry) {
			if (SAMPAdapter::IsLocalServer()) {
				it->second.isLocalAddress = true;
				it->second.countryName = "Local or private network";
				strncpy_s(it->second.countryCode, "--", sizeof(it->second.countryCode) - 1);
			} else {
				std::string tagCountry = DetectCountryFromName(name);
				strncpy_s(it->second.countryCode, tagCountry.c_str(), sizeof(it->second.countryCode) - 1);
			}
		}
	}
}

void PlayerTracker::SetPlayerGeoIPCountry(uint16_t id, const std::string& code, const std::string& name, bool isLocalAddress)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_players.find(id);
	if (it != m_players.end()) {
		if (code.size() == 2) {
			strncpy_s(it->second.countryCode, code.c_str(), sizeof(it->second.countryCode) - 1);
		}
		it->second.countryName = name.empty() ? (isLocalAddress ? "Local or private network" : "Unknown") : name;
		it->second.hasGeoIPCountry = true;
		it->second.isLocalAddress = isLocalAddress || SAMPAdapter::IsLocalServer();
	}
}

static bool CaseInsensitiveFind(const std::string& str, const std::string& query)
{
	if (query.empty())
		return true;
	auto it = std::search(
		str.begin(), str.end(),
		query.begin(), query.end(),
		[](char ch1, char ch2) {
			return tolower(static_cast<unsigned char>(ch1)) == tolower(static_cast<unsigned char>(ch2));
		});
	return (it != str.end());
}

std::vector<PlayerRecord> PlayerTracker::GetPlayersFiltered(const std::string& filter, int sortCol, bool sortAsc) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	std::vector<PlayerRecord> list;
	list.reserve(m_players.size());

	for (const auto& kv : m_players) {
		const PlayerRecord& p = kv.second;
		if (m_hiddenPlayers.contains(p.id) && !p.isLocal)
			continue;
		if (!filter.empty()) {
			std::string idStr = std::to_string(p.id);
			if (!CaseInsensitiveFind(p.name, filter) && !CaseInsensitiveFind(idStr, filter) && !CaseInsensitiveFind(p.countryName, filter)) {
				continue;
			}
		}
		list.push_back(p);
	}

	std::sort(list.begin(), list.end(), [sortCol, sortAsc](const PlayerRecord& a, const PlayerRecord& b) {
		if (sortCol == Sort_ID) {
			return sortAsc ? (a.id < b.id) : (a.id > b.id);
		} else if (sortCol == Sort_Country) {
			int cmp = strcmp(a.countryCode, b.countryCode);
			if (cmp != 0)
				return sortAsc ? (cmp < 0) : (cmp > 0);
			return a.id < b.id;
		} else if (sortCol == Sort_Name) {
			std::string aLow = a.name, bLow = b.name;
			std::transform(aLow.begin(), aLow.end(), aLow.begin(), ::tolower);
			std::transform(bLow.begin(), bLow.end(), bLow.begin(), ::tolower);
			if (aLow != bLow)
				return sortAsc ? (aLow < bLow) : (aLow > bLow);
			return a.id < b.id;
		} else if (sortCol == Sort_Score) {
			if (a.score != b.score)
				return sortAsc ? (a.score < b.score) : (a.score > b.score);
			return a.id < b.id;
		} else if (sortCol == Sort_Ping) {
			if (a.ping != b.ping)
				return sortAsc ? (a.ping < b.ping) : (a.ping > b.ping);
			return a.id < b.id;
		}
		return a.id < b.id;
	});

	return list;
}

size_t PlayerTracker::GetTotalPlayerCount() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_players.size();
}

bool PlayerTracker::GetPlayer(uint16_t id, PlayerRecord& out) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	auto it = m_players.find(id);
	if (it != m_players.end()) {
		out = it->second;
		return true;
	}
	return false;
}

std::string PlayerTracker::GetServerHostname() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_hostnameOverride.empty() ? m_hostname : m_hostnameOverride;
}

void PlayerTracker::SetServerHostname(const std::string& host)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hostname = host;
}

void PlayerTracker::SetHostnameOverride(const std::string& host)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hostnameOverride = host;
}

void PlayerTracker::ClearHostnameOverride()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hostnameOverride.clear();
}

uint16_t PlayerTracker::GetLocalPlayerId() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_localPlayerId;
}

std::string PlayerTracker::GetLocalPlayerCountry() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_localPlayerCountry;
}

void PlayerTracker::SetPlayerHidden(uint16_t id, bool hidden)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (hidden)
		m_hiddenPlayers.insert(id);
	else
		m_hiddenPlayers.erase(id);
}

void PlayerTracker::ClearHiddenPlayers()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_hiddenPlayers.clear();
}

bool PlayerTracker::IsPlayerHidden(uint16_t id) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_hiddenPlayers.contains(id);
}
