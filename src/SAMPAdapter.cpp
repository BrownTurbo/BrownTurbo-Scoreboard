#include "SAMPAdapter.h"
#include <RakHook/rakhook.hpp>
#include "Logger.h"
#include "PlayerTracker.h"
#include "ScoreboardProtocol.h"
#include "plugin_sa/game_sa/CHud.h"
#include <MinHook.h>
#include <RakNet/BitStream.h>

#include <sampapi/CChat.h>
#include <sampapi/CDialog.h>
#include <sampapi/CGame.h>
#include <sampapi/CInput.h>
#include <sampapi/CNetGame.h>
#include <sampapi/CPlayerInfo.h>
#include <sampapi/CPlayerPool.h>
#include <sampapi/CRemotePlayer.h>
#include <sampapi/CScoreboard.h>
#include <sampapi/sampapi.h>

namespace {
uintptr_t g_sampBase = 0;
SAMPAdapter::Version g_version = SAMPAdapter::Version::Unknown;
bool g_initialized = false;

// Hook offsets for addresses that require hooking (detouring native SA-MP execution)
struct HookOffsets {
	uintptr_t fnScoreboardDraw;
	uintptr_t fnScoreboardEnable;
};
HookOffsets g_hookOffsets = { 0 };

// Fallback offsets only for versions not covered by sampapi
struct FallbackOffsets {
	uintptr_t pNetGame;
	uintptr_t pChat;
	uintptr_t pGame;
	uintptr_t pDialog;
	uintptr_t pScoreboard;
	uintptr_t fnSetCursorMode;
	uintptr_t fnEnableHUD;
	uintptr_t fnEnableRadar;
	uintptr_t fnAddChatMessage;
	uintptr_t hostnameOffset;
	uintptr_t playerPoolOffset;
};
FallbackOffsets g_fallback = { 0 };

using ScoreboardMethodProto = void(__thiscall*)(void*);
ScoreboardMethodProto oScoreboardDraw = nullptr;
ScoreboardMethodProto oScoreboardEnable = nullptr;
void* g_pTargetDraw = nullptr;
void* g_pTargetEnable = nullptr;
bool g_drawHookCreated = false;
bool g_enableHookCreated = false;
ScoreboardTriggerCallback g_onScoreboardTrigger = nullptr;
bool g_nativeUiStateSaved = false;
bool g_previousHudEnabled = true;
bool g_previousRadarEnabled = true;

void InvokeScoreboardTrigger()
{
	if (g_onScoreboardTrigger)
		g_onScoreboardTrigger();
}

void __declspec(naked) OnScoreboardDraw()
{
	__asm ret
}

void __declspec(naked) OnScoreboardEnable()
{
	__asm {
		pushfd
		pushad
		call InvokeScoreboardTrigger
		popad
		popfd
		ret
	}
}

void SetupVersionOffsets(SAMPAdapter::Version ver)
{
	switch (ver) {
	case SAMPAdapter::Version::V037_R1:
		g_hookOffsets.fnScoreboardDraw = 0x6AA10;
		g_hookOffsets.fnScoreboardEnable = 0x6AD30;
		break;

	case SAMPAdapter::Version::V037_R2:
		g_hookOffsets.fnScoreboardDraw = 0x6AA80;
		g_hookOffsets.fnScoreboardEnable = 0x6ADA0;
		g_fallback.pNetGame = 0x21A100;
		g_fallback.pChat = 0x21A0EC;
		g_fallback.pGame = 0x21A114;
		g_fallback.pDialog = 0x21A0C0;
		g_fallback.pScoreboard = 0x21A0BC;
		g_fallback.fnSetCursorMode = 0x9BDC0;
		g_fallback.fnEnableHUD = 0x9D430;
		g_fallback.fnEnableRadar = 0x9D3D0;
		g_fallback.fnAddChatMessage = 0x64630;
		g_fallback.hostnameOffset = 0x121;
		g_fallback.playerPoolOffset = 0x3DE;
		break;

	case SAMPAdapter::Version::V037_R3:
		g_hookOffsets.fnScoreboardDraw = 0x6E960;
		g_hookOffsets.fnScoreboardEnable = 0x6EC80;
		break;

	case SAMPAdapter::Version::V037_R4:
		g_hookOffsets.fnScoreboardDraw = 0x6EA50;
		g_hookOffsets.fnScoreboardEnable = 0x6ED70;
		g_fallback.pNetGame = 0x26EA0C;
		g_fallback.pChat = 0x26E9F8;
		g_fallback.pGame = 0x26EA24;
		g_fallback.pDialog = 0x26E9C8;
		g_fallback.pScoreboard = 0x26E9C4;
		g_fallback.fnSetCursorMode = 0xA0750;
		g_fallback.fnEnableHUD = 0xA0D60;
		g_fallback.fnEnableRadar = 0xA0D00;
		g_fallback.fnAddChatMessage = 0x67B70;
		g_fallback.hostnameOffset = 0x131;
		g_fallback.playerPoolOffset = 0x3DE;
		break;

	case SAMPAdapter::Version::V037_R5:
		g_hookOffsets.fnScoreboardDraw = 0x6F0B0;
		g_hookOffsets.fnScoreboardEnable = 0x6F3D0;
		break;

	case SAMPAdapter::Version::V03_DL:
		g_hookOffsets.fnScoreboardDraw = 0x6EAF0;
		g_hookOffsets.fnScoreboardEnable = 0x6EE10;
		break;

	default:
		break;
	}
}

template <typename TNetGame, typename TPlayerPool>
bool SyncPool(TNetGame* netGame, PlayerTracker& tracker, uint16_t localId)
{
	if (!netGame)
		return false;
	auto* pool = netGame->GetPlayerPool();
	if (!pool)
		return false;

	const char* localName = pool->GetLocalPlayerName();
	int localScore = pool->GetLocalPlayerScore();
	int localPing = pool->GetLocalPlayerPing();
	if (localName) {
		tracker.SetLocalPlayer(localId, localName);
		tracker.UpdateLocalStats(localScore, localPing, 0xFFFFFFFF);
	}

	if (netGame->m_szHostname[0] != '\0') {
		tracker.SetServerHostname(netGame->m_szHostname);
	}

	int syncedCount = 0;
	for (int i = 0; i < TPlayerPool::MAX_PLAYERS; ++i) {
		if (pool->IsConnected(static_cast<sampapi::ID>(i))) {
			const char* name = pool->GetName(static_cast<sampapi::ID>(i));
			if (name && name[0] != '\0') {
				int score = pool->GetScore(static_cast<sampapi::ID>(i));
				int ping = pool->GetPing(static_cast<sampapi::ID>(i));
				bool isNpc = pool->m_pObject[i] ? (pool->m_pObject[i]->m_bIsNPC != 0) : false;
				uint32_t color = 0xFFFFFFFF;
				auto* remote = pool->GetPlayer(static_cast<sampapi::ID>(i));
				if (remote) {
					color = remote->GetColorAsARGB();
				}
				tracker.AddPlayer(static_cast<uint16_t>(i), name, color, isNpc);
				tracker.UpdateScoreAndPing(static_cast<uint16_t>(i), score, ping);
				++syncedCount;
			}
		}
	}
	ClientLog(LogLevel::Debug, std::format("Synchronized {} connected player(s) from pool", syncedCount));
	return true;
}
}

SAMPAdapter::ChatDisplayModeVariant SAMPAdapter::lastChatMode = sampapi::v037r1::CChat::DISPLAY_MODE_OFF;

bool SAMPAdapter::Initialize()
{
	if (g_initialized && g_sampBase != 0)
		return true;

	g_sampBase = static_cast<uintptr_t>(sampapi::GetBase());
	if (!g_sampBase) {
		g_sampBase = reinterpret_cast<uintptr_t>(GetModuleHandleA("samp.dll"));
	}
	if (!g_sampBase)
		return false;

	auto* dosHeader = reinterpret_cast<IMAGE_DOS_HEADER*>(g_sampBase);
	if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE)
		return false;

	auto* ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(g_sampBase + dosHeader->e_lfanew);
	if (ntHeaders->Signature != IMAGE_NT_SIGNATURE)
		return false;

	uintptr_t entryPoint = ntHeaders->OptionalHeader.AddressOfEntryPoint;
	switch (entryPoint) {
	case 0x31DF13:
		g_version = Version::V037_R1;
		break;
	case 0x3195DD:
		g_version = Version::V037_R2;
		break;
	case 0xCC4D0:
		g_version = Version::V037_R3;
		break;
	case 0xCBCB0:
		g_version = Version::V037_R4;
		break;
	case 0xCBC90:
		g_version = Version::V037_R5;
		break;
	case 0xFDB60:
		g_version = Version::V03_DL;
		break;
	default:
		switch (rakhook::samp_version()) {
		case rakhook::samp_ver::v037r1:
			g_version = Version::V037_R1;
			break;
		case rakhook::samp_ver::v037r31:
			g_version = Version::V037_R3;
			break;
		case rakhook::samp_ver::v037r4:
			g_version = Version::V037_R4;
			break;
		case rakhook::samp_ver::v03dlr1:
			g_version = Version::V03_DL;
			break;
		default:
			g_version = Version::Unknown;
			break;
		}
		break;
	}

	SetupVersionOffsets(g_version);
	g_initialized = (g_version != Version::Unknown);
	if (g_initialized) {
		ClientLog(LogLevel::Info, std::format("SAMPAdapter initialized: base={:#x}, entryPoint={:#x}, identified version='{}'", g_sampBase, entryPoint, GetVersionString()));
	} else {
		ClientLog(LogLevel::Warning, std::format("SAMPAdapter initialization warning: unrecognized SA-MP version (entryPoint={:#x})", entryPoint));
	}
	return g_initialized;
}

bool SAMPAdapter::IsReady()
{
	if (!g_initialized) {
		if (!Initialize())
			return false;
	}
	return (GetNetGame() != nullptr);
}

SAMPAdapter::Version SAMPAdapter::GetVersion()
{
	return g_version;
}

uintptr_t SAMPAdapter::GetSampBase()
{
	if (!g_sampBase) {
		g_sampBase = static_cast<uintptr_t>(sampapi::GetBase());
	}
	return g_sampBase;
}

const char* SAMPAdapter::GetVersionString()
{
	switch (g_version) {
	case Version::V037_R1:
		return "0.3.7-R1";
	case Version::V037_R2:
		return "0.3.7-R2";
	case Version::V037_R3:
		return "0.3.7-R3";
	case Version::V037_R4:
		return "0.3.7-R4";
	case Version::V037_R5:
		return "0.3.7-R5";
	case Version::V03_DL:
		return "0.3.DL";
	default:
		return "Unknown";
	}
}

void* SAMPAdapter::GetNetGame()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1:
		return sampapi::v037r1::RefNetGame();
	case Version::V037_R3:
		return sampapi::v037r3::RefNetGame();
	case Version::V037_R5:
		return sampapi::v037r5::RefNetGame();
	case Version::V03_DL:
		return sampapi::v03dl::RefNetGame();
	default:
		if (!g_fallback.pNetGame)
			return nullptr;
		return *reinterpret_cast<void**>(g_sampBase + g_fallback.pNetGame);
	}
}

void* SAMPAdapter::GetChat()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1:
		return sampapi::v037r1::RefChat();
	case Version::V037_R3:
		return sampapi::v037r3::RefChat();
	case Version::V037_R5:
		return sampapi::v037r5::RefChat();
	case Version::V03_DL:
		return sampapi::v03dl::RefChat();
	default:
		if (!g_fallback.pChat)
			return nullptr;
		return *reinterpret_cast<void**>(g_sampBase + g_fallback.pChat);
	}
}

void* SAMPAdapter::GetGame()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1:
		return sampapi::v037r1::RefGame();
	case Version::V037_R3:
		return sampapi::v037r3::RefGame();
	case Version::V037_R5:
		return sampapi::v037r5::RefGame();
	case Version::V03_DL:
		return sampapi::v03dl::RefGame();
	default:
		if (!g_fallback.pGame)
			return nullptr;
		return *reinterpret_cast<void**>(g_sampBase + g_fallback.pGame);
	}
}

void* SAMPAdapter::GetDialog()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1:
		return sampapi::v037r1::RefDialog();
	case Version::V037_R3:
		return sampapi::v037r3::RefDialog();
	case Version::V037_R5:
		return sampapi::v037r5::RefDialog();
	case Version::V03_DL:
		return sampapi::v03dl::RefDialog();
	default:
		if (!g_fallback.pDialog)
			return nullptr;
		return *reinterpret_cast<void**>(g_sampBase + g_fallback.pDialog);
	}
}

void* SAMPAdapter::GetScoreboard()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1:
		return sampapi::v037r1::RefScoreboard();
	case Version::V037_R3:
		return sampapi::v037r3::RefScoreboard();
	case Version::V037_R5:
		return sampapi::v037r5::RefScoreboard();
	case Version::V03_DL:
		return sampapi::v03dl::RefScoreboard();
	default:
		if (!g_fallback.pScoreboard)
			return nullptr;
		return *reinterpret_cast<void**>(g_sampBase + g_fallback.pScoreboard);
	}
}

void* SAMPAdapter::GetPlayerPool()
{
	if (!g_sampBase)
		return nullptr;
	switch (g_version) {
	case Version::V037_R1: {
		auto* ng = sampapi::v037r1::RefNetGame();
		return ng ? ng->GetPlayerPool() : nullptr;
	}
	case Version::V037_R3: {
		auto* ng = sampapi::v037r3::RefNetGame();
		return ng ? ng->GetPlayerPool() : nullptr;
	}
	case Version::V037_R5: {
		auto* ng = sampapi::v037r5::RefNetGame();
		return ng ? ng->GetPlayerPool() : nullptr;
	}
	case Version::V03_DL: {
		auto* ng = sampapi::v03dl::RefNetGame();
		return ng ? ng->GetPlayerPool() : nullptr;
	}
	default: {
		void* pNetGame = GetNetGame();
		if (!pNetGame || !g_fallback.playerPoolOffset)
			return nullptr;
		void** pPools = *reinterpret_cast<void***>(reinterpret_cast<uintptr_t>(pNetGame) + g_fallback.playerPoolOffset);
		if (!pPools)
			return nullptr;
		return pPools[6];
	}
	}
}

bool SAMPAdapter::IsChatInputActive()
{
	if (!g_sampBase)
		return false;
	switch (g_version) {
	case Version::V037_R1: {
		auto* input = sampapi::v037r1::RefInputBox();
		if (!input || !input->m_bEnabled)
			return false;
		auto* chat = sampapi::v037r1::RefChat();
		return (chat && chat->GetMode() == 2);
	}
	case Version::V037_R3: {
		auto* input = sampapi::v037r3::RefInputBox();
		if (!input || !input->m_bEnabled)
			return false;
		auto* chat = sampapi::v037r3::RefChat();
		return (chat && chat->GetMode() == 2);
	}
	case Version::V037_R5: {
		auto* input = sampapi::v037r5::RefInputBox();
		if (!input || !input->m_bEnabled)
			return false;
		auto* chat = sampapi::v037r5::RefChat();
		return (chat && chat->GetMode() == 2);
	}
	case Version::V03_DL: {
		auto* input = sampapi::v03dl::RefInputBox();
		if (!input || !input->m_bEnabled)
			return false;
		auto* chat = sampapi::v03dl::RefChat();
		return (chat && chat->GetMode() == 2);
	}
	default: {
		void* pChat = GetChat();
		if (!pChat)
			return false;
		int mode = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(pChat) + 0x64);
		return (mode == 2);
	}
	}
}

bool SAMPAdapter::IsDialogActive()
{
	if (!g_sampBase)
		return false;
	switch (g_version) {
	case Version::V037_R1: {
		auto* dlg = sampapi::v037r1::RefDialog();
		return (dlg && dlg->m_bIsActive);
	}
	case Version::V037_R3: {
		auto* dlg = sampapi::v037r3::RefDialog();
		return (dlg && dlg->m_bIsActive);
	}
	case Version::V037_R5: {
		auto* dlg = sampapi::v037r5::RefDialog();
		return (dlg && dlg->m_bIsActive);
	}
	case Version::V03_DL: {
		auto* dlg = sampapi::v03dl::RefDialog();
		return (dlg && dlg->m_bIsActive);
	}
	default: {
		void* pDialog = GetDialog();
		if (!pDialog)
			return false;
		int active = *reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(pDialog) + 0x28);
		return (active != 0);
	}
	}
}

bool SAMPAdapter::IsMenuOpened()
{
	if (!g_sampBase)
		return false;

	switch (g_version) {
	case Version::V037_R1: {
		auto* game = sampapi::v037r1::RefGame();
		return game && game->IsMenuVisible();
	}
	case Version::V037_R3: {
		auto* game = sampapi::v037r3::RefGame();
		return game && game->IsMenuVisible();
	}
	case Version::V037_R5: {
		auto* game = sampapi::v037r5::RefGame();
		return game && game->IsMenuVisible();
	}
	case Version::V03_DL: {
		auto* game = sampapi::v03dl::RefGame();
		return game && game->IsMenuVisible();
	}
	default:
		return false;
	}
}

const char* SAMPAdapter::GetHostname()
{
	if (!g_sampBase)
		return "SA-MP Server";
	switch (g_version) {
	case Version::V037_R1: {
		auto* ng = sampapi::v037r1::RefNetGame();
		return (ng && ng->m_szHostname[0]) ? ng->m_szHostname : "SA-MP Server";
	}
	case Version::V037_R3: {
		auto* ng = sampapi::v037r3::RefNetGame();
		return (ng && ng->m_szHostname[0]) ? ng->m_szHostname : "SA-MP Server";
	}
	case Version::V037_R5: {
		auto* ng = sampapi::v037r5::RefNetGame();
		return (ng && ng->m_szHostname[0]) ? ng->m_szHostname : "SA-MP Server";
	}
	case Version::V03_DL: {
		auto* ng = sampapi::v03dl::RefNetGame();
		return (ng && ng->m_szHostname[0]) ? ng->m_szHostname : "SA-MP Server";
	}
	default: {
		void* pNetGame = GetNetGame();
		if (!pNetGame || !g_fallback.hostnameOffset)
			return "SA-MP Server";
		return reinterpret_cast<const char*>(reinterpret_cast<uintptr_t>(pNetGame) + g_fallback.hostnameOffset);
	}
	}
}

static bool IsPrivateOrLocalHost(const char* host)
{
	if (!host || host[0] == '\0')
		return false;

	if (_stricmp(host, "127.0.0.1") == 0 || _stricmp(host, "localhost") == 0 || strcmp(host, "::1") == 0)
		return true;

	if (strncmp(host, "10.", 3) == 0 || strncmp(host, "192.168.", 8) == 0 || strncmp(host, "169.254.", 8) == 0)
		return true;

	if (strncmp(host, "172.", 4) == 0) {
		int secondOctet = 0;
		if (sscanf_s(host + 4, "%d", &secondOctet) == 1) {
			if (secondOctet >= 16 && secondOctet <= 31)
				return true;
		}
	}
	return false;
}

const char* SAMPAdapter::GetHostAddress()
{
	if (!g_sampBase)
		return "<unknown>";
	switch (g_version) {
	case Version::V037_R1: {
		auto* ng = sampapi::v037r1::RefNetGame();
		return (ng && ng->m_szHostAddress[0]) ? ng->m_szHostAddress : "<unknown>";
	}
	case Version::V037_R3: {
		auto* ng = sampapi::v037r3::RefNetGame();
		return (ng && ng->m_szHostAddress[0]) ? ng->m_szHostAddress : "<unknown>";
	}
	case Version::V037_R5: {
		auto* ng = sampapi::v037r5::RefNetGame();
		return (ng && ng->m_szHostAddress[0]) ? ng->m_szHostAddress : "<unknown>";
	}
	case Version::V03_DL: {
		auto* ng = sampapi::v03dl::RefNetGame();
		return (ng && ng->m_szHostAddress[0]) ? ng->m_szHostAddress : "<unknown>";
	}
	default:
		return "<unknown>";
	}
}

bool SAMPAdapter::IsLocalServer()
{
	if (!g_sampBase)
		return false;
	switch (g_version) {
	case Version::V037_R1: {
		auto* ng = sampapi::v037r1::RefNetGame();
		if (!ng)
			return false;
		if (ng->m_bLanMode)
			return true;
		return IsPrivateOrLocalHost(ng->m_szHostAddress);
	}
	case Version::V037_R3: {
		auto* ng = sampapi::v037r3::RefNetGame();
		if (!ng)
			return false;
		if (ng->m_bLanMode)
			return true;
		return IsPrivateOrLocalHost(ng->m_szHostAddress);
	}
	case Version::V037_R5: {
		auto* ng = sampapi::v037r5::RefNetGame();
		if (!ng)
			return false;
		if (ng->m_bLanMode)
			return true;
		return IsPrivateOrLocalHost(ng->m_szHostAddress);
	}
	case Version::V03_DL: {
		auto* ng = sampapi::v03dl::RefNetGame();
		if (!ng)
			return false;
		if (ng->m_bLanMode)
			return true;
		return IsPrivateOrLocalHost(ng->m_szHostAddress);
	}
	default:
		return false;
	}
}

void SAMPAdapter::SetCursorMode(int mode, bool hideCursor)
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		auto* game = sampapi::v037r1::RefGame();
		if (game)
			game->SetCursorMode(mode, hideCursor ? 1 : 0);
		return;
	}
	case Version::V037_R3: {
		auto* game = sampapi::v037r3::RefGame();
		if (game)
			game->SetCursorMode(mode, hideCursor ? 1 : 0);
		return;
	}
	case Version::V037_R5: {
		auto* game = sampapi::v037r5::RefGame();
		if (game)
			game->SetCursorMode(mode, hideCursor ? 1 : 0);
		return;
	}
	case Version::V03_DL: {
		auto* game = sampapi::v03dl::RefGame();
		if (game)
			game->SetCursorMode(mode, hideCursor ? 1 : 0);
		return;
	}
	default: {
		void* pGame = GetGame();
		if (!pGame || !g_fallback.fnSetCursorMode)
			return;
		typedef void(__thiscall * SetCursorMode_t)(void*, int, BOOL);
		reinterpret_cast<SetCursorMode_t>(g_sampBase + g_fallback.fnSetCursorMode)(pGame, mode, hideCursor ? 1 : 0);
		return;
	}
	}
}

void SAMPAdapter::EnableHUD(bool enable)
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		auto* game = sampapi::v037r1::RefGame();
		if (game)
			game->EnableHUD(enable ? 1 : 0);
		return;
	}
	case Version::V037_R3: {
		auto* game = sampapi::v037r3::RefGame();
		if (game)
			game->EnableHUD(enable ? 1 : 0);
		return;
	}
	case Version::V037_R5: {
		auto* game = sampapi::v037r5::RefGame();
		if (game)
			game->EnableHUD(enable ? 1 : 0);
		return;
	}
	case Version::V03_DL: {
		auto* game = sampapi::v03dl::RefGame();
		if (game)
			game->EnableHUD(enable ? 1 : 0);
		return;
	}
	default: {
		void* pGame = GetGame();
		if (!pGame || !g_fallback.fnEnableHUD)
			return;
		typedef void(__thiscall * EnableHUD_t)(void*, BOOL);
		reinterpret_cast<EnableHUD_t>(g_sampBase + g_fallback.fnEnableHUD)(pGame, enable ? 1 : 0);
		return;
	}
	}
}

void SAMPAdapter::EnableRadar(bool enable)
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		auto* game = sampapi::v037r1::RefGame();
		if (game)
			game->EnableRadar(enable ? 1 : 0);
		return;
	}
	case Version::V037_R3: {
		auto* game = sampapi::v037r3::RefGame();
		if (game)
			game->EnableRadar(enable ? 1 : 0);
		return;
	}
	case Version::V037_R5: {
		auto* game = sampapi::v037r5::RefGame();
		if (game)
			game->EnableRadar(enable ? 1 : 0);
		return;
	}
	case Version::V03_DL: {
		auto* game = sampapi::v03dl::RefGame();
		if (game)
			game->EnableRadar(enable ? 1 : 0);
		return;
	}
	default: {
		void* pGame = GetGame();
		if (!pGame || !g_fallback.fnEnableRadar)
			return;
		typedef void(__thiscall * EnableRadar_t)(void*, BOOL);
		reinterpret_cast<EnableRadar_t>(g_sampBase + g_fallback.fnEnableRadar)(pGame, enable ? 1 : 0);
		return;
	}
	}
}

void SAMPAdapter::DisableNativeChat()
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		if (auto* pChat = sampapi::v037r1::RefChat()) {
			SAMPAdapter::lastChatMode = (sampapi::v037r1::CChat::DisplayMode)(pChat->m_nMode);
			pChat->m_nMode = sampapi::v037r1::CChat::DisplayMode::DISPLAY_MODE_OFF;
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V037_R3: {
		if (auto* pChat = sampapi::v037r3::RefChat()) {
			SAMPAdapter::lastChatMode = (sampapi::v037r3::CChat::DisplayMode)(pChat->m_nMode);
			pChat->m_nMode = sampapi::v037r3::CChat::DisplayMode::DISPLAY_MODE_OFF;
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V037_R5: {
		if (auto* pChat = sampapi::v037r5::RefChat()) {
			SAMPAdapter::lastChatMode = (sampapi::v037r5::CChat::DisplayMode)(pChat->m_nMode);
			pChat->m_nMode = sampapi::v037r5::CChat::DisplayMode::DISPLAY_MODE_OFF;
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V03_DL: {
		if (auto* pChat = sampapi::v03dl::RefChat()) {
			SAMPAdapter::lastChatMode = (sampapi::v03dl::CChat::DisplayMode)(pChat->m_nMode);
			pChat->m_nMode = sampapi::v03dl::CChat::DisplayMode::DISPLAY_MODE_OFF;
			pChat->m_bRedraw = true;
		}
		return;
	}
	default: {
		void* pChat = GetChat();
		if (!pChat)
			return;
		SAMPAdapter::lastChatMode = (sampapi::v037r1::CChat::DisplayMode)(*reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(pChat) + 0x64));
		*reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(pChat) + 0x64) = sampapi::v037r1::CChat::DisplayMode::DISPLAY_MODE_OFF;
		return;
	}
	}
}

void SAMPAdapter::RestoreNativeChatState()
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		if (auto* pChat = sampapi::v037r1::RefChat()) {
			pChat->m_nMode = std::visit([](auto mode) { return static_cast<int>(mode); }, SAMPAdapter::lastChatMode);
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V037_R3: {
		if (auto* pChat = sampapi::v037r3::RefChat()) {
			pChat->m_nMode = std::visit([](auto mode) { return static_cast<int>(mode); }, SAMPAdapter::lastChatMode);
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V037_R5: {
		if (auto* pChat = sampapi::v037r5::RefChat()) {
			pChat->m_nMode = std::visit([](auto mode) { return static_cast<int>(mode); }, SAMPAdapter::lastChatMode);
			pChat->m_bRedraw = true;
		}
		return;
	}
	case Version::V03_DL: {
		if (auto* pChat = sampapi::v03dl::RefChat()) {
			pChat->m_nMode = std::visit([](auto mode) { return static_cast<int>(mode); }, SAMPAdapter::lastChatMode);
			pChat->m_bRedraw = true;
		}
		return;
	}
	default: {
		void* pChat = GetChat();
		if (!pChat)
			return;
		*reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(pChat) + 0x64) = std::visit([](auto mode) { return static_cast<int>(mode); }, SAMPAdapter::lastChatMode);
		return;
	}
	}
}

void SAMPAdapter::HideNativeUI()
{
	if (!g_sampBase || g_nativeUiStateSaved)
		return;

	g_previousHudEnabled = CHud::m_Wants_To_Draw_Hud;
	g_previousRadarEnabled = !CHud::bScriptDontDisplayRadar;
	DisableNativeChat();
	g_nativeUiStateSaved = true;
	EnableHUD(false);
	EnableRadar(false);
}

void SAMPAdapter::RestoreNativeUI()
{
	if (!g_sampBase || !g_nativeUiStateSaved)
		return;

	EnableHUD(g_previousHudEnabled);
	EnableRadar(g_previousRadarEnabled);
	RestoreNativeChatState();
	g_nativeUiStateSaved = false;
}

void SAMPAdapter::DisableNativeScoreboard()
{
	if (!g_sampBase)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		auto* sb = sampapi::v037r1::RefScoreboard();
		if (sb)
			sb->m_bIsEnabled = 0;
		return;
	}
	case Version::V037_R3: {
		auto* sb = sampapi::v037r3::RefScoreboard();
		if (sb)
			sb->m_bIsEnabled = 0;
		return;
	}
	case Version::V037_R5: {
		auto* sb = sampapi::v037r5::RefScoreboard();
		if (sb)
			sb->m_bIsEnabled = 0;
		return;
	}
	case Version::V03_DL: {
		auto* sb = sampapi::v03dl::RefScoreboard();
		if (sb)
			sb->m_bIsEnabled = 0;
		return;
	}
	default: {
		void* pScoreboard = GetScoreboard();
		if (pScoreboard) {
			*reinterpret_cast<int*>(pScoreboard) = 0;
		}
		return;
	}
	}
}

bool SAMPAdapter::HookNativeScoreboard(ScoreboardTriggerCallback onTrigger)
{
	if (!g_sampBase || !g_hookOffsets.fnScoreboardDraw || !g_hookOffsets.fnScoreboardEnable) {
		ClientLog(LogLevel::Error, std::format("HookNativeScoreboard failed: invalid base ({:#x}) or missing hook offsets (Draw: {:#x}, Enable: {:#x})", g_sampBase, g_hookOffsets.fnScoreboardDraw, g_hookOffsets.fnScoreboardEnable));
		return false;
	}
	if (g_drawHookCreated && g_enableHookCreated)
		return true;
	if (g_drawHookCreated || g_enableHookCreated)
		UnhookNativeScoreboard();

	g_onScoreboardTrigger = onTrigger;

	g_pTargetDraw = reinterpret_cast<void*>(g_sampBase + g_hookOffsets.fnScoreboardDraw);
	g_pTargetEnable = reinterpret_cast<void*>(g_sampBase + g_hookOffsets.fnScoreboardEnable);

	// 1. Hook CScoreboard::Draw to pause/cancel native rendering
	MH_STATUS drawStatus = MH_CreateHook(g_pTargetDraw, reinterpret_cast<void*>(&OnScoreboardDraw), reinterpret_cast<void**>(&oScoreboardDraw));
	if (drawStatus != MH_OK) {
		ClientLog(LogLevel::Error, std::format("Failed to hook CScoreboard::Draw ({:#x}): {}", reinterpret_cast<uintptr_t>(g_pTargetDraw), MH_StatusToString(drawStatus)));
		g_pTargetDraw = nullptr;
		g_pTargetEnable = nullptr;
		g_onScoreboardTrigger = nullptr;
		return false;
	}
	g_drawHookCreated = true;
	MH_STATUS drawEnableStatus = MH_EnableHook(g_pTargetDraw);
	if (drawEnableStatus != MH_OK) {
		ClientLog(LogLevel::Error, std::format("Failed to enable CScoreboard::Draw hook: {}", MH_StatusToString(drawEnableStatus)));
		UnhookNativeScoreboard();
		return false;
	}
	ClientLog(LogLevel::Info, std::format("CScoreboard::Draw ({:#x}) hooked successfully via MinHook", reinterpret_cast<uintptr_t>(g_pTargetDraw)));

	// 2. Hook CScoreboard::Enable to intercept native scoreboard trigger and open custom ImGui scoreboard
	MH_STATUS enStatus = MH_CreateHook(g_pTargetEnable, reinterpret_cast<void*>(&OnScoreboardEnable), reinterpret_cast<void**>(&oScoreboardEnable));
	if (enStatus != MH_OK) {
		ClientLog(LogLevel::Error, std::format("Failed to hook CScoreboard::Enable ({:#x}): {}", reinterpret_cast<uintptr_t>(g_pTargetEnable), MH_StatusToString(enStatus)));
		UnhookNativeScoreboard();
		return false;
	}
	g_enableHookCreated = true;
	MH_STATUS enableStatus = MH_EnableHook(g_pTargetEnable);
	if (enableStatus != MH_OK) {
		ClientLog(LogLevel::Error, std::format("Failed to enable CScoreboard::Enable hook: {}", MH_StatusToString(enableStatus)));
		UnhookNativeScoreboard();
		return false;
	}
	ClientLog(LogLevel::Info, std::format("CScoreboard::Enable ({:#x}) hooked successfully via MinHook", reinterpret_cast<uintptr_t>(g_pTargetEnable)));

	return true;
}

void SAMPAdapter::UnhookNativeScoreboard()
{
	const bool hadHooks = g_drawHookCreated || g_enableHookCreated;

	if (g_pTargetDraw && g_drawHookCreated) {
		MH_STATUS disStatus = MH_DisableHook(g_pTargetDraw);
		if (disStatus != MH_OK && disStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to disable CScoreboard::Draw hook: {}", MH_StatusToString(disStatus)));
		}
		MH_STATUS remStatus = MH_RemoveHook(g_pTargetDraw);
		if (remStatus != MH_OK && remStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to remove CScoreboard::Draw hook: {}", MH_StatusToString(remStatus)));
		}
		g_pTargetDraw = nullptr;
		oScoreboardDraw = nullptr;
		g_drawHookCreated = false;
	}
	if (g_pTargetEnable && g_enableHookCreated) {
		MH_STATUS disStatus = MH_DisableHook(g_pTargetEnable);
		if (disStatus != MH_OK && disStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to disable CScoreboard::Enable hook: {}", MH_StatusToString(disStatus)));
		}
		MH_STATUS remStatus = MH_RemoveHook(g_pTargetEnable);
		if (remStatus != MH_OK && remStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to remove CScoreboard::Enable hook: {}", MH_StatusToString(remStatus)));
		}
		g_pTargetEnable = nullptr;
		oScoreboardEnable = nullptr;
		g_enableHookCreated = false;
	}
	g_pTargetDraw = nullptr;
	g_pTargetEnable = nullptr;
	g_onScoreboardTrigger = nullptr;
	if (hadHooks)
		ClientLog(LogLevel::Info, "Native scoreboard hooks uninstalled");
}

bool SAMPAdapter::SendScoreboardClientReady()
{
	RakNet::BitStream rpc;
	ScoreboardProtocol::WriteHeader(rpc, ScoreboardProtocol::Action::ClientReady);
	if (!rakhook::send_rpc(ScoreboardProtocol::RpcId, &rpc, PacketPriority::HIGH_PRIORITY, PacketReliability::RELIABLE, 0, false)) {
		ClientLog(LogLevel::Warning, "Scoreboard client-ready sync request could not be sent yet");
		return false;
	}
	ClientLog(LogLevel::Info, "Sent scoreboard client-ready sync request");
	return true;
}

void SAMPAdapter::SendScoreboardPlayerClick(uint16_t playerId)
{
	RakNet::BitStream rpc;
	ScoreboardProtocol::WriteHeader(rpc, ScoreboardProtocol::Action::ClickPlayer);
	rpc.Write(playerId);
	if (!rakhook::send_rpc(ScoreboardProtocol::RpcId, &rpc, PacketPriority::HIGH_PRIORITY, PacketReliability::RELIABLE, 0, false)) {
		ClientLog(LogLevel::Error, std::format("Failed to send scoreboard player-click action for player ID {}", playerId));
		return;
	}
	ClientLog(LogLevel::Debug, std::format("Sent scoreboard player-click action for player ID {}", playerId));
}

void SAMPAdapter::RequestScoresUpdate()
{
	RakNet::BitStream rpc;
	rakhook::send_rpc(155, &rpc, PacketPriority::HIGH_PRIORITY, PacketReliability::RELIABLE, 0, false);
	ClientLog(LogLevel::Trace, "Sent scores/pings request RPC (155)");
}

void SAMPAdapter::AddChatMessage(uint32_t color, const char* text)
{
	if (!g_sampBase || !text)
		return;
	switch (g_version) {
	case Version::V037_R1: {
		auto* chat = sampapi::v037r1::RefChat();
		if (chat)
			chat->AddMessage(color, text);
		return;
	}
	case Version::V037_R3: {
		auto* chat = sampapi::v037r3::RefChat();
		if (chat)
			chat->AddMessage(color, text);
		return;
	}
	case Version::V037_R5: {
		auto* chat = sampapi::v037r5::RefChat();
		if (chat)
			chat->AddMessage(color, text);
		return;
	}
	case Version::V03_DL: {
		auto* chat = sampapi::v03dl::RefChat();
		if (chat)
			chat->AddMessage(color, text);
		return;
	}
	default: {
		void* pChat = GetChat();
		if (!pChat || !g_fallback.fnAddChatMessage)
			return;
		typedef void(__thiscall * AddChatMessage_t)(void*, uint32_t, const char*);
		reinterpret_cast<AddChatMessage_t>(g_sampBase + g_fallback.fnAddChatMessage)(pChat, color, text);
		return;
	}
	}
}

bool SAMPAdapter::SynchronizePlayerPool(PlayerTracker& tracker)
{
	if (!g_sampBase)
		return false;
	ClientLog(LogLevel::Debug, std::format("Synchronizing player pool with SA-MP memory (version: {})", GetVersionString()));
	switch (g_version) {
	case Version::V037_R1: {
		auto* ng = sampapi::v037r1::RefNetGame();
		auto* pool = ng ? ng->GetPlayerPool() : nullptr;
		uint16_t localId = pool ? pool->m_localInfo.m_nId : 0;
		return SyncPool<sampapi::v037r1::CNetGame, sampapi::v037r1::CPlayerPool>(ng, tracker, localId);
	}
	case Version::V037_R2:
	case Version::V037_R4: {
		// samp-api does not provide full player pool definitions for 0.3.7-R2 and 0.3.7-R4.
		// Player pool sync is safely auto-disabled for these versions.
		static bool loggedR2R4 = false;
		if (!loggedR2R4) {
			loggedR2R4 = true;
			ClientLog(LogLevel::Info, std::format("Player pool synchronization auto-disabled for SA-MP version {}", GetVersionString()));
		}
		return false;
	}
	case Version::V037_R3: {
		auto* ng = sampapi::v037r3::RefNetGame();
		auto* pool = ng ? ng->GetPlayerPool() : nullptr;
		uint16_t localId = pool ? pool->m_localInfo.m_nId : 0;
		return SyncPool<sampapi::v037r3::CNetGame, sampapi::v037r3::CPlayerPool>(ng, tracker, localId);
	}
	case Version::V037_R5: {
		auto* ng = sampapi::v037r5::RefNetGame();
		auto* pool = ng ? ng->GetPlayerPool() : nullptr;
		uint16_t localId = pool ? pool->m_localInfo.m_nId : 0;
		return SyncPool<sampapi::v037r5::CNetGame, sampapi::v037r5::CPlayerPool>(ng, tracker, localId);
	}
	case Version::V03_DL: {
		auto* ng = sampapi::v03dl::RefNetGame();
		auto* pool = ng ? ng->GetPlayerPool() : nullptr;
		uint16_t localId = pool ? pool->m_nLocalPlayerId : 0;
		return SyncPool<sampapi::v03dl::CNetGame, sampapi::v03dl::CPlayerPool>(ng, tracker, localId);
	}
	default:
		return false;
	}
}
