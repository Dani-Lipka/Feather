#pragma once

#include "Feather/AssetHandler/AssetLoader.h"
#include "Feather/AssetHandler/ImageCodec.h"

#include "Texture2D.h"

namespace Feather::Rendering
{
	template<typename ReturnType = Core::Shared<Texture2D>>
	class TextureLoaderT : private AssetHandler::AssetLoader<
		AssetHandler::Codecs::ImageCodec, Texture2D, TextureDesc, ReturnType>
	{
	public:
		static_assert(AssetHandler::AssetReturnType<ReturnType, Texture2D>,
			"ReturnType must be either Core::Shared<Texture2D> or Texture2DHandle");

	private:
		using Base = AssetHandler::AssetLoader<AssetHandler::Codecs::ImageCodec, Texture2D, TextureDesc, ReturnType>;
		using Base::LoadFromFile;
		using Base::LoadFromFileInMemory;

	protected:
		//using Base::TraitsType;
		using Base::FileType;
		using Base::AssetDataType;  // Define it here instead
		using Base::AssetType;
		using Base::DescType;
	public:
		using Base::AssetLoader;
		virtual ~TextureLoaderT() = default;

		Core::FResult<ReturnType, AssetHandler::AssetError> LoadFromPixels(
			std::span<const std::uint8_t> pixels,
			uint32_t width, uint32_t height, uint8_t channels,
			const TextureDesc& desc = TextureDesc{});

		Core::FResult<ReturnType, AssetHandler::AssetError> CreateSolid(uint32_t width, uint32_t height,
			Color color)
		{
			return {};
		}
	};
}