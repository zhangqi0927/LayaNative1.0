// Single translation unit build of the vendored HarfBuzz (ThirdParty/harfbuzz).

#ifndef HB_NO_MT
#define HB_NO_MT
#endif

#define HB_NO_AAT
#define HAVE_FREETYPE

#ifndef __STDC_LIMIT_MACROS
#define __STDC_LIMIT_MACROS
#endif
#ifndef __STDC_CONSTANT_MACROS
#define __STDC_CONSTANT_MACROS
#endif
#include <stdint.h>
#include "../../../../ThirdParty/harfbuzz/src/harfbuzz.cc"
