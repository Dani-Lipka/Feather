#pragma once

#include "SmartPointers.h"
#include "InstanceIDProvider.h"

#include <concepts>
#include <type_traits>

namespace Feather::Core
{
    template<typename T>
    concept InstaceIDDerived = requires {
        typename T::InstanceID_t;
        requires std::derived_from<T, InstanceIDProvider<T, typename T::InstanceID_t>>;
    };

    template<InstaceIDDerived T>
    class ResourceHandle
    {
    public:
        using ResourceType = T;
        using InstanceID_t = typename T::InstanceID_t;

        ResourceHandle() = default;
        explicit ResourceHandle(Weak<T> resource) : m_Resource(std::move(resource)) {}

        [[nodiscard]] Shared<T> Lock() const noexcept { return m_Resource.lock(); }
        [[nodiscard]] bool Expired() const noexcept { return m_Resource.expired(); }
        [[nodiscard]] bool Valid() const noexcept { return !Expired(); }

        void Reset() noexcept { m_Resource.reset(); }

        [[nodiscard]] InstanceID_t GetInstanceID() const noexcept
        {
            if (auto ptr = Lock())
                return ptr->GetInstanceID();
            return T::INVALID_INSTANCE_ID;
        }

        bool operator==(const ResourceHandle& other) const noexcept = default;

    private:
        Weak<T> m_Resource;
    };
}

/*
namespace Feather::Core
{
	template<typename T>
	concept AssetType = requires {
		typename T::InstanceID_t;
		requires std::derived_from<T, Core::UniqueObject<T, typename T::InstanceID_t>>;
	};

    template<UniqueObjectDerived T>
    class ResourceHandle 
	{
	public:
		using ResourceType = T;
		using ID_t = typename T::InstanceID_t;
		static constexpr IDType INVALID_ID = T::INVALID_INSTANCE_ID;

		ResourceHandle() = default;
		explicit ResourceHandle(ID_t id) : m_ID(id) {}

		[[nodiscard]] Shared<T>	Lock() const noexcept { return m_WeakRef.lock(); }
		[[nodiscard]] bool Expired() const noexcept	{ return m_WeakRef.expired(); }
		[[nodiscard]] bool IsValid() const noexcept	{ return !Expired(); }
	
		[[nodiscard]] explicit constexpr operator bool() const noexcept { return IsValid(); }

		[[nodiscard]] IDType GetInstanceID() const noexcept
		{
			if (auto ptr = Lock())
				return ptr->GetInstanceID();

			return INVALID_ID;
		}

		[[nodiscard]] constexpr bool operator==(const ResourceHandle& other) const noexcept
		{
			// Fast path: both expired
			if (Expired() && other.Expired())
				return true;

			// Compare IDs if both valid
			return GetInstanceID() == other.GetInstanceID();
		}

		[[nodiscard]] constexpr bool operator!=(const ResourceHandle& other) const noexcept { return !(*this == other); }
		[[nodiscard]] constexpr std::strong_ordering operator<=>(const ResourceHandle& other) const noexcept { return GetInstanceID() <=> other.GetInstanceID(); }

		struct Hash
		{
			[[nodiscard]] std::size_t operator()(const ResourceHandle& handle) const noexcept { return std::hash<IDType>{}(handle.GetInstanceID()); }
		};

	private:
		Weak<T> m_WeakRef;
    };

	// Type alias for convenience
	template<UniqueObjectDerived T>
	using Handle = ResourceHandle<T>;

	// C++20 concept for resource handles
	template<typename H>
	concept ResourceHandleType = requires(H h) 
	{
		typename H::ResourceType;
		typename H::IDType;
		{ h.Lock() } ->	std::convertible_to<Shared<typename H::ResourceType>>;
		{ h.IsValid() } -> std::convertible_to<bool>;
		{ h.GetInstanceID() } -> std::convertible_to<typename H::IDType>;
	};
}

// Hash specialization for std::unordered_map support
template<Feather::Core::UniqueObjectDerived T>
struct std::hash<Feather::Core::ResourceHandle<T>>
{
	[[nodiscard]] std::size_t operator()(const Feather::Core::ResourceHandle<T>& handle) const noexcept
	{
		return Feather::Core::ResourceHandle<T>::Hash(handle);
	}
};
*/