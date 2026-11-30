#include "Logger.h"
#include <atomic>
#include <cstdio>

namespace {
std::atomic<bool> g_debugMode = false;
std::atomic<bool> g_logToFile = true;
std::mutex g_logMutex;
}

const char* LogLevelToString(LogLevel level)
{
	switch (level) {
	case LogLevel::Trace:
		return "TRACE";
	case LogLevel::Debug:
		return "DEBUG";
	case LogLevel::Warning:
		return "WARN";
	case LogLevel::Error:
		return "ERROR";
	case LogLevel::Info:
	case LogLevel::None:
	default:
		return "INFO";
	}
}

bool IsClientDebugMode()
{
	return g_debugMode.load();
}

void SetClientDebugMode(bool debug)
{
	g_debugMode.store(debug);
}

bool IsLogToFile()
{
	return g_logToFile.load();
}

void SetLogToFile(bool enabled)
{
	g_logToFile.store(enabled);
}

void ClientLog(LogLevel level, const std::string& msg)
{
	if (!IsLogToFile()) {
		return;
	}

	if (level == LogLevel::None) {
		level = LogLevel::Info;
	}

	if (!IsClientDebugMode() && (level == LogLevel::Debug || level == LogLevel::Trace)) {
		return;
	}

	std::lock_guard<std::mutex> lock(g_logMutex);

	SYSTEMTIME st;
	GetLocalTime(&st);
	char prefix[64];
	snprintf(prefix, sizeof(prefix), "[%04u-%02u-%02u %02u:%02u:%02u.%03u]<%s> ",
		st.wYear, st.wMonth, st.wDay,
		st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
		LogLevelToString(level));

	std::ofstream log("brownturbo-scoreboard.log", std::ios::app);
	if (log.is_open()) {
		log << prefix << msg << "\n";
		log.flush();
	}
}

void ClientLog(const std::string& msg, LogLevel level)
{
	ClientLog(level, msg);
}
