#pragma once

#include <filesystem>
#include <string>

#include "Feather/Core/InstanceIDProvider.h"

namespace Feather::Platform
{
	// TODO:
	enum class WindowThreadPolicy
	{
		COMBINE_INPUT_RENDER_THREAD,
		SEPERATE_INPUT_RENDER_THREAD
	};

	struct WindowSpec
	{
		std::string Title = "Window Title";
		std::filesystem::path IconPath;
		// Client area size
		int32_t	 PosX = 0, PosY = 0;
		uint32_t Width = 1280, Height = 720;
		uint32_t MinWidth = 100, MinHeight = 100;
		uint32_t MaxWidth = 1920, MaxHeight = 1080;
		bool NativeControlButtons = true; // Unused for ConsoleWindow
		bool Fullscreen = false;
		bool Minimized = false;
		bool Resizable = false;

		// TODO:
		[[maybe_unused]] WindowThreadPolicy ThreadPolicy = WindowThreadPolicy::COMBINE_INPUT_RENDER_THREAD; // Unused for ConsoleWindow
	};

	class BaseWindow : public Feather::Core::InstanceIDProvider<BaseWindow>
	{
	public:
		BaseWindow(const WindowSpec& spec) : m_Specification(spec) {};
		virtual ~BaseWindow() {};

		virtual void Show() = 0;
		virtual void Hide() = 0;
		virtual void Close() = 0;
		virtual void Minimize() = 0;
		virtual void Maximize() = 0;
		virtual void SetTitle(const std::string& title) = 0;
		virtual void SetIcon(const std::filesystem::path& iconPath) = 0;
		virtual void SetPosition(int32_t x, int32_t y) = 0;
		virtual void SetSize(uint32_t width, uint32_t height) = 0;
		virtual void SetFullscreen(bool fullscreen) = 0;
		virtual void SetResizable(bool resizable) = 0;

		virtual void* GetNativeHandle() = 0;

		inline bool	IsFullscreen() const { return m_Data.Fullscreen; };
		inline uint32_t GetWindowWidth() const { return m_Data.WindowWidth; }
		inline uint32_t GetWindowHeight() const { return m_Data.WindowHeight; }
		inline uint32_t GetClientWidth() const { return m_Data.ClientWidth; }
		inline uint32_t GetClientHeight() const { return m_Data.ClientHeight; }
		inline uint32_t GetWidth() const { return m_Data.ClientWidth; }
		inline uint32_t GetHeight() const { return m_Data.ClientHeight; }

	protected:
		bool m_IsConsoleWindow = false;
		WindowSpec m_Specification = {};

		struct WindowData 
		{
			std::string Title;
			int32_t		PosX;
			int32_t		PosY;
			uint32_t	WindowWidth, WindowHeight;
			uint32_t	ClientWidth, ClientHeight;
			uint32_t	MinWidth, MinHeight;
			uint32_t	MaxWidth, MaxHeight;
			bool        Resizable;
			bool		Fullscreen;
		};

		WindowData m_Data = {};

		friend class Application;
	};
}