#pragma once

#include <filesystem>
#include <vector>
#include <unordered_map>
#include <memory>

#include "Texture2D.h"
#include "ErrorCodes.h"

#include "Feather/Core/ClassUtils.h"
#include "Feather/Core/Result.h"

namespace Feather::Platform
{
	class SystemWindow;
}

namespace Feather::Rendering
{
	class TextureManager;
	class ResourceManager;
	class RenderingContext;
	class WindowRenderer;
	class Viewport;

	enum class GraphicsAPI
	{
		DirectX9,
		DirectX11,
		DirectX12,
		Vulkan,
		OpenGL,
	};

	class GraphicsBackend
	{
	public:
		using WndRendererPtr = Core::Shared<WindowRenderer>;
		using SrvPtr = void*; // Shader Resource View pointer type, can be backend-specific
		using WndPtr = void*;

	public:
		virtual ~GraphicsBackend() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(GraphicsBackend);

	protected:
		GraphicsBackend(GraphicsAPI backendType) : m_API(backendType) {};

		[[nodiscard]] static Core::FResult<Core::Shared<GraphicsBackend>, RendererError> Create(GraphicsAPI api);

		virtual Core::FResult<void, RendererError> Initialize() = 0;
		virtual Core::FResult<void, RendererError> Shutdown() = 0;

		virtual Core::FResult<WndRendererPtr, RendererError> CreateWindowRenderer(WndPtr window, uint32_t width, uint32_t height) = 0;
		virtual Core::FResult<void, RendererError> RemoveWindowRendererByHandle(WndPtr window) = 0;
		virtual Core::FResult<WndRendererPtr, RendererError> FindWindowRenderer(WndPtr window) = 0;
		// Non-virtual convenience overloads (implemented in base class)
		Core::FResult<WndRendererPtr, RendererError> CreateWindowRenderer(Platform::SystemWindow* window);
		Core::FResult<WndRendererPtr, RendererError> CreateWindowRenderer(Core::Shared<Feather::Platform::SystemWindow> window);

		virtual Core::FResult<void, RendererError> RemoveWindowRenderer(WndRendererPtr renderer) = 0;
		
		virtual Core::FResult<SrvPtr, RendererError> UploadTexture2D(const uint8_t* pixelData, const TextureDesc& desc) = 0;
		
		virtual Core::FResult<void, RendererError> ReleaseTexture(SrvPtr textureHandle) = 0;
					 
		virtual Core::FResult<void, RendererError> ExecuteAndPresent() = 0;

	protected:
		GraphicsAPI m_API;

		friend class RenderingContext;
		friend class Renderer;
		friend class ResourceManager;
		friend class TextureManager;
	};
}