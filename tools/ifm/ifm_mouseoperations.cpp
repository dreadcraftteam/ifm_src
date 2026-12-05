//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =====//
//
// Purpose: 
//
//===========================================================================//

#include "cbase.h"
#include "ifm_mouseoperations.h"
#include "rollstickhelper.h"
#include "ifm_inoutthumb.h"
#include "ifm_edgethumb.h"
#include "movieobjects/dmeclip.h"
#include "ClipEditorTimelinePage.h"
#include "ClipScrubber.h"
#include "vgui/IInput.h"
#include "vgui/MouseCode.h"

using namespace vgui;


//-----------------------------------------------------------------------------
// Global utility method for checking for snapping
//-----------------------------------------------------------------------------
static DmeTime_t CheckForMediaSnap( CMovieDoc *doc, CDmeClip *pClip, CDmeClip *pSubClip, DmeTime_t dt, DmeTime_t maxdiff )
{
	DmeTime_t subStartTime, subEndTime;
	if ( !doc->EstimateMediaRange( pSubClip, subStartTime, subEndTime ) )
		return DmeTime_t( 0 ); // no media found, so don't snap

	// snap to start
	DmeTime_t localStartTime = pSubClip->FromChildMediaTime( subStartTime, false );
	DmeTime_t test = localStartTime + dt;
	DmeTime_t mediaStartOffset = doc->SnapMediaOffset( pClip, pSubClip, test, maxdiff, true );
	if ( mediaStartOffset != test )
		 return mediaStartOffset - test;

	// snap to end
	DmeTime_t localEndTime = pSubClip->FromChildMediaTime( subEndTime, false );
	test = localEndTime + dt;
	mediaStartOffset = doc->SnapMediaOffset( pClip, pSubClip, test, maxdiff, true );
	return mediaStartOffset - test;
}


//-----------------------------------------------------------------------------
// Helper methods to update all clips, or clips after a particular time
//-----------------------------------------------------------------------------
static void UpdateAllFilmClipsAfter( IUpdateClip *pUpdate, CDmeTrack *pTrack, CDmeClip *pSubClip )
{
	bool bStarted = false;
	int c = pTrack->GetClipCount();

	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );
		if ( pClip == pSubClip )
		{
			bStarted = true;
			continue;
		}

		if ( !bStarted )
			continue;

		pUpdate->UpdateClip( pClip, false );
	}
}

//-----------------------------------------------------------------------------
// Helper methods to update all clips, or clips after a particular time
//-----------------------------------------------------------------------------
static void UpdateAllFilmClipsBefore( IUpdateClip *pUpdate, CDmeTrack *pTrack, CDmeClip *pSubClip )
{
	bool bStarted = false;
	int c = pTrack->GetClipCount();

	for ( int i = c - 1; i >= 0; --i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );
		if ( pClip == pSubClip )
		{
			bStarted = true;
			continue;
		}

		if ( !bStarted )
			continue;

		pUpdate->UpdateClip( pClip, false );
	}
}

static void UpdateAllFilmClips( IUpdateClip *pUpdate, CDmeTrack *pTrack )
{
	int c = pTrack->GetClipCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );
		pUpdate->UpdateClip( pClip, false );
	}
}


//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CEdgeOperation::CEdgeOperation( 
		OpType_t opType, 
		const char *undodesc, 
		CClipEditorTimelinePage *page, 
		IUpdateClip *update,
		CDmeTrackGroup *pTrackGroup ) :
	m_OpType( opType ),
	m_pUndo( undodesc ),
	m_pPage( page ),
	m_pUpdate( update ),
	m_pRollStickHelper( new CRollStickHelper( page, update ) ),
	m_hTrackGroup( pTrackGroup ),
	m_pPrevClip( 0 ),
	m_pNextClip( 0 ),
	m_pClip( 0 ),
	m_ClickDeltaTime( 0 ),
	m_InitialClipTime( 0 ),
	m_nStartHeadPosition( 0 ),
	m_InitialDocTime( 0 ),
	m_PreviewLocation( PREVIEW_HEAD )
{
}

CEdgeOperation::~CEdgeOperation()
{
	delete m_pRollStickHelper;
}

void CEdgeOperation::GetActivityDesc( char *pBuf, size_t nSize )
{
	bool bAllowRipple = !IsModifierDown( MODIFIER_SHIFT ) || m_OpType == IN_SCALE || m_OpType == OUT_SCALE;
	if ( bAllowRipple && IsFilmTrackGroup() )
	{
		Q_snprintf( pBuf, nSize, "%s, Ripple", GetUndoDesc() );
		return;
	}

	BaseClass::GetActivityDesc( pBuf, nSize );
}

const char *CEdgeOperation::GetUndoDesc()
{
	return m_pUndo;
}

const char *CEdgeOperation::GetName()
{
	return GetUndoDesc();
}

void CEdgeOperation::SetPrevClip( CDmeClip *clip )
{
	m_pPrevClip = clip;
}

void CEdgeOperation::SetNextClip( CDmeClip *clip )
{
	m_pNextClip = clip;
}

void CEdgeOperation::SetClip( CDmeClip *clip )
{
	m_pClip = clip;
}

CDmeTrackGroup *CEdgeOperation::GetTrackGroup()
{
	return m_hTrackGroup.Get();
}

bool CEdgeOperation::IsFilmTrackGroup()
{
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	return pTrackGroup ? pTrackGroup->IsFilmTrackGroup() : false;
}

CRollStickHelper& CEdgeOperation::GetRollStickHelper()
{
	Assert( m_pRollStickHelper );
	return *m_pRollStickHelper;
}


//-----------------------------------------------------------------------------
// Called when a drag of a film clip starts
//-----------------------------------------------------------------------------
void CEdgeOperation::StartDragFilmClip( DmeTime_t minTime, DmeTime_t maxTime )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return;

	CDmeTrackGroup *pTrackGroup = m_hTrackGroup.Get();
	if ( !pTrackGroup )
		return;

	CDmeClip *pOwnerClip = pTrackGroup->GetOwnerClip();
	if ( !pOwnerClip )
		return;

	Assert( pOwnerClip == doc->GetCurrentClip() );

	// No clamping if we're dealing with sequences
	if ( m_pClip == pOwnerClip )
		return;

	CDmeClip *pPrevClip = NULL;
	CDmeClip *pNextClip = NULL;
	CDmeTrack *pTrack = pOwnerClip->GetFilmTrack();
	if ( !pTrack )
		return;

	pTrack->FindAdjacentFilmClips( m_pClip, pPrevClip, pNextClip );

	DmeTime_t prevEnd, nextStart;
	nextStart = pNextClip ? pNextClip->GetStartTime() : pOwnerClip->GetEndInChildMediaTime();
	prevEnd = pPrevClip ? pPrevClip->GetEndTime() : pOwnerClip->GetStartInChildMediaTime();

	bool bGapToPrevious = prevEnd != minTime;
	bool bGapToNext = nextStart != maxTime;
	bool bCreateGap = IsCreateGapType( m_OpType );
	if ( bCreateGap )
	{
		// Sort at start of operation, but not after start
		pTrack->SortClipsByStartTime();
	}
	
	switch ( m_OpType )
	{
	default:
		break;

	case IN_ROLL:
	case IN_STICK:
	case IN_SCALE:
	case IN_CREATE_GAP:
		{
			// Apply a clamp if there's a gap
			if ( pPrevClip && ( bGapToPrevious || bCreateGap ) )
			{
				SetXClampMin( GetRollStickHelper().GetScreenSpacePixelForLocalTime( prevEnd + m_ClickDeltaTime, ROUND_DOWN ) );
			}
		}
		break;

	case OUT_ROLL:
	case OUT_STICK:
	case OUT_SCALE:
	case OUT_CREATE_GAP:
		{
			// Apply a clamp if there's a gap
			if ( pNextClip && ( bGapToNext || bCreateGap ) )
			{
				SetXClampMax( GetRollStickHelper().GetScreenSpacePixelForLocalTime( nextStart + m_ClickDeltaTime, ROUND_UP ) );
			}
		}
		break;
	}
}


//-----------------------------------------------------------------------------
// Called when a drag of a clip starts
//-----------------------------------------------------------------------------
bool CEdgeOperation::StartDrag( int startx, int starty )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return false;

	CDmeTrackGroup *pTrackGroup = m_hTrackGroup.Get();

	// NOTE: The owner is set to the clip itself for the root sequence
	CDmeClip *pOwnerClip = pTrackGroup ? pTrackGroup->GetOwnerClip() : m_pClip;
	if ( !pOwnerClip || !m_pClip )
		return false;

	Assert( pOwnerClip == doc->GetCurrentClip() );

	DmeTime_t clickedTime = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( startx );
	DmeTime_t leftOffset( 0 ), rightOffset( 0 );
	if ( pOwnerClip != m_pClip )
	{
		leftOffset = clickedTime - m_pClip->GetStartTime();
		rightOffset = clickedTime - m_pClip->GetEndTime();
	}
	else
	{
		clickedTime = pOwnerClip->FromChildMediaTime( clickedTime, false );
		leftOffset = clickedTime - m_pClip->GetStartTime();
		rightOffset = clickedTime - m_pClip->GetEndTime();
	}

	m_ClickDeltaTime = DMETIME_ZERO;
	m_InitialClipTime = DMETIME_ZERO;
	m_nStartHeadPosition = m_pPage->GetPixelForHead();
	m_InitialDocTime = m_pPage->GetDocument()->GetTime();

	bool bIsFilmTrack = pTrackGroup ? pTrackGroup->IsFilmTrackGroup() : false;
	switch ( m_OpType )
	{
	default:
		break;

	case IN_ROLL:
	case IN_STICK:
	case IN_SCALE:
	case IN_CREATE_GAP:
		m_PreviewLocation = ( m_OpType == IN_ROLL || m_OpType == IN_CREATE_GAP ) ? PREVIEW_START : ( m_OpType == IN_STICK ) ? PREVIEW_END : PREVIEW_HEAD;
		m_ClickDeltaTime = leftOffset;
		m_InitialClipTime = m_pClip->GetStartTime();
		if ( pOwnerClip != m_pClip && m_OpType != IN_CREATE_GAP )
		{
			SetXClampMax( GetRollStickHelper().GetScreenSpacePixelForLocalTime( m_pClip->GetEndTime() + leftOffset, ROUND_DOWN ) );
		}
		if ( bIsFilmTrack )
		{
			StartDragFilmClip( m_pClip->GetStartTime(), m_pClip->GetEndTime() );
		}
		break;

	case OUT_ROLL:
	case OUT_STICK:
	case OUT_SCALE:
	case OUT_CREATE_GAP:
		m_PreviewLocation = ( m_OpType == OUT_ROLL || m_OpType == OUT_CREATE_GAP ) ? PREVIEW_END : ( m_OpType == OUT_STICK ) ? PREVIEW_START : PREVIEW_HEAD;
		m_ClickDeltaTime = rightOffset;
		m_InitialClipTime = m_pClip->GetEndTime();
		if ( pOwnerClip != m_pClip && m_OpType != OUT_CREATE_GAP )
		{
			SetXClampMin( GetRollStickHelper().GetScreenSpacePixelForLocalTime( m_pClip->GetStartTime() + rightOffset, ROUND_UP ) );
		}
		if ( bIsFilmTrack )
		{
			StartDragFilmClip( m_pClip->GetStartTime(), m_pClip->GetEndTime() );
		}
		break;

	case CLIP_ROLL:
		m_PreviewLocation = PREVIEW_HEAD;
		break;

	case CLIP_SCALE:
		m_PreviewLocation = clickedTime < m_InitialDocTime ? PREVIEW_START : PREVIEW_END;
		break;

	case CLIP_RSR:
		m_PreviewLocation = PREVIEW_HEAD;
		if ( m_pPrevClip )
		{
			m_ClickDeltaTime = leftOffset;
			SetXClampMin( GetRollStickHelper().GetScreenSpacePixelForLocalTime( m_pPrevClip->GetStartTime() + leftOffset, ROUND_DOWN ) + 1 );
		}
		if ( m_pNextClip )
		{
			m_ClickDeltaTime = rightOffset;
			SetXClampMax( GetRollStickHelper().GetScreenSpacePixelForLocalTime( m_pNextClip->GetEndTime() + rightOffset, ROUND_UP ) - 1 );
		}
		break;
	}

	return true;
}


void CEdgeOperation::AbortDrag()
{
	BaseClass::AbortDrag();
	m_pPage->SetHeadTime( m_InitialDocTime, true );
	m_pUpdate->ForceLayout();

	CMovieDoc *doc = m_pPage->GetDocument();
	if ( doc )
	{
		doc->FinishPreviewing();
		if ( m_pClip == doc->GetCurrentMovie() )
		{
			MovieMaker_GetScrubber()->OnDataChanged();
		}
	}
}

void CEdgeOperation::FinishDrag()
{
	BaseClass::FinishDrag();
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( doc )
	{
		doc->FinishPreviewing();
	}
}

int CEdgeOperation::ClampX( int x )
{
	bool bAllowRipple = !IsModifierDown( MODIFIER_SHIFT ) || m_OpType == IN_SCALE || m_OpType == OUT_SCALE;
	if ( bAllowRipple && IsFilmTrackGroup() )
	{
		switch ( m_OpType )
		{
		default:
			break;
		case IN_ROLL:
		case IN_STICK:
		case IN_SCALE:
			if ( m_nClampX[ 1 ] != -1 )
			{
				return min( x, m_nClampX[ 1 ] );
			}
			break;
		case OUT_ROLL:
		case OUT_STICK:
		case OUT_SCALE:
			if ( m_nClampX[ 0 ] != -1 )
			{
				return max( x, m_nClampX[ 0 ] );
			}
			break;
		}
	}

	return BaseClass::ClampX( x );
}

bool CEdgeOperation::IsRollType( OpType_t ot ) const
{
	switch ( ot )
	{
	case CLIP_ROLL:
	case IN_ROLL:
	case OUT_ROLL:
		return true;
	}
	return false;
}

bool CEdgeOperation::IsInType( OpType_t ot ) const
{
	switch ( ot )
	{
	case IN_ROLL:
	case IN_STICK:
	case IN_SCALE:
	case IN_CREATE_GAP:
		return true;
	}
	return false;
}

bool CEdgeOperation::IsOutType( OpType_t ot ) const
{
	switch ( ot )
	{
	case OUT_ROLL:
	case OUT_STICK:
	case OUT_SCALE:
	case OUT_CREATE_GAP:
		return true;
	}
	return false;
}

bool CEdgeOperation::IsCreateGapType( OpType_t ot ) const
{
	switch ( ot )
	{
	case IN_CREATE_GAP:
	case OUT_CREATE_GAP:
		return true;
	}
	return false;
}


//-----------------------------------------------------------------------------
// Start previewing a drag operation
//-----------------------------------------------------------------------------
void CEdgeOperation::StartPreviewing( CMovieDoc *pDoc, CDmeClip *pOwnerClip, CDmeClip *pClip )
{
	if ( m_PreviewLocation == PREVIEW_START || m_PreviewLocation == PREVIEW_END )
	{
		DmeTime_t t = m_PreviewLocation == PREVIEW_START ? pClip->GetStartTime() + DmeTime_t::MinTimeDelta() : pClip->GetEndTime() - DmeTime_t::MinTimeDelta();
		if ( pClip != pOwnerClip )
		{
			t = pOwnerClip->FromChildMediaTime( t, false );
		}
		Assert( pDoc->GetCurrentClip() == pOwnerClip );
		pDoc->StartPreviewing( pDoc->FromCurrentParentTime( t ), false );
	}
}


//-----------------------------------------------------------------------------
// Rolls before and after clips (for RRR/RSR)
//-----------------------------------------------------------------------------
void CEdgeOperation::RollAdjacentClips( CDmeClip *pPrevClip, CDmeClip *pNextClip )
{
	if ( pPrevClip )
	{
		pPrevClip->SetDuration( pPrevClip->GetDuration() + m_lastTimeShift );
		m_pUpdate->UpdateClip( pPrevClip, false );
	}
	if ( pNextClip )
	{
		pNextClip->SetDuration( pNextClip->GetDuration() - m_lastTimeShift );
		pNextClip->SetTimeOffset( pNextClip->GetTimeOffset() + m_lastTimeShift );
		pNextClip->SetStartTime( pNextClip->GetStartTime() + m_lastTimeShift );
		m_pUpdate->UpdateClip( pNextClip, false );
	}
}


//-----------------------------------------------------------------------------
// Performs the roll/stick
//-----------------------------------------------------------------------------
void CEdgeOperation::PerformRollStickScale( CDmeClip *pClip )
{
	switch ( m_OpType )
	{
	case IN_ROLL:
		GetRollStickHelper().RollStartTime( pClip, m_lastTimeShift );
		break;

	case IN_STICK:
		GetRollStickHelper().StickStartTime( pClip, m_lastTimeShift );
		break;

	case IN_SCALE:
		GetRollStickHelper().ScaleStartTime( pClip, m_lastTimeShift );
		break;

	case OUT_ROLL:
		GetRollStickHelper().RollEndTime( pClip, m_lastTimeShift );
		break;

	case OUT_STICK:
		GetRollStickHelper().StickEndTime( pClip, m_lastTimeShift );
		break;

	case OUT_SCALE:
		GetRollStickHelper().ScaleEndTime( pClip, m_lastTimeShift );
		break;

	case IN_CREATE_GAP:
	case OUT_CREATE_GAP:
		GetRollStickHelper().ShiftClip( pClip, m_lastTimeShift );
		break;
	}
}


//-----------------------------------------------------------------------------
// Called to update an in-drag operation for a film clip
//-----------------------------------------------------------------------------
void CEdgeOperation::ContinueInDragFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip, bool bSnappedToHead )
{
	CDmeTrack *pFilmTrack = pOwnerFilmClip->GetFilmTrack();
	bool bAllowRipple = !IsModifierDown( MODIFIER_SHIFT ) || m_OpType == IN_SCALE;

	CUtlVector< ClipAssociation_t > association;
	pOwnerFilmClip->BuildClipAssociations( association, bAllowRipple );

	DmeTime_t oldStartTime = pClip->GetStartTime();
	DmeTime_t oldTimeOffset = pClip->GetTimeOffset();
	DmeTime_t oldEndTime = pClip->GetEndTime();

	PerformRollStickScale( pClip );

	bool bSetTime = false;
	DmeTime_t timeToSet;
	if ( m_OpType == IN_CREATE_GAP )
	{
		pFilmTrack->ShiftAllFilmClipsAfter( pClip, m_lastTimeShift, false, false );

		/*
		if ( bSnappedToHead )
		{
			bSetTime = true;
			DmeTime_t startTime = pClip->GetStartTime();
			startTime -= m_lastTimeShift;
			timeToSet = m_InitialDocTime;
		}
		else
		{
			bSetTime = true;
			timeToSet = m_InitialDocTime - m_lastTimeShift;
		}
		*/
	}
	// Only ripple back if gap was non-zero, otherwise we'll just move the head and clamp
	else if ( bAllowRipple )
	{
		DmeTime_t startTime = pClip->GetStartTime();
		startTime -= m_lastTimeShift;
		pClip->SetStartTime( startTime );

		pFilmTrack->ShiftAllFilmClipsAfter( pClip, -m_lastTimeShift );

		if ( bSnappedToHead )
		{
			bSetTime = true;
			timeToSet = startTime;
		}
		else
		{
			bSetTime = true;
			timeToSet = m_InitialDocTime - m_lastTimeShift;
		}
	}
	else
	{
		// Time was added if new start is < old start
		DmeTime_t timeAdded = oldStartTime - pClip->GetStartTime();

		// Figure out how big the gap to the prev clip was (if any)
		CDmeClip *pPrevClip = pFilmTrack->FindPrevFilmClip( pClip );
		DmeTime_t gapStart = pPrevClip ? pPrevClip->GetEndTime() : pOwnerFilmClip->GetStartInChildMediaTime();
		DmeTime_t gapToPrev = max( DMETIME_ZERO, oldStartTime - gapStart );

		bool bFillingGap = gapToPrev != DmeTime_t( 0 );
		if ( !bFillingGap )
		{
			if ( timeAdded > DmeTime_t( 0 ) )
			{
				pClip->SetDuration( pClip->GetDuration() - timeAdded );
				pClip->SetStartTime( oldStartTime );
				pClip->SetTimeOffset( oldTimeOffset );
			}
		}
		bSetTime = true;
		timeToSet = m_InitialDocTime;
	}

	pOwnerFilmClip->UpdateAssociatedClips( association );
	m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
	UpdateAllFilmClips( m_pUpdate, pFilmTrack );

	if ( bSetTime )
	{
		if ( g_pDataModel->IsUndoEnabled() )
		{
			CUndoJumpToTime *pUndo = new CUndoJumpToTime( m_pPage, m_InitialDocTime, timeToSet, m_nStartHeadPosition, m_nStartHeadPosition );
			g_pDataModel->AddUndoElement( pUndo );
		}

		m_pPage->SetHeadTime( timeToSet, true );
	}
}

//-----------------------------------------------------------------------------
// Called to update an out-drag operation for a film clip
//-----------------------------------------------------------------------------
void CEdgeOperation::ContinueOutDragFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip )
{
	CDmeTrack *pFilmTrack = pOwnerFilmClip->GetFilmTrack();
	bool bAllowRipple = !IsModifierDown( MODIFIER_SHIFT ) || m_OpType == OUT_SCALE || m_OpType == OUT_CREATE_GAP;

	// HACK HACK:  We need to do this before the operation since it tries to sort the clips and we don't want that when intentionally creating gaps
	// Perhaps FindNextFilmClip shouldn't have side effects...
	CDmeClip *pNextClip = pFilmTrack->FindNextFilmClip( pClip );

	CUtlVector< ClipAssociation_t > association;
	pOwnerFilmClip->BuildClipAssociations( association, bAllowRipple );

	DmeTime_t oldEndTime = pClip->GetEndTime();
	DmeTime_t oldTimeOffset = pClip->GetTimeOffset();
	PerformRollStickScale( pClip );
	DmeTime_t newEndTime = pClip->GetEndTime();
	DmeTime_t timeAdded = newEndTime - oldEndTime;

	// Figure out how big the gap to the next clip was (if any)
	DmeTime_t gapToNext;
	if ( pNextClip )
	{
		gapToNext = max( DmeTime_t( 0 ), pNextClip->GetStartTime() - oldEndTime );
	}
	else
	{
		gapToNext = pOwnerFilmClip->GetEndInChildMediaTime() - oldEndTime;
	}

	bool bCreateGap = IsCreateGapType( m_OpType );

	// If there's a gap (or not) we maintain the gap unless the shift key is held which prevents ripple.

	// If we are preventing ripple, then we don't shift any of the other clips, but we do allow closing out the gap
	bool bSetTime = false;
	DmeTime_t timeToSet;
	if ( bCreateGap )
	{
		pFilmTrack->ShiftAllFilmClipsBefore( pClip, m_lastTimeShift, false, false );
	}
	else if ( bAllowRipple )
	{
		DmeTime_t endTime = pClip->GetEndTime() - m_lastTimeShift;

		pFilmTrack->ShiftAllFilmClipsAfter( pClip, timeAdded );
	}
	else
	{
		bSetTime = true;
		timeToSet = m_InitialDocTime;
	}


	pOwnerFilmClip->UpdateAssociatedClips( association );
	m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
	if ( bCreateGap )
	{
		UpdateAllFilmClipsBefore( m_pUpdate, pFilmTrack, pClip );
	}
	else
	{
		UpdateAllFilmClipsAfter( m_pUpdate, pFilmTrack, pClip );
	}

	if ( bSetTime )
	{
		if ( g_pDataModel->IsUndoEnabled() )
		{
			CUndoJumpToTime *pUndo = new CUndoJumpToTime( m_pPage, m_InitialDocTime, timeToSet, m_nStartHeadPosition, m_nStartHeadPosition );
			g_pDataModel->AddUndoElement( pUndo );
		}

		m_pPage->SetHeadTime( timeToSet, true );
	}
}


//-----------------------------------------------------------------------------
// Rolls associated clips so they remain in the same relative time
//-----------------------------------------------------------------------------
void CEdgeOperation::ContinueRollStickRollFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip, CDmeClip *pPrevClip, CDmeClip *pNextClip )
{
	CDmeTrack *pFilmTrack = pOwnerFilmClip->GetFilmTrack();

	CUndoScopeGuard guard( "Clip Roll/Stick/Roll" );

	CUtlVector< ClipAssociation_t > association;
	pOwnerFilmClip->BuildClipAssociations( association );

	DmeTime_t prevOffset = pPrevClip ? pPrevClip->GetTimeOffset() : DmeTime_t( 0 );
	DmeTime_t nextOffset = pNextClip ? pNextClip->GetTimeOffset() : DmeTime_t( 0 );

	GetRollStickHelper().ClampDeltaTimeToClips( pPrevClip, pNextClip, m_lastTimeShift );

	pClip->SetStartTime( pClip->GetStartTime() + m_lastTimeShift );
	m_pUpdate->UpdateClip( pClip, false );

	RollAdjacentClips( pPrevClip, pNextClip );
	  
	pOwnerFilmClip->UpdateAssociatedClips( association );
	m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
}

	
//-----------------------------------------------------------------------------
// Called to update a drag operation
//-----------------------------------------------------------------------------
void CEdgeOperation::ContinueDrag( CMouseDragOperation::Params_t& params )
{
	CMovieDoc *pDoc = m_pPage->GetDocument();
	if ( !pDoc || !m_pClip )
		return;

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();

	// NOTE: The owner is set to the clip itself for the root sequence
	CDmeClip *pOwnerClip = pTrackGroup ? pTrackGroup->GetOwnerClip() : m_pClip;
	if ( !pOwnerClip )
		return;

	Assert( pOwnerClip == pDoc->GetCurrentClip() );

	CDmeClip *pPrevClip	= m_pPrevClip;
	CDmeClip *pNextClip	= m_pNextClip;
	CDmeClip *pClip		= m_pClip;

	DmeTime_t initialTime = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( params.startx   ) - m_ClickDeltaTime;
	DmeTime_t localTime   = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( params.currentx ) - m_ClickDeltaTime;
	DmeTime_t maxdiff = GetRollStickHelper().GetLocalTimeDeltaForPixelDelta( pDoc->GetSnapPixels() ) + DMETIME_MINDELTA;

	bool bNoMoreSnapping = false;

	if ( IsInType( m_OpType ) || IsOutType( m_OpType ) )
	{
		SnapLocationFlags_t snaploc = SNAP_FRAME | SNAP_PARENT | SNAP_HEAD | SNAP_SELECTED;
		if ( IsInType( m_OpType ) )
		{
			bool bAllowRipple = !IsModifierDown( MODIFIER_SHIFT ) || m_OpType == IN_SCALE;
			if ( pClip->IsA< CDmeFilmClip >() && bAllowRipple )
			{
				snaploc &= ~( SNAP_FRAME | SNAP_PARENT ); // dragging a film clip's start time doesn't actually move it relative to its parent

				if ( pDoc->IsUsingFrameSnapping() )
				{
					bNoMoreSnapping = true;

					DmeTime_t timeShift = localTime - initialTime;
					DmeTime_t endTime = pClip->GetEndTime() - timeShift;
					DmeTime_t newEndTime = pDoc->FindSnapTime( pOwnerClip, endTime, maxdiff, SNAP_FRAME );
					DmeTime_t dt = newEndTime - endTime;

					localTime -= dt; // start moves in the opposite direction of end during a ripple in-drag
				}
			}
		}
		if ( !pTrackGroup )
		{
			snaploc |= SNAP_ZERO; // snap to 0 only if dragging the root sequence's edge
		}
		if ( !pTrackGroup || !m_pClip->IsA< CDmeFilmClip >() )
		{
			snaploc |= SNAP_FILMCLIPS; // snap to filmclips only if is the sequence, or isn't a filmclip
		}

		if ( !bNoMoreSnapping )
		{
			localTime = pDoc->FindSnapTime( pOwnerClip, localTime, maxdiff, snaploc );
		}
	}

	m_lastTimeShift = localTime - initialTime;

	pDoc->RefreshEngineWindow();

	// Deal with snapping the "media" based on offset
	if ( IsRollType( m_OpType ) && pTrackGroup && !bNoMoreSnapping )
	{
		m_lastTimeShift += CheckForMediaSnap( pDoc, pOwnerClip, pClip, m_lastTimeShift, maxdiff );
	}

	bool bIsFilmTrack = pTrackGroup ? pTrackGroup->IsFilmTrackGroup() : false;
	CDmeTrack *pFilmTrack = bIsFilmTrack ? pTrackGroup->GetFilmTrack() : NULL;
	CDmeFilmClip *pOwnerFilmClip = bIsFilmTrack ? CastElement< CDmeFilmClip >( pOwnerClip ) : NULL;

	switch ( m_OpType )
	{
	default:
		Assert( 0 );
		return;

	case IN_ROLL:
	case IN_STICK:
	case IN_SCALE:
	case IN_CREATE_GAP:
		{
			if ( bIsFilmTrack )
			{
				bool bSnappedToHead = pDoc->IsUsingSnapping() && ( pDoc->GetTime() == localTime );
				ContinueInDragFilmClip( pOwnerFilmClip, pClip, bSnappedToHead );
			}
			else
			{
				PerformRollStickScale( pClip );
				m_pUpdate->UpdateClip( pClip, false );
			}
		}
		break;

	case OUT_ROLL:
	case OUT_STICK:
	case OUT_SCALE:
	case OUT_CREATE_GAP:
		{
			if ( bIsFilmTrack )
			{
				ContinueOutDragFilmClip( pOwnerFilmClip, pClip );
			}
			else
			{
				PerformRollStickScale( pClip );
				m_pUpdate->UpdateClip( pClip, false );
			}
		}
		break;

	case CLIP_ROLL:
		{
			CUndoScopeGuard guard( "Clip Roll" );

			CUtlVector< ClipAssociation_t > association;

			if ( pFilmTrack )
			{
				pOwnerFilmClip->BuildClipAssociations( association );
			}

			DmeTime_t oldOffset = pClip->GetTimeOffset();
			DmeTime_t offset = oldOffset - m_lastTimeShift;
			if ( pDoc->IsUsingFrameSnapping() )
			{
				offset = pDoc->SnapTimeToFrame( offset );
			}

			pClip->SetTimeOffset( offset );
			m_pUpdate->UpdateClip( pClip, false );

			if ( pFilmTrack )
			{
				pOwnerFilmClip->UpdateAssociatedClips( association );
				m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
			}
		}
		break;

	case CLIP_SCALE:
		{
			CUndoScopeGuard guard( "Clip Scale" );

			CUtlVector< ClipAssociation_t > association;

			if ( pFilmTrack )
			{
				pOwnerFilmClip->BuildClipAssociations( association );
			}

			float oldScale = pClip->GetTimeScale();
			float ratio = ( params.startx - m_pPage->GetPixelForHead() ) / float( params.currentx - m_pPage->GetPixelForHead() );
			pClip->SetTimeScale( oldScale * ratio );

			DmeTime_t ownerHeadTime = m_pPage->GetDocument()->GetCurrentMediaTime();
			DmeTime_t baseTime = ownerHeadTime - pClip->GetStartTime();
			DmeTime_t oldOffset = pClip->GetTimeOffset();
			pClip->SetTimeOffset( ( baseTime + oldOffset ) / ratio - baseTime );

			m_pUpdate->UpdateClip( pClip, false );

			if ( pFilmTrack )
			{
				pOwnerFilmClip->UpdateAssociatedClips( association );
				m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
			}
		}
		break;

	case CLIP_RSR:
		{
			if ( bIsFilmTrack )
			{
				ContinueRollStickRollFilmClip( pOwnerFilmClip, pClip, pPrevClip, pNextClip );
			}
			else
			{
				CUndoScopeGuard guard( "Clip Roll/Shift/Roll" );
				pClip->SetStartTime( pClip->GetStartTime() + m_lastTimeShift );
				m_pUpdate->UpdateClip( pClip, false );
			}
		}
		break;
	}

	if ( pClip == pDoc->GetCurrentMovie() )
	{
		MovieMaker_GetScrubber()->OnDataChanged();
	}
	StartPreviewing( pDoc, pOwnerClip, pClip );

	m_pUpdate->ForceLayout();
}



//-----------------------------------------------------------------------------
//
// Operation that affects neighboring clips
//
//-----------------------------------------------------------------------------
CInOutOperation::CInOutOperation( 
		OpType_t opType,
		const char *undodesc, 
		CClipEditorTimelinePage *page, 
		IUpdateClip *update, 
		CInOutThumb *thumb ) :
	m_OpType( opType ),
	m_pUndo( undodesc ),
	m_pPage( page ),
	m_pUpdate( update ),
	m_pThumb( thumb ),
	m_pRollStickHelper( new CRollStickHelper( page, update ) ),
	m_ClickDeltaTime( DMETIME_INVALID )
{
}

CInOutOperation::~CInOutOperation()
{
	delete m_pRollStickHelper;
}

const char *CInOutOperation::GetUndoDesc()
{
	return m_pUndo;
}

const char *CInOutOperation::GetName()
{
	return GetUndoDesc();
}

void CInOutOperation::SetPrevClip( CDmeClip *clip )
{
	m_pPrevClip = clip;
}

void CInOutOperation::SetNextClip( CDmeClip *clip )
{
	m_pNextClip = clip;
}

void CInOutOperation::ClampXMinToPreviousStart( int startx )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return;

	CDmeClip *prevClip = m_pThumb->GetPrevClip();

	// 3 pixels of slop
	int offset = 1;

	DmeTime_t starttime = doc->FromCurrentMediaTime( prevClip->GetStartTime(), false );
	int minPixel = m_pPage->GetPixelForTime( starttime ) + offset;
	
	// The clamps are in screen space, so convert to screen space
	int dummy = 0;
	m_pPage->LocalToScreen( minPixel, dummy );
	SetXClampMin( minPixel );
}

void CInOutOperation::ClampXMaxToNextEnd( int startx )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return;

	CDmeClip *filmClip = doc->GetCurrentClip();
	if ( !filmClip )
		return;
	CDmeClip *nextClip	= m_pThumb->GetNextClip();

	// 3 pixels of slop
	int offset = 1;

	int maxPixel = -1;
	if ( nextClip )
	{
		DmeTime_t endtime = doc->FromCurrentMediaTime( nextClip->GetEndTime(), false );
		maxPixel = m_pPage->GetPixelForTime( endtime ) - offset;
	}

	// The clamps are in screen space, so convert to screen space
	int dummy = 0;
	m_pPage->LocalToScreen( maxPixel, dummy );

	SetXClampMax( maxPixel );
}

bool CInOutOperation::StartDrag( int startx, int starty )
{
	// Note:  Even though we are stick/rolling footage, the actual min/max pixels will not be changed
	ClampXMinToPreviousStart( startx );
	ClampXMaxToNextEnd( startx );
	m_bPreviouslyAbove = m_pUpdate->GetVerticalCenter() ? true : false;

	DmeTime_t clickedTime = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( startx );
	m_ClickDeltaTime = clickedTime - m_pNextClip->GetStartTime();

	return true;
}

void CInOutOperation::AbortDrag()
{
	BaseClass::AbortDrag();
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( doc )
	{
		doc->FinishPreviewing();
	}
}

void CInOutOperation::FinishDrag()
{
	BaseClass::FinishDrag();
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( doc )
	{
		doc->FinishPreviewing();
	}
}

void CInOutOperation::ContinueDrag( CMouseDragOperation::Params_t& params )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return;

	CDmeClip *filmClip = doc->GetCurrentClip();
	if ( !filmClip )
		return;

	CDmeFilmClip *pOwnerFilmClip = CastElement<CDmeFilmClip>( filmClip );

	doc->RefreshEngineWindow();

	CDmeClip *prevClip	= m_pThumb->GetPrevClip();
	CDmeClip *nextClip	= m_pThumb->GetNextClip();

	DmeTime_t oldPrevOffset = prevClip->GetTimeOffset();
	DmeTime_t oldNextOffset = nextClip->GetTimeOffset();

	CUtlVector< ClipAssociation_t > association;
	if ( pOwnerFilmClip )
	{
		pOwnerFilmClip->BuildClipAssociations( association );
	}

	DmeTime_t initialTime = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( params.startx   ) - m_ClickDeltaTime;
	DmeTime_t localTime   = GetRollStickHelper().GetLocalTimeForScreenSpacePixel( params.currentx ) - m_ClickDeltaTime;
	DmeTime_t maxdiff = GetRollStickHelper().GetLocalTimeDeltaForPixelDelta( doc->GetSnapPixels() );
	DmeTime_t snapped = doc->FindSnapTime( filmClip, localTime, maxdiff, SNAP_FRAME | SNAP_PARENT | SNAP_HEAD | SNAP_SELECTED );
	DmeTime_t dt = snapped - initialTime;

	CDmeClip *pPreviewClip = NULL;
	bool bPreviewStart = false;

	int nThreshhold = m_pUpdate->GetVerticalCenter() + ((m_bPreviouslyAbove) ? 8 : -8);
	m_bPreviouslyAbove = ( params.currenty < nThreshhold );
	pPreviewClip = m_bPreviouslyAbove ? prevClip : nextClip; 

	switch ( m_OpType )
	{
	default:
		break;
	case ROLL_STICK:
		{
			dt += CheckForMediaSnap( doc, filmClip, nextClip, dt, maxdiff );
			GetRollStickHelper().ClampDeltaTimeToClips( prevClip, nextClip, dt );
	        GetRollStickHelper().RollEndTime( prevClip, dt );
			GetRollStickHelper().StickStartTime( nextClip, dt );
			bPreviewStart = false;
		}
		break;
	case ROLL_ROLL:
		{
			GetRollStickHelper().ClampDeltaTimeToClips( prevClip, nextClip, dt );
			GetRollStickHelper().RollEndTime( prevClip, dt );
			GetRollStickHelper().RollStartTime( nextClip, dt );
			bPreviewStart = ( pPreviewClip == prevClip ) ? false : true;
		}
		break;
	case STICK_STICK:
		{
			DmeTime_t add = CheckForMediaSnap( doc, filmClip, prevClip, dt, maxdiff );
			if ( add == DmeTime_t( 0 ) )
			{
				add = CheckForMediaSnap( doc, filmClip, nextClip, dt, maxdiff );
			}
			dt += add;

			GetRollStickHelper().ClampDeltaTimeToClips( prevClip, nextClip, dt );
			GetRollStickHelper().StickEndTime( prevClip, dt );
			GetRollStickHelper().StickStartTime( nextClip, dt );
			bPreviewStart = ( pPreviewClip == prevClip ) ? true : false;
		}
		break;
	case STICK_ROLL:
		{
			dt += CheckForMediaSnap( doc, filmClip, prevClip, dt, maxdiff );

			GetRollStickHelper().ClampDeltaTimeToClips( prevClip, nextClip, dt );
			GetRollStickHelper().StickEndTime( prevClip, dt );
			GetRollStickHelper().RollStartTime( nextClip, dt );	
			bPreviewStart = true;
		}
		break;
	case SCALE_SCALE:
		{
			GetRollStickHelper().ClampDeltaTimeToClips( prevClip, nextClip, dt );
			GetRollStickHelper().ScaleEndTime( prevClip, dt );
			GetRollStickHelper().ScaleStartTime( nextClip, dt );
			pPreviewClip = NULL;
		}
		break;
	}

	if ( pOwnerFilmClip )
	{
		pOwnerFilmClip->UpdateAssociatedClips( association );
	}

	m_pUpdate->UpdateClip( prevClip );
	m_pUpdate->UpdateClip( nextClip );

	if ( pOwnerFilmClip )
	{
		CDmeTrack *pFilmTrack = pOwnerFilmClip->GetFilmTrack();
		if ( pFilmTrack )
		{
			m_pPage->GetDocument()->FixupFilmClipOverlaps( pFilmTrack );
		}
	}

	if ( pPreviewClip )
	{
		if ( !bPreviewStart )
		{
			DmeTime_t t = doc->FromCurrentMediaTime( pPreviewClip->GetEndTime() - DmeTime_t::MinTimeDelta(), false );
			doc->StartPreviewing( t, false );
		}
		else
		{
			// Bias by 1/2 msec to avoid precision errors causing flickering
			DmeTime_t t = doc->FromCurrentMediaTime( pPreviewClip->GetStartTime() + DmeTime_t::MinTimeDelta(), false );
			doc->StartPreviewing( t, false );
		}
	}

	m_pUpdate->ForceLayout();
}

CRollStickHelper& CInOutOperation::GetRollStickHelper()
{
	Assert( m_pRollStickHelper );
	return *m_pRollStickHelper;
}
