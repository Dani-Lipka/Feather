#pragma once

#include "BaseCodec.h"

#include "FileMetadata.h"
#include "ImageData.h"

#include <span>

namespace Feather::AssetHandler::Codecs
{
	class ImageCodec : public BaseCodec
    {
    public:
        using FileType = ImageFile;
        using AssetDataType = ImageData;
        using TraitsType = ImageTraits;
        using MetadataType = FileMetadata<TraitsType>;

        static Core::FResult<ImageFile, AssetError> LoadFromFile(
            const std::filesystem::path& filePath);

        static Core::FResult<ImageFile, AssetError> LoadFromFileInMemory(
            std::span<const uint8_t> fileData);

        static Core::FResult<ImageData, AssetError> ParseFile(
            Core::Shared<ImageFile> imageFile);

        // FontData owns FontFile
        static Core::FResult<ImageData, AssetError> ParseFile(
            const ImageFile& imgeFile);

        // Runtime helper that returns the supported extensions
        static constexpr std::array<std::string_view, 10> GetSupportedExtensions() noexcept
        {
            return { ".png", ".jpg", ".jpeg", ".bmp", ".tga", ".gif", ".hdr", ".pic", ".psd", ".pnm" };
        }

        static constexpr bool IsExtensionSupported(std::string_view ext) noexcept
        {
            return BaseCodec::IsExtensionSupported(ext, GetSupportedExtensions());
        }

        static constexpr std::string_view GetCodecName() { return "STB Image"; }
        static constexpr std::string_view GetCodecVersion() { return "STB Image 2.28"; }

    private:
        static ImageFormat DetectFormat(std::span<const uint8_t> data);
        static Core::FResult<TraitsType, AssetError> GetFileTraits(std::span<const uint8_t> imageFileData);
    };

} // namespace AssetHandler::Codecs
