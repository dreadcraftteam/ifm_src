//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


#ifndef ANIMENGINE_I
#define ANIMENGINE_I

%module animEngine
%feature( "autodoc", "1" );

%{
#include "../pyAnimEngine.h"    // Swig compiles happen in a subdirectory
%}

%include "pyAnimEngine.h"

#endif // ANIMENGINE_I
