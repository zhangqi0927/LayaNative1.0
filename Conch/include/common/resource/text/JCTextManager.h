/**
@file			JCTextManager.h
@brief			
@author			James
@version		1.0
@date			2016_6_2
*/

#ifndef __JCTextManager_H__
#define __JCTextManager_H__

#include <map>
#include <unordered_map>
#include "../DisplayRes/JCWordRes.h"
#include <string>  
#include <iostream>  
#include <unordered_map>  
#include <functional>
#include <vector>
#include "../../util/JCCommonMethod.h"
namespace laya
{
    /** 
     * @brief 
    */
    class JCAtlasManager;
    class JCFreeTypeFontRender;




    struct WordResKey
    {
        int m_nFontId;
        int m_nColor;
        std::string  m_sWord;
        short m_nScaledFontSizeX;
        short m_nScaledFontSizeY;
        WordResKey(int nFontId, int nColor, const std::string& sWord, short nScaledFontSizeX, short nScaledFontSizeY)
            : m_nFontId(nFontId), m_nColor(nColor), m_sWord(sWord), m_nScaledFontSizeX(nScaledFontSizeX), m_nScaledFontSizeY(nScaledFontSizeY)
        {}
        bool operator==(const WordResKey& ins) const
        {
            return m_nFontId == ins.m_nFontId && 
                m_nColor == ins.m_nColor && 
                m_sWord == ins.m_sWord && 
                m_nScaledFontSizeX == ins.m_nScaledFontSizeX &&
                m_nScaledFontSizeY == ins.m_nScaledFontSizeY;
        }
    };

    inline bool operator< (const WordResKey& left, const WordResKey& right)
    {
        if (left.m_nFontId != right.m_nFontId)
        {
            return left.m_nFontId < right.m_nFontId;
        }

        if (left.m_nColor != right.m_nColor)
        {
            return left.m_nColor < right.m_nColor;
        }

        if (left.m_sWord != right.m_sWord)
        {
            return left.m_sWord < right.m_sWord;
        }

        if (left.m_nScaledFontSizeX != right.m_nScaledFontSizeX)
        {
            return left.m_nScaledFontSizeX < right.m_nScaledFontSizeX;
        }

        if (left.m_nScaledFontSizeY != right.m_nScaledFontSizeY)
        {
            return left.m_nScaledFontSizeY < right.m_nScaledFontSizeY;
        }

        return false;
    }


    
    struct WordResKey_Hash
    {
        size_t operator()(const WordResKey& ins) const
        {
            size_t seed = 0;
            hash_combine(seed, std::hash<int>{}(ins.m_nFontId));
            hash_combine(seed, std::hash<int>{}(ins.m_nColor));
            hash_combine(seed, std::hash<std::string>{}(ins.m_sWord));
            hash_combine(seed, std::hash<short>{}(ins.m_nScaledFontSizeX));
            hash_combine(seed, std::hash<short>{}(ins.m_nScaledFontSizeY));
            return seed;
        }
    };

    //复杂文本整形后的单个字形绘制信息
    struct JCShapedGlyph
    {
        JCWordRes*  pWordRes;
        float       fPenX;
        float       fXOffset;
        float       fYOffset;
        JCShapedGlyph() : pWordRes(NULL), fPenX(0.0f), fXOffset(0.0f), fYOffset(0.0f) {}
    };

    //复杂文本整形后的绘制结果（按视觉顺序排列）
    struct JCShapedString
    {
        std::vector<JCShapedGlyph>  vGlyphs;
        float                       fWidth;
        float                       fLineHeight;
        float                       fAscent;
        float                       fUnderlineOffset;
        float                       fUnderlineThickness;
        bool                        bRtl;
        JCShapedString() : fWidth(0.0f), fLineHeight(0.0f), fAscent(0.0f), fUnderlineOffset(0.0f), fUnderlineThickness(0.0f), bRtl(false) {}
    };

    //按字形索引缓存的key
    struct GlyphResKey
    {
        int             m_nFontId;
        int             m_nColor;
        int             m_nFaceId;
        unsigned int    m_nGlyphIndex;
        short           m_nScaledFontSizeX;
        short           m_nScaledFontSizeY;
        GlyphResKey(int nFontId, int nColor, int nFaceId, unsigned int nGlyphIndex, short nScaledFontSizeX, short nScaledFontSizeY)
            : m_nFontId(nFontId), m_nColor(nColor), m_nFaceId(nFaceId), m_nGlyphIndex(nGlyphIndex), m_nScaledFontSizeX(nScaledFontSizeX), m_nScaledFontSizeY(nScaledFontSizeY)
        {}
        bool operator==(const GlyphResKey& ins) const
        {
            return m_nFontId == ins.m_nFontId &&
                m_nColor == ins.m_nColor &&
                m_nFaceId == ins.m_nFaceId &&
                m_nGlyphIndex == ins.m_nGlyphIndex &&
                m_nScaledFontSizeX == ins.m_nScaledFontSizeX &&
                m_nScaledFontSizeY == ins.m_nScaledFontSizeY;
        }
    };

    struct GlyphResKey_Hash
    {
        size_t operator()(const GlyphResKey& ins) const
        {
            size_t seed = 0;
            hash_combine(seed, std::hash<int>{}(ins.m_nFontId));
            hash_combine(seed, std::hash<int>{}(ins.m_nColor));
            hash_combine(seed, std::hash<int>{}(ins.m_nFaceId));
            hash_combine(seed, std::hash<unsigned int>{}(ins.m_nGlyphIndex));
            hash_combine(seed, std::hash<short>{}(ins.m_nScaledFontSizeX));
            hash_combine(seed, std::hash<short>{}(ins.m_nScaledFontSizeY));
            return seed;
        }
    };



    class JCTextManager
    {
    public:

        typedef std::unordered_map<WordResKey, JCWordRes*, WordResKey_Hash> MapWordRes;
        typedef std::unordered_map<GlyphResKey, JCWordRes*, GlyphResKey_Hash> MapGlyphRes;
        typedef std::unordered_map<WordResKey, JCShapedString*, WordResKey_Hash> MapShapedRes;

    public:

        /** @brief构造函数
        */
        JCTextManager(JCAtlasManager* pAtlasManager);

        /** @brief析构函数
        */
        ~JCTextManager();

        /** @brief 获得wodRes，先去map中查找，如果有直接返回，如果没有再创建新的
         *  @param[in] FonfInfo
         *  @param[in] 文字的颜色
         *  @param[in] 单个文字
         *  @return wordRes指针
        */
        JCWordRes* getWordRes(JCFontInfo* pFontInfo, int nColor, const char* pWord, float scaleX, float scaleY);

        /** @brief 按字形索引获得glyph的资源，用于复杂文本整形后的绘制
         *  @param[in] pFontInfo 字体信息
         *  @param[in] nColor 文字颜色
         *  @param[in] nFaceId 字形所属的字体face编号
         *  @param[in] nGlyphIndex 字形索引
         *  @param[in] scaleX/scaleY 缩放
         *  @return wordRes指针
        */
        JCWordRes* getGlyphRes(JCFontInfo* pFontInfo, int nColor, int nFaceId, unsigned int nGlyphIndex, float scaleX, float scaleY);

        /** @brief 获得复杂文本整形后的绘制结果，如果不是复杂文本返回NULL
         *  @param[in] pFontInfo 字体信息
         *  @param[in] nColor 文字颜色
         *  @param[in] sWord 整段文本
         *  @param[in] scaleX/scaleY 缩放
         *  @return 整形结果指针，非复杂文本返回NULL
        */
        JCShapedString* getShapedString(JCFontInfo* pFontInfo, int nColor, const char* sWord, float scaleX, float scaleY);

        void setFreeTypeRender(JCFreeTypeFontRender* pFreeTypeRender);

        void clearAll();

    public:

        JCAtlasManager*         m_pAtlasManager;
        JCFreeTypeFontRender*   m_pFreeTypeRender;
        MapWordRes              m_vWordRes;
        MapGlyphRes             m_vGlyphRes;
        MapShapedRes            m_vShapedRes;

    };
}

#endif //__JCTextManager_H__

//-----------------------------END FILE--------------------------------
