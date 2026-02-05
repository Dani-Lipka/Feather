#pragma once

#include "Feather/Core/ClassUtils.h"
#include "Feather/Core/MathTypes.h"
#include "Feather/AssetHandler/ImageData.h"

#include <optional>
#include <filesystem>

namespace Feather::Rendering
{
	class TextureManager;
	class ResourceManager;
	
	enum class TextureFormat : uint8_t
	{
		Auto, R8, RG8, RGB8, RGBA8, R16F, RG16F, RGB16F, RGBA16F, R32F, RG32F, RGB32F, RGBA32F
	};

	enum class TextureFilter : uint8_t
	{
		Nearest, Linear, Anisotropic,
	};

	enum class TextureWrap : uint8_t
	{
		Repeat, MirroredRepeat, ClampToEdge, ClampToBorder,
	};

	struct TextureDesc
	{
		uint32_t Width, Height;
		TextureFormat Format;
		TextureFilter MinFilter = TextureFilter::Linear;
		TextureFilter MagFilter = TextureFilter::Linear;
		TextureWrap WrapU = TextureWrap::ClampToEdge;
		TextureWrap WrapV = TextureWrap::ClampToEdge;
		uint32_t MipLevels = 1; // 1 == No mip
	};

	class Texture2D : public Core::InstanceIDProvider<Texture2D>
	{
	public:
		using ImageData = AssetHandler::ImageData;
		Texture2D() = default;

		Texture2D(Core::Shared<ImageData> imgData, const TextureDesc& desc)
			: m_ImageData(std::move(imgData)), m_Desc(desc) {}

	public:
		uint32_t GetWidth() const { return m_Desc.Width; }
		uint32_t GetHeight() const { return m_Desc.Height; }

	public:
		// Unsafe
		void* GetShaderResourceViewUnsafe() const noexcept { return m_BackendSRVHandle; }

		Vec2 GetSize() const noexcept 
		{
			return { static_cast<float>(m_Desc.Width), static_cast<float>(m_Desc.Height) };
		}
	public:
		[[nodiscard]] const TextureDesc& GetDesc() const noexcept { return m_Desc; }
		[[nodiscard]] const std::vector<uint8_t>& GetPixelData() const noexcept { return m_ImageData->GetPixelData(); }
	private:
		TextureDesc m_Desc;
		Core::Shared<ImageData> m_ImageData;

		void* m_BackendSRVHandle = nullptr; //ptr
		void* m_BackendTextureHandle = nullptr; //ptr
	};

	using TextureHandle = Texture2D::InstanceIDProvider::InstanceID_t;

	//using TextureHandle = Core::ResourceHandle<Texture2D>;

/*
	class TextureData
	{
	public:
		enum class SourceType { File, Memory, Pixels };
	private:
		explicit TextureData(const std::filesystem::path& path); // File
		explicit TextureData(std::vector<uint8_t> encodedData);  // File in memory
		TextureData(std::vector<uint8_t> pixelData, uint32_t width, uint32_t height, uint32_t channels); // Raw pixels

	public:
		TextureData() = delete;

		[[nodiscard]] bool operator==(const TextureData& other) const;

	private:
		[[nodiscard]] const std::filesystem::path& GetPath() const;
		[[nodiscard]] const std::vector<uint8_t>& GetEncodedData() const;

		[[nodiscard]] SourceType GetSourceType() const noexcept { return m_Source; }
		[[nodiscard]] const std::vector<uint8_t>& GetDecodedPixels() const noexcept { return m_DecodedPixels; }
		[[nodiscard]] uint32_t GetWidth() const	noexcept { return m_Width; }
		[[nodiscard]] uint32_t GetHeight() const noexcept { return m_Height; }
		[[nodiscard]] uint32_t GetChannels() const noexcept { return m_Channels; }
		[[nodiscard]] bool IsDecoded() const noexcept { return !m_DecodedPixels.empty(); }

		[[nodiscard]] Core::FResult<void, RendererError> LoadAndDecode();
		[[nodiscard]] Core::FResult<void, RendererError> LoadFromRawPixels();
		[[nodiscard]] Core::FResult<void, RendererError> LoadFromFile();
		[[nodiscard]] Core::FResult<void, RendererError> LoadFromMemory();

		[[nodiscard]] static Core::FResult<std::vector<uint8_t>, RendererError> ConvertToRGBA(
			const uint8_t* sourceData,
			uint32_t width, uint32_t height, uint32_t sourceChannels);

		SourceType m_Source;
		std::optional<std::filesystem::path> m_FilePath;
		std::optional<std::vector<uint8_t>>	m_MemoryData;
		std::vector<uint8_t> m_DecodedPixels;
		uint32_t m_Width = 0;
		uint32_t m_Height = 0;
		uint32_t m_Channels = 0;  // 1=R, 3=RGB, 4=RGBA

		friend class TextureManager;
		friend class ResourceManager;
		friend struct std::hash<TextureData>;
		//friend bool operator==(const TextureData& lhs, const TextureData& rhs);
	};

	class TextureDescriptor
	{
	private:
		TextureDescriptor(Core::Shared<TextureData> imageData, 
			TextureFormat format, TextureFilter filter,
			TextureWrap wrapU, TextureWrap wrapV, bool generateMips,
			uint32_t targetWidth = 0, uint32_t targetHeight = 0);

	public:
		TextureDescriptor() = delete;
		TextureDescriptor(const TextureDescriptor&) = default;
		TextureDescriptor& operator=(const TextureDescriptor&) = default;
		TextureDescriptor(TextureDescriptor&&) = default;
		TextureDescriptor& operator=(TextureDescriptor&&) = default;
		~TextureDescriptor() = default;

		bool operator==(const TextureDescriptor& other) const = default;

	private:
		[[nodiscard]] const Core::Shared<TextureData>& GetImageData() const	noexcept { return m_ImageData; }
		[[nodiscard]] TextureFormat GetTargetFormat() const	noexcept { return m_TargetFormat; }
		[[nodiscard]] TextureFilter GetFilter() const noexcept { return m_Filter; }
		[[nodiscard]] TextureWrap GetWrapU() const noexcept { return m_WrapU; }
		[[nodiscard]] TextureWrap GetWrapV() const noexcept { return m_WrapV; }
		[[nodiscard]] bool GetGenerateMips() const noexcept { return m_GenerateMips; }
		[[nodiscard]] uint32_t GetTargetWidth() const noexcept { return m_TargetWidth; }
		[[nodiscard]] uint32_t GetTargetHeight() const noexcept { return m_TargetHeight; }

	private:
		Core::Shared<TextureData> m_ImageData;  // Reference to decoded source data
		TextureFormat m_TargetFormat = TextureFormat::Auto;
		TextureFilter m_Filter = TextureFilter::Linear;
		TextureWrap m_WrapU = TextureWrap::Repeat;
		TextureWrap m_WrapV = TextureWrap::Repeat;
		bool m_GenerateMips = true;
		uint32_t m_TargetWidth = 0;
		uint32_t m_TargetHeight = 0;

		friend class TextureManager;
		friend class ResourceManager;
		friend struct std::hash<TextureDescriptor>;
	};

	class Texture : public Core::UniqueObject<Texture>
	{
	private:
		Texture(uint32_t width, uint32_t height, TextureFormat format, void* backendHandle)
			: m_Width(width), m_Height(height), m_TextureFormat(format), m_BackendHandle(backendHandle) {}

	public:
		Texture() = delete;	
		~Texture() = default;

		FEATHER_DISABLE_COPY_AND_MOVE(Texture);

		[[nodiscard]] bool IsValid() const noexcept { return m_BackendHandle != nullptr; }
		[[nodiscard]] uint32_t GetWidth() const	noexcept { return m_Width; }
		[[nodiscard]] uint32_t GetHeight() const noexcept { return m_Height; }
		[[nodiscard]] Vec2i GetSize() const noexcept { return { m_Width, m_Height }; }
		[[nodiscard]] TextureFormat GetFormat() const noexcept { return m_TextureFormat; }
		[[nodiscard]] void* GetBackendHandle() const noexcept { return m_BackendHandle; }

	private:
		uint32_t m_Width;
		uint32_t m_Height;
		TextureFormat m_TextureFormat;
		void* m_BackendHandle;

		friend class TextureManager;
	};

	using TextureHandle = Core::ResourceHandle<Texture>;
	*/
}

/*
template<>
struct std::hash<Feather::Rendering::TextureData>
{
	[[nodiscard]] std::size_t operator()(const Feather::Rendering::TextureData& data) const;
};

template<>
struct std::hash<Feather::Rendering::TextureDescriptor>
{
	[[nodiscard]] std::size_t operator()(const Feather::Rendering::TextureDescriptor& desc) const;
};
*/