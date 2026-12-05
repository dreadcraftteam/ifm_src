//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =====
//
// Wrapping of stuff in tier3
//
//=============================================================================

#ifndef TIER3_I
#define TIER3_I

%include "../swig_common/swig_common.i"

%valve_module( tier3, "Tier3" )


%{
#include "tier3/mdlutils.h"
#include "../mdlutils_extend.h"
%}

%import "studio.i"


//
// mdlutils_extend.h
//


%include "mdlutils_extend.h"


//
// tier3/mdlutils.h
//


%include "tier3/mdlutils.h"


#endif // TIER3_I
