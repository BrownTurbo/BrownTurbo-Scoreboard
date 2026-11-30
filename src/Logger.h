#pragma once
#include <windows.h>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <mutex>
#include <string>

namespace fs = std::filesystem;

enum class LogLevel : uint8_t {
	None = 0,
	Trace,
	Debug,
	Info,
	Warning,
	Error
};
using ClientLogLevel = LogLevel;

const char* LogLevelToString(LogLevel level);
bool IsClientDebugMode();
void SetClientDebugMode(bool debug);
bool IsLogToFile();
void SetLogToFile(bool enabled);

void ClientLog(LogLevel level, const std::string& msg);
void ClientLog(const std::string& msg, LogLevel level = LogLevel::Info);

template <typename... Args>
inline void ClientLogFmt(LogLevel level, std::format_string<Args...> fmt, Args&&... args)
{
	ClientLog(level, std::format(fmt, std::forward<Args>(args)...));
}
