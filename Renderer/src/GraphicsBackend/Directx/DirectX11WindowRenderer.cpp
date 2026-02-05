#define NOMINMAX

#include "DirectX11WindowRenderer.h"

#include <d3d11.h>
#include <dxgi1_6.h>
#include <comdef.h>
//#undef RGB

#include "Feather/Rendering/RenderingContext.h"
#include "Feather/Core/Logger.h"
#include "Feather/Platform/Window.h"

using namespace Feather::Core;
using namespace Feather::Rendering;
using namespace Microsoft::WRL;

inline static std::string HResultToString(HRESULT hr) {
    _com_error error(hr);
#ifdef UNICODE
    std::wstring wideMsg = error.ErrorMessage();
    if (wideMsg.empty()) return {};

    int size = WideCharToMultiByte(CP_UTF8, 0, wideMsg.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 0) return {};

    std::string narrowMsg(size - 1, '\0'); // -1 to exclude null terminator
    WideCharToMultiByte(CP_UTF8, 0, wideMsg.c_str(), -1, narrowMsg.data(), size, nullptr, nullptr);
    return narrowMsg;
#else
    return std::string(error.ErrorMessage());
#endif
}

DirectX11WindowRenderer::DirectX11WindowRenderer(HWND windowHandle, uint32_t width, uint32_t height, Shared<const D3D11RenderState2D> shared)
	: WindowRenderer(), m_WindowHandle(windowHandle), m_Width(width), m_Height(height),
    m_SharedState(std::move(shared)),
    m_LastFrameTime(std::chrono::high_resolution_clock::now())
{
    /*
    m_WindowResizeCallbackHandle = m_Window->RegisterCallback(Platform::WindowEvent::Resize, [this]()
    {
        m_ResizeWidth = m_Window->GetWidth();
        m_ResizeHeight = m_Window->GetHeight();
    });
    */
}

DirectX11WindowRenderer::~DirectX11WindowRenderer()
{
    Shutdown();
    //m_Window->UnregisterCallback(Platform::WindowEvent::Resize, m_WindowResizeCallbackHandle);
}

FResult<void, RendererError> DirectX11WindowRenderer::Initialize()
{
    auto deferredResult = CreateDeferredContext();
    if (!deferredResult) return std::unexpected(deferredResult.error());
    m_DeferredContext = *deferredResult;

    auto swapChainResult = CreateSwapChain();
    if (!swapChainResult) return std::unexpected(swapChainResult.error());
    m_SwapChain = *swapChainResult;

    auto renderTargetResult = CreateRenderTargetView();
    if (!renderTargetResult) return std::unexpected(renderTargetResult.error());
    m_RenderTargetView = *renderTargetResult;

    // Create MSAA resources if enabled
    if (m_EnableMSAA) {
        auto msaaRenderTargetResult = CreateMSAARenderTargetView();
        if (!msaaRenderTargetResult) return std::unexpected(msaaRenderTargetResult.error());
        auto [msaaRTV, msaaTexture] = *msaaRenderTargetResult;
        m_MSAARenderTargetView = std::move(msaaRTV);
        m_MSAARenderTargetTex = std::move(msaaTexture);

        auto msaaDepthResult = CreateMSAADepthStencilView();
        if (!msaaDepthResult) return std::unexpected(msaaDepthResult.error());
        m_MSAADepthStencilView = *msaaDepthResult;
    }
    
    FEATHER_LOG_TRACE("Initialized WindowRenderer for window handle {}", reinterpret_cast<uintptr_t>(m_WindowHandle));
    return {};
}

void DirectX11WindowRenderer::Shutdown()
{
	//ReleaseRenderTargetView();
	m_SwapChain.Reset();
	m_DeferredContext.Reset();
	//m_VB.Reset();
	//m_IB.Reset();
}

FResult<ComPtr<ID3D11DeviceContext>, RendererError> DirectX11WindowRenderer::CreateDeferredContext()
{
    ComPtr<ID3D11DeviceContext> deferredContext;

    if (const HRESULT hr = m_SharedState->Device->CreateDeferredContext(0, &deferredContext); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateDeferredContext failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::DeferredContextCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Deferred Context");
    return deferredContext;
}

FResult<ComPtr<IDXGISwapChain>, RendererError> DirectX11WindowRenderer::CreateSwapChain()
{
    const uint32_t width = m_Width.load();
    const uint32_t height = m_Height.load();

    if (width == 0 || height == 0) 
    {
        FEATHER_LOG_ERROR("Invalid window dimensions {}x{}", width, height);
        return std::unexpected(RendererError::InvalidParameter);
    }

    DXGI_SWAP_CHAIN_DESC swapChainDesc = {
        .BufferDesc = {
            .Width = width,
            .Height = height,
			.RefreshRate = {144, 1}, // TODO: Need to get the actual refresh rate from the window or monitor
            .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
            .ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED,
            .Scaling = DXGI_MODE_SCALING_UNSPECIFIED
        },
        .SampleDesc = {
            .Count = m_EnableMSAA ? m_SharedState->SampleCount : 1u,
            .Quality = m_EnableMSAA ? m_SharedState->SampleQuality : 0u
        },
        .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
        .BufferCount = 2,
        .OutputWindow = m_WindowHandle,
        .Windowed = TRUE,
        .SwapEffect = DXGI_SWAP_EFFECT_DISCARD,
        .Flags = 0
    };

    ComPtr<IDXGISwapChain> swapChain;
    if (const HRESULT hr = m_SharedState->DXGIFactory->CreateSwapChain(m_SharedState->Device.Get(), &swapChainDesc, &swapChain); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateSwapChain failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::SwapChainCreationFailed);
    }

    FEATHER_LOG_TRACE("Created {}x{} Swap Chain", width, height);
    return swapChain;
}

FResult<ComPtr<ID3D11RenderTargetView>, RendererError> DirectX11WindowRenderer::CreateRenderTargetView()
{
    ComPtr<ID3D11Texture2D> backBuffer;
    if (const HRESULT hr = m_SwapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)); FAILED(hr))
    {
        FEATHER_LOG_ERROR("GetBuffer failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::BackBufferRetrievalFailed);
    }

    ComPtr<ID3D11RenderTargetView> renderTargetView;
    if (const HRESULT hr = m_SharedState->Device->CreateRenderTargetView(backBuffer.Get(), nullptr, &renderTargetView); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateRenderTargetView failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::RenderTargetViewCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Render Target View");
    return renderTargetView;
}

FResult<ComPtr<ID3D11DepthStencilView>, RendererError> DirectX11WindowRenderer::CreateMSAADepthStencilView()
{
    const uint32_t width = m_Width.load();
    const uint32_t height = m_Height.load();

    const D3D11_TEXTURE2D_DESC textureDesc = {
        .Width = width,
        .Height = height,
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = DXGI_FORMAT_D24_UNORM_S8_UINT,
        .SampleDesc = {
            .Count = m_SharedState->SampleCount,
            .Quality = m_SharedState->SampleQuality
        },
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_DEPTH_STENCIL,
        .CPUAccessFlags = 0,
        .MiscFlags = 0
    };

    ComPtr<ID3D11Texture2D> depthTexture;
    if (const HRESULT hr = m_SharedState->Device->CreateTexture2D(&textureDesc, nullptr, &depthTexture); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateTexture2D failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::DepthStencilTextureCreationFailed);
    }

    ComPtr<ID3D11DepthStencilView> depthStencilView;
    if (const HRESULT hr = m_SharedState->Device->CreateDepthStencilView(depthTexture.Get(), nullptr, &depthStencilView); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateDepthStencilView failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::DepthStencilViewCreationFailed);
    }

    FEATHER_LOG_TRACE("Created MSAA Depth Stencil View");
    return depthStencilView;
}

FResult<std::pair<ComPtr<ID3D11RenderTargetView>, ComPtr<ID3D11Texture2D>>, RendererError> DirectX11WindowRenderer::CreateMSAARenderTargetView() 
{
    const uint32_t width = m_Width.load();
    const uint32_t height = m_Height.load();

    const D3D11_TEXTURE2D_DESC textureDesc = {
        .Width = width,
        .Height = height,
        .MipLevels = 1,
        .ArraySize = 1,
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .SampleDesc = {
            .Count = m_SharedState->SampleCount,
            .Quality = m_SharedState->SampleQuality
        },
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_RENDER_TARGET,
        .CPUAccessFlags = 0,
        .MiscFlags = 0
    };

    ComPtr<ID3D11Texture2D> msaaTexture;
    if (const HRESULT hr = m_SharedState->Device->CreateTexture2D(&textureDesc, nullptr, &msaaTexture); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateTexture2D failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::MSAARenderTargetTextureCreationFailed);
    }

    ComPtr<ID3D11RenderTargetView> renderTargetView;
    if (const HRESULT hr = m_SharedState->Device->CreateRenderTargetView(msaaTexture.Get(), nullptr, &renderTargetView); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateRenderTargetView failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::MSAARenderTargetViewCreationFailed);
    }

    FEATHER_LOG_TRACE("Created MSAA Render Target View");
    return std::make_pair(std::move(renderTargetView), std::move(msaaTexture));
}

void DirectX11WindowRenderer::ReleaseRenderTargetView()
{
    if (m_EnableMSAA)
    {
        m_MSAADepthStencilView.Reset();
        m_MSAARenderTargetView.Reset();
        m_MSAARenderTargetTex.Reset();
    }
    m_RenderTargetView.Reset();
}

FResult<void, RendererError> DirectX11WindowRenderer::Resize(uint32_t width, uint32_t height)
{
    if (width == 0 || height == 0) {
        FEATHER_LOG_ERROR("Invalid dimensions {}x{}", width, height);
        return std::unexpected(RendererError::InvalidParameter);
    }

    m_Width.store(width);
    m_Height.store(height);

    ReleaseRenderTargetView();

    // Resize swap chain buffers
    if (const HRESULT hr = m_SwapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0); FAILED(hr))
    {
        FEATHER_LOG_ERROR("ResizeBuffers failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::SwapChainResizeFailed);
    }

    auto renderTargetResult = CreateRenderTargetView();
    if (!renderTargetResult) return std::unexpected(renderTargetResult.error());
    m_RenderTargetView = *renderTargetResult;

    if (m_EnableMSAA) {
        auto msaaRenderTargetResult = CreateMSAARenderTargetView();
        if (!msaaRenderTargetResult) return std::unexpected(msaaRenderTargetResult.error());
        auto [msaaRTV, msaaTexture] = *msaaRenderTargetResult;
        m_MSAARenderTargetView = std::move(msaaRTV);
        m_MSAARenderTargetTex = std::move(msaaTexture);

        auto msaaDepthResult = CreateMSAADepthStencilView();
        if (!msaaDepthResult) return std::unexpected(msaaDepthResult.error());
        m_MSAADepthStencilView = *msaaDepthResult;
    }

    FEATHER_LOG_TRACE("Swap Chain Buffers resized to {}x{}", width, height);
    return {};
}

void DirectX11WindowRenderer::UpdateFrameStats()
{
    const auto now = std::chrono::high_resolution_clock::now();
    m_FrameTime = std::chrono::duration<float>(now - m_LastFrameTime).count();
    m_FPS = 1.0f / m_FrameTime;
    m_LastFrameTime = now;
}

FResult<void, RendererError> DirectX11WindowRenderer::BeginFrame()
{
    UpdateFrameStats();

    if (const uint32_t resizeWidth = m_ResizeWidth.load(); resizeWidth != 0) {
        const uint32_t resizeHeight = m_ResizeHeight.load();
        auto resizeResult = Resize(resizeWidth, resizeHeight);
        if (!resizeResult) return resizeResult;

        m_ResizeWidth.store(0);
        m_ResizeHeight.store(0);
    }

    return {};
}

void DirectX11WindowRenderer::ClearRenderTargetView(Core::Color clearColor)
{
	const auto clearColorArray = clearColor.ToFloatArray();

    if (m_EnableMSAA)
    {
        ID3D11RenderTargetView* rtvs[] = { m_MSAARenderTargetView.Get() };
        m_DeferredContext->OMSetRenderTargets(1, rtvs, m_MSAADepthStencilView.Get());
        m_DeferredContext->ClearDepthStencilView(m_MSAADepthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
        m_DeferredContext->ClearRenderTargetView(m_MSAARenderTargetView.Get(), clearColorArray.data());
    }
    else
    {
        ID3D11RenderTargetView* rtvs[] = { m_RenderTargetView.Get() };
        m_DeferredContext->OMSetRenderTargets(1, rtvs, nullptr);
        m_DeferredContext->ClearRenderTargetView(m_RenderTargetView.Get(), clearColorArray.data());
    }
}

void DirectX11WindowRenderer::EndFrame(const RenderingContext& rc)
{
    m_GlobalIndexOffset = m_GlobalVertexOffset = 0;
    m_TotalVtxCount = m_TotalIdxCount = 0;

    for (auto& [vp_key, vp] : rc.m_Viewports)
    {
        for (auto& [dl_key, drawlist] : vp->m_Drawlists)
        {
            for (int i = 0; i < 2; i++)
            {
                m_TotalVtxCount += static_cast<int32_t>(drawlist->m_VertexBuffer.size());
                m_TotalIdxCount += static_cast<int32_t>(drawlist->m_IndexBuffer.size());
            }
        }
    }

    ClearRenderTargetView(Color(115, 140, 153));
    //ClearRenderTargetView(Color(23, 23, 23));
    //ClearRenderTargetView(Color(23, 120, 150));
}

void DirectX11WindowRenderer::SetRenderStates(const Viewport& vp)
{
    D3D11_VIEWPORT d3d_vp = {};
    d3d_vp.Width = static_cast<float>(vp.GetWidth());
    d3d_vp.Height = static_cast<float>(vp.GetHeight());
    d3d_vp.MinDepth = 0.0f;
    d3d_vp.MaxDepth = 1.0f;
    d3d_vp.TopLeftX = vp.GetX();
    d3d_vp.TopLeftY = vp.GetY();
    m_DeferredContext->RSSetViewports(1, &d3d_vp);

    D3D11_MAPPED_SUBRESOURCE mapped_resource{};
    if (const HRESULT hr = m_DeferredContext->Map(m_SharedState->ConstantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped_resource);
        SUCCEEDED(hr))
    {
        auto* cb = reinterpret_cast<VertextConstantBuffer2D*>(mapped_resource.pData);
        float L = vp.GetX();
        float R = L + vp.GetWidth();
        float T = vp.GetY();
        float B = T + vp.GetHeight();

        float mvp[4][4] =
        {
            { 2.0f / (R - L),  0.0f,           0.0f, 0.0f },
            { 0.0f,           2.0f / (T - B),  0.0f, 0.0f },
            { 0.0f,           0.0f,            0.5f, 0.0f },
            { (R + L) / (L - R), (T + B) / (B - T), 0.5f, 1.0f },
        };

        std::memcpy(&cb->mvp, mvp, sizeof(mvp));

        m_DeferredContext->Unmap(m_SharedState->ConstantBuffer.Get(), 0);
    }
    else
    {
        FEATHER_LOG_ERROR("Map failed - {}", HResultToString(hr));
        return;
    }

    const UINT stride = sizeof(Graphics2D::Vertex);
    const UINT offset = 0;

    m_DeferredContext->IASetInputLayout(m_SharedState->InputLayout.Get());

    ID3D11Buffer* vbs[] = { m_VB.Get() };
    m_DeferredContext->IASetVertexBuffers(0, 1, vbs, &stride, &offset);
    m_DeferredContext->IASetIndexBuffer(m_IB.Get(), DXGI_FORMAT_R16_UINT, 0); // or R32_UINT if needed
    m_DeferredContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    m_DeferredContext->VSSetShader(m_SharedState->VertexShader.Get(), nullptr, 0);
    m_DeferredContext->VSSetConstantBuffers(0, 1, m_SharedState->ConstantBuffer.GetAddressOf());

    m_DeferredContext->PSSetShader(m_SharedState->PixelShader.Get(), nullptr, 0);
    m_DeferredContext->PSSetConstantBuffers(0, 1, m_SharedState->ConstantBuffer.GetAddressOf());

    m_DeferredContext->PSSetSamplers(0, 1, m_SharedState->Sampler.GetAddressOf());

    m_DeferredContext->GSSetShader(nullptr, nullptr, 0);
    m_DeferredContext->HSSetShader(nullptr, nullptr, 0);
    m_DeferredContext->DSSetShader(nullptr, nullptr, 0);
    m_DeferredContext->CSSetShader(nullptr, nullptr, 0);

    const float blend_factor[4] = { 0.f, 0.f, 0.f, 0.f };
    m_DeferredContext->OMSetBlendState(m_SharedState->BlendState.Get(), blend_factor, 0xffffffff);
    m_DeferredContext->OMSetDepthStencilState(m_SharedState->DepthStencilState.Get(), 0);
    m_DeferredContext->RSSetState(m_SharedState->RasterizerState.Get());
}

void DirectX11WindowRenderer::RenderViewport(Viewport* viewport)
{
    using namespace Graphics2D;
    if (viewport->GetWidth() <= 0.0f || viewport->GetHeight() <= 0.0f)
        return;

    if (!m_VB.Get() || m_VertexBufferSize < m_TotalVtxCount)
    {
        m_VB.Reset();
        m_VertexBufferSize = m_TotalVtxCount + 5000;

        D3D11_BUFFER_DESC desc = {};
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.ByteWidth = m_VertexBufferSize * sizeof(Graphics2D::Vertex);
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        desc.MiscFlags = 0;
        
        if (const HRESULT hr = m_SharedState->Device->CreateBuffer(&desc, nullptr, m_VB.GetAddressOf()); FAILED(hr))
        {
            FEATHER_LOG_ERROR("Created Vertex Buffer failed - {}", HResultToString(hr));
			return;
        }
    }

    if (!m_IB.Get() || m_IndexBufferSize < m_TotalIdxCount)
    {
        m_IB.Reset();
        m_IndexBufferSize = m_TotalIdxCount + 10000;
        D3D11_BUFFER_DESC desc = {};
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.ByteWidth = m_IndexBufferSize * sizeof(VertexIndex);
        desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (const HRESULT hr = m_SharedState->Device->CreateBuffer(&desc, nullptr, m_IB.GetAddressOf()); FAILED(hr))
        {
            FEATHER_LOG_ERROR("Create Index Buffer failed - {}", HResultToString(hr));
			return;
        }
    }

    D3D11_MAPPED_SUBRESOURCE vtxMapped, idxMapped;

    if (const HRESULT hr = m_DeferredContext->Map(m_VB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &vtxMapped); FAILED(hr))
    {
        FEATHER_LOG_ERROR("Map Vertex Buffer failed - {}", HResultToString(hr));
		m_VB.Reset();
		m_VertexBufferSize = 0;
		return;
    }

    if (const HRESULT hr = m_DeferredContext->Map(m_IB.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &idxMapped); FAILED(hr))
    {
        FEATHER_LOG_ERROR("Map Index Buffer failed - {}", HResultToString(hr));
        m_DeferredContext->Unmap(m_VB.Get(), 0);
		m_VB.Reset();
        m_IB.Reset();
		return;
    }

    auto* vtxDst = (Vertex*)vtxMapped.pData;
    auto* idxDst = (VertexIndex*)idxMapped.pData;

    for (auto& [id, drawlist] : viewport->m_Drawlists)
    {
        std::memcpy(vtxDst, drawlist->m_VertexBuffer.data(), drawlist->m_VertexBuffer.size() * sizeof(Vertex));
        std::memcpy(idxDst, drawlist->m_IndexBuffer.data(), drawlist->m_IndexBuffer.size() * sizeof(VertexIndex));

        vtxDst += drawlist->m_VertexBuffer.size();
        idxDst += drawlist->m_IndexBuffer.size();
    }

    m_DeferredContext->Unmap(m_VB.Get(), 0);
    m_DeferredContext->Unmap(m_IB.Get(), 0);

	SetRenderStates(*viewport);

    for (const auto& [id, drawlist] : viewport->m_Drawlists)
    {
        for (const auto& cmd : drawlist->m_DrawCommands)
        {
            const D3D11_RECT clipRect =
            {
                (LONG)cmd.ClippingRect.Min.X,
                (LONG)cmd.ClippingRect.Min.Y,
                (LONG)cmd.ClippingRect.Max.X,
                (LONG)cmd.ClippingRect.Max.Y,
            };

            m_DeferredContext->RSSetScissorRects(1, &clipRect);
            ID3D11ShaderResourceView* tex = (ID3D11ShaderResourceView*)cmd.Texture;
            m_DeferredContext->PSSetShaderResources(0, 1, &tex);
            m_DeferredContext->DrawIndexed(cmd.ElementCount, cmd.IndexOffset + m_GlobalIndexOffset, cmd.VertexOffset + m_GlobalVertexOffset);
        }

        m_GlobalIndexOffset += (int)drawlist->m_IndexBuffer.size();
        m_GlobalVertexOffset += (int)drawlist->m_VertexBuffer.size();
    }
}

void* DirectX11WindowRenderer::GetCommandList() const
{
    std::scoped_lock lock(m_CommandListMutex);
    if (!m_CommandReady.load() || !m_CommandList)
        return nullptr;

    m_CommandList->AddRef(); // Give ownership to caller
    return m_CommandList.Get();
}

void DirectX11WindowRenderer::ClearCommandList()
{
    std::scoped_lock lock(m_CommandListMutex);
    m_CommandList.Reset();
    m_CommandReady.store(false);
}

DirectX11WindowRenderer::ComPtr<IDXGISwapChain> DirectX11WindowRenderer::GetSwapChain() const
{
    std::scoped_lock lock(m_SwapChainMutex);
    return m_SwapChain;
}

void DirectX11WindowRenderer::FinishCommandList()
{
    std::scoped_lock lock(m_CommandListMutex);

    m_CommandList.Reset(); // Clean up any previous one

    if (const HRESULT hr = m_DeferredContext->FinishCommandList(FALSE, &m_CommandList); FAILED(hr))
    {
        FEATHER_LOG_ERROR("FinishCommandList failed - {}", HResultToString(hr));
        m_CommandReady.store(false);
        m_CommandList.Reset();
        return;
    }

    m_CommandReady.store(true);
}