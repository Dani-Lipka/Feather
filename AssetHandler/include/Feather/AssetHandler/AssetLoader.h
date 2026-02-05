#pragma once

#include "AssetError.h"
#include "Feather/Core/Result.h"
#include "Feather/Core/SmartPointers.h"

#include <type_traits>
#include <utility>
#include <filesystem>
#include <span>

namespace Feather::AssetHandler
{
	template<typename T, typename AssetType>
	concept AssetReturnType =
		std::same_as<T, Core::Shared<AssetType>> ||
		std::same_as<T, typename AssetType::InstanceIDProvider::InstanceID_t>;

	template<typename CodecType, typename AssetType_, typename DescType_,
		typename ReturnType = Core::Shared<typename CodecType::AssetType>>
	class AssetLoader
	{
	public:
		using FileType = typename CodecType::FileType;
		using AssetDataType = typename CodecType::AssetDataType;  // Define it here instead
		using AssetType = AssetType_;
		using DescType = DescType_;

		// Static assert to enforce constraint
		static_assert(AssetReturnType<ReturnType, AssetType>,
			"ReturnType must be either Core::Shared<AssetType> or AssetHandle");

		explicit AssetLoader() = default;
		virtual ~AssetLoader() = default;

	public:
		template<typename... Args>
		Core::FResult<ReturnType, AssetError> LoadFromFile(
			const std::filesystem::path& filePath, DescType desc, Args&&... args)
		{
			auto fileRes = LoadAssetFile(filePath);
			if (!fileRes)
				return std::unexpected(fileRes.error());
			
			auto dataRes = CreateAssetData(*fileRes, std::forward<Args>(args)...);
			if (!dataRes)
				return std::unexpected(dataRes.error());

			auto assetRes = CreateAsset(std::move(*dataRes), desc);
			if (!assetRes)
				return std::unexpected(assetRes.error());

			return ConvertToReturnType(*assetRes);
		}

		template<typename... Args>
		Core::FResult<ReturnType, AssetError> LoadFromFileInMemory(
			std::span<const uint8_t> fileData, DescType desc, Args&&... args)
		{
			auto fileRes = LoadAssetFileFromMemory(fileData);
			if (!fileRes)
				return std::unexpected(fileRes.error());

			auto dataRes = CreateAssetData(*fileRes, std::forward<Args>(args)...);
			if (!dataRes)
				return std::unexpected(dataRes.error());

			auto assetRes = CreateAsset(std::move(*dataRes), desc);
			if (!assetRes)
				return std::unexpected(assetRes.error());

			return ConvertToReturnType(*assetRes);
		}

	protected:
		ReturnType ConvertToReturnType(Core::Shared<AssetType> asset)
		{
			if constexpr (std::same_as<ReturnType, Core::Shared<AssetType>>)
				return asset;
			else
				return asset->GetInstanceID();
		}

		Core::FResult<Core::Shared<FileType>, AssetError> LoadAssetFile(
			const std::filesystem::path& filePath)
		{
			auto fileRes = CodecType::LoadFromFile(filePath);
			if (!fileRes)
				return std::unexpected(fileRes.error());

			return this->StoreAssetFile(std::move(*fileRes));
		}

		Core::FResult<Core::Shared<FileType>, AssetError> LoadAssetFileFromMemory(
			std::span<const uint8_t> fileData)
		{
			auto fileRes = CodecType::LoadFromFileInMemory(fileData);
			if (!fileRes)
				return std::unexpected(fileRes.error());

			return this->StoreAssetFile(std::move(*fileRes));
		}

		template<typename... Args>
		Core::FResult<Core::Shared<AssetDataType>, AssetError> CreateAssetData(
			Core::Shared<FileType> file, Args&&... args)
		{
			auto dataRes = CodecType::ParseFile(file, std::forward<Args>(args)...);
			if (!dataRes)
				return std::unexpected(dataRes.error());

			return this->StoreAssetData(std::move(*dataRes));
		}

		Core::FResult<Core::Shared<AssetType>, AssetError> CreateAsset(
			Core::Shared<AssetDataType> assetData, const DescType& desc)
		{
			//TODO: Hash Desc and pass as param
			return this->StoreAsset(AssetType{ assetData, desc });
		}

		virtual Core::Shared<FileType> StoreAssetFile(FileType&& file)
		{
			return Core::MakeShared<FileType>(std::move(file));
		}

		virtual Core::Shared<AssetDataType> StoreAssetData(AssetDataType&& assetData)
		{
			return Core::MakeShared<AssetDataType>(std::move(assetData));
		}

		virtual Core::Shared<AssetType> StoreAsset(AssetType&& asset)
		{
			return Core::MakeShared<AssetType>(std::move(asset));
		}
	};
}


/*
static auto GetFileMetadata(Args&&... args)
	-> decltype(CodecType::GetFileMetadata(std::forward<Args>(args)...))
{
	return CodecType::GetFileMetadata(std::forward<Args>(args)...);
}
*/

/// @brief Load asset from file - signature matches CodecType::LoadFromFile
/// For FontCodec: LoadFromFile(path, IFontBackend)
/// For ImageCodec: LoadFromFile(path)
/*
template<typename... Args>
Core::FResult<Core::Shared<AssetType>, AssetError> LoadFromFile(Args&&... args)
{
	auto result = CodecType::LoadFromFile(std::forward<Args>(args)...);
	if (!result)
		return std::unexpected(result.error());

	// TODO: Generate hash from file metadata for caching or pass Metdata and let Store handle hashing
	return this->Store(std::move(result.value()), 0); // Fallback hash
}
*/

/// @brief Load asset from file in memory - signature matches CodecType::LoadFromFileInMemory
/// For FontCodec: LoadFromFile(fileData, fontSize=12.0f, weight=Normal, style=Normal, quality=ClearType, backend=Auto)
/// For ImageCodec: LoadFromFile(fileData)
/// 
/*
template<typename... Args>
Core::FResult<Core::Shared<AssetType>, AssetError> LoadFromFileInMemory(Args&&... args)
{
	auto result = CodecType::LoadFromFileInMemory(std::forward<Args>(args)...);
	if (!result)
		return std::unexpected(result.error());

	// Generate hash from memory data for caching
	uint64_t hash = 0; // Simple hash, can be improved
	return this->Store(std::move(result.value()), hash);
}


/// @brief Get file metadata - signature matches CodecType::GetFileMetadata
template<typename... Args>
static auto GetFileMetadata(Args&&... args)
	-> decltype(CodecType::GetFileMetadata(std::forward<Args>(args)...))
{
	return CodecType::GetFileMetadata(std::forward<Args>(args)...);
}

/// @brief Get file in memory metadata - signature matches CodecType::GetFileInMemoryMetadata
template<typename... Args>
static auto GetFileInMemoryMetadata(Args&&... args)
	-> decltype(CodecType::GetFileInMemoryMetadata(std::forward<Args>(args)...))
{
	return CodecType::GetFileInMemoryMetadata(std::forward<Args>(args)...);
}
*/

// TODO: Interface for future AssetCache integration
// Will be overriden AssetCache to store loaded assets
