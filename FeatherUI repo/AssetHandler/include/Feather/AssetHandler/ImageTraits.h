#pragma once

#include "AssetMetadataTraits.h"

namespace Feather::AssetHandler
{
    struct ImageTraits
    {
        uint32_t Width = 0;
        uint32_t Height = 0;
        uint8_t Channels = 0;

        uint64_t GenerateHash(const std::filesystem::path& /*path*/, std::uintmax_t fileSize) const
        {
            // Combine file size with image dimensions for hash
            std::uint64_t hash = fileSize;
            hash ^= static_cast<std::uint64_t>(Width) << 16;
            hash ^= static_cast<std::uint64_t>(Height) << 32;
            hash ^= static_cast<std::uint64_t>(Channels) << 48;
            return hash;
        }
    };

    static_assert(AssetMetadataTraits<ImageTraits>, "ImageTraits must satisfy AssetMetadataTraits concept");
}