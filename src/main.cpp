#include "Plugin.h"
#include "Logger.h"
#include <format>
#include <memory>

std::unique_ptr<Plugin> plugin;

BOOL APIENTRY DllMain(HMODULE hModule, DWORD dwReason, LPVOID lpReserved)
{
	if (dwReason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(hModule);
		ClientLog(LogLevel::Info, "================= Loaded =================");
		ClientLog(LogLevel::Debug, std::format("DllMain: DLL_PROCESS_ATTACH (hModule: {:#x})", reinterpret_cast<uintptr_t>(hModule)));
		plugin = std::make_unique<Plugin>(hModule);
	} else if (dwReason == DLL_PROCESS_DETACH) {
		ClientLog(LogLevel::Debug, "DllMain: DLL_PROCESS_DETACH - resetting plugin instance");
		plugin.reset();
		ClientLog(LogLevel::Info, "================ Unloaded ================");
	}
	return true;
}
