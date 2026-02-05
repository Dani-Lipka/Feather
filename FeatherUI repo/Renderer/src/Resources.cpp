#include "Feather/Rendering/Resources.h"

#include "Feather/Renderer.h"

using namespace Feather::Core;
using namespace Feather::Rendering;
using namespace Feather::Rendering::Resources;

FResult<TextureHandle, RendererError> Feather::Rendering::Resources::LoadTextureFromFile(const std::filesystem::path& path,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV,
	bool generateMips)
{
	return {};
	//return Renderer::Instance().GetResourceManager().GetTextureManager().LoadFromFile(path, format, filter, wrapU, wrapV, generateMips);
}

FResult<TextureHandle, RendererError> Feather::Rendering::Resources::LoadTextureFromMemory(const std::vector<uint8_t>& encodedData,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV,
	bool generateMips)
{
	return {};
	//return Renderer::Instance().GetResourceManager().GetTextureManager().LoadFromMemory(encodedData, format, filter, wrapU, wrapV, generateMips);
}

FResult<TextureHandle, RendererError> Feather::Rendering::Resources::LoadTextureFromData(std::span<const uint8_t> data,
	uint32_t width, uint32_t height, uint32_t channels,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV,
	bool generateMips)
{
	return {};
	//return Renderer::Instance().GetResourceManager().LoadTextureFromData(data.data(), data.size(), width, height, channels, format, filter, wrapU, wrapV, generateMips);
}

FResult<Shared<Texture2D>, RendererError> Feather::Rendering::Resources::GetTexture(TextureHandle handle)
{
	return {};
	//return Renderer::Instance().GetResourceManager().GetTextureManager().GetTexture(handle);
}

void Feather::Rendering::Resources::RemoveTexture(TextureHandle handle)
{
	return;
	//Renderer::Instance().GetResourceManager().GetTextureManager().RemoveTexture(handle);
}
