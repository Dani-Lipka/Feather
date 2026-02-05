#pragma once

#include "Feather/Core/BuildConfig.h"

#ifdef FEATHER_PLATFORM_WINDOWS
#include "WindowsWindow.h"
#include "WindowsConsoleWindow.h"
#elif defined(FEATHER_PLATFORM_LINUX)
/ #include "Linux/LinuxWindow.h"
#elif defined(FEATHER_PLATFORM_MAC)
/ #include "Mac/MacWindow.h"
#else
#error "Unsupported platform!"
#endif

#include "Feather/Core/ResourceHandle.h"

namespace Feather::Platform 
{
#ifdef FEATHER_PLATFORM_WINDOWS
    using Window = WindowsWindow;
    using ConsoleWindow = WindowsConsoleWindow;

    //using WindowHandle = Core::ResourceHandle<Window>;
    //using ConsoleWindowHandle = Core::ResourceHandle<ConsoleWindow>;
#else
#error "Unsupported platform!"
#endif
}