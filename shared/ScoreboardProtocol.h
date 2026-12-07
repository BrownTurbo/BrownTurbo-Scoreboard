#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ScoreboardProtocol {
inline constexpr uint8_t RpcId = 230;
inline constexpr uint8_t Version = 2;
inline constexpr std::size_t HeaderSize = 2;
inline constexpr uint8_t CountryCodeLength = 2;

enum class Action : uint8_t {
	Show = 1,
	Hide = 2,
	SetDisabled = 3,
	SetTitle = 4,
	SetFlagsVisible = 5,
	SetHoldMode = 6,
	SetPlayerHidden = 7,
	HidePlayerRow = 7, // Alias for SetPlayerHidden
	ClearHidden = 8,
	ClearHiddenRows = 8, // Alias for ClearHidden
	SetHostname = 9,
	SetHostnameOverride = 9, // Alias for SetHostname
	Refresh = 10,
	SetPlayerClickEnabled = 11,
	ClickPlayer = 12,
	SetEnabled = 13,
	ClientReady = 14,
	PlayerCountry = 15,
	Toggle = 16
};

enum class CountryStatus : uint8_t {
	Country = 1,
	LocalOrPrivateAddress = 2,
	Unavailable = 3
};

enum class HeaderError : uint8_t {
	None,
	Truncated,
	VersionMismatch
};

template <typename BitStream>
inline void WriteHeader(BitStream& bitStream, Action action)
{
	bitStream.Write(Version);
	bitStream.Write(static_cast<uint8_t>(action));
}

inline void AppendHeader(std::vector<uint8_t>& output, Action action)
{
	output.push_back(Version);
	output.push_back(static_cast<uint8_t>(action));
}

template <typename BitStream>
inline HeaderError ReadHeader(BitStream& bitStream, uint8_t& outRawAction, uint8_t& outPeerVersion)
{
	uint8_t version = 0;
	uint8_t action = 0;
	if (!bitStream.Read(version) || !bitStream.Read(action)) {
		return HeaderError::Truncated;
	}

	outPeerVersion = version;
	if (version != Version) {
		return HeaderError::VersionMismatch;
	}

	outRawAction = action;
	return HeaderError::None;
}
}
