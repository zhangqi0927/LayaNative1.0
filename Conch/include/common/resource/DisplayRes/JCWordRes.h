/**
@file			JCWordRes.h
@brief			
@author			James
@version		1.0
@date			2016_6_2
*/

#ifndef __JCWordRes_H__
#define __JCWordRes_H__

#include "JCInAtlasRes.h"
#include "../text/JCFontInfo.h"
#include <string.h>

namespace laya
{
    /** 
     * @brief 
    */
    class JCFreeTypeFontRender;
    class JCAtlas;
    class JCAtlasManager;
    class JCWordRes : public JCInAtlasRes
    {
    public:

        /** @brief构造函数
        */
        JCWordRes(JCAtlasManager* pAtlasManager,JCFreeTypeFontRender* pFreeTypeRender,JCFontInfo* pFont,int nColor,const char* sWord, float scaleX, float scaleY);

        /** @brief按字形索引创建，用于复杂文本整形后的绘制
        */
        JCWordRes(JCAtlasManager* pAtlasManager,JCFreeTypeFontRender* pFreeTypeRender,JCFontInfo* pFont,int nColor,int nFaceId,unsigned int nGlyphIndex,float scaleX,float scaleY);

        /** @brief析构函数
        */
        virtual ~JCWordRes();

        /** @brief restoreRes恢复用的
         *  @return 成功或者失败
        */
        bool gpuRestoreRes(JCDisplayRes* pDisplayRes);

        /** @brief 是否为空字形（无位图，不需要绘制）
        */
        bool isEmptyGlyph() const
        {
            return m_bEmptyGlyph;
        }

        Rectangle* getRectNoScaled()
        {
            return &m_kRectNoScaled;
        }
    public:

        JCAtlasManager*         m_pAtlasManager;
        JCFreeTypeFontRender*   m_pFreeTypeRender;
        JCFontInfo*             m_pFont;
        int                     m_nColor;
        std::string             m_sWord;
        Rectangle               m_kRectNoScaled;
        float                   m_fScaleX;
        float                   m_fScaleY;
        bool                    m_bGlyphMode;       ///<true表示按字形索引加载
        bool                    m_bEmptyGlyph;      ///<true表示该字形无位图
        int                     m_nFaceId;          ///<字形所属的字体face编号
        unsigned int            m_nGlyphIndex;      ///<字形索引
        float                   m_fBmpLeftDev;      ///<设备像素下的bitmap_left（支持负值）
        float                   m_fBmpTopDev;       ///<设备像素下的bitmap_top（支持负值）
    };
}

#endif //__JCWordRes_H__

//-----------------------------END FILE--------------------------------
