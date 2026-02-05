#pragma once

#include "../WindowRenderer.h"
#include "Feather/Rendering/RenderState2D.h"

#include <wrl/client.h>
#include <mutex>
#include <chrono>

#include "Feather/Core/MathTypes.h"
#include "Feather/Core/SmartPointers.h"

struct IDXGIFactory7;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11CommandList;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;

struct ID3D11VertexShader;
struct ID3D11PixelShader;
struct ID3D11InputLayout;
struct ID3D11BlendState;
struct ID3D11RasterizerState;
struct ID3D11DepthStencilState;
struct ID3D11SamplerState;
struct ID3D11Buffer;

struct ID3D11DepthStencilView;
struct ID3D11Texture2D;

namespace Feather::Rendering
{
	class DirectX11;
	class Texture;
	class Viewport;
	class RenderingContext;

	struct VertextConstantBuffer2D
	{
		float mvp[4][4];
	};
	
	class D3D11RenderState2D
	{
	public:
		template <typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;

		//Core::FResult<void, RendererError> Create() { return {}; }

		ComPtr<IDXGIFactory7> DXGIFactory;
		ComPtr<ID3D11Device> Device;

		ComPtr<ID3D11VertexShader> VertexShader;
		ComPtr<ID3D11PixelShader> PixelShader;
		ComPtr<ID3D11InputLayout> InputLayout;
		ComPtr<ID3D11BlendState> BlendState;
		ComPtr<ID3D11RasterizerState> RasterizerState;
		ComPtr<ID3D11DepthStencilState> DepthStencilState;
		ComPtr<ID3D11SamplerState> Sampler;
		ComPtr<ID3D11Buffer> ConstantBuffer;

		UINT SampleCount = 8;
		UINT SampleQuality = 0;
	};
	
	/*
	struct BackendSharedObjects
	{
		template <typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;

		ComPtr<IDXGIFactory7> DXGIFactory;
		ComPtr<ID3D11Device> Device;
		
		/*
		ComPtr<ID3D11VertexShader> VertexShader;
		ComPtr<ID3D11PixelShader> PixelShader;
		ComPtr<ID3D11InputLayout> InputLayout;
		ComPtr<ID3D11BlendState> BlendState;
		ComPtr<ID3D11RasterizerState> RasterizerState;
		ComPtr<ID3D11DepthStencilState> DepthStencilState;
		ComPtr<ID3D11SamplerState> Sampler;
		ComPtr<ID3D11Buffer> ConstantBuffer;
	};
	*/


	class DirectX11WindowRenderer : public WindowRenderer
	{
	public:
		template <typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;
		template<typename T, typename E>
		using FResult = Core::FResult<T, E>;
		template<typename T>
		using Shared = Core::Shared<T>;

	private:
		DirectX11WindowRenderer(HWND windowHandle, uint32_t width, uint32_t height, Core::Shared<const D3D11RenderState2D> shared);

	public:
		virtual ~DirectX11WindowRenderer();
		FEATHER_DISABLE_COPY_AND_MOVE(DirectX11WindowRenderer);

		FResult<void, RendererError> BeginFrame() override;
		void EndFrame(const RenderingContext& rc) override;
		void RenderViewport(Viewport* viewport) override;

		void* GetCommandList() const override;
		ComPtr<IDXGISwapChain> GetSwapChain() const;

		bool IsVSyncEnabled() const noexcept { return m_VSyncEnabled; }
		void SetVSync(bool enabled) noexcept { m_VSyncEnabled = enabled; }

		FResult<void, RendererError> Resize(uint32_t width, uint32_t height);

		float GetFrameTime() const noexcept { return m_FrameTime; }
		float GetFPS() const noexcept { return m_FPS; }

	private:
		FResult<void, RendererError> Initialize();
		void Shutdown();

		FResult<ComPtr<ID3D11DeviceContext>, RendererError> CreateDeferredContext();
		FResult<ComPtr<IDXGISwapChain>, RendererError> CreateSwapChain();
		FResult<ComPtr<ID3D11RenderTargetView>, RendererError> CreateRenderTargetView();
		FResult<ComPtr<ID3D11DepthStencilView>, RendererError> CreateMSAADepthStencilView();
		FResult<std::pair<ComPtr<ID3D11RenderTargetView>, ComPtr<ID3D11Texture2D>>, RendererError>CreateMSAARenderTargetView();

		void ClearRenderTargetView(Core::Color clearColor);
		void ReleaseRenderTargetView();
		void SetRenderStates(const Viewport& vp);
		void UpdateFrameStats();

		bool IsCommandListReady() const { return m_CommandReady.load() && m_CommandList; }
		void ClearCommandList();
		void FinishCommandList();

	private:
		HWND m_WindowHandle;
		std::atomic<uint32_t> m_Width = 0, m_Height = 0;

		bool m_EnableMSAA = false;
		bool m_VSyncEnabled = false;

		// Frame timing
		std::chrono::high_resolution_clock::time_point m_LastFrameTime;
		float m_FrameTime = 0.0f;
		float m_FPS = 0.0f;

		// Buffer management
		int32_t	m_VertexBufferSize = 0;
		int32_t	m_IndexBufferSize = 0;
		int32_t	m_GlobalVertexOffset = 0;
		int32_t	m_GlobalIndexOffset = 0;
		int32_t	m_TotalVtxCount = 0;
		int32_t	m_TotalIdxCount = 0;

		// DirectX resources
		Core::Shared<const D3D11RenderState2D> m_SharedState;
		mutable std::mutex m_SwapChainMutex;
		mutable std::mutex m_CommandListMutex;
		std::atomic<bool> m_CommandReady = false;
		ComPtr<ID3D11Buffer> m_VB, m_IB;
		ComPtr<ID3D11DeviceContext>	m_DeferredContext;
		ComPtr<ID3D11CommandList> m_CommandList;
		ComPtr<IDXGISwapChain> m_SwapChain;
		ComPtr<ID3D11RenderTargetView> m_RenderTargetView;
		ComPtr<ID3D11RenderTargetView> m_MSAARenderTargetView;
		ComPtr<ID3D11Texture2D> m_MSAARenderTargetTex;
		ComPtr<ID3D11DepthStencilView> m_MSAADepthStencilView;

		friend class DirectX11;
	};
}