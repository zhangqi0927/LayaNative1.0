/**
@file			JCTextShaper.h
@brief			Complex text layout (bidi reordering via SheenBidi + shaping via HarfBuzz)
*/

#ifndef __JCTextShaper_H__
#define __JCTextShaper_H__

#include <vector>

namespace laya
{
	// One shaped glyph, already converted to pixel units (font size as input).
	struct JCTextGlyph
	{
		unsigned int	glyphIndex;		// glyph id inside the face
		int				faceId;			// face which owns the glyph
		float			xAdvance;
		float			yAdvance;
		float			xOffset;
		float			yOffset;
		float			penX;			// pen position (visual left to right), relative to line origin
		unsigned int	cluster;		// index of the source codepoint this glyph came from
		bool			draw;			// false for spaces / default ignorables / unmapped glyphs
		JCTextGlyph()
			: glyphIndex(0), faceId(0), xAdvance(0), yAdvance(0), xOffset(0), yOffset(0), penX(0), cluster(0), draw(false)
		{}
	};

	// Result of shaping one line of text. Glyphs are in visual (left to right) order.
	struct JCTextShapeResult
	{
		std::vector<JCTextGlyph> glyphs;
		float	width;				// total advance of the line
		float	ascent;				// above baseline (positive)
		float	descent;			// below baseline (positive)
		float	lineHeight;			// ascent + descent
		float	underlineOffset;	// below baseline (positive)
		float	underlineThickness;
		bool	rtl;				// base direction of the first paragraph is right to left
		JCTextShapeResult()
			: width(0), ascent(0), descent(0), lineHeight(0), underlineOffset(0), underlineThickness(0), rtl(false)
		{}
	};

	// Callbacks which adapt a font face (FT_Face in the native runtime) to the shaper.
	struct JCTextShapeFace
	{
		void*			userData;
		int				faceId;
		int				upem;				// units per EM
		int				ascender;			// font units, positive
		int				descender;			// font units, negative
		int				underlinePosition;	// font units
		int				underlineThickness;	// font units
		bool			bColorFace;
		unsigned int	(*charToGlyph)(void* userData, unsigned int codepoint);
		void*			(*createHbFont)(void* userData);	// returns hb_font_t* scaled to font units
		void			(*destroyHbFont)(void* hbFont);
		JCTextShapeFace()
			: userData(0), faceId(0), upem(0), ascender(0), descender(0)
			, underlinePosition(0), underlineThickness(0), bColorFace(false)
			, charToGlyph(0), createHbFont(0), destroyHbFont(0)
		{}
	};

	class JCTextShaper
	{
	public:
		// Decodes UTF-8 into codepoints. Invalid bytes are replaced with U+FFFD.
		static bool DecodeUtf8(const char* sText, int nLen, std::vector<unsigned int>& vCodepoints);

		// Returns true when the text contains characters which need bidi reordering / complex shaping.
		static bool NeedsComplexLayout(const std::vector<unsigned int>& vCodepoints);

		// Shapes one line of text. vFaces is the fallback chain, the first face has the highest priority.
		static bool Shape(const std::vector<unsigned int>& vCodepoints,
			const std::vector<JCTextShapeFace>& vFaces,
			float fFontSize,
			JCTextShapeResult& kResult);
	};
}

#endif //__JCTextShaper_H__
