//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


#ifndef DATAMODEL_I
#define DATAMODEL_I

%include "../swig_common/swig_common.i"
%valve_module( datamodel, "Datamodel and Friends" )


%{
#include "datamodel/idatamodel.h"
#include "datamodel/dmattribute.h"
#include "datamodel/dmattributevar.h"
#include "../dmattribute_extend.h"      // swig files are compiled in a subdirectory
#include "materialobjects/materialobjects.h"
#include "mdlobjects/mdlobjects.h"
#include "movieobjects/movieobjects.h"
#include "datamodel/idatamodel.h"
#include "datamodel/dmelement.h"
#include "datamodel/dmxheader.h"
#include "../datamodel_extend.h"
PyObject *NewSwigDmElement( CDmElement *pDmElement );
bool IsDmElementValid( PyObject *pPyObject );
PyObject *GetSubclasses( PyObject *pyObject );
%}

%warnfilter(383);

PyObject *GetSubclasses( PyObject *pyObject );


// NOTE: This is almost a duplicate of the code in dme_getattr.i
//       but CDmElement is not prefixed when it is in the datamodel
//       package

%pythoncode %{
'''
Rewrite the _swig_getattr & _swig_setattr functions to do spiffy things
with CDmElement's
'''

_old_swig_getattr = _swig_getattr
_old_swig_setattr = _swig_setattr

def _swig_getattr(self,class_type,name):
	"""Interface python's . member access interface to Datamodel
	
	If self is a datamodel element and the named attribute exists
	as a datamodel attribute the value of the attribute is returned
	if it's a non-array attribute type.  If it's an array attribute
	type the array itself is returned.
	
	If self is not a datamodel element, the request is passed through
	to swig's normal handling routine
	"""
	
	if isinstance( self, CDmElement ):
		try:
			dmAttribute = self.GetAttribute( name )
			if dmAttribute.IsArray():
				return dmAttribute
			else:
				return dmAttribute.GetValue()
		except:
			pass					
	return _old_swig_getattr(self, class_type, name)	

def _swig_setattr(self,class_type,name,value):
	"""Interface python's . member assignment interface to Datamodel
	
	If self is a datamodel element and the named attribute exists
	as a datamodel attribute, SetValue is called with the passed value
	
	TODO: There are likely better ways to handle array/slice assignment
	
	If self is not a datamodel attribute the request is passed to swig's
	normal handling routine
	"""
	
	if isinstance( self, CDmElement ):
		try:
			dmAttribute = self.GetAttribute( name )
			if dmAttribute is not None and dmAttribute.IsArray():
				try:
					iT = iter( value )
					dmAttribute.SetCount( 0 )
					for iTValue in iT:
						dmAttribute.append( iTValue )
					return
				except TypeError:
					pass


			dmAttribute.SetValue( value )
			return
		except:
			pass
	return _old_swig_setattr(self, class_type, name, value)	

%}

%typemap(out) CDmElement * {
        $result = NewSwigDmElement( $1 );
}

%typemap(in) const CUtlVector< IDmeOperator * > & ( CUtlVector< IDmeOperator * > opList )
{
	if ( PyList_Check( $input ) )
	{
		const int nListCount = PyList_Size( $input );
		$1 = &opList;
		for ( int i = 0; i < nListCount; i++ )
		{
			PyObject *pPyObject = PyList_GetItem( $input, i );
			void *pVoid = NULL;
			const int nRes = SWIG_ConvertPtr( pPyObject, &pVoid, SWIGTYPE_p_IDmeOperator, 0 );
			if ( SWIG_IsOK( nRes ) )
			{
				IDmeOperator *pDmeOperator = reinterpret_cast< IDmeOperator * >( pVoid );
				if ( pDmeOperator )
				{
					opList.AddToTail( pDmeOperator );
					Msg( " * Op: %s\n", pDmeOperator->GetOperatorName() );
				}
			}
		}
	}
	else
	{
		PyErr_SetString( PyExc_TypeError, "Python List -> int * typemap: not a list" );
		return NULL;
	}
}


%import( package="vs", module="appframework" ) "../valve_pyd/appframework.i"
%import( package="vs", module="mathlib" ) "../valve_pyd/mathlib.i"
%import( package="vs", module="tier1" ) "../valve_pyd/tier1.i"

%immutable UndoInfo_t::desc;
%immutable UndoInfo_t::undo;
%immutable UndoInfo_t::redo;
%rename( GetAttributeFromHandle ) IDataModel::GetAttribute( DmAttributeHandle_t );
%rename( GetAttributeFromIterator ) IDataModel::GetAttribute( DmAttributeReferenceIterator_t );
%immutable g_pDmElementFramework;
%immutable g_pDataModel;

%ignore IDataModel::RestoreFromFile( const char *pFileName, const char *pPathID, const char *pEncodingHint, CDmElement **ppRoot, DmConflictResolution_t idConflictResolution = CR_DELETE_NEW, DmxHeader_t *pHeaderOut = NULL );
%include "datamodel/idatamodel.h"


%extend IDataModel
{
	// The python mechanism for passing complicated classes by pointer as an output
	// parameter is annoying, so make a version of restore from file that returns
	// the root element
	PyObject *RestoreFromFile(
		const char *pFileName,
		const char *pPathID = NULL,
		const char *pEncodingHint = NULL,
		DmConflictResolution_t idConflictResolution = CR_FORCE_COPY )
	{
		CDmElement *pRoot = NULL;
		g_pDataModel->RestoreFromFile( pFileName, pPathID, pEncodingHint, &pRoot );
		return NewSwigDmElement( pRoot );
	}
}

%pythoncode %{
# Standard shortcut
dm = g_pDataModel
%}

%include "datamodel/attributeflags.h"

%ignore IntrusiveListConstIterator_t;
%ignore IntrusiveListIterator_t;

%include "datamodel/dmelementhandle.h"

%template( CUtlVectorElement ) CUtlVector< DmElementHandle_t >;

%ignore CDmeHandle::operator!() const;

%include "datamodel/dmehandle.h"

%ignore DmElementAttribute_t::operator DmElementHandle_t &();
%ignore DmElementAttribute_t::operator const DmElementHandle_t &() const;

%include "datamodel/dmattributetypes.h"

//
// datamodel/dmattribute.h
//

%warnfilter(509) CDmAttribute::SetValue;        // Overloaded function shadowed


%pythonprepend CDmAttribute::SetValue %{
	 
	if len( args ) == 1 and isinstance( self, CDmAttribute ) and args[ 0 ] is None:
		if self.GetType() != AT_ELEMENT:
			raise AttributeError, 'CDmAttribute::SetValue() called with None value but attribute ' + self.GetName() + ' is type ' + self.GetTypeString() + ' not DmElement'
		self.SetValueNullElement()
		return

%}

%ignore CDmAttribute::SetValue( const CDmAttribute * );
%ignore CDmAttribute::SetValue( const void *, size_t );
%ignore CDmAttribute::SetValue( DmAttributeType_t, const void * );

%include "datamodel/dmattribute.h"

%include "dmattribute_extend.h"

%extend CDmAttribute
{
	void SetValueNullElement()
	{
		// TODO: Call exception if call with non-element attribute
		if ( $self->GetType() != AT_ELEMENT )
			return;

		$self->SetValue( DMELEMENT_HANDLE_INVALID );
	}
}

%ignore CDmAttribute::SetValue( int * );
%ignore CDmAttribute::SetValue( float * );
%ignore CDmAttribute::SetValue( bool * );
%ignore CDmAttribute::SetValue( CUtlSymbolLarge * );
%ignore CDmAttribute::SetValue( CUtlBinaryBlock * );
%ignore CDmAttribute::SetValue( DmeTime_t * );
%ignore CDmAttribute::SetValue( Color * );
%ignore CDmAttribute::SetValue( Vector2D * );
%ignore CDmAttribute::SetValue( Vector * );
%ignore CDmAttribute::SetValue( Vector4D * );
%ignore CDmAttribute::SetValue( QAngle * );
%ignore CDmAttribute::SetValue( Quaternion * );
%ignore CDmAttribute::SetValue( VMatrix * );
%ignore CDmAttribute::SetValue( const CDmElement & );

%template( SetValue ) CDmAttribute::SetValue< int >;
%template( SetValue ) CDmAttribute::SetValue< float >;
%template( SetValue ) CDmAttribute::SetValue< bool >;
%template( SetValue ) CDmAttribute::SetValue< CUtlSymbolLarge >;
%template( SetValue ) CDmAttribute::SetValue< CUtlBinaryBlock >;
%template( SetValue ) CDmAttribute::SetValue< DmeTime_t >;
%template( SetValue ) CDmAttribute::SetValue< Color >;
%template( SetValue ) CDmAttribute::SetValue< Vector2D >;
%template( SetValue ) CDmAttribute::SetValue< Vector >;
%template( SetValue ) CDmAttribute::SetValue< Vector4D >;
%template( SetValue ) CDmAttribute::SetValue< QAngle >;
%template( SetValue ) CDmAttribute::SetValue< Quaternion >;
%template( SetValue ) CDmAttribute::SetValue< VMatrix >;
%template( SetValue ) CDmAttribute::SetValue< CDmElement >;

 
%pythonprepend CDmElement::SetValue %{
	if len( args ) == 2 and isinstance( args[ 0 ], str ) and args[ 1 ] is None:
		self.SetValueNullElement( args[ 0 ] )
		return
%}

%pythonappend CDmElement::GetAttribute( const char *pAttributeName, DmAttributeType_t type = AT_UNKNOWN ) const %{
	if val is None:
		raise AttributeError( 'No such attribute' )
%}


%ignore 	CDmElement::SetValue( const char *, const void *, size_t, bool = true );


%warnfilter(389);

%ignore CopyElements;
%include "datamodel/dmelement.h"

%template( CreateElement ) CreateElement< CDmElement >;

bool IsDmElementValid( PyObject *pPyObject );

%{
bool IsDmElementValid( PyObject *pPyObject )
{
	void *pVoid = NULL;
	int nSwigResult = 0;
	
	nSwigResult = SWIG_ConvertPtr( pPyObject, &pVoid, SWIGTYPE_p_CDmElement, 0 );
	
	if ( !SWIG_IsOK( nSwigResult ) || !pVoid )
		return false;
		
	PyObject *pPyDmElementHandle = PyObject_GetAttrString( pPyObject, "__dmElementHandle__" );
	PyErr_Clear();
	if ( !pPyDmElementHandle || !PyInt_Check( pPyDmElementHandle ) )
		return false;
		
	const DmElementHandle_t hDmElementHandle = static_cast< DmElementHandle_t >( PyInt_AsLong( pPyDmElementHandle ) );
	if ( hDmElementHandle == DMELEMENT_HANDLE_INVALID )
		return false;
		
	CDmElement *pDmElement0 = reinterpret_cast< CDmElement * >( pVoid );
	CDmElement *pDmElement1 = g_pDataModel->GetElement( hDmElementHandle );
	
	if ( pDmElement0 != pDmElement1 )
		return false;
		
	return true;
}
%}

%pythonprepend CDmElement::__str__ %{
	if not IsDmElementValid( self ):
		return "Invalid Element"
%}

%extend CDmElement
{
	PyObject *__str__()
	{
		if ( !$self )
			Py_RETURN_NONE;
			
		DmElementHandle_t hElement = $self->GetHandle();
		DmFileId_t hFile = $self->GetFileId();
		const char *pszName = $self->GetName();
		const char *pszTypeString = $self->GetTypeString();

		return PyString_FromFormat( "DMX Element \"%s\" (%s) - DmElementHandle_t: %d FileId: %d Address: 0x%08d",
			pszName,
			pszTypeString,
			hElement,
			hFile,
			reinterpret_cast< int >( self ) );
	}

	void SetValueNullElement( const char *pAttributeName )
	{
		$self->SetValue( pAttributeName, DMELEMENT_HANDLE_INVALID );
	}
	
	void SetValue( const char *pAttributeName, const char *pString )
	{
		if ( !$self )
			return;
			
		$self->SetValueFromString( pAttributeName, pString );
	}

	CDmAttribute *AddAttributeAsInt( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_INT ); }
	CDmAttribute *AddAttributeAsFloat( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_FLOAT ); }
	CDmAttribute *AddAttributeAsBool( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_BOOL ); }
	CDmAttribute *AddAttributeAsString( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_STRING ); }
	CDmAttribute *AddAttributeAsVoid( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VOID ); }
	CDmAttribute *AddAttributeAsTime( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_TIME ); }
	CDmAttribute *AddAttributeAsColor( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_COLOR ); }
	CDmAttribute *AddAttributeAsVector2( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR2 ); }
	CDmAttribute *AddAttributeAsVector3( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR3 ); }
	CDmAttribute *AddAttributeAsVector4( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR4 ); }
	CDmAttribute *AddAttributeAsQAngle( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_QANGLE ); }
	CDmAttribute *AddAttributeAsQuaternion( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_QUATERNION ); }
	CDmAttribute *AddAttributeAsVMatrix( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VMATRIX ); }
	
	CDmAttribute *AddAttributeAsIntArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_INT_ARRAY ); }
	CDmAttribute *AddAttributeAsFloatArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_FLOAT_ARRAY ); }
	CDmAttribute *AddAttributeAsBoolArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_BOOL_ARRAY ); }
	CDmAttribute *AddAttributeAsStringArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_STRING_ARRAY ); }
	CDmAttribute *AddAttributeAsVoidArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VOID_ARRAY ); }
	CDmAttribute *AddAttributeAsTimeArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_TIME_ARRAY ); }
	CDmAttribute *AddAttributeAsColorArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_COLOR_ARRAY ); }
	CDmAttribute *AddAttributeAsVector2Array( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR2_ARRAY ); }
	CDmAttribute *AddAttributeAsVector3Array( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR3_ARRAY ); }
	CDmAttribute *AddAttributeAsVector4Array( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VECTOR4_ARRAY ); }
	CDmAttribute *AddAttributeAsQAngleArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_QANGLE_ARRAY ); }
	CDmAttribute *AddAttributeAsQuaternionArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_QUATERNION_ARRAY ); }
	CDmAttribute *AddAttributeAsVMatrixArray( const char *pAttrName ) { return $self->AddAttribute( pAttrName, AT_VMATRIX_ARRAY ); }

	PyObject *GetValue( const char *pAttrName )
	{
		CDmAttribute *pAttr = $self->GetAttribute( pAttrName );

		if ( !pAttr )
			Py_RETURN_NONE;
 
		return CDmAttribute_GetValue( pAttr );
	}
}


%ignore CDmElement::SetValue( const char *, int *, bool = true );
%ignore CDmElement::SetValue( const char *, float *, bool = true );
%ignore CDmElement::SetValue( const char *, bool *, bool = true );
%ignore CDmElement::SetValue( const char *, CUtlSymbolLarge *, bool = true );
%ignore CDmElement::SetValue( const char *, CUtlBinaryBlock *, bool = true );
%ignore CDmElement::SetValue( const char *, DmeTime_t *, bool = true );
%ignore CDmElement::SetValue( const char *, Color *, bool = true );
%ignore CDmElement::SetValue( const char *, Vector2D *, bool = true );
%ignore CDmElement::SetValue( const char *, Vector *, bool = true );
%ignore CDmElement::SetValue( const char *, Vector4D *, bool = true );
%ignore CDmElement::SetValue( const char *, QAngle *, bool = true );
%ignore CDmElement::SetValue( const char *, Quaternion *, bool = true );
%ignore CDmElement::SetValue( const char *, VMatrix *, bool = true );
%ignore CDmElement::SetValue( const char *, const CDmElement &, bool = true );

%template( SetValue ) CDmElement::SetValue< int >;
%template( SetValue ) CDmElement::SetValue< float >;
%template( SetValue ) CDmElement::SetValue< bool >;
%template( SetValue ) CDmElement::SetValue< CUtlSymbolLarge >;
%template( SetValue ) CDmElement::SetValue< CUtlBinaryBlock >;
%template( SetValue ) CDmElement::SetValue< DmeTime_t >;
%template( SetValue ) CDmElement::SetValue< Color >;
%template( SetValue ) CDmElement::SetValue< Vector2D >;
%template( SetValue ) CDmElement::SetValue< Vector >;
%template( SetValue ) CDmElement::SetValue< Vector4D >;
%template( SetValue ) CDmElement::SetValue< QAngle >;
%template( SetValue ) CDmElement::SetValue< Quaternion >;
%template( SetValue ) CDmElement::SetValue< VMatrix >;
%template( SetValue ) CDmElement::SetValue< CDmElement >;

//=============================================================================
// A version of FindReferringElements that returns a python list
//=============================================================================
PyObject *FindReferringElements( CDmElement *pElement, const char *pszAttrName, bool bMustBeInSameFile = true );

%{

PyObject *FindReferringElements( CDmElement *pElement, const char *pszAttrName, bool bMustBeInSameFile = true )
{
	PyObject *pElements = PyList_New( 0 );
	if ( !pElements )
		Py_RETURN_NONE;

	CUtlVector< CDmElement * > elements;
	if ( !FindReferringElements< CDmElement >( elements, pElement, g_pDataModel->GetSymbol( pszAttrName ), bMustBeInSameFile ) )
		return pElements;

	if ( elements.Count() <= 0 )
		return pElements;

	CDmElement *pDmElement = NULL;
	for ( int nElementIndex = 0; nElementIndex < elements.Count(); ++nElementIndex )
	{
		pDmElement = elements[ nElementIndex ];
		if ( !pDmElement )
			continue;

		PyList_Append( pElements, NewSwigDmElement( pDmElement ) );
	}

	return pElements;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *AddDmElementHandle( PyObject *pPyObject )
{
	if ( pPyObject == Py_None )
		return pPyObject;

	void *pVoid = NULL;
	int nSwigResult = 0;
	
	nSwigResult = SWIG_ConvertPtr( pPyObject, &pVoid, SWIGTYPE_p_CDmElement, 0 );
	
	if ( SWIG_IsOK( nSwigResult ) && pVoid )
	{
		CDmElement *pDmElement = reinterpret_cast< CDmElement * >( pVoid );
		PyObject *pDmElementHandle = PyInt_FromLong( static_cast< long >( pDmElement->GetHandle() ) );
		PyObject_SetAttrString( pPyObject, "__dmElementHandle__", pDmElementHandle );
		Py_XDECREF( pDmElementHandle );
	}
	else
	{
		PyObject *pDmElementHandleInvalid = PyInt_FromLong( static_cast< long >( DMELEMENT_HANDLE_INVALID ) );
		PyObject_SetAttrString( pPyObject, "__dmElementHandle__", pDmElementHandleInvalid );
		Py_XDECREF( pDmElementHandleInvalid );
	}
	
	return pPyObject;
}


//-----------------------------------------------------------------------------
// Auto-promotion for DmElement's
// TODO: Cache the module's dictionary at module init time
//-----------------------------------------------------------------------------
PyObject *NewSwigDmElement( CDmElement *pDmElement )
{
	if ( !pDmElement )
	{
		return AddDmElementHandle( SWIG_NewPointerObj( SWIG_as_voidptr( pDmElement ), SWIGTYPE_p_CDmElement, 0 ) );
	}

	Assert( pDmElement );
		
	if ( !pDmElement || pDmElement->GetType() == CDmElement::GetStaticTypeSymbol() )
		return AddDmElementHandle( SWIG_NewPointerObj( SWIG_as_voidptr( pDmElement ), SWIGTYPE_p_CDmElement, 0 ) );

	PyObject *pModule = PyImport_ImportModule( "vs" );
	if ( !pModule )
		Py_RETURN_NONE;

	PyObject *pFuncName = PyString_FromFormat( "CastElementAs%s", pDmElement->GetTypeString() );
	if ( !pFuncName )
	{
		Py_DECREF( pModule );
		return AddDmElementHandle( SWIG_NewPointerObj( SWIG_as_voidptr( pDmElement ), SWIGTYPE_p_CDmElement, 0 ) );
	}

	PyObject *pResultObj = NULL;

	PyObject *pFunc = PyObject_GetAttr( pModule, pFuncName );
	if ( pFunc && PyCallable_Check( pFunc ) )
	{
		PyObject *pSwigElement = SWIG_NewPointerObj( SWIG_as_voidptr( pDmElement ), SWIGTYPE_p_CDmElement, 0 );
		if ( pSwigElement )
		{
			PyObject *pArgs = PyTuple_New( 1 );
			PyTuple_SetItem( pArgs, 0, pSwigElement );
			pResultObj = PyObject_CallObject( pFunc, pArgs );
			Py_DECREF( pArgs );
			Py_DECREF( pSwigElement );
		}
		Py_DECREF( pFunc );
	}

	PyErr_Clear();
	
	Py_DECREF( pModule );

	if ( pResultObj )
		return AddDmElementHandle( pResultObj );
		
	return AddDmElementHandle( SWIG_NewPointerObj( SWIG_as_voidptr( pDmElement ), SWIGTYPE_p_CDmElement, 0 ) );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *GetSubclasses( PyObject *pyObject )
{
	PyObject *pyListObj = PyList_New( 0 );
	if ( !pyListObj || !pyObject )
		Py_RETURN_NONE;
	
	swig_type_info *pSwigTypeInfo = NULL;
	
	SwigPyObject *pySwigObject = SWIG_Python_GetSwigThis( pyObject );
	if ( pySwigObject )
	{
		pSwigTypeInfo = pySwigObject->ty;
	}
	else if ( PyString_Check( pyObject ) )
	{
		pSwigTypeInfo = SWIG_TypeQuery( PyString_AsString( pyObject ) );
	}
	
	if ( pSwigTypeInfo )
	{
		for ( swig_cast_info *pSwigCastInfo = pSwigTypeInfo->cast; pSwigCastInfo; pSwigCastInfo = pSwigCastInfo->next )
		{
			if ( pSwigCastInfo->type )
			{
				const char *pszStr = SWIG_TypePrettyName( pSwigCastInfo->type );
				if ( pszStr )
				{
					PyObject *pyStringObj = NULL;
					
					if ( Q_strncmp( "_p_", pszStr, 3 ) == 0 )
					{
						pszStr += 3;
						pyStringObj = PyString_FromString( pszStr );
					}
					else
					{	
						int nLen = Q_strlen( pszStr ) - 1;
						while ( nLen > 0 )
						{
							if ( !isspace( pszStr[nLen] ) && pszStr[nLen] != '*' )
								break;
								
							--nLen;
						}
						pyStringObj = PyString_FromStringAndSize( pszStr, nLen + 1 );
					}
					
					if ( pyStringObj )
					{
						PyList_Append( pyListObj, pyStringObj );
						Py_DECREF( pyStringObj );
					}
				}
			}
		}
	}
	
	return pyListObj;
}


%}


%pythoncode %{
def GetSubclassesClassMethod( dmElementClass ):
	return GetSubclasses( "_p_C" + dmElementClass.GetStaticTypeSymbol().String() )

CDmElement.GetSubclasses = classmethod( GetSubclassesClassMethod )
%}


// Extra datamodel functions
%include "datamodel_extend.h"

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
%include "datamodel/dmxheader.h"

#endif // DATAMODEL_I
