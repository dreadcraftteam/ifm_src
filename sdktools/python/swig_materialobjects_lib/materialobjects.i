//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// SWIG top level interface file to wrap a library of DmElement's such as
// mdlobjects, movieobjects, etc..
//
// A DmElement library should be in the form of:
//
// $SRCDIR/public/<lib>/<lib>.h
// $SRCDIR/public/<lib>/<lib>.cpp
//
// Where <lib>.h is simply an include file which #include's each DmElement
// header in the lib and <lib>.cpp has USING_ELEMENT_FACTORY( <element> )
// lines for each DmElement in the lib.
//
// A Pre-Build event will process:
//
// <lib>.h --> swig_python#.#/auto_<lib>.i
//
// %include "auto_<lib>.i" is listed below to include the auto processed
// file.  swig_python#.# is already in swig's -I include path.
//
//=============================================================================


#ifndef MATERIALOBJECTS_I
#define MATERIALOBJECTS_I

%ignore FUNC_GENERATE_ALL;

%include "../swig_common/swig_common.i"
%valve_module( materialobjects, "materialobjects" )

%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"

%include "../swig_common/dme_getattr.i"

// Put any directives to handle swig issues in any <lib> include here

%include "auto_materialobjects.i"

#endif // MATERIALOBJECTS_I
