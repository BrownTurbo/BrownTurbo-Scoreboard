#if defined _brownturbo_scoreboard_included
	#endinput
#endif
#define _brownturbo_scoreboard_included

// GeoIP Country Status Constants
#define GEOIP_STATUS_COUNTRY              (1)
#define GEOIP_STATUS_LOCAL_PRIVATE        (2)
#define GEOIP_STATUS_UNAVAILABLE          (3)

// ============================================================================
// GeoIP Natives
// ============================================================================

/**
 * Checks whether the MaxMind GeoIP SQLite database is loaded.
 * @return true if database is open and contains block records, false otherwise.
 */
native bool:IsGeoIPDatabaseLoaded();

/**
 * Reloads the GeoIP SQLite database from disk.
 * @return true on success, false on error.
 */
native bool:ReloadGeoIPDatabase();

/**
 * Gets the GeoIP status for a connected player.
 * @param playerid The player ID.
 * @return One of GEOIP_STATUS_* constants.
 */
native GetPlayerScoreboardCountryStatus(playerid);

/**
 * Gets the 2-letter ISO country code of a player.
 * @param playerid The player ID.
 * @param code Output buffer for 2-letter country code (e.g. "EG", "US", "--").
 * @return true on success, false otherwise.
 */
native bool:GetPlayerScoreboardCountryCode(playerid, code[]);

/**
 * Gets the full English country name of a player.
 * @param playerid The player ID.
 * @param name Output buffer for full country name (e.g. "Egypt").
 * @return true on success, false otherwise.
 */
native bool:GetPlayerScoreboardCountryName(playerid, name[]);

/**
 * Manually sets and broadcasts a player's country code and country name.
 * @param playerid The player ID.
 * @param code 2-letter ISO country code.
 * @param name Full country name.
 * @return true on success, false otherwise.
 */
native bool:SetPlayerScoreboardCountry(playerid, const code[], const name[]);

// ============================================================================
// Scoreboard Control Natives (Per Player)
// ============================================================================

/**
 * Checks whether the player's client has loaded the BrownTurbo-Scoreboard ASI.
 * Becomes true after the client sends the ClientReady handshake (usually shortly
 * after spawn / InitGame). Prefer OnPlayerScoreboardReady instead of polling.
 * @param playerid The player ID.
 * @return true if the ASI handshake was received for this session, false otherwise.
 * @note This is independent of IsPlayerScoreboardEnabled (server-side intent).
 */
native bool:IsPlayerUsingScoreboard(playerid);

/**
 * Called once per connection when the player's ASI plugin completes the handshake.
 * Use this to enable the custom scoreboard or apply per-player settings.
 * @param playerid The player whose ASI is ready.
 */
forward OnPlayerScoreboardReady(playerid);

/**
 * Forces the custom scoreboard to open. Requires IsPlayerUsingScoreboard and
 * SetPlayerScoreboardEnabled(playerid, true).
 * @param playerid The player ID.
 */
native bool:ShowPlayerScoreboard(playerid);

/**
 * Forces the modern scoreboard to close on the player's screen.
 * Requires IsPlayerUsingScoreboard.
 * @param playerid The player ID.
 */
native bool:HidePlayerScoreboard(playerid);

/**
 * Toggles the scoreboard open/closed on the player's screen.
 * Requires IsPlayerUsingScoreboard and an enabled custom scoreboard.
 * @param playerid The player ID.
 */
native bool:TogglePlayerScoreboard(playerid);

/**
 * Blocks or permits opening the custom scoreboard via TAB while it is enabled.
 * Use SetPlayerScoreboardEnabled to switch between the custom and native scoreboards.
 * @param playerid The player ID.
 * @param disabled true to disable, false to enable.
 */
native bool:SetPlayerScoreboardDisabled(playerid, bool:disabled);

/**
 * Checks if the scoreboard is disabled for a player.
 * @param playerid The player ID.
 */
native bool:IsPlayerScoreboardDisabled(playerid);

/**
 * Enables or disables the custom scoreboard for a player.
 * The custom scoreboard is disabled by default; enabling it suppresses the native SA-MP scoreboard.
 * Disabling it removes the native scoreboard hooks and restores native SA-MP behavior.
 * @param playerid The player ID.
 * @param enabled true to enable the custom scoreboard, false to restore native SA-MP scoreboard.
 */
native bool:SetPlayerScoreboardEnabled(playerid, bool:enabled);
native bool:IsPlayerScoreboardEnabled(playerid);

/**
 * Overrides the scoreboard window title for a player.
 * @param playerid The player ID.
 * @param title New title text (empty string resets to default hostname).
 */
native bool:SetPlayerScoreboardTitle(playerid, const title[]);

/**
 * Gets the custom title override for a player.
 * @param playerid The player ID.
 * @param title Output buffer.
 */
native bool:GetPlayerScoreboardTitle(playerid, title[]);

/**
 * Resets the title override for a player back to server hostname.
 * @param playerid The player ID.
 */
native bool:ResetPlayerScoreboardTitle(playerid);

/**
 * Sets whether country flags are visible on a player's scoreboard.
 * @param playerid The player ID.
 * @param visible true to show country flags, false to hide.
 */
native bool:SetPlayerScoreboardFlagsVisible(playerid, bool:visible);

/**
 * Checks if country flags are visible on a player's scoreboard.
 * @param playerid The player ID.
 */
native bool:ArePlayerScoreboardFlagsVisible(playerid);

/**
 * Sets hold-to-show mode for a player.
 * In hold mode, the scoreboard stays open while TAB is held down and closes on release.
 * In toggle mode, pressing TAB toggles open/close state.
 * @param playerid The player ID.
 * @param hold true for hold-to-show, false for toggle mode.
 */
native bool:SetPlayerScoreboardHoldMode(playerid, bool:hold);

/**
 * Checks if hold mode is active for a player.
 * @param playerid The player ID.
 */
native bool:IsPlayerScoreboardHoldMode(playerid);

/**
 * Hides or unhides a specific target player's row on a player's scoreboard.
 * @param playerid The player viewing the scoreboard.
 * @param targetid The target player ID whose row should be hidden/shown.
 * @param hide true to hide, false to unhide.
 */
native bool:HidePlayerScoreboardRow(playerid, targetid, bool:hide = true);

/**
 * Checks if a target player's row is hidden on a player's scoreboard.
 * @param playerid The player viewing the scoreboard.
 * @param targetid The target player ID.
 */
native bool:IsPlayerScoreboardRowHidden(playerid, targetid);

/**
 * Unhides all previously hidden rows on a player's scoreboard.
 * @param playerid The player viewing the scoreboard.
 */
native bool:ClearPlayerScoreboardHiddenRows(playerid);

/**
 * Overrides the displayed server hostname on a player's scoreboard.
 * @param playerid The player ID.
 * @param hostname New hostname text.
 */
native bool:SetPlayerScoreboardHostname(playerid, const hostname[]);

/**
 * Gets the hostname override for a player.
 * @param playerid The player ID.
 * @param hostname Output buffer.
 */
native bool:GetPlayerScoreboardHostname(playerid, hostname[]);

/**
 * Resets the hostname override for a player back to default.
 * @param playerid The player ID.
 */
native bool:ResetPlayerScoreboardHostname(playerid);

/**
 * Forces a manual refresh of player scores and ping data on the player's client.
 * Requires IsPlayerUsingScoreboard.
 * @param playerid The player ID.
 */
native bool:RefreshPlayerScoreboard(playerid);

/**
 * Enables or disables the scoreboard player-click callback for a player.
 * @param playerid The player ID.
 * @param enabled true to allow the click callback, false to disallow.
 */
native bool:SetPlayerScoreboardClickEnabled(playerid, bool:enabled);
native bool:IsPlayerScoreboardClickEnabled(playerid);

/**
 * Called when a player double-clicks another player's row in the scoreboard.
 * @param playerid The player who clicked the scoreboard row.
 * @param clickedplayerid The player whose row was clicked.
 */
forward OnPlayerClickScoreboardPlayer(playerid, clickedplayerid);

// ============================================================================
// Global Scoreboard Defaults (applied to newly connecting players)
// ============================================================================

/**
 * Sets the default disabled status for all newly connecting players.
 * @param disabled true to disable by default, false to enable.
 */
native bool:SetDefaultScoreboardDisabled(bool:disabled);
native bool:IsDefaultScoreboardDisabled();

/**
 * Sets whether newly connecting players use the custom scoreboard.
 * Defaults to false, leaving native SA-MP scoreboard behavior unchanged.
 */
native bool:SetDefaultScoreboardEnabled(bool:enabled);
native bool:IsDefaultScoreboardEnabled();

/**
 * Sets the default country flag visibility for all newly connecting players.
 * @param visible true to show flags by default, false to hide.
 */
native bool:SetDefaultScoreboardFlagsVisible(bool:visible);
native bool:AreDefaultScoreboardFlagsVisible();

/**
 * Sets the default hold mode for all newly connecting players.
 * @param hold true for hold-to-show by default, false for toggle mode.
 */
native bool:SetDefaultScoreboardHoldMode(bool:hold);
native bool:IsDefaultScoreboardHoldMode();

/**
 * Sets the default player-click callback status for all newly connecting players.
 * @param enabled true to enable by default, false to disable.
 */
native bool:SetDefaultScoreboardClickEnabled(bool:enabled);
native bool:IsDefaultScoreboardClickEnabled();

/**
 * Sets the default title override for all newly connecting players.
 * @param title Default title text.
 */
native bool:SetDefaultScoreboardTitle(const title[]);
native bool:GetDefaultScoreboardTitle(title[]);
native bool:ResetDefaultScoreboardTitle();

/**
 * Sets the default hostname override for all newly connecting players.
 * @param hostname Default hostname text.
 */
native bool:SetDefaultScoreboardHostname(const hostname[]);
native bool:GetDefaultScoreboardHostname(hostname[]);
native bool:ResetDefaultScoreboardHostname();
