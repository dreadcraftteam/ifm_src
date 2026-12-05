//===== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================

#ifndef DMXMATSYSWININT_H
#define DMXMATSYSWININT_H


#ifdef _WIN32
#pragma once
#endif


// Valve includes
#include "mathlib/camera.h"
#include "mathlib/mathlib.h"
#include "movieobjects/dmedag.h"


//----------------------------------------------------------------------------
// Dmx Material System Window Interface
//----------------------------------------------------------------------------
class IDmxMatSysWin
{
public:
	virtual ~IDmxMatSysWin() {}

	virtual void Draw( CDmeDag *pDmeDag ) = 0;
	virtual void OnSize( int nWidth, int nHeight ) = 0;
	virtual Camera_t &Camera() = 0;

	static IDmxMatSysWin *Create( long hWnd, int nWidth, int nHeight );
	static void Destroy( IDmxMatSysWin *pIDmxMatSysWin );
};


#endif // #ifdef DMXMATSYSWININT_H