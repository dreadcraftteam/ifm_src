//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "viewportarea.h"
#include "ToolViewportBase.h"
#include "vgui/ISurface.h"
#include "3dmovetransformtool.h"
#include "3dcameratool.h"

#include "dmetransformpath.h"
#include "AnimationSetEditor.h"
#include "AnimSetAttributeSliderPanel.h"
#include "sfm_renderutils.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "clipeditortimelinepage.h"
#include "movieobjects/DmeClip.h"
#include "movieobjects/DmeCamera.h"
#include "movieobjects/DmeLight.h"
#include "movieobjects/DmeTransform.h"
#include "movieobjects/DmeBookmark.h"
#include "movieobjects/DmeChannel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmerigconstraintoperators.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmetimeframe.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "dme_controls/BaseAnimSetControlGroupPanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern ConVar sfm_debugpreviewchanges;

const int DEFAULT_TRANSFORMPATH_FRAMES_PER_SECOND = 24;


CViewPortArea::CViewPortArea( Panel *parent, const char *panelName, bool bFullScreen )
	: BaseClass( parent, panelName ),
	m_nActiveTool( TOOL_COUNT ),
	m_pDoc( 0 ),
	m_bUpdatingCamera( false ),
	m_bSelectingTransforms( false ),
	m_bHidePathsWhenUpdatingCamera( false ),
	m_bUseKeyTimes( false ),
	m_bShowTransformLabels( false ),
	m_bShowTransformLocators( true ),
	m_bShowTransformPath( true ),
	m_bShowPathBumpers( false ),
	m_bShowBookmarks( true ),
	m_bPlotPointRelativeToWorkCamera( true ),
	m_bMouseWaving( false ),
	m_bRunningTimeSelection( false ),
	m_bPlotPointShowingPulse( true ),
	m_transformPathDuration( TPD_TIME_SELECTION ),
	m_flPathFramesPerSecond( DEFAULT_TRANSFORMPATH_FRAMES_PER_SECOND ),
	m_CurrentPreviewTime( DMETIME_MINTIME ),
	m_PlotPoint( this ),
	m_vWorldPivot( vec3_origin ),
	m_SelectedPlotPointTime( DMETIME_MINTIME ),
	m_hCurPlotPointControl( NULL ),
	m_hSelectedTransform( NULL )
{
	SetPaintEnabled( false );
	SetPaintBorderEnabled( false );
	SetPaintBackgroundEnabled( true );

	SetDropEnabled( true );

	SetKeyBoardInputEnabled( true );
	SetAllowKeyBindingChainToParent( true );

	m_nCachedAVITexture = vgui::surface()->CreateNewTextureID();
	m_nEngineOutputTexture = vgui::surface()->CreateNewTextureID();

	m_pCameraTool = new C3DCameraTool( this, bFullScreen );
	m_pMoveTxFormTool = new C3DMoveTransformTool( this, bFullScreen );

	AddTool( m_pCameraTool );
	AddTool( m_pMoveTxFormTool );

	OnActivateTool( TOOL_CAMERA );

	g_pMovieMaker->AddDocumentChangedListener( this );
	g_pMovieMaker->AddPreviewChangedListener( this );

	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->AddControlSelectionChangedListener( this );
	}
}

CViewPortArea::~CViewPortArea()
{
	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->RemoveControlSelectionChangedListener( this );
	}

	g_pMovieMaker->RemovePreviewChangedListener( this );

	m_Tools.Purge();

	delete m_pMoveTxFormTool;
	delete m_pCameraTool;
}

void CViewPortArea::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		UpdatePathPoints();
	}
}

void CViewPortArea::UpdatePathPoints()
{
	m_PlotPoint.UpdateWorldPoint( m_pDoc->GetTime() );
}

void CViewPortArea::SetPivotPointWorldSpace( const Vector& point )
{
	// This updates the local origin, too
	m_vWorldPivot = point;
	UpdateControlPivot();
}

const Vector &CViewPortArea::GetPivotPointWorldSpace() const
{
	return m_vWorldPivot;
}

bool CViewPortArea::IsPivotOffset()
{
	CDmeTransformControl *pTransformControl = g_pMovieMaker->GetAnimationSetController()->GetMostRecentlySelectedTransformControl();
	if ( pTransformControl )
		return pTransformControl->GetPivotOffset().DistTo( vec3_origin ) > 0.0001f;

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Update the pivot offset value in the control corresponding to the
// current primary context.
//-----------------------------------------------------------------------------
void CViewPortArea::UpdateControlPivot()
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	LogPreview_t *lp = pController->GetPrimaryTransformContext();
	Context_t *pPrimaryContext = lp ? lp->m_pTransformContext : NULL;
	if ( pPrimaryContext )
	{
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
		if ( pTransformControl )
		{
			Vector localPivot;
			VectorTransform( m_vWorldPivot, pPrimaryContext->m_InitialWorldToBone, localPivot );
			pTransformControl->SetPivotOffset( localPivot );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Reset the pivot offset value in the control corresponding to the
// current primary context.
//-----------------------------------------------------------------------------
void CViewPortArea::ResetControlPivot()
{
	CDmeTransformControl *pTransformControl = g_pMovieMaker->GetAnimationSetController()->GetMostRecentlySelectedTransformControl();
	if ( pTransformControl )
	{
		pTransformControl->SetPivotOffset( vec3_origin );
		UpdateWorldSpacePivotFromControl();
	}
}


//-----------------------------------------------------------------------------
// Update the world space pivot position from the current control position and
// pivot offset.
//-----------------------------------------------------------------------------
void CViewPortArea::UpdateWorldSpacePivotFromControl()
{
	CDmeTransformControl *pTransformControl = g_pMovieMaker->GetAnimationSetController()->GetMostRecentlySelectedTransformControl();
	if ( pTransformControl )
	{
		CDmeDag *pDag = pTransformControl->GetDag();
		if ( pDag )
		{
			matrix3x4_t absTransform;
			pDag->GetAbsTransform( absTransform );

			const Vector &pivotOffset = pTransformControl->GetPivotOffset();
			VectorTransform( pivotOffset, absTransform, m_vWorldPivot );

		}
	}
}

void CViewPortArea::AddTool( CBase3DViewportTool *tool )
{
	m_Tools.AddToTail( tool );
	tool->Init();
}

void CViewPortArea::OnActivateTool( int nToolIndex )
{
	if ( nToolIndex == m_nActiveTool )
		return;

	if ( m_Tools.IsValidIndex( m_nActiveTool ) )
	{
		m_Tools[ m_nActiveTool ]->DeactivateTool();
		m_Tools[ m_nActiveTool ]->SetVisible( false );
	}

	m_nActiveTool = nToolIndex;
	if ( m_Tools.IsValidIndex( m_nActiveTool ) )
	{
		m_Tools[ m_nActiveTool ]->SetVisible( true );
		m_Tools[ m_nActiveTool ]->ActivateTool();
	}
}

void CViewPortArea::ActivateToolForRecordingState( RecordingState_t state )
{
	int nBestTool = ( ( state == AS_RECORD ) || ( state == AS_CURVEEDIT ) ) ? TOOL_TRANSFORM : TOOL_CAMERA;
	OnActivateTool( nBestTool );
}

CBase3DViewportTool *CViewPortArea::GetActiveTool()
{
	if ( !m_Tools.IsValidIndex( m_nActiveTool ) )
		return NULL;

	return m_Tools[ m_nActiveTool ];
}


const CBase3DViewportTool *CViewPortArea::GetActiveTool() const
{
	if ( !m_Tools.IsValidIndex( m_nActiveTool ) )
		return NULL;

	return m_Tools[ m_nActiveTool ];
}

CUtlVector< CBase3DViewportTool * >& CViewPortArea::GetTools()
{
	return m_Tools;
}

void CViewPortArea::PerformLayout()
{
	BaseClass::PerformLayout();
	int x, y, w, h;
	GetEngineBounds( x, y, w, h );
	for ( int i = 0; i < m_Tools.Count(); ++i )
	{
		m_Tools[ i ]->SetBounds( x, y, w, h );
	}
}

void CViewPortArea::ApplySchemeSettings( IScheme *pScheme )
{   
	BaseClass::ApplySchemeSettings( pScheme );
	m_ClipTextFont = pScheme->GetFont( "DefaultLargeOutline" );
}

void CViewPortArea::OnThink()
{
	BaseClass::OnThink();

	GetActiveTool()->ToolThink();
}

void CViewPortArea::Render3DOverlay()
{
	GetActiveTool()->Render3DOverlay();
}


void CViewPortArea::SetUpdatingCamera( bool bUpdating )
{
	if ( bUpdating == m_bUpdatingCamera )
		return;
	m_bUpdatingCamera = bUpdating;
}

void CViewPortArea::SetSelectingTransforms( bool bSelecting )
{
	if ( bSelecting == m_bSelectingTransforms )
		return;
	m_bSelectingTransforms = bSelecting;
}

CMovieDoc *CViewPortArea::GetDocument()
{
	return m_pDoc;
}


//-----------------------------------------------------------------------------
// Paints the black borders around the engine window
//-----------------------------------------------------------------------------
void CViewPortArea::PaintEngineBorders( int x, int y, int w, int h )
{
	// Draws black borders around the engine window
	surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	if ( x != 0 )
	{
		surface()->DrawFilledRect( 0, 0, x, h );
		surface()->DrawFilledRect( x + w, 0, w + 2 * x, h );
	}
	else if ( y != 0 )
	{
		surface()->DrawFilledRect( 0, 0, w, y );
		surface()->DrawFilledRect( 0, y + h, w, h + 2 * y );
	}
}

				  
//-----------------------------------------------------------------------------
// Paints the engine window	itself
//-----------------------------------------------------------------------------
void CViewPortArea::PaintEngineWindow( int x, int y, int w, int h )
{	 	    
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc || !pDoc->ShouldUpdateEngineWindow() )
	{
		surface()->DrawSetColor( Color( 127, 127, 200, 63 ) );
		surface()->DrawFilledRect( x, y, x + w, y + h );
	}
	else
	{
		int tw, th;
		g_pMovieMaker->GetPreviewSize( &tw, &th );
		g_pMatSystemSurface->DrawSetTextureMaterial( m_nEngineOutputTexture, g_pMovieMaker->GetPreviewMaterial() );
		surface()->DrawSetColor( Color( 255, 255, 0, 255 ) );

		float flHalfOverWidth = ( tw != 0 ) ? 0.5f / tw : 0.0f; 
		float flHalfOverHeight = ( th != 0 ) ? 0.5f / th : 0.0f; 
		vgui::surface()->DrawTexturedSubRect( x, y, x+w, y+h, flHalfOverWidth, flHalfOverHeight, 1.0f - flHalfOverWidth, 1.0f - flHalfOverHeight );
	}
}


//-----------------------------------------------------------------------------
// Paints the engine window	itself
//-----------------------------------------------------------------------------
void CViewPortArea::PaintCachedAVI( CDmeFilmClip *pClip, int x, int y, int w, int h )
{
	// do we not have a connection to valid cached QT video?
	if ( !pClip->HasRemoteVideo() )
	{
		surface()->DrawSetColor( Color( 127, 127, 200, 63 ) );
		surface()->DrawFilledRect( x, y, x + w, y + h );
		return;
	}

	// Advance the AVI to the appropriate time
	CMovieDoc *pDoc = GetDocument();

	float s0 = pDoc->GetCurrentMovie()->ToChildMediaTime( pDoc->GetTime(), false ).GetSeconds();
	float s1 = pDoc->GetCurrentShot()->GetTimeFrame()->GetStartTime().GetSeconds();
	
	float videoOffset = s0 - s1;
	if ( videoOffset < 0.0001f && videoOffset > -0.0001f ) videoOffset = 0.0f;		// is this necessary?

	// Request the frame at the specific time	
	// get the desired frame into the receive buffer	
	if ( !pClip->GetCachedQTVideoFrameAt( videoOffset ) )
	{
		// we couldn't get a frame.. show error color
		surface()->DrawSetColor( Color( 227, 57, 100, 63 ) );
		surface()->DrawFilledRect( x, y, x + w, y + h );
		return;
	}

	// Render the Cached Video Frame
	IMaterial *pCachedVideo = pClip->GetRemoteVideoMaterial();
	g_pMatSystemSurface->DrawSetTextureMaterial( m_nCachedAVITexture, pCachedVideo );
	surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
	float flUMax, flVMax;
	pClip->GetRemoteVideoMaterialTexCoordRange( &flUMax, &flVMax );

	Vertex_t rect[4];
	rect[0].Init( Vector2D( x,     y ), Vector2D(   0.0f,   0.0f ) );
	rect[1].Init( Vector2D( x+w,   y ), Vector2D( flUMax,   0.0f ) );
	rect[2].Init( Vector2D( x+w, y+h ), Vector2D( flUMax, flVMax ) );
	rect[3].Init( Vector2D( x,   y+h ), Vector2D(   0.0f, flVMax ) );
	vgui::surface()->DrawTexturedPolygon( 4, rect );
}


//-----------------------------------------------------------------------------
// Paints the clip text
//-----------------------------------------------------------------------------
void CViewPortArea::PaintText( const char *pText, const Color &color, bool bBottom /*= true*/, int nMaxLines /*= 1*/ )
{
	int cw, ch;
	GetSize( cw, ch );

	int nFontHeight = g_pMatSystemSurface->GetFontTall( m_ClipTextFont );

	int nLines = 1;
	for ( const char *p = pText; *p; ++p )
	{
		if ( *p == '\n' && *( p + 1 ) != '\0' )
		{
			++nLines;
		}
	}
	nLines = min( nLines, nMaxLines );

	int nBaseY = bBottom ? ch - 10 - nLines * nFontHeight : 10;

	CUtlVectorFixedGrowable< char, 256 > actualText;

	for ( int i = 0; pText && i < nMaxLines; ++i )
	{
		const char *pCr = strchr( pText, '\n' );
		int nLen = ( pCr ? pCr - pText : V_strlen( pText ) ) + 1;
		actualText.EnsureCount( nLen );
		Q_strncpy( actualText.Base(), pText, nLen );
		actualText[ nLen - 1 ] = '\0';
		pText = pCr ? pText + nLen : NULL;

		int nTextWidth = g_pMatSystemSurface->DrawTextLen( m_ClipTextFont, const_cast<char*>( actualText.Base() ) );
		int lx = (cw - nTextWidth) / 2;
		if ( lx < 10 )
		{
			lx = 10;
		}
		int ly = nBaseY + i * nFontHeight;
		g_pMatSystemSurface->DrawColoredTextRect( m_ClipTextFont, 
			lx, ly, cw - lx, ch - ly,
			color.r(), color.g(), color.b(), color.a(),
			const_cast<char*>( actualText.Base() ) );
	}
}

void CViewPortArea::PaintClipText( CDmeClip *pClip, DmeTime_t movieTime )
{
	const char *pText = NULL;
	MapLoadState_t state = m_pDoc->GetMapLoadState();
	switch ( state )
	{
	case MLS_MAP_LOADING:		pText = "LOADING MAP..."; break;
	case MLS_NO_MAP_LOADED:		pText = "NO MAP LOADED!"; break;
	case MLS_WRONG_MAP_LOADED:	pText = "WRONG MAP LOADED!"; break;
	}

	if ( pText )
	{
		PaintText( pText, Color( 255, 0, 0, 255 ), false );
	}

	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc->IsPaused() || pDoc->IsScrubbing() )
		return;

	Color white( 255, 255, 255, 255 );

	if ( pDoc->IsUpdatingFocalPlane() )
	{
		// draw focal distance
		const CDmeCamera *pCamera = CastElement< CDmeCamera >( pDoc->GetCurrentCameraOrLight() );
		if ( pCamera )
		{
			float flFocalDistance = pCamera->GetFocalDistance();
			char str[ 16 ];
			V_snprintf( str, sizeof( str ), "%.1f", flFocalDistance );
			PaintText( str, white );
		}
		return;
	}

	CDmeBookmark *pBookmark = g_pMovieMaker->GetTimelinePage()->GetBookmarkAtTime( movieTime );
	if ( pBookmark )
	{
		const char *pNote = pBookmark->GetNote();
		if ( pNote && *pNote )
		{
			PaintText( pNote, white, true, 10 );
			return;
		}
	}

	const char *pClipText = pClip->GetClipText();
	if ( pClipText && ( movieTime == pClip->GetStartTime() ) )
	{
		PaintText( pClipText, white, true, 10 );
	}
}

void CViewPortArea::CheckForTimeChange()
{
	// Note, this can't occur in OnThink, since the previewing flag is reset at the end of rendering frame.  There might be a better
	// home for this though
	if ( m_pDoc )
	{
		DmeTime_t previewTime = m_pDoc->GetPreviewTime();
		if ( m_CurrentPreviewTime != previewTime )
		{
			m_CurrentPreviewTime = previewTime;
			g_pMovieMaker->FirePreviewChangedListeners( PCL_UPDATE_PIVOTS, "Time changed\n" );
		}
	}
}

//-----------------------------------------------------------------------------
// Paints the background
//-----------------------------------------------------------------------------
void CViewPortArea::PaintBackground()
{
	VPROF_BUDGET( "CViewPortArea::PaintBackground", "SFM" );

	CheckForTimeChange();

	int x, y, w, h;
	GetEngineBounds( x, y, w, h );

	PaintEngineBorders( x, y, w, h );

	// TODO - this should really happen automatically for *every* vgui panel before Paint and PaintBackground
	CPushPopScissorRect pushPopScissorRect( this );

	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	DmeTime_t curtime = pDoc->GetTime();
	CDmeFilmClip *pClip;
	DmeTime_t movieTime;
	CDmeFilmClip *pMovieClip = pDoc->GetCurrentMovie();
	if ( !pDoc->IsPreviewing() )
	{
		pClip = pDoc->GetCurrentShot();
		movieTime = pMovieClip->ToChildMediaTime( curtime );
	}
	else
	{
		pClip = pDoc->FindFilmClipAtTime( pMovieClip, pDoc->GetPreviewTime() );
		movieTime = pMovieClip->ToChildMediaTime( pDoc->GetPreviewTime() );
	}

	if ( !pDoc->IsLayingOffMovie() )
	{
		if ( pClip && pClip->IsUsingCachedVersion() )
		{
			PaintCachedAVI( pClip, x, y, w, h );
			return;
		}
		if ( pMovieClip && pMovieClip->IsUsingCachedVersion() )
		{
			PaintCachedAVI( pMovieClip, x, y, w, h );
			return;
		}
	}

	if ( pDoc->ShouldUsePlayerCamera() )
	{
		PaintEngineWindow( x, y, w, h );
		if ( pClip && !pDoc->IsGameInputEnabled() )
		{
			PaintClipText( pClip, movieTime );

			PaintTransformPath();
		}
		return;
	}

	// Draw big red frame when you're outside a clip.
	if ( !pClip || ( pClip->GetStartTime() > movieTime ) || ( pClip->GetEndTime() <= movieTime ) )
	{		 					  
		surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
		surface()->DrawFilledRect( x, y, x + w, y + h );
		return;
	}

	if ( pClip->IsUsingCachedVersion() && !pDoc->IsLayingOffMovie() )
	{
		PaintCachedAVI( pClip, x, y, w, h );
	}
	else
	{
		PaintEngineWindow( x, y, w, h );
	}

	PaintClipText( pClip, movieTime );
	PaintTransformPath();
}

void CViewPortArea::GetEngineBounds( int& x, int& y, int& w, int& h )
{
	x = 0;
	y = 0;
	GetSize( w, h );

	// Check aspect ratio
	int sx, sy;
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc || !pDoc->IsLayingOffMovie() )
	{
		surface()->GetScreenSize( sx, sy );
	}
	else
	{
		sx = m_pDoc->GetSessionMovieWidth();
		sy = m_pDoc->GetSessionMovieHeight();
	}

	if ( sy > 0 && 
		h > 0 )
	{
		float screenaspect = (float)sx / (float)sy;
		float aspect = (float)w / (float)h;

		float ratio = screenaspect / aspect;

		// Screen is wider, need bars at top and bottom
		if ( ratio > 1.0f )
		{
			int usetall = (float)w / screenaspect;
			y = ( h - usetall ) / 2;
			h = usetall;
		}
		// Screen is narrower, need bars at left/right
		else
		{
			int usewide = (float)h * screenaspect;
			x = ( w - usewide ) / 2;
			w = usewide;
		}
	}
}


//-----------------------------------------------------------------------------
// For dropping film clips onto the viewport area
//-----------------------------------------------------------------------------
bool CViewPortArea::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc || !pDoc->GetCurrentMovie() )
		return false;

	CDmeAnimationSet *pAnimationSet = IFM_IsDroppingElement< CDmeAnimationSet >( msglist );
	if ( pAnimationSet )
	{
		CDmeDag *pDag = GetAnimSetTargetDag( pAnimationSet );
		return ( pDag->IsA( CDmeCamera::GetStaticTypeSymbol() ) || pDag->IsA( CDmeLight::GetStaticTypeSymbol() ) );
	}	

	return IFM_IsDroppingElement< CDmeCamera >( msglist ) ||
		IFM_IsDroppingElement< CDmeLight >( msglist ) ||
		IFM_IsDroppingElement< CDmeFilmClip >( msglist );
		
}

void CViewPortArea::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pMovieClip = pDoc->GetCurrentMovie();
	if ( !pMovieClip )
		return;

	
	CDmeCamera *pCamera = NULL;
	CDmeLight *pLight = NULL;
	CDmeAnimationSet *pAnimationSet = IFM_IsDroppingElement< CDmeAnimationSet >( msglist );

	if ( pAnimationSet )
	{
		CDmeDag *pDag = GetAnimSetTargetDag( pAnimationSet );
		pCamera = CastElement< CDmeCamera >( pDag );
		pLight = CastElement< CDmeLight >( pDag );
	}	
	else
	{		
		pCamera = IFM_IsDroppingElement< CDmeCamera >( msglist );
		pLight = IFM_IsDroppingElement< CDmeLight >( msglist );
	}

	if ( pCamera )
	{
		pDoc->SetCurrentCamera( pCamera );
		return;
	}

	if ( pLight )
	{
		pDoc->SetWorkCameraActive( true );
		pDoc->UseLightAsCamera( pLight );
		return;
	}

	CDmeFilmClip *pClip = IFM_IsDroppingElement< CDmeFilmClip >( msglist );
	if ( !pClip ) 
		return;

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( pFilmTrack && pFilmTrack->GetClipCount() > 0 ) // if it has sub(film)clips, it's a sequence
	{
		if ( pClip == pDoc->GetCurrentMovie() )
			return; // dropping current sequence doesn't do anything

		pDoc->SetCurrentMovie( pClip, true );
		return;
	}

	pDoc->ClearSelection( SELECT_MOVIE );
	DmeTime_t startTime = pDoc->GetCurrentMovie()->FromChildMediaTime( pClip->GetStartTime(), false );
	pDoc->JumpToTime( startTime );
}

void CViewPortArea::AlterContextMenu( vgui::Menu *pMenu, bool pathMenu )
{
	if ( GetActiveTool() && 
		GetActiveTool() != m_pCameraTool )
	{
		GetActiveTool()->AlterContextMenu( pMenu, pathMenu );
	}
}

void CViewPortArea::UpdatePivotAndPlotPoint()
{
	m_PlotPoint.SetActive( false );

	// Preview logs come from the selected controls, so the most recently 
	// selected control is always the one we care about here...
	CDmeTransformControl *pTransformControl = g_pMovieMaker->GetAnimationSetController()->GetMostRecentlySelectedTransformControl();
	if ( !pTransformControl )
		return;

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CDmeTransform *pTransform = pTransformControl->GetTransform();
	
	if ( pTransform == m_hSelectedTransform )
	{
		m_PlotPoint.SetActive( true );
		return;
	}

	m_PlotPoint.Init( pShot, pTransformControl, true, m_pDoc->GetWorkCameraParent() );
	m_hSelectedTransform = pTransform;
	m_hCurPlotPointControl = pTransformControl;
}

void CViewPortArea::OnControlSelectionChanged()
{
	PreviewChangedHelper( PCL_NONE, "OnControlSelectionChanged", false, true );
}

void CViewPortArea::OnRebuildControlHierarchy()
{
	PreviewChangedHelper( PCL_NONE, "OnRebuildControlHierarchy", true, false );
}

void CViewPortArea::OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason )
{
	PreviewChangedHelper( eChangeType, pchReason, false, false );
}

void CViewPortArea::PreviewChangedHelper( EPreviewChangeType eChangeType, char const *pchReason, bool bRebuildHiearchy, bool bSelectionChanged )
{
	VPROF_BUDGET( "CViewportArea::OnPreviewChanged", "SFM" );

	if ( !ipanel()->IsFullyVisible( GetVPanel() ) )
		return;

	UpdatePivotAndPlotPoint();

	// Don't bother if we're not displaying/editing transforms
	if ( GetActiveTool() == m_pCameraTool )
		return;

	if ( sfm_debugpreviewchanges.GetBool() )
	{
		Msg( "%d:  %s -> %s", enginetools->ClientTick(), GetName(), pchReason );
	}

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	bool bHasTxForm = false;
	{
		CDisableUndoScopeGuard sg;

		for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
		{
			LogPreview_t *plp = selectedControls[ i ];
			if ( plp->m_hControl && IsTransformControl( plp->m_hControl ) )
			{
				bHasTxForm = true;
			}

			// Operate the channels to make sure the transforms targeted by the channels are current, 
			// this is done once here, and recording is performed. In subsequent operations of the 
			// channels from the transform path, channels are simply played if they are in record mode
			// in order to avoid repeating the record operation on the same channel multiple times.
			for ( int iChannel = 0; iChannel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++iChannel )
			{
				CDmeChannel *pChannel = plp->GetSelectedChannel( iChannel );
				if ( pChannel )
				{
					pChannel->Operate();
				}
			}
		}
	}

	if ( bHasTxForm )
	{
		if ( eChangeType & PCL_RESET_PIVOTS )
		{
			m_PlotPoint.SetLocalOrigin( vec3_origin );
			ResetControlPivot();
		}
		else
		{
			UpdateWorldSpacePivotFromControl();
		}

		if ( bRebuildHiearchy )
		{
			m_PlotPoint.OnRebuildHierarchy();
		}
		else if ( eChangeType & PCL_RESAMPLE_LOGS )
		{
			m_PlotPoint.OnPreviewChanged( eChangeType );
		}

		UpdatePathPoints();
	}
}

void CViewPortArea::PaintTransformPath()
{	
	if ( m_bShowTransformPath == false )
		return;

	if ( !m_pDoc ||
		( !m_pDoc->IsPaused() && !IsDoingRunningTimeSelection() ) || 
		( m_pDoc->IsScrubbing() && !m_pDoc->IsStepping() ) )
		return;

	if ( ( m_bHidePathsWhenUpdatingCamera && m_bUpdatingCamera ) ||
		  ( m_bSelectingTransforms && !input()->IsMouseDown( MOUSE_RIGHT ) ) )
		return;

	CDmeDag *pWorkCameraParent = g_pMovieMaker->GetAnimationSetController()->GetWorkCameraParent();
	m_PlotPoint.DoPaint( pWorkCameraParent );
}

void CViewPortArea::SetHidePathsWhenUpdatingCamera( bool bState )
{
	m_bHidePathsWhenUpdatingCamera = bState;
}

bool CViewPortArea::ShouldHidePathsWhenUpdatingCamera() const
{
	return m_bHidePathsWhenUpdatingCamera;
}

void CViewPortArea::SetUseKeyTimes( bool bState )
{
	if ( m_bUseKeyTimes == bState )
		return;
	m_bUseKeyTimes = bState;
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "ViewPortArea::SetUseKeyTimes\n" );
}

bool CViewPortArea::IsUsingKeyTimes() const
{
	return m_bUseKeyTimes;
}

void CViewPortArea::SetPathFramesPerSecond( float flFPS )
{
	if ( m_flPathFramesPerSecond == flFPS )
		return;
	m_flPathFramesPerSecond = flFPS;
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "ViewPortArea::SetPathFramesPerSecond\n" );
}

float CViewPortArea::GetPathFramesPerSecond() const
{
	return m_flPathFramesPerSecond;
}

void CViewPortArea::SetPlotPointWorldSpace( CDmElement *pControl, const Vector &vecWorldPos )
{
	Assert( IsTransformControl( pControl ) );
	
	// Update the current control and world space position for the plot point, this is used in 
	// restoring the plot point offset when switching logs that have the same transform.
	m_hCurPlotPointControl = pControl;

	// Don't update the path the control and position have not changed
	if ( m_PlotPoint.GetControl() == pControl )
	{		
		Vector worldPos = m_PlotPoint.GetAbsOrigin();
		if ( VectorCompare( worldPos, vecWorldPos ) )
			return;
	}

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();

	// Rebuild hierarchy, etc. (will call SetActive( true ) )
	m_PlotPoint.Init( pShot, pControl, true, m_pDoc->GetWorkCameraParent(), false );
	m_PlotPoint.SetAbsOrigin( m_pDoc->GetTime(), vecWorldPos, false );
	m_PlotPoint.OnRebuildHierarchy();
}

void CViewPortArea::GetPlotPointLabel( char *buf, size_t bufsize )
{
	if ( !m_PlotPoint.IsActive() || !m_PlotPoint.GetControl() )
	{
		Q_strncpy( buf, "(no point of interest)", bufsize );
	}
	else
	{
		m_PlotPoint.GetControl()->GetValueAsString( "name", buf, bufsize );
	}
}

void CViewPortArea::SetOrthoCamera()
{
	if ( m_pDoc )
	{
		m_pDoc->SetOrthoCamera();
	}
}

void CViewPortArea::ClearOrthoCamera()
{
	if ( m_pDoc )
	{
		m_pDoc->ClearOrthoCamera();
	}
}

bool CViewPortArea::IsOrtho() const
{
	if ( m_pDoc )
	{
		return m_pDoc->IsOrtho();
	}

	return false;
}

CDmeCamera *CViewPortArea::GetWorkCamera()
{
	if ( m_pDoc )
	{
		return m_pDoc->GetWorkCamera();
	}
	return NULL;
}

bool CViewPortArea::IsActiveToolBeingManipulated() const
{
	return GetActiveTool() && GetActiveTool()->IsBeingManipulated();
}

bool CViewPortArea::IsTransformBeingManipulated() const
{
	if ( GetActiveTool() == m_pMoveTxFormTool )
	{
		return m_pMoveTxFormTool->IsTransformBeingManipulated();
	}
	return false;
}

void CViewPortArea::SetPivotToPlotPoint()
{
	SetPivotPointWorldSpace( m_PlotPoint.GetAbsOrigin() );
}

bool CViewPortArea::ShowTransformLabels() const
{	
	return m_bShowTransformLabels;
}

void CViewPortArea::SetShowTransformLabels( bool bShow )
{
	m_bShowTransformLabels = bShow;
}

bool CViewPortArea::ShowTransformLocators() const
{
	return m_bShowTransformLocators;
}

void CViewPortArea::SetShowTransformLocators( bool bShow )
{
	m_bShowTransformLocators = bShow;
}

bool CViewPortArea::ShowTransformPath() const
{
	return m_bShowTransformPath;
}

void CViewPortArea::SetShowTransformPath( bool bShow )
{
	m_bShowTransformPath = bShow;
}

bool CViewPortArea::ShowPathBumpers() const
{
	return m_bShowPathBumpers;
}

void CViewPortArea::SetShowPathBumpers( bool bShow )
{
	m_bShowPathBumpers = bShow;
}

bool CViewPortArea::ShowBookmarks() const
{
	return m_bShowBookmarks;
}

void CViewPortArea::SetShowBookmarks( bool bShow )
{
	m_bShowBookmarks = bShow;
}

TransformPathDuration_t CViewPortArea::GetTransformPathDuration() const
{
	return m_transformPathDuration;
}

void CViewPortArea::SetTransformPathDuration( TransformPathDuration_t duration )
{
	m_transformPathDuration = duration;
}

bool CViewPortArea::IsPlotPointRelativeToWorkCamera() const
{
	return m_bPlotPointRelativeToWorkCamera;
}

void CViewPortArea::SetPlotPointRelativeToWorkCamera( bool bRelative )
{
	m_bPlotPointRelativeToWorkCamera = bRelative;
}

bool CViewPortArea::IsPlotPointShowingPulse() const
{
	return m_bPlotPointShowingPulse;
}

void CViewPortArea::SetPlotPointShowingPulse( bool bUsePulse )
{
	m_bPlotPointShowingPulse = bUsePulse;
}

void CViewPortArea::SetMouseWaving( bool bWaving )
{
	m_bMouseWaving = bWaving;
}

bool CViewPortArea::IsMouseWaving() const
{
	return m_bMouseWaving;
}

void CViewPortArea::SetDoingRunningTimeSelection( bool bSelecting )
{
	m_bRunningTimeSelection = bSelecting;
}

bool CViewPortArea::IsDoingRunningTimeSelection() const
{
	return m_bRunningTimeSelection;
}

CDmePuppet *CViewPortArea::FindPuppetUnderCursor( CUtlVector< CDmeDag *> *pSelectionList )
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	GetActiveTool()->ScreenToLocal( mx, my );

	return m_pMoveTxFormTool->FindPuppetAtLocation( mx, my, pSelectionList );
}

//-----------------------------------------------------------------------------

bool CViewPortArea::IsHandlingMouseDoublePressed()
{
	return false;
}
