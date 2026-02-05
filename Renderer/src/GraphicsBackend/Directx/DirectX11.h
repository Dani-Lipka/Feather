#pragma once

#include "Feather/Rendering/GraphicsBackend.h"

#include <wrl/client.h>
#include <dxgiformat.h>  // or <dxgi.h>

#include <string_view>
#include <shared_mutex>
#include <span>

struct IDXGIFactory7;
struct IDXGIAdapter4;
struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct ID3D11RenderTargetView;
struct ID3D11CommandList;

struct ID3D11Texture2D;

struct ID3D11Buffer;
struct ID3D10Blob;
//typedef ID3D10Blob ID3DBlob; // This is just a typedef, no need to redeclare it
using ID3DBlob = ID3D10Blob;
struct ID3D11VertexShader;
struct ID3D11InputLayout;
struct ID3D11Buffer;
struct ID3D11PixelShader;
struct ID3D11SamplerState;
struct ID3D11ShaderResourceView;
struct ID3D11RasterizerState;
struct ID3D11BlendState;
struct ID3D11DepthStencilState;
struct BACKUP_DX11_STATE;
struct D3D11_INPUT_ELEMENT_DESC;

//enum DXGI_FORMAT : unsigned int;  // Forward declare the enum

namespace Feather::Rendering 
{
	class	D3D11RenderState2D;
	class	DirectX11WindowRenderer;

	class DirectX11 : public GraphicsBackend
	{
	public:
		template <typename T>
		using ComPtr = Microsoft::WRL::ComPtr<T>;
		template<typename T, typename E>
		using FResult = Core::FResult<T, E>;
		template<typename T>
		using Shared = Core::Shared<T>;

	private:
		DirectX11();

	public:
		virtual ~DirectX11() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(DirectX11);

	private:
		FResult<void, RendererError> Initialize() override;
		FResult<void, RendererError> Shutdown() override;

		FResult<WndRendererPtr, RendererError> CreateWindowRenderer(WndPtr window, uint32_t width, uint32_t height) override;
		FResult<void, RendererError> RemoveWindowRenderer(WndRendererPtr wndRenderer) override;
		FResult<void, RendererError> RemoveWindowRendererByHandle(WndPtr window) override;
		FResult<WndRendererPtr, RendererError> FindWindowRenderer(WndPtr window) override;

		FResult<SrvPtr, RendererError> UploadTexture2D(const uint8_t* pixelData, const TextureDesc& desc) override;

		FResult<void, RendererError> ReleaseTexture(SrvPtr textureHandle) override;

		FResult<void, RendererError> ExecuteAndPresent() override;

		FResult<ComPtr<IDXGIFactory7>, RendererError> CreateFactory();
		FResult<ComPtr<IDXGIAdapter4>, RendererError> GetBestAdapter();
		FResult<std::pair<ComPtr<ID3D11Device>, ComPtr<ID3D11DeviceContext>>, RendererError> CreateDevice();
		FResult<uint32_t, RendererError> GetMultisampleQuality(DXGI_FORMAT format, uint32_t sampleCount);
		
		FResult<ComPtr<ID3D11DepthStencilState>, RendererError> CreateDepthStencilState();
		FResult<ComPtr<ID3D11RasterizerState>, RendererError> CreateRasterizerState();
		FResult<ComPtr<ID3D11BlendState>, RendererError> CreateBlendState();
		FResult<ComPtr<ID3D11VertexShader>, RendererError> CreateVertexShader(std::string_view shaderCode, std::string_view entryPoint, std::string_view target);
		FResult<ComPtr<ID3D11PixelShader>, RendererError> CreatePixelShader(std::string_view pixelShaderCode, std::string_view entryPoint, std::string_view target);
		FResult<ComPtr<ID3D11InputLayout>, RendererError> CreateInputLayout(std::span<const D3D11_INPUT_ELEMENT_DESC> layoutDescs);
		FResult<ComPtr<ID3D11Buffer>, RendererError> CreateConstantBuffer();
		FResult<ComPtr<ID3D11SamplerState>, RendererError> CreateSamplerState();

		Shared<D3D11RenderState2D> GetSharedState() const { return m_SharedObjects; }

	private:
		constexpr DXGI_FORMAT ConvertToDXGIFormat(TextureFormat format) const noexcept;
		constexpr uint32_t GetBytesPerPixel(TextureFormat format) const noexcept;
		
		ComPtr<ID3DBlob> m_LastVertexShaderBlob;

		std::vector<Shared<DirectX11WindowRenderer>> m_WindowRenderers;
		std::shared_mutex m_WindowRenderersMutex;
		ComPtr<ID3D11Device> m_Device;
		ComPtr<ID3D11DeviceContext>	m_ImmediateContext;
		ComPtr<IDXGIFactory7> m_DXGIFactory;
		ComPtr<IDXGIAdapter4> m_DXGIAdapter;
		Shared<D3D11RenderState2D> m_SharedObjects;
		bool m_RecreateResources = true;

		friend class GraphicsBackend;
	};
}