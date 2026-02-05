#pragma once

#include "BaseWindow.h"
#include "Feather/Core/CallbackHandler.h"

#include <thread>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <functional>
#include <ranges>
#include <queue>

namespace Feather::Platform
{
	enum class WindowEvent 
	{
		Initialize,
		Shutdown,
		Update,
		Minimize,
		Maximize,
		Resizing,
		Resize,
		Moving,
		Move,
		FocusGained,
		FocusLost
	};

	enum class NativeEvent
	{
		WndProc
	};

	struct WndProcEventData
	{
		uintptr_t WindowHandle = 0;
		uint32_t Message = 0;
		uint64_t WParam = 0;
		int64_t LParam = 0;
	};

	using SystemWindowCallbackHandle = Core::CallbackHandler<WindowEvent>::CallbackHandle;
	using NativeCallbackHandler = Core::CallbackHandler<NativeEvent>;
	using NativeCallbackHandle = NativeCallbackHandler::CallbackHandle;

	class SystemWindow : public BaseWindow, public Core::CallbackHandler<WindowEvent>
	{
	public:
		static constexpr NativeCallbackHandle INVALID_NATIVE_HANDLE = NativeCallbackHandler::INVALID_HANDLE;

	public:
		SystemWindow() = delete;
		SystemWindow(const SystemWindow&) = delete;
		SystemWindow& operator=(const SystemWindow&) = delete;

	protected:
		explicit SystemWindow(const WindowSpec& specification);

	public:
		virtual ~SystemWindow();

		// ====== Overridable Lifecycle Events ======
		virtual void OnInitialize() {}
		virtual void OnShutdown() {}
		virtual void OnUpdate() {}
		virtual void OnMinimize() {}
		virtual void OnMaximize() {}
		virtual void OnResizing() {}
		virtual void OnResize() {}
		virtual void OnMoving() {}
		virtual void OnMove() {}
		virtual void OnFocusGained() {}
		virtual void OnFocusLost() {}
		bool IsFinished() const noexcept { return !m_Running.load(); }

		using Core::CallbackHandler<WindowEvent>::RegisterCallback;
		using Core::CallbackHandler<WindowEvent>::UnregisterCallback;

		template<NativeEvent EventTag>
		NativeCallbackHandle RegisterCallback(std::function<void()> function)
		{
			return m_NativeCallbacks.RegisterCallback(EventTag, std::move(function));
		}

		template<NativeEvent EventTag>
		void UnregisterCallback(NativeCallbackHandle handle)
		{
			m_NativeCallbacks.UnregisterCallback(EventTag, handle);
		}

		[[nodiscard]] WndProcEventData GetLastWndProcEventData() const
		{
			std::scoped_lock lock(m_NativeEventMutex);
			return m_LastWndProcData;
		}

	protected:
		// ====== Internal Event Dispatchers ======
		void DispatchOnInitialize() { OnInitialize(); TriggerEvent(WindowEvent::Initialize); }
		void DispatchOnShutdown() { OnShutdown(); TriggerEvent(WindowEvent::Shutdown); }
		void DispatchOnUpdate() { OnUpdate(); TriggerEvent(WindowEvent::Update); }
		void DispatchOnMinimize() { OnMinimize(); TriggerEvent(WindowEvent::Minimize); }
		void DispatchOnMaximize() { OnMaximize(); TriggerEvent(WindowEvent::Maximize); }
		void DispatchOnResizing() { OnResizing(); TriggerEvent(WindowEvent::Resizing); }
		void DispatchOnResize() { OnResize(); TriggerEvent(WindowEvent::Resize); }
		void DispatchOnMoving() { OnMoving(); TriggerEvent(WindowEvent::Moving); }
		void DispatchOnMove() { OnMove(); TriggerEvent(WindowEvent::Move); }
		void DispatchOnFocusGained() { OnFocusGained(); TriggerEvent(WindowEvent::FocusGained); }
		void DispatchOnFocusLost() { OnFocusLost(); TriggerEvent(WindowEvent::FocusLost); }

		void DispatchWndProcEvent(uintptr_t windowHandle, uint32_t message, uint64_t wParam, int64_t lParam)
		{
			{
				std::scoped_lock lock(m_NativeEventMutex);
				m_LastWndProcData = { windowHandle, message, wParam, lParam };
			}
			m_NativeCallbacks.TriggerEvent(NativeEvent::WndProc);
		}

		// ====== Thread Control ======
		void StartThread();
		void StopThread();

		virtual void ThreadEntry() = 0; // must be implemented by concrete subclass

	protected:
		std::thread::id m_WindowThreadID;
		std::thread m_WindowThread;
		std::atomic<bool> m_Running = false;

		NativeCallbackHandler m_NativeCallbacks;
		mutable std::mutex m_NativeEventMutex;
		WndProcEventData m_LastWndProcData;
	};
}
