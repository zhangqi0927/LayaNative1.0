/**
@file			JCMeasureTextManager.cpp
@brief			
@author			James
@version		1.0
@date			2016_6_7
*/

#include "JCMeasureTextManager.h"
#include "../util/JCCommonMethod.h"
#include <cmath>
//------------------------------------------------------------------------------
namespace laya
{
    static bool IsSingleCJKWord(const char* sWord)
    {
        if (!sWord) return false;
        const unsigned char* p = (const unsigned char*)sWord;
        if ((p[0] & 0x80) == 0) return false;
        unsigned int cp = 0;
        if ((p[0] & 0xE0) == 0xC0)
        {
            if ((p[1] & 0xC0) != 0x80 || p[2] != 0) return false;
            cp = ((unsigned int)(p[0] & 0x1F) << 6) | (unsigned int)(p[1] & 0x3F);
        }
        else if ((p[0] & 0xF0) == 0xE0)
        {
            if ((p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80 || p[3] != 0) return false;
            cp = ((unsigned int)(p[0] & 0x0F) << 12) | ((unsigned int)(p[1] & 0x3F) << 6) | (unsigned int)(p[2] & 0x3F);
        }
        else
        {
            return false;
        }
        return (cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF);
    }
    static void ClearWordMap(JCMeasureTextManager::VectorMapWord& vMap)
    {
        for (JCMeasureTextManager::VectorMapWord::iterator iter = vMap.begin(); iter != vMap.end(); iter++)
        {
            JCMeasureTextManager::MapWord* pMapWord = *iter;
            if (pMapWord)
            {
                for (JCMeasureTextManager::MapWord::iterator iter1 = pMapWord->begin(); iter1 != pMapWord->end(); iter1++)
                {
                    JCMeasureTextManager::WordSize* pWordSize = iter1->second;
                    if (pWordSize)
                    {
                        delete pWordSize;
                    }
                }
                delete pMapWord;
            }
        }
        vMap.clear();
    }
    JCMeasureTextManager::JCMeasureTextManager()
    {
        m_pFreeTypeRender = NULL;
    }
    void JCMeasureTextManager::setFreeTypeFontRender(JCFreeTypeFontRender* pFreeTypeFontRender)
    {
        m_pFreeTypeRender = pFreeTypeFontRender;
    }
    JCMeasureTextManager::~JCMeasureTextManager()
    {
        clearAll();
    }
    bool JCMeasureTextManager::measureText(JCFontInfo* pFontInfo, const char* p_sText, int& nResultWidth, int& nResultHeight)
    {
        std::string sText = p_sText;
        int nLen = sText.length();
        if (nLen < 1)return false;
        //复杂文本（阿拉伯语、希伯来语、组合字符等）走整形排版测量
        bool bMaybeComplex = false;
        for (int i = 0; i < nLen; i++)
        {
            if ((sText[i] & 0x80) != 0)
            {
                bMaybeComplex = true;
                break;
            }
        }
        if (bMaybeComplex && m_pFreeTypeRender)
        {
            if (pFontInfo->m_nFontId >= (int)m_vComplexWordInfo.size())
            {
                m_vComplexWordInfo.resize(pFontInfo->m_nFontId + 1);
            }
            MapWord* pComplexMap = m_vComplexWordInfo[pFontInfo->m_nFontId];
            if (pComplexMap == NULL)
            {
                pComplexMap = new MapWord();
                m_vComplexWordInfo[pFontInfo->m_nFontId] = pComplexMap;
            }
            MapWord::iterator complexIter = pComplexMap->find(sText);
            if (complexIter != pComplexMap->end())
            {
                nResultWidth = complexIter->second->width;
                nResultHeight = complexIter->second->height;
                return true;
            }
            int nShapedW = 0, nShapedH = 0;
            if (m_pFreeTypeRender->measureShapedText(sText.c_str(), pFontInfo, nShapedW, nShapedH))
            {
                WordSize* pWordSize = new WordSize();
                pWordSize->width = nShapedW;
                pWordSize->height = nShapedH;
                (*pComplexMap)[sText] = pWordSize;
                nResultWidth = nShapedW;
                nResultHeight = nShapedH;
                return true;
            }
        }
        std::vector<std::string> vText = paserUTF8(sText, nLen);
        int nWidthCount = 0, nMaxHeight = 0;
        for (int i = 0, n = vText.size(); i < n; i++)
        {
            if (vText[i] == " ")
            {
                //空格
                int nWidth = (int)floorf((pFontInfo->m_nFontSize + 1.0f) / 4);
                int nHeight = (int)floorf(1 / 2.0f*pFontInfo->m_nFontSize);
                nWidthCount += nWidth;
                nMaxHeight = nHeight > nMaxHeight ? nHeight : nMaxHeight;
            }
            else
            {
                WordSize* pSize = getWordSize(pFontInfo, vText[i].c_str());
                if (pSize)
                {
                    nWidthCount += pSize->width;
                    nMaxHeight = pSize->height > nMaxHeight ? pSize->height : nMaxHeight;
                }
            }
        }
        nResultWidth = nWidthCount;
        nResultHeight = nMaxHeight;
        return true;
    }
    JCMeasureTextManager::WordSize* JCMeasureTextManager::getWordSize(JCFontInfo* pFontInfo, const char* sWord)
    {
        if (pFontInfo->m_nFontId >= m_vWordInfo.size())
        {
            m_vWordInfo.resize(pFontInfo->m_nFontId + 1);
        }
        MapWord* pMatWord = m_vWordInfo[pFontInfo->m_nFontId];
        if (pMatWord == NULL)
        {
            pMatWord = new MapWord();
            m_vWordInfo[pFontInfo->m_nFontId] = pMatWord;
        }
        MapWord::iterator iter;
        bool bCJK = IsSingleCJKWord(sWord);
        if (bCJK)
        {
            //单个CJK汉字宽高一致，共用"国"字缓存
            iter = pMatWord->find("国");
        }
        else
        {
            iter = pMatWord->find(sWord);
        }
        if (iter != pMatWord->end())
        {
            return iter->second;
        }
        else
        {
            WordSize* pWordInfo = new WordSize();
            m_pFreeTypeRender->measureText((char*)sWord, pFontInfo, pWordInfo->width, pWordInfo->height);
            if (bCJK)
            {
                pMatWord->operator[]("国")=pWordInfo;
            }
            else
            {
                pMatWord->operator[](sWord)=pWordInfo;
            }
            return pWordInfo;
        }
    }
    void JCMeasureTextManager::clearAll()
    {
        ClearWordMap(m_vWordInfo);
        ClearWordMap(m_vComplexWordInfo);
    }
}


//-----------------------------END FILE--------------------------------
//------------------------------------------------------------------------------


//-----------------------------END FILE--------------------------------
