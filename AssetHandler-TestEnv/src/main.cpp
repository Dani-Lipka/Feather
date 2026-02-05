#include "Feather/Core/Application.h"
#include "Feather/Core/Logger.h"

#include "Feather/AssetHandler/AssetCache.h"
//#include "Feather/AssetHandler/Codecs/ImageCodec.h"
#include "Feather/AssetHandler/FontCodec.h"
#include "Feather/AssetHandler/AssetLoader.h"
#include "Rendering/FontLoader.h"

#include "Feather/AssetHandler/IFontBackend.h"

// Prevents Windows.h from defining min/max macros
#ifndef NOMINMAX
#define NOMINMAX
#endif
// Prevent Windows.h from including winsock.h (use winsock2.h instead)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// Reduce Windows.h bloat
#ifndef VC_EXTRALEAN
#define VC_EXTRALEAN
#endif

#include <Windows.h>

#include <vector>

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::AssetHandler;
using namespace Feather::AssetHandler::Codecs;

namespace fs = std::filesystem;

void SaveBitmapToBMP(const fs::path& outputDir, const std::string& filename, const GlyphBitmap& bitmap)
{
    if (bitmap.Width <= 0 || bitmap.Height <= 0 || bitmap.Data.empty())
        return;

    uint16_t bitCount = 0;
    uint32_t paletteSize = 0;
    uint32_t offsetBits = 0;

    switch (bitmap.Format)
    {
    case PixelFormat::Grayscale:
        bitCount = 8;
        paletteSize = 256 * 4;
        offsetBits = 54 + paletteSize;
        break;

    case PixelFormat::RGB:
        bitCount = 24;
        offsetBits = 54;
        break;

    case PixelFormat::RGBA:
        bitCount = 32;
        offsetBits = 54;
        break;

    default:
        FEATHER_LOG_ERROR("Unsupported pixel format for BMP save");
        return;
    }

#pragma pack(push, 1)
    struct BMPFileHeader {
        uint16_t type = 0x4D42; // 'BM'
        uint32_t size;
        uint16_t reserved1 = 0;
        uint16_t reserved2 = 0;
        uint32_t offsetBits;
    };

    struct BMPInfoHeader {
        uint32_t size = 40;
        int32_t width;
        int32_t height;
        uint16_t planes = 1;
        uint16_t bitCount;
        uint32_t compression = 0;
        uint32_t sizeImage;
        int32_t xPelsPerMeter = 2835; // ~72 DPI
        int32_t yPelsPerMeter = 2835;
        uint32_t clrUsed = 0;
        uint32_t clrImportant = 0;
    };
#pragma pack(pop)

    const int bytesPerPixel = bitCount / 8;
    const int rowSize = ((bitmap.Width * bytesPerPixel + 3) / 4) * 4;
    const int imageSize = rowSize * bitmap.Height;

    BMPFileHeader fileHeader{
        .size = static_cast<uint32_t>(offsetBits + imageSize),
        .offsetBits = offsetBits
    };

    BMPInfoHeader infoHeader{
        .width = static_cast<int32_t>(bitmap.Width),
        .height = static_cast<int32_t>(bitmap.Height),
        .bitCount = bitCount,
        .sizeImage = static_cast<uint32_t>(imageSize)
    };

    fs::path fullPath = outputDir / filename;

    std::ofstream file(fullPath, std::ios::binary);
    if (!file)
    {
        FEATHER_LOG_ERROR("Failed to open file for writing: {}", filename);
        return;
    }

    // Write headers
    file.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
    file.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));

    // If grayscale, write palette
    if (bitmap.Format == PixelFormat::Grayscale)
    {
        for (int i = 0; i < 256; ++i)
        {
            uint8_t color[4] = { (uint8_t)i, (uint8_t)i, (uint8_t)i, 0 };
            file.write(reinterpret_cast<const char*>(color), 4);
        }
    }

    // Prepare row buffer
    std::vector<uint8_t> rowBuffer(rowSize, 0);

    // BMP is bottom-up: last row first
    for (int32_t y = static_cast<int32_t>(bitmap.Height) - 1; y >= 0; --y)
    {
        const uint8_t* src = &bitmap.Data[y * bitmap.Width * bytesPerPixel];

        if (bitmap.Format == PixelFormat::RGB)
        {
            // Convert RGB to BGR (BMP expects BGR order)
            for (uint32_t x = 0; x < bitmap.Width; ++x)
            {
                rowBuffer[x * 3 + 0] = src[x * 3 + 2]; // B
                rowBuffer[x * 3 + 1] = src[x * 3 + 1]; // G
                rowBuffer[x * 3 + 2] = src[x * 3 + 0]; // R
            }
        }
        else if (bitmap.Format == PixelFormat::RGBA)
        {
            // Convert RGBA BGRA
            for (uint32_t x = 0; x < bitmap.Width; ++x)
            {
                rowBuffer[x * 4 + 0] = src[x * 4 + 2]; // B
                rowBuffer[x * 4 + 1] = src[x * 4 + 1]; // G
                rowBuffer[x * 4 + 2] = src[x * 4 + 0]; // R
                rowBuffer[x * 4 + 3] = src[x * 4 + 3]; // A
            }
        }
        else if (bitmap.Format == PixelFormat::Grayscale)
        {
            std::memcpy(rowBuffer.data(), src, bitmap.Width);
        }

        file.write(reinterpret_cast<const char*>(rowBuffer.data()), rowSize);
    }

    file.close();
    FEATHER_LOG_INFO("Saved BMP: {} ({}x{}, {}bpp)", filename, bitmap.Width, bitmap.Height, bitCount);
}

/*
int ImageLoaderTest()
{
    std::filesystem::path imagePath = R"(C:\Dev\Personal\Feather\csoka.jpg)";

    FEATHER_LOG_INFO("Testing BasicAssetLoader with: {}", imagePath.string());
    //FEATHER_LOG_INFO("{}", std::string(50, '='));

    // Test 1: Direct codec usage first
    FEATHER_LOG_INFO("=== Testing Direct Codec Usage ===");

    // Check if extension is supported
    auto extension = imagePath.extension().string();

    FEATHER_LOG_INFO("IsExtensionSupported non-constexpr");
    FEATHER_LOG_INFO("Extension: {}", extension);
    FEATHER_LOG_INFO("Supported: {}", ImageCodec::IsExtensionSupported(extension) ? "Yes" : "No");

	constexpr auto extension2 = ".png";
    constexpr bool isSupported = ImageCodec::IsExtensionSupported(extension2);
    FEATHER_LOG_INFO("IsExtensionSupported constexpr");
    FEATHER_LOG_INFO("Extension: {}", extension2);
    FEATHER_LOG_INFO("Supported: {}", isSupported ? "Yes" : "No");

    // Get metadata first
    FEATHER_LOG_INFO("--- Getting File Metadata ---");
    auto metadataResult = Codecs::ImageCodec::GetFileMetadata(imagePath);
    if (!metadataResult)
    {
        FEATHER_LOG_ERROR("Failed to get metadata. Error: {}", EnumToString(metadataResult.error()));
        return -1;
    }

    const auto& metadata = metadataResult.value();
    ImageTraits traits;
    FEATHER_LOG_INFO("File Size: {} bytes", metadata.Size);

    if (metadata.Traits.has_value())
    {
        traits = metadata.Traits.value();
        FEATHER_LOG_INFO("Image Dimensions: {}x{}", traits.Width, traits.Height);
        FEATHER_LOG_INFO("Channels: {}", traits.Channels);
        FEATHER_LOG_DEBUG("Metadata Hash: {:#x}", metadata.GenerateHash());
    }
    else
    {
        FEATHER_LOG_WARN("No extended traits available");
    }

    // Test 2: Using BasicAssetLoader
    FEATHER_LOG_INFO("=== Testing BasicAssetLoader ===");

    AssetLoader<Codecs::ImageCodec> loader;

    FEATHER_LOG_INFO("Loading image through BasicAssetLoader...");
    auto loaderResult = loader.LoadFromFile(imagePath);
    if (!loaderResult)
    {
        FEATHER_LOG_ERROR("BasicAssetLoader failed. Error: {}", static_cast<int>(loaderResult.error()));
        return -1;
    }

    auto sharedImage = loaderResult.value();
    FEATHER_LOG_INFO("BasicAssetLoader success!");
    FEATHER_LOG_INFO("  Shared image dimensions: {}x{}", sharedImage->Width, sharedImage->Height);
    FEATHER_LOG_INFO("  Channels: {}", sharedImage->Channels);
    FEATHER_LOG_INFO("  Pixel count: {}", sharedImage->Pixels.size());
    FEATHER_LOG_INFO("  Valid: {}", sharedImage->IsValid() ? "Yes" : "No");
    FEATHER_LOG_DEBUG("  Reference count: {}", sharedImage.use_count());

    // Test metadata access through loader
    FEATHER_LOG_INFO("--- Testing Loader Metadata Access ---");
    auto loaderMetadata = loader.GetFileMetadata(imagePath);
    if (!loaderMetadata)
    {
        FEATHER_LOG_ERROR("Failed to get loader metadata. Error: {}", static_cast<int>(loaderMetadata.error()));
    }
    else if (loaderMetadata->Traits.has_value())
    {
        const auto& loaderTraits = loaderMetadata->Traits.value();
        FEATHER_LOG_DEBUG("  Loader metadata hash: {:#x}", loaderMetadata->GenerateHash());

        // Compare with direct codec metadata
        bool matches = (loaderTraits.Width == traits.Width &&
            loaderTraits.Height == traits.Height &&
            loaderTraits.Channels == traits.Channels);
        FEATHER_LOG_INFO("  Metadata matches direct codec: {}", matches ? "Yes" : "No");

        if (!matches)
        {
            FEATHER_LOG_WARN("  Direct: {}x{}, {} channels", traits.Width, traits.Height, traits.Channels);
            FEATHER_LOG_WARN("  Loader: {}x{}, {} channels", loaderTraits.Width, loaderTraits.Height, loaderTraits.Channels);
        }
    }

    // Show some pixel data
    if (!sharedImage->Pixels.empty())
    {
        std::string pixelHex;
        for (size_t i = 0; i < std::min(size_t{ 8 }, sharedImage->Pixels.size()); ++i)
        {
            pixelHex += std::format("{:02x} ", sharedImage->Pixels[i]);
        }
        FEATHER_LOG_DEBUG("  First 8 pixel bytes: {}", pixelHex);
    }

    FEATHER_LOG_INFO("{}", std::string(50, '='));
    FEATHER_LOG_INFO("BasicAssetLoader test completed successfully!");

    return 0;
}

/*
int FontLoaderTest()
{
    std::filesystem::path fontPath = R"(C:\Dev\Personal\Feather\verdana.ttf)";

    FEATHER_LOG_INFO("Testing FontLoader with: {}", fontPath.string());

    // Test 1: Direct codec usage first
    FEATHER_LOG_INFO("=== Testing Direct Codec Usage ===");

    // Check if extension is supported
    auto extension = fontPath.extension().string();

    FEATHER_LOG_INFO("IsExtensionSupported non-constexpr");
    FEATHER_LOG_INFO("Extension: {}", extension);
    FEATHER_LOG_INFO("Supported: {}", FontCodec::IsExtensionSupported(extension) ? "Yes" : "No");

    constexpr auto extension2 = ".ttf";
    constexpr bool isSupported = FontCodec::IsExtensionSupported(extension2);
    FEATHER_LOG_INFO("IsExtensionSupported constexpr");
    FEATHER_LOG_INFO("Extension: {}", extension2);
    FEATHER_LOG_INFO("Supported: {}", isSupported ? "Yes" : "No");

    // Get metadata first
    FEATHER_LOG_INFO("--- Getting File Metadata ---");
    auto metadataResult = Codecs::FontCodec::GetFileMetadata(fontPath, FontBackend::DirectWrite);
    if (!metadataResult)
    {
        FEATHER_LOG_ERROR("Failed to get metadata. Error: {}", EnumToString(metadataResult.error()));
        return -1;
    }

    const auto& metadata = metadataResult.value();
    FEATHER_LOG_INFO("File Size: {} bytes", metadata.Size);
    //FEATHER_LOG_DEBUG("Metadata Hash: {:#x}", metadata.Hash);

    const auto& traits = metadata.Traits.value();
    FEATHER_LOG_INFO("Font Family: {}", traits.FontFamily);
    FEATHER_LOG_INFO("Font Subfamily: {}", traits.FontSubfamily);
    FEATHER_LOG_INFO("Units Per Em: {}", traits.Metrics.UnitsPerEm);
    FEATHER_LOG_INFO("Ascent: {}", traits.Metrics.Ascent);
    FEATHER_LOG_INFO("Descent: {}", traits.Metrics.Descent);
    FEATHER_LOG_INFO("Line Gap: {}", traits.Metrics.LineGap);
    FEATHER_LOG_INFO("Number of Glyphs: {}", traits.NumGlyphs);

    // Font capabilities
    FEATHER_LOG_INFO("--- Font Capabilities ---");
    const auto& caps = traits.Capabilities;
    FEATHER_LOG_INFO("Weight Range: {} - {}", caps.WeightMin, caps.WeightMax);
    FEATHER_LOG_INFO("Width Range: {}% - {}%", caps.WidthMin, caps.WidthMax);
    FEATHER_LOG_INFO("Supports Italic: {}", caps.SupportsItalic ? "Yes" : "No");
    FEATHER_LOG_INFO("Supports Oblique: {}", caps.SupportsOblique ? "Yes" : "No");
    FEATHER_LOG_INFO("Is Variable Font: {}", caps.IsVariableFont ? "Yes" : "No");

    // Test capability methods
    FEATHER_LOG_INFO("--- Testing Capability Methods ---");
    constexpr uint16_t testWeight = 700; // Bold
    bool supportsBold = caps.SupportsWeight(testWeight);
    bool supportsBoldEnum = caps.SupportsWeight(FontWeight::Bold);
    uint16_t clampedWeight = caps.ClampWeight(testWeight);
    FontWeight clampedWeightEnum = caps.ClampWeight(FontWeight::Bold);

    FEATHER_LOG_INFO("Supports Bold (700): {} / {}", supportsBold ? "Yes" : "No", supportsBoldEnum ? "Yes" : "No");
    FEATHER_LOG_INFO("Clamped Bold weight: {} / {}", clampedWeight, EnumToString(clampedWeightEnum));

    bool supportsItalic = caps.SupportsStyle(FontStyle::Italic);
    FEATHER_LOG_INFO("Supports Italic style: {}", supportsItalic ? "Yes" : "No");

    // Test 2: Using AssetLoader
    FEATHER_LOG_INFO("=== Testing AssetLoader ===");

    AssetLoader<Codecs::FontCodec> fontLoader;

    FEATHER_LOG_INFO("Loading font through AssetLoader...");
    auto loaderResult = fontLoader.LoadFromFile(fontPath, 16.0f, FontWeight::Bold, FontStyle::Italic, FontQuality::ClearType);
    if (!loaderResult)
    {
        FEATHER_LOG_ERROR("AssetLoader failed. Error: {}", EnumToString(loaderResult.error()));
        return -1;
    }

    auto sharedFont = loaderResult.value();
    FEATHER_LOG_INFO("AssetLoader success!");
    FEATHER_LOG_INFO("  Font Family: {}", sharedFont->FontFamily);
    FEATHER_LOG_INFO("  Font Subfamily: {}", sharedFont->FontSubfamily);
    FEATHER_LOG_INFO("  Actual Weight: {}", EnumToString(sharedFont->Weight));
    FEATHER_LOG_INFO("  Actual Style: {}", EnumToString(sharedFont->Style));
    FEATHER_LOG_INFO("  Font Size: {}", sharedFont->FontSize);
    FEATHER_LOG_INFO("  Quality: {}", EnumToString(sharedFont->Quality));
    FEATHER_LOG_INFO("  Rasterizer: {}", EnumToString(sharedFont->RasterizerType));
    FEATHER_LOG_INFO("  Font Buffer Size: {} bytes", sharedFont->FontFileData.size());
    FEATHER_LOG_INFO("  Valid: {}", sharedFont->IsValid() ? "Yes" : "No");
    FEATHER_LOG_INFO("  Backend Loaded: {}", sharedFont->IsBackendLoaded() ? "Yes" : "No");
    FEATHER_LOG_DEBUG("  Reference count: {}", sharedFont.use_count());

    // Test font metrics
    FEATHER_LOG_INFO("--- Font Metrics ---");
    const auto& metrics = sharedFont->Metrics;
    FEATHER_LOG_INFO("  Units Per Em: {}", metrics.UnitsPerEm);
    FEATHER_LOG_INFO("  Ascent: {} font units ({:.2f}px at {}pt)",
        metrics.Ascent, metrics.GetAscentPixels(sharedFont->FontSize), sharedFont->FontSize);
    FEATHER_LOG_INFO("  Descent: {} font units ({:.2f}px at {}pt)",
        metrics.Descent, metrics.GetDescentPixels(sharedFont->FontSize), sharedFont->FontSize);
    FEATHER_LOG_INFO("  Line Gap: {} font units ({:.2f}px at {}pt)",
        metrics.LineGap, metrics.GetLineGapPixels(sharedFont->FontSize), sharedFont->FontSize);

    // Test metadata access through loader
    FEATHER_LOG_INFO("--- Testing Loader Metadata Access ---");
    auto loaderMetadata = fontLoader.GetFileMetadata(fontPath, GlyphRasterizer::DirectWrite);
    if (!loaderMetadata)
    {
        FEATHER_LOG_ERROR("Failed to get loader metadata. Error: {}", EnumToString(loaderMetadata.error()));
    }
    else
    {
        const auto& loaderTraits = loaderMetadata->Traits.value();
        //FEATHER_LOG_DEBUG("  Loader metadata hash: {:#x}", loaderMetadata->Hash);

        // Compare with direct codec metadata
        bool matches = (loaderTraits.FontFamily == traits.FontFamily &&
            loaderTraits.FontSubfamily == traits.FontSubfamily &&
            loaderTraits.NumGlyphs == traits.NumGlyphs &&
            loaderTraits.Metrics.UnitsPerEm == traits.Metrics.UnitsPerEm);
        FEATHER_LOG_INFO("  Metadata matches direct codec: {}", matches ? "Yes" : "No");

        if (!matches)
        {
            FEATHER_LOG_WARN("  Direct: {}, {}, {} glyphs, {} UPM",
                traits.FontFamily, traits.FontSubfamily, traits.NumGlyphs, traits.Metrics.UnitsPerEm);
            FEATHER_LOG_WARN("  Loader: {}, {}, {} glyphs, {} UPM",
                loaderTraits.FontFamily, loaderTraits.FontSubfamily, loaderTraits.NumGlyphs, loaderTraits.Metrics.UnitsPerEm);
        }
    }

    // Test different font parameters
    FEATHER_LOG_INFO("--- Testing Different Font Parameters ---");

    // Test with different weights and styles
    auto lightFontResult = fontLoader.LoadFromFile(fontPath, 12.0f, FontWeight::Light, FontStyle::Normal);
    if (lightFontResult)
    {
        auto lightFont = lightFontResult.value();
        FEATHER_LOG_INFO("  Light font actual weight: {}", EnumToString(lightFont->Weight));
        FEATHER_LOG_INFO("  Light font actual style: {}", EnumToString(lightFont->Style));
    }

    // Test with extreme weight that might get clamped
    auto blackFontResult = fontLoader.LoadFromFile(fontPath, 18.0f, FontWeight::Black, FontStyle::Oblique);
    if (blackFontResult)
    {
        auto blackFont = blackFontResult.value();
        FEATHER_LOG_INFO("  Black font actual weight: {} (requested: {})",
            EnumToString(blackFont->Weight), EnumToString(FontWeight::Black));
        FEATHER_LOG_INFO("  Oblique font actual style: {} (requested: {})",
            EnumToString(blackFont->Style), EnumToString(FontStyle::Oblique));
    }

    // Show some font buffer data
    if (!sharedFont->FontFileData.empty())
    {
        std::string bufferHex;
        for (size_t i = 0; i < std::min(size_t{ 16 }, sharedFont->FontFileData.size()); ++i)
        {
            bufferHex += std::format("{:02x} ", sharedFont->FontFileData[i]);
        }
        FEATHER_LOG_DEBUG("  First 16 font buffer bytes: {}", bufferHex);
    }

    FEATHER_LOG_INFO("{}", std::string(50, '='));
    FEATHER_LOG_INFO("FontLoader test completed successfully!");

    return 0;
}
*/

FResult<void, AssetError> SaveGlyphBitmapToFile(IFontBackend& backend, NativeFontHandle handle, 
    uint32_t codepoint, float fontSize, float unitsPerEm)
{
    // Get glyph metrics
    auto metricsRes = backend.GetGlyphMetrics(
        handle,
        codepoint,
        fontSize,
        unitsPerEm
    );

    if (!metricsRes)
    {
        FEATHER_LOG_ERROR("GetGlyphMetrics failed err: {}", EnumToString(metricsRes.error()));
        return std::unexpected(AssetError::InvalidData);
    }

    auto& metrics = metricsRes.value();
    FEATHER_LOG_INFO("Glyph '{}' metrics: Width={}, Height={}, BearingX={}, BearingY={}, Advance={}",
        static_cast<char>(codepoint), metrics.Width, metrics.Height,
        metrics.BearingX, metrics.BearingY, metrics.Advance);

    // Rasterize glyph
    auto bitmapRes = backend.GetGlyphBitmap(
        handle,
        codepoint,
        fontSize,
        unitsPerEm,
        FontQuality::ClearType
    );

    if (!bitmapRes)
    {
        FEATHER_LOG_ERROR("GetGlyphBitmap failed err: {}", EnumToString(bitmapRes.error()));
        return std::unexpected(AssetError::InvalidData);
    }

    auto& bitmap = bitmapRes.value();
    FEATHER_LOG_INFO("Glyph '{}' rasterized: {}x{}",
        static_cast<char>(codepoint), bitmap.Width, bitmap.Height);

    // Save bitmap to file
    if (bitmap.Width > 0 && bitmap.Height > 0)
    {
        std::string outputPath = std::format("glyph{}_.bmp", static_cast<char>(codepoint));
        SaveBitmapToBMP(R"(C:\Dev\Personal\Feather\LocalTestData\)", outputPath, bitmap);
        FEATHER_LOG_INFO("Glyph bitmap saved to: {}", outputPath);
    }

    return {};
}
/*
int RasterizerTest()
{
    std::filesystem::path fontPath = R"(C:\Dev\Personal\Feather\LocalTestData\verdana.ttf)";
	std::string_view systemFont = "Comic Sans MS";
    float fontSize = 128.f; //Pt

	auto fontBackendRes = CreateFontBackend(FontBackend::DirectWrite);
    if (!fontBackendRes)
    {
        FEATHER_LOG_ERROR("CreateFontBackend failed err: {}", EnumToString(fontBackendRes.error()));
        return 1;
	}

	IFontBackend& fontBackend = *fontBackendRes->get();

    auto fontDataRes = FontCodec::LoadFromFile(fontPath, fontBackend);
    if (!fontDataRes)
    {
        FEATHER_LOG_ERROR("FontCodec::LoadFromFile failed err: {}", EnumToString(fontDataRes.error()));
        return 1;
    }
    auto& fontData = *fontDataRes;
	auto& traits = fontData.GetTraits();

    FEATHER_LOG_INFO("Font loaded: {} {}, UnitsPerEm: {}",
        traits.FontFamily, traits.FontSubfamily, traits.Metrics.UnitsPerEm);

    auto fontHandleRes = fontBackend.CreateFontHandle(fontData.GetFontFileData());
    if (!fontHandleRes)
    {
        FEATHER_LOG_ERROR("CreateFontHandle failed err: {}", EnumToString(fontHandleRes.error()));
        return 1;
    }

    auto fontHandle = fontHandleRes.value();

	auto _ = SaveGlyphBitmapToFile(fontBackend, fontHandle, 'A', fontSize, traits.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle, 'B', fontSize, traits.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle, 'C', fontSize, traits.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle, 'D', fontSize, traits.Metrics.UnitsPerEm);

    auto unloadFontRes = fontBackend.DestroyFontHandle(fontHandle);
    if (!unloadFontRes)
        FEATHER_LOG_WARN("GlyphRasterizer::UnloadFont failed err: {}", EnumToString(unloadFontRes.error()));

	// Test system font loading
	auto pathRes = fontBackend.FindSystemFontPath(systemFont);
    if (!pathRes) {
        FEATHER_LOG_ERROR("Failed to find System Font: {}", EnumToString(pathRes.error()));
        return 1;
    }

    auto fontDataRes2 = FontCodec::LoadFromFile(*pathRes, fontBackend);
    if (!fontDataRes2)
    {
        FEATHER_LOG_ERROR("FontCodec::LoadFromFile failed err: {}", EnumToString(fontDataRes2.error()));
        return 1;
    }
    auto& fontData2 = *fontDataRes2;
    auto& traits2 = fontData2.GetTraits();

    FEATHER_LOG_INFO("Font loaded: {} {}, UnitsPerEm: {}",
        traits2.FontFamily, traits2.FontSubfamily, traits2.Metrics.UnitsPerEm);

    auto fontHandleRes2 = fontBackend.CreateFontHandle(fontData2.GetFontFileData());
    if (!fontHandleRes2)
    {
        FEATHER_LOG_ERROR("CreateFontHandle failed err: {}", EnumToString(fontHandleRes2.error()));
        return 1;
    }

    auto fontHandle2 = fontHandleRes2.value();
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle2, 'E', fontSize, traits2.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle2, 'F', fontSize, traits2.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle2, 'G', fontSize, traits2.Metrics.UnitsPerEm);
    _ = SaveGlyphBitmapToFile(fontBackend, fontHandle2, 'H', fontSize, traits2.Metrics.UnitsPerEm);

    FEATHER_LOG_INFO("Supported Unicode Ranges");
    for (const auto& range : traits2.Capabilities.UnicodeRanges)
    {
		FEATHER_LOG_INFO("{}: U+{:04X} - U+{:04X}", range.Name, range.First, range.Last);
    }

    auto unloadFontRes2 = fontBackend.DestroyFontHandle(fontHandle2);
    if (!unloadFontRes2)
        FEATHER_LOG_WARN("GlyphRasterizer::UnloadFont failed err: {}", EnumToString(unloadFontRes2.error()));

    return 0;
}
*/
/*
    // Test character 'A' (codepoint 65)
    uint32_t codepoint = 'T';
	auto unitsPerEm = fontData.GetMetrics().UnitsPerEm;

    // Get glyph metrics
    auto metricsRes = fontBackend.GetGlyphMetrics(
        fontHandle,
        codepoint,
        fontSize,
        unitsPerEm
    );

    if (!metricsRes)
    {
        FEATHER_LOG_ERROR("GetGlyphMetrics failed err: {}", EnumToString(metricsRes.error()));
        auto _ = fontBackend.DestroyFontHandle(fontHandle);
        return 1;
    }

    auto& metrics = metricsRes.value();
    FEATHER_LOG_INFO("Glyph '{}' metrics: Width={}, Height={}, BearingX={}, BearingY={}, Advance={}",
        static_cast<char>(codepoint), metrics.Width, metrics.Height,
        metrics.BearingX, metrics.BearingY, metrics.Advance);

    // Rasterize glyph
    auto bitmapRes = fontBackend.GetGlyphBitmap(
        fontHandle,
        codepoint,
        fontSize,
        unitsPerEm,
        FontQuality::ClearType
    );

    if (!bitmapRes)
    {
        FEATHER_LOG_ERROR("GetGlyphBitmap failed err: {}", EnumToString(bitmapRes.error()));
        auto _ = fontBackend.DestroyFontHandle(fontHandle);
        return 1;
    }

    auto& bitmap = bitmapRes.value();
    FEATHER_LOG_INFO("Glyph '{}' rasterized: {}x{}", static_cast<char>(codepoint), bitmap.Width, bitmap.Height);

    // Save bitmap to file
    if (bitmap.Width > 0 && bitmap.Height > 0)
    {
        std::string outputPath = std::format("glyph{}_.bmp", static_cast<char>(codepoint));
        SaveBitmapToBMP(outputPath, bitmap);
        FEATHER_LOG_INFO("Glyph bitmap saved to: {}", outputPath);
    }
    */
/*
static int FontLoaderTest2()
{
    std::filesystem::path fontPath = R"(C:\Dev\Personal\Feather\verdana.ttf)";
	FontLoader fontLoader;

    auto fontDataRes = fontLoader.LoadFromSystem("Verdana", FontWeight::Normal, FontStyle::Normal);
    if (!fontDataRes)
    {
        FEATHER_LOG_ERROR("FontLoader::LoadFromSystem failed err: {}", EnumToString(fontDataRes.error()));
        return 1;
	}

	FontData& fontData = **fontDataRes;
	auto fontInstance = fontLoader.CreateInstance(*fontDataRes, 32.f, FontQuality::ClearType);

    auto _ = fontLoader.LoadFontHandle(fontData);

	auto bmpRes = fontLoader.GetGlyphBitmap(fontInstance, 'A');

	SaveBitmapToBMP(R"(C:\Dev\Personal\Feather\LocalTestData\)", "loaderGlyphA_.bmp", *bmpRes);

    _ = fontLoader.UnloadFontHandle(fontData);

    return 0;
}
*/

/*
static int FontLoaderTest3()
{
    std::filesystem::path fontPath = R"(C:\Dev\Personal\Feather\LocalTestData\times.ttf)";
    FontLoader fontLoader;

    FontDesc desc
    {
        .FontSize = 16.f,
        .Weight = FontWeight::Normal,
        .Style = FontStyle::Normal,
        .Quality = FontQuality::ClearTypeNatural,
        .BackendType = FontBackend::Best,
    };

    // Comic sans MS max 797
    // Verdana max 764
    // Comic sans MS max bitmap dimensions 477 * 587
    // Verdana max bitmap dimensions 504 * 555
    // 279,720, 279,999
    auto fontRes = fontLoader.LoadFromSystem("Verdana", 764.f);
    if (!fontRes) {
        FEATHER_LOG_ERROR("FontLoader::LoadFromSystem failed err: {}", EnumToString(fontRes.error()));
        return 1;
    }

    Font& font = *fontRes.value().get();

    auto bmpRes = fontLoader.GetGlyphBitmap(font, 'A');

    SaveBitmapToBMP(R"(C:\Dev\Personal\Feather\LocalTestData\)", "loaderGlyphA_.bmp", *bmpRes);


    return 0;
}
*/
static int AssetCacheTest()
{
    AssetCache<FontLoaderT<FontHandle>> fontCache;
	//FontLoader fontCache;

    for (int i = 0; i < UINT16_MAX + 2; ++i) 
    {
        auto fontRes = fontCache.LoadFromSystem("Arial", 20);

        if (!fontRes) {
            FEATHER_LOG_ERROR("AssetCache::LoadFromSystem failed err: {}", EnumToString(fontRes.error()));
            return 1;
        }

        FontHandle handle = fontRes.value();

        //fontRes.value().reset();
        FEATHER_LOG_INFO("FontHandle ID: {}, Gen: {}", handle.Index, handle.Generation);
        //fontCache.DeleteAsset(*handleRes);  // After 65,535 iterations, slot becomes tombstone

        //fontCache.ClearAll();
    }

    //for (int i = 0; i < 65536 + 10; ++i)
    //{
    //    FEATHER_LOG_ERROR("asdasd");
    //}

    return 0;

    /*
    auto fontHandleRes = fontCache.LoadFromSystem("Verdana", 20.f);
    if (!fontHandleRes) {
        FEATHER_LOG_ERROR("AssetCache::LoadFromSystem failed err: {}", EnumToString(fontHandleRes.error()));
        return 1;
	}
    FontHandle handle = *fontHandleRes;

    fontHandleRes = fontCache.LoadFromSystem("Verdana", 19.f);
    if (!fontHandleRes) {
        FEATHER_LOG_ERROR("AssetCache::LoadFromSystem failed err: {}", EnumToString(fontHandleRes.error()));
        return 1;
    }

	FontHandle handle2 = *fontHandleRes;

    FEATHER_LOG_INFO("FontHandle Gen: {}, ID: {}", handle.Generation, handle.Index);
    FEATHER_LOG_INFO("FontHandle Gen: {}, ID: {}", handle2.Generation, handle2.Index);

	fontCache.DeleteAsset(handle);

    fontHandleRes = fontCache.LoadFromSystem("Verdana", 20.f);
    if (!fontHandleRes) {
        FEATHER_LOG_ERROR("AssetCache::LoadFromSystem failed err: {}", EnumToString(fontHandleRes.error()));
        return 1;
    }

    FontHandle handle3 = *fontHandleRes;

    FEATHER_LOG_INFO("FontHandle Gen: {}, ID: {}", handle3.Generation, handle3.Index);

    return 0;
    */
}

class DesktopApp : public Core::BaseApplication
{
public:
	DesktopApp(const AppSpec& spec) : BaseApplication(spec) {}
	~DesktopApp() {}

	void OnInitialize() override
	{
		::AllocConsole();

		FILE* fp;
		freopen_s(&fp, "CONOUT$", "w", stdout);

		// Enable ANSI colors (Windows-specific)
		HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
		if (hOut != INVALID_HANDLE_VALUE) {
			DWORD dwMode = 0;
			if (GetConsoleMode(hOut, &dwMode)) {
				dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
				SetConsoleMode(hOut, dwMode);
			}
		}

		Logger::Config config{
			.MinLevel = LogLevel::Trace,
			.Output = LogOutput::Console,
			.ShowTimestamp = true,
			.ShowSourceLocation = true,
			.FunctionDisplay = Logger::Config::FunctionFormat::Simple
		};

		// Initialize with default config
		Logger::Init();

        //ImageLoaderTest();
        //FontLoaderTest();
        //RasterizerTest();
        //FontLoaderTest3();
        AssetCacheTest();
    }

	void OnShutdown() override
	{
		Logger::Shutdown();

		HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
		if (hOut != INVALID_HANDLE_VALUE) 
        {
			DWORD dwMode = 0;
			if (GetConsoleMode(hOut, &dwMode)) 
            {
				dwMode &= ~ENABLE_VIRTUAL_TERMINAL_PROCESSING;
				SetConsoleMode(hOut, dwMode);
			}
		}

		::FreeConsole();
	}
};

int APIENTRY WinMain(_In_ HINSTANCE /*hInstance*/, _In_opt_ HINSTANCE /*hPrevInstance*/, _In_ LPSTR /*lpCmdLine*/, _In_ int /*nCmdShow*/)
{
	AppSpec spec = {
		.Name = "Asset Handler Test Enviorment"
	};

	auto app = new DesktopApp(spec);
	app->Run();
	delete app;

	return 0;
}

/*
        AssetCache<ImageLoader> imageCache(
            // Compare function (optional - ImageData has default == operator)
            [](const ImageData& a, const ImageData& b) -> bool
            {
                return a.Width == b.Width &&
                    a.Height == b.Height &&
                    a.Channels == b.Channels &&
                    a.Pixels == b.Pixels;
            },
            // Hash function for fast content comparison
            [](const ImageData& data) -> size_t
            {
                // Hash dimensions + pixel data
                std::hash<std::vector<uint8_t>> pixelHasher;
                size_t pixelHash = pixelHasher(data.Pixels);

                // Combine hashes
                return pixelHash ^
                    (std::hash<uint32_t>{}(data.Width) << 1) ^
                    (std::hash<uint32_t>{}(data.Height) << 2) ^
                    (std::hash<uint32_t>{}(data.Channels) << 3);
            }
        );

        auto imageResult1 = imageCache.LoadFromFile("assets/button.png");
        */


