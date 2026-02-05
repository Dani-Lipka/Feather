#include "Feather/Rendering/FontAtlas.h"

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Rendering;

Rect GlyphInfo::GetUV() const
{
    constexpr float inv = 1.0f / 65535.0f;
    return { U0 * inv, V0 * inv, U1 * inv, V1 * inv };
}

const GlyphInfo& FontGlyphTable::FindGlyph(uint32_t codepoint) const
{
    if (codepoint >= GlyphIndex.size())
        return Glyphs[FallbackGlyphIdx];

    uint16_t idx = GlyphIndex[codepoint];
    if (idx == INVALID_INDEX)
        return Glyphs[FallbackGlyphIdx];

    return Glyphs[idx];
}

float FontGlyphTable::GetAdvance(uint32_t codepoint) const
{
    if (codepoint >= AdvanceX.size())
        return Glyphs[FallbackGlyphIdx].Advance;
    return AdvanceX[codepoint];
}

void FontGlyphTable::AddGlyph(uint32_t codepoint, const GlyphInfo& glyph)
{
    if (codepoint >= GlyphIndex.size())
    {
        GlyphIndex.resize(codepoint + 1, INVALID_INDEX);
        AdvanceX.resize(codepoint + 1, 0.0f);
    }

    uint16_t idx = static_cast<uint16_t>(Glyphs.size());
    Glyphs.push_back(glyph);

    GlyphIndex[codepoint] = idx;
    AdvanceX[codepoint] = glyph.Advance;
}

void FontGlyphTable::MapToFallback(uint32_t codepoint)
{
    if (codepoint >= GlyphIndex.size())
    {
        GlyphIndex.resize(codepoint + 1, INVALID_INDEX);
        AdvanceX.resize(codepoint + 1, 0.0f);
    }

    GlyphIndex[codepoint] = FallbackGlyphIdx;
    AdvanceX[codepoint] = Glyphs[FallbackGlyphIdx].Advance;
}

size_t FontGlyphTable::GetMemoryUsage() const
{
    return GlyphIndex.size() * sizeof(uint16_t) +
        AdvanceX.size() * sizeof(float) +
        Glyphs.size() * sizeof(GlyphInfo);
}

RectPacker::RectPacker(uint16_t width, uint16_t height)
    : m_Width(width), m_Height(height)
{
    m_Nodes.resize(width);
    stbrp_init_target(&m_Context, width, height, m_Nodes.data(),
        static_cast<int>(m_Nodes.size()));
}

std::optional<std::pair<uint16_t, uint16_t>> RectPacker::Pack(uint16_t width, uint16_t height)
{
    stbrp_rect rect;
    rect.w = width;
    rect.h = height;

    if (stbrp_pack_rects(&m_Context, &rect, 1) == 0)
        return std::nullopt;

    return std::make_pair(static_cast<uint16_t>(rect.x),
        static_cast<uint16_t>(rect.y));
}

void RectPacker::Reset()
{
    stbrp_init_target(&m_Context, m_Width, m_Height, m_Nodes.data(),
        static_cast<int>(m_Nodes.size()));
}

FontAtlas::FontAtlas(FontCache& fontCache)
    : m_FontCache(fontCache)
    , m_NeedsRebuild(false)
{
    InitializeGlobalFallback();
}

const GlyphInfo& FontAtlas::FindGlyph(FontHandle font, uint32_t codepoint)
{
    auto it = m_Sections.find(font);
    if (it == m_Sections.end())
    {
        QueueGlyph({ font, codepoint });  // Better name!
        return m_GlobalFallback;
    }

    auto& table = it->second.GlyphTable;

    if (codepoint < table.GlyphIndex.size())
    {
        uint16_t idx = table.GlyphIndex[codepoint];
        if (idx != FontGlyphTable::INVALID_INDEX)
            return table.Glyphs[idx];
    }

    QueueGlyph({ font, codepoint });
    return table.Glyphs[table.FallbackGlyphIdx];
}

float FontAtlas::GetAdvance(FontHandle font, uint32_t codepoint) const
{
    auto it = m_Sections.find(font);
    if (it == m_Sections.end())
        return m_GlobalFallback.Advance;

    return it->second.GlyphTable.GetAdvance(codepoint);
}

bool FontAtlas::NeedsRebuild() const
{
    return m_NeedsRebuild.load(std::memory_order_relaxed);
}

void FontAtlas::RebuildAtlas()
{
    if (!NeedsRebuild())
        return;

    m_NeedsRebuild.store(false, std::memory_order_relaxed);
    ProcessPendingGlyphs();
}

void FontAtlas::FlushDirtyPages()
{
    for (auto& page : m_Pages)
    {
        if (page.IsDirty)
        {
            page.IsDirty = false;
        }
    }
}

void FontAtlas::QueueGlyph(const GlyphRequest& request)
{
    std::lock_guard lock(m_PendingMutex);

    if (std::ranges::find(m_PendingGlyphs, request) != m_PendingGlyphs.end())
        return;

    m_PendingGlyphs.push_back(request);
    m_NeedsRebuild.store(true, std::memory_order_relaxed);
}

void FontAtlas::ProcessPendingGlyphs()
{
    std::vector<GlyphRequest> requests;
    {
        std::lock_guard lock(m_PendingMutex);
        requests = std::move(m_PendingGlyphs);
        m_PendingGlyphs.clear();
    }

    for (const auto& request : requests)
    {
        auto& section = GetOrCreateFontSection(request.Font);
        auto& table = section.GlyphTable;

        if (request.Codepoint < table.GlyphIndex.size() &&
            table.GlyphIndex[request.Codepoint] != FontGlyphTable::INVALID_INDEX)
            continue;

        auto glyphOpt = RasterizeAndPack(request.Font, request.Codepoint);

        if (glyphOpt)
            table.AddGlyph(request.Codepoint, *glyphOpt);
        else
            table.MapToFallback(request.Codepoint);
    }
}

std::optional<GlyphInfo> FontAtlas::RasterizeAndPack(FontHandle font, uint32_t codepoint)
{
    auto fontWeak = m_FontCache.GetAsset(font);
    auto fontShared = fontWeak.lock();
    if (!fontShared)
        return std::nullopt;

    if (!m_FontCache.HasCharacter(*fontShared, codepoint))
        return std::nullopt;

    auto bitmapRes = m_FontCache.GetGlyphBitmap(*fontShared, codepoint);
    if (!bitmapRes)
        return std::nullopt;

    auto& bitmap = *bitmapRes;
    auto& section = m_Sections.at(font);

    auto pos = section.Packer.Pack(
        static_cast<uint16_t>(bitmap.Width + 2), 
        static_cast<uint16_t>(bitmap.Height + 2));
    if (!pos)
    {
        return std::nullopt;
    }

    auto [x, y] = *pos;
    x += 1; y += 1;

    auto& page = m_Pages[section.PageIndex];
	auto& texture = page.Texture;
    //auto textureWeak = page.Texture;
    //auto textureShared = m_TextureCache.GetTextureShared(page.Texture);
    //if (!textureShared)
    //    return std::nullopt;
    //auto& imageData = const_cast<AssetHandler::ImageData&>(texture);
    auto& pixels = const_cast<std::vector<uint8_t>&>(texture.GetPixelData());

    for (uint32_t row = 0; row < bitmap.Height; ++row)
    {
        size_t srcOffset = row * bitmap.Width;
        size_t dstOffset = (y + row) * page.Width + x;

        std::memcpy(&pixels[dstOffset],
            &bitmap.Data[srcOffset],
            bitmap.Width);
    }

    page.IsDirty = true;

    GlyphInfo info;
    info.U0 = static_cast<uint16_t>((x * 65535.0f) / page.Width);
    info.V0 = static_cast<uint16_t>((y * 65535.0f) / page.Height);
    info.U1 = static_cast<uint16_t>(((x + bitmap.Width) * 65535.0f) / page.Width);
    info.V1 = static_cast<uint16_t>(((y + bitmap.Height) * 65535.0f) / page.Height);
    //info.Advance = bitmap.Advance;
    info.Width = static_cast<uint16_t>(bitmap.Width);
    info.Height = static_cast<uint16_t>(bitmap.Height);
    info.PageIndex = section.PageIndex;

    return info;
}

FontSection& FontAtlas::GetOrCreateFontSection(FontHandle font)
{
    auto it = m_Sections.find(font);
    if (it != m_Sections.end())
        return it->second;

    if (m_Pages.empty())
        CreateNewPage();

    auto& page = m_Pages.back();

    auto pos = page.Packer.Pack(256, 256);
    if (!pos)
    {
        CreateNewPage();
        page = m_Pages.back();
        pos = page.Packer.Pack(256, 256);
    }

    auto [x, y] = *pos;

    FontSection section = {};
    section.Font = font;
    section.PageIndex = static_cast<uint16_t>(m_Pages.size() - 1);
    section.X = x;
    section.Y = y;
    section.Width = 256;
    section.Height = 256;
    section.Packer = RectPacker(256, 256);

    auto fallbackInfo = RasterizeAndPack(font, 0xFFFD);
    if (!fallbackInfo)
        fallbackInfo = RasterizeAndPack(font, 0);

    if (fallbackInfo)
        section.GlyphTable.Glyphs.push_back(*fallbackInfo);
    else
        section.GlyphTable.Glyphs.push_back(m_GlobalFallback);

    section.GlyphTable.FallbackGlyphIdx = 0;

    m_Sections.emplace(font, std::move(section));
    return m_Sections.at(font);
}

void FontAtlas::InitializeGlobalFallback()
{
    m_GlobalFallback.U0 = 0;
    m_GlobalFallback.V0 = 0;
     //m_GlobalFallback.U1 = static_cast<uint16_t>(12.0f / 2048.0f * 65535.0f);
    //m_GlobalFallback.V1 = static_cast<uint16_t>(16.0f / 2048.0f * 65535.0f);
    m_GlobalFallback.Advance = 14.0f;
    m_GlobalFallback.Width = 12;
    m_GlobalFallback.Height = 16;
    m_GlobalFallback.PageIndex = 0;
}

AtlasPage& FontAtlas::CreateNewPage()
{
    AtlasPage page{};
    page.IsDirty = true;
    page.Packer = RectPacker();

    auto imageData = MakeShared<AssetHandler::ImageData>();

    TextureDesc desc;
    desc.MinFilter = TextureFilter::Linear;
    desc.MagFilter = TextureFilter::Linear;
    desc.WrapU = TextureWrap::ClampToBorder;
    desc.WrapV = TextureWrap::ClampToBorder;

    //auto texture = MakeShared<Texture2D>(imageData, desc);
    //page.Texture = texture->GetInstanceID();
	page.Texture = Texture2D(imageData, desc);

    m_Pages.push_back(std::move(page));
    return m_Pages.back();
}