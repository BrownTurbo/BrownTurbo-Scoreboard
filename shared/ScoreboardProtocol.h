#pragma once

#include <cstdint>

namespace ScoreboardProtocol {
inline constexpr uint16_t ControlRpcId = 230;
inline constexpr uint32_t Magic = 0x50475442; // "BTGP"
inline constexpr uint8_t Version = 1;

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
	ClientReady = 14
};
}
