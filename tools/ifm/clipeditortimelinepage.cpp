//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#include "cbase.h"
#include "ClipEditorTimelinePage.h"
#include "MouseDragOperation.h"
#include "vgui/ISurface.h"
#include "vgui/MouseCode.h"
#include "vgui_controls/TextEntry.h"
#include "TrackGroupSplitter.h"
#include "trackgroupvisibilitypanel.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmesound.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmebookmark.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmetimeframe.h"
#include "toolviewportpage.h"
#include "viewportarea.h"
#include "dmegametempent.h"
#include "grapheditorpanel.h"
#include "animsettimelineoverlaypanel.h"
#include "animationseteditor.h"
#include "matsys_controls/Picker.h"
#include "vgui_controls/ScrollBar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

int GetModifiers();

#define MIN_TL_SCALE 0.0002f
#define MAX_TL_SCALE 20000.0f


class CClipEditorTimelinePage;

class CMouseDragOperation_ScaleTime : public CMouseDragOperation
{
	typedef CMouseDragOperation BaseClass;

public:
	CMouseDragOperation_ScaleTime( vgui::Panel *parent, CClipEditorTimelinePage *page ) :
		m_pParent( parent ), m_pPage( page )
	{
	}

	virtual const char *GetName()
	{
		return "Scale Time";
	}
	virtual const char *GetUndoDesc()
	{
		return "Scale Time";
	}

	virtual bool StartDrag( int startx, int starty )
	{
		bool bret = BaseClass::StartDrag( startx, starty );

		m_pPage->ScreenToLocal( startx, starty );

        m_flOriginalScale = m_pPage->GetScale();
		m_nOriginalHeadPos = m_pPage->GetPixelForHead();
		m_nOriginalDelta = max( 1, abs( startx - m_nOriginalHeadPos ) );

		return bret;
	}

	virtual void ContinueDrag( CMouseDragOperation::Params_t& params )
	{
		int currentx = params.currentx;
		int currenty = params.currenty;

		m_pPage->ScreenToLocal( currentx, currenty );

		int currentDelta = max( 1, abs( currentx - m_nOriginalHeadPos ) );
		float flScale = (float)currentDelta / (float)m_nOriginalDelta;

		m_pPage->SetScale( m_flOriginalScale * flScale );
		m_pPage->SetPixelForHead( m_nOriginalHeadPos );
	}

private:
	vgui::Panel				*m_pParent;
	CClipEditorTimelinePage	*m_pPage;
	float					m_flOriginalScale;
	int						m_nOriginalHeadPos;
	int						m_nOriginalDelta;
};


//-----------------------------------------------------------------------------
//
// This panel is the one that makes the cursor look like a magnifying glass
// and allows you to change the time scale of the timeline view
//
//-----------------------------------------------------------------------------
class CTimelineScalerPanel : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CTimelineScalerPanel, CMouseDraggablePanel );
public:
	CTimelineScalerPanel( vgui::Panel *pParent, CClipEditorTimelinePage *pPage );
	~CTimelineScalerPanel();

	virtual void OnMousePressed( MouseCode code );

private:
	CClipEditorTimelinePage *m_pPage;
	CMouseDragOperation_ScaleTime	*m_pScaleTime;
};


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CTimelineScalerPanel::CTimelineScalerPanel( vgui::Panel *pParent, CClipEditorTimelinePage *pPage )
	: BaseClass( pParent, "TimelineScalerPanel" ),
	m_pPage( pPage ),
	m_pScaleTime( new CMouseDragOperation_ScaleTime( pParent, pPage ) )
{
	GetDragMgr().AddOperation( m_pScaleTime, MOUSE_LEFT, 0, surface()->CreateCursorFromFile( "resource/ifm_scaler.cur" ) );
}

CTimelineScalerPanel::~CTimelineScalerPanel()
{
	GetDragMgr().RemoveAllOperations();
	delete m_pScaleTime;
}


//-----------------------------------------------------------------------------
// Causes ctrl-click to jump the head position
//-----------------------------------------------------------------------------
void CTimelineScalerPanel::OnMousePressed( MouseCode code )
{
	bool bShiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	bool bCtrldown = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );
	bool bAltdown = input()->IsKeyDown( KEY_LALT ) ||  input()->IsKeyDown( KEY_RALT );
	if ( bShiftdown || bCtrldown || bAltdown )
	{
		CallParentFunction( new KeyValues( "MousePressed", "code", code ) );
		return;
	}

	BaseClass::OnMousePressed( code );
}


//-----------------------------------------------------------------------------
// CBookmarkDialog
//-----------------------------------------------------------------------------
class CBookmarkDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CBookmarkDialog, vgui::Frame );
public:
	CBookmarkDialog( vgui::Panel *parent, CClipEditorTimelinePage *pTimelinePage, CDmaElementArray< CDmeBookmark > &bookmarks, CDmeBookmark *pBookmark );

private:
	MESSAGE_FUNC( OnPrevBookmark, "PrevBookmark" );
	MESSAGE_FUNC( OnNextBookmark, "NextBookmark" );
	MESSAGE_FUNC( OnEditBookmark, "EditBookmark" );
	MESSAGE_FUNC( CleanupBookmarkDialog, "CancelEditBookmark" );

	void JumpToCurrentBookmarkTime();
	void Update();
	void Apply();
	CClipEditorTimelinePage *m_pTimelinePage;
	CUtlRBTree< DmElementHandle_t > m_bookmarks;
	CDmeHandle< CDmeBookmark > m_currentBookmark;
};

bool BookmarkLessFunc( const DmElementHandle_t &a, const DmElementHandle_t &b )
{
	CDmeBookmark *pa = GetElement< CDmeBookmark >( a );
	CDmeBookmark *pb = GetElement< CDmeBookmark >( b );
	if ( pa && pb )
	{
		DmeTime_t ta = pa->GetTime();
		DmeTime_t tb = pb->GetTime();
		if ( ta != tb )
			return ta < tb;
	}

	return a < b;
}

CBookmarkDialog::CBookmarkDialog( vgui::Panel *parent, CClipEditorTimelinePage *pTimelinePage, CDmaElementArray< CDmeBookmark > &bookmarks, CDmeBookmark *pBookmark )
: BaseClass( parent, "BookmarkDialog" ), m_pTimelinePage( pTimelinePage ), m_bookmarks( 0, bookmarks.Count(), BookmarkLessFunc ), m_currentBookmark( pBookmark )
{
	m_bookmarks.Insert( bookmarks.Base(), bookmarks.Count() );

	SetSmallCaption( true );
	SetVisible( true );
	SetEnabled( true );
	SetTitle( "Edit Bookmark", true );
	SetPaintEnabled( true );
	SetPaintBackgroundEnabled( true );
	SetCloseButtonVisible( false );
	SetDeleteSelfOnClose( true );
	SetMinimumSize( 260, 140 );

	vgui::input()->SetAppModalSurface( GetVPanel() );

	LoadControlSettings( "resource/BxBookmarkDialog.res" );

	Update();

	MoveToFront();
	MoveToCenterOfScreen();
	InvalidateLayout();
	RequestFocus();
	AddActionSignalTarget( this );
	SetKeyBoardInputEnabled( true );
}

void CBookmarkDialog::Update()
{
	TextEntry *pNameText = dynamic_cast< TextEntry* >( FindChildByName( "NameTextEntry" ) );
	TextEntry *pTimeText = dynamic_cast< TextEntry* >( FindChildByName( "TimeTextEntry" ) );
	TextEntry *pNoteText = dynamic_cast< TextEntry* >( FindChildByName( "NoteTextEntry" ) );
	Button *pPrevButton = dynamic_cast< Button* >( FindChildByName( "PrevButton" ) );
	Button *pNextButton = dynamic_cast< Button* >( FindChildByName( "NextButton" ) );

	if ( !m_currentBookmark.Get() )
	{
		pNameText->SetText( "" );
		pNameText->SetEnabled( false );
		pTimeText->SetText( "" );
		pTimeText->SetEnabled( false );
		pNoteText->SetText( "" );
		pNoteText->SetEnabled( false );
		pPrevButton->SetEnabled( false );
		pNextButton->SetEnabled( false );
		return;
	}

	pNameText->SetText( m_currentBookmark->GetName() );

	DmeTime_t time = m_currentBookmark->GetTime();
	char timeStr[ 32 ];
	V_snprintf( timeStr, sizeof( timeStr ), "%.3f", time.GetSeconds() );
	pTimeText->SetText( timeStr );
	pTimeText->SetAllowNumericInputOnly( true );

	pNoteText->SetText( m_currentBookmark->GetNote() );
	pNoteText->SetMultiline( true );
	pNoteText->SetCatchEnterKey( true );
	pNoteText->RequestFocus();
	pNoteText->SelectAllText( true );

	ushort bi = m_bookmarks.Find( m_currentBookmark.GetHandle() );
	pPrevButton->SetEnabled( bi != m_bookmarks.InvalidIndex() && m_bookmarks.PrevInorder( bi ) != m_bookmarks.InvalidIndex() );
	pNextButton->SetEnabled( bi != m_bookmarks.InvalidIndex() && m_bookmarks.NextInorder( bi ) != m_bookmarks.InvalidIndex() );

	pPrevButton->SetTextInset( 0, -5 );
	pNextButton->SetTextInset( 0, -5 );
}

void CBookmarkDialog::Apply()
{
	Assert( m_currentBookmark.Get() );
	if ( !m_currentBookmark.Get() )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Edit Bookmark" );

	vgui::TextEntry *pTimeText = ( TextEntry* )FindChildByName( "TimeTextEntry" );
	char timeStr[ 32 ] = "";
	pTimeText->GetText( timeStr, sizeof( timeStr ) );
	DmeTime_t time( V_atof( timeStr ) );
	m_currentBookmark->SetTime( time );

	vgui::TextEntry *pNoteText = ( TextEntry* )FindChildByName( "NoteTextEntry" );
	char noteStr[ 256 ];
	pNoteText->GetText( noteStr, sizeof( noteStr ) );
	m_currentBookmark->SetNote( noteStr );
}

void CBookmarkDialog::OnEditBookmark()
{
	Apply();
	CleanupBookmarkDialog();
}

void CBookmarkDialog::CleanupBookmarkDialog()
{
	SetVisible( false );

	vgui::input()->ReleaseAppModalSurface();

	DeletePanel();
}

void CBookmarkDialog::OnPrevBookmark()
{
	Apply();

	ushort bi = m_bookmarks.Find( m_currentBookmark.GetHandle() );

	Assert( bi != m_bookmarks.InvalidIndex() );
	if ( bi == m_bookmarks.InvalidIndex() )
		return;

	bi = m_bookmarks.PrevInorder( bi );

	Assert( bi != m_bookmarks.InvalidIndex() );
	if ( bi == m_bookmarks.InvalidIndex() )
		return;

	m_currentBookmark = m_bookmarks[ bi ];

	JumpToCurrentBookmarkTime();

	Update();
}

void CBookmarkDialog::OnNextBookmark()
{
	Apply();

	ushort bi = m_bookmarks.Find( m_currentBookmark.GetHandle() );

	Assert( bi != m_bookmarks.InvalidIndex() );
	if ( bi == m_bookmarks.InvalidIndex() )
		return;

	bi = m_bookmarks.NextInorder( bi );

	Assert( bi != m_bookmarks.InvalidIndex() );
	if ( bi == m_bookmarks.InvalidIndex() )
		return;

	m_currentBookmark = m_bookmarks[ bi ];

	JumpToCurrentBookmarkTime();

	Update();
}

void CBookmarkDialog::JumpToCurrentBookmarkTime()
{
	CDmeFilmClip *pFilmClip = m_pTimelinePage->GetBookmarkFilmClip();
	DmeTime_t time = m_currentBookmark->GetTime();
	DmeTime_t globalTime = m_pTimelinePage->FromBookmarkLocalTime( time, pFilmClip );
	CMovieDoc *pDoc = m_pTimelinePage->GetDocument();
	pDoc->JumpToTime( globalTime );
}

class CTimelineClientArea : public Panel
{
	DECLARE_CLASS_SIMPLE( CTimelineClientArea, Panel );

public:
   CTimelineClientArea( Panel *pParent );

   void SetSplitter( CTrackGroupSplitter *pSplitter );

protected:

	virtual void PaintBackground();
	virtual void OnMousePressed( MouseCode code );

private:

	CTrackGroupSplitter *m_pSplitter;
};

CTimelineClientArea::CTimelineClientArea( Panel *pParent ) :
	BaseClass( pParent, "TimeLineClientArea" ), m_pSplitter( NULL )
{
	SetPaintBackgroundEnabled( true );
	SetPaintEnabled( false );
	SetPaintBorderEnabled( false );
}

void CTimelineClientArea::SetSplitter( CTrackGroupSplitter *pSplitter )
{
	m_pSplitter = pSplitter;
}

void CTimelineClientArea::PaintBackground()
{
	if ( !m_pSplitter )
		return;

	if ( m_pSplitter->IsTrackGroupExpanded() )
		return;

	int w, h;
	GetSize( w, h );

	int sb[ 4 ];
	m_pSplitter->GetBounds( sb[ 0 ], sb[ 1 ], sb[ 2 ], sb[ 3 ] );

	int nFinalY = sb[ 1 ] + sb[ 3 ];

	if ( nFinalY >= h )
		return;

	Color clr = m_pSplitter->GetSplitterColor();
	clr[ 0 ] /= 2;
	clr[ 1 ] /= 2;
	clr[ 2 ] /= 2;

	surface()->DrawSetColor( m_pSplitter->GetSplitterColor() );
	vgui::surface()->DrawFilledRect( 0, nFinalY, w, h );
}

void CTimelineClientArea::OnMousePressed( MouseCode code )
{
	if ( code == MOUSE_RIGHT )
	{
		KeyValues *kv = new KeyValues( "OpenEmptyTrackContextMenu" );
		PostMessage( GetParent(), kv );
		return;
	}
	BaseClass::OnMousePressed( code );
}

//-----------------------------------------------------------------------------
//
// CClipEditorTimelinePage begins here
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CClipEditorTimelinePage::CClipEditorTimelinePage( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_Font( 0 ),
	m_flScale( 1.0f ),
	m_pSplitter( 0 ),
	m_pActiveToolPanel( NULL ),
	m_TimeLinePages( 0, 0 ),
	m_selectedBookmarks( DMELEMENT_HANDLE_INVALID ),
	m_bookmarkDragStartTime( DMETIME_INVALID ),
	m_bookmarkDragOffset( DMETIME_INVALID ),
	m_bookmarkDragDeltaTime( DMETIME_INVALID ),
	m_bBookmarksAttachedToData( true ),
	m_bAutoFalloffToBookmarks( true ),
	m_bInPreviewMode( false ),
	m_soundsToStart( SoundClipTrackInfo_t::StartTimeLessFunc ),
	m_soundsToStop( SoundClipTrackInfo_t::EndTimeLessFunc )
{
	m_SavedTimeSelection[ TS_LEFT_FALLOFF ]  = DMETIME_INVALID;
	m_SavedTimeSelection[ TS_LEFT_HOLD ]	 = DMETIME_INVALID;
	m_SavedTimeSelection[ TS_RIGHT_HOLD ]	 = DMETIME_INVALID;
	m_SavedTimeSelection[ TS_RIGHT_FALLOFF ] = DMETIME_INVALID;

	m_pClientArea = new CTimelineClientArea( this );

	m_pScrollBar = new ScrollBar( this, "TimeLineScrollbar", true );
	m_pScrollBar->SetZPos( 1 );

	m_pScaler[0] = new CTimelineScalerPanel( this, this );
	m_pScaler[1] = new CTimelineScalerPanel( this, this );
	m_pScaler[0]->SetZPos( -1 );
	m_pScaler[1]->SetZPos( -1 );

	m_pSplitter = new CTrackGroupSplitter( m_pClientArea, this, "TrackGroupSplitter" );
	m_pSplitter->SetSplitterColor( Color(32, 32, 32, 255) );
	m_pSplitter->EnableBorders( false );

	( ( CTimelineClientArea * )m_pClientArea)->SetSplitter( m_pSplitter );

	m_pAnimSetOverlay = new CAnimSetTimelineOverlayPanel( this, "AnimSetOverlay", this );
	m_pAnimSetOverlay->SetVisible( false );
	m_pAnimSetOverlay->SetZPos( 1 );

	m_pGraphEditorPanel = new CGraphEditorPanel( this, "GraphEditor", this );
	m_pGraphEditorPanel->SetVisible( false );
	m_pGraphEditorPanel->SetZPos( 1 );


	SetNonlinear( false );

	OnNewClip();

	LoadControlSettings( "resource\\BxClipEditorTimelinePage.res" );
	SetPostChildPaintEnabled( true );
}

CClipEditorTimelinePage::~CClipEditorTimelinePage()
{
	CleanupTimelinePages();
	m_pScaler[0]->MarkForDeletion();
	m_pScaler[1]->MarkForDeletion();
	m_pSplitter->MarkForDeletion();
	m_pAnimSetOverlay->MarkForDeletion();
	m_pGraphEditorPanel->MarkForDeletion();
}


//-----------------------------------------------------------------------------
// Cleans up the timeline pages
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::CleanupTimelinePages()
{
	m_pSplitter->RemoveAllTimelines();
	int i;
	for ( i = m_TimeLinePages.FirstInorder(); i != m_TimeLinePages.InvalidIndex(); i = m_TimeLinePages.NextInorder( i ) )
	{
		PHandle h = m_TimeLinePages[ i ];
		CClipTimeline *page = static_cast< CClipTimeline* >( h.Get() );
		Assert( page );
		page->MarkForDeletion();
	}
	m_TimeLinePages.RemoveAll();
}


//-----------------------------------------------------------------------------
// Called when a new clip is made active
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnNewClip()
{
	UpdateTimeLinePages( );
}


//-----------------------------------------------------------------------------
// Gets the timelines
//-----------------------------------------------------------------------------
int CClipEditorTimelinePage::GetTimelines( int nMaxCount, CClipTimeline **ppClipTimeline )
{
	int nCount = 0;
	for ( int i = m_TimeLinePages.FirstInorder() ; i != m_TimeLinePages.InvalidIndex(); i = m_TimeLinePages.NextInorder( i ) )
	{
		CClipTimeline *pTimeLine = static_cast< CClipTimeline* >( m_TimeLinePages[ i ].Get() );
		if ( pTimeLine->GetParent() == NULL )
			continue;

		if ( nCount < nMaxCount )
		{
			ppClipTimeline[nCount] = pTimeLine;
		}
		++nCount;
	}
	return nCount;
}


void CClipEditorTimelinePage::UpdateTimeLinePages( CUtlVector<CClipTimeline*> *pUpdatedTimelines )
{
	// Create new timeline pages, retire old ones
	CDmeClip *pCurrentClip = m_pDoc ? m_pDoc->GetCurrentClip() : NULL;

	PHandle h;
	CClipTimeline *pTimeLine = NULL;
	
	// Free those timeline pages that used to be there, but no longer exist
	int i, next;
	for ( i = m_TimeLinePages.FirstInorder() ; i != m_TimeLinePages.InvalidIndex(); i = next )
	{
		next = m_TimeLinePages.NextInorder( i );
		CDmeTrackGroup *pTrackGroup = m_TimeLinePages.Key( i ).Get();
		if ( ( !pCurrentClip ) || ( ( pCurrentClip->GetTrackGroupIndex( pTrackGroup ) < 0 ) && ( pTrackGroup != pCurrentClip->GetFilmTrackGroup() ) ) )
		{
			pTimeLine = static_cast< CClipTimeline* >( m_TimeLinePages[ i ].Get() );
			Assert( pTimeLine );
			m_pSplitter->RemoveTimeline( pTimeLine );
			pTimeLine->MarkForDeletion();
			m_TimeLinePages.RemoveAt(i);
		}
	}

	if ( !m_pDoc )
		return;

	// Create those timeline pages that weren't there before, but are there now
	CDmeTrackGroup *pTrackGroup = pCurrentClip ? pCurrentClip->GetFilmTrackGroup() : NULL;
	int gc = pCurrentClip ? pCurrentClip->GetTrackGroupCount() : 0 ;
	int nTimelineCount = 0;
	CClipTimeline **ppClipTimeline = (CClipTimeline**)_alloca( (gc+1) * sizeof(CClipTimeline*) );
	if ( pTrackGroup )
	{
		int nIndex = m_TimeLinePages.Find( pTrackGroup->GetHandle() );
		if ( nIndex == m_TimeLinePages.InvalidIndex() )
		{
			pTimeLine = new CClipTimeline( (Panel *)NULL, this, pTrackGroup );
			h = pTimeLine;
			m_TimeLinePages.Insert( pTrackGroup->GetHandle(), h );
		}
		else
		{
			pTimeLine = static_cast< CClipTimeline * >( m_TimeLinePages[nIndex].Get() );
		}
		ppClipTimeline[nTimelineCount++] = pTimeLine;
	}

	for ( int i = 0; i < gc; ++i )
	{
		pTrackGroup = pCurrentClip->GetTrackGroup( i );
		if ( pTrackGroup )
		{
			int nIndex = m_TimeLinePages.Find( pTrackGroup->GetHandle() );
			if ( nIndex == m_TimeLinePages.InvalidIndex() )
			{
				pTimeLine = new CClipTimeline( (Panel *)NULL, this, pTrackGroup );
				h = pTimeLine;
				m_TimeLinePages.Insert( pTrackGroup->GetHandle(), h );
			}
			else
			{
				pTimeLine = static_cast< CClipTimeline * >( m_TimeLinePages[nIndex].Get() );
			}
			ppClipTimeline[nTimelineCount++] = pTimeLine;
		}
	}

	// Deal with visibility + correct ordering (undo a track swap command could have wrong order)
	m_pSplitter->SortTimelines();
	for ( int i = 0; i < nTimelineCount; ++i )
	{
		CClipTimeline *pClipTimeline = ppClipTimeline[ i ];
		CDmeTrackGroup *pTrackGroup = pClipTimeline->GetTrackGroup();
		bool bIsTrackGroupVisible = pTrackGroup->IsVisible();
		bool bIsTimelineVisible = pClipTimeline->GetParent() != NULL;
		if ( bIsTrackGroupVisible == bIsTimelineVisible )
			continue;

		if ( bIsTrackGroupVisible )
		{
			m_pSplitter->AddTimeline( pClipTimeline );
			pClipTimeline->RebuildClipPanels();
			if ( pUpdatedTimelines )
			{
				pUpdatedTimelines->AddToTail( pClipTimeline );
			}
		}
		else
		{
			m_pSplitter->RemoveTimeline( pClipTimeline );
		}
	}

	ClearBookmarkSelection();

	InvalidateLayout();
	m_pAnimSetOverlay->InvalidateLayout();
	m_pGraphEditorPanel->InvalidateLayout();
}


//-----------------------------------------------------------------------------
// Zoom amount
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::SetScale( float scale )
{
	scale = clamp( scale, MIN_TL_SCALE, MAX_TL_SCALE );
	if ( m_flScale != scale )
	{
		m_flScale = scale;
		InvalidateLayout();
		m_pAnimSetOverlay->InvalidateLayout();
		m_pGraphEditorPanel->InvalidateLayout();
	}
}

float CClipEditorTimelinePage::GetScale() const
{
	return m_flScale;
}


void CClipEditorTimelinePage::ScaleAboutHead( float flScaleFactor )
{
	int nHeadPixel = GetPixelForHead();
	float scale = clamp( flScaleFactor * GetScale(), 0.01f, MAX_TL_SCALE );
	SetScale( scale );
	SetPixelForHead( nHeadPixel );
}

DmeTime_t CClipEditorTimelinePage::GetTimeForPixel( int pixel ) const
{
	int ofsx = pixel - m_nTimeZeroPosition;

	return DmeTime_t( ofsx / TIMELINE_PIXELS_PER_SECOND );
}

int CClipEditorTimelinePage::GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle /* = ROUND_NEAREST */ ) const
{
	if ( t == DmeTime_t::MinTime() )
	{
		return 0;
	}

	if ( t == DmeTime_t::MaxTime() )
	{
		int width = const_cast<CClipEditorTimelinePage*>( this )->GetWide();
		return width;
	}

	float flPixelOffset = t.GetSeconds() * TIMELINE_PIXELS_PER_SECOND;
	int nPixelOffset = RoundFloatToInt( flPixelOffset, roundStyle );
	return nPixelOffset + m_nTimeZeroPosition;
}

void CClipEditorTimelinePage::SetPixelForTime( int pixel, DmeTime_t t )
{
	int pft = GetPixelForTime( t, ROUND_NEAREST );
	m_nTimeZeroPosition += pixel - pft;
	InvalidateLayout();
	m_pAnimSetOverlay->InvalidateLayout();
	m_pGraphEditorPanel->InvalidateLayout();
}


//-----------------------------------------------------------------------------
// Adjust the scale and offset of the timeline so the the specified time range
// is displayed.
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::SetTimeRange( DmeTime_t minTime, DmeTime_t maxTime )
{
	if ( !m_pDoc )
		return;

	if ( maxTime == m_pDoc->GetTime() )
	{
		maxTime += DmeTime_t( 50 );
	}

	DmeTime_t totalTime = maxTime - minTime;
	if ( totalTime <= DmeTime_t( 0 ) )
	{
		minTime.SetSeconds( 0.0f );
		maxTime.SetSeconds( 10.0f );
		totalTime.SetSeconds( 10.0f );
	}

	DmeTime_t jumpTime = m_pDoc->GetTime();
	if ( jumpTime < minTime || jumpTime > maxTime )
	{
		jumpTime = m_pDoc->SnapTimeToFrame( ( minTime + maxTime ) / 2.0f );
		SetHeadTime( jumpTime );
	}


	int nAvailPixels = GetTimeDisplayWidth();
	float flPixelsPerSecond = (float)nAvailPixels / totalTime.GetSeconds();
	float flDesiredScale = flPixelsPerSecond / 20.0f;
	SetScale( flDesiredScale );
	SetPixelForTime( HEAD_POSITION_INSET, minTime );
}


//-----------------------------------------------------------------------------
// Get the width of the area that will be used for displaying the actual 
// contents if the timeline.
//-----------------------------------------------------------------------------
int CClipEditorTimelinePage::GetTimeDisplayWidth()
{
	int w, h;
	GetSize( w, h );
	return  ( w - 2 * HEAD_POSITION_INSET );
}


//-----------------------------------------------------------------------------
// Purpose: Determine if the specified pixel is within the left or right time
// selection edge used to perform infinite time selection to the left or right.
//-----------------------------------------------------------------------------
TimeSelectionEdge_t	CClipEditorTimelinePage::GetEdgeForPixel( int pixel ) const
{
	const int edgeWidth = 20;

	int witdh = const_cast<CClipEditorTimelinePage*>( this )->GetWide();
	int rightEdge = max( witdh - edgeWidth, edgeWidth );

	if ( pixel < edgeWidth )
	{
		return TIME_SELECTION_EDGE_LEFT;
	}
	else if ( pixel > rightEdge )
	{
		return TIME_SELECTION_EDGE_RIGHT;
	}

	return TIME_SELECTION_EDGE_NONE;
}


void CClipEditorTimelinePage::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	GetSize( w, h );

	m_pAnimSetOverlay->SetBounds( 0, 0, w, h );
	m_pGraphEditorPanel->SetBounds( 0, 0, w, h  );

	m_pScaler[0]->SetBounds( 0, 0, w, TIMELINE_SCALER_HEIGHT );
	m_pScaler[1]->SetBounds( 0, h - TIMELINE_SCALER_HEIGHT, w, TIMELINE_SCALER_HEIGHT );

	
	int nGraphX = TIMELINE_BORDER;
	int nGraphY = TIMELINE_BORDER + TIMELINE_TICK_TRACK_HEIGHT;
	int nGraphW = w - ( 2 * nGraphX );
	int nGraphH = h - ( 2 * nGraphY );
	m_pGraphEditorPanel->SetGraphDisplayArea( nGraphX, nGraphY, nGraphW, nGraphH );
	

	int x = TIMELINE_INNER_BORDER + TIMELINE_BORDER;
	int y = TIMELINE_INNER_BORDER + TIMELINE_BORDER + TIMELINE_TICK_TRACK_HEIGHT;
	w -= 2 * x;
	h -= 2 * y;

	m_pClientArea->SetBounds( x, y, w, h );
	m_pScrollBar->SetBounds( x + ( w - m_pScrollBar->GetWide() ), y, m_pScrollBar->GetWide(), h );

	m_pAnimSetOverlay->SetCurveDisplayBounds( x, y, w, h );

	for ( int i = m_TimeLinePages.FirstInorder(); i != m_TimeLinePages.InvalidIndex(); i = m_TimeLinePages.NextInorder( i ) )
	{
		PHandle h = m_TimeLinePages[ i ];
		CClipTimeline *pTimeLine = static_cast< CClipTimeline* >( h.Get() );
		if ( pTimeLine->GetParent() )
		{
			pTimeLine->PerformLayout();
		}
	}

	m_pSplitter->SetSize( m_pClientArea->GetWide(), m_pSplitter->ComputeRequiredSize( h - 3 ) );
	m_pSplitter->PerformLayout();

	m_pScrollBar->SetRangeWindow( m_pClientArea->GetTall() );
	m_pScrollBar->SetRange( 0, m_pSplitter->GetTall() );
	if ( !m_pSplitter->IsPreviewingDrag() )
	{
		int nPadding = 0;
		int yPos = m_pScrollBar->GetValue();
		if ( yPos == 0 )
		{
			nPadding = m_pClientArea->GetTall();
		}

		m_pScrollBar->SetVisible( m_pSplitter->GetTall() - nPadding > m_pClientArea->GetTall() );
	}

	OnScrollBarSliderMoved();
}

void CClipEditorTimelinePage::OnScrollBarSliderMoved()
{
	int yPos = m_pScrollBar->GetValue();
	m_pSplitter->SetPos( 0, -yPos );
}

void CClipEditorTimelinePage::OnScrollBarSliderReleased()
{
	int yPos = m_pScrollBar->GetValue();
	if ( yPos == 0 )
	{
		// Special case, if scrollbar is at top and we can fit the splitter 
		//  workspace (minus the viewport padding pixels (h) ) then hide the scrollbar
		if ( ( m_pSplitter->GetTall() - m_pClientArea->GetTall() ) <= m_pClientArea->GetTall() )
		{
			m_pScrollBar->SetVisible( false );
		}
	}
}

void CClipEditorTimelinePage::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_Font = pScheme->GetFont( "DefaultVerySmall" );

	m_tickColorMajor = pScheme->GetColor( "IFM.TimeLineTickMajor", Color( 255, 255, 200, 127 ) );
	m_tickColorMinor = pScheme->GetColor( "IFM.TimeLineTickMinor", Color( 200, 200, 63, 127 ) );
	m_tickLabelColor = pScheme->GetColor( "IFM.TimeLineTickLabelColor", Color( 255, 255, 255, 127 ) );
	m_PreviewTimeColor = pScheme->GetColor( "IFM.TimeLinePreviewColor", Color( 0, 200, 0, 127 ) );
	m_PreviewTimeModifyColor = pScheme->GetColor( "IFM.TimeLinePreviewModifyColor", Color( 255, 153, 0, 127 ) );
}

//-----------------------------------------------------------------------------
// Show, hide the animation set overlay
//-----------------------------------------------------------------------------
bool CClipEditorTimelinePage::IsAnimationSetOverlayVisible() const
{
	return m_pAnimSetOverlay->IsVisible();
}


void CClipEditorTimelinePage::SetRecordingState( RecordingState_t recordingState )
{
	Panel *pScalerParent = NULL;

	
	// If switching into the graph editor store the current time selection
	if ( ( recordingState == AS_CURVEEDIT ) && ( m_pActiveToolPanel != m_pGraphEditorPanel ) )
	{		
		GetTimeSelectionTimes( DMETIME_ZERO, m_SavedTimeSelection );
	}

	// If switching out of the graph editor restore the old time selection
	if ( ( recordingState != AS_CURVEEDIT ) && ( m_pActiveToolPanel == m_pGraphEditorPanel ) )
	{
		if ( m_SavedTimeSelection[ 0 ] != DMETIME_INVALID )
		{
			SetTimeSelectionTimes( DMETIME_ZERO, m_SavedTimeSelection );
		}
	}


	// Choose the active tool panel based on the recording mode
	if ( recordingState == AS_RECORD )
	{
		m_pActiveToolPanel = m_pAnimSetOverlay;
		m_pGraphEditorPanel->SetVisible( false );
		m_pAnimSetOverlay->SetVisible( true );
		m_pAnimSetOverlay->OnControlSelectionChanged();
		pScalerParent = m_pAnimSetOverlay->GetHeadParentPanel();
	}
	else if ( recordingState == AS_CURVEEDIT )
	{
		m_pActiveToolPanel = m_pGraphEditorPanel;
		m_pGraphEditorPanel->SetVisible( true );
		m_pAnimSetOverlay->SetVisible( false );
		m_pGraphEditorPanel->OnControlSelectionChanged();
		pScalerParent = m_pGraphEditorPanel;
	}
	else
	{
		m_pActiveToolPanel = NULL;
		m_pGraphEditorPanel->SetVisible( false );
		m_pAnimSetOverlay->SetVisible( false );
		pScalerParent = this;
	}

	// This re-parenting is necessary to get key events routed correctly
	//Panel *pParent =  ( m_pActiveToolPanel != NULL )? static_cast<Panel*>( m_pActiveToolPanel ) : static_cast<Panel*>( this ); 
	m_pScaler[0]->SetParent( pScalerParent );
	m_pScaler[1]->SetParent( pScalerParent );
	ReparentHeadPanel( pScalerParent );

	m_selectedBookmarks.ClearSelection();
	
	UpdateTimeSelection();
}



void CClipEditorTimelinePage::PostMessageToActiveTool( KeyValues *pKeyValues, float flDelay )
{
	if ( m_pActiveToolPanel )
	{
		Panel::PostMessage( m_pActiveToolPanel->GetVPanel(), pKeyValues, flDelay );
	}
}

void CClipEditorTimelinePage::PassMouseWheelToActiveTool( float delta )
{
	if ( m_pActiveToolPanel )
	{
		m_pActiveToolPanel->OnMouseWheeled( delta );
	}
}

void CClipEditorTimelinePage::SetCurveType( int curve, bool bForceBilateral )
{
	if ( m_pAnimSetOverlay )
	{
		m_pAnimSetOverlay->OnCurve( curve, bForceBilateral );
	}
}


void CClipEditorTimelinePage::GetTimeSelectionTimes( DmeTime_t curtime, DmeTime_t t[ TS_TIME_COUNT ] )
{
	CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
	if ( pTimeSelection )
	{
		pTimeSelection->GetTimeSelectionTimes( curtime, t );
	}
}


void CClipEditorTimelinePage::SetTimeSelectionTimes( DmeTime_t curtime, DmeTime_t newTimes[ TS_TIME_COUNT ] )
{
	// Finish any current modification layer before modifying the time selection.
	if ( g_pChannelRecordingMgr )
	{
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->FinishModificationLayer();
	}

	{
		
		CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();

		DmeTime_t currentTimes[ TS_TIME_COUNT ];
		pTimeSelection->GetTimeSelectionTimes( curtime, currentTimes );

		bool bTimesDiffer = false;
		for ( int i = 0; i < TS_TIME_COUNT; ++i )
		{
			if ( newTimes[ i ] != currentTimes[ i ] )
			{
				bTimesDiffer = true;
				break;
			}
		}

		if ( bTimesDiffer )
		{
			CUndoScopeGuard sg( "Change Time Selection" );
			if ( pTimeSelection )
			{
				pTimeSelection->SetTimeSelectionTimes( curtime, newTimes );
			}			
		}
	}

	UpdateTimeSelection();
}


void CClipEditorTimelinePage::DrawPreviewTime()
{
	if ( !m_pDoc || !m_pDoc->IsPreviewing() )
		return;

	int x = GetPixelForTime( m_pDoc->GetPreviewTime() );

	Color drawColor = m_PreviewTimeColor;

	if ( g_pChannelRecordingMgr->IsModificationLayerVisible() )
	{	
		DmeTime_t selectionTimes[ TS_TIME_COUNT ];
		GetTimeSelectionTimes( m_pDoc->GetTime(), selectionTimes );

		DmeTime_t previewTime = m_pDoc->GetPreviewTime();
		if ( ( previewTime >= selectionTimes[ 0 ] ) && ( previewTime <= selectionTimes [ 3 ] ) )
		{
			drawColor = m_PreviewTimeModifyColor;
		}
	}

	vgui::surface()->DrawSetColor( drawColor );
	surface()->DrawFilledRect( x - 1, HEAD_POSITION_HEIGHT, x + 2, GetTall() - HEAD_POSITION_HEIGHT );

	int h = GetTall();
	x -= HEAD_POSITION_HALF_WIDTH;

	DrawHeadMarker( x, 0, HEAD_POSITION_WIDTH, HEAD_POSITION_HEIGHT, true, drawColor );
	DrawHeadMarker( x, h - HEAD_POSITION_HEIGHT, HEAD_POSITION_WIDTH, HEAD_POSITION_HEIGHT, false, drawColor );
}

void CClipEditorTimelinePage::DrawFrame( int nOx1, int nOy1, int nOx2, int nOy2, int nIx1, int nIy1, int nIx2, int nIy2 )
{
	vgui::surface()->DrawFilledRect( nOx1, nOy1, nIx1, nOy2 );
	vgui::surface()->DrawFilledRect( nIx2, nOy1, nOx2, nOy2 );
	vgui::surface()->DrawFilledRect( nIx1, nOy1, nIx2, nIy1 );
	vgui::surface()->DrawFilledRect( nIx1, nIy2, nIx2, nOy2 );
}

void CClipEditorTimelinePage::PaintBackground()
{
	VPROF_BUDGET( "CClipEditorTimelinePage::PaintBackground", "SFM" );

	BaseClass::PaintBackground();

	int w, h;
	GetSize( w, h );
	   
	vgui::surface()->DrawSetColor( 32, 32, 32, 255 );
	DrawFrame( TIMELINE_BORDER, TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER, w - TIMELINE_BORDER, h - TIMELINE_TICK_TRACK_HEIGHT - TIMELINE_BORDER,
		TIMELINE_BORDER + TIMELINE_INNER_BORDER, TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER + TIMELINE_INNER_BORDER, w - TIMELINE_BORDER - TIMELINE_INNER_BORDER, h - TIMELINE_TICK_TRACK_HEIGHT - TIMELINE_BORDER - TIMELINE_INNER_BORDER );

	if ( !m_pDoc )
		return;

	if ( !m_pDoc->GetCurrentClip() )
		return;

	DmeTime_t curtime = m_pDoc->GetTime();
	DmeFramerate_t framerate = m_pDoc->GetFrameRate();
	DmeTime_t windowStart = GetTimeForPixel( 0 );
	DmeTime_t windowEnd   = GetTimeForPixel( w );

	TimeDisplayMode_t timeDisplayMode = m_pDoc->GetTimeDisplayMode();

	// FIXME - this should be revisited to see if we need to stay in DmeTime_t units longer for precision reasons
	int nPower	= 0;
	int nStart	= 0;
	int nEnd	= 0;
	float flStartUnits = 0;
	float flEndUnits   = 0;
	float flOffset	   = 0;

	bool bDisplayFrames = ( timeDisplayMode == TDM_TOTAL_FRAMES ) || ( timeDisplayMode == TDM_TIMECODE_FRAMES );
	
	if ( bDisplayFrames )
	{
		nPower = (int)ceil( log10( 3 / GetPixelsPerFrame() ) );

		RecordingState_t recordingMode = g_pMovieMaker->GetRecordingState();

		if ( recordingMode == AS_RECORD )
		{
			CUtlVector< CDmeFilmClip * > selected;
			m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
			if ( selected.Count() > 0 )
			{
				CDmeFilmClip* pShot = selected[ 0 ];
				if ( pShot )
				{
					flOffset = -pShot->GetStartTime().CurrentFrame( framerate, ROUND_UP );
				}
			}	
		}

		flStartUnits = (float)windowStart.CurrentFrame( framerate, ROUND_DOWN ) + flOffset;
		flEndUnits = (float)windowEnd.CurrentFrame( framerate, ROUND_UP ) + flOffset;
	}
	else
	{
		nPower = (int)ceil( log10( 3 / GetPixelsPerSecond() ) );
		flStartUnits = windowStart.GetSeconds();
		flEndUnits = windowEnd.GetSeconds();
	}

	// What power of ten do we want to show? 
	int nDecimalPlaces = (nPower < -1) ? -nPower-1 : 0;
	float flMinorIncrement = pow( 10.0f, nPower );
 	float flMajorIncrement = 10.0f * flMinorIncrement;

	nStart = (int)floor( flStartUnits / flMajorIncrement );
	nEnd = (int)ceil( flEndUnits / flMajorIncrement );

	// Put markers every half second
	int nTickCount = 10 * (nEnd - nStart);
	for ( int nCounter = 0; nCounter <= nTickCount; ++nCounter )
	{
		bool bDrawMajor = (nCounter % 10) == 0;
		bool bDrawMiddle = (nCounter % 5) == 0;
		float t = nCounter * flMinorIncrement + nStart * flMajorIncrement;
		DmeTime_t stepTime = bDisplayFrames ? GetTimeForFrame( t - flOffset, framerate ) : DmeTime_t( t );
		
		int xpos = GetPixelForTime( stepTime );
		if ( xpos < 0 || xpos >= w )
			continue;

		int nTickHeight = bDrawMajor ? 6 : bDrawMiddle ? 5 : 3;
		Color clr = m_tickColorMajor;
		m_pAnimSetOverlay->GetAlphaForTickMark( stepTime, curtime, clr[ 3 ] );
		surface()->DrawSetColor( clr );
		surface()->DrawFilledRect( xpos, 1, xpos+1, nTickHeight );
		surface()->DrawFilledRect( xpos, h - nTickHeight, xpos+1, h - 1 );
	}
	  
	surface()->DrawSetTextFont( m_Font );

	wchar_t pFormat[ 32 ];
	_snwprintf( pFormat, ARRAYSIZE( pFormat ), L"%%.%df", nDecimalPlaces );
	for ( int nCounter = 0; nCounter <= nTickCount; nCounter += 10 )
	{
		float t = nCounter * flMinorIncrement + nStart * flMajorIncrement;
		DmeTime_t stepTime = bDisplayFrames ? GetTimeForFrame( t - flOffset, framerate ) : DmeTime_t( t );

		int xpos = GetPixelForTime( stepTime );

		int nTimeWidth, nTimeHeight;
		wchar_t sz[ 32 ];
		_snwprintf( sz, ARRAYSIZE( sz ), pFormat, t );
		surface()->GetTextSize( m_Font, sz, nTimeWidth, nTimeHeight );
		
		int nOffset = nTimeWidth / 2;
		if ( xpos - nOffset < 0 )
			continue;

		if ( xpos - nOffset >= w - 20 )
			continue;

		Color clr = m_tickLabelColor;
		m_pAnimSetOverlay->GetAlphaForTickMark( stepTime, curtime, clr[ 3 ] );

		surface()->DrawSetTextColor( clr );
		surface()->DrawSetTextPos( xpos - nOffset, 6 );
		surface()->DrawPrintText( sz, wcslen( sz ) );
		surface()->DrawSetTextPos( xpos - nOffset, h - nTimeHeight - 6 );
		surface()->DrawPrintText( sz, wcslen( sz ) );
	}
}

DmeTime_t CClipEditorTimelinePage::GetGlobalTimeDeltaForPixelDelta( int dx )
{
	return DmeTime_t( dx / TIMELINE_PIXELS_PER_SECOND );
}

DmeTime_t CClipEditorTimelinePage::GetSnapTime( DmeTime_t globalTime, SnapLocationFlags_t snaploc )
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return globalTime;

	DmeTime_t globalMaxSnapTime = GetGlobalTimeDeltaForPixelDelta( pDoc->GetSnapPixels() );
	DmeTime_t localMaxSnapTime = pDoc->ToCurrentMediaDuration( globalMaxSnapTime );

	DmeTime_t localTime = pDoc->ToCurrentMediaTime( globalTime, false );
	localTime = pDoc->FindSnapTime( pDoc->GetCurrentClip(), localTime, localMaxSnapTime, snaploc );
	return pDoc->FromCurrentMediaTime( localTime, false );
}


//-----------------------------------------------------------------------------
// Called when the input dialog returns
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnInputCompleted( KeyValues *pParams )
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	KeyValues *pContext = pParams->FindKey( "CreateBookmarkSet" );
	if ( pContext )
	{
		// Called by the input dialog in OnCreateBookmarkSet 
		const char *pBookmarkSetName = pParams->GetString( "text", NULL );
		if ( !pBookmarkSetName )
			return;

		CDmeFilmClip *pFilmClip = GetBookmarkFilmClip();
		if ( !pFilmClip )
			return;

		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Bookmark Set" );

		int nBookmarkSets = pFilmClip->GetBookmarkSets().Count();
		pFilmClip->CreateBookmarkSet( pBookmarkSetName );
		pFilmClip->SetActiveBookmarkSetIndex( nBookmarkSets );

		return;
	}

	pContext = pParams->FindKey( "CreateTrackGroup" );
	if ( pContext )
	{
		// Called by the input dialog in OnCreateTrackGroup 
		const char *pTrackGroupName = pParams->GetString( "text", NULL );

		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Track Group" );
		m_pDoc->GetCurrentClip()->FindOrAddTrackGroup( pTrackGroupName );

		UpdateTimeLinePages();
		return;
	}

	pContext = pParams->FindKey( "RenameTrackGroup" );
	if ( pContext )
	{
		// Called by the input dialog in OnRenameTrackGroup 
		const char *pNewTrackGroupName = pParams->GetString( "text", NULL );
 		CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pContext, "TrackGroup" );
		if ( pTrackGroup )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Rename Track Group" );
			pTrackGroup->SetName( pNewTrackGroupName );
		}
		return;
	}

	BaseClass::OnInputCompleted( pParams );
}


//-----------------------------------------------------------------------------
// Creates a track group
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnCreateTrackGroup()
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	char pDefaultTrackGroupName[ 256 ];
	GenerateUniqueName( pDefaultTrackGroupName, sizeof( pDefaultTrackGroupName ), "Track Group ", m_pDoc->GetCurrentClip()->GetTrackGroups( ) );
	InputDialog *pInputDialog = new InputDialog( this, "Create Track Group", "Track Group Name:", pDefaultTrackGroupName );
	KeyValues *pContextKeys = new KeyValues( "CreateTrackGroup" );
	pInputDialog->SetSmallCaption( true );
	pInputDialog->SetMultiline( false );
	pInputDialog->DoModal( pContextKeys );
}


//-----------------------------------------------------------------------------
// Changes visibility of track groups
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnTrackGroupVisibilityChanged()
{
	UpdateTimeLinePages();
}

void CClipEditorTimelinePage::OnShowHideTrackGroup()
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	CTrackGroupVisibilityPanel *pTrackGroupVisibility = new CTrackGroupVisibilityPanel( g_pMovieMaker->GetRootPanel() ); 
	pTrackGroupVisibility->AddActionSignalTarget( this );
	pTrackGroupVisibility->DoModal( m_pDoc->GetCurrentClip() );
}

void CClipEditorTimelinePage::OnOpenContextMenu( KeyValues *params )
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );



	// Add the context menu items for the graph editor
	if ( m_pActiveToolPanel == m_pGraphEditorPanel )
	{
		m_pGraphEditorPanel->ExtendPageContextMenu( m_hContextMenu );
	}
	else
	{
		if ( m_pDoc->GetClipStackDepth() > 1 )
		{
			m_hContextMenu->AddMenuItem( "#BxZoomOut", new KeyValues( "ZoomOut" ), this );
			m_hContextMenu->AddSeparator();
		}

		m_hContextMenu->AddMenuItem( "#create_trackgroup", new KeyValues( "CreateTrackGroup" ), this );
		m_hContextMenu->AddMenuItem( "#show_hide_trackgroups", new KeyValues( "ShowHideTrackGroup" ), this );
		m_hContextMenu->AddMenuItem( m_pDoc->IsHeadFixed() ? "#unlock_head" : "#lock_head", new KeyValues( "ToggleHeadFixed" ), this );
		m_hContextMenu->AddMenuItem( m_bBookmarksAttachedToData ? "#detach_bookmarks_from_data" : "#attach_bookmarks_to_data", new KeyValues( "ToggleBookmarksAttached" ), this );
		m_hContextMenu->AddMenuItem( g_pMovieMaker->IsAutoKeyBookmarksModeEnabled() ? "#disable_autokey_bookmarks" : "#enable_autokey_bookmarks", new KeyValues( "ToggleAutoKeyBookmarks" ), this );

		if ( CDmeFilmClip *pFilmClip = GetBookmarkFilmClip() )
		{
			Menu *pBookmarkSetMenu = new vgui::Menu( this, "Switch Bookmark Set" );
			m_hContextMenu->AddCascadingMenuItem( "#BxSwitchBookmarkSet", this, pBookmarkSetMenu );

			int nActiveBookmarkSet = pFilmClip->GetValue< int >( "activeBookmarkSet" );
			const CDmaElementArray< CDmeBookmarkSet > &bookmarkSets = pFilmClip->GetBookmarkSets();
			int nBookmarkSets = bookmarkSets.Count();
			for ( int i = 0; i < nBookmarkSets; ++i )
			{
				CDmeBookmarkSet *pBookmarkSet = bookmarkSets[ i ];
				if ( !pBookmarkSet )
					continue;

				AddCheckableMenuItem( pBookmarkSetMenu, pBookmarkSet->GetName(), new KeyValues( "SwitchBookmarkSet", "bookmarkSet", i ), this, i == nActiveBookmarkSet );
			}

			pBookmarkSetMenu->AddSeparator();
			pBookmarkSetMenu->AddMenuItem( "<new bookmark set>", new KeyValues( "CreateBookmarkSet" ), this );

			m_hContextMenu->AddSeparator();
		}

		if ( IsAnimationSetOverlayVisible() )
		{	
			if ( g_pMovieMaker->GetTimeSelectionModeType() == CIFMTool::MODE_ATTACHED )
			{
				m_hContextMenu->AddMenuItem( m_bAutoFalloffToBookmarks ? "#disable_autofalloff_bookmarks" : "#enable_autofalloff_bookmarks", new KeyValues( "ToggleAutoFalloffToBookmarks" ), this );
			}
			if ( g_pChannelRecordingMgr )
			{
				m_hContextMenu->AddMenuItem( g_pChannelRecordingMgr->IsModificationLayerEnabled() ? "#disable_modification_layer" : "#enable_modification_layer", new KeyValues( "ToggleModificationLayer" ), this );
			}
			m_hContextMenu->AddMenuItem( m_pAnimSetOverlay->ShouldDeleteAddSamples() ? "#disallow_delete_from_adding_samples" : "#allow_delete_to_add_samples", new KeyValues( "OnToggleDeleteAddsSamples" ), m_pAnimSetOverlay );
			m_hContextMenu->AddMenuItem( "#ResampleAtBookmarks", new KeyValues( "ResampleAtBookmarks" ), g_pMovieMaker->GetAnimationSetEditor() );
		}
	}



	Panel *rpanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get(), rpanel );
}


//-----------------------------------------------------------------------------
// Renames track groups
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnRenameTrackGroup( KeyValues *pParams )
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pParams, "TrackGroup" );
	if ( !pTrackGroup )
		return;

	InputDialog *pInputDialog = new InputDialog( this, "Rename Track Group", "Track Group Name:", pTrackGroup->GetName() );

	KeyValues *pContextKeys = new KeyValues( "RenameTrackGroup" );
	SetElementKeyValue( pContextKeys, "TrackGroup", pTrackGroup );

	pInputDialog->SetSmallCaption( true );
	pInputDialog->SetMultiline( false );
	pInputDialog->DoModal( pContextKeys );
}


//-----------------------------------------------------------------------------
// Renames track groups
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnHideTrackGroup( KeyValues *pParams )
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pParams, "TrackGroup" );
	if ( !pTrackGroup )
		return;

	{
		CDisableUndoScopeGuard guard;
		pTrackGroup->SetVisible( false );
	}
	UpdateTimeLinePages( );
}


//-----------------------------------------------------------------------------
// Removes track groups
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnRemoveTrackGroup( KeyValues *pParams )
{
	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
		return;

	CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pParams, "TrackGroup" );
	if ( pTrackGroup )
	{
		int nIndex = m_pDoc->GetCurrentClip()->GetTrackGroupIndex( pTrackGroup );
		if ( nIndex >= 0 )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Track Group" );
			m_pDoc->GetCurrentClip()->RemoveTrackGroup( nIndex );
			guard.Release();
			UpdateTimeLinePages();
		}
	}
}

void CClipEditorTimelinePage::DrawBookmark( DmeTime_t time, Color color, const DmeClipStack_t &bookmarkClipStack )
{
	int w = 7;
	int h = 13;
	int y = TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER - h;
	float dx = w * 0.5f;
	float dy = h * 0.5f;

	surface()->DrawSetColor( color );
	surface()->DrawSetTexture( -1 );	// Bind the white material

	time = bookmarkClipStack.FromChildMediaTime( time, false );
	
	float x = GetPixelForTime( time ) + 0.5f;

	Vertex_t verts[5];
	verts[0].Init( Vector2D( x + dx, y + h ) );
	verts[1].Init( Vector2D( x + dx, y + dy ) );
	verts[2].Init( Vector2D( x, y ) );
	verts[3].Init( Vector2D( x - dx, y + dy ) );
	verts[4].Init( Vector2D( x - dx, y + h ) );
	surface()->DrawTexturedPolygon( 5, verts );
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAtTime( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, DmeTime_t time, DmeTime_t maxDiff /*= DMETIME_ZERO*/ )
{
	DmeTime_t localTime = ToBookmarkLocalTime( time, pFilmClip );
	int nBestIndex = -1;

	int nBookmarks = bookmarks.Count();
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];
		Assert( pBookmark );
		if ( !pBookmark )
			continue;

		DmeTime_t dt = abs( pBookmark->GetTime() - localTime );
		if ( dt <= maxDiff )
		{
			nBestIndex = i;
			maxDiff = dt;
		}
	}

	return nBestIndex < 0 ? NULL : bookmarks[ nBestIndex ];
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAtPixel( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, int pixel, int maxDiff /*= 4*/ )
{
	int nBestIndex = -1;

	int nBookmarks = bookmarks.Count();
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];
		DmeTime_t time = pBookmark->GetTime();
		DmeTime_t globalTime = FromBookmarkLocalTime( time, pFilmClip );
		int x = GetPixelForTime( globalTime );
		int dx = abs( x - pixel );
		if ( dx <= maxDiff )
		{
			nBestIndex = i;
			maxDiff = dx;
		}
	}

	return nBestIndex < 0 ? NULL : bookmarks[ nBestIndex ];
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAfterTime( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, DmeTime_t time )
{
	DmeTime_t localTime = ToBookmarkLocalTime( time, pFilmClip );

	DmeTime_t maxDiff = DMETIME_MAXTIME;
	int nBestIndex = -1;

	int nBookmarks = bookmarks.Count();
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];
		DmeTime_t bmt = pBookmark->GetTime();
		if ( bmt <= localTime )
			continue;

		DmeTime_t dt = bmt - localTime;
		if ( dt <= maxDiff )
		{
			nBestIndex = i;
			maxDiff = dt;
		}
	}

	return nBestIndex < 0 ? NULL : bookmarks[ nBestIndex ];
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkBeforeTime( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, DmeTime_t time )
{
	DmeTime_t localTime = ToBookmarkLocalTime( time, pFilmClip );

	DmeTime_t maxDiff = DMETIME_MAXTIME;
	int nBestIndex = -1;

	int nBookmarks = bookmarks.Count();
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];
		DmeTime_t bmt = pBookmark->GetTime();
		if ( bmt >= localTime )
			continue;

		DmeTime_t dt = localTime - bmt;
		if ( dt <= maxDiff )
		{
			nBestIndex = i;
			maxDiff = dt;
		}
	}

	return nBestIndex < 0 ? NULL : bookmarks[ nBestIndex ];
}

void CClipEditorTimelinePage::PostChildPaint()
{
	BaseClass::PostChildPaint();

	// Draw the animation set editor bookmarks for reference when in the graph editor.
	if ( m_pActiveToolPanel == m_pGraphEditorPanel )
	{
		CDmeFilmClip *pAnimSetFilmClip = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
		CDmeBookmarkSet *pBookmarkSet = pAnimSetFilmClip ? pAnimSetFilmClip->GetActiveBookmarkSet() : NULL;
		if ( pBookmarkSet )
		{
			CDmaElementArray< CDmeBookmark > &bookmarks = pBookmarkSet->GetBookmarks();

			DmeClipStack_t bookmarkClipStack;
			pAnimSetFilmClip->BuildClipStack( &bookmarkClipStack, m_pDoc->GetCurrentMovie(), m_pDoc->GetCurrentClip() );
			int nBookmarks = bookmarks.Count();
			for ( int i = 0; i < nBookmarks; ++i )
			{
				DrawBookmark( bookmarks[ i ]->GetTime(), Color( 192, 192, 192, 64 ), bookmarkClipStack );
			}
		}
	}

	// Draw the active bookmark set, including drawing the the selected bookmarks in a different color.
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pBookmarkFilmClip = GetBookmarks( pBookmarks );

	if ( pBookmarks && pBookmarkFilmClip )
	{
		DmeClipStack_t bookmarkClipStack;
		pBookmarkFilmClip->BuildClipStack( &bookmarkClipStack, m_pDoc->GetCurrentMovie(), m_pDoc->GetCurrentClip() );

		int nBookmarks = pBookmarks->Count();
		for ( int i = 0; i < nBookmarks; ++i )
		{
			DrawBookmark( pBookmarks->Get( i )->GetTime(), Color( 128, 196, 255, 128 ), bookmarkClipStack );
		}

		int nSelected = m_selectedBookmarks.GetSelectionCount();
		for ( int i = 0; i < nSelected; ++i )
		{
			DrawBookmark( m_selectedBookmarks.GetSelection( i )->GetTime(), Color( 255, 255, 255, 128 ), bookmarkClipStack );
		}
	}	
	
	DrawPreviewTime();
}


bool CClipEditorTimelinePage::IsKeyRebound( vgui::KeyCode keyCode, int modifiers )
{
	// If the graph editor panel is active, give it priority in processing key presses that were sent
	// to the timeline page. This allows key bindings to be specifically associated with the graph editor
	// panel, but still have them processed when the graph editor is active but timeline has focus.
	if ( ( m_pActiveToolPanel == m_pGraphEditorPanel ) && ( m_pGraphEditorPanel ) )
	{
		// Temporarily disable the chain to parent behavior, otherwise if the graph editor panel does not 
		// have a binding for the key it will end up calling this function again producing an infinite loop.
		bool bWasChainToParentAllowed = m_pGraphEditorPanel->IsKeyBindingChainToParentAllowed();
		m_pGraphEditorPanel->SetAllowKeyBindingChainToParent( false );

		bool bIsKeyBound = m_pGraphEditorPanel->IsKeyRebound( keyCode, modifiers );

		m_pGraphEditorPanel->SetAllowKeyBindingChainToParent( bWasChainToParentAllowed );
			
		// If the key is not bound by the graph editor do not allow the local key bindings of the timeline, 
		// but do allow the parent of the timeline to process key press events, this allows global key bindings to still be processed.
		if ( bIsKeyBound == false )
		{
			Panel* pParent = GetParent();
			if ( IsKeyBindingChainToParentAllowed() && pParent && !IsKeyOverridden( keyCode, modifiers ) )
				return pParent->IsKeyRebound( keyCode, modifiers );
		}

		return bIsKeyBound;
	}

	return BaseClass::IsKeyRebound( keyCode, modifiers );
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAtPixel( int pixel, int maxDiff /*= 4*/ )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return NULL;

	return GetBookmarkAtPixel( *pBookmarks, pFilmClip, pixel, maxDiff );
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAtTime( DmeTime_t time, DmeTime_t maxDiff /*= DMETIME_ZERO*/ )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return NULL;

	return GetBookmarkAtTime( *pBookmarks, pFilmClip, time, maxDiff );
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkAfterTime( DmeTime_t time )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return NULL;

	return GetBookmarkAfterTime( *pBookmarks, pFilmClip, time );
}

CDmeBookmark *CClipEditorTimelinePage::GetBookmarkBeforeTime( DmeTime_t time )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return NULL;

	return GetBookmarkBeforeTime( *pBookmarks, pFilmClip, time );
}

CDmeFilmClip *CClipEditorTimelinePage::GetBookmarkFilmClip()
{
	if ( m_pActiveToolPanel == m_pAnimSetOverlay || m_pActiveToolPanel == m_pGraphEditorPanel )
		return g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();

	return CastElement< CDmeFilmClip >( m_pDoc->GetCurrentClip() );
}

CDmeFilmClip *CClipEditorTimelinePage::GetBookmarks( CDmaElementArray< CDmeBookmark > *&pBookmarks )
{
	CDmeFilmClip *pFilmClip = NULL;

	if ( m_pActiveToolPanel == m_pAnimSetOverlay )
	{
		pFilmClip = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
		CDmeBookmarkSet *pBookmarkSet = pFilmClip ? pFilmClip->GetActiveBookmarkSet() : NULL;
		pBookmarks = pBookmarkSet ? &pBookmarkSet->GetBookmarks() : NULL;
	}
	else if ( m_pActiveToolPanel == m_pGraphEditorPanel )
	{
		pFilmClip = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
		pBookmarks = m_pGraphEditorPanel->GetBookmarkSet();
	}
	else
	{
		pFilmClip = CastElement< CDmeFilmClip >( m_pDoc->GetCurrentClip() );
		CDmeBookmarkSet *pBookmarkSet = pFilmClip ? pFilmClip->GetActiveBookmarkSet() : NULL;
		pBookmarks = pBookmarkSet ? &pBookmarkSet->GetBookmarks() : NULL;
	}

	return pFilmClip;
}

DmeTime_t CClipEditorTimelinePage::ToBookmarkLocalTime( DmeTime_t time, CDmeFilmClip *pFilmClip ) const
{
	if ( pFilmClip == NULL )
		return DMETIME_ZERO;

	DmeClipStack_t clipStack;
	pFilmClip->BuildClipStack( &clipStack, m_pDoc->GetCurrentMovie(), m_pDoc->GetCurrentClip() );
	DmeTime_t localTime = clipStack.ToChildMediaTime( time, false );
	return localTime;
}

DmeTime_t CClipEditorTimelinePage::FromBookmarkLocalTime( DmeTime_t time, CDmeFilmClip *pFilmClip ) const
{
	if ( pFilmClip == NULL )
		return DMETIME_ZERO;
	
	DmeClipStack_t clipStack;
	pFilmClip->BuildClipStack( &clipStack, m_pDoc->GetCurrentMovie(), m_pDoc->GetCurrentClip() );
	DmeTime_t globalTime = clipStack.FromChildMediaTime( time, false );
	return globalTime;
}


void CClipEditorTimelinePage::ClearBookmarkSelection() // HACK required by selection being implemented all over the place
{
	m_selectedBookmarks.ClearSelection();
}

void CClipEditorTimelinePage::RetimeBookmark( CDmeBookmark *pBookmark, const DmeTime_t oldtimes[ TS_TIME_COUNT ], const DmeTime_t newtimes[ TS_TIME_COUNT ] )
{
	if ( !pBookmark )
		return;

	DmeTime_t time = pBookmark->GetTime();
	if ( time <= oldtimes[ 0 ] )
	{
		time += newtimes[ 0 ] - oldtimes[ 0 ];
		pBookmark->SetTime( time );
		return;
	}
	if ( time >= oldtimes[ TS_TIME_COUNT - 1 ] )
	{
		time += newtimes[ TS_TIME_COUNT - 1 ] - oldtimes[ TS_TIME_COUNT - 1 ];
		pBookmark->SetTime( time );
		return;
	}

	for ( int i = 1; i < TS_TIME_COUNT; ++i )
	{
		if ( time <= oldtimes[ i ] )
		{
			float fraction = GetFractionOfTimeBetween( time, oldtimes[ i - 1 ], oldtimes[ i ] );
			time = newtimes[ i - 1 ] + fraction * ( newtimes[ i ] - newtimes[ i - 1 ] );
			pBookmark->SetTime( time );
			return;
		}
	}
}

void CClipEditorTimelinePage::RetimeBookmarks( const DmeTime_t oldtimes[ TS_TIME_COUNT ], const DmeTime_t newtimes[ TS_TIME_COUNT ] )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return;
	if ( !m_pDoc )
		return;

	DmeTime_t local[ 2 ][ TS_TIME_COUNT ];

	for ( int i = 0; i < TS_TIME_COUNT; ++i )
	{
		local[ 1 ][ i ] = ToBookmarkLocalTime( newtimes[ i ], pFilmClip );
		local[ 0 ][ i ] = ToBookmarkLocalTime( oldtimes[ i ], pFilmClip );
	}

	int nBookmarks = pBookmarks->Count();
	for ( int i = 0; i < nBookmarks; ++i )
	{
		RetimeBookmark( ( *pBookmarks )[ i ], local[ 0 ], local[ 1 ] );
	}
}

bool CClipEditorTimelinePage::AreBookmarksAttachedToData() const
{
	return m_bBookmarksAttachedToData;
}

bool CClipEditorTimelinePage::InPreviewMode() const
{
	return m_bInPreviewMode;
}

void CClipEditorTimelinePage::OnMousePressed( MouseCode code )
{
	if ( !m_pDoc )
		return;

	if ( code == MOUSE_LEFT )
	{
		if ( !m_pAnimSetOverlay->IsVisible() )
		{
			RequestFocus();
		}

		int x, y;
		input()->GetCursorPos( x, y );
		bool bIsWithinWindow = IsWithin( x, y );
		ScreenToLocal( x, y );
		bool bInBookmarkArea = y < TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER;
		bool bAnimSet = m_pAnimSetOverlay->IsVisible();
		if ( bIsWithinWindow )
		{
			if ( m_bInPreviewMode )
			{	
				ActivatePreviewMode( false, true );
			}
			else if ( bAnimSet || bInBookmarkArea )
			{
				CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
				CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
				if ( !pBookmarks )
					return;

				DmeTime_t globalTime = GetTimeForPixel( x );
				//DmeTime_t time = ToBookmarkLocalTime( globalTime, pFilmClip );
				CDmeBookmark *pBookmark = GetBookmarkAtPixel( *pBookmarks, pFilmClip, x );

				bool bBookmarkKeyDown = input()->IsKeyDown( PLACE_BOOKMARK_KEY );
				bool bShift = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
				bool bAlt = input()->IsKeyDown( KEY_LALT ) || input()->IsKeyDown( KEY_RALT );

				if ( bAlt && pBookmark && bInBookmarkArea && !bBookmarkKeyDown && !bShift )
				{
					// Move time selection to clicked bookmark
					CenterZeroDurationTimeSelectionOnBookmark( pBookmark );

					// Fixme, make sure pBookmark is part of selection?
					m_pAnimSetOverlay->StartTimeMoveOperation();
				}
				else if ( pBookmark && bInBookmarkArea )
				{
					m_pDoc->ClearSelection( SELECT_MOVIE );

					// If there is a bookmark drag operation in progress cancel. This shouldn't happen but does 
					// in some cases if the mouse release event is lost despite the capture. If the current 
					// operation isn't aborted it will result in an extra undo scope which causes many other problems.
					FinishBookmarkDrag( true );

					m_bookmarkDragStartTime = globalTime;
					m_bookmarkDragOffset = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ) - globalTime;
					m_bookmarkDragDeltaTime = DMETIME_ZERO;
					input()->SetMouseCaptureEx( GetVPanel(), code );
					g_pDataModel->StartUndo( "Move Bookmarks", "Move Bookmarks" );

					if ( m_selectedBookmarks.StartSelection( pBookmark->GetHandle(), GetModifiers() ) )
					{
						CDmeHandle< CDmeBookmark > hPivot = m_selectedBookmarks.GetPivot();
						DmeTime_t t0 = pBookmark->GetTime();
						DmeTime_t t1 = hPivot ? hPivot->GetTime() : t0;
						if ( t0 > t1 )
						{
							V_swap( t0, t1 );
						}

						int nBookmarks = pBookmarks->Count();
						for ( int i = 0; i < nBookmarks; ++i )
						{
							CDmeBookmark *pbm = ( *pBookmarks )[ i ];
							DmeTime_t t = pbm->GetTime();
							if ( t < t0 || t > t1 )
								continue;

							m_selectedBookmarks.ContinueSelection( pbm->GetHandle() );
						}

						m_selectedBookmarks.FinishSelection();
					}

					//  Clear the key selection of the graph editor when bookmarks are selection
					if ( m_pActiveToolPanel == m_pGraphEditorPanel )
					{
						m_pGraphEditorPanel->ClearKeySelection();
					}
				}
				else
				{
					if ( bBookmarkKeyDown )
					{
						CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Bookmark" );
						AddBookmarkAtTime( pBookmarks, pFilmClip, globalTime );
					}
					else if ( !bShift && ( bAnimSet || bInBookmarkArea ) )
					{
						m_selectedBookmarks.ClearSelection();
						StartDraggingHead( x, code );
					}
				}
			}
			
		}
		return;
	}

	BaseClass::OnMousePressed( code );
}

void CClipEditorTimelinePage::OnMouseDoublePressed( MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		if ( !m_pAnimSetOverlay->IsVisible() )
		{
			RequestFocus();
		}

		int x, y;
		input()->GetCursorPos( x, y );
		bool bIsWithinWindow = IsWithin( x, y );
		ScreenToLocal( x, y );

		if ( bIsWithinWindow && y < TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER )
		{
			CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
			CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
			CDmeBookmark *pBookmark = pBookmarks ? GetBookmarkAtPixel( *pBookmarks, pFilmClip, x ) : NULL;
			if ( pBookmark )
			{
				new CBookmarkDialog( this, this, *pBookmarks, pBookmark );
				return;
			}
		}
	}

	BaseClass::OnMouseDoublePressed( code );
}


void CClipEditorTimelinePage::FinishBookmarkDrag( bool bAbort )
{
	if ( m_bookmarkDragStartTime == DMETIME_INVALID )
		return;

	m_bookmarkDragStartTime = DMETIME_INVALID;
	m_bookmarkDragOffset = DMETIME_INVALID;
	m_bookmarkDragDeltaTime = DMETIME_INVALID;

	m_pDoc->FinishPreviewing();

	if ( bAbort )
	{
		g_pDataModel->AbortUndoableOperation();
	}
	else
	{
		g_pDataModel->FinishUndo();
	}
}


void CClipEditorTimelinePage::OnMouseReleased( MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		if ( m_bookmarkDragStartTime != DMETIME_INVALID )
		{
			input()->SetMouseCapture( NULL );

			m_selectedBookmarks.FinishSelection();

			if ( m_pActiveToolPanel == m_pGraphEditorPanel )
			{
				m_pGraphEditorPanel->FinishMovingBookmarks();
			}

			FinishBookmarkDrag( false );
		}
		return;
	}

	BaseClass::OnMouseReleased( code );
}

void CClipEditorTimelinePage::OnMouseCaptureLost()
{
	FinishBookmarkDrag( true );
}

void CClipEditorTimelinePage::OnMouseWheelScaled( int delta, CDmeClip *pClip, CDmeTrack *pTrack, CDmeTrackGroup *pGroup )
{
	float flScale = 1.0f;
	if ( pClip )
	{
		flScale = pClip->GetDisplayScale();		
	}
	else if ( pTrack )
	{
		flScale = pTrack->GetDisplayScale();		
	}
	else if ( pGroup )
	{
		flScale = pGroup->GetDisplayScale();		
	}

	float flChange = (float)( MAX( 1, 100 + 5 * delta ) ) / 100.0f;
	flScale *= flChange;

	CAppDisableUndoScopeGuard guard( "CClipEditorTimelinePage::OnMouseWheelScaled", NOTIFY_SETDIRTYFLAG );

	if ( pClip )
	{
		pClip->SetDisplayScale( flScale );		
	}
	else if ( pTrack )
	{
		pTrack->SetDisplayScale( flScale );		
	}
	else if ( pGroup )
	{
		pGroup->SetDisplayScale( flScale );		
	}
	InvalidateLayout();
}

void CClipEditorTimelinePage::OnMouseWheeled( int delta )
{
	BaseClass::OnMouseWheeled( delta );

	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	bool bCtrlDown = ( input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL) );
	if ( shiftdown || bCtrlDown )
		return;

	float factor = pow( 1.1, delta );
	ScaleAboutHead( factor );
}

void CClipEditorTimelinePage::OnCursorMoved( int x, int y )
{
	if ( input()->IsMouseDown( MOUSE_LEFT ) )
	{
		m_selectedBookmarks.FinishSelection( true );
		bool bDragging = m_bookmarkDragStartTime != DMETIME_INVALID;
		if ( bDragging )
		{
			DmeTime_t globalTime = GetTimeForPixel( x ) + m_bookmarkDragOffset;
			globalTime = GetSnapTime( globalTime, SNAP_FRAME | SNAP_HEAD | SNAP_FILMCLIPS );
			DmeTime_t dt = globalTime - m_bookmarkDragOffset - m_bookmarkDragStartTime;

			if ( dt != m_bookmarkDragDeltaTime )
			{		
				m_bookmarkDragDeltaTime = dt;

				CDisableNotifyScopeGuard notify;

				// Go back to original values
				g_pDataModel->AbortUndoableOperation();

				// And start tracking new changes
				g_pDataModel->StartUndo( "Move Bookmarks", "Move Bookmarks" );

				int nBookmarks = m_selectedBookmarks.GetSelectionCount();
				for ( int i = 0; i < nBookmarks; ++i )
				{
					CDmeBookmark *pBookmark = m_selectedBookmarks.GetSelection( i );

					CDmeFilmClip *pFilmClip = GetBookmarkFilmClip();

					DmeTime_t time = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
					time = ToBookmarkLocalTime( time + dt, pFilmClip );

					DmeTime_t oldTime = pBookmark->GetTime();
					pBookmark->SetTime( time );

					if ( m_pActiveToolPanel == m_pGraphEditorPanel )
					{
						m_pGraphEditorPanel->UpdateBookmarkTime( pBookmark, oldTime );
					}
				}

				m_pDoc->StartPreviewing( globalTime, false );
			}

			return;
		}
	}

	BaseClass::OnCursorMoved( x, y );
}


//-----------------------------------------------------------------------------
// Purpose: Enable or disable preview mode and update the flag which is stored
// locally which indicates if preview mode is active.
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::ActivatePreviewMode( bool bEnable, bool bSetHeadPosition )
{
	if ( m_pDoc )
	{	
		int mx, my;
		input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );
		DmeTime_t dragTime = GetTimeForPixel( mx );

		if ( bEnable )
		{
			dragTime = GetSnapTime( dragTime, SNAP_FRAME | SNAP_BOOKMARKS | SNAP_FILMCLIPS );
			m_pDoc->StartPreviewing( dragTime, true );
			if ( !IsAnimationSetOverlayVisible() )
			{
				input()->SetMouseCapture( GetVPanel() );
			}
		}
		else if ( m_bInPreviewMode )
		{
			m_pDoc->FinishPreviewing();
			if ( input()->GetMouseCapture() == GetVPanel() )
			{
				input()->SetMouseCapture( 0 );
			}

			if ( bSetHeadPosition )
			{
				dragTime = GetSnapTime( dragTime, SNAP_FRAME | SNAP_BOOKMARKS | SNAP_FILMCLIPS );
				SetHeadTime( dragTime );
				UpdateTimeSelection();
			}
		}
	}

	m_bInPreviewMode = bEnable;
}


void CClipEditorTimelinePage::OnThink()
{
	PlaySoundClips( DmeTime_t( enginetools->GetRealTime() ) );

	int x, y;
	input()->GetCursorPos( x, y );	
	bool bIsWithinWindow = IsWithin( x, y );
	ScreenToLocal( x, y );

	bool bOverBookmarkArea = y < TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER;
	bool bAnimSet = m_pAnimSetOverlay ? m_pAnimSetOverlay->IsVisible() : false;
	bool bBookmarkKeyDown = input()->IsKeyDown( PLACE_BOOKMARK_KEY );
	if ( bBookmarkKeyDown )
	{
		if ( bIsWithinWindow && ( bAnimSet || bOverBookmarkArea ) )
		{
			DmeTime_t time = GetTimeForPixel( x );

			m_pDoc->StartPreviewing( time, true );
		}
	}



	// Allow preview in the graph editor depending on the current state
	bool bGraphEditor = m_pGraphEditorPanel ? m_pGraphEditorPanel->AllowPreview() : false;

	// Update the preview mode state, preview is active if the mouse is in the 
	// timeline panel, no other panel has captured the mouse and shift is being held.
	int mx, my;
	input()->GetCursorPos( mx, my );
	VPANEL mouseCapture = input()->GetMouseCapture();

	bool bMouseCapture = ( ( mouseCapture == GetVPanel() ) || ( mouseCapture == 0 ) );
	bool bShift = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	bool bWithinPanel = IsWithin( mx, my );


	// Start previewing if shift is held and the cursor is within the panel, but not over the bookmark area. 
	// Allow previewing continue as long as shift is held and the mouse is in the panel, even if over the bookmark area.
	bool bPreview = bShift && ( bAnimSet || bGraphEditor ) && bWithinPanel && bMouseCapture && ( !bOverBookmarkArea || m_bInPreviewMode );
	ActivatePreviewMode( bPreview, false ); 

	BaseClass::OnThink();
}


CMovieDoc *CClipEditorTimelinePage::GetDocument()
{
	return m_pDoc;
}

CClipTimeline *CClipEditorTimelinePage::GetTimeLine( CDmeTrackGroup *pTrackGroup )
{
	int idx = m_TimeLinePages.Find( pTrackGroup->GetHandle() );
	if ( idx != m_TimeLinePages.InvalidIndex() )
	{
		if ( m_TimeLinePages[ idx ]->GetParent() )
		{
			CClipTimeline *pClipTimeline = static_cast< CClipTimeline * >( m_TimeLinePages[ idx ].Get() );
			return pClipTimeline;
		}
	}
	return NULL;
}

void CClipEditorTimelinePage::PaintMediaPreview( CDmeTrackGroup *pTrackGroup )
{
	CClipTimeline *tl = GetTimeLine( pTrackGroup );
	if ( tl )
	{
		tl->PaintMediaPreview();
	}
}


//-----------------------------------------------------------------------------
// Toggles expansion of a single trackgroup
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnKBToggleExpandTrackGroup()
{
	m_pSplitter->ToggleExpandTrackGroup();
}

void CClipEditorTimelinePage::OnKBHideTrackGroup()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc )
	{
		CUtlVector< CDmeClip* > selected;
		m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
		int nClips = selected.Count();
		if ( nClips > 0 )
		{
			int nMute = 0, nUnmute = 0;
			for ( int i = 0; i < nClips; ++i )
			{
				++( selected[ i ]->IsMute() ? nMute : nUnmute );
			}

			bool bMute = nUnmute > 0;
			const char *pDesc = bMute ? "Mute Clip(s)" : "Unmute Clip(s)";
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, pDesc, pDesc );
			for ( int i = 0; i < nClips; ++i )
			{
				selected[ i ]->SetMute( bMute );
			}
			return;
		}
	}

	CDmeTrackGroup *pTrackGroup = m_pSplitter->GetTrackGroupUnderCursor();
	if ( pTrackGroup )
	{
		CAppDisableUndoScopeGuard guard( "CTrackGroupSplitter::HideTrackGroupUnderCursor", NOTIFY_SETDIRTYFLAG );
		pTrackGroup->SetVisible( false );
	}
	else
	{
		OnShowHideTrackGroup();
	}
}

void CClipEditorTimelinePage::OnKBShowHideTrackGroup()
{
	OnShowHideTrackGroup();
}

void CClipEditorTimelinePage::OnKBToggleRecordNarration()
{
	if ( !m_pDoc || m_pDoc->IsRecordingGame() )
		return;

	if ( m_pDoc->IsRecordingNarration() )
	{
		m_pDoc->OnFinishedRecordEntities();
	}
	else
	{
		CDmeTrack *pTrack = m_pSplitter->GetTrackUnderCursor();
		if ( pTrack && pTrack->GetClipType() == DMECLIP_SOUND )
		{
			m_pDoc->OnRecordNarration( pTrack, m_pDoc->GetTime(), m_pDoc->GetTime() );
			m_pDoc->Unpause();
		}
	}
}


void CClipEditorTimelinePage::OnHeadMoved( DmeTime_t newTime, DmeTime_t originalTime )
{
	bool bCtrldown = input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL );
	bool bAltdown = input()->IsKeyDown( KEY_LALT ) || input()->IsKeyDown( KEY_RALT );
	bool bJumpBetweenBookmarks = bCtrldown && bAltdown;
	if ( bJumpBetweenBookmarks )
	{
		JumpToClosestBookmark( newTime );
		return;
	}

	SnapLocationFlags_t snaploc = SNAP_FRAME | SNAP_BOOKMARKS | SNAP_FILMCLIPS | SNAP_ORIGINAL | SNAP_TIMESELECTION;
	if ( !m_pAnimSetOverlay->IsVisible() )
	{
		snaploc |= SNAP_PARENT | SNAP_ZERO | SNAP_SELECTED;
	}

	DmeTime_t globalMaxSnapTime = GetGlobalTimeDeltaForPixelDelta( m_pDoc->GetSnapPixels() );
	DmeTime_t localMaxSnapTime = m_pDoc->ToCurrentMediaDuration( globalMaxSnapTime );

	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( newTime, false );
	DmeTime_t localStartTime = m_pDoc->ToCurrentMediaTime( originalTime, false );
	localTime = m_pDoc->FindSnapTime( m_pDoc->GetCurrentClip(), localTime, localMaxSnapTime, snaploc, localStartTime );
	newTime = m_pDoc->FromCurrentMediaTime( localTime, false );

	if ( ShouldAutoFalloffToBookmarks() )
	{
		AutoFalloffToBookmarks( newTime );
	}

	SetHeadTime( newTime );
}

void CClipEditorTimelinePage::OnTimeChanged()
{
	BaseClass::OnTimeChanged();
	UpdateTimeSelection();
}

void CClipEditorTimelinePage::OnSetFocus()
{
	if ( m_pAnimSetOverlay->IsVisible() )
	{
		m_pAnimSetOverlay->RequestFocus();
		return;
	}

	BaseClass::OnSetFocus();
}

void CClipEditorTimelinePage::StartDraggingHead( int x, vgui::MouseCode code )
{
	BaseClass::StartDraggingHead( x, code );
	UpdateTimeSelection();
}



void CClipEditorTimelinePage::PlaySoundClips( DmeTime_t curtime )
{
	// stop playing sounds 
	for ( unsigned short i = m_soundsToStop.FirstInorder();
		i != m_soundsToStop.InvalidIndex();
		i = m_soundsToStop.FirstInorder() )
	{
		SoundClipTrackInfo_t	&sound = m_soundsToStop[ i ];
		CDmeSoundClip *pSoundClip = sound.m_hSoundClip.Get();
		if ( pSoundClip )
		{
			DmeTime_t timePastClip = curtime - sound.m_timeOffset - pSoundClip->GetEndTime();
			if ( timePastClip < DMETIME_ZERO )
				break; // early-out, since m_soundsToStop is sorted

			enginetools->StopSoundByGuid( sound.m_guid );
		}
		m_soundsToStop.RemoveAt( i );
	}

	for ( unsigned short i = m_soundsToStart.FirstInorder();
		i != m_soundsToStart.InvalidIndex();
		i = m_soundsToStart.FirstInorder() )
	{
		SoundClipTrackInfo_t	&sound = m_soundsToStart[ i ];
		CDmeSoundClip *pSoundClip = sound.m_hSoundClip.Get();
		if ( pSoundClip )
		{
			DmeTime_t timeInClip = curtime - sound.m_timeOffset - pSoundClip->GetStartTime();
			if ( timeInClip < DMETIME_ZERO )
				break; // early-out, since m_soundsToStart is sorted

			CDmeGameSound *pSound = CastElement< CDmeGameSound >( pSoundClip->m_Sound.GetElement() );
			if ( !pSound )
				continue;

			DmeTime_t delay = -( timeInClip + pSoundClip->GetTimeOffset() );

			int guid = enginetools->StartSound(	0, // user data
				pSound->m_IsStatic,
				-1, // entity to follow
				pSound->m_Channel,
				pSound->m_SoundName,
				clamp( pSound->m_Volume.Get(), 0.0f, 1.0f ),
				(soundlevel_t)pSound->m_Level.Get(),
				pSound->m_Origin,
				pSound->m_Direction,
				pSound->m_Flags,
				( int )( pSound->m_Pitch * pSoundClip->GetTimeScale() + 0.5f ),
				false, // whether to follow the entity above
				delay.GetSeconds(),
				-1 ); // entity to lipsync

			m_soundsToStop.Insert( SoundClipTrackInfo_t( pSoundClip, sound.m_timeOffset, guid ) );
		}
		m_soundsToStart.RemoveAt( i );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Plays the selected sound clip
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnKBPreviewClip()
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	CUtlVector< CDmeSoundClip* > selectedSoundClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedSoundClips );
	int nSoundClips = selectedSoundClips.Count();
	if ( nSoundClips > 0 )
	{
		enginetools->StopAllSounds();

		DmeTime_t startTime = DMETIME_MAXTIME, endTime = DMETIME_MINTIME;
		CDmeSoundClip *pStartClip = NULL, *pEndClip = NULL;
		for ( int i = 0; i < nSoundClips; ++i )
		{
			CDmeSoundClip *pSoundClip = selectedSoundClips[ i ];
			if ( !pSoundClip )
				continue;

			DmeTime_t start = pSoundClip->GetStartTime();
			if ( start < startTime )
			{
				startTime = start;
				pStartClip = pSoundClip;
			}

			DmeTime_t end = pSoundClip->GetEndTime();
			if ( end > endTime )
			{
				endTime = end;
				pEndClip = pSoundClip;
			}
		}

		if ( !pEndClip )
			return;

		bool bPreviewingSameSounds = false;
		if ( m_soundsToStart.Count() > 0 || m_soundsToStop.Count() > 0 )
		{
			SoundClipTrackInfo_t endclip( pEndClip );
			bPreviewingSameSounds =
				m_soundsToStart.Find( endclip ) != m_soundsToStart.InvalidIndex() ||
				m_soundsToStop.Find( endclip ) != m_soundsToStop.InvalidIndex();
		}
		m_soundsToStart.RemoveAll();
		m_soundsToStop.RemoveAll();

		if ( bPreviewingSameSounds )
			return; // if the selected sounds are playing, just stop - don't replay

		m_soundsToStart.EnsureCapacity( nSoundClips );
		m_soundsToStop.EnsureCapacity( nSoundClips );

		DmeTime_t curtime( enginetools->GetRealTime() );
		DmeTime_t timeOffset = curtime - startTime;

		for ( int i = 0; i < nSoundClips; ++i )
		{
			CDmeSoundClip *pSoundClip = selectedSoundClips[ i ];
			if ( !pSoundClip )
				continue;

			m_soundsToStart.Insert( SoundClipTrackInfo_t( pSoundClip, timeOffset ) );
		}

		PlaySoundClips( curtime );
	}

	CUtlVector< CDmeChannelsClip* > selectedChannelsClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedChannelsClips );
	int nChannelsClips = selectedChannelsClips.Count();
	for ( int i = 0; i < nChannelsClips; ++i )
	{
		CDmeChannelsClip *pChannelsClip = selectedChannelsClips[ i ];
		if ( !pChannelsClip )
			continue;

		int nCount = pChannelsClip->m_Channels.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[i];
			CDmElement *pTarget = pChannel->GetToElement();
			if ( pTarget->IsA<CDmeGameTempEnt>() )
			{
				CDmeGameTempEnt* pTempEnt = static_cast<CDmeGameTempEnt*>( pTarget );
				pTempEnt->TriggerTempEnt();
				continue;
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Frames the current selected clips to exactly fit in the window
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnKBFrameClips()
{
	if ( !m_pDoc )
		return;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	DmeTime_t minTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
	DmeTime_t maxTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );

	// Find min/max selected clips of appropriate type, of if none selected, get min/max total time
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	if ( selected.Count() > 0 )
	{
		minTime = m_pDoc->FromCurrentMediaTime( selected[ 0 ]->GetStartTime(), false );
		maxTime = m_pDoc->FromCurrentMediaTime( selected[ selected.Count() - 1 ]->GetEndTime(), false );
	}

	SetTimeRange( minTime, maxTime );
}

//-----------------------------------------------------------------------------
// Bump clips forward and back with the keyboard
//-----------------------------------------------------------------------------

void BumpClips( CUtlVector< CDmeClip * > &clips, DmeTime_t delta )
{
	int nClips = clips.Count();
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeClip *pClip = clips[ i ];
		if ( !pClip || pClip->IsA< CDmeFilmClip >() )
			continue;

		pClip->SetStartTime( pClip->GetStartTime() + delta );
	}
}
/*
void CClipEditorTimelinePage::OnKBBumpClipBack()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bump Clip Back" );

	DmeFramerate_t frameRate = m_pDoc->GetFrameRate();
	frameRate *= 4;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	BumpClips( selected, -DmeTime_t( 1, frameRate ) );
}
*/
void CClipEditorTimelinePage::OnKBBumpClipBackFrame()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bump Clip Back 1 Frame" );

	DmeFramerate_t frameRate = m_pDoc->GetFrameRate();

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	BumpClips( selected, -DmeTime_t( 1, frameRate ) );
}
/*
void CClipEditorTimelinePage::OnKBBumpClipFwd()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bump Clip Forward" );

	DmeFramerate_t frameRate = m_pDoc->GetFrameRate();
	frameRate *= 4;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	BumpClips( selected, DmeTime_t( 1, frameRate ) );
}
*/
void CClipEditorTimelinePage::OnKBBumpClipFwdFrame()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bump Clip Forward 1 Frame" );

	DmeFramerate_t frameRate = m_pDoc->GetFrameRate();

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	BumpClips( selected, DmeTime_t( 1, frameRate ) );
}

DmeTime_t CClipEditorTimelinePage::GetPrevTimeSelectionTime( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, DmeTime_t time, DmeTime_t duration )
{
	if ( duration == DMETIME_ZERO )
		return time; // keep time selection of zero duration

	CDmeBookmark *pBookmark = GetBookmarkBeforeTime( bookmarks, pFilmClip, time );
	if ( !pBookmark )
	{
		if ( duration == DMETIME_MAXTIME )
		{
			// Get "leftmost" pixel (this is clamped to window bounds
			int nMinPixel = GetPixelForTime( DMETIME_MINTIME );
			DmeTime_t tMinPixel = GetTimeForPixel( nMinPixel );
			if ( tMinPixel < time )
			{
				return tMinPixel;
			}
			return time - DmeTime_t( 1 );
		}
		return time - duration; // keep time selection duration if no prior bookmark
	}

	return FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ); // set selection start to prior bookmark
}

DmeTime_t CClipEditorTimelinePage::GetNextTimeSelectionTime( CDmaElementArray< CDmeBookmark > &bookmarks, CDmeFilmClip *pFilmClip, DmeTime_t time, DmeTime_t duration )
{
	if ( duration == DMETIME_ZERO )
		return time; // keep time selection of zero duration

	CDmeBookmark *pBookmark = GetBookmarkAfterTime( bookmarks, pFilmClip, time );
	if ( !pBookmark )
	{
		if ( duration == DMETIME_MAXTIME )
		{
			// Get "rightmost" pixel (this is clamped to window bounds
			int nMaxPixel = GetPixelForTime( DMETIME_MAXTIME );
			// Now convert that back to time at right edge
			DmeTime_t tMaxPixel = GetTimeForPixel( nMaxPixel );
			if ( tMaxPixel > time )
			{
				return tMaxPixel;
			}
			return time + DmeTime_t( 1 );
		}
		return time + duration; // keep time selection duration if no following bookmark
	}

	return FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ); // set selection start to following bookmark
}

void CClipEditorTimelinePage::CenterZeroDurationTimeSelectionOnBookmark( CDmeBookmark *pClosest )
{
	COMPILE_TIME_ASSERT( TS_TIME_COUNT == 4 );
	DmeTime_t selectionTimes[ TS_TIME_COUNT ];

	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );

	CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
	pTimeSelection->GetTimeSelectionTimes( m_pDoc->GetTime(), selectionTimes );

	bool bInfinite[ 2 ];
	pTimeSelection->GetInfinite( bInfinite ); 
		
	DmeTime_t rampUpDuration        = selectionTimes[ 1 ] - selectionTimes[ 0 ];
	DmeTime_t fallOffDuration       = selectionTimes[ 3 ] - selectionTimes[ 2 ];

	DmeTime_t time = FromBookmarkLocalTime( pClosest->GetTime(), pFilmClip );
	
	selectionTimes[ 1 ] = selectionTimes[ 2 ] = time;

	selectionTimes[ 3 ] = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ 2 ], fallOffDuration );
	selectionTimes[ 0 ] = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ 1 ], rampUpDuration );

	if ( bInfinite[ 0 ] )
	{
		selectionTimes[ 0 ] = selectionTimes[ 1 ] = DMETIME_MINTIME;
	}
	if ( bInfinite[ 1 ] )
	{
		selectionTimes[ 2 ] = selectionTimes[ 3 ] = DMETIME_MAXTIME;
	}
	SetTimeSelectionTimes( time, selectionTimes );

	m_pDoc->JumpToTime( time );

	UpdateTimeSelection();
}

bool CClipEditorTimelinePage::ShouldAutoFalloffToBookmarks()
{
	return m_bAutoFalloffToBookmarks && m_pAnimSetOverlay->IsVisible() && ( g_pMovieMaker->GetTimeSelectionModeType() == CIFMTool::MODE_ATTACHED );
}

bool CClipEditorTimelinePage::AutoFalloffToBookmarks( DmeTime_t newTime )
{
	Assert( ShouldAutoFalloffToBookmarks() );

	DmeTime_t selectionTimes[ TS_TIME_COUNT ];
	GetTimeSelectionTimes( newTime, selectionTimes );

	selectionTimes[ TS_LEFT_HOLD ] = selectionTimes[ TS_RIGHT_HOLD ] = newTime;
	if ( AutoFalloffToBookmarks( selectionTimes ) )
	{
		SetTimeSelectionTimes( newTime, selectionTimes );
		return true;
	}

	return false;
}

bool CClipEditorTimelinePage::AutoFalloffToBookmarks( DmeTime_t selectionTimes[ TS_TIME_COUNT ] )
{
	Assert( ShouldAutoFalloffToBookmarks() );
	if ( !ShouldAutoFalloffToBookmarks() )
		return false;

	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks || ( m_pActiveToolPanel != m_pAnimSetOverlay ) )
		return false;

	if ( pBookmarks->Count() <= 0 )
		return false;

	CDmeBookmark *pPrev = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, selectionTimes[ TS_LEFT_HOLD  ] );
	CDmeBookmark *pNext = GetBookmarkAfterTime ( *pBookmarks, pFilmClip, selectionTimes[ TS_RIGHT_HOLD ] );

	selectionTimes[ TS_LEFT_FALLOFF  ] = pPrev ? FromBookmarkLocalTime( pPrev->GetTime(), pFilmClip ) : selectionTimes[ TS_LEFT_HOLD  ] - DmeTime_t( 1.0f );
	selectionTimes[ TS_RIGHT_FALLOFF ] = pNext ? FromBookmarkLocalTime( pNext->GetTime(), pFilmClip ) : selectionTimes[ TS_RIGHT_HOLD ] + DmeTime_t( 1.0f );

	CDmeTimeSelection *pTimeselection = g_pMovieMaker->GetTimeSelection();
	Assert( pTimeselection );
	if ( pTimeselection->IsInfinite( 0 ) )
	{
		selectionTimes[ TS_LEFT_FALLOFF ] = selectionTimes[ TS_LEFT_HOLD ] = DMETIME_MINTIME;
	}
	if ( pTimeselection->IsInfinite( 1 ) )
	{
		selectionTimes[ TS_RIGHT_FALLOFF ] = selectionTimes[ TS_RIGHT_HOLD ] = DMETIME_MAXTIME;
	}

	return true;
}

void CClipEditorTimelinePage::JumpToClosestBookmark( DmeTime_t time )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return;

	if ( m_pActiveToolPanel == m_pAnimSetOverlay )
	{
		COMPILE_TIME_ASSERT( TS_TIME_COUNT == 4 );
		DmeTime_t selectionTimes[ TS_TIME_COUNT ];
		CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
		if ( pTimeSelection->IsFullyInfinite() )
			return;

		DmeTime_t newTime = time;

		pTimeSelection->GetTimeSelectionTimes( m_pDoc->GetTime(), selectionTimes );

		bool bInfinite[ 2 ];
		pTimeSelection->GetInfinite( bInfinite ); 

		DmeTime_t rampUpDuration        = selectionTimes[ 1 ] - selectionTimes[ 0 ];
		DmeTime_t timeSelectionDuration = selectionTimes[ 2 ] - selectionTimes[ 1 ];
		bool bEitherInfinite = false;
		if ( bInfinite[ 0 ] || bInfinite[ 1 ] )
		{
			timeSelectionDuration = DMETIME_MAXTIME;
			bEitherInfinite = true;
		}

		DmeTime_t fallOffDuration       = selectionTimes[ 3 ] - selectionTimes[ 2 ];

		if ( timeSelectionDuration == DMETIME_ZERO )
		{
			CDmeBookmark *pClosest = GetBookmarkAtTime( newTime, DMETIME_MAXTIME );
			if ( !pClosest )
			{
				SetHeadTime( time );
				return;
			}

			newTime = FromBookmarkLocalTime( pClosest->GetTime(), pFilmClip );
			selectionTimes[ 1 ] = selectionTimes[ 2 ] = newTime;
		}
		else
		{
			CDmeBookmark *pCurrent = GetBookmarkAtTime( newTime );
			CDmeBookmark *pBefore = GetBookmarkBeforeTime( newTime );
			CDmeBookmark *pAfter = pCurrent ? pCurrent : GetBookmarkAfterTime( newTime );
			if ( !pBefore && !pAfter )
			{
				SetHeadTime( newTime );
				return;
			}
			if ( !pBefore )
			{
				selectionTimes[ 2 ] = FromBookmarkLocalTime( pAfter ->GetTime(), pFilmClip );
				selectionTimes[ 1 ] = selectionTimes[ 2 ] - ( bEitherInfinite ? DMETIME_ZERO : timeSelectionDuration );
			}
			else if ( !pAfter )
			{
				selectionTimes[ 1 ] = FromBookmarkLocalTime( pBefore->GetTime(), pFilmClip );
				selectionTimes[ 2 ] = selectionTimes[ 1 ] + ( bEitherInfinite ? DMETIME_ZERO : timeSelectionDuration );
			}
			else
			{
				selectionTimes[ 1 ] = FromBookmarkLocalTime( pBefore->GetTime(), pFilmClip );
				selectionTimes[ 2 ] = FromBookmarkLocalTime( pAfter ->GetTime(), pFilmClip );
			}

			newTime = ( selectionTimes[ 1 ] + selectionTimes[ 2 ] ) / 2;
		}

		selectionTimes[ 3 ] = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ 2 ], fallOffDuration );
		selectionTimes[ 0 ] = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ 1 ], rampUpDuration );

		if ( bInfinite[ 0 ] )
		{
			selectionTimes[ TS_LEFT_FALLOFF ] = selectionTimes[ TS_LEFT_HOLD ] = DMETIME_MINTIME;
			newTime = selectionTimes[ TS_RIGHT_HOLD ];
		}

		if ( bInfinite[ 1 ] )
		{
			selectionTimes[ TS_RIGHT_FALLOFF ] = selectionTimes[ TS_RIGHT_HOLD ] = DMETIME_MAXTIME;
			newTime = selectionTimes[ TS_LEFT_HOLD ];
		}

		if ( newTime < -DmeTime_t( DMETIME_MAXTIME ) / 2 ||
			 newTime > DmeTime_t( DMETIME_MAXTIME / 2 ) )
		{
			Assert( 0 );
		}

		SetTimeSelectionTimes( newTime, selectionTimes );
		SetHeadTime( newTime );
	}
	else
	{
		CDmeBookmark *pBookmark = GetBookmarkAtTime( time, DMETIME_MAXTIME );
		if ( !pBookmark )
		{
			SetHeadTime( time );
			return;
		}

		SetHeadTime( FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ) );
	}
}

void CClipEditorTimelinePage::AdvanceBookMark( bool bForward, bool bStepping, bool bHalfBookmark, CDmaElementArray< CDmeBookmark > *pBookmarks, CDmeFilmClip *pFilmClip )
{
	CDmeBookmark *pBookmark = NULL;

	// Make sure there are actually bookmarks, if not do nothing.
	if ( pBookmarks == NULL )
		return;

	if ( pBookmarks->Count() <= 0 )
		return;

	CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
	if ( !pTimeSelection )
		return;


	DmeTime_t curtime = m_pDoc->GetTime();

	bool bInfinite[ 2 ];
	pTimeSelection->GetInfinite( bInfinite ); 
	bool bEitherInfinite = bInfinite[ 0 ] || bInfinite[ 1 ];

	if ( bForward )
	{
		pBookmark = GetBookmarkAfterTime( *pBookmarks, pFilmClip, curtime );
		if ( !pBookmark && !bEitherInfinite )
		{
			pBookmark = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, DMETIME_MINTIME );
		}
	}
	else
	{
		pBookmark = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, curtime );
		if ( !pBookmark && !bEitherInfinite )
		{
			pBookmark = GetBookmarkAfterTime( *pBookmarks, pFilmClip, DMETIME_MINTIME );
		}
	}

	COMPILE_TIME_ASSERT( TS_TIME_COUNT == 4 );
	DmeTime_t saveTimes[ TS_TIME_COUNT ];
	pTimeSelection->GetTimeSelectionTimes( curtime, saveTimes );

	DmeTime_t selectionTimes[ TS_TIME_COUNT ];
	for ( int i = 0 ; i < TS_TIME_COUNT; ++i )
	{
		selectionTimes[ i ] = saveTimes[ i ];
	}

	DmeTime_t rampUpDuration        = selectionTimes[ 1 ] - selectionTimes[ 0 ];
	DmeTime_t timeSelectionDuration = selectionTimes[ 2 ] - selectionTimes[ 1 ];
	DmeTime_t fallOffDuration       = selectionTimes[ 3 ] - selectionTimes[ 2 ];

	if ( bInfinite[ 0 ] )
	{
		rampUpDuration = DMETIME_ZERO;
		timeSelectionDuration = DMETIME_MAXTIME;
	}
	if ( bInfinite[ 1 ] )
	{
		fallOffDuration = DMETIME_ZERO;
		timeSelectionDuration = DMETIME_MAXTIME;
	}

	if ( bHalfBookmark )
	{
		// See if we're already centered on a bookmark time
		CDmeBookmark *prev = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, curtime );
		CDmeBookmark *next = GetBookmarkAfterTime( *pBookmarks, pFilmClip, curtime );
		CDmeBookmark *center = GetBookmarkAtTime( *pBookmarks, pFilmClip, curtime );
	

		// If both falloff times are on a bookmark then we can jump to the next bookmark
		bool bOnHalfBookmark = false;
		bool bPrevIsOnLeftFalloff = ( prev && FromBookmarkLocalTime( prev->GetTime(), pFilmClip ) == selectionTimes[ TS_LEFT_FALLOFF ] ) ? true : false;
		bool bNextIsOnRightFalloff = ( next && FromBookmarkLocalTime( next->GetTime(), pFilmClip ) == selectionTimes[ TS_RIGHT_FALLOFF ] ) ? true : false;

		if ( ( bPrevIsOnLeftFalloff || bInfinite[ 0 ] ) && 
			 ( bNextIsOnRightFalloff || bInfinite[ 1 ] ) ) 
		{
			bOnHalfBookmark = true;
		}

		bool bOnFullBookmark = false;
		if ( bOnHalfBookmark &&
			center &&
			FromBookmarkLocalTime( center->GetTime(), pFilmClip ) == selectionTimes[ TS_LEFT_HOLD ] &&
			selectionTimes[ TS_LEFT_HOLD ] == selectionTimes[ TS_RIGHT_HOLD ] )
		{
			bOnFullBookmark = true;
		}

		if ( !bOnHalfBookmark && prev && next )
		{
			pBookmark = bForward ? prev : next;
		}
		else if ( bOnFullBookmark && 
			center != prev && 
			center != next )
		{
			pBookmark = center;
		}

		// Do nothing if there is not previous of next bookmark
		if ( pBookmark == NULL )
			return;

		if ( bForward )
		{
			selectionTimes[ TS_LEFT_FALLOFF ] = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
			CDmeBookmark *pNextBookmark = GetBookmarkAfterTime( *pBookmarks, pFilmClip, selectionTimes[ TS_LEFT_FALLOFF ] );
			if ( !pNextBookmark )
				return;
			selectionTimes[ TS_RIGHT_FALLOFF ] = FromBookmarkLocalTime( pNextBookmark->GetTime(), pFilmClip );
		}
		else
		{
			selectionTimes[ TS_RIGHT_FALLOFF ] = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
			CDmeBookmark *pPrevBookmark = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, selectionTimes[ TS_RIGHT_FALLOFF ] );
			if ( !pPrevBookmark )
				return;
			selectionTimes[ TS_LEFT_FALLOFF ] = FromBookmarkLocalTime( pPrevBookmark->GetTime(), pFilmClip );
		}

		selectionTimes[ TS_LEFT_HOLD ] = selectionTimes[ TS_RIGHT_HOLD ] = ( ( selectionTimes[ TS_LEFT_FALLOFF ] + selectionTimes[ TS_RIGHT_FALLOFF ] ) * 0.5f );
	}
	else
	{
		bool bLeftWedge = false;
		bool bRightWedge = false;
		if ( timeSelectionDuration == DMETIME_ZERO )
		{
			bLeftWedge = rampUpDuration != DMETIME_ZERO && fallOffDuration == DMETIME_ZERO;
			bRightWedge = rampUpDuration == DMETIME_ZERO && fallOffDuration != DMETIME_ZERO;
		}

		// Right wedge looks like:
		//
		//  ++
		//  ++++++++++
		//  ++++++++++++++

		// Left wedge looks like
		//
		//              ++
		//      ++++++++++
		//  ++++++++++++++
		//
		if ( bForward )
		{
			if ( !pBookmark && !bLeftWedge )
				return; // there are no bookmarks!

			if ( bRightWedge )
			{
				// Become a left wedge in the same "block"
				DmeTime_t endTime = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
				DmeTime_t startTime = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, endTime, fallOffDuration );
				selectionTimes[ TS_LEFT_HOLD ] = endTime;
				selectionTimes[ TS_RIGHT_HOLD ] = endTime;
				selectionTimes[ TS_RIGHT_FALLOFF ] = endTime;
				selectionTimes[ TS_LEFT_FALLOFF ] = startTime;

				//Msg( "forward, left wedge, same block %f %f\n", startTime.GetSeconds(), endTime.GetSeconds() );

			}
			else if ( bLeftWedge )
			{
				DmeTime_t startTime = selectionTimes[ TS_RIGHT_FALLOFF ]; // go from previous right edge to end of current shot
				DmeTime_t endTime = m_pDoc->GetCurrentClip()->GetEndTime();

				if ( pBookmark )
				{
					// Become a right wedge in the next "block"
					endTime = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
					startTime = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, endTime, rampUpDuration );
				}

				selectionTimes[ TS_LEFT_FALLOFF ] = startTime;
				selectionTimes[ TS_LEFT_HOLD ] = startTime;
				selectionTimes[ TS_RIGHT_HOLD ] = startTime;
				selectionTimes[ TS_RIGHT_FALLOFF ] = endTime;

				//Msg( "forward, right wedge, next block %f %f\n", startTime.GetSeconds(), endTime.GetSeconds() );
			}
			else
			{
				selectionTimes[ TS_LEFT_HOLD ] = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
				selectionTimes[ TS_LEFT_FALLOFF ] = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_LEFT_HOLD ], rampUpDuration );
				selectionTimes[ TS_RIGHT_HOLD ] = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_LEFT_HOLD ], timeSelectionDuration );
				selectionTimes[ TS_RIGHT_FALLOFF ] = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_RIGHT_HOLD ], fallOffDuration );

				if ( bInfinite[ 0 ] )
				{
					selectionTimes[ TS_RIGHT_FALLOFF ] = selectionTimes[ TS_RIGHT_HOLD ];
					selectionTimes[ TS_RIGHT_HOLD ] = selectionTimes[ TS_LEFT_HOLD ];
				}
			}
		}
		else
		{
			if ( !pBookmark )
				return; // there are no bookmarks!

			if ( bRightWedge )
			{
				DmeTime_t startTime = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
				DmeTime_t endTime = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, startTime, fallOffDuration );

				if ( startTime == selectionTimes[ TS_RIGHT_FALLOFF ] )
				{
					return;
				}

				// Already at the beginning
				if ( startTime == selectionTimes[ TS_LEFT_FALLOFF ] &&
					 endTime == selectionTimes[ TS_RIGHT_FALLOFF ] )
				{
					endTime = startTime;
					startTime = DMETIME_ZERO;
				}

				// Become a left wedge in the previous "block"
				selectionTimes[ TS_LEFT_FALLOFF ] = startTime;
				selectionTimes[ TS_LEFT_HOLD ] = endTime;
				selectionTimes[ TS_RIGHT_HOLD ] = endTime;
				selectionTimes[ TS_RIGHT_FALLOFF ] = endTime;

				//Msg( "backward, left wedge, previous block %f %f\n", startTime.GetSeconds(), endTime.GetSeconds() );
			}
			else if ( bLeftWedge )
			{
				// Become a right wedge in the same "block"
				DmeTime_t startTime = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
				DmeTime_t endTime = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, startTime, rampUpDuration );

				if ( startTime == selectionTimes[ TS_RIGHT_FALLOFF ] )
				{
					return;
				}
				selectionTimes[ TS_LEFT_FALLOFF ] = startTime;
				selectionTimes[ TS_LEFT_HOLD ] = startTime;
				selectionTimes[ TS_RIGHT_HOLD ] = startTime;
				selectionTimes[ TS_RIGHT_FALLOFF ] = endTime;

				//Msg( "backward, right wedge, same block %f %f\n", startTime.GetSeconds(), endTime.GetSeconds() );
			}
			else
			{
				selectionTimes[ TS_RIGHT_HOLD ] = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
				selectionTimes[ TS_RIGHT_FALLOFF ] = GetNextTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_RIGHT_HOLD ], fallOffDuration );
				selectionTimes[ TS_LEFT_HOLD ] = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_RIGHT_HOLD ], timeSelectionDuration );
				selectionTimes[ TS_LEFT_FALLOFF ] = GetPrevTimeSelectionTime( *pBookmarks, pFilmClip, selectionTimes[ TS_LEFT_HOLD ], rampUpDuration );

				if ( bInfinite[ 1 ] )
				{
					selectionTimes[ TS_LEFT_FALLOFF ] = selectionTimes[ TS_LEFT_HOLD ];
					selectionTimes[ TS_LEFT_HOLD ] = selectionTimes[ TS_RIGHT_HOLD ];
				}
			}
		}
	}

	DmeTime_t headTime = ( selectionTimes[ TS_LEFT_HOLD ] + selectionTimes[ TS_RIGHT_HOLD ] ) / 2;
	DmeTime_t saveHead = headTime;

	if ( bInfinite[ 0 ] )
	{
		headTime = selectionTimes[ TS_RIGHT_HOLD ];
		selectionTimes[ TS_LEFT_HOLD ] = selectionTimes[ TS_LEFT_FALLOFF ] = DMETIME_MINTIME;
	}
	
	if ( bInfinite[ 1 ] )
	{
		headTime = selectionTimes[ TS_LEFT_HOLD ];
		selectionTimes[ TS_RIGHT_HOLD ] = selectionTimes[ TS_RIGHT_FALLOFF ] = DMETIME_MAXTIME;
	}

	if ( bInfinite[ 0 ] && bInfinite[ 1 ] )
	{
		headTime = saveHead;
	}

	SetTimeSelectionTimes( headTime, selectionTimes );
	m_pDoc->JumpToTime( headTime, bStepping );
	UpdateTimeSelection();
}

void CClipEditorTimelinePage::OnPrevBookmarkHelper( bool bStepping, bool bHalfBookmark /*= false*/ )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return;

	if ( m_pActiveToolPanel == m_pAnimSetOverlay )
	{
		AdvanceBookMark( false, bStepping, bHalfBookmark, pBookmarks, pFilmClip );
	}
	else if ( !bHalfBookmark )
	{
		CDmeBookmark *pBookmark = GetBookmarkBeforeTime( *pBookmarks, pFilmClip, m_pDoc->GetTime() );
		if ( !pBookmark )
			return;

		m_pDoc->JumpToTime( FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ), bStepping );
	}
}

void CClipEditorTimelinePage::OnNextBookmarkHelper( bool bStepping, bool bHalfBookmark /*= false*/ )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return;

	if ( m_pActiveToolPanel == m_pAnimSetOverlay )
	{
		AdvanceBookMark( true, bStepping, bHalfBookmark, pBookmarks, pFilmClip );
	}
	else if ( !bHalfBookmark )
	{
		CDmeBookmark *pBookmark = GetBookmarkAfterTime( *pBookmarks, pFilmClip, m_pDoc->GetTime() );
		if ( !pBookmark )
			return;

		m_pDoc->JumpToTime( FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip ), bStepping );
	}
}

void CClipEditorTimelinePage::OnKBPrevBookmark()
{
	OnPrevBookmarkHelper( false );
}

void CClipEditorTimelinePage::OnKBNextBookmark()
{
	OnNextBookmarkHelper( false );
}

void CClipEditorTimelinePage::OnKBScrubPrevBookmark()
{
	OnPrevBookmarkHelper( true );
}

void CClipEditorTimelinePage::OnKBScrubNextBookmark()
{
	OnNextBookmarkHelper( true );
}

void CClipEditorTimelinePage::OnKBScrubPrevHalfBookmark()
{
	OnPrevBookmarkHelper( true, true );
}

void CClipEditorTimelinePage::OnKBScrubNextHalfBookmark()
{
	OnNextBookmarkHelper( true, true );
}

void CClipEditorTimelinePage::DeleteSelectedBookmarks( CDmaElementArray< CDmeBookmark > &bookmarks )
{
	int nBookmarks = bookmarks.Count();
	for ( int i = nBookmarks - 1; i >= 0; --i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];

		if ( m_selectedBookmarks.FindAndRemove( pBookmark->GetHandle() ) )
		{
			if ( m_pActiveToolPanel == m_pGraphEditorPanel )
			{
				m_pGraphEditorPanel->RemoveBookmark( pBookmark );
			}
			bookmarks.FastRemove( i );
		}
	}
}

bool CClipEditorTimelinePage::OnDeleteBookmarks()
{
	if ( m_selectedBookmarks.GetSelectionCount() == 0 )
		return false;

	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	GetBookmarks( pBookmarks );
	if ( !pBookmarks || pBookmarks->Count() == 0 )
		return false;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Bookmarks" );

	DeleteSelectedBookmarks( *pBookmarks );
	return true;
}

bool CClipEditorTimelinePage::OnCopyBookmarks( bool bCut )
{
	int nBookmarks = m_selectedBookmarks.GetSelectionCount();
	if ( nBookmarks == 0 )
		return false;

	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return false;

	CUtlVector< KeyValues * > list( 0, nBookmarks );
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = m_selectedBookmarks.GetSelection( i );
		if ( !pBookmark )
			continue;

		DmeTime_t globalTime = FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );

		KeyValues *pData = new KeyValues( "Clipboard" );
		AddStandardElementKeys( pData, pBookmark );
		SetDmeTimeKeyValue( pData, "globalTime", globalTime );
		list.AddToTail( pData );
	}

	if ( list.Count() == 0 )
		return false;

	g_pDataModel->SetClipboardData( list );

	if ( bCut )
	{
		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Cut Bookmarks" );
		DeleteSelectedBookmarks( *pBookmarks );
	}

	return true;
}

bool CClipEditorTimelinePage::OnPasteBookmarks( bool bCopy /*= true*/ )
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return false;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Paste Bookmarks" );

	bool bBookmarksPasted = false;

	CUtlVector< KeyValues * > list;
	g_pDataModel->GetClipboardData( list );
	int nItems = list.Count();
	for ( int i = 0; i < nItems; ++i )
	{
		KeyValues *pData = list[ i ];
		CDmeBookmark *pBookmark = GetElementKeyValue< CDmeBookmark >( pData, "dmeelement" );
		if ( !pBookmark )
			continue;

		if ( bCopy )
		{
			pBookmark = pBookmark->Copy();
			DmeTime_t globalTime = GetDmeTimeKeyValue( pData, "globalTime", DMETIME_INVALID );
			if ( globalTime != DMETIME_INVALID )
			{
				DmeTime_t localTime = ToBookmarkLocalTime( globalTime, pFilmClip );
				pBookmark->SetTime( localTime );
			}
		}

		pBookmarks->AddToTail( pBookmark );
		if ( m_pActiveToolPanel == m_pGraphEditorPanel )
		{
			m_pGraphEditorPanel->AddBookmark( pBookmark );
		}
		if ( !bBookmarksPasted )
		{
			m_selectedBookmarks.ClearSelection();
		}
		m_selectedBookmarks.AddToSelection( pBookmark->GetHandle() );

		bBookmarksPasted = true;
	}

	if ( !bBookmarksPasted )
	{
		guard.Abort();
	}

	return bBookmarksPasted;
}

void CClipEditorTimelinePage::OnKBDelete()
{
	if ( OnDeleteBookmarks() )
		return;

	if ( !m_pAnimSetOverlay->IsVisible() )
	{
		BaseClass::OnKBRemoveClipRight();
	}
}

void CClipEditorTimelinePage::OnKBBackspace()
{
	if ( OnDeleteBookmarks() )
		return;

	if ( !m_pAnimSetOverlay->IsVisible() )
	{
		BaseClass::OnKBRemoveClipLeft();
	}
}

CDmeBookmark* CClipEditorTimelinePage::AddBookmarkAtTime( CDmaElementArray< CDmeBookmark > *pBookmarks, CDmeFilmClip *pFimClip, DmeTime_t time )
{
	if ( pBookmarks == NULL )
		return NULL;

	CDmeBookmark *pBookmark = GetBookmarkAtTime( *pBookmarks, pFimClip, time );
	if ( pBookmark != NULL )
	{
		// For the graph editor we want to make sure the bookmark is added to all active curves, it may already
		// be at this time because it is one one or more active curves but not necessarily all of them.
		if ( m_pActiveToolPanel == m_pGraphEditorPanel )
		{
			m_pGraphEditorPanel->AddBookmark( pBookmark );
		}
		return pBookmark;
	}

	// Don't allow placement of bookmarks in graph editor mode when there are no selected controls
	if ( m_pActiveToolPanel == m_pGraphEditorPanel )
	{
		if ( m_pGraphEditorPanel->GetGraphEditor().GetNumActiveCurves() <= 0 )
			return NULL;
	}

	pBookmark = CreateElement< CDmeBookmark >( "bookmark", pBookmarks->GetOwner()->GetFileId() );
	pBookmark->SetTime( ToBookmarkLocalTime( time, pFimClip ) );
	MakeElementNameUnique( pBookmark, pBookmarks->Get() );
	pBookmarks->AddToTail( pBookmark );		
	if ( m_pActiveToolPanel == m_pGraphEditorPanel )
	{
		m_pGraphEditorPanel->AddBookmark( pBookmark );
	}

	return pBookmark;
}

void CClipEditorTimelinePage::OnAddBookmarkAtHead()
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Bookmark At Head" );

	AddBookmarkAtTime( pBookmarks, pFilmClip, m_pDoc->GetTime() );
}

void CClipEditorTimelinePage::OnAddBookmarksAtTimeSelection()
{
	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = GetBookmarks( pBookmarks );
	if ( !pBookmarks || ( m_pActiveToolPanel != m_pAnimSetOverlay ) )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Bookmarks At Time Selection" );

	DmeTime_t selectionTimes[ TS_TIME_COUNT ];
	GetTimeSelectionTimes( m_pDoc->GetTime(), selectionTimes );

	CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();

	for ( int i = 0; i < TS_TIME_COUNT; ++i )
	{
		int side = i / 2;
		if ( pTimeSelection->IsInfinite( side ) )
			continue;

		AddBookmarkAtTime( pBookmarks, pFilmClip, selectionTimes[ i ] );
	}
}

//-----------------------------------------------------------------------------
// Cut clips from timeline
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnCut()
{
	if ( OnCopyBookmarks( true ) )
		return;

	OnCopy();

	// Mimic hitting the delete key
	OnKBRemoveClipRight();
}


//-----------------------------------------------------------------------------
// Copy clips from timeline
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnCopy()
{
	if ( OnCopyBookmarks() )
		return;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected, false );
	int c = selected.Count();
	if ( c == 0 )
		return;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	CUtlVector< KeyValues * > list;

	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pClip = selected[i];
		CDmeTrackGroup *pTrackGroup = NULL;
		CDmeTrack *pTrack = pCurrentClip->FindTrackForClip( pClip, &pTrackGroup );
		if ( pTrack == NULL )
			continue;

		if ( !pTrackGroup || !pTrackGroup->IsVisible() || pTrackGroup->IsMinimized() )
			continue;

		KeyValues *pData = new KeyValues( "Clipboard" );
		AddStandardElementKeys( pData, pClip );
		list.AddToTail( pData );
	}	

	if ( list.Count() > 0 )
	{
		g_pDataModel->SetClipboardData( list );
	}
}


//-----------------------------------------------------------------------------
// Paste clips into trackgroup under the mouse
//-----------------------------------------------------------------------------
void CClipEditorTimelinePage::OnPaste()
{
	if ( OnPasteBookmarks() )
		return;

	CClipTimeline *pClipTimeline = m_pSplitter->GetClipTimelineUnderCursor();
	if ( !pClipTimeline )
		return;

	pClipTimeline->PasteInto( false );
}

void CClipEditorTimelinePage::OnPasteReference()
{
	if ( OnPasteBookmarks() )
		return;

	CClipTimeline *pClipTimeline = m_pSplitter->GetClipTimelineUnderCursor();
	if ( !pClipTimeline )
		return;

	pClipTimeline->PasteInto( false );
}

void CClipEditorTimelinePage::OnDelete()
{
	// Mimic hitting the delete key
	OnKBRemoveClipRight();
}

void CClipEditorTimelinePage::OnEditDelete()
{
	// Mimic hitting the delete key
	OnKBRemoveClipRight();
}

void CClipEditorTimelinePage::OnDataChanged( KeyValues *pParams )
{
	int nNotifySource = pParams->GetInt( "source" );
	if ( nNotifySource == NOTIFY_SOURCE_TIMELINE )
	{
		PerformLayout();
		return;
	}

	m_pAnimSetOverlay->OnDataChanged( pParams );

	if ( !m_pDoc )
		return;

	CUtlVector< CClipTimeline* > timelines( 0, m_TimeLinePages.Count() );

	UpdateTimeLinePages( &timelines );

	int nUpdatedCount = timelines.Count();
	for ( int i = m_TimeLinePages.FirstInorder() ; i != m_TimeLinePages.InvalidIndex(); i = m_TimeLinePages.NextInorder( i ) )
	{
		CClipTimeline *pClipTimeline = static_cast< CClipTimeline * >( m_TimeLinePages[ i ].Get() );
		if ( !pClipTimeline )
			continue;

		int j;
		for ( j = 0; j < nUpdatedCount; ++j )
		{
			if ( timelines[j] == pClipTimeline )	
				break;
		}

		if ( j == nUpdatedCount )
		{
			pClipTimeline->OnDataChanged( pParams );
		}
	}
}

void CClipEditorTimelinePage::OnToggleBookmarksAttached()
{
	m_bBookmarksAttachedToData = !m_bBookmarksAttachedToData;
}



void CClipEditorTimelinePage::SetTimeSelection( DmeTime_t selectionTimes[ TS_TIME_COUNT ], bool bMoveHead )
{
	if ( !m_pDoc )
		return;

	if ( bMoveHead )
	{
		DmeTime_t headTime = ( selectionTimes[ 1 ] + selectionTimes[ 2 ] ) / 2;
		SetTimeSelectionTimes( headTime, selectionTimes );
		m_pDoc->JumpToTime( headTime, false );
	}
	else
	{
		SetTimeSelectionTimes( m_pDoc->GetTime(), selectionTimes );
	}

	UpdateTimeSelection();
}


void CClipEditorTimelinePage::UpdateTimeSelection()
{
	if ( m_pAnimSetOverlay )
	{
		m_pAnimSetOverlay->UpdateTimeSelection();
	}
}


void CClipEditorTimelinePage::OnToggleModificationLayer()
{
	if ( g_pChannelRecordingMgr )
	{
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->EnableModificationLayer( !g_pChannelRecordingMgr->IsModificationLayerEnabled() );
	}
}

void CClipEditorTimelinePage::OnToggleAutoKeyBookmarks()
{
	if ( !g_pMovieMaker )
		return;

	g_pMovieMaker->EnableAutoKeyBookmarksMode( !g_pMovieMaker->IsAutoKeyBookmarksModeEnabled() );
}

void CClipEditorTimelinePage::OnToggleAutoFalloffToBookmarks()
{
	m_bAutoFalloffToBookmarks = !m_bAutoFalloffToBookmarks;
}

void CClipEditorTimelinePage::OnSwitchBookmarkSet( int nActiveBookmarkSet )
{
	CDmeFilmClip *pFilmClip = GetBookmarkFilmClip();
	if ( !pFilmClip )
		return;

	CUndoScopeGuard sg( "Switch Active BookmarkSet" );

	pFilmClip->SetActiveBookmarkSetIndex( nActiveBookmarkSet );
}

void CClipEditorTimelinePage::OnCreateBookmarkSet()
{
	CDmeFilmClip *pFilmClip = GetBookmarkFilmClip();
	if ( !pFilmClip )
		return;

	InputDialog *pInputDialog = new InputDialog( this, "Create Bookmark Set", "Bookmark Set Name:", "bookmarkset" );
	KeyValues *pContextKeys = new KeyValues( "CreateBookmarkSet" );
	pInputDialog->SetSmallCaption( true );
	pInputDialog->SetMultiline( false );
	pInputDialog->DoModal( pContextKeys );
}

void CClipEditorTimelinePage::OnOpenEmptyTrackContextMenu()
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	if ( m_pDoc->GetClipStackDepth() > 1 )
	{
		m_hContextMenu->AddMenuItem( "#BxZoomOut", new KeyValues( "ZoomOut" ), this );
		m_hContextMenu->AddSeparator();
	}

	m_hContextMenu->AddMenuItem( "#create_trackgroup", new KeyValues( "CreateTrackGroup" ), this );
	m_hContextMenu->AddMenuItem( "#show_hide_trackgroups", new KeyValues( "ShowHideTrackGroup" ), this );
	m_hContextMenu->AddMenuItem( m_pDoc->IsHeadFixed() ? "#unlock_head" : "#lock_head", new KeyValues( "ToggleHeadFixed" ), this );
	if ( m_pAnimSetOverlay->IsVisible() && ( g_pMovieMaker->GetTimeSelectionModeType() == CIFMTool::MODE_ATTACHED ) )
	{
		m_hContextMenu->AddMenuItem( m_bAutoFalloffToBookmarks ? "#disable_autofalloff_bookmarks" : "#enable_autofalloff_bookmarks", new KeyValues( "ToggleAutoFalloffToBookmarks" ), this );
	}
	m_hContextMenu->AddMenuItem( m_bBookmarksAttachedToData ? "#detach_bookmarks_from_data" : "#attach_bookmarks_to_data", new KeyValues( "ToggleBookmarksAttached" ), this );
	m_hContextMenu->AddMenuItem( g_pMovieMaker->IsAutoKeyBookmarksModeEnabled() ? "#disable_autokey_bookmarks" : "#enable_autokey_bookmarks", new KeyValues( "ToggleAutoKeyBookmarks" ), this );

	if ( g_pChannelRecordingMgr )
	{
		m_hContextMenu->AddMenuItem( g_pChannelRecordingMgr->IsModificationLayerEnabled() ? "#disable_modification_layer" : "#enable_modification_layer", new KeyValues( "ToggleModificationLayer" ), this );
	}

	if ( IsAnimationSetOverlayVisible() )
	{
		m_hContextMenu->AddMenuItem( m_pAnimSetOverlay->ShouldDeleteAddSamples() ? "#disallow_delete_from_adding_samples" : "#allow_delete_to_add_samples", new KeyValues( "OnToggleDeleteAddsSamples" ), m_pAnimSetOverlay );
		m_hContextMenu->AddMenuItem( "#ResampleAtBookmarks", new KeyValues( "ResampleAtBookmarks" ), g_pMovieMaker->GetAnimationSetEditor() );
	}

	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get() );
}


CGraphEditor *CClipEditorTimelinePage::GetGraphEditor()
{	
	CGraphEditor *pGraphEditor = NULL;

	if ( m_pGraphEditorPanel )
	{
		pGraphEditor = &m_pGraphEditorPanel->GetGraphEditor();
	}

	return pGraphEditor;
}

// Overloaded
void CClipEditorTimelinePage::OnKBSelectAll()
{
	if ( IsAnimationSetOverlayVisible() )
	{
		m_pAnimSetOverlay->OnSelectAll();
		return;
	}

	BaseClass::OnKBSelectAll();
}

void CClipEditorTimelinePage::OnTimeSelectionInvert()
{
	if ( IsAnimationSetOverlayVisible() )
	{
		m_pAnimSetOverlay->OnTimeSelectionInvert();
	}
}