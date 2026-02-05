#define NOMINMAX

#include "DirectX11.h"
#include "DirectX11WindowRenderer.h"

#include "Feather/Rendering/RenderingContext.h"
#include "Feather/Platform/SystemWindow.h"
#include "Feather/Core/Logger.h"

#include <comdef.h>
#include <d3d11.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>

using namespace Feather::Core;
using namespace Feather::Rendering;
using namespace Microsoft::WRL;

using WndRendererPtr = GraphicsBackend::WndRendererPtr;
using SrvPtr = GraphicsBackend::SrvPtr;

struct BACKUP_DX11_STATE
{
    UINT                        ScissorRectsCount, ViewportsCount;
    D3D11_RECT                  ScissorRects[16];
    D3D11_VIEWPORT              Viewports[16];
    ID3D11RasterizerState*      RS;
    ID3D11BlendState*           BlendState;
    FLOAT                       BlendFactor[4];
    UINT                        SampleMask;
    UINT                        StencilRef;
    ID3D11DepthStencilState*    DepthStencilState;
    ID3D11ShaderResourceView*   PSShaderResource;
    ID3D11SamplerState*         PSSampler;
    ID3D11PixelShader*          PS;
    ID3D11VertexShader*         VS;
    ID3D11GeometryShader*       GS;
    UINT                        PSInstancesCount, VSInstancesCount, GSInstancesCount;
    ID3D11ClassInstance*        PSInstances[256], * VSInstances[256], * GSInstances[256];   // 256 is max according to PSSetShader documentation
    D3D11_PRIMITIVE_TOPOLOGY    PrimitiveTopology;
    ID3D11Buffer*               IndexBuffer, * VertexBuffer, * VSConstantBuffer;
    UINT                        IndexBufferOffset, VertexBufferStride, VertexBufferOffset;
    DXGI_FORMAT                 IndexBufferFormat;
    ID3D11InputLayout*          InputLayout;
};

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

DirectX11::DirectX11() : GraphicsBackend(GraphicsAPI::DirectX11) {}

FResult<void, RendererError> DirectX11::Initialize()
{
    m_SharedObjects = MakeShared<D3D11RenderState2D>();

    static const char* vertexShader = R"(
    cbuffer vertexBuffer : register(b0)
    {
        float4x4 ProjectionMatrix; 
    };

    struct VS_INPUT
    {
        float2 pos : POSITION;
        float2 uv  : TEXCOORD0;
        float4 col : COLOR0;
    };
    
    struct PS_INPUT
    {
        float4 pos : SV_POSITION;
        float2 uv  : TEXCOORD0;
        float4 col : COLOR0;
    };
    
    PS_INPUT VSMain(VS_INPUT input)
    {
        PS_INPUT output;
        output.pos = mul( ProjectionMatrix, float4(input.pos.xy, 0.f, 1.f));
        output.col = input.col;
        output.uv  = input.uv;
        return output;
    }
    )";

    static const char* pixelShader = R"(
    sampler sampler0;
    Texture2D texture0;

    struct PS_INPUT
    {
        float4 pos : SV_POSITION;
        float2 uv  : TEXCOORD0;
        float4 col : COLOR0;
    };

  
    float4 PSMain(PS_INPUT input) : SV_Target
    {
        float4 out_col = input.col * texture0.Sample(sampler0, input.uv);
        return out_col;
    }
    )";

    using namespace Graphics2D;
    D3D11_INPUT_ELEMENT_DESC local_layout[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,   0, (UINT)offsetof(Vertex, Pos), D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,   0, (UINT)offsetof(Vertex, UV),  D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_B8G8R8A8_UNORM, 0, (UINT)offsetof(Vertex, Color.Value), D3D11_INPUT_PER_VERTEX_DATA, 0 }, //DXGI_FORMAT_R8G8B8A8_UNORM
    };

    // Create DXGI Factory
    auto factoryResult = CreateFactory();
    if (!factoryResult) return std::unexpected(factoryResult.error());
    m_DXGIFactory = *factoryResult;
    m_SharedObjects->DXGIFactory = m_DXGIFactory;

    // Get best adapter
    auto adapterResult = GetBestAdapter();
    if (!adapterResult) return std::unexpected(adapterResult.error());
    m_DXGIAdapter = *adapterResult;
    //m_SharedObjects->DXGIAdapter = m_DXGIAdapter;

    // Create device and immediate context
    auto deviceResult = CreateDevice();
    if (!deviceResult) return std::unexpected(deviceResult.error());
    auto [device, immediateContext] = *deviceResult;
    m_Device = std::move(device);
    m_ImmediateContext = std::move(immediateContext);
    m_SharedObjects->Device = m_Device;
    //m_SharedObjects->ImmediateContext = m_ImmediateContext;

    // Create 2D Render State Resources



    if (m_SharedObjects->SampleCount > 1) 
    {
        auto msaaResult = GetMultisampleQuality(DXGI_FORMAT_R8G8B8A8_UNORM, m_SharedObjects->SampleCount);
        if (!msaaResult)
        {
            FEATHER_LOG_WARN("MSAA check failed ({}), falling back to no MSAA", static_cast<int>(msaaResult.error()));
            m_SharedObjects->SampleCount = 1;
            m_SharedObjects->SampleQuality = 0;
        }
        else
        {
            m_SharedObjects->SampleQuality = *msaaResult;
            FEATHER_LOG_TRACE("MSAA enabled - {}x samples, quality level {}",
                m_SharedObjects->SampleCount, m_SharedObjects->SampleQuality);
        }
    }

    // Create render states
    auto depthStencilResult = CreateDepthStencilState();
    if (!depthStencilResult) return std::unexpected(depthStencilResult.error());
    m_SharedObjects->DepthStencilState = *depthStencilResult;

    auto rasterizerResult = CreateRasterizerState();
    if (!rasterizerResult) return std::unexpected(rasterizerResult.error());
    m_SharedObjects->RasterizerState = *rasterizerResult;

    auto blendResult = CreateBlendState();
    if (!blendResult) return std::unexpected(blendResult.error());
    m_SharedObjects->BlendState = *blendResult;

    auto vertexShaderResult = CreateVertexShader(vertexShader, "VSMain", "vs_4_0");
    if (!vertexShaderResult) return std::unexpected(vertexShaderResult.error());
    m_SharedObjects->VertexShader = *vertexShaderResult;

    auto inputLayoutResult = CreateInputLayout(std::span(local_layout, ARRAYSIZE(local_layout)));
    if (!inputLayoutResult) return std::unexpected(inputLayoutResult.error());
    m_SharedObjects->InputLayout = *inputLayoutResult;

    auto pixelShaderResult = CreatePixelShader(pixelShader, "PSMain", "ps_4_0");
    if (!pixelShaderResult) return std::unexpected(pixelShaderResult.error());
    m_SharedObjects->PixelShader = *pixelShaderResult;

    // Create constant buffer
    auto constantBufferResult = CreateConstantBuffer();
    if (!constantBufferResult) return std::unexpected(constantBufferResult.error());
    m_SharedObjects->ConstantBuffer = *constantBufferResult;

    // Create sampler state
    auto samplerResult = CreateSamplerState();
    if (!samplerResult) return std::unexpected(samplerResult.error());
    m_SharedObjects->Sampler = *samplerResult;

    FEATHER_LOG_TRACE("Initialized DirectX11 Backend!");
    return {};
}

FResult<void, RendererError> DirectX11::Shutdown()
{
    return {};
}

FResult<WndRendererPtr, RendererError> DirectX11::CreateWindowRenderer(WndPtr window, uint32_t width, uint32_t height)
{
    if (!window)
    {
        FEATHER_LOG_ERROR("Invalid window handle");
        return std::unexpected(RendererError::InvalidWindowHandle);
    }

    auto renderer = std::shared_ptr<DirectX11WindowRenderer>(
        new DirectX11WindowRenderer(static_cast<HWND>(window), width, height, m_SharedObjects)
    );

    // Initialize the renderer
    if (auto initResult = renderer->Initialize(); !initResult) {
        FEATHER_LOG_ERROR("Failed to initialize WindowRenderer");
        return std::unexpected(initResult.error());
    }

    {
        std::unique_lock lock(m_WindowRenderersMutex);
        m_WindowRenderers.push_back(renderer);
    }

    FEATHER_LOG_TRACE("Created Window Renderer for handle {}", window);

    // Return as base WindowRenderer type
    return std::static_pointer_cast<WindowRenderer>(renderer);
}

FResult<void, RendererError> DirectX11::RemoveWindowRenderer(WndRendererPtr wndRenderer)
{
    if (!wndRenderer) 
    {
        FEATHER_LOG_ERROR("Invalid window renderer");
        return std::unexpected(RendererError::InvalidParameter);
    }

    std::unique_lock lock(m_WindowRenderersMutex);

    // Convert back to DirectX11WindowRenderer for comparison
    auto renderer = std::static_pointer_cast<DirectX11WindowRenderer>(wndRenderer);

    auto it = std::find(m_WindowRenderers.begin(), m_WindowRenderers.end(), renderer);
    if (it != m_WindowRenderers.end()) 
    {
        FEATHER_LOG_TRACE("Removing window renderer");
        m_WindowRenderers.erase(it);
        return {};
    }

    FEATHER_LOG_WARN("Window renderer not found in collection");
    return std::unexpected(RendererError::WindowRendererNotFound);
}

FResult<void, RendererError> DirectX11::RemoveWindowRendererByHandle(WndPtr window)
{
    if (!window) 
    {
        FEATHER_LOG_ERROR("Invalid window handle");
        return std::unexpected(RendererError::InvalidWindowHandle);
    }

    std::unique_lock lock(m_WindowRenderersMutex);

    auto it = std::find_if(m_WindowRenderers.begin(), m_WindowRenderers.end(),
        [window](const std::shared_ptr<DirectX11WindowRenderer>& renderer) {
            return renderer->m_WindowHandle == window;
        });

    if (it != m_WindowRenderers.end()) 
    {
        FEATHER_LOG_TRACE("Removing window renderer for handle {}", window);
        m_WindowRenderers.erase(it);
        return {};
    }

    FEATHER_LOG_WARN("Window renderer not found for handle {}", window);
    return std::unexpected(RendererError::WindowRendererNotFound);
}

// Helper method to find renderer by window handle
FResult<WndRendererPtr, RendererError> DirectX11::FindWindowRenderer(WndPtr window)
{
    if (!window)
        return std::unexpected(RendererError::InvalidWindowHandle);

    std::shared_lock lock(m_WindowRenderersMutex);

    auto it = std::find_if(m_WindowRenderers.begin(), m_WindowRenderers.end(),
        [window](const std::shared_ptr<DirectX11WindowRenderer>& renderer) {
            return renderer->m_WindowHandle == window;
        });

    if (it != m_WindowRenderers.end())
        return std::static_pointer_cast<WindowRenderer>(*it);

    return std::unexpected(RendererError::WindowRendererNotFound);
}

FResult<ComPtr<IDXGIFactory7>, RendererError> DirectX11::CreateFactory()
{
    ComPtr<IDXGIFactory7> factory;

    if (const HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory)); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateDXGIFactory2 failed - {}, ", HResultToString(hr));
        return std::unexpected(RendererError::DXGIFactoryCreationFailed);
    }

    return factory;
}

FResult<ComPtr<IDXGIAdapter4>, RendererError> DirectX11::GetBestAdapter()
{
    ComPtr<IDXGIAdapter4> adapter;

    // Try high performance GPU preference first (newer method)
    if (const HRESULT hr = m_DXGIFactory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&adapter));
        SUCCEEDED(hr))
    {
        FEATHER_LOG_TRACE("Found high-performance adapter");
        return adapter;
    }

    // Fallback to regular enumeration
    ComPtr<IDXGIAdapter1> adapter1;
    if (const HRESULT hr = m_DXGIFactory->EnumAdapters1(0, &adapter1); FAILED(hr))
    {
        FEATHER_LOG_ERROR("EnumAdapters1 failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::DXGIAdapterEnumerationFailed);
    }

    // Cast to IDXGIAdapter4
    if (const HRESULT hr = adapter1.As(&adapter); FAILED(hr))
    {
        FEATHER_LOG_ERROR("Failed to cast adapter to IDXGIAdapter4 - {}", HResultToString(hr));
        return std::unexpected(RendererError::DXGIAdapterCastFailed);
    }

    FEATHER_LOG_TRACE("Obtained adapter via fallback method");

    return adapter;
}

FResult<std::pair<ComPtr<ID3D11Device>, ComPtr<ID3D11DeviceContext>>, RendererError> DirectX11::CreateDevice()
{
    const D3D_FEATURE_LEVEL featureLevelArray[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> immediateContext;
    D3D_FEATURE_LEVEL featureLevel{};

    if (const HRESULT hr = D3D11CreateDevice(
        m_DXGIAdapter.Get(),
        D3D_DRIVER_TYPE_UNKNOWN,
        nullptr,
        0,
        featureLevelArray,
        static_cast<UINT>(std::size(featureLevelArray)),
        D3D11_SDK_VERSION,
        &device,
        &featureLevel,
        &immediateContext); FAILED(hr))
    {
        FEATHER_LOG_ERROR("D3D11CreateDevice failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::D3D11DeviceCreationFailed);
    }
    
    FEATHER_LOG_TRACE("Created ID3D11Device with feature level 0x{:X}", static_cast<uint32_t>(featureLevel));
    return std::make_pair(std::move(device), std::move(immediateContext));
}

FResult<uint32_t, RendererError> DirectX11::GetMultisampleQuality(DXGI_FORMAT format, uint32_t sampleCount)
{
    uint32_t qualityLevels = 0;

    if (const HRESULT hr = m_Device->CheckMultisampleQualityLevels(format, sampleCount, &qualityLevels); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CheckMultisampleQualityLevels failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::MSAAQualityCheckFailed);
    }

    if (qualityLevels == 0)
    {
        FEATHER_LOG_ERROR("No quality levels available for format {} with {} samples",
            static_cast<uint32_t>(format), sampleCount);
        return std::unexpected(RendererError::MSAANotSupported);
    }

    FEATHER_LOG_TRACE("Found {} quality levels for {}x MSAA", qualityLevels, sampleCount);
    return qualityLevels - 1; // Return max quality (0-based index)
}

FResult<ComPtr<ID3D11DepthStencilState>, RendererError> DirectX11::CreateDepthStencilState()
{
    const D3D11_DEPTH_STENCIL_DESC depthStencilDesc = {
        .DepthEnable = false,
        .DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL,
        .DepthFunc = D3D11_COMPARISON_ALWAYS,
        .StencilEnable = false,
        .FrontFace = {
            .StencilFailOp = D3D11_STENCIL_OP_KEEP,
            .StencilDepthFailOp = D3D11_STENCIL_OP_KEEP,
            .StencilPassOp = D3D11_STENCIL_OP_KEEP,
            .StencilFunc = D3D11_COMPARISON_ALWAYS
        },
        .BackFace = {
            .StencilFailOp = D3D11_STENCIL_OP_KEEP,
            .StencilDepthFailOp = D3D11_STENCIL_OP_KEEP,
            .StencilPassOp = D3D11_STENCIL_OP_KEEP,
            .StencilFunc = D3D11_COMPARISON_ALWAYS
        }
    };
    
    ComPtr<ID3D11DepthStencilState> depthStencilState;

    if (const HRESULT hr = m_Device->CreateDepthStencilState(&depthStencilDesc, &depthStencilState); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateDepthStencilState failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::DepthStencilStateCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Depth Stencil State");
    return depthStencilState;
}

FResult<ComPtr<ID3D11RasterizerState>, RendererError> DirectX11::CreateRasterizerState()
{
    const D3D11_RASTERIZER_DESC rasterDesc = {
        .FillMode = D3D11_FILL_SOLID,
        .CullMode = D3D11_CULL_NONE,
        .FrontCounterClockwise = FALSE,
        .DepthBias = 0,
        .DepthBiasClamp = 0.0f,
        .SlopeScaledDepthBias = 0.0f,
        .DepthClipEnable = TRUE,
        .ScissorEnable = TRUE,
        .MultisampleEnable = FALSE,
        .AntialiasedLineEnable = FALSE
    };

    ComPtr<ID3D11RasterizerState> rasterizerState;
    if (const HRESULT hr = m_Device->CreateRasterizerState(&rasterDesc, &rasterizerState); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateRasterizerState failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::RasterizerStateCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Rasterizer State");
    return rasterizerState;
}

FResult<ComPtr<ID3D11BlendState>, RendererError> DirectX11::CreateBlendState()
{
    const D3D11_BLEND_DESC blendDesc = {
        .AlphaToCoverageEnable = FALSE,
        .IndependentBlendEnable = FALSE,
        .RenderTarget = {{
            .BlendEnable = TRUE,
            .SrcBlend = D3D11_BLEND_SRC_ALPHA,
            .DestBlend = D3D11_BLEND_INV_SRC_ALPHA,
            .BlendOp = D3D11_BLEND_OP_ADD,
            .SrcBlendAlpha = D3D11_BLEND_ONE,
            .DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA,
            .BlendOpAlpha = D3D11_BLEND_OP_ADD,
            .RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL
        }}
    };
    
    ComPtr<ID3D11BlendState> blendState;
    if (const HRESULT hr = m_Device->CreateBlendState(&blendDesc, &blendState); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateBlendState failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::BlendStateCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Blend State");
    return blendState;
}

FResult<ComPtr<ID3D11VertexShader>, RendererError> DirectX11::CreateVertexShader(std::string_view shaderCode, std::string_view entryPoint, std::string_view target)
{
    ComPtr<ID3DBlob> shaderBlob;
    ComPtr<ID3DBlob> errorBlob;


    if (const HRESULT hr = D3DCompile(
        shaderCode.data(), shaderCode.length(),
        nullptr, nullptr, nullptr,
        entryPoint.data(), target.data(),
        0, 0, &shaderBlob, &errorBlob); FAILED(hr))
    { 
        if (errorBlob)
            FEATHER_LOG_ERROR("Vertex Shader compile error:\n{}", static_cast<const char*>(errorBlob->GetBufferPointer()));
        else
            FEATHER_LOG_ERROR("Vertex Shader compile failed - {}", HResultToString(hr));
        
        return std::unexpected(RendererError::VertexShaderCompileFailed);
    }

    ComPtr<ID3D11VertexShader> vertexShader;
    if (const HRESULT hr = m_Device->CreateVertexShader(shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), nullptr, &vertexShader); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateVertexShader failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::VertexShaderCreationFailed);
    }
  
    // Store the blob for later input layout creation
    m_LastVertexShaderBlob = shaderBlob;

    FEATHER_LOG_TRACE("Created Vertex Shader");
    return vertexShader;
}

FResult<ComPtr<ID3D11PixelShader>, RendererError> DirectX11::CreatePixelShader(std::string_view shaderCode, std::string_view entryPoint, std::string_view target)
{
    ComPtr<ID3DBlob> shaderBlob;
    ComPtr<ID3DBlob> errorBlob;

    if (const HRESULT hr = D3DCompile(
        shaderCode.data(), shaderCode.length(),
        nullptr, nullptr, nullptr,
        entryPoint.data(), target.data(),
        0, 0, &shaderBlob, &errorBlob); FAILED(hr))
    {
        if (errorBlob)
            FEATHER_LOG_ERROR("Pixel Shader compile error:\n{}", static_cast<const char*>(errorBlob->GetBufferPointer()));
        else
            FEATHER_LOG_ERROR("Pixel Shader compile failed - {}", HResultToString(hr));

        return std::unexpected(RendererError::PixelShaderCompileFailed);
    }

    ComPtr<ID3D11PixelShader> pixelShader;
    if (const HRESULT hr = m_Device->CreatePixelShader(shaderBlob->GetBufferPointer(), shaderBlob->GetBufferSize(), nullptr, &pixelShader); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreatePixelShader failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::PixelShaderCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Pixel Shader");
    return pixelShader;
}

[[nodiscard]] FResult<ComPtr<ID3D11InputLayout>, RendererError> DirectX11::CreateInputLayout(std::span<const D3D11_INPUT_ELEMENT_DESC> layoutDescs)
{
    if (!m_LastVertexShaderBlob)
    {
        FEATHER_LOG_ERROR("No vertex shader blob available");
        return std::unexpected(RendererError::NoVertexShaderBlob);
    }

    ComPtr<ID3D11InputLayout> inputLayout;
    if (const HRESULT hr = m_Device->CreateInputLayout(
        layoutDescs.data(), static_cast<UINT>(layoutDescs.size()),
        m_LastVertexShaderBlob->GetBufferPointer(), m_LastVertexShaderBlob->GetBufferSize(),
        &inputLayout); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateInputLayout failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::InputLayoutCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Input Layout");
    return inputLayout;
}

FResult<ComPtr<ID3D11Buffer>, RendererError> DirectX11::CreateConstantBuffer()
{
    const D3D11_BUFFER_DESC bufferDesc = {
        .ByteWidth = sizeof(VertextConstantBuffer2D),
        .Usage = D3D11_USAGE_DYNAMIC,
        .BindFlags = D3D11_BIND_CONSTANT_BUFFER,
        .CPUAccessFlags = D3D11_CPU_ACCESS_WRITE,
        .MiscFlags = 0,
        .StructureByteStride = 0
    };

    ComPtr<ID3D11Buffer> constantBuffer;
    if (const HRESULT hr = m_Device->CreateBuffer(&bufferDesc, nullptr, &constantBuffer); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateBuffer failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::ConstantBufferCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Constant Buffer");
    return constantBuffer;
}

FResult<ComPtr<ID3D11SamplerState>, RendererError> DirectX11::CreateSamplerState()
{
    const D3D11_SAMPLER_DESC samplerDesc = {
        .Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR,
        .AddressU = D3D11_TEXTURE_ADDRESS_WRAP,
        .AddressV = D3D11_TEXTURE_ADDRESS_WRAP,
        .AddressW = D3D11_TEXTURE_ADDRESS_WRAP,
        .MipLODBias = 0.0f,
        .MaxAnisotropy = 1,
        .ComparisonFunc = D3D11_COMPARISON_ALWAYS,
        .BorderColor = {0.0f, 0.0f, 0.0f, 0.0f},
        .MinLOD = 0.0f,
        .MaxLOD = 0.0f
    };

    ComPtr<ID3D11SamplerState> samplerState;
    if (const HRESULT hr = m_Device->CreateSamplerState(&samplerDesc, &samplerState); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateSamplerState failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::SamplerStateCreationFailed);
    }

    FEATHER_LOG_TRACE("Created Sampler State");
    return samplerState;
}

constexpr uint32_t DirectX11::GetBytesPerPixel(TextureFormat format) const noexcept
{
    switch (format)
    {
    case TextureFormat::RGBA8: return 4;
    case TextureFormat::RGB8:  return 4; // Converted to RGBA8
    case TextureFormat::R8:    return 1;
    case TextureFormat::RGBA16F: return 8;
    case TextureFormat::RGBA32F: return 16;
    default: return 4;
    }
}

constexpr DXGI_FORMAT DirectX11::ConvertToDXGIFormat(TextureFormat format) const noexcept
{
    switch (format)
    {
    case TextureFormat::RGBA8: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case TextureFormat::RGB8:  return DXGI_FORMAT_R8G8B8A8_UNORM; // No RGB8 in DX11
    case TextureFormat::R8:    return DXGI_FORMAT_R8_UNORM;
    case TextureFormat::RGBA16F: return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case TextureFormat::RGBA32F: return DXGI_FORMAT_R32G32B32A32_FLOAT;
    default:
        FEATHER_LOG_WARN("Unsupported texture format, defaulting to RGBA8");
        return DXGI_FORMAT_R8G8B8A8_UNORM;
    }
}

// TODO: 
// CREATE sampler for texture filtering and wrapping
FResult<SrvPtr, RendererError> DirectX11::UploadTexture2D(const uint8_t* pixelData,
    const TextureDesc& desc)
{
    if (!pixelData)
    {
        FEATHER_LOG_ERROR("pixelData was nullptr");
        return std::unexpected(RendererError::InvalidParameter);
    }

    const DXGI_FORMAT dxgiFormat = ConvertToDXGIFormat(desc.Format);
    const uint32_t bytesPerPixel = GetBytesPerPixel(desc.Format);
    const uint32_t pitch = desc.Width * bytesPerPixel;

    const D3D11_TEXTURE2D_DESC textureDesc = {
        .Width = desc.Width,
        .Height = desc.Height,
        .MipLevels = desc.MipLevels,
        .ArraySize = 1,
        .Format = dxgiFormat,
        .SampleDesc = {.Count = 1, .Quality = 0},
        .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = desc.MipLevels > 1 ? (D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET) : static_cast<UINT>(D3D11_BIND_SHADER_RESOURCE),
        .CPUAccessFlags = 0,
        .MiscFlags = desc.MipLevels > 1 ? D3D11_RESOURCE_MISC_GENERATE_MIPS : 0u
    };

    const D3D11_SUBRESOURCE_DATA initData = {
        .pSysMem = pixelData,
        .SysMemPitch = pitch,
        .SysMemSlicePitch = 0
    };

    ComPtr<ID3D11Texture2D> texture;
    if (const HRESULT hr = m_Device->CreateTexture2D(&textureDesc, desc.MipLevels > 1 ? nullptr : &initData, &texture); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateTexture2D failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::Texture2DCreationFailed);
    }
    
    const D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {
        .Format = dxgiFormat,
        .ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D,
        .Texture2D = {
            .MostDetailedMip = 0,
            .MipLevels = desc.MipLevels > 1 ? static_cast<UINT>(-1) : 1u
        }
    };

    ComPtr<ID3D11ShaderResourceView> srv;
    // This internally does texture->AddRef()
    // Reference count on texture: 2 (ComPtr + internal SRV reference)
    if (const HRESULT hr = m_Device->CreateShaderResourceView(texture.Get(), &srvDesc, &srv); FAILED(hr))
    {
        FEATHER_LOG_ERROR("CreateShaderResourceView failed - {}", HResultToString(hr));
        return std::unexpected(RendererError::ShaderResourceViewCreationFailed);
    }

    if (desc.MipLevels > 1)
    {
        m_ImmediateContext->UpdateSubresource(texture.Get(), 0, nullptr, pixelData, pitch, 0);
        m_ImmediateContext->GenerateMips(srv.Get());
    }

    // Reference count on texture: 1 (internal SRV reference)
    FEATHER_LOG_TRACE("Created {}x{} Texture with Format {}", desc.Width, desc.Height, static_cast<int>(desc.Format));
    return static_cast<SrvPtr>(srv.Detach()); // Transfer ownership to void*
}

FResult<void, RendererError> DirectX11::ReleaseTexture(SrvPtr textureHandle)
{
    if (!textureHandle)
    {
        FEATHER_LOG_ERROR("textureHandle was nullptr");
        return std::unexpected(RendererError::InvalidParameter);
    }
	
    ID3D11ShaderResourceView* srv = static_cast<ID3D11ShaderResourceView*>(textureHandle);
    srv->Release();

    FEATHER_LOG_TRACE("Released Texture");

    return {};
}

FResult<void, RendererError> DirectX11::ExecuteAndPresent()
{
    // Early exit if no renderers
    if (m_WindowRenderers.empty()) return {};

    std::shared_lock lock(m_WindowRenderersMutex);  // Protect the shared_ptr vector

    thread_local std::vector<ID3D11CommandList*> commandLists;
    commandLists.clear();
    commandLists.reserve(m_WindowRenderers.size());

    // Collect all valid command lists first
    for (const auto& renderer : m_WindowRenderers) {
        if (!renderer) [[unlikely]] continue;

        if (ID3D11CommandList* cmdList = static_cast<ID3D11CommandList*>(renderer->GetCommandList()))
            commandLists.push_back(cmdList);
    }

    // Execute all command lists in batch
    for (ID3D11CommandList* cmdList : commandLists)
        m_ImmediateContext->ExecuteCommandList(cmdList, TRUE);

    // Handle presentation and cleanup
    bool hasError = false;
    for (const auto& renderer : m_WindowRenderers) {
        if (!renderer) [[unlikely]] continue;

        // MSAA resolve if needed
        if (renderer->m_EnableMSAA) [[unlikely]] {
            if (auto swapChain = renderer->GetSwapChain()) {
                ComPtr<ID3D11Texture2D> backBufferTex;
                if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBufferTex)))) {
                    m_ImmediateContext->ResolveSubresource(
                        backBufferTex.Get(), 0,
                        renderer->m_MSAARenderTargetTex.Get(), 0,
                        DXGI_FORMAT_R8G8B8A8_UNORM
                    );
                }
            }
        }

        // Present
        if (auto swapChain = renderer->GetSwapChain()) 
        {
            const UINT syncInterval = renderer->m_VSyncEnabled ? 1u : 0u;
            if (FAILED(swapChain->Present(syncInterval, 0))) [[unlikely]] {
                hasError = true;
                // Don't log in hot path - just track error
            }
        }

        // Clean up command list
        renderer->ClearCommandList();
    }

    // Release command lists after execution
    for (ID3D11CommandList* cmdList : commandLists)
        cmdList->Release();

    if (hasError) [[unlikely]] 
    {
        FEATHER_LOG_ERROR("One or more presentations failed");
        return std::unexpected(RendererError::PresentationFailed);
    }

    return {};
}



/*
for (auto& renderer : m_WindowRenderers)
{
    if (!renderer)
        continue;

    // Get command list safely
    ID3D11CommandList* cmdList = static_cast<ID3D11CommandList*>(renderer->GetCommandList());
    if (!cmdList)
        continue;

    // Execute command list on IMMEDIATE context (main thread)
    m_DeviceContext->ExecuteCommandList(cmdList, TRUE);
    cmdList->Release();

    // Handle MSAA resolve on IMMEDIATE context
    auto swapChain = renderer->GetSwapChain();
    if (swapChain)
    {
        if (renderer->m_EnableMSAA)
        {
            ComPtr<ID3D11Texture2D> backBufferTex;
            if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBufferTex))))
            {
                // Resolve on immediate context, not deferred!
                m_DeviceContext->ResolveSubresource(
                    backBufferTex.Get(),
                    0,
                    renderer->m_MSAARenderTargetTex.Get(),
                    0,
                    DXGI_FORMAT_R8G8B8A8_UNORM
                );
            }
        }

        // Present on main thread
        bool m_VSyncEnabled = false;
        UINT syncInterval = m_VSyncEnabled ? 1 : 0;
        if (FAILED(swapChain->Present(syncInterval, 0)))
        {
            FEATHER_ERROR("Failed to present swap chain");
        }
    }

    // Clean up
    renderer->ClearCommandList();
}
*/
/*
void DirectX11::BackupState(BACKUP_DX11_STATE& state)
{
    ID3D11DeviceContext* ctx = m_DeviceContext.Get();

    state.ScissorRectsCount = state.ViewportsCount = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
    ctx->RSGetScissorRects(&state.ScissorRectsCount, state.ScissorRects);
    ctx->RSGetViewports(&state.ViewportsCount, state.Viewports);
    ctx->RSGetState(&state.RS);
    ctx->OMGetBlendState(&state.BlendState, state.BlendFactor, &state.SampleMask);
    ctx->OMGetDepthStencilState(&state.DepthStencilState, &state.StencilRef);
    ctx->PSGetShaderResources(0, 1, &state.PSShaderResource);
    ctx->PSGetSamplers(0, 1, &state.PSSampler);
    state.PSInstancesCount = state.VSInstancesCount = state.GSInstancesCount = 256;
    ctx->PSGetShader(&state.PS, state.PSInstances, &state.PSInstancesCount);
    ctx->VSGetShader(&state.VS, state.VSInstances, &state.VSInstancesCount);
    ctx->VSGetConstantBuffers(0, 1, &state.VSConstantBuffer);
    ctx->GSGetShader(&state.GS, state.GSInstances, &state.GSInstancesCount);

    ctx->IAGetPrimitiveTopology(&state.PrimitiveTopology);
    ctx->IAGetIndexBuffer(&state.IndexBuffer, &state.IndexBufferFormat, &state.IndexBufferOffset);
    ctx->IAGetVertexBuffers(0, 1, &state.VertexBuffer, &state.VertexBufferStride, &state.VertexBufferOffset);
    ctx->IAGetInputLayout(&state.InputLayout);
}

void DirectX11::RestoreState(const BACKUP_DX11_STATE& state)
{
    ID3D11DeviceContext* ctx = m_DeviceContext.Get();
    ctx->RSSetScissorRects(state.ScissorRectsCount, state.ScissorRects);
    ctx->RSSetViewports(state.ViewportsCount, state.Viewports);
    ctx->RSSetState(state.RS); if (state.RS) state.RS->Release();
    ctx->OMSetBlendState(state.BlendState, state.BlendFactor, state.SampleMask); if (state.BlendState) state.BlendState->Release();
    ctx->OMSetDepthStencilState(state.DepthStencilState, state.StencilRef); if (state.DepthStencilState) state.DepthStencilState->Release();
    ctx->PSSetShaderResources(0, 1, &state.PSShaderResource); if (state.PSShaderResource) state.PSShaderResource->Release();
    ctx->PSSetSamplers(0, 1, &state.PSSampler); if (state.PSSampler) state.PSSampler->Release();
    ctx->PSSetShader(state.PS, state.PSInstances, state.PSInstancesCount); if (state.PS) state.PS->Release();
    for (UINT i = 0; i < state.PSInstancesCount; i++) if (state.PSInstances[i]) state.PSInstances[i]->Release();
    ctx->VSSetShader(state.VS, state.VSInstances, state.VSInstancesCount); if (state.VS) state.VS->Release();
    ctx->VSSetConstantBuffers(0, 1, &state.VSConstantBuffer); if (state.VSConstantBuffer) state.VSConstantBuffer->Release();
    ctx->GSSetShader(state.GS, state.GSInstances, state.GSInstancesCount); if (state.GS) state.GS->Release();
    for (UINT i = 0; i < state.VSInstancesCount; i++) if (state.VSInstances[i]) state.VSInstances[i]->Release();
    ctx->IASetPrimitiveTopology(state.PrimitiveTopology);
    ctx->IASetIndexBuffer(state.IndexBuffer, state.IndexBufferFormat, state.IndexBufferOffset); if (state.IndexBuffer) state.IndexBuffer->Release();
    ctx->IASetVertexBuffers(0, 1, &state.VertexBuffer, &state.VertexBufferStride, &state.VertexBufferOffset); if (state.VertexBuffer) state.VertexBuffer->Release();
    ctx->IASetInputLayout(state.InputLayout); if (state.InputLayout) state.InputLayout->Release();
}
*/