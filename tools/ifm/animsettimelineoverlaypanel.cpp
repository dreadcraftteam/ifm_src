//====== Copyright © 1996-2007, Valve Corporation, All rights reserved. =======
//
// Purpose: A panel which sits over the timelines and edits animation set data 
//
//=============================================================================

#include "cbase.h"
#include "animsettimelineoverlaypanel.h"
#include "materialsystem/imesh.h"
#include "movieobjects/dmetimeselection.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmechannel.h"
#include "vgui/isurface.h"
#include "vgui_controls/controls.h"
#include "toolframework/ienginetool.h"
#include "toolutils/enginetools_int.h"
#include "moviemaker.h"
#include "moviedoc.h"
#include "timeselectionuipanel.h"
#include "clipeditortimelinepage.h"
#include "toolviewportpage.h"
#include "viewportarea.h"
#include "dmetransformpath.h"
#include "AnimationSetEditor.h"
#include "dme_controls/BaseAnimSetAttributeSliderPanel.h"
#include "dme_controls/attributeslider.h"
#include "movieobjects/dmeusersettings.h"

using namespace vgui;

extern ConVar sfm_debugpreviewchanges;
extern ConVar ifm_ts_handle_size;
//-----------------------------------------------------------------------------
// constructor, destructor
//-----------------------------------------------------------------------------
CAnimSetTimelineOverlayPanel::CAnimSetTimelineOverlayPanel( vgui::Panel *pParent, const char *pPanelName, CClipEditorTimelinePage *pOwner ) :
	BaseClass( pParent, pPanelName )
{
	m_pOwner = pOwner;
	m_pDoc = NULL;
	m_bForceRebuildPreviewHelpers = false;
	m_flForceRebuildRequestTime = -1.0f;
	m_nCurveX = 0;
	m_nCurveY = 0;
	m_nCurveWidth = 0;
	m_nCurveHeight = 0;

	g_pMovieMaker->AddDocumentChangedListener( this );
	g_pMovieMaker->AddPreviewChangedListener( this );
	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->AddControlSelectionChangedListener( this );
	}

	m_pTimeSelection = new CTimeSelectionUIPanel( this, "TimeSelection", this );
	m_pTimeSelection->SetVisible( true );

	m_bDrawSampleDots = false;
	m_bDeleteAddsSamples = true;

	// Allocate a white material
	m_pWhite.Init( "vgui/white", TEXTURE_GROUP_OTHER, false );
	if ( !m_pWhite )
	{
		Warning("Unable to load material vgui/white!\n");
	}

	m_nWindowPos[ 0 ] = m_nWindowPos[ 1 ] = INT_MIN;

	SetPaintBackgroundEnabled( true );
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
	SetDropEnabled( true );
	m_pTimeSelection->SetKeyBoardInputEnabled( false );
}

CAnimSetTimelineOverlayPanel::~CAnimSetTimelineOverlayPanel()
{
	if ( m_pWhite )
	{
		m_pWhite.Shutdown();
	}

	g_pMovieMaker->RemovePreviewChangedListener( this );
	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->RemoveControlSelectionChangedListener( this );
	}

	CDisableUndoScopeGuard sg;

	int c = m_PreviewHelper.Count();
	for ( int i = 0; i < c; ++i )
	{
		PreviewHelper_t& helper = m_PreviewHelper[ i ];

		for ( int j = 0 ; j < helper.m_hPreviewLayers.Count(); ++j )
		{
			if ( helper.m_hPreviewLayers[ j ].Get() )
			{
				g_pDataModel->DestroyElement( helper.m_hPreviewLayers[ j ]->GetHandle() );
			}
		}
	}
	m_PreviewHelper.RemoveAll();
	if ( m_hPreviewHelperLog.Get() )
	{
		g_pDataModel->DestroyElement( m_hPreviewHelperLog->GetHandle() );
	}
}


//-----------------------------------------------------------------------------
// Scheme settings
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_CurveOtherColor	= pScheme->GetColor( "IFM.CurveOtherLayer", Color(150, 150, 150, 255) );
	m_CurveColor[0]		= pScheme->GetColor( "IFM.CurveBaseLayer", Color(0, 255, 255, 255) );
	m_CurveColor[1]		= pScheme->GetColor( "IFM.CurveWriteLayer", Color(220, 200, 50, 255) );
}

	
//-----------------------------------------------------------------------------
// Called when the document changes
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );

	CDisableUndoScopeGuard sg;
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( pTimeSelection )
	{
		RecordingState_t recordingState = pTimeSelection->GetRecordingState();
		g_pMovieMaker->SetRecordingState( recordingState );
	}
}

	
//-----------------------------------------------------------------------------
// Returns the panel to put the head under
//-----------------------------------------------------------------------------
Panel* CAnimSetTimelineOverlayPanel::GetHeadParentPanel()
{
	return m_pTimeSelection;
}


//-----------------------------------------------------------------------------
// Toggles modes
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnToggleAttachedMode()
{
	g_pMovieMaker->SetTimeSelectionModeType( ( g_pMovieMaker->GetTimeSelectionModeType() != CIFMTool::MODE_DETACHED ) ? CIFMTool::MODE_DETACHED : CIFMTool::MODE_ATTACHED );
}

bool CAnimSetTimelineOverlayPanel::IsKeyOverridden( KeyCode code, int modifiers )
{
	if ( !IsVisible() )
		return false;

//	bool bAltDown = ( modifiers & MODIFIER_ALT ) != 0;
	bool bControlDown = ( modifiers & MODIFIER_CONTROL ) != 0; 
//	bool bShiftDown = ( modifiers & MODIFIER_SHIFT ) != 0; 
	switch( code )
	{
	case KEY_TAB:
	case KEY_M:
	case KEY_N:
	case KEY_R:
	case KEY_SPACE:
	case KEY_PERIOD:
	case KEY_COMMA:
	case KEY_DELETE:
	case KEY_F1:
	case KEY_BACKQUOTE:
	case KEY_S:
	case KEY_A:
	case KEY_P:
	case KEY_C:
	case KEY_F:
	case KEY_LEFT:
	case KEY_RIGHT:
	case KEY_UP:
	case KEY_DOWN:
	case KEY_HOME:
	case KEY_END:
	case KEY_LBRACKET:
	case KEY_RBRACKET:
	case KEY_PAD_DECIMAL:	// delete
	case KEY_PAD_7:			// home
	case KEY_PAD_1:			// end
		return false;

	case KEY_X:
	case KEY_V:
	case KEY_Z:
		return !bControlDown;

	default:
		return true;
	}
}


void CAnimSetTimelineOverlayPanel::OnActivatePresetQuickMenu()
{
	if ( g_pMovieMaker->GetViewport() )
	{
		g_pMovieMaker->GetViewport()->OnActivatePresetQuickMenu();
	}
}


void CAnimSetTimelineOverlayPanel::OnRepeatQuickPreset()
{
	if ( g_pMovieMaker->GetViewport() )
	{
		g_pMovieMaker->GetViewport()->OnRepeatQuickPreset();
	}
}


void CAnimSetTimelineOverlayPanel::OnKeyCodeReleased( vgui::KeyCode code )
{
	if ( code == KEY_W && IsVisible() )
	{
		g_pMovieMaker->GetViewport()->OnKeyCodeReleased( code );
		return;
	}

	BaseClass::OnKeyCodeReleased( code );
}


//-----------------------------------------------------------------------------
// Paints the background
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::PaintBackground()
{
	Color c = CDmeUserSettings::GetSettingsValue< Color >( "uiSettings\\animationSetOverlayBackground", Color( 0, 0, 0, 192 ) );
	surface()->DrawSetColor( c );
	surface()->DrawFilledRect( m_nCurveX, m_nCurveY, m_nCurveX + m_nCurveWidth, m_nCurveY + m_nCurveHeight );
}


//-----------------------------------------------------------------------------
// Paints the panel
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::Paint()
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::Paint", "SFM" );

	BaseClass::Paint();
	if ( m_pOwner != NULL )
	{
		// Make sure the log preview is not drawn if the clip editor 
		// timeline page is completely faded out.
		if ( m_pOwner->GetAlpha() > 0 )
		{
			DrawLogPreview();
			DrawTimeSelection();
		}
	}
}


//-----------------------------------------------------------------------------
// Drag/drop
//-----------------------------------------------------------------------------
bool CAnimSetTimelineOverlayPanel::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		KeyValues *pData = msglist[ i ];
		if ( pData->FindKey( "color" ) )
			return true;
	}
	return false;
}

void CAnimSetTimelineOverlayPanel::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		KeyValues *pData = msglist[ i ];
		if ( pData->FindKey( "color" ) )
		{
			Color c = pData->GetColor( "color" );
			CDmeUserSettings::SetSettingsValue( "uiSettings\\animationSetOverlayBackground", c );
			return;
		}
	}
}


//-----------------------------------------------------------------------------
// Returns pixels for various special times in the time selection 
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::GetPixelsForTimes( DmeTime_t curtime, int p[ TS_TIME_COUNT ] )
{
	DmeTime_t t[TS_TIME_COUNT];
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( pTimeSelection )
	{
		pTimeSelection->GetTimeSelectionTimes( curtime, t );
		for ( int i = 0; i < TS_TIME_COUNT; ++i )
		{
			p[ i ] = GetPixelForTime( t[ i ] );
		}
	}
}


//-----------------------------------------------------------------------------
// On mouse wheeled
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnMouseWheeled( int nDelta )
{
	bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	if ( bShiftDown )
	{
		m_pTimeSelection->HandleMouseWheel( nDelta );
		return;
	}

	BaseClass::OnMouseWheeled( nDelta );
}

//-----------------------------------------------------------------------------
// On mouse pressed
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnMousePressed( vgui::MouseCode code )
{
	BaseClass::OnMousePressed( code );

	switch( code )
	{
	case MOUSE_RIGHT:
		m_pTimeSelection->OpenContextMenu();
		break;
	}
}


//-----------------------------------------------------------------------------
// Layout
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::SetCurveDisplayBounds( int x, int y, int w, int h )
{
	m_nCurveX = x;
	m_nCurveY = y;
	m_nCurveWidth = w;
	m_nCurveHeight = h;
}


//-----------------------------------------------------------------------------
// Layout
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	if ( !IsVisible() )
		return;

	UpdateTimeSelection();
	// g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CAnimSetTimelineOverlayPanel::PerformLayout\n" );
}


//-----------------------------------------------------------------------------
// Chain to owner
//-----------------------------------------------------------------------------
DmeTime_t CAnimSetTimelineOverlayPanel::GetTimeForPixel( int pixel ) const
{
	int x, y;
	const_cast<CAnimSetTimelineOverlayPanel*>( this )->GetPos( x, y );
	return m_pOwner->GetTimeForPixel( pixel + x );
}

int CAnimSetTimelineOverlayPanel::GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle ) const
{
	int x, y;
	const_cast<CAnimSetTimelineOverlayPanel*>( this )->GetPos( x, y );
	return m_pOwner->GetPixelForTime( t, roundStyle ) - x;
}

float CAnimSetTimelineOverlayPanel::GetPixelsPerSecond() const
{
	return m_pOwner->GetPixelsPerSecond();
}


//-----------------------------------------------------------------------------
// Purpose: Returns which edge region the specified pixel is in, if any.
//-----------------------------------------------------------------------------
TimeSelectionEdge_t CAnimSetTimelineOverlayPanel::GetEdgeForPixel( int pixel ) const
{
	int x, y;
	const_cast<CAnimSetTimelineOverlayPanel*>( this )->GetPos( x, y );
	return m_pOwner->GetEdgeForPixel( pixel + x );
}




//-----------------------------------------------------------------------------
// Returns how much alpha to use for the tick mark for the scaler panels
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::GetAlphaForTickMark( DmeTime_t t, DmeTime_t curtime, byte& alpha )
{
	if ( !m_pDoc || !IsTimeSelectionModeEnabled() )
		return;

	GetTimeSelection()->GetAlphaForTime( t, curtime, alpha );
}


//-----------------------------------------------------------------------------
// Operation to smooth log samples
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnSmooth()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	doc->FilterSamples( FILTER_SMOOTH );
	UpdateTimeSelection();
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CAnimSetTimelineOverlayPanel::OnSmooth\n" );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnCenter()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	CDmeTimeSelection *ts = GetTimeSelection();
	Assert( ts );
	if ( !ts )
		return;

	// Fixme, should this be in localtime?
	DmeTime_t t = doc->GetTime();

	DmeTime_t tl = ts->GetAbsHold( t, 0 );
	DmeTime_t tr = ts->GetAbsHold( t, 1 );

	bool wasRelative = ts->IsRelative();
	ts->SetRelative( t, false );

	DmeTime_t newTime = doc->SnapTimeToFrame( ( tl + tr ) * 0.5f );

	if ( g_pDataModel->IsUndoEnabled() )
	{
		CUndoJumpToTime *pUndo = new CUndoJumpToTime( m_pOwner, t, newTime );
		g_pDataModel->AddUndoElement( pUndo );
	}

	m_pOwner->SetHeadTime( newTime );

	ts->SetRelative( newTime, wasRelative );

	UpdateTimeSelection();
	// g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CAnimSetTimelineOverlayPanel::OnCenter\n" );
}


static void OutputPolygon( CUtlVector< Vector2D >& coords, int x0, int y0, int x1, int y1 )
{
	Vector2D c;
	c.x = x0;
	c.y = y0;
	coords.AddToTail( c );
	c.x = x0;
	c.y = y1;
	coords.AddToTail( c );
	c.x = x1;
	c.y = y1;
	coords.AddToTail( c );
	c.x = x1;
	c.y = y0;
	coords.AddToTail( c );
}

static void ComputeAreaUnderSpline( 
	CurveData_t &curveData,
	int screenleft, int screenright, 
	int x0, int y0, int x1, int y1, 
	bool ascendingFromLeft, 
	bool invertY,
	int interpolatorType ) // interpolatortypes.h
{

	if ( x1 == x0 )
		return;
	if ( y1 == y0 )
		return;

	//  x0, y0  ---- x1, y0
	//  |                 |
	//  |                 |
	//  x0, y1  ---- x1, y1
	;

	// Build up the array
	Vector points[ 4 ];
	if ( ascendingFromLeft )
	{
		points[ 0 ].Init( x0, y1, 0.0f );
		points[ 1 ].Init( x0, y1, 0.0f );
		points[ 2 ].Init( x1, y0, 0.0f );
		points[ 3 ].Init( x1, y0, 0.0f );
	}
	else
	{
		// Descending
		points[ 0 ].Init( x0, y1, 0.0f );
		points[ 1 ].Init( x0, y1, 0.0f );
		points[ 2 ].Init( x1, y0, 0.0f );
		points[ 3 ].Init( x1, y0, 0.0f );
	}

	Vector out;
	float fstep = 1.0f / (float)( x1 - x0 );
	float xplusonehalf = (float)x0 + 0.5f;
	float f = (float)( xplusonehalf - x0 ) * fstep;

	int outy = 0;
	int prevy = outy;
	int prevx = x0;

	bool started = false;

	int x = x0;
	for ( ; x <= x1; ++x )
	{
		int outx = ascendingFromLeft ? x : ( x1 - ( x - x0 ) );

		if ( outx < screenleft || outx > screenright )
		{
			if ( ascendingFromLeft && ( outx > screenright ) ||
				 !ascendingFromLeft && ( outx < screenleft ) )
			{
				break;
			}
			continue;
		}

		if ( !started )
		{
			started = true;
			Interpolator_CurveInterpolate
			( 
			interpolatorType, 
			points[ 0 ], 
			points[ 1 ], 
			points[ 2 ], 
			points[ 3 ], 
			f, 
			out 
			);

			outy = (int)( out.y + 0.5f );
			prevy = outy;
			prevx = x;
		}

		xplusonehalf = (float)x + 0.5f;
		 f = (float)( xplusonehalf - x0 ) * fstep;
		// Build quads
		
		Interpolator_CurveInterpolate
		( 
			interpolatorType, 
			points[ 0 ], 
			points[ 1 ], 
			points[ 2 ], 
			points[ 3 ], 
			f, 
			out 
		);

		outy = (int)( out.y + 0.5f );
		if ( outy == prevy )
			continue;

		// Found a change, output previous polygon

		OutputPolygon( curveData.data, prevx, y1, x, prevy );

		curveData.linePoints.AddToTail( Vector2D( prevx, prevy ) );

		prevy = outy;
		prevx = x;
	}

	// Output the final polygon
	if ( started )
	{
		OutputPolygon( curveData.data, prevx, y1, x, prevy );
	}

	curveData.linePoints.AddToTail( Vector2D( prevx, prevy ) );

	if ( !ascendingFromLeft )
	{
		int c = curveData.data.Count();
		for ( int i = 0; i < c; ++i )
		{
			Vector2D *vec = &curveData.data[ i ];

			vec->x = x1 - ( vec->x - x0 );
		}
		c = curveData.linePoints.Count();
		for ( int i = 0 ; i < c; ++i )
		{
			Vector2D *vec = &curveData.linePoints[ i ];
			vec->x = x1 - ( vec->x - x0 );
		}
	}

	if ( invertY )
	{
		int c = curveData.data.Count();
		for ( int i = 0; i < c; ++i )
		{
			Vector2D *vec = &curveData.data[ i ];

			vec->y = y1 - ( vec->y - y0 );
		}
		c = curveData.linePoints.Count();
		for ( int i = 0 ; i < c; ++i )
		{
			Vector2D *vec = &curveData.linePoints[ i ];
			vec->y = y1 - ( vec->y - y0 );
		}
	}

	Assert( ( curveData.data.Count() % 4 ) == 0 );
	curveData.clockwise = ascendingFromLeft ^ invertY;
}

static void DrawAreaUnderSpline( 
	const CurveData_t &curveData,
	float zpos,
	const Color& clr, 
	const Color& bordercolor,
	CMaterialReference& hMaterial )
{
	if ( !curveData.data.Count() )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, hMaterial );

	Assert( ( curveData.data.Count() % 4 ) == 0 );

	int numQuads = curveData.data.Count() / 4;

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, numQuads );

	if ( curveData.clockwise )
	{
		int index = 0;
		for ( int q = 0; q < numQuads; ++q )
		{
			// clockwise
			const Vector2D* vec = &curveData.data[ index++ ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index++ ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 0.0f, 1.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index++ ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index++ ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 1.0f, 0.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
			
		}
	}
	else
	{
		int index =  4 * numQuads - 1;
		for ( int q = 0; q < numQuads; ++q )
		{
			// counter-clockwise
			const Vector2D* vec = &curveData.data[ index-- ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index-- ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 0.0f, 1.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index-- ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

			vec = &curveData.data[ index-- ];

			meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
			meshBuilder.TexCoord2f( 0, 1.0f, 0.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
		}
	}
	
	meshBuilder.End();
	pMesh->Draw();

	int linePointCount = curveData.linePoints.Count();
	if ( linePointCount >= 2 )
	{
		meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, linePointCount );

		int index = 0;
		for ( int line = 0; line < linePointCount; ++line )
		{
			// clockwise
			const Vector2D *vec = &curveData.linePoints[ index++ ];

			meshBuilder.Color4ub( bordercolor[0], bordercolor[1], bordercolor[2], bordercolor[3] );
			meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
			meshBuilder.Position3f( vec->x, vec->y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
		}
		
		meshBuilder.End();
		pMesh->Draw();
	}
}

struct Timeline_Triangle_t
{
	Vector m_Position[ 3 ];
	Vector2D m_TexCoord[ 3 ];
	Color m_Color;
};

static void DrawTriangles( IMesh *pMesh, CUtlVector< Timeline_Triangle_t > &list )
{
	if ( list.Count() <= 0 )
		return;

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, list.Count() );
	for ( int i = 0; i < list.Count(); ++i )
	{
		const Timeline_Triangle_t &data = list[ i ];

		for ( int j = 0; j < 3; ++j )
		{
			meshBuilder.Color4ub( data.m_Color[0], data.m_Color[1], data.m_Color[2], data.m_Color[3] );
			meshBuilder.TexCoord2f( 0, data.m_TexCoord[ j ].x, data.m_TexCoord[ j ].y );
			meshBuilder.Position3f( data.m_Position[ j ].x, data.m_Position[ j ].y, data.m_Position[ j ].z );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
		}
	}

	meshBuilder.End();
}

void DrawInfiniteJaggedEdge( int edge, IMesh *pMesh, const Color &c, float x0, float x1, float y0, float y1, float z, bool bHalfShift )
{
	float flHeight = y0 - y1;
	if ( flHeight <= 0.0f )
		return;

	float flStrideX = x1 - x0;
	if ( flStrideX < 1.0f )
	{
		flStrideX = 1.0f;
	}

	float flStrideY = flStrideX * 1.5f;

	int nFullTriangles = MAX( 1, (int)( flHeight / flStrideY ) );

	flStrideY = flHeight / (float)nFullTriangles;

	CUtlVector< Timeline_Triangle_t > triangleList;

	Timeline_Triangle_t tri;
	tri.m_Color = c;

	float currenty = y1;

	float miny = currenty;
	float maxy = currenty + ( nFullTriangles * flStrideY );

	if ( bHalfShift )
	{
		currenty -= ( flStrideY / 2 );
		++nFullTriangles;
	}

	for ( int i = 0; i < nFullTriangles; ++i )
	{
		float nexty = currenty + flStrideY;
		float midy = ( nexty + currenty ) * 0.5f;

		float starty = currenty;
		float endy = nexty;

		if ( starty < miny )
			starty = miny;
		if ( endy > maxy )
			endy = maxy;

		if ( edge == 1 )
		{
			tri.m_Position[ 0 ].Init( x0, starty, z );
			tri.m_TexCoord[ 0 ].Init( 0.0f, 0.0f );

			tri.m_Position[ 1 ].Init( x1, midy, z );
			tri.m_TexCoord[ 1 ].Init( 1.0f, 0.5f  );

			tri.m_Position[ 2 ].Init( x0, endy, z );
			tri.m_TexCoord[ 2 ].Init( 0.0f, 1.0f );
		}
		else
		{
			tri.m_Position[ 0 ].Init( x1, starty, z );
			tri.m_TexCoord[ 0 ].Init( 1.0f, 0.0f );

			tri.m_Position[ 1 ].Init( x1, endy, z );
			tri.m_TexCoord[ 1 ].Init( 1.0f, 1.0f );

			tri.m_Position[ 2 ].Init( x0, midy, z );
			tri.m_TexCoord[ 2 ].Init( 0.0f, 0.5f );
		}

		triangleList.AddToTail( tri );

		currenty += flStrideY;
	}

	DrawTriangles( pMesh, triangleList );
}

// x0, x1, y0, y1 = left, right, bottom, top
void BuildRect( CMeshBuilder &meshBuilder, const Color &c, float x0, float x1, float y0, float y1, float z )
{
	meshBuilder.Color4ub( c[0], c[1], c[2], c[3] );
	meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
	meshBuilder.Position3f( x1, y0, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( c[0], c[1], c[2], c[3] );
	meshBuilder.TexCoord2f( 0, 0.0f, 1.0f );
	meshBuilder.Position3f( x0, y0, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( c[0], c[1], c[2], c[3] );
	meshBuilder.TexCoord2f( 0, 1.0f, 0.0f );
	meshBuilder.Position3f( x0, y1, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( c[0], c[1], c[2], c[3] );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.Position3f( x1, y1, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
}

void DrawGradientRect( IMesh *pMesh, const Color &cLeft, const Color &cRight, float x0, float x1, float y0, float y1, float z )
{
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Color4ub( cRight[0], cRight[1], cRight[2], cRight[3] );
	meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
	meshBuilder.Position3f( x1, y0, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( cLeft[0], cLeft[1], cLeft[2], cLeft[3] );
	meshBuilder.TexCoord2f( 0, 0.0f, 1.0f );
	meshBuilder.Position3f( x0, y0, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( cLeft[0], cLeft[1], cLeft[2], cLeft[3] );
	meshBuilder.TexCoord2f( 0, 1.0f, 0.0f );
	meshBuilder.Position3f( x0, y1, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.Color4ub( cRight[0], cRight[1], cRight[2], cRight[3] );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.Position3f( x1, y1, z );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

	meshBuilder.End();
}

void CAnimSetTimelineOverlayPanel::DrawTimeSelection()
{
	if ( !m_pWhite || !m_pDoc || !IsTimeSelectionModeEnabled() )
		return;

	// Because the time selection ui is in "screen" space, we have to recompute it if this panel has moved at all...
	int x, y;
	GetPos( x, y );
	LocalToScreen( x, y );
	if ( m_nWindowPos[ 0 ] != x || m_nWindowPos[ 1 ] != y )
	{
		m_nWindowPos[ 0 ] = x;
		m_nWindowPos[ 1 ] = y;
		UpdateTimeSelection();
	}

	DmeTime_t curtime = m_pDoc->GetTime();

	// Draw it as an overlay
	Color leftColor( 0, 0, 0, 63 );
	Color rightColor( 255, 255, 0, 63 );
	Color midColor( 0, 200, 0, 63 );
	Color otherColor( 200, 200, 250, 31 );

	Color leftColorOpaque( 0, 0, 0, 255 );
	Color rightColorOpaque( 255, 255, 0, 255 );
	Color leftOutlineColor( 255, 255, 0, 128 );
	Color rightOutlineColor( 0, 0, 0, 128 );

	Color selectionBarColor( 128, 128, 128, 128 );

	Color bgColor[ 2 ];
	bgColor[ 0 ] = Color( 41, 82, 4, 255 );
	bgColor[ 1 ] = Color( 87, 188, 0, 255 );

	if ( g_pChannelRecordingMgr->IsModificationLayerVisible() )
	{
		midColor = Color( 255, 153, 35, 32 );
		otherColor = Color( 255, 204, 145, 24 );

		bgColor[ 0 ] = Color( 82, 41, 4, 255 );
		bgColor[ 1 ] = Color( 188, 87, 0, 255 );
	}

	Color bgColorNoAlpha;
	bgColorNoAlpha = bgColor[ 0 ];
	bgColorNoAlpha[ 3 ] = 0;

	float zpos = surface()->GetZPos();
	int ofsx = 0, ofsy = 0;
	LocalToScreen( ofsx, ofsy );

	int y0 = ofsy + GetTall() - 1;
	int y1 = ofsy + GetTall() - 1 - TIMELINE_TICK_TRACK_HEIGHT - TIMELINE_BORDER;
	int y2 = ofsy + TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER;
	int y3 = ofsy;

	int nSelectionBarWidth = 2;

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();

	DmeTime_t preFalloff  = pTimeSelection->GetAbsFalloff( curtime, 0 );
	DmeTime_t preHold     = pTimeSelection->GetAbsHold   ( curtime, 0 );
	DmeTime_t postHold    = pTimeSelection->GetAbsHold   ( curtime, 1 );
	DmeTime_t postFalloff = pTimeSelection->GetAbsFalloff( curtime, 1 );

	int nPreFalloff  = ofsx + clamp( GetPixelForTime( preFalloff ),  0, GetWide() - 1 );
	int nPreHold     = ofsx + clamp( GetPixelForTime( preHold ),     0, GetWide() - 1 );
	int nPostHold    = ofsx + clamp( GetPixelForTime( postHold ),    0, GetWide() - 1 );
	int nPostFalloff = ofsx + clamp( GetPixelForTime( postFalloff ), 0, GetWide() - 1 );

	// Get min handle size
	int nMinHandleSize = ifm_ts_handle_size.GetFloat();

	CMatRenderContextPtr pRenderContext( materials );

	// Has left falloff?
	if ( preFalloff < preHold )
	{
		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );

		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

		// middle
		BuildRect( meshBuilder, otherColor, nPreFalloff, nPreHold, y1, y2, zpos );

		meshBuilder.End();
		pMesh->Draw();

		DrawAreaUnderSpline( m_CurveData[ LEFT_TOP    ], zpos, leftColor, rightColor, m_pWhite );
		DrawAreaUnderSpline( m_CurveData[ LEFT_BOTTOM ], zpos, leftColor, rightColor, m_pWhite );
	}

	// Has middle ground?
	if ( preHold < postHold )
	{
		// middle
		int nMidSpace = nPostHold - nPreHold;

		bool bLeftInfinite = pTimeSelection->IsInfinite( 0 );
		bool bRightInfinite = pTimeSelection->IsInfinite( 1 );
		bool bEither = bLeftInfinite || bRightInfinite;

		int nLeft = nPreHold;
		int nRight = nPostHold;

		if ( bEither )
		{
			nMinHandleSize = MIN( nMinHandleSize, nMidSpace );

			if ( bLeftInfinite )
			{
				nLeft += nMinHandleSize;
			}
			if ( bRightInfinite )
			{
				nRight -= nMinHandleSize;
			}
		}

		bool bShouldFlash[ 2 ] = { false, false };
		if ( bEither )
		{
			VPANEL mouseFocus = input()->GetMouseFocus();
			if ( mouseFocus != 0 )
			{
				extern const char *GetVGuiControlsModuleName();

				Panel *pMouseFocus = ipanel()->GetPanel( mouseFocus, GetVGuiControlsModuleName() );
				if ( pMouseFocus )
				{
					CMouseDraggablePanel *pDraggable = dynamic_cast< CMouseDraggablePanel * >( pMouseFocus );
					if ( pDraggable )
					{
						CMouseDragOperation *pOperation = pDraggable->FindBestOperationForModifierKeys();
						if ( pOperation )
						{
							CModifyTimeSelectionOperation *pTimeModify = dynamic_cast< CModifyTimeSelectionOperation  * >( pOperation );
							if ( pTimeModify )
							{
								TimeOpType_t opType = pTimeModify->GetOpType();
								switch ( opType )
								{
								default:
									break;
								case OPTYPE_LEFTFALLOFF_MAINTAIN:
									bShouldFlash[ 0 ] = true;
									break;
								case OPTYPE_RIGHTFALLOFF_MAINTAIN:
									bShouldFlash[ 1 ] = true;
									break;
								}
							}
						}
					}
				}
			}
		}

		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );

		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_QUADS, 3 );

		// Top, middle, bottom
		BuildRect( meshBuilder, midColor, nPreHold, nPostHold, y2, y3, zpos );
		BuildRect( meshBuilder, midColor, nPreHold, nPostHold, y1, y2, zpos );
		BuildRect( meshBuilder, midColor, nPreHold, nPostHold, y0, y1, zpos );

		meshBuilder.End();
		pMesh->Draw();

		float flBlendInScale = 2.0f;

		if ( bLeftInfinite )
		{
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
			DrawInfiniteJaggedEdge( 1, pMesh, bgColor[ 0 ], nPreHold, nLeft, y0, y3, zpos, false );
			pMesh->Draw();
		
			if ( bShouldFlash[ 0 ] )
			{
				{
					IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
					DrawInfiniteJaggedEdge( 0, pMesh, bgColor[ 1 ], nPreHold, nLeft, y0, y3, zpos, true );
					pMesh->Draw();
				}
				{					
					IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
					DrawGradientRect( pMesh, bgColor[ 1 ], bgColorNoAlpha, nLeft, nLeft + flBlendInScale * ( nLeft - nPreHold ), y0, y3, zpos );
					pMesh->Draw();
				}
			}
		}

		if ( bRightInfinite )
		{
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
			DrawInfiniteJaggedEdge( 0, pMesh, bgColor[ 0 ], nRight, nPostHold, y0, y3, zpos, false );
			pMesh->Draw();

			if ( bShouldFlash[ 1 ] )
			{
				{
					IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
					DrawInfiniteJaggedEdge( 1, pMesh, bgColor[ 1 ], nRight, nPostHold, y0, y3, zpos, true );
					pMesh->Draw();
				}
				{
					IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
					DrawGradientRect( pMesh, bgColorNoAlpha, bgColor[ 1 ], nRight - flBlendInScale * ( nPostHold - nRight ), nRight, y0, y3, zpos );
					pMesh->Draw();
				}
			}
		}
	}

	// Has right falloff?
	if ( postHold < postFalloff )
	{
		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );

		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

		// middle
		BuildRect( meshBuilder, otherColor, nPostHold, nPostFalloff, y1, y2, zpos );

		meshBuilder.End();
		pMesh->Draw();

		DrawAreaUnderSpline( m_CurveData[ RIGHT_TOP    ], zpos, rightColor, leftColor, m_pWhite );
		DrawAreaUnderSpline( m_CurveData[ RIGHT_BOTTOM ], zpos, rightColor, leftColor, m_pWhite );
	}

	{
		IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );

		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_QUADS, 4 );

		// prefalloff selection bar
		if ( preFalloff < preHold )
		{
			BuildRect( meshBuilder, selectionBarColor, nPreFalloff, nPreFalloff + nSelectionBarWidth, y1, y2, zpos );
		}
		else
		{
			BuildRect( meshBuilder, selectionBarColor, nPreFalloff - nSelectionBarWidth, nPreFalloff, y1, y2, zpos );
		}

		// hold bars
		BuildRect( meshBuilder, selectionBarColor, nPreHold - nSelectionBarWidth, nPreHold, y1, y2, zpos );
		BuildRect( meshBuilder, selectionBarColor, nPostHold, nPostHold + nSelectionBarWidth, y1, y2, zpos );

		// postfalloff selection bar
		if ( postHold < postFalloff )
		{
			BuildRect( meshBuilder, selectionBarColor, nPostFalloff - nSelectionBarWidth, nPostFalloff, y1, y2, zpos );
		}
		else
		{
			BuildRect( meshBuilder, selectionBarColor, nPostFalloff, nPostFalloff + nSelectionBarWidth, y1, y2, zpos );
		}

		meshBuilder.End();
		pMesh->Draw();
	}
}

void CAnimSetTimelineOverlayPanel::UpdateTimeSelection()
{
	bool bTimeSelectionEnabled = IsTimeSelectionModeEnabled();

	if ( m_pTimeSelection )
	{
		m_pTimeSelection->SetVisible( bTimeSelectionEnabled );
	}

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();

	if ( !m_pDoc || !bTimeSelectionEnabled || !pTimeSelection )
		return;

	DmeTime_t newTime = m_pDoc->GetTime();
	DmeTime_t selectionTimes[ TS_TIME_COUNT ];
	pTimeSelection->GetTimeSelectionTimes( newTime, selectionTimes );

	// We have a new time, so figure out where thumbs should be
	int w, h;
	GetSize( w, h );

	int interpolatorTypes[ 2 ];
	interpolatorTypes[ 0 ] = GetTimeSelection()->GetFalloffInterpolatorType( 0 );
	interpolatorTypes[ 1 ] = GetTimeSelection()->GetFalloffInterpolatorType( 1 );

	m_pTimeSelection->SetBounds( 0, 0, w, h );
	
	// Compute the curve data stores, too
	for ( int i = 0; i < 4; ++i )
	{
		m_CurveData[ i ].Reset();
	}

	int ofs[ 2 ] = { 0 };
	LocalToScreen( ofs[ 0 ], ofs[ 1 ] );
	int screenleft = 1;
	int screenright = GetWide() - 1;
	int dummy = 0;
	LocalToScreen( screenleft, dummy );
	LocalToScreen( screenright, dummy );

	h = TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER - 1;
	int bottomY = GetTall() - ( TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER );

	// Has left falloff?
	if ( selectionTimes[ TS_LEFT_FALLOFF ] < selectionTimes[ TS_LEFT_HOLD ] )
	{
		int leftPixel  = GetPixelForTime( selectionTimes[ TS_LEFT_FALLOFF ] );
		int rightPixel = GetPixelForTime( selectionTimes[ TS_LEFT_HOLD ] );

		ComputeAreaUnderSpline( m_CurveData[ LEFT_TOP ], screenleft, screenright, leftPixel + ofs[ 0 ], 1 + ofs[ 1 ], rightPixel + ofs[ 0 ], h + 1 + ofs[ 1 ], true, false, interpolatorTypes[ 0 ] );
		ComputeAreaUnderSpline( m_CurveData[ LEFT_BOTTOM ], screenleft, screenright, leftPixel + ofs[ 0 ], bottomY + ofs[ 1 ], rightPixel + ofs[ 0 ], bottomY + h + ofs[ 1 ], true, true, interpolatorTypes[ 0 ] );
	}

	// Has right falloff?
	if ( selectionTimes[ TS_RIGHT_FALLOFF ] > selectionTimes[ TS_RIGHT_HOLD ] )
	{
		int leftPixel  = GetPixelForTime( selectionTimes[ TS_RIGHT_HOLD ] );
		int rightPixel = GetPixelForTime( selectionTimes[ TS_RIGHT_FALLOFF ] );

		ComputeAreaUnderSpline( m_CurveData[ RIGHT_TOP ], screenleft, screenright, leftPixel + ofs[ 0 ] + 1, 1 + ofs[ 1 ], rightPixel + ofs[ 0 ], h + 1 + ofs[ 1 ], false, false, interpolatorTypes[ 1 ]  );
		ComputeAreaUnderSpline( m_CurveData[ RIGHT_BOTTOM ], screenleft, screenright, leftPixel + ofs[ 0 ] + 1, bottomY + ofs[ 1 ], rightPixel + ofs[ 0 ], bottomY + h + ofs[ 1 ], false, true, interpolatorTypes[ 1 ] );
	}

	m_pTimeSelection->InvalidateLayout();	
}

void CAnimSetTimelineOverlayPanel::OnTimeSelectionInvert()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	CDmeTimeSelection *ts = GetTimeSelection();
	Assert( ts );
	if ( !ts )
		return;
	if ( ts->IsFullyInfinite() || !ts->IsEitherInfinite() )
		return;

	DmeTime_t curtime = doc->GetTime();

	// Okay, one side is infinite, now flip around the opposite side
	bool bInfinite[ 2 ];
	ts->GetInfinite( bInfinite );
	int infinite_side = bInfinite[ 0 ] ? 0 : 1;
	int regular_side = 1 - infinite_side;

	// now do the inverting
	DmeTime_t opp_hold = ts->GetAbsHold( curtime, regular_side );
	DmeTime_t opp_falloff = ts->GetAbsFalloff( curtime, regular_side );

	DmeTime_t tsTimes[ TS_TIME_COUNT ];
	tsTimes[ regular_side ? TS_LEFT_HOLD : TS_RIGHT_HOLD ] = opp_falloff;
	tsTimes[ regular_side ? TS_LEFT_FALLOFF : TS_RIGHT_FALLOFF ] = opp_hold;
	tsTimes[ infinite_side ? TS_LEFT_HOLD : TS_RIGHT_HOLD ] = infinite_side ? DMETIME_MINTIME : DMETIME_MAXTIME;
	tsTimes[ infinite_side ? TS_LEFT_FALLOFF : TS_RIGHT_FALLOFF ] = infinite_side ? DMETIME_MINTIME : DMETIME_MAXTIME;

	CUndoScopeGuard guard( "OnTimeSelectionInvert" );

	ts->SetTimeSelectionTimes( curtime, tsTimes );

	UpdateTimeSelection();
}

void CAnimSetTimelineOverlayPanel::OnSelectAll()
{
	g_pMovieMaker->SelectAllTime();
}


void CAnimSetTimelineOverlayPanel::OnResimplify()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	doc->ResimplifySamples();
}

void CAnimSetTimelineOverlayPanel::OnSnapshot()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	doc->SnapshotSamples();
}

void CAnimSetTimelineOverlayPanel::OnEscape()
{	
	OnKBCancelModificationLayer();
}

void CAnimSetTimelineOverlayPanel::OnKBCancelModificationLayer()
{
	g_pMovieMaker->CancelModificationLayer();
}

void CAnimSetTimelineOverlayPanel::OnKBFinishModificationLayer()
{
	g_pMovieMaker->CompleteModificationLayer();
}


void CAnimSetTimelineOverlayPanel::OnKBToggleDrawPoints()
{
	m_bDrawSampleDots = !m_bDrawSampleDots;

	UpdateTimeSelection();
}

bool CAnimSetTimelineOverlayPanel::ShouldDrawSampleDots() const
{
	return m_bDrawSampleDots;
}

void CAnimSetTimelineOverlayPanel::OnToggleDeleteAddsSamples()
{
	m_bDeleteAddsSamples = !m_bDeleteAddsSamples;
}

bool CAnimSetTimelineOverlayPanel::ShouldDeleteAddSamples() const
{
	return m_bDeleteAddsSamples;
}

void CAnimSetTimelineOverlayPanel::OnTimeChanged()
{
	UpdateTimeSelection();
}

void CAnimSetTimelineOverlayPanel::OnJitter()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	doc->FilterSamples( FILTER_JITTER );
	UpdateTimeSelection();
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CAnimSetTimelineOverlayPanel::OnJitter\n" );
}

void CAnimSetTimelineOverlayPanel::OnDataChanged( KeyValues *pParams )
{
	const CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return;

	m_pTimeSelection->SetVisible( pTimeSelection->IsEnabled() );
	// Make sure position is correct
	UpdateTimeSelection();
}


//-----------------------------------------------------------------------------
// Copy and paste of log keys
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnCut()
{
	if ( m_pOwner->OnCopyBookmarks( true ) )
		return;

	if ( !m_pDoc )
		return;

	// Actually perform the cut
	m_pDoc->CutOrCopyControlSetSamplesToClipboard( true, GetTimeSelection() );
}

void CAnimSetTimelineOverlayPanel::OnCopy()
{
	if ( m_pOwner->OnCopyBookmarks() )
		return;

	if ( !m_pDoc )
		return;

	// Actually perform the copy
	m_pDoc->CutOrCopyControlSetSamplesToClipboard( false, GetTimeSelection() );
}

void CAnimSetTimelineOverlayPanel::OnPaste()
{
	if ( m_pOwner->OnPasteBookmarks() )
		return;

	if ( !m_pDoc )
		return;

	// Actually perform the paste
	m_pDoc->PasteControlSetSamplesFromClipboard( GetTimeSelection(), true, false );
}


void CAnimSetTimelineOverlayPanel::OnPasteReverse()
{
	// Note, unlike paste, paste reverse will not attempt to paste bookmarks.

	if ( !m_pDoc )
		return;

	// Perform the paste in reverse
	m_pDoc->PasteControlSetSamplesFromClipboard( GetTimeSelection(), true, true );
}


//-----------------------------------------------------------------------------
// Delete log keys
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnEditDelete()
{
	if ( m_pOwner->OnDeleteBookmarks() )
		return;
		
	if ( !m_pDoc )
		return;

	if ( !GetTimeSelection() )
		return;

	// Is there an active time selection visible, if so, defer to BaseClass so it can do the cutting
	if ( GetTimeSelection()->IsEnabled() )
	{
		// Actually perform the cut
		m_pDoc->DeleteSamples( GetTimeSelection(), m_bDeleteAddsSamples );
		return;
	}
}


//-----------------------------------------------------------------------------
// Manipulate in/out curve types
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::OnCurve1()
{
	OnCurve( 1, false );
}

void CAnimSetTimelineOverlayPanel::OnCurve2()
{
	OnCurve( 2, false );
}

void CAnimSetTimelineOverlayPanel::OnCurve3()
{
	OnCurve( 3, false );
}

void CAnimSetTimelineOverlayPanel::OnCurve4()
{
	OnCurve( 4, false );
}

void CAnimSetTimelineOverlayPanel::OnCurve( int curve, bool bForceBilateral )
{
	m_pTimeSelection->OnCurve( curve, bForceBilateral );
}

//-----------------------------------------------------------------------------
// Used by log preview rendering
//-----------------------------------------------------------------------------
CAnimSetTimelineOverlayPanel::PreviewHelper_t *CAnimSetTimelineOverlayPanel::FindHelperForLog( CDmeLog *log )
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::FindHelperForLog", "SFM" );

	int c = m_PreviewHelper.Count();
	for ( int i = 0; i < c; ++i )
	{
		PreviewHelper_t& helper = m_PreviewHelper[ i ];
		if ( helper.m_hAssociatedLog.Get() == log )
			return &m_PreviewHelper[ i ];
	}
	return NULL;
}

void CAnimSetTimelineOverlayPanel::OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason )
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::OnPreviewChanged", "SFM" );

	if ( sfm_debugpreviewchanges.GetBool() )
	{
		Msg( "%d:  %s -> %s", enginetools->ClientTick(), GetName(), pchReason );
	}

	// If it's set already, then just use previous time so max interval will be 1 second
	if ( m_flForceRebuildRequestTime == -1.0f && ( eChangeType & PCL_RESAMPLE_LOGS ) )
	{
		m_flForceRebuildRequestTime = enginetools->GetRealTime();
	}
}

void CAnimSetTimelineOverlayPanel::OnControlSelectionChanged()
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::OnControlSelectionChanged", "SFM" );

	// If it's set already, then just use previous time so max interval will be 1 second
	if ( m_flForceRebuildRequestTime == -1.0f )
	{
		m_flForceRebuildRequestTime = enginetools->GetRealTime();
	}
}

void CAnimSetTimelineOverlayPanel::OnRebuildControlHierarchy()
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::OnRebuildControlHierarchy", "SFM" );

	// If it's set already, then just use previous time so max interval will be 1 second
	if ( m_flForceRebuildRequestTime == -1.0f )
	{
		m_flForceRebuildRequestTime = enginetools->GetRealTime();
	}
}

void CAnimSetTimelineOverlayPanel::BuildPreviewLayersForType( PreviewHelper_t *helper, CDmeLog *baseLog, int nSourceLayer, int nChannels )
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::BuildPreviewLayersForType", "SFM" );

	CDmeLogLayer *pSourceLayer = baseLog->GetLayer( nSourceLayer );
	if ( pSourceLayer == NULL )
	{
		helper->m_bValid = false;
		return;
	}

	helper->m_bValid = true;

	// Did log change or was it not there yet?
	if ( ( helper->m_hAssociatedLog != baseLog ) || m_bForceRebuildPreviewHelpers )
	{
		for ( int i = 0; i < helper->m_hPreviewLayers.Count(); ++i )
		{
			if ( helper->m_hPreviewLayers[ i ].Get() )
			{
				g_pDataModel->DestroyElement(  helper->m_hPreviewLayers[ i ]->GetHandle() );
			}
		}

		helper->m_hPreviewLayers.RemoveAll();

		helper->m_hAssociatedLog = baseLog;
		
		CUtlVector< CDmeTypedLogLayer< float > * > temp;

		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeTypedLogLayer< float > *pHelperLayer = static_cast< CDmeTypedLogLayer< float > * >( CreateLayer< float >( m_hPreviewHelperLog ) );
			pHelperLayer->SetInfinite( pSourceLayer->IsLeftInfinite(), pSourceLayer->IsRightInfinite() );
			helper->m_hPreviewLayers.AddToTail( pHelperLayer->GetHandle() );
			temp.AddToTail( pHelperLayer );
		}

		// Now create a "normalized copy" of the baselayer of the log
		
		baseLog->BuildNormalizedLayer( nChannels, temp.Base(), nSourceLayer );
	}
}

const CAttributeSlider *CAnimSetTimelineOverlayPanel::GetActiveAttributeSlider() const
{
	return g_pMovieMaker->GetAnimationSetController()->GetActiveAttributeSlider();
}

static ConVar sfm_quatloglayers( "sfm_quatloglayers", "0" );

//-----------------------------------------------------------------------------
// Draws a single log preview
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::DrawSingleLogPreview( LogPreview_t &lp, int x, int y, int w, int h )
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawSingleLogPreview", "SFM" );

	CDmeFilmClip *shot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	if ( !shot )
		return;

	CDmeClip *clip = lp.m_hOwner.Get();
	if ( !clip )
		return;

	const CAttributeSlider *pActiveSlider = GetActiveAttributeSlider();
	bool bActiveControl = pActiveSlider && ( lp.m_hControl.Get() == pActiveSlider->GetControl() );


	DmeTime_t curtime = m_pDoc->GetTime();

	for ( int chNum = 0; chNum < LOG_PREVIEW_FLEX_CHANNEL_COUNT; ++chNum )
	{
		CDmeChannel *ch = lp.m_hChannels[ chNum ];
		if ( !ch )
			continue;

		DmeClipStack_t channelToRoot;
		if ( !ch->BuildClipStack( &channelToRoot, m_pDoc->GetCurrentMovie(), shot ) )
			continue;

		CDmeLog *baseLog = ch->GetLog();
		if ( !baseLog || baseLog->IsEmpty() )
			continue;

		DmAttributeType_t attributeType = baseLog->GetDataType();
		
		// Check the component flags for position and rotation orientation logs, if no components are specified skip the channel.
		LogComponents_t nComponentFlags = lp.GetLogComponentFlagsForChannel( chNum );
		if ( nComponentFlags == LOG_COMPONENTS_NONE )
			continue;

		// There are two sliders for each transform control, so if the slider is 
		// for a transform we have to check which component of the transform it is for.
		bool bActiveLog = bActiveControl;
		if ( bActiveControl && pActiveSlider->IsTransform() )
		{
			bActiveLog = pActiveSlider->IsOrientation() ? ( attributeType == AT_QUATERNION ) : ( attributeType == AT_VECTOR3 );
		}
		
		int layerCount = baseLog->GetNumLayers();

		int startLayer = 0;

		// If the modification layer is active, draw only the top level layer or if the channel is in
		// the active recording layer draw the modification layer and each of the layers above it.
		if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
		{
			startLayer = layerCount - 1;

			int index = ch->GetRecordLayerIndex();
			if ( index >= 0 )
			{
				startLayer = g_pChannelRecordingMgr->GetModificationBaseLayer( index );
			}
		}
		
		for ( int i = startLayer; i < layerCount; ++i )
		{
			Color clr = bActiveLog ? m_CurveColor[ (i != 0) ] : m_CurveOtherColor;

			CUtlVector< CDmeTypedLogLayer< float > * > layers;

			if ( attributeType == AT_FLOAT )
			{
				layers.AddToTail( static_cast< CDmeTypedLogLayer< float > * >( baseLog->GetLayer( i ) ) );
			}
			else
			{
				VPROF_BUDGET( "BuildPreviewLayersForType", "SFM" );

				CDisableUndoScopeGuard sg;

				if ( !m_hPreviewHelperLog.Get() )
				{
					m_hPreviewHelperLog = static_cast< CDmeTypedLog< float > * >( CDmeLog::CreateLog( AT_FLOAT, baseLog->GetFileId() ) );
				}

				PreviewHelper_t *helper = FindHelperForLog( baseLog );
				if ( !helper )
				{
					helper = &m_PreviewHelper[ m_PreviewHelper.AddToTail() ];
				}

				int nLayers = 1;
				if ( attributeType == AT_VECTOR3 )
				{
					nLayers = 3;
				}
				else if ( attributeType == AT_QUATERNION )
				{
					nLayers = sfm_quatloglayers.GetBool() ? 3 : 1;
				}

				BuildPreviewLayersForType( helper, baseLog, i, nLayers );


				for ( int l = 0 ; l < nLayers; ++l )
				{
					layers.AddToTail( helper->m_hPreviewLayers[ l ].Get() );
				}
			}
			int nLayerCount = layers.Count();
			for ( int layer = 0; layer < nLayerCount; ++layer )
			{
				VPROF_BUDGET( "DrawLogLayer", "SFM" );

				CDmeTypedLogLayer< float > *pLayer = layers[ layer ];

				if ( pLayer)
				{
					if ( nLayerCount == 1 ||
						( nComponentFlags & ( 1 << layer ) ) )
					{						
						Color usecol = clr;
						if ( nLayerCount == 3 )
						{
							usecol = Color( 
								layer == 0 ? 255 : 0,
								layer == 1 ? 255 : 0,
								layer == 2 ? 255 : 0,
								255 );
						}

						// If dragging slider/transform, dim all but the topmost layer
						if ( i != layerCount - 1 )
						{
							usecol[ 3 ] = 96;
						}

						DrawLogLayer( channelToRoot, curtime, x, y, w, h, usecol, pLayer, i == startLayer ? true : false );
					}
				}
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Draws log previews
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::DrawLogPreview()
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogPreview", "SFM" );

	if ( m_flForceRebuildRequestTime != -1.0f )
	{
		// Uncomment if you don't want to suppress "always build" mode
		// if ( enginetools->GetRealTime() > m_flForceRebuildRequestTime + REBUILD_NONFLOAT_LOGPREVIEW_INTERVAL )
		{
			m_bForceRebuildPreviewHelpers = true;
			m_flForceRebuildRequestTime = -1.0f;
		}
	}

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();

	if ( !m_pDoc || selectedControls.Count() == 0 )
		return;

	int x = m_nCurveX + 1;
	int y = m_nCurveY + 1;
	int w = m_nCurveWidth - 1;
	int h = m_nCurveHeight - 1;
	LocalToScreen( x, y );

	int c = m_PreviewHelper.Count();
	for ( int i = 0; i < c; ++i )
	{
		PreviewHelper_t& helper = m_PreviewHelper[ i ];
		helper.m_bValid = false;
	}

	const CAttributeSlider *pActiveSlider = GetActiveAttributeSlider();
	const CDmElement *pPreviewControl = ( pActiveSlider ? pActiveSlider->GetControl() : NULL );

	// Used to draw the selected log on top
	int nSelectedLog = -1;
	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];
		bool bActiveLog = pPreviewControl && ( plp->m_hControl.Get() == pPreviewControl );
		if ( !bActiveLog )
		{
			DrawSingleLogPreview( *plp, x, y, w, h );
		}
		else
		{
			nSelectedLog = i;
		}
	}

	if ( nSelectedLog >= 0 )
	{
		DrawSingleLogPreview( *selectedControls[ nSelectedLog ], x, y, w, h );
	}

	// Delete any orphans
	c = m_PreviewHelper.Count();
	for ( int i = c - 1; i >= 0 ; --i )
	{
		PreviewHelper_t& helper = m_PreviewHelper[ i ];
		if ( helper.m_bValid )
			continue;
		{
			CDisableUndoScopeGuard sg;

			for ( int j = 0 ; j < helper.m_hPreviewLayers.Count(); ++j )
			{
				if ( helper.m_hPreviewLayers[ j ].Get() )
				{
					g_pDataModel->DestroyElement( helper.m_hPreviewLayers[ j ]->GetHandle() );
				}
			}
		}
		m_PreviewHelper.Remove( i );
	}

	m_bForceRebuildPreviewHelpers = false;
}


static void InitPoint( Vector2D *point, int ofsx, int ofsy, int x, int h, float value )
{
// 	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: InitPoint", "SFM" );

	point->x = ofsx + x;
	point->y = ofsy + h - 1 - (int)( clamp( value, 0.0f, 1.0f ) * h + 0.5f );
}


static void DrawLogDot( CMeshBuilder &meshBuilder, int nDotIndex, const Color &clr, int px, int py, int nSegments, float zpos, int radius )
{
// 	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: DrawLogDot", "SFM" );

	int nBaseIndex = nDotIndex * nSegments;
	int nCurrIndex = nBaseIndex;

	// Draw a circle
	float flInvDelta = 2.0f * M_PI / nSegments;
	for ( int i = 0; i < nSegments; ++i )
	{
		float flRadians = i * flInvDelta;
		float ca = cos( flRadians );
		float sa = sin( flRadians );

		// Rotate it around the circle
		float x = px + (radius * ca);
		float y = py + (radius * sa);
		float tx = 0.5f * (ca + 1.0f);
		float ty = 0.5f * (sa + 1.0f);

		meshBuilder.Position3f( x, y, zpos );
		meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
		meshBuilder.TexCoord2f( 0, tx, ty );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

		meshBuilder.FastIndex( nCurrIndex );
		nCurrIndex = nBaseIndex + ( ( i + 1 ) % nSegments );
		meshBuilder.FastIndex( nCurrIndex );
	}
}


//-----------------------------------------------------------------------------
// Gets a key position
//-----------------------------------------------------------------------------
inline int CAnimSetTimelineOverlayPanel::GetKeyPixel( CDmeLogLayer *pLayer, int nKey, const DmeClipStack_t &clipStack )
{
// 	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::GetKeyPixel", "SFM" );

	// Fixme, this needs to take into account time frames!!!
	DmeTime_t keyTime = pLayer->GetKeyTime( nKey );
	DmeTime_t useT = clipStack.FromChildMediaTime( keyTime, false );
	return GetPixelForTime( useT );
}

inline float CAnimSetTimelineOverlayPanel::GetValueAtPixel( CDmeTypedLogLayer< float > *pLayer, int nPixel, const DmeClipStack_t &clipStack )
{
// 	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::GetValueAtPixel", "SFM" );

	DmeTime_t t = GetTimeForPixel( nPixel );
	DmeTime_t keyTime = clipStack.ToChildMediaTime( t, false );
	return pLayer->GetValue( keyTime );
}

void Draw2DLineStrip( IMesh *pMesh, int nCoords, const Vector2D *coords, float zpos, Color clr )
{
	CMeshBuilder meshBuilder;
	{
		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: meshBuilder.Begin", "SFM" );
		meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, nCoords - 1 );
	}

	for ( int i = 0; i < nCoords; ++i )
	{
// 		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: add coords to meshBuilder", "SFM" );

		const Vector2D& pt = coords[ i ];

		meshBuilder.Position3f( pt.x, pt.y, zpos );
		meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
		meshBuilder.TexCoord2f( 0, 1.0f, 1.0f );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
	}

	{
		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: meshBuilder.End", "SFM" );
		meshBuilder.End();
	}
	{
		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: draw mesh", "SFM" );
		pMesh->Draw();
	}
}

//-----------------------------------------------------------------------------
// Draws a log layer. NOTE: x, y, w, h are in screen coordinates
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::DrawLogLayer( const DmeClipStack_t &channelToRoot, DmeTime_t doctime, int x, int y, int w, int h, const Color& lineColor, CDmeTypedLogLayer< float > *layer, bool isBaseLayer )
{
	VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer", "SFM" );

	if ( !m_pWhite )
		return;

	CUtlVectorFixedGrowable< Vector2D, 1000 > coords;

	int ofsx = 0;
	int ofsy = 0;
	LocalToScreen( ofsx, ofsy );

	// How many pixels offset from the left edge are we rendering?
	int nDx = x - ofsx;

	// walk across the screen by pixels
	int nKeyCount = layer->GetKeyCount();
	bool bFirst = true;
	Vector2D pt;
	Vector2D pt2;
	int prevX = 0;
	float prevValue = 0.0f;

	// Add preceeding point
	int nFirstPos = 0, nLastPos = w;
	if ( nKeyCount != 0 )
	{
		nFirstPos = GetKeyPixel( layer, 0, channelToRoot ) - nDx;
		nLastPos = GetKeyPixel( layer, nKeyCount - 1, channelToRoot ) - nDx;
	}

	// Place an initial point if necessary
	if ( ( isBaseLayer || layer->IsLeftInfinite() ) && ( nFirstPos >= 0 || nLastPos <= 0 ) )
	{
		float value = GetValueAtPixel( layer, nDx, channelToRoot );
		InitPoint( &pt, x, y, 0, h, value );
		coords.AddToTail( pt );
	}

	coords.EnsureCapacity( nKeyCount );

	int key;
	for ( key = 0; key < nKeyCount; ++key )
	{
// 		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: build coords", "SFM" );

		int xpos = GetKeyPixel( layer, key, channelToRoot ) - nDx;
		float value = layer->GetKeyValue( key );

		if ( xpos < 0 )
		{
			prevX = xpos;
			prevValue = value;
			continue;
		}

		InitPoint( &pt, x, y, xpos, h, value );

		// Off the left edge
		if ( bFirst && ( key > 0 ) )
		{
			// Add interpolated point between previous point and current one
			InitPoint( &pt2, x, y, prevX, h, prevValue );
			int dx = xpos - prevX;
			float frac = ( dx > 0 ) ? ((float)( 0 - prevX ) / (float)dx ) : 0.0f;
			coords.AddToTail( Lerp( frac, pt2, pt ) );
		}
		
		// Off the right edge?
		if ( xpos >= w )
		{
			// Add final point in
			if ( key > 0 )
			{
				InitPoint( &pt2, x, y, prevX, h, prevValue );
				int dx = xpos - prevX;
				float frac = ( dx > 0 ) ? ( (float)( w - prevX ) / (float)dx ) : 0.0f;
				coords.AddToTail( Lerp( frac, pt2, pt ) );
			}
			break;
		}

		coords.AddToTail( pt );
		prevX = xpos;
		prevValue = value;
		bFirst = false;
	}

	// Place a final point if necessary
	if ( ( isBaseLayer || layer->IsRightInfinite() ) && ( nFirstPos >= w || nLastPos <= w ) )
	{
		// Use the default value instead
		float value = GetValueAtPixel( layer, w + nDx, channelToRoot );
		InitPoint( &pt, x, y, w, h, value );
		coords.AddToTail( pt );
	}

	int c = coords.Count();
	if ( c < 2 )
		return;

	Color clr = lineColor;
	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = NULL;
	{
		VPROF_BUDGET( "CAnimSetTimelineOverlayPanel::DrawLogLayer: GetDynamicMesh", "SFM" );
		pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
	}

	float zpos = surface()->GetZPos();

	const int nMaxLines = 16384;
	int nPasses = ( ( c + 1 ) / nMaxLines ) + 1;
	for ( int pi = 0; pi < nPasses; ++pi )
	{
		int nStart = pi * nMaxLines;
		int nEnd = MIN( c, ( pi + 1 ) * nMaxLines );
		Draw2DLineStrip( pMesh, nEnd - nStart, coords.Base() + nStart, zpos, clr );
	}

	if ( !ShouldDrawSampleDots() )
		return;

	int segments = 4;
	int radius = 2;

	// Determine which points we should render
	int nFirstPoint = -1;
	int nPointCount = 0;
	for ( int i = 0; i < nKeyCount; ++i )
	{
		int px = GetKeyPixel( layer, i, channelToRoot ) - nDx;
		if ( px < 0 )
			continue;

		// Off the right edge?
		if ( px >= w )
			break;

		if ( nPointCount == 0 )
		{
			nFirstPoint = i;
		}
		++nPointCount;
	}

	// Now walk the samples and draw with vgui
	int nMaxVerts, nMaxIndices;
	pRenderContext->GetMaxToRender( pMesh, false, &nMaxVerts, &nMaxIndices );
	int nMaxPointsToDraw = nMaxIndices / ( segments * 2 );
	if ( nMaxPointsToDraw > nMaxVerts / segments ) 
	{
		nMaxPointsToDraw = nMaxVerts / segments;
	}

	CMeshBuilder meshBuilder;

	while ( nPointCount > 0 )
	{
		int nPointsToDraw = min( nPointCount, nMaxPointsToDraw );

		meshBuilder.Begin( pMesh, MATERIAL_LINES, nPointsToDraw * segments, nPointsToDraw * segments * 2 );

		for ( int i = 0; i < nPointsToDraw; ++i )
		{
			int nIndex = nFirstPoint + i;
			int px = GetKeyPixel( layer, nIndex, channelToRoot ) - nDx;
			float flKeyValue = layer->GetKeyValue( nIndex );
			px += x;
			int py = y + h - 1 - (int)( clamp( flKeyValue, 0.0f, 1.0f ) * h + 0.5f );
			DrawLogDot( meshBuilder, i, clr, px, py, segments, zpos, radius );
		}

		meshBuilder.End();
		pMesh->Draw();

		nFirstPoint += nPointsToDraw; 
		nPointCount -= nPointsToDraw;
	}
}

void CAnimSetTimelineOverlayPanel::StartTimeMoveOperation()
{
	m_pTimeSelection->StartTimeMoveOperation();
}

Panel *CAnimSetTimelineOverlayPanel::GetPanel()
{
	return this;
}


//-----------------------------------------------------------------------------
// Update the modification layer to reflect the current time selection
//-----------------------------------------------------------------------------
void CAnimSetTimelineOverlayPanel::UpdateModificationTimeSelection()
{
	if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		DmeLog_TimeSelection_t timeSlection;
		g_pMovieMaker->GetActiveTimeSelectionParams( timeSlection );
		g_pChannelRecordingMgr->SetTimeSelection( timeSlection, true );
	}
}

