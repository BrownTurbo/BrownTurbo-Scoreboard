// this example is generated using AI.
#include <a_samp>
#include <Pawn.CMD>
#include <sscanf2>
#include <brownturbo-scoreboard>

#pragma unused TimeZoneOffset

#define COLOR_INFO      0x8FC7FFFF
#define COLOR_SUCCESS   0x71DB8BFF
#define COLOR_ERROR     0xFF7777FF

forward bool:ReportNative(playerid, const nativeName[], bool:success);

public OnFilterScriptInit()
{
    print("[Scoreboard Test] Loaded. Use /sbhelp in-game.");
    printf("[Scoreboard Test] GeoIP database loaded: %d", IsGeoIPDatabaseLoaded());
    SetDefaultScoreboardEnabled(false);
    return 1;
}

public OnFilterScriptExit()
{
    print("[Scoreboard Test] Unloaded.");
    return 1;
}

public OnPlayerConnect(playerid)
{
    SendClientMessage(playerid, COLOR_INFO, "[Scoreboard Test] Type /sbhelp to see test commands.");
    // Do not enable here based on IsPlayerUsingScoreboard — the ASI handshake
    // arrives after connect. Store intent early; apply UI enable on ready.
    printf("[Scoreboard Test] Pre-ready enable store: result=%d, using_asi=%d, stored=%d",
        SetPlayerScoreboardEnabled(playerid, true),
        IsPlayerUsingScoreboard(playerid),
        IsPlayerScoreboardEnabled(playerid));
    return 1;
}

public OnPlayerScoreboardReady(playerid)
{
    new message[96];
    format(message, sizeof(message), "[Scoreboard Test] ASI ready for player %d (using=%d).",
        playerid, IsPlayerUsingScoreboard(playerid));
    SendClientMessage(playerid, COLOR_SUCCESS, message);
    printf("%s enabled=%d", message, IsPlayerScoreboardEnabled(playerid));
    return 1;
}

public OnPlayerClickScoreboardPlayer(playerid, clickedplayerid)
{
    new message[96];
    format(message, sizeof(message), "[Scoreboard Test] Click callback: player %d selected player %d.", playerid, clickedplayerid);
    SendClientMessage(playerid, COLOR_INFO, message);
    printf("%s", message);
    return 1;
}

stock bool:ReportNative(playerid, const nativeName[], bool:success)
{
    new message[144];
    format(message, sizeof(message), "[Scoreboard Test] %s returned %s.", nativeName, success ? "true" : "false");
    SendClientMessage(playerid, success ? COLOR_SUCCESS : COLOR_ERROR, message);
    printf("%s", message);
    return success;
}

stock SendUsage(playerid, const usage[])
{
    new message[144];
    format(message, sizeof(message), "Usage: %s", usage);
    SendClientMessage(playerid, COLOR_ERROR, message);
    return 1;
}

stock ShowCountryState(playerid)
{
    new status = GetPlayerScoreboardCountryStatus(playerid);
    new statusText[24], code[8], countryName[64], message[144];

    switch (status)
    {
        case GEOIP_STATUS_COUNTRY: statusText = "country";
        case GEOIP_STATUS_LOCAL_PRIVATE: statusText = "local/private";
        default: statusText = "unavailable";
    }

    format(message, sizeof(message), "GeoIP database loaded: %s", IsGeoIPDatabaseLoaded() ? "yes" : "no");
    SendClientMessage(playerid, COLOR_INFO, message);
    format(message, sizeof(message), "GeoIP status: %s (%d)", statusText, status);
    SendClientMessage(playerid, COLOR_INFO, message);

    if (GetPlayerScoreboardCountryCode(playerid, code))
    {
        format(message, sizeof(message), "Country code: %s", code);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_INFO, "Country code is not available for this player.");
    }

    if (GetPlayerScoreboardCountryName(playerid, countryName))
    {
        format(message, sizeof(message), "Country name: %s", countryName);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    return 1;
}

stock ShowPlayerTestState(playerid)
{
    new message[144], title[128], hostname[128];

    format(message, sizeof(message), "ASI loaded: %s | custom enabled: %d",
        IsPlayerUsingScoreboard(playerid) ? "yes" : "no",
        IsPlayerScoreboardEnabled(playerid));
    SendClientMessage(playerid, COLOR_INFO, message);

    format(message, sizeof(message), "Scoreboard: disabled=%d flags=%d hold=%d click=%d",
        IsPlayerScoreboardDisabled(playerid),
        ArePlayerScoreboardFlagsVisible(playerid),
        IsPlayerScoreboardHoldMode(playerid),
        IsPlayerScoreboardClickEnabled(playerid));
    SendClientMessage(playerid, COLOR_INFO, message);

    if (GetPlayerScoreboardTitle(playerid, title))
    {
        format(message, sizeof(message), "Player scoreboard title: %s", title);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    if (GetPlayerScoreboardHostname(playerid, hostname))
    {
        format(message, sizeof(message), "Player scoreboard hostname: %s", hostname);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    return ShowCountryState(playerid);
}

stock ShowGlobalTestState(playerid)
{
    new message[144], title[128], hostname[128];

    SendClientMessage(playerid, COLOR_INFO, "Global defaults apply to players who connect after a change.");
    format(message, sizeof(message), "Defaults: disabled=%d flags=%d hold=%d click=%d",
        IsDefaultScoreboardDisabled(),
        AreDefaultScoreboardFlagsVisible(),
        IsDefaultScoreboardHoldMode(),
        IsDefaultScoreboardClickEnabled());
    SendClientMessage(playerid, COLOR_INFO, message);

    if (GetDefaultScoreboardTitle(title))
    {
        format(message, sizeof(message), "Default title: %s", title);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_INFO, "No default title override is set.");
    }

    if (GetDefaultScoreboardHostname(hostname))
    {
        format(message, sizeof(message), "Default hostname: %s", hostname);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_INFO, "No default hostname override is set.");
    }
    return 1;
}

stock ShowPlayerTitle(playerid)
{
    new title[128], message[144];
    if (GetPlayerScoreboardTitle(playerid, title))
    {
        format(message, sizeof(message), "Player title is now: %s", title);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_ERROR, "GetPlayerScoreboardTitle returned false.");
    }
    return 1;
}

stock ShowPlayerHostname(playerid)
{
    new hostname[128], message[144];
    if (GetPlayerScoreboardHostname(playerid, hostname))
    {
        format(message, sizeof(message), "Player hostname is now: %s", hostname);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_ERROR, "GetPlayerScoreboardHostname returned false.");
    }
    return 1;
}

stock ShowGlobalTitle(playerid)
{
    new title[128], message[144];
    if (GetDefaultScoreboardTitle(title))
    {
        format(message, sizeof(message), "Default title: %s", title);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_INFO, "No default title override is set.");
    }
    return 1;
}

stock ShowGlobalHostname(playerid)
{
    new hostname[128], message[144];
    if (GetDefaultScoreboardHostname(hostname))
    {
        format(message, sizeof(message), "Default hostname: %s", hostname);
        SendClientMessage(playerid, COLOR_INFO, message);
    }
    else
    {
        SendClientMessage(playerid, COLOR_INFO, "No default hostname override is set.");
    }
    return 1;
}

CMD:sbusing(playerid, params[])
{
    #pragma unused params
    new message[96];
    format(message, sizeof(message), "IsPlayerUsingScoreboard(%d) = %s",
        playerid, IsPlayerUsingScoreboard(playerid) ? "true" : "false");
    SendClientMessage(playerid, IsPlayerUsingScoreboard(playerid) ? COLOR_SUCCESS : COLOR_ERROR, message);
    return 1;
}

CMD:sbhelp(playerid, params[])
{
    #pragma unused params
    SendClientMessage(playerid, COLOR_INFO, "Scoreboard: /sbtest, /sbusing, /sbshow, /sbhide, /sbtoggle, /sbrefresh");
    SendClientMessage(playerid, COLOR_INFO, "Player: /sbtitle <text|reset>, /sbhostname <text|reset>, /sbflags 0|1");
    SendClientMessage(playerid, COLOR_INFO, "/sbhold 0|1, /sbdisable, /sbenable, /sbclick 0|1");
    SendClientMessage(playerid, COLOR_INFO, "Rows: /sbrowhide <player>, /sbrowshow <player>, /sbrowclear");
    SendClientMessage(playerid, COLOR_INFO, "Defaults: /sbglobal, /sbglobalflags 0|1, /sbglobalhold 0|1");
    SendClientMessage(playerid, COLOR_INFO, "/sbglobaldisable 0|1, /sbglobalclick 0|1");
    SendClientMessage(playerid, COLOR_INFO, "/sbglobaltitle <text|reset>, /sbglobalhostname <text|reset>");
    SendClientMessage(playerid, COLOR_INFO, "GeoIP: /sbcountry, /sbgeoreload, /sbsetcountry <ISO2> <country name>");
    return 1;
}

CMD:sbtest(playerid, params[])
{
    #pragma unused params
    ShowPlayerTestState(playerid);
    return 1;
}

CMD:sbshow(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "ShowPlayerScoreboard", ShowPlayerScoreboard(playerid));
    return 1;
}

CMD:sbhide(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "HidePlayerScoreboard", HidePlayerScoreboard(playerid));
    return 1;
}

CMD:sbtoggle(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "TogglePlayerScoreboard", TogglePlayerScoreboard(playerid));
    return 1;
}

CMD:sbrefresh(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "RefreshPlayerScoreboard", RefreshPlayerScoreboard(playerid));
    return 1;
}

CMD:sbdisable(playerid, params[])
{
    #pragma unused params

    new bool:sent = SetPlayerScoreboardEnabled(playerid, false);

    printf(
        "[Scoreboard Test] /sbdisable player=%d sent=%d stored=%d",
        playerid,
        sent,
        IsPlayerScoreboardEnabled(playerid)
    );

    ReportNative(
        playerid,
        "SetPlayerScoreboardEnabled(false)",
        sent
    );

    return 1;
}

CMD:sbenable(playerid, params[])
{
    #pragma unused params

    new bool:sent = SetPlayerScoreboardEnabled(playerid, true);

    printf(
        "[Scoreboard Test] /sbenable player=%d sent=%d stored=%d",
        playerid,
        sent,
        IsPlayerScoreboardEnabled(playerid)
    );

    ReportNative(
        playerid,
        "SetPlayerScoreboardEnabled(true)",
        sent
    );

    return 1;
}

CMD:sbblock(playerid, params[])
{
    #pragma unused params

    ReportNative(
        playerid,
        "SetPlayerScoreboardDisabled(true)",
        SetPlayerScoreboardDisabled(playerid, true)
    );

    return 1;
}

CMD:sballow(playerid, params[])
{
    #pragma unused params

    ReportNative(
        playerid,
        "SetPlayerScoreboardDisabled(false)",
        SetPlayerScoreboardDisabled(playerid, false)
    );

    return 1;
}

CMD:sbenablecustom(playerid, params[])
{
    #pragma unused params

    ReportNative(
        playerid,
        "SetPlayerScoreboardEnabled(true)",
        SetPlayerScoreboardEnabled(playerid, true)
    );

    return 1;
}

CMD:sbdisablecustom(playerid, params[])
{
    #pragma unused params

    ReportNative(
        playerid,
        "SetPlayerScoreboardEnabled(false)",
        SetPlayerScoreboardEnabled(playerid, false)
    );

    return 1;
}

CMD:sbtitle(playerid, params[])
{
    new title[128];
    if (sscanf(params, "s[128]", title))
    {
        return SendUsage(playerid, "/sbtitle <text|reset>");
    }
    if (strcmp(title, "reset", true) == 0)
    {
        ReportNative(playerid, "ResetPlayerScoreboardTitle", ResetPlayerScoreboardTitle(playerid));
    }
    else
    {
        ReportNative(playerid, "SetPlayerScoreboardTitle", SetPlayerScoreboardTitle(playerid, title));
        ShowPlayerTitle(playerid);
    }
    return 1;
}

CMD:sbhostname(playerid, params[])
{
    new hostname[128];
    if (sscanf(params, "s[128]", hostname))
    {
        return SendUsage(playerid, "/sbhostname <text|reset>");
    }
    if (strcmp(hostname, "reset", true) == 0)
    {
        ReportNative(playerid, "ResetPlayerScoreboardHostname", ResetPlayerScoreboardHostname(playerid));
    }
    else
    {
        ReportNative(playerid, "SetPlayerScoreboardHostname", SetPlayerScoreboardHostname(playerid, hostname));
        ShowPlayerHostname(playerid);
    }
    return 1;
}

CMD:sbflags(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbflags 0|1");
    }
    ReportNative(playerid, "SetPlayerScoreboardFlagsVisible", SetPlayerScoreboardFlagsVisible(playerid, value != 0));
    return 1;
}

CMD:sbhold(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbhold 0|1");
    }
    ReportNative(playerid, "SetPlayerScoreboardHoldMode", SetPlayerScoreboardHoldMode(playerid, value != 0));
    return 1;
}

CMD:sbclick(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbclick 0|1");
    }
    ReportNative(playerid, "SetPlayerScoreboardClickEnabled", SetPlayerScoreboardClickEnabled(playerid, value != 0));
    return 1;
}

CMD:sbrowhide(playerid, params[])
{
    new targetid;
    if (sscanf(params, "u!", targetid) ||
        targetid == INVALID_PLAYER_ID ||
        !IsPlayerConnected(targetid))
    {
        return SendUsage(playerid, "/sbrowhide <connected player ID or name>");
    }
    ReportNative(playerid, "HidePlayerScoreboardRow", HidePlayerScoreboardRow(playerid, targetid, true));
    ReportNative(playerid, "Row hidden (expected true)", IsPlayerScoreboardRowHidden(playerid, targetid));
    return 1;
}

CMD:sbrowshow(playerid, params[])
{
    new targetid;
    if (sscanf(params, "u!", targetid) ||
        targetid == INVALID_PLAYER_ID ||
        !IsPlayerConnected(targetid))
    {
        return SendUsage(playerid, "/sbrowshow <connected player ID or name>");
    }
    ReportNative(playerid, "HidePlayerScoreboardRow(false)", HidePlayerScoreboardRow(playerid, targetid, false));
    ReportNative(playerid, "Row visible (expected true)", !IsPlayerScoreboardRowHidden(playerid, targetid));
    return 1;
}

CMD:sbrowclear(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "ClearPlayerScoreboardHiddenRows", ClearPlayerScoreboardHiddenRows(playerid));
    return 1;
}

CMD:sbglobal(playerid, params[])
{
    #pragma unused params
    ShowGlobalTestState(playerid);
    return 1;
}

CMD:sbglobalflags(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbglobalflags 0|1");
    }
    ReportNative(playerid, "SetDefaultScoreboardFlagsVisible", SetDefaultScoreboardFlagsVisible(value != 0));
    return 1;
}

CMD:sbglobalhold(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbglobalhold 0|1");
    }
    ReportNative(playerid, "SetDefaultScoreboardHoldMode", SetDefaultScoreboardHoldMode(value != 0));
    return 1;
}

CMD:sbglobaldisable(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbglobaldisable 0|1");
    }
    ReportNative(playerid, "SetDefaultScoreboardDisabled", SetDefaultScoreboardDisabled(value != 0));
    return 1;
}

CMD:sbglobalclick(playerid, params[])
{
    new value;
    if (sscanf(params, "i!", value) || (value != 0 && value != 1))
    {
        return SendUsage(playerid, "/sbglobalclick 0|1");
    }
    ReportNative(playerid, "SetDefaultScoreboardClickEnabled", SetDefaultScoreboardClickEnabled(value != 0));
    return 1;
}

CMD:sbglobaltitle(playerid, params[])
{
    new title[128];
    if (sscanf(params, "s[128]", title))
    {
        return SendUsage(playerid, "/sbglobaltitle <text|reset>");
    }
    if (strcmp(title, "reset", true) == 0)
    {
        ReportNative(playerid, "ResetDefaultScoreboardTitle", ResetDefaultScoreboardTitle());
    }
    else
    {
        ReportNative(playerid, "SetDefaultScoreboardTitle", SetDefaultScoreboardTitle(title));
        ShowGlobalTitle(playerid);
    }
    return 1;
}

CMD:sbglobalhostname(playerid, params[])
{
    new hostname[128];
    if (sscanf(params, "s[128]", hostname))
    {
        return SendUsage(playerid, "/sbglobalhostname <text|reset>");
    }
    if (strcmp(hostname, "reset", true) == 0)
    {
        ReportNative(playerid, "ResetDefaultScoreboardHostname", ResetDefaultScoreboardHostname());
    }
    else
    {
        ReportNative(playerid, "SetDefaultScoreboardHostname", SetDefaultScoreboardHostname(hostname));
        ShowGlobalHostname(playerid);
    }
    return 1;
}

CMD:sbcountry(playerid, params[])
{
    #pragma unused params
    ShowCountryState(playerid);
    return 1;
}

CMD:sbgeoreload(playerid, params[])
{
    #pragma unused params
    ReportNative(playerid, "ReloadGeoIPDatabase", ReloadGeoIPDatabase());
    return 1;
}

CMD:sbsetcountry(playerid, params[])
{
    new code[8], countryName[64];
    if (sscanf(params, "s[4]s[64]", code, countryName) ||
        strlen(code) != 2 ||
        countryName[0] == '\0')
    {
        return SendUsage(playerid, "/sbsetcountry <ISO2> <country name>");
    }
    ReportNative(playerid, "SetPlayerCountry", SetPlayerScoreboardCountry(playerid, code, countryName));
    ShowCountryState(playerid);
    return 1;
}

CMD:togglesb(playerid, params[])
{
    #pragma unused params
	SetPlayerScoreboardEnabled(playerid, !IsPlayerScoreboardEnabled(playerid));
	return 1;
}
