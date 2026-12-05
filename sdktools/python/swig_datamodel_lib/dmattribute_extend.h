//======= Copyright © 1996-2008, Valve Corporation, All rights reserved. ======
//
// Extension of CDmAttribute class for swig
//
//=============================================================================

#ifndef DMATTRIBUTE_EXTEND_H
#define DMATTRIBUTE_EXTEND_H

#ifndef SWIG

int __len__( const CDmAttribute *pDmAttribute );
PyObject *__getitem__( const CDmAttribute *pDmAttibute, int nIndex );
void __setitem__( CDmAttribute *pDmAttibute, int nIndex, PyObject *pValueObj );
void __delitem__( CDmAttribute *pDmAttibute, int nIndex );
int count( const CDmAttribute *pDmAttibute );
int append( CDmAttribute *pDmAttibute, PyObject *pValueObj );
PyObject *GetValue( CDmAttribute *pDmAttribute );
void SetCount( CDmAttribute *pDmAttribute, int nCount );
int insert( CDmAttribute *pDmAttibute, int nIndex, PyObject *pValueObj );

#endif // #ifndef SWIG

#ifdef SWIG

%extend CDmAttribute
{
	// Python interface
	PyObject *__str__()
	{
		if ( !$self )
			Py_RETURN_NONE;

		return PyString_FromFormat( "DMX Attribute \"%s\" (%s)",
			$self->GetName(), $self->GetTypeString() );
	}
	
	int __len__()
	{
		return __len__( $self );
	}

	PyObject *__getitem__( int nIndex )
	{
		return __getitem__( $self, nIndex );
	}

	void __setitem__( int nIndex, PyObject *pValueObj )
	{
		__setitem__( $self, nIndex, pValueObj );
	}

	void __delitem__( int nIndex )
	{
		__delitem__( $self, nIndex );
	}

	void remove( int nIndex )
	{
		__delitem__( $self, nIndex );
	}

	int count()
	{
		return count( $self );
	}

	int append( PyObject *pValueObj )
	{
		return append( $self, pValueObj );
	}
	
	int insert( int nIndex, PyObject *pValueObj )
	{
		return insert( $self, nIndex, pValueObj );
	}

	// Valve interface
	bool IsArray() const
	{
		if ( !$self )
			return false;

		return IsArrayType( $self->GetType() );
	}

	int Count() const
	{
		return __len__( $self );
	}

	void SetCount( int nCount )
	{
		return SetCount( $self, nCount );
	}

	int AddToTail( PyObject *pValueObj )
	{
		return append( $self, pValueObj );
	}

	void InsertBefore( int nIndex, PyObject *pValueObj )
	{
		insert( $self, nIndex, pValueObj );
	}

	void AddToHead( PyObject *pValueObj )
	{
		insert( $self, 0, pValueObj );
	}

	PyObject *GetValue()
	{
		return GetValue( $self );
	}

	void SetValue( const char *pString )
	{
		if ( !$self )
			return;

		$self->SetValueFromString( pString );
	}
}

#endif // #ifdef SWIG

#endif // DMATTRIBUTE_EXTEND_H
