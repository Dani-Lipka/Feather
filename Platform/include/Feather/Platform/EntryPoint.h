#pragma once

#include "Feather/Core/BuildConfig.h"
#include "Feather/Core/Application.h"

#include <sal.h>
#include <cstdlib>

namespace Feather::Platform
{
	extern Core::BaseApplication* CreateApplication(int argc, char** argv);

	int PlatformMain(int argc, char** argv)
	{
		Core::BaseApplication* app = CreateApplication(argc, argv);
		app->Run();
		delete app;
		return 0;
	}
}

#ifdef FEATHER_PLATFORM_WINDOWS

// Forward declare necessary Windows types
typedef struct HINSTANCE__* HINSTANCE;
typedef const char* LPSTR;
typedef int INT;

// Define APIENTRY if not already defined
#ifndef APIENTRY
#define APIENTRY __stdcall
#endif
	
int APIENTRY WinMain(_In_ HINSTANCE /*hInstance*/, _In_opt_ HINSTANCE /*hPrevInstance*/ , _In_ LPSTR /*lpCmdLine*/, _In_ int /*nCmdShow*/)
{
	return Feather::Platform::PlatformMain(__argc, __argv);
}

#else

int main(int argc , char** argv )
{
	return Feather::Platform::PlatformMain(argc, argv);
}

#endif // FEATHER_PLATFORM_WINDOWS
