//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
//
//
//=============================================================================

#ifndef SWIG_COMMON_I
#define SWIG_COMMON_I

%{
#include "valvepython/valvepython.h"
%}

%define %valve_module( module_name, module_docstring )

%module( package="vs", docstring=module_docstring ) module_name

%feature( "autodoc", "1" );

%{
PYTHON_SUBMODULE( module_name )
%}

%enddef

%include "std_wstring.i"

#pragma SWIG nowarn=SWIGWARN_PARSE_NESTED_CLASS

%ignore *::operator=;

%warnfilter(389);

//-----------------------------------------------------------------------------
// tier0/platform.h
//
// platform.h quite complicated for swig to parse and generally unnecessary
// so certain defintions are redone here
//-----------------------------------------------------------------------------

%define abstract_class
class
%enddef

%define NO_VTABLE
%enddef

%define ALIGN8
%enddef

%define ALIGN16
%enddef

%define ALIGN32
%enddef

%define ALIGN128
%enddef

%define FMTFUNCTION( x, y )
%enddef

%define FORCEINLINE
%enddef

%define FASTCALL
%enddef


//-----------------------------------------------------------------------------
// Include basetypes so swig sees definitions for everything
//-----------------------------------------------------------------------------

%include "tier0/basetypes.h"


//-----------------------------------------------------------------------------
// Tier interfaces
//-----------------------------------------------------------------------------

%define DECLARE_TIER1_INTERFACE( _Interface, _Global )
%immutable _Global;
extern _Interface * _Global;
%enddef

%define DECLARE_TIER2_INTERFACE( _Interface, _Global )
%immutable _Global;
extern _Interface * _Global;
%enddef

%define DECLARE_TIER3_INTERFACE( _Interface, _Global )
%immutable _Global;
extern _Interface * _Global;
%enddef


#endif // SWIG_COMMON_I