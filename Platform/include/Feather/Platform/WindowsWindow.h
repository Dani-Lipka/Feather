#pragma once

#include "Feather/Core/BuildConfig.h"

#ifdef FEATHER_PLATFORM_WINDOWS

#include "SystemWindow.h"

#include <string>
#include <filesystem>
#include <mutex>
#include <queue>
#include <functional>

typedef struct HWND__* HWND; // Forward declare Win32 handle

using LRESULT = long long;
using UINT = unsigned int;
using WPARAM = unsigned long long;
using LPARAM = long long;

namespace Feather::Platform
{
	class WindowsWindow : public SystemWindow
	{
	private:
		using Command = std::function<void()>;

	public:
		WindowsWindow(const WindowSpec& spec);
		virtual ~WindowsWindow() override = default;
		 
		// ====== Public API ====== (thread-safe)
		void Show();
		void Hide();
		void Close();
		void Minimize();
		void Maximize();
		void SetTitle(const std::string& title);
		void SetIcon(const std::filesystem::path& iconPath);
		void SetPosition(int32_t x, int32_t y);
		void SetSize(uint32_t width, uint32_t height);
		void SetFullscreen(bool fullscreen);
		void SetResizable(bool resizable);
		void* GetNativeHandle() final override;

	protected:
		void ThreadEntry() final override;

	private:
		void EnqueueCommand(Command cmd);
		void ExecutePendingCommands();

		void InitializePlatformWindow();
		void ShutdownPlatformWindow();
		
		LRESULT HandleWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

		HWND m_WindowHandle = nullptr;
		std::wstring m_ClassName;

		// Internal window state
		bool m_IsSizing = false;
		bool m_IsMoving = false;
		uintptr_t m_SizingEdge = 0;

		std::mutex m_CommandMutex;
		std::queue<Command> m_CommandQueue;

		friend LRESULT __stdcall WindowProc(HWND, UINT, WPARAM, LPARAM);
		friend LRESULT __stdcall InitialProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
	};
}

#endif

//intptr_t __stdcall WindowProc(HWND hwnd, uint32_t msg, uintptr_t wParam, intptr_t lParam);
//intptr_t __stdcall InitialProc(HWND hwnd, uint32_t msg, uintptr_t wParam, intptr_t lParam);
//void* GetNativeHandle() override { return reinterpret_cast<void*>(m_Handle); }