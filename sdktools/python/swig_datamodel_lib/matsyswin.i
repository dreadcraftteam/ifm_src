//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =====
//
//=============================================================================


#ifndef MATSYSWIN_I
#define MATSYSWIN_I


%include "../swig_common/swig_common.i"
%valve_module( matsyswin, "matsyswin" )

%import( package="vs", module="mathlib" ) "../valve_pyd/mathlib.i"

%{
#include "../matsyswin.h"
#include "../dmxmatsyswin.h"
%}

//-----------------------------------------------------------------------------
// matsyswin
//-----------------------------------------------------------------------------

%include "matsyswin.h"

//-----------------------------------------------------------------------------
// dmxmatsyswin
//-----------------------------------------------------------------------------

%include "dmxmatsyswin.h"


#endif // MATSYSWIN_I
