//============ Copyright (c) Valve Corporation, All rights reserved. ============

// DLog( const tchar *pGroupName, int level, const tchar *pMsg, ... )

#ifdef DEBUG
#include "toolframework/ienginetool.h"
#include "toolutils/enginetools_int.h"
#define DebugLog(format, ...) Msg("COMIC %5d: [%s] "format"\n", enginetools ? enginetools->ClientTick() : 0, __FUNCTION__,  __VA_ARGS__)
#else
#define DebugLog(format, ...)
#endif


#define WantedLog(format, ...) Msg("COMIC: "format"\n",  __VA_ARGS__)