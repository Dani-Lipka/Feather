#include "Feather/Rendering/Viewport.h"

#include "Feather/Platform/Window.h"

#include <stdexcept>
#include <algorithm>

using namespace Feather::Rendering;
using namespace Feather::Rendering::Graphics2D;

Viewport::Viewport(const ViewportSpec& spec)
    : m_Spec(spec)
    , m_Drawlists(3) // bucket count, fine
    , m_Data{ spec.X, spec.Y, spec.Width, spec.Height, spec.ScaleWithWindow }
{
    m_DrawListSharedData.ViewportSize = Vec2(m_Data.Width, m_Data.Height);

    for (int i = 0; i < 3; i++)
    {
        auto drawlist = std::make_unique<Graphics2D::Drawlist>();
        drawlist->m_SharedData = &m_DrawListSharedData;

        auto handle = drawlist->GetInstanceID();
        DrawLayer layer = static_cast<DrawLayer>(i);

        m_StandardLayers[layer] = handle;
        m_Drawlists.emplace(handle, std::move(drawlist));
    }

    m_ActiveDrawlistHandle = m_StandardLayers[DrawLayer::Background];
    m_ActiveDrawlist = m_Drawlists.at(m_ActiveDrawlistHandle).get();
}

void Viewport::BeginFrame()
{
    for (auto& [id, drawlist] : m_Drawlists)
        drawlist->Clear();

    m_ActiveDrawlistHandle = m_StandardLayers[DrawLayer::Background];
    m_ActiveDrawlist = m_Drawlists.at(m_ActiveDrawlistHandle).get();
}

void Viewport::EndFrame()
{
}

uint32_t Viewport::CreateDrawLayer()
{
    auto drawlist = std::make_unique<Drawlist>();
    drawlist->m_SharedData = &m_DrawListSharedData;

    auto handle = drawlist->GetInstanceID();
    m_Drawlists.emplace(handle, std::move(drawlist));

    return static_cast<uint32_t>(handle.Index);
}

void Viewport::RemoveDrawLayer(uint32_t layerID)
{
    // Find by index (don’t assume generation == 0)
    auto it = std::find_if(m_Drawlists.begin(), m_Drawlists.end(),
        [layerID](const auto& kv) { return kv.first.Index == layerID; });

    if (it == m_Drawlists.end())
        throw std::runtime_error("RemoveDrawLayer(ID): drawlist not found!");

    const DrawlistID_T id = it->first;

    // If removing active, reset active to Background (or invalid if background is gone)
    if (m_ActiveDrawlistHandle == id)
    {
        auto bgIt = m_StandardLayers.find(DrawLayer::Background);
        if (bgIt != m_StandardLayers.end() && bgIt->second != id)
        {
            m_ActiveDrawlistHandle = bgIt->second;
            m_ActiveDrawlist = m_Drawlists.at(m_ActiveDrawlistHandle).get();
        }
        else
        {
            m_ActiveDrawlistHandle = Drawlist::INVALID_INSTANCE_ID;
            m_ActiveDrawlist = nullptr;
        }
    }

    // Remove from standard layer mapping if present
    for (auto it2 = m_StandardLayers.begin(); it2 != m_StandardLayers.end(); )
    {
        if (it2->second == id) it2 = m_StandardLayers.erase(it2);
        else ++it2;
    }

    // Finally erase the drawlist itself
    m_Drawlists.erase(it);
}

void Viewport::SetActiveDrawLayer(DrawLayer layer)
{
    if (layer == DrawLayer::Active)
        return;

    auto it = m_StandardLayers.find(layer);
    if (it == m_StandardLayers.end())
        throw std::runtime_error("SetActiveDrawLayer: standard layer not found!");

    const auto id = it->second;

    m_ActiveDrawlist = m_Drawlists.at(id).get();
    m_ActiveDrawlistHandle = id;
}

DrawLayer Viewport::GetActiveDrawLayer() const
{
    for (const auto& [layer, id] : m_StandardLayers)
    {
        if (id == m_ActiveDrawlistHandle)
            return layer;
    }

    return DrawLayer::Invalid;
}

void Viewport::SetSize(float width, float height)
{
    m_Data.Width = width;
    m_Data.Height = height;
}

void Viewport::SetPos(float x, float y)
{
    m_Data.X = x;
    m_Data.Y = y;
}

void Viewport::SetScaleWithWindow(bool enable)
{
    if (m_Data.ScaleWithWindow == enable)
        return;

    m_Data.ScaleWithWindow = enable;

    // If we don't have a window yet, just flip the flag and bail safely.
    if (!m_VpSharedData || !m_VpSharedData->Window)
        return;

    // Snap immediately to current window size
    SetSize((float)m_VpSharedData->Window->GetWidth(),
        (float)m_VpSharedData->Window->GetHeight());

    if (enable)
    {
        if (m_ResizeHandle == Core::EventCallback<>::INVALID_HANDLE)
        {
            m_ResizeHandle = m_VpSharedData->Window->RegisterCallback(
                Platform::WindowEvent::Resize,
                [this]()
                {
                    if (!m_VpSharedData || !m_VpSharedData->Window)
                        return;

                    SetSize((float)m_VpSharedData->Window->GetWidth(),
                        (float)m_VpSharedData->Window->GetHeight());
                });
        }
    }
    else
    {
        const auto invalidHandle = Core::EventCallback<>::INVALID_HANDLE;
        if (m_ResizeHandle != invalidHandle)
        {
            m_VpSharedData->Window->UnregisterCallback(Platform::WindowEvent::Resize, m_ResizeHandle);
            m_ResizeHandle = invalidHandle;
        }
    }
}
