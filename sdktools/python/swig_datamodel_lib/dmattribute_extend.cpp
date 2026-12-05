//======= Copyright © 1996-2008, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


// Python includes
#include <Python.h>


// SWIG includes
#include <swig_runtime.h>


// SWIG Declarations
#ifndef SWIG_as_voidptr
#define SWIG_as_voidptr(a) const_cast< void * >(static_cast< const void * >(a)) 
#endif // #ifndef SWIG_as_voidptr


// Valve includes
#include <datamodel/dmattribute.h>
#include <datamodel/dmattributevar.h>
#include "tier1/utlbuffer.h"


PyObject *NewSwigDmElement( CDmElement *pDmElement );

static swig_type_info *_p_CDmAttribute = NULL;
static swig_type_info *_p_CDmElement = NULL;
static swig_type_info *_p_CUtlBinaryBlock = NULL;
static swig_type_info *_p_DmeTime_t = NULL;
static swig_type_info *_p_Color = NULL;
static swig_type_info *_p_Vector2D = NULL;
static swig_type_info *_p_Vector = NULL;
static swig_type_info *_p_Vector4D = NULL;
static swig_type_info *_p_QAngle = NULL;
static swig_type_info *_p_Quaternion = NULL;
static swig_type_info *_p_VMatrix = NULL;


//-----------------------------------------------------------------------------
// This does a single run time connection to the SWIG type table for these
// types.  This is an O( log( N ) ) search where N is the number of types
// SWIG knows about.
//-----------------------------------------------------------------------------
bool SanityCheck( const char *pFuncName )
{
	if ( _p_CDmAttribute )
		return true;

	_p_CDmAttribute = SWIG_MangledTypeQuery( "_p_CDmAttribute" );
	_p_CDmElement = SWIG_MangledTypeQuery( "_p_CDmElement" );
	_p_CUtlBinaryBlock = SWIG_MangledTypeQuery( "_p_CUtlBinaryBlock" );
	_p_DmeTime_t = SWIG_MangledTypeQuery( "_p_DmeTime_t" );
	_p_Color = SWIG_MangledTypeQuery( "_p_Color" );
	_p_Vector2D = SWIG_MangledTypeQuery( "_p_Vector2D" );
	_p_Vector = SWIG_MangledTypeQuery( "_p_Vector" );
	_p_Vector4D = SWIG_MangledTypeQuery( "_p_Vector4D" );
	_p_QAngle = SWIG_MangledTypeQuery( "_p_QAngle" );
	_p_Quaternion = SWIG_MangledTypeQuery( "_p_Quaternion" );
	_p_VMatrix = SWIG_MangledTypeQuery( "_p_VMatrix" );

	if ( !_p_CDmElement )
	{
		PyErr_Format( PyExc_LookupError, "CDmAttribute.%s - Can't Map SWIG Data Types", pFuncName );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Checks for error conditions for all array operations
//-----------------------------------------------------------------------------
bool ArraySanityCheck( const CDmAttribute *pDmAttribute, const char *pFuncName )
{
	if ( !SanityCheck( pFuncName ) )
	{
		return false;
	}

	if ( !pDmAttribute )
	{
		PyErr_Format( PyExc_TypeError, "CDmAttribute.%s - Null DmAttribute", pFuncName );
		return false;
	}

	if ( !IsArrayType( pDmAttribute->GetType() ) )
	{
		PyErr_Format( PyExc_TypeError, "CDmAttribute.%s - Not Array Type", pFuncName );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Checks for error conditions for all array operations and fixes up negative
// indices
//-----------------------------------------------------------------------------
bool ArraySanityCheck( const CDmAttribute *pDmAttribute, int &nIndex, const char *pFuncName )
{
	if ( !ArraySanityCheck( pDmAttribute , pFuncName ) )
		return false;

	if ( nIndex < 0 )
	{
		nIndex += CDmrGenericArrayConst( pDmAttribute ).Count();
	}

	if ( nIndex < 0 || nIndex >= CDmrGenericArrayConst( pDmAttribute ).Count() )
	{
		PyErr_Format( PyExc_IndexError, "CDmAttribute.%s - Index Out Of Range", pFuncName );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
//	__len__(  	self)
//		Called to implement the built-in function len().
//		Should return the length of the object, an integer >= 0.
//		Also, an object that doesn't define a __nonzero__() method and whose
//		__len__() method returns zero is considered to be false in a Boolean
//		context. 
//-----------------------------------------------------------------------------
int __len__( const CDmAttribute *pDmAttribute )
{
	if ( !pDmAttribute )
		return 0;

	if ( IsArrayType( pDmAttribute->GetType() ) )
		return CDmrGenericArrayConst( pDmAttribute ).Count();

	return 1;
}


//-----------------------------------------------------------------------------
//	__getitem__( 	self, key)
//		Called to implement evaluation of self[key].
//		For sequence types, the accepted keys should be integers and slice
//		objects. Note that the special interpretation of negative indexes
//		(if the class wishes to emulate a sequence type) is up to the
//		__getitem__() method. If key is of an inappropriate type, TypeError
//		may be raised; if of a value outside the set of indexes for the
//		sequence (after any special interpretation of negative values),
//		IndexError should be raised. For mapping types, if key is missing
//		(not in the container), KeyError should be raised.
//		Note: for loops expect that an IndexError will be raised for illegal
//		indexes to allow proper detection of the end of the sequence. 
//-----------------------------------------------------------------------------
PyObject *__getitem__( const CDmAttribute *pDmAttribute, int nIndex )
{
	if ( !ArraySanityCheck( pDmAttribute, nIndex, "__getitem__" ) )
		return NULL;

	PyObject *pResult = NULL;

	switch ( pDmAttribute->GetType() )
	{
	case AT_ELEMENT_ARRAY:
		{
			CUtlVector< DmElementHandle_t > const &_result_ref = pDmAttribute->GetValue< CUtlVector< DmElementHandle_t > >();
			CDmElement *pDmElement = g_pDataModel->GetElement( _result_ref[ nIndex ] );
			pResult = NewSwigDmElement( pDmElement );
		}
		break;
	case AT_INT_ARRAY:
		pResult = PyInt_FromLong( pDmAttribute->GetValue< CUtlVector< int > >()[ nIndex ] );
		break;
	case AT_FLOAT_ARRAY:
		pResult = PyFloat_FromDouble( pDmAttribute->GetValue< CUtlVector< float > >()[ nIndex ] );
		break;
	case AT_BOOL_ARRAY:
		pResult = PyBool_FromLong( pDmAttribute->GetValue< CUtlVector< bool > >()[ nIndex ] );
		break;
	case AT_STRING_ARRAY:
		pResult = PyString_FromString( pDmAttribute->GetValue< CUtlVector< CUtlSymbolLarge > >()[ nIndex ].String() );
		break;
	case AT_VOID_ARRAY:
		{
			CUtlVector< CUtlBinaryBlock > const &_result_ref = pDmAttribute->GetValue< CUtlVector< CUtlBinaryBlock > >();
			pResult = SWIG_NewPointerObj(SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_CUtlBinaryBlock, 0 );
		}
		break;
	case AT_TIME_ARRAY:
		{
			CUtlVector< DmeTime_t > const &_result_ref = pDmAttribute->GetValue< CUtlVector< DmeTime_t > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_DmeTime_t, 0 );
		}
		break;
	case AT_COLOR_ARRAY:
		{
			CUtlVector< Color > const &_result_ref = pDmAttribute->GetValue< CUtlVector< Color > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_Color, 0 );
		}
		break;
	case AT_VECTOR2_ARRAY:
		{
			CUtlVector< Vector2D > const &_result_ref = pDmAttribute->GetValue< CUtlVector< Vector2D > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_Vector2D, 0 );
		}
		break;
	case AT_VECTOR3_ARRAY:
		{
			CUtlVector< Vector > const &_result_ref = pDmAttribute->GetValue< CUtlVector< Vector > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_Vector, 0 );
		}
		break;
	case AT_VECTOR4_ARRAY:
		{
			CUtlVector< Vector4D > const &_result_ref = pDmAttribute->GetValue< CUtlVector< Vector4D > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_Vector4D, 0 );
		}
		break;
	case AT_QANGLE_ARRAY:
		{
			CUtlVector< QAngle > const &_result_ref = pDmAttribute->GetValue< CUtlVector< QAngle > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_QAngle, 0 );
		}
		break;
	case AT_QUATERNION_ARRAY:
		{
			CUtlVector< Quaternion > const &_result_ref = pDmAttribute->GetValue< CUtlVector< Quaternion > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_Quaternion, 0 );
		}
		break;
	case AT_VMATRIX_ARRAY:
		{
			CUtlVector< VMatrix > const &_result_ref = pDmAttribute->GetValue< CUtlVector< VMatrix > >();
			pResult = SWIG_NewPointerObj( SWIG_as_voidptr( &_result_ref[ nIndex ] ), _p_VMatrix, 0 );
		}
		break;
	default:
		PyErr_Format( PyExc_TypeError, "CDmAttribute.Get - Unknown Type: %s", pDmAttribute->GetTypeString() );
	}

	return pResult;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
template < class T >
void SetItem( CDmAttribute *pDmAttribute, int nIndex, PyObject *pValueObj, swig_type_info *pSwigType )
{
	void *pVoid = NULL;
	const int nResult = SWIG_ConvertPtr( pValueObj, &pVoid, pSwigType, 0 );
	if ( SWIG_IsOK( nResult ) && pVoid )
	{
		CDmrArray< T >( pDmAttribute ).Set( nIndex, *reinterpret_cast< T * >( pVoid ) );
	}
	else
	{
		PyErr_Format( PyExc_TypeError, "CDmAttribute.__setitem__ - Type Mismatch, Expecting %s", pDmAttribute->GetTypeString() );
		return;
	}
}


//-----------------------------------------------------------------------------
//	__setitem__( self, key, value)
//		Called to implement assignment to self[key].
//		Same note as for __getitem__().
//		This should only be implemented for mappings if the objects support
//		changes to the values for keys, or if new keys can be added, or for
//		sequences if elements can be replaced. The same exceptions should be
//		raised for improper key values as for the __getitem__() method. 
//-----------------------------------------------------------------------------
void __setitem__( CDmAttribute *pDmAttribute, int nIndex, PyObject *pValueObj )
{
	if ( !ArraySanityCheck( pDmAttribute, nIndex, "__setitem__" ) )
		return;

	switch ( pDmAttribute->GetType() )
	{
	case AT_ELEMENT_ARRAY:
		{
			void *pVoid = NULL;
			const int nResult = SWIG_ConvertPtr( pValueObj, &pVoid, _p_CDmElement, 0 );
			if ( SWIG_IsOK( nResult ) && pVoid )
			{
				CDmrElementArray< CDmElement >( pDmAttribute ).Set( nIndex, reinterpret_cast< CDmElement * >( pVoid ) );
			}
			else
			{
				PyErr_Format( PyExc_TypeError, "CDmAttribute.__setitem__ - Type Mismatch, Expecting %s", pDmAttribute->GetTypeString() );
				return;
			}
		}
		break;
	case AT_INT_ARRAY:
		if ( PyNumber_Check( pValueObj ) )
		{
			PyObject *pTmpObj = PyNumber_Int( pValueObj );
			CDmrArray< int >( pDmAttribute ).Set( nIndex, PyInt_AsLong( pTmpObj ) );
			Py_DECREF( pTmpObj );
		}
		else
		{
			PyErr_Format( PyExc_TypeError, "CDmAttribute.__setitem__ - Type Mismatch, Expecting %s", pDmAttribute->GetTypeString() );
			return;
		}
		break;
	case AT_FLOAT_ARRAY:
		if ( PyNumber_Check( pValueObj ) )
		{
			PyObject *pTmpObj = PyNumber_Float( pValueObj );
			CDmrArray< float >( pDmAttribute ).Set( nIndex, PyFloat_AsDouble( pTmpObj ) );
			Py_DECREF( pTmpObj );
		}
		else
		{
			PyErr_Format( PyExc_TypeError, "CDmAttribute.__setitem__ - Type Mismatch, Expecting %s", pDmAttribute->GetTypeString() );
			return;
		}
		break;
	case AT_BOOL_ARRAY:
		if ( PyNumber_Check( pValueObj ) )
		{
			PyObject *pTmpObj = PyNumber_Int( pValueObj );
			CDmrArray< bool >( pDmAttribute ).Set( nIndex, PyInt_AsLong( pTmpObj ) != 0 );
			Py_DECREF( pTmpObj );
		}
		else
		{
			PyErr_Format( PyExc_TypeError, "CDmAttribute.__setitem__ - Type Mismatch, Expecting %s", pDmAttribute->GetTypeString() );
			return;
		}
		break;
	case AT_STRING_ARRAY:
		if ( PyString_Check( pValueObj ) )
		{
			CDmrStringArray( pDmAttribute ).Set( nIndex, PyString_AsString( pValueObj ) );
		}
		else if ( PyUnicode_Check( pValueObj ) )
		{
			PyObject *pTmpObj = PyUnicode_AsASCIIString( pValueObj );
			CDmrStringArray( pDmAttribute ).Set( nIndex, PyString_AsString( pTmpObj ) );
			Py_DECREF( pTmpObj );
		}
		break;
	case AT_VOID_ARRAY:
		SetItem< CUtlBinaryBlock >( pDmAttribute, nIndex, pValueObj, _p_CUtlBinaryBlock );
		break;
	case AT_TIME_ARRAY:
		SetItem< DmeTime_t >( pDmAttribute, nIndex, pValueObj, _p_DmeTime_t );
		break;
	case AT_COLOR_ARRAY:
		SetItem< Color >( pDmAttribute, nIndex, pValueObj, _p_Color );
		break;
	case AT_VECTOR2_ARRAY:
		SetItem< Vector2D >( pDmAttribute, nIndex, pValueObj, _p_Vector2D );
		break;
	case AT_VECTOR3_ARRAY:
		SetItem< Vector >( pDmAttribute, nIndex, pValueObj, _p_Vector );
		break;
	case AT_VECTOR4_ARRAY:
		SetItem< Vector4D >( pDmAttribute, nIndex, pValueObj, _p_Vector4D );
		break;
	case AT_QANGLE_ARRAY:
		SetItem< QAngle >( pDmAttribute, nIndex, pValueObj, _p_QAngle );
		break;
	case AT_QUATERNION_ARRAY:
		SetItem< Quaternion >( pDmAttribute, nIndex, pValueObj, _p_Quaternion );
		break;
	case AT_VMATRIX_ARRAY:
		SetItem< VMatrix >( pDmAttribute, nIndex, pValueObj, _p_VMatrix );
		break;
	default:
		PyErr_Format( PyExc_TypeError, "CDmAttribute.Set - Unknown Type: %s", pDmAttribute->GetTypeString() );
	}
}


//-----------------------------------------------------------------------------
// __delitem__( self, key)
//		Called to implement deletion of self[key].
//		Same note as for __getitem__().
//		This should only be implemented for mappings if the objects support
//		removal of keys, or for sequences if elements can be removed from the
//		sequence. The same exceptions should be raised for improper key values
//		as for the __getitem__() method. 
//-----------------------------------------------------------------------------
void __delitem__( CDmAttribute *pDmAttribute, int nIndex )
{
	if ( !ArraySanityCheck( pDmAttribute, nIndex, "__delitem__" ) )
		return;

	CDmrGenericArray( pDmAttribute ).Remove( nIndex );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int count( const CDmAttribute *pDmAttribute )
{
	return __len__( pDmAttribute );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int append( CDmAttribute *pDmAttribute, PyObject *pValueObj )
{
	if ( !ArraySanityCheck( pDmAttribute, "append" ) )
		return 0;

	const int nRet = CDmrGenericArray( pDmAttribute ).AddToTail();
	__setitem__( pDmAttribute, nRet, pValueObj );

	return nRet;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *GetValue( CDmAttribute *pDmAttribute )
{
	if ( !SanityCheck( "GetValue" ) )
		Py_RETURN_NONE;

	if ( !pDmAttribute )
		Py_RETURN_NONE;

	PyObject *resultobj = NULL;

	switch ( pDmAttribute->GetType() )
	{
	case AT_ELEMENT:
		{
			CDmElement *pDmElement = pDmAttribute->GetValueElement< CDmElement >();
			if ( !pDmElement )
				Py_RETURN_NONE;

			resultobj = NewSwigDmElement( pDmElement );
		}
		break;
	case AT_INT:
		resultobj = PyInt_FromLong( pDmAttribute->GetValue< int >() );
		break;
	case AT_FLOAT:
		resultobj = PyFloat_FromDouble( pDmAttribute->GetValue< float >() );
		break;
	case AT_BOOL:
		resultobj = PyBool_FromLong( pDmAttribute->GetValue< bool >() ? 1 : 0 );
		break;
	case AT_STRING:
		resultobj = PyString_FromString( pDmAttribute->GetValueString() );
		break;
	case AT_VOID:
		{
			CUtlBinaryBlock const &_result_ref = pDmAttribute->GetValue< CUtlBinaryBlock >();
			CUtlBinaryBlock *result = (CUtlBinaryBlock *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_CUtlBinaryBlock, 0 );
		}
		break;
	case AT_TIME:
		{
			DmeTime_t const &_result_ref = pDmAttribute->GetValue<DmeTime_t >();
			DmeTime_t *result = (DmeTime_t *) &_result_ref;
			resultobj = SWIG_NewPointerObj( SWIG_as_voidptr(result), _p_DmeTime_t, 0 );
		}
		break;
	case AT_COLOR:
		{
			Color const &_result_ref = pDmAttribute->GetValue< Color >();
			Color *result = (Color *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_Color, 0 );
		}
		break;
	case AT_VECTOR2:
		{
			Vector2D const &_result_ref = pDmAttribute->GetValue< Vector2D >();
			Vector2D *result = (Vector2D *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_Vector2D, 0 );
		}
		break;
	case AT_VECTOR3:
		{
			Vector const &_result_ref = pDmAttribute->GetValue< Vector >();
			Vector *result = (Vector *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_Vector, 0 );
		}
		break;
	case AT_VECTOR4:
		{
			Vector4D const &_result_ref = pDmAttribute->GetValue< Vector4D >();
			Vector4D *result = (Vector4D *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_Vector4D, 0 );
		}
		break;
	case AT_QANGLE:
		{
			QAngle const &_result_ref = pDmAttribute->GetValue< QAngle >();
			QAngle *result = (QAngle *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_QAngle, 0 );
		}
		break;
	case AT_QUATERNION:
		{
			Quaternion const &_result_ref = pDmAttribute->GetValue< Quaternion >();
			Quaternion *result = (Quaternion *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_Quaternion, 0 );
		}
		break;
	case AT_VMATRIX:
		{
			VMatrix const &_result_ref = pDmAttribute->GetValue< VMatrix >();
			VMatrix *result = (VMatrix *) &_result_ref;
			resultobj = SWIG_NewPointerObj(SWIG_as_voidptr(result), _p_VMatrix, 0 );
		}
		break;
	case AT_ELEMENT_ARRAY:	// For arrays, just return the array
	case AT_INT_ARRAY:
	case AT_FLOAT_ARRAY:
	case AT_BOOL_ARRAY:
	case AT_STRING_ARRAY:
	case AT_VOID_ARRAY:
	case AT_TIME_ARRAY:
	case AT_COLOR_ARRAY:
	case AT_VECTOR2_ARRAY:
	case AT_VECTOR3_ARRAY:
	case AT_VECTOR4_ARRAY:
	case AT_QANGLE_ARRAY:
	case AT_QUATERNION_ARRAY:
	case AT_VMATRIX_ARRAY:
		resultobj = SWIG_NewPointerObj( SWIG_as_voidptr( pDmAttribute ), _p_CDmAttribute, 0 );
		break;
	default:
		break;
	}

	if ( resultobj == NULL )
		Py_RETURN_NONE;

	return resultobj;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void SetCount( CDmAttribute *pDmAttribute, int nCount )
{
	if ( !ArraySanityCheck( pDmAttribute, "SetCount" ) )
		return;

	CDmrGenericArray a( pDmAttribute );
	a.EnsureCount( nCount );
	while ( a.Count() > nCount )
	{
		a.Remove( a.Count() - 1 );
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int insert( CDmAttribute *pDmAttribute, int nIndex, PyObject *pValueObj )
{
	if ( !ArraySanityCheck( pDmAttribute, "SetCount" ) )
		return -1;

	CDmrGenericArray a( pDmAttribute );
	if ( nIndex >= CDmrGenericArray( pDmAttribute ).Count() )
	{
		return append( pDmAttribute, pValueObj );
	}

	int nInsertIndex = nIndex;

	switch ( pDmAttribute->GetType() )
	{
	case AT_BOOL_ARRAY:			{ nInsertIndex = CDmrArray< bool >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_INT_ARRAY:			{ nInsertIndex = CDmrArray< int >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_FLOAT_ARRAY:		{ nInsertIndex = CDmrArray< float >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_COLOR_ARRAY:		{ nInsertIndex = CDmrArray< Color >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_VECTOR2_ARRAY:		{ nInsertIndex = CDmrArray< Vector2D >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_VECTOR3_ARRAY:		{ nInsertIndex = CDmrArray< Vector >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_VECTOR4_ARRAY:		{ nInsertIndex = CDmrArray< Vector4D >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_QANGLE_ARRAY:		{ nInsertIndex = CDmrArray< QAngle >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_QUATERNION_ARRAY:	{ nInsertIndex = CDmrArray< Quaternion >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_VMATRIX_ARRAY:		{ nInsertIndex = CDmrArray< VMatrix >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_STRING_ARRAY:		{ nInsertIndex = CDmrArray< CUtlSymbolLarge >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_VOID_ARRAY:			{ nInsertIndex = CDmrArray< CUtlBinaryBlock >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_TIME_ARRAY:			{ nInsertIndex = CDmrArray< DmeTime_t >( pDmAttribute ).InsertBefore( nIndex ); break; }
	case AT_ELEMENT_ARRAY:		{ nInsertIndex = CDmrElementArray<>( pDmAttribute ).InsertBefore( nIndex ); break; }
	default:
		PyErr_Format( PyExc_TypeError, "CDmAttribute.Get - Unknown Type: %s", pDmAttribute->GetTypeString() );
	}

	__setitem__( pDmAttribute, nInsertIndex, pValueObj );

	return nInsertIndex;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *SaveToString( const char *pszFormat, CDmElement *pDmRoot )
{
	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( !g_pDataModel->Serialize( buf, "keyvalues2", pszFormat, pDmRoot->GetHandle() ) )
	{
		PyErr_Format( PyExc_RuntimeError, "SaveToString: Serialize failed" );
		return NULL;
	}

	return PyString_FromStringAndSize( reinterpret_cast< char * >( buf.Base() ), buf.TellPut() );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CDmElement *RestoreFromString( PyObject *pyString, const char *pszFileHandleName, DmConflictResolution_t nConflictResolution /* = CR_DELETE_NEW */ )
{
	if ( !pyString )
	{
		PyErr_Format( PyExc_RuntimeError, "RestoreFromString: Requires a string to be passed" );
		return NULL;
	}

	if ( PyString_Check( pyString ) )
	{
		char *pszBuf = NULL;
		ssize_t nBufSize = 0;

		PyString_AsStringAndSize( pyString, &pszBuf, &nBufSize );
		if ( pszBuf != NULL && nBufSize > 0 )
		{
			CUtlBuffer buf( pszBuf, nBufSize, CUtlBuffer::READ_ONLY | CUtlBuffer::TEXT_BUFFER );

			DmElementHandle_t hRoot = DMELEMENT_HANDLE_INVALID;
			if ( !g_pDataModel->Unserialize( buf, NULL, NULL, NULL, pszFileHandleName, nConflictResolution, hRoot ) || hRoot == DMELEMENT_HANDLE_INVALID )
			{
				PyErr_Format( PyExc_RuntimeError, "RestoreFromString: Unserialize failed" );
				return NULL;
			}

			return g_pDataModel->GetElement( hRoot );
		}
		else
		{
			PyErr_Format( PyExc_RuntimeError, "RestoreFromString: Couldn't get python string" );
			return NULL;
		}
	}
	else
	{
		PyErr_Format( PyExc_RuntimeError, "RestoreFromString: Requires a string to be passed" );
		return NULL;
	}
}