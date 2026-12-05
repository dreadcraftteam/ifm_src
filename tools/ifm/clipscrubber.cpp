//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "clipscrubber.h"
#include "vgui/IVgui.h"
#include "vgui/IInput.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "moviemaker.h"
#include "vgui/ISurface.h"
#include "movieobjects/dmeclip.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

static vgui::DHANDLE< CClipScrubber >	g_hScrubber;

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : CClipScrubber
//-----------------------------------------------------------------------------
CClipScrubber *MovieMaker_GetScrubber()
{
	return g_hScrubber.Get();
}

CClipScrubber::CClipScrubber( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_pDoc( NULL ),
	m_bDragging( false ),
	m_bNonLinear( false ),
	m_nPixelsPerClip( 1 )
{
	g_hScrubber = this;

	RemoveActionSignalTarget( parent ); // don't pass drag end messages to viewport

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	g_pMovieMaker->AddDocumentChangedListener( this );

	SetDragOnRepositionNob( true );
}

void CClipScrubber::GetTrackRect( int &x, int &y, int &w, int &h )
{
	int wide, tall;
	GetPaintSize( wide, tall );

	x = 0;
	y = 4;
	w = wide - (int)_nobSize;
	h = 8;
}

void CClipScrubber::Paint()
{
	DrawTicks();

	DrawTickLabels();

	// horizontal nob
	int x, y;
	int wide,tall;
	GetTrackRect( x, y, wide, tall );
	Color col = GetFgColor();
	surface()->DrawSetColor(col);

	surface()->DrawFilledRect( x, y, min( wide, _nobPos[ 1 ] ), y + tall );
}

void CClipScrubber::SetNonlinear( bool state )
{
	bool changed = m_bNonLinear != state;
	m_bNonLinear = state;
	if ( changed )
	{
		OnDataChanged();
	}
}

bool CClipScrubber::IsNonlinear() const
{
	return m_bNonLinear;
}

void CClipScrubber::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
	}
}

DmeTime_t CClipScrubber::GetTimeForPosition( int pos )
{
	if ( !m_pDoc->GetCurrentMovie() )
		return DmeTime_t( 0 );

	if ( !IsNonlinear() )
	{
		DmeTime_t startTime = m_pDoc->GetCurrentMovie()->GetStartTime();
		return startTime + DmeTime_t( GetValue() * 0.01f );
	}

	Assert( m_pDoc );
	Assert( m_nPixelsPerClip > 0 );

	CDmeTrack *pFilmTrack = m_pDoc->GetCurrentFilmTrack();
	if ( !pFilmTrack )
		return DmeTime_t( 0 );

	// Figure out which event and frac we are in
	int clipNum = (int)pos / m_nPixelsPerClip;
	clipNum = clamp( clipNum, 0, pFilmTrack->GetClipCount() - 1 );

	float frac = ( pos - clipNum * m_nPixelsPerClip ) / (float)m_nPixelsPerClip;
	frac = clamp( frac, 0.0f, 1.0f );

	CDmeClip *pClip = pFilmTrack->GetClip( clipNum );
	if ( !pClip )
		return DmeTime_t( 0 );

	DmeTime_t flLocalTime = pClip->GetStartTime() + frac * pClip->GetDuration();
	return m_pDoc->GetCurrentMovie()->FromChildMediaTime( flLocalTime, false );
}

int CClipScrubber::GetPositionForTime( DmeTime_t t )
{
	if ( !m_pDoc->GetCurrentMovie() )
		return 0;

	if ( !IsNonlinear() )
	{
		DmeTime_t startTime = m_pDoc->GetCurrentMovie()->GetStartTime();
		DmeTime_t endTime = m_pDoc->GetCurrentMovie()->GetEndTime();

		t = clamp( t, startTime, endTime ) - startTime;
		return int( 100 * t.GetSeconds() );
	}

	Assert( m_pDoc );

	CDmeTrack *pFilmTrack = m_pDoc->GetCurrentFilmTrack();
	if ( !pFilmTrack )
		return 0;

	// Find which lo event spans this time
	int c = pFilmTrack->GetClipCount();

	CDmeFilmClip *clip = m_pDoc->FindFilmClipAtTime( m_pDoc->GetCurrentMovie(), t );
	if ( !clip )
		return ( c + 1 ) * m_nPixelsPerClip;

	int i = pFilmTrack->FindClip( clip );
	if ( i < 0 )
		return ( c + 1 ) * m_nPixelsPerClip;

	DmeTime_t localTime = m_pDoc->GetCurrentMovie()->ToChildMediaTime( t, false );
	float frac = GetFractionOfTimeBetween( localTime, clip->GetStartTime(), clip->GetEndTime() );

	int pos = m_nPixelsPerClip * i + (int)( (float)m_nPixelsPerClip * frac + 0.5f );
	return pos;
}


void CClipScrubber::OnTick()
{
	BaseClass::OnTick();

	if ( !m_pDoc )
		return;

	CDmeFilmClip *pMovie = m_pDoc->GetCurrentMovie();
	if ( !pMovie || pMovie->GetDuration() <= DmeTime_t( 0 ) )
		return;

	if ( m_bDragging )
		return;

	DmeTime_t current = m_pDoc->GetTime();

	int pos = GetPositionForTime( current );

	SetValue( pos, false );
}

void CClipScrubber::OnSliderMoved( int position )
{
	if ( !m_pDoc )
		return;

	if ( !m_bDragging )
		return;

	// Convert position to time

	DmeTime_t t = GetTimeForPosition( GetValue() );

	if ( m_pDoc->IsUsingFrameSnapping() )
	{
		t = m_pDoc->SnapTimeToFrame( t );
	}

	m_pDoc->SetScrubbing( true );

	// Detach from game clock
	m_pDoc->JumpToTime( t );
}	

void CClipScrubber::OnDataChanged()
{
	SetNumTicks( GetWide() / 50 );

	if ( !m_pDoc || !m_pDoc->GetCurrentMovie() )
	{
        SetTickCaptions( "0.0 s.", "0.0 s." );
		SetRange( 0, 100 );
		SetNumTicks( 20 );
	}
	else
	{
		DmeTime_t startTime = m_pDoc->GetCurrentMovie()->GetStartTime();
		DmeTime_t endTime = m_pDoc->GetCurrentMovie()->GetEndTime();

		char szStart[ 64 ];
		Q_snprintf( szStart, sizeof( szStart ), "%.1f s.", startTime.GetSeconds() );
		char szEnd[ 64 ];
		Q_snprintf( szEnd, sizeof( szEnd ), "%.1f s.", endTime.GetSeconds() );

		SetTickCaptions( szStart, szEnd );

		if ( !IsNonlinear() )
		{
			float seconds = m_pDoc->GetCurrentMovie()->GetDuration().GetSeconds();
			SetRange( 0, 100.0f * seconds );
		}
		else
		{
			CDmeTrack *pFilmTrack = m_pDoc->GetCurrentMovie()->GetFilmTrack();
			int c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
			if ( c > 0 )
			{
				m_nPixelsPerClip = GetWide() / c;
				SetRange( 0, GetWide() );
				SetNumTicks( c );
			}
			else
			{
				m_nPixelsPerClip = 1;
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Respond to mouse presses. Trigger Record staring positon.
//-----------------------------------------------------------------------------
void CClipScrubber::OnMousePressed(MouseCode code)
{
	BaseClass::OnMousePressed( code );

	int x,y;

    if (!IsEnabled())
        return;

//	input()->GetCursorPos(x,y);
	input()->GetCursorPosition( x, y );

	ScreenToLocal(x,y);

	int nobPos[2];
	GetNobPos( nobPos[0], nobPos[1] );

	if ((x >= nobPos[0]) && (x < nobPos[1]))
	{
		// drag the nob
		m_bDragging = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Stop dragging when the mouse is released.
//-----------------------------------------------------------------------------
void CClipScrubber::OnMouseReleased(MouseCode code)
{
	BaseClass::OnMouseReleased( code );

	m_pDoc->SetScrubbing( false );

	DmeTime_t finalTime = GetTimeForPosition( GetValue() );
	if ( m_pDoc->IsUsingFrameSnapping() )
	{
		finalTime = m_pDoc->SnapTimeToFrame( finalTime );
	}
	m_pDoc->JumpToTime( finalTime );

	m_bDragging = false;
}
