#include "Feather/Core/Application.h"
#include "Feather/Core/Logger.h"
#include "Feather/Core/MathTypes.h"

#include <iostream>
#include <thread>
#include <vector>
#include <filesystem>
#include <fstream>
#include <Windows.h>

using namespace Feather;
using namespace Feather::Core;

Vec2 floatVec;
Vec2T<char> charVec;

void TestBasicLogging()
{
    std::cout << "\n=== Basic Logging Tests ===\n";

    // Test simple string messages
    FEATHER_LOG_TRACE("This is a trace message");
    FEATHER_LOG_DEBUG("This is a debug message");
    FEATHER_LOG_INFO("This is an info message");
    FEATHER_LOG_WARN("This is a warning message");
    FEATHER_LOG_ERROR("This is an error message");
    FEATHER_LOG_FATAL("This is a fatal message");
}

void TestFormattedLogging()
{
    std::cout << "\n=== Formatted Logging Tests ===\n";

    // Test formatted messages with various types
    FEATHER_LOG_INFO("Integer: {}", 42);
    FEATHER_LOG_INFO("Float: {:.2f}", 3.14159);
    FEATHER_LOG_INFO("String: {}", "Hello World");
    FEATHER_LOG_INFO("Multiple: {} + {} = {}", 2, 3, 5);
    FEATHER_LOG_INFO("Hex: 0x{:X}", 255);
}

void TestWideStringLogging()
{
    std::cout << "\n=== Wide String Tests ===\n";

    // Test wide string messages
    FEATHER_LOG_INFO(L"Wide string message");
    FEATHER_LOG_INFO(L"Wide formatted: {}", L"Hello");
    FEATHER_LOG_INFO(L"Wide number: {}", 42);
    FEATHER_LOG_ERROR(L"Wide error with unicode: αβγ");
}

void TestStringTypes()
{
    std::cout << "\n=== String Type Tests ===\n";

    // Test different string types
    std::string str = "std::string message";
    std::string_view sv = "std::string_view message";
    const char* cstr = "const char* message";

    FEATHER_LOG_INFO(str);
    FEATHER_LOG_INFO(sv);
    FEATHER_LOG_INFO(cstr);

    std::wstring wstr = L"std::wstring message";
    std::wstring_view wsv = L"std::wstring_view message";
    const wchar_t* wcstr = L"const wchar_t* message";

    FEATHER_LOG_INFO(wstr);
    FEATHER_LOG_INFO(wsv);
    FEATHER_LOG_INFO(wcstr);
}

void TestLogLevels()
{
    std::cout << "\n=== Log Level Tests ===\n";

    // Test different log levels
    Logger::Config config;

    // Test with different minimum levels
    config.MinLevel = LogLevel::Warn;
    Logger::Init(config);

    std::cout << "--- With MinLevel = Warn (should only see WARN, ERROR, FATAL) ---\n";
    FEATHER_LOG_TRACE("Should NOT appear");
    FEATHER_LOG_DEBUG("Should NOT appear");
    FEATHER_LOG_INFO("Should NOT appear");
    FEATHER_LOG_WARN("Should appear");
    FEATHER_LOG_ERROR("Should appear");
    FEATHER_LOG_FATAL("Should appear");

    // Reset to show all
    config.MinLevel = LogLevel::Trace;
    Logger::Init(config);
}

void TestTimestampFormats()
{
    std::cout << "\n=== Timestamp Format Tests ===\n";

    Logger::Config config;

    // Test different timestamp formats
    config.TimestampMode = Logger::Config::TimestampFormat::None;
    Logger::Init(config);
    FEATHER_LOG_INFO("No timestamp");

    config.TimestampMode = Logger::Config::TimestampFormat::Simple;
    Logger::Init(config);
    FEATHER_LOG_INFO("Simple timestamp (time only)");

    config.TimestampMode = Logger::Config::TimestampFormat::Extended;
    Logger::Init(config);
    FEATHER_LOG_INFO("Extended timestamp (time + ms)");

    config.TimestampMode = Logger::Config::TimestampFormat::DateTime;
    Logger::Init(config);
    FEATHER_LOG_INFO("DateTime timestamp (date + time)");

    config.TimestampMode = Logger::Config::TimestampFormat::Full;
    Logger::Init(config);
    FEATHER_LOG_INFO("Full timestamp (date + time + ms)");

    config.TimestampMode = Logger::Config::TimestampFormat::Custom;
    config.CustomTimestampFormat = "%Y/%m/%d %I:%M %p";
    Logger::Init(config);
    FEATHER_LOG_INFO("Custom timestamp format");
}

void TestFunctionDisplay()
{
    std::cout << "\n=== Function Display Tests ===\n";

    Logger::Config config;

    // Test different function display modes
    config.FunctionDisplay = Logger::Config::FunctionFormat::None;
    Logger::Init(config);
    FEATHER_LOG_INFO("No function name");

    config.FunctionDisplay = Logger::Config::FunctionFormat::Simple;
    Logger::Init(config);
    FEATHER_LOG_INFO("Simple function name");

    config.FunctionDisplay = Logger::Config::FunctionFormat::Extended;
    Logger::Init(config);
    FEATHER_LOG_INFO("Extended function signature");
}

void TestOutputModes()
{
    std::cout << "\n=== Output Mode Tests ===\n";

    Logger::Config config;

    // Test console only
    config.Output = LogOutput::Console;
    Logger::Init(config);
    FEATHER_LOG_INFO("Console only output");

    // Test file only
    config.Output = LogOutput::File;
    config.LogFilePath = "test_log.txt";
    Logger::Init(config);
    FEATHER_LOG_INFO("File only output (check test_log.txt)");

    // Test both
    config.Output = LogOutput::Both;
    Logger::Init(config);
    FEATHER_LOG_INFO("Both console and file output");

    // Reset to console
    config.Output = LogOutput::Console;
    config.LogFilePath = "";
    Logger::Init(config);
}

void TestColors()
{
    std::cout << "\n=== Color Tests ===\n";

    Logger::Config config;
    config.UseColors = true;
    Logger::Init(config);

    FEATHER_LOG_TRACE("Colored trace (white)");
    FEATHER_LOG_DEBUG("Colored debug (cyan)");
    FEATHER_LOG_INFO("Colored info (green)");
    FEATHER_LOG_WARN("Colored warn (yellow)");
    FEATHER_LOG_ERROR("Colored error (red)");
    FEATHER_LOG_FATAL("Colored fatal (magenta)");

    config.UseColors = false;
    Logger::Init(config);
    FEATHER_LOG_INFO("No colors");
}

void TestSourceLocation()
{
    std::cout << "\n=== Source Location Tests ===\n";

    Logger::Config config;

    config.ShowSourceLocation = false;
    Logger::Init(config);
    FEATHER_LOG_INFO("No source location");

    config.ShowSourceLocation = true;
    Logger::Init(config);
    FEATHER_LOG_INFO("With source location");
}

void TestThreadSafety()
{
    std::cout << "\n=== Thread Safety Tests ===\n";

    Logger::Config config;
    config.UseColors = false; // Disable colors for cleaner thread test output
    Logger::Init(config);

    const int num_threads = 4;
    const int messages_per_thread = 10;
    std::vector<std::thread> threads;

    // Launch multiple threads that log simultaneously
    for (int t = 0; t < num_threads; ++t) {
        threads.emplace_back([t, messages_per_thread]() {
            for (int i = 0; i < messages_per_thread; ++i) {
                FEATHER_LOG_INFO("Thread {} message {}", t, i);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            });
    }

    // Wait for all threads
    for (auto& thread : threads) {
        thread.join();
    }

    FEATHER_LOG_INFO("Thread safety test completed");
}

void TestPerformance()
{
    std::cout << "\n=== Performance Tests ===\n";

    Logger::Config config;
    config.MinLevel = LogLevel::Info; // Disable trace/debug for performance test
    config.UseColors = false;
    config.ShowSourceLocation = false;
    Logger::Init(config);

    const int num_messages = 10000;

    // Test disabled log levels (should be very fast)
    auto start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < num_messages; ++i) {
        FEATHER_LOG_TRACE("This trace message should be eliminated at compile time: {}", i);
    }
    auto end = std::chrono::high_resolution_clock::now();
    auto disabled_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    // Test enabled log levels
    start = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < num_messages; ++i) {
        FEATHER_LOG_INFO("Performance test message: {}", i);
    }
    end = std::chrono::high_resolution_clock::now();
    auto enabled_time = std::chrono::duration_cast<std::chrono::microseconds>(end - start);

    FEATHER_LOG_INFO("Performance results:");
    FEATHER_LOG_INFO(L"  {} disabled messages: {}μs ({:.2f}ns per message)",
        num_messages, disabled_time.count(),
        static_cast<double>(disabled_time.count() * 1000) / num_messages);
    FEATHER_LOG_INFO(L"  {} enabled messages: {}μs ({:.2f}ns per message)",
        num_messages, enabled_time.count(),
        static_cast<double>(enabled_time.count() * 1000) / num_messages);
}

void TestErrorCases()
{
    std::cout << "\n=== Error Case Tests ===\n";

    // Test logging before initialization
    Logger::Shutdown();
    FEATHER_LOG_INFO("This should work even without initialization (fallback)");

    // Test invalid file path
    Logger::Config config;
    config.Output = LogOutput::File;
    config.LogFilePath = "/invalid/path/that/does/not/exist/test.log";
    Logger::Init(config);
    FEATHER_LOG_INFO("This should handle invalid file path gracefully");

    // Reset to working config
    config.Output = LogOutput::Console;
    config.LogFilePath = "";
    Logger::Init(config);
}

void TestScopeLogging()
{
    std::cout << "\n=== Scope Logging Tests ===\n";

    Logger::Config config;
    config.MinLevel = LogLevel::Debug; // Ensure debug messages are shown
    Logger::Init(config);

    // Test manual scope logging
    {
        FEATHER_LOG_SCOPE("Manual Scope Test");
        FEATHER_LOG_INFO("Inside manual scope");
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    // Test function scope logging
    auto test_function = []() {
        FEATHER_LOG_FUNCTION();
        FEATHER_LOG_INFO("Inside function scope");
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        };

    test_function();

    // Test nested scopes
    {
        FEATHER_LOG_SCOPE("Outer Scope");
        FEATHER_LOG_INFO("In outer scope");
        {
            FEATHER_LOG_SCOPE("Inner Scope");
            FEATHER_LOG_INFO("In inner scope");
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
        FEATHER_LOG_INFO("Back in outer scope");
    }
}

void CleanupTests()
{
    // Clean up test files
    std::filesystem::remove("test_log.txt");
    std::filesystem::remove("feather.log");
}

class DesktopApp : public Core::BaseApplication
{
public:
	DesktopApp(const AppSpec& spec) : BaseApplication(spec)
	{
	}

	~DesktopApp()
	{
	}

	void OnInitialize() override
	{
        ::AllocConsole();

        // Redirect only stdout (simpler)
        FILE* fp;
        freopen_s(&fp, "CONOUT$", "w", stdout);

        // Enable ANSI colors (Windows-specific)
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE) {
            DWORD dwMode = 0;
            if (GetConsoleMode(hOut, &dwMode)) {
                dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
                SetConsoleMode(hOut, dwMode);
            }
        }

		Logger::Config config{
			.MinLevel = LogLevel::Trace,
			.Output = LogOutput::Console,
			.ShowTimestamp = true,
			.ShowSourceLocation = true,
			.FunctionDisplay = Logger::Config::FunctionFormat::Extended
		};

		std::cout << "Starting Feather Logger Tests...\n";

		// Initialize with default config
		Logger::Init();

		// Run all tests
		TestBasicLogging();
		TestFormattedLogging();
		TestWideStringLogging();
		TestStringTypes();
		TestLogLevels();
		TestTimestampFormats();
		TestFunctionDisplay();
		TestOutputModes();
		TestColors();
		TestSourceLocation();
		TestThreadSafety();
		//TestPerformance();
        TestScopeLogging();
		TestErrorCases();

		// Cleanup
		Logger::Shutdown();
		CleanupTests();

		std::cout << "\nAll tests completed!\n";
	}

	void OnUpdate() override
	{
	}

	void OnShutdown() override
	{
		Logger::Shutdown();

        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut != INVALID_HANDLE_VALUE) {
            DWORD dwMode = 0;
            if (GetConsoleMode(hOut, &dwMode)) {
                dwMode &= ~ENABLE_VIRTUAL_TERMINAL_PROCESSING;  // Remove ANSI support
                SetConsoleMode(hOut, dwMode);
            }
        }

        // Free the allocated console
        ::FreeConsole();
	}

};

int APIENTRY WinMain(_In_ HINSTANCE /*hInstance*/, _In_opt_ HINSTANCE /*hPrevInstance*/, _In_ LPSTR /*lpCmdLine*/, _In_ int /*nCmdShow*/)
{
	AppSpec spec = {
		.Name = "Test Runtime App"
	};

	auto app = new DesktopApp(spec);
	app->Run();
	delete app;

	return 0;
}