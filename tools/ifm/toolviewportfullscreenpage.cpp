//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "ToolViewportFullscreenPage.h"
#include "vgui/ISurface.h"
#include "ClipPlayer.h"
#include "TimeCode.h"
#include "ClipScrubber.h"
#include "viewportarea.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
//
// Version of the tool viewport which is in a tool window
//
//-----------------------------------------------------------------------------
CToolViewportFullscreenPage::CToolViewportFullscreenPage( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName, true )
{
	MakePopup();
	LoadControlSettings( "resource/BxFullscreenViewport.res" );
	SetControlsVisible( m_bFullscreenControlsVisible );
}

CToolViewportFullscreenPage::~CToolViewportFullscreenPage()
{
}

void CToolViewportFullscreenPage::SetControlsVisible( bool bVisible )
{
	m_pPlayer->SetVisible( bVisible );
	m_pTimeCode->SetVisible( bVisible );
	m_pScrubber->SetVisible( bVisible );
	m_pActiveClipText->SetVisible( bVisible );
	m_pActiveCameraText->SetVisible( bVisible );
	m_pActiveClipTextLabel->SetVisible( bVisible );
	m_pActiveCameraTextButton->SetVisible( bVisible );
}

void CToolViewportFullscreenPage::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	vgui::Panel *pParent = GetParent();
	pParent->GetSize( w, h );
	SetBounds( 0, 0, w, h );
	m_pViewportArea->SetBounds( 0, 0, w, h );
}

void CToolViewportFullscreenPage::OnFullscreenControls()
{
	BaseClass::OnFullscreenControls();
	SetControlsVisible( m_bFullscreenControlsVisible );
}
