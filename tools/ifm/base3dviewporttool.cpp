//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "base3dviewporttool.h"
#include "vgui_controls/TextImage.h"
#include "vgui/ISurface.h"
#include "vgui/IVGui.h"
#include "viewportarea.h"
#include "dmetransformpath.h"
#include "MovieMaker.h"
#include "MovieDoc.h"
#include "toolviewportbase.h"
#include "AnimationSetEditor.h"
#include "dmepuppet.h"
#include "clipeditortimelinepage.h"
#include "ToolViewportPage.h"
#include "movieobjects/dmeanimationset.h"
#include "worldsize.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

bool ScreenTransform( const Vector& point, Vector& screen );
char const *AxisToString( EOrthoAxes axis );

CBase3DViewportTool::CBase3DViewportTool( CViewPortArea *pArea, bool bFullScreen ) :
	BaseClass( (Panel *)pArea, NULL ),
	m_pArea( pArea ),
	m_pToolModeImage( 0 ),
	m_pOrthImage( 0 ),
	m_pIcon( 0 ),
	m_bFullScreen( bFullScreen ),
	m_bPreviewing( false ),
	m_nPreviewPosX( 0 ),
	m_nPreviewStartX( 0 ),
	m_nPreviewStartY( 0 ),
	m_tPreviewCurrentTime( DMETIME_INVALID ),
	m_tPreviewStartTime( DMETIME_INVALID )
{
	m_pWhite.Init( "vgui/white", TEXTURE_GROUP_OTHER, false );
	if ( !m_pWhite )
	{
		Warning("Unable to load material vgui/white!\n");
	}
}


CBase3DViewportTool::~CBase3DViewportTool()
{
	if ( m_pWhite )
	{
		m_pWhite.Shutdown();
	}
}


void CBase3DViewportTool::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	if ( m_pToolModeImage )
	{
		m_pToolModeImage->SetFont( pScheme->GetFont( "Default" ) );
		m_pToolModeImage->ResizeImageToContent();
	}
	if ( m_pOrthImage )
	{
		m_pOrthImage->SetFont( pScheme->GetFont( "Default" ) );
		m_pOrthImage->ResizeImageToContent();
	}
}

void CBase3DViewportTool::Init()
{
	SetVisible( false );

	// Can't do this in the c'tor since the vtable isn't set up yet!!!
	SetName( GetToolName() );
	m_pToolModeImage = new TextImage( GetToolName() );
	m_pOrthImage = new TextImage( "" );
	m_pIcon = scheme()->GetImage( IconFile(), false );
}

void CBase3DViewportTool::Shutdown()
{
	delete m_pToolModeImage;
	delete m_pOrthImage;
}


//-----------------------------------------------------------------------------
// Purpose: Perform the per frame update of the panel. For the base viewport 
// tool this includes updating the preview state.
//-----------------------------------------------------------------------------
void CBase3DViewportTool::ToolThink()
{	
	CMovieDoc *pDoc = m_pArea->GetDocument();
	if ( pDoc == NULL )
		return;

	// Get the relevant mouse and key state 
	bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	bool bLeftBtnDown = input()->IsMouseDown( MOUSE_LEFT );

	// Get the current mouse position and determine if it is insider the viewport panel.
	int mx, my;
	input()->GetCursorPos( mx, my );
	bool isWithin = IsWithin( mx, my );
	bool hasMouse = ( GetVPanel() == input()->GetMouseOver() );

	// Begin or continue previewing if the mouse position is within the window 
	// and shift is being held down but the left mouse button is not.
	if ( bShiftDown && isWithin && !bLeftBtnDown )
	{
		bool bAllowPreviewStart = ( PreviewAllowed() && hasMouse );

		// If already previewing just update the preview position, but if starting a preview
		// store the initial position of the mouse for use in the delta calculations.
		if ( m_bPreviewing ) 
		{
			m_nPreviewPosX += mx - m_nPreviewStartX;
			input()->SetCursorPos( m_nPreviewStartX, m_nPreviewStartY );
		}
		else if ( bAllowPreviewStart )
		{
			m_nPreviewPosX = mx;
			m_nPreviewStartX = mx;
			m_nPreviewStartY = my;
		}

		if ( m_bPreviewing || bAllowPreviewStart )
		{
			// Calculate the preview time based on the virtual preview position of the mouse.
			DmeTime_t t = GetTimeForPixel( m_nPreviewPosX );
			if ( m_bPreviewing == false )
			{
				m_tPreviewStartTime = t;
			}
			Assert( m_tPreviewStartTime != DMETIME_INVALID );
			DmeTime_t dt = t - m_tPreviewStartTime;
			if ( pDoc->IsUsingFrameSnapping() )
			{
				m_tPreviewCurrentTime = pDoc->SnapTimeToFrame( pDoc->GetTime() + dt );
			}
			else
			{
				m_tPreviewCurrentTime = pDoc->GetTime() + dt;
			}

			// Start the preview or update the preview time.
			pDoc->StartPreviewing( m_tPreviewCurrentTime, true );
			m_bPreviewing = true;
		}
	}
	else
	{
		if ( m_bPreviewing == true )
		{
			pDoc->FinishPreviewing();
			m_bPreviewing = false;
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Handle mouse press events.
//-----------------------------------------------------------------------------
void CBase3DViewportTool::OnMousePressed( vgui::MouseCode code )
{
	// If previewing and the left mouse button is pressed stop
	// previewing and set the head to the current preview position.
	if ( code == MOUSE_LEFT && m_bPreviewing )
	{
		CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
		if ( pDoc )
		{
			bool bWasFixed = pDoc->IsHeadFixed();
			pDoc->SetHeadFixed( false );
			pDoc->JumpToTime( m_tPreviewCurrentTime, false );
			m_bPreviewing = false;
			pDoc->SetHeadFixed( bWasFixed );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Get the time corresponding to the specified position of the mouse
// based on the position and scale clip editor timeline page.
//-----------------------------------------------------------------------------
DmeTime_t CBase3DViewportTool::GetTimeForPixel( int mx ) const
{
	float frac = (float)mx / (float)( const_cast< CBase3DViewportTool * >( this )->GetWide() - 1 );
	// Now base this on what's visible in the current timeline
	const CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	if ( !pTimeline )
		return DMETIME_ZERO;
	DmeTime_t t = pTimeline->GetTimeForPixelFraction( frac );
	return t;
}


void CBase3DViewportTool::Paint()
{
	VPROF_BUDGET( "CBase3DViewportTool::Paint", "SFM" );

	if ( !g_pMovieMaker->GetViewport()->AreFullScreenControlsVisible() )
		return;

	if ( !m_pToolModeImage || !m_pOrthImage )
		return;

	int w, h;
	GetSize( w, h );

	m_pToolModeImage->SetPos( 5, m_bFullScreen ? 35 : 5 );
	char sz[ 128 ];
	GetDisplayName( sz, sizeof( sz ) );

	m_pToolModeImage->SetText( sz );
	m_pToolModeImage->ResizeImageToContent();
	m_pToolModeImage->Paint();

	CMovieDoc *pDoc = m_pArea->GetDocument();
	if ( pDoc && pDoc->IsOrtho() )
	{
		CDmeCamera *pCamera = pDoc->GetWorkCamera();
		if ( pCamera )
		{
			Q_snprintf( sz, sizeof( sz ), "Ortho: %s Axis", AxisToString( (EOrthoAxes)pCamera->m_nAxis.Get() ) );

			m_pOrthImage->SetText( sz );
			m_pOrthImage->ResizeImageToContent();

			int cw, ch;
			m_pOrthImage->GetContentSize( cw, ch );

			m_pOrthImage->SetPos( 5, h - ch - 5 );

			m_pOrthImage->Paint();
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Get the cursor to be displayed in when the mouse is in the panel.
// Will return blank to hide the cursor if currently previewing.
//-----------------------------------------------------------------------------
vgui::HCursor CBase3DViewportTool::GetCursor()
{
	if ( m_bPreviewing )
	{
		return vgui::dc_blank;
	}
	else
	{
		return vgui::dc_arrow;
	}
}

CViewPortArea *CBase3DViewportTool::GetArea()
{
	return m_pArea;
}

bool CBase3DViewportTool::WorldToLocal( const Vector& worldPos, int& x, int& y ) const
{
	bool bret = false;

	int w, h;
	const_cast< CBase3DViewportTool * >( this )->GetSize( w, h );

	Vector screen;
	if ( !ScreenTransform( worldPos, screen ) )
	{
		float fx =  0.5f * screen[0] + 0.5f;
		float fy = -0.5f * screen[1] + 0.5f;

		x = (int)( fx * (float)( w - 1 ) + 0.5f );
		y = (int)( fy * (float)( h - 1 ) + 0.5f );
	}
	else
	{
		x = -9999;
		y = -9999;
		bret = true;
	}
	return bret;
}

void CBase3DViewportTool::OnOpenContextMenu()
{
	// Reflect up to viewport area's parent
	KeyValues *kv = new KeyValues( "OpenContextMenu" );
	vgui::ivgui()->PostMessage( m_pArea->GetParent()->GetVPanel(), kv, 0 );
}

void CBase3DViewportTool::AppendTransformPathOptionsSubMenu( vgui::Menu *pMenu )
{
	TransformPathDuration_t duration = m_pArea->GetTransformPathDuration();

	Menu *pTransformPathDurationMenu = new Menu( this, "Manipulate Mode" );
	AddCheckableMenuItem( pTransformPathDurationMenu, "#TransformPathDuration_TimeSelection", new KeyValues( "OnSetTransformPathDuration", "duration", TPD_TIME_SELECTION ), this, duration == TPD_TIME_SELECTION );
	AddCheckableMenuItem( pTransformPathDurationMenu, "#TransformPathDuration_ShotTimeframe", new KeyValues( "OnSetTransformPathDuration", "duration", TPD_SHOT_TIMEFRAME ), this, duration == TPD_SHOT_TIMEFRAME );
	pMenu->AddCascadingMenuItem( "#TransformPathDuration", this, pTransformPathDurationMenu );

	static const char *pchItemText[ TXFORMPATH_NUMSUBMENUS ] =
	{
		"#TXFORMPATH_USEKEYS",
		"#TXFORMPATH_24FPS",
		"#TXFORMPATH_12FPS",
		"#TXFORMPATH_6FPS",
		"#TXFORMPATH_3FPS",
	};

	bool bUsingKeyTimes = m_pArea->IsUsingKeyTimes();
	float flFrameRate = m_pArea->GetPathFramesPerSecond();
	bool bShowTransformPath = m_pArea->ShowTransformPath();
	bool bShowBumpers = m_pArea->ShowPathBumpers();
	bool bShowBookmarks = m_pArea->ShowBookmarks();
	bool bPlotPointRelative = m_pArea->IsPlotPointRelativeToWorkCamera();
	bool bShowPulse = m_pArea->IsPlotPointShowingPulse();


	int nCurItem = TXFORMPATH_USEKEYS;
	if ( !bUsingKeyTimes )
	{
		switch ( (int)flFrameRate )
		{
		default:
			{
				nCurItem = TXFORMPATH_24FPS;
				m_pArea->SetPathFramesPerSecond( 24.0f );
			}
			break;
		case 24:
			{
				nCurItem = TXFORMPATH_24FPS;
			}
			break;
		case 12:
			{
				nCurItem = TXFORMPATH_12FPS;
			}
			break;
		case 6:
			{
				nCurItem = TXFORMPATH_6FPS;
			}
			break;
		case 3:
			{
				nCurItem = TXFORMPATH_3FPS;
			}
			break;
		}
	}


	Menu *pTxUnitsMenu = new Menu( this, "Transform Path Units" );

	for ( int i = 0; i < TXFORMPATH_NUMSUBMENUS; ++i )
	{
		AddCheckableMenuItem( 
			pTxUnitsMenu, 
			pchItemText[ i ], 
			new KeyValues( "OnTransformPathMenuItem", "item", i ),
			this, 
			i == nCurItem );
	}

	
	Menu *pTxDisplayMenu = new Menu( this , "Transform Path Display" );
	AddCheckableMenuItem( pTxDisplayMenu, "#TXFORMPATH_SHOW_HIDE", new KeyValues( "OnShowTransformPath" ), this, bShowTransformPath );
	AddCheckableMenuItem( pTxDisplayMenu, "#TXFORMPATH_SHOWBOOKMARKS", new KeyValues( "OnShowBookmarks" ), this, bShowBookmarks );
	AddCheckableMenuItem( pTxDisplayMenu, "#TXFORMPATH_PLOTPOINT_PULSE", new KeyValues( "OnShowPulse" ), this, bShowPulse );
	AddCheckableMenuItem( pTxDisplayMenu, "#TXFORMPATH_SHOWBUMPERS", new KeyValues( "OnShowBumpers" ), this, bShowBumpers );

	Menu *pTxRelativeMenu = new Menu( this, "Transform Relative Menu" );
	AddCheckableMenuItem(pTxRelativeMenu, "#TXFORMPATH_PLOTPOINT_WORLD", new KeyValues( "OnPlotPointRelative", "enable", false ), this, !bPlotPointRelative );
	AddCheckableMenuItem(pTxRelativeMenu, "#TXFORMPATH_PLOTPOINT_RELATIVE", new KeyValues( "OnPlotPointRelative", "enable", true ), this, bPlotPointRelative );

	Menu *pTxFormPathMenu = new Menu( this, "Transform Path" );
	pTxFormPathMenu->AddCascadingMenuItem( "#TXFORMPATH_DISPLAY", this, pTxDisplayMenu );
	pTxFormPathMenu->AddCascadingMenuItem( "#TXFORMPATH_UNITS", this, pTxUnitsMenu );
	pTxFormPathMenu->AddCascadingMenuItem( "#TXFORMPATH_RELATIVE", this, pTxRelativeMenu );

	pMenu->AddCascadingMenuItem( "#TXFORMPATH_MENU", this, pTxFormPathMenu );
}


void CBase3DViewportTool::AppendViewOptionsSubMenu( vgui::Menu *pMenu )
{
	pMenu->AddSeparator();
	AddCheckableMenuItem( pMenu, "#TXFORM_LOCATORS_SHOW_HIDE", new KeyValues( "OnShowTransformLocators" ), this, m_pArea->ShowTransformLocators() );
	int labelsId = AddCheckableMenuItem( pMenu, "#TXFORM_LABELS_SHOW_HIDE", new KeyValues( "OnShowTransformLabels" ), this, m_pArea->ShowTransformLabels() );
	pMenu->SetItemEnabled( labelsId, m_pArea->ShowTransformLocators() );
}


void CBase3DViewportTool::OnShowTransformLabels()
{
	m_pArea->SetShowTransformLabels( !m_pArea->ShowTransformLabels() );
}

void CBase3DViewportTool::OnShowTransformLocators()
{
	m_pArea->SetShowTransformLocators( !m_pArea->ShowTransformLocators() );
}

void CBase3DViewportTool::OnShowTransformPath()
{
	m_pArea->SetShowTransformPath( !m_pArea->ShowTransformPath() );
}

void CBase3DViewportTool::OnShowBumpers()
{
	m_pArea->SetShowPathBumpers( !m_pArea->ShowPathBumpers() );
}

void CBase3DViewportTool::OnShowBookmarks()
{
	m_pArea->SetShowBookmarks( !m_pArea->ShowBookmarks() );
}

void CBase3DViewportTool::OnSetTransformPathDuration( int duration )
{
	m_pArea->SetTransformPathDuration( ( TransformPathDuration_t )duration );
}

void CBase3DViewportTool::OnPlotPointRelative( int enable )
{
	m_pArea->SetPlotPointRelativeToWorkCamera( enable ? true : false );
}

void CBase3DViewportTool::OnShowPulse()
{
	m_pArea->SetPlotPointShowingPulse( !m_pArea->IsPlotPointShowingPulse() );
}

void CBase3DViewportTool::OnTransformPathMenuItem( int item )
{
	COMPILE_TIME_ASSERT( TXFORMPATH_NUMSUBMENUS == 5 );

	static int g_FPS[ TXFORMPATH_NUMSUBMENUS ] =
	{
		24,  // TXFORMPATH_USEKEYS (doesn't get used)
		24,  // TXFORMPATH_24FPS
		12,
		6,
		3
	};

	switch ( item )
	{
	default:
	case TXFORMPATH_USEKEYS:
		{
			m_pArea->SetUseKeyTimes( true );
		}
		break;
	case TXFORMPATH_24FPS:
	case TXFORMPATH_12FPS:
	case TXFORMPATH_6FPS:
	case TXFORMPATH_3FPS:
		{
			m_pArea->SetUseKeyTimes( false );
			m_pArea->SetPathFramesPerSecond( (float)g_FPS[ item ] );
		}
		break;
	}
}

CDmeCamera *CBase3DViewportTool::GetWorkCamera()
{
	return m_pArea->GetWorkCamera();
}

void CBase3DViewportTool::SetOrthoCamera()
{
	m_pArea->SetOrthoCamera();
}

void CBase3DViewportTool::ClearOrtho()
{
	m_pArea->ClearOrthoCamera();
}

bool CBase3DViewportTool::IsOrtho() const
{
	return m_pArea->IsOrtho();
}

static ConVar sfm_ortho_zoomfactor( "sfm_ortho_zoomfactor", "10", 0, "How fast we zoom when in orthographic preview mode." );

float CBase3DViewportTool::GetOrthoZoomFactor() const
{
	return sfm_ortho_zoomfactor.GetFloat();
}


//-----------------------------------------------------------------------------
// Purpose: Return the preview state, true if previewing false if not.
//-----------------------------------------------------------------------------
bool CBase3DViewportTool::IsPreviewing() const
{
	return m_bPreviewing;
}


void CBase3DViewportTool::CreatePickingRayForLocation( int x, int y, Vector &pos, Vector &end )
{
	int w, h;
	GetSize( w, h );	
	Vector fwd;
	CreatePickingRay( x, y, w, h, pos, fwd );
	end = pos + MAX_TRACE_LENGTH * fwd;
}


CDmePuppet *CBase3DViewportTool::FindPuppetAtLocation( int x, int y, CUtlVector< CDmeDag *> *pSelectionList )
{
	Vector pos, end;
	CreatePickingRayForLocation( x, y, pos, end );

	IFMTraceResult_t probe;
	m_pArea->GetDocument()->TraceScenePuppet( pos, end, probe, pSelectionList );		

	return probe.m_pPuppet;
}


void CreatePickingRay( float x, float y, int w, int h, Vector& org, Vector& forward )
{
	// Remap x and y into -1 to 1 normalized space
	float xf, yf;
	xf = ( 2.0f * x / (float)(w-1) ) - 1.0f;
	yf = ( 2.0f * y / (float)(h-1) ) - 1.0f;

	// Flip y axis
	yf = -yf;

	if ( g_pMovieMaker->GetDocument() && 
		g_pMovieMaker->GetDocument()->IsOrtho() )
	{
		g_pMovieMaker->GetDocument()->CreateOrthoPickingRay( x, y, w, h, org, forward );
	}
	else
	{
		const VMatrix &worldToScreen = g_pMovieMaker->GetCachedWorldToScreenMatrix();
		VMatrix screenToWorld;
		if ( MatrixInverseGeneral( worldToScreen, screenToWorld ) )
		{
			// Create two points at the normalized mouse x, y pos and at the near and far z planes (0 and 1 depth)
			Vector v1, v2;
			v1.Init( xf, yf, 0.0f );
			v2.Init( xf, yf, 1.0f );

			Vector o2;
			// Transform the two points by the screen to world matrix
			screenToWorld.V3Mul( v1, org ); // ray start origin
			screenToWorld.V3Mul( v2, o2 );  // ray end origin
			VectorSubtract( o2, org, forward );
			forward.NormalizeInPlace();
		}
	}
}