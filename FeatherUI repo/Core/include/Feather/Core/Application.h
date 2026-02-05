#pragma once

#include <string>
#include <atomic>

#include "ClassUtils.h"
#include "CallbackHandler.h"

namespace Feather::Core 
{
	enum class AppEvent 
	{
		Initialize,
		Update,
		Shutdown
	};

	struct AppSpec
	{
		std::string Name;
		std::string WorkingDirectory;
	};

	class BaseApplication : public CallbackHandler<AppEvent>
	{
	protected:
		explicit BaseApplication(const AppSpec& config) : m_Config(config) {}

	public:
		virtual ~BaseApplication() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(BaseApplication);

		void Run();
		void Stop();
	private:
		inline void	InternalOnInitialize() { OnInitialize(); TriggerEvent(AppEvent::Initialize); }
		inline void	InternalOnShutdown() { OnShutdown(); TriggerEvent(AppEvent::Shutdown); }
		inline void	InternalOnUpdate() { OnUpdate(); TriggerEvent(AppEvent::Update); }

	protected:
		virtual void OnInitialize() {}
		virtual void OnShutdown() {}
		virtual void OnUpdate()	{}

	protected:
		AppSpec m_Config;
		std::atomic<bool> m_Running = false;
		bool m_Initialized = false;
	};

}