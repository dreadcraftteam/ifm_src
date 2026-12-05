//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =====//
//
// Purpose: 
//
//===========================================================================//

#include "cbase.h"
#include "rollstickhelper.h"
#include "ClipEditorTimelinePage.h"
#include "datamodel/dmelement.h"
#include "movieobjects/DmeClip.h"

CRollStickHelper::CRollStickHelper( CClipEditorTimelinePage *page, IUpdateClip *update ) :
	m_pPage( page ),
	m_pUpdate( update )
{
	Assert( page );
	Assert( update );
}

DmeTime_t CRollStickHelper::GetLocalTimeDeltaForPixelDelta( int dx )
{
	DmeTime_t globalTimePerPixel( m_pPage->GetGlobalTimeDeltaForPixelDelta( dx ) );
	return m_pPage->GetDocument()->ToCurrentMediaDuration( globalTimePerPixel );
}

int CRollStickHelper::GetScreenSpacePixelForLocalTime( DmeTime_t localTime, RoundStyle_t roundStyle /* = ROUND_NEAREST */ )
{
	int x = 0;
	int dummyy = 0;
	DmeTime_t globalTime = m_pPage->GetDocument()->FromCurrentMediaTime( localTime, false );
	x = m_pPage->GetPixelForTime( globalTime, roundStyle );
	m_pPage->LocalToScreen( x, dummyy );
	return x;
}

DmeTime_t CRollStickHelper::GetLocalTimeForScreenSpacePixel( int mx )
{
	int x = mx;
	int dummyy = 0;
	m_pPage->ScreenToLocal( x, dummyy );
	DmeTime_t globalTime = m_pPage->GetTimeForPixel( x );
	return m_pPage->GetDocument()->ToCurrentMediaTime( globalTime, false );
}


void CRollStickHelper::ClampDeltaTimeToClips( CDmeClip *pPrev, CDmeClip *pNext, DmeTime_t &dt )
{
	if ( pPrev && pPrev->GetDuration() <= -dt )
	{
		dt = -pPrev->GetDuration() + DmeTime_t::MinTimeDelta();
	}
	if ( pNext && pNext->GetDuration() <= dt )
	{
		dt = pNext->GetDuration() - DmeTime_t::MinTimeDelta();
	}
	Assert( !pPrev || pPrev->GetDuration() > -dt ); // both pPrev and pNext can't be fixed simultaneously!
}


//-----------------------------------------------------------------------------
// Moves out end time/duration, preserving start offset
//-----------------------------------------------------------------------------
void CRollStickHelper::RollEndTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= -dt )
	{
		dt = -pClip->GetDuration() + DmeTime_t::MinTimeDelta();
	}

	DmeTime_t newDuration = pClip->GetDuration() + dt;
	pClip->SetDuration( newDuration );
}


//-----------------------------------------------------------------------------
// Maintains end time by shorting duration after moving start time forward and inversely adjusting offset value (if moving mouse to right, inverted otherwise)
//-----------------------------------------------------------------------------
void CRollStickHelper::RollStartTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= dt )
	{
		dt = pClip->GetDuration() - DmeTime_t::MinTimeDelta();
	}

	pClip->SetTimeOffset( pClip->GetTimeOffset() + dt );

	DmeTime_t oldEndTime = pClip->GetEndTime();
	DmeTime_t newDuration = pClip->GetDuration() - dt;

	pClip->SetDuration( newDuration );
	pClip->SetStartTime( oldEndTime - newDuration );
}


//-----------------------------------------------------------------------------
// Maintains end time by shorting duration after moving start time 
// forward (if moving mouse to right, inverted otherwise)
//-----------------------------------------------------------------------------
void CRollStickHelper::StickStartTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= dt )
	{
		dt = pClip->GetDuration() - DmeTime_t::MinTimeDelta();
	}

	DmeTime_t newStart = pClip->GetStartTime() + dt;
	DmeTime_t newDuration = pClip->GetDuration() - dt;

	pClip->SetStartTime( newStart );
	pClip->SetDuration( newDuration );
}

//-----------------------------------------------------------------------------
// Purpose: Maintains end time by increasing duration and adding to offset
// Input  : params - 
//-----------------------------------------------------------------------------
void CRollStickHelper::StickEndTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= -dt )
	{
		dt = -pClip->GetDuration() + DmeTime_t::MinTimeDelta();
	}

	pClip->SetDuration( pClip->GetDuration() + dt );
	pClip->SetTimeOffset( pClip->GetTimeOffset() - dt );
}


//-----------------------------------------------------------------------------
// Maintains end time by changing timescale and duration after moving start time 
//-----------------------------------------------------------------------------
void CRollStickHelper::ScaleStartTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= dt )
	{
		dt = pClip->GetDuration() - DmeTime_t::MinTimeDelta();
	}

	DmeTime_t newStart = pClip->GetStartTime() + dt;
	DmeTime_t newDuration = pClip->GetDuration() - dt;
	float ratio = newDuration / pClip->GetDuration();
	DmeTime_t newOffset = pClip->GetTimeOffset() * ratio;
	float newScale = pClip->GetTimeScale() / ratio;

	pClip->SetStartTime( newStart );
	pClip->SetDuration( newDuration );
	pClip->SetTimeOffset( newOffset );
	pClip->SetTimeScale( newScale );
}

//-----------------------------------------------------------------------------
// Changes duration and timescale together
//-----------------------------------------------------------------------------
void CRollStickHelper::ScaleEndTime( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	if ( pClip->GetDuration() <= -dt )
	{
		dt = -pClip->GetDuration() + DmeTime_t::MinTimeDelta();
	}

	DmeTime_t newDuration = pClip->GetDuration() + dt;
	float ratio = newDuration / pClip->GetDuration();
	DmeTime_t newOffset = pClip->GetTimeOffset() * ratio;
	float newScale = pClip->GetTimeScale() / ratio;

	pClip->SetDuration( newDuration );
	pClip->SetTimeOffset( newOffset );
	pClip->SetTimeScale( newScale );
}

//-----------------------------------------------------------------------------
// Just moves entire clip, can cause overlaps or gaps!
//-----------------------------------------------------------------------------
void CRollStickHelper::ShiftClip( CDmeClip *pClip, DmeTime_t dt )
{
	if ( !pClip || ( dt == DmeTime_t( 0 ) ) )
		return;

	DmeTime_t oldStart = pClip->GetStartTime();
	oldStart += dt;
	pClip->SetStartTime( oldStart );
}

