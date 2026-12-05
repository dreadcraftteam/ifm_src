//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "timeselectionops.h"
#include "clipeditortimelinepage.h"
#include "moviedoc.h"
#include "movieobjects/dmetimeselection.h"
#include "tier1/tokenset.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar ifm_ts_handle_size;

static const tokenset_t<TimeOpType_t> g_DragOpTokens[] = 
{
	{ "None", OPTYPE_NONE },
	{ "Left Falloff", OPTYPE_LEFTFALLOFF },
	{ "Left Hold", OPTYPE_LEFTHOLD },
	{ "Right Hold", OPTYPE_RIGHTHOLD },
	{ "Right Falloff", OPTYPE_RIGHTFALLOFF },

	{ "Left Falloff Maintain", OPTYPE_LEFTFALLOFF_MAINTAIN },
	{ "Hold Maintain", OPTYPE_HOLD_MAINTAIN },
	{ "Right Falloff Maintain", OPTYPE_RIGHTFALLOFF_MAINTAIN },

	{ "Entire Selection", OPTYPE_ENTIRE_SELECTION },
	{ NULL, (TimeOpType_t)-2 },
};

static const tokenset_t<TimeOpScaleBehavior_t> g_TimeScaleTokens[] = 
{
	{ "unscaled", TIME_OP_SCALE_NO },
	{ "scaled", TIME_OP_SCALE_YES },
	{ NULL, (TimeOpScaleBehavior_t)-1 },
};

static const tokenset_t<TimeOpConstrainHoldBehavior_t> g_ConstrainHoldTokens[] = 
{
	{ "unconstrained", TIME_OP_CONSTRAIN_HOLD_NO },
	{ "constrained", TIME_OP_CONSTRAIN_HOLD_YES },
	{ NULL, (TimeOpConstrainHoldBehavior_t)-1 },
};

//-----------------------------------------------------------------------------
//
// CBaseTimeSelectionOperation starts here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CBaseTimeSelectionOperation::CBaseTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel ) :
	m_UndoDescription( pUndoDesc ),
	m_pTimeSelectionOperationPanel( pTimeSelectionOperationPanel ),
	m_eSnapToInfiniteEdge( TIME_OP_SNAP_TO_INFINITE_EDGE_YES )
{
}

CBaseTimeSelectionOperation::~CBaseTimeSelectionOperation()
{
}

void CBaseTimeSelectionOperation::SetSnapToInfiniteEdge( TimeOpSnapToInfiniteEdge_t eSnap )
{
	m_eSnapToInfiniteEdge = eSnap;
}

CMovieDoc *CBaseTimeSelectionOperation::GetDocument()
{
	return g_pMovieMaker->GetDocument();
}

CDmeTimeSelection *CBaseTimeSelectionOperation::GetTimeSelection()
{
	return m_pTimeSelectionOperationPanel->GetTimeSelection();
}

const char *CBaseTimeSelectionOperation::GetUndoDesc()
{
	return m_UndoDescription.String();
}

const char *CBaseTimeSelectionOperation::GetName()
{
	return GetUndoDesc();
}


//-----------------------------------------------------------------------------
// Override if you don't want to handle screen space mouse coords
//-----------------------------------------------------------------------------
void CBaseTimeSelectionOperation::ConvertMousePos( int& mx, int& my )
{
	Assert( m_pTimeSelectionOperationPanel );
	m_pTimeSelectionOperationPanel->GetPanel()->ScreenToLocal( mx, my );
}

void CBaseTimeSelectionOperation::RememberOriginalTimeSelectionParams()
{
	m_TimeSelectionParams.m_bActive = false;
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return;
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	m_TimeSelectionParams.m_bActive = true;
	m_TimeSelectionParams.m_tOriginalTime = pDoc->GetTime();
	m_TimeSelectionParams.m_bWasAttached = pTimeSelection->IsRelative();
}

void CBaseTimeSelectionOperation::SnapHeadPositionToTime()
{
	if ( !m_TimeSelectionParams.m_bActive )
		return;

	m_TimeSelectionParams.m_bActive  = false;

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return;

	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	pTimeSelection->SetRelative( pDoc->GetTime(), false );

	// Position the head in the center of the selected region if we're in attached mode
	// NOTE: For now, Marc has asked that it always moves it to the center
	//	if ( m_TimeSelectionDrag.m_bWasAttachedMode )
	{
		DmeTime_t pTimes[TS_TIME_COUNT];
		pTimeSelection->GetCurrent( pTimes );
		DmeTime_t halfTime;
		if ( pTimeSelection->IsInfinite( 0 ) || pTimeSelection->IsInfinite( 1 ) )
		{
			halfTime = m_TimeSelectionParams.m_tOriginalTime;
		}
		else
		{
			halfTime = pDoc->SnapTimeToFrame( ( pTimes[TS_RIGHT_HOLD] + pTimes[TS_LEFT_HOLD] ) / 2 );
		}

		if ( g_pDataModel->IsUndoEnabled() )
		{
			CUndoJumpToTime *pUndo = new CUndoJumpToTime( 
				m_pTimeSelectionOperationPanel->GetPage(), 
				m_TimeSelectionParams.m_tOriginalTime, 
				halfTime );
			g_pDataModel->AddUndoElement( pUndo );
		}

		m_pTimeSelectionOperationPanel->GetPage()->SetHeadTime( halfTime );
	}

	pTimeSelection->SetRelative( pDoc->GetTime(), m_TimeSelectionParams.m_bWasAttached );
	m_pTimeSelectionOperationPanel->UpdateTimeSelection();
}


//-----------------------------------------------------------------------------
// Purpose: Allocate a time selection operation of the specified type.
//-----------------------------------------------------------------------------
CBaseTimeSelectionOperation *CBaseTimeSelectionOperation::AllocateOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOpPanel, TimeOpClass_t classType, TimeOpType_t opType, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold )
{
	CBaseTimeSelectionOperation* pNewOperation = NULL;

	switch ( classType )
	{
		case TIME_OP_CLASS_SELECTION:
			pNewOperation = new CTimeSelectionOperation( pUndoDesc, pTimeSelectionOpPanel );
			break;
		case TIME_OP_CLASS_MODIFY:
			pNewOperation = new CModifyTimeSelectionOperation( pUndoDesc, pTimeSelectionOpPanel, opType, scale, constrainHold );
			break;
		case TIME_OP_CLASS_MOVE:
			pNewOperation = new CTimeMoveOperation( pUndoDesc, pTimeSelectionOpPanel, opType, scale, constrainHold );
			break;
		default:
			pNewOperation = NULL;
			break;
	}

	return pNewOperation;
}


//-----------------------------------------------------------------------------
// Purpose: Add the specified delta time to the provided time, clamping the 
// result to the specified range. 
//-----------------------------------------------------------------------------
DmeTime_t CBaseTimeSelectionOperation::AddDeltaTimeClamped( DmeTime_t time, DmeTime_t dt, DmeTime_t minTime, DmeTime_t maxTime )
{
	DmeTime_t result = time;

	// If at very bounds, don't do any adding/subtracting
	if ( time == DMETIME_MAXTIME ||
		 time == DMETIME_MINTIME )
	{
		return time;
	}

	if ( ( dt > DMETIME_ZERO ) && ( time > ( DmeTime_t::MaxTime() - dt ) ) )
	{
		result = DmeTime_t::MaxTime();
	}
	else if ( ( dt < DMETIME_ZERO ) && ( time < ( DmeTime_t::MinTime() - dt ) ) )
	{
		result = DmeTime_t::MinTime();
	}
	else
	{
		result = time + dt;
	}

	return result;
}


//-----------------------------------------------------------------------------
//
// CTimeSelectionOperation starts here
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CTimeSelectionOperation::CTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel ) :
	BaseClass( pUndoDesc, pTimeSelectionOperationPanel )
{
}

CTimeSelectionOperation::~CTimeSelectionOperation()
{
}


//-----------------------------------------------------------------------------
// Purpose: Called before the drag starts and finishes any current modification
// layer so the results will be properly manipulated by the drag operation.
//-----------------------------------------------------------------------------
void CTimeSelectionOperation::PreDrag()
{
	// Finish any current modification layer
	g_pMovieMaker->PreModificationLayerFinished();
	g_pChannelRecordingMgr->FinishModificationLayer();
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CTimeSelectionOperation::PreDrag()" );
}


//-----------------------------------------------------------------------------
// Called when a drag of a clip starts
//-----------------------------------------------------------------------------
bool CTimeSelectionOperation::StartDrag( int startx, int starty )
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return false;

	CDmeFilmClip *seq = doc->GetCurrentMovie();
	if ( !seq )
		return false;

	// Fixme, should this be in localtime?
	DmeTime_t t = doc->GetTime();

	m_TimeSelectionDrag.m_nDragStartX = startx;
	m_TimeSelectionDrag.m_DragStartTime = m_pTimeSelectionOperationPanel->GetPage()->GetSnapTime( m_pTimeSelectionOperationPanel->GetTimeForPixel( startx ), SNAP_FRAME | SNAP_BOOKMARKS | SNAP_FILMCLIPS );

	RememberOriginalTimeSelectionParams();

	GetTimeSelection()->SetRelative( t, false );

	GetTimeSelection()->GetCurrent( m_TimeSelectionDrag.m_SaveData );

	m_TimeSelectionDrag.m_SaveFalloffs[ 0 ] = GetTimeSelection()->GetAbsHold( t, 0 ) - GetTimeSelection()->GetAbsFalloff( t, 0 );
	m_TimeSelectionDrag.m_SaveFalloffs[ 1 ] = GetTimeSelection()->GetAbsFalloff( t, 1 ) - GetTimeSelection()->GetAbsHold( t, 1 );

	return true;
}

void CTimeSelectionOperation::FinishDrag()
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	pDoc->FinishPreviewing();

	SnapHeadPositionToTime();
}

void CTimeSelectionOperation::AbortDrag()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc )
	{
		pDoc->FinishPreviewing();
		if ( GetTimeSelection() )
		{
			GetTimeSelection()->SetRelative( pDoc->GetTime(), m_TimeSelectionParams.m_bWasAttached );
		}
		m_pTimeSelectionOperationPanel->UpdateTimeSelection();
	}
	BaseClass::AbortDrag();
}

//-----------------------------------------------------------------------------
// Called to update a drag operation
//-----------------------------------------------------------------------------
void CTimeSelectionOperation::ContinueDrag( CMouseDragOperation::Params_t& params )
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return;

	int dx = params.currentx - m_TimeSelectionDrag.m_nDragStartX;

	// L/R hold when get to "edge" of screen go into "infinite" edge mode
	bool bForceInfinite[ 2 ] = { false, false };

	int nPixelBorder = ifm_ts_handle_size.GetInt();
	int nStartPixel, nEndPixel;
	nStartPixel = m_pTimeSelectionOperationPanel->GetPixelForTime( DMETIME_MINTIME );
	nEndPixel =  m_pTimeSelectionOperationPanel->GetPixelForTime( DMETIME_MAXTIME );

	if ( !IsTimeMoveOperation() )
	{
		if ( params.currentx <= nStartPixel + nPixelBorder )
		{
			bForceInfinite[ 0 ] = true;
		}
		if ( params.currentx >= nEndPixel - nPixelBorder )
		{
			bForceInfinite[ 1 ] = true;
		}
	}

	DmeTime_t curTime = pDoc->GetTime();

	// Compute right edge time 
	DmeTime_t dragTime = m_pTimeSelectionOperationPanel->GetTimeForPixel( params.currentx );
	DmeTime_t rightTime = m_pTimeSelectionOperationPanel->GetPage()->GetSnapTime( dragTime, SNAP_FRAME | SNAP_BOOKMARKS | SNAP_FILMCLIPS );
	DmeTime_t leftTime = m_TimeSelectionDrag.m_DragStartTime;

	if ( dx < 0 )
	{
		V_swap( leftTime, rightTime );
	}

	DmeTime_t leftFalloff  = leftTime  - m_TimeSelectionDrag.m_SaveFalloffs[ 0 ];
	DmeTime_t rightFalloff = rightTime + m_TimeSelectionDrag.m_SaveFalloffs[ 1 ];

	if ( CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage() )
	{
		if ( pTimelinePage->ShouldAutoFalloffToBookmarks() )
		{
			DmeTime_t selectionTimes[ TS_TIME_COUNT ] = { leftTime, leftTime, rightTime, rightTime };
			if ( pTimelinePage->AutoFalloffToBookmarks( selectionTimes ) )
			{
				leftFalloff  = selectionTimes[ TS_LEFT_FALLOFF ];
				if ( leftFalloff == DMETIME_MINTIME )
				{
					leftTime = leftFalloff;
				}
				rightFalloff = selectionTimes[ TS_RIGHT_FALLOFF ];
				if ( rightFalloff == DMETIME_MAXTIME )
				{
					rightTime = rightFalloff;
				}
			}
		}
	}

	pTimeSelection->SetRelative( curTime, false );
	if ( bForceInfinite[ 0 ] )
	{
		leftFalloff = DMETIME_MINTIME;
		leftTime = DMETIME_MINTIME;
	}
	if ( bForceInfinite[ 1 ] )
	{
		rightTime = DMETIME_MAXTIME;
		rightFalloff = DMETIME_MAXTIME;
	}

	pTimeSelection->SetAbsFalloff( curTime, 0, leftFalloff );
	pTimeSelection->SetAbsHold   ( curTime, 0, leftTime );
	pTimeSelection->SetAbsHold   ( curTime, 1, rightTime );
	pTimeSelection->SetAbsFalloff( curTime, 1, rightFalloff );

	Assert( !pTimeSelection->IsSuspicious( true ) );

	m_pTimeSelectionOperationPanel->UpdateTimeSelection();

	pDoc->StartPreviewing( dragTime, false );
}


//-----------------------------------------------------------------------------
//
// CModifyTimeSelectionOperation starts here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CModifyTimeSelectionOperation::CModifyTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel, TimeOpType_t type, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold ) :
	BaseClass( pUndoDesc, pTimeSelectionOperationPanel ),
	m_InitialOffset( 0 ),
	m_OpType( type ),
	m_bPerformPreview( true ),
	m_eScale( scale ),
	m_eConstrainHold( constrainHold ),
	m_tMinClampTime( DMETIME_MINTIME ),
	m_tMaxClampTime( DMETIME_MAXTIME ),
	m_bShouldSnapTimeSelectionToBoundary( false )
{
	CDisableUndoScopeGuard sg;
	m_SaveParams = CreateElement< CDmeTimeSelection >( "saved", DMFILEID_INVALID );
}

CModifyTimeSelectionOperation::~CModifyTimeSelectionOperation()
{
	CDisableUndoScopeGuard sg;
	g_pDataModel->DestroyElement( m_SaveParams );
}


void CModifyTimeSelectionOperation::GetActivityDesc( char *pBuf, size_t nSize )
{
	Q_snprintf( pBuf, nSize, "%s %s, %s, %s",
		GetUndoDesc(),
		g_DragOpTokens->GetNameByToken( m_OpType ),
		g_TimeScaleTokens->GetNameByToken( m_eScale ),
		g_ConstrainHoldTokens->GetNameByToken( m_eConstrainHold ) );
}

//-----------------------------------------------------------------------------
// Called by derived classes to turn off preview
//-----------------------------------------------------------------------------
void CModifyTimeSelectionOperation::PerformPreview( bool bEnable )
{
	m_bPerformPreview = bEnable;
}


//-----------------------------------------------------------------------------
// Determine which edge to use as to track the movement of the the specified 
// operation type.
//-----------------------------------------------------------------------------
int CModifyTimeSelectionOperation::GetEdgeForOperation( TimeOpType_t operation, bool bInfinite[ 2 ] )
{
	int edgeIndex = ( m_OpType == OPTYPE_ENTIRE_SELECTION ) ? 0
		: ( m_OpType <= OPTYPE_LAST_SPLITTER ) ? m_OpType
		: m_OpType - OPTYPE_FIRST_MAINTAIN;

	// If the operation is hold maintain and only one edge is 
	// infinite, then we want to use the non infinite edge.
	if ( ( m_OpType == OPTYPE_HOLD_MAINTAIN ) && ( bInfinite[ 0 ] || bInfinite[ 1 ] ) )
	{
		edgeIndex = !bInfinite[ 1 ] ? TS_RIGHT_HOLD : TS_LEFT_HOLD;
	}
	
	return edgeIndex;
}


//-----------------------------------------------------------------------------
// Called when a drag of a clip starts
//-----------------------------------------------------------------------------
bool CModifyTimeSelectionOperation::StartDrag( int startx, int starty )
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return false;

	CDmeFilmClip *seq = doc->GetCurrentMovie();
	if ( !seq )
		return false;

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return false;

	m_bShouldSnapTimeSelectionToBoundary = false;

	// Fixme, should this be in localtime?
	DmeTime_t curtime = doc->GetTime();

	DmeTime_t t[TS_TIME_COUNT];
	pTimeSelection->GetTimeSelectionTimes( curtime, t );

	bool bInfinite[ 2 ];
	pTimeSelection->GetInfinite( bInfinite );

	int p[ TS_TIME_COUNT ];
	m_pTimeSelectionOperationPanel->GetPixelsForTimes( curtime, p );

	int edgeIndex = GetEdgeForOperation( m_OpType, bInfinite );
	m_InitialOffset = startx - p[ edgeIndex ];

	// Set up clamping, latch any initial values, etc.
	m_SaveParams->CopyFrom( *GetTimeSelection() );

	switch ( m_OpType )
	{
	default:
	case OPTYPE_LEFTFALLOFF:
		if ( m_eScale == TIME_OP_SCALE_YES )
		{
			// If infinite right and scaling, only move leftmost splitter position!!!
			if ( bInfinite[ 1 ] )
			{
				m_nMaintainModifyMask = 0x1;
			}
			else
			{
				m_nMaintainModifyMask = 0x1 | 0x2 | 0x4;
			}
			SetXClampMax( p[ 3 ] + m_InitialOffset );
			m_tMaxClampTime = t[3];
		}
		else
		{
			m_nMaintainModifyMask = 0x1;
			SetXClampMax( p[ 1 ] + m_InitialOffset );
			m_tMaxClampTime = t[1];
		}
		break;

	case OPTYPE_LEFTHOLD:
		if ( m_eScale == TIME_OP_SCALE_YES )
		{
			m_nMaintainModifyMask = 0x2 | 0x4;
			SetXClamp( p[ 0 ] + m_InitialOffset, p[ 3 ] + m_InitialOffset );
			m_tMinClampTime = t[0];
			m_tMaxClampTime = t[3];
		}
		else
		{
			m_nMaintainModifyMask = 0x2;
			if ( m_eConstrainHold == TIME_OP_CONSTRAIN_HOLD_YES )
			{
				SetXClamp( p[ 0 ] + m_InitialOffset, p[ 2 ] + m_InitialOffset );
			}
			else
			{
				SetXClampMax( p[ 2 ] + m_InitialOffset );
			}
			m_tMinClampTime = t[0];
			m_tMaxClampTime = t[2];
		}
		break;

	case OPTYPE_RIGHTHOLD:
		if ( m_eScale == TIME_OP_SCALE_YES )
		{
			m_nMaintainModifyMask = 0x2 | 0x4;
			SetXClamp( p[ 0 ] + m_InitialOffset, p[ 3 ] + m_InitialOffset );
			m_tMinClampTime = t[0];
			m_tMaxClampTime = t[3];
		}
		else
		{
			m_nMaintainModifyMask = 0x4;
			if ( m_eConstrainHold == TIME_OP_CONSTRAIN_HOLD_YES )
			{
				SetXClamp( p[ 1 ] + m_InitialOffset, p[ 3 ] + m_InitialOffset );
			}
			else
			{
				SetXClampMin( p[ 1 ] + m_InitialOffset );
			}
			m_tMinClampTime = t[1];
			m_tMaxClampTime = t[3];
		}
		break;

	case OPTYPE_RIGHTFALLOFF:
		if ( m_eScale == TIME_OP_SCALE_YES )
		{
			// If infinite left and scaling, only move rightmost splitter position!!!
			if ( bInfinite[ 0 ] )
			{
				m_nMaintainModifyMask = 0x8;
			}
			else
			{
				m_nMaintainModifyMask = 0x2 | 0x4 | 0x8;
			}
			SetXClampMin( p[ 0 ] + m_InitialOffset );
			m_tMinClampTime = t[0];
		}
		else
		{
			m_nMaintainModifyMask = 0x8;
			SetXClampMin( p[ 2 ] + m_InitialOffset );
			m_tMinClampTime = t[2];
		}
		break;

	case OPTYPE_LEFTFALLOFF_MAINTAIN:
		{
			bool bMoveHold = ( p[ 1 ] == p[ 2 ] );
			int nClamp = !bMoveHold ? p[ 2 ] : p[ 3 ];
			m_tMaxClampTime = ( !bMoveHold ? t[ 2 ] : t[ 3 ] ) - ( t[ 1 ] - t[ 0 ] );
			m_nMaintainModifyMask = 0x1 | 0x2;
			if ( bMoveHold )
			{
				m_nMaintainModifyMask |= 0x4;
				if ( p[ 2 ] == p[ 3 ] )
				{
					m_nMaintainModifyMask |= 0x8;
				}
			}
			if ( ( m_nMaintainModifyMask & 0x8 ) == 0 )
			{
				SetXClampMax( nClamp - ( p[ 1 ] - p[ 0 ] ) + m_InitialOffset );
			}
		}
		break;

	case OPTYPE_HOLD_MAINTAIN:
		m_nMaintainModifyMask = 0x2 | 0x4;
		if ( p[ 0 ] != p[ 1 ] )
		{
			if ( m_eConstrainHold == TIME_OP_CONSTRAIN_HOLD_YES )
			{
				SetXClampMin( p[ 0 ] + m_InitialOffset );
				m_tMinClampTime = t[ 0 ];
			}
		}
		else
		{
			m_nMaintainModifyMask |= 0x1;
		}
		if ( p[ 2 ] != p[ 3 ] )
		{
			if ( m_eConstrainHold == TIME_OP_CONSTRAIN_HOLD_YES )
			{
				SetXClampMax( p[ 3 ] - ( p[ 2 ] - p[ 1 ] ) + m_InitialOffset );
				m_tMaxClampTime = t[ 3 ] - ( t[ 2 ] - t[ 1 ] );
			}
		}
		else
		{
			m_nMaintainModifyMask |= 0x8;
		}

		// Only snap if the hold area is zero duration and the head is currently attached to it
		if ( ( p[ 1 ] == p[ 2 ] ) && 
			( t[ 1 ] == curtime ) )
		{
			m_bShouldSnapTimeSelectionToBoundary = true;
			RememberOriginalTimeSelectionParams();
		}
		break;

	case OPTYPE_RIGHTFALLOFF_MAINTAIN:
		{
			bool bMoveHold = ( p[ 1 ] == p[ 2 ] );
			int nClamp = !bMoveHold ? p[ 1 ] : p[ 0 ];
			m_tMinClampTime = !bMoveHold ? t[ 1 ] : t[ 0 ];
			m_nMaintainModifyMask = 0x4 | 0x8;
			if ( bMoveHold )
			{
				m_nMaintainModifyMask |= 0x2;
				if ( p[ 0 ] == p[ 1 ] )
				{
					m_nMaintainModifyMask |= 0x1;
				}
			}
			if ( ( m_nMaintainModifyMask & 0x1 ) == 0 )
			{
				SetXClampMin( nClamp + m_InitialOffset );
			}
		}
		break;

	case OPTYPE_ENTIRE_SELECTION:
		m_nMaintainModifyMask = 0x1 | 0x2 | 0x4 | 0x8;
		break;
	}

	// Find the next bookmark to the left:
	return true;
}

static bool IsDmeTimeInfinite( DmeTime_t t )
{
	if ( t == DMETIME_MAXTIME ||
		 t == DMETIME_MINTIME )
	{
		 return true;
	}
	return false;
}
//-----------------------------------------------------------------------------
// Called to update a drag operation
//-----------------------------------------------------------------------------
void CModifyTimeSelectionOperation::ContinueDrag( CMouseDragOperation::Params_t& params )
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	DmeTime_t currentTime = pDoc->GetTime();
	DmeTime_t t = m_pTimeSelectionOperationPanel->GetTimeForPixel( params.currentx - m_InitialOffset );

	// this is necessary since CMouseDragOperationsMgr clamps params to m_nClampX, so we have to artificially push the times to the min/max times appropriately
	if ( params.currentx == m_nClampX[ 0 ] )
	{
		t = m_tMinClampTime;
	}
	else if ( params.currentx == m_nClampX[ 1 ] ) 
	{
		t = m_tMaxClampTime;
	}

	// L/R hold when get to "edge" of screen go into "infinite" edge mode
	bool bForceInfinite[ 2 ] = { false, false };

	if ( !IsTimeMoveOperation() &&
		( m_eSnapToInfiniteEdge == TIME_OP_SNAP_TO_INFINITE_EDGE_YES ) )
	{
		switch ( m_OpType )
		{
		case OPTYPE_RIGHTHOLD:
		case OPTYPE_LEFTHOLD:
		case OPTYPE_RIGHTFALLOFF_MAINTAIN:
		case OPTYPE_LEFTFALLOFF_MAINTAIN:
			{
				int nPixelBorder = ifm_ts_handle_size.GetInt();
				int nStartPixel, nEndPixel;
				nStartPixel = m_pTimeSelectionOperationPanel->GetPixelForTime( DMETIME_MINTIME );
				nEndPixel =  m_pTimeSelectionOperationPanel->GetPixelForTime( DMETIME_MAXTIME );

				if ( params.currentx <= nStartPixel + nPixelBorder )
				{
					bForceInfinite[ 0 ] = true;
				}
				if ( params.currentx >= nEndPixel - nPixelBorder )
				{
					bForceInfinite[ 1 ] = true;
				}
			}
			break;
		default:
			break;
		}
	}

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	bool bInfinite[ 2 ];
	pTimeSelection->GetInfinite( bInfinite ); 

	DmeTime_t desiredTS[TS_TIME_COUNT] = { DMETIME_INVALID, DMETIME_INVALID, DMETIME_INVALID, DMETIME_INVALID };
	DmeTime_t origTS[TS_TIME_COUNT];
	DmeTime_t currTS[TS_TIME_COUNT];
	m_SaveParams->GetAbsTimes( currentTime, origTS );
	pTimeSelection->GetAbsTimes( currentTime, currTS );

	int edgeIndex = GetEdgeForOperation( m_OpType, bInfinite );

	float flRatio[TS_TIME_COUNT] = { 1.0f, 1.0f, 1.0f, 1.0f };

	if ( m_eScale == TIME_OP_SCALE_YES )
	{
		bool bLeftOp = m_OpType < OPTYPE_RIGHTHOLD;
		DmeTime_t tScaleCenter = origTS[ bLeftOp ? 3 : 0 ];
		if ( bInfinite[ 0 ] || bInfinite[ 1 ] )
		{
			desiredTS[ TS_LEFT_FALLOFF ]	= origTS[ TS_LEFT_FALLOFF ];
			desiredTS[ TS_LEFT_HOLD ]		= origTS[ TS_LEFT_HOLD ];
			desiredTS[ TS_RIGHT_HOLD ]		= origTS[ TS_RIGHT_HOLD ];
			desiredTS[ TS_RIGHT_FALLOFF ]	= origTS[ TS_RIGHT_FALLOFF ];

			// Don't rescale, just set the bar
			if ( !IsDmeTimeInfinite( desiredTS[ m_OpType ] ) ) 
			{
				  desiredTS[ m_OpType ] = t;
			}
		}
		else
		{
			
			DmeTime_t origTSDuration = origTS[ m_OpType ] - tScaleCenter;
			DmeTime_t currTSDuration = t - tScaleCenter;
			flRatio[1] = ( origTS[ 1 ] - tScaleCenter ) / origTSDuration;
			flRatio[2] = ( origTS[ 2 ] - tScaleCenter ) / origTSDuration;

			desiredTS[1] = tScaleCenter + flRatio[1] * currTSDuration;
			desiredTS[2] = tScaleCenter + flRatio[2] * currTSDuration;
			Assert( m_OpType == OPTYPE_LEFTFALLOFF || m_OpType == OPTYPE_RIGHTFALLOFF || desiredTS[ m_OpType ] == t );
			desiredTS[ m_OpType ] = t; // this goes last to overwrite [1] or [2], even though they should be identical
		}
	}
	else
	{
		// Can't delta if the edge is infinite!!!
		if ( origTS[ edgeIndex ] == DMETIME_MINTIME ||
			 origTS[ edgeIndex ] == DMETIME_MAXTIME )
		{
			desiredTS[ TS_LEFT_FALLOFF ]	= origTS[ TS_LEFT_FALLOFF ];
			desiredTS[ TS_LEFT_HOLD ]		= origTS[ TS_LEFT_HOLD ];
			desiredTS[ TS_RIGHT_HOLD ]		= origTS[ TS_RIGHT_HOLD ];
			desiredTS[ TS_RIGHT_FALLOFF ]	= origTS[ TS_RIGHT_FALLOFF ];

			if ( m_OpType == OPTYPE_HOLD_MAINTAIN && bInfinite[ 0 ] && bInfinite[ 1 ] )
			{
				// Leave it alone
			}
			else
			{
				if ( origTS[ edgeIndex ] == DMETIME_MINTIME  && !bForceInfinite[ 0 ] )
				{
					desiredTS[ TS_LEFT_FALLOFF ]	= t;
					desiredTS[ TS_LEFT_HOLD ]		= t;
				}
				if ( origTS[ edgeIndex ] == DMETIME_MAXTIME  && !bForceInfinite[ 1 ] )
				{
					desiredTS[ TS_RIGHT_HOLD ]		= t;
					desiredTS[ TS_RIGHT_FALLOFF ]	= t;
				}
			}
		}
		else
		{
			DmeTime_t dt = t - origTS[ edgeIndex ];
			for( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
			{
				desiredTS[tsType] = AddDeltaTimeClamped( origTS[tsType], dt, DmeTime_t::MinTime(), DmeTime_t::MaxTime() );
			}
		}
	}

	DmeTime_t snapDelta = DMETIME_ZERO;
	DmeTime_t globalMaxSnapTime = m_pTimeSelectionOperationPanel->GetPage()->GetGlobalTimeDeltaForPixelDelta( pDoc->GetSnapPixels() );
	DmeTime_t localMaxSnapTime = pDoc->ToCurrentMediaDuration( globalMaxSnapTime );
	for ( int i = 0; i < TS_TIME_COUNT; ++i )
	{
		if ( ( m_nMaintainModifyMask & ( 1 << i ) ) == 0 )
			continue;
		if ( IsDmeTimeInfinite( desiredTS[ i ] ) )
			continue;

		DmeTime_t minLocalSnapTime = m_tMinClampTime == DMETIME_MINTIME ? DMETIME_MINTIME : pDoc->ToCurrentMediaTime( desiredTS[i] + flRatio[i] * ( m_tMinClampTime - t ), false );
		DmeTime_t maxLocalSnapTime = m_tMaxClampTime == DMETIME_MAXTIME ? DMETIME_MAXTIME : pDoc->ToCurrentMediaTime( desiredTS[i] + flRatio[i] * ( m_tMaxClampTime - t ), false );

		localMaxSnapTime *= flRatio[i];

		DmeTime_t localTime = pDoc->ToCurrentMediaTime( desiredTS[i], false );

		localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, minLocalSnapTime, maxLocalSnapTime, SNAP_FRAME | SNAP_HEAD | SNAP_BOOKMARKS );

		if ( ( m_eScale == TIME_OP_SCALE_YES ) && i == edgeIndex )
		{
			if ( !bInfinite[ 0 ] )
			{
				if ( m_OpType == OPTYPE_LEFTFALLOFF )
				{
					localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, minLocalSnapTime, maxLocalSnapTime, SNAP_ORIGINAL, origTS[0] );
				}
				localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, minLocalSnapTime, maxLocalSnapTime, SNAP_ORIGINAL, origTS[1] );
			}
			if ( !bInfinite[ 1 ] )
			{
				localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, minLocalSnapTime, maxLocalSnapTime, SNAP_ORIGINAL, origTS[2] );
				if ( m_OpType == OPTYPE_RIGHTFALLOFF )
				{
					localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, minLocalSnapTime, maxLocalSnapTime, SNAP_ORIGINAL, origTS[3] );
				}
			}
		}

		DmeTime_t globalTime = pDoc->FromCurrentMediaTime( localTime, false );

		if ( globalTime != desiredTS[i] || localMaxSnapTime == DMETIME_ZERO )
		{
			snapDelta = ( globalTime - desiredTS[i] ) / flRatio[i];
		}

		localMaxSnapTime /= flRatio[i];
	}

	for ( int i = 0; i < TS_TIME_COUNT; ++i )
	{
		if ( ( m_nMaintainModifyMask & ( 1 << i ) ) == 0 )
			continue;
		if ( IsDmeTimeInfinite( desiredTS[ i ] ) )
			continue;

		desiredTS[i] = AddDeltaTimeClamped( desiredTS[i], flRatio[i] * snapDelta, DmeTime_t::MinTime(), DmeTime_t::MaxTime() );
	}

	t += snapDelta;
	
	/* Disabled modifictions to all before / all after time selection
	if ( ( m_OpType == OPTYPE_LEFTFALLOFF_MAINTAIN ) && ( ( origTS[ 0 ] + DmeTime_t(2) ) >= origTS[ 1 ] ) )
	{
		if ( m_pTimeSelectionOperationPanel->GetEdgeForPixel( params.currentx - m_InitialOffset ) == TIME_SELECTION_EDGE_LEFT )
		{
			desiredTS[ 0 ] = DmeTime_t::MinTime();
			desiredTS[ 1 ] = DmeTime_t::MinTime();
		}
	}

	if ( ( m_OpType == OPTYPE_RIGHTFALLOFF_MAINTAIN ) && ( ( origTS[ 2 ] + DmeTime_t(2) ) >= origTS[ 3 ] ) )
	{

		if ( m_pTimeSelectionOperationPanel->GetEdgeForPixel( params.currentx - m_InitialOffset ) == TIME_SELECTION_EDGE_RIGHT )
		{
			desiredTS[ 2 ] = DmeTime_t::MaxTime();
			desiredTS[ 3 ] = DmeTime_t::MaxTime();
		}
	}

	if ( m_OpType == OPTYPE_LEFTHOLD )
	{
		if ( origTS[ 0 ] == DmeTime_t::MinTime() )
		{
			m_nMaintainModifyMask |= MODIFY_MASK_LEFT_FALLOFF;
			desiredTS[ 0 ] = desiredTS[ 1 ];
		}
	}
	

	if ( m_OpType == OPTYPE_RIGHTHOLD )
	{
		if ( origTS[ 3 ] == DmeTime_t::MaxTime() )
		{
			m_nMaintainModifyMask |= MODIFY_MASK_RIGHT_FALLOFF;
			desiredTS[ 3 ] = desiredTS[ 2 ];
		}
	}
	*/


	if ( m_nMaintainModifyMask & MODIFY_MASK_LEFT_FALLOFF )
	{
		pTimeSelection->SetAbsFalloff( currentTime, 0, desiredTS[0] );
	}
	if ( m_nMaintainModifyMask & MODIFY_MASK_LEFT_HOLD )
	{
		pTimeSelection->SetAbsHold( currentTime, 0, desiredTS[1] );		
		DmeTime_t falloffTime = pTimeSelection->GetAbsFalloff( currentTime, 0 );
		if ( falloffTime > desiredTS[1] )
		{
			pTimeSelection->SetAbsFalloff( currentTime, 0, desiredTS[1] );
		}
		
	}
	if ( m_nMaintainModifyMask & MODIFY_MASK_RIGHT_HOLD )
	{
		pTimeSelection->SetAbsHold( currentTime, 1, desiredTS[2] );
		DmeTime_t falloffTime = pTimeSelection->GetAbsFalloff( currentTime, 1 );
		if ( falloffTime < desiredTS[2] )
		{
			pTimeSelection->SetAbsFalloff( currentTime, 1, desiredTS[2] );
		}
		
	}
	if ( m_nMaintainModifyMask & MODIFY_MASK_RIGHT_FALLOFF )
	{
		pTimeSelection->SetAbsFalloff( currentTime, 1, desiredTS[3] );
	}

	if ( bForceInfinite[ 0 ] )
	{
		pTimeSelection->SetAbsHold( currentTime, 0, DMETIME_MINTIME );		
		pTimeSelection->SetAbsFalloff( currentTime, 0, DMETIME_MINTIME );
	}
	if ( bForceInfinite[ 1 ] )
	{
		pTimeSelection->SetAbsHold( currentTime, 1, DMETIME_MAXTIME );		
		pTimeSelection->SetAbsFalloff( currentTime, 1, DMETIME_MAXTIME );
	}

	if ( m_bPerformPreview || m_bShouldSnapTimeSelectionToBoundary )
	{
		pDoc->StartPreviewing( t, false );
	}
	
	m_pTimeSelectionOperationPanel->UpdateTimeSelection();
	
	if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		DmeLog_TimeSelection_t timeSlection;
		g_pMovieMaker->GetActiveTimeSelectionParams( timeSlection );
		g_pChannelRecordingMgr->SetTimeSelection( timeSlection, !IsTimeMoveOperation() );
	}
}


//-----------------------------------------------------------------------------
// Called to abort/finish a drag
//-----------------------------------------------------------------------------
void CModifyTimeSelectionOperation::AbortDrag()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc )
	{
		// if ( m_bPerformPreview )
		{
			pDoc->FinishPreviewing();
		}
		GetTimeSelection()->CopyFrom( *m_SaveParams.Get() );
		m_pTimeSelectionOperationPanel->UpdateTimeSelection();
	}
	BaseClass::AbortDrag();
}

void CModifyTimeSelectionOperation::FinishDrag()
{
	if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		DmeLog_TimeSelection_t timeSlection;
		g_pMovieMaker->GetActiveTimeSelectionParams( timeSlection );
		g_pChannelRecordingMgr->SetTimeSelection( timeSlection, !IsTimeMoveOperation() );
		g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CModifyTimeSelectionOperation::FinishDrag()" );
	}

	CMovieDoc *pDoc = GetDocument();
	if ( pDoc /*&& m_bPerformPreview*/ )
	{
		pDoc->FinishPreviewing();
	}

	if ( m_bShouldSnapTimeSelectionToBoundary )
	{
		SnapHeadPositionToTime();
		m_bShouldSnapTimeSelectionToBoundary = false;
	}
	BaseClass::FinishDrag();
}


//-----------------------------------------------------------------------------
//
// CTimeMoveOperation starts here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CTimeMoveOperation::CTimeMoveOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel, TimeOpType_t type, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold ) :
	BaseClass( pUndoDesc, pTimeSelectionOperationPanel, type, scale, constrainHold )
{
	PerformPreview( false );
}

CTimeMoveOperation::~CTimeMoveOperation()
{
}



//-----------------------------------------------------------------------------
// Purpose: Called before the drag starts and finishes any current modification
// layer so the results will be properly manipulated by the drag operation.
//-----------------------------------------------------------------------------
void CTimeMoveOperation::PreDrag()
{

}


//-----------------------------------------------------------------------------
// Called when a drag of a clip starts
//-----------------------------------------------------------------------------
bool CTimeMoveOperation::StartDrag( int startx, int starty )
{
	if ( !BaseClass::StartDrag( startx, starty ) )
		return false;

	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return false;

	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return false;

	// Latch original sample extents
	DmeTime_t curtime = pDoc->GetTime();
	GetDocument()->GetBoundedTimeSelectionTimes( curtime, pTimeSelection, m_tsTimes );

	if ( !g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		// Save off original data
		pDoc->CopySamplesToKeyValues( false, m_SaveParams.Get(), m_SavedSettings );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Called to update a drag operation
//-----------------------------------------------------------------------------
void CTimeMoveOperation::ContinueDrag( CMouseDragOperation::Params_t& params )
{
	VPROF_BUDGET( "CTimeMoveOperation::ContinueDrag", "SFM" );

	DmeTime_t curtime = GetDocument()->GetTime();

	CDmeTimeSelection *pTS = GetTimeSelection();
	Assert( pTS );

	bool bWasInfinite[ 2 ];
	pTS->GetInfinite( bWasInfinite );

	BaseClass::ContinueDrag( params );

	if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		return;
	}

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Move Time" );

	bool bStayInfinite = false;
	if ( ( m_OpType == OPTYPE_LEFTFALLOFF_MAINTAIN && bWasInfinite[ 0 ] ) ||
		 ( m_OpType == OPTYPE_RIGHTFALLOFF_MAINTAIN && bWasInfinite[ 1 ] ) )
	{
		bStayInfinite = true;
		if ( bWasInfinite[ 0 ] )
		{
			pTS->SetAbsFalloff( curtime, 0, DMETIME_MINTIME );
			pTS->SetAbsHold( curtime, 0, DMETIME_MINTIME );
		}
		if ( bWasInfinite[ 1 ] )
		{
			pTS->SetAbsHold( curtime, 1, DMETIME_MAXTIME );
			pTS->SetAbsFalloff( curtime, 1, DMETIME_MAXTIME );
		}
	}

	bool bInfinite[ 2 ];
	pTS->GetInfinite( bInfinite ); 

	bool bEitherSideInfinite = bInfinite[ 0 ] || bInfinite[ 1 ];

	DmeTime_t tsSave[ TS_TIME_COUNT ];

	if ( bEitherSideInfinite )
	{
		// Fake like we're slid the time selection left or right by the pixel delta time
	    CDisableUndoScopeGuard disableUndo;

		pTS->GetTimeSelectionTimes( curtime, tsSave );

		// Now offset the TS based on the drag
		int dPixels = params.currentx - params.startx;
		DmeTime_t dt = m_pTimeSelectionOperationPanel->GetTimeForPixel( dPixels ) - m_pTimeSelectionOperationPanel->GetTimeForPixel( 0 );

		if ( m_OpType == OPTYPE_LEFTFALLOFF || m_OpType == OPTYPE_RIGHTFALLOFF || bStayInfinite )
		{
			dt = DMETIME_ZERO;
		}

		DmeTime_t newTimes[ TS_TIME_COUNT ];
		for ( int i = 0; i < TS_TIME_COUNT; ++i )
		{
			int side = i / 2;

			if ( bInfinite[ side ] )
			{
				DmeTime_t t = m_tsTimes[ i ];
				t += dt;
				newTimes[ i ] = t;
			}
			else
			{
				newTimes[ i ] = tsSave[ i ];
			}
		}

		pTS->SetTimeSelectionTimes( curtime, newTimes );
	}

	DmeTime_t newtimes[ TS_TIME_COUNT ];
	pTS->GetTimeSelectionTimes( curtime, newtimes );

	// First, shift samples to make room if necessary.
	GetDocument()->MakeRoomForSamples( m_SaveParams.Get(), pTS );

	// Now paste from original data into the new time selection
	GetDocument()->PasteSamplesFromKeyValues( pTS, NULL, DMETIME_INVALID, m_SavedSettings, false, false, false, -1.0f );

	/*
	Msg( "tstimes from[%d %d %d %d] to [%d %d %d %d] dt %d %d %d %d\n",
		m_tsTimes[ 0 ].GetTenthsOfMS(),
		m_tsTimes[ 1 ].GetTenthsOfMS(),
		m_tsTimes[ 2 ].GetTenthsOfMS(),
		m_tsTimes[ 3 ].GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 0 ).GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 1 ).GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 2 ).GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 3 ).GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 0 ).GetTenthsOfMS() - m_tsTimes[ 0 ].GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 1 ).GetTenthsOfMS() - m_tsTimes[ 1 ].GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 2 ).GetTenthsOfMS() - m_tsTimes[ 2 ].GetTenthsOfMS(),
		pTS->GetAbsTime( curtime, 3 ).GetTenthsOfMS() - m_tsTimes[ 3 ].GetTenthsOfMS()
		);
	*/

	if ( m_pTimeSelectionOperationPanel->GetPage()->AreBookmarksAttachedToData() )
	{
		m_pTimeSelectionOperationPanel->GetPage()->RetimeBookmarks( m_tsTimes, newtimes );
	}

	if ( bEitherSideInfinite )
	{
		// Restore times
		CDisableUndoScopeGuard disableUndo;
		pTS->SetTimeSelectionTimes( curtime, tsSave );
	}
}


//-----------------------------------------------------------------------------
// Called to finish a drag operation
//-----------------------------------------------------------------------------
void CTimeMoveOperation::FinishDrag()
{
	BaseClass::FinishDrag();

	if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
	{
		return;
	}

	int c = m_SavedSettings.Count();
	for ( int i = 0; i < c; ++i )
	{
		if ( m_SavedSettings[ i ] )
		{
			m_SavedSettings[ i ]->deleteThis();
		}
	}
	m_SavedSettings.RemoveAll();

	SnapHeadPositionToTime();
}