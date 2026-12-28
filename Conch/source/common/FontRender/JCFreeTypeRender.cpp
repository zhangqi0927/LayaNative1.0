/**
@file			JCFreeTypeRender.cpp
@brief			
@author			James
@version		1.0
@date			2016_5_11
*/

#include "JCFreeTypeRender.h"
#include "hb.h"
#include "hb-ft.h"
#include "hb-ot.h"
#include FT_TRUETYPE_TABLES_H
#include "../util/Log.h"
#include "../fileSystem/JCFileSystem.h"
#include "../util/JCLayaUrl.h"
#include <thread>
#include "../util/JCCommonMethod.h"

#if defined(__ANDROID__) || defined(ANDROID)
#include <dirent.h>
#include <sys/stat.h>
#include <algorithm>
#endif

namespace laya
{
    namespace
    {
        bool IsBitmapOnlyFace(FT_Face pFTFace)
        {
            return pFTFace && !FT_IS_SCALABLE(pFTFace) && pFTFace->num_fixed_sizes > 0;
        }
        void GetShapeFaceMetrics(FT_Face pFTFace, int& nUpem, int& nAscender, int& nDescender, int& nUnderlinePos, int& nUnderlineThick)
        {
            nUpem = 0;
            nAscender = 0;
            nDescender = 0;
            nUnderlinePos = 0;
            nUnderlineThick = 0;
            if (!pFTFace) return;
            nUpem = (int)pFTFace->units_per_EM;
            nAscender = (int)pFTFace->ascender;
            nDescender = (int)pFTFace->descender;
            nUnderlinePos = (int)pFTFace->underline_position;
            nUnderlineThick = (int)pFTFace->underline_thickness;
            if (nUpem > 0) return;
            TT_Header* pHead = (TT_Header*)FT_Get_Sfnt_Table(pFTFace, FT_SFNT_HEAD);
            if (pHead && pHead->Units_Per_EM > 0)
            {
                nUpem = (int)pHead->Units_Per_EM;
            }
            if (nUpem <= 0) return;
            TT_HoriHeader* pHhea = (TT_HoriHeader*)FT_Get_Sfnt_Table(pFTFace, FT_SFNT_HHEA);
            if (pHhea)
            {
                nAscender = (int)pHhea->Ascender;
                nDescender = (int)pHhea->Descender;
            }
            if (nAscender <= 0)
            {
                TT_OS2* pOs2 = (TT_OS2*)FT_Get_Sfnt_Table(pFTFace, FT_SFNT_OS2);
                if (pOs2 && pOs2->sTypoAscender > 0)
                {
                    nAscender = (int)pOs2->sTypoAscender;
                    nDescender = (int)pOs2->sTypoDescender;
                }
            }
            if (nAscender <= 0) nAscender = nUpem * 8 / 10;
            if (nDescender > 0) nDescender = -nDescender;
            nUnderlinePos = 0;
            nUnderlineThick = 0;
        }
    }
#if defined(__ANDROID__) || defined(ANDROID)
    namespace
    {
        bool AndroidFontFileExists(const std::string& sPath)
        {
            struct stat kStat;
            if (stat(sPath.c_str(), &kStat) != 0) return false;
            return S_ISREG(kStat.st_mode) && kStat.st_size > 0;
        }
        std::string AndroidFontToLower(const std::string& sText)
        {
            std::string sRet = sText;
            for (size_t i = 0; i < sRet.length(); i++)
            {
                if (sRet[i] >= 'A' && sRet[i] <= 'Z')
                {
                    sRet[i] = (char)(sRet[i] - 'A' + 'a');
                }
            }
            return sRet;
        }
        bool AndroidFontHasArabic(FT_Face pFTFace)
        {
            if (!pFTFace) return false;
            return FT_Get_Char_Index(pFTFace, 0x0641) != 0;
        }
        void AppendAndroidSystemFont(FT_Library pLibrary, std::vector<JCFreeTypeFontRender::FTFaceRecord*>& vDefaultFT, int& nNextFaceId, const std::string& sPath)
        {
            if (!pLibrary || !AndroidFontFileExists(sPath)) return;
            FT_Face pFTFace = NULL;
            if (FT_New_Face(pLibrary, sPath.c_str(), 0, &pFTFace) != 0 || pFTFace == NULL)
            {
                if (pFTFace) FT_Done_Face(pFTFace);
                return;
            }
            FT_Select_Charmap(pFTFace, FT_ENCODING_UNICODE);
            if (!AndroidFontHasArabic(pFTFace))
            {
                FT_Done_Face(pFTFace);
                return;
            }
            vDefaultFT.push_back(new JCFreeTypeFontRender::FTFaceRecord(pFTFace, nullptr, nNextFaceId++));
        }
        void AppendAndroidArabicFallbackFonts(FT_Library pLibrary, std::vector<JCFreeTypeFontRender::FTFaceRecord*>& vDefaultFT, int& nNextFaceId)
        {
            if (!pLibrary) return;
            for (size_t i = 0; i < vDefaultFT.size(); i++)
            {
                if (vDefaultFT[i] && AndroidFontHasArabic(vDefaultFT[i]->face)) return;
            }
            static const char* kArabicFontPaths[] = {
                "/system/fonts/NotoSansArabicUI-Regular.ttf",
                "/system/fonts/NotoSansArabic-Regular.ttf",
                "/system/fonts/NotoNaskhArabicUI-Regular.ttf",
                "/system/fonts/NotoNaskhArabic-Regular.ttf",
                "/system/fonts/NotoSerifArabic-Regular.ttf",
                "/product/fonts/NotoSansArabicUI-Regular.ttf",
                "/product/fonts/NotoSansArabic-Regular.ttf",
                "/product/fonts/NotoNaskhArabicUI-Regular.ttf",
                "/product/fonts/NotoNaskhArabic-Regular.ttf",
                "/system/fonts/NotoSansArabicUI-Medium.ttf",
                "/system/fonts/NotoSansArabic-Medium.ttf",
                "/system/fonts/DroidSansArabic.ttf",
                "/system/fonts/DroidNaskhArabic-Regular.ttf",
                "/system/fonts/DroidNaskhUI-Regular.ttf",
                "/system/fonts/NotoSansArabicUI-Bold.ttf",
                "/system/fonts/NotoSansArabic-Bold.ttf",
                "/system/fonts/NotoNaskhArabicUI-Bold.ttf",
                "/system/fonts/NotoNaskhArabic-Bold.ttf",
            };
            size_t nOldSize = vDefaultFT.size();
            for (size_t i = 0; i < sizeof(kArabicFontPaths) / sizeof(kArabicFontPaths[0]); i++)
            {
                AppendAndroidSystemFont(pLibrary, vDefaultFT, nNextFaceId, kArabicFontPaths[i]);
                if (vDefaultFT.size() > nOldSize) return;
            }
            static const char* kFontDirs[] = { "/system/fonts", "/product/fonts" };
            std::vector<std::string> vRegular;
            std::vector<std::string> vOthers;
            for (size_t i = 0; i < sizeof(kFontDirs) / sizeof(kFontDirs[0]); i++)
            {
                DIR* pDir = opendir(kFontDirs[i]);
                if (!pDir) continue;
                struct dirent* pEntry = NULL;
                while ((pEntry = readdir(pDir)) != NULL)
                {
                    std::string sName(pEntry->d_name);
                    std::string sLower = AndroidFontToLower(sName);
                    if (sLower.find("arabic") == std::string::npos) continue;
                    if (sLower.size() < 4 || (sLower.substr(sLower.size() - 4) != ".ttf" && sLower.substr(sLower.size() - 4) != ".otf")) continue;
                    std::string sPath = std::string(kFontDirs[i]) + "/" + sName;
                    if (sLower.find("regular") != std::string::npos)
                    {
                        vRegular.push_back(sPath);
                    }
                    else if (sLower.find("bold") == std::string::npos && sLower.find("italic") == std::string::npos && sLower.find("light") == std::string::npos)
                    {
                        vOthers.push_back(sPath);
                    }
                }
                closedir(pDir);
            }
            std::sort(vRegular.begin(), vRegular.end());
            std::sort(vOthers.begin(), vOthers.end());
            for (size_t i = 0; i < vRegular.size(); i++)
            {
                AppendAndroidSystemFont(pLibrary, vDefaultFT, nNextFaceId, vRegular[i]);
                if (vDefaultFT.size() > nOldSize) return;
            }
            for (size_t i = 0; i < vOthers.size(); i++)
            {
                AppendAndroidSystemFont(pLibrary, vDefaultFT, nNextFaceId, vOthers[i]);
                if (vDefaultFT.size() > nOldSize) return;
            }
            static const char* kGenericFontPaths[] = {
                "/system/fonts/DroidSansFallback.ttf",
                "/system/fonts/DroidSansFallbackFull.ttf",
                "/system/fonts/DFHEIA5A.ttf",
                "/system/fonts/DFHEIA7A.ttf",
            };
            for (size_t i = 0; i < sizeof(kGenericFontPaths) / sizeof(kGenericFontPaths[0]); i++)
            {
                AppendAndroidSystemFont(pLibrary, vDefaultFT, nNextFaceId, kGenericFontPaths[i]);
                if (vDefaultFT.size() > nOldSize) return;
            }
        }
        bool AndroidFontHasEmoji(FT_Face pFTFace)
        {
            if (!pFTFace) return false;
            return FT_Get_Char_Index(pFTFace, 0x1F600) != 0 || FT_Get_Char_Index(pFTFace, 0x1F642) != 0;
        }
        void AppendAndroidEmojiFallbackFonts(FT_Library pLibrary, std::vector<JCFreeTypeFontRender::FTFaceRecord*>& vDefaultFT, int& nNextFaceId)
        {
            if (!pLibrary) return;
            for (size_t i = 0; i < vDefaultFT.size(); i++)
            {
                if (vDefaultFT[i] && vDefaultFT[i]->face && FT_HAS_COLOR(vDefaultFT[i]->face) && AndroidFontHasEmoji(vDefaultFT[i]->face)) return;
            }
            static const char* kEmojiFontPaths[] = {
                "/system/fonts/NotoColorEmoji.ttf",
                "/system/fonts/NotoColorEmoji-Regular.ttf",
                "/product/fonts/NotoColorEmoji.ttf",
                "/product/fonts/NotoColorEmoji-Regular.ttf",
                "/system/fonts/NotoEmoji-Regular.ttf",
                "/system/fonts/NotoSansSymbols2-Regular.ttf",
            };
            std::vector<std::string> vPaths;
            for (size_t i = 0; i < sizeof(kEmojiFontPaths) / sizeof(kEmojiFontPaths[0]); i++)
            {
                vPaths.push_back(kEmojiFontPaths[i]);
            }
            static const char* kFontDirs[] = { "/system/fonts", "/product/fonts" };
            std::vector<std::string> vScanned;
            for (size_t i = 0; i < sizeof(kFontDirs) / sizeof(kFontDirs[0]); i++)
            {
                DIR* pDir = opendir(kFontDirs[i]);
                if (!pDir) continue;
                struct dirent* pEntry = NULL;
                while ((pEntry = readdir(pDir)) != NULL)
                {
                    std::string sName(pEntry->d_name);
                    std::string sLower = AndroidFontToLower(sName);
                    if (sLower.find("emoji") == std::string::npos) continue;
                    size_t nLen = sLower.size();
                    if (nLen < 5) continue;
                    std::string sExt = sLower.substr(nLen - 4);
                    if (sExt != ".ttf" && sExt != ".otf" && sExt != ".ttc") continue;
                    vScanned.push_back(std::string(kFontDirs[i]) + "/" + sName);
                }
                closedir(pDir);
            }
            std::sort(vScanned.begin(), vScanned.end());
            vPaths.insert(vPaths.end(), vScanned.begin(), vScanned.end());
            FT_Face pFallbackFace = NULL;
            std::vector<std::string> vTested;
            for (size_t i = 0; i < vPaths.size(); i++)
            {
                const std::string& sPath = vPaths[i];
                if (!AndroidFontFileExists(sPath)) continue;
                if (std::find(vTested.begin(), vTested.end(), sPath) != vTested.end()) continue;
                vTested.push_back(sPath);
                FT_Face pFTFace = NULL;
                if (FT_New_Face(pLibrary, sPath.c_str(), 0, &pFTFace) != 0 || pFTFace == NULL)
                {
                    if (pFTFace) FT_Done_Face(pFTFace);
                    continue;
                }
                FT_Select_Charmap(pFTFace, FT_ENCODING_UNICODE);
                if (!AndroidFontHasEmoji(pFTFace))
                {
                    FT_Done_Face(pFTFace);
                    continue;
                }
                if (IsBitmapOnlyFace(pFTFace) && FT_HAS_COLOR(pFTFace))
                {
                    if (pFallbackFace)
                    {
                        FT_Done_Face(pFallbackFace);
                        pFallbackFace = NULL;
                    }
                    vDefaultFT.push_back(new JCFreeTypeFontRender::FTFaceRecord(pFTFace, nullptr, nNextFaceId++));
                    return;
                }
                if (!pFallbackFace)
                {
                    pFallbackFace = pFTFace;
                }
                else
                {
                    FT_Done_Face(pFTFace);
                }
            }
            if (pFallbackFace)
            {
                vDefaultFT.push_back(new JCFreeTypeFontRender::FTFaceRecord(pFallbackFace, nullptr, nNextFaceId++));
            }
        }
    }
#endif
    unsigned short JCFreeTypeFontRender::m_pWordBmpBorder[4 * (MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE) * (MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE)];
    char JCFreeTypeFontRender::m_pWordBuff[4 * (MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE) * (MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE)];
    JCFreeTypeFontRender::JCFreeTypeFontRender()
    {
        m_pFTlibrary = NULL;
        m_nFontSizeW = 0;
        m_nFontSizeH = 0;
        m_nDevDPIX = 72;
        m_nDevDPIY = 72;
        m_fItalicsValue = 0;
        m_pCurrentFT = NULL;
        m_pCurrentRecord = NULL;
        m_nNextFaceId = 1;
        m_pIOSFTInterface = NULL;
        FT_Init_FreeType(&m_pFTlibrary);
    }
    JCFreeTypeFontRender::~JCFreeTypeFontRender()
    {
        clearCustomFont();
        clearDefaultFont();
        FT_Done_FreeType(m_pFTlibrary);
        m_pFTlibrary = NULL;
    }
    void JCFreeTypeFontRender::clearCustomFont()
    {
        for (MapFTFace::iterator iter = m_vCustomMadeFT.begin(); iter != m_vCustomMadeFT.end(); iter++)
        {
            delete iter->second;
        }
        m_vCustomMadeFT.clear();
        m_pCurrentFT = NULL;
        m_pCurrentRecord = NULL;
    }
    void JCFreeTypeFontRender::clearDefaultFont()
    {
        for (int i = 0, n = m_vDefaultFT.size(); i < n; i++)
        {
            delete m_vDefaultFT[i];
        }
        m_vDefaultFT.clear();
    }
    bool JCFreeTypeFontRender::initDefaultFont(const char* sDefaultTTFs)
    {
        if (m_vDefaultFT.size() > 0)return true;
        
        if( strlen(sDefaultTTFs) > 0 )
        {
            std::vector<char*> vVector;
            splitString(vVector, (char*)sDefaultTTFs,'|');
            for (int i = 0, n = vVector.size(); i < n; i++)
            {
                FT_Face pFTFace = getFTFaceFromFile(vVector[i]);
                if ( pFTFace == NULL)
                {
                    return false;
                }
                else
                {
                    m_vDefaultFT.push_back(new FTFaceRecord(pFTFace, nullptr, m_nNextFaceId++));
                }
            }
        }
        else
        {
        #ifdef __APPLE__
            std::string sPath = getIOSFontTTFPath();
            FT_Face pFTFace = getFTFaceFromFile(sPath.c_str());
            if ( pFTFace == NULL )
            {
                sPath = writeIOSFontTTF();
                pFTFace = getFTFaceFromFile(sPath.c_str());
                if ( pFTFace == NULL )
                {
                    return false;
                }
                else
                {
                    m_vDefaultFT.push_back(new FTFaceRecord(pFTFace, nullptr, m_nNextFaceId++));
                }
            }
            else
            {
                m_vDefaultFT.push_back(new FTFaceRecord(pFTFace, nullptr, m_nNextFaceId++));
            }
        #endif
        }
#if defined(__ANDROID__) || defined(ANDROID)
        AppendAndroidArabicFallbackFonts(m_pFTlibrary, m_vDefaultFT, m_nNextFaceId);
        AppendAndroidEmojiFallbackFonts(m_pFTlibrary, m_vDefaultFT, m_nNextFaceId);
#endif
        return true;
    }
    bool JCFreeTypeFontRender::initDefaultFont(char* pBuffer, int nBuferLen)
    {
        clearDefaultFont();
        //arrayBuffer will be GC , so copy
        char* copyBuffer = new char[nBuferLen];
        memcpy(copyBuffer, pBuffer, nBuferLen);
        FT_Face pFTFace = getFTFaceFromBuffer(copyBuffer, nBuferLen);
        if (pFTFace == NULL)
        {
            delete[] copyBuffer;
            return false;
        }
        else
        {
            m_vDefaultFT.push_back(new FTFaceRecord(pFTFace, copyBuffer, m_nNextFaceId++));
        }
#if defined(__ANDROID__) || defined(ANDROID)
        AppendAndroidArabicFallbackFonts(m_pFTlibrary, m_vDefaultFT, m_nNextFaceId);
        AppendAndroidEmojiFallbackFonts(m_pFTlibrary, m_vDefaultFT, m_nNextFaceId);
#endif
        return true;
    }
    FT_Face JCFreeTypeFontRender::getFTFaceFromBuffer(char* pBuffer, int nBuferLen)
    {
        FT_Error nError = 0;
        FT_Face pFTFace = NULL;
        nError = FT_New_Memory_Face(m_pFTlibrary, (const FT_Byte*)pBuffer, nBuferLen, 0, &pFTFace);
        if (nError == FT_Err_Unknown_File_Format) 
        {
            return NULL;
        }
        else if (nError)
        {
            return NULL;
        }
        FT_Select_Charmap(pFTFace, FT_ENCODING_UNICODE);
        return pFTFace;
    }
    FT_Face JCFreeTypeFontRender::getFTFaceFromFile(const char* sFileName)
    {
        FT_Face pFTFace = NULL;
        int nError = FT_New_Face(m_pFTlibrary, sFileName, 0, &pFTFace);
        if (nError)
        {
            pFTFace = NULL;
        }
        if (pFTFace)
        {
            FT_Select_Charmap(pFTFace, FT_ENCODING_UNICODE);
        }
        return pFTFace;
    }
    bool JCFreeTypeFontRender::setFont(const char* sFontName) 
    {
        m_pCurrentFT = NULL;
        m_pCurrentRecord = NULL;
        MapFTFace::iterator iter = m_vCustomMadeFT.find(sFontName);
        if (iter != m_vCustomMadeFT.end())
        {
            m_pCurrentFT = iter->second->face;
            m_pCurrentRecord = iter->second;
            return true;
        }
        return false;
    }
	void JCFreeTypeFontRender::setItalics(float fValue)
    {
        if (m_fItalicsValue == fValue)return;
		m_fItalicsValue = fValue;
        FT_Matrix kMatrix;
        kMatrix.xx = 0x10000L;
        kMatrix.xy = (FT_Fixed)(m_fItalicsValue * 0x10000L);
        kMatrix.yx = 0;
        kMatrix.yy = 0x10000L;
        if (m_pCurrentFT)
        {
            FT_Set_Transform(m_pCurrentFT, &kMatrix, 0);
        }
        for (int i = 0, n = m_vDefaultFT.size(); i < n; i++)
        {
            FT_Set_Transform(m_vDefaultFT[i]->face, &kMatrix, 0);
        }
	}
    void JCFreeTypeFontRender::setFontSize(int nWidth, int nHeight)
    {
        int nW = nWidth << 6;
        int nH = nHeight << 6;
        if (m_nFontSizeW == nW && m_nFontSizeH == nH)
        {
            //避免两种字体，第一种设置了size  切换到第二种字体的时候，没有设置就返回了。
            if (m_pCurrentFT && !IsBitmapOnlyFace(m_pCurrentFT))
            {
                FT_Set_Char_Size(m_pCurrentFT, m_nFontSizeW, m_nFontSizeH, m_nDevDPIX, m_nDevDPIY);
            }
            return;
        }
        m_nFontSizeW = nW;
        m_nFontSizeH = nH;
        if (m_pCurrentFT && !IsBitmapOnlyFace(m_pCurrentFT))
        {
            FT_Set_Char_Size(m_pCurrentFT, m_nFontSizeW, m_nFontSizeH, m_nDevDPIX, m_nDevDPIY);
        }
        for (int i = 0, n = m_vDefaultFT.size(); i < n; i++)
        {
            if (m_vDefaultFT[i] && m_vDefaultFT[i]->face && !IsBitmapOnlyFace(m_vDefaultFT[i]->face))
            {
                FT_Set_Char_Size(m_vDefaultFT[i]->face, m_nFontSizeW, m_nFontSizeH, m_nDevDPIX, m_nDevDPIY);
            }
        }
    }
	void JCFreeTypeFontRender::getMetric( int nUnicode, int& nWidth, int& nHeight )
    {
        FT_UInt nFoundIndex = 0;
        FT_Face pFTFace = m_pCurrentFT;
        //先去看看用户设置的字体中是否存在
        if (pFTFace)
        {
            nFoundIndex = FT_Get_Char_Index(pFTFace, nUnicode);
        }
		if(nFoundIndex==0)
        {
			for( int i=0,n= m_vDefaultFT.size(); i<n; i++)
            {
                nFoundIndex = FT_Get_Char_Index(m_vDefaultFT[i]->face, nUnicode);
				if(nFoundIndex>0)
                {
                    pFTFace = m_vDefaultFT[i]->face;
					break;
				}
			}
		}
		if(nFoundIndex ==0)
        {
			LOGW("JCFreeTypeFontRender::getMetric Cannot find the specified character in all fonts:%x", nUnicode);
            nWidth = nHeight = 0;
			return;
		}
		if (IsBitmapOnlyFace(pFTFace) || pFTFace->size == NULL)
		{
			int nSize = m_nFontSizeW > 0 ? (m_nFontSizeW >> 6) : 0;
			nWidth = nSize;
			nHeight = nSize;
			return;
		}
		FT_Error kFTError = FT_Load_Glyph(pFTFace, nFoundIndex, FT_LOAD_RENDER|FT_LOAD_DEFAULT|FT_LOAD_NO_BITMAP);
		if(kFTError ==36)
        {
			LOGE("JCFreeTypeFontRender::getMetric Not set font size yet");
            nWidth = nHeight = 0;
		}
		FT_GlyphSlot pGlyph = pFTFace->glyph;
		FT_Bitmap& kBitmap = pGlyph->bitmap;
        nWidth = pGlyph->bitmap_left + kBitmap.width;
        nHeight = (pFTFace->size->metrics.ascender- pFTFace->size->metrics.descender)>>6;
	}
	void JCFreeTypeFontRender::getBitmapData(int nUnicode, unsigned char*& pBitmap, int& nWidth, int& nHeight, int& nDataW, int& nDataH, int& nDataLeft, int& nDataTop, int& nUnderlineTop, int& nUnderlineHeight)
    {
        FT_UInt nFoundIndex = 0;
        FT_Face pFTFace = m_pCurrentFT;
        if (pFTFace)
        {
            nFoundIndex = FT_Get_Char_Index(pFTFace, nUnicode);
        }
        if (nFoundIndex == 0)
        {
            for (int i = 0, n = m_vDefaultFT.size(); i < n; i++)
            {
                nFoundIndex = FT_Get_Char_Index(m_vDefaultFT[i]->face, nUnicode);
                if (nFoundIndex > 0)
                {
                    pFTFace = m_vDefaultFT[i]->face;
                    break;
                }
            }
        }
		if(nFoundIndex ==0)
        {
			LOGW("JCFreeTypeFontRender::getBitmapData Cannot find the specified character in all fonts:%x",nUnicode);
            pBitmap =NULL;
			nWidth=nHeight=nDataW=nDataH=nDataLeft=nDataTop=0;
			return;
		}
        if (IsBitmapOnlyFace(pFTFace) || pFTFace->size == NULL)
        {
            pBitmap = NULL;
            nWidth = nHeight = nDataW = nDataH = nDataLeft = nDataTop = 0;
            nUnderlineTop = 0;
            nUnderlineHeight = 0;
            return;
        }
        FT_Error kFTError = FT_Load_Glyph(pFTFace, nFoundIndex, FT_LOAD_RENDER | FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP);
        if (kFTError == 36)
        {
            LOGE("JCFreeTypeFontRender::getBitmapData Not set font size yet");
            pBitmap = NULL;
            nWidth = nHeight = nDataW = nDataH = nDataLeft = nDataTop = 0;
        }
        FT_GlyphSlot pGlyph = pFTFace->glyph;
		if( pGlyph->format != FT_GLYPH_FORMAT_BITMAP )
        {
            FT_Render_Glyph(pGlyph, FT_RENDER_MODE_NORMAL);	
		}
		FT_Bitmap& kBitmap = pGlyph->bitmap;
		nDataLeft= pGlyph->bitmap_left;
		nDataTop = (pFTFace->size->metrics.ascender>>6) - pGlyph->bitmap_top;
		nWidth = pGlyph->bitmap_left+ kBitmap.width;
		nHeight = (pFTFace->size->metrics.ascender- pFTFace->size->metrics.descender)>>6;
		nDataW = kBitmap.width;
		nDataH = kBitmap.rows;
        //pFTFace->size->metrics.ascender;
        //pFTFace->size->metrics.descender;
  
        //下划线
        nUnderlineHeight = static_cast<int16_t>(Convert26Dot6ToRoundedPixel<int32_t>(FT_MulFix(pFTFace->underline_thickness, pFTFace->size->metrics.y_scale)));
        nUnderlineHeight = nUnderlineHeight > 0 ? nUnderlineHeight : 1;
        int16_t OutUnderlinePos = static_cast<int16_t>(Convert26Dot6ToRoundedPixel<int32_t>(FT_MulFix(pFTFace->underline_position, pFTFace->size->metrics.y_scale)));
        nUnderlineTop = static_cast<int16_t>(Convert26Dot6ToRoundedPixel<int32_t>(pFTFace->size->metrics.ascender)) - OutUnderlinePos - (int)(0.5f * nUnderlineTop);

        pBitmap = new unsigned char [kBitmap.rows*kBitmap.width];
		if(kBitmap.width== kBitmap.pitch)
        {
			memcpy(pBitmap, kBitmap.buffer, kBitmap.rows*kBitmap.width);
		}
        else
        {
			for( int y=0; y<kBitmap.rows; y++)
            {
				memcpy(&pBitmap[y*kBitmap.width], &kBitmap.buffer[y*kBitmap.pitch], kBitmap.width);
			}
		}
	}
    bool JCFreeTypeFontRender::setFontFaceFromUrl(const char* sFontFamily, const char* sTTFFileName)
    {
        m_kLoadGlyphLock.lock();
        bool bRet = false;
        FT_Face pFTFace = getFTFaceFromFile(sTTFFileName);
        if (pFTFace)
        {
            MapFTFace::iterator iter = m_vCustomMadeFT.find(sFontFamily);
            if (iter!= m_vCustomMadeFT.end())
            {
                if (iter->second == m_pCurrentRecord)
                {
                    m_pCurrentFT = NULL;
                    m_pCurrentRecord = NULL;
                }
                delete iter->second;
            }
            m_vCustomMadeFT[sFontFamily] = new FTFaceRecord(pFTFace, nullptr, m_nNextFaceId++);
            bRet = true;
        }
        m_kLoadGlyphLock.unlock();
        return bRet;
    }
    bool JCFreeTypeFontRender::setFontFaceFromBuffer(const char* sFontFamily, char* pBuffer, int nBuferLen)
    {
        m_kLoadGlyphLock.lock();
        bool bRet = false;
        //arrayBuffer will be GC , so copy
        char* copyBuffer = new char[nBuferLen];
        memcpy(copyBuffer, pBuffer, nBuferLen);
        FT_Face pFTFace = getFTFaceFromBuffer(copyBuffer, nBuferLen);
        if (pFTFace)
        {
            MapFTFace::iterator iter = m_vCustomMadeFT.find(sFontFamily);
            if (iter != m_vCustomMadeFT.end())
            {
                if (iter->second == m_pCurrentRecord)
                {
                    m_pCurrentFT = NULL;
                    m_pCurrentRecord = NULL;
                }
                delete iter->second;
            }
            m_vCustomMadeFT[sFontFamily] = new FTFaceRecord(pFTFace, copyBuffer, m_nNextFaceId++);
            bRet = true;
        }
        m_kLoadGlyphLock.unlock();
        return bRet;
    }
    bool JCFreeTypeFontRender::removeFont(const char* sFontFamily)
    {
        m_kLoadGlyphLock.lock();
        bool bRet = false;
        MapFTFace::iterator iter = m_vCustomMadeFT.find(sFontFamily);
        if( iter != m_vCustomMadeFT.end() )
        {
            if (iter->second == m_pCurrentRecord)
            {
                m_pCurrentFT = NULL;
                m_pCurrentRecord = NULL;
            }
            delete iter->second;
            iter = m_vCustomMadeFT.erase(iter);
            bRet = true;
        }
        m_kLoadGlyphLock.unlock();
        return bRet;
    }
    void JCFreeTypeFontRender::setIOSFTInterface(JCIOSFTInterface* pIOSFTInterface)
    {
        m_pIOSFTInterface = pIOSFTInterface;
    }
    void JCFreeTypeFontRender::measureText( char* p_sWord, JCFontInfo* p_pFontInfo, int& p_nW, int& p_nH)
    {
        if (!p_sWord)
        {
            p_nW = p_nH = 0;
            return;
        }
        int pA = 0;
        unsigned short ucStr[10];
        int nResultLen = UTF8StrToUnicodeStr((unsigned char*)p_sWord, ucStr, 8);
        if (nResultLen > 1)
        {
            measureTexts(p_sWord, p_pFontInfo, p_nW, p_nH);
            return;
        }
        if (nResultLen)
        {
            int nWord = ucStr[0];
            m_kLoadGlyphLock.lock();
            setFont(p_pFontInfo->m_sFamily);
            setFontSize(p_pFontInfo->m_nFontSize, 0);
            getMetric(nWord, p_nW, p_nH);

            int nBorderSize = p_pFontInfo->m_nBorderSize > TEXT_SIZE_ALLOWANCE / 2 ? TEXT_SIZE_ALLOWANCE / 2 : p_pFontInfo->m_nBorderSize;
            if (nBorderSize < 0) nBorderSize = 0;
            p_nW += nBorderSize * 2;
            p_nH += nBorderSize * 2;

            m_kLoadGlyphLock.unlock();
        }
        else
        {
            p_nW = 0;
            p_nH = 0;
        }
    }
    void JCFreeTypeFontRender::measureTexts(char* p_sWord, JCFontInfo* p_pFontInfo, int& p_nW, int& p_nH)
    {
        if (!p_sWord)
        {
            p_nW = p_nH = 0;
            return;
        }
        int pA = 0;
        int nWord;
        int wordlen = strlen(p_sWord);
        m_kLoadGlyphLock.lock();
        setFont(p_pFontInfo->m_sFamily);
        setFontSize(p_pFontInfo->m_nFontSize, 0);
        int maxHeight = 0;
        int width = 0;
        while (true)
        {
            int ulen = UTF8ToUnicode((unsigned char*)p_sWord, &nWord);
            if (ulen <= 0) break;
            wordlen -= ulen;
            getMetric(nWord, p_nW, p_nH);
            pA += p_nW;
            width += p_nW;
            if (p_nH > maxHeight) maxHeight = p_nH;
            if (wordlen <= 0)
                break;
            p_sWord += ulen;
        }
        int nBorderSize = p_pFontInfo->m_nBorderSize > TEXT_SIZE_ALLOWANCE / 2 ? TEXT_SIZE_ALLOWANCE / 2 : p_pFontInfo->m_nBorderSize;
        if (nBorderSize < 0) nBorderSize = 0;
        p_nW = width + nBorderSize * 2;
        p_nH = maxHeight + nBorderSize * 2;
        m_kLoadGlyphLock.unlock();
    }

    bool JCFreeTypeFontRender::getTextBitmapData(char* str, BitmapData* bitmapData, int nColor, JCFontInfo* fontInfo, float scaleX, float scaleY)
    {
        unsigned char firstv = str[0];
        if (firstv == '\r' || firstv == '\n')
        {
            bitmapData->m_nWidth = bitmapData->m_nHeight = 0;
            return true;
        }
        int nInBuffLen = bitmapData->m_nWidth*bitmapData->m_nHeight;
        int nTextWidth = 0;
        int nTextHeight = 0;
        int dataw = 0, datah = 0;
        int datal = 0, datat = 0;
        unsigned char* pBmp = NULL;
        unsigned short ucStr[10];
        int nUnderlineTop = 0;
        int nUnderlineHeight = 0;
        int nResultLen = UTF8StrToUnicodeStr((unsigned char*)str, ucStr, 8);
        if (nResultLen)
        {
            int nWord = ucStr[0];
            m_kLoadGlyphLock.lock();
            setFont(fontInfo->m_sFamily);
            setFontSize(ceilf(fontInfo->m_nFontSize * scaleX), ceilf(fontInfo->m_nFontSize * scaleY));
            getBitmapData(nWord, pBmp, nTextWidth, nTextHeight, dataw, datah, datal, datat, nUnderlineTop, nUnderlineHeight);
            m_kLoadGlyphLock.unlock();
        }
        datal = datal > 0 ? datal : 0;
        datat = datat > 0 ? datat : 0;
        if (nTextWidth<dataw + datal)
        {
            nTextWidth = dataw + datal;
        }
        if (nTextHeight<datah + datat)
        {
            nTextHeight = datah + datat;
        }
        int nBorderSize = fontInfo->m_nBorderSize > TEXT_SIZE_ALLOWANCE / 2 ? TEXT_SIZE_ALLOWANCE / 2 : fontInfo->m_nBorderSize;
        if (nBorderSize < 0) nBorderSize = 0;
        nTextWidth += nBorderSize * 2;
        nTextHeight += nBorderSize * 2;
        if (nTextHeight*nTextWidth>nInBuffLen)
        {
            LOGW("JCFreeTypeFontRender::getTextBitmapData the buffersize is insufficient.");
            delete[] pBmp;
            return false;
        }
        unsigned int* pBuff = (unsigned int*)bitmapData->m_pImageData;//  new unsigned int [nTextWidth*nTextHeight];
        memset(pBuff, 0, nTextWidth*nTextHeight * 4);//TODO 为了效率这个能去掉么
        if (nBorderSize > 0)
        {
            //这里先把描边绘制好
            int nW = dataw + nBorderSize * 2;
            int nH = datah + nBorderSize * 2;
            unsigned short* pBorderBmp = m_pWordBmpBorder;
            memset(pBorderBmp, 0, nW * nH * sizeof(uint64_t));
            for (int y = 0; y < datah; y++)
            {
                for (int x = 0; x < dataw; x++)
                {
                    unsigned char bmpColor = pBmp[y*dataw + x];
                    //8个方向扩充
                    pBorderBmp[y * nW + x] += bmpColor;//左上
                    pBorderBmp[y * nW + x + nBorderSize] += bmpColor;//上
                    pBorderBmp[y * nW + x + nBorderSize * 2] += bmpColor;//右上
                    pBorderBmp[(y + nBorderSize)*nW + x] += bmpColor;//左中
                    pBorderBmp[(y + nBorderSize)*nW + x + nBorderSize * 2] += bmpColor;//右中
                    pBorderBmp[(y + nBorderSize * 2)*nW + x] += bmpColor;//左下
                    pBorderBmp[(y + nBorderSize * 2)*nW + x + nBorderSize] += bmpColor;//下
                    pBorderBmp[(y + nBorderSize * 2)*nW + x + nBorderSize * 2] += bmpColor;//右下
                }
            }
            {
                int nBB = fontInfo->m_nBorderColor & 0xff;
                int nBG = (fontInfo->m_nBorderColor >> 8) & 0xff;
                int nBR = (fontInfo->m_nBorderColor >> 16) & 0xff;
                for (int y = 0; y < nH; y++)
                {
                    for (int x = 0; x < nW; x++)
                    {
                        uint64_t bmpColor = pBorderBmp[x + y*nW];
                        bmpColor = bmpColor > 255 ? 255 : bmpColor;
                        float fAlpha = bmpColor / 255.0f;
                        int b = nBB * fAlpha;
                        int g = nBG * fAlpha;
                        int r = nBR * fAlpha;
                        pBuff[x + datal + (y + datat)*nTextWidth] = (bmpColor << 24) + (b << 16) + (g << 8) + r;
                    }
                }
            }

            //文字本身的颜色
            int nTB = nColor & 255;
            int nTG = (nColor >> 8) & 255;
            int nTR = (nColor >> 16) & 255;
            //文字描边的颜色
            int nBB = fontInfo->m_nBorderColor & 0xff;
            int nBG = (fontInfo->m_nBorderColor >> 8) & 0xff;
            int nBR = (fontInfo->m_nBorderColor >> 16) & 0xff;
            for (int y = 0; y < datah; y++)
            {
                for (int x = 0; x < dataw; x++)
                {
                    int alpha = (int)(pBmp[x + y*dataw]);
                    float fAlpha = alpha / 255.0f;
                    int nPos = (y + datat + nBorderSize) * nTextWidth + x + nBorderSize + datal;
                    if (alpha > 0)
                    {
                        int r = (int)(nTR * fAlpha + nBR * (1 - fAlpha));
                        int g = (int)(nTG * fAlpha + nBG * (1 - fAlpha));
                        int b = (int)(nTB * fAlpha + nBB * (1 - fAlpha));
                        pBuff[nPos] = (255 << 24) + (b << 16) + (g << 8) + r;
                    }
                }
            }
            //下划线
            if (fontInfo->m_nDecorationLine == 1)
            {
                int nLineColor = fontInfo->m_nDecorationColor;
                unsigned char* pLineColor = (unsigned char*)&nLineColor;
                std::swap(pLineColor[0], pLineColor[2]);
                int nLineTop = nUnderlineTop + nBorderSize*2;
                for (int y = 0; y < nUnderlineHeight; y++) {
                    for (int x = 0; x < nTextWidth; x++) {
                        pBuff[x + (y + nLineTop)*nTextWidth] = *(int*)(pLineColor);
                    }
                }
                if (nLineTop + nUnderlineHeight > nTextHeight)
                {
                    nTextHeight = nUnderlineTop + nUnderlineHeight;
                }
            }
        }
        else
        {
            int nTB = nColor & 255;
            int nTG = (nColor >> 8) & 255;
            int nTR = (nColor >> 16) & 255;
            for (int y = 0; y < datah; y++) {
                for (int x = 0; x < dataw; x++) {
                    unsigned char a = pBmp[x + y*dataw];
                    float fAlpha = a / 255.0f;
                    int b = nTB * fAlpha;
                    int g = nTG * fAlpha;
                    int r = nTR * fAlpha;
                    pBuff[x + datal + (y + datat)*nTextWidth] = (a << 24) + (b << 16) + (g << 8) + r;
                }
            }
            //下划线
            if (fontInfo->m_nDecorationLine == 1)
            {
                int nLineColor = fontInfo->m_nDecorationColor;
                unsigned char* pLineColor = (unsigned char*)&nLineColor;
                std::swap(pLineColor[0], pLineColor[2]);
                for (int y = 0; y < nUnderlineHeight; y++) {
                    for (int x = 0; x < nTextWidth; x++) {
                        pBuff[x + (y + nUnderlineTop)*nTextWidth] = *(int*)(pLineColor);
                    }
                }
                if (nUnderlineTop + nUnderlineHeight > nTextHeight)
                {
                    nTextHeight = nUnderlineTop + nUnderlineHeight;
                }
            }
        }
        bitmapData->m_nWidth = nTextWidth;
        bitmapData->m_nHeight = nTextHeight;
        bitmapData->m_bPremultiplyAlpha = true;//防止多次预乘
        delete[] pBmp;
        pBmp = NULL;
        return true;
    }
    namespace
    {
        unsigned int ShapeCharToGlyph(void* pUserData, unsigned int codepoint)
        {
            FT_Face pFTFace = (FT_Face)pUserData;
            if (!pFTFace) return 0;
            return (unsigned int)FT_Get_Char_Index(pFTFace, (FT_ULong)codepoint);
        }
        void* ShapeCreateHbFont(void* pUserData)
        {
            FT_Face pFTFace = (FT_Face)pUserData;
            if (!pFTFace) return NULL;
            int nUpem = 0, nAscender = 0, nDescender = 0, nUnderlinePos = 0, nUnderlineThick = 0;
            GetShapeFaceMetrics(pFTFace, nUpem, nAscender, nDescender, nUnderlinePos, nUnderlineThick);
            hb_face_t* pHbFace = hb_ft_face_create_referenced(pFTFace);
            if (!pHbFace) return NULL;
            if (nUpem > 0) hb_face_set_upem(pHbFace, (unsigned int)nUpem);
            unsigned int nHbUpem = hb_face_get_upem(pHbFace);
            hb_font_t* pHbFont = hb_font_create(pHbFace);
            hb_face_destroy(pHbFace);
            if (!pHbFont) return NULL;
            hb_ot_font_set_funcs(pHbFont);
            if (nHbUpem > 0) hb_font_set_scale(pHbFont, (int)nHbUpem, (int)nHbUpem);
            return pHbFont;
        }
        void ShapeDestroyHbFont(void* pHbFont)
        {
            if (pHbFont) hb_font_destroy((hb_font_t*)pHbFont);
        }
        int GetClampedBorderSize(const JCFontInfo* pFontInfo)
        {
            if (!pFontInfo) return 0;
            int nBorderSize = pFontInfo->m_nBorderSize > TEXT_SIZE_ALLOWANCE / 2 ? TEXT_SIZE_ALLOWANCE / 2 : pFontInfo->m_nBorderSize;
            return nBorderSize > 0 ? nBorderSize : 0;
        }
        bool LoadBitmapOnlyGlyphBitmap(FT_Face pFTFace, unsigned int nGlyphIndex, BitmapData* bitmapData, int nColor, int nBorderColor, int nBorderSize, int nSizeW, int nSizeH, unsigned short* pBorderBmp, JCFreeTypeFontRender::JCGlyphBitmapInfo* pOutInfo)
        {
            if (!pFTFace || !bitmapData || !bitmapData->m_pImageData || pFTFace->num_fixed_sizes <= 0 || !pFTFace->available_sizes) return false;
            int nStrikeIdx = 0;
            int nBestDiff = 0x7fffffff;
            for (int i = 0; i < pFTFace->num_fixed_sizes; i++)
            {
                const FT_Bitmap_Size& kSize = pFTFace->available_sizes[i];
                int nPpem = kSize.y_ppem > 0 ? (int)(kSize.y_ppem >> 6) : (int)kSize.height;
                if (nPpem <= 0) nPpem = 1;
                int nDiff = nPpem > nSizeH ? nPpem - nSizeH : nSizeH - nPpem;
                if (nDiff < nBestDiff)
                {
                    nBestDiff = nDiff;
                    nStrikeIdx = i;
                }
            }
            if (FT_Select_Size(pFTFace, nStrikeIdx) != 0) return false;
            FT_Error kFTError = FT_Load_Glyph(pFTFace, (FT_UInt)nGlyphIndex, FT_LOAD_RENDER | FT_LOAD_DEFAULT | FT_LOAD_COLOR);
            if (kFTError != 0)
            {
                kFTError = FT_Load_Glyph(pFTFace, (FT_UInt)nGlyphIndex, FT_LOAD_RENDER | FT_LOAD_DEFAULT);
            }
            if (kFTError != 0) return false;
            FT_GlyphSlot pGlyph = pFTFace->glyph;
            if (!pGlyph) return false;
            if (pGlyph->format != FT_GLYPH_FORMAT_BITMAP)
            {
                if (FT_Render_Glyph(pGlyph, FT_RENDER_MODE_NORMAL) != 0) return false;
            }
            FT_Bitmap& kBitmap = pGlyph->bitmap;
            int nSrcW = (int)kBitmap.width;
            int nSrcH = (int)kBitmap.rows;
            if (nSrcW <= 0 || nSrcH <= 0)
            {
                bitmapData->m_nWidth = 0;
                bitmapData->m_nHeight = 0;
                return true;
            }
            if (kBitmap.pixel_mode != FT_PIXEL_MODE_BGRA && kBitmap.pixel_mode != FT_PIXEL_MODE_GRAY)
            {
                LOGW("JCFreeTypeFontRender::LoadBitmapOnlyGlyphBitmap unsupported pixel mode:%d", (int)kBitmap.pixel_mode);
                return false;
            }
            const FT_Bitmap_Size& kStrike = pFTFace->available_sizes[nStrikeIdx];
            float fStrikeW = kStrike.x_ppem > 0 ? (float)kStrike.x_ppem / 64.0f : (kStrike.width > 0 ? (float)kStrike.width : (float)nSizeW);
            float fStrikeH = kStrike.y_ppem > 0 ? (float)kStrike.y_ppem / 64.0f : (kStrike.height > 0 ? (float)kStrike.height : (float)nSizeH);
            if (fStrikeW <= 0.0f) fStrikeW = (float)nSizeW;
            if (fStrikeH <= 0.0f) fStrikeH = (float)nSizeH;
            float fScaleX = (float)nSizeW / fStrikeW;
            float fScaleY = (float)nSizeH / fStrikeH;
            int nDstW = (int)floorf((float)nSrcW * fScaleX + 0.5f);
            int nDstH = (int)floorf((float)nSrcH * fScaleY + 0.5f);
            if (nDstW < 1) nDstW = 1;
            if (nDstH < 1) nDstH = 1;
            int nTB = nColor & 0xff;
            int nTG = (nColor >> 8) & 0xff;
            int nTR = (nColor >> 16) & 0xff;
            std::vector<unsigned int> vSrc((size_t)nSrcW * nSrcH);
            for (int y = 0; y < nSrcH; y++)
            {
                const unsigned char* pRow = (const unsigned char*)kBitmap.buffer + (int)y * kBitmap.pitch;
                for (int x = 0; x < nSrcW; x++)
                {
                    unsigned int nPixel = 0;
                    if (kBitmap.pixel_mode == FT_PIXEL_MODE_BGRA)
                    {
                        const unsigned char* p = pRow + x * 4;
                        nPixel = ((unsigned int)p[3] << 24) | ((unsigned int)p[0] << 16) | ((unsigned int)p[1] << 8) | (unsigned int)p[2];
                    }
                    else
                    {
                        unsigned int a = pRow[x];
                        if (a > 0)
                        {
                            unsigned int r = (unsigned int)((nTR * a + 127) / 255);
                            unsigned int g = (unsigned int)((nTG * a + 127) / 255);
                            unsigned int b = (unsigned int)((nTB * a + 127) / 255);
                            nPixel = (a << 24) | (b << 16) | (g << 8) | r;
                        }
                    }
                    vSrc[(size_t)y * nSrcW + x] = nPixel;
                }
            }
            std::vector<unsigned int> vDst((size_t)nDstW * nDstH);
            if (nDstW == nSrcW && nDstH == nSrcH)
            {
                vDst = vSrc;
            }
            else
            {
                float fInvScaleX = fStrikeW / (float)nSizeW;
                float fInvScaleY = fStrikeH / (float)nSizeH;
                float fMaxX = (float)(nSrcW - 1);
                float fMaxY = (float)(nSrcH - 1);
                for (int y = 0; y < nDstH; y++)
                {
                    float fy = ((float)y + 0.5f) * fInvScaleY - 0.5f;
                    if (fy < 0.0f) fy = 0.0f;
                    if (fy > fMaxY) fy = fMaxY;
                    int y0 = (int)floorf(fy);
                    int y1 = y0 + 1 < nSrcH ? y0 + 1 : nSrcH - 1;
                    float wy = fy - (float)y0;
                    for (int x = 0; x < nDstW; x++)
                    {
                        float fx = ((float)x + 0.5f) * fInvScaleX - 0.5f;
                        if (fx < 0.0f) fx = 0.0f;
                        if (fx > fMaxX) fx = fMaxX;
                        int x0 = (int)floorf(fx);
                        int x1 = x0 + 1 < nSrcW ? x0 + 1 : nSrcW - 1;
                        float wx = fx - (float)x0;
                        unsigned int p00 = vSrc[(size_t)y0 * nSrcW + x0];
                        unsigned int p10 = vSrc[(size_t)y0 * nSrcW + x1];
                        unsigned int p01 = vSrc[(size_t)y1 * nSrcW + x0];
                        unsigned int p11 = vSrc[(size_t)y1 * nSrcW + x1];
                        float w00 = (1.0f - wx) * (1.0f - wy);
                        float w10 = wx * (1.0f - wy);
                        float w01 = (1.0f - wx) * wy;
                        float w11 = wx * wy;
                        int nA = (int)(w00 * (p00 >> 24) + w10 * (p10 >> 24) + w01 * (p01 >> 24) + w11 * (p11 >> 24) + 0.5f);
                        int nR = (int)(w00 * (p00 & 0xff) + w10 * (p10 & 0xff) + w01 * (p01 & 0xff) + w11 * (p11 & 0xff) + 0.5f);
                        int nG = (int)(w00 * ((p00 >> 8) & 0xff) + w10 * ((p10 >> 8) & 0xff) + w01 * ((p01 >> 8) & 0xff) + w11 * ((p11 >> 8) & 0xff) + 0.5f);
                        int nB = (int)(w00 * ((p00 >> 16) & 0xff) + w10 * ((p10 >> 16) & 0xff) + w01 * ((p01 >> 16) & 0xff) + w11 * ((p11 >> 16) & 0xff) + 0.5f);
                        if (nA > 255) nA = 255;
                        if (nR > 255) nR = 255;
                        if (nG > 255) nG = 255;
                        if (nB > 255) nB = 255;
                        if (nR > nA) nR = nA;
                        if (nG > nA) nG = nA;
                        if (nB > nA) nB = nA;
                        vDst[(size_t)y * nDstW + x] = ((unsigned int)nA << 24) | ((unsigned int)nB << 16) | ((unsigned int)nG << 8) | (unsigned int)nR;
                    }
                }
            }
            int nTextWidth = nDstW + nBorderSize * 2;
            int nTextHeight = nDstH + nBorderSize * 2;
            int nInBuffLen = bitmapData->m_nWidth * bitmapData->m_nHeight;
            if (nTextWidth * nTextHeight > nInBuffLen)
            {
                LOGW("JCFreeTypeFontRender::getGlyphBitmapData the buffersize is insufficient.");
                return false;
            }
            unsigned int* pBuff = (unsigned int*)bitmapData->m_pImageData;
            memset(pBuff, 0, (size_t)nTextWidth * nTextHeight * 4);
            if (nBorderSize > 0)
            {
                memset(pBorderBmp, 0, (size_t)nTextWidth * nTextHeight * sizeof(unsigned short));
                for (int y = 0; y < nDstH; y++)
                {
                    for (int x = 0; x < nDstW; x++)
                    {
                        unsigned short bmpColor = (unsigned short)(vDst[(size_t)y * nDstW + x] >> 24);
                        if (bmpColor == 0) continue;
                        pBorderBmp[y * nTextWidth + x] += bmpColor;
                        pBorderBmp[y * nTextWidth + x + nBorderSize] += bmpColor;
                        pBorderBmp[y * nTextWidth + x + nBorderSize * 2] += bmpColor;
                        pBorderBmp[(y + nBorderSize) * nTextWidth + x] += bmpColor;
                        pBorderBmp[(y + nBorderSize) * nTextWidth + x + nBorderSize * 2] += bmpColor;
                        pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x] += bmpColor;
                        pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x + nBorderSize] += bmpColor;
                        pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x + nBorderSize * 2] += bmpColor;
                    }
                }
                int nBB = nBorderColor & 0xff;
                int nBG = (nBorderColor >> 8) & 0xff;
                int nBR = (nBorderColor >> 16) & 0xff;
                for (int y = 0; y < nTextHeight; y++)
                {
                    for (int x = 0; x < nTextWidth; x++)
                    {
                        unsigned int bmpColor = pBorderBmp[x + y * nTextWidth];
                        if (bmpColor > 255) bmpColor = 255;
                        if (bmpColor == 0) continue;
                        unsigned int b = (unsigned int)(nBB * bmpColor / 255);
                        unsigned int g = (unsigned int)(nBG * bmpColor / 255);
                        unsigned int r = (unsigned int)(nBR * bmpColor / 255);
                        pBuff[x + y * nTextWidth] = (bmpColor << 24) | (b << 16) | (g << 8) | r;
                    }
                }
                for (int y = 0; y < nDstH; y++)
                {
                    for (int x = 0; x < nDstW; x++)
                    {
                        unsigned int src = vDst[(size_t)y * nDstW + x];
                        unsigned int sa = src >> 24;
                        if (sa == 0) continue;
                        int nPos = (x + nBorderSize) + (y + nBorderSize) * nTextWidth;
                        if (sa == 255)
                        {
                            pBuff[nPos] = src;
                            continue;
                        }
                        unsigned int dst = pBuff[nPos];
                        unsigned int da = dst >> 24;
                        unsigned int inv = 255 - sa;
                        unsigned int outA = sa + (da * inv) / 255;
                        unsigned int outR = (src & 0xff) + ((dst & 0xff) * inv) / 255;
                        unsigned int outG = ((src >> 8) & 0xff) + (((dst >> 8) & 0xff) * inv) / 255;
                        unsigned int outB = ((src >> 16) & 0xff) + (((dst >> 16) & 0xff) * inv) / 255;
                        if (outA > 255) outA = 255;
                        if (outR > 255) outR = 255;
                        if (outG > 255) outG = 255;
                        if (outB > 255) outB = 255;
                        pBuff[nPos] = (outA << 24) | (outB << 16) | (outG << 8) | outR;
                    }
                }
            }
            else
            {
                memcpy(pBuff, &vDst[0], (size_t)nDstW * nDstH * 4);
            }
            bitmapData->m_nWidth = nTextWidth;
            bitmapData->m_nHeight = nTextHeight;
            bitmapData->m_bPremultiplyAlpha = true;
            if (pOutInfo)
            {
                pOutInfo->width = nTextWidth;
                pOutInfo->height = nTextHeight;
                pOutInfo->bitmapLeft = (float)pGlyph->bitmap_left * fScaleX - (float)nBorderSize;
                pOutInfo->bitmapTop = (float)pGlyph->bitmap_top * fScaleY + (float)nBorderSize;
            }
            return true;
        }
    }
    JCFreeTypeFontRender::FTFaceRecord* JCFreeTypeFontRender::findFaceRecordById(int nFaceId)
    {
        if (m_pCurrentRecord && m_pCurrentRecord->nFaceId == nFaceId) return m_pCurrentRecord;
        for (int i = 0, n = (int)m_vDefaultFT.size(); i < n; i++)
        {
            if (m_vDefaultFT[i] && m_vDefaultFT[i]->nFaceId == nFaceId) return m_vDefaultFT[i];
        }
        for (MapFTFace::iterator iter = m_vCustomMadeFT.begin(); iter != m_vCustomMadeFT.end(); iter++)
        {
            if (iter->second && iter->second->nFaceId == nFaceId) return iter->second;
        }
        return NULL;
    }
    void JCFreeTypeFontRender::addShapeFace(FTFaceRecord* pRecord, std::vector<JCTextShapeFace>& vFaces)
    {
        if (!pRecord || !pRecord->face) return;
        FT_Face pFTFace = pRecord->face;
        int nUpem = 0, nAscender = 0, nDescender = 0, nUnderlinePos = 0, nUnderlineThick = 0;
        GetShapeFaceMetrics(pFTFace, nUpem, nAscender, nDescender, nUnderlinePos, nUnderlineThick);
        if (nUpem <= 0) return;
        JCTextShapeFace kFace;
        kFace.userData = pFTFace;
        kFace.faceId = pRecord->nFaceId;
        kFace.upem = nUpem;
        kFace.ascender = nAscender;
        kFace.descender = nDescender;
        kFace.underlinePosition = nUnderlinePos;
        kFace.underlineThickness = nUnderlineThick;
        kFace.bColorFace = FT_HAS_COLOR(pFTFace) != 0;
        kFace.charToGlyph = &ShapeCharToGlyph;
        kFace.createHbFont = &ShapeCreateHbFont;
        kFace.destroyHbFont = &ShapeDestroyHbFont;
        vFaces.push_back(kFace);
    }
    void JCFreeTypeFontRender::collectShapeFaces(std::vector<JCTextShapeFace>& vFaces)
    {
        vFaces.clear();
        if (m_pCurrentRecord)
        {
            addShapeFace(m_pCurrentRecord, vFaces);
        }
        for (int i = 0, n = (int)m_vDefaultFT.size(); i < n; i++)
        {
            if (m_pCurrentRecord && m_vDefaultFT[i] == m_pCurrentRecord) continue;
            addShapeFace(m_vDefaultFT[i], vFaces);
        }
    }
    bool JCFreeTypeFontRender::shapeText(const char* sText, JCFontInfo* pFontInfo, JCTextShapeResult& kResult)
    {
        if (!sText || !pFontInfo) return false;
        std::string sBuffer(sText);
        if (sBuffer.empty()) return false;
        std::vector<unsigned int> vCodepoints;
        JCTextShaper::DecodeUtf8(sBuffer.c_str(), (int)sBuffer.length(), vCodepoints);
        if (vCodepoints.empty()) return false;
        if (!JCTextShaper::NeedsComplexLayout(vCodepoints)) return false;
        float fFontSize = pFontInfo->m_nFontSize > 0 ? (float)pFontInfo->m_nFontSize : 12.0f;
        m_kLoadGlyphLock.lock();
        setFont(pFontInfo->m_sFamily);
        std::vector<JCTextShapeFace> vFaces;
        collectShapeFaces(vFaces);
        bool bRet = JCTextShaper::Shape(vCodepoints, vFaces, fFontSize, kResult);
        m_kLoadGlyphLock.unlock();
        return bRet;
    }
    bool JCFreeTypeFontRender::measureShapedText(const char* sText, JCFontInfo* pFontInfo, int& nWidth, int& nHeight)
    {
        JCTextShapeResult kResult;
        if (!shapeText(sText, pFontInfo, kResult)) return false;
        int nBorderSize = GetClampedBorderSize(pFontInfo);
        nWidth = (int)roundf(kResult.width) + nBorderSize * 2;
        nHeight = (int)roundf(kResult.lineHeight) + nBorderSize * 2;
        return true;
    }
    bool JCFreeTypeFontRender::getGlyphBitmapData(int nFaceId, unsigned int nGlyphIndex, BitmapData* bitmapData, int nColor, JCFontInfo* pFontInfo, float scaleX, float scaleY, JCGlyphBitmapInfo* pOutInfo)
    {
        if (pOutInfo) { *pOutInfo = JCGlyphBitmapInfo(); }
        if (!bitmapData || !bitmapData->m_pImageData || !pFontInfo) return false;
        if (nGlyphIndex == 0) return false;
        if (scaleX <= 0) scaleX = 1.0f;
        if (scaleY <= 0) scaleY = 1.0f;
        bool bRet = false;
        m_kLoadGlyphLock.lock();
        FTFaceRecord* pRecord = findFaceRecordById(nFaceId);
        if (pRecord && pRecord->face)
        {
            FT_Face pFTFace = pRecord->face;
            int nSizeW = (int)ceilf((float)pFontInfo->m_nFontSize * scaleX);
            int nSizeH = (int)ceilf((float)pFontInfo->m_nFontSize * scaleY);
            if (nSizeW <= 0) nSizeW = 1;
            if (nSizeH <= 0) nSizeH = 1;
            if (IsBitmapOnlyFace(pFTFace))
            {
                m_nFontSizeW = -1;
                m_nFontSizeH = -1;
                bRet = LoadBitmapOnlyGlyphBitmap(pFTFace, nGlyphIndex, bitmapData, nColor, pFontInfo->m_nBorderColor, GetClampedBorderSize(pFontInfo), nSizeW, nSizeH, m_pWordBmpBorder, pOutInfo);
                m_kLoadGlyphLock.unlock();
                return bRet;
            }
            //这里直接修改face的size，所以让setFontSize的缓存失效
            m_nFontSizeW = -1;
            m_nFontSizeH = -1;
            FT_Set_Char_Size(pFTFace, nSizeW << 6, nSizeH << 6, m_nDevDPIX, m_nDevDPIY);
            FT_Error kFTError = FT_Load_Glyph(pFTFace, (FT_UInt)nGlyphIndex, FT_LOAD_RENDER | FT_LOAD_DEFAULT | FT_LOAD_NO_BITMAP);
            if (kFTError == 0)
            {
                FT_GlyphSlot pGlyph = pFTFace->glyph;
                if (pGlyph->format != FT_GLYPH_FORMAT_BITMAP)
                {
                    FT_Render_Glyph(pGlyph, FT_RENDER_MODE_NORMAL);
                }
                FT_Bitmap& kBitmap = pGlyph->bitmap;
                int dataw = (int)kBitmap.width;
                int datah = (int)kBitmap.rows;
                int nBorderSize = GetClampedBorderSize(pFontInfo);
                if (dataw <= 0 || datah <= 0)
                {
                    //空字形，例如空格
                    bitmapData->m_nWidth = 0;
                    bitmapData->m_nHeight = 0;
                    bRet = true;
                }
                else
                {
                    int nTextWidth = dataw + nBorderSize * 2;
                    int nTextHeight = datah + nBorderSize * 2;
                    int nInBuffLen = bitmapData->m_nWidth * bitmapData->m_nHeight;
                    if (nTextWidth * nTextHeight > nInBuffLen)
                    {
                        LOGW("JCFreeTypeFontRender::getGlyphBitmapData the buffersize is insufficient.");
                    }
                    else
                    {
                        unsigned char* pBmp = new unsigned char[dataw * datah];
                        if (kBitmap.pitch == dataw)
                        {
                            memcpy(pBmp, kBitmap.buffer, dataw * datah);
                        }
                        else
                        {
                            for (int y = 0; y < datah; y++)
                            {
                                memcpy(&pBmp[y * dataw], &kBitmap.buffer[y * kBitmap.pitch], dataw);
                            }
                        }
                        unsigned int* pBuff = (unsigned int*)bitmapData->m_pImageData;
                        memset(pBuff, 0, (size_t)nTextWidth * nTextHeight * 4);
                        if (nBorderSize > 0)
                        {
                            //先把描边绘制好
                            unsigned short* pBorderBmp = m_pWordBmpBorder;
                            memset(pBorderBmp, 0, (size_t)nTextWidth * nTextHeight * sizeof(unsigned short));
                            for (int y = 0; y < datah; y++)
                            {
                                for (int x = 0; x < dataw; x++)
                                {
                                    unsigned char bmpColor = pBmp[y * dataw + x];
                                    pBorderBmp[y * nTextWidth + x] += bmpColor;
                                    pBorderBmp[y * nTextWidth + x + nBorderSize] += bmpColor;
                                    pBorderBmp[y * nTextWidth + x + nBorderSize * 2] += bmpColor;
                                    pBorderBmp[(y + nBorderSize) * nTextWidth + x] += bmpColor;
                                    pBorderBmp[(y + nBorderSize) * nTextWidth + x + nBorderSize * 2] += bmpColor;
                                    pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x] += bmpColor;
                                    pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x + nBorderSize] += bmpColor;
                                    pBorderBmp[(y + nBorderSize * 2) * nTextWidth + x + nBorderSize * 2] += bmpColor;
                                }
                            }
                            int nBB = pFontInfo->m_nBorderColor & 0xff;
                            int nBG = (pFontInfo->m_nBorderColor >> 8) & 0xff;
                            int nBR = (pFontInfo->m_nBorderColor >> 16) & 0xff;
                            for (int y = 0; y < nTextHeight; y++)
                            {
                                for (int x = 0; x < nTextWidth; x++)
                                {
                                    uint64_t bmpColor = pBorderBmp[x + y * nTextWidth];
                                    bmpColor = bmpColor > 255 ? 255 : bmpColor;
                                    float fAlpha = (float)bmpColor / 255.0f;
                                    int b = (int)(nBB * fAlpha);
                                    int g = (int)(nBG * fAlpha);
                                    int r = (int)(nBR * fAlpha);
                                    pBuff[x + y * nTextWidth] = (unsigned int)((bmpColor << 24) + (b << 16) + (g << 8) + r);
                                }
                            }
                            //文字本身的颜色
                            int nTB = nColor & 255;
                            int nTG = (nColor >> 8) & 255;
                            int nTR = (nColor >> 16) & 255;
                            for (int y = 0; y < datah; y++)
                            {
                                for (int x = 0; x < dataw; x++)
                                {
                                    int alpha = (int)pBmp[x + y * dataw];
                                    if (alpha > 0)
                                    {
                                        float fAlpha = alpha / 255.0f;
                                        int r = (int)(nTR * fAlpha + nBR * (1 - fAlpha));
                                        int g = (int)(nTG * fAlpha + nBG * (1 - fAlpha));
                                        int b = (int)(nTB * fAlpha + nBB * (1 - fAlpha));
                                        int nPos = (y + nBorderSize) * nTextWidth + x + nBorderSize;
                                        pBuff[nPos] = (unsigned int)((255 << 24) + (b << 16) + (g << 8) + r);
                                    }
                                }
                            }
                        }
                        else
                        {
                            int nTB = nColor & 255;
                            int nTG = (nColor >> 8) & 255;
                            int nTR = (nColor >> 16) & 255;
                            for (int y = 0; y < datah; y++)
                            {
                                for (int x = 0; x < dataw; x++)
                                {
                                    unsigned char a = pBmp[x + y * dataw];
                                    float fAlpha = a / 255.0f;
                                    int b = (int)(nTB * fAlpha);
                                    int g = (int)(nTG * fAlpha);
                                    int r = (int)(nTR * fAlpha);
                                    pBuff[x + y * nTextWidth] = (unsigned int)((a << 24) + (b << 16) + (g << 8) + r);
                                }
                            }
                        }
                        delete[] pBmp;
                        bitmapData->m_nWidth = nTextWidth;
                        bitmapData->m_nHeight = nTextHeight;
                        bitmapData->m_bPremultiplyAlpha = true;
                        if (pOutInfo)
                        {
                            pOutInfo->width = nTextWidth;
                            pOutInfo->height = nTextHeight;
                            pOutInfo->bitmapLeft = (float)(pGlyph->bitmap_left - nBorderSize);
                            pOutInfo->bitmapTop = (float)(pGlyph->bitmap_top + nBorderSize);
                        }
                        bRet = true;
                    }
                }
            }
        }
        m_kLoadGlyphLock.unlock();
        return bRet;
    }
    bool JCFreeTypeFontRender::drawTextToBitmapData(BitmapData* bitmapData, const char* sText, int nColor, JCFontInfo* pFontInfo)
    {
        if (!bitmapData || !bitmapData->m_pImageData || !sText || !pFontInfo) return false;
        JCTextShapeResult kResult;
        if (!shapeText(sText, pFontInfo, kResult)) return false;
        int nMaxSize = MAX_FONT_SIZE + TEXT_SIZE_ALLOWANCE;
        int nInBuffLen = bitmapData->m_nWidth * bitmapData->m_nHeight;
        //字形临时缓存，getGlyphBitmapData内部会用到m_pWordBuff/m_pWordBmpBorder
        std::vector<unsigned char> vGlyphBuff((size_t)nMaxSize * nMaxSize * 4);
        BitmapData kGlyphBmp;
        kGlyphBmp.m_nBpp = 32;
        kGlyphBmp.m_nWidth = nMaxSize;
        kGlyphBmp.m_nHeight = nMaxSize;
        kGlyphBmp.m_pImageData = (char*)&vGlyphBuff[0];

        struct GlyphPlacement
        {
            float fX;
            float fTop;
            int nWidth;
            int nHeight;
        };
        std::vector<GlyphPlacement> vPlacements;
        float fMinX = 0.0f;
        float fMaxX = kResult.width;
        float fAbove = kResult.ascent;
        float fBelow = kResult.descent;
        for (size_t i = 0; i < kResult.glyphs.size(); i++)
        {
            const JCTextGlyph& glyph = kResult.glyphs[i];
            if (!glyph.draw || glyph.glyphIndex == 0) continue;
            JCGlyphBitmapInfo kInfo;
            if (!getGlyphBitmapData(glyph.faceId, glyph.glyphIndex, &kGlyphBmp, nColor, pFontInfo, 1.0f, 1.0f, &kInfo))
                continue;
            if (kInfo.width <= 0 || kInfo.height <= 0) continue;
            GlyphPlacement kPlace;
            kPlace.fX = glyph.penX + glyph.xOffset + kInfo.bitmapLeft;
            kPlace.fTop = glyph.yOffset + kInfo.bitmapTop;
            kPlace.nWidth = kInfo.width;
            kPlace.nHeight = kInfo.height;
            vPlacements.push_back(kPlace);
            if (kPlace.fX < fMinX) fMinX = kPlace.fX;
            if (kPlace.fX + kPlace.nWidth > fMaxX) fMaxX = kPlace.fX + kPlace.nWidth;
            if (kPlace.fTop > fAbove) fAbove = kPlace.fTop;
            if (kPlace.nHeight - kPlace.fTop > fBelow) fBelow = kPlace.nHeight - kPlace.fTop;
        }
        int nCanvasW = (int)ceilf(fMaxX - fMinX);
        int nCanvasH = (int)ceilf(fAbove + fBelow);
        if (nCanvasW <= 0) nCanvasW = 1;
        if (nCanvasH <= 0) nCanvasH = 1;
        if (nCanvasW > nMaxSize || nCanvasH > nMaxSize || nCanvasW * nCanvasH > nInBuffLen)
        {
            LOGW("JCFreeTypeFontRender::drawTextToBitmapData the buffersize is insufficient.");
            return false;
        }
        unsigned int* pBuff = (unsigned int*)bitmapData->m_pImageData;
        memset(pBuff, 0, (size_t)nCanvasW * nCanvasH * 4);
        float fOriginX = -fMinX;
        float fOriginY = fAbove;
        int nBorderSize = GetClampedBorderSize(pFontInfo);
        int nPassCount = nBorderSize > 0 ? 2 : 1;
        for (int nPass = 0; nPass < nPassCount; nPass++)
        {
            int nInset = nPass == 0 ? 0 : nBorderSize;
            size_t nPlaceIdx = 0;
            for (size_t i = 0; i < kResult.glyphs.size(); i++)
            {
                const JCTextGlyph& glyph = kResult.glyphs[i];
                if (!glyph.draw || glyph.glyphIndex == 0) continue;
                JCGlyphBitmapInfo kInfo;
                if (!getGlyphBitmapData(glyph.faceId, glyph.glyphIndex, &kGlyphBmp, nColor, pFontInfo, 1.0f, 1.0f, &kInfo))
                    continue;
                if (kInfo.width <= 0 || kInfo.height <= 0) continue;
                if (nPlaceIdx >= vPlacements.size()) break;
                const GlyphPlacement& kPlace = vPlacements[nPlaceIdx++];
                int nX0 = nInset;
                int nY0 = nInset;
                int nX1 = kPlace.nWidth - nInset;
                int nY1 = kPlace.nHeight - nInset;
                if (nX1 <= nX0 || nY1 <= nY0) continue;
                int nDstX = (int)floorf(fOriginX + kPlace.fX + 0.5f);
                int nDstY = (int)floorf(fOriginY - kPlace.fTop + 0.5f);
                unsigned int* pSrc = (unsigned int*)kGlyphBmp.m_pImageData;
                for (int y = nY0; y < nY1; y++)
                {
                    int nY = nDstY + y;
                    if (nY < 0 || nY >= nCanvasH) continue;
                    for (int x = nX0; x < nX1; x++)
                    {
                        int nX = nDstX + x;
                        if (nX < 0 || nX >= nCanvasW) continue;
                        unsigned int src = pSrc[x + y * kPlace.nWidth];
                        unsigned int sa = src >> 24;
                        if (sa == 0) continue;
                        unsigned int dst = pBuff[nX + nY * nCanvasW];
                        unsigned int da = dst >> 24;
                        if (da == 0)
                        {
                            pBuff[nX + nY * nCanvasW] = src;
                        }
                        else
                        {
                            //src over，两者都是预乘alpha
                            unsigned int inv = 255 - sa;
                            unsigned int outA = sa + (da * inv) / 255;
                            unsigned int outR = (src & 0xff) + ((dst & 0xff) * inv) / 255;
                            unsigned int outG = ((src >> 8) & 0xff) + (((dst >> 8) & 0xff) * inv) / 255;
                            unsigned int outB = ((src >> 16) & 0xff) + (((dst >> 16) & 0xff) * inv) / 255;
                            if (outA > 255) outA = 255;
                            if (outR > 255) outR = 255;
                            if (outG > 255) outG = 255;
                            if (outB > 255) outB = 255;
                            pBuff[nX + nY * nCanvasW] = (outA << 24) | (outB << 16) | (outG << 8) | outR;
                        }
                    }
                }
            }
        }
        if (pFontInfo->m_nDecorationLine == 1)
        {
            int nLineColor = pFontInfo->m_nDecorationColor;
            if ((nLineColor & 0xFF000000) == 0) nLineColor |= 0xFF000000;
            unsigned char* pLineColor = (unsigned char*)&nLineColor;
            std::swap(pLineColor[0], pLineColor[2]);
            int nLineY = (int)floorf(fOriginY + kResult.underlineOffset + 0.5f);
            int nThick = (int)floorf(kResult.underlineThickness + 0.5f);
            if (nThick < 1) nThick = 1;
            int nLineX0 = (int)floorf(fOriginX + 0.5f);
            int nLineX1 = (int)floorf(fOriginX + kResult.width + 0.5f);
            for (int y = nLineY; y < nLineY + nThick; y++)
            {
                if (y < 0 || y >= nCanvasH) continue;
                for (int x = nLineX0; x < nLineX1; x++)
                {
                    if (x < 0 || x >= nCanvasW) continue;
                    pBuff[x + y * nCanvasW] = *(unsigned int*)pLineColor;
                }
            }
        }
        bitmapData->m_nWidth = nCanvasW;
        bitmapData->m_nHeight = nCanvasH;
        bitmapData->m_bPremultiplyAlpha = true;
        return true;
    }
    std::string JCFreeTypeFontRender::getIOSFontTTFPath()
    {
        return m_pIOSFTInterface->getIOSFontTTFPath();
    }
    std::string JCFreeTypeFontRender::writeIOSFontTTF()
    {
        return m_pIOSFTInterface->writeIOSFontTTF();
    }
}
//------------------------------------------------------------------------------


//-----------------------------END FILE--------------------------------
