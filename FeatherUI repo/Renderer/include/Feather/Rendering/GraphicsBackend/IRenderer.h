#pragma once

#include "Feather/Core/SmartPointers.h"

namespace Feather::Rendering
{
	enum class GraphicsAPI
	{
		DirectX11,
		DirectX12,
		Vulkan
	};

	struct RendererDesc
	{
		GraphicsAPI API = GraphicsAPI::DirectX11;
		bool CreateDefaultDevice = true;
	};

	class IRenderDevice;
	class IRenderContext;
	struct RenderDeviceDesc;
	struct RenderContextDesc;

	class IRenderer
	{
	public:
		IRenderer();
		virtual ~IRenderer() = default;

		virtual void Initialize() = 0;
		virtual void Shutdown() = 0;

		virtual RendererDesc GetDesc() = 0;
		virtual IRenderContext CreateRenderContext(const RenderContextDesc& desc) = 0;
		virtual IRenderDevice CreateRenderDevice();
	};

	Core::Unique<IRenderer> CreateRenderer(const RendererDesc& desc);
}