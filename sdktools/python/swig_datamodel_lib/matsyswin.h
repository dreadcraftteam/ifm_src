//===== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================

#ifndef MATSYSWININT_H
#define MATSYSWININT_H


#ifdef _WIN32
#pragma once
#endif


// Valve includes
#include "color.h"
#include "mathlib/camera.h"
#include "mathlib/mathlib.h"


//----------------------------------------------------------------------------
// Material System Window Interface
//----------------------------------------------------------------------------
class IMatSysWin
{
public:
	virtual ~IMatSysWin() {}

	virtual void BeginDraw() = 0;
	virtual void EndDraw() = 0;
	virtual void OnSize( int nWidth, int nHeight ) = 0;
	virtual Camera_t &Camera() = 0;

	virtual void SetBackgroundColor( const Color &cBackgroundColor ) = 0;
	virtual Color GetBackgroundColor() const = 0;

	virtual void SetDrawGroundPlane( bool bDrawGroundPlane ) = 0;
	virtual bool GetDrawGroundPlane() const = 0;

	virtual void SetDrawAxis( bool bDrawGroundPlane ) = 0;
	virtual bool GetDrawAxis() const = 0;

	virtual void SetAxisLength( float flAxisLength ) = 0;
	virtual float GetDrawAxisLength() const = 0;

	static IMatSysWin *Create( long hWnd, int nWidth, int nHeight );
	static void Destroy( IMatSysWin *pIMatSysWin );
};


#endif // #ifdef MATSYSWININT_H