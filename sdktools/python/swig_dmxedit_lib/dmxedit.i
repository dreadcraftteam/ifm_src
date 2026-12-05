//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


#ifndef DMXEDIT_I
#define DMXEDIT_I

%include "../swig_common/swig_common.i"
%valve_module( dmxedit, "Functions for editing dmx data from python" )

%ignore CopyElements;
%ignore ElementArrayNameAccessor::operator[];

%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"
%import( package="vs", module="mathlib" ) "../valve_pyd/mathlib.i"
%import( package="vs", module="datamodel" ) "datamodel/idatamodel.h"
%import( package="vs", module="datamodel" ) "datamodel/dmelement.h"
%import( package="vs", module="datamodel" ) "datamodel/dmattribute.h"

%{
#include "valvePython/valvePython.h"
#include "dmxeditlib/dmxedit.h"
PyObject *NewSwigDmElement( CDmElement *pDmElement );
%}

%typemap(out) CDmElement * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeMesh * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeVertexDeltaData * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeSingleIndexedComponent * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeCombinationOperator * {
	$result = NewSwigDmElement( $1 );
}

%import exception.i

%exception
{
	g_pDmxEdit->ResetErrorState();
	$action
	if ( g_pDmxEdit->GetErrorState() != DMXEDIT_OK )
	{
		SWIG_exception_fail( SWIG_RuntimeError, g_pDmxEdit->GetErrorString() );
	}
}

%import( package="vs", module="movieobjects" ) "movieobjects/dmeshape.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmeoperator.h"

%include "dmxeditlib/dmxedit.h"

#endif // DMXEDIT_I