#pragma once

#include <vector>
#include <cstdint>
#include <span>

#include "ImageTraits.h"

#include "Feather/Core/SmartPointers.h"
#include "Feather/Core/InstanceIDProvider.h"
#include "BaseFile.h"

namespace Feather::AssetHandler
{
    enum class ImageFormat
    {
        Unknown,
        JPEG,
        PNG,
        BMP,
        TGA,
        GIF,
        PSD,
        HDR,
        PIC,
        PNM,
    };

    using ImageFile = BaseFile<ImageFormat, ImageTraits>;

    struct ImageData : public Core::InstanceIDProvider<ImageData>
    {
        // immutable original stuff
        //Can be null for generated images
        Core::Shared<ImageFile> m_File; 
        
        // mutable data, initialized to File Data;
        std::uint32_t m_Width = 0;
        std::uint32_t m_Height = 0;
        std::uint8_t m_Channels = 0; // 1=grayscale, 3=RGB, 4=RGBA
        std::vector<std::uint8_t> m_Pixels; // decoded

        ImageData() = default;

        ImageData(std::uint32_t width, std::uint32_t height, std::uint8_t channels)
			: m_Width(width), m_Height(height), m_Channels(channels)
        {
            m_Pixels.resize(static_cast<std::size_t>(width) * height * static_cast<std::uint32_t>(channels));
        }

        // Validation
        bool IsValid() const noexcept
        {
            if (m_Width == 0 || m_Height == 0 || m_Channels == 0)
                return false;

            const std::size_t expectedSize = static_cast<std::size_t>(m_Width) * m_Height * m_Channels;
            return m_Pixels.size() == expectedSize;
        }

        const std::vector<uint8_t>& GetImageFileData() const noexcept {};
		const std::vector<uint8_t>& GetPixelData() const noexcept { return m_Pixels; }
        std::size_t GetBytesPerPixel() const noexcept { return m_Channels; }
        std::size_t GetRowStride() const noexcept { return static_cast<std::size_t>(m_Width) * m_Channels; }
        std::size_t GetSizeInBytes() const noexcept { return m_Pixels.size(); }
        bool HasSourceFile() const { return m_File != nullptr; }

        // Utility
        void Clear() { m_Pixels.clear(); m_Width = m_Height = m_Channels = 0; }
        //void Fill(std::uint32_t color);
    };
}