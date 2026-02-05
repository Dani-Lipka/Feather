#pragma once

namespace Feather::Rendering
{
	enum class RendererError
	{
		None = 0, //Success
		// Generic
		NotImplemented,
		InvalidParameter,
		InvalidWindowHandle,

		// Renderer-specific (1-99)
		AlreadyInitialized,
		NotInitialized,
		BackendNotInitialized,
		CreationFailed,
		WindowRendererCreationFailed,
		ContextCreationFailed,
		//InvalidWindow,
		ContextAlreadyExists,
		UnsupportedBackend,
		ContextNotFound,

		// Resource errors (200-299) - mapped from ResourceError
		FileNotFound,
		FailedtoLoadFromFile,
		NoFilePath,
		InvalidData,
		InvalidDimensions,
		InvalidChannelCount,
		UnsupportedChannelCount,
		DataSizeMismatch,
		InvalidHandle,
		InvalidOrNonDecodedImageData,
		MemoryAllocationFailed,
		NoGraphicsBackend,
		WrongSourceType,
		UnknownSourceType,
		STBImageLoadFailed,

		// Graphics API errors (100-199) - mapped from GraphicsAPIError
		// DirectX11 specific errors
		UnsupportedAPI,
		//InvalidWindowHandle,
		DXGIFactoryCreationFailed,
		DXGICreationFailed,
		DXGIAdapterEnumerationFailed,
		DXGIAdapterCastFailed,
		D3D11DeviceCreationFailed,
		MSAAQualityCheckFailed,
		MSAANotSupported,
		DepthStencilStateCreationFailed,
		RasterizerStateCreationFailed,
		BlendStateCreationFailed,
		VertexShaderCompileFailed,
		VertexShaderCreationFailed,
		NoVertexShaderBlob,
		InputLayoutCreationFailed,
		PixelShaderCompileFailed,
		PixelShaderCreationFailed,
		ConstantBufferCreationFailed,
		SamplerStateCreationFailed,

		// D3D11WindowRenderer specific errors
		WindowRendererNotFound,
		DeferredContextCreationFailed,
		SwapChainCreationFailed,
		BackBufferRetrievalFailed,
		RenderTargetViewCreationFailed,
		DepthStencilTextureCreationFailed,
		DepthStencilViewCreationFailed,
		MSAARenderTargetTextureCreationFailed,
		MSAARenderTargetViewCreationFailed,
		SwapChainResizeFailed,


		// UploadTexture2D errors
		//InvalidParameter,
		Texture2DCreationFailed,
		ShaderResourceViewCreationFailed,

		// Presentation errors
		PresentationFailed





		//DeviceCreationFailed,
		//WindowRendererCreationFailed,
		//TextureCreationFailed,
		//ResourceNotFound,
		//ResourceAlreadyExists,
		//ResourceInvalidState,
	};

    //enum class TextureError { FileNotFound, InvalidFormat, OutOfMemory, CreationFailed };
    //enum class ShaderError { CompileFailed, LinkFailed, InvalidSource };
    //enum class BufferError { CreationFailed, MapFailed, OutOfMemory };
}