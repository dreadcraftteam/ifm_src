//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "3dcameratool.h"
#include "MovieDoc.h"
#include "viewportarea.h"
#include "toolviewportbase.h"
#include "DmePuppet.h"
#include "sfm_renderutils.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetransform.h"
#include "vgui_controls/TextImage.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui/IVGui.h"

using namespace vgui;

static const int SELECTION_MAX_PIXEL_DISTANCE = 20;

ConVar sfm_movespeed( "sfm_movespeed", "100", FCVAR_ARCHIVE, "Camera movement speed." );
ConVar sfm_orbitspeed( "sfm_orbitspeed", "0.333", FCVAR_ARCHIVE, "Camera orbit scale." );
ConVar sfm_rotatespeed( "sfm_rotatespeed", "0.1", FCVAR_ARCHIVE, "Camera rotation scale." );

C3DCameraTool::C3DCameraTool( CViewPortArea *pViewPortArea, bool bFullScreen ) :
	BaseClass( pViewPortArea, bFullScreen ),
	m_CameraHelper( this ),
	m_bSelecting( false ),
	m_pHighlightPuppet( NULL ),
	m_pLabel( NULL ),
	m_PuppetLocatorColor( 192, 192, 208, 128 ),
	m_PuppetHighlightColor( 32, 192, 32, 255 )
{
	m_pLabel = new TextImage( "" );
}


C3DCameraTool::~C3DCameraTool()
{
	delete m_pLabel;
}

void C3DCameraTool::Init()
{
	BaseClass::Init();
}

void C3DCameraTool::Shutdown()
{
	BaseClass::Shutdown();
}

void C3DCameraTool::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	if ( m_pLabel )
	{
		m_pLabel->SetFont( pScheme->GetFont( "DefaultSmallDropShadow" ) );
	}

	m_PuppetLocatorColor   = pScheme->GetColor( "SFM.TransformToolSelectPreviewColor",  Color( 192, 192, 208, 128 ) );
	m_PuppetHighlightColor = pScheme->GetColor( "SFM.TransformToolAddSelectionColor",	Color( 32,  192,  32, 255 ) );
}

char const *C3DCameraTool::GetToolName()
{
	return "#SFM_3D_CameraTool";
}

char const *C3DCameraTool::IconFile()
{
	return "tools/ifm/icon_3d_camera";
}

HCursor	C3DCameraTool::GetCursor()
{
	HCursor cursor;
	bool set = m_CameraHelper.GetCursor( cursor );
	if ( set )
		return cursor;
	return BaseClass::GetCursor();
}


void C3DCameraTool::ToolThink()
{
	BaseClass::ToolThink();


	bool bCtrlDown = ( input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL) );

	// Enter selection mode only if control is down and there is no current
	// manipulation, exit selection mode whenever control is not being held.
	if ( !bCtrlDown )
	{
		m_bSelecting = false;
	}
	else if ( bCtrlDown && !IsBeingManipulated() )
	{
		m_bSelecting = true;
	}

	if ( m_bSelecting )
	{
		// Get the active list of puppets from the document
		UpdatePuppetList();

		// Update the currently highlighted puppet based on the mouse position
		UpdatePuppetHighlight();
	}
	else
	{
		m_CameraHelper.Think();
	}

}


void C3DCameraTool::Paint()
{
	BaseClass::Paint();

	// Don't do anything special if not selecting
	if ( m_bSelecting == false )
		return;

	// Display locators for all of the selecatable puppets
	int nPuppets = m_PuppetList.Count();
	for ( int iPuppet = 0; iPuppet < nPuppets; ++iPuppet )
	{
		CDmePuppet *pPuppet = m_PuppetList[ iPuppet ];
		DrawPuppetLocator( pPuppet, m_PuppetLocatorColor, false );
	}

	// Draw the currently highlighted puppet
	DrawPuppetLocator( m_pHighlightPuppet, m_PuppetHighlightColor, true );
}


void C3DCameraTool::OnMouseDoublePressed( MouseCode code )
{
	if ( m_bSelecting == false )
	{
		m_CameraHelper.OnMouseDoublePressed( code );
	}
}

void C3DCameraTool::OnMousePressed( MouseCode code )
{
	// Allow the base viewport tool class to handle mouse clicks 
	BaseClass::OnMousePressed( code );

	if ( m_bSelecting  )
	{
		if ( m_pHighlightPuppet )
		{
			CDmeDag *pDag = m_pHighlightPuppet->GetDmeModel();
			if ( pDag )
			{
				g_pMovieMaker->ShowElementInProperties( pDag );
			}
		}
	}
	else
	{
		m_CameraHelper.OnMousePressed( code );
	}
}

void C3DCameraTool::OnMouseReleased( MouseCode code )
{
	if ( m_bSelecting == false )
	{
		m_CameraHelper.OnMouseReleased( code );
	}
}

void C3DCameraTool::OnMouseWheeled( int delta )
{
	if ( m_bSelecting == false )
	{
		m_CameraHelper.OnMouseWheeled( delta );
	}
}

void C3DCameraTool::OnKeyCodeTyped( KeyCode code )
{
	m_CameraHelper.OnKeyCodeTyped( code );
}

void C3DCameraTool::OnKillFocus()
{
	m_CameraHelper.OnKillFocus();
}

bool C3DCameraTool::IsBeingManipulated() const
{
	return m_CameraHelper.HasMouseFocus();
}


//-----------------------------------------------------------------------------
// Update the list of active puppets. The Camera tool stores a local copy of 
// the puppet list because it used in both selection and display, so having
// a local copy means it doesn't have to be retrieved multiple times. 
// Additionally, it doesn't have to re-allocate the space for a local copy
// of the puppet list each frame unless there are more puppets than before.
//-----------------------------------------------------------------------------
void C3DCameraTool::UpdatePuppetList()
{
	CMovieDoc *pMovieDoc = m_pArea->GetDocument();

	if ( pMovieDoc )
	{
		int nPuppets = pMovieDoc->GetPuppetCount();
		m_PuppetList.SetCount( nPuppets );
		pMovieDoc->GetPuppets( m_PuppetList.Base(), m_PuppetList.Count() );
	}
}


//-----------------------------------------------------------------------------
// Update the currently highlighted puppet based on the current mouse position.
// The nearest is puppet selection location is found instead of testing to see
// if the mouse is specifically over a locater to make selection easier.
//-----------------------------------------------------------------------------
void C3DCameraTool::UpdatePuppetHighlight()
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	m_pHighlightPuppet = FindNearestPuppet( mx, my, SELECTION_MAX_PIXEL_DISTANCE );
}


//-----------------------------------------------------------------------------
// Find the puppet who's selection point is nearest to the specified location 
// in screen space. 
//-----------------------------------------------------------------------------
CDmePuppet *C3DCameraTool::FindNearestPuppet( int x, int y, float flMaxDist )
{
	CDmePuppet *pClosestPuppet = NULL;
	float flMinDist = flMaxDist;
	int nPuppets = m_PuppetList.Count();

	for ( int iPuppet = 0; iPuppet < nPuppets; ++iPuppet )
	{
		CDmePuppet *pPuppet = m_PuppetList[ iPuppet ];

		// Determine if the puppet is selectable and compute its screen space selection position.
		// If the puppet is selectable and its selection position is on screen, determine if the
		// selection position is closer to the mouse position than the current closest known puppet.
		int px, py;
		if ( ComputePuppetSelectionPosition( pPuppet, px, py ) )
		{
			// Calculate the distance in screen space
			float flDist = sqrtf( (float)( Square( px - x ) + Square( py - y ) ) );

			// If this puppet is closer than the current closest, make it the closest.
			if ( flDist < flMinDist )
			{
				flMinDist = flDist;
				pClosestPuppet = pPuppet;
			}
		}
	}

	return pClosestPuppet;
}


//-----------------------------------------------------------------------------
// Draw the selection locater for the specified puppet in the specified color
//-----------------------------------------------------------------------------
void C3DCameraTool::DrawPuppetLocator( CDmePuppet *pPuppet, const Color &color, bool bShowLabel )
{	
	const int iRadius = 5;
	const int iInnerRadius = 2;

	int w, h;
	GetSize( w, h );

	int fontTall = vgui::surface()->GetFontTall( m_pLabel->GetFont() );

	int px, py;
	if ( ComputePuppetSelectionPosition( pPuppet, px, py ) )
	{
		if ( px >= -iRadius && py >= -iRadius && px < w + iRadius && py < h + iRadius )
		{
			int sx = px;
			int sy = py;
			LocalToScreen( sx, sy );
			DrawRing( m_pWhite, sx, sy, iInnerRadius, iRadius, 32, color, color );
		}
	
		if ( bShowLabel )
		{
			m_pLabel->SetColor( color );
			m_pLabel->SetText( pPuppet->GetDmeModel()->GetName() );
			m_pLabel->ResizeImageToContent();
			m_pLabel->SetPos( px, py + fontTall );
			m_pLabel->Paint();
		}	
	}
}


//-----------------------------------------------------------------------------
// Compute the screen space selection position for the specified puppet.
//-----------------------------------------------------------------------------
bool C3DCameraTool::ComputePuppetSelectionPosition( CDmePuppet *pPuppet, int &x, int &y ) const
{
	if ( pPuppet == NULL )
		return false;

	CDmeDag *pDag = pPuppet->GetDmeModel();
	if ( IsSelectableDag( pDag ) == false )
		return false;

	// If the node has exactly one child, use the child's world space position 
	// for selection position, otherwise just use the dag node's position.
	Vector pos = vec3_origin;
	CDmeDag *pChild = NULL;
	if ( pDag->GetChildCount() > 0 )
	{
		pChild = pDag->GetChild( 0 );
	}

	if ( pChild )
	{
		pChild->GetAbsPosition( pos );
	}
	else
	{
		pDag->GetAbsPosition( pos );
	}		

	bool bClipped = WorldToLocal( pos, x, y );
	return !bClipped;
}


//-----------------------------------------------------------------------------
// Determine if the specified dag node is allowed to be selected. 
//-----------------------------------------------------------------------------
bool C3DCameraTool::IsSelectableDag( CDmeDag *pDag ) const
{
	if ( pDag == NULL )
		return false;

	if ( pDag->IsVisible() == false )
		return false;

	// Don't allow view models to be selected as this is confusing as they 
	// are generally invisible even though they are still marked visible.
	if ( pDag->GetValue< bool >( "isViewModel", false ) == true )
		return false;

	return true;
}
