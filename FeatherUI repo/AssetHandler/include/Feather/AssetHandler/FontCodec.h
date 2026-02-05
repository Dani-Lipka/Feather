#pragma once

#include "BaseCodec.h"

#include "AssetError.h"
#include "Feather/Core/Result.h"

#include "FontData.h"

#include <span>
#include <vector>

namespace Feather::AssetHandler
{
	class IFontBackend;
}

namespace Feather::AssetHandler::Codecs
{
	class FontCodec : public BaseCodec
	{
	public:
		using FileType = FontFile;
		using AssetDataType = FontData;
		using TraitsType = FontTraits;
		using MetadataType = FileMetadata<TraitsType>;

		static Core::FResult<FontFile, AssetError> LoadFromFile(
			const std::filesystem::path& filePath);

		static Core::FResult<FontFile, AssetError> LoadFromFileInMemory(
			std::span<const uint8_t> fileData);

		static Core::FResult<FontData, AssetError> ParseFile(
			Core::Shared<FontFile> fontFile, IFontBackend& backend);

		// FontData owns FontFile
		static Core::FResult<FontData, AssetError> ParseFile(
			const FontFile& fontFile, IFontBackend& backend);

		//static Core::FResult<MetadataType, AssetError> GetFileMetadata(
		//	const FontFile& fontFile);

		static constexpr std::array<std::string_view, 4> GetSupportedExtensions() noexcept
		{
			return { ".ttf", ".otf", ".woff", ".woff2" };
		}

		static constexpr bool IsExtensionSupported(std::string_view ext) noexcept
		{
			return BaseCodec::IsExtensionSupported(ext, GetSupportedExtensions());
		}

		static constexpr std::string_view GetCodecName() { return "Font Codec"; }
		static constexpr std::string_view GetCodecVersion() { return "1.0"; }
	private:
		static FontFormat DetectFormat(std::span<const uint8_t> data);

		static std::vector<UnicodeRange> ParseUnicodeRanges(std::span<const uint8_t> data);

		static Core::FResult<TraitsType, AssetError> GetFileTraits(std::span<const uint8_t> data);
	};
}

/*
static Core::FResult<FontData, AssetError> LoadFromFileInMemory(
	std::span<const uint8_t> fileData,
	IFontBackend& backend);
*/

/*
static Core::FResult<MetadataType, AssetError> GetFileMetadata(
	const std::filesystem::path& path,
	IFontBackend& backend);

static Core::FResult<MetadataType, AssetError> GetFileInMemoryMetadata(
	std::span<const std::uint8_t> fileData,
	IFontBackend& backend);
*/