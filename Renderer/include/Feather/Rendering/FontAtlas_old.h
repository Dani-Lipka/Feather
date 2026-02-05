#pragma once

/*
#include <vector>
#include <unordered_map>
#include <future>

#include "Font.h"
#include "GlyphRasterizer.h"

#include "Feather/Core/MathTypes.h"

namespace Feather::Rendering
{
	struct Texture;
	class ResourceManager;
	class RenderingContext;

	enum class FontAtlasType
	{
		SDF = 0,
		Bitmap = 1,
		BitmapSDF = 2,
		MSDF = 3,
		Default = FontAtlasType::Bitmap
	};

	struct FontGlyph 
	{
		Vec2 UVTopLeft;
		Vec2 UVBottomRight;
		int32_t OffsetX;
		int32_t OffsetY;
		int32_t AdvanceX;
		uint32_t Width;
		uint32_t Height;
	};

	struct FontGlyphSet 
	{
		std::unordered_map<uint32_t, FontGlyph> Glyphs;
	};

	struct GlyphInfo 
	{
		wchar_t character;
		int		width;
		int		height;
		int		offsetX;
		int		offsetY;
		float	u1, v1, u2, v2; // UV coordinates
		int		textureIndex;     // Index of the texture in the atlas
	};

	struct FontSection 
	{
		std::wstring	fontName;
		float			fontSize;
		std::unordered_map<wchar_t, GlyphInfo> glyphs;
	};




	struct GlyphKey
	{
		FontHandle FontHandle;
		uint32_t Codepoint;
	};

	struct GlyphKeyHash
	{
		size_t operator()(const GlyphKey& key) const {
			return FontDescriptor()(key.FontHandle) ^
				(std::hash<uint32_t>()(key.Codepoint) << 3);
		}
	};

	class RectanglePacker
	{
	public:
		struct Node
		{
			uint32_t X, Y, Width, Height;
			bool Used = false;
			std::unique_ptr<Node> Right, Down;
		};

		RectanglePacker(uint32_t width, uint32_t height);

		// Returns nullptr if can't fit
		Node* Insert(uint32_t width, uint32_t height);
		void Reset();

		float GetUtilization() const { return m_UsedArea / float(m_Width * m_Height); }

	private:
		Node* FindNode(Node* root, uint32_t width, uint32_t height);
		Node* SplitNode(Node* node, uint32_t width, uint32_t height);

		std::unique_ptr<Node> m_Root;
		uint32_t m_Width, m_Height;
		uint32_t m_UsedArea = 0;
	};

	class AtlasPage
	{
	public:
		AtlasPage(uint32_t width, uint32_t height, PixelFormat format);
		~AtlasPage() = default;

		TextureHandle GetTexture() const;

		float GetUtilization() const { return m_Packer.GetUtilization(); }
		bool IsDirty() const { return m_Dirty.load(); }

	private:
		void MarkDirty() { m_Dirty.store(true); }

		std::unique_ptr<RectanglePacker> m_Packer;
		mutable std::shared_mutex m_Mutex;
		std::atomic<bool> m_Dirty{ false };

		mutable std::shared_mutex m_Mutex;
		std::atomic<bool> m_Dirty{ false };

		uint32_t m_Width, m_Height;
		PixelFormat m_Format;
		TextureHandle m_Texture;
	};

	class GlyphLoader
	{
	public:
		struct LoadRequest
		{
			GlyphKey Key;
			std::promise<GlyphMetrics> Promise;
		};

		GlyphLoader(uint32_t numWorkers = std::thread::hardware_concurrency());
		~GlyphLoader();

		// Request glyph loading (returns future)
		std::future<GlyphMetrics> RequestGlyph(const GlyphKey& key);

		// Shutdown loader
		void Shutdown();

	private:
		void WorkerThread();
		bool ProcessLoadRequest(const LoadRequest& request);

		std::vector<std::thread> m_Workers;
		std::queue<LoadRequest> m_RequestQueue;
		std::mutex m_QueueMutex;
		std::condition_variable m_QueueCV;
		std::atomic<bool> m_Shutdown{ false };

		// Rasterizers per thread to avoid conflicts
		thread_local std::unique_ptr<GlyphRasterizer> m_Rasterizer;
	};

	class FontAtlas
	{
	public:
		FontAtlas(FontAtlasType type = FontAtlasType::Default, GlyphRasterizerType rasterizer = GlyphRasterizerType::Default, uint32_t textureWidth = 1024, uint32_t textureHeight = 1024);
		~FontAtlas() = default;

		void AddFont(std::shared_ptr<Font> font, const std::vector<uint32_t>& codepoints);
		const FontGlyph* GetGlyph(const std::shared_ptr<Font>& font, uint32_t codepoint) const;

		bool PackGlyph(const GlyphBitmap& bitmap, FontGlyph& outGlyph);

		bool UploadToTexture(ResourceManager* resourceManager);
		Texture* GetTexture() const { return m_AtlasTexture; }


		// Rasterizes all the fonts glyphs into the atlas texture
		void  Bake();
	private:
		FontAtlasType						m_AtlasType;
		GlyphRasterizerType					m_RasterizerType;	
		bool								m_ReBake = true;

		std::unique_ptr<GlyphRasterizer>						m_Rasterizer;
		std::unordered_map<std::shared_ptr<Font>, FontGlyphSet> m_FontGlyphs;
		Texture*												m_AtlasTexture;

		struct QueuedFont 
		{
			std::shared_ptr<Font> FontPtr;
			std::vector<uint32_t> Codepoints;
		};

		std::vector<QueuedFont>				m_QueuedFonts; // queued for baking

		std::vector<uint8_t>				m_TextureBuffer;
		uint32_t							m_TextureWidth;
		uint32_t							m_TextureHeight;

		// packing state
		uint32_t							m_CursorX = 1;
		uint32_t							m_CursorY = 1;
		uint32_t							m_RowHeight = 0;

		friend class RenderingContext;
	};
}
*/