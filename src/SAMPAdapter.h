#pragma once
#include <windows.h>
#include <cstdint>
#include <string>

typedef void (*ScoreboardTriggerCallback)();

class SAMPAdapter {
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

	static void* GetNetGame();
	static void* GetChat();
	static void* GetGame();
	static void* GetDialog();
	static void* GetScoreboard();
	static void* GetPlayerPool();

	static bool IsChatInputActive();
	static bool IsDialogActive();
	static bool IsMenuOpened();

	static const char* GetHostname();
	static const char* GetHostAddress();
	static bool IsLocalServer();
	static void SetCursorMode(int mode, bool hideCursor);
	static void EnableHUD(bool enable);
	static void EnableRadar(bool enable);
	static void DisableNativeScoreboard();
	static bool HookNativeScoreboard(ScoreboardTriggerCallback onTrigger);
	static void UnhookNativeScoreboard();
	static bool SendScoreboardClientReady();
	static void SendScoreboardPlayerClick(uint16_t playerId);
	static void RequestScoresUpdate();
	static void AddChatMessage(uint32_t color, const char* text);

	static bool SynchronizePlayerPool(class PlayerTracker& tracker);
};
