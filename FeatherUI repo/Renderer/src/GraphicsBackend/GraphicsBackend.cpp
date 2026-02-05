#include "Feather/Rendering/GraphicsBackend.h"
#include "Feather/Platform/SystemWindow.h"

#include "Directx/DirectX11.h"

using namespace Feather::Core;
using namespace Feather::Platform;
using namespace Feather::Rendering;

using WndRendererPtr = GraphicsBackend::WndRendererPtr;

FResult<WndRendererPtr, RendererError> GraphicsBackend::CreateWindowRenderer(SystemWindow* window)
{
	return CreateWindowRenderer(window->GetNativeHandle(), window->GetWidth(), window->GetHeight());
}

FResult<WndRendererPtr, RendererError> GraphicsBackend::CreateWindowRenderer(Shared<SystemWindow> window)
{
	return CreateWindowRenderer(window.get());
}

FResult<Shared<GraphicsBackend>, RendererError> GraphicsBackend::Create(GraphicsAPI api) 
{
    switch (api) {
    case GraphicsAPI::DirectX11:
		return Shared<GraphicsBackend>(new DirectX11());
    case GraphicsAPI::DirectX12:
        //return DirectX12::Create();
        return std::unexpected(RendererError::UnsupportedAPI);
    case GraphicsAPI::Vulkan:
        return std::unexpected(RendererError::UnsupportedAPI);
        //return Vulkan::Create();
    default:
        return std::unexpected(RendererError::UnsupportedAPI);
    }
}