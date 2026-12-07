#include "Plugin.h"
#include <RakHook/rakhook.hpp>
#include "Config.h"
#include "Logger.h"
#include "PluginGUI.h"
#include "SAMPAdapter.h"
#include <MinHook.h>
#include <RakNet/StringCompressor.h>
#include <atomic>

std::atomic<bool> Plugin::initialized { false };

namespace {
Plugin* g_pPluginInstance = nullptr;
bool g_initializationStarted = false;
bool g_renderInitialized = false;
bool g_handlersRegistered = false;
bool g_rakhookInitFailureLogged = false;
bool g_stringCompressorReferenced = false;
}

void Plugin::game_loop()
{
	game_loop_hook.call_original();
	BackgroundInitializationWorker();
}

Plugin::Plugin(HMODULE hndl)
	: hModule(hndl)
	, playerTracker()
	, networking(playerTracker)
	, render(playerTracker)
{
	g_pPluginInstance = this;
	ConfigManager::Get().Load();
	game_loop_hook.add(&Plugin::game_loop);
}

Plugin::~Plugin()
{
	Plugin::shutdown_for_unload();
}

void Plugin::shutdown_for_unload()
{
	initialized = false;
	g_initializationStarted = false;
	Plugin::initialized = false;
	g_renderInitialized = false;
	g_handlersRegistered = false;
	rakhook::on_receive_rpc.clear();
	rakhook::on_send_rpc.clear();
	rakhook::on_receive_packet.clear();
	rakhook::on_send_packet.clear();

	if (GetModuleHandleA("samp.dll") != nullptr) {
		rakhook::destroy();
		ClientLog(LogLevel::Debug, "RakHook destroyed");
	}

	SAMPAdapter::UnhookNativeScoreboard();
	if (g_stringCompressorReferenced) {
		StringCompressor::RemoveReference();
		g_stringCompressorReferenced = false;
	}

	if (g_pPluginInstance) {
		g_pPluginInstance->render.GetGUI().CloseScoreboard();
		g_pPluginInstance->render.Unhook();
	}

	game_loop_hook.remove();
	g_pPluginInstance = nullptr;
	ClientLog(LogLevel::Info, "Plugin instance destroyed");
}

void BackgroundInitializationWorker()
{
	if (!g_initializationStarted) {
		g_initializationStarted = true;
		ClientLog(LogLevel::Info, "Main-thread initialization worker started");
	}

	while (!Plugin::initialized) {
		if (GetModuleHandleA("samp.dll") == nullptr)
			return;

		if (!rakhook::samp_addr() || rakhook::samp_version() == rakhook::samp_ver::unknown)
			return;

		if (!SAMPAdapter::IsReady())
			return;

		if (!rakhook::initialize()) {
			if (!g_rakhookInitFailureLogged) {
				ClientLog(LogLevel::Error, "RakHook initialization failed; will retry on the next game-loop call");
				g_rakhookInitFailureLogged = true;
			}
			return;
		}

		g_rakhookInitFailureLogged = false;
		Plugin::initialized = true;
		ClientLog(LogLevel::Info, std::format("SA-MP client ready: version '{}'", SAMPAdapter::GetVersionString()));

		if (SAMPAdapter::GetVersion() == SAMPAdapter::Version::V037_R2 || SAMPAdapter::GetVersion() == SAMPAdapter::Version::V037_R4) {
			ConfigManager::Get().Config().periodicSyncWithPlayerPool = false;
			ClientLog(LogLevel::Info, std::format("Periodic player pool sync auto-disabled for SA-MP version {}", SAMPAdapter::GetVersionString()));
		}

		if (ConfigManager::Get().Config().enableWelcomeMessage) {
			std::string welcome = "{6495ED}[BrownTurbo-Scoreboard] {FFFFFF}ASI is loaded.";
			SAMPAdapter::AddChatMessage(0x6495EDFF, welcome.c_str());
		}
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	if (Plugin::initialized && !g_stringCompressorReferenced) {
		StringCompressor::AddReference();
		g_stringCompressorReferenced = true;
	}

	if (Plugin::initialized && g_pPluginInstance) {
		using namespace std::placeholders;
		if (!g_handlersRegistered) {
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onJoinClient, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onQuitClient, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onUpdateScoresPings, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onScoreboardRpc, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onSetPlayerColor, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onSetPlayerName, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_rpc += std::bind(&PluginNetworking::onInitGame, &g_pPluginInstance->networking, _1, _2);
			rakhook::on_receive_packet += std::bind(&PluginNetworking::onConnectionAccept, &g_pPluginInstance->networking, _1);
			g_handlersRegistered = true;
			ClientLog(LogLevel::Info, "All RakHook RPC and packet handlers registered");

			// InitGame may have already been processed before hooks were installed
			// (late ASI load). Kick off ClientReady retries if we are already in-game.
			if (SAMPAdapter::GetNetGame() != nullptr) {
				ClientLog(LogLevel::Info, "Already connected when handlers registered; requesting scoreboard state sync");
				PluginGUI::RequestStateSync();
			}
		}
	}

	// Wait for GTA SA to initialize its Direct3D9 device (DEVICE_PTR = 0xC97C28)
	if (!g_renderInitialized) {
		DWORD deviceAddr = 0;
		int attempts = 0;
		while ((deviceAddr = *reinterpret_cast<DWORD*>(0xC97C28)) == 0 && attempts < 100) {
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
			++attempts;
		}
		if (deviceAddr != 0 && g_pPluginInstance) {
			ClientLog(LogLevel::Info, std::format("GTA SA D3D9 device found at {:#x}, initializing render hooks", deviceAddr));
			g_renderInitialized = g_pPluginInstance->render.InitializeHooks(deviceAddr);
		}
	}
}
