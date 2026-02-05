#include "DirectWriteBackend.h"

#ifdef FEATHER_PLATFORM_WINDOWS
#include "Feather/Core/Logger.h"

#include <dwrite_3.h>
#include <dwrite.h>
#include <d2d1.h> 

#include <comdef.h>
#include <wrl/client.h>

#pragma comment(lib, "dwrite.lib")

#undef min
#undef max

using namespace Feather::Core;
using namespace Feather::AssetHandler;

using Microsoft::WRL::ComPtr;

static std::wstring Utf8ToWide(std::string_view s)
{
    if (s.empty()) return {};
    int wideSize = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (wideSize == 0) return {};
    std::wstring out(wideSize, L'\0');
    int written = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), wideSize);
    if (written != wideSize) out.resize(written);
    return out;
}

static std::string WideToUtf8(std::wstring_view w)
{
    if (w.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (size == 0) return {};
    std::string out(size, '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), size, nullptr, nullptr);
    if (written != size) out.resize(written); // Ensure correct size
    return out;
}

static std::string HRESToStr(HRESULT hr)
{
    _com_error err(hr);
#ifdef UNICODE
    const wchar_t* wmsg = err.ErrorMessage();
    std::wstring_view wv{ wmsg ? wmsg : L"Unknown error" };
    return std::format("{} (0x{:08X})", WideToUtf8(wv), static_cast<unsigned int>(hr));
#else
    const char* msg = err.ErrorMessage();
    std::string_view sv{ msg ? msg : "Unknown error" };
    return std::format("{} (0x{:08X})", sv, static_cast<unsigned int>(hr));
#endif
}

static std::string GetUnicodeBlockName(uint32_t codepoint)
{
    // Common blocks
    if (codepoint >= 0x0020 && codepoint <= 0x007F) return "Basic Latin";
    if (codepoint >= 0x0080 && codepoint <= 0x00FF) return "Latin-1 Supplement";
    if (codepoint >= 0x0100 && codepoint <= 0x017F) return "Latin Extended-A";
    if (codepoint >= 0x0370 && codepoint <= 0x03FF) return "Greek and Coptic";
    if (codepoint >= 0x0400 && codepoint <= 0x04FF) return "Cyrillic";
    if (codepoint >= 0x0600 && codepoint <= 0x06FF) return "Arabic";
    if (codepoint >= 0x4E00 && codepoint <= 0x9FFF) return "CJK Unified Ideographs";
    if (codepoint >= 0x1F300 && codepoint <= 0x1F9FF) return "Emoji";

    return "Unknown";
}

static constexpr DWRITE_FONT_WEIGHT ToDWriteWeight(FontWeight weight) 
{
    return static_cast<DWRITE_FONT_WEIGHT>(static_cast<uint16_t>(weight));
}

/// Convert FontStyle enum to DWRITE_FONT_STYLE
static constexpr DWRITE_FONT_STYLE ToDWriteStyle(FontStyle style) 
{
    switch (style) 
    {
    case FontStyle::Normal:  return DWRITE_FONT_STYLE_NORMAL;
    case FontStyle::Italic:  return DWRITE_FONT_STYLE_ITALIC;
    case FontStyle::Oblique: return DWRITE_FONT_STYLE_OBLIQUE;
    default:                 return DWRITE_FONT_STYLE_NORMAL;
    }
}

static constexpr FontWeight FromDWriteWeight(DWRITE_FONT_WEIGHT weight) 
{
    return static_cast<FontWeight>(static_cast<uint16_t>(weight));
}

/// Convert DWRITE_FONT_STYLE to FontStyle enum
static constexpr FontStyle FromDWriteStyle(DWRITE_FONT_STYLE style) 
{
    switch (style) 
    {
    case DWRITE_FONT_STYLE_NORMAL:  return FontStyle::Normal;
    case DWRITE_FONT_STYLE_ITALIC:  return FontStyle::Italic;
    case DWRITE_FONT_STYLE_OBLIQUE: return FontStyle::Oblique;
    default:                        return FontStyle::Normal;
    }
}

DirectWriteBackend::DirectWriteBackend() = default;

DirectWriteBackend::~DirectWriteBackend()
{
    Cleanup();
}

FResult<void, AssetError> DirectWriteBackend::EnsureInitialized()
{
    if (m_Initialized)
        return {}; // Already initialized

    ComPtr<IDWriteFactory> factory;
    HRESULT hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
        reinterpret_cast<IUnknown**>(factory.GetAddressOf()));

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFactory, HRESToStr(hr));

    ComPtr<IDWriteFactory5> factory5;
    hr = factory.As(&factory5);

    if (FAILED(hr) || !factory5)
        return LogAndReturnError("{}: {}", AssetError::DW_NoFactory5, HRESToStr(hr));

    /*
    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    hr = factory5->CreateInMemoryFontFileLoader(&loader);
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFontFileLoader, HRESToStr(hr));

    hr = factory->RegisterFontFileLoader(loader.Get());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_RegisterFontFileLoader, HRESToStr(hr));

    //m_FromMemoryLoader = std::move(loader);
    */

    m_Factory = std::move(factory);
    m_Initialized = true;

    FEATHER_LOG_TRACE("DirectWriteBackend Initialized!");
    return {};
}

void DirectWriteBackend::Cleanup()
{
    /*
    if (m_FromMemoryLoader && m_Factory)
    {
        if (auto hr = m_Factory->UnregisterFontFileLoader(m_FromMemoryLoader.Get()); FAILED(hr))
            return FEATHER_LOG_WARN("{}: {}", EnumToString(AssetError::DW_UnregisterFontFileLoader), HRESToStr(hr));
    }

    m_FromMemoryLoader.Reset();
    */
    m_Factory.Reset();

    FEATHER_LOG_TRACE("DirectWriteBackend Shutdown");
}

FResult<NativeFontHandle, AssetError> DirectWriteBackend::CreateFontHandle(std::span<const uint8_t> fileData)
{
    auto initResult = EnsureInitialized();
    if (!initResult)
        return std::unexpected(initResult.error());

    if (fileData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    ComPtr<IDWriteInMemoryFontFileLoader> loader;
    ComPtr<IDWriteFactory5> factory5;
    HRESULT hr = m_Factory.As(&factory5);

    if (FAILED(hr) || !factory5)
        return LogAndReturnError("{}: {}", AssetError::DW_NoFactory5, HRESToStr(hr));

    hr = factory5->CreateInMemoryFontFileLoader(&loader);
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFontFileLoader, HRESToStr(hr));

    hr = m_Factory->RegisterFontFileLoader(loader.Get());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_RegisterFontFileLoader, HRESToStr(hr));

    ComPtr<IDWriteFontFile> fontFile;

    hr = loader->CreateInMemoryFontFileReference(m_Factory.Get(),
        fileData.data(), static_cast<UINT32>(fileData.size()), nullptr, &fontFile);

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFontFileReference, HRESToStr(hr));

    BOOL isSupportedFontType = FALSE;
    DWRITE_FONT_FILE_TYPE fontFileType = DWRITE_FONT_FILE_TYPE_UNKNOWN;
    DWRITE_FONT_FACE_TYPE fontFaceType = DWRITE_FONT_FACE_TYPE_UNKNOWN;
    UINT32 numberOfFaces = 0;

    hr = fontFile->Analyze(&isSupportedFontType, &fontFileType, &fontFaceType, &numberOfFaces);
    
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_AnalyzeFont, HRESToStr(hr));

    if (!isSupportedFontType)
        return LogAndReturnError(AssetError::DW_UnsupportedFontFileType);

    // Log font type info
    FEATHER_LOG_TRACE("Font file type: {}, face type: {}, faces: {}", 
        EnumToString(fontFileType), EnumToString(fontFaceType), numberOfFaces);

    ComPtr<IDWriteFontFace> fontFace;
    IDWriteFontFile* fontFileArray[] = { fontFile.Get() };

    // TODO:
    // Handle Font Collections (.ttc, .otc)
    // Face index (0 for first, 1 for second, etc.) 
    hr = m_Factory->CreateFontFace(fontFaceType, 1, fontFileArray,
        0, DWRITE_FONT_SIMULATIONS_NONE, fontFace.GetAddressOf());

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFontFace, HRESToStr(hr));

	fontFile.Reset(); // Release font file reference

    if (loader && m_Factory)
    {
        if (hr = m_Factory->UnregisterFontFileLoader(loader.Get()); FAILED(hr))
            FEATHER_LOG_WARN("{}: {}", EnumToString(AssetError::DW_UnregisterFontFileLoader), HRESToStr(hr));
    }

    return static_cast<NativeFontHandle>(fontFace.Detach());
}

FResult<void, AssetError> DirectWriteBackend::DestroyFontHandle(
    NativeFontHandle& handle)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);\

    try
    {
        auto face_ref_count = fontFace->Release();
		FEATHER_LOG_DEBUG("Released DirectWrite FontFace, remaining ref count: {}", face_ref_count);
    }
    catch (...)
    {
        return LogAndReturnError(AssetError::DW_ReleaseFontFace);
    }

    handle = nullptr;
    return {};
}

FResult<std::filesystem::path, AssetError> DirectWriteBackend::FindSystemFontPath(
    std::string_view fontFamily, FontWeight weight, FontStyle style)
{
    auto initResult = EnsureInitialized();
    if (!initResult)
        return std::unexpected(initResult.error());

    auto fontResult = GetSystemFont(m_Factory.Get(), fontFamily, weight, style);
    if (!fontResult)
        return std::unexpected(fontResult.error());

    auto* font = fontResult->Get();

    ComPtr<IDWriteFontFace> fontFace;
    HRESULT hr = font->CreateFontFace(fontFace.GetAddressOf());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateFontFace, HRESToStr(hr));

    UINT32 numberOfFiles = 0;
    hr = fontFace->GetFiles(&numberOfFiles, nullptr);
    if (FAILED(hr) || numberOfFiles == 0)
        return LogAndReturnError("{}: {}", AssetError::DW_GetFontFileCount, HRESToStr(hr));

    std::vector<IDWriteFontFile*> fontFiles(numberOfFiles);
    hr = fontFace->GetFiles(&numberOfFiles, fontFiles.data());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFontFiles, HRESToStr(hr));

    const void* fontFileReferenceKey = nullptr;
    UINT32 fontFileReferenceKeySize = 0;
    ComPtr<IDWriteFontFileLoader> fontFileLoader;

    hr = fontFiles[0]->GetReferenceKey(&fontFileReferenceKey, &fontFileReferenceKeySize);
    if (SUCCEEDED(hr))
        hr = fontFiles[0]->GetLoader(fontFileLoader.GetAddressOf());

    for (auto* file : fontFiles)
        file->Release();

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFontFileReference, HRESToStr(hr));

    ComPtr<IDWriteLocalFontFileLoader> localLoader;
    hr = fontFileLoader.As(&localLoader);
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_FontNotLocal, HRESToStr(hr));

    UINT32 filePathLength = 0;
    hr = localLoader->GetFilePathLengthFromKey(fontFileReferenceKey, fontFileReferenceKeySize, &filePathLength);
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFilePathLength, HRESToStr(hr));

    std::wstring widePath(filePathLength, L'\0');
    hr = localLoader->GetFilePathFromKey(fontFileReferenceKey, fontFileReferenceKeySize, widePath.data(), filePathLength + 1);
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFilePath, HRESToStr(hr));

    auto path = WideToUtf8(widePath);

    FEATHER_LOG_TRACE("Found system font '{}' at: {}", fontFamily, path);

    return path;
}

FResult<FontMetrics, AssetError> DirectWriteBackend::GetMetrics(NativeFontHandle handle)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    DWRITE_FONT_METRICS dwMetrics;
    fontFace->GetMetrics(&dwMetrics);

    FontMetrics metrics {
        .UnitsPerEm = static_cast<float>(dwMetrics.designUnitsPerEm),
        .Ascent = static_cast<float>(dwMetrics.ascent),
        .Descent = static_cast<float>(dwMetrics.descent),
        .LineGap = static_cast<float>(dwMetrics.lineGap)
		// Might add these later if they are needed & consistent across backends
        /*
        .CapHeight = static_cast<float>(dwMetrics.capHeight),
        .XHeight = static_cast<float>(dwMetrics.xHeight),
        .UnderlinePosition = static_cast<float>(dwMetrics.underlinePosition),
        .UnderlineThickness = static_cast<float>(dwMetrics.underlineThickness),
        .StrikethroughPosition = static_cast<float>(dwMetrics.strikethroughPosition),
        .StrikethroughThickness = static_cast<float>(dwMetrics.strikethroughThickness),
        */
    };

    return metrics;
}

FResult<FontCapabilities, AssetError> DirectWriteBackend::GetCapabilities(
    NativeFontHandle handle)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

	auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    FontCapabilities caps;

    //Variable Font Support(Windows 10 + )
    ComPtr<IDWriteFontFace5> fontFace5;
    if (SUCCEEDED(fontFace->QueryInterface(__uuidof(IDWriteFontFace5), &fontFace5)))
    {
        if (fontFace5->HasVariations())
        {
            caps.IsVariableFont = true;
            ComPtr<IDWriteFontResource> fontResource;
            if (SUCCEEDED(fontFace5->GetFontResource(fontResource.GetAddressOf())))
            {
                UINT32 axisCount = fontResource->GetFontAxisCount();
                std::vector<DWRITE_FONT_AXIS_RANGE> axisRanges(axisCount);
                if (SUCCEEDED(fontResource->GetFontAxisRanges(axisRanges.data(), axisCount)))
                {
                    for (const auto& range : axisRanges)
                    {
                        if (range.axisTag == DWRITE_FONT_AXIS_TAG_WEIGHT)
                        {
                            caps.WeightMin = static_cast<uint16_t>(range.minValue);
                            caps.WeightMax = static_cast<uint16_t>(range.maxValue);
                        }
                        else if (range.axisTag == DWRITE_FONT_AXIS_TAG_WIDTH)
                        {
                            caps.WidthMin = static_cast<uint16_t>(range.minValue);
                            caps.WidthMax = static_cast<uint16_t>(range.maxValue);
                        }
                    }
                }
            }
        }
    }

    if (!caps.IsVariableFont)
    {
        ComPtr<IDWriteFontFace3> fontFace3;
        if (SUCCEEDED(fontFace->QueryInterface(__uuidof(IDWriteFontFace3), &fontFace3)))
        {
            uint16_t weight = static_cast<uint16_t>(fontFace3->GetWeight());
            caps.WeightMin = weight;
            caps.WeightMax = weight;
            // Width stays 100 for non-variable fonts
        }
    }

    // Kerning(Windows 8 + )
    ComPtr<IDWriteFontFace1> fontFace1;
    if (SUCCEEDED(fontFace->QueryInterface(__uuidof(IDWriteFontFace1), &fontFace1)))
        caps.SupportsKerning = fontFace1->HasKerningPairs();

    // Color Glyphs (Windows 8.1+)
    ComPtr<IDWriteFontFace2> fontFace2;
    if (SUCCEEDED(fontFace->QueryInterface(__uuidof(IDWriteFontFace2), &fontFace2)))
        caps.SupportsColorGlyphs = fontFace2->IsColorFont();

    // SVG glyphs
    if (fontFace->GetType() == DWRITE_FONT_FACE_TYPE_OPENTYPE_COLLECTION ||
        fontFace->GetType() == DWRITE_FONT_FACE_TYPE_TRUETYPE)
    {
        // Check for SVG table
        const void* tableData = nullptr;
        UINT32 tableSize = 0;
        void* tableContext = nullptr;
        BOOL exists = FALSE;

        if (SUCCEEDED(fontFace->TryGetFontTable(
            DWRITE_MAKE_OPENTYPE_TAG('S', 'V', 'G', ' '),
            &tableData, &tableSize, &tableContext, &exists)))
        {
            caps.SupportsSVGGlyphs = exists;

            if (tableContext)
                fontFace->ReleaseFontTable(tableContext);
        }
    }

    return caps;
}

FResult<uint32_t, AssetError> DirectWriteBackend::GetNumGlyphs(NativeFontHandle handle)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);
    return fontFace->GetGlyphCount();
}

bool DirectWriteBackend::HasCharacter(NativeFontHandle handle, uint32_t codepoint)
{
    if (!handle)
        return false;

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    // Get glyph index for codepoint
    UINT16 glyphIndex = 0;
    HRESULT hr = fontFace->GetGlyphIndices(&codepoint, 1, &glyphIndex);

    if (FAILED(hr))
        return false;

    // Glyph index 0 means "missing glyph" (.notdef)
    // Any other index means the character is supported
    return glyphIndex != 0;
}

FResult<GlyphMetrics, AssetError> DirectWriteBackend::GetGlyphMetrics(NativeFontHandle handle, 
    uint32_t codepoint, float fontSize, float unitsPerEm)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    // Convert codepoint to glyph index
    UINT16 glyphIndex = 0;
    HRESULT hr = fontFace->GetGlyphIndices(&codepoint, 1, &glyphIndex);

    if (FAILED(hr) || glyphIndex == UINT16_MAX)
        return LogAndReturnError("{}: U+{:04X} {}", AssetError::DW_GlyphIndexNotFound,
            codepoint, HRESToStr(hr));

    // Get design metrics
    DWRITE_GLYPH_METRICS dwMetrics;
    hr = fontFace->GetDesignGlyphMetrics(&glyphIndex, 1, &dwMetrics);

    if (FAILED(hr))
        return LogAndReturnError("{} for index {} {}", AssetError::DW_GetDesignGlyphMetrics, 
            glyphIndex, HRESToStr(hr));
    
    // Scale from design units to pixels
    float scale = fontSize / unitsPerEm;

    GlyphMetrics metrics {
        .GlyphIndex = glyphIndex,
		.Codepoint = codepoint,
        .Width = static_cast<float>(dwMetrics.advanceWidth) * scale,
        .Height = static_cast<float>(dwMetrics.advanceHeight) * scale,
        .Advance = static_cast<float>(dwMetrics.advanceWidth) * scale,
        .BearingX = static_cast<float>(dwMetrics.leftSideBearing) * scale,
        .BearingY = static_cast<float>(dwMetrics.topSideBearing) * scale,
    };

    return metrics;
}

FResult<GlyphBitmap, AssetError> DirectWriteBackend::GetGlyphBitmap(
    NativeFontHandle handle, uint32_t codepoint,
    float fontSize, float unitsPerEm, FontQuality /*quality*/)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    UINT16 glyphIndex = 0;
    HRESULT hr = fontFace->GetGlyphIndices(&codepoint, 1, &glyphIndex);

    if (FAILED(hr) || glyphIndex == UINT16_MAX)
        return LogAndReturnError("{}: U+{:04X} {}", AssetError::DW_GlyphIndexNotFound,
            codepoint, HRESToStr(hr));

    DWRITE_GLYPH_METRICS dwMetrics;
    hr = fontFace->GetDesignGlyphMetrics(&glyphIndex, 1, &dwMetrics);

    if (FAILED(hr))
        return LogAndReturnError("{} for index {} {}", AssetError::DW_GetDesignGlyphMetrics,
            glyphIndex, HRESToStr(hr));

    float scale = fontSize / unitsPerEm;
    float glyphAdvance = dwMetrics.advanceWidth * scale;

    DWRITE_GLYPH_RUN glyphRun {
        .fontFace = fontFace,
        .fontEmSize = fontSize,
        .glyphCount = 1,
        .glyphIndices = &glyphIndex,
        .glyphAdvances = &glyphAdvance,
        .glyphOffsets = nullptr,
        .isSideways = FALSE,
        .bidiLevel = 0
    };

    ComPtr<IDWriteGlyphRunAnalysis> glyphAnalysis;
    hr = m_Factory->CreateGlyphRunAnalysis(&glyphRun, 1.0f, nullptr,
        DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC,
        DWRITE_MEASURING_MODE_NATURAL, 0.0f, 0.0f, &glyphAnalysis);

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateGlyphRunAnalysis, HRESToStr(hr));

    RECT textureBounds;
    hr = glyphAnalysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &textureBounds);

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetAlphaTextureBounds, HRESToStr(hr));

    //FEATHER_LOG_TRACE("Texture bounds: left={}, top={}, right={}, bottom={}",
    //    textureBounds.left, textureBounds.top, textureBounds.right, textureBounds.bottom);

    int bitmapWidth = textureBounds.right - textureBounds.left;
    int bitmapHeight = textureBounds.bottom - textureBounds.top;

    if (bitmapWidth <= 0 || bitmapHeight <= 0)
    {
        FEATHER_LOG_INFO("Empty glyph for codepoint: U+{:04X}", codepoint);
        return GlyphBitmap{ .Width = 0, .Height = 0, .Format = PixelFormat::RGB };
    }

    uint64_t pixelCount = uint64_t(bitmapWidth) * uint64_t(bitmapHeight);
    if (pixelCount > (uint64_t(std::numeric_limits<size_t>::max()) / 3))
        return LogAndReturnError(AssetError::InvalidData, "Glyph bitmap too large");

    std::vector<uint8_t> buffer(bitmapWidth * bitmapHeight * 3);

    hr = glyphAnalysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &textureBounds,
        buffer.data(), static_cast<UINT32>(buffer.size()));

    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_CreateAlphaTexture, HRESToStr(hr));

    // Create bitmap result with RGB format
    GlyphBitmap bitmap {
        .Width = static_cast<uint32_t>(bitmapWidth),
        .Height = static_cast<uint32_t>(bitmapHeight),
        .Format = PixelFormat::RGB,
        .Data = std::move(buffer),
    };

    FEATHER_LOG_TRACE("Rasterized ClearType glyph: {}x{} (RGB)", bitmap.Width, bitmap.Height);

    return bitmap;
}

std::string DirectWriteBackend::GetLocalizedString(IDWriteLocalizedStrings* strings)
{
    if (!strings) return "";

    UINT32 index = 0;
    BOOL exists = FALSE;

    // Try to get English (US) string
    HRESULT hr = strings->FindLocaleName(L"en-us", &index, &exists);
    if (FAILED(hr) || !exists) 
    {
        // Fall back to first string
        index = 0;
    }

    UINT32 length = 0;
    hr = strings->GetStringLength(index, &length);
    if (FAILED(hr) || length == 0) return "";

    std::wstring wstr(length + 1, L'\0');
    hr = strings->GetString(index, wstr.data(), length + 1);
    if (FAILED(hr)) return "";

    // Convert wide string to UTF-8
    std::string result = WideToUtf8(wstr);

    return result;
}

FResult<ComPtr<IDWriteFont>, AssetError>
DirectWriteBackend::GetSystemFont(IDWriteFactory* factory,
    std::string_view fontFamily, FontWeight weight, FontStyle style)
{
    ComPtr<IDWriteFontCollection> fontCollection;
    HRESULT hr = factory->GetSystemFontCollection(fontCollection.GetAddressOf());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetSystemFontCollection, HRESToStr(hr));

    // Find family
    UINT32 familyIndex = 0;
    BOOL exists = FALSE;
    hr = fontCollection->FindFamilyName(Utf8ToWide(fontFamily).c_str(), &familyIndex, &exists);
    if (FAILED(hr) || !exists)
        return LogAndReturnError("{}: {}", AssetError::DW_FindFamilyName, HRESToStr(hr));

    // Get family
    ComPtr<IDWriteFontFamily> family;
    hr = fontCollection->GetFontFamily(familyIndex, family.GetAddressOf());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFontFamily, HRESToStr(hr));

    // Get matching font
    ComPtr<IDWriteFont> font;
    hr = family->GetFirstMatchingFont(ToDWriteWeight(weight), DWRITE_FONT_STRETCH_NORMAL, ToDWriteStyle(style), font.GetAddressOf());
    if (FAILED(hr))
        return LogAndReturnError("{}: {}", AssetError::DW_GetFirstMatchingFont, HRESToStr(hr));

    return font;
}

FResult<ComPtr<IDWriteFont>, AssetError>
DirectWriteBackend::GetFontFromFontFace(IDWriteFactory* factory, IDWriteFontFace* fontFace)
{
    ComPtr<IDWriteFontCollection> fontCollection;
    HRESULT hr = factory->GetSystemFontCollection(fontCollection.GetAddressOf());
    if (FAILED(hr))
        return std::unexpected(AssetError::DW_GetSystemFontCollection);

    ComPtr<IDWriteFont> font;
    hr = fontCollection->GetFontFromFontFace(fontFace, font.GetAddressOf());
    if (FAILED(hr))
        return std::unexpected(AssetError::DW_GetFontFromFontFace);

    return font;
}

std::string DirectWriteBackend::GetFontFamilyName(IDWriteFont* font)
{
    ComPtr<IDWriteFontFamily> fontFamily;
    if (FAILED(font->GetFontFamily(fontFamily.GetAddressOf())))
        return "Unknown";

    ComPtr<IDWriteLocalizedStrings> familyNames;
    if (FAILED(fontFamily->GetFamilyNames(familyNames.GetAddressOf())))
        return "Unknown";

    return GetLocalizedString(familyNames.Get());
}

std::string DirectWriteBackend::GetFontSubfamilyName(IDWriteFont* font)
{
    ComPtr<IDWriteLocalizedStrings> faceNames;
    if (FAILED(font->GetFaceNames(faceNames.GetAddressOf())))
        return "Regular";

    return GetLocalizedString(faceNames.Get());
}

std::string DirectWriteBackend::GetFontFamilyNameFromFace3(IDWriteFontFace3* fontFace3)
{
    ComPtr<IDWriteLocalizedStrings> familyNames;
    if (FAILED(fontFace3->GetFamilyNames(familyNames.GetAddressOf())))
        return "Unknown";

    return GetLocalizedString(familyNames.Get());
}

std::string DirectWriteBackend::GetFontSubfamilyNameFromFace3(IDWriteFontFace3* fontFace3)
{
    ComPtr<IDWriteLocalizedStrings> faceNames;
    if (FAILED(fontFace3->GetFaceNames(faceNames.GetAddressOf())))
        return "Regular";

    return GetLocalizedString(faceNames.Get());
}

std::vector<UnicodeRange> DirectWriteBackend::GetUnicodeRanges(IDWriteFontFace* fontFace)
{
    std::vector<UnicodeRange> ranges;

    Microsoft::WRL::ComPtr<IDWriteFontFace1> fontFace1;
    HRESULT hr = fontFace->QueryInterface(__uuidof(IDWriteFontFace1), &fontFace1);

    if (FAILED(hr))
    {
        // TODO: fallback parse CmapTable manually
        FEATHER_LOG_WARN("IDWriteFontFace1 not available - Unicode ranges not supported (Windows 8+ required)");
        return ranges;
    }

    // Get Unicode ranges from font
    UINT32 rangeCount = 0;
    hr = fontFace1->GetUnicodeRanges(0, nullptr, &rangeCount);

    if ((FAILED(hr) && hr != E_NOT_SUFFICIENT_BUFFER) || rangeCount == 0)
        return ranges;

    std::vector<DWRITE_UNICODE_RANGE> dwRanges(rangeCount);
    hr = fontFace1->GetUnicodeRanges(rangeCount, dwRanges.data(), &rangeCount);

    if (FAILED(hr))
        return ranges;

    // Convert to our format
    ranges.reserve(rangeCount);
    for (const auto& dwRange : dwRanges)
    {
        UnicodeRange range;
        range.First = dwRange.first;
        range.Last = dwRange.last;
        range.Name = GetUnicodeBlockName(dwRange.first);  // Optional helper
        ranges.push_back(range);
    }

    FEATHER_LOG_TRACE("Font has {} Unicode ranges", ranges.size());

    return ranges;
}

#endif

/*
FResult<FontTraits, AssetError> DirectWriteBackend::GetFontTraits(NativeFontHandle handle)
{
    if (!handle)
        return LogAndReturnError(AssetError::DW_InvalidHandle);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    auto metricsResult = GetFontMetrics(handle);
    if (!metricsResult)
        return std::unexpected(metricsResult.error());

    FontTraits traits;
    traits.Metrics = *metricsResult;
    traits.NumGlyphs = fontFace->GetGlyphCount();

    ComPtr<IDWriteFontFace3> fontFace3;
    HRESULT hr = fontFace->QueryInterface(__uuidof(IDWriteFontFace3), &fontFace3);

    if (SUCCEEDED(hr))
    {
        traits.FontFamily = GetFontFamilyNameFromFace3(fontFace3.Get());
        traits.FontSubfamily = GetFontSubfamilyNameFromFace3(fontFace3.Get());
        traits.Weight = FromDWriteWeight(fontFace3->GetWeight());
        traits.Style = FromDWriteStyle(fontFace3->GetStyle());
    }
    else
    {
        FEATHER_LOG_WARN("IDWriteFontFace3 not available - using fallback values");
        traits.FontFamily = "Unknown";
        traits.FontSubfamily = "Regular";
        traits.Weight = FontWeight::Normal;
        traits.Style = FontStyle::Normal;
    }

    bool isVariable = false;
    ComPtr<IDWriteFontFace5> fontFace5;
    if (SUCCEEDED(fontFace->QueryInterface(__uuidof(IDWriteFontFace5), &fontFace5)))
        isVariable = fontFace5->HasVariations();

    auto SetSingleFileCaps = [&]() {
        traits.Capabilities.WeightMin = static_cast<uint16_t>(traits.Weight);
        traits.Capabilities.WeightMax = static_cast<uint16_t>(traits.Weight);
        traits.Capabilities.SupportsItalic = (traits.Style == FontStyle::Italic);
        traits.Capabilities.SupportsOblique = (traits.Style == FontStyle::Oblique);
    };

    if (!isVariable)
    {
        if (auto dwFontResult = GetFontFromFontFace(m_Factory.Get(), fontFace))
        {
            auto* dwFont = dwFontResult->Get();
            ComPtr<IDWriteFontFamily> fontFamily;
            if (SUCCEEDED(dwFont->GetFontFamily(fontFamily.GetAddressOf())))
                traits.Capabilities = GetFamilyCapabilities(fontFamily.Get());
            else
                SetSingleFileCaps();
        }
        else
        {
            SetSingleFileCaps();
        }
    }
    else
    {
        traits.Capabilities = GetVariableFontCapabilities(fontFace5.Get());
    }

    traits.Capabilities.UnicodeRanges = GetUnicodeRanges(fontFace);

    return traits;
}
*/

/*
FResult<GlyphBitmap, AssetError> DirectWriteBackend::RasterizeGlyph(
    NativeFontHandle handle, uint32_t codepoint, float fontSize, float unitsPerEm)
{
    if (!handle)
        return LogAndReturnError("{}: IDWriteFontFace handle was null", AssetError::BackendNotLoaded);

    if (!m_DWriteFactory)
        return LogAndReturnError("{}: IDWriteFactory was null", AssetError::BackendNotLoaded);

    auto* fontFace = static_cast<IDWriteFontFace*>(handle);

    // Convert codepoint to glyph index
    UINT16 glyphIndex;
    HRESULT hr = fontFace->GetGlyphIndices(&codepoint, 1, &glyphIndex);

    if (FAILED(hr))
        return LogAndReturnError("{} for codepoint: U+{:04X}", AssetError::GlyphNotFound, codepoint);

    // Get glyph metrics
    DWRITE_GLYPH_METRICS dwMetrics;
    hr = fontFace->GetDesignGlyphMetrics(&glyphIndex, 1, &dwMetrics, FALSE);

    if (FAILED(hr))
        return LogAndReturnError("{} GetDesignGlyphMetrics failed for index: {}", AssetError::InvalidGlyphMetrics, glyphIndex);

    // Get font metrics
    DWRITE_FONT_METRICS fontMetrics;
    fontFace->GetMetrics(&fontMetrics);

    float scale = fontSize / static_cast<float>(fontMetrics.designUnitsPerEm);
    float glyphAdvance = dwMetrics.advanceWidth * scale;

    // Create glyph run
    DWRITE_GLYPH_RUN glyphRun = {};
    glyphRun.fontFace = fontFace;
    glyphRun.fontEmSize = fontSize;
    glyphRun.glyphCount = 1;
    glyphRun.glyphIndices = &glyphIndex;
    glyphRun.glyphAdvances = &glyphAdvance;
    glyphRun.glyphOffsets = nullptr;
    glyphRun.isSideways = FALSE;
    glyphRun.bidiLevel = 0;

    // Create glyph run analysis with ClearType
    ComPtr<IDWriteGlyphRunAnalysis> glyphAnalysis;
    hr = m_DWriteFactory->CreateGlyphRunAnalysis(
        &glyphRun,
        1.0f,
        nullptr,
        DWRITE_RENDERING_MODE_CLEARTYPE_NATURAL_SYMMETRIC,
        DWRITE_MEASURING_MODE_NATURAL,
        0.0f,
        0.0f,
        &glyphAnalysis
    );

    if (FAILED(hr))
        return LogAndReturnError("{} CreateGlyphRunAnalysis failed: {}", AssetError::RenderingFailed, hr);

    // Get alpha texture bounds for ClearType
    RECT textureBounds;
    hr = glyphAnalysis->GetAlphaTextureBounds(DWRITE_TEXTURE_CLEARTYPE_3x1, &textureBounds);

    if (FAILED(hr))
        return LogAndReturnError("{} GetAlphaTextureBounds failed: {}", AssetError::RenderingFailed, hr);

    FEATHER_LOG_TRACE("Texture bounds: left={}, top={}, right={}, bottom={}",
        textureBounds.left, textureBounds.top, textureBounds.right, textureBounds.bottom);

    int bitmapWidth = textureBounds.right - textureBounds.left;
    int bitmapHeight = textureBounds.bottom - textureBounds.top;

    if (bitmapWidth <= 0 || bitmapHeight <= 0)
    {
        FEATHER_LOG_INFO("Empty glyph for codepoint: U+{:04X}", codepoint);
        GlyphBitmap bitmap{};
        bitmap.Width = 0;
        bitmap.Height = 0;
        bitmap.Format = PixelFormat::RGB;
        return bitmap;
    }

    // Allocate buffer for RGB data (3 bytes per pixel)
    std::vector<uint8_t> buffer(bitmapWidth * bitmapHeight * 3);

    // Render the glyph with ClearType
    hr = glyphAnalysis->CreateAlphaTexture(
        DWRITE_TEXTURE_CLEARTYPE_3x1,
        &textureBounds,
        buffer.data(),
        static_cast<UINT32>(buffer.size())
    );

    if (FAILED(hr))
        return LogAndReturnError("{} CreateAlphaTexture failed: {}", AssetError::RenderingFailed, hr);

    // Create bitmap result with RGB format
    GlyphBitmap bitmap{};
    bitmap.Width = static_cast<uint32_t>(bitmapWidth);
    bitmap.Height = static_cast<uint32_t>(bitmapHeight);
    bitmap.Format = PixelFormat::RGB;  // Native ClearType RGB format
    bitmap.Data = std::move(buffer);

    FEATHER_LOG_DEBUG("Rasterized ClearType glyph: {}x{} (RGB)", bitmap.Width, bitmap.Height);

    return bitmap;
}

*/
