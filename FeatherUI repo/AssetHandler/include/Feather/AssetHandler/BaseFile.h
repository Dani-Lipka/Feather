#pragma once

#include "Feather/Core/InstanceIDProvider.h"
#include "Feather/Core/XXHash.h"

#include "FileMetadata.h"

#include <filesystem>
#include <vector>

namespace Feather::AssetHandler
{
    enum class FileSource { Unknown, File, FileInMemory };

    enum class FileHashValidationLevel
    {
        None,           // No validation - trust the cache
        Metadata,       // Fast - only check file size, timestamp, etc.
        FastContent,    // Medium - hash first N bytes (e.g., 4KB header)
        FullContent     // Slow - hash entire file content
    };

    template<typename FormatType, typename TraitsType = void>
    struct BaseFile : public Core::InstanceIDProvider<BaseFile<FormatType, TraitsType>>
    {
    public:
        using Format = FormatType;
        using Traits = TraitsType;
        using Metadata = FileMetadata<TraitsType>;

        BaseFile() = default;
        //virtual ~BaseFile() {
		//	m_Data.~vector();
       // }

        BaseFile(std::vector<uint8_t> data, FileMetadata<TraitsType> metadata, 
            FormatType format, FileSource source)
            : m_Data(std::move(data)), m_Metadata(std::move(metadata))
            , m_Format(format), m_Source(source) {}

        const std::vector<uint8_t>& GetData() const { return m_Data; }
        const std::filesystem::path& GetPath() const { return m_Metadata.Path; }
        uintmax_t GetSize() const { return m_Metadata.Size; }
        FormatType GetFormat() const { return m_Format; }
        FileSource GetSource() const { return m_Source; }

        // Traits accessor - only available if TraitsType is not void
        template<typename T = TraitsType>
        std::enable_if_t<!std::is_void_v<T>, const std::optional<T>&>
            GetTraits() const
        {
            return m_Metadata.Traits;
        }

        template<typename T = TraitsType>
        std::enable_if_t<!std::is_void_v<T>, void>
            SetTraits(T traits)
        {
            m_Metadata.Traits = std::move(traits);
        }

        // REQUIRED: GenerateHash with validation level parameter
        uint64_t GenerateHash(FileHashValidationLevel level) const
        {
            switch (level)
            {
            case FileHashValidationLevel::None:
                return 0;  // No validation

            case FileHashValidationLevel::Metadata:
                return m_Metadata.GenerateHash();
            case FileHashValidationLevel::FastContent:
                return HashFastContent();
            case FileHashValidationLevel::FullContent:
                return HashFullContent();
            }

            return 0;
        }

    private:
        uint64_t HashFastContent() const noexcept
        {
            if (m_Data.empty()) return 0;

            XXH3_state_t state;
            XXH3_64bits_reset(&state);

            constexpr size_t SAMPLE_SIZE = 3072;  // 3KB per sample
            const size_t fileSize = m_Data.size();

            // Always hash file size first (quick way to differentiate files)
            XXH3_64bits_update(&state, &fileSize, sizeof(fileSize));

            // If file is smaller than one sample, hash it all
            if (fileSize <= SAMPLE_SIZE)
            {
                XXH3_64bits_update(&state, m_Data.data(), fileSize);
                return XXH3_64bits_digest(&state);
            }

            // Sample 5 locations: 0%, 25%, 50%, 75%, 100%
            const size_t positions[] = {
                0,                              // Beginning
                fileSize / 4,                   // 25%
                fileSize / 2,                   // 50% (middle)
                (fileSize * 3) / 4,             // 75%
                fileSize - SAMPLE_SIZE          // End
            };

            for (size_t pos : positions)
            {
                size_t sampleSize = std::min(SAMPLE_SIZE, fileSize - pos);
                XXH3_64bits_update(&state, m_Data.data() + pos, sampleSize);
            }

            return XXH3_64bits_digest(&state);
        }

        uint64_t HashFullContent() const noexcept
        {
            if (m_Data.empty()) return 0;

            // XXHash3 is optimized for large data - just hash everything
            return XXH3_64bits(m_Data.data(), m_Data.size());
        }

    protected:
        std::vector<uint8_t> m_Data;
        Metadata m_Metadata;
        FormatType m_Format; //file extension(.png, .ttf etc...)
        FileSource m_Source = FileSource::Unknown;
    };
}