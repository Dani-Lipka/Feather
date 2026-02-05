#pragma once

#include <cstdint>
#include <filesystem>
#include <concepts>

namespace Feather::AssetHandler
{
    // Concept that all asset traits must satisfy
    template<typename T>
    concept AssetMetadataTraits = requires(const T & traits, const std::filesystem::path & path, std::uintmax_t size) {
        { traits.GenerateHash(path, size) } -> std::convertible_to<std::uint64_t>;
    };

}