#pragma once

#include <queue>
#include <atomic>
#include <mutex>
#include <stdexcept>
#include <limits>
#include <utility>

namespace Feather::Core 
{
    template<typename IndexType = uint16_t, typename GenType = uint16_t>
    struct InstanceID
    {
        IndexType Index = INVALID_INDEX;
        GenType Generation = 0;

        static constexpr IndexType INVALID_INDEX = std::numeric_limits<IndexType>::max();
        // I hate msvc
        static const InstanceID INVALID_INSTANCE_ID;

        constexpr InstanceID()
            : Index(INVALID_INDEX), Generation(0)
        {}

        constexpr InstanceID(IndexType idx, GenType gen)
            : Index(idx), Generation(gen)
        {}

        bool operator==(const InstanceID&) const = default;
        auto operator<=>(const InstanceID&) const = default;

        bool IsValid() const { return Index != INVALID_INDEX; }
    };

    // I hate msvc
    template<typename IndexType, typename GenType>
    constexpr InstanceID<IndexType, GenType> InstanceID<IndexType, GenType>::INVALID_INSTANCE_ID{ InstanceID<IndexType, GenType>::INVALID_INDEX, 0 };

    template<typename Derived, typename IndexType = uint16_t, typename GenType = uint16_t>
    class InstanceIDProvider 
    {
    public:
        // ========================================================================
        // GENERATIONAL ID (Index + Generation to prevent ABA)
        // ========================================================================
        using InstanceID_t = InstanceID<IndexType, GenType>;

		static inline constexpr IndexType INVALID_INDEX = InstanceID_t::INVALID_INDEX;
        static inline constexpr GenType MAX_GENERATION = std::numeric_limits<GenType>::max();
        static inline constexpr InstanceID_t INVALID_INSTANCE_ID{ INVALID_INDEX, 0 };

    protected:
        InstanceIDProvider() : m_InstanceID(AllocateInstanceID()) 
        {
            IncrementRefCount(m_InstanceID);
        }

        virtual ~InstanceIDProvider()
        {
            DecrementRefCount(m_InstanceID);
        }

    public:
        InstanceIDProvider(const InstanceIDProvider& other)
            : m_InstanceID(other.m_InstanceID)
        {
            IncrementRefCount(m_InstanceID);
        }

        InstanceIDProvider& operator=(const InstanceIDProvider& other)
        {
            if (this != &other)
            {
                // Release old ID
                DecrementRefCount(m_InstanceID);
                // Acquire new ID
                m_InstanceID = other.m_InstanceID;
                IncrementRefCount(m_InstanceID);
            }
            return *this;
        }

        InstanceIDProvider(InstanceIDProvider&& other) noexcept
            : m_InstanceID(std::exchange(other.m_InstanceID, INVALID_INSTANCE_ID)) {}

        InstanceIDProvider& operator=(InstanceIDProvider&& other) noexcept
        {
            if (this != &other) 
            {
                DecrementRefCount(m_InstanceID);
                m_InstanceID = std::exchange(other.m_InstanceID, INVALID_INSTANCE_ID);
            }
            return *this;
        }

    public:
        InstanceID_t GetInstanceID() const { return m_InstanceID; }
        bool IsValidInstanceID() const { return m_InstanceID.IsValid(); }

        void RevalidateInstanceID()
        {
            if (m_InstanceID.IsValid())
                throw std::runtime_error("Attempted to revalidate a still-valid InstanceIDProvider!");

            m_InstanceID = AllocateInstanceID();
            IncrementRefCount(m_InstanceID);
        }

        void InvalidateInstanceID()
        {
            if (m_InstanceID.IsValid())
            {
                DecrementRefCount(m_InstanceID);
                m_InstanceID = INVALID_INSTANCE_ID;
            }
        }

        struct Slot
        {
            GenType Generation = 0;
            std::atomic<uint32_t> RefCount{ 0 };
            bool InUse = false;

            // std::atomic is not copyable, so we must define these explicitly
            Slot() = default;

            Slot(const Slot& other) noexcept
                : Generation(other.Generation)
                , RefCount(other.RefCount.load(std::memory_order_relaxed))
                , InUse(other.InUse)
            {
            }

            Slot& operator=(const Slot& other) noexcept
            {
                if (this != &other) {
                    Generation = other.Generation;
                    RefCount.store(other.RefCount.load(std::memory_order_relaxed),
                        std::memory_order_relaxed);
                    InUse = other.InUse;
                }
                return *this;
            }

            Slot(Slot&& other) noexcept
                : Generation(other.Generation)
                , RefCount(other.RefCount.load(std::memory_order_relaxed))
                , InUse(other.InUse)
            {
            }

            Slot& operator=(Slot&& other) noexcept
            {
                if (this != &other) {
                    Generation = other.Generation;
                    RefCount.store(other.RefCount.load(std::memory_order_relaxed),
                        std::memory_order_relaxed);
                    InUse = other.InUse;
                }
                return *this;
            }
        };

    private:
        static void IncrementRefCount(InstanceID_t id)
        {
            if (!id.IsValid())
                return;

            // Fast path: atomic increment without lock
            // We can safely access the slot because it's guaranteed to exist
            // (we only call this when we already have a valid ID)
            std::scoped_lock lock(s_Mutex);

            if (id.Index >= static_cast<IndexType>(s_Slots.size()))
                throw std::runtime_error("Invalid instance ID index during ref increment!");

            auto& slot = s_Slots[id.Index];

            // Validate generation matches
            if (slot.Generation != id.Generation)
                throw std::runtime_error("Instance ID generation mismatch during ref increment!");

            if (!slot.InUse)
                throw std::runtime_error("Attempting to increment refcount on freed slot!");

            slot.RefCount.fetch_add(1, std::memory_order_relaxed);
        }

        static void DecrementRefCount(InstanceID_t id)
        {
            if (!id.IsValid())
                return;

            std::scoped_lock lock(s_Mutex);

            if (id.Index >= static_cast<IndexType>(s_Slots.size()))
                throw std::runtime_error("Invalid instance ID index during ref decrement!");

            auto& slot = s_Slots[id.Index];

            // Validate generation matches
            if (slot.Generation != id.Generation)
                throw std::runtime_error("Instance ID generation mismatch during ref decrement!");

            if (!slot.InUse)
                throw std::runtime_error("Attempting to decrement refcount on freed slot!");

            uint32_t oldCount = slot.RefCount.fetch_sub(1, std::memory_order_acq_rel);

            if (oldCount == 0)
                throw std::runtime_error("RefCount underflow detected!");

            // Last reference - actually free the slot
            if (oldCount == 1)
            {
                slot.InUse = false;

                // Check if slot has reached tombstone (exhausted)
                if (slot.Generation >= MAX_GENERATION)
                {
                    // Slot is retired permanently - don't add to freelist
                    return;
                }

                // Slot can be reused - add to freelist
                s_FreeIndices.push(id.Index);
            }
        }

        static InstanceID_t AllocateInstanceID()
        {
            std::scoped_lock lock(s_Mutex);

            // Try to reuse a freed slot
            while (!s_FreeIndices.empty())
            {
                IndexType index = s_FreeIndices.front();
                s_FreeIndices.pop();

                auto& slot = s_Slots[index];

                // Check if slot has reached tombstone (exhausted)
                if (slot.Generation >= MAX_GENERATION)
                {
                    // Slot is retired - skip it and try next
                    continue;
                }

                // Slot is reusable - increment generation
                slot.Generation++;
                slot.InUse = true;
                slot.RefCount.store(0, std::memory_order_relaxed);

                return InstanceID_t{ index, slot.Generation };
            }

            // No reusable slots - allocate new one
            IndexType index = static_cast<IndexType>(s_Slots.size());

            if (index >= INVALID_INDEX)
                throw std::runtime_error("InstanceIDProvider overflow: No more instance IDs available!");

            s_Slots.emplace_back();  // Construct in-place, no copy
            auto& slot = s_Slots.back();
            slot.Generation = 0;
            slot.RefCount.store(0, std::memory_order_relaxed);
            slot.InUse = true;

            return InstanceID_t{ index, 0 };
        }

        InstanceID_t m_InstanceID = INVALID_INSTANCE_ID;

        // Per-type static storage (each Derived type has its own)
        inline static std::vector<Slot> s_Slots;
        inline static std::queue<IndexType> s_FreeIndices;
        inline static std::mutex s_Mutex;
    };
}

namespace std
{
    template<typename IndexType, typename GenType>
    struct hash<Feather::Core::InstanceID<IndexType, GenType>>
    {
        size_t operator()(const Feather::Core::InstanceID<IndexType, GenType>& id) const noexcept
        {
            size_t h1 = std::hash<IndexType>{}(id.Index);
            size_t h2 = std::hash<GenType>{}(id.Generation);
            return h1 ^ (h2 << 1);
        }
    };
}

/*
#define FEATHER_UNIQUE(TypeName) \
    public ::Feather::Core::UniqueObject<TypeName>

#define FEATHER_UNIQUE_T(TypeName, IDType) \
    public ::Feather::Core::UniqueObject<TypeName, IDType>

#define FEATHER_UNIQUE_CLASS(TypeName) \
    class TypeName : FEATHER_UNIQUE(TypeName)

#define FEATHER_UNIQUE_CLASS_T(TypeName, IDType) \
    class TypeName : FEATHER_UNIQUE_T(TypeName, IDType)
*/