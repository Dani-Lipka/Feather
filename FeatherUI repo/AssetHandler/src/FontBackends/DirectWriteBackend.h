#pragma once

#include "Feather/Core/BuildConfig.h"

#ifdef FEATHER_PLATFORM_WINDOWS
#include "Feather/AssetHandler/IFontBackend.h"
#include <wrl/client.h>

struct IDWriteFactory;
//struct IDWriteGdiInterop;
//struct IDWriteInMemoryFontFileLoader;
struct IDWriteFont;
struct IDWriteFontFace;
struct IDWriteFontFamily;
struct IDWriteLocalizedStrings;
//struct IDWriteFontFace5;
struct IDWriteFontFace3;

/*
IDWriteFontFace                         // Windows 7+   - Basic font face
    IDWriteFontFace1                    // Windows 8+   - GetUnicodeRanges()
        IDWriteFontFace2                // Windows 8.1+ - IsColorFont()
            IDWriteFontFace3            // Windows 10+  - GetFamilyNames(), GetWeight()
                IDWriteFontFace4        // Windows 10 1703+
                    IDWriteFontFace5    // Windows 10 1809+ - HasVariations()
*/

namespace Feather::AssetHandler
{
    class DirectWriteBackend : public IFontBackend
    {
    public:
        DirectWriteBackend();
        ~DirectWriteBackend() final;

        [[nodiscard]] Core::FResult<NativeFontHandle, AssetError> CreateFontHandle(
            std::span<const uint8_t> fileData) override;

        Core::FResult<void, AssetError> DestroyFontHandle(
            NativeFontHandle& handle) override;

        Core::FResult<std::filesystem::path, AssetError> FindSystemFontPath(
            std::string_view fontFamily,
            FontWeight weight = FontWeight::Normal,
            FontStyle style = FontStyle::Normal) override;

        Core::FResult<FontMetrics, AssetError> GetMetrics(
            NativeFontHandle handle) override;

        Core::FResult<uint32_t, AssetError> GetNumGlyphs(
            NativeFontHandle handle) override;

		Core::FResult<FontCapabilities, AssetError> GetCapabilities(
			NativeFontHandle handle) override;

        bool HasCharacter(NativeFontHandle handle, uint32_t codepoint) override;

        Core::FResult<GlyphMetrics, AssetError> GetGlyphMetrics(
            NativeFontHandle handle, uint32_t codepoint,
            float fontSize, float unitsPerEm) override;

        Core::FResult<GlyphBitmap, AssetError> GetGlyphBitmap(
            NativeFontHandle handle, uint32_t codepoint,
            float fontSize, float unitsPerEm, FontQuality quality) override;

        //Core::FResult<FontTraits, AssetError> GetFontTraits(
        //   NativeFontHandle handle) override;

        constexpr std::string_view GetBackendName() const override { return "DirectWrite"; }
        constexpr FontBackendType GetBackendType() const override { return FontBackendType::DirectWrite; }

    private:
        Core::FResult<void, AssetError> EnsureInitialized();
        void Cleanup();

        // helpers
        static Core::FResult<Microsoft::WRL::ComPtr<IDWriteFont>, AssetError>
            GetSystemFont(IDWriteFactory* factory, std::string_view fontFamily, 
                FontWeight weight, FontStyle style);

        static Core::FResult<Microsoft::WRL::ComPtr<IDWriteFont>, AssetError>
            GetFontFromFontFace(IDWriteFactory* factory, IDWriteFontFace* fontFace);

        // For System fonts
        static std::string GetFontFamilyName(IDWriteFont* font);
        static std::string GetFontSubfamilyName(IDWriteFont* font);
        // For File fonts
        static std::string GetFontFamilyNameFromFace3(IDWriteFontFace3* fontFace3);
        static std::string GetFontSubfamilyNameFromFace3(IDWriteFontFace3* fontFace3);

        static std::vector<UnicodeRange> GetUnicodeRanges(IDWriteFontFace* fontFace);

        static std::string GetLocalizedString(IDWriteLocalizedStrings* strings);

        bool m_Initialized = false;

        // DirectWrite-specific implementation details
        //::Microsoft::WRL::ComPtr<IDWriteInMemoryFontFileLoader> m_FromMemoryLoader;
        ::Microsoft::WRL::ComPtr<IDWriteFactory> m_Factory;
    };

}
#endif