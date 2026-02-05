// Core/include/Feather/Core/Hash.h
#pragma once

#define XXH_INLINE_ALL
#include <xxhash/xxhash.h>

#include <concepts>
#include <string>
#include <string_view>
#include <type_traits>
#include <span>

namespace Feather::Core
{
    // ========================================================================
    // Concepts
    // ========================================================================

    template<typename T>
    concept TriviallyCopyable = std::is_trivially_copyable_v<T>;

    template<typename T>
    concept StringLike = std::same_as<std::remove_cvref_t<T>, std::string> ||
        std::same_as<std::remove_cvref_t<T>, std::string_view>;

    template<typename T>
    concept XXHashable = TriviallyCopyable<T> || StringLike<T>;

    // ========================================================================
    // XXHash3 Implementation
    // ========================================================================

    inline void XXHash3Update(XXH3_state_t* state, const XXHashable auto& value) noexcept
    {
        using T = std::remove_cvref_t<decltype(value)>;

        if constexpr (StringLike<T>)
        {
            if (!value.empty())
                XXH3_64bits_update(state, value.data(), value.size());
        }
        else // TriviallyCopyable
        {
            XXH3_64bits_update(state, &value, sizeof(T));
        }
    }

    template<XXHashable... Args>
    [[nodiscard]] inline uint64_t XXHash3(const Args&... args) noexcept
    {
        XXH3_state_t state;
        XXH3_64bits_reset(&state);

        // Fold expression - expands at compile time
        (XXHash3Update(&state, args), ...);

        return XXH3_64bits_digest(&state);
    }

    // ========================================================================
    // Convenience: Hash raw bytes
    // ========================================================================

    [[nodiscard]] inline uint64_t XXHash3Bytes(const void* data, size_t size) noexcept
    {
        return XXH3_64bits(data, size);
    }

    [[nodiscard]] inline uint64_t XXHash3Bytes(std::span<const uint8_t> data) noexcept
    {
        return XXH3_64bits(data.data(), data.size());
    }
}