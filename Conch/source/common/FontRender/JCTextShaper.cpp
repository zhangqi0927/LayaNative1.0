/**
@file			JCTextShaper.cpp
@brief			Complex text layout (bidi reordering via SheenBidi + shaping via HarfBuzz)
*/

#include "JCTextShaper.h"
#include "hb.h"
#include "hb-ot.h"
#include <SheenBidi/SheenBidi.h>
#include <cmath>
#include <cstring>

namespace laya
{
	namespace
	{
		struct ShaperSegment
		{
			int						nFace;
			hb_script_t				script;
			bool					bRtl;
			std::vector<unsigned int> vCps;
			std::vector<unsigned int> vClusters;
			ShaperSegment() : nFace(0), script(HB_SCRIPT_INVALID), bRtl(false) {}
		};

		bool IsBidiExplicitControl(unsigned int cp)
		{
			return cp == 0x200E || cp == 0x200F || cp == 0x061C ||
				(cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069);
		}

		bool IsParagraphSeparator(unsigned int cp)
		{
			return cp == 0x000D || cp == 0x000A || cp == 0x0085 || cp == 0x2028 || cp == 0x2029;
		}

		bool IsDefaultIgnorable(unsigned int cp)
		{
			return cp == 0x00AD || cp == 0x034F || cp == 0x061C || cp == 0x115F || cp == 0x1160 ||
				(cp >= 0x17B4 && cp <= 0x17B5) || (cp >= 0x180B && cp <= 0x180E) ||
				(cp >= 0x200B && cp <= 0x200F) || (cp >= 0x202A && cp <= 0x202E) ||
				(cp >= 0x2060 && cp <= 0x206F) || (cp >= 0xFE00 && cp <= 0xFE0F) ||
				cp == 0xFEFF || (cp >= 0xFFF0 && cp <= 0xFFF8) ||
				(cp >= 0x1BCA0 && cp <= 0x1BCA3) || (cp >= 0x1D173 && cp <= 0x1D17A) ||
				(cp >= 0xE0000 && cp <= 0xE0FFF);
		}

		bool IsWhitespace(unsigned int cp)
		{
			return cp == 0x0020 || cp == 0x0009 || cp == 0x000A || cp == 0x000D || cp == 0x0085 ||
				cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) ||
				cp == 0x2028 || cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
		}

		// Shapes one run of codepoints. Output glyphs are appended to vOutGlyphs in visual (left to right) order.
		void ShapeRun(const std::vector<unsigned int>& vAllCps,
			const SBRun& run,
			const std::vector<JCTextShapeFace>& vFaces,
			float fFontSize,
			std::vector<bool>& vFaceUsed,
			std::vector<JCTextGlyph>& vOutGlyphs)
		{
			bool bRtl = (run.level & 1) != 0;
			hb_unicode_funcs_t* pUnicode = hb_unicode_funcs_get_default();
			hb_script_t lastScript = HB_SCRIPT_INVALID;
			std::vector<ShaperSegment> vSegments;

			size_t nBegin = (size_t)run.offset;
			size_t nEnd = nBegin + (size_t)run.length;
			if (nEnd > vAllCps.size()) nEnd = vAllCps.size();
			for (size_t i = nBegin; i < nEnd; i++)
			{
				unsigned int cp = vAllCps[i];
				if (IsParagraphSeparator(cp)) continue;
				hb_script_t script = hb_unicode_script(pUnicode, (hb_codepoint_t)cp);
				if (script == HB_SCRIPT_COMMON || script == HB_SCRIPT_INHERITED || script == HB_SCRIPT_UNKNOWN)
				{
					if (lastScript != HB_SCRIPT_INVALID)
					{
						script = lastScript;
					}
					else
					{
						script = HB_SCRIPT_COMMON;
						lastScript = HB_SCRIPT_COMMON;
					}
				}
				else
				{
					lastScript = script;
				}
				bool bEmojiSequence = false;
				if (i + 1 < nEnd)
				{
					unsigned int nNext = vAllCps[i + 1];
					if (nNext == 0xFE0F || nNext == 0x20E3 || nNext == 0x200D ||
						(nNext >= 0x1F3FB && nNext <= 0x1F3FF))
					{
						bEmojiSequence = true;
					}
				}
				int nFace = -1;
				if (bEmojiSequence)
				{
					for (size_t f = 0; f < vFaces.size(); f++)
					{
						if (vFaces[f].bColorFace && vFaces[f].charToGlyph && vFaces[f].charToGlyph(vFaces[f].userData, cp) != 0)
						{
							nFace = (int)f;
							break;
						}
					}
				}
				if (nFace < 0)
				{
					for (size_t f = 0; f < vFaces.size(); f++)
					{
						if (vFaces[f].charToGlyph && vFaces[f].charToGlyph(vFaces[f].userData, cp) != 0)
						{
							nFace = (int)f;
							break;
						}
					}
				}
				if (nFace < 0)
				{
					if (IsWhitespace(cp) || IsDefaultIgnorable(cp) || cp == 0x200C || cp == 0x200D || cp == 0x20E3 ||
						(cp >= 0x1F3FB && cp <= 0x1F3FF))
					{
						// keep spaces / joiners in the current segment, HarfBuzz handles their metric
						if (!vSegments.empty()) nFace = vSegments.back().nFace;
						else nFace = 0;
					}
					else
					{
						// missing in all faces: zero width, not drawn
						continue;
					}
				}
				if (vSegments.empty() || vSegments.back().nFace != nFace || vSegments.back().script != script)
				{
					ShaperSegment kSeg;
					kSeg.nFace = nFace;
					kSeg.script = script;
					kSeg.bRtl = bRtl;
					vSegments.push_back(kSeg);
				}
				vSegments.back().vCps.push_back(cp);
				vSegments.back().vClusters.push_back((unsigned int)i);
			}

			for (size_t s = 0; s < vSegments.size(); s++)
			{
				size_t nSegIdx = bRtl ? (vSegments.size() - 1 - s) : s;
				const ShaperSegment& seg = vSegments[nSegIdx];
				if (seg.nFace < 0 || seg.nFace >= (int)vFaces.size()) continue;
				const JCTextShapeFace& face = vFaces[seg.nFace];
				if (!face.createHbFont) continue;
				void* pHbFont = face.createHbFont(face.userData);
				if (!pHbFont) continue;
				hb_font_t* hbFont = (hb_font_t*)pHbFont;
				hb_buffer_t* buf = hb_buffer_create();
				if (hb_buffer_allocation_successful(buf))
				{
					hb_buffer_set_direction(buf, seg.bRtl ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
					hb_buffer_set_script(buf, seg.script);
					hb_buffer_set_content_type(buf, HB_BUFFER_CONTENT_TYPE_UNICODE);
					for (size_t k = 0; k < seg.vCps.size(); k++)
					{
						hb_buffer_add(buf, (hb_codepoint_t)seg.vCps[k], seg.vClusters[k]);
					}
					hb_shape(hbFont, buf, NULL, 0);
					unsigned int nGlyphs = 0;
					hb_glyph_info_t* pInfos = hb_buffer_get_glyph_infos(buf, &nGlyphs);
					hb_glyph_position_t* pPositions = hb_buffer_get_glyph_positions(buf, &nGlyphs);
					int nUpem = face.upem > 0 ? face.upem : 1000;
					float fScale = fFontSize / (float)nUpem;
					for (unsigned int g = 0; g < nGlyphs; g++)
					{
						unsigned int cluster = pInfos[g].cluster;
						unsigned int cp = cluster < vAllCps.size() ? vAllCps[cluster] : 0;
						JCTextGlyph glyph;
						glyph.glyphIndex = pInfos[g].codepoint;
						glyph.faceId = face.faceId;
						glyph.xAdvance = (float)pPositions[g].x_advance * fScale;
						glyph.yAdvance = (float)pPositions[g].y_advance * fScale;
						glyph.xOffset = (float)pPositions[g].x_offset * fScale;
						glyph.yOffset = (float)pPositions[g].y_offset * fScale;
						glyph.cluster = cluster;
						bool bIgnore = IsWhitespace(cp) || IsDefaultIgnorable(cp) || IsBidiExplicitControl(cp);
						if (glyph.glyphIndex == 0)
						{
							if (IsWhitespace(cp))
							{
								// same width as the legacy text path uses for a space
								glyph.xAdvance = floorf((fFontSize + 1.0f) / 4.0f);
							}
							else
							{
								glyph.xAdvance = 0;
							}
							glyph.yAdvance = 0;
							glyph.xOffset = 0;
							glyph.yOffset = 0;
							glyph.draw = false;
						}
						else
						{
							glyph.draw = !bIgnore;
						}
						if (glyph.draw && seg.nFace < (int)vFaceUsed.size())
						{
							vFaceUsed[seg.nFace] = true;
						}
						vOutGlyphs.push_back(glyph);
					}
				}
				hb_buffer_destroy(buf);
				if (face.destroyHbFont) face.destroyHbFont(pHbFont);
			}
		}
	}

	bool JCTextShaper::DecodeUtf8(const char* sText, int nLen, std::vector<unsigned int>& vCodepoints)
	{
		vCodepoints.clear();
		if (!sText || nLen <= 0) return true;
		vCodepoints.reserve(nLen);
		const unsigned char* p = (const unsigned char*)sText;
		int i = 0;
		while (i < nLen)
		{
			unsigned char c = p[i];
			unsigned int cp = 0;
			int n = 0;
			if (c < 0x80)
			{
				cp = c;
				n = 1;
			}
			else if ((c & 0xE0) == 0xC0)
			{
				cp = c & 0x1F;
				n = 2;
			}
			else if ((c & 0xF0) == 0xE0)
			{
				cp = c & 0x0F;
				n = 3;
			}
			else if ((c & 0xF8) == 0xF0)
			{
				cp = c & 0x07;
				n = 4;
			}
			else
			{
				vCodepoints.push_back(0xFFFD);
				i++;
				continue;
			}
			bool bValid = true;
			for (int k = 1; k < n; k++)
			{
				if (i + k >= nLen)
				{
					bValid = false;
					break;
				}
				unsigned char cc = p[i + k];
				if ((cc & 0xC0) != 0x80)
				{
					bValid = false;
					break;
				}
				cp = (cp << 6) | (cc & 0x3F);
			}
			if (!bValid)
			{
				vCodepoints.push_back(0xFFFD);
				i++;
				continue;
			}
			if ((n == 2 && cp < 0x80) || (n == 3 && cp < 0x800) || (n == 4 && cp < 0x10000) ||
				(cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
			{
				vCodepoints.push_back(0xFFFD);
				i += n;
				continue;
			}
			vCodepoints.push_back(cp);
			i += n;
		}
		return true;
	}

	bool JCTextShaper::NeedsComplexLayout(const std::vector<unsigned int>& vCodepoints)
	{
		for (size_t i = 0; i < vCodepoints.size(); i++)
		{
			unsigned int cp = vCodepoints[i];
			if ((cp >= 0x0590 && cp <= 0x08FF) ||			// Hebrew, Arabic, Syriac, Thaana, NKo, ...
				(cp >= 0xFB1D && cp <= 0xFDFF) ||			// Hebrew / Arabic presentation forms-A
				(cp >= 0xFE70 && cp <= 0xFEFF) ||			// Arabic presentation forms-B
				(cp >= 0x0300 && cp <= 0x036F) ||			// combining diacritical marks
				(cp >= 0x0900 && cp <= 0x0DFF) ||			// Indic scripts
				(cp >= 0x0E00 && cp <= 0x0FFF) ||			// Thai, Lao, Tibetan, Myanmar, ...
				(cp >= 0x20D0 && cp <= 0x20FF) ||			// combining marks for symbols, keycap
				(cp >= 0x2190 && cp <= 0x21AA) ||			// arrows (emoji)
				(cp >= 0x2300 && cp <= 0x23FF) ||			// miscellaneous technical (emoji)
				(cp >= 0x25A0 && cp <= 0x27BF) ||			// geometric shapes, miscellaneous symbols, dingbats (emoji)
				cp == 0x2934 || cp == 0x2935 ||
				(cp >= 0x2B00 && cp <= 0x2BFF) ||			// miscellaneous symbols and arrows (emoji)
				cp == 0x3030 || cp == 0x303D || cp == 0x3297 || cp == 0x3299 ||
				(cp >= 0xFE00 && cp <= 0xFE0F) ||			// variation selectors
				(cp >= 0x1F000 && cp <= 0x1FAFF) ||			// emoji, flags, skin tones, ...
				cp == 0x200C || cp == 0x200D || cp == 0x200E || cp == 0x200F || cp == 0x061C ||
				(cp >= 0x202A && cp <= 0x202E) || (cp >= 0x2066 && cp <= 0x2069))
			{
				return true;
			}
		}
		return false;
	}

	bool JCTextShaper::Shape(const std::vector<unsigned int>& vCodepoints,
		const std::vector<JCTextShapeFace>& vFaces,
		float fFontSize,
		JCTextShapeResult& kResult)
	{
		kResult = JCTextShapeResult();
		if (vCodepoints.empty() || vFaces.empty() || fFontSize <= 0) return false;
		unsigned int nCps = (unsigned int)vCodepoints.size();
		SBCodepointSequence kSeq;
		kSeq.stringEncoding = SBStringEncodingUTF32;
		kSeq.stringBuffer = &vCodepoints[0];
		kSeq.stringLength = (SBUInteger)nCps;
		SBAlgorithmRef pAlg = SBAlgorithmCreate(&kSeq);
		if (!pAlg) return false;

		std::vector<JCTextGlyph> vGlyphs;
		std::vector<bool> vFaceUsed(vFaces.size(), false);
		bool bAnyParagraph = false;
		SBUInteger nParaOffset = 0;
		while (nParaOffset < (SBUInteger)nCps)
		{
			SBParagraphRef pPara = SBAlgorithmCreateParagraph(pAlg, nParaOffset, (SBUInteger)(nCps - nParaOffset), SBLevelDefaultLTR);
			if (!pPara) break;
			SBUInteger nParaLen = SBParagraphGetLength(pPara);
			if (nParaLen == 0)
			{
				SBParagraphRelease(pPara);
				break;
			}
			SBLevel nBaseLevel = SBParagraphGetBaseLevel(pPara);
			if (!bAnyParagraph)
			{
				kResult.rtl = ((nBaseLevel & 1) != 0);
				bAnyParagraph = true;
			}
			SBLineRef pLine = SBParagraphCreateLine(pPara, nParaOffset, nParaLen);
			if (pLine)
			{
				const SBRun* pRuns = SBLineGetRunsPtr(pLine);
				SBUInteger nRunCount = SBLineGetRunCount(pLine);
				// runs are returned in visual (left to right) order
				for (SBUInteger r = 0; r < nRunCount; r++)
				{
					ShapeRun(vCodepoints, pRuns[r], vFaces, fFontSize, vFaceUsed, vGlyphs);
				}
				SBLineRelease(pLine);
			}
			SBParagraphRelease(pPara);
			nParaOffset += nParaLen;
		}
		SBAlgorithmRelease(pAlg);
		if (!bAnyParagraph) return false;

		float fPenX = 0;
		for (size_t i = 0; i < vGlyphs.size(); i++)
		{
			vGlyphs[i].penX = fPenX;
			fPenX += vGlyphs[i].xAdvance;
		}
		kResult.width = fPenX;

		// line metrics: take the max over the faces which actually produced glyphs
		bool bAnyFaceUsed = false;
		for (size_t f = 0; f < vFaces.size(); f++)
		{
			if (vFaceUsed[f])
			{
				bAnyFaceUsed = true;
				break;
			}
		}
		float fMaxAscent = 0;
		float fMaxDescent = 0;
		int nUnderlineFace = -1;
		for (size_t f = 0; f < vFaces.size(); f++)
		{
			if (bAnyFaceUsed && !vFaceUsed[f]) continue;
			const JCTextShapeFace& face = vFaces[f];
			int nUpem = face.upem > 0 ? face.upem : 1000;
			float fAscent = (float)face.ascender * fFontSize / (float)nUpem;
			float fDescent = -(float)face.descender * fFontSize / (float)nUpem;
			if (fAscent > fMaxAscent) fMaxAscent = fAscent;
			if (fDescent > fMaxDescent) fMaxDescent = fDescent;
			if (nUnderlineFace < 0 && face.underlineThickness > 0)
			{
				nUnderlineFace = (int)f;
			}
		}
		if (fMaxAscent <= 0) fMaxAscent = fFontSize;
		if (fMaxDescent < 0) fMaxDescent = 0;
		kResult.ascent = fMaxAscent;
		kResult.descent = fMaxDescent;
		kResult.lineHeight = fMaxAscent + fMaxDescent;

		if (nUnderlineFace >= 0)
		{
			const JCTextShapeFace& face = vFaces[nUnderlineFace];
			int nUpem = face.upem > 0 ? face.upem : 1000;
			float fOffset = -(float)face.underlinePosition * fFontSize / (float)nUpem;
			if (fOffset < 0) fOffset = 0;
			float fThickness = (float)face.underlineThickness * fFontSize / (float)nUpem;
			if (fThickness < 1.0f) fThickness = 1.0f;
			kResult.underlineOffset = fOffset;
			kResult.underlineThickness = fThickness;
		}
		kResult.glyphs.swap(vGlyphs);
		return true;
	}
}
