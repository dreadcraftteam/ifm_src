//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "TimeCode.h"
#include "MovieDoc.h"
#include "vgui/ISurface.h"
#include "vgui/IVgui.h"
#include "vgui_controls/Label.h"
#include "datamodel/dmelement.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetransform.h"
#include "moviemaker.h"
#include "KeyValues.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define SHOW_CAMERA_DETAILS_TIME 5.0f

class CClipTimer : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CClipTimer, vgui::Panel );

public:

	CClipTimer( vgui::Panel *parent, char const *panelName );

	void		SetStartEnd( DmeTime_t start, DmeTime_t end );
	void		SetCurrent( DmeTime_t current );

	virtual void PaintBackground();
	virtual void ApplySchemeSettings( IScheme *pScheme );

private:

	DmeTime_t	m_start;
	DmeTime_t	m_end;
	DmeTime_t	m_current;
	Color		m_borderColor;
};

CClipTimer::CClipTimer( vgui::Panel *parent, char const *panelName ) :
	BaseClass( parent, panelName ), m_start( 0 ), m_end( 0 ), m_current( 0 )
{
	SetPaintEnabled( false );

	m_borderColor = Color( 0, 0, 0, 255 );
}

void CClipTimer::SetStartEnd( DmeTime_t start, DmeTime_t end )
{
	Assert( end >= start );

	m_start = start;
	m_end = end;
	m_current = clamp( m_current, m_start, m_end );
}

void CClipTimer::SetCurrent( DmeTime_t current )
{
	m_current = current;
}

void CClipTimer::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_borderColor = pScheme->GetColor( "TimeCode.BorderColor", m_borderColor );
}

void CClipTimer::PaintBackground()
{
	BaseClass::PaintBackground();

	int w, h;
	GetSize( w, h );

	float frac = GetFractionOfTimeBetween( m_current, m_start, m_end, true );

	int xpos = (int)( (float)w * frac + 0.5f );
	
	surface()->DrawSetColor( m_borderColor );
	surface()->DrawOutlinedRect( 0, 0, w, h );

	surface()->DrawSetColor( GetBgColor() );
	surface()->DrawFilledRect( xpos, 1, w - 1, h - 1 );

	surface()->DrawSetColor( GetFgColor() );
	surface()->DrawFilledRect( 1, 1, xpos, h - 1 );
}

static CTimeCode *g_pTimeCode = NULL;

CTimeCode::CTimeCode( 
	vgui::Panel *parent, 
	char const *panelName ) :
	BaseClass( parent, panelName ),
	m_pDoc( NULL )
{
	g_pTimeCode = this;

	SetVisible( true );

	SetPaintBackgroundEnabled( false );

	SetKeyBoardInputEnabled( false );
	SetMouseInputEnabled( false );

	m_pCurTimeLabel = new Label( this, "CurTimeLael", "" );
	m_pCurTime = new Label( this, "CurTime", "" );
	m_pShotTimeLabel = new Label( this, "ShotTimeLabel", "" );
	m_pShotTime = new Label (this, "ShotTime", "" );
	m_pShotName = new Label( this, "ShotName", "" );

	LoadControlSettings( "resource/BxTimeCode.res" );

	// ActivateBuildMode();

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	m_pCurTime->SetText( "" );
	m_pShotName->SetText( "" );

	g_pMovieMaker->AddDocumentChangedListener( this );
}

CTimeCode::~CTimeCode()
{
	g_pTimeCode = NULL;
}

void CTimeCode::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

void CTimeCode::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}


//-----------------------------------------------------------------------------
// Purpose:	Calculate the frame number and fractional part of the frame for the
//			provided time and frame rate.
// Input:	time - time for which the frame number is to be calculated
//			frameRate - frame rate to be used in calculating the frame number
// Output:	frameFraction - returns fractional part of the time within the 
//				frame on 0 to 99 range.
//			Return - frame number corresponding to the specified time based on 
//				provided frame rate.
//-----------------------------------------------------------------------------
int TimeFrameNumber( DmeTime_t time, DmeFramerate_t frameRate, int &frameFraction )
{
	// Calculate the frame number for the nearest frame, rounding down.
	int frameNumber = time.CurrentFrame( frameRate );
	
	// Calculate the remaining fraction of the time within the frame.
	DmeTime_t frameTime = time.TimeAtCurrentFrame( frameRate );
	DmeTime_t fracTime = time - frameTime;
	frameFraction = ((100 * fracTime.GetTenthsOfMS()) / frameRate.GetTimePerFrame().GetTenthsOfMS()) % 100;

	return frameNumber;
}


//-----------------------------------------------------------------------------
// Purpose: Output the specified time into the provided string in raw frames,
//			timecode with frames, or timecode with milliseconds
// Input  : timeString - pointer to a character string where the formated time
//				string is to be stored.
//          maxChars - maximum number of character which may be stored in the 
//				provided string.
//			time - time to be formatted as a string
//			timeDisplayMode - enum indicating style of time formatting to use
//			frameRate - frame rate to be used to determine the frame time for
//				the provided input time.
//			showFraction - flag indicating if frame fractional values should
//				be included in the string.
//-----------------------------------------------------------------------------
void FormatTimeString( char* timeString, size_t maxChars, DmeTime_t time, TimeDisplayMode_t timeDisplayMode, DmeFramerate_t frameRate, bool showFraction, bool bSkipLeadingZeros )
{
	if ( timeDisplayMode == TDM_TOTAL_SECONDS )
	{
		Q_snprintf( timeString, maxChars, "%.3f", time.GetSeconds() );
	}
	else if ( timeDisplayMode == TDM_TOTAL_FRAMES )
	{
		int frameFraction = 0;
		int nFrames = TimeFrameNumber( time, frameRate, frameFraction );
		if ( ( frameFraction != 0 ) && showFraction )
		{
			Q_snprintf( timeString, maxChars, "%i.%02i", nFrames, frameFraction );
		}
		else
		{
			Q_snprintf( timeString, maxChars, "%i", nFrames );
		}
	}
	else
	{
		int tms = time.GetTenthsOfMS();
		int msec = abs( tms / 10 );

		int seconds = msec / 1000;
		msec -= seconds * 1000;

		int minutes = seconds / 60;
		seconds -= minutes * 60;

		int hours = minutes / 60;
		minutes -= hours * 60;

		if ( timeDisplayMode == TDM_TIMECODE_FRAMES )
		{
			int frameFraction = 0;
			int nFrames = TimeFrameNumber( DmeTime_t( tms % 10000 ), frameRate, frameFraction );

			if ( showFraction && (frameFraction != 0) )
			{
				Q_snprintf( timeString, maxChars, "%s%02i:%02i:%02i:%02i.%02i", tms < 0 ? "-" : " ", hours, minutes, seconds, nFrames, frameFraction );
			}
			else
			{
				Q_snprintf( timeString, maxChars, "%s%02i:%02i:%02i:%02i", tms < 0 ? "-" : " ", hours, minutes, seconds, nFrames );
			}
		}
		else
		{
			Q_snprintf( timeString, maxChars, "%s%02i:%02i:%02i.%03i", tms < 0 ? "-" : " ", hours, minutes, seconds, msec );
		}

		if ( bSkipLeadingZeros && hours == 0 )
		{
			int nCharsToSkip = ( minutes == 0 ) ? 6 : 3;
			char *p = timeString + nCharsToSkip + 1; // keep the '-'
			for ( ; *p; ++p )
			{
				p[ -nCharsToSkip ] = *p;
			}
			p[ -nCharsToSkip ] = '\0';
		}
	}
}



//-----------------------------------------------------------------------------
// Purpose: Update the time labels which display the current global time and 
//			shot time. The currently selected time display method is used to 
//			update both of the time displays.
//-----------------------------------------------------------------------------
void CTimeCode::UpdateTimeDisplay()
{
	const int   maxTimeChars = 256;
	const Color defaultTextColor(255, 255, 255, 255);
	const Color warnTextColor(224, 64, 64, 255);
	
	if ( !m_pDoc )
		return;

	CDmeFilmClip *pMovie = m_pDoc->GetCurrentMovie();
	if ( !pMovie )
	{
		m_pCurTime->SetText( "" );
		m_pShotTime->SetText( "" );
		m_pShotName->SetText( "" );
		return;
	}

	TimeDisplayMode_t timeDisplayMode = m_pDoc->GetTimeDisplayMode();

	// Update the display of the global time. The time may be displayed in three different formats: time code, 
	// frames, or time code with frames. For either of the modes that show frames.
	char szGlobalTime[ maxTimeChars ];
	DmeTime_t time = m_pDoc->GetPreviewTime();

	FormatTimeString( szGlobalTime, maxTimeChars, time, timeDisplayMode, m_pDoc->GetFrameRate(), m_pDoc->IsPaused(), false );

	m_pCurTime->SetText( szGlobalTime );


	// If there is a shot at the current time, display the local time within the shot. Like the global time the 
	// shot time is displayed in one of three formats and is displayed in red if not on a frame.
	CDmeFilmClip *pClip = m_pDoc->FindFilmClipAtTime( pMovie, time );
	if ( pClip )
	{
		DmeTime_t localTime = pMovie->ToChildMediaTime( time, false );
		DmeTime_t shotTime = pClip->ToChildMediaTime( localTime );

		char szShotTime[ maxTimeChars ];
		FormatTimeString( szShotTime, maxTimeChars, shotTime, timeDisplayMode, m_pDoc->GetFrameRate(), m_pDoc->IsPaused(), false );

		m_pShotTime->SetText( szShotTime );
		m_pShotName->SetText( pClip->GetName() );
	}
	else
	{
		m_pShotTime->SetText( "" );
		m_pShotName->SetText( "" );
	}
}


void CTimeCode::OnTick()
{
	BaseClass::OnTick();
	
	UpdateTimeDisplay();
}

//------------------------------------------------------------------------------

void CTimeCode::SetCurrentTimeVisible( bool isVisible )
{
	m_pCurTimeLabel->SetVisible( isVisible );
	m_pCurTime->SetVisible( isVisible );
}

void CTimeCode::SetShotTimeVisible( bool isVisible )
{
	m_pShotTimeLabel->SetVisible( isVisible );
	m_pShotTime->SetVisible( isVisible );
}

void CTimeCode::SetShotNameVisible( bool isVisible )
{
	m_pShotName->SetVisible( isVisible );
}
