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


#ifndef MOVIEOBJECTS_I
#define MOVIEOBJECTS_I


%include "../swig_common/swig_common.i"
%valve_module( movieobjects, "movieobjects" )

%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"
%import( package="vs", module="studio" ) "../valve_pyd/studio.i"

%include "../swig_common/dme_getattr.i"

%typemap(out) CDmeLog * {
        $result = NewSwigDmElement( $1 );
}

%{
//-----------------------------------------------------------------------------
// Returns a python list of DmAttributes created from a CUtlVector< CDmAttribute * >
// This is used for typemaps or rewrites of functions which take a reference
// to a CUtlVector< ? > & as a return value.
//-----------------------------------------------------------------------------
static PyObject *DmAttributeVectorToPyList( const CUtlVector< CDmAttribute * > &dmAttributeList )
{
	PyObject *pyOperatorList = PyList_New( 0 );
	
	if ( PyList_Check( pyOperatorList ) )
	{
		for ( int i = 0; i < dmAttributeList.Count(); ++i )
		{
			PyObject *pyDmAttribute = SWIG_NewPointerObj( SWIG_as_voidptr( dmAttributeList.Element( i ) ), SWIGTYPE_p_CDmAttribute, 0 );
			PyList_Append( pyOperatorList, pyDmAttribute );
		}
	}
	else
	{
		PyErr_SetString( PyExc_TypeError, "Python CUtlVector< CDmAttribute * > -> List typemap: Can't create Python list" );
		return NULL;
	}
	
	return pyOperatorList;
}
%}



%ignore CDmeOperator::GetInputAttributes( CUtlVector< CDmAttribute * > & );
%ignore CDmeOperator::GetOutputAttributes( CUtlVector< CDmAttribute * > & );
%ignore CDmeOperator::GatherInputOperators( CUtlVector< CDmeOperator * > & );
%ignore CDmeClip::ToChildMediaTime( const DmeClipStack_t &, DmeTime_t, bool = true );
%ignore CDmeClip::ToChildMediaTime( DmeLog_TimeSelection_t &, const DmeClipStack_t & );

// Put any directives to handle swig issues in any <lib> include here

%warnfilter(389,503);

%ignore CDmeSourceDCCFile::m_RootDCCObjects;
%ignore CDmeXSIAnimationMakefile;
%ignore CDmeCombinationOperator::AddDominationRule;
%ignore LayerSelectionData_t::m_vecData;
%ignore CDmeMesh::ComputeDependentDeltaStateList;
%ignore CDmeMesh::DeltaComputation_t;	// Nested struct not currently supported
%ignore DeltaComputation_t;	// Nested struct not currently supported
%ignore CDmeSingleIndexedComponent::Add( CDmeSingleIndexedComponent const & );
%ignore CDmeSingleIndexedComponent::Union( CDmeSingleIndexedComponent const & );
%ignore CDmeSingleIndexedComponent::Subtract( CDmeSingleIndexedComponent const & );
%ignore CDmeSingleIndexedComponent::Complement( CDmeSingleIndexedComponent const & );
%ignore CDmeSingleIndexedComponent::Intersection( CDmeSingleIndexedComponent const & );
%immutable DmeMakefileType_t::m_pTypeName;
%immutable DmeMakefileType_t::m_pHumanReadableName;
%immutable DmeMakefileType_t::m_pDefaultDirectoryID;
%immutable DmeMakefileType_t::m_pFileFilter;
%immutable DmeMakefileType_t::m_pFileFilterString;
%immutable g_pChannelRecordingMgr;
%immutable g_pModelPresetGroupMgr;
%ignore	GetVertexIndexData( StandardFields_t fieldId ) const;
%ignore FindVertexIndicesFromDataIndex( StandardFields_t nFieldIndex, int nDataIndex );
%ignore GetBoundingBox( Vector &min, Vector &max ) const;
%ignore CDmeTransformControl::GetTransformControl( const CDmElement* pElement );
%ignore LayerChannelInfo_t::m_ClipStack;
%ignore TransformLogData_t;
%ignore CopyElements;


%ignore CDmeDag::GetLocalMatrix( matrix3x4_t &mat ) const;
%ignore CDmeDag::GetAbsTransform( matrix3x4_t &matAbsTransform ) const;
%ignore CDmeDag::GetAbsPosition( Vector &absPos );
%ignore CDmeDag::GetAbsOrientation( Quaternion &absOrientation );
%ignore CDmeMeshRenderInfo;
%ignore SetMeshFromSkeleton( CDmeMesh * );

// This tells SWIG to treat int * as a special case
%typemap( in ) int * {
	/* Check if is a list */
	if ( PyList_Check( $input ) )
	{
		const int nListCount = PyList_Size( $input );
		$1 = new int[ nListCount ];
		for ( int i = 0; i < nListCount; i++ )
		{
			PyObject *pPyObject = PyList_GetItem( $input, i );
			if ( PyInt_Check( pPyObject ) )
			{
				$1[ i ] = PyInt_AsLong( pPyObject );
			}
			else {
				PyErr_SetString( PyExc_TypeError, "Python List -> int * typemap: list must only contain ints" );
				delete[] $1;
				return NULL;
			}
		}
	}
	else
	{
		PyErr_SetString( PyExc_TypeError, "Python List -> int * typemap: not a list" );
		return NULL;
	}
}

// This cleans up the int * array we new'd before the function call
%typemap( freearg ) int * {
	delete[] $1;
}


%typemap( in ) DmAttributeType_t {
	if ( PyInt_Check( $input ) )
	{
		$1 = static_cast< DmAttributeType_t >( PyInt_AsLong( $input ) );
	}
	else
	{
		PyErr_SetString( PyExc_TypeError, "Python DmAttributeType in typemap: Must pass integer" );
		return NULL;
	}
}


%typemap( typecheck, precedence=SWIG_TYPECHECK_INTEGER ) DmAttributeType_t {
	$1 = PyInt_Check($input) ? 1 : 0;
}

%typemap(in, numinputs=0) float &radius( float flTmpRadius ) {
	$1 = &flTmpRadius;
}

%typemap(argout) float &radius {
	PyObject *pyObj = PyFloat_FromDouble( *( $1 ) );
	if ( ( !$result ) || ( $result == Py_None ) )
	{
		$result = pyObj;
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
		PyTuple_SetItem( pyTmp1, 0, pyObj );
		PyObject *pyTmp2 = $result;
		$result = PySequence_Concat( pyTmp2, pyTmp1 );
		Py_DECREF( pyTmp2 );
		Py_DECREF( pyTmp1 );
	}
}


%typemap(in, numinputs=0) Vector &center( Vector vTmpCenter ) {
	$1 = &vTmpCenter;
}

%typemap(argout) Vector &center {
	PyObject *pyObj = SWIG_NewPointerObj( new Vector( static_cast< Vector & >( *$1 ) ), SWIGTYPE_p_Vector, SWIG_POINTER_OWN );
	if ( ( !$result ) || ( $result == Py_None ) )
	{
		$result = pyObj;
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
		PyTuple_SetItem( pyTmp1, 0, pyObj );
		PyObject *pyTmp2 = $result;
		$result = PySequence_Concat( pyTmp2, pyTmp1 );
		Py_DECREF( pyTmp2 );
		Py_DECREF( pyTmp1 );
	}
}


%include "auto_movieobjects.i" 

%extend CDmeDag
{
	matrix3x4_t GetLocalMatrix()
	{
		matrix3x4_t m;
		$self->GetLocalMatrix( m );
		return m;
	}

	matrix3x4_t GetAbsTransform()
	{
		matrix3x4_t m;
		$self->GetAbsTransform( m );
		return m;
	}

	Vector GetAbsPosition()
	{
		Vector v;
		$self->GetAbsPosition( v );
		return v;
	}

	Quaternion GetAbsOrientation()
	{
		Quaternion q;
		$self->GetAbsOrientation( q );
		return q;
	}
}

%extend CDmeOperator
{
	PyObject *GetInputAttributes ()
	{
		CUtlVector< CDmAttribute * > dmAttributeList;
		$self->GetInputAttributes( dmAttributeList );
		return DmAttributeVectorToPyList( dmAttributeList );
	}
	
	PyObject *GetOutputAttributes()
	{
		CUtlVector< CDmAttribute * > dmAttributeList;
		$self->GetOutputAttributes( dmAttributeList );
		return DmAttributeVectorToPyList( dmAttributeList );
	}
	
	PyObject *GatherInputOperators()
	{
		CUtlVector< CDmeOperator * > operatorList;
		$self->GatherInputOperators( operatorList );
		
		PyObject *pyOperatorList = PyList_New( 0 );
		if ( PyList_Check( pyOperatorList ) )
		{
			for ( int i = 0; i < operatorList.Count(); ++i )
			{
				PyList_Append( pyOperatorList, NewSwigDmElement( operatorList.Element( i ) ) );
			}
		}
		else
		{
			PyErr_SetString( PyExc_TypeError, "Python CUtlVector< CDmeOperator * > -> List typemap: Can't create Python list" );
			return NULL;
		}
		
		return pyOperatorList;
	}
}


%template( CDmeIntLog ) CDmeTypedLog< int >;
%template( CDmeFloatLog ) CDmeTypedLog< float >;
%template( CDmeBoolLog ) CDmeTypedLog< bool >;
%template( CDmeColorLog ) CDmeTypedLog< Color >;
%template( CDmeVector2Log ) CDmeTypedLog< Vector2D >;
%template( CDmeVector3Log ) CDmeTypedLog< Vector >;
%template( CDmeVector4Log ) CDmeTypedLog< Vector4D >;
%template( CDmeQAngleLog ) CDmeTypedLog< QAngle >;
%template( CDmeQuaternionLog ) CDmeTypedLog< Quaternion >;
%template( CDmeVMatrixLog ) CDmeTypedLog< VMatrix >;
%template( CDmeStringLog ) CDmeTypedLog< CUtlSymbolLarge >;
%template( CDmeTimeLog ) CDmeTypedLog< DmeTime_t >;

%template( CDmeIntLogLayer ) CDmeTypedLogLayer< int >;
%template( CDmeFloatLogLayer ) CDmeTypedLogLayer< float >;
%template( CDmeBoolLogLayer ) CDmeTypedLogLayer< bool >;
%template( CDmeColorLogLayer ) CDmeTypedLogLayer< Color >;
%template( CDmeVector2LogLayer ) CDmeTypedLogLayer< Vector2D >;
%template( CDmeVector3LogLayer ) CDmeTypedLogLayer< Vector >;
%template( CDmeVector4LogLayer ) CDmeTypedLogLayer< Vector4D >;
%template( CDmeQAngleLogLayer ) CDmeTypedLogLayer< QAngle >;
%template( CDmeQuaternionLogLayer ) CDmeTypedLogLayer< Quaternion >;
%template( CDmeVMatrixLogLayer ) CDmeTypedLogLayer< VMatrix >;
%template( CDmeStringLogLayer ) CDmeTypedLogLayer< CUtlSymbolLarge >;
%template( CDmeTimeLogLayer ) CDmeTypedLogLayer< DmeTime_t >;

%template( CDmeIntCurveInfo ) CDmeTypedCurveInfo< int >;
%template( CDmeFloatCurveInfo ) CDmeTypedCurveInfo< float >;
%template( CDmeBoolCurveInfo ) CDmeTypedCurveInfo< bool >;
%template( CDmeColorCurveInfo ) CDmeTypedCurveInfo< Color >;
%template( CDmeVector2CurveInfo ) CDmeTypedCurveInfo< Vector2D >;
%template( CDmeVector3CurveInfo ) CDmeTypedCurveInfo< Vector >;
%template( CDmeVector4CurveInfo ) CDmeTypedCurveInfo< Vector4D >;
%template( CDmeQAngleCurveInfo ) CDmeTypedCurveInfo< QAngle >;
%template( CDmeQuaternionCurveInfo ) CDmeTypedCurveInfo< Quaternion >;
%template( CDmeVMatrixCurveInfo ) CDmeTypedCurveInfo< VMatrix >;
%template( CDmeStringCurveInfo ) CDmeTypedCurveInfo< CUtlSymbolLarge >;
%template( CDmeTimeCurveInfo ) CDmeTypedCurveInfo< DmeTime_t >;


%{
// These shouldn't be necessary, not certain why the symbols are missing
template <> void CDmAttribute::SetValue( const CDmeTypedLog<int> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<float> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<bool> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<Color> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<Vector2D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<Vector> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<Vector4D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<QAngle> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<Quaternion> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLog<VMatrix> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<int> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<float> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<bool> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<Color> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<Vector2D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<Vector> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<Vector4D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<QAngle> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<Quaternion> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedLogLayer<VMatrix> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<int> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<float> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<bool> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<Color> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<Vector2D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<Vector> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<Vector4D> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<QAngle> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<Quaternion> & ) { Assert(0); }
template <> void CDmAttribute::SetValue( const CDmeTypedCurveInfo<VMatrix> & ) { Assert(0); }
%}

#endif // MOVIEOBJECTS_I
