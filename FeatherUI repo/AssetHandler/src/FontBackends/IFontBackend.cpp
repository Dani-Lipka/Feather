#include "Feather/Core/BuildConfig.h"

#include "Feather/Core/Logger.h"

#ifdef FEATHER_PLATFORM_WINDOWS
#include "DirectWriteBackend.h"
#elif defined(FEATHER_PLATFORM_LINUX)
#error "Not implemented platform!"
#elif defined(FEATHER_PLATFORM_MAC)
#error "Not implemented platform!"
#else
#error "Unsupported platform!"
#endif

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::AssetHandler;

static constexpr bool IsFreeTypeAvailable() noexcept
{
    // FreeType is cross-platform and always available
    return true;
}

static constexpr bool IsCoreTextAvailable() noexcept
{
#ifdef FEATHER_PLATFORM_MAC
    return true;
#else
    return false;
#endif  
}

static constexpr bool IsDirectWriteAvailable() noexcept
{
#ifdef FEATHER_PLATFORM_WINDOWS
    // TODO: Later: check if Windows >= 7
    return true;
#else
    return false;
#endif
}

static constexpr bool IsGDIAvailable() noexcept
{
#ifdef FEATHER_PLATFORM_WINDOWS
    // TODO: Later: maybe check legacy Windows
	return true;
#else
	return false;
#endif  
}

static constexpr FontBackendType GetBestFontBackend() noexcept
{
#ifdef FEATHER_PLATFORM_WINDOWS
    if constexpr (IsDirectWriteAvailable())
        return FontBackendType::DirectWrite;
    else if constexpr (IsGDIAvailable())
        return FontBackendType::GDI;
#elif defined(FEATHER_PLATFORM_MAC)
    if constexpr (IsCoreTextAvailable())
        return FontBackendType::CoreText;
#endif
    // Fallback to FreeType
    else
        return FontBackendType::Default;
}

FontBackendType Feather::AssetHandler::ResolveFontBackend(FontBackendType requested) noexcept
{
    return requested == FontBackendType::Best ? GetBestFontBackend() : requested;
}

FResult<Unique<IFontBackend>, AssetError> Feather::AssetHandler::CreateFontBackend(FontBackendType type)
{
    type = ResolveFontBackend(type);

    switch (type)
    {
        // TODO: Later: check if Windows >= 7
#ifdef FEATHER_PLATFORM_WINDOWS
    case FontBackendType::DirectWrite:
        return Core::MakeUnique<DirectWriteBackend>();
    case FontBackendType::GDI:
        // return Core::MakeUnique<GDIBackend>();
        FEATHER_LOG_ERROR("GDI backend not yet implemented");
        return std::unexpected(AssetError::UnsupportedFontBackend);
#elif defined(FEATHER_PLATFORM_MAC)
    case FontBackendType::CoreText:
        // return Core::MakeUnique<CoreTextBackend>();
        FEATHER_LOG_ERROR("CoreText backend not yet implemented");
        return std::unexpected(AssetError::UnsupportedFontBackend);
#else
#error "Unsupported platform!"
#endif
    case FontBackendType::FreeType:
        // return Core::MakeUnique<FreeTypeBackend>();
        FEATHER_LOG_ERROR("FreeType backend not yet implemented");
        return std::unexpected(AssetError::UnsupportedFontBackend);
    case FontBackendType::STBTrueType:
        // return Core::MakeUnique<STBBackend>();
        FEATHER_LOG_ERROR("STB backend not yet implemented");
        return std::unexpected(AssetError::UnsupportedFontBackend);
    default:
        FEATHER_LOG_ERROR("Unknown or unsupported font backend: {}", EnumToString(type));
        return std::unexpected(AssetError::UnsupportedFontBackend);
    }
}