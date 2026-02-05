#pragma once

#include "ResourceHandle.h"

#include <unordered_map>
#include <shared_mutex>
#include <ranges>
#include <algorithm>

namespace Feather::Core
{
    template<UniqueObjectDerived T>
    class ResourcePool
    {
    public:
        using HandleType = ResourceHandle<T>;
        using ResourceType = T;
        using InstanceID_t = typename T::InstanceID_t;

    protected:
        template<typename... Args>
        [[nodiscard]] HandleType EmplaceResource(Args&&... args)
        {
            auto resource = std::make_shared<T>(std::forward<Args>(args)...);
            std::unique_lock lock(m_ResourcesMutex);

            auto [it, inserted] = m_Resources.try_emplace(resource->GetInstanceID(), resource);
            if (!inserted) [[unlikely]]
            {
                // This should never happen with proper UniqueObject implementation
                throw std::runtime_error("Resource ID collision in ResourcePool");
            }

            return HandleType{ Weak<T>{resource} };
        }

        [[nodiscard]] Shared<T> GetResource(const HandleType& handle) const noexcept
        {
            return handle.lock();
        }

        [[nodiscard]] Shared<T> GetResourceByID(InstanceID_t id) const noexcept
        {
            std::shared_lock lock(m_ResourcesMutex);
            if (auto it = m_Resources.find(id); it != m_Resources.end())
                return it->second;
            return nullptr;
        }

        void CleanupExpiredResources()
        {
            std::unique_lock lock(m_ResourcesMutex);
            std::erase_if(m_Resources, [](const auto& pair) {
                return pair.second.use_count() == 1; // Only we hold it
                });
        }

        void ClearAllResources()
        {
            std::unique_lock lock(m_ResourcesMutex);
            m_Resources.clear();
        }

        [[nodiscard]] std::size_t GetResourceCount() const noexcept
        {
            std::shared_lock lock(m_ResourcesMutex);
            return m_Resources.size();
        }

    private:
        mutable std::shared_mutex m_ResourcesMutex;
        std::unordered_map<InstanceID_t, Shared<T>> m_Resources;
    };
}