#pragma once

#include <windows.h>
#include "GUIHooksClasses.hpp"
#include "PlayerTracker.h"
#include "PluginNetworking.h"
#include "PluginRender.h"
#include <atomic>

class Plugin {
public:
	Plugin(HMODULE hndl);
	~Plugin();

	static void game_loop();
	static void shutdown_for_unload();

	HMODULE hModule;

	static std::atomic<bool> initialized;
	static c_hook<void (*)()> game_loop_hook;

	PlayerTracker playerTracker;
	PluginNetworking networking;
	PluginRender render;
};

inline c_hook<void (*)()> Plugin::game_loop_hook = { 0x561B10 };
void BackgroundInitializationWorker();
