#pragma once

#include "TextureManager.h"
#include "FontAtlas.h"

namespace Feather::Rendering
{
	class GraphicsBackend;
	class Renderer;

	class ResourceManager
	{
	private:
		using FontLoader = FontLoaderT<FontHandle>;
		using FontCache = AssetHandler::AssetCache<FontLoader>;
		using FontWeight = AssetHandler::FontWeight;
		using FontStyle = AssetHandler::FontStyle;
		using FontQuality = AssetHandler::FontQuality;
		using FontBackendType = AssetHandler::FontBackendType;
		using AssetError = AssetHandler::AssetError;
	public:
		explicit ResourceManager(Core::Shared<GraphicsBackend> backend);

	public:
		FEATHER_DISABLE_COPY_AND_MOVE(ResourceManager);

		// ====== Font Management ======
		FontLoader& Fonts()
		{
			return m_FontCache;
		}

		// Advanced access - users can get TextureManager if needed
		//[[nodiscard]] TextureManager& GetTextureManager() { return *m_TextureManager; }
		//[[nodiscard]] const TextureManager& GetTextureManager() const { return *m_TextureManager; }

		/*


		[[nodiscard]] Core::Shared<Font> GetFont(FontHandle handle) const { return m_Fonts.Get(handle); }
		void ReleaseFont(FontHandle handle);
		
		// ====== Font Atlas ======
		FontAtlas& GetFontAtlas() { return *m_FontAtlas; }

		// ====== Utilities ======
		//std::vector<std::string> GetSystemFonts();
		//void PreloadCommonFonts();
		void ClearAll();
		*/

		// ====== Statistics ======

	private:
		FontAtlas m_FontAtlas;
		FontCache m_FontCache;

		Core::Shared<GraphicsBackend>							m_GraphicsBackend;

		friend class Renderer;
		friend class RenderingContext;
	};
}
