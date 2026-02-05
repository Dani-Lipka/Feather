#pragma once

#include "Feather/AssetHandler/AssetCache.h"
#include "FontLoader.h"
#include "Texture2D.h"

#include "Feather/Core/Rect.h"

#include <stb/stb_rect_pack.h>

namespace Feather::Rendering
{
    struct GlyphInfo
    {
        uint16_t U0, V0, U1, V1;
        float Advance;
        uint16_t Width, Height;  
        uint16_t PageIndex;   
        
        Rect GetUV() const;
    };

    struct FontGlyphTable
    {
        std::vector<uint16_t> GlyphIndex;
        std::vector<float> AdvanceX;
        std::vector<GlyphInfo> Glyphs;

        uint16_t FallbackGlyphIdx = 0;
        static constexpr uint16_t INVALID_INDEX = 0xFFFF;

        const GlyphInfo& FindGlyph(uint32_t codepoint) const;
        float GetAdvance(uint32_t codepoint) const;
        void AddGlyph(uint32_t codepoint, const GlyphInfo& glyph);
        void MapToFallback(uint32_t codepoint);
        size_t GetMemoryUsage() const;
    };

    class RectPacker
    {
    public:
		RectPacker() = default;
        RectPacker(uint16_t width, uint16_t height);

        std::optional<std::pair<uint16_t, uint16_t>> Pack(uint16_t width, uint16_t height);
        void Reset();

    private:
        uint16_t m_Width = 0;
        uint16_t m_Height = 0;
        stbrp_context m_Context{};
        std::vector<stbrp_node> m_Nodes;
    };

    struct FontSection
    {
        FontHandle Font;
        uint16_t PageIndex;
        uint16_t X, Y, Width, Height;

        RectPacker Packer;
        FontGlyphTable GlyphTable;
    };

    struct AtlasPage
    {
        //TextureHandle Texture;
        Texture2D Texture;
        uint16_t Width, Height;
        bool IsDirty = false;

        RectPacker Packer;
    };

    struct GlyphRequest
    {
        FontHandle Font;
        uint32_t Codepoint;

        bool operator==(const GlyphRequest&) const = default;
    };

    class FontAtlas
    {
    public:
        using FontCache = AssetHandler::AssetCache<FontLoaderT<FontHandle>>;

        explicit FontAtlas(FontCache& fontCache);

        const GlyphInfo& FindGlyph(FontHandle font, uint32_t codepoint);
        float GetAdvance(FontHandle font, uint32_t codepoint) const;

        bool NeedsRebuild() const;
        void RebuildAtlas();
        void FlushDirtyPages();

        const GlyphInfo& GetGlobalFallback() const { return m_GlobalFallback; }

        void ProcessPendingGlyphs();
        void QueueGlyph(const GlyphRequest& request);

    private:
        std::optional<GlyphInfo> RasterizeAndPack(FontHandle font, uint32_t codepoint);
        FontSection& GetOrCreateFontSection(FontHandle font);
        void InitializeGlobalFallback();
        AtlasPage& CreateNewPage();

        FontCache& m_FontCache;

        std::unordered_map<FontHandle, FontSection> m_Sections;
        std::vector<AtlasPage> m_Pages;
        GlyphInfo m_GlobalFallback;

        std::vector<GlyphRequest> m_PendingGlyphs;
        mutable std::mutex m_PendingMutex;
        std::atomic<bool> m_NeedsRebuild = false;
    };
}

template<>
struct std::hash<Feather::Rendering::GlyphRequest>
{
    size_t operator()(const Feather::Rendering::GlyphRequest& r) const noexcept
    {
        size_t h1 = std::hash<Feather::Rendering::FontHandle>{}(r.Font);
        size_t h2 = std::hash<uint32_t>{}(r.Codepoint);
        return h1 ^ (h2 << 1);
    }
};