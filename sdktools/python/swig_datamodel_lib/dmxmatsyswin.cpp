//===== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose: 
//
//=============================================================================


// Valve includes
#include "movieobjects/dmedag.h"
#include "mdlobjects/dmematsysroot.h"


// Local includes
#include "dmxmatsyswin.h"
#include "matsyswin.h"


// Last include
#include "tier0/memdbgon.h"



//=============================================================================
// CDmxMatSysWin
//=============================================================================
//----------------------------------------------------------------------------
// Material System Window Interface
//----------------------------------------------------------------------------
class CDmxMatSysWin : public IDmxMatSysWin
{
public:
	CDmxMatSysWin( long hWnd, int nWidth, int nHeight );
	virtual ~CDmxMatSysWin();

	virtual void Draw( CDmeDag *pDmeDag );
	virtual void OnSize( int nWidth, int nHeight );
	virtual Camera_t &Camera();

protected:
	IMatSysWin *m_pMatSysWin;
};


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
CDmxMatSysWin::CDmxMatSysWin( long hWnd, int nWidth, int nHeight )
: m_pMatSysWin( IMatSysWin::Create( hWnd, nWidth, nHeight ) )
{
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
CDmxMatSysWin::~CDmxMatSysWin()
{
	IMatSysWin::Destroy( m_pMatSysWin );
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CDmxMatSysWin::Draw( CDmeDag *pDmeDag )
{
	m_pMatSysWin->BeginDraw();

	if ( pDmeDag )
	{
		pDmeDag->Draw();
	}

	m_pMatSysWin->EndDraw();
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CDmxMatSysWin::OnSize( int nWidth, int nHeight )
{
	m_pMatSysWin->OnSize( nWidth, nHeight );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
Camera_t &CDmxMatSysWin::Camera()
{
	return m_pMatSysWin->Camera();
}


//=============================================================================
// IDmxMatSysWin
//=============================================================================
//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
IDmxMatSysWin *IDmxMatSysWin::Create( long hWnd, int nWidth, int nHeight )
{
	return new CDmxMatSysWin( hWnd, nWidth, nHeight );
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void IDmxMatSysWin::Destroy( IDmxMatSysWin *pIDmxMatSysWin )
{
	if ( pIDmxMatSysWin )
	{
		delete pIDmxMatSysWin;
	}
}