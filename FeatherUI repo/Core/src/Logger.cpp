#include "Feather/Core/Logger.h"
#include <iostream>
#include <filesystem>
#include <chrono>
#include <iomanip>
#include <sstream>

using namespace Feather::Core;

void Logger::Init(const Config& config)
{
    std::scoped_lock lock(s_Mutex);

    // Copy config
    s_Config = config;

    // Update atomic min level for fast runtime checks
    s_MinLevel.store(config.MinLevel, std::memory_order_relaxed);

    // Open log file if file output is enabled
    if ((config.Output == LogOutput::File || config.Output == LogOutput::Both) &&
        !config.LogFilePath.empty()) {

        // Create directory if it doesn't exist
        const std::filesystem::path logPath(config.LogFilePath);
        if (logPath.has_parent_path()) {
            std::filesystem::create_directories(logPath.parent_path());
        }

        s_LogFile.open(config.LogFilePath, std::ios::out | std::ios::app);
    }

    // Mark as initialized (this must be last)
    s_Initialized.store(true, std::memory_order_release);
}

void Logger::Shutdown()
{
    std::scoped_lock lock(s_Mutex);

    // Mark as not initialized first
    s_Initialized.store(false, std::memory_order_relaxed);

    // Close file if open
    if (s_LogFile.is_open()) {
        s_LogFile.close();
    }
}

std::string Logger::GetLevelString(const LogLevel level)
{
    switch (level) {
    case LogLevel::Trace: return "TRACE";
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info:  return "INFO";
    case LogLevel::Warn:  return "WARN";
    case LogLevel::Error: return "ERROR";
    case LogLevel::Fatal: return "FATAL";
    default: return "UNKNOWN";
    }
}

std::string Logger::GetColorCode(const LogLevel level)
{
    if (!s_Config.UseColors) return "";

    switch (level) {
    case LogLevel::Trace: return "\033[37m";      // White
    case LogLevel::Debug: return "\033[36m";      // Cyan
    case LogLevel::Info:  return "\033[32m";      // Green
    case LogLevel::Warn:  return "\033[33m";      // Yellow
    case LogLevel::Error: return "\033[31m";      // Red
    case LogLevel::Fatal: return "\033[35m";      // Magenta
    default: return "";
    }
}

std::string Logger::GetResetColor()
{
    return s_Config.UseColors ? "\033[0m" : "";
}

std::string Logger::FormatTimestamp()
{
    const auto now = std::chrono::system_clock::now();
    const auto time_t = std::chrono::system_clock::to_time_t(now);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()) % 1000;

    std::ostringstream oss;
    std::tm timeinfo{};

#ifdef _WIN32
    localtime_s(&timeinfo, &time_t);
#else
    localtime_r(&time_t, &timeinfo);
#endif

    switch (s_Config.TimestampMode) {
    case Config::TimestampFormat::Simple:
        // Time only: 14:30:25
        oss << std::put_time(&timeinfo, "%H:%M:%S");
        break;

    case Config::TimestampFormat::Extended:
        // Time + milliseconds: 14:30:25.123
        oss << std::put_time(&timeinfo, "%H:%M:%S");
        oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        break;

    case Config::TimestampFormat::DateTime:
        // Date + time: 2024-08-15 14:30:25
        oss << std::put_time(&timeinfo, "%Y-%m-%d %H:%M:%S");
        break;

    case Config::TimestampFormat::Full:
        // Date + time + milliseconds: 2024-08-15 14:30:25.123
        oss << std::put_time(&timeinfo, "%Y-%m-%d %H:%M:%S");
        oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        break;

    case Config::TimestampFormat::Custom:
        // User-defined format
        if (!s_Config.CustomTimestampFormat.empty()) {
            oss << std::put_time(&timeinfo, s_Config.CustomTimestampFormat.c_str());
        }
        break;

    default:
        break;
    }

    return oss.str();
}

std::string Logger::FormatSourceLocation(const std::source_location& location)
{
    std::ostringstream oss;

    // Get filename without path
    const std::filesystem::path filepath(location.file_name());
    oss << "[" << filepath.filename().string() << ":" << location.line();

    // Add function name based on config
    const std::string_view func_name = location.function_name();
    if (!func_name.empty() && func_name != "operator()") {
        switch (s_Config.FunctionDisplay) {
        case Config::FunctionFormat::Simple:
            // Extract just function name (simplified)
            oss << " in " << ExtractSimpleFunctionName(func_name);
            break;

        case Config::FunctionFormat::Extended:
            // Full function signature
            oss << " in " << func_name;
            break;

        default:
            break;
        }
    }

    oss << "]";
    return oss.str();
}

std::string Logger::ExtractSimpleFunctionName(const std::string_view full_signature)
{
    std::string signature(full_signature);

    // Handle special cases
    if (signature.empty()) {
        return "unknown";
    }

    // Check for lambda (contains "operator()" or "lambda")
    if (signature.find("operator()") != std::string::npos ||
        signature.find("lambda") != std::string::npos) {
        return "lambda";
    }

    // Remove template parameters
    size_t template_start = signature.find('<');
    if (template_start != std::string::npos) {
        int depth = 0;
        size_t i = template_start;
        for (; i < signature.length(); ++i) {
            if (signature[i] == '<') depth++;
            if (signature[i] == '>') depth--;
            if (depth == 0) break;
        }
        if (i < signature.length()) {
            signature.erase(template_start, i - template_start + 1);
        }
    }

    // Remove parameter list
    const size_t paren_pos = signature.find('(');
    if (paren_pos != std::string::npos) {
        signature = signature.substr(0, paren_pos);
    }

    // Remove return type - find the last space before function name
    const size_t last_space = signature.find_last_of(' ');
    if (last_space != std::string::npos) {
        signature = signature.substr(last_space + 1);
    }

    // Final fallback
    if (signature.empty()) {
        return "unknown";
    }

    return signature;
}

bool Logger::IsInitialized() noexcept
{
    return s_Initialized.load(std::memory_order_acquire);
}

bool Logger::ShouldLogRuntime(const LogLevel level) noexcept
{
    return s_Initialized.load(std::memory_order_acquire) &&
        static_cast<uint8_t>(level) >= static_cast<uint8_t>(s_MinLevel.load(std::memory_order_relaxed));
}

// String conversion implementations
std::string Logger::ToUtf8(const std::string& str) noexcept
{
    return str;
}

std::string Logger::ToUtf8(const std::string_view str) noexcept
{
    return std::string(str);
}

std::string Logger::ToUtf8(const char* const str)
{
    return std::string(str);
}

std::string Logger::ToUtf8(const std::wstring& str)
{
    if (str.empty()) return {};

    // Suppress deprecation warnings for codecvt - it's the only cross-platform option
#pragma warning(push)
#pragma warning(disable: 4996)
//#pragma GCC diagnostic push
//#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
//#pragma clang diagnostic push
//#pragma clang diagnostic ignored "-Wdeprecated-declarations"

    std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
    const std::string result = converter.to_bytes(str);

//#pragma clang diagnostic pop
//#pragma GCC diagnostic pop
#pragma warning(pop)

    return result;
}

std::string Logger::ToUtf8(const std::wstring_view str)
{
    return ToUtf8(std::wstring(str));
}

std::string Logger::ToUtf8(const wchar_t* const str)
{
    return ToUtf8(std::wstring(str));
}

void Logger::OutputMessage(const LogLevel level, const std::string& utf8_message, const std::source_location& location)
{
    // Build final formatted message
    std::string final_message;

    // Add timestamp
    if (s_Config.ShowTimestamp && s_Config.TimestampMode != Config::TimestampFormat::None) {
        final_message += "[" + FormatTimestamp() + "] ";
    }

    // Add log level
    final_message += "[" + GetLevelString(level) + "] ";

    // Add source location
    if (s_Config.ShowSourceLocation) {
        final_message += FormatSourceLocation(location) + " ";
    }

    // Add the actual message
    final_message += utf8_message;

    // Output to console
    if (s_Config.Output == LogOutput::Console || s_Config.Output == LogOutput::Both) {
        if (s_Config.UseColors) {
            std::cout << GetColorCode(level) << final_message << GetResetColor() << std::endl;
        }
        else {
            std::cout << final_message << std::endl;
        }
        std::cout.flush();
    }

    // Output to file
    if ((s_Config.Output == LogOutput::File || s_Config.Output == LogOutput::Both) && s_LogFile.is_open()) {
        s_LogFile << final_message << std::endl;
        s_LogFile.flush();
    }
}