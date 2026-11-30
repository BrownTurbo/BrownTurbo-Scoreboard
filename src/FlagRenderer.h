#pragma once
#include <windows.h>
#include <d3d9.h>
#include <imgui.h>

class FlagRenderer {
public:
	static bool Initialize(IDirect3DDevice9* pDevice);
	static void Shutdown();
	static void OnLostDevice();
	static void OnResetDevice(IDirect3DDevice9* pDevice);

	static bool DrawFlag(const char* countryCode, float width = 24.0f, float height = 16.0f);
	static void DrawBlankFlag(ImDrawList* drawList, const ImVec2& min, const ImVec2& max);
	static IDirect3DTexture9* GetTexture();
};
