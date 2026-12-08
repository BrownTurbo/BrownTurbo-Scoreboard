#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <variant>

#include <sampapi/CChat.h>
#include <sampapi/CDeathWindow.h>
#include <sampapi/CDialog.h>
#include <sampapi/CGame.h>
#include <sampapi/CNetGame.h>
#include <sampapi/CPlayerPool.h>
#include <sampapi/CScoreboard.h>

#pragma pack(push, 1)
namespace sampapi::v037r2 {
struct CChat {
	std::uint8_t pad_0[0x08];
	int m_nMode;
};

struct CGame;
struct CPlayerPool;

struct CNetGame {
	std::uint8_t pad_0[0x20];
	char m_szHostAddress[257];
	char m_szHostname[257];
	std::uint8_t pad_222[0x225 - 0x222];
	BOOL m_bLanMode;
	std::uint8_t pad_229[0x3C5 - 0x229];
	void** m_pPools;
};

struct CInput {
	std::uint8_t pad_0[0x14E0];
	BOOL m_bEnabled;
};

struct CDialog {
	std::uint8_t pad_0[0x28];
	BOOL m_bIsActive;
};

struct CScoreboard {
	BOOL m_bIsEnabled;
};

struct CDeathWindow {
	BOOL m_bEnabled;
};
}

namespace sampapi::v037r4 {
struct CChat {
	std::uint8_t pad_0[0x08];
	int m_nMode;
};

struct CGame;
struct CPlayerPool;

struct CNetGame {
	std::uint8_t pad_0[0x30];
	char m_szHostAddress[257];
	char m_szHostname[257];
	std::uint8_t pad_232[0x239 - 0x232];
	BOOL m_bLanMode;
	std::uint8_t pad_23D[0x3DE - 0x23D];
	void** m_pPools;
};

struct CInput {
	std::uint8_t pad_0[0x14E0];
	BOOL m_bEnabled;
};

struct CDialog {
	std::uint8_t pad_0[0x28];
	BOOL m_bIsActive;
};

struct CScoreboard {
	BOOL m_bIsEnabled;
};

struct CDeathWindow {
	BOOL m_bEnabled;
};
}
#pragma pack(pop)

typedef void (*ScoreboardTriggerCallback)();

class SAMPAdapter {
private:
	using NetGameVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CNetGame*,
		sampapi::v037r2::CNetGame*,
		sampapi::v037r3::CNetGame*,
		sampapi::v037r4::CNetGame*,
		sampapi::v037r5::CNetGame*,
		sampapi::v03dl::CNetGame*,
		void*>;

	using PlayerPoolVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CPlayerPool*,
		sampapi::v037r2::CPlayerPool*,
		sampapi::v037r3::CPlayerPool*,
		sampapi::v037r4::CPlayerPool*,
		sampapi::v037r5::CPlayerPool*,
		sampapi::v03dl::CPlayerPool*,
		void*>;

	using ChatVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CChat*,
		sampapi::v037r2::CChat*,
		sampapi::v037r3::CChat*,
		sampapi::v037r4::CChat*,
		sampapi::v037r5::CChat*,
		sampapi::v03dl::CChat*,
		void*>;

	using GameVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CGame*,
		sampapi::v037r2::CGame*,
		sampapi::v037r3::CGame*,
		sampapi::v037r4::CGame*,
		sampapi::v037r5::CGame*,
		sampapi::v03dl::CGame*,
		void*>;

	using DialogVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CDialog*,
		sampapi::v037r2::CDialog*,
		sampapi::v037r3::CDialog*,
		sampapi::v037r4::CDialog*,
		sampapi::v037r5::CDialog*,
		sampapi::v03dl::CDialog*,
		void*>;

	using DeathWindowVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CDeathWindow*,
		sampapi::v037r2::CDeathWindow*,
		sampapi::v037r3::CDeathWindow*,
		sampapi::v037r4::CDeathWindow*,
		sampapi::v037r5::CDeathWindow*,
		sampapi::v03dl::CDeathWindow*,
		void*>;

	using ScoreboardVariant = std::variant<
		std::nullptr_t,
		sampapi::v037r1::CScoreboard*,
		sampapi::v037r2::CScoreboard*,
		sampapi::v037r3::CScoreboard*,
		sampapi::v037r4::CScoreboard*,
		sampapi::v037r5::CScoreboard*,
		sampapi::v03dl::CScoreboard*,
		void*>;

	static int lastChatMode;

public:
	enum class Version {
		Unknown,
		V037_R1,
		V037_R2,
		V037_R3,
		V037_R4,
		V037_R5,
		V03_DL
	};

	static bool Initialize();
	static bool IsReady();
	static Version GetVersion();
	static const char* GetVersionString();
	static uintptr_t GetSampBase();

	static NetGameVariant GetNetGame();
	static ChatVariant GetChat();
	static GameVariant GetGame();
	static DialogVariant GetDialog();
	static ScoreboardVariant GetScoreboard();
	static DeathWindowVariant GetDeathWindow();
	static PlayerPoolVariant GetPlayerPool();

	static bool IsChatInputActive();
	static bool IsDialogActive();
	static bool IsMenuOpened();

	static const char* GetHostname();
	static const char* GetHostAddress();
	static bool IsLocalServer();
	static void SetCursorMode(int mode, bool hideCursor);
	static void EnableHUD(bool enable);
	static void EnableRadar(bool enable);
	static void DisableNativeChat();
	static void RestoreNativeChatState();
	static void HideNativeUI();
	static void RestoreNativeUI();
	static void DisableNativeScoreboard();
	static bool HookNativeScoreboard(ScoreboardTriggerCallback onTrigger);
	static void UnhookNativeScoreboard();
	static bool SendScoreboardClientReady();
	static void SendScoreboardPlayerClick(uint16_t playerId);
	static void RequestScoresUpdate();
	static void AddChatMessage(uint32_t color, const char* text);

	static bool SynchronizePlayerPool(class PlayerTracker& tracker);
};
