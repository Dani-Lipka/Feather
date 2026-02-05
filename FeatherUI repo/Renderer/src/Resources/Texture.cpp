/*
#include "Feather/Rendering/Texture.h"
#include "Feather/Core/Logger.h"

#define STB_IMAGE_IMPLEMENTATION
#include "stb/stb_image.h"

using namespace Feather::Core;
using namespace Feather::Rendering;

TextureData::TextureData(const std::filesystem::path& path)
	: m_Source(SourceType::File), m_FilePath(path), m_MemoryData(std::nullopt)
{
	FEATHER_LOG_TRACE("TextureData created from file: {}", path.string());
}

TextureData::TextureData(std::vector<uint8_t> encodedData)
	: m_Source(SourceType::Memory), m_MemoryData(std::move(encodedData))
{
	FEATHER_LOG_TRACE("TextureData created from memory: {} bytes", m_MemoryData->size());
}

TextureData::TextureData(std::vector<uint8_t> pixelData, uint32_t width, uint32_t height, uint32_t channels)
	: m_Source(SourceType::Pixels), m_DecodedPixels(std::move(pixelData)),
	m_Width(width), m_Height(height), m_Channels(channels)
{
	FEATHER_LOG_TRACE("TextureData created from pixels: {}x{} with {} channels", width, height, channels);
}

bool TextureData::operator==(const TextureData& other) const
{
	if (m_Source != other.m_Source)
		return false;

	switch (m_Source)
	{
	case SourceType::File:
		return m_FilePath == other.m_FilePath;
	case SourceType::Memory:
		return m_MemoryData == other.m_MemoryData;
	case SourceType::Pixels:
		return m_DecodedPixels == other.m_DecodedPixels &&
			m_Width == other.m_Width &&
			m_Height == other.m_Height &&
			m_Channels == other.m_Channels;
	}
	return false;
}

const std::filesystem::path& TextureData::GetPath() const
{
	if (!m_FilePath.has_value())
		throw std::runtime_error("Path not available for this source type");
	return *m_FilePath;
}

const std::vector<uint8_t>& TextureData::GetEncodedData() const
{
	if (!m_MemoryData.has_value())
		throw std::runtime_error("Encoded data not available for this source type");
	return *m_MemoryData;
}

FResult<void, RendererError> TextureData::LoadAndDecode()
{
	if (IsDecoded())
	{
		FEATHER_LOG_TRACE("TextureData already decoded");
		return {};  // Success (void)
	}

	switch (m_Source)
	{
	case SourceType::File:
		return LoadFromFile();
	case SourceType::Memory:
		return LoadFromMemory();
	case SourceType::Pixels:
		return LoadFromRawPixels();
	}

	FEATHER_LOG_ERROR("Unknown source type");
	return std::unexpected(RendererError::UnknownSourceType);
}

// TODO: return FResult instead of bool
FResult<void, RendererError> TextureData::LoadFromRawPixels()
{
	if (m_Source != SourceType::Pixels)
	{
		FEATHER_LOG_ERROR("Wrong source type");
		return std::unexpected(RendererError::WrongSourceType);
	}

	if (m_DecodedPixels.empty() || m_Width == 0 || m_Height == 0)
	{
		FEATHER_LOG_ERROR("No pixel data or invalid dimensions");
		return std::unexpected(RendererError::InvalidData);
	}

	// Convert existing pixel data to RGBA
	auto rgbaResult = ConvertToRGBA(m_DecodedPixels.data(), m_Width, m_Height, m_Channels);
	if (!rgbaResult)
	{
		FEATHER_LOG_ERROR("Failed to convert to RGBA");
		return std::unexpected(rgbaResult.error());
	}

	m_DecodedPixels = std::move(*rgbaResult);
	// Keep m_Channels as original channel count for metadata

	FEATHER_LOG_TRACE("Successfully converted {}x{} {}-channel pixels to RGBA", m_Width, m_Height, m_Channels);
	return {};  // Success (void)
}

FResult<void, RendererError> TextureData::LoadFromFile()
{
	if (!m_FilePath.has_value())
	{
		FEATHER_LOG_ERROR("No file path available");
		return std::unexpected(RendererError::NoFilePath);
	}

	const auto& path = *m_FilePath;
	if (!std::filesystem::exists(path))
	{
		FEATHER_LOG_ERROR("File does not exist: {}", path.string());
		return std::unexpected(RendererError::FileNotFound);
	}

	FEATHER_LOG_TRACE("Loading texture from file: {}", path.string());

	int width, height, channels;
	unsigned char* data = stbi_load(path.string().c_str(), &width, &height, &channels, 0);

	if (!data)
	{
		FEATHER_LOG_ERROR("Failed to load image: {}", stbi_failure_reason());
		return std::unexpected(RendererError::STBImageLoadFailed);
	}

	// Convert to RGBA using centralized function
	auto rgbaResult = ConvertToRGBA(data, static_cast<uint32_t>(width), static_cast<uint32_t>(height), static_cast<uint32_t>(channels));

	// Free STB data before checking result
	stbi_image_free(data);

	if (!rgbaResult)
	{
		FEATHER_LOG_ERROR("Failed to convert image to RGBA");
		return std::unexpected(rgbaResult.error());
	}

	m_DecodedPixels = std::move(*rgbaResult);
	m_Width = static_cast<uint32_t>(width);
	m_Height = static_cast<uint32_t>(height);
	m_Channels = static_cast<uint32_t>(channels);

	FEATHER_LOG_TRACE("Loaded texture: {}x{} with {} channels", width, height, channels);
	return {};  // Success (void)
}

FResult<void, RendererError> TextureData::LoadFromMemory()
{
	if (!m_MemoryData.has_value())
	{
		FEATHER_LOG_ERROR("No memory data available");
		return std::unexpected(RendererError::InvalidData);
	}

	const auto& encodedData = *m_MemoryData;
	FEATHER_LOG_TRACE("Loading texture from memory: {} bytes", encodedData.size());

	int width, height, channels;
	unsigned char* data = stbi_load_from_memory(
		encodedData.data(),
		static_cast<int>(encodedData.size()),
		&width, &height, &channels, 0
	);

	if (!data)
	{
		FEATHER_LOG_ERROR("Failed to load image from memory: {}", stbi_failure_reason());
		return std::unexpected(RendererError::STBImageLoadFailed);
	}

	// Convert to RGBA using centralized function
	auto rgbaResult = ConvertToRGBA(data, static_cast<uint32_t>(width), static_cast<uint32_t>(height), static_cast<uint32_t>(channels));

	// Free STB data before checking result
	stbi_image_free(data);

	if (!rgbaResult)
	{
		FEATHER_LOG_ERROR("Failed to convert image to RGBA");
		return std::unexpected(rgbaResult.error());
	}

	m_DecodedPixels = std::move(*rgbaResult);
	m_Width = static_cast<uint32_t>(width);
	m_Height = static_cast<uint32_t>(height);
	m_Channels = static_cast<uint32_t>(channels);

	FEATHER_LOG_TRACE("Loaded texture from memory: {}x{} with {} channels", width, height, channels);
	return {};  // Succe
}

FResult<std::vector<uint8_t>, RendererError> TextureData::ConvertToRGBA(const uint8_t* sourceData,
												uint32_t width, uint32_t height,
												uint32_t sourceChannels)
{
	if (!sourceData)
	{
		FEATHER_LOG_ERROR("sourceData was nullptr");
		return std::unexpected(RendererError::InvalidData);
	}

	if (width == 0 || height == 0)
	{
		FEATHER_LOG_ERROR("Invalid dimensions {}x{}", width, height);
		return std::unexpected(RendererError::InvalidDimensions);
	}

	if (sourceChannels == 0 || sourceChannels > 4)
	{
		FEATHER_LOG_ERROR("Invalid channel count: {}", sourceChannels);
		return std::unexpected(RendererError::InvalidChannelCount);
	}

	const size_t pixelCount = static_cast<size_t>(width) * height;
	std::vector<uint8_t> rgba;

	try 
	{
		rgba.resize(pixelCount * 4);
	}
	catch (const std::bad_alloc&) 
	{
		FEATHER_LOG_ERROR("Failed to allocate memory for {}x{} RGBA", width, height);
		return std::unexpected(RendererError::MemoryAllocationFailed);
	}

	switch (sourceChannels)
	{
	case 1: // Grayscale to RGBA
		for (size_t i = 0; i < pixelCount; ++i)
		{
			const uint8_t gray = sourceData[i];
			rgba[i * 4 + 0] = gray;  // R
			rgba[i * 4 + 1] = gray;  // G  
			rgba[i * 4 + 2] = gray;  // B
			rgba[i * 4 + 3] = 255;   // A
		}
		break;

	case 2: // Grayscale + Alpha to RGBA
		for (size_t i = 0; i < pixelCount; ++i)
		{
			const uint8_t gray = sourceData[i * 2 + 0];
			const uint8_t alpha = sourceData[i * 2 + 1];
			rgba[i * 4 + 0] = gray;  // R
			rgba[i * 4 + 1] = gray;  // G
			rgba[i * 4 + 2] = gray;  // B
			rgba[i * 4 + 3] = alpha; // A
		}
		break;

	case 3: // RGB to RGBA
		for (size_t i = 0; i < pixelCount; ++i)
		{
			rgba[i * 4 + 0] = sourceData[i * 3 + 0]; // R
			rgba[i * 4 + 1] = sourceData[i * 3 + 1]; // G
			rgba[i * 4 + 2] = sourceData[i * 3 + 2]; // B
			rgba[i * 4 + 3] = 255;                   // A
		}
		break;

	case 4: // Already RGBA
		std::memcpy(rgba.data(), sourceData, pixelCount * 4);
		break;

	default:
		// This should never happen due to the check above, but included for completeness
		FEATHER_LOG_ERROR("Unsupported channel count: {}", sourceChannels);
		return std::unexpected(RendererError::UnsupportedChannelCount);
	}

	return rgba;
}

TextureDescriptor::TextureDescriptor(Shared<TextureData> imageData, TextureFormat format, TextureFilter filter,
	TextureWrap wrapU, TextureWrap wrapV, bool generateMips,
	uint32_t targetWidth, uint32_t targetHeight)
	: m_ImageData(std::move(imageData)), m_TargetFormat(format), m_Filter(filter)
	, m_WrapU(wrapU), m_WrapV(wrapV), m_GenerateMips(generateMips)
	, m_TargetWidth(targetWidth), m_TargetHeight(targetHeight)
{
}

std::size_t std::hash<Feather::Rendering::TextureData>::operator()(const Feather::Rendering::TextureData& data) const
{
	std::size_t h1 = std::hash<int>{}(static_cast<int>(data.GetSourceType()));

	switch (data.GetSourceType())
	{
	case Feather::Rendering::TextureData::SourceType::File:
		return h1 ^ std::hash<std::filesystem::path>{}(data.GetPath());

	case Feather::Rendering::TextureData::SourceType::Memory:
	{
		const auto& memData = data.GetEncodedData();
		std::size_t h2 = std::hash<std::size_t>{}(memData.size());

		// Hash first 1KB + size for performance
		if (!memData.empty())
		{
			std::size_t sampleSize = std::min<std::size_t>(1024, memData.size());
			std::size_t h3 = 0;
			for (std::size_t i = 0; i < sampleSize; ++i)
				h3 ^= std::hash<uint8_t>{}(memData[i]) + 0x9e3779b9 + (h3 << 6) + (h3 >> 2);
			return h1 ^ h2 ^ h3;
		}
		return h1 ^ h2;
	}

	case Feather::Rendering::TextureData::SourceType::Pixels:
	{
		std::size_t h2 = std::hash<uint32_t>{}(data.GetWidth());
		std::size_t h3 = std::hash<uint32_t>{}(data.GetHeight());
		std::size_t h4 = std::hash<uint32_t>{}(data.GetChannels());
		std::size_t h5 = std::hash<std::size_t>{}(data.GetDecodedPixels().size());

		const auto& pixels = data.GetDecodedPixels();
		if (!pixels.empty())
		{
			// Hash first, middle, and last pixels for quick comparison
			std::size_t h6 = std::hash<uint8_t>{}(pixels[0]);
			std::size_t h7 = std::hash<uint8_t>{}(pixels[pixels.size() / 2]);
			std::size_t h8 = std::hash<uint8_t>{}(pixels.back());
			return h1 ^ h2 ^ h3 ^ h4 ^ h5 ^ h6 ^ h7 ^ h8;
		}
		return h1 ^ h2 ^ h3 ^ h4 ^ h5;
	}
	}
	return h1;
}

std::size_t std::hash<Feather::Rendering::TextureDescriptor>::operator()(const Feather::Rendering::TextureDescriptor& desc) const
{
	std::size_t h1 = std::hash<void*>{}(desc.GetImageData().get());  // Hash shared_ptr address
	std::size_t h2 = std::hash<int>{}(static_cast<int>(desc.GetTargetFormat()));
	std::size_t h3 = std::hash<int>{}(static_cast<int>(desc.GetFilter()));
	std::size_t h4 = std::hash<int>{}(static_cast<int>(desc.GetWrapU()));
	std::size_t h5 = std::hash<int>{}(static_cast<int>(desc.GetWrapV()));
	std::size_t h6 = std::hash<bool>{}(desc.GetGenerateMips());
	std::size_t h7 = std::hash<uint32_t>{}(desc.GetTargetWidth());
	std::size_t h8 = std::hash<uint32_t>{}(desc.GetTargetHeight());
	return h1 ^ (h2 << 1) ^ (h3 << 2) ^ (h4 << 3) ^ (h5 << 4) ^ (h6 << 5) ^ (h7 << 6) ^ (h8 << 7);
}
*/