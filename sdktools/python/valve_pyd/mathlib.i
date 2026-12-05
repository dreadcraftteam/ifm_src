//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
//
//
//=============================================================================

#ifndef MATHLIB_I
#define MATHLIB_I

%include "../swig_common/swig_common.i"
%valve_module( mathlib, "mathlib" )

%{
#include "mathlib/mathlib.h"
#include "mathlib/vector.h"
#include "mathlib/vector2d.h"
#include "mathlib/vector4d.h"
#include "mathlib/vmatrix.h"
#include "mathlib/camera.h"
#include "mathlib/vplane.h"
#include "mathlib/ssemath.h"

float ZeroEpsilon( float flValue )
{
	if ( fabs( flValue ) < 1.0e-4 )
		return 0.0f;
	
	return flValue;
}
%}


%define RESTRICT
%enddef

%define ALIGN16_POST
%enddef

%ignore DECLARE_BYTESWAP_DATADESC();

%warnfilter( 314 );
//
//  mathlib/mathlib.h
//

%ignore RandomVector( vec_t, vec_t );
%ignore matrix3x4_t::operator[]( int );
%ignore matrix3x4_t::operator[]( int ) const;
// This is not defined!!!
%ignore ConcatRotations( const matrix3x4_t &, const matrix3x4_t &, matrix3x4_t & );

%define __cdecl
%enddef

%include "mathlib/mathlib.h"

%extend matrix3x4_t
{
	int __len__()
	{
		return 12;
	}
	
	float __getitem__( int i )
	{
		if ( i < 0 || i > 11 )
			SWIG_exception_fail( SWIG_IndexError, "matrix3x4_t.Get" );
		
		return *( $self->Base() + i );
		
		fail:
		
		return 0;
	}
	
	void __setitem__( int i, float f )
	{
		if ( i < 0 || i > 11 )
			SWIG_exception_fail( SWIG_IndexError, "matrix3x4_t.Set" );
		
		*( $self->Base() + i ) = f;
		
		fail:
		
		return;
	}
	
	void __delitem__( int i )
	{
		SWIG_exception_fail( SWIG_TypeError, "matrix3x4_t.Delete" );
		
		fail:
		
		return;
	}
	
	PyObject *__str__()
	{
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "[ < %7.3f, %7.3f, %7.3f, %7.3f >\n  < %7.3f, %7.3f, %7.3f, %7.3f >\n  < %7.3f, %7.3f, %7.3f, %7.3f > ]",
			ZeroEpsilon( $self->m_flMatVal[0][0] ), ZeroEpsilon( $self->m_flMatVal[0][1] ), ZeroEpsilon( $self->m_flMatVal[0][2] ), ZeroEpsilon( $self->m_flMatVal[0][3] ),
			ZeroEpsilon( $self->m_flMatVal[1][0] ), ZeroEpsilon( $self->m_flMatVal[1][1] ), ZeroEpsilon( $self->m_flMatVal[1][2] ), ZeroEpsilon( $self->m_flMatVal[1][3] ),
			ZeroEpsilon( $self->m_flMatVal[2][0] ), ZeroEpsilon( $self->m_flMatVal[2][1] ), ZeroEpsilon( $self->m_flMatVal[2][2] ), ZeroEpsilon( $self->m_flMatVal[2][3] ) );
			
		return PyString_FromString( buf );
	}
	
	Vector XAxis()
	{
		return Vector( $self->m_flMatVal[0][0], $self->m_flMatVal[1][0], $self->m_flMatVal[2][0] );
	}
	
	Vector YAxis()
	{
		return Vector( $self->m_flMatVal[0][1], $self->m_flMatVal[1][1], $self->m_flMatVal[2][1] );
	}
	
	Vector ZAxis()
	{
		return Vector( $self->m_flMatVal[0][2], $self->m_flMatVal[1][2], $self->m_flMatVal[2][2] );
	}
}

//
// mathlib/vector.h
//

%ignore operator*( float fl, const Vector & );
%ignore operator==( float const *, const Vector & );
%ignore operator==( const Vector &, float const * );
%ignore operator!=( float const *, const Vector &);
%ignore operator!=( const Vector &, float const * );

%ignore Vector::operator[]( int );
%ignore Vector::operator[]( int ) const;
%ignore Vector::operator=( const Vector & );
%ignore Vector::operator VectorByValue &();
%ignore Vector::operator const VectorByValue &() const;
%ignore VectorAligned::operator new;
%ignore VectorAligned::operator new[];
%ignore VectorAligned::operator delete;
%ignore VectorAligned::operator delete[];
%ignore QuaternionAligned::operator new;
%ignore QuaternionAligned::operator new[];
%ignore QuaternionAligned::operator delete;
%ignore QuaternionAligned::operator delete[];
%ignore QuaternionAligned::operator Quaternion*;
%ignore QuaternionAligned::operator const Quaternion*;

%extend Vector
{
	int __len__()
	{
		return 3;
	}
	
	float __getitem__( int i )
	{
		if ( i < 0 || i > 2 )
			SWIG_exception_fail( SWIG_IndexError, "Vector.Get" );
		
		return $self->operator[]( i );
		
		fail:
		
		return 0;
	}
	
	void __setitem__( int i, float f )
	{
		if ( i < 0 || i > 2 )
			SWIG_exception_fail( SWIG_IndexError, "Vector.Set" );
		
		$self->operator[]( i ) = f;
		
		fail:
		
		return;
	}
	
	void __delitem__( int i )
	{
		SWIG_exception_fail( SWIG_TypeError, "Vector.Delete" );
		
		fail:
		
		return;
	}
}

%ignore ShortVector::operator[]( int );
%ignore ShortVector::operator[]( int ) const;

%ignore IntVector4D::operator[]( int );
%ignore IntVector4D::operator[]( int ) const;

%ignore TableVector::operator[]( int );
%ignore TableVector::operator[]( int ) const;
%ignore TableVector::operator Vector &();
%ignore TableVector::operator const Vector &() const;

%ignore VectorAligned::operator=( const Vector & );

%ignore Quaternion::operator[]( int );
%ignore Quaternion::operator[]( int ) const;

%ignore QuaternionAligned::operator=( const Quaternion & );

%ignore RadianEuler::operator[]( int );
%ignore RadianEuler::operator[]( int ) const;

%ignore QAngle::operator[]( int );
%ignore QAngle::operator[]( int ) const;
%ignore QAngle::operator=( const QAngle & );
%ignore QAngle::operator QAngleByValue &();
%ignore QAngle::operator const QAngleByValue &() const;
%ignore operator*( float, const QAngle & );

%include "mathlib/vector.h"

%extend Vector {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "< %g, %g, %g >", $self->x, $self->y, $self->z );
		return PyString_FromString( buf );
	}
}

%extend QAngle {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "< %g, %g, %g >", $self->x, $self->y, $self->z );
		return PyString_FromString( buf );
	}
}

%extend Quaternion {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		const RadianEuler e( *($self) );
		sprintf_s( buf, sizeof( buf ), "< %g, %g, %g, %g > E< %g, %g, %g >", $self->x, $self->y, $self->z, $self->w, RAD2DEG( e.x ), RAD2DEG( e.y ), RAD2DEG( e.z ) );
		return PyString_FromString( buf );
	}
	
	bool operator==( const Quaternion &rhs )
	{
		return QuaternionsAreEqual( *($self), rhs, 1.0e-5 );
	}
	
	Quaternion operator*( const Quaternion &rhs )
	{
		// Return quaternion multiplied by rhs quaternion, same as * Mult function
		Quaternion qTmp;
		QuaternionMult( *($self), rhs, qTmp );
		return qTmp;
	}
	
	Quaternion Mult( const Quaternion &rhs )
	{
		// Return quaternion multiplied by rhs quaternion, same as * operator
		Quaternion qTmp;
		QuaternionMult( *($self), rhs, qTmp );
		return qTmp;
	}
	
	Quaternion Inverse()
	{
		// Return the inverse of the quaternion, self is not modified
		Quaternion qTmp;
		QuaternionInvert( *($self), qTmp );
		return qTmp;
	}
	
	Quaternion Invert()
	{
		// Invert the quaternion in place, return copy of self
		Quaternion qTmp;
		QuaternionInvert( *($self), qTmp );
		*($self) = qTmp;
		return *($self);
	}
	
	Quaternion Normal()
	{
		// Return the Normal of the quaternion, self is not modified
		Quaternion qTmp = *($self);
		QuaternionNormalize( qTmp );
		return qTmp;
	}
	
	float Normalize()
	{
		// Normalize the quaternion in place, return copy of self
		return QuaternionNormalize( *($self) );
	}
	
	Quaternion Slerp( const Quaternion &q, float flT )
	{
		// Return the linearaly interpolated quaternion between slf and q and paramater flT [0, 1]
		Quaternion qTmp;
		QuaternionSlerp( *($self), q, flT, qTmp );
		return qTmp;
	}
	
	Quaternion Exp()
	{
		// Return the exponent of the quaternion, self is not modified
		Quaternion qTmp;
		QuaternionExp( *($self), qTmp );
		return qTmp;
	}
	
	Quaternion Ln()
	{
		// Return the natural logarithm of the quaternion, self is not modified
		Quaternion qTmp;
		QuaternionLn( *($self), qTmp );
		return qTmp;
	}
	
	void SetIdentity()
	{
		// Sets the quaternion to the identity quaternion
		*($self) = quat_identity;
	}
	
	Quaternion Identity()
	{
		// Returns a copy of the identity quaternion, self is not modified
		return quat_identity;
	}
	
	Quaternion operator=( const QAngle &a )
	{
		AngleQuaternion( a, *$(self) );
		return *($self);
	}
	
	RadianEuler AsQAngle()
	{
		// Return the "Quake Angle" version of the Quaternion
		QAngle a;
		QuaternionAngles( *($self), a );
		return a;
	}
	
	Quaternion operator=( const RadianEuler &e )
	{
		AngleQuaternion( e, *$(self) );
		return *($self);
	}
	
	RadianEuler AsRadianEuler()
	{
		// Return the X,Y,Z Euler rotation version of the Quaternion
		RadianEuler e;
		QuaternionAngles( *($self), e );
		return e;
	}
	
	Quaternion operator=( const matrix3x4_t &m )
	{
		MatrixQuaternion( m, *$(self) );
		return *($self);
	}
	
	matrix3x4_t AsMatrix()
	{
		// Return the matrix version of the quaternion
		matrix3x4_t m;
		QuaternionMatrix( *($self), m );
		return m;
	}
}

%extend RadianEuler {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		const float flTolerance = 1.0e-6;
		float flVals[3] = { 0.0f, 0.0f, 0.0f };
		for ( int i = 0; i < ARRAYSIZE( flVals ); ++i )
		{
			flVals[i] = RAD2DEG( $self->operator[]( i ) );
			if ( fabs( flVals[i] ) < flTolerance )
			{
				flVals[i] = 0.0f;
			}
		}
		sprintf_s( buf, sizeof( buf ), "< %g, %g, %g >", flVals[0], flVals[1], flVals[2] );
		return PyString_FromString( buf );
	}
}

//
// mathlib/vector2d.h
//

%ignore Vector2D::operator[]( int );
%ignore Vector2D::operator[]( int ) const;
%ignore Vector2D::operator=( const Vector2D & );
%define vec2_origin(0,0)
vec2_origin
%enddef
%define vec2_invalid( FLT_MAX, FLT_MAX )
vec2_origin
%enddef
%ignore operator*( float, const Vector2D & );
%ignore Vector2D::Cross;						// Not implemented

%extend Vector2D {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "< %g, %g >", $self->x, $self->y );
		return PyString_FromString( buf );
	}
}

%include "mathlib/vector2d.h"

//
// mathlib/vector4d.h
//

%ignore Vector4D::operator[]( int );
%ignore Vector4D::operator[]( int ) const;
%ignore Vector4D::operator=( const Vector4D & );

%extend Vector4D {
	PyObject *__str__()
	{
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "< %g, %g, %g, %g >", $self->x, $self->y, $self->z, $self->w );
		return PyString_FromString( buf );
	}
}

class Vector4D					
{
public:
	vec_t x, y, z, w;

	Vector4D(void);
	Vector4D(vec_t X, vec_t Y, vec_t Z, vec_t W);
	Vector4D(const float *pFloat);
	void Init(vec_t ix=0.0f, vec_t iy=0.0f, vec_t iz=0.0f, vec_t iw=0.0f);
	bool IsValid() const;
	vec_t operator[](int i) const;
	vec_t& operator[](int i);
	inline vec_t* Base();
	inline vec_t const* Base() const;
	Vector& AsVector3D();
	Vector const& AsVector3D() const;
	Vector2D& AsVector2D();
	Vector2D const& AsVector2D() const;
	void Random( vec_t minVal, vec_t maxVal );
	bool operator==(const Vector4D& v) const;
	bool operator!=(const Vector4D& v) const;	
	Vector4D&	operator+=(const Vector4D &v);			
	Vector4D&	operator-=(const Vector4D &v);		
	Vector4D&	operator*=(const Vector4D &v);			
	Vector4D&	operator*=(float s);
	Vector4D&	operator/=(const Vector4D &v);		
	Vector4D&	operator/=(float s);					
	void	Negate(); 
	vec_t	Length() const;
	vec_t	LengthSqr(void) const;
	bool IsZero( float tolerance = 0.01f ) const;
	vec_t	DistTo(const Vector4D &vOther) const;
	vec_t	DistToSqr(const Vector4D &vOther) const;		
	void	CopyToArray(float* rgfl) const;	
	void	MulAdd(Vector4D const& a, Vector4D const& b, float scalar);	
	vec_t	Dot(Vector4D const& vOther) const;			
	Vector4D(Vector4D const& vOther);
	Vector4D& operator=( Vector4D const& src );
};

//
// mathlib/vmatrix.h
//

%ignore VMatrix::operator[]( int );
%ignore VMatrix::operator[]( int ) const;
%ignore VMatrix::operator=( const VMatrix & );

%extend VMatrix {
	PyObject *__str__()
	{
		const float *m = $self->Base();
		char buf[ 1024 ];
		sprintf_s( buf, sizeof( buf ), "[ [ %g, %g, %g, %g ], [ %g, %g, %g, %g ], [ %g, %g, %g, %g ], [ %g, %g, %g, %g ] ]",
		m[0],  m[1],  m[2],  m[3],
		m[4],  m[5],  m[6],  m[7],
		m[8],  m[9],  m[10], m[11],
		m[12], m[13], m[14], m[15] );
		return PyString_FromString( buf );
	}
}

%include "mathlib/vmatrix.h"

%include "mathlib/camera.h"

%include "mathlib/vplane.h"

//
// These aren't defined
//
%ignore	FourVectors::TransformManyBy;
%warnfilter(509) SubFloat;	// shadowed
%warnfilter(509) SubInt;	// shadowed
%warnfilter(503);

%ignore intx4::operator[];
%ignore intx4::operator[] const;

%ignore FourVectors::operator[];
%ignore FourVectors::operator[] const;

%rename(_in) in;

%include "mathlib/ssemath.h"

#endif // MATHLIB_H
