#include "Feather/Rendering/FontLoader.h"

#include "Feather/Core/Logger.h"

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Rendering;
namespace fs = std::filesystem;

using AssetError = AssetHandler::AssetError;
using IFontBackend = AssetHandler::IFontBackend;
using NativeFontHandle = AssetHandler::NativeFontHandle;

template<typename ReturnType>
Core::FResult<ReturnType, AssetError> FontLoaderT<ReturnType>::LoadFromFile(
    const fs::path& filePath, float fontSize, FontWeight weight,
    FontStyle style, FontQuality quality, FontBackendType backendType)
{
    auto backendResult = GetOrCreateBackend(backendType);
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    FontDesc desc{ fontSize, weight, style, quality, backendType };

    return Base::LoadFromFile(filePath, desc, backend);
}

template<typename ReturnType>
Core::FResult<ReturnType, AssetError> FontLoaderT<ReturnType>::LoadFromFileInMemory(
    std::span<const uint8_t> fileData, float fontSize, FontWeight weight,
    FontStyle style, FontQuality quality, FontBackendType backendType)
{
    auto backendResult = GetOrCreateBackend(backendType);
    if (!backendResult)
        return std::unexpected(backendResult.error());

    FontDesc desc{ fontSize, weight, style, quality, backendType };

    IFontBackend& backend = backendResult->get();

    return Base::LoadFromFileInMemory(fileData, desc, backend);
}

template<typename ReturnType>
Core::FResult<ReturnType, AssetError> FontLoaderT<ReturnType>::LoadFromSystem(
    std::string_view familyName, float fontSize, FontWeight weight,
    FontStyle style, FontQuality quality, FontBackendType backendType)
{
    auto backendResult = GetOrCreateBackend(backendType);
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    // Ask the rasterizer to load the system font
    auto pathResult = backend.FindSystemFontPath(familyName, weight, style);
    if (!pathResult)
        return std::unexpected(pathResult.error());

    FontDesc desc{ fontSize, weight, style, quality, backendType };

    return Base::LoadFromFile(std::move(*pathResult), desc, backend);
}

template<typename ReturnType>
Core::FResult<void, AssetError> FontLoaderT<ReturnType>::LoadFontHandle(Font& font)
{
    auto backendResult = GetOrCreateBackend(font.m_FontData->GetBackendType());
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    auto handleResult = backend.CreateFontHandle(font.m_FontData->GetFontFileData());
    if (!handleResult)
        return std::unexpected(handleResult.error());

    font.m_FontData->m_Handle = handleResult.value();

    return {};
}

template<typename ReturnType>
Core::FResult<void, AssetError> FontLoaderT<ReturnType>::UnloadFontHandle(Font& font)
{
    auto backendResult = GetOrCreateBackend(font.m_FontData->GetBackendType());
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    auto result = backend.DestroyFontHandle(font.m_FontData->m_Handle);
    if (!result)
    {
        FEATHER_LOG_WARN("Failed to unload FontHandle: {}", EnumToString(result.error()));
        return std::unexpected(result.error());
    }

    return {};
}

template<typename ReturnType>
bool FontLoaderT<ReturnType>::IsFontHandleLoaded(const Font& font) const
{
    return font.m_FontData->IsBackendHandleLoaded();
}

template<typename ReturnType>
Core::FResult<GlyphMetrics, AssetError> FontLoaderT<ReturnType>::GetGlyphMetrics(
    const Font& font, uint32_t codepoint)
{
    auto backendResult = GetOrCreateBackend(font.m_FontData->GetBackendType());
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    bool wasLoaded = font.m_FontData->IsBackendHandleLoaded();
    NativeFontHandle handle = nullptr;

    if (!wasLoaded)
    {
        auto handleResult = backend.CreateFontHandle(font.m_FontData->GetFontFileData());
        if (!handleResult)
            return std::unexpected(handleResult.error());
        handle = handleResult.value();
    }
    else
    {
        handle = font.m_FontData->GetNativeHandle();
    }

    auto metricsResult = backend.GetGlyphMetrics(handle, codepoint, font.m_Desc.FontSize,
        font.m_FontData->GetMetrics().UnitsPerEm);

    if (!wasLoaded && handle != nullptr)
    {
        auto unloadResult = backend.DestroyFontHandle(handle);
        if (!unloadResult)
            FEATHER_LOG_WARN("Failed to unload temporary FontHandle: {}", EnumToString(unloadResult.error()));
    }

    return metricsResult;
}

template<typename ReturnType>
Core::FResult<GlyphBitmap, AssetError> FontLoaderT<ReturnType>::GetGlyphBitmap(
    const Font& font, uint32_t codepoint)
{
    auto backendResult = GetOrCreateBackend(font.m_FontData->GetBackendType());
    if (!backendResult)
        return std::unexpected(backendResult.error());

    IFontBackend& backend = backendResult->get();

    bool wasLoaded = font.m_FontData->IsBackendHandleLoaded();
    NativeFontHandle handle = nullptr;

    if (!wasLoaded)
    {
        auto handleResult = backend.CreateFontHandle(font.m_FontData->GetFontFileData());
        if (!handleResult)
            return std::unexpected(handleResult.error());
        handle = handleResult.value();
    }
    else
    {
        handle = font.m_FontData->GetNativeHandle();
    }

    auto bitmapResult = backend.GetGlyphBitmap(handle, codepoint, font.m_Desc.FontSize,
        font.m_FontData->GetMetrics().UnitsPerEm, font.m_Desc.Quality);

    if (!wasLoaded && handle != nullptr)
    {
        auto unloadResult = backend.DestroyFontHandle(handle);
        if (!unloadResult)
            FEATHER_LOG_WARN("Failed to unload temporary FontHandle: {}", EnumToString(unloadResult.error()));
    }

    return bitmapResult;
}

template<typename ReturnType>
bool FontLoaderT<ReturnType>::HasCharacter(const Font& font, uint32_t codepoint)
{
    auto backendResult = GetOrCreateBackend(font.m_FontData->GetBackendType());
    if (!backendResult)
    {
        //return std::unexpected(backendResult.error());
        // log or idk
        return false;
    }

    IFontBackend& backend = backendResult->get();

    bool wasLoaded = font.m_FontData->IsBackendHandleLoaded();
    NativeFontHandle handle = nullptr;

    if (!wasLoaded)
    {
        auto handleResult = backend.CreateFontHandle(font.m_FontData->GetFontFileData());
        if (!handleResult)
        {
            //return std::unexpected(handleResult.error());
            // log or idk
            return false;
        }
        handle = handleResult.value();
    }
    else
    {
        handle = font.m_FontData->GetNativeHandle();
    }

    auto hasChar = backend.HasCharacter(handle, codepoint);

    if (!wasLoaded && handle != nullptr)
    {
        auto unloadResult = backend.DestroyFontHandle(handle);
        if (!unloadResult)
            FEATHER_LOG_WARN("Failed to unload temporary FontHandle: {}", EnumToString(unloadResult.error()));
    }

    return hasChar;
}

/*
bool FontLoader::HasCharacter(FontInstance& fontData, uint32_t codepoint)
{
    return HasCharacter(*fontData.Data, codepoint);
}
*/

// ============================================================================
// BACKEND POOL
// ============================================================================

template<typename ReturnType>
Core::FResult<std::reference_wrapper<IFontBackend>, AssetError>
FontLoaderT<ReturnType>::GetOrCreateBackend(FontBackendType type)
{
    // Resolve "Best" to actual platform-specific type
    type = ResolveFontBackend(type);

    // Try read lock first (common case - rasterizer already exists)
    {
        std::shared_lock lock(m_BackendsMutex);
        auto it = m_Backends.find(type);
        if (it != m_Backends.end())
            return std::ref(*it->second);
    }

    // Need to create - acquire write lock
    std::unique_lock lock(m_BackendsMutex);

    // Double-check (another thread might have created it)
    auto it = m_Backends.find(type);
    if (it != m_Backends.end())
        return std::ref(*it->second);

    // Create new backend
    auto backendResult = CreateFontBackend(type);
    if (!backendResult)
        return LogAndReturnError(backendResult.error());

    FEATHER_LOG_INFO("Created {} backend", EnumToString(type));

    auto* ptr = backendResult.value().get();
    m_Backends[type] = std::move(backendResult.value());

    return std::ref(*ptr);
}

template class FontLoaderT<Core::Shared<Font>>;
template class FontLoaderT<FontHandle>;