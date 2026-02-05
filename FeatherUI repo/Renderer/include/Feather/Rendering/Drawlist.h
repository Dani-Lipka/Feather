#pragma once

#include <vector>

#include "Feather/Rendering/Texture2D.h"
#include "Feather/Rendering/Font.h"

namespace Feather::Rendering
{
	class RenderingContext;
	class DirectX11WindowRenderer;
	class DirectX11; // Forward declaration
	class Viewport;
}

namespace Feather::Rendering::Graphics2D
{
	typedef unsigned short	VertexIndex;

	enum Gradient
	{
		Vertical = 0,
		Horizontal = 1
	};

	enum class TextBorder
	{
		None = 0,
		DropShadow = 1,
		Outline = 2
	};

	struct Vertex
	{
		Vec2 Pos;
		Vec2 UV;
		Color Color;
	};

	struct DrawCommand
	{
		Rect ClippingRect;
		void* Texture = nullptr;
		uint32_t VertexOffset = 0;
		uint32_t IndexOffset = 0;
		uint32_t ElementCount = 0;
	};

	struct DrawCommandHeader
	{
		Rect ClippingRect;
		void* Texture;
		uint32_t VertexOffset;
	};

	struct DrawListSharedData
	{
		Vec2 ViewportSize;
		Vec2 FontAlasWhitePixelUV = { 1.f / 1024.f, 1.f / 1024.f };
	};

	class Drawlist : public Core::InstanceIDProvider<Drawlist>
	{
		using TextureHandle = Texture2D::InstanceIDProvider::InstanceID_t;
		using FontHandle = Font::InstanceIDProvider::InstanceID_t;

	public:
		Drawlist() = default;
		~Drawlist();
		void Clear();

		void AddLine(Vec2 pos1, Vec2 pos2, float thickness, Color col = White, bool enableAA = true);
		void AddRectangle(Vec2 topLeft, Vec2 botRight, float thickness = 1, Color col = White);
		void AddFilledRectangle(Vec2 topLeft, Vec2 botRight, Color col = White);
		void AddTriangle(Vec2 pos1, Vec2 pos2, Vec2 pos3, Color col = White);
		void AddGradient(Vec2 topLeft, Vec2 botRight, Gradient type, Color lt, Color lb, Color rt = Color{}, Color rb = Color{});
		
	private:
		//void AddImage(TextureHandle handle, Vec2 topLeft, Vec2 botRight, Color col = White, Rect uv = Rect{ 0, 0, 1, 1 });
		//void AddText(FontHandle handle, Vec2 pos, Color color, TextBorder border = TextBorder::None, std::string_view fmt = "", std::string_view text = "");
		//void AddText(const Vec2& pos, const Color& color, TextBorder border = TextBorder::None);
		//void AddText(FontHandle font, const Vec2& pos, const Color& color, const char* text, TextBorder border);
		void AddImage(const Texture2D& texture, Vec2 topLeft, Vec2 botRight, Color col = White, Rect uv = Rect{ 0, 0, 1, 1 });
		void AddText(const Font& font, Vec2 pos, Color color, TextBorder border = TextBorder::None, std::string_view fmt = "", std::string_view text = "");

		//Vec2f CalcTextSize(FontHandle font, const char* text);
		//Vec2f CalcTextSize(const Font& font, const char* text);
		//Vec2f CalcTextSize(const char* text); // Uses default font

		void PushClipRect(Vec2 topLeft, Vec2 botRight);
		void PopClipRect();
		void PushTexture(void* texture);
		void PopTexture();
		//void PushFont(FontHandle font);
		//void PopFont();

	private:
		void Reserve(uint32_t vertexCount, uint32_t indexCount);
		void AddDrawCommand();
		void ClipRectChange();
		void TextureChange();
	
	private:
		DrawListSharedData* m_SharedData = nullptr;

		std::vector<DrawCommand> m_DrawCommands;
		std::vector<VertexIndex> m_IndexBuffer;
		std::vector<Vertex>	m_VertexBuffer;
		DrawCommandHeader m_CommandHeader;
		uint32_t m_VertexCurrentIndex = 0;
		Vertex*	m_VertexWritePtr = nullptr;
		VertexIndex* m_IndexWritePtr = nullptr;
		int m_VTXCount = 0;
		int	m_IDXCount = 0;
		std::vector<Rectf> m_ClippingRectStack;
		std::vector<void*> m_TextureHandleStack;

		friend class Feather::Rendering::DirectX11WindowRenderer;
		friend class Feather::Rendering::RenderingContext;
		friend class Feather::Rendering::Viewport;
	};
}