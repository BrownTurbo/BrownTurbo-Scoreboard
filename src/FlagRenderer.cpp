#include "FlagRenderer.h"
#include "FlagAtlas.h"
#include "Logger.h"
#include "stb_image.h"
#include <format>

namespace {
IDirect3DTexture9* g_pFlagTexture = nullptr;
IDirect3DDevice9* g_pD3DDevice = nullptr;
}

bool FlagRenderer::Initialize(IDirect3DDevice9* pDevice)
{
	if (g_pFlagTexture)
		return true;
	if (!pDevice) {
		ClientLog(LogLevel::Error, "FlagRenderer::Initialize: null D3D9 device");
		return false;
	}
	g_pD3DDevice = pDevice;

	int w = 0, h = 0, channels = 0;
	unsigned char* pixels = stbi_load_from_memory(
		g_flagAtlasPngData,
		static_cast<int>(g_flagAtlasPngSize),
		&w, &h, &channels, 4);

	if (!pixels) {
		ClientLog(LogLevel::Error, "FlagRenderer::Initialize: failed to decode PNG atlas data");
		return false;
	}

	// Convert RGBA to ARGB for D3D9 D3DFMT_A8R8G8B8
	uint32_t* p32 = reinterpret_cast<uint32_t*>(pixels);
	int total = w * h;
	for (int i = 0; i < total; ++i) {
		uint32_t col = p32[i];
		uint32_t r = (col & 0x000000FF);
		uint32_t g = (col & 0x0000FF00);
		uint32_t b = (col & 0x00FF0000) >> 16;
		uint32_t a = (col & 0xFF000000);
		p32[i] = a | (r << 16) | g | b;
	}

	HRESULT hr = pDevice->CreateTexture(
		w, h, 1, 0,
		D3DFMT_A8R8G8B8,
		D3DPOOL_MANAGED,
		&g_pFlagTexture,
		NULL);

	if (SUCCEEDED(hr) && g_pFlagTexture) {
		D3DLOCKED_RECT lr;
		if (SUCCEEDED(g_pFlagTexture->LockRect(0, &lr, NULL, 0))) {
			for (int y = 0; y < h; ++y) {
				memcpy(reinterpret_cast<char*>(lr.pBits) + y * lr.Pitch, pixels + y * w * 4, w * 4);
			}
			g_pFlagTexture->UnlockRect(0);
		}
		ClientLog(LogLevel::Info, std::format("FlagRenderer: texture atlas created successfully ({}x{}, {} bytes)", w, h, w * h * 4));
	} else {
		ClientLog(LogLevel::Error, std::format("FlagRenderer: CreateTexture failed with HRESULT {:#x}", hr));
	}

	stbi_image_free(pixels);
	return (g_pFlagTexture != nullptr);
}

void FlagRenderer::Shutdown()
{
	if (g_pFlagTexture) {
		g_pFlagTexture->Release();
		g_pFlagTexture = nullptr;
		ClientLog(LogLevel::Debug, "FlagRenderer texture released");
	}
	g_pD3DDevice = nullptr;
}

void FlagRenderer::OnLostDevice()
{
	// D3DPOOL_MANAGED textures do not need to be released on LostDevice
}

void FlagRenderer::OnResetDevice(IDirect3DDevice9* pDevice)
{
	if (!g_pFlagTexture && pDevice) {
		ClientLog(LogLevel::Debug, "FlagRenderer recreating texture on device reset");
		Initialize(pDevice);
	}
}

bool FlagRenderer::DrawFlag(const char* countryCode, float width, float height)
{
	if (!g_pFlagTexture)
		return false;
	float u0, v0, u1, v1;
	if (GetFlagUV(countryCode, u0, v0, u1, v1)) {
		ImGui::Image(
			reinterpret_cast<ImTextureID>(g_pFlagTexture),
			ImVec2(width, height),
			ImVec2(u0, v0),
			ImVec2(u1, v1));
		return true;
	}
	return false;
}

void FlagRenderer::DrawBlankFlag(ImDrawList* drawList, const ImVec2& min, const ImVec2& max)
{
	if (!drawList)
		return;
	// Draw a blank grey country flag rectangle with rounded corners and a subtle border
	drawList->AddRectFilled(min, max, ImColor(78, 83, 90, 255), 2.0f);
	drawList->AddRect(min, max, ImColor(120, 126, 136, 220), 2.0f, 0, 1.0f);
}

IDirect3DTexture9* FlagRenderer::GetTexture()
{
	return g_pFlagTexture;
}
