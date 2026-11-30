#pragma once
#include "PlayerTracker.h"
#include <RakNet/BitStream.h>
#include <RakNet/NetworkTypes.h>
#include <unordered_map>
#include <utility>

class PluginNetworking {
	PlayerTracker& playerTracker;
	struct PendingCountry {
		std::string code;
		std::string name;
		bool isLocalAddress = false;
	};
	std::unordered_map<uint16_t, PendingCountry> pendingCountries;

public:
	PluginNetworking(PlayerTracker& tracker);
	bool onJoinClient(unsigned char& id, RakNet::BitStream* bs);
	bool onQuitClient(unsigned char& id, RakNet::BitStream* bs);
	bool onUpdateScoresPings(unsigned char& id, RakNet::BitStream* bs);
	bool onGeoIPPlayerCountry(unsigned char& id, RakNet::BitStream* bs);
	bool onScoreboardControl(unsigned char& id, RakNet::BitStream* bs);
	bool onSetPlayerColor(unsigned char& id, RakNet::BitStream* bs);
	bool onSetPlayerName(unsigned char& id, RakNet::BitStream* bs);
	bool onInitGame(unsigned char& id, RakNet::BitStream* bs);
	bool onConnectionAccept(Packet* p);
};
