#include "PluginGUI.h"
#include "Config.h"
#include "FlagAtlas.h"
#include "FlagRenderer.h"
#include "Logger.h"
#include "SAMPAdapter.h"
#include "ScoreboardState.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <format>

namespace {
PluginGUI* g_pGUIInstance = nullptr;
enum class ScoreboardRequest : uint8_t {
	None,
	Open,
	Close,
	Toggle
};
std::atomic<ScoreboardRequest> g_pendingScoreboardRequest { ScoreboardRequest::None };
std::atomic<int> g_pendingEnabledState { -1 };
std::atomic<int> g_pendingStateSyncRetries { 0 };
constexpr int StateSyncRetryWindowFrames = 120;
constexpr int StateSyncRetryIntervalFrames = 15;
}

ImU32 PluginGUI::ARGBToImU32(uint32_t color)
{
	// SA-MP colors are ARGB (0xAARRGGBB) -> ImGui wants ABGR (0xAABBGGRR)
	uint32_t a = (color >> 24) & 0xFF;
	if (a == 0)
		a = 0xFF; // Ensure non-transparent
	uint32_t r = (color >> 16) & 0xFF;
	uint32_t g = (color >> 8) & 0xFF;
	uint32_t b = (color) & 0xFF;
	return (a << 24) | (b << 16) | (g << 8) | r;
}

PluginGUI::PluginGUI(PlayerTracker& tracker)
	: mainWindow(false)
	, playerTracker(tracker)
	, sortColumn(ConfigManager::Get().Config().defaultSortColumn)
	, sortAscending(ConfigManager::Get().Config().defaultSortAscending)
	, lastUpdateRequest(std::chrono::system_clock::now())
{
	g_pGUIInstance = this;
	memset(searchBuffer, 0, sizeof(searchBuffer));
}

PluginGUI* PluginGUI::Instance()
{
	return g_pGUIInstance;
}

bool PluginGUI::IsOpen()
{
	return g_pGUIInstance && g_pGUIInstance->mainWindow;
}

bool PluginGUI::IsDisabled() const
{
	return ScoreboardState::Get().IsDisabled();
}

void PluginGUI::SetDisabled(bool disabled)
{
	ScoreboardState::Get().SetDisabled(disabled);
	if (disabled && mainWindow) {
		CloseScoreboard();
	}
}

bool PluginGUI::SetEnabled(bool enabled)
{
	if (enabled) {
		const bool hooksInstalled = SAMPAdapter::HookNativeScoreboard([]() {
			PluginGUI::RequestOpenScoreboard();
		});
		if (!hooksInstalled)
			ClientLog(LogLevel::Warning, "Custom scoreboard enabled without native scoreboard hooks; keyboard interception remains active");

		const bool wasEnabled = ScoreboardState::Get().IsEnabled();
		ScoreboardState::Get().SetEnabled(true);
		if (!wasEnabled)
			ClientLog(LogLevel::Info, "Custom scoreboard enabled");
		return true;
	}

	CloseScoreboard();
	SAMPAdapter::UnhookNativeScoreboard();
	const bool wasEnabled = ScoreboardState::Get().IsEnabled();
	ScoreboardState::Get().SetEnabled(false);
	if (wasEnabled)
		ClientLog(LogLevel::Info, "Custom scoreboard disabled; native scoreboard restored");
	return true;
}

void PluginGUI::SetTitleOverride(const std::string& title)
{
	ScoreboardState::Get().SetTitleOverride(title);
}

void PluginGUI::ClearTitleOverride()
{
	ScoreboardState::Get().SetTitleOverride("");
}

void PluginGUI::SetFlagsVisibleOverride(std::optional<bool> show)
{
	if (show.has_value()) {
		ScoreboardState::Get().SetFlagsVisible(*show);
	} else {
		ScoreboardState::Get().SetFlagsVisible(ConfigManager::Get().Config().showCountryFlags);
	}
}

void PluginGUI::SetHoldModeOverride(std::optional<bool> hold)
{
	if (hold.has_value()) {
		ScoreboardState::Get().SetHoldMode(*hold);
	} else {
		ScoreboardState::Get().SetHoldMode(ConfigManager::Get().Config().holdToShow);
	}
}

void PluginGUI::SetPlayerClickEnabledOverride(std::optional<bool> enabled)
{
	if (enabled.has_value()) {
		ScoreboardState::Get().SetPlayerClickEnabled(*enabled);
	} else {
		ScoreboardState::Get().SetPlayerClickEnabled(ConfigManager::Get().Config().allowPlayerClickOnDoubleClick);
	}
}

bool PluginGUI::EffectiveHoldToShow() const
{
	return ScoreboardState::Get().IsHoldMode();
}

bool PluginGUI::EffectiveShowFlags() const
{
	return ScoreboardState::Get().AreFlagsVisible();
}

bool PluginGUI::EffectivePlayerClickEnabled() const
{
	return ScoreboardState::Get().IsPlayerClickEnabled();
}

void PluginGUI::ResetServerOverrides()
{
	ScoreboardState::Get().ResetToDefaults();
}

bool PluginGUI::OpenScoreboard(bool force)
{
	if (!ScoreboardState::Get().IsEnabled())
		return false;
	if (SAMPAdapter::IsDialogActive() || SAMPAdapter::IsMenuOpened())
		return false;
	if (!force && IsDisabled())
		return false;
	if (!SAMPAdapter::IsReady()) {
		ClientLog(LogLevel::Warning, "Scoreboard open request rejected: SA-MP is not ready");
		return false;
	}

	mainWindow = true;
	SAMPAdapter::HideNativeUI();
	SAMPAdapter::SetCursorMode(2, false);
	SAMPAdapter::DisableNativeScoreboard();
	ClientLog(LogLevel::Info, "Scoreboard open state set");
	if (ConfigManager::Get().Config().periodicSyncWithPlayerPool) {
		SAMPAdapter::SynchronizePlayerPool(playerTracker);
	}
	return true;
}

void PluginGUI::CloseScoreboard()
{
	if (!mainWindow)
		return;
	mainWindow = false;
	SAMPAdapter::SetCursorMode(0, true);
	SAMPAdapter::RestoreNativeUI();
	ClientLog(LogLevel::Debug, "Scoreboard closed");
}

void PluginGUI::ToggleScoreboard()
{
	if (mainWindow) {
		CloseScoreboard();
	} else {
		OpenScoreboard();
	}
}

bool PluginGUI::IsPlayerHiddenFromScoreboard(uint16_t playerId)
{
	return ScoreboardState::Get().IsPlayerHidden(playerId);
}

void PluginGUI::RequestOpenScoreboard()
{
	g_pendingScoreboardRequest.store(ScoreboardRequest::Open, std::memory_order_release);
}

void PluginGUI::RequestCloseScoreboard()
{
	g_pendingScoreboardRequest.store(ScoreboardRequest::Close, std::memory_order_release);
}

void PluginGUI::RequestToggleScoreboard()
{
	g_pendingScoreboardRequest.store(ScoreboardRequest::Toggle, std::memory_order_release);
}

void PluginGUI::RequestSetEnabled(bool enabled)
{
	g_pendingStateSyncRetries.store(0, std::memory_order_release);
	g_pendingEnabledState.store(enabled ? 1 : 0, std::memory_order_release);
}

void PluginGUI::RequestStateSync()
{
	g_pendingStateSyncRetries.store(StateSyncRetryWindowFrames, std::memory_order_release);
}

void PluginGUI::ProcessPendingRequests()
{
	const int enabledState = g_pendingEnabledState.exchange(-1, std::memory_order_acq_rel);
	if (enabledState >= 0)
		SetEnabled(enabledState != 0);

	const auto request = g_pendingScoreboardRequest.exchange(ScoreboardRequest::None, std::memory_order_acq_rel);
	switch (request) {
	case ScoreboardRequest::Open:
		OpenScoreboard(true);
		break;
	case ScoreboardRequest::Close:
		CloseScoreboard();
		break;
	case ScoreboardRequest::Toggle:
		if (mainWindow)
			CloseScoreboard();
		else
			OpenScoreboard(true);
		break;
	case ScoreboardRequest::None:
		break;
	}

	const int syncRetryFrames = g_pendingStateSyncRetries.load(std::memory_order_acquire);
	if (syncRetryFrames > 0) {
		if (syncRetryFrames == StateSyncRetryWindowFrames || syncRetryFrames % StateSyncRetryIntervalFrames == 0)
			SAMPAdapter::SendScoreboardClientReady();
		g_pendingStateSyncRetries.fetch_sub(1, std::memory_order_acq_rel);
	}
}

void PluginGUI::init()
{
	ImGuiStyle& style = ImGui::GetStyle();

	// Modern cyber / dark glass aesthetic
	style.WindowRounding = 14.0f;
	style.ChildRounding = 8.0f;
	style.FrameRounding = 6.0f;
	style.PopupRounding = 8.0f;
	style.ScrollbarRounding = 9.0f;
	style.GrabRounding = 6.0f;

	style.WindowBorderSize = 1.0f;
	style.ChildBorderSize = 1.0f;
	style.FrameBorderSize = 0.0f;

	style.WindowPadding = ImVec2(20.0f, 18.0f);
	style.FramePadding = ImVec2(10.0f, 6.0f);
	style.ItemSpacing = ImVec2(10.0f, 8.0f);
	style.ScrollbarSize = 10.0f;

	ImVec4* colors = style.Colors;
	colors[ImGuiCol_WindowBg] = ImVec4(0.04f, 0.06f, 0.09f, 0.94f);
	colors[ImGuiCol_ChildBg] = ImVec4(0.07f, 0.10f, 0.15f, 0.65f);
	colors[ImGuiCol_Border] = ImVec4(0.18f, 0.25f, 0.38f, 0.45f);
	colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

	colors[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.14f, 0.22f, 0.70f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.14f, 0.20f, 0.32f, 0.85f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.18f, 0.26f, 0.40f, 1.00f);

	colors[ImGuiCol_Header] = ImVec4(0.12f, 0.18f, 0.28f, 0.80f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.00f, 0.65f, 0.95f, 0.35f);
	colors[ImGuiCol_HeaderActive] = ImVec4(0.00f, 0.75f, 1.00f, 0.50f);

	colors[ImGuiCol_Button] = ImVec4(0.12f, 0.17f, 0.26f, 0.80f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.00f, 0.70f, 1.00f, 0.70f);
	colors[ImGuiCol_ButtonActive] = ImVec4(0.00f, 0.82f, 1.00f, 0.90f);

	colors[ImGuiCol_Text] = ImVec4(0.92f, 0.95f, 0.98f, 1.00f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.48f, 0.55f, 0.65f, 1.00f);

	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.03f, 0.05f, 0.40f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.20f, 0.28f, 0.40f, 0.60f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.00f, 0.82f, 1.00f, 0.80f);
	colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.00f, 0.82f, 1.00f, 1.00f);

	colors[ImGuiCol_PopupBg] = ImVec4(0.06f, 0.08f, 0.13f, 0.96f);
	colors[ImGuiCol_Separator] = ImVec4(0.16f, 0.22f, 0.34f, 0.50f);
}

void PluginGUI::drawHeaderCard(const ImVec2& size)
{
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	float width = size.x;
	float cardHeight = 76.0f;

	// Header Card Background
	drawList->AddRectFilled(
		pos,
		ImVec2(pos.x + width, pos.y + cardHeight),
		0xEE0D121C,
		8.0f);
	drawList->AddRect(
		pos,
		ImVec2(pos.x + width, pos.y + cardHeight),
		0x552C3E5B,
		8.0f);

	// Glowing Neon Accent Line along top of header
	drawList->AddRectFilledMultiColor(
		ImVec2(pos.x + 8.0f, pos.y),
		ImVec2(pos.x + width - 8.0f, pos.y + 3.0f),
		0xFF00D2FF, 0xFF5A69FF, 0xFF5A69FF, 0xFF00D2FF);

	// Green Online Pulse Dot
	float dotX = pos.x + 18.0f;
	float dotY = pos.y + 24.0f;
	drawList->AddCircleFilled(ImVec2(dotX, dotY), 7.0f, 0x332ECC71); // Soft outer glow
	drawList->AddCircleFilled(ImVec2(dotX, dotY), 4.5f, 0xFF2ECC71); // Solid center

	// Server Hostname or Title Override
	std::string titleOverride = ScoreboardState::Get().GetTitleOverride();
	std::string hostOverride = ScoreboardState::Get().GetHostnameOverride();
	std::string hostname = hostOverride.empty() ? playerTracker.GetServerHostname() : hostOverride;
	const char* displayHost = !titleOverride.empty() ? titleOverride.c_str() : (!hostname.empty() ? hostname.c_str() : SAMPAdapter::GetHostname());

	ImGui::SetCursorScreenPos(ImVec2(dotX + 14.0f, pos.y + 14.0f));
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.98f, 0.99f, 1.00f, 1.00f));
	ImGui::TextUnformatted(displayHost);
	ImGui::PopStyleColor();

	// Sub-title badge: SA-MP Version & Status
	ImGui::SetCursorScreenPos(ImVec2(dotX + 14.0f, pos.y + 35.0f));
	std::string verStr = std::format("SA-MP {}", SAMPAdapter::GetVersionString());
	ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.40f, 0.75f, 0.95f, 0.90f));
	ImGui::TextUnformatted(verStr.c_str());
	ImGui::PopStyleColor();

	// Right-side stats capsules
	size_t totalPlayers = playerTracker.GetTotalPlayerCount();
	std::string countStr = std::format("PLAYERS: {}", totalPlayers);
	ImVec2 countSize = ImGui::CalcTextSize(countStr.c_str());

	float pillWidth = countSize.x + 24.0f;
	float pillHeight = 26.0f;
	float pillX = pos.x + width - pillWidth - 16.0f;
	float pillY = pos.y + 15.0f;

	drawList->AddRectFilled(
		ImVec2(pillX, pillY),
		ImVec2(pillX + pillWidth, pillY + pillHeight),
		0x55142033,
		6.0f);
	drawList->AddRect(
		ImVec2(pillX, pillY),
		ImVec2(pillX + pillWidth, pillY + pillHeight),
		0x8800D2FF,
		6.0f);
	drawList->AddText(
		ImVec2(pillX + 12.0f, pillY + 5.0f),
		0xFF00D2FF,
		countStr.c_str());

	// Search Bar inside Header
	float searchWidth = 220.0f;
	ImGui::SetCursorScreenPos(ImVec2(pos.x + width - searchWidth - 16.0f, pos.y + 44.0f));
	ImGui::PushItemWidth(searchWidth);
	ImGui::InputTextWithHint("##search", "Search name or ID...", searchBuffer, sizeof(searchBuffer));
	ImGui::PopItemWidth();

	ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + cardHeight + 8.0f));
}

void PluginGUI::drawTable(const ImVec2& size)
{
	ImDrawList* drawList = ImGui::GetWindowDrawList();
	ImVec2 pos = ImGui::GetCursorScreenPos();
	float width = size.x;
	float height = size.y;

	// Fetch filtered and sorted player list
	std::string query(searchBuffer);
	std::vector<PlayerRecord> players = playerTracker.GetPlayersFiltered(query, sortColumn, sortAscending);

	const auto& cfg = ConfigManager::Get().Config();
	bool showFlags = ScoreboardState::Get().AreFlagsVisible();

	// Column widths
	float colIdWidth = 60.0f;
	float colFlagWidth = showFlags ? 90.0f : 0.0f;
	float colScoreWidth = 85.0f;
	float colPingWidth = 85.0f;
	float colNameWidth = width - (colIdWidth + colFlagWidth + colScoreWidth + colPingWidth + 24.0f);

	// Table Header Bar
	float headerHeight = 32.0f;
	drawList->AddRectFilled(
		pos,
		ImVec2(pos.x + width, pos.y + headerHeight),
		0xF0101724,
		6.0f);
	drawList->AddLine(
		ImVec2(pos.x, pos.y + headerHeight),
		ImVec2(pos.x + width, pos.y + headerHeight),
		0x442C3E5B,
		1.0f);

	auto DrawHeaderCol = [&](float xOff, float colW, const char* label, int colId, bool center = false) {
		ImVec2 lSize = ImGui::CalcTextSize(label);
		float tx = center ? (pos.x + xOff + (colW - lSize.x) * 0.5f) : (pos.x + xOff + 8.0f);
		float ty = pos.y + (headerHeight - lSize.y) * 0.5f;

		bool isSorted = (sortColumn == colId);
		ImU32 textCol = isSorted ? 0xFF00D2FF : 0xFF8E9EB5;

		// Clickable header area for sorting
		ImVec2 hMin(pos.x + xOff, pos.y);
		ImVec2 hMax(pos.x + xOff + colW, pos.y + headerHeight);
		bool hovered = ImGui::IsMouseHoveringRect(hMin, hMax);
		if (hovered) {
			textCol = 0xFFFFFFFF;
			if (ImGui::IsMouseClicked(0)) {
				if (sortColumn == colId) {
					sortAscending = !sortAscending;
				} else {
					sortColumn = colId;
					sortAscending = (colId == PlayerTracker::Sort_ID || colId == PlayerTracker::Sort_Name);
				}
			}
		}

		std::string textWithArrow = label;
		if (isSorted) {
			textWithArrow += sortAscending ? " (ASC)" : " (DES)";
		}
		drawList->AddText(ImVec2(tx, ty), textCol, textWithArrow.c_str());
	};

	float curX = 0.0f;
	DrawHeaderCol(curX, colIdWidth, "ID", PlayerTracker::Sort_ID, true);
	curX += colIdWidth;
	if (showFlags) {
		DrawHeaderCol(curX, colFlagWidth, "COUNTRY", PlayerTracker::Sort_Country, true);
		curX += colFlagWidth;
	}
	DrawHeaderCol(curX, colNameWidth, "PLAYER NAME", PlayerTracker::Sort_Name, false);
	curX += colNameWidth;
	DrawHeaderCol(curX, colScoreWidth, "SCORE", PlayerTracker::Sort_Score, true);
	curX += colScoreWidth;
	DrawHeaderCol(curX, colPingWidth, "PING", PlayerTracker::Sort_Ping, true);

	ImGui::SetCursorScreenPos(ImVec2(pos.x, pos.y + headerHeight + 4.0f));

	// Player Table Scrolling Body
	ImGui::BeginChild("##player_rows", ImVec2(width, height - headerHeight - 4.0f), false, ImGuiWindowFlags_None);

	float rowHeight = 30.0f;
	uint16_t localPlayerId = playerTracker.GetLocalPlayerId();
	uint16_t clickedPlayerId = 0xFFFF;
	bool requestPlayerClick = false;

	for (const auto& player : players) {
		// Filter out players hidden by the server
		if (ScoreboardState::Get().IsPlayerHidden(player.id)) {
			continue;
		}

		ImVec2 rPos = ImGui::GetCursorScreenPos();
		bool isLocal = (player.id == localPlayerId);

		// Check if row hovered
		ImVec2 rowMin(rPos.x, rPos.y);
		ImVec2 rowMax(rPos.x + width - 12.0f, rPos.y + rowHeight);
		bool isHovered = ImGui::IsMouseHoveringRect(rowMin, rowMax);

		// Row background
		ImU32 rowBg = isLocal ? 0x22F1C40F : (isHovered ? 0x2200D2FF : (player.id % 2 == 0 ? 0x10FFFFFF : 0x00000000));
		if (rowBg != 0) {
			drawList->AddRectFilled(rowMin, rowMax, rowBg, 4.0f);
		}

		ImU32 playerColor = ARGBToImU32(player.color);

		// Column 0: Player ID
		std::string idStr = std::to_string(player.id);
		ImVec2 idSize = ImGui::CalcTextSize(idStr.c_str());
		float idX = rPos.x + (colIdWidth - idSize.x) * 0.5f;
		float idY = rPos.y + (rowHeight - idSize.y) * 0.5f;
		drawList->AddText(ImVec2(idX, idY), 0xFF8A9BA8, idStr.c_str());

		// Column 1: Country Flag + 2-letter Code
		if (showFlags) {
			float flagCellX = rPos.x + colIdWidth;
			float flagY = rPos.y + (rowHeight - 16.0f) * 0.5f;
			float textY = rPos.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f;

			const bool isLocalIp = player.isLocalAddress || (player.isLocal && SAMPAdapter::IsLocalServer());
			const ImVec2 flagMin(flagCellX + 8.0f, flagY);
			const ImVec2 flagMax(flagCellX + 8.0f + 24.0f, flagY + 16.0f);

			float u0, v0, u1, v1;
			if (!isLocalIp && GetFlagUV(player.countryCode, u0, v0, u1, v1) && FlagRenderer::GetTexture()) {
				drawList->AddImage(
					reinterpret_cast<ImTextureID>(FlagRenderer::GetTexture()),
					flagMin,
					flagMax,
					ImVec2(u0, v0),
					ImVec2(u1, v1));
			} else if (isLocalIp || strcmp(player.countryCode, "--") == 0 || player.countryCode[0] == '\0') {
				// Blank grey country flag when the player is in localhost / with Local IP Address
				FlagRenderer::DrawBlankFlag(drawList, flagMin, flagMax);
			}

			// Country code text (e.g. "EG", "US")
			drawList->AddText(ImVec2(flagCellX + 38.0f, textY), 0xFFB4C2D4, player.countryCode);

			// Tooltip with full country name when hovering over country cell
			ImVec2 countryCellMin(flagCellX, rPos.y);
			ImVec2 countryCellMax(flagCellX + colFlagWidth, rPos.y + rowHeight);
			if (!player.countryName.empty() && ImGui::IsMouseHoveringRect(countryCellMin, countryCellMax)) {
				ImGui::SetTooltip("%s", player.countryName.c_str());
			}
		}

		// Column 2: Player Nickname
		float nameAreaX = rPos.x + colIdWidth + colFlagWidth + 8.0f;
		float nameY = rPos.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f;

		// Player team color dot
		drawList->AddCircleFilled(ImVec2(nameAreaX + 4.0f, rPos.y + rowHeight * 0.5f), 3.5f, playerColor);

		// Nickname text
		drawList->AddText(ImVec2(nameAreaX + 14.0f, nameY), playerColor, player.name.c_str());

		// If local player, draw "[YOU]" pill badge
		if (isLocal) {
			ImVec2 nSize = ImGui::CalcTextSize(player.name.c_str());
			float youX = nameAreaX + 18.0f + nSize.x;
			float youY = rPos.y + (rowHeight - 16.0f) * 0.5f;
			drawList->AddRectFilled(ImVec2(youX, youY), ImVec2(youX + 38.0f, youY + 16.0f), 0xEEF1C40F, 4.0f);
			drawList->AddText(ImVec2(youX + 5.0f, youY + 1.0f), 0xFF000000, "YOU");
		}

		// Column 3: Score
		float scoreAreaX = rPos.x + colIdWidth + colFlagWidth + colNameWidth;
		std::string scoreStr = std::to_string(player.score);
		ImVec2 sSize = ImGui::CalcTextSize(scoreStr.c_str());
		float sX = scoreAreaX + (colScoreWidth - sSize.x) * 0.5f;
		float sY = rPos.y + (rowHeight - sSize.y) * 0.5f;
		drawList->AddText(ImVec2(sX, sY), 0xFFE6EEF8, scoreStr.c_str());

		// Column 4: Ping
		float pingAreaX = scoreAreaX + colScoreWidth;
		std::string pingStr = std::format("{} ms", player.ping);
		ImVec2 pSize = ImGui::CalcTextSize(pingStr.c_str());
		float pX = pingAreaX + (colPingWidth - pSize.x) * 0.5f + (cfg.showPingIndicators ? 6.0f : 0.0f);
		float pY = rPos.y + (rowHeight - pSize.y) * 0.5f;

		if (cfg.showPingIndicators) {
			// Ping status dot (Green / Yellow / Red)
			ImU32 pingDotCol = 0xFF2ECC71; // Green
			if (player.ping > 160) {
				pingDotCol = 0xFFE74C3C; // Red
			} else if (player.ping > 80) {
				pingDotCol = 0xFFF1C40F; // Gold
			}

			drawList->AddCircleFilled(ImVec2(pX - 8.0f, rPos.y + rowHeight * 0.5f), 3.5f, pingDotCol);
		}
		drawList->AddText(ImVec2(pX, pY), 0xFFB4C2D4, pingStr.c_str());

		// Double-click to notify the server script about the selected player.
		if (ScoreboardState::Get().IsPlayerClickEnabled() && isHovered && ImGui::IsMouseDoubleClicked(0)) {
			clickedPlayerId = player.id;
			requestPlayerClick = true;
		}

		ImGui::Dummy(ImVec2(width, rowHeight + 2.0f));
	}

	ImGui::EndChild();

	if (requestPlayerClick && clickedPlayerId != 0xFFFF) {
		ClientLog(LogLevel::Info, std::format("Scoreboard player-click action sent for player ID {}", clickedPlayerId));
		SAMPAdapter::SendScoreboardPlayerClick(clickedPlayerId);
		CloseScoreboard();
	}
}

void PluginGUI::drawFooter()
{
	ImVec2 pos = ImGui::GetCursorScreenPos();
	ImDrawList* drawList = ImGui::GetWindowDrawList();

	const char* brand = "BrownTurbo";
	ImVec2 bSize = ImGui::CalcTextSize(brand);
	float width = ImGui::GetWindowWidth() - 40.0f;
	drawList->AddText(ImVec2(pos.x + width - bSize.x, pos.y + 4.0f), 0xFF4A5A70, brand);
}

void PluginGUI::process()
{
	if (!mainWindow)
		return;
	if (!SAMPAdapter::IsReady()) {
		static bool readinessWarningLogged = false;
		if (!readinessWarningLogged) {
			ClientLog(LogLevel::Warning, "Scoreboard UI frame skipped: SA-MP adapter is not ready");
			readinessWarningLogged = true;
		}
		return;
	}

	const auto& cfg = ConfigManager::Get().Config();

	// Periodic scores update request based on scoresUpdateIntervalMs
	auto now = std::chrono::system_clock::now();
	auto interval = std::chrono::milliseconds(cfg.scoresUpdateIntervalMs);
	if (std::chrono::duration_cast<std::chrono::milliseconds>(now - lastUpdateRequest) >= interval) {
		SAMPAdapter::RequestScoresUpdate();
		if (cfg.periodicSyncWithPlayerPool) {
			SAMPAdapter::SynchronizePlayerPool(playerTracker);
		}
		lastUpdateRequest = now;
	}

	ImVec2 displaySize = ImGui::GetIO().DisplaySize;
	float winWidth = (std::min)(cfg.windowWidth, displaySize.x * 0.95f);
	float winHeight = (std::min)(cfg.windowHeight, displaySize.y * 0.95f);

	ImVec2 winPos(
		(displaySize.x - winWidth) * 0.5f,
		(displaySize.y - winHeight) * 0.5f);

	ImGui::SetNextWindowPos(winPos, ImGuiCond_Always);
	ImGui::SetNextWindowSize(ImVec2(winWidth, winHeight), ImGuiCond_Always);

	ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus;

	ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.04f, 0.06f, 0.09f, cfg.windowAlpha));
	if (ImGui::Begin("##brownturbo_scoreboard", &mainWindow, flags)) {
		float contentWidth = ImGui::GetContentRegionAvail().x;

		drawHeaderCard(ImVec2(contentWidth, 76.0f));

		float tableHeight = winHeight - 160.0f;
		drawTable(ImVec2(contentWidth, tableHeight));

		drawFooter();
	}
	ImGui::End();
	ImGui::PopStyleColor();
}
