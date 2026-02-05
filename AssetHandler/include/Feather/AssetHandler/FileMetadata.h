#pragma once

#include <filesystem>
#include <optional>
#include <type_traits>

namespace Feather::AssetHandler
{
    template<typename TraitsType = void>
    class FileMetadata
    {
    public:
        FileMetadata() = default;
        FileMetadata(std::filesystem::path path, std::filesystem::file_time_type time, uintmax_t size)
            : Path(std::move(path)), LastModified(time), Size(size) {}

    public:
        uint64_t GenerateHash() const
        {
            if constexpr (!std::is_void_v<TraitsType>)
            {
                if (Traits.has_value())
                {
                    return Traits->GenerateHash(Path, Size);
                }
            }

            // Basic hash for files without traits
            return static_cast<uint64_t>(Size);
        }

    public:
        std::filesystem::path Path;
        std::filesystem::file_time_type LastModified;
        uintmax_t Size = 0;

        // Traits only exist if TraitsType is not void
        [[no_unique_address]] std::conditional_t<
            std::is_void_v<TraitsType>,
            std::monostate,  // Empty type if void
            std::optional<TraitsType>
        > Traits;
    };

    using BasicFileMetadata = FileMetadata<>;
}