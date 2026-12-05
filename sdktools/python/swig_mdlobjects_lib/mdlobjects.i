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


#ifndef MDLOBJECTS_I
#define MDLOBJECTS_I

%include "../swig_common/swig_common.i"
%valve_module( mdlobjects, "mdlobjects" )

%ignore CopyElements;

%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"
%import( package="vs", module="datamodel" ) "datamodel/dmelement.h"
%import( package="vs", module="datamodel" ) "datamodel/dmxheader.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmeshape.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmemdl.h"
%import( package="vs", module="studio" ) "../valve_pyd/studio.i"

%{
#include "mdlobjects/mpp_utils.h"
%}

%ignore CopyElements;

%include "../swig_common/dme_getattr.i"

// Put any directives to handle swig issues in any <lib> include here

%typemap(in, numinputs=0) CUtlVector< CUtlString > *pOutList( CUtlVector< CUtlString > tmpOutList ) {
	$1 = &tmpOutList;
}

%typemap(argout) CUtlVector< CUtlString > *pOutList {
	PyObject *pyOutList = PyTuple_New( $1->Count() );
	for ( int i = 0; i < $1->Count(); ++i )
	{
		// PyTuple_SetItem steals a reference
		PyTuple_SetItem( pyOutList, i, PyString_FromString( $1->Element( i ).Get() ) );
	}
	
	if ( ( !$result ) || ( $result == Py_None ) )
	{
		$result = pyOutList;
	}
	else
	{
		if ( !PyTuple_Check( $result ) )
		{
			PyObject *pyTmp = $result;
			$result = PyTuple_New( 1 );
			PyTuple_SetItem( $result, 0, pyTmp );
		}
		PyObject *pyTmp1 = PyTuple_New( 1 );
		PyTuple_SetItem( pyTmp1, 0, pyOutList );
		PyObject *pyTmp2 = $result;
		$result = PySequence_Concat( $result, pyTmp1 );
		Py_DECREF( pyTmp2 );
		Py_DECREF( pyTmp1 );
	}
}

%ignore DmeSequenceBaseCompare;

%include "auto_mdlobjects.i"

%typemap(in, numinputs=0) CDmeChannel **ppDmePChannel( CDmeChannel *pTempPChannel ) {
	pTempPChannel = NULL;
	$1 = &pTempPChannel;
}
%typemap(in, numinputs=0) CDmeChannel **ppDmeOChannel( CDmeChannel *pTempOChannel ) {
	pTempOChannel = NULL;
	$1 = &pTempOChannel;
}

%typemap(argout) CDmeChannel **ppDmePChannel {
	PyObject *pyObj = NewSwigDmElement( *$1 );
	
	if ( !PyTuple_Check( $result ) )
	{
		if ( $result == Py_None )
		{
			Py_DECREF( $result );
			$result = PyTuple_New( 0 );
		}
		else
		{
			PyObject *pyTmp = $result;
			$result = PyTuple_New( 1 );
			PyTuple_SetItem( $result, 0, pyTmp );
		}
	}
	PyObject *pyTmp1 = PyTuple_New( 1 );
	PyTuple_SetItem( pyTmp1, 0, pyObj );
	PyObject *pyTmp2 = $result;
	$result = PySequence_Concat( pyTmp2, pyTmp1 );
	Py_DECREF( pyTmp2 );
	Py_DECREF( pyTmp1 );
}

%typemap(argout) CDmeChannel **ppDmeOChannel {
	PyObject *pyObj = NewSwigDmElement( *$1 );
	
	if ( !PyTuple_Check( $result ) )
	{
		if ( $result == Py_None )
		{
			Py_DECREF( $result );
			$result = PyTuple_New( 0 );
		}
		else
		{
			PyObject *pyTmp = $result;
			$result = PyTuple_New( 1 );
			PyTuple_SetItem( $result, 0, pyTmp );
		}
	}
	PyObject *pyTmp1 = PyTuple_New( 1 );
	PyTuple_SetItem( pyTmp1, 0, pyObj );
	PyObject *pyTmp2 = $result;
	$result = PySequence_Concat( pyTmp2, pyTmp1 );
	Py_DECREF( pyTmp2 );
	Py_DECREF( pyTmp1 );
}


%pythoncode %{
def HasAssemblyDmElementClassMethod( dmAnimCmdClass ):
	return dmAnimCmdClass.GetAssemblyDmElementTypeString() != ""

CDmeAnimCmd.HasAssemblyDmElement = classmethod( HasAssemblyDmElementClassMethod )
%}


%include "mdlobjects/mpp_utils.h"

#endif // MDLOBJECTS_I
