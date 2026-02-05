#include "Feather/Rendering/RenderingContext.h"

#include "Feather/Rendering/GraphicsBackend.h"
#include "GraphicsBackend/WindowRenderer.h"

#include "Feather/Platform/SystemWindow.h"

#include "Feather/Renderer.h"

#include "Feather/Core/Logger.h"

using namespace Feather::Rendering;
using namespace Feather::Core;

RenderingContext::RenderingContext(Platform::SystemWindow* window, std::shared_ptr<WindowRenderer> backend)
	: m_WindowRenderer(backend), m_ActiveViewport(nullptr)
{
	m_SharedData.Window = window;

	//m_SharedData.FontAtlas = Vec2(1 / 64.f, 1 / 64.f);
}

RenderingContext::~RenderingContext()
{
}

Viewport* RenderingContext::CreateViewport(const ViewportSpec& spec)
{
	auto viewport = std::make_unique<Viewport>(spec);
	viewport->m_Data.ScaleWithWindow = false;
	viewport->m_VpSharedData = &m_SharedData;

	if (spec.ScaleWithWindow)
	{
		viewport->SetScaleWithWindow(true);
	}

	Viewport* ptr = viewport.get();
	auto id = viewport->GetInstanceID();

	if (m_DefaultViewport == Viewport::INVALID_INSTANCE_ID)
	{
		m_DefaultViewport = id;
	}

	m_Viewports[id] = std::move(viewport);
	return ptr;
}

void RenderingContext::RemoveViewport(Viewport* viewport)
{
	if (!viewport)
	{
		throw std::runtime_error("RemoveViewport(Viewport*): viewport is nullptr!");
		return;
	}

	RemoveViewport(viewport->GetInstanceID()); // <<< Just call the ID version
}

void RenderingContext::RemoveViewport(ViewportID_t viewportID)
{
	auto it = m_Viewports.find(viewportID);
	if (it != m_Viewports.end())
	{
		if (m_ActiveViewport == it->second.get())
			m_ActiveViewport = nullptr;

		m_Viewports.erase(it);
	}
	else
	{
		throw std::runtime_error("RemoveViewport(ID): viewport ID not found!");
	}
}

void RenderingContext::SetActiveViewport(ViewportID_t viewportID)
{
	auto it = m_Viewports.find(viewportID);
	if (it != m_Viewports.end())
	{
		m_ActiveViewport = it->second.get();
	}
	else
	{
		throw std::runtime_error("SetActiveViewport(ID): viewport ID not found!");
	}
}

void RenderingContext::SetActiveViewport(Viewport* viewport)
{
	if (!viewport)
	{
		throw std::runtime_error("SetActiveViewport(Viewport*): viewport is nullptr!");
		return;
	}

	SetActiveViewport(viewport->GetInstanceID());
}

uint32_t RenderingContext::CreateDrawLayer(Viewport* viewport)
{
	if (!viewport)
	{
		viewport = GetActiveViewport();
		if (!viewport)
			throw std::runtime_error("RenderingContext::CreateDrawLayer: No active viewport!");
	}

	return viewport->CreateDrawLayer();
}

void RenderingContext::RemoveDrawLayer(uint32_t layerID, Viewport* viewport)
{
	if (!viewport)
	{
		viewport = GetActiveViewport();
		if (!viewport)
			throw std::runtime_error("RenderingContext::RemoveDrawLayer: No active viewport!");
	}

	viewport->RemoveDrawLayer(layerID);
}

void RenderingContext::SetActiveDrawLayer(DrawLayer layer, Viewport* viewport)
{
	if (!viewport)
	{
		viewport = GetActiveViewport();
		if (!viewport)
			throw std::runtime_error("RenderingContext::SetActiveDrawLayer: No active viewport!");
	}

	viewport->SetActiveDrawLayer(layer);
}

DrawLayer RenderingContext::GetActiveDrawLayer(Viewport* viewport) const
{
	if (!viewport)
	{
		viewport = GetActiveViewport();
		if (!viewport)
			return DrawLayer::Invalid;
	}

	return viewport->GetActiveDrawLayer();
}

void RenderingContext::BeginFrame()
{
	if (!m_WindowRenderer)
	{
		FEATHER_LOG_ERROR("No WindowRenderer set!");
		return;
	}

	[[maybe_unused]] auto res = m_WindowRenderer->BeginFrame();

	//auto atlasTextures = Renderer::Instance().GetResourceManager().GetFontAtlas().GetAtlasTextures();

	/*
	if (fontAtlas.get() && fontAtlas->)
	{
		fontAtlas->Bake();
		fontAtlas->UploadToTexture(&Renderer::Instance().GetResourceManager());
		fontAtlas->m_Rebuild = false;
	}
	*/

	for (auto& [vp_key, vp] : m_Viewports)
	{
		vp->BeginFrame();

		for (auto& [dl_key, drawlist] : vp->m_Drawlists)
		{
			/*
			if (!atlasTextures.empty())
			{
				auto firstTexture = Renderer::Instance().GetResourceManager().GetTexture(atlasTextures[0]);
				if (firstTexture)
				{
					drawlist->PushTexture(firstTexture->GetBackendHandle());
				}
			}
			*/

			//drawlist->PushTexture(fontAtlas->m_AtlasTexture->m_BackendHandle);
			drawlist->PushClipRect(Vec2(0, 0), vp->Size());
		}
	}

	m_ActiveViewport = m_Viewports.at(m_DefaultViewport).get();
}

void RenderingContext::EndFrame()
{
	m_WindowRenderer->EndFrame(*this);
}

void RenderingContext::Begin2D()
{
	// Bake AtalasTexture if needed
	[[maybe_unused]] auto& rm = Renderer::Instance().GetResourceManager();

	//if (rm.m_FontAtlas)


	//auto& fontAtlasTex = Renderer::Instance().GetResourceManager().m_FontAtlas->m_AtlasTexture;

	//if (fontAtlasTex) {
	//	DrawImage(fontAtlasTex, {0, 0}, fontAtlasTex->GetSize());
	//}

}

void RenderingContext::Begin3D()
{
}

void RenderingContext::End2D()
{
}

void RenderingContext::End3D()
{
}

void RenderingContext::Render()
{
	Render2D();
}

void RenderingContext::Render2D()
{
	for (auto& [key, vp] : m_Viewports)
	{
		m_WindowRenderer->RenderViewport(vp.get());
	}

	m_WindowRenderer->FinishCommandList();
}

void RenderingContext::DrawRectangle(const Vec2& topLeft, const Vec2& botRight, float thickness, const Color& col, DrawLayer layer)
{
	Viewport::DrawlistID_T drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddRectangle(topLeft, botRight, thickness, col);
}

void RenderingContext::DrawFilledRectangle(const Vec2& topLeft, const Vec2& botRight, const Color& col, DrawLayer layer)
{
	auto drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddFilledRectangle(topLeft, botRight, col);
}

void RenderingContext::DrawLine(const Vec2& pos1, const Vec2& pos2, float thickness, const Color& col, bool enableAA, DrawLayer layer)
{
	auto drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddLine(pos1, pos2, thickness, col, enableAA);
}

void RenderingContext::DrawTriangle(const Vec2& pos1, const Vec2& pos2, const Vec2& pos3, const Color& col, DrawLayer layer)
{
	auto drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddTriangle(pos1, pos2, pos3, col);
}

void RenderingContext::DrawGradient(const Vec2& topLeft, const Vec2& botRight, const Graphics2D::Gradient& type, const Color& lt, const Color& lb, const Color& rt, const Color& rb, DrawLayer layer)
{
	auto drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddGradient(topLeft, botRight, type, lt, lb, rt, rb);
}

void RenderingContext::DrawImage(const Texture2D* texture, const Vec2& topLeft, const Vec2& botRight, const Color& col, const Rect& uv, DrawLayer layer)
{
	auto drawlistHandle = Graphics2D::Drawlist::INVALID_INSTANCE_ID;

	if (layer == DrawLayer::Active)
		drawlistHandle = m_ActiveViewport->m_ActiveDrawlistHandle;
	else
		drawlistHandle = m_ActiveViewport->m_StandardLayers[layer];

	auto& drawlist = m_ActiveViewport->m_Drawlists.at(drawlistHandle);
	drawlist->AddImage(*texture, topLeft, botRight, col, uv);
}
