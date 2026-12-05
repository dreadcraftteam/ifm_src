//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Wrapping of stuff in tier1
//
//=============================================================================

#ifndef TIER1_I
#define TIER1_I

%include "../swig_common/swig_common.i"

%valve_module( tier1, "Tier1" )

%{
#include "tier1/refcount.h"
#include "tier1/timeutils.h"
#include "tier1/uniqueid.h"
#include "tier1/utlvector.h"
#include "tier1/utlsymbol.h"
#include "tier1/utlsymbollarge.h"
#include "color.h"
#include "mathlib/mathlib.h"
#include "mathlib/vector4d.h"
#include "mathlib/vmatrix.h"
%}

%import "misc.i"
%import "mathlib.i"

//-----------------------------------------------------------------------------
// refcount
//-----------------------------------------------------------------------------
%ignore CBaseAutoPtr::operator!;
%include "tier1/refcount.h"


//
// tier1/timeutils.h
//

%ignore DmeTime_t::operator++();
%ignore DmeTime_t::operator--();
%ignore DmeTime_t::operator++( int );
%ignore DmeTime_t::operator--( int );
%ignore operator==( DmeTime_t, DmeTime_t );
%ignore operator!=( DmeTime_t, DmeTime_t );
%ignore operator<( DmeTime_t, DmeTime_t );
%ignore operator>( DmeTime_t, DmeTime_t );
%ignore operator<=( DmeTime_t, DmeTime_t );
%ignore operator>=( DmeTime_t, DmeTime_t );
%ignore operator%( DmeTime_t, DmeTime_t );
%ignore operator+( DmeTime_t, DmeTime_t );
%ignore operator-( DmeTime_t, DmeTime_t );
%ignore operator*( DmeTime_t, float );
%ignore operator*( float, DmeTime_t );
%ignore operator/( DmeTime_t, float );
%ignore operator/( DmeTime_t, DmeTime_t );

%extend DmeTime_t {
	PyObject *__str__()
	{
		return PyString_FromFormat( "%d", $self->GetTenthsOfMS() );
	}

	DmeTime_t __add__( DmeTime_t rhs )	{ return *($self) + rhs; }
	DmeTime_t __sub__( DmeTime_t rhs )	{ return *($self) - rhs; }
	DmeTime_t __mul__( float rhs )		{ return *($self) * rhs; }
	DmeTime_t __div__( float rhs )		{ return *($self) / rhs; }
	DmeTime_t __mod__( DmeTime_t rhs )	{ return *($self) % rhs; }
	bool __eq__( DmeTime_t rhs )		{ return *($self) == rhs; }
	bool __ne__( DmeTime_t rhs )		{ return *($self) != rhs; }
	bool __lt__( DmeTime_t rhs )		{ return *($self) < rhs; }
	bool __gt__( DmeTime_t rhs )		{ return *($self) > rhs; }
	bool __le__( DmeTime_t rhs )		{ return *($self) <= rhs; }
	bool __ge__( DmeTime_t rhs )		{ return *($self) >= rhs; }
}

%include "tier1/timeutils.h"

//
// tier1/uniqueid.h
//

%ignore operator==( const UniqueId_t &, const UniqueId_t & );

%include "tier1/uniqueid.h"

%extend UniqueId_t
{
	int __int__()
	{
		char buf[ BUFSIZ ];
		UniqueIdToString( *( $self ), buf, sizeof( buf ) );

		char *pCur = buf;
		char *pEnd = NULL;
		unsigned long nVal = 0;
		unsigned long nTmp = 0;
		do
		{
			nTmp = strtoul( pCur, &pEnd, 16 );
			nVal += nTmp;
			if ( pCur == pEnd )
			{
				++pCur;
			}
			else
			{
				pCur = pEnd;
			}
		} while ( pCur && *pCur && pEnd && *pEnd );

		return static_cast< int >( nVal );
	}

	PyObject *__str__()
	{
		char buf[ BUFSIZ ];
		UniqueIdToString( *( $self ), buf, sizeof( buf ) );
		return PyString_FromString( buf );
	}
}

//
// CUtlVector
//

template< class T, class A = CUtlMemory<T> >
class CUtlVector
{
	typedef A CAllocator;
public:
	typedef T ElemType_t;

	// constructor, destructor
	CUtlVector( int growSize = 0, int initSize = 0 );
	CUtlVector( T* pMemory, int allocationCount, int numElements = 0 );
	~CUtlVector();

	// Copy the array.
	CUtlVector<T, A>& operator=( const CUtlVector<T, A> &other );

	// element access
	const T& Element( int i );
	const T& Head();
	const T& Tail();

	// For operator[]
	%extend {
		int __len__()
		{
			return $self->Count();
		}

		const T &__getitem__( int i )
		{
			if ( i < 0 || i >= $self->Count() )
				SWIG_exception_fail( SWIG_IndexError, "Vector.Get" );

			return $self->Element( i );

			fail:

			static const T t;
			return t;
		}

		void __setitem__( int i, const T &val )
		{
			if ( i < 0 || i >= $self->Count() )
				SWIG_exception_fail( SWIG_IndexError, "CUtlVector.Set" );

			$self->operator[]( i ) = val;

			fail:

			return;
		}

		void __delitem__( int i )
		{
			if ( i < 0 || i >= $self->Count() )
				SWIG_exception_fail( SWIG_IndexError, "CUtlVector.Delete" );

			$self->Remove( i );

			fail:

			return;
		}
	};

	// Gets the base address (can change when adding elements!)
	T* Base()								{ return m_Memory.Base(); }
	const T* Base() const					{ return m_Memory.Base(); }

	// Returns the number of elements in the vector
	int Count() const;

	// Is element index valid?
	bool IsValidIndex( int i ) const;
	static int InvalidIndex();

	// Adds an element, uses default constructor
	int AddToHead();
	int AddToTail();
	int InsertBefore( int elem );
	int InsertAfter( int elem );

	// Adds an element, uses copy constructor
	int AddToHead( const T& src );
	int AddToTail( const T& src );
	int InsertBefore( int elem, const T& src );
	int InsertAfter( int elem, const T& src );

	// Adds multiple elements, uses default constructor
	int AddMultipleToHead( int num );
	int AddMultipleToTail( int num, const T *pToCopy=NULL );
	int InsertMultipleBefore( int elem, int num, const T *pToCopy=NULL );	// If pToCopy is set, then it's an array of length 'num' and
	int InsertMultipleAfter( int elem, int num );

	// Calls RemoveAll() then AddMultipleToTail.
	void SetSize( int size );
	void SetCount( int count );

	// Calls SetSize and copies each element.
	void CopyArray( const T *pArray, int size );

	// Fast swap
	void Swap( CUtlVector< T, A > &vec );

	// Add the specified array to the tail.
	int AddVectorToTail( CUtlVector<T, A> const &src );

	// Finds an element (element needs operator== defined)
	int Find( const T& src ) const;

	bool HasElement( const T& src ) const;

	// Makes sure we have enough memory allocated to store a requested # of elements
	void EnsureCapacity( int num );

	// Makes sure we have at least this many elements
	void EnsureCount( int num );

	// Element removal
	void FastRemove( int elem );	// doesn't preserve order
	void Remove( int elem );		// preserves order, shifts elements
	bool FindAndRemove( const T& src );	// removes first occurrence of src, preserves order, shifts elements
	void RemoveMultiple( int elem, int num );	// preserves order, shifts elements
	void RemoveAll();				// doesn't deallocate memory

	// Memory deallocation
	void Purge();

	// Purges the list and calls delete on each element in it.
	// Can't instantiate this function on non-class types
	// void PurgeAndDeleteElements();

	// Compacts the vector to the number of elements actually in use
	void Compact();

	// Set the size by which it grows when it needs to allocate more memory.
	void SetGrowSize( int size )			{ m_Memory.SetGrowSize( size ); }

	int NumAllocated() const;	// Only use this if you really know what you're doing!

	void Sort( int (*pfnCompare)(const T *, const T *) );

#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, char *pchName );		// Validate our internal structures
#endif // DBGFLAG_VALIDATE
};

// utlstring
%ignore CUtlBinaryBlock::operator[];
%ignore CUtlString::operator const char *;
%ignore CUtlString::SetDirect;
%ignore CUtlString::operator+;
%ignore CUtlString::Slice;
%ignore CUtlString::Left;
%ignore CUtlString::Right;
%ignore CUtlString::Replace;
%ignore CUtlString::AbsPath;
%ignore CUtlString::UnqualifiedFilename;
%ignore CUtlString::DirName;
%ignore CUtlString::PathJoin;

%include "tier1/utlstring.h"

%extend CUtlBinaryBlock
{
	int __len__()
	{
		return $self->Length();
	}

	const unsigned char __getitem__( int i )
	{
		if ( i < 0 || i >= $self->Length() )
			SWIG_exception_fail( SWIG_IndexError, "CUtlBinaryBlock.Get" );

		return $self->operator[]( i );

	fail:
		return 0;
	}

	void __setitem__( int i, unsigned char val )
	{
		if ( i < 0 || i >= $self->Length() )
			SWIG_exception_fail( SWIG_IndexError, "CUtlBinaryBlock.Set" );

		$self->Set( &val, 1 );

	fail:

		return;
	}
}

//-----------------------------------------------------------------------------
// utlsymbol
//-----------------------------------------------------------------------------

%rename(AsUtlSymId_t) operator UtlSymId_t const;
%warnfilter( 361 );
%rename(AsUtlSymLargeId_t) operator UtlSymLargeId_t const;

%include "tier1/utlsymbol.h"
%include "tier1/utlsymbollarge.h"


// templates

%define TEMPLATE_ATTRIBUTE_WRAP( T, U )
// Element is special
%template( T ## Int ) U< int >;
%template( T ## Float ) U< float >;
%template( T ## Bool ) U< bool >;
// String is special
%template( T ## Void ) U< CUtlBinaryBlock >;
%template( T ## Time ) U< DmeTime_t >;
%template( T ## Color ) U< Color >;
%template( T ## Vector2 ) U< Vector2D >;
%template( T ## Vector ) U< Vector >;
%template( T ## Vector4 ) U< Vector4D >;
%template( T ## QAngle ) U< QAngle >;
%template( T ## Quaternion ) U< Quaternion >;
%template( T ## VMatrix ) U< VMatrix >;

%enddef

TEMPLATE_ATTRIBUTE_WRAP( CUtlVector, CUtlVector )

// Handle special cases

%template( CUtlVectorString ) CUtlVector< CUtlString >;
//%template( CUtlVectorElement ) CUtlVector< DmElementHandle_t >;

#endif // TIER1_I
