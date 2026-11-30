#pragma once

#include <cstdint>

namespace GeoIPProtocol {
inline constexpr uint8_t PlayerCountryRpcId = 200;
inline constexpr uint32_t Magic = 0x50475442; // "BTGP"
inline constexpr uint8_t Version = 2;
inline constexpr uint8_t CountryCodeLength = 2;

enum class CountryStatus : uint8_t {
	Country = 1,
	LocalOrPrivateAddress = 2,
	Unavailable = 3
};
}
