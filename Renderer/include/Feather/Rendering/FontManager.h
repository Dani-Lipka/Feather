#pragma once

/*

#include "ErrorCodes.h"
#include "Feather/AssetHandler/AssetError.h"
#include "Feather/Core/Result.h"
#include "Feather/Core/ClassUtils.h"

#include "Feather/AssetHandler/FontLoader.h"

#include <unordered_map>
#include <shared_mutex>

namespace Feather::Rendering
{
	class ResourceManager;
	class GraphicsBackend;

	class FontManager
	{
	public:
		using FontFileKey = AssetHandler::FontFile::InstanceIDProvider::InstanceID_t;
		using FontDataKey = AssetHandler::FontData::InstanceIDProvider::InstanceID_t;
		using FontHandle = AssetHandler::Font::InstanceIDProvider::InstanceID_t;

		using FontFile = AssetHandler::FontFile;
		using FontData = AssetHandler::FontData;
		using Font = AssetHandler::Font;

		using FontDesc = AssetHandler::FontDesc;
		using AssetError = AssetHandler::AssetError;

	public:
		explicit FontManager();

		Core::FResult<FontHandle, AssetError> CreateFontFromFile(std::filesystem::path path, const FontDesc& desc)
		{
			Core::Shared<Font> font = fontLoader.LoadFromFile(path, desc);

			//FontHandle newHandle = {font->GetInstanceID()};

			//m_FontCache[newHandle] = std::move(font);
		}

		Core::Weak<Font> GetFont(FontHandle handle)
		{
			std::shared_lock lock(m_FontCacheMutex);

			auto it = m_FontCache.find(handle);
			if (it != m_FontCache.end())
				return it->second;

			return Core::Weak<Font>{};
		}

		Core::FResult<void, AssetError> DeleteFont(FontHandle handle)
		{
			Core::Shared<Font> font;

			// Remove from cache
			{
				std::unique_lock lock(m_FontCacheMutex);
				auto it = m_FontCache.find(handle);

				if (it == m_FontCache.end())
					return std::unexpected(AssetError::InvalidData);

				font = std::move(it->second);
				m_FontCache.erase(it);
			}

			// Font will be destroyed when shared_ptr refcount hits 0
			// This automatically cleans up FontData and FontFile if no longer used

			return {};
		}

		void ClearUnusedResources()
		{
			// Clean up FontFiles that are no longer referenced
			{
				std::unique_lock lock(m_FontFileCacheMutex);
				for (auto it = m_FontFileCache.begin(); it != m_FontFileCache.end();)
				{
					// If refcount == 1, only the cache holds a reference
					if (it->second.use_count() == 1)
						it = m_FontFileCache.erase(it);
					else
						++it;
				}
			}

			// Clean up FontData that are no longer referenced
			{
				std::unique_lock lock(m_FontDataCacheMutex);
				for (auto it = m_FontDataCache.begin(); it != m_FontDataCache.end();)
				{
					if (it->second.use_count() == 1)
						it = m_FontDataCache.erase(it);
					else
						++it;
				}
			}

			// Note: Don't clean m_FontCache automatically - user controls Font lifetime
		}

	private:
		Core::Shared<FontFile> GetOrLoadFontFile(const std::filesystem::path& path)
		{
			// Use normalized path as key for deduplication
			auto canonicalPath = std::filesystem::weakly_canonical(path);

			// Check cache first (read lock)
			{
				std::shared_lock lock(m_FontFileCacheMutex);
				auto it = m_PathToFontFile.find(canonicalPath);
				if (it != m_PathToFontFile.end())
					return it->second;
			}

			// Cache miss - load file (write lock)
			{
				std::unique_lock lock(m_FontFileCacheMutex);

				// Double-check after acquiring write lock
				auto it = m_PathToFontFile.find(canonicalPath);
				if (it != m_PathToFontFile.end())
					return it->second;

				// Actually load the file
				auto fontFile = fontLoader.LoadFontFile(canonicalPath);
				if (!fontFile)
					return nullptr;

				FontFileKey key = fontFile->GetInstanceID();

				// Store in both caches
				m_FontFileCache[key] = fontFile;
				m_PathToFontFile[canonicalPath] = fontFile;

				return fontFile;
			}
		}

	private:
		AssetHandler::FontLoader m_FontLoader;
		
		std::unordered_map<FontFileKey, Core::Shared<FontFile>> m_FontFileCache;
		std::unordered_map<FontDataKey, Core::Shared<FontData>> m_FontDataCache;
		std::unordered_map<FontHandle, Core::Shared<Font>> m_FontCache;

		mutable std::shared_mutex m_FontDataCacheMutex;
		mutable std::shared_mutex m_FontFileCacheMutex;
		mutable std::shared_mutex m_FontCacheMutex;
		
		friend class ResourceManager;
	};
}

*/
//FEATHER_DISABLE_COPY_AND_MOVE(FontManager);

/*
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
	*/

