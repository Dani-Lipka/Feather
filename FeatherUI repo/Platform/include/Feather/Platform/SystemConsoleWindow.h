#pragma once

#include "BaseWindow.h"

namespace Feather::Platform
{
	class SystemConsoleWindow : public BaseWindow
	{
	public:
		SystemConsoleWindow(const WindowSpec& spec);
		virtual ~SystemConsoleWindow();

	protected:
	};
}
