#pragma once

#include "Texture2D.h"
#include "ErrorCodes.h"
#include "Feather/Core/Result.h"

namespace Feather::Rendering::Resources
{
	[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromFile(const std::filesystem::path& path,
		TextureFormat format = TextureFormat::Auto,
		TextureFilter filter = TextureFilter::Linear,
		TextureWrap wrapU = TextureWrap::Repeat,
		TextureWrap wrapV = TextureWrap::Repeat,
		bool generateMips = true);

	[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromMemory(const std::vector<uint8_t>& encodedData,
		TextureFormat format = TextureFormat::Auto,
		TextureFilter filter = TextureFilter::Linear,
		TextureWrap wrapU = TextureWrap::Repeat,
		TextureWrap wrapV = TextureWrap::Repeat,
		bool generateMips = true);

    // 1. Core void* function
    [[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromData(std::span<const uint8_t> data,
        uint32_t width, uint32_t height, uint32_t channels,
		TextureFormat format = TextureFormat::Auto,
        TextureFilter filter = TextureFilter::Linear,
        TextureWrap wrapU = TextureWrap::Repeat,
        TextureWrap wrapV = TextureWrap::Repeat,
        bool generateMips = true);

	[[nodiscard]] Core::FResult<Core::Shared<Texture2D>, RendererError> GetTexture(TextureHandle handle);

	void RemoveTexture(TextureHandle handle);
}