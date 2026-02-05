/*
#pragma once

#include "Texture2D.h"
#include "Feather/Core/ResourcePool.h"

#include "ErrorCodes.h"
#include "Feather/Core/Result.h"

namespace Feather::Rendering
{
	class TextureManager : public Core::ResourcePool<Texture2D>
	{
	public:
		using TextureID_t = Texture2D::InstanceID_t;

		explicit TextureManager(Core::Shared<GraphicsBackend> backend)
			: m_Backend(std::move(backend)) {
		}

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadFromFile(
			const std::filesystem::path& path,
			PixelFormat format = PixelFormat::Auto,
			TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat,
			bool generateMips = true);

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadFromMemory(
			const std::vector<uint8_t>& encodedData,
			PixelFormat format = PixelFormat::Auto,
			TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat,
			bool generateMips = true);

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> CreateFromRawPixels(
			const void* data, std::size_t dataSize,
			uint32_t width, uint32_t height, uint32_t channels,
			PixelFormat format = PixelFormat::Auto,
			TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat,
			bool generateMips = true);

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> GenerateTexture(
			uint32_t width, uint32_t height,
			PixelFormat format,
			const std::function<void(uint8_t*, uint32_t, uint32_t, uint32_t)>& generator,
			TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat,
			bool generateMips = true);

		//void RecreateAllGPUResources();
		//void ClearCache();
		//[[nodiscard]] std::size_t GetCachedPixelDataCount() const noexcept;
		//[[nodiscard]] std::size_t GetPathCacheCount() const noexcept;

	private:
		//[[nodiscard]] Core::FResult<TextureHandle, RendererError> CreateTextureInternal(
		//	Core::Shared<PixelData> pixelData, const TextureDesc& desc,
		//	const TextureSourceInfo& sourceInfo, const std::string& cacheKey = "");
		std::unordered_map<TextureID_t, Texture2D> m_Textures;

		Core::Weak<GraphicsBackend> m_Backend;
	};

	/*
	class ResourceManager;
	class GraphicsBackend;

	class TextureManager
	{
	private:
		explicit TextureManager(Core::Shared<GraphicsBackend> graphicsBackend);

	public:
		~TextureManager() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(TextureManager);

	public:
		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadFromFile(const std::filesystem::path& path,
			TextureFormat format = TextureFormat::Auto, TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat, TextureWrap wrapV = TextureWrap::Repeat, bool generateMips = true);

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadFromMemory(const std::vector<uint8_t>& encodedData,
			TextureFormat format = TextureFormat::Auto, TextureFilter filter = TextureFilter::Linear,
			TextureWrap wrapU = TextureWrap::Repeat, TextureWrap wrapV = TextureWrap::Repeat, bool generateMips = true);

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromData(const void* data, size_t dataSize,
			uint32_t width, uint32_t height, uint32_t channels, TextureFormat format = TextureFormat::Auto, 
			TextureFilter filter = TextureFilter::Linear, TextureWrap wrapU = TextureWrap::Repeat, 
			TextureWrap wrapV = TextureWrap::Repeat, bool generateMips = true);


		// 2. std::vector convenience 
		template<typename T>
		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromData(const std::vector<T>& data,
			uint32_t width, uint32_t height, uint32_t channels, TextureFormat format = TextureFormat::Auto,
			TextureFilter filter = TextureFilter::Linear, TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat, bool generateMips = true)
		{
			return LoadTextureFromData(data.data(), data.size() * sizeof(T),
				width, height, channels, format, filter, wrapU, wrapV, generateMips);
		}


		template<typename T, size_t N>
		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTextureFromData(const T(&array)[N],
			uint32_t width, uint32_t height, uint32_t channels, TextureFormat format = TextureFormat::Auto,
			TextureFilter filter = TextureFilter::Linear, TextureWrap wrapU = TextureWrap::Repeat,
			TextureWrap wrapV = TextureWrap::Repeat,bool generateMips = true)
		{
			return LoadTextureFromData(array, sizeof(array),
				width, height, channels, format, filter, wrapU, wrapV, generateMips);
		}

		[[nodiscard]] Core::FResult<TextureHandle, RendererError> LoadTexture(const TextureDescriptor& descriptor);

		[[nodiscard]] Core::FResult<Core::Shared<Texture>, RendererError> GetTexture(TextureHandle handle) const;
		void RemoveTexture(TextureHandle handle);

		void ClearImageDataCache();
		void ClearTextureCache();
		void ClearAllCaches();

		// Stats
		struct Stats
		{
			uint32_t ImageDataCacheSize = 0;
			uint32_t TextureCacheSize = 0;
			uint32_t TotalTextures = 0;
		};
		[[nodiscard]] Stats GetStats() const;

	private:

		// Internal helper methods
		[[nodiscard]] Core::FResult<Core::Shared<TextureData>, RendererError> GetOrCreateImageData(const TextureData& sourceKey);
		[[nodiscard]] Core::FResult<TextureHandle, RendererError> CreateTextureFromDescriptor(const TextureDescriptor& descriptor);
		[[nodiscard]] TextureFormat ConvertToPixelFormat(TextureFormat format, uint32_t channels) const noexcept;
		[[nodiscard]] TextureFormat GetDisplayFormat(TextureFormat requestedFormat, uint32_t originalChannels) const noexcept;

	private:
		std::unordered_map<TextureData, Core::Shared<TextureData>> m_ImageDataCache;
		mutable std::shared_mutex m_ImageDataCacheMutex;
		std::unordered_map<TextureDescriptor, TextureHandle> m_TextureCache;
		mutable std::shared_mutex m_TextureCacheMutex;
		Rendering::ResourcePool<Texture> m_TexturePool;
		Core::Shared<GraphicsBackend> m_GraphicsBackend;

		friend class ResourceManager;
	};

}
*/