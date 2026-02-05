#include "Feather/AssetHandler/ImageCodec.h"
#include "Feather/Core/Logger.h"

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::AssetHandler;
using namespace Feather::AssetHandler::Codecs;

#define FEATHER_ENABLE_STB_IMAGE

#ifdef FEATHER_ENABLE_STB_IMAGE
#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>
#endif

using TraitsType = ImageCodec::TraitsType;

namespace fs = std::filesystem;

FResult<ImageFile, AssetError> ImageCodec::LoadFromFile(const fs::path& filePath)
{
    auto extension = filePath.extension().string();
    if (!IsExtensionSupported(extension))
        return LogAndReturnError(AssetError::UnsupportedFormat, extension);

    auto fileDataRes = ReadFile(filePath);
    if (!fileDataRes)
        return std::unexpected(fileDataRes.error());

    FileMetadata<ImageTraits> metadata{ filePath, fs::last_write_time(filePath), fileDataRes->size()};
    if (auto traits = GetFileTraits(*fileDataRes))
        metadata.Traits = std::move(*traits);

    auto format = DetectFormat(*fileDataRes);

    return ImageFile { 
        std::move(*fileDataRes), 
        std::move(metadata), 
        format,
        FileSource::File 
    };
}

FResult<ImageFile, AssetError> ImageCodec::LoadFromFileInMemory(
    std::span<const std::uint8_t> fileData)
{
    if (fileData.empty())
        return LogAndReturnError(AssetError::InvalidData);

    auto traitsRes = GetFileTraits(fileData);
    if (!traitsRes)
        return std::unexpected(traitsRes.error());

    FileMetadata<ImageTraits> metadata{ {}, {}, fileData.size() };
    if (auto traits = GetFileTraits(fileData))
        metadata.Traits = std::move(*traits);

    return ImageFile{ 
        std::vector(fileData.begin(), fileData.end()),
        std::move(metadata),
		DetectFormat(fileData),
        FileSource::FileInMemory 
    };
}

FResult<ImageData, AssetError> ImageCodec::ParseFile(Shared<ImageFile> imageFile)
{
    if (!imageFile)
        return LogAndReturnError(AssetError::InvalidParameters);

    // Load image from memory using STB
    int width, height, channels;
    stbi_uc* pixels = stbi_load_from_memory(
        imageFile->GetData().data(), static_cast<int>(imageFile->GetSize()),
        &width, &height, &channels, 0);

    if (!pixels)
        return std::unexpected(AssetError::FileCorrupted);

    // Create ImageData
    ImageData imageData = {};
    imageData.m_File = imageFile;

    if (auto& traits = imageFile->GetTraits())
    {
        imageData.m_Width = traits->Width;
        imageData.m_Height = traits->Height;
        imageData.m_Channels = traits->Channels;
    }

    const size_t pixelDataSize = static_cast<size_t>(width) * height * channels;
    imageData.m_Pixels.assign(pixels, pixels + pixelDataSize);

    // Free STB memory
    stbi_image_free(pixels);

    return imageData;
}

FResult<ImageData, AssetError> ImageCodec::ParseFile(
    const ImageFile& imageFile)
{
    return ParseFile(Core::MakeShared<ImageFile>(imageFile));
}

FResult<TraitsType, AssetError> ImageCodec::GetFileTraits(
    std::span<const uint8_t> imageFileData)
{
    int width = 0, height = 0, channels = 0;
    if (!stbi_info_from_memory(
        imageFileData.data(), static_cast<int>(imageFileData.size()),
        &width, &height, &channels))
    {
        return std::unexpected(AssetError::FileCorrupted);
    }

    return ImageTraits{
        .Width = static_cast<uint32_t>(width),
        .Height = static_cast<uint32_t>(height),
        .Channels = static_cast<uint8_t>(channels),
    };
}

ImageFormat ImageCodec::DetectFormat(std::span<const uint8_t> data)
{
    if (data.size() < 2)
        return ImageFormat::Unknown;

    // Magic byte patterns
    struct MagicPattern
    {
        const uint8_t* bytes;
        size_t length;
        ImageFormat format;
    };

    static const uint8_t JPEG_MAGIC[] = { 0xFF, 0xD8, 0xFF };
    static const uint8_t PNG_MAGIC[] = { 0x89, 0x50, 0x4E, 0x47 };
    static const uint8_t GIF_MAGIC[] = { 0x47, 0x49, 0x46, 0x38 };
    static const uint8_t BMP_MAGIC[] = { 0x42, 0x4D };
    static const uint8_t PSD_MAGIC[] = { 0x38, 0x42, 0x50, 0x53 };
    static const uint8_t HDR_MAGIC[] = { '#', '?', 'R', 'A', 'D', 'I', 'A', 'N', 'C', 'E' };
    static const uint8_t HDR_MAGIC2[] = { '#', '?', 'R', 'G', 'B', 'E' };

    static const MagicPattern patterns[] = {
        {PNG_MAGIC, sizeof(PNG_MAGIC), ImageFormat::PNG},
        {JPEG_MAGIC, sizeof(JPEG_MAGIC), ImageFormat::JPEG},
        {GIF_MAGIC, sizeof(GIF_MAGIC), ImageFormat::GIF},
        {PSD_MAGIC, sizeof(PSD_MAGIC), ImageFormat::PSD},
        {BMP_MAGIC, sizeof(BMP_MAGIC), ImageFormat::BMP},
        {HDR_MAGIC, sizeof(HDR_MAGIC), ImageFormat::HDR},
        {HDR_MAGIC2, sizeof(HDR_MAGIC2), ImageFormat::HDR},
    };

    // Check patterns
    for (const auto& pattern : patterns)
    {
        if (data.size() >= pattern.length &&
            std::memcmp(data.data(), pattern.bytes, pattern.length) == 0)
        {
            return pattern.format;
        }
    }

    // PNM: P1-P6
    if (data[0] == 'P' && data[1] >= '1' && data[1] <= '6')
        return ImageFormat::PNM;

    // TGA: Check footer
    if (data.size() >= 26)
    {
        size_t footerOffset = data.size() - 18;
        if (std::memcmp(&data[footerOffset], "TRUEVISION-XFILE", 16) == 0)
            return ImageFormat::TGA;
    }

    return ImageFormat::Unknown;
}

/*
FResult<ImageData, AssetError> ImageCodec::LoadFromFile(const std::filesystem::path& path)
{
#ifndef FEATHER_ENABLE_STB_IMAGE
    return std::unexpected(AssetError::UnsupportedFormat);
#else
    // Check if file exists
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || ec)
    {
        return std::unexpected(AssetError::FileNotFound);
    }

    // Check supported extension
    auto extension = path.extension().string();
    if (!IsExtensionSupported(extension))
    {
        return std::unexpected(AssetError::UnsupportedFormat);
    }

    // Load image using STB
    int width, height, channels;
    stbi_uc* pixels = stbi_load(path.string().c_str(), &width, &height, &channels, 0);

    if (!pixels)
    {
        return std::unexpected(AssetError::FileCorrupted);
    }

    // Create ImageData
    ImageData imageData;
    imageData.Width = static_cast<uint32_t>(width);
    imageData.Height = static_cast<uint32_t>(height);
    imageData.Channels = static_cast<uint8_t>(channels);

    // Copy pixel data
    const size_t pixelDataSize = static_cast<size_t>(width) * height * channels;
    imageData.Pixels.resize(pixelDataSize);
    std::copy(pixels, pixels + pixelDataSize, imageData.Pixels.begin());

    // Free STB memory
    stbi_image_free(pixels);

    return imageData;
#endif
}

FResult<ImageData, AssetError> ImageCodec::LoadFromFileInMemory(std::span<const std::uint8_t> data)
{
#ifndef FEATHER_ENABLE_STB_IMAGE
    return std::unexpected(AssetError::UnsupportedFormat);
#else
    if (data.empty())
    {
        return std::unexpected(AssetError::InvalidParameters);
    }

    // Load image from memory using STB
    int width, height, channels;
    stbi_uc* pixels = stbi_load_from_memory(
        data.data(), static_cast<int>(data.size()),
        &width, &height, &channels, 0);

    if (!pixels)
        return std::unexpected(AssetError::FileCorrupted);

    // Create ImageData
    ImageData imageData;
    imageData.Width = static_cast<uint32_t>(width);
    imageData.Height = static_cast<uint32_t>(height);
    imageData.Channels = static_cast<uint8_t>(channels);

    // Copy pixel data
    const size_t pixelDataSize = static_cast<size_t>(width) * height * channels;
    imageData.Pixels.resize(pixelDataSize);
    std::copy(pixels, pixels + pixelDataSize, imageData.Pixels.begin());

    // Free STB memory
    stbi_image_free(pixels);

    return imageData;
#endif
}

FResult<MetadataType, AssetError> ImageCodec::GetFileMetadata(const std::filesystem::path& path)
{
    // Check if file exists
    std::error_code ec;
    if (!std::filesystem::exists(path, ec))
    {
        return std::unexpected(AssetError::FileNotFound);
    }

    // Check supported extension
    auto extension = path.extension().string();
    if (!IsExtensionSupported(extension))
    {
        return std::unexpected(AssetError::UnsupportedFormat);
    }

    auto lastWrite = std::filesystem::last_write_time(path, ec);
    auto fileSize = std::filesystem::file_size(path, ec);

    // Create metadata manually
    FileMetadata<ImageTraits> baseMetadata(path, lastWrite, fileSize);

    // Extract image-specific traits
#ifdef FEATHER_ENABLE_STB_IMAGE
    int width, height, channels;
    if (stbi_info(path.string().c_str(), &width, &height, &channels))
    {
        ImageTraits traits;
        traits.Width = static_cast<uint32_t>(width);
        traits.Height = static_cast<uint32_t>(height);
        traits.Channels = static_cast<uint8_t>(channels);

        baseMetadata.Traits = traits;
    }
    else
    {
        // Couldn't read header - file might be corrupted
        return std::unexpected(AssetError::FileCorrupted);
    }
#else
            // Without STB, we can't extract image metadata
    return std::unexpected(AssetError::UnsupportedFormat);
#endif

    return baseMetadata;
}

FResult<MetadataType, AssetError> ImageCodec::GetFileInMemoryMetadata(std::span<const std::uint8_t> data)
{
    if (data.empty())
    {
        return std::unexpected(AssetError::InvalidParameters);
    }

#ifdef FEATHER_ENABLE_STB_IMAGE
    int width, height, channels;
    if (stbi_info_from_memory(data.data(), static_cast<int>(data.size()), &width, &height, &channels))
    {
        FileMetadata<ImageTraits> metadata;
        // No file path/timestamp for memory data
        metadata.Size = data.size();

        ImageTraits traits;
        traits.Width = static_cast<uint32_t>(width);
        traits.Height = static_cast<uint32_t>(height);
        traits.Channels = static_cast<uint8_t>(channels);

        metadata.Traits = traits;
        return metadata;
    }
    else
    {
        return std::unexpected(AssetError::FileCorrupted);
    }
#else
    return std::unexpected(AssetError::UnsupportedFormat);
#endif
}
*/