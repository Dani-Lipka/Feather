#pragma once

#include <stdint.h>
#include <memory>
#include <atomic>

#include "Feather/Rendering/ErrorCodes.h"
#include "Feather/Core/ClassUtils.h"
#include "Feather/Core/Result.h"

#include "Feather/Platform/SystemWindow.h"

namespace Feather::Platform
{
	class SystemWindow;
}

namespace Feather::Rendering
{
	class Texture;
	class Viewport;
	class RenderingContext;

	class WindowRenderer
	{
		using CallbackHandle = Platform::SystemWindowCallbackHandle;
	public:
		WindowRenderer() = default;
		virtual ~WindowRenderer() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(WindowRenderer);

	protected:
		virtual Core::FResult<void, RendererError> BeginFrame() = 0;
		virtual void RenderViewport(Viewport* viewport) = 0;
		virtual void EndFrame(const RenderingContext& rc) = 0;

		// For GraphicsBackend to access the prepared command list
		virtual void* GetCommandList() const = 0;
		virtual void  FinishCommandList() = 0;

		CallbackHandle m_WindowResizeCallbackHandle;
		std::atomic<uint32_t> m_ResizeWidth = 0, m_ResizeHeight = 0;

		friend class RenderingContext;
		friend class Renderer;
	};
}