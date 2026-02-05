#include "Feather/Rendering/ResourceManager.h"
#include "Feather/Rendering/GraphicsBackend.h"

#include <fstream>

#include "Feather/Core/Logger.h"

using namespace Feather::Core;
using namespace Feather::AssetHandler;
using namespace Feather::Rendering;

ResourceManager::ResourceManager(Shared<GraphicsBackend> backend)
    : m_GraphicsBackend(std::move(backend)), m_FontAtlas(m_FontCache)
{
    //FEATHER_LOG_TRACE("ResourceManager initializing...");

    //m_TextureManager = Unique<TextureManager>( new TextureManager(m_GraphicsBackend));
    //m_FontAtlas = MakeUnique<FontAtlas>();

    FEATHER_LOG_TRACE("ResourceManager Initialized");
}

/*
FontHandle ResourceManager::LoadFont(const FontDescriptor& descriptor)
{
    // Check cache first
    {
        std::shared_lock lock{ m_FontCacheMutex };
        auto it = m_FontCache.find(descriptor);
        if (it != m_FontCache.end() && m_Fonts.Contains(it->second))
            return it->second;
    }

    auto font = MakeShared<Font>(descriptor);

    if (!font->IsValid())
    {
        FEATHER_ERROR("Failed to load font '{}': {}", descriptor.Family, font->GetErrorMessage());
        return {};
    }

    auto handle = m_Fonts.Insert(font);

    //m_FontAtlas->AddFont(font, GetAsciiCodepoints());

    {
        std::unique_lock lock{ m_FontCacheMutex };
        m_FontCache[descriptor] = handle;
    }

    FEATHER_INFO("Loaded font: {} ({}px)", descriptor.Family, descriptor.Size);
    return handle;
}

FontHandle ResourceManager::LoadSystemFont(const std::string& family, uint32_t size,
    FontQuality quality, FontStyleFlags style)
{
    return LoadFont({ FontSource::System, family, size, quality, style });
}

FontHandle ResourceManager::LoadFontFromFile(const std::filesystem::path& path, uint32_t size, FontQuality quality, FontStyleFlags style)
{
    if (!std::filesystem::exists(path))
    {
        FEATHER_ERROR("Font file does not exist: {}", path.string());
        return {};
    }

    return LoadFont({ FontSource::File, path.stem().string(), size, quality, style, path });
}

FontHandle ResourceManager::LoadFontFromMemory(const std::vector<uint8_t>& data, const std::string& family,
    uint32_t size, FontQuality quality, FontStyleFlags style)
{
    if (data.empty())
    {
        FEATHER_ERROR("RM::LoadFontFromMemory data was null!");
        return {};
    }

    return LoadFont({ FontSource::Memory, family, size, quality, style });
}

void ResourceManager::ReleaseFont(FontHandle handle)
{
    // Remove from cache
    {
        std::unique_lock lock{ m_FontCacheMutex };
        for (auto it = m_FontCache.begin(); it != m_FontCache.end(); ++it)
        {
            if (it->second == handle)
            {
                m_FontCache.erase(it);
                break;
            }
        }
    }

    m_Fonts.Remove(handle);
}

void ResourceManager::ClearAll()
{
    // Release all backend textures first
    
    m_Fonts.Clear();

    {
        std::unique_lock lock{ m_FontCacheMutex };
        m_FontCache.clear();
    }
}

ResourceManager::Stats ResourceManager::GetStats() const
{
    std::shared_lock lock{ m_FontCacheMutex };
    return Stats{
        m_Fonts.Size(),
        m_FontCache.size()
    };
}
*/