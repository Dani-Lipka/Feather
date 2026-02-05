#pragma once

#include "ClassUtils.h"

#include <mutex>
#include <fstream>
#include <string>
#include <chrono>
#include <format>
#include <source_location>
#include <concepts>
#include <string_view>
#include <atomic>
#include <locale>
#include <codecvt>
#include <expected>

// Maye increase compilation time, use default range -128 to 127 if thats the case
#define MAGIC_ENUM_RANGE_MIN 0
#define MAGIC_ENUM_RANGE_MAX 900
#include <magic_enum/include/magic_enum/magic_enum.hpp>

// Compile-time configuration
#ifndef FEATHER_LOG_LEVEL
#ifdef NDEBUG
#define FEATHER_LOG_LEVEL 2  // Info and above in Release
#else
#define FEATHER_LOG_LEVEL 0  // Trace and above in Debug
#endif
#endif

#ifndef FEATHER_LOG_ENABLED
#define FEATHER_LOG_ENABLED 1
#endif

namespace Feather::Core
{
    template<typename T>
    concept ValidFormatString =
        // char family
        std::convertible_to<T, const char*> ||
        std::convertible_to<T, std::string> ||
        std::convertible_to<T, std::string_view> ||
        // wchar_t family  
        std::convertible_to<T, const wchar_t*> ||
        std::convertible_to<T, std::wstring> ||
        std::convertible_to<T, std::wstring_view>;


    enum class LogLevel : uint8_t
    {
        Trace = 0,
        Debug = 1,
        Info = 2,
        Warn = 3,
        Error = 4,
        Fatal = 5
    };

    enum class LogOutput : uint8_t
    {
        Console = 1 << 0,
        File = 1 << 1,
        Both = Console | File
    };

    template<LogLevel Level>
    consteval bool ShouldCompile() noexcept
    {
        return FEATHER_LOG_ENABLED && (static_cast<uint8_t>(Level) >= FEATHER_LOG_LEVEL);
    }

    template <typename E>
    constexpr std::string_view EnumToString(E value) noexcept 
    {
        return magic_enum::enum_name<E>(value);
    }

    class Logger
    {
    public:
        struct Config
        {
            LogLevel MinLevel = LogLevel::Trace;
            LogOutput Output = LogOutput::Console;
            std::string LogFilePath = "feather.log";
            bool UseColors = true;
            bool ShowTimestamp = true;
            bool ShowSourceLocation = true;

            enum class TimestampFormat {
                None,       // No timestamp
                Simple,     // Time only: 14:30:25
                Extended,   // Time + milliseconds: 14:30:25.123
                DateTime,   // Date + time: 2024-08-15 14:30:25
                Full,       // Date + time + milliseconds: 2024-08-15 14:30:25.123
                Custom      // User-defined format string
            } TimestampMode = TimestampFormat::Extended;

            // Custom timestamp format string (used when TimestampMode == Custom)
            // Uses std::put_time format specifiers: https://en.cppreference.com/w/cpp/io/manip/put_time
            // Examples:
            //   "%Y-%m-%d %H:%M:%S"     -> 2024-08-15 14:30:25
            //   "%d/%m/%Y %I:%M %p"     -> 15/08/2024 02:30 PM
            //   "%A, %B %d, %Y"         -> Thursday, August 15, 2024
            std::string CustomTimestampFormat;

            enum class FunctionFormat {
                None,       // No function name
                Simple,     // Just function name: MyFunction
                Extended    // Full signature: void MyClass::MyFunction(int, const std::string&)
            } FunctionDisplay = FunctionFormat::Simple;
        };

        static void Init(const Config& config = {});
        static void Shutdown();
        static bool IsInitialized() noexcept;

        static bool ShouldLogRuntime(const LogLevel level) noexcept;

        // Main logging function - handles char and wchar_t families only
        template<LogLevel Level, ValidFormatString FormatString, typename... Args>
        static void Log(const std::source_location& location, FormatString&& fmt, Args&&... args)
        {
            if constexpr (!ShouldCompile<Level>()) {
                return; // Entire call eliminated at compile-time
            }

            // Fast runtime check (thread-safe)
            if (!ShouldLogRuntime(Level)) {
                return;
            }

            std::scoped_lock lock(s_Mutex);

            if constexpr (sizeof...(args) == 0) {
                // Simple message, no formatting needed
                PrintMessage(Level, std::forward<FormatString>(fmt), location);
            }
            else {
                // Determine char vs wchar_t path and format accordingly
                if constexpr (IsWideType<std::decay_t<FormatString>>()) {
                    // Wide path: convert format to wstring and use std::vformat
                    const std::wstring wide_fmt = std::forward<FormatString>(fmt);
                    const std::wstring formatted = std::vformat(wide_fmt, std::make_wformat_args(args...));
                    PrintMessage(Level, formatted, location);
                }
                else {
                    // Char path: convert format to string and use std::vformat
                    const std::string char_fmt = std::forward<FormatString>(fmt);
                    const std::string formatted = std::vformat(char_fmt, std::make_format_args(args...));
                    PrintMessage(Level, formatted, location);
                }
            }
        }

    private:
        template<typename T>
        static constexpr bool IsWideType() {
            return std::convertible_to<T, const wchar_t*> ||
                std::convertible_to<T, std::wstring> ||
                std::convertible_to<T, std::wstring_view>;
        }


        template<typename StringType>
        static void PrintMessage(const LogLevel level, const StringType& message, const std::source_location& location)
        {
            // Convert to UTF-8 for final output
            const std::string utf8_message = ToUtf8(message);

            // Format with timestamp, level, source location
            OutputMessage(level, utf8_message, location);
        }

        // Simple conversion to UTF-8 for final output (only char and wchar_t families)
        static std::string ToUtf8(const std::string& str) noexcept;
        static std::string ToUtf8(std::string_view str) noexcept;
        static std::string ToUtf8(const char* str);
        static std::string ToUtf8(const std::wstring& str);
        static std::string ToUtf8(std::wstring_view str);
        static std::string ToUtf8(const wchar_t* str);

        static void OutputMessage(LogLevel level, const std::string& utf8_message, const std::source_location& location);
        static std::string FormatTimestamp();
        static std::string FormatSourceLocation(const std::source_location& location);
        static std::string GetLevelString(LogLevel level);
        static std::string GetColorCode(LogLevel level);
        static std::string GetResetColor();
        static std::string ExtractSimpleFunctionName(std::string_view full_signature);

        inline static std::mutex s_Mutex;
        inline static std::atomic<bool> s_Initialized{ false };
        inline static Config s_Config{};
        inline static std::atomic<LogLevel> s_MinLevel{ LogLevel::Info };
        inline static std::ofstream s_LogFile;
    };

    template<LogLevel Level = LogLevel::Debug>
    class ScopeLogger
    {
    public:
        explicit ScopeLogger(std::string_view scope_name, const std::source_location& location = std::source_location::current())
            : m_ScopeName(scope_name), m_Location(location), m_StartTime()
        {
            if constexpr (ShouldCompile<Level>()) {
                m_StartTime = std::chrono::high_resolution_clock::now();
                Logger::Log<Level>(m_Location, "Entering scope: {}", m_ScopeName);
            }
            else {
                // Still initialize time to avoid uninitialized member warnings
                m_StartTime = std::chrono::high_resolution_clock::now();
            }
        }

        ~ScopeLogger()
        {
            if constexpr (ShouldCompile<Level>()) {
                const auto endTime = std::chrono::high_resolution_clock::now();
                const auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - m_StartTime);
                Logger::Log<Level>(m_Location, "Exiting scope: {} (took {}us)", m_ScopeName, duration.count());
            }
        }

        // Non-copyable, non-movable
        FEATHER_DISABLE_COPY_AND_MOVE(ScopeLogger);

    private:
        std::string_view m_ScopeName;
        std::source_location m_Location;
        std::chrono::high_resolution_clock::time_point m_StartTime;
    };
}

// Macros
#if FEATHER_LOG_ENABLED

#define FEATHER_LOG_IMPL(level, ...) \
    ::Feather::Core::Logger::Log<level>(std::source_location::current(), __VA_ARGS__)

#define FEATHER_LOG_TRACE(...) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Trace, __VA_ARGS__)
#define FEATHER_LOG_DEBUG(...) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Debug, __VA_ARGS__)
#define FEATHER_LOG_INFO(...)  FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Info, __VA_ARGS__)
#define FEATHER_LOG_WARN(...)  FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Warn, __VA_ARGS__)
#define FEATHER_LOG_ERROR(...) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Error, __VA_ARGS__)
#define FEATHER_LOG_FATAL(...) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Fatal, __VA_ARGS__)

#define FEATHER_LOG_SCOPE(name) \
    [[maybe_unused]] auto FEATHER_UNIQUE_NAME(_scope_) = ::Feather::Core::ScopeLogger<::Feather::Core::LogLevel::Debug>(name)

#define FEATHER_UNIQUE_NAME(prefix) FEATHER_CONCAT(prefix, __LINE__)
#define FEATHER_CONCAT(a, b) FEATHER_CONCAT_IMPL(a, b)
#define FEATHER_CONCAT_IMPL(a, b) a##b

#define FEATHER_LOG_FUNCTION() FEATHER_LOG_SCOPE(__FUNCTION__)

#else

#define FEATHER_LOG_TRACE(...) static_cast<void>(0)
#define FEATHER_LOG_DEBUG(...) static_cast<void>(0)
#define FEATHER_LOG_INFO(...) static_cast<void>(0)
#define FEATHER_LOG_WARN(...) static_cast<void>(0)
#define FEATHER_LOG_ERROR(...) static_cast<void>(0)
#define FEATHER_LOG_FATAL(...) static_cast<void>(0)
#define FEATHER_LOG_SCOPE(name) static_cast<void>(0)
#define FEATHER_LOG_FUNCTION() static_cast<void>(0)

#endif

namespace Feather::Core
{
    // Helper error log and return funcs
    template<typename ErrorEnum, typename... Args>
        requires std::is_enum_v<ErrorEnum>
    [[nodiscard]] constexpr std::unexpected<ErrorEnum> LogAndReturnError(
        [[maybe_unused]] std::string_view fmt, ErrorEnum errorType,
        [[maybe_unused]] Args&&... args)
    {
        if consteval // C++23: check if we're in constant evaluation context
        {
            return std::unexpected(errorType);
        }
        else
        {
            if constexpr (FEATHER_LOG_ENABLED)
            {
				const auto errorStr = EnumToString(errorType);
                FEATHER_LOG_ERROR("{}", std::vformat(fmt, std::make_format_args(errorStr, args...)));
            }
            return std::unexpected(errorType);
        }
    }

    template<typename ErrorEnum, typename... Args>
        requires std::is_enum_v<ErrorEnum>
    [[nodiscard]] constexpr std::unexpected<ErrorEnum> LogAndReturnError(
        ErrorEnum errorType, [[maybe_unused]] Args&&... args)
    {
        if consteval
        {
            return std::unexpected(errorType);
        }
        else
        {
            if constexpr (FEATHER_LOG_ENABLED)
            {
                if constexpr (sizeof...(Args) == 0)
                {
                    FEATHER_LOG_ERROR("{}", EnumToString(errorType));
                }
                else
                {
                    std::string fmt = "{}: {}";

                    if constexpr (sizeof...(Args) > 1)
                        for (size_t i = 1; i < sizeof...(Args); ++i)
                            fmt += ", {}";

                    const auto errorStr = EnumToString(errorType);
                    FEATHER_LOG_ERROR("{}", std::vformat(fmt, std::make_format_args(errorStr, args...)));
                }
            }

            return std::unexpected(errorType);
        }
    }

}

/*#pragma once
#include <iostream>
#include <fstream>
#include <string>
#include <string_view>
#include <chrono>
#include <mutex>
#include <format>
#include <source_location>
#include <concepts>
#include <sstream>

// Compile-time configuration
#ifndef FEATHER_LOG_LEVEL
#ifdef NDEBUG
#define FEATHER_LOG_LEVEL 2  // Info and above in Release
#else
#define FEATHER_LOG_LEVEL 0  // Trace and above in Debug
#endif
#endif

#ifndef FEATHER_LOG_ENABLED
#define FEATHER_LOG_ENABLED 1
#endif

namespace Feather::Core
{
    enum class LogLevel : uint8_t
    {
        Trace = 0,
        Debug = 1,
        Info = 2,
        Warn = 3,
        Error = 4,
        Fatal = 5
    };

    enum class LogOutput : uint8_t
    {
        Console = 1 << 0,
        File = 1 << 1,
        Both = Console | File
    };

    // Compile-time elimination - determines if log calls should be compiled into binary
    template<LogLevel Level>
    consteval bool ShouldCompile() noexcept
    {
        return FEATHER_LOG_ENABLED && (static_cast<uint8_t>(Level) >= FEATHER_LOG_LEVEL);
    }

    class Logger
    {
    public:
        struct Config
        {
            LogLevel MinLevel = LogLevel::Info;
            LogOutput Output = LogOutput::Console;
            std::string LogFilePath = "feather.log";
            bool ShowTimestamp = true;
            bool ShowSourceLocation = true;
            bool UseColors = true;
            size_t MaxFileSize = 10 * 1024 * 1024; // 10MB
            size_t MaxBackupFiles = 5;
            bool ShowDate = true;
            bool ShowTime = true;
            bool ShowMilliseconds = true;
            std::string CustomTimeFormat = "";

            enum class FunctionDisplayMode {
                None,
                Simple,
                Extended
            } FunctionDisplay = FunctionDisplayMode::Simple;
        };

        // Initialization
        static void Init(const Config& config = {});
        static void Shutdown();
        static void SetLogLevel(LogLevel level);
        static void SetConfig(const Config& config);

        // Simple logging functions that just work
        template<LogLevel Level>
        static void Log(const std::source_location& location, const std::string& message)
        {
            if constexpr (!ShouldCompile<Level>()) return;
            if (!ShouldLogRuntime(Level)) return;

            std::scoped_lock lock(s_Mutex);
            PrintInternal(Level, message, location);
        }

        template<LogLevel Level>
        static void Log(const std::source_location& location, const char* message)
        {
            if constexpr (!ShouldCompile<Level>()) return;
            if (!ShouldLogRuntime(Level)) return;

            std::scoped_lock lock(s_Mutex);
            PrintInternal(Level, std::string(message), location);
        }

        // Formatted logging - first arg must be const char* format string
        template<LogLevel Level, typename... Args>
        static void LogFormatted(const std::source_location& location, const char* format, Args&&... args)
        {
            if constexpr (!ShouldCompile<Level>()) return;
            if (!ShouldLogRuntime(Level)) return;

            std::scoped_lock lock(s_Mutex);

            try {
                std::string message = std::vformat(format, std::make_format_args(args...));
                PrintInternal(Level, message, location);
            }
            catch (...) {
                // Fallback if formatting fails
                std::ostringstream oss;
                oss << format;
                ((oss << " " << args), ...);
                PrintInternal(Level, oss.str(), location);
            }
        }

        // Utilities
        static bool IsInitialized() noexcept;
        static LogLevel GetLogLevel() noexcept;

        static consteval LogLevel GetCompileTimeLogLevel() noexcept
        {
            return static_cast<LogLevel>(FEATHER_LOG_LEVEL);
        }

        static consteval bool IsLogLevelCompiledOut(LogLevel level) noexcept
        {
            return static_cast<uint8_t>(level) < FEATHER_LOG_LEVEL || !FEATHER_LOG_ENABLED;
        }

    private:
        // Implementation functions
        static void PrintInternal(LogLevel level, const std::string& message, const std::source_location& location);
        static bool ShouldLogRuntime(LogLevel level) noexcept;
        static void WriteToFile(const std::string& message);
        static std::string GetTimestamp();
        static std::string GetFormattedMessage(LogLevel level, const std::string& message, const std::source_location& location);
        static void RotateLogFile();
        static std::string GetLogFileName(size_t index = 0);
        static std::string_view ToString(LogLevel level) noexcept;
        static std::string_view GetColorCode(LogLevel level) noexcept;
        static std::string_view GetResetColor() noexcept;
        static std::string ExtractSimpleFunctionName(std::string_view full_signature);

        // Static members
        inline static std::mutex s_Mutex;
        inline static bool s_Initialized = false;
        inline static Config s_Config{};
        inline static std::ofstream s_LogFile;
        inline static size_t s_CurrentFileSize = 0;
    };

    // Scoped logger for timing
    template<LogLevel Level = LogLevel::Debug>
    class ScopeLogger
    {
    public:
        explicit ScopeLogger(std::string_view scope_name, const std::source_location& location = std::source_location::current())
            : m_ScopeName(scope_name), m_Location(location), m_StartTime()
        {
            if constexpr (ShouldCompile<Level>()) {
                m_StartTime = std::chrono::high_resolution_clock::now();
                std::string msg = std::string("Entering scope: ") + std::string(m_ScopeName);
                Logger::Log<Level>(m_Location, msg);
            }
            else {
                m_StartTime = std::chrono::high_resolution_clock::now();
            }
        }

        ~ScopeLogger()
        {
            if constexpr (ShouldCompile<Level>()) {
                auto endTime = std::chrono::high_resolution_clock::now();
                auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - m_StartTime);
                Logger::LogFormatted<Level>(m_Location, "Exiting scope: {} (took {}us)", m_ScopeName, duration.count());
            }
        }

        ScopeLogger(const ScopeLogger&) = delete;
        ScopeLogger& operator=(const ScopeLogger&) = delete;
        ScopeLogger(ScopeLogger&&) = delete;
        ScopeLogger& operator=(ScopeLogger&&) = delete;

    private:
        std::string_view m_ScopeName;
        std::source_location m_Location;
        std::chrono::high_resolution_clock::time_point m_StartTime;
    };
}

// Macros
#if FEATHER_LOG_ENABLED

#define FEATHER_LOG_IMPL(level, msg) \
    do { \
        if constexpr (::Feather::Core::ShouldCompile<level>()) { \
            ::Feather::Core::Logger::Log<level>(std::source_location::current(), msg); \
        } \
    } while(0)

#define FEATHER_LOG_FMT_IMPL(level, fmt, ...) \
    do { \
        if constexpr (::Feather::Core::ShouldCompile<level>()) { \
            ::Feather::Core::Logger::LogFormatted<level>(std::source_location::current(), fmt, __VA_ARGS__); \
        } \
    } while(0)

// Simple message macros
#define FEATHER_LOG_TRACE(msg) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Trace, msg)
#define FEATHER_LOG_DEBUG(msg) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Debug, msg)
#define FEATHER_LOG_INFO(msg)  FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Info, msg)
#define FEATHER_LOG_WARN(msg)  FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Warn, msg)
#define FEATHER_LOG_ERROR(msg) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Error, msg)
#define FEATHER_LOG_FATAL(msg) FEATHER_LOG_IMPL(::Feather::Core::LogLevel::Fatal, msg)

// Formatted message macros
#define FEATHER_LOG_TRACE_FMT(fmt, ...) FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Trace, fmt, __VA_ARGS__)
#define FEATHER_LOG_DEBUG_FMT(fmt, ...) FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Debug, fmt, __VA_ARGS__)
#define FEATHER_LOG_INFO_FMT(fmt, ...)  FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Info, fmt, __VA_ARGS__)
#define FEATHER_LOG_WARN_FMT(fmt, ...)  FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Warn, fmt, __VA_ARGS__)
#define FEATHER_LOG_ERROR_FMT(fmt, ...) FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Error, fmt, __VA_ARGS__)
#define FEATHER_LOG_FATAL_FMT(fmt, ...) FEATHER_LOG_FMT_IMPL(::Feather::Core::LogLevel::Fatal, fmt, __VA_ARGS__)

#define FEATHER_LOG_SCOPE(name) \
    ::Feather::Core::ScopeLogger<::Feather::Core::LogLevel::Debug> _scope_logger_##__LINE__(name)

#define FEATHER_LOG_FUNCTION() FEATHER_LOG_SCOPE(__FUNCTION__)

#else
#define FEATHER_LOG_TRACE(msg) static_cast<void>(0)
#define FEATHER_LOG_DEBUG(msg) static_cast<void>(0)
#define FEATHER_LOG_INFO(msg) static_cast<void>(0)
#define FEATHER_LOG_WARN(msg) static_cast<void>(0)
#define FEATHER_LOG_ERROR(msg) static_cast<void>(0)
#define FEATHER_LOG_FATAL(msg) static_cast<void>(0)
#define FEATHER_LOG_TRACE_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_DEBUG_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_INFO_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_WARN_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_ERROR_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_FATAL_FMT(fmt, ...) static_cast<void>(0)
#define FEATHER_LOG_SCOPE(name) static_cast<void>(0)
#define FEATHER_LOG_FUNCTION() static_cast<void>(0)
#endif

// Shorter aliases
#define LOG_TRACE(msg)  FEATHER_LOG_TRACE(msg)
#define LOG_DEBUG(msg)  FEATHER_LOG_DEBUG(msg)
#define LOG_INFO(msg)   FEATHER_LOG_INFO(msg)
#define LOG_WARN(msg)   FEATHER_LOG_WARN(msg)
#define LOG_ERROR(msg)  FEATHER_LOG_ERROR(msg)
#define LOG_FATAL(msg)  FEATHER_LOG_FATAL(msg)

#define LOG_TRACE_FMT(fmt, ...) FEATHER_LOG_TRACE_FMT(fmt, __VA_ARGS__)
#define LOG_DEBUG_FMT(fmt, ...) FEATHER_LOG_DEBUG_FMT(fmt, __VA_ARGS__)
#define LOG_INFO_FMT(fmt, ...)  FEATHER_LOG_INFO_FMT(fmt, __VA_ARGS__)
#define LOG_WARN_FMT(fmt, ...)  FEATHER_LOG_WARN_FMT(fmt, __VA_ARGS__)
#define LOG_ERROR_FMT(fmt, ...) FEATHER_LOG_ERROR_FMT(fmt, __VA_ARGS__)
#define LOG_FATAL_FMT(fmt, ...) FEATHER_LOG_FATAL_FMT(fmt, __VA_ARGS__)

#define LOG_SCOPE(name) FEATHER_LOG_SCOPE(name)
#define LOG_FUNCTION()  FEATHER_LOG_FUNCTION()
*/