//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "FilmStripPanel.h"
#include "tier1/KeyValues.h"
#include "MovieMaker.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmeclip.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui/ISystem.h"
#include "vgui/Cursor.h"
#include "vgui/ivgui.h"
#include "vgui_controls/TextImage.h"
#include "MovieDoc.h"
#include "ClipEditorBasePage.h"
#include "ClipEditorTimelinePage.h"

#include "ifm_edgethumb.h"
#include "ifm_mouseoperations.h"

#include "movieobjects/dmeclip.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define FILMSTRIP_MAXTHROWTIME 1.0f


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CFilmStripPanel::CFilmStripPanel( vgui::Panel *parent, IUpdateClip *update, CClipEditorBasePage *page, CClipTimeline *pTimeline, CDmeTrackGroup *pTrackGroup ) :
	BaseClass( parent, "FilmStripPanel" ),
	m_pBasePage( page ),
	m_pTimeline( pTimeline ),
	m_bSimpleBackground( !pTrackGroup->IsFilmTrackGroup() ),
	m_hTrackGroup( pTrackGroup ),
	m_pDoc( page->GetDocument() ),
	m_bThrowing( false ),
	m_bVerticalDrag( false ),
	m_nAutoVerticalDrag( 0 ),
	m_flHistoryWindow( 0.1f ),
	m_nStartMouseX( -1 ),
	m_nStartMouseY( -1 ),
	m_startDocTime( 0.0f ),
	m_flStartThrowTime( 0.0f ),
	m_pSeqClipRoll( 0 ),
	m_pSequenceInThumb( 0 ),
	m_pSequenceOutThumb( 0 ),
	m_nMovieStartX( 0 ),
	m_nMovieEndX( 0 ),
	m_SequenceNameFont( 0 ),
	m_nXGap( 12 ),
	m_pSequenceName( 0 )
{
	SetZPos( -1 );

	SetPaintEnabled( false );

	bool bIsFilmGroup = pTrackGroup->IsFilmTrackGroup();
	if ( bIsFilmGroup )
	{
		m_pSequenceName = new TextImage( "" );
	}

	m_pTimelinePage = dynamic_cast< CClipEditorTimelinePage * >( page );
	if ( m_pTimelinePage && update )
	{
		bool bIsRootSequence = m_pDoc && m_pDoc->GetCurrentMovie() == pTrackGroup->GetOwnerClip();
		if ( bIsRootSequence )
		{
			m_pSequenceInThumb = new CSequenceInThumb( this, m_pTimelinePage, update, "SequenceInThumb", 
				NULL, bIsFilmGroup ? DMECLIP_FILM : DMECLIP_UNKNOWN );
			m_pSequenceInThumb->SetZPos( 1 );
			m_pSequenceOutThumb = new CSequenceOutThumb( this, m_pTimelinePage, update, "SequenceOutThumb", 
				NULL, bIsFilmGroup ? DMECLIP_FILM : DMECLIP_UNKNOWN );
			m_pSequenceOutThumb->SetZPos( 1 );
		}
		
		m_pSeqClipRoll = new CEdgeOperation( CEdgeOperation::CLIP_ROLL, "Clip Roll", m_pTimelinePage, update, pTrackGroup );

        GetDragMgr().AddOperation( m_pSeqClipRoll, MOUSE_LEFT, MODIFIER_SHIFT | MODIFIER_CONTROL, surface()->CreateCursorFromFile( "resource/ifm_cliproll.cur" ) );

		SetPostChildPaintEnabled( true );
	}
}

CFilmStripPanel::~CFilmStripPanel()
{
	GetDragMgr().RemoveAllOperations();
	delete m_pSeqClipRoll;
}

void CFilmStripPanel::PostChildPaint()
{
	BaseClass::PostChildPaint();

	if ( m_pTimelinePage )
	{
		m_pTimelinePage->PaintMediaPreview( m_hTrackGroup.Get() );
	}
}

void CFilmStripPanel::SetSequenceClip( CDmeClip *clip )
{
	m_hSequenceClip = clip;
	if ( m_pSeqClipRoll )
	{
		m_pSeqClipRoll->SetClip( clip );
	}
	if ( m_pSequenceInThumb )
	{
		m_pSequenceInThumb->SetClip( clip );
		m_pSequenceInThumb->GetDragMgr().SetEnabled( clip == m_pDoc->GetCurrentMovie() );
	}
	if ( m_pSequenceOutThumb )
	{
		m_pSequenceOutThumb->SetClip( clip );
		m_pSequenceOutThumb->GetDragMgr().SetEnabled( clip == m_pDoc->GetCurrentMovie() );
	}
	if ( m_pSequenceName )
	{
		if ( clip )
		{
			char label[ 128 ];
			Q_snprintf( label, sizeof( label ), "%s", clip->GetName() );
            m_pSequenceName->SetText( label );
		}
		else
		{
			m_pSequenceName->SetText( "" );
		}
	}

	GetDragMgr().SetEnabled( clip == m_pDoc->GetCurrentMovie() );
}

CDmeClip* CFilmStripPanel::GetSequenceClip()
{
	return m_hSequenceClip;
}


void CFilmStripPanel::AddMouseSample( float t, int x )
{
	ThrowHistory_t entry;
	entry.mx = x;
	entry.t = t;

	m_History.AddToTail( entry );

	float discardTime = t - m_flHistoryWindow;
	while ( m_History[ 0 ].t < discardTime )
	{
		m_History.Remove( 0 );
	}
}

void CFilmStripPanel::FinishVerticalDrag( bool bReleaseCapture )
{
	m_bVerticalDrag = false;
	m_nStartMouseY = -1;
	SetCursor( m_hCursor );
	if ( bReleaseCapture )
	{
		input()->SetMouseCapture( 0 );
	}
	if ( m_nAutoVerticalDrag != 0 ) 
	{
		ivgui()->RemoveTickSignal( GetVPanel() );
		m_nAutoVerticalDrag = 0;
	}
}

void CFilmStripPanel::FinishThrow( bool bReleaseCapture )
{
	m_History.RemoveAll();
	m_bThrowing = false;
	m_nStartMouseX = -1;
	m_startDocTime = DmeTime_t( 0 );
	SetCursor( m_hCursor );
	if ( bReleaseCapture )
	{
		input()->SetMouseCapture( 0 );
	}
}

void CFilmStripPanel::OnMouseCaptureLost()
{
	m_pDoc->SetScrubbing( false );
	FinishThrow( false );
	FinishVerticalDrag( false );
}

void CFilmStripPanel::OnMouseDoublePressed( vgui::MouseCode code )
{
	BaseClass::OnMouseDoublePressed( code );

	if ( m_bVerticalDrag )
	{
		FinishVerticalDrag();
	}

	if ( m_bThrowing )
	{
		FinishThrow();
	}

	if ( code == MOUSE_LEFT )
	{
		CallParentFunction( new KeyValues("MouseDoublePressed", "code", code) );
	}
}

void CFilmStripPanel::GetMoviePixelRange( int *pStartX, int *pEndX )
{
	*pStartX = m_nMovieStartX;
	*pEndX = m_nMovieEndX;
}

void CFilmStripPanel::OnMousePressed( vgui::MouseCode code )
{
	BaseClass::OnMousePressed( code );
	if ( GetDragMgr().IsDragging() )
		return;

	if ( m_bThrowing || m_bVerticalDrag )
	{
		// Make sure we can maintain mousecapture!!!
		input()->SetMouseCaptureEx( GetVPanel(), code );
		return;
	}

	if ( code == MOUSE_RIGHT )
	{
		PostMessage( GetParent()->GetVPanel(), new KeyValues( "OpenTrackContextMenu" ) );
		return;
	}

	if ( code != MOUSE_LEFT )
		return;

	int x, y;
	input()->GetCursorPos( x, y );

	if ( input()->IsKeyDown( KEY_W ) )
	{
		int lx = x, ly = y;
		m_pBasePage->ScreenToLocal( lx, ly );
		DmeTime_t globalTime = m_pBasePage->GetTimeForPixel( lx );
		DmeTime_t time = m_pDoc->ToCurrentMediaTime( globalTime, false );

		m_pDoc->ClearSelection( SELECT_MOVIE );
		CUtlVector< CDmeClip * > clips;

		bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
		if ( bShiftDown )
		{
			int mx = x, my = y;
			m_pTimeline->ScreenToLocal( mx, my );
			CDmeTrack *pTrack = m_pTimeline->GetTrack( my );
			if ( pTrack )
			{
				pTrack->FindClipsWithinTime( time, DMETIME_MAXTIME, DMESKIP_INVISIBLE, clips );
			}
		}
		else
		{
			m_hTrackGroup->FindClipsWithinTime( DMECLIP_UNKNOWN, time, DMETIME_MAXTIME, DMESKIP_INVISIBLE, clips );
		}
		m_pDoc->AddClipsToSelection( SELECT_MOVIE, true, clips );
	}

	if ( input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL ) )
	{
		m_bVerticalDrag = true;
		m_nStartMouseY = y;
		SetCursor( m_hThrowCursor );
		input()->SetMouseCaptureEx( GetVPanel(), code );
		return;
	}

	if ( !m_pDoc->IsPaused() )
	{
		m_pDoc->Pause();
	}

	m_History.RemoveAll();
	m_bThrowing = true;
	m_flStartThrowTime = vgui::system()->GetCurrentTime();

	input()->SetMouseCaptureEx( GetVPanel(), code );

	m_nStartMouseX = x;
	m_startDocTime = m_pDoc ? m_pDoc->GetTime() : DmeTime_t( 0 );

	OnCursorMoved( x, y );

	SetCursor( m_hThrowCursor );
	m_pDoc->SetScrubbing( true );
}

// returns velocity in units of ifm time per real time
float CFilmStripPanel::ComputeThrowVelocity()
{
	if ( m_History.Count() < 2 )
		return 0.0f;

	ThrowHistory_t& first = m_History[ 0 ];
	ThrowHistory_t& last = m_History[ m_History.Count() - 1 ];

	float dt = last.t - first.t;
	if ( dt <= 0.0f )
		return 0.0f;

	int dx = last.mx - first.mx;
	float velInPixelsPerRealSecond = dx / dt;

	float tpp = 1.0f / m_pBasePage->GetPixelsPerSecond(); // tpp in units of ifm time per pixel

	return -tpp * velInPixelsPerRealSecond;
}

void CFilmStripPanel::OnMouseReleased( vgui::MouseCode code )
{
	BaseClass::OnMouseReleased( code );

	// Release capture no matter what
	if ( input()->GetMouseCapture() == GetVPanel() )
	{
		input()->SetMouseCapture( 0 );
	}

	if ( m_bVerticalDrag )
	{
		FinishVerticalDrag();
		return;
	}

	if ( !m_bThrowing )
	{
		return;
	}

	m_pDoc->SetScrubbing( false );

	// Add final sample
	int x, y;
	input()->GetCursorPos( x, y );
	OnCursorMoved( x, y );

	// If the user has dragged around the strip for more than FILMSTRIP_MAXTHROWTIME (1 sec) then they probably don't want to start a 
	//  throw on release, but instead just want to stop moving the mouse
	bool canthrow = m_pDoc->IsHeadFixed();

	float throwTime = vgui::system()->GetCurrentTime() - m_flStartThrowTime;
	if ( throwTime >= FILMSTRIP_MAXTHROWTIME )
	{
		canthrow = false;
	}

	if ( canthrow )
	{
		float throwVel = ComputeThrowVelocity();
		if ( m_pDoc  )
		{
			if ( throwVel == 0.0f )
			{
				m_pDoc->Pause();
			}
			else
			{
				m_pDoc->StartThrowWithScale( throwVel );
			}
		}
	}

	//Msg( "throw %f\n", throwVel );

	FinishThrow();
}

void CFilmStripPanel::OnTick()
{
	// Used to deal with auto-vertical drag when the cursor gets above the timeline region
	BaseClass::OnTick();
	PostMessage( GetParent()->GetVPanel(), new KeyValues( "ScrollVertically", "delta", m_nAutoVerticalDrag ) );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFilmStripPanel::OnCursorMovedVerticalDrag( int x, int y )
{
	input()->GetCursorPos( x, y );

	int dy = y - m_nStartMouseY;
	m_nStartMouseY = y;
		
	int px = x, py = y;
	int pw, ph;
	Panel *pParent = GetParent();
	pParent->ScreenToLocal( px, py );
	pParent->GetSize( pw, ph );
	bool bAutoScroll = (( py < 0 ) || ( py > ph ));
	bool bIsAutoScrolling = ( m_nAutoVerticalDrag != 0 );
	if ( bIsAutoScrolling != bAutoScroll )
	{
		if ( bIsAutoScrolling )
		{
			ivgui()->RemoveTickSignal( GetVPanel() );
			m_nAutoVerticalDrag = 0;
		}
		else
		{
			ivgui()->AddTickSignal( GetVPanel(), 50 );
		}
	}  
	if ( bAutoScroll )
	{  
		int nSpeed = ( py < 0 ) ? -py+10 : ph - py - 10;
		nSpeed /= 10;
		m_nAutoVerticalDrag = 3 * nSpeed;
		return;
	}

	if ( dy != 0 )
	{
		PostMessage( GetParent()->GetVPanel(), new KeyValues( "ScrollVertically", "delta", -dy ) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFilmStripPanel::OnCursorMovedThrow( int x, int y )
{
	input()->GetCursorPos( x, y );
	int dx = x - m_nStartMouseX;

	if ( dx != 0 )
	{
		if ( m_pDoc )
		{
			CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
			if ( pCurrentClip )
			{
				DmeTime_t goal = m_startDocTime;
				// Slide the clip time
				if ( IsStoryBoard() )
				{
					int nHeadPosition = m_pBasePage->GetPixelForHead();
					goal += m_pBasePage->GetTimeForPixel( nHeadPosition - dx ) - m_pDoc->GetTime();
				}
				else
				{
					DmeTime_t shiftTime( -dx / m_pBasePage->GetPixelsPerSecond() );
					goal += shiftTime;
				}

				if ( m_pDoc->IsUsingFrameSnapping() )
				{
					goal = m_pDoc->SnapTimeToFrame( goal );
				}

				m_pBasePage->SetHeadTime( goal, true );
			}
		}
	}

	AddMouseSample( system()->GetCurrentTime(), x );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFilmStripPanel::OnCursorMoved( int x, int y )
{
	BaseClass::OnCursorMoved( x, y );

	if ( m_bVerticalDrag )
	{
		OnCursorMovedVerticalDrag( x, y );
		return;
	}

	if ( m_bThrowing )
	{
		OnCursorMovedThrow( x, y );
		return;
	}
}

void CFilmStripPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetFgColor( pScheme->GetColor( "FilmStrip.FgColor", Color( 0, 0, 0, 255 ) ) );

	m_hCursor = surface()->CreateCursorFromFile( "resource/ifm_move.cur", "GAME" );
	m_hThrowCursor = surface()->CreateCursorFromFile( "resource/ifm_grab.cur", "GAME" );
	m_hSelectAfterCursor		= surface()->CreateCursorFromFile( "resource/ifm_select_after.cur" );
	m_hMultiSelectAfterCursor	= surface()->CreateCursorFromFile( "resource/ifm_multiselect_after.cur" );

	m_SequenceNameFont = pScheme->GetFont( "DefaultVerySmall" );
	if ( m_pSequenceName )
	{
		m_pSequenceName->SetFont( m_SequenceNameFont );
	}
	GetDragMgr().SetDefaultCursor( m_hCursor );
}

HCursor CFilmStripPanel::GetCursor()
{
	if ( input()->IsKeyDown( KEY_W ) )
	{
		bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
		return bShiftDown ? m_hSelectAfterCursor : m_hMultiSelectAfterCursor;
	}

	if ( m_bThrowing )
		return m_hThrowCursor;

	return BaseClass::GetCursor();
}

void CFilmStripPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_nMovieStartX = m_nMovieEndX = -1;

	if ( m_pSequenceName )
	{
		m_pSequenceName->SetPos( 4, 10 );
	}

	CMovieDoc *doc = m_pBasePage->GetDocument();
	CDmeClip *pClip = doc ? doc->GetCurrentClip() : NULL;
	if ( pClip )
	{
		DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pClip->GetStartTime(), false );
		DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pClip->GetEndTime(), false );

		if ( m_pTimeline )
		{
			m_nMovieStartX	= m_pTimeline->GetPixelForTime( startTime );
			m_nMovieEndX	= m_pTimeline->GetPixelForTime( endTime );
		}
		else
		{
			m_nMovieStartX	= m_pBasePage->GetPixelForTime( startTime );
			m_nMovieEndX	= m_pBasePage->GetPixelForTime( endTime );
		}
/*
		if ( IsStoryBoard() )
		{
			m_nMovieStartX	= m_pBasePage->GetPixelForTime( startTime, doc->GetTime() );
			m_nMovieEndX	= m_pBasePage->GetPixelForTime( endTime, doc->GetTime() );
		}
		else
		{
			m_nMovieStartX	= nZeroPosition + (int)( startTime * m_pBasePage->GetPixelsPerSecond() + 0.5f ) + windowOffsetPixels;
			m_nMovieEndX	= nZeroPosition + (int)( endTime * m_pBasePage->GetPixelsPerSecond() + 0.5f ) + windowOffsetPixels;
		}
*/
		if ( m_pSequenceName )
		{
			if ( m_nMovieEndX > 4 )
			{
				int xPos = ( m_nMovieStartX < 4 ) ? 4 : m_nMovieStartX + 4;
				m_pSequenceName->SetPos( xPos, 10 );
			}
			else
			{
				m_pSequenceName->SetPos( m_nMovieStartX + 4, 10 );
			}

			int fontTall = surface()->GetFontTall( m_SequenceNameFont );
			m_pSequenceName->SetSize( 200, fontTall + 2 );
		}
	}

	if ( m_pSequenceInThumb && m_pSequenceOutThumb )
	{
		int w, h;
		GetSize( w, h );
		int stripWidth = 10;

		bool bIsVisible = ( m_nMovieStartX >= 0 && m_nMovieStartX <= w );
		m_pSequenceInThumb->SetVisible( bIsVisible );
		if ( bIsVisible )
		{
			m_pSequenceInThumb->SetBounds( m_nMovieStartX - stripWidth, 0, stripWidth, h );
		}

		bIsVisible = ( m_nMovieEndX >= 0 && m_nMovieEndX <= w );
		m_pSequenceOutThumb->SetVisible( bIsVisible );
		if ( bIsVisible )
		{
			m_pSequenceOutThumb->SetBounds( m_nMovieEndX, 0, stripWidth, h );
		}
	}
}

void CFilmStripPanel::OnMouseDragFinished()
{
	CAppNotifyScopeGuard guard( "CFilmStripPanel::OnMouseDragFinished", 
		NOTIFY_CHANGE_ATTRIBUTE_VALUE | NOTIFY_SETDIRTYFLAG );
}

bool CFilmStripPanel::IsStoryBoard() const
{
	return m_pBasePage != m_pTimelinePage;
}

void CFilmStripPanel::PaintBackground()
{
	CMovieDoc *doc = m_pBasePage->GetDocument();
	if ( !doc )
		return;

	int w, h;
	GetSize( w, h );
	
	int startx = 4;
	int endx = w - 4;
	
	int boxsize = 4;

	int topy = 4;
	int bottomy = h - 4 - boxsize;

	if ( m_pSequenceName )
	{
		m_pSequenceName->Paint();
	}

	if ( m_bSimpleBackground )
		return;

	surface()->DrawSetColor( GetFgColor() );

	int nOffset = m_pBasePage->GetAbsZeroPosition() % m_nXGap;
	for ( int x = startx + nOffset; x <= endx; x += m_nXGap )
	{
		if ( x + boxsize < m_nMovieStartX )
			continue;
		if ( x + boxsize > m_nMovieEndX )
			continue;
		surface()->DrawFilledRect( x, topy, x + boxsize, topy + boxsize );
		surface()->DrawFilledRect( x, bottomy, x + boxsize, bottomy + boxsize );
	}

	// it's used by the storyboard then we'll manually draw the bookends
	if ( IsStoryBoard() )
	{
		int textures[ 4 ];
		textures[ 0 ] = m_nBgTextureId1;
		textures[ 1 ] = m_nBgTextureId2;
		textures[ 2 ] = m_nBgTextureId3;
		textures[ 3 ] = m_nBgTextureId4;

		CBaseEdgeThumb::DrawSequenceThumb( m_nMovieStartX - 16, 0, 16, h, true, textures, GetBgColor(), false );
		CBaseEdgeThumb::DrawSequenceThumb( m_nMovieEndX, 0, 16, h, false, textures, GetBgColor(), false );
	}
}

void CFilmStripPanel::OnMouseWheeled( int delta )
{
	CallParentFunction( new KeyValues("MouseWheeled", "delta", delta) );
}
