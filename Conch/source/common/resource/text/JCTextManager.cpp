/**
@file			JCTextManager.cpp
@brief			
@author			James
@version		1.0
@date			2016_6_2
*/

#include "JCTextManager.h"
#include "../../util/Log.h"
#include "../../FontRender/JCFreeTypeRender.h"

//------------------------------------------------------------------------------
namespace laya
{
    JCTextManager::JCTextManager(JCAtlasManager* pAtlasManager)
    {
        m_pAtlasManager = pAtlasManager;
    }
    JCTextManager::~JCTextManager()
    {
        clearAll();
    }
    void JCTextManager::setFreeTypeRender(JCFreeTypeFontRender* pFreeTypeRender)
    {
        m_pFreeTypeRender = pFreeTypeRender;
    }
    void JCTextManager::clearAll()
    {
        for (MapShapedRes::iterator iter = m_vShapedRes.begin(); iter != m_vShapedRes.end(); iter++)
        {
            JCShapedString* pShaped = iter->second;
            if (pShaped)
            {
                delete pShaped;
            }
        }
        m_vShapedRes.clear();
        for (MapWordRes::iterator iter = m_vWordRes.begin(); iter != m_vWordRes.end(); iter++)
        {
            JCWordRes* pWordRes = iter->second;
            if (pWordRes)
            {
                delete pWordRes;
                pWordRes = NULL;
            }
        }
        m_vWordRes.clear();
        for (MapGlyphRes::iterator iter = m_vGlyphRes.begin(); iter != m_vGlyphRes.end(); iter++)
        {
            JCWordRes* pWordRes = iter->second;
            if (pWordRes)
            {
                delete pWordRes;
                pWordRes = NULL;
            }
        }
        m_vGlyphRes.clear();
    }
    JCWordRes* JCTextManager::getWordRes(JCFontInfo* pFontInfo, int nColor, const char* sWord, float scaleX, float scaleY)
    {
        if (m_pFreeTypeRender == NULL)
        {
            LOGE("JCTextManager::getWordRes m_pFreeTypeRender == NULL");
            return NULL;
        }
        WordResKey key(pFontInfo->m_nFontId, nColor, sWord, pFontInfo->m_nFontSize * scaleX, pFontInfo->m_nFontSize * scaleY);
        MapWordRes::iterator iter = m_vWordRes.find(key);
        if (iter != m_vWordRes.end())
        {
            return iter->second;
        }
        else
        {
            JCWordRes* pWordRes = new JCWordRes(m_pAtlasManager, m_pFreeTypeRender, pFontInfo, nColor, sWord, scaleX, scaleY);
            m_vWordRes.insert(std::make_pair(key, pWordRes));
            return pWordRes;
        }
    }
    JCWordRes* JCTextManager::getGlyphRes(JCFontInfo* pFontInfo, int nColor, int nFaceId, unsigned int nGlyphIndex, float scaleX, float scaleY)
    {
        if (m_pFreeTypeRender == NULL)
        {
            LOGE("JCTextManager::getGlyphRes m_pFreeTypeRender == NULL");
            return NULL;
        }
        GlyphResKey key(pFontInfo->m_nFontId, nColor, nFaceId, nGlyphIndex, pFontInfo->m_nFontSize * scaleX, pFontInfo->m_nFontSize * scaleY);
        MapGlyphRes::iterator iter = m_vGlyphRes.find(key);
        if (iter != m_vGlyphRes.end())
        {
            return iter->second;
        }
        else
        {
            JCWordRes* pWordRes = new JCWordRes(m_pAtlasManager, m_pFreeTypeRender, pFontInfo, nColor, nFaceId, nGlyphIndex, scaleX, scaleY);
            m_vGlyphRes.insert(std::make_pair(key, pWordRes));
            return pWordRes;
        }
    }
    JCShapedString* JCTextManager::getShapedString(JCFontInfo* pFontInfo, int nColor, const char* sWord, float scaleX, float scaleY)
    {
        if (m_pFreeTypeRender == NULL) return NULL;
        if (pFontInfo == NULL || sWord == NULL) return NULL;
        WordResKey key(pFontInfo->m_nFontId, nColor, sWord, pFontInfo->m_nFontSize * scaleX, pFontInfo->m_nFontSize * scaleY);
        MapShapedRes::iterator iter = m_vShapedRes.find(key);
        if (iter != m_vShapedRes.end())
        {
            return iter->second;
        }
        JCTextShapeResult kResult;
        if (!m_pFreeTypeRender->shapeText(sWord, pFontInfo, kResult))
        {
            //非复杂文本，走老的逐字符绘制逻辑
            return NULL;
        }
        JCShapedString* pShaped = new JCShapedString();
        pShaped->fWidth = kResult.width;
        pShaped->fLineHeight = kResult.lineHeight;
        pShaped->fAscent = kResult.ascent;
        pShaped->fUnderlineOffset = kResult.underlineOffset;
        pShaped->fUnderlineThickness = kResult.underlineThickness;
        pShaped->bRtl = kResult.rtl;
        pShaped->vGlyphs.reserve(kResult.glyphs.size());
        for (size_t i = 0; i < kResult.glyphs.size(); i++)
        {
            const JCTextGlyph& glyph = kResult.glyphs[i];
            if (!glyph.draw || glyph.glyphIndex == 0) continue;
            JCWordRes* pWordRes = getGlyphRes(pFontInfo, nColor, glyph.faceId, glyph.glyphIndex, scaleX, scaleY);
            if (pWordRes == NULL) continue;
            if (pWordRes->enable() == ENALBE_TYPE_FAIL) continue;
            if (pWordRes->isEmptyGlyph()) continue;
            JCShapedGlyph item;
            item.pWordRes = pWordRes;
            item.fPenX = glyph.penX;
            item.fXOffset = glyph.xOffset;
            item.fYOffset = glyph.yOffset;
            pShaped->vGlyphs.push_back(item);
        }
        //限制缓存数量，超出后清掉旧的整形结果（字形资源仍保留在m_vGlyphRes中）
        if (m_vShapedRes.size() >= 1024)
        {
            for (MapShapedRes::iterator iterOld = m_vShapedRes.begin(); iterOld != m_vShapedRes.end(); iterOld++)
            {
                delete iterOld->second;
            }
            m_vShapedRes.clear();
        }
        m_vShapedRes.insert(std::make_pair(key, pShaped));
        return pShaped;
    }
}
//------------------------------------------------------------------------------


//-----------------------------END FILE--------------------------------
