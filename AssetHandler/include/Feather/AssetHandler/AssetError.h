#pragma once

namespace Feather::AssetHandler
{
    enum class AssetError
    {
		None = 0,

        // Codec
        UnsupportedFormat,
        FileNotFound,
        UnableToOpenFile,
        UnableToCreateFile,
        InvalidFileSize,  
        InvalidData,
        InvalidFileFormat, // stbtt_InitFont failed
        FileRead,
        FileWrite,

		// FontBackend
        UnsupportedFontBackend,

        // ImageCodec
        FileCorrupted,
        InvalidParameters,

        // DirectWrite Font Backend errors
        // DirectWrite Backend Initialization
        DW_CreateFactory,
        DW_NoFactory5,
        DW_CreateFontFileLoader,
        DW_RegisterFontFileLoader,
        DW_UnregisterFontFileLoader,
        // Font Data / In-Memory Font File Handling
        DW_InvalidData,
        DW_CreateFontFileReference,
        DW_AnalyzeFont,
        DW_UnsupportedFontFileType,
        DW_CreateFontFace,
        // System Font / Font File Access
        DW_GetSystemFontCollection,
        DW_FindFamilyName,
        DW_GetFontFamily,
        DW_GetFirstMatchingFont,
        DW_GetFontFromFontFace,
        DW_GetFontFileCount,
        DW_GetFontFiles,
        DW_GetFontFileReference,
        DW_FontNotLocal,
        DW_GetFilePathLength,
        DW_GetFilePath,
        // Glyph / Metrics / Rendering
        DW_InvalidHandle,
        DW_ReleaseFontFace,
        DW_GlyphIndexNotFound,
        DW_GetDesignGlyphMetrics,
        DW_CreateGlyphRunAnalysis,
        DW_GetAlphaTextureBounds,
        DW_CreateAlphaTexture,
    };
}