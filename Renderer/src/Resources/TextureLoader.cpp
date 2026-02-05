#include "Feather/Rendering/TextureLoader.h"

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Rendering;
using namespace Feather::AssetHandler;

namespace fs = std::filesystem;

template<typename ReturnType>
Core::FResult<ReturnType, AssetError> TextureLoaderT<ReturnType>::LoadFromPixels(
    std::span<const std::uint8_t> pixels,
    uint32_t width, uint32_t height, uint8_t channels,
    const TextureDesc& desc)
{
    auto imageData = ImageData(width, height, channels);
    std::copy(pixels.begin(), pixels.end(), imageData.m_Pixels.begin());

    auto sharedData = this->StoreAssetData(std::move(imageData));

    return this->StoreAsset(Texture2D{ sharedData, desc });
}