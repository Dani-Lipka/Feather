#pragma once

#include <vector>
#include <cstdint>
#include <string>

#include "BaseFile.h"
#include "FontTraits.h"

#include "Feather/Core/SmartPointers.h"

namespace Feather::Rendering
{
    class FontManager;

    template<typename T>
    class FontLoaderT;
}

namespace Feather::AssetHandler
{
    namespace Codecs
    {
		class FontCodec;
    }
    
    enum class FontFormat
    {
        Unknown,
        TrueType,   // .ttf
        OpenType,   // .otf
        WOFF,       // .woff
        WOFF2,      // .woff2
        TTC,        // .ttc - TrueType Collection
        OTC         // .otc - OpenType Collection (NEW)
    };

    enum class FontBackendType : uint8_t
    {
        None = 0,           // No rasterizer(invalid something went wrong)
        DirectWrite,        // Windows only
        GDI,                // Windows only  
        FreeType,           // Cross-platform
        CoreText,           // Mac only
        STBTrueType,        // Cross-platform, minimal
        Best,               // Best-looking for the current platform
        Default = FreeType  // Always available on all platforms
    };

    enum class FontQuality
    {
        Default,
        Draft,
        Proof,
        NonAntiAliased,
        AntiAliased,
        ClearType,
        ClearTypeNatural
    };

    enum class PixelFormat : uint8_t
    {
        Grayscale,
        RGB,
        RGBA
    };

    using FontFile = BaseFile<FontFormat, FontTraits>;
    using NativeFontHandle = void*;

    // Grouped font metrics
    struct FontMetrics
    {
        float UnitsPerEm = 1000.0f;                 // Font coordinate system (typically 1000 or 2048)
        float Ascent = 0.0f;           // Font units// Above baseline (font units)
        float Descent = 0.0f;          // Font units// Below baseline (font units)  
        float LineGap = 0.0f;          // Font units// Gap between lines (font units)

        // Convert to pixels for given size
        float ToPixels(float fontUnits, float fontSize) const noexcept
        {
            return (fontUnits / UnitsPerEm) * fontSize;
        }

        float GetAscentPixels(float fontSize) const noexcept { return ToPixels(Ascent, fontSize); }
        float GetDescentPixels(float fontSize) const noexcept { return ToPixels(Descent, fontSize); }
        float GetLineGapPixels(float fontSize) const noexcept { return ToPixels(LineGap, fontSize); }
    };

    struct FontCapabilities
    {
        bool IsVariableFont = false;
        uint16_t WeightMin = 400;
        uint16_t WeightMax = 400;
        uint16_t WidthMin = 100;
        uint16_t WidthMax = 100;

        // backend specific capabilities
        bool SupportsColorGlyphs = false;
        bool SupportsKerning = false;
        bool SupportsSVGGlyphs = false;

        constexpr bool SupportsWeight(uint16_t weight) const noexcept
        {
            return weight >= WeightMin && weight <= WeightMax;
        }

        constexpr bool SupportsWeight(FontWeight weight) const noexcept
        {
            return SupportsWeight(static_cast<uint16_t>(weight));
        }

        constexpr uint16_t ClampWeight(uint16_t requested) const noexcept
        {
            return std::clamp(requested, WeightMin, WeightMax);
        }

        constexpr FontWeight ClampWeight(FontWeight requested) const noexcept
        {
            return static_cast<FontWeight>(ClampWeight(static_cast<uint16_t>(requested)));
        }
    };

    struct FontData : public Core::InstanceIDProvider<FontData>
    {
        //~FontData() 
        //{
        //    m_File.reset();
		//}

        bool IsValid() const { return !m_File->GetData().empty(); }
        bool IsBackendHandleLoaded() const { return m_Handle != nullptr; }

        bool SupportsCodepoint(uint32_t cp) const
        {
            return std::ranges::any_of(m_File->GetTraits().value().UnicodeRanges, [cp](const auto& r)
            {
                return cp >= r.First && cp <= r.Last;
            });
        }

        bool SupportsRange(uint32_t first, uint32_t last) const
        {
            return std::ranges::any_of(m_File->GetTraits().value().UnicodeRanges, [=](const auto& r)
            {
                return first >= r.First && last <= r.Last;
            });
        }

        const std::vector<UnicodeRange>& GetUnicodeRanges() const
        {
            return m_File->GetTraits().value().UnicodeRanges;
        }  

        const std::string& GetFontFamily() const { return m_FontFamily; }
        const std::string& GetFontSubfamily() const { return m_FontSubfamily; }
        FontWeight GetWeight() const { return m_Weight; }
        FontStyle GetStyle() const { return m_Style; }
        const FontMetrics& GetMetrics() const { return m_Metrics; }
		uint32_t GetNumberOfGlyphs() const { return m_NumGlyphs; }
        const std::vector<uint8_t>& GetFontFileData() const { return m_File->GetData(); }
        FontFormat GetFontFileFormat() const { return m_File->GetFormat(); }
        std::filesystem::path GetFontFilePath() const { return m_File->GetPath(); }
        FontBackendType GetBackendType() const { return m_BackendType; }
        NativeFontHandle GetNativeHandle() const { return m_Handle; };

        uint64_t GenerateHash() const noexcept
        {
            return Core::XXHash3(
                m_FontFamily,
                m_FontSubfamily,
                m_Weight,
                m_Style,
                m_Metrics,
                m_Capabilities,
                m_NumGlyphs,
                m_BackendType
            );
        }

    private:
        Core::Shared<FontFile> m_File;

		std::string m_FontFamily;
		std::string m_FontSubfamily;
        FontWeight m_Weight;
		FontStyle m_Style;

        uint32_t m_NumGlyphs = 0;
        FontMetrics m_Metrics;
		FontCapabilities m_Capabilities;
        
        FontBackendType m_BackendType;       // Which backend parsed this font
        NativeFontHandle m_Handle;      // Backend's parsed font object

        friend class Codecs::FontCodec;
        template<typename T>
        friend class Rendering::FontLoaderT;
        friend class Rendering::FontManager;
    };

    // Simple glyph bitmap - just image data
    struct GlyphBitmap
    {
        uint32_t Width = 0;
        uint32_t Height = 0;
        PixelFormat Format = PixelFormat::Grayscale;
        std::vector<uint8_t> Data;

        bool IsValid() const noexcept
        {
            const size_t expectedSize = Width * Height * GetBytesPerPixel();
            return Width > 0 && Height > 0 && Data.size() == expectedSize;
        }

        uint32_t GetBytesPerPixel() const noexcept
        {
            switch (Format)
            {
            case PixelFormat::Grayscale: return 1;
            case PixelFormat::RGB: return 3;
            case PixelFormat::RGBA: return 4;
            default: return 1;
            }
        }
    };

    // Glyph metrics (separate from bitmap)
    struct GlyphMetrics
    {
        uint32_t GlyphIndex = 0;
        uint32_t Codepoint = 0;
        float Width = 0.0f;            // In pixels
        float Height = 0.0f;           // In pixels
        float Advance = 0.0f;     // In pixels
        float BearingX = 0.0f;         // In pixels
        float BearingY = 0.0f;         // In pixels
    };
}