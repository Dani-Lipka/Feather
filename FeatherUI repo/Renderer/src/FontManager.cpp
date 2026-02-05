/*
#include "Feather/Rendering/FontManager.h"

using namespace Feather;
using namespace Feather::Core;
using namespace Feather::Rendering;

using FontHandle = FontManager::FontHandle;
using AssetError = FontManager::AssetError;
using Font = FontManager::Font;

Core::FResult<FontHandle, AssetError> CreateFontFromFile(std::filesystem::path path, const FontDesc& desc)
{
	Core::Shared<Font> font = m_FontLoader.LoadFromFile(path, desc);

	//FontHandle newHandle = {font->GetInstanceID()};

	//m_FontCache[newHandle] = std::move(font);
}
*/