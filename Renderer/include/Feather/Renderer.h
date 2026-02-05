#pragma once

#include "Rendering/ErrorCodes.h"
#include "Feather/Core/Result.h"

#include "Rendering/GraphicsBackend.h"
#include "Rendering/RenderingContext.h"
#include "Rendering/ResourceManager.h"
#include "Rendering/Resources.h"

#include <type_traits>

namespace Feather::Platform
{
	class SystemWindow;
}

namespace Feather::Rendering
{
	struct RenderingContextSpec
	{
		bool VSync = true;
		bool Fullscreen = false;
	};

	class Renderer
	{
	private:
		using RendererRef = std::reference_wrapper<Renderer>;

	public:
		using ContextPtr = Core::Shared<RenderingContext>;
		using WindowPtr = Core::Shared<Platform::SystemWindow>; // Shared Ownership!!!!

	private:
		Renderer() = default;
		~Renderer() = default;

	public:
		//Renderer() = delete;
		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;
		Renderer(Renderer&&) = delete;
		Renderer& operator=(Renderer&&) = delete;

		static Core::FResult<RendererRef, RendererError> Create(GraphicsAPI backendType);
		static Core::FResult<void, RendererError> Destroy() noexcept;
		static Renderer& Instance() noexcept;

		[[nodiscard]] Core::FResult<ContextPtr, RendererError> CreateRenderingContext(WindowPtr window);
		[[nodiscard]] Core::FResult<ContextPtr, RendererError> CreateRenderingContext(WindowPtr window, const RenderingContextSpec& spec);
		Core::FResult<void, RendererError> RemoveRenderingContext(WindowPtr window);
		bool HasRenderingContext(WindowPtr window) const noexcept;
		
		Core::FResult<void, RendererError> ExecuteRenderCommands();
		Core::FResult<void, RendererError> SwapBackendAPI(GraphicsAPI newBackendType);
		
		ResourceManager& GetResourceManager() noexcept { return *m_ResourceManager; }
		const ResourceManager& GetResourceManager() const noexcept { return *m_ResourceManager; }

	private:
		Core::FResult<void, RendererError> Init(GraphicsAPI backendType);
		Core::FResult<void, RendererError> Shutdown();

	private:
		inline static Renderer* s_Instance = nullptr;
		inline static std::mutex s_InstanceMutex;
		Core::Shared<GraphicsBackend> m_Backend;
		Core::Unique<ResourceManager> m_ResourceManager;
		std::unordered_map<WindowPtr, ContextPtr> m_RenderingContexts;
	};

	inline ResourceManager& GetResourceManager()
	{
		return Renderer::Instance().GetResourceManager();
	}

	inline Renderer& GetRenderer()
	{
		return Renderer::Instance();
	}
}