#pragma once

#include "Feather/AssetHandler/AssetLoader.h"
#include "Feather/AssetHandler/FontCodec.h"
#include "Feather/AssetHandler/IFontBackend.h"
#include "Font.h"

#include <unordered_map>
#include <shared_mutex>

namespace Feather::Rendering
{
    // FontData Shared if Loader used with AssetCache otheriwise owned by caller
    template<typename ReturnType = Core::Shared<Font>>
    class FontLoaderT : private AssetHandler::AssetLoader<AssetHandler::Codecs::FontCodec, Font, FontDesc, ReturnType>
    {
    public:
        static_assert(AssetHandler::AssetReturnType<ReturnType, Font>,
            "ReturnType must be either Core::Shared<Font> or FontHandle");
    private:
        using Base = AssetHandler::AssetLoader<AssetHandler::Codecs::FontCodec, Font, FontDesc, ReturnType>;
        using Base::LoadFromFile;
        using Base::LoadFromFileInMemory;
        using AssetError = AssetHandler::AssetError;
		using IFontBackend = AssetHandler::IFontBackend;
    protected:
        using Base::FileType;
        using Base::AssetDataType; 
        using Base::AssetType;
        using Base::DescType;
    public:
        using Base::AssetLoader;
        virtual ~FontLoaderT() = default;

        // will support multiple weights if fontcollection
        Core::FResult<ReturnType, AssetError> LoadFromFile(
            const std::filesystem::path& filePath, float fontSize,
            FontWeight weight = FontWeight::Normal,
            FontStyle style = FontStyle::Normal,
            FontQuality quality = FontQuality::Default,
            FontBackendType backend = FontBackendType::Best);

        Core::FResult<ReturnType, AssetError> LoadFromFileInMemory(
            std::span<const uint8_t> fileData, float fontSize,
            FontWeight weight = FontWeight::Normal,
            FontStyle style = FontStyle::Normal,
            FontQuality quality = FontQuality::Default,
            FontBackendType backend = FontBackendType::Best);

        Core::FResult<ReturnType, AssetError> LoadFromSystem(
            std::string_view fontFamily, float fontSize,
            FontWeight weight = FontWeight::Normal,
            FontStyle style = FontStyle::Normal,
            FontQuality quality = FontQuality::Default,
            FontBackendType backend = FontBackendType::Best);

        Core::FResult<void, AssetError> LoadFontHandle(Font& font);
        Core::FResult<void, AssetError> UnloadFontHandle(Font& font);

        bool IsFontHandleLoaded(const Font& font) const;

        Core::FResult<GlyphMetrics, AssetError> GetGlyphMetrics(
            const Font& font, uint32_t codepoint);

        Core::FResult<GlyphBitmap, AssetError> GetGlyphBitmap(
            const Font& font, uint32_t codepoint);

        bool HasCharacter(const Font& font, uint32_t codepoint);

    private:
        std::unordered_map<FontBackendType, Core::Unique<IFontBackend>> m_Backends;
        mutable std::shared_mutex m_BackendsMutex;

        /// Get or create a rasterizer of the specified type
        /// Thread-safe, lazy initialization
        Core::FResult<std::reference_wrapper<IFontBackend>, AssetError>
            GetOrCreateBackend(FontBackendType backendType);
    };

    using FontLoader = FontLoaderT<>;
}