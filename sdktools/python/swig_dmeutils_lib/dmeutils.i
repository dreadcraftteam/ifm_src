//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


#ifndef DMEUTILS_I
#define DMEUTILS_I

%include "../swig_common/swig_common.i"
%valve_module( dmeutils, "Utility functions for working with datamodel elments from python" )

%ignore CopyElements;
%ignore ElementArrayNameAccessor::operator[];
%ignore CDmMeshFaceIt::operator++;

%import( package="vs", module="tier1" ) "../valve_pyd/tier1.i"
%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"
%import( package="vs", module="mathlib" ) "../valve_pyd/mathlib.i"
%import( package="vs", module="datamodel" ) "datamodel/idatamodel.h"
%import( package="vs", module="datamodel" ) "datamodel/dmelement.h"
%import( package="vs", module="datamodel" ) "datamodel/dmattribute.h"


%{
#include "valvePython/valvePython.h"
#include "movieobjects/movieobjects.h"
#include "dmeutils/dmmeshutils.h"
#include "dmeutils/dmanimutils.h"

PyObject *NewSwigDmElement( CDmElement *pDmElement );
%}

%typemap(out) CDmElement * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeTimeSelection * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeDag * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigBaseConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigPointConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigOrientConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigParentConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigAimConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}

%typemap(out) CDmeRigIKConstraintOperator * {
	$result = NewSwigDmElement( $1 );
}


%import( package="vs", module="movieobjects" ) "movieobjects/dmetransform.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmedag.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmeshape.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmemesh.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmeoperator.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmechannel.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmelog.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmerighandle.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmerigconstraintoperators.h"
%import( package="vs", module="movieobjects" ) "movieobjects/dmevertexdata.h"


%template( CUtlVectorDag ) CUtlVector< CDmeDagPtr >;

%include "dmeutils/dmmeshutils.h"
%include "dmeutils/dmanimutils.h"

%pythoncode %{

import vs

def DagList( *dags ):   
    
    dagArray = vs.dmeutils.CUtlVectorDag()
    for dag in dags:
		dagArray.AddToTail( vs.dmeutils.CDmeDagPtr( dag ) )
    
    return dagArray

%}


#endif // DMEUTILS_I