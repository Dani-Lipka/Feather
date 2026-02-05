#pragma once

#include "Feather/Core/UniqueObject.h"
#include "Feather/Core/Result.h"

#include <concepts>

namespace Feather::Core
{
    // Concept for resource data types
    template<typename T>
    concept ResourceDataType = requires {
        typename T::ErrorType;
        requires std::derived_from<T, UniqueObject<T>>;
        requires std::equality_comparable<T>;
        requires std::is_move_constructible_v<T>;
        requires std::is_move_assignable_v<T>;
    }&& requires(T t) {
        { t.LoadAndDecode() } -> std::same_as<FResult<void, typename T::ErrorType>>;
        { t.IsLoaded() } -> std::convertible_to<bool>;
    };

    // Base class for all raw resource data (textures, fonts, models, etc)
    template<typename Derived>
    class ResourceData : public UniqueObject<Derived> {
    public:
        enum class SourceType : uint8_t { File, Memory, Generated };

        virtual ~ResourceData() = default;

        // Thread-safe accessors
        [[nodiscard]] SourceType GetSourceType() const noexcept {
            return m_SourceType.load(std::memory_order_acquire);
        }

        [[nodiscard]] bool IsLoaded() const noexcept {
            return m_IsLoaded.load(std::memory_order_acquire);
        }

        // Pure virtual - each resource type implements its own loading
        virtual FResult<void, typename Derived::ErrorType> LoadAndDecode() = 0;

    protected:
        explicit ResourceData(SourceType type) noexcept
            : m_SourceType(type), m_IsLoaded(false) {
        }

        // Thread-safe setters for derived classes
        void SetLoaded(bool loaded) noexcept {
            m_IsLoaded.store(loaded, std::memory_order_release);
        }

    private:
        std::atomic<SourceType> m_SourceType;
        std::atomic<bool> m_IsLoaded;
    };

    // Thread-safe shared data cache with C++23 features
    template<ResourceDataType DataType>
    class SharedDataCache {
    public:
        using DataPtr = Shared<DataType>;
        using WeakPtr = Weak<DataType>;

        SharedDataCache() = default;
        ~SharedDataCache() = default;

        // Non-copyable, movable
        SharedDataCache(const SharedDataCache&) = delete;
        SharedDataCache& operator=(const SharedDataCache&) = delete;
        SharedDataCache(SharedDataCache&&) = default;
        SharedDataCache& operator=(SharedDataCache&&) = default;

        // Get or create data - thread safe, deduplicates automatically
        template<typename... Args>
            requires std::constructible_from<DataType, Args...>
        [[nodiscard]] DataPtr GetOrCreate(Args&&... args) {
            // Create key object for lookup
            DataType key(std::forward<Args>(args)...);

            // Try to find existing data first (shared lock for read)
            {
                std::shared_lock lock(m_Mutex);
                if (auto it = m_Cache.find(key); it != m_Cache.end()) {
                    if (auto shared = it->second.lock()) {
                        return shared;
                    }
                    // Don't erase here - do it in the write lock below
                }
            }

            // Need to create new data (exclusive lock for write)
            std::unique_lock lock(m_Mutex);

            // Double-check pattern - another thread might have created it
            if (auto it = m_Cache.find(key); it != m_Cache.end()) {
                if (auto shared = it->second.lock()) {
                    return shared;
                }
                // Expired, remove it
                m_Cache.erase(it);
            }

            // Create new data using perfect forwarding
            auto data = MakeShared<DataType>(std::move(key));
            m_Cache.emplace(*data, WeakPtr(data));

            return data;
        }

        // Clean up expired entries - call periodically
        void CleanupExpired() {
            std::unique_lock lock(m_Mutex);

            // C++23 ranges to erase expired entries
            std::erase_if(m_Cache, [](const auto& pair) {
                return pair.second.expired();
                });
        }

        // Thread-safe size query
        [[nodiscard]] std::size_t Size() const {
            std::shared_lock lock(m_Mutex);
            return m_Cache.size();
        }

        // Clear all cached data
        void Clear() {
            std::unique_lock lock(m_Mutex);
            m_Cache.clear();
        }

        // Get statistics
        struct Stats {
            std::size_t TotalEntries = 0;
            std::size_t ExpiredEntries = 0;
            std::size_t ActiveEntries = 0;
        };

        [[nodiscard]] Stats GetStats() const {
            std::shared_lock lock(m_Mutex);
            Stats stats;
            stats.TotalEntries = m_Cache.size();

            for (const auto& [key, weak_ptr] : m_Cache) {
                if (weak_ptr.expired()) {
                    ++stats.ExpiredEntries;
                }
                else {
                    ++stats.ActiveEntries;
                }
            }

            return stats;
        }

    private:
        mutable std::shared_mutex m_Mutex;
        std::unordered_map<DataType, WeakPtr> m_Cache;
    };
}