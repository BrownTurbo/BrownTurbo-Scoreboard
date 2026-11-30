#include "PluginRender.h"
#include <imgui_impl_dx9.h>
#include <imgui_impl_win32.h>
#include "Config.h"
#include "FlagRenderer.h"
#include "Logger.h"
#include "SAMPAdapter.h"
#include "ScoreboardState.h"
#include <MinHook.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
PluginRender* g_pRenderInstance = nullptr;
IDirect3DDevice9* g_pDevice = nullptr;
HWND g_hGameWnd = nullptr;
WNDPROC g_oWndProc = nullptr;

typedef HRESULT(WINAPI* Present_t)(IDirect3DDevice9*, CONST RECT*, CONST RECT*, HWND, CONST RGNDATA*);
typedef HRESULT(WINAPI* Reset_t)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
Present_t oPresent = nullptr;
Reset_t oReset = nullptr;

void* g_pTargetPresent = nullptr;
void* g_pTargetReset = nullptr;

LRESULT CALLBACK hkWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

bool HookWndProc(HWND hwnd)
{
	if (!hwnd || !IsWindow(hwnd))
		return false;

	if (g_hGameWnd == hwnd && g_oWndProc)
		return true;

	if (g_hGameWnd && g_oWndProc && reinterpret_cast<WNDPROC>(GetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC)) == hkWndProc) {
		SetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_oWndProc));
	}

	g_hGameWnd = hwnd;
	SetLastError(ERROR_SUCCESS);
	g_oWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrA(
		g_hGameWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(hkWndProc)));
	if (!g_oWndProc) {
		DWORD error = GetLastError();
		ClientLog(LogLevel::Error, std::format("Failed to hook WndProc on hWnd {:#x} (Error: {})", reinterpret_cast<uintptr_t>(g_hGameWnd), error));
		return false;
	}

	ClientLog(LogLevel::Info, std::format("WndProc for hWnd {:#x} hooked successfully", reinterpret_cast<uintptr_t>(g_hGameWnd)));
	return true;
}

LRESULT CALLBACK hkWndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (g_pRenderInstance) {
		LRESULT res = g_pRenderInstance->wndProc(hwnd, uMsg, wParam, lParam);
		if (res)
			return res;
	}
	return CallWindowProcA(g_oWndProc, hwnd, uMsg, wParam, lParam);
}

HRESULT WINAPI hkPresent(IDirect3DDevice9* pDevice, CONST RECT* pSourceRect, CONST RECT* pDestRect, HWND hDestWindowOverride, CONST RGNDATA* pDirtyRegion)
{
	if (g_pRenderInstance) {
		g_pRenderInstance->renderFrame(pDevice);
	}
	return oPresent(pDevice, pSourceRect, pDestRect, hDestWindowOverride, pDirtyRegion);
}

HRESULT WINAPI hkReset(IDirect3DDevice9* pDevice, D3DPRESENT_PARAMETERS* pPresentationParameters)
{
	if (g_pRenderInstance) {
		g_pRenderInstance->lostDevice();
	}
	HRESULT hr = oReset(pDevice, pPresentationParameters);
	if (SUCCEEDED(hr) && g_pRenderInstance) {
		g_pRenderInstance->resetDevice(pDevice);
	}
	return hr;
}
}

PluginRender::PluginRender(PlayerTracker& tracker)
	: ImGuiinited(false)
	, playerTracker(tracker)
	, GUI(tracker)
{
	g_pRenderInstance = this;
}

PluginRender::~PluginRender()
{
	Unhook();
	g_pRenderInstance = nullptr;
}

bool PluginRender::InitializeHooks(uintptr_t deviceAddr)
{
	if (!deviceAddr) {
		ClientLog(LogLevel::Error, "PluginRender::InitializeHooks: invalid deviceAddr (0)");
		return false;
	}

	void** vTableDevice = *reinterpret_cast<void***>(deviceAddr);
	if (!vTableDevice) {
		ClientLog(LogLevel::Error, "PluginRender::InitializeHooks: invalid device vTable");
		return false;
	}

	g_pTargetPresent = vTableDevice[17];
	g_pTargetReset = vTableDevice[16];

	if (g_pTargetPresent) {
		MH_STATUS presStatus = MH_CreateHook(g_pTargetPresent, reinterpret_cast<void*>(&hkPresent), reinterpret_cast<void**>(&oPresent));
		if (presStatus == MH_OK) {
			MH_STATUS enableStatus = MH_EnableHook(g_pTargetPresent);
			if (enableStatus == MH_OK) {
				ClientLog(LogLevel::Info, std::format("IDirect3DDevice9::Present ({:#x}) hooked successfully via MinHook", reinterpret_cast<uintptr_t>(g_pTargetPresent)));
			} else {
				ClientLog(LogLevel::Error, std::format("Failed to enable IDirect3DDevice9::Present hook: {}", MH_StatusToString(enableStatus)));
			}
		} else {
			ClientLog(LogLevel::Error, std::format("Failed to hook IDirect3DDevice9::Present ({:#x}): {}", reinterpret_cast<uintptr_t>(g_pTargetPresent), MH_StatusToString(presStatus)));
		}
	} else {
		ClientLog(LogLevel::Error, "Could not resolve IDirect3DDevice9::Present address");
	}

	if (g_pTargetReset) {
		MH_STATUS resetStatus = MH_CreateHook(g_pTargetReset, reinterpret_cast<void*>(&hkReset), reinterpret_cast<void**>(&oReset));
		if (resetStatus == MH_OK) {
			MH_STATUS enableStatus = MH_EnableHook(g_pTargetReset);
			if (enableStatus == MH_OK) {
				ClientLog(LogLevel::Info, std::format("IDirect3DDevice9::Reset ({:#x}) hooked successfully via MinHook", reinterpret_cast<uintptr_t>(g_pTargetReset)));
			} else {
				ClientLog(LogLevel::Error, std::format("Failed to enable IDirect3DDevice9::Reset hook: {}", MH_StatusToString(enableStatus)));
			}
		} else {
			ClientLog(LogLevel::Error, std::format("Failed to hook IDirect3DDevice9::Reset ({:#x}): {}", reinterpret_cast<uintptr_t>(g_pTargetReset), MH_StatusToString(resetStatus)));
		}
	} else {
		ClientLog(LogLevel::Error, "Could not resolve IDirect3DDevice9::Reset address");
	}

	D3DDEVICE_CREATION_PARAMETERS creationParameters {};
	HWND hGame = nullptr;
	if (SUCCEEDED(reinterpret_cast<IDirect3DDevice9*>(deviceAddr)->GetCreationParameters(&creationParameters)))
		hGame = creationParameters.hFocusWindow;
	if (!hGame)
		hGame = FindWindowA("Grand Theft Auto San Andreas", nullptr);
	if (hGame)
		HookWndProc(hGame);

	return (g_pTargetPresent != nullptr && g_pTargetReset != nullptr);
}

void PluginRender::Unhook()
{
	if (g_pTargetPresent) {
		MH_STATUS disStatus = MH_DisableHook(g_pTargetPresent);
		if (disStatus != MH_OK && disStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to disable IDirect3DDevice9::Present hook: {}", MH_StatusToString(disStatus)));
		}
		MH_STATUS remStatus = MH_RemoveHook(g_pTargetPresent);
		if (remStatus != MH_OK && remStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to remove IDirect3DDevice9::Present hook: {}", MH_StatusToString(remStatus)));
		}
		g_pTargetPresent = nullptr;
		oPresent = nullptr;
	}
	if (g_pTargetReset) {
		MH_STATUS disStatus = MH_DisableHook(g_pTargetReset);
		if (disStatus != MH_OK && disStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to disable IDirect3DDevice9::Reset hook: {}", MH_StatusToString(disStatus)));
		}
		MH_STATUS remStatus = MH_RemoveHook(g_pTargetReset);
		if (remStatus != MH_OK && remStatus != MH_ERROR_NOT_INITIALIZED) {
			ClientLog(LogLevel::Warning, std::format("Failed to remove IDirect3DDevice9::Reset hook: {}", MH_StatusToString(remStatus)));
		}
		g_pTargetReset = nullptr;
		oReset = nullptr;
	}

	if (g_hGameWnd && g_oWndProc) {
		if (reinterpret_cast<WNDPROC>(GetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC)) == hkWndProc) {
			SetWindowLongPtrA(g_hGameWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_oWndProc));
			ClientLog(LogLevel::Info, "Restored original game WndProc");
		}
		g_oWndProc = nullptr;
		g_hGameWnd = nullptr;
	}

	if (ImGui::GetCurrentContext()) {
		ClientLog(LogLevel::Debug, "Shutting down ImGui context and render backends");
		FlagRenderer::Shutdown();
		ImGui_ImplDX9_Shutdown();
		ImGui_ImplWin32_Shutdown();
		ImGui::DestroyContext();
		ImGuiinited = false;
	}
}

void PluginRender::initImGui(IDirect3DDevice9* pDevice, HWND hwnd)
{
	if (ImGuiinited)
		return;

	g_pDevice = pDevice;
	g_hGameWnd = hwnd;

	ImGui::CreateContext();
	ClientLog(LogLevel::Debug, "Created ImGui context");

	HookWndProc(hwnd);

	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;
	io.MouseDrawCursor = false;
	io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;

	ImFontConfig font_config;
	font_config.OversampleH = 2;
	font_config.OversampleV = 2;

	if (GetFileAttributesA("C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES) {
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.0f, &font_config, io.Fonts->GetGlyphRangesCyrillic());
		ClientLog(LogLevel::Debug, "Loaded Segoe UI font (16px)");
	} else if (GetFileAttributesA("C:\\Windows\\Fonts\\trebucbd.ttf") != INVALID_FILE_ATTRIBUTES) {
		io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\trebucbd.ttf", 16.0f, &font_config, io.Fonts->GetGlyphRangesCyrillic());
		ClientLog(LogLevel::Debug, "Loaded Trebuchet MS Bold font (16px)");
	} else {
		io.Fonts->AddFontDefault();
		ClientLog(LogLevel::Debug, "Loaded default ImGui font");
	}

	if (FlagRenderer::Initialize(pDevice)) {
		ClientLog(LogLevel::Debug, "FlagRenderer texture initialized");
	} else {
		ClientLog(LogLevel::Warning, "FlagRenderer texture initialization failed");
	}

	GUI.init();
	ImGui_ImplWin32_Init(g_hGameWnd);
	ImGui_ImplDX9_Init(pDevice);
	ImGuiinited = true;
	ClientLog(LogLevel::Info, "ImGui DX9/Win32 backend initialized successfully");
}

void PluginRender::renderFrame(IDirect3DDevice9* pDevice)
{
	GUI.ProcessPendingRequests();

	if (!ImGuiinited && SAMPAdapter::IsReady()) {
		D3DDEVICE_CREATION_PARAMETERS cp {};
		HWND hwnd = nullptr;
		if (SUCCEEDED(pDevice->GetCreationParameters(&cp))) {
			hwnd = cp.hFocusWindow;
		}
		if (!hwnd) {
			HWND* pHwnd = *reinterpret_cast<HWND**>(0xC17054);
			if (pHwnd)
				hwnd = *pHwnd;
		}
		if (hwnd) {
			initImGui(pDevice, hwnd);
		} else {
			static bool missingWindowLogged = false;
			if (!missingWindowLogged) {
				ClientLog(LogLevel::Error, "ImGui initialization skipped: D3D device has no focus window");
				missingWindowLogged = true;
			}
		}
	}

	if (ImGuiinited && ImGui::GetCurrentContext()) {
		if (GUI.mainWindow) {
			IDirect3DStateBlock9* stateBlock = nullptr;
			if (pDevice->CreateStateBlock(D3DSBT_ALL, &stateBlock) == D3D_OK && stateBlock) {
				stateBlock->Capture();
			}

			ImGui_ImplDX9_NewFrame();
			ImGui_ImplWin32_NewFrame();
			ImGui::NewFrame();

			GUI.process();

			ImGui::EndFrame();
			ImGui::Render();
			ImDrawData* drawData = ImGui::GetDrawData();
			ImGui_ImplDX9_RenderDrawData(drawData);

			static bool drawStateLogged = false;
			if (!drawStateLogged) {
				ClientLog(LogLevel::Info, std::format("Scoreboard draw submitted: display={:.0f}x{:.0f}, lists={}, vertices={}", drawData->DisplaySize.x, drawData->DisplaySize.y, drawData->CmdListsCount, drawData->TotalVtxCount));
				drawStateLogged = true;
			}

			if (stateBlock) {
				stateBlock->Apply();
				stateBlock->Release();
			}
		}
	}

	if (GUI.mainWindow && (!ImGuiinited || !ImGui::GetCurrentContext())) {
		static bool openWithoutBackendLogged = false;
		if (!openWithoutBackendLogged) {
			ClientLog(LogLevel::Error, "Scoreboard is open, but the ImGui render backend is unavailable");
			openWithoutBackendLogged = true;
		}
	}
}

void PluginRender::lostDevice()
{
	if (ImGuiinited) {
		ClientLog(LogLevel::Debug, "D3D9 device lost: invalidating device objects");
		ImGui_ImplDX9_InvalidateDeviceObjects();
		FlagRenderer::OnLostDevice();
	}
}

void PluginRender::resetDevice(IDirect3DDevice9* pDevice)
{
	if (ImGuiinited) {
		ClientLog(LogLevel::Debug, "D3D9 device reset: recreating device objects");
		ImGui_ImplDX9_CreateDeviceObjects();
		FlagRenderer::OnResetDevice(pDevice);
	}
}

LRESULT PluginRender::wndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	uint32_t toggleKey = ConfigManager::Get().Config().toggleKey;
	bool isToggleKey = (wParam == toggleKey || (toggleKey == 0 && wParam == VK_TAB));
	if (!ScoreboardState::Get().IsEnabled())
		isToggleKey = false;

	switch (uMsg) {
	case WM_KEYDOWN: {
		if (isToggleKey) {
			if (!SAMPAdapter::IsChatInputActive() && !SAMPAdapter::IsDialogActive() && !SAMPAdapter::IsMenuOpened()) {
				if (ScoreboardState::Get().IsDisabled()) {
					return 1;
				}
				if (ScoreboardState::Get().IsHoldMode()) {
					if (!GUI.mainWindow) {
						const bool opened = GUI.OpenScoreboard();
						ClientLog(LogLevel::Info, std::format("Scoreboard key open result: {}", opened));
					}
					return 1;
				} else {
					if ((HIWORD(lParam) & KF_REPEAT) != KF_REPEAT) {
						GUI.ToggleScoreboard();
						ClientLog(LogLevel::Info, std::format("Scoreboard key toggle result: open={}", GUI.mainWindow));
					}
					return 1;
				}
			}
		}
		if (wParam == VK_ESCAPE && GUI.mainWindow) {
			GUI.CloseScoreboard();
			return 1;
		}
		break;
	}
	case WM_KEYUP: {
		if (isToggleKey) {
			if (!SAMPAdapter::IsChatInputActive() && !SAMPAdapter::IsDialogActive() && !SAMPAdapter::IsMenuOpened()) {
				if (ScoreboardState::Get().IsHoldMode()) {
					if (GUI.mainWindow) {
						GUI.CloseScoreboard();
					}
				}
				return 1;
			}
		}
		break;
	}
	}

	if (ImGuiinited && ImGui::GetCurrentContext() && GUI.mainWindow) {
		ImGui_ImplWin32_WndProcHandler(hwnd, uMsg, wParam, lParam);
		ImGuiIO& io = ImGui::GetIO();

		// Block mouse from interacting with GTA when hovering over our scoreboard
		if (io.WantCaptureMouse) {
			switch (uMsg) {
			case WM_LBUTTONDOWN:
			case WM_LBUTTONUP:
			case WM_RBUTTONDOWN:
			case WM_RBUTTONUP:
			case WM_MBUTTONDOWN:
			case WM_MBUTTONUP:
			case WM_MOUSEWHEEL:
			case WM_MOUSEHWHEEL:
				return 1;
			}
		}

		// Block keyboard input from moving player/car when typing into search box
		if (io.WantCaptureKeyboard || io.WantTextInput) {
			switch (uMsg) {
			case WM_KEYDOWN:
			case WM_KEYUP:
			case WM_CHAR:
			case WM_SYSKEYDOWN:
			case WM_SYSKEYUP:
				return 1;
			}
		}
	}

	return 0;
}
