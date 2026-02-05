#pragma once

#include "Viewport.h"

#include "Feather/Platform/SystemWindow.h"

namespace Feather::Rendering
{
	class GraphicsBackend;
	class WindowRenderer;

	class Texture2D;

	class RenderingContext
	{
		using CallbackHandle = Platform::SystemWindowCallbackHandle;
		using ViewportID_t = Viewport::InstanceID_t;
	public:
		~RenderingContext();

		RenderingContext(const RenderingContext&) = delete;
		RenderingContext& operator=(const RenderingContext&) = delete;
		RenderingContext(RenderingContext&&) = delete;
		RenderingContext& operator=(RenderingContext&&) = delete;
	protected:
		RenderingContext(Platform::SystemWindow* window, std::shared_ptr<WindowRenderer> backend);
	public:
		static std::unique_ptr<RenderingContext> Create(Platform::SystemWindow* window, std::shared_ptr<WindowRenderer> backend)
		{
			return std::unique_ptr<RenderingContext>(new RenderingContext(window, backend));
		}

		void BeginFrame();
		void EndFrame();

		void Begin3D();
		void Begin2D();

		void End2D();
		void End3D();

		void Render(); // Rename to submit

		Viewport* CreateViewport(const ViewportSpec& spec);
		void RemoveViewport(ViewportID_t id);
		void RemoveViewport(Viewport* viewport);

		void SetActiveViewport(Viewport* viewport);
		void SetActiveViewport(ViewportID_t viewportID);

		uint32_t CreateDrawLayer(Viewport* viewport = nullptr);
		void RemoveDrawLayer(uint32_t layerID, Viewport* viewport = nullptr);

		void SetActiveDrawLayer(DrawLayer layer, Viewport* viewport = nullptr);
		DrawLayer GetActiveDrawLayer(Viewport* viewport = nullptr) const;

		void DrawLine(const Vec2& pos1, const Vec2& pos2, float thickness = 1, const Color& col = Color(0xFFFFFFFF), bool enableAA = true, DrawLayer layer = DrawLayer::Active);
		void DrawRectangle(const Vec2& pos1, const Vec2& pos2, float thickness = 1, const Color& col = Color(0xFFFFFFFF), DrawLayer layer = DrawLayer::Active);
		void DrawFilledRectangle(const Vec2& pos1, const Vec2& pos2, const Color& col = Color(0xFFFFFFFF), DrawLayer layer = DrawLayer::Active);
		void DrawTriangle(const Vec2& pos1, const Vec2& pos2, const Vec2& pos3, const Color& col = Color(0xFFFFFFFF), DrawLayer layer = DrawLayer::Active);
		void DrawGradient(const Vec2& topLeft, const Vec2& botRight, const Graphics2D::Gradient& type, const Color& lt, const Color& lb, const Color& rt = Color(), const Color& rb = Color(), DrawLayer layer = DrawLayer::Active);
		void DrawImage(const Texture2D* texture, const Vec2& topLeft, const Vec2& botRight, const Color& col = Color(0xFFFFFFFF), const Rect& uv = Rect{ 0, 0, 1, 1 }, DrawLayer layer = DrawLayer::Active);

		//void SetVSync(bool state = true);
		//void SetFullscreen(bool state = true);

		inline Viewport* GetActiveViewport() const { return m_ActiveViewport; }
	private:
		void Render2D();
		//void Render3D();

		ViewportID_t m_DefaultViewport;
		ViewportSharedData m_SharedData;
		CallbackHandle m_CloseHandle;
		Core::Shared<WindowRenderer> m_WindowRenderer;
		std::unordered_map<ViewportID_t, Core::Unique<Viewport>> m_Viewports;
		Viewport* m_ActiveViewport;
		
		friend class Renderer;
		friend class GraphicsBackend;
		friend class DirectX11;
		friend class DirectX11WindowRenderer;
	};
}