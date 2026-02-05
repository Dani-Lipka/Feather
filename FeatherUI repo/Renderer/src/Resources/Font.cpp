#include "Feather/Rendering/Font.h"
#include "Feather/Core/Logger.h"

using namespace Feather::Core;
using namespace Feather::Rendering;
using namespace Feather::AssetHandler;

/*
Font::Font(const FontDescriptor& descriptor) : m_Descriptor(descriptor)
{
}

Font::Font(const FontDescriptor& descriptor, std::vector<uint8_t> fontData) : m_Descriptor(descriptor), m_FontData(std::move(fontData))
{
}
*/

/*
FontData::FontData(const std::string& family) 
	: m_SourceType(Type::System), m_Family(family), m_FilePath(std::nullopt), m_MemoryData(std::nullopt)
{
	FEATHER_LOG_TRACE("FontData created from System: {}", family);
}

FontData::FontData(const std::filesystem::path& path, const std::string& family)
	: m_SourceType(Type::File), m_Family(family), m_FilePath(path), m_MemoryData(std::nullopt)
{
	//TODO: Get Family name from file metadata if available and not provided
	FEATHER_LOG_TRACE("FontData created from File: {} at {}", path.string());
}

FontData::FontData(std::vector<uint8_t> memoryData, const std::string& family)
	: m_SourceType(Type::Memory), m_Family(family), m_FilePath(std::nullopt), m_MemoryData(std::move(memoryData))
{
	//TODO: Get Family name from file metadata if available and not provided
	FEATHER_LOG_TRACE("FontData created from Memory: {}", family);
}

bool FontData::operator==(const FontData& other) const
{
	if (m_SourceType != other.m_SourceType || m_Family != other.m_Family)
		return false;

	switch (m_SourceType)
	{
	case Type::System:
		return true; // Only family matters for system fonts
	case Type::File:
		return m_FilePath == other.m_FilePath;
	case Type::Memory:
		return m_MemoryData == other.m_MemoryData;
	}
	return false;
}
*/

/*
const std::filesystem::path& FontData::GetPath() const
{
	if (!m_FilePath.has_value())
		throw std::runtime_error("TextureData: Path not available for this source type");
	return *m_FilePath;
}

const std::vector<uint8_t>& FontData::GetEncodedData() const
{
	if (!m_MemoryData.has_value())
		throw std::runtime_error("FontData: Memory data not available for this source type");
	return *m_MemoryData;
}

FontDescriptor::FontDescriptor(Shared<FontData> fontData, uint32_t size, 
	FontQuality quality, FontWeight weight, FontStyleFlags modifiers)
	: m_FontData(std::move(fontData)), m_Size(size), 
	m_Quality(quality), m_Weight(weight), m_StyleModifiers(modifiers) 
{
}
*/