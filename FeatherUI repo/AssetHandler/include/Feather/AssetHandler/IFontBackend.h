#pragma once

#include "AssetError.h"
#include "Feather/Core/Result.h"
#include "Feather/Core/SmartPointers.h"

#include "FontData.h"

#include <span>
#include <string>

namespace Feather::AssetHandler
{
    // Abstract interface for all glyph rasterizers
    // No FILE I/O
    class IFontBackend
    {
    public:
        virtual ~IFontBackend() = default;

        [[nodiscard]] virtual Core::FResult<NativeFontHandle, AssetError> CreateFontHandle(
            std::span<const uint8_t> fileData) = 0;

        virtual Core::FResult<void, AssetError> DestroyFontHandle(
            NativeFontHandle& handle) = 0;

        // Create from system font name (platform-specific)
        virtual Core::FResult<std::filesystem::path, AssetError> FindSystemFontPath(
            std::string_view fontFamily,
            FontWeight weight = FontWeight::Normal,
            FontStyle style = FontStyle::Normal) = 0;

        virtual Core::FResult<FontMetrics, AssetError> GetMetrics(
            NativeFontHandle handle) = 0;

        virtual Core::FResult<uint32_t, AssetError> GetNumGlyphs(
            NativeFontHandle handle) = 0;

        virtual Core::FResult<FontCapabilities, AssetError> GetCapabilities(
            NativeFontHandle handle) = 0;

		virtual bool HasCharacter(NativeFontHandle handle, uint32_t codepoint) = 0;

        virtual Core::FResult<GlyphMetrics, AssetError> GetGlyphMetrics(
            NativeFontHandle handle, uint32_t codepoint,
            float fontSize, float unitsPerEm) = 0;

        virtual Core::FResult<GlyphBitmap, AssetError> GetGlyphBitmap(
            NativeFontHandle handle, uint32_t codepoint, 
            float fontSize, float unitsPerEm, FontQuality quality) = 0;

        virtual std::string_view GetBackendName() const = 0;
        virtual FontBackendType GetBackendType() const = 0;
    };

    Core::FResult<Core::Unique<IFontBackend>, AssetError> CreateFontBackend(
        FontBackendType type = FontBackendType::Best);
    FontBackendType ResolveFontBackend(FontBackendType requested) noexcept;
}