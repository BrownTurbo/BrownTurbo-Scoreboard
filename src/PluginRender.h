#pragma once
#include <windows.h>
#include <d3d9.h>
#include "PlayerTracker.h"
#include "PluginGUI.h"
#include <cstdint>

class PluginRender {
	PlayerTracker& playerTracker;
	bool ImGuiinited;
	PluginGUI GUI;

public:
	PluginRender(PlayerTracker& tracker);
	~PluginRender();

	bool InitializeHooks(uintptr_t deviceAddr);
	void Unhook();

	void initImGui(IDirect3DDevice9* pDevice, HWND hwnd);
	void renderFrame(IDirect3DDevice9* pDevice);
	void lostDevice();
	void resetDevice(IDirect3DDevice9* pDevice);
	LRESULT wndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	PluginGUI& GetGUI() { return GUI; }
};
