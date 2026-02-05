#include "Feather/Platform/WindowsConsoleWindow.h"

#ifdef FEATHER_PLATFORM_WINDOWS
#include "Feather/Core/Logger.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

static inline std::string GetLastErrorAsString()
{
    DWORD code = ::GetLastError();
    if (!code) return "";
    LPSTR buf = nullptr;
    DWORD len = ::FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        (LPSTR)&buf, 0, nullptr);
    std::string msg = buf ? std::string(buf, len).erase(std::find_if(buf, buf + len, [](char c) {return c == '\r' || c == '\n'; }) - buf)
        : "Unknown error";
    ::LocalFree(buf);
    std::ostringstream os; os << code << ": " << msg;
    return os.str();
}

namespace Feather::Platform
{
    WindowsConsoleWindow::WindowsConsoleWindow(const WindowSpec& spec) : SystemConsoleWindow(spec)
    {
        Init();
    }

    void WindowsConsoleWindow::Init()
    {
        if (!::AllocConsole())
        {
            FEATHER_LOG_ERROR("AllocConsole failed: {}", GetLastErrorAsString());
			return;
        }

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

        SetConsoleTitleA("Feather Logger Console");

        m_Handle = GetConsoleWindow();
    }

    void WindowsConsoleWindow::Close()
    {
        FreeConsole();
    }

    void WindowsConsoleWindow::Show()
    {
        if (m_Handle)
            ShowWindow(m_Handle, SW_SHOW);
    }

    void WindowsConsoleWindow::Hide()
    {
        if (m_Handle)
            ShowWindow(m_Handle, SW_HIDE);
    }

    void WindowsConsoleWindow::SetSize(uint32_t /*width*/, uint32_t /*height*/ )
    {

    }
}

#endif