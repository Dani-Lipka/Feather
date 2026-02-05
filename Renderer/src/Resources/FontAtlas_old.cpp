/*
#include "Feather/Rendering/FontAtlas.h"

#include "../GlyphRasterizer/GDI/GDIRasterizer.h"

#include "Feather/Rendering/ResourceManager.h"

using namespace Feather::Rendering;

FontAtlas::FontAtlas(FontAtlasType type, GlyphRasterizerType rasterizer, uint32_t textureWidth, uint32_t textureHeight) :
	m_AtlasType(type), m_AtlasTexture(nullptr), m_RasterizerType(rasterizer), m_TextureWidth(textureWidth), m_TextureHeight(textureHeight), m_TextureBuffer(textureWidth* textureHeight, 0)
{
	switch (rasterizer)
	{
	case GlyphRasterizerType::GDI:
		m_Rasterizer = std::make_unique<GDIRasterizer>();
		break;

	case GlyphRasterizerType::GDIPLUSPLUS:
		m_Rasterizer = new GDIPRasterizer();
		break;
	case GlyphRasterizerType::DirectWrite:
		m_Rasterizer = new DirectWriteRasterizer();
		break;
	case GlyphRasterizerType::Direct2D:
		m_Rasterizer = new Direct2DRasterizer();
		break;
	default:
		m_Rasterizer = new Direct2DRasterizer();
		break;
		
	}
}

void FontAtlas::AddFont(std::shared_ptr<Font> font, const std::vector<uint32_t>& codepoints) 
{
	m_QueuedFonts.push_back({ std::move(font), codepoints });
}

const FontGlyph* FontAtlas::GetGlyph(const std::shared_ptr<Font>& font, uint32_t codepoint) const 
{
	auto it = m_FontGlyphs.find(font);
	if (it == m_FontGlyphs.end())
		return nullptr;

	const auto& glyphs = it->second.Glyphs;
	auto g = glyphs.find(codepoint);
	return (g != glyphs.end()) ? &g->second : nullptr;
}

bool FontAtlas::PackGlyph(const GlyphBitmap& bitmap, FontGlyph& outGlyph) 
{
	if (bitmap.Width == 0 || bitmap.Height == 0)
		return false;

	if (m_CursorX + bitmap.Width + 1 >= m_TextureWidth) 
	{
		m_CursorX = 1;
		m_CursorY += m_RowHeight + 1;
		m_RowHeight = 0;
	}

	if (m_CursorY + bitmap.Height + 1 >= m_TextureHeight)
		return false; // texture full

	for (uint32_t y = 0; y < bitmap.Height; ++y) 
	{
		for (uint32_t x = 0; x < bitmap.Width; ++x) 
		{
			uint8_t alpha = bitmap.Pixels[y * bitmap.Width + x];
			m_TextureBuffer[(m_CursorY + y) * m_TextureWidth + (m_CursorX + x)] = alpha;
		}
	}

	outGlyph.UVTopLeft = Vec2(
		static_cast<float>(m_CursorX) / m_TextureWidth,
		static_cast<float>(m_CursorY) / m_TextureHeight);

	outGlyph.UVBottomRight = Vec2(
		static_cast<float>(m_CursorX + bitmap.Width) / m_TextureWidth,
		static_cast<float>(m_CursorY + bitmap.Height) / m_TextureHeight);

	m_RowHeight = std::max(m_RowHeight, bitmap.Height);
	m_CursorX += bitmap.Width + 1;

	return true;
}

void FontAtlas::Bake()
{
	m_TextureBuffer.assign(m_TextureWidth * m_TextureHeight, 0);
	m_CursorX = 1;
	m_CursorY = 1;
	m_RowHeight = 0;

	for (const auto& queued : m_QueuedFonts) 
	{
		if (!m_Rasterizer->LoadFont(queued.FontPtr))
			continue;

		FontGlyphSet& glyphSet = m_FontGlyphs[queued.FontPtr];

		for (uint32_t cp : queued.Codepoints) {
			GlyphBitmap bitmap;
			if (!m_Rasterizer->RasterizeGlyph(cp, bitmap))
				continue;

			FontGlyph glyph;
			if (!PackGlyph(bitmap, glyph))
				continue;

			glyph.OffsetX = bitmap.OffsetX;
			glyph.OffsetY = bitmap.OffsetY;
			glyph.AdvanceX = bitmap.AdvanceX;
			glyph.Width = bitmap.Width;
			glyph.Height = bitmap.Height;

			glyphSet.Glyphs[cp] = glyph;
		}

		m_Rasterizer->UnloadFont();
	}

	// Top left white pixel
	for (uint32_t y = 0; y < 2; ++y)
	{
		for (uint32_t x = 0; x < 2; ++x)
		{
			m_TextureBuffer[y * m_TextureWidth + x] = 255;
		}
	}

	m_QueuedFonts.clear();
}

bool FontAtlas::UploadToTexture(ResourceManager* resourceManager) 
{
	if (m_TextureBuffer.empty() || !resourceManager)
		return false;

	const size_t pixelCount = m_TextureWidth * m_TextureHeight;
	std::vector<uint8_t> rgbaBuffer(pixelCount * 4);

	for (size_t i = 0; i < pixelCount; ++i) 
	{
		uint8_t alpha = m_TextureBuffer[i];
		rgbaBuffer[i * 4 + 0] = 255;   // R
		rgbaBuffer[i * 4 + 1] = 255;   // G
		rgbaBuffer[i * 4 + 2] = 255;   // B
		rgbaBuffer[i * 4 + 3] = alpha; // A
	}

	m_AtlasTexture = resourceManager->CreateTextureFromBuffer(rgbaBuffer.data(), rgbaBuffer.size(), m_TextureWidth, m_TextureHeight, PixelFormat::RGBA).lock().get();

	return m_AtlasTexture != nullptr;
}

*/
