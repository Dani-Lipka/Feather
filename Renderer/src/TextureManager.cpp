/*
#include "Feather/Rendering/TextureManager.h"
#include "Feather/Core/Logger.h"

#include "Feather/Rendering/GraphicsBackend.h"

using namespace Feather::Core;
using namespace Feather::Rendering;


TextureManager::TextureManager(Core::Shared<GraphicsBackend> graphicsBackend)
	: m_GraphicsBackend(std::move(graphicsBackend))
{
	FEATHER_LOG_TRACE("TextureManager Initialized");
}

FResult<TextureHandle, RendererError> TextureManager::LoadFromFile(const std::filesystem::path& path,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV, bool generateMips)
{
	FEATHER_LOG_TRACE("Load from file {}", path.string());

	if (!std::filesystem::exists(path))
	{
		FEATHER_LOG_ERROR("File does not exist: {}", path.string());
		return std::unexpected(RendererError::FileNotFound);
	}

	// Get or create image data (level 1 cache)
	auto imageDataResult = GetOrCreateImageData(TextureData(path));
	if (!imageDataResult)
	{
		FEATHER_LOG_ERROR("Failed to load image data from file: {}", path.string());
		return std::unexpected(imageDataResult.error());
	}

	// Create descriptor
	auto descriptor = TextureDescriptor(*imageDataResult, format, filter, wrapU, wrapV, generateMips, 0, 0);

	// Load texture using descriptor (level 2 cache)
	return LoadTexture(descriptor);
}

FResult<TextureHandle, RendererError> TextureManager::LoadFromMemory(const std::vector<uint8_t>& encodedData,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV, bool generateMips)
{
	FEATHER_LOG_TRACE("Loaded from memory {} bytes", encodedData.size());

	if (encodedData.empty())
	{
		FEATHER_LOG_ERROR("Empty encoded data");
		return std::unexpected(RendererError::InvalidData);
	}

	// Get or create image data (level 1 cache)
	auto imageDataResult = GetOrCreateImageData(TextureData(std::vector<uint8_t>(encodedData)));
	if (!imageDataResult)
	{
		FEATHER_LOG_ERROR("Failed to load image data from memory");
		return std::unexpected(imageDataResult.error());
	}

	auto descriptor = TextureDescriptor(*imageDataResult, format, filter, wrapU, wrapV, generateMips, 0, 0);

	// Load texture using descriptor (level 2 cache)
	return LoadTexture(descriptor);
}

FResult<TextureHandle, RendererError> TextureManager::LoadTextureFromData(const void* data, size_t dataSize,
	uint32_t width, uint32_t height, uint32_t channels,
	TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV, bool generateMips)
{
	FEATHER_LOG_TRACE("Load from data {}x{} with {} channels", width, height, channels);

	if (!data)
	{
		FEATHER_LOG_ERROR("Invalid data pointer");
		return std::unexpected(RendererError::InvalidData);
	}

	if (width == 0 || height == 0)
	{
		FEATHER_LOG_ERROR("Invalid dimensions: {}x{}", width, height);
		return std::unexpected(RendererError::InvalidDimensions);
	}

	// Calculate expected size
	uint32_t expectedSize = width * height * channels;
	if (dataSize < expectedSize)
	{
		FEATHER_LOG_ERROR("Data size mismatch. Expected: {}, Got: {}", expectedSize, dataSize);
		return std::unexpected(RendererError::DataSizeMismatch);
	}

	// Convert void* to vector for internal processing
	const uint8_t* byteData = static_cast<const uint8_t*>(data);
	std::vector<uint8_t> pixelVector(byteData, byteData + expectedSize);

	// Get or create image data (level 1 cache)
	auto imageDataResult = GetOrCreateImageData(TextureData(pixelVector, width, height, channels));
	if (!imageDataResult)
	{
		FEATHER_LOG_ERROR("Failed to create image data from pixels");
		return std::unexpected(imageDataResult.error());
	}

	// Create descriptor
	auto descriptor = TextureDescriptor(*imageDataResult, format, filter, wrapU, wrapV, generateMips, 0, 0);

	// Load texture using descriptor (level 2 cache)
	return LoadTexture(descriptor);
}

FResult<TextureHandle, RendererError> TextureManager::LoadTexture(const TextureDescriptor& descriptor)
{
	// Check level 2 cache first (GPU texture cache)
	{
		std::shared_lock lock{ m_TextureCacheMutex };
		auto it = m_TextureCache.find(descriptor);
		if (it != m_TextureCache.end() && it->second.IsValid())
		{
			FEATHER_LOG_TRACE("Found texture in GPU cache");
			return it->second;
		}
	}

	// Create new GPU texture
	auto handleResult = CreateTextureFromDescriptor(descriptor);
	if (!handleResult)
	{
		FEATHER_LOG_ERROR("Failed to create GPU texture");
		return std::unexpected(handleResult.error());
	}

	// Cache it (level 2)
	{
		std::unique_lock lock{ m_TextureCacheMutex };
		m_TextureCache[descriptor] = *handleResult;
	}

	FEATHER_LOG_TRACE("TextureManager: Created and cached new GPU texture");
	return *handleResult;
}

FResult<Shared<Texture>, RendererError> TextureManager::GetTexture(TextureHandle handle) const
{
	auto texture = m_TexturePool.Get(handle);
	if (!texture)
	{
		return std::unexpected(RendererError::InvalidHandle);
	}
	return texture;
}

void TextureManager::RemoveTexture(TextureHandle handle)
{
	// Remove from pool
	m_TexturePool.Remove(handle);

	// TODO: Remove from texture cache if needed
	// This is tricky because we'd need to find the descriptor that maps to this handle
	// For now, let cache entries expire naturally when handles become invalid
}

void TextureManager::ClearImageDataCache()
{
	std::unique_lock lock{ m_ImageDataCacheMutex };
	m_ImageDataCache.clear();
	FEATHER_LOG_INFO("Cleared image data cache");
}

void TextureManager::ClearTextureCache()
{
	std::unique_lock lock{ m_TextureCacheMutex };
	m_TextureCache.clear();
	FEATHER_LOG_INFO("Cleared GPU texture cache");
}

void TextureManager::ClearAllCaches()
{
	ClearImageDataCache();
	ClearTextureCache();
	FEATHER_LOG_INFO("Cleared all caches");
}

TextureManager::Stats TextureManager::GetStats() const
{
	Stats stats;

	{
		std::shared_lock lock1{ m_ImageDataCacheMutex };
		stats.ImageDataCacheSize = static_cast<uint32_t>(m_ImageDataCache.size());
	}

	{
		std::shared_lock lock2{ m_TextureCacheMutex };
		stats.TextureCacheSize = static_cast<uint32_t>(m_TextureCache.size());
	}

	stats.TotalTextures = static_cast<uint32_t>(m_TexturePool.Size());

	return stats;
}

// ============================================================================
// Private Helper Methods
// ============================================================================

FResult<Shared<TextureData>, RendererError> TextureManager::GetOrCreateImageData(const TextureData& sourceKey)
{
	// Check level 1 cache first (image data cache)
	{
		std::shared_lock lock{ m_ImageDataCacheMutex };
		auto it = m_ImageDataCache.find(sourceKey);
		if (it != m_ImageDataCache.end())
		{
			FEATHER_LOG_TRACE("Found image data in cache");
			return it->second;
		}
	}

	// Create and decode new image data
	auto textureData = Shared<TextureData>(new TextureData(sourceKey));
	
	if (auto loadResult = textureData->LoadAndDecode(); !loadResult)
	{
		FEATHER_LOG_ERROR("Failed to load and decode image data");
		return std::unexpected(loadResult.error());
	}

	// Cache it (level 1)
	{
		std::unique_lock lock{ m_ImageDataCacheMutex };
		m_ImageDataCache[sourceKey] = textureData;
	}

	FEATHER_LOG_TRACE("Created and cached new image data");
	return textureData;
}

FResult<TextureHandle, RendererError> TextureManager::CreateTextureFromDescriptor(const TextureDescriptor& descriptor)
{
	auto imageData = descriptor.GetImageData();
	if (!imageData || !imageData->IsDecoded())
	{
		FEATHER_LOG_ERROR("Invalid or non-decoded image data");
		return std::unexpected(RendererError::InvalidOrNonDecodedImageData);
	}

	// Determine final dimensions
	const uint32_t width = descriptor.GetTargetWidth() > 0 ? descriptor.GetTargetWidth() : imageData->GetWidth();
	const uint32_t height = descriptor.GetTargetHeight() > 0 ? descriptor.GetTargetHeight() : imageData->GetHeight();

	// Convert texture format
	TextureFormat requestedFormat = descriptor.GetTargetFormat();

	if (requestedFormat == TextureFormat::Auto)
	{
		requestedFormat = ConvertToPixelFormat(TextureFormat::RGBA8, imageData->GetChannels());
	}

	const TextureFormat finalFormat = GetDisplayFormat(requestedFormat, imageData->GetChannels());

	const std::vector<uint8_t>* pixelData = &imageData->GetDecodedPixels();
	std::vector<uint8_t> convertedPixels;  // Only used if conversion needed

	// Check if we need format conversion
	if (imageData->GetChannels() != 4 || finalFormat == TextureFormat::RGBA8)
	{
		FEATHER_LOG_TRACE("Converting {}-channel image to RGBA8", imageData->GetChannels());

		auto conversionResult = TextureData::ConvertToRGBA(
			imageData->GetDecodedPixels().data(),
			imageData->GetWidth(),
			imageData->GetHeight(),
			imageData->GetChannels()
		);

		if (!conversionResult)
		{
			FEATHER_LOG_ERROR("Failed to convert image to RGBA8");
			return std::unexpected(conversionResult.error());
		}

		convertedPixels = std::move(*conversionResult);
		pixelData = &convertedPixels;  // Use converted data
	}

	// Create GPU texture through graphics backend
	if (!m_GraphicsBackend)
	{
		FEATHER_LOG_ERROR("No graphics backend available");
		return std::unexpected(RendererError::NoGraphicsBackend);
	}
	
	auto textureResult = m_GraphicsBackend->UploadTexture2D(
		pixelData->data(),
		width, height, finalFormat,
		descriptor.GetFilter(),
		descriptor.GetWrapU(), descriptor.GetWrapV(),
		descriptor.GetGenerateMips()
	);

	if (!textureResult)
	{
		FEATHER_LOG_ERROR("Graphics backend failed to create texture");
		return std::unexpected(textureResult.error());
	}

	// Create Texture object using private constructor via friendship
	//return m_TexturePool.Emplace(width, height, finalFormat, backendHandle);
	auto texture = Shared<Texture>(new Texture(width, height, finalFormat, *textureResult));
	return m_TexturePool.Insert(std::move(texture));
}

TextureFormat TextureManager::ConvertToPixelFormat(TextureFormat format, uint32_t channels) const noexcept
{
	if (format != TextureFormat::Auto)
		return format;

	// Auto-detect format based on channels
	switch (channels)
	{
	case 1: return TextureFormat::R8;
	case 3: return TextureFormat::RGB8;
	case 4: return TextureFormat::RGBA8;
	default:
		FEATHER_LOG_WARN("Unknown channel count {}, defaulting to RGBA8", channels);
		return TextureFormat::RGBA8;
	}
}

TextureFormat TextureManager::GetDisplayFormat(TextureFormat requestedFormat, uint32_t originalChannels) const noexcept
{
	// Convert single-channel formats to grayscale RGBA8 for display
	if (requestedFormat == TextureFormat::R8 ||
		(requestedFormat == TextureFormat::Auto && originalChannels == 1))
	{
		return TextureFormat::RGBA8;  // Convert to grayscale RGBA8
	}

	return requestedFormat;
}
*/