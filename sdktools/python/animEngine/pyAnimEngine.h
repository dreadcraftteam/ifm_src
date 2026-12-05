//======= Copyright © 1996-2008, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================

#ifndef PYANIMENGINE_H
#define PYANIMENGINE_H

#ifdef SWIG
#define SWIG_DOC( x ) %feature( "docstring" ) x
#else // SWIG
#define SWIG_DOC( x )
#endif // SWIG


// Local includes
#include "animEngine.h"


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Load( const char *pFileName );
SWIG_DOC( "Loads the Maya animation curve data exported with the example animImportExport plugin.  Returns a list of animCurve.AnimCurve's" )


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *ToPython( EtChannel *pEtChannel );
SWIG_DOC( "Converts the Maya animEngine C code data into the Python form" );


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
EtChannel *FromPython( PyObject *pPyCurve );
SWIG_DOC( "Converts the Python data into the form needed by the Maya animEngine C code" )


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
float Eval( PyObject *pPyCurve, float flTime );
SWIG_DOC( "Evaluates the given animCurve.animCurve instance at the specified time" )


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
float Derv( PyObject *pPyCurve, float flTime );
SWIG_DOC( "Evaluates the first derivative of the given animCurve.animCurve instance at the specified time" )


#endif // PYANIMENGINE_H