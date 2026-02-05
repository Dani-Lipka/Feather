#pragma once

#include "Feather/AssetHandler/FontData.h"

namespace Feather::Rendering
{
	using AssetHandler::FontWeight;
	using AssetHandler::FontStyle;
	using AssetHandler::FontQuality;
	using AssetHandler::FontBackendType;
	using AssetHandler::FontMetrics;
	using AssetHandler::FontFormat;
	using AssetHandler::GlyphMetrics;
	using AssetHandler::GlyphBitmap;

	template<typename T>
	class FontLoaderT;

	struct FontDesc
	{
		float FontSize = 16.f;
		FontWeight Weight = FontWeight::Normal;
		FontStyle Style = FontStyle::Normal;
		FontQuality Quality = FontQuality::ClearTypeNatural;
		FontBackendType BackendType = FontBackendType::Best;
	};

	struct FontInfo
	{
		std::string FontFamily;
		std::string SubFamily;
		float FontSize;
		FontWeight Weight;
		FontStyle Style;
		FontQuality Quality;
		FontBackendType Backend;
		FontMetrics Metrics;
		FontFormat Format;
		std::filesystem::path Path;
	};

	class Font : public Core::InstanceIDProvider<Font>
	{
	public:
		Font(Core::Shared<AssetHandler::FontData> data, FontDesc desc) :
			m_FontData(data), m_Desc(desc) {
		}

		//~Font()
		//{
		//	m_FontData.reset();
		//}

		std::optional<FontInfo> GetInfo() const
		{
			if (!m_FontData) return std::nullopt;

			return FontInfo
			{
				.FontFamily = m_FontData->GetFontFamily(),
				.SubFamily = m_FontData->GetFontSubfamily(),
				.FontSize = m_Desc.FontSize,
				.Weight = m_FontData->GetWeight(),
				.Style = m_FontData->GetStyle(),
				.Quality = m_Desc.Quality,
				.Backend = m_Desc.BackendType,
				.Metrics = m_FontData->GetMetrics(),
				.Format = m_FontData->GetFontFileFormat(),
				.Path = m_FontData->GetFontFilePath(),
			};
		}

		uint64_t GenerateHash() const noexcept
		{
			return Core::XXHash3(m_FontData->GenerateHash(), m_Desc);
		}

	private:
		Core::Shared<AssetHandler::FontData> m_FontData;
		FontDesc m_Desc;

		template<typename T>
		friend class FontLoaderT;
		friend class Rendering::FontManager;
	};

	using FontHandle = Font::InstanceIDProvider::InstanceID_t;
}
/*
/*

	enum class FontQuality
	{
		Aliased,        // Sharp, pixelated
		Antialiased,    // Smooth edges
		SubPixel,       // ClearType/FreeType LCD
		SDF,             // Signed Distance Field
		Auto = Aliased
	};

	enum class FontWeight : uint32_t
	{
		Thin = 100,
		Light = 300,
		Normal = 400,
		Medium = 500,
		Bold = 700,
		ExtraBold = 800,
		Black = 900
	};

	enum class FontStyleModifier : uint32_t
	{
		None = 0,
		Italic = 1 << 0,
		Underline = 1 << 1,
		StrikeThrough = 1 << 2,
		Oblique = 1 << 3,  // Slanted but not true italic
	};

using FontStyleFlags = Core::Flags<FontStyleModifier>;

class FontData
{
public:
	enum class Type { System, File, Memory };
private:
	FontData(const std::string& family);
	explicit FontData(const std::filesystem::path& path, const std::string& family = {});
	explicit FontData(std::vector<uint8_t> memoryData, const std::string& family = {});

public:
	FontData() = delete;
	FontData(const FontData&) = default;
	FontData& operator=(const FontData&) = default;
	FontData(FontData&&) = default;
	FontData& operator=(FontData&&) = default;
	~FontData() = default;

	[[nodiscard]] bool operator==(const FontData& other) const;

private:
	[[nodiscard]] const std::filesystem::path& GetPath() const;
	[[nodiscard]] const std::vector<uint8_t>& GetEncodedData() const;

	[[nodiscard]] const std::string& GetFamily() const { return m_Family; }
	[[nodiscard]] bool HasPath() const { return m_FilePath.has_value(); }
	[[nodiscard]] bool HasMemoryData() const { return m_MemoryData.has_value(); }

	[[nodiscard]] bool LoadAndDecode();
	[[nodiscard]] bool LoadFromFile();
	[[nodiscard]] bool LoadFromMemory();

	Type									m_SourceType;
	std::string								m_Family;
	std::optional<std::filesystem::path>	m_FilePath;	// Only for File type
	std::optional<std::vector<uint8_t>>		m_MemoryData;	// Only for Memory type

	friend class FontManager;
	friend struct std::hash<FontData>;
};

class FontDescriptor
{
private:
	FontDescriptor(Core::Shared<FontData> fontData, uint32_t size, FontQuality quality,
		FontWeight weight = FontWeight::Normal, FontStyleFlags modifiers = {});

public:
	FontDescriptor() = delete;
	FontDescriptor(const FontDescriptor&) = default;
	FontDescriptor& operator=(const FontDescriptor&) = default;
	FontDescriptor(FontDescriptor&&) = default;
	FontDescriptor& operator=(FontDescriptor&&) = default;
	~FontDescriptor() = default;

	bool operator==(const FontDescriptor& other) const = default;

	// For hashing and comparison
	bool operator==(const FontDescriptor& other) const
	{
		return	m_FontData == other.m_FontData &&
			m_Size == other.m_Size &&
			m_Quality == other.m_Quality &&
			m_Style == other.m_Style;
	}

private:
	[[nodiscard]] const Core::Shared<FontData>& GetFontData() const { return m_FontData; }
	[[nodiscard]] uint32_t GetSize() const { return m_Size; }
	[[nodiscard]] FontQuality GetQuality() const { return m_Quality; }
	[[nodiscard]] FontWeight GetWeight() const { return m_Weight; }
	[[nodiscard]] const FontStyleFlags& GetStyleModifiers() const { return m_StyleModifiers; }

	[[nodiscard]] bool HasModifier(FontStyleModifier modifier) const { return m_StyleModifiers.HasFlag(modifier); }

	[[nodiscard]] bool IsItalic() const { return HasModifier(FontStyleModifier::Italic); }
	[[nodiscard]] bool IsUnderlined() const { return HasModifier(FontStyleModifier::Underline); }
	[[nodiscard]] bool IsStrikeThrough() const { return HasModifier(FontStyleModifier::StrikeThrough); }
	[[nodiscard]] bool IsBold() const { return m_Weight >= FontWeight::Bold; }

	void SetWeight(FontWeight weight) { m_Weight = weight; }
	void AddModifier(FontStyleModifier modifier) { m_StyleModifiers.SetFlag(modifier); }
	void RemoveModifier(FontStyleModifier modifier) { m_StyleModifiers.ClearFlag(modifier); }

	void SetBold() { m_Weight = FontWeight::Bold; }
	void SetItalic(bool italic = true)
	{
		if (italic) AddModifier(FontStyleModifier::Italic);
		else RemoveModifier(FontStyleModifier::Italic);
	}

	void SetUnderline(bool underline = true)
	{
		if (underline) AddModifier(FontStyleModifier::Underline);
		else RemoveModifier(FontStyleModifier::Underline);
	}

	Core::Shared<FontData>	m_FontData;
	uint32_t				m_Size = 12;
	FontQuality				m_Quality = FontQuality::Antialiased;
	FontWeight              m_Weight = FontWeight::Normal;
	FontStyleFlags          m_StyleModifiers;

	friend struct std::hash<FontDescriptor>;
};

struct FontMetrics
{
	float Ascent;           // Distance from baseline to top
	float Descent;          // Distance from baseline to bottom (negative)
	float LineGap;          // Additional spacing between lines
	float LineHeight;       // Total line height (ascent - descent + linegap)
	float UnitsPerEm;       // Font units per em square
	float ScaleToPixels;    // Multiplier to convert font units to pixels
};

class Font : public Core::UniqueObject<Font>
{
private:
	Font(int someValue) {}

public:
	Font() = delete;
	Font(const Font&) = delete;
	Font& operator=(const Font&) = delete;
	Font(Font&&) = delete;
	Font& operator=(Font&&) = delete;
	~Font() = default;

	
	Font(const FontDescriptor& desc, std::vector<uint8_t>&& data)
		: Descriptor(desc), Data(std::move(data))
	{
	}
	
};

template<>
struct std::hash<Feather::Rendering::FontData>
{
	[[nodiscard]] std::size_t operator()(const Feather::Rendering::FontData& data) const;
};

template<>
struct std::hash<Feather::Rendering::FontDescriptor>
{
	[[nodiscard]] std::size_t operator()(const Feather::Rendering::FontDescriptor& desc) const;
};
*/