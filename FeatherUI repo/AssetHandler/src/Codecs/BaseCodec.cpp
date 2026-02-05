#include "Feather/AssetHandler/BaseCodec.h"

#include "Feather/Core/Logger.h"

#include <fstream>

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::AssetHandler;
using namespace Feather::AssetHandler::Codecs;

namespace fs = std::filesystem;

FResult<std::vector<uint8_t>, AssetError> BaseCodec::ReadFile(const fs::path& path)
{
    if (!FileExists(path))
        return LogAndReturnError(AssetError::FileNotFound, path.string());

    auto fileSizeRes = GetFileSize(path);
    if (!fileSizeRes)
        return std::unexpected(fileSizeRes.error());

    auto fileSize = *fileSizeRes;

    std::vector<uint8_t> fileData(fileSize);

    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
            return LogAndReturnError(AssetError::UnableToOpenFile, path.string());

        if (!file.read(reinterpret_cast<char*>(fileData.data()), static_cast<std::streamsize>(fileSize)))
            return LogAndReturnError(AssetError::FileRead, path.string());
    }

    return fileData;
}

/// Write file to disk
FResult<void, AssetError> BaseCodec::WriteFile(const fs::path& path,
    const std::vector<uint8_t>& data)
{
    {
        std::ofstream file(path, std::ios::binary);
        if (!file)
            return LogAndReturnError(AssetError::UnableToCreateFile, path.string());

        if (!file.write(reinterpret_cast<const char*>(data.data()), data.size()))
            return LogAndReturnError(AssetError::FileWrite, path.string());
    }

    return {};
}

/// Check if file exists
bool BaseCodec::FileExists(const fs::path& path)
{
    std::error_code ec = {};
    auto exists = fs::exists(path, ec);
    if (ec)
        FEATHER_LOG_WARN("fs::exists Failed ec: {}", ec.message());

    return exists;
}

/// Get file size without reading
FResult<size_t, AssetError> BaseCodec::GetFileSize(const fs::path& path)
{
    std::error_code ec = {};
    const auto fileSize = fs::file_size(path, ec);
    constexpr uintmax_t maxStreamSize = static_cast<uintmax_t>(std::numeric_limits<std::streamsize>::max());

    if (ec || fileSize == 0 || fileSize > maxStreamSize)
    {
        return LogAndReturnError("{} Empty or invalid file size {}, {}",
            AssetError::InvalidFileSize, path.string(), ec.message());
    }

    return static_cast<size_t>(fileSize);
}