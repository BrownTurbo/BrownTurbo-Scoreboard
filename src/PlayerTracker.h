#pragma once
#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

struct PlayerRecord {
	uint16_t id = 0;
	std::string name;
	int32_t score = 0;
	uint32_t ping = 0;
	uint32_t color = 0xFFFFFFFF; // ARGB
	char countryCode[4] = "--"; // 2-letter ISO, e.g. "EG", "US"
	std::string countryName = "Unknown";
	bool hasGeoIPCountry = false;
	bool isLocal = false;
	bool isLocalAddress = false;
	bool isNPC = false;
};

class PlayerTracker {
public:
	enum SortColumn {
		Sort_ID = 0,
		Sort_Country = 1,
		Sort_Name = 2,
		Sort_Score = 3,
		Sort_Ping = 4
	};

	PlayerTracker();

	void SetLocalPlayer(uint16_t id, const std::string& name);
	void UpdateLocalStats(int32_t score, uint32_t ping, uint32_t color);

	void AddPlayer(uint16_t id, const std::string& name, uint32_t color, bool isNPC);
	void RemovePlayer(uint16_t id);
	void Clear();

	void UpdateScoreAndPing(uint16_t id, int32_t score, uint32_t ping);
	void UpdateColor(uint16_t id, uint32_t color);
	void UpdateName(uint16_t id, const std::string& name);
	void SetPlayerGeoIPCountry(uint16_t id, const std::string& code, const std::string& name, bool isLocalAddress = false);

	std::vector<PlayerRecord> GetPlayersFiltered(const std::string& filter, int sortCol, bool sortAsc) const;
	size_t GetTotalPlayerCount() const;
	bool GetPlayer(uint16_t id, PlayerRecord& out) const;

	std::string GetServerHostname() const;
	void SetServerHostname(const std::string& host);
	void SetHostnameOverride(const std::string& host);
	void ClearHostnameOverride();

	uint16_t GetLocalPlayerId() const;
	std::string GetLocalPlayerCountry() const;

	void SetPlayerHidden(uint16_t id, bool hidden);
	void ClearHiddenPlayers();
	bool IsPlayerHidden(uint16_t id) const;

private:
	mutable std::mutex m_mutex;
	uint16_t m_localPlayerId = 0xFFFF;
	std::string m_localPlayerName = "Player";
	std::string m_localPlayerCountry = "US";
	std::string m_hostname = "SA-MP Server";
	std::string m_hostnameOverride;
	std::unordered_map<uint16_t, PlayerRecord> m_players;
	std::unordered_set<uint16_t> m_hiddenPlayers;

	static std::string DetectLocalCountry();
	static std::string DetectCountryFromName(const std::string& name);
};
