#pragma once

#include <cstdint>
#include <functional>
#include <unordered_map>

#include "InstanceIDProvider.h"

namespace Feather::Core
{
	template<typename Tag = void>
	class EventCallback : public Feather::Core::InstanceIDProvider<Tag>
	{
	public:
		using CallbackFunction = std::function<void()>;
		static constexpr auto INVALID_HANDLE = Feather::Core::InstanceIDProvider<Tag>::INVALID_INSTANCE_ID;

		EventCallback() = default;
		explicit  EventCallback(CallbackFunction function) : m_Function(std::move(function)) {}

		void Invoke() const { if (m_Function) m_Function(); }
		const CallbackFunction& GetFunction() const { return m_Function; }

	private:
		CallbackFunction m_Function;
	};

	template<typename EventEnum, typename Callback_t = EventCallback<EventEnum>>
	class CallbackHandler
	{
	public:
		using CallbackPtr = std::shared_ptr<Callback_t>;
		using CallbackHandle = Feather::Core::InstanceIDProvider<EventEnum>::InstanceID_t;
		static constexpr CallbackHandle INVALID_HANDLE = Feather::Core::InstanceIDProvider<EventEnum>::INVALID_INSTANCE_ID;

		CallbackHandler() = default;
		CallbackHandler(const CallbackHandler&) = delete;
		CallbackHandler& operator=(const CallbackHandler&) = delete;
		CallbackHandler(CallbackHandler&&) = default;
		CallbackHandler& operator=(CallbackHandler&&) = default;

		CallbackHandle RegisterCallback(EventEnum event, typename Callback_t::CallbackFunction function)
		{
			std::scoped_lock lock(m_CallbacksMutex);
			auto cb = std::make_shared<Callback_t>(std::move(function));
			m_Callbacks[event][cb->GetInstanceID()] = cb;
			return cb->GetInstanceID();
		}

		void UnregisterCallback(EventEnum event, CallbackHandle handle)
		{
			std::scoped_lock lock(m_CallbacksMutex);
			if (auto it = m_Callbacks.find(event); it != m_Callbacks.end())
				it->second.erase(handle);
		}

		void TriggerEvent(EventEnum event)
		{
			std::vector<CallbackPtr> callbacks;
			{
				std::scoped_lock lock(m_CallbacksMutex);
				if (auto it = m_Callbacks.find(event); it != m_Callbacks.end())
					for (const auto& [id, cb] : it->second)
						callbacks.push_back(cb);
			}

			for (const auto& cb : callbacks)
				cb->Invoke();
		}

		void ClearCallbacks()
		{
			std::scoped_lock lock(m_CallbacksMutex);
			m_Callbacks.clear();
		}

	protected:
		std::unordered_map<EventEnum, std::unordered_map<CallbackHandle, CallbackPtr>> m_Callbacks;
		std::mutex m_CallbacksMutex;
	};

	//using CallbackHandle = CallbackHandler<>::CallbackHandle<>;
}