#pragma once

#include <memory>
#include <unordered_map>

#include "Drawlist.h"

//#include "Feather/Core/ResourceHandle.h"
#include "Feather/Core/CallbackHandler.h"

namespace Feather::Platform
{
	class SystemWindow;
}

namespace Feather::Rendering
{
	class Texture2D;

	enum class DrawLayer : uint32_t
	{
		Background = 0,
		Midground = 1,
		Foreground = 2,
		Active = static_cast<uint32_t>(-2), // Special
		Invalid = static_cast<uint32_t>(-1) // UniqueObject INVALID_ID (UINT64_MAX)
	};

	struct ViewportSpec
	{
		float	X, Y;
		float	Width, Height;
		bool	ScaleWithWindow;
	};

	struct ViewportSharedData
	{
		Platform::SystemWindow* Window = nullptr;
		Texture2D* FontAtlas = nullptr;
	};

	class Viewport : public Core::InstanceIDProvider<Viewport>
	{
	public:
		using Drawlist = Graphics2D::Drawlist;
		using DrawlistID_T = Drawlist::InstanceID_t;
		using DrawListSharedData = Graphics2D::DrawListSharedData;
		using CallbackHandle = Core::InstanceID<>;

		Viewport(const ViewportSpec& spec);
	
		void BeginFrame();
		void EndFrame();

		uint32_t CreateDrawLayer();
		void RemoveDrawLayer(uint32_t layerID);

		void SetActiveDrawLayer(DrawLayer layer);
		DrawLayer GetActiveDrawLayer() const;

		void SetSize(float width, float height);
		void SetPos(float x, float y);
		void SetScaleWithWindow(bool enable);

		float GetX() const { return m_Data.X; }
		float GetY() const { return m_Data.Y; }
		float GetWidth() const { return m_Data.Width; }
		float GetHeight() const { return m_Data.Height; }
		Vec2 Size()	const { return { m_Data.Width, m_Data.Height }; }

	private:

		ViewportSpec m_Spec = {};
		CallbackHandle m_ResizeHandle = Core::EventCallback<>::INVALID_HANDLE;
		ViewportSharedData* m_VpSharedData = nullptr;
		DrawListSharedData m_DrawListSharedData = {};
		Drawlist* m_ActiveDrawlist = nullptr;
		std::unordered_map<DrawlistID_T, Core::Unique<Drawlist>> m_Drawlists;
		std::unordered_map<DrawLayer, DrawlistID_T> m_StandardLayers;
		DrawlistID_T m_ActiveDrawlistHandle;

		struct ViewportData 
		{
			float X, Y;
			float Width, Height;
			bool  ScaleWithWindow;
		};

		ViewportData m_Data = {};
		
		friend class RenderingContext;
		friend class DirectX11WindowRenderer;
	};

	using ViewportHandle = Viewport::InstanceID_t;
}