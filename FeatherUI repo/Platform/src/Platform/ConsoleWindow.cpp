#include "Feather/Platform/SystemConsoleWindow.h"

namespace Feather::Platform
{
	SystemConsoleWindow::SystemConsoleWindow(const WindowSpec& spec) : BaseWindow(spec)
	{
		m_IsConsoleWindow = true;
	}

	SystemConsoleWindow::~SystemConsoleWindow()
	{
	}
}