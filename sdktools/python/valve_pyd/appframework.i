//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// SWIG: appframework
//
//=============================================================================


#ifndef APPFRAMEWORK_I
#define APPFRAMEWORK_I


%include "../swig_common/swig_common.i"
%valve_module( appframework, "AppFramework Wrapper" )


%{
#include "appframework/iappsystem.h"
%}

%immutable AppSystemInfo_t::m_pModuleName;
%immutable AppSystemInfo_t::m_pInterfaceName;

%include "appframework/iappsystem.h"


#endif // APPFRAMEWORK_I