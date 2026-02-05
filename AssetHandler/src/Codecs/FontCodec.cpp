#include "Feather/AssetHandler/FontCodec.h"
#include "Feather/AssetHandler/IFontBackend.h"

#include "Feather/Core/Logger.h"

#include <fstream>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb/stb_truetype.h>

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::AssetHandler;
using namespace Feather::AssetHandler::Codecs;

namespace fs = std::filesystem;

using TraitsType = FontCodec::TraitsType;

FResult<FontFile, AssetError> FontCodec::LoadFromFile(const fs::path& filePath)
{
    auto extension = filePath.extension().string();
    if (!IsExtensionSupported(extension))
        return LogAndReturnError(AssetError::UnsupportedFormat, extension);

    auto fileDataRes = ReadFile(filePath);
    if (!fileDataRes)
        return std::unexpected(fileDataRes.error());

    FileMetadata<FontTraits> metadata{ filePath, fs::last_write_time(filePath), fileDataRes->size() };
    if (auto traits = GetFileTraits(*fileDataRes))
        metadata.Traits = std::move(*traits);

    auto format = DetectFormat(*fileDataRes);

    return FontFile { 
        std::move(*fileDataRes), 
		std::move(metadata),
        format,
        FileSource::File 
    };
}

FResult<FontFile, AssetError> FontCodec::LoadFromFileInMemory(
    std::span<const uint8_t> fileData)
{
    if (fileData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    FileMetadata<FontTraits> metadata{ {}, {}, fileData.size() };
    if (auto traits = GetFileTraits(fileData))
        metadata.Traits = std::move(*traits);

    return FontFile { 
        std::vector(fileData.begin(), fileData.end()), 
        std::move(metadata),
        DetectFormat(fileData), 
        FileSource::FileInMemory 
    };
}

FResult<FontData, AssetError> FontCodec::ParseFile(
    const FontFile& fontFile, IFontBackend& backend)
{
    return ParseFile(Core::MakeShared<FontFile>(fontFile), backend);
}

FResult<FontData, AssetError> FontCodec::ParseFile(
    Shared<FontFile> fontFile, IFontBackend& backend)
{
    if (!fontFile) 
        return LogAndReturnError(AssetError::InvalidParameters);

    auto handleRes = backend.CreateFontHandle(fontFile->GetData());
    if (!handleRes)
        return LogAndReturnError(handleRes.error());

    NativeFontHandle tempHandle = *handleRes;

    auto numGlyphsRes = backend.GetNumGlyphs(tempHandle);
    if (!numGlyphsRes)
        return LogAndReturnError(numGlyphsRes.error());

	auto metricsRes = backend.GetMetrics(tempHandle);
    if (!metricsRes)
		return LogAndReturnError(metricsRes.error());

	auto capabilitiesRes = backend.GetCapabilities(tempHandle);
	if (!capabilitiesRes)
		return LogAndReturnError(capabilitiesRes.error());

    auto destroyResult = backend.DestroyFontHandle(tempHandle);
    if (!destroyResult)
        FEATHER_LOG_WARN("Failed to destroy temporary font handle");

    FontData fontData = {};
    fontData.m_File = fontFile;

    if (auto& traits = fontFile->GetTraits())
    {
        fontData.m_FontFamily = traits->FontFamily;
        fontData.m_FontSubfamily = traits->FontSubfamily;
        fontData.m_Weight = traits->Weight;
        fontData.m_Style = traits->Style;
    }

	fontData.m_NumGlyphs = *numGlyphsRes;
	fontData.m_Metrics = *metricsRes;
    fontData.m_Capabilities = *capabilitiesRes;
    fontData.m_BackendType = backend.GetBackendType();
    fontData.m_Handle = nullptr;

    return fontData;
}

FResult<TraitsType, AssetError> FontCodec::GetFileTraits(
    std::span<const uint8_t> fontFiledata)
{
    if (fontFiledata.empty())
        return LogAndReturnError(AssetError::InvalidData);

    stbtt_fontinfo fontInfo = {};
    if (!stbtt_InitFont(&fontInfo, fontFiledata.data(), 0))
        return LogAndReturnError(AssetError::InvalidFileFormat);

    int nameLength = 0;
    const char* fontName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 1);

    std::string familyStr = "Unknown FontFamily";
    if (fontName && nameLength > 0)
        familyStr = std::string(fontName, static_cast<size_t>(nameLength));

    const char* subfamilyName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 2);

    std::string subFamilyStr = "Unknown SubFamily";
    if (subfamilyName && nameLength > 0)
        subFamilyStr = std::string(subfamilyName, static_cast<size_t>(nameLength));

    uint32_t numGlyphs = static_cast<uint32_t>(fontInfo.numGlyphs);

    uint8_t* fontDataPtr = const_cast<uint8_t*>(fontFiledata.data());
    stbtt_uint32 os2TableOffset = stbtt__find_table(fontDataPtr, 0, "OS/2");

    FontWeight weight = FontWeight::Normal;
    FontStyle style = FontStyle::Normal;

    if (os2TableOffset != 0)
    {
        const uint8_t* os2Table = fontFiledata.data() + os2TableOffset;

        uint16_t weightClass = (os2Table[4] << 8) | os2Table[5];
        weight = static_cast<FontWeight>(weightClass);

        uint16_t fsSelection = (os2Table[62] << 8) | os2Table[63];
        bool supportsItalic = (fsSelection & 0x0001) != 0;
        bool supportsOblique = (fsSelection & 0x0200) != 0;

        if (supportsItalic)
            style = FontStyle::Italic;
        else if (supportsOblique)
            style = FontStyle::Oblique;
    }

    FontMetrics metrics = {};

    auto headTableOffset = stbtt__find_table(fontDataPtr, 0, "head");
    if (headTableOffset != 0)
    {
        const uint8_t* head = fontFiledata.data() + headTableOffset;
        metrics.UnitsPerEm = static_cast<float>((head[18] << 8) | head[19]);
    }

    int ascent, descent, lineGap;
    stbtt_GetFontVMetrics(&fontInfo, &ascent, &descent, &lineGap);
    metrics.Ascent = static_cast<int16_t>(ascent);
    metrics.Descent = static_cast<int16_t>(descent);
    metrics.LineGap = static_cast<int16_t>(lineGap);

    auto unicodeRanges = ParseUnicodeRanges(fontFiledata);

    return FontTraits {
        .FontFamily = familyStr,
        .FontSubfamily = subFamilyStr,
        .Weight = weight,
        .Style = style,
        .RawMetrics = {
            .UnitsPerEm = static_cast<uint16_t>(metrics.UnitsPerEm),
            .Ascent = static_cast<int16_t>(metrics.Ascent),
            .Descent = static_cast<int16_t>(metrics.Descent),
            .LineGap = static_cast<int16_t>(metrics.LineGap),
        },
        .NumGlyphs = numGlyphs,
		.UnicodeRanges = std::move(unicodeRanges),
    };
}

std::vector<UnicodeRange> FontCodec::ParseUnicodeRanges(std::span<const uint8_t> data)
{
    std::vector<UnicodeRange> ranges;

    uint8_t* fontDataPtr = const_cast<uint8_t*>(data.data());
    stbtt_uint32 cmapOffset = stbtt__find_table(fontDataPtr, 0, "cmap");
    if (!cmapOffset)
        return ranges;

    const uint8_t* cmap = data.data() + cmapOffset;
    uint16_t numTables = (cmap[2] << 8) | cmap[3];

    // Find format 12 (full Unicode) or format 4 (BMP)
    const uint8_t* subtable = nullptr;
    uint16_t format = 0;

    for (uint16_t i = 0; i < numTables; ++i)
    {
        const uint8_t* record = cmap + 4 + i * 8;
        uint16_t platformID = (record[0] << 8) | record[1];
        uint16_t encodingID = (record[2] << 8) | record[3];
        uint32_t offset = (record[4] << 24) | (record[5] << 16) | (record[6] << 8) | record[7];

        const uint8_t* sub = cmap + offset;
        uint16_t fmt = (sub[0] << 8) | sub[1];

        if (platformID == 3) // Windows
        {
            if (encodingID == 10 && fmt == 12) // Unicode full repertoire
            {
                subtable = sub;
                format = 12;
                break;
            }
            else if (encodingID == 1 && fmt == 4 && format != 12) // Unicode BMP
            {
                subtable = sub;
                format = 4;
            }
        }
    }

    if (!subtable)
        return ranges;

    // Parse format 12 - sequential map
    if (format == 12)
    {
        uint32_t numGroups = (subtable[12] << 24) | (subtable[13] << 16) |
            (subtable[14] << 8) | subtable[15];

        ranges.reserve(numGroups);

        for (uint32_t i = 0; i < numGroups; ++i)
        {
            const uint8_t* group = subtable + 16 + i * 12;
            uint32_t startCode = (group[0] << 24) | (group[1] << 16) | (group[2] << 8) | group[3];
            uint32_t endCode = (group[4] << 24) | (group[5] << 16) | (group[6] << 8) | group[7];

            ranges.push_back({ startCode, endCode, "" });
        }
    }
    // Parse format 4 - segment mapping
    else if (format == 4)
    {
        uint16_t segCountX2 = (subtable[6] << 8) | subtable[7];
        uint16_t segCount = segCountX2 / 2;

        const uint8_t* endCodes = subtable + 14;
        const uint8_t* startCodes = endCodes + segCountX2 + 2;

        ranges.reserve(segCount);

        for (uint16_t i = 0; i < segCount; ++i)
        {
            uint16_t endCode = (endCodes[i * 2] << 8) | endCodes[i * 2 + 1];
            uint16_t startCode = (startCodes[i * 2] << 8) | startCodes[i * 2 + 1];

            // Skip sentinel
            if (endCode == 0xFFFF && startCode == 0xFFFF)
                continue;

            ranges.push_back({ startCode, endCode, "" });
        }
    }

    return ranges;
}

FontFormat FontCodec::DetectFormat(std::span<const uint8_t> data)
{
    if (data.size() < 4)
        return FontFormat::Unknown;

    // Magic byte patterns (big-endian)
    struct MagicPattern
    {
        uint32_t magic;
        FontFormat format;
    };

    static constexpr MagicPattern patterns[] = {
        {0x00010000, FontFormat::TrueType},
        {0x74727565, FontFormat::TrueType},  // 'true'
        {0x4F54544F, FontFormat::OpenType},  // 'OTTO'
        {0x774F4646, FontFormat::WOFF},      // 'wOFF'
        {0x774F4632, FontFormat::WOFF2},     // 'wOF2'
        {0x74746366, FontFormat::TTC},       // 'ttcf'
        {0x4F54434F, FontFormat::OTC},       // 'OTCO' (NEW)
    };

    uint32_t magic = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];

    for (const auto& pattern : patterns)
        if (magic == pattern.magic)
            return pattern.format;

    return FontFormat::Unknown;
}
    /*
    auto handleResult = backend.CreateFontHandle(fontFile.GetData());
    if (!handleResult)
        return LogAndReturnError(handleResult.error());

    NativeFontHandle tempHandle = *handleResult;

    auto traitsResult = backend.GetFontTraits(tempHandle);

    auto destroyResult = backend.DestroyFontHandle(tempHandle);
    if (!destroyResult)
        FEATHER_LOG_WARN("Failed to destroy temporary font handle");

    if (!traitsResult)
        return LogAndReturnError(traitsResult.error());

    FileMetadata<FontTraits> metadata = {};
    metadata.Size = fontFile.GetDataSize();
    metadata.Traits = std::move(*traitsResult);

    if (fontFile.GetSource() == FileSource::File) 
    {
        std::error_code ec = {};
        metadata.Path = fontFile.GetPath();
        metadata.LastModified = fs::last_write_time(metadata.Path, ec);
        if (ec) FEATHER_LOG_WARN("Could not get last write time for {}: {}", metadata.Path.string(), ec.message());
    }

    return metadata;
    */

/*
Core::FResult<FontTraits, AssetError> FontCodec::ParseFontTraits(
    std::span<const uint8_t> fontData, FontBackend rasterizerType)
{
    if (fontData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    stbtt_fontinfo fontInfo;
    if (!stbtt_InitFont(&fontInfo, fontData.data(), 0))
        return LogAndReturnError(AssetError::InvalidFileFormat);

    int nameLength = 0;
    const char* fontName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 1);

    std::string familyStr = "Unknown FontFamily";
    if (fontName && nameLength > 0)
        familyStr = std::string(fontName, static_cast<size_t>(nameLength));

    const char* subfamilyName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 2);

    //std::string subFamilyStr = "Regular";
    std::string subFamilyStr = "Unknown SubFamily";
    if (subfamilyName && nameLength > 0)
        subFamilyStr = std::string(subfamilyName, static_cast<size_t>(nameLength));

    uint32_t numGlyphs = static_cast<uint32_t>(fontInfo.numGlyphs);

    // Parse OS/2 table for capabilities using stb_truetype's table finder
    uint8_t* fontDataPtr = const_cast<uint8_t*>(fontData.data());
    stbtt_uint32 os2TableOffset = stbtt__find_table(fontDataPtr, 0, "OS/2");

    uint16_t weightMin = 400;
    uint16_t weightMax = 400;
    bool supportsItalic = false;
    bool supportsOblique = false;
    uint16_t widthMin = 100;
    uint16_t widthMax = 100;

    if (os2TableOffset != 0)
    {
        const uint8_t* os2Table = fontData.data() + os2TableOffset;
        uint32_t remainingSize = static_cast<uint32_t>(fontData.size()) - os2TableOffset;

        // Parse weight at offset 4
        if (remainingSize >= 6)
        {
            uint16_t weightClass = (os2Table[4] << 8) | os2Table[5];
            weightMin = weightClass;
            weightMax = weightClass;
        }

        // Parse width at offset 6
        if (remainingSize >= 8)
        {
            uint16_t widthClass = (os2Table[6] << 8) | os2Table[7];
            static constexpr uint16_t widthMapping[] = { 50, 62, 75, 87, 100, 112, 125, 150, 200 };
            if (widthClass >= 1 && widthClass <= 9)
            {
                widthMin = widthMapping[widthClass - 1];
                widthMax = widthMapping[widthClass - 1];
            }
        }

        // Parse fsSelection at offset 62 for style capabilities
        if (remainingSize >= 64)
        {
            uint16_t fsSelection = (os2Table[62] << 8) | os2Table[63];
            supportsItalic = (fsSelection & 0x0001) != 0;
            supportsOblique = (fsSelection & 0x0200) != 0;
        }
    }
    else
    {
        FEATHER_LOG_WARN("OS/2 table not found, using defaults");
    }

    // Check for variable font
    stbtt_uint32 fvarTableOffset = stbtt__find_table(fontDataPtr, 0, "fvar");
    bool isVariableFont = (fvarTableOffset != 0);

    if (isVariableFont)
        FEATHER_LOG_TRACE("Variable font detected");

    // TODO: Parse actual metrics from O/2 Table for each rasterizer, depending which one they use + fallbacks if not present
    auto fontBackend = CreateFontBackend(rasterizerType);

    if (!fontBackend)
        return LogAndReturnError(AssetError::FailedToCreateRasterizer, "Failed to cretate rasterizer");

    auto metricsResult = fontBackend->GetFontMetrics(fontData);

    if (!metricsResult)
        return LogAndReturnError(metricsResult.error());

    FontTraits traits
    {
        .FontFamily = std::move(familyStr),
        .FontSubfamily = std::move(subFamilyStr),
        .Metrics = metricsResult.value(),
        .NumGlyphs = numGlyphs,
        .Capabilities =
        {
            .WeightMin = weightMin,
            .WeightMax = weightMax,
            .SupportsItalic = supportsItalic,
            .SupportsOblique = supportsOblique,
            .WidthMin = widthMin,
            .WidthMax = widthMax,
            .IsVariableFont = isVariableFont
        }
    };

    return traits;
}
*/
    /*
    auto extension = path.extension().string();
    if (!IsExtensionSupported(extension))
        return LogAndReturnError(AssetError::UnsupportedFormat, extension);

    auto fileDataRes = ReadFile(path);
    if (!fileDataRes)
        return std::unexpected(fileDataRes.error());
    */

    //return LoadFromFileInMemory(fontFile->GetData(), backend);

/*
FResult<FontData, AssetError> FontCodec::LoadFromFileInMemory(
    Shared<FontFile>,
    IFontBackend& backend)
{
    if (fileData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    auto handleResult = backend.CreateFontHandle(fileData);
    if (!handleResult)
        return LogAndReturnError(handleResult.error());

    NativeFontHandle tempHandle = *handleResult;

    auto traitsResult = backend.GetFontTraits(tempHandle);

    auto destroyResult = backend.DestroyFontHandle(tempHandle);
    if (!destroyResult)
        FEATHER_LOG_WARN("Failed to destroy temporary font handle");

    if (!traitsResult)
        return LogAndReturnError(traitsResult.error());

    FontData fontData = {};
    fontData.m_File = MakeShared<FontFile>();
    
        fontData.m_File = MakeShared<FontFile>(),
        fontData.m_Traits = std::move(*traitsResult),
        fontData.m_BackendType = backend.GetBackendType(),
        fontData.m_Handle = nullptr
    
    fontData. = std::move(*traitsResult);
    fontData.FontFileData = std::vector<uint8_t>(fileData.begin(), fileData.end());
    fontData.BackendType = backend.GetBackendType();
    fontData.Handle = nullptr;  // Not loaded yet (lazy loading)

    FEATHER_LOG_TRACE("Loaded font ({}KB) - {} {} [{}]",
        fileData.size() / 1024,
        fontData.Traits.FontFamily,
        fontData.Traits.FontSubfamily,
        backend.GetBackendName());

    return fontData;
}
*/

/*
FResult<FontCodec::MetadataType, AssetError> FontCodec::GetFileMetadata(
    const fs::path& path,
    IFontBackend& backend)
{
    auto extension = path.extension().string();
    if (!IsExtensionSupported(extension))
        return LogAndReturnError(AssetError::UnsupportedFormat, extension);

    std::error_code ec;
    if (!fs::exists(path, ec))
        return LogAndReturnError(AssetError::FileNotFound, path.string(), ec.message());

    const auto fileSize = fs::file_size(path, ec);
    constexpr uintmax_t maxStreamSize = static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max());
    if (ec || fileSize == 0 || fileSize > maxStreamSize)
    {
        return LogAndReturnError("{} Empty or invalid file size {}, fs error {}",
            AssetError::InvalidFileSize, path.string(), ec.message());
    }

    std::vector<uint8_t> fileData(static_cast<size_t>(fileSize));

    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
            return LogAndReturnError(AssetError::UnableToOpenFile, path.string());

        if (!file.read(reinterpret_cast<char*>(fileData.data()), static_cast<std::streamsize>(fileSize)))
            return LogAndReturnError(AssetError::FileReadError, path.string());
    }

	auto metadataResult = GetFileInMemoryMetadata(fileData, backend);
    if (!metadataResult)
		return std::unexpected(metadataResult.error());

	metadataResult->Path = path;
	metadataResult->LastModified = fs::last_write_time(path, ec);
    if (ec) FEATHER_LOG_WARN("Could not get last write time for {}: {}", path.string(), ec.message());

    return *metadataResult;
}

FResult<FontCodec::MetadataType, AssetError> FontCodec::GetFileInMemoryMetadata(
    std::span<const std::uint8_t> fileData,
    IFontBackend& backend)
{
    if (fileData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    auto handleResult = backend.CreateFontHandle(fileData);
    if (!handleResult)
        return LogAndReturnError(handleResult.error());

    NativeFontHandle tempHandle = *handleResult;

    auto traitsResult = backend.GetFontTraits(tempHandle);

    auto destroyResult = backend.DestroyFontHandle(tempHandle);
    if (!destroyResult)
        FEATHER_LOG_WARN("Failed to destroy temporary font handle");

    if (!traitsResult)
        return LogAndReturnError(traitsResult.error());

    FileMetadata<FontTraits> metadata = {};
    metadata.Size = fileData.size();
    metadata.Traits = std::move(*traitsResult);

	return metadata;
}
/*


/*
#define FEATHER_ENABLE_STB_TRUETYPE
#ifdef FEATHER_ENABLE_STB_TRUETYPE
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb/stb_truetype.h>
#endif
*/

/*
FResult<FontData, AssetError> FontCodec::LoadFromFile(
    const std::filesystem::path& path, float fontSize, 
    FontWeight weight, FontStyle style, 
    FontQuality quality, FontBackend backend)
{
    FEATHER_LOG_TRACE("Loading font from file: {}", path.string());

    if (!IsExtensionSupported(path.extension().string()))
        return LogAndReturnError(AssetError::UnsupportedFormat, path.extension().string());

    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec)
        return LogAndReturnError(AssetError::FileNotFound, path.string());

    // Read file into memory
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open())
        return LogAndReturnError(AssetError::UnableToOpenFile, path.string());

    const auto fileSize = file.tellg();
    if (fileSize <= 0) {
        return LogAndReturnError("{} Empty or invalid file size {}",
            AssetError::InvalidFileSize, path.string());
    }

    std::vector<uint8_t> buffer(static_cast<size_t>(fileSize));
    file.seekg(0);
    file.read(reinterpret_cast<char*>(buffer.data()), fileSize);

    if (!file.good())
        return LogAndReturnError(AssetError::FileReadError, path.string());

    // Parse font data from memory
    return LoadFromFileInMemory(buffer, fontSize, weight, style, quality, backend);
}

FResult<FontData, AssetError> FontCodec::LoadFromFileInMemory(
    std::span<const uint8_t> data, float fontSize, 
    FontWeight weight, FontStyle style, 
    FontQuality quality, FontBackend backend)
{
    FEATHER_LOG_TRACE("Loading font from memory, size: {} bytes", data.size());

    if (data.empty())
        return LogAndReturnError(AssetError::InvalidData);

    // Parse font traits first
    auto traitsResult = ParseFontTraits(data, backend);
    if (!traitsResult)
        return LogAndReturnError("Failed to parse font traits {}", traitsResult.error());

    const auto& traits = traitsResult.value();
    FEATHER_LOG_TRACE("Parsed font: {} {}, {} glyphs",
        traits.FontFamily, traits.FontSubfamily, traits.NumGlyphs);

    auto finalWeight = traits.Capabilities.ClampWeight(weight);
	auto finalStyle = traits.Capabilities.SupportsStyle(style) ? style : FontStyle::Normal;

    if (finalWeight != weight)
    {
        FEATHER_LOG_TRACE("Font weight {} not supported, using {} instead",
            EnumToString<FontWeight>(weight), EnumToString(finalWeight));
    }

    if (finalStyle != style)
    {
        FEATHER_LOG_WARN("Font style {} not supported, using Normal instead",
            EnumToString(style));
    }

    FontData fontData
    {
        .FontFamily = traits.FontFamily,
        .FontSubfamily = traits.FontSubfamily,
        .Weight = finalWeight,
        .Style = finalStyle,
        .Metrics = traits.Metrics, // Will be set by rasterizer
        .RasterizerType = backend,
        .Quality = quality,
        .FontSize = fontSize,
        .FontWidth = 1.0f, // Default stretch
        .FontFileData = {data.begin(), data.end()},
        .Handle = nullptr
    };

    FEATHER_LOG_TRACE("Font loaded: {} {} at {}pt",
        fontData.FontFamily, fontData.FontSubfamily, fontData.FontSize);

    return fontData;
}

FResult<FileMetadata<FontTraits>, AssetError> FontCodec::GetFileMetadata(
    const std::filesystem::path& path, FontBackend rasterizer)
{
    FEATHER_LOG_TRACE("Getting font metadata: {}", path.string());

    if (!IsExtensionSupported(path.extension().string()))
        return LogAndReturnError(AssetError::UnsupportedFormat, path.extension().string());

    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec)
        return LogAndReturnError(AssetError::FileNotFound, path.string());

    const auto fileSize = std::filesystem::file_size(path, ec);
    if (ec)
        return LogAndReturnError(AssetError::InvalidFileSize, path.string());

    std::ifstream file(path, std::ios::binary);
    if (!file.is_open())
        return LogAndReturnError(AssetError::UnableToOpenFile, path.string());

    std::vector<uint8_t> buffer(static_cast<size_t>(fileSize));
    file.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(fileSize));

    if (!file.good())
        return LogAndReturnError(AssetError::FileReadError, path.string());

    return GetFileInMemoryMetadata(buffer, rasterizer);
}

FResult<FileMetadata<FontTraits>, AssetError> FontCodec::GetFileInMemoryMetadata(
    std::span<const uint8_t> data, FontBackend rasterizer)
{
    if (data.empty())
        return LogAndReturnError(AssetError::InvalidData);

    auto traitsResult = ParseFontTraits(data, rasterizer);
    if (!traitsResult)
        return LogAndReturnError(traitsResult.error(), "Failed to parse font traits {}");

    FileMetadata<FontTraits> metadata = {};
    metadata.Traits = std::move(traitsResult.value());
    metadata.Size = data.size();

    return metadata;
}

Core::FResult<FontTraits, AssetError> FontCodec::ParseFontTraits(
    std::span<const uint8_t> fontData, FontBackend rasterizerType)
{
    if (fontData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    stbtt_fontinfo fontInfo;
    if (!stbtt_InitFont(&fontInfo, fontData.data(), 0))
        return LogAndReturnError(AssetError::InvalidFileFormat);

    int nameLength = 0;
    const char* fontName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 1);

    std::string familyStr = "Unknown FontFamily";
    if (fontName && nameLength > 0)
        familyStr = std::string(fontName, static_cast<size_t>(nameLength));

    const char* subfamilyName = stbtt_GetFontNameString(&fontInfo, &nameLength,
        STBTT_PLATFORM_ID_MICROSOFT, STBTT_MS_EID_UNICODE_BMP,
        STBTT_MS_LANG_ENGLISH, 2);

	//std::string subFamilyStr = "Regular";
    std::string subFamilyStr = "Unknown SubFamily";
    if (subfamilyName && nameLength > 0)
        subFamilyStr = std::string(subfamilyName, static_cast<size_t>(nameLength));

    uint32_t numGlyphs = static_cast<uint32_t>(fontInfo.numGlyphs);

    // Parse OS/2 table for capabilities using stb_truetype's table finder
    uint8_t* fontDataPtr = const_cast<uint8_t*>(fontData.data());
    stbtt_uint32 os2TableOffset = stbtt__find_table(fontDataPtr, 0, "OS/2");

    uint16_t weightMin = 400;
    uint16_t weightMax = 400;
    bool supportsItalic = false;
    bool supportsOblique = false;
    uint16_t widthMin = 100;
    uint16_t widthMax = 100;

    if (os2TableOffset != 0)
    {
        const uint8_t* os2Table = fontData.data() + os2TableOffset;
        uint32_t remainingSize = static_cast<uint32_t>(fontData.size()) - os2TableOffset;

        // Parse weight at offset 4
        if (remainingSize >= 6)
        {
            uint16_t weightClass = (os2Table[4] << 8) | os2Table[5];
            weightMin = weightClass;
            weightMax = weightClass;
        }

        // Parse width at offset 6
        if (remainingSize >= 8)
        {
            uint16_t widthClass = (os2Table[6] << 8) | os2Table[7];
            static constexpr uint16_t widthMapping[] = { 50, 62, 75, 87, 100, 112, 125, 150, 200 };
            if (widthClass >= 1 && widthClass <= 9)
            {
                widthMin = widthMapping[widthClass - 1];
                widthMax = widthMapping[widthClass - 1];
            }
        }

        // Parse fsSelection at offset 62 for style capabilities
        if (remainingSize >= 64)
        {
            uint16_t fsSelection = (os2Table[62] << 8) | os2Table[63];
            supportsItalic = (fsSelection & 0x0001) != 0;
            supportsOblique = (fsSelection & 0x0200) != 0;
        }
    }
    else
    {
        FEATHER_LOG_WARN("OS/2 table not found, using defaults");
    }

    // Check for variable font
    stbtt_uint32 fvarTableOffset = stbtt__find_table(fontDataPtr, 0, "fvar");
    bool isVariableFont = (fvarTableOffset != 0);

    if (isVariableFont)
        FEATHER_LOG_TRACE("Variable font detected");

    // TODO: Parse actual metrics from O/2 Table for each rasterizer, depending which one they use + fallbacks if not present
    auto fontBackend = CreateFontBackend(rasterizerType);

    if (!fontBackend)
        return LogAndReturnError(AssetError::FailedToCreateRasterizer, "Failed to cretate rasterizer");

    auto metricsResult = fontBackend->GetFontMetrics(fontData);

    if (!metricsResult)
        return LogAndReturnError(metricsResult.error());

    FontTraits traits
    {
        .FontFamily = std::move(familyStr),
        .FontSubfamily = std::move(subFamilyStr),
		.Metrics = metricsResult.value(),
        .NumGlyphs = numGlyphs,
        .Capabilities =
        {
            .WeightMin = weightMin,
            .WeightMax = weightMax,
            .SupportsItalic = supportsItalic,
            .SupportsOblique = supportsOblique,
            .WidthMin = widthMin,
            .WidthMax = widthMax,
            .IsVariableFont = isVariableFont
        }
    };

    return traits;
}
*/