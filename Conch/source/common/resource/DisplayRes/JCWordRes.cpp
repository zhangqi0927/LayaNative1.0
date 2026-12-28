/**
@file			JCWordRes.cpp
@brief			
@author			James
@version		1.0
@date			2016_6_2
*/

#include "JCWordRes.h"
#include "../../util/JCCommonMethod.h"
#include "../../FontRender/JCFreeTypeRender.h"
#include "../Atlas/JCAtlasManager.h"
#include "../../util/Log.h"
#ifdef ANDROID
#include "../../../conch/JCSystemConfig.h"
#include "../../../conch/CToJavaBridge.h"
#endif
#include <chrono>
//------------------------------------------------------------------------------
namespace laya
{
    JCWordRes::JCWordRes(JCAtlasManager* pAtlasManager,JCFreeTypeFontRender* pFreeTypeRender,JCFontInfo* pFont, int nColor, const char* sWord, float scaleX, float scaleY)
        : JCInAtlasRes()
    {
        m_fScaleX = scaleX;
        m_fScaleY = scaleY;
        m_pAtlasManager = pAtlasManager;
        m_pFreeTypeRender = pFreeTypeRender;
        m_pFont = pFont;
        m_nColor = nColor;
        m_sWord = sWord;
        m_bGlyphMode = false;
        m_bEmptyGlyph = false;
        m_nFaceId = 0;
        m_nGlyphIndex = 0;
        m_fBmpLeftDev = 0.0f;
        m_fBmpTopDev = 0.0f;
        setRestoreFunction(std::bind(&JCWordRes::gpuRestoreRes, this, this));
    }
    JCWordRes::JCWordRes(JCAtlasManager* pAtlasManager, JCFreeTypeFontRender* pFreeTypeRender, JCFontInfo* pFont, int nColor, int nFaceId, unsigned int nGlyphIndex, float scaleX, float scaleY)
        : JCInAtlasRes()
    {
        m_fScaleX = scaleX;
        m_fScaleY = scaleY;
        m_pAtlasManager = pAtlasManager;
        m_pFreeTypeRender = pFreeTypeRender;
        m_pFont = pFont;
        m_nColor = nColor;
        m_bGlyphMode = true;
        m_bEmptyGlyph = false;
        m_nFaceId = nFaceId;
        m_nGlyphIndex = nGlyphIndex;
        m_fBmpLeftDev = 0.0f;
        m_fBmpTopDev = 0.0f;
        setRestoreFunction(std::bind(&JCWordRes::gpuRestoreRes, this, this));
    }
    JCWordRes::~JCWordRes()
    {
        if (m_pAtlas)
        {
            m_pAtlas->removeInAtlasRes(this);
        }
    }
 
    bool JCWordRes::gpuRestoreRes(JCDisplayRes* pDisplayRes)
    {
        char* pBuff = &(JCFreeTypeFontRender::m_pWordBuff[0]);
        BitmapData kBmp;
        kBmp.m_nBpp = 32;
        kBmp.m_nWidth = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
        kBmp.m_nHeight = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
        kBmp.m_pImageData = pBuff;

        if (m_bGlyphMode)
        {
            m_bEmptyGlyph = false;
            JCFreeTypeFontRender::JCGlyphBitmapInfo kInfo;
            if (!m_pFreeTypeRender->getGlyphBitmapData(m_nFaceId, m_nGlyphIndex, &kBmp, m_nColor, m_pFont, 1.0f, 1.0f, &kInfo))
            {
                return false;
            }
            if (kInfo.width <= 0 || kInfo.height <= 0)
            {
                //空字形，例如空格，不参与绘制
                m_bEmptyGlyph = true;
                m_kRectNoScaled.width = 0;
                m_kRectNoScaled.height = 0;
                m_kRect.width = 0;
                m_kRect.height = 0;
                return true;
            }
            m_kRectNoScaled.width = kInfo.width;
            m_kRectNoScaled.height = kInfo.height;
            kBmp.m_nWidth = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
            kBmp.m_nHeight = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
            if (m_pFreeTypeRender->getGlyphBitmapData(m_nFaceId, m_nGlyphIndex, &kBmp, m_nColor, m_pFont, m_fScaleX, m_fScaleY, &kInfo))
            {
                m_kRect.width = kInfo.width;
                m_kRect.height = kInfo.height;
                m_fBmpLeftDev = kInfo.bitmapLeft;
                m_fBmpTopDev = kInfo.bitmapTop;
                return m_pAtlasManager->pushData(this, &kBmp);
            }
            return false;
        }

        if (m_pFreeTypeRender->getTextBitmapData((char*)m_sWord.c_str(), &kBmp, m_nColor, m_pFont, 1.0f, 1.0f))
        {
            m_kRectNoScaled.width = kBmp.m_nWidth;
            m_kRectNoScaled.height = kBmp.m_nHeight;
            kBmp.m_nWidth = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
            kBmp.m_nHeight = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
            if (m_pFreeTypeRender->getTextBitmapData((char*)m_sWord.c_str(), &kBmp, m_nColor, m_pFont, m_fScaleX, m_fScaleY))
            {
                m_kRect.width = kBmp.m_nWidth;
                m_kRect.height = kBmp.m_nHeight;
                return m_pAtlasManager->pushData(this, &kBmp);
            }
        }    
        return false;
    }
}
//------------------------------------------------------------------------------


//-----------------------------END FILE--------------------------------
