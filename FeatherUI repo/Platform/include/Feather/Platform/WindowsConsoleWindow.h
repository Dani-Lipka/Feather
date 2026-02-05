#pragma once

#include "SystemConsoleWindow.h"

#include "Feather/Core/BuildConfig.h"

#ifdef FEATHER_PLATFORM_WINDOWS
struct HWND__; // The actual typedef name in Windows.h is HWND__ (double underscore)
using HWND = HWND__*;

namespace Feather::Platform
{
	class WindowsConsoleWindow : public SystemConsoleWindow
	{
	public:
		WindowsConsoleWindow(const WindowSpec& spec);

		virtual void Show();
		virtual void Hide();
		virtual void Close();
		virtual void SetSize(uint32_t width, uint32_t height);
		virtual void Minimize() {}
		virtual void Maximize() {}
		virtual void SetTitle(const std::string& /*title*/) {}
		virtual void SetIcon(const std::filesystem::path& /*iconPath*/ ) {}
		virtual void SetPosition(int32_t /*x*/ , int32_t /*y*/ ) {}
		virtual void SetFullscreen(bool /*fullscreen*/ ) {}
		virtual void SetResizable(bool/* resizable*/ ) {}

		inline void* GetNativeHandle() override { return reinterpret_cast<void*>(m_Handle); }
	private:
		void Init();
		HWND m_Handle = nullptr;

		friend class Application;
	};
}

#endif