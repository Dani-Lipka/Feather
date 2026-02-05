#pragma once

#include "AssetMetadataTraits.h"

#include "Feather/Core/XXHash.h"

namespace Feather::AssetHandler
{
    enum class FontWeight : uint32_t
    {
		Unknown = 0,
        Thin = 100,
        ExtraLight = 200,
        Light = 300,
        Normal = 400,
        Medium = 500,
        SemiBold = 600,
        Bold = 700,
        ExtraBold = 800,
        Black = 900
    };

    enum class FontStyle
    {
        Unknown,
        Normal,
        Italic,
        Oblique
    };

    struct UnicodeRange
    {
        uint32_t First;
        uint32_t Last;
        std::string Name;  // Optional: "Basic Latin"
    };

    struct FontTraits
    {
        std::string FontFamily;        // e.g., "Arial", "Roboto"
        std::string FontSubfamily;     // e.g., "Bold", "Italic", "Regular"
        FontWeight Weight;             // This font's weight (e.g., Regular = 400, Bold = 700)
        FontStyle Style;               // This font's style (e.g., Normal, Italic)

        struct RawMetrics 
        {
            uint16_t UnitsPerEm;
            int16_t Ascent;
            int16_t Descent;
            int16_t LineGap;
        } RawMetrics;

        uint32_t NumGlyphs;

        std::vector<UnicodeRange> UnicodeRanges;

        uint64_t GenerateHash(const std::filesystem::path& /*path*/, uintmax_t fileSize) const noexcept
        {
            XXH3_state_t state;
            XXH3_64bits_reset(&state);

            // Hash all simple fields
            Core::XXHash3Update(&state, FontFamily);
            Core::XXHash3Update(&state, FontSubfamily);
            Core::XXHash3Update(&state, Weight);
            Core::XXHash3Update(&state, Style);
            Core::XXHash3Update(&state, RawMetrics);
            Core::XXHash3Update(&state, NumGlyphs);
            Core::XXHash3Update(&state, fileSize);

            // Hash unicode ranges
            if constexpr (std::is_trivially_copyable_v<UnicodeRange>)
            {
                // Fast path: hash entire vector in one shot
                if (!UnicodeRanges.empty())
                    XXH3_64bits_update(&state, UnicodeRanges.data(),
                        UnicodeRanges.size() * sizeof(UnicodeRange));
            }
            else
            {
                // Slow path: hash each range individually
                for (const auto& range : UnicodeRanges)
                {
                    Core::XXHash3Update(&state, range.First);
                    Core::XXHash3Update(&state, range.Last);
                    // Skip range.Name - not needed for hash (First+Last uniquely identify)
                }
            }

            return XXH3_64bits_digest(&state);
        }
    };

    static_assert(AssetMetadataTraits<FontTraits>, "FontTraits must satisfy AssetMetadataTraits concept");
}