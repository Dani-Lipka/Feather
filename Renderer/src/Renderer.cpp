#include "Feather/Renderer.h"

#include "GraphicsBackend/Directx/DirectX11.h"
#include "GraphicsBackend/WindowRenderer.h"
#include "Feather/Platform/SystemWindow.h"

#include "Feather/Core/Logger.h"

using namespace Feather::Rendering;
using namespace Feather::Core;

FResult<Renderer::RendererRef, RendererError> Renderer::Create(GraphicsAPI backendType)
{
	std::lock_guard<std::mutex> lock(s_InstanceMutex);

	if (s_Instance) {
		FEATHER_LOG_ERROR("Renderer instance already exists!");
		return std::unexpected(RendererError::AlreadyInitialized);
	}

	s_Instance = new Renderer();

	if (auto initResult = s_Instance->Init(backendType); !initResult)
	{
		delete s_Instance;
		s_Instance = nullptr;
		return std::unexpected(initResult.error()); // Propagate exact error
	}

	return std::ref(*s_Instance);
}

FResult<void, RendererError> Renderer::Destroy() noexcept
{
	std::lock_guard<std::mutex> lock(s_InstanceMutex);

	if (!s_Instance) {
		return std::unexpected(RendererError::NotInitialized);
	}

	delete s_Instance;
	s_Instance = nullptr;
	return {};
}

Renderer& Renderer::Instance() noexcept
{
#if FEATHER_DEBUG
	if (!s_Instance)
	{
		//throw std::runtime_error("Renderer has not been created yet!");
		FEATHER_LOG_FATAL("Renderer::Instance: Renderer has not been created yet!");
		std::abort(); // Unrecoverable error
	}
#endif

	// Note: This assumes Instance() is only called after successful Create()
	return *s_Instance;
}

FResult<Renderer::ContextPtr, RendererError> Renderer::CreateRenderingContext(WindowPtr window)
{
	return CreateRenderingContext(window, {});
}

FResult<Renderer::ContextPtr, RendererError> Renderer::CreateRenderingContext(WindowPtr window, const RenderingContextSpec& /*spec*/)
{
	if (!m_Backend) 
	{
		FEATHER_LOG_ERROR("backend not initialized!");
		return std::unexpected(RendererError::BackendNotInitialized);
	}

	if (!window) 
	{
		FEATHER_LOG_ERROR("window was nullptr");
		return std::unexpected(RendererError::InvalidWindowHandle);
	}

	// Check if context already exists
	auto it = m_RenderingContexts.find(window);
	if (it != m_RenderingContexts.end())
		return it->second; // Already created

	auto wndRendererResult = m_Backend->CreateWindowRenderer(window);
	if (!wndRendererResult)
		return std::unexpected(wndRendererResult.error());

	auto wndRenderer = *wndRendererResult;

	wndRenderer->m_WindowResizeCallbackHandle = window->RegisterCallback(Platform::WindowEvent::Resize, [wndRenderer, window]() {
		
		wndRenderer->m_ResizeWidth = window->GetWidth();
		wndRenderer->m_ResizeHeight = window->GetHeight();
	});

	auto context = Shared<RenderingContext>(new RenderingContext(window.get(), wndRenderer));

	// Register shutdown callback
	auto handle = window->RegisterCallback(Platform::WindowEvent::Shutdown, [this, window]() {
		[[maybe_unused]] auto res = RemoveRenderingContext(window);
	});
	
	context->m_CloseHandle = handle;

	m_RenderingContexts[window] = context;
	return context;
}

FResult<void, RendererError> Renderer::RemoveRenderingContext(WindowPtr window)
{
	auto it = m_RenderingContexts.find(window);
	if (it == m_RenderingContexts.end()) {
		return std::unexpected(RendererError::ContextNotFound);
	}

	auto& context = it->second;
	// Unregister callback before destroying context
	if (auto cbHandle = context->m_WindowRenderer->m_WindowResizeCallbackHandle;
		cbHandle != EventCallback<>::INVALID_HANDLE) {
		window->UnregisterCallback(Platform::WindowEvent::Resize, cbHandle);
	}

	// Unregister callback before destroying context
	if (auto cbHandle = context->m_CloseHandle;
		cbHandle != EventCallback<>::INVALID_HANDLE) {
		window->UnregisterCallback(Platform::WindowEvent::Shutdown, cbHandle);
	}

	// Clean up
	if (auto removeResult = m_Backend->RemoveWindowRenderer(it->second->m_WindowRenderer); !removeResult) {
		// Continue cleanup even if backend removal failed
		FEATHER_LOG_WARN("Backend removal failed, continuing cleanup");
	}

	m_RenderingContexts.erase(it);
	return {};
}

bool Renderer::HasRenderingContext(WindowPtr window) const noexcept
{
	return m_RenderingContexts.find(window) != m_RenderingContexts.end();
}

FResult<void, RendererError> Renderer::ExecuteRenderCommands()
{
	if (!m_Backend)
		return std::unexpected(RendererError::NotInitialized);

	if (auto executeResult = m_Backend->ExecuteAndPresent(); !executeResult)
		return std::unexpected(executeResult.error()); // Propagate backend error

	return {};
}

FResult<void, RendererError> Renderer::Init(GraphicsAPI backendType)
{
	auto backendResult = GraphicsBackend::Create(backendType);
	if (!backendResult)
		return std::unexpected(backendResult.error());

	m_Backend = *backendResult;

	if (auto initResult = m_Backend->Initialize(); !initResult)
		return std::unexpected(initResult.error()); // Propagate backend init error

	m_ResourceManager = Unique<ResourceManager>( new ResourceManager(m_Backend));

	return {};
}

FResult<void, RendererError> Renderer::Shutdown()
{
	if (m_ResourceManager)
	{
		m_ResourceManager.reset();
	}

	if (m_Backend)
	{
		m_Backend.reset();
	}

	return {};
}

FResult<void, RendererError> Renderer::SwapBackendAPI(GraphicsAPI /*newBackendType*/)
{
	// TODO: Implement backend swapping
	return std::unexpected(RendererError::NotImplemented);
}