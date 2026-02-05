#pragma once

#include "Feather/Core/Result.h"
#include "AssetError.h"

#include "BaseFile.h"

#include <string_view>
#include <array>
#include <algorithm>
#include <ranges>

namespace Feather::AssetHandler::Codecs
{
    class BaseCodec
    {
    public:
        virtual ~BaseCodec() = default;
    
        static Core::FResult<std::vector<uint8_t>, AssetError> ReadFile(const std::filesystem::path& path);
        /// Write file to disk
        static Core::FResult<void, AssetError> WriteFile(const std::filesystem::path& path,
            const std::vector<uint8_t>& data);

        /// Check if file exists
        static bool FileExists(const std::filesystem::path& path);

        /// Get file size without reading
        static Core::FResult<size_t, AssetError> GetFileSize(const std::filesystem::path& path);

        template <std::size_t N>
        static constexpr bool IsExtensionSupported(std::string_view ext,
            const std::array<std::string_view, N>& supportedExtensions) noexcept
        {
            auto toLower = [](char c) constexpr -> char 
            {
                return (c >= 'A' && c <= 'Z') ? c + ('a' - 'A') : c;
            };

            return std::ranges::any_of(supportedExtensions, [&](std::string_view supported) constexpr 
            {
                return ext.size() == supported.size() && std::ranges::equal(ext, supported,
                    [&](char a, char b) { return toLower(a) == toLower(b); });
            });
        }
    };
}