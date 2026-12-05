//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#include "cbase.h"
#include "TrackGroupSplitter.h"
#include <vgui/IScheme.h>
#include <vgui/Cursor.h>
#include <vgui/IBorder.h>
#include <vgui/iinput.h>
#include "tier1/keyvalues.h"
#include <limits.h>
#include "cliptimeline.h"
#include "vgui_controls/ExpandButton.h"
#include "vgui/mousecode.h"
#include "vgui/isurface.h"
#include "vgui_controls/checkbutton.h"
#include "vgui_controls/tooltip.h"
#include "clipeditortimelinepage.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


enum
{
	SPLITTER_HANDLE_HEIGHT = 4,
	SPLITTER_TRACKBAR_HEIGHT = 20,
};


//-----------------------------------------------------------------------------
// This class is the top border of each clip timeline
//-----------------------------------------------------------------------------
class CTrackGroupBar : public vgui::EditablePanel
{
public:
	DECLARE_CLASS_SIMPLE( CTrackGroupBar, vgui::EditablePanel );

	CTrackGroupBar( vgui::Panel *parent, CClipTimeline *pClipTimeLine );
	virtual ~CTrackGroupBar();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void OnMousePressed( MouseCode code );
	virtual void OnMouseDoublePressed( MouseCode code );
	virtual void OnMouseWheeled( int delta );
	virtual void OnCreateDragData( KeyValues *msg );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );
	virtual void OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels );
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );

	CClipTimeline *GetClipTimeLine() { return m_pClipTimeline; }
	CDmeTrackGroup* GetTrackGroup() { return m_pClipTimeline->GetTrackGroup(); }
	virtual void OnThink();							// called every frame before painting, but only if panel is visible

private:
	MESSAGE_FUNC_INT( OnExpanded, "Expanded", state );
	MESSAGE_FUNC_INT( OnCheckButtonChecked, "CheckButtonChecked", state );

	CTrackGroupSplitter *GetSplitter();
	
	vgui::ExpandButton *m_pExpand;
	vgui::Label *m_pTrackGroupName;
	vgui::CheckButton *m_pMuteBox;
	CClipTimeline *m_pClipTimeline;
};


CTrackGroupBar::CTrackGroupBar( vgui::Panel *parent, CClipTimeline *pClipTimeLine ) : BaseClass( parent, "TrackGroupBar" )
{
	CDmeTrackGroup *pTrackGroup = pClipTimeLine->GetTrackGroup();

	SetDragEnabled( true );
	SetDropEnabled( !pTrackGroup->IsFilmTrackGroup() );

	SetPaintBorderEnabled( true );
	m_pClipTimeline = pClipTimeLine;

	// NOTE: Using 'silent mode' avoid a bogus initial value set message
	// which incorrectly marks the document dirty when creating a new one
	m_pExpand = new ExpandButton( this, "ExpandButton" );
	m_pExpand->SetSilentMode( true );
	m_pExpand->SetDefaultBorder( NULL );
	m_pExpand->SetDepressedBorder( NULL );
	m_pExpand->SetKeyFocusBorder( NULL );
	m_pExpand->SetSelected( !pTrackGroup->IsMinimized() );
	m_pExpand->AddActionSignalTarget( this );
	m_pExpand->SetKeyBoardInputEnabled( false );
	m_pExpand->GetTooltip()->SetText( "#TrackBarGroup_Expand" );
	m_pExpand->GetTooltip()->SetTooltipFormatToSingleLine();
	m_pExpand->SetZPos( 1 );
	m_pExpand->SetSilentMode( false );

	m_pTrackGroupName = new Label( this, "TrackGroupName", pTrackGroup ? pTrackGroup->GetName() : "None" );
	m_pTrackGroupName->SetContentAlignment( Label::a_west );
	m_pTrackGroupName->SetMouseInputEnabled( false );

	m_pMuteBox = new CheckButton( this, "MuteCheck", "" );
	m_pMuteBox->AddActionSignalTarget( this );
	m_pMuteBox->SetKeyBoardInputEnabled( false );
	m_pMuteBox->GetTooltip()->SetText( "#TrackBarGroup_Mute" );
	m_pMuteBox->GetTooltip()->SetTooltipFormatToSingleLine();
	m_pMuteBox->DrawFocusBox( false );
	m_pMuteBox->SetZPos( 1 );
}

CTrackGroupBar::~CTrackGroupBar()
{
	m_pExpand->MarkForDeletion();
	m_pTrackGroupName->MarkForDeletion();
	m_pMuteBox->MarkForDeletion();
}

void CTrackGroupBar::OnThink()
{
	BaseClass::OnThink();
	 
	// Update trackgroup name
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	m_pTrackGroupName->SetText( pTrackGroup ? pTrackGroup->GetName() : "None" );

	// HACK: Silent mode prevents bogus initial button state messages
	// this is necessary because some buttons (but not Button itself) post signals in SetSelected
	m_pExpand->SetSilentMode( true );
	m_pMuteBox->SetSilentMode( true );

	// Make expand button match trackgroup state
	m_pExpand->SetVisible( !GetSplitter()->IsTrackGroupExpanded() );
	m_pExpand->SetSelected( !pTrackGroup->IsMinimized() );
	m_pMuteBox->SetSelected( !pTrackGroup->IsMute( ) );

	m_pExpand->SetSilentMode( false );
	m_pMuteBox->SetSilentMode( false );
}


//-----------------------------------------------------------------------------
// Gets owner splitter
//-----------------------------------------------------------------------------
inline CTrackGroupSplitter *CTrackGroupBar::GetSplitter()
{
	return assert_cast<CTrackGroupSplitter*>( GetParent() );
}

		
//-----------------------------------------------------------------------------
// What a drag!
//-----------------------------------------------------------------------------
void CTrackGroupBar::OnCreateDragData( KeyValues *msg )
{
	BaseClass::OnCreateDragData( msg );

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	Assert( pTrackGroup );
	AddStandardElementKeys( msg, pTrackGroup );
}


//-----------------------------------------------------------------------------
// Can we drop?
//-----------------------------------------------------------------------------
bool CTrackGroupBar::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	if ( GetSplitter()->IsTrackGroupExpanded() )
		return false;

	CDmeClip* pMyOwnerClip = GetTrackGroup()->GetOwnerClip();

	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( msglist[i], "dmeelement" );
		if ( pTrackGroup && !pTrackGroup->IsFilmTrackGroup() )
		{
			CDmeClip* pOwnerClip = pTrackGroup->GetOwnerClip();
			if ( !pOwnerClip || pMyOwnerClip == pOwnerClip )
				return true;
		}
	}
	return false;
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CTrackGroupBar::OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels )
{
	// Convert this panel's bounds to screen space
	int w, h;
	GetSize( w, h );
	 
	int x, y;
	x = 0;
	y = -SPLITTER_HANDLE_HEIGHT;
	LocalToScreen( x, y );

	surface()->DrawSetColor( GetDropFrameColor() );

	// Draw insertion point
	surface()->DrawFilledRect( x, y, x + w, y + SPLITTER_HANDLE_HEIGHT );
	surface()->DrawFilledRect( x,		  y - SPLITTER_HANDLE_HEIGHT, x + 2, y + 2*SPLITTER_HANDLE_HEIGHT );
	surface()->DrawFilledRect( x + w - 2, y - SPLITTER_HANDLE_HEIGHT, x + w, y + 2*SPLITTER_HANDLE_HEIGHT );
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CTrackGroupBar::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	CDmeTrackGroup *pMyTrackGroup = GetTrackGroup();
	CDmeClip *pMyOwnerClip = pMyTrackGroup->GetOwnerClip();

	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( msglist[i], "dmeelement" );
		if ( pTrackGroup && pTrackGroup != pMyTrackGroup && !pTrackGroup->IsFilmTrackGroup() )
		{
			CDmeClip* pOwnerClip = pTrackGroup->GetOwnerClip();
			if ( !pOwnerClip || pMyOwnerClip == pOwnerClip )
			{
				GetSplitter()->InsertTrackGroupBefore( pTrackGroup, pMyTrackGroup );
				break;
			}
		}
	}
}


void CTrackGroupBar::OnMouseWheeled( int delta )
{
	m_pClipTimeline->OnMouseWheeled( delta );
}

void CTrackGroupBar::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetBorder( pScheme->GetBorder( "TabBorder" ) );
	m_pExpand->SetFont( pScheme->GetFont( "Marlett", IsProportional() ) );

	HFont hFont = pScheme->GetFont( "DefaultSmall" );
	m_pTrackGroupName->SetFont( hFont );
}
 
void CTrackGroupBar::OnMouseDoublePressed( MouseCode code )
{
	BaseClass::OnMouseDoublePressed( code );

	if ( GetSplitter()->IsTrackGroupExpanded() )
		return;

	{
		CAppDisableUndoScopeGuard guard( "CTrackGroupBar::OnMouseDoublePressed", NOTIFY_SETDIRTYFLAG );
		CDmeTrackGroup *pTrackGroup = GetTrackGroup();
		pTrackGroup->SetMinimized( !pTrackGroup->IsMinimized() );
	}

	GetParent()->InvalidateLayout();
}

void CTrackGroupBar::OnCheckButtonChecked( int nState )
{ 
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	if ( !pTrackGroup )
		return;

	bool bMute = ( nState == 0 );
	bool bAll = input()->IsKeyDown( KEY_RSHIFT ) || input()->IsKeyDown( KEY_LSHIFT );
	if ( bAll || input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL ) )
	{
		CDmeClip *pClip = pTrackGroup->GetOwnerClip();
		if ( !pClip )
			return;

		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bAll ? ( bMute ? "Mute All TrackGroups" : "Unmute All TrackGroups" ) : "Unmute TrackGroup And Mute Others" );

		int nTrackGroups = pClip->GetTrackGroupCount();
		for ( int i = 0; i < nTrackGroups; ++i )
		{
			CDmeTrackGroup *pTG = pClip->GetTrackGroup( i );
			if ( !pTG )
				continue;

			pTG->SetMute( bAll ? bMute : pTG != pTrackGroup );
		}

		CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip );
		if ( pFilmClip )
		{
			CDmeTrackGroup *pTG = pFilmClip->GetFilmTrackGroup();
			if ( pTG )
			{
				pTG->SetMute( bAll ? bMute : pTG != pTrackGroup );
			}
		}

		GetParent()->InvalidateLayout(); // this is necessary to force the clicked button to the new state if different than the button expects
	}
	else
	{
		if ( pTrackGroup->IsMute() != bMute )
		{
			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bMute ? "Mute Track Group" : "Unmute Track Group" );
			pTrackGroup->SetMute( bMute );
		}
	}
}

void CTrackGroupBar::OnExpanded( int nState )
{
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	if ( !pTrackGroup )
		return;

	bool bMinimize = ( nState == 0 );
	bool bAll = input()->IsKeyDown( KEY_RSHIFT ) || input()->IsKeyDown( KEY_LSHIFT );
	if ( bAll || input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL ) )
	{
		CDmeClip *pClip = pTrackGroup->GetOwnerClip();
		if ( !pClip )
			return;

		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bAll ? ( bMinimize ? "Minimize All TrackGroups" : "Restore All TrackGroups" ) : "Restore TrackGroup And Minimize Others" );

		int nTrackGroups = pClip->GetTrackGroupCount();
		for ( int i = 0; i < nTrackGroups; ++i )
		{
			CDmeTrackGroup *pTG = pClip->GetTrackGroup( i );
			if ( !pTG )
				continue;

			pTG->SetMinimized( bAll ? bMinimize : pTG != pTrackGroup );
		}

		CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip );
		if ( pFilmClip )
		{
			CDmeTrackGroup *pTG = pFilmClip->GetFilmTrackGroup();
			if ( pTG )
			{
				pTG->SetMinimized( bAll ? bMinimize : pTG != pTrackGroup );
			}
		}

		GetParent()->InvalidateLayout();
	}
	else
	{
		if ( pTrackGroup->IsMinimized() != bMinimize )
		{
			{
				CAppDisableUndoScopeGuard guard( bMinimize ? "Minimize TrackGroup" : "Restore TrankGroup", NOTIFY_SETDIRTYFLAG );
				pTrackGroup->SetMinimized( bMinimize );
			}

			GetParent()->InvalidateLayout();
		}
	}
}

void CTrackGroupBar::OnMousePressed( MouseCode code )
{
	BaseClass::OnMousePressed( code );

	if ( code == MOUSE_RIGHT )
	{
		KeyValues *kv = new KeyValues( "OpenTrackContextMenu" );
		PostMessage( m_pClipTimeline, kv );
		return;
	}

	if ( code == MOUSE_LEFT )
	{
		KeyValues *kv = new KeyValues( "ClearSelection" );
		PostMessage( m_pClipTimeline, kv );
		return;
	}
}

void CTrackGroupBar::PerformLayout()
{ 
	BaseClass::PerformLayout();
		 
	m_pExpand->SetPos( 4, 4 );
	m_pExpand->SetSize( 16, 16 );

	m_pMuteBox->SetPos( 16 + 4 - 8, 4 - 7 );
	m_pMuteBox->SetSize( 28, 28 );

	m_pTrackGroupName->SetPos( 35, 2 );
	m_pTrackGroupName->SetSize( 150, 20 );
}


//-----------------------------------------------------------------------------
// CTrackGroupSplitter handle
//-----------------------------------------------------------------------------
class CTrackGroupSplitterHandle : public Panel
{
	DECLARE_CLASS_SIMPLE( CTrackGroupSplitterHandle, Panel );

public:
	CTrackGroupSplitterHandle( CTrackGroupSplitter *parent, const char *name, int nIndex );
	~CTrackGroupSplitterHandle();

	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void OnMousePressed( MouseCode code );
	virtual void OnMouseReleased( MouseCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseDoublePressed( MouseCode code );
	virtual void OnMouseCaptureLost();

	void SetIndex( int nIndex );

private:
	CTrackGroupSplitter *GetSplitter();

	int m_nIndex;
	bool m_bDragging;
};


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CTrackGroupSplitterHandle::CTrackGroupSplitterHandle( CTrackGroupSplitter *parent, const char *name, int nIndex ) : BaseClass( parent, name )
{
	int w, h;
	parent->GetSize( w, h );

	SetSize( w, SPLITTER_HANDLE_HEIGHT );
	SetCursor( vgui::dc_sizens );

	SetVisible( true );
	SetPaintBackgroundEnabled( false );
	SetPaintEnabled( false );
	SetPaintBorderEnabled( false );
	m_bDragging = false;
	m_nIndex = nIndex;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CTrackGroupSplitterHandle::~CTrackGroupSplitterHandle()
{
}


//-----------------------------------------------------------------------------
// Gets owner splitter
//-----------------------------------------------------------------------------
inline CTrackGroupSplitter *CTrackGroupSplitterHandle::GetSplitter()
{
	return assert_cast<CTrackGroupSplitter*>( GetParent() );
}

		
//-----------------------------------------------------------------------------
// Sets the index
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::SetIndex( int nIndex )
{
	m_nIndex = nIndex;
}

	
//-----------------------------------------------------------------------------
// Scheme settings
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::ApplySchemeSettings(IScheme *pScheme)
{
	// Cache off background color stored in SetSplitterColor
	Color c = GetBgColor();
	BaseClass::ApplySchemeSettings( pScheme );
	SetBgColor( c );
}


//-----------------------------------------------------------------------------
// Capture mouse when dragging
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::OnMousePressed(MouseCode code)
{
	if ( !m_bDragging )
	{
		input()->SetMouseCapture( GetVPanel( ) );
		m_bDragging = true;
		GetSplitter()->ActivatePreview( true );
//		SetCursor( vgui::dc_blank );
	}
}


//-----------------------------------------------------------------------------
// Release mouse capture when finished dragging
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::OnMouseReleased(MouseCode code)
{
	if ( m_bDragging )
	{
		input()->SetMouseCapture( NULL );
		OnMouseCaptureLost();
	}
}


void CTrackGroupSplitterHandle::OnMouseCaptureLost()
{
	if ( m_bDragging )
	{
		m_bDragging = false;
		GetSplitter()->ActivatePreview( false );
		SetCursor( vgui::dc_sizens );
	}
}

	
//-----------------------------------------------------------------------------
// While dragging, update the splitter position
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::OnCursorMoved( int x, int y )
{
	if ( m_bDragging )
	{
		input()->GetCursorPos( x, y );
		CTrackGroupSplitter *pSplitter = GetSplitter();
		pSplitter->ScreenToLocal( x,y );
		pSplitter->SetSplitterPosition( m_nIndex, y );
	}
}


//-----------------------------------------------------------------------------
// Double-click: revert to "default" sizes for everything
//-----------------------------------------------------------------------------
void CTrackGroupSplitterHandle::OnMouseDoublePressed( MouseCode code )
{
	GetSplitter()->SetToDefaultLayout();
}



//-----------------------------------------------------------------------------
//
// CTrackGroupSplitter panel
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CTrackGroupSplitter::CTrackGroupSplitter( Panel *parent, Panel *pMessageParent, const char *name ) : BaseClass( parent, name ), m_pMessageParent( pMessageParent )
{
	SetPaintBackgroundEnabled( false );
	SetPaintEnabled( false );
	SetPaintBorderEnabled( true );
	SetDropEnabled( true );
	m_bPreviewingDrag = false;
	m_nExpandedTrackGroup = -1;
	m_flExpandedTrackGroupSavedScale = 1.0f;
	m_nVerticalPixels = 0;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CTrackGroupSplitter::~CTrackGroupSplitter()
{
	RemoveAllTimelines();
}


//-----------------------------------------------------------------------------
// Scheme
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetBorder( pScheme->GetBorder( "RaisedBorder" ) );
}


//-----------------------------------------------------------------------------
// Computes the track group index for a trackgroup
//-----------------------------------------------------------------------------
int CTrackGroupSplitter::ComputeTrackGroupIndex( CDmeTrackGroup *pTrackGroup )
{
	if ( !pTrackGroup || pTrackGroup->IsFilmTrackGroup() )
		return -1;

	CDmeClip *pOwnerClip = pTrackGroup->GetOwnerClip();
	Assert( pOwnerClip );
	if ( !pOwnerClip )
		return -1;

	int nTrackGroupIndex = pOwnerClip->GetTrackGroupIndex( pTrackGroup );
	Assert( nTrackGroupIndex >= 0 );
	return nTrackGroupIndex;
}


//-----------------------------------------------------------------------------
// Add a new timeline
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::AddTimeline( CClipTimeline *pClipTimeLine )
{
	// Discover insertion point (keep ordering that appears in the track group)
	CDmeTrackGroup *pTrackGroup = pClipTimeLine->GetTrackGroup();
	int nTrackGroupIndex = ComputeTrackGroupIndex( pTrackGroup );

#ifdef _DEBUG
	CDmeClip *pOwnerClip = pTrackGroup->GetOwnerClip();
#endif

	int nCount = m_Splitters.Count();
	int nInsertBefore;
	for ( nInsertBefore = 0; nInsertBefore < nCount; ++nInsertBefore )
	{
		CDmeTrackGroup *pCurrTrackGroup = GetTrackGroup( nInsertBefore );
		Assert( pCurrTrackGroup->GetOwnerClip() == pOwnerClip );
		int nCurrTrackGroupIndex = ComputeTrackGroupIndex( pCurrTrackGroup );
		Assert( nTrackGroupIndex != nCurrTrackGroupIndex ); 
		if ( nTrackGroupIndex < nCurrTrackGroupIndex )
			break;
	}

	if ( m_nExpandedTrackGroup != -1 && m_nExpandedTrackGroup >= nInsertBefore )
	{
		++m_nExpandedTrackGroup;
	}

	int nIndex = m_Splitters.InsertBefore( nInsertBefore );
	++nCount;
	for ( int i = nIndex+1; i < nCount; ++i )
	{
		m_Splitters[i].m_pHandle->SetIndex(i);
	}

	// When adding a track group, film tracks start expanded
	if ( pTrackGroup->IsFilmTrackGroup() )
	{
		CAppDisableUndoScopeGuard guard( "CTrackGroupSplitter::AddTimeline", NOTIFY_SETDIRTYFLAG );
		pTrackGroup->SetMinimized( false );
	}

	CTrackGroupBar *pTrackGroupBar = new CTrackGroupBar( this, pClipTimeLine );
	pTrackGroupBar->SetPaintBackgroundEnabled( false );
	pTrackGroupBar->SetPaintEnabled( false );
	pTrackGroupBar->SetPaintBorderEnabled( false );

	pClipTimeLine->SetParent( this );
	pClipTimeLine->SetWide( GetWide() );

	CTrackGroupSplitterHandle *pHandle = new CTrackGroupSplitterHandle( this, "TrackGroupSplitterHandle", nIndex );
	pHandle->MoveToFront();
	if ( m_SplitterColor.a() != 0 )
	{
		pHandle->SetBgColor( m_SplitterColor );
		pHandle->SetPaintBackgroundEnabled( true );
	}
	else
	{
		pHandle->SetPaintBackgroundEnabled( false );
	}

	m_Splitters[nIndex].m_pBar = pTrackGroupBar;
	m_Splitters[nIndex].m_pClipTimeline = pClipTimeLine;
	m_Splitters[nIndex].m_pHandle = pHandle;
	InvalidateLayout();
}

void CTrackGroupSplitter::RemoveTimeline( CClipTimeline *pClipTimeline )
{
	int i;
	int c = m_Splitters.Count();
	for ( i = 0; i < c; ++i )
	{
		if ( m_Splitters[i].m_pClipTimeline != pClipTimeline )
			continue;

		m_Splitters[ i ].m_pBar->MarkForDeletion();
		m_Splitters[ i ].m_pHandle->MarkForDeletion();
		m_Splitters[ i ].m_pClipTimeline->SetParent( (Panel*)NULL );
		if ( m_nExpandedTrackGroup == i )
		{
			m_nExpandedTrackGroup = -1;
			m_Splitters[ i ].m_pBar->GetTrackGroup()->SetDisplayScale( m_flExpandedTrackGroupSavedScale );
			m_flExpandedTrackGroupSavedScale = 1.0f;
		}
		m_Splitters.Remove( i );
		--c;
		break;
	}
	// Update splitter indices
	for ( ; i < c; ++i )
	{
		m_Splitters[ i ].m_pHandle->SetIndex( i );
	}
	InvalidateLayout();
}

void CTrackGroupSplitter::RemoveAllTimelines()
{
	int c = m_Splitters.Count();
	for ( int i = 0; i < c; ++i )
	{
		m_Splitters[ i ].m_pBar->MarkForDeletion();
		m_Splitters[ i ].m_pHandle->MarkForDeletion();
		m_Splitters[ i ].m_pClipTimeline->SetParent( (Panel*)NULL );
	}
	m_Splitters.RemoveAll();
	m_nExpandedTrackGroup = -1;
	m_flExpandedTrackGroupSavedScale = 1.0f;
	InvalidateLayout();
}


//-----------------------------------------------------------------------------
// Ensures timelines are in the right order
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::SortTimelines()
{
	int nCount = m_Splitters.Count();
	if ( nCount <= 1 )
		return;

	int *pGroupIndex = (int*)_alloca( nCount * sizeof(int) );
	pGroupIndex[0] = ComputeTrackGroupIndex( GetTrackGroup(0) );
	for ( int i = 1; i < nCount; ++i )
	{
		int nGroupIndex = ComputeTrackGroupIndex( GetTrackGroup(i) );
		int j;
		for ( j = i; --j >= 0; )
		{
			if ( nGroupIndex >= pGroupIndex[j] )
				break;

			pGroupIndex[j+1] = pGroupIndex[j];
		}

		++j;
		pGroupIndex[j] = nGroupIndex;
		if ( j == i )
			continue;

		if ( i == m_nExpandedTrackGroup )
		{
			m_nExpandedTrackGroup = j;
		}

		// Need to insert before j
		SplitterInfo_t tmp = m_Splitters[i];
		m_Splitters.Remove( i );
		m_Splitters.InsertBefore( j, tmp );
	}

	for ( int i = 0; i < nCount; ++i )
	{
		m_Splitters[i].m_pHandle->SetIndex(i);
	}
}

	
//-----------------------------------------------------------------------------
// Inserts a track group before another, shifting track groups
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::InsertTrackGroupBefore( CDmeTrackGroup *pTrackGroup, CDmeTrackGroup *pBefore )
{
	CDmeClip *pOwnerClip = pTrackGroup->GetOwnerClip();

	CClipEditorBasePage *pPage = assert_cast< CClipEditorBasePage* >( m_pMessageParent );
	CDmeClip* pMyOwnerClip = pPage->GetDocument()->GetCurrentClip();

	// Find a splitter corresponding to the track group
	int nCount = m_Splitters.Count();
	int nIndex = -1;
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTrackGroup *pCurr = GetTrackGroup( i );
		if ( pCurr == pTrackGroup )
		{
			nIndex = i;
		}
	}

	CAppNotifyScopeGuard notify( "CTrackGroupSplitter::InsertTrackGroupBefore", NOTIFY_SETDIRTYFLAG );

	// Redorder/insert the track groups in the clip!
	{
		CAppUndoScopeGuard guard( 0, ( nIndex >= 0 ) ? "Reorder Track Groups" : "Insert Track Group" );

		Assert( !pTrackGroup->GetOwnerClip() || pTrackGroup->GetOwnerClip() == pMyOwnerClip );
		Assert( !pBefore || pBefore->GetOwnerClip() == pMyOwnerClip );

		// Bump refcount to avoid refcount problems
		if ( pOwnerClip )
		{
			pOwnerClip->RemoveTrackGroup( pTrackGroup );
		}
		pMyOwnerClip->AddTrackGroupBefore( pTrackGroup, pBefore );
	}

	// Anything dragged in must be made visible
	{
		CDisableUndoScopeGuard guard;
		pTrackGroup->SetVisible( true );
	}
}

	
//-----------------------------------------------------------------------------
// Gets the track group for a particular child
//-----------------------------------------------------------------------------
CDmeTrackGroup* CTrackGroupSplitter::GetTrackGroup( int nChildIndex )
{
	return m_Splitters[nChildIndex].m_pClipTimeline->GetTrackGroup();
}


//-----------------------------------------------------------------------------
// Sets the splitter color
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::SetSplitterColor( Color c )
{
	int nCount = m_Splitters.Count();
	m_SplitterColor = c;
	if ( m_SplitterColor.a() != 0 )
	{
		for ( int i = 0; i < nCount; ++i )
		{
			m_Splitters[i].m_pHandle->SetBgColor( m_SplitterColor );
			m_Splitters[i].m_pHandle->SetPaintBackgroundEnabled( true );
		}

		SetPaintBackgroundEnabled( true );
	}
	else
	{
		for ( int i = 0; i < nCount; ++i )
		{
			m_Splitters[i].m_pHandle->SetPaintBackgroundEnabled( false );
		}
		SetPaintBackgroundEnabled( false );
	}
}

	
//-----------------------------------------------------------------------------
// Enables borders on the splitters
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::EnableBorders( bool bEnable )
{
	int nCount = m_Splitters.Count() - 1;
	for ( int i = 0; i < nCount; ++i )
	{
		m_Splitters[i].m_pHandle->SetPaintBorderEnabled( bEnable );
	}
}

bool CTrackGroupSplitter::IsPreviewingDrag() const
{
	return m_bPreviewingDrag;
}

//-----------------------------------------------------------------------------
// Activates preview
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::ActivatePreview( bool bPreview )
{
	if ( m_bPreviewingDrag == bPreview )
		return;

	int nCount = m_Splitters.Count();
	m_bPreviewingDrag = bPreview;
	if ( m_bPreviewingDrag )
	{
		// Compute the current positions of all splitters
		int i;
		for ( i = 0; i < nCount; ++i )
		{
			CDmeTrackGroup *pTrackGroup = GetTrackGroup(i);
			CClipTimeline *pTimeline = m_Splitters[ i ].m_pClipTimeline;
			m_Splitters[i].m_nPreviewPos = SPLITTER_TRACKBAR_HEIGHT;
			if ( i > 0 )
			{
				m_Splitters[i].m_nPreviewPos += m_Splitters[i-1].m_nPreviewPos + SPLITTER_HANDLE_HEIGHT;
			}
			if ( !pTrackGroup->IsMinimized() )
			{
				m_Splitters[i].m_nPreviewPos += pTimeline->GetTall();
			}
		}
	}
	else
	{
		// Spoof message to recompute scroll bar visibility
		PostMessage( m_pMessageParent, new KeyValues( "ScrollBarSliderReleased" ) );
	}
	
	InvalidateLayout();
	m_pMessageParent->PerformLayout();
}


//-----------------------------------------------------------------------------
// Get preview height
//-----------------------------------------------------------------------------
int CTrackGroupSplitter::GetPreviewHeight( int i )
{
	int nBaseHeight = ( i > 0 ) ? 
		m_Splitters[i-1].m_nPreviewPos + SPLITTER_HANDLE_HEIGHT : 0; 
	nBaseHeight += SPLITTER_TRACKBAR_HEIGHT;
	return m_Splitters[i].m_nPreviewPos - nBaseHeight;
}

static void ConvergeOnScaleYieldingNPixels( CDmeTrackGroup *pGroup, CClipTimeline *pTimeline, int nDesiredPixels )
{
	float flMinVal = 0.001f;
	float flMaxVal = 1.0f; // A scale of 1.0f should be well above 1 pixel!

	int nIterations = 32;

	float flOld = 0.0f;

	while ( nIterations-- >= 0 )
	{
		float flTest = ( flMaxVal + flMinVal ) * 0.5f;

		pGroup->SetDisplayScale( flTest );
		pTimeline->SizeToContent();
		int nPixels = pTimeline->ComputeVerticalPixelsUsedByScaledElements();

		//Msg( "tried [%f _ %f _ %f], pix %d desired %d\n",
		//flMinVal, flTest, flMaxVal, nPixels, nDesiredPixels );

		if ( nPixels == nDesiredPixels || fabs( flTest - flOld ) < 0.001f )
			return;

		if ( nPixels < nDesiredPixels )
		{
			flMinVal = flTest;
		}
		else
		{
			flMaxVal = flTest;
		}
		flOld = flTest;
	}

	// Didn't converge, try max scale
	pGroup->SetDisplayScale( 1.0f );
}

//-----------------------------------------------------------------------------
// CTrackGroupSplitter position
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::SetSplitterPosition( int nIndex, int nPos )
{
	CDisableUndoScopeGuard guard;
	Assert( m_bPreviewingDrag );

	int w, h;
	GetSize( w, h );
	int nCount = m_Splitters.Count();

	if ( ( h == 0 ) || ( nCount == 0 ) )
		return;

	SplitterInfo_t &info = m_Splitters[ nIndex ];

	CDmeTrackGroup *pGroup = info.m_pBar->GetTrackGroup();
	CClipTimeline *pTimeline = info.m_pClipTimeline;

	int nPixels = pTimeline->ComputeVerticalPixelsUsedByScaledElements();
	int nTimeLinePixels = pTimeline->GetTall();

	int nFixedSizedPixels = nTimeLinePixels - nPixels;

	// Clamp to the valid positional range
	int nMinPos = SPLITTER_TRACKBAR_HEIGHT + nIndex * ( SPLITTER_TRACKBAR_HEIGHT + SPLITTER_HANDLE_HEIGHT );
	nPos = MAX( nPos, nMinPos );

	int nPrevBottom = SPLITTER_TRACKBAR_HEIGHT;
	if ( nIndex > 0 )
	{
		nPrevBottom += m_Splitters[ nIndex - 1 ].m_nPreviewPos + SPLITTER_HANDLE_HEIGHT;
	}
	int nTimeLineStartPos = MAX( nPrevBottom, nMinPos );
	int nTimeLineSmallestEndPos = MAX( nTimeLineStartPos + nFixedSizedPixels, nMinPos );
	
	// Check apparent delta
	int nDelta = nPos -	info.m_nPreviewPos;

	// If the group is minimized, then dragging the mouse below the timeline start pos should keep it minimized
	// If minimized, dragging past start should unminimize it and jump cursor to expanded area
	//
	// If group not minimized, then moving mouse over dead area should leave mouse at the unminimized bottom and leave scale at min (0.001f)
	// If mouse moves are enough, then force minimized

	bool bScaleSet = false;

	// Any time mouse is all the way, minimize and set scale to 0
	if ( nPos <= nTimeLineStartPos )
	{
		nPos = nTimeLineStartPos;
		nDelta = nPos - info.m_nPreviewPos;
		pGroup->SetDisplayScale( 0.001f );
		pGroup->SetMinimized( true );
		bScaleSet = true;
	}
	else if ( nPos > nTimeLineStartPos && nPos < nTimeLineSmallestEndPos )
	{
		pGroup->SetDisplayScale( 0.001f );
		if ( pGroup->IsMinimized() )
		{
			pTimeline->SizeToContent();
			nTimeLinePixels = pTimeline->GetTall();
			pGroup->SetMinimized( false );
			int mx, my;
			input()->GetCursorPos( mx, my );
			my += ( nTimeLinePixels );
			input()->SetCursorPos( mx, my );
		}
	
		nPos = nTimeLineSmallestEndPos;
		nDelta  = 0;
		bScaleSet = true;
	}
	else
	{
		pGroup->SetMinimized( false );
	}

	info.m_nPreviewPos = nPos;

	if ( !bScaleSet )
	{
		if ( nPixels >= 1 )
		{
			float flRatio = (float)( nPixels + nDelta ) / (float)nPixels;
			float flOldScale = pGroup->GetDisplayScale();
			float flNewScale = MAX( flOldScale * flRatio, 0.001f );
			pGroup->SetDisplayScale( flNewScale );
		}
		else
		{
			if ( nDelta > 0 )
			{
				// Do a binary search for a scale that provides nDelta pixels, returns scale 1.0f if can't converge
				ConvergeOnScaleYieldingNPixels( pGroup, pTimeline, nDelta );
			}
			else
			{
				pGroup->SetDisplayScale( 0.001f );
			}
		}
	}

	if ( !pGroup->IsMinimized() )
	{
		pTimeline->SizeToContent();
		nTimeLinePixels = pTimeline->GetTall();

		info.m_nPreviewPos = nPrevBottom + nTimeLinePixels;
	}

	// Shift and potentially lock splitters above us
	int i;
	int p = nPos;
	for ( i = nIndex - 1 ; i >= 0; --i )
	{
		int nMaxPrevPos = p - ( SPLITTER_TRACKBAR_HEIGHT + SPLITTER_HANDLE_HEIGHT );
		int nMinPrevPos = GetTrackGroup(i+1)->IsMinimized() ? nMaxPrevPos : -INT_MAX;

		int nCurPos = m_Splitters[ i ].m_nPreviewPos;
		if ( nMaxPrevPos < nCurPos || nMinPrevPos > nCurPos  )
		{
			m_Splitters[ i ].m_nPreviewPos = nMaxPrevPos;
			if ( GetPreviewHeight( i ) <= 0 )
			{
				GetTrackGroup( i )->SetMinimized( true );
			}
			p = nMaxPrevPos;
		}
		else
		{
			p = m_Splitters[ i ].m_nPreviewPos;
		}
	}

	// Shift splitters below us, maintaining their size
	for ( i = nIndex + 1 ; i < nCount; ++i )
	{
		m_Splitters[ i ].m_nPreviewPos += nDelta;
	}

	PerformLayout();
	m_pMessageParent->PerformLayout();
}

	
//-----------------------------------------------------------------------------
// Minimize all splitters
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::MinimizeAll( bool bMinimize )
{
	CAppDisableUndoScopeGuard guard( "CTrackGroupSplitter::MinimizeAll", NOTIFY_SETDIRTYFLAG );

	// Lock everything
	bool bChangedState = false;
	int nSplitterCount = m_Splitters.Count();
	for ( int i = 0; i  < nSplitterCount; ++i )
	{
		CDmeTrackGroup* pTrackGroup = GetTrackGroup( i );
		if ( pTrackGroup && pTrackGroup->IsMinimized() != bMinimize )
		{
			pTrackGroup->SetMinimized( bMinimize );
			bChangedState = true;
		}
	}

	if ( bChangedState )
	{
		InvalidateLayout();
	}
}


//-----------------------------------------------------------------------------
// Resets all scale values to 1.0f, etc, etc. and then performs layout
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::SetToDefaultLayout( )
{
	CAppDisableUndoScopeGuard guard( "CTrackGroupSplitter::SetToDefaultLayout", NOTIFY_SETDIRTYFLAG );

	int nSplitterCount = m_Splitters.Count();
	if ( nSplitterCount == 0 )
		return;

	for ( int i = 0; i < nSplitterCount; ++i )
	{
		SplitterInfo_t &info = m_Splitters[ i ];

		CTrackGroupBar *pGroupBar = info.m_pBar;
		CDmeTrackGroup *pTrackGroup = pGroupBar->GetTrackGroup();
		if ( !pTrackGroup )
			continue;

		if ( pTrackGroup->IsMinimized() )
			continue;

		pTrackGroup->SetDisplayScale( 1.0f );
		// Now walk through the tracks
		int nTracks = pTrackGroup->GetTrackCount();
		for ( int j = 0; j < nTracks; ++j )
		{
			CDmeTrack *pTrack = pTrackGroup->GetTrack( j );
			
			pTrack->SetDisplayScale( 1.0 );
			int nClips = pTrack->GetClipCount();
			for ( int k = 0; k < nClips; ++k )
			{
				CDmeClip *pClip = pTrack->GetClip( k );
				pClip->SetDisplayScale( 1.0f );
			}
		}
	}

	InvalidateLayout();
}
	
//-----------------------------------------------------------------------------
// Is the mouse over an empty area?
//-----------------------------------------------------------------------------
bool CTrackGroupSplitter::IsMouseOverEmptyArea()
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	return ( my > m_nVerticalPixels );
}

//-----------------------------------------------------------------------------
// Can we drop?
//-----------------------------------------------------------------------------
bool CTrackGroupSplitter::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	if ( IsTrackGroupExpanded() )
		return false;

	CClipEditorBasePage *pPage = assert_cast< CClipEditorBasePage* >( m_pMessageParent );
	if ( !pPage->GetDocument() )
		return false;

	if ( !IsMouseOverEmptyArea() )
		return false;
	CDmeClip* pMyOwnerClip = pPage->GetDocument()->GetCurrentClip();

	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( msglist[i], "dmeelement" );
		if ( pTrackGroup && !pTrackGroup->IsFilmTrackGroup() )
		{
			CDmeClip* pOwnerClip = pTrackGroup->GetOwnerClip();
			if ( !pOwnerClip || pOwnerClip == pMyOwnerClip )
				return true;
		}
	}
	return false;
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels )
{
	// Convert this panel's bounds to screen space
	int w, h;
	GetSize( w, h );
	 
	int x, y;
	x = 0;
	y = h - SPLITTER_HANDLE_HEIGHT;
	LocalToScreen( x, y );

	surface()->DrawSetColor( GetDropFrameColor() );

	// Draw insertion point
	surface()->DrawFilledRect( x, y, x + w, y + SPLITTER_HANDLE_HEIGHT );
	surface()->DrawFilledRect( x,		  y - SPLITTER_HANDLE_HEIGHT, x + 2, y + 2*SPLITTER_HANDLE_HEIGHT );
	surface()->DrawFilledRect( x + w - 2, y - SPLITTER_HANDLE_HEIGHT, x + w, y + 2*SPLITTER_HANDLE_HEIGHT );
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( msglist[i], "dmeelement" );
		if ( pTrackGroup && !pTrackGroup->IsFilmTrackGroup() )
		{
			InsertTrackGroupBefore( pTrackGroup, NULL );
			break;
		}
	}
}


//-----------------------------------------------------------------------------
// Is a particular trackgroup expanded?
//-----------------------------------------------------------------------------
bool CTrackGroupSplitter::IsTrackGroupExpanded()
{
	return ( m_nExpandedTrackGroup != -1 );
}

	
//-----------------------------------------------------------------------------
// Determines the splitter under the track group
//-----------------------------------------------------------------------------
int CTrackGroupSplitter::GetSplitterUnderCursor()
{
	// Determine which panel the mouse is over
	int x, y;
	input()->GetCursorPos( x, y );

	int nCount = m_Splitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CTrackGroupBar *pBar = m_Splitters[i].m_pBar;
		CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
		if ( pBar->IsWithin( x, y ) || ( pClipTimeline->IsVisible() && pClipTimeline->IsWithin( x, y ) ) )
			return i;
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Toggles expansion of a single trackgroup
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::ToggleExpandTrackGroup()
{
	if ( m_nExpandedTrackGroup != -1 )
	{
		m_Splitters[ m_nExpandedTrackGroup ].m_pBar->GetTrackGroup()->SetDisplayScale( m_flExpandedTrackGroupSavedScale );
		m_flExpandedTrackGroupSavedScale = 1.0f;
		m_nExpandedTrackGroup = -1;
	}
	else
	{
		// Determine which panel the mouse is over
		int i = GetSplitterUnderCursor();
		if ( i >= 0 )
		{
			m_nExpandedTrackGroup = i;
			m_flExpandedTrackGroupSavedScale = m_Splitters[ i ].m_pBar->GetTrackGroup()->GetDisplayScale();
		}
	}

	InvalidateLayout();
}


//-----------------------------------------------------------------------------
// Returns the track group under the cursor
//-----------------------------------------------------------------------------
CClipTimeline *CTrackGroupSplitter::GetClipTimelineUnderCursor()
{
	// Determine which panel the mouse is over
	int i = GetSplitterUnderCursor();
	if ( i < 0 )
		return NULL;
	return m_Splitters[i].m_pClipTimeline;
}

CDmeTrackGroup *CTrackGroupSplitter::GetTrackGroupUnderCursor()
{
	// Determine which panel the mouse is over
	int i = GetSplitterUnderCursor();
	if ( i < 0 )
		return NULL;
	return GetTrackGroup( i ); 
}

	
CDmeTrack *CTrackGroupSplitter::GetTrackUnderCursor()
{
	// Determine which panel the mouse is over
	int i = GetSplitterUnderCursor();
	if ( i < 0 )
		return NULL;
	CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
	return pClipTimeline->GetTrackUnderCursor();
}


CDmeClip *CTrackGroupSplitter::GetClipUnderCursor()
{
	// Determine which panel the mouse is over
	int i = GetSplitterUnderCursor();
	if ( i < 0 )
		return NULL;
	CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
	return pClipTimeline->GetClipUnderCursor();
}

//-----------------------------------------------------------------------------
// Called to perform layout	in expanded mode
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::PerformLayoutExpandedMode( )
{
	int nSplitterCount = m_Splitters.Count();
	for ( int i	= 0; i < nSplitterCount; ++i )
	{
		CTrackGroupBar *pBar = m_Splitters[i].m_pBar;
		CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
		CTrackGroupSplitterHandle *pHandle = m_Splitters[i].m_pHandle;

		pBar->SetVisible( false );
		pClipTimeline->SetVisible( false );
		pHandle->SetVisible( false );
	}
	  
	CTrackGroupBar *pBar = m_Splitters[m_nExpandedTrackGroup].m_pBar;
	CClipTimeline *pClipTimeline = m_Splitters[m_nExpandedTrackGroup].m_pClipTimeline;

	pBar->SetVisible( true );
	pClipTimeline->SetVisible( true );

	int w = GetWide();

	pBar->SetPos( 0, 0 );
	pBar->SetSize( w, SPLITTER_TRACKBAR_HEIGHT );
	pClipTimeline->SetPos( 0, SPLITTER_TRACKBAR_HEIGHT );

	// Remaining h is amount avail for the group
	int h = GetParent()->GetTall() - SPLITTER_TRACKBAR_HEIGHT;

	// This is necessary because calling SetBounds on the splitter 
	// doesn't actually invalidate anything if the bounds don't change
	pClipTimeline->SetWide( w );
	pClipTimeline->SizeToContent();

	float flCurrentScale = pBar->GetTrackGroup()->GetDisplayScale();
	if ( flCurrentScale > 0.001f )
	{
		int nFixedPixels = pClipTimeline->GetTall() - pClipTimeline->ComputeVerticalPixelsUsedByScaledElements();
		float flCurrentHeight = (float)pClipTimeline->ComputeVerticalPixelsUsedByScaledElements();
		float flRatio = (float)( h - nFixedPixels ) / flCurrentHeight;
		float flNewScale = flCurrentScale * flRatio;

		pBar->GetTrackGroup()->SetDisplayScale( flNewScale );
		pClipTimeline->SizeToContent();
	}

	m_nVerticalPixels = pClipTimeline->GetTall() + SPLITTER_TRACKBAR_HEIGHT;
}


//-----------------------------------------------------------------------------
// Called to perform layout
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::PerformLayout( )
{
	BaseClass::PerformLayout();

	m_nVerticalPixels = 0;

	int nSplitterCount = m_Splitters.Count();
	if ( nSplitterCount == 0 )
		return;

	if ( ( m_nExpandedTrackGroup != -1 ) && ( m_nExpandedTrackGroup < nSplitterCount ) )
	{
		PerformLayoutExpandedMode();
		return;
	}

	int w, h;
	GetSize( w, h );

	int nLastPos = 0;
	for ( int i	= 0; i < nSplitterCount; ++i )
	{
		CTrackGroupBar *pChild = m_Splitters[i].m_pBar;
		CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
		CTrackGroupSplitterHandle *pHandle = m_Splitters[i].m_pHandle;
		CDmeTrackGroup *pTrackGroup = pChild->GetTrackGroup();

		if ( !pTrackGroup )
		{
			pChild->SetVisible( false );
			pClipTimeline->SetVisible( false );
			pHandle->SetVisible( false );
			continue;
		}

		Assert( pTrackGroup->IsVisible() );

		pChild->SetVisible( true );
		pChild->SetPos( 0, nLastPos );
		pChild->SetSize( w, SPLITTER_TRACKBAR_HEIGHT );
		nLastPos += SPLITTER_TRACKBAR_HEIGHT;

		bool bIsTimelineVisible = !pTrackGroup->IsMinimized();
		pClipTimeline->SetVisible( bIsTimelineVisible );
		if ( bIsTimelineVisible )
		{
			int nHeight;

			pClipTimeline->SetWide( w );
			pClipTimeline->SizeToContent();

			nHeight = pClipTimeline->GetTall();

			pClipTimeline->SetPos( 0, nLastPos );
			nLastPos += nHeight;

			m_Splitters[i].m_nPreviewPos = nLastPos;
		}

		pHandle->SetVisible( true );
		pHandle->SetPos( 0, nLastPos );
		pHandle->SetSize( w, SPLITTER_HANDLE_HEIGHT );
		nLastPos += SPLITTER_HANDLE_HEIGHT;
	}

	m_nVerticalPixels = nLastPos;
}

int CTrackGroupSplitter::ComputeRequiredSize( int nViewPortPixels )
{
	PerformLayout();
	return m_nVerticalPixels + nViewPortPixels;
}

void CTrackGroupSplitter::PaintBackground()
{
	BaseClass::PaintBackground();

	if ( IsTrackGroupExpanded() )
		return;

	int w, h;
	GetSize( w, h );

	if ( h <= m_nVerticalPixels )
		return;

	surface()->DrawSetColor( m_SplitterColor );
	vgui::surface()->DrawFilledRect( 0, m_nVerticalPixels, w, h );
}

//-----------------------------------------------------------------------------
// Paints the border
//-----------------------------------------------------------------------------
void CTrackGroupSplitter::PaintBorder()
{
	// Paint separate borders for each timeline
	IBorder *pBorder = GetBorder();
	int nCount = m_Splitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CTrackGroupBar *pChild = m_Splitters[i].m_pBar;
		if ( !pChild->IsVisible() )
			continue;

		int x, y, w, h;
		pChild->GetBounds( x, y, w, h );

		CClipTimeline *pClipTimeline = m_Splitters[i].m_pClipTimeline;
		if ( pClipTimeline->IsVisible() )
		{
			h += pClipTimeline->GetTall();
		}
		pBorder->Paint( x, y, x+w, y+h );
	}
}

void CTrackGroupSplitter::OnMouseWheeled( int delta )
{
	bool bCtrldown = input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL );
	if ( bCtrldown )
		return;
	CallParentFunction( new KeyValues("MouseWheeled", "delta", delta) );
}

const Color &CTrackGroupSplitter::GetSplitterColor() const
{
	return m_SplitterColor;
}

void CTrackGroupSplitter::OnMousePressed( MouseCode code )
{
	if ( code == MOUSE_RIGHT )
	{
		OpenEmptyTrackContextMenu();
		return;
	}

	BaseClass::OnMousePressed( code );
}

void CTrackGroupSplitter::OpenEmptyTrackContextMenu()
{
	if ( GetParent() )
	{
		KeyValues *kv = new KeyValues( "OpenEmptyTrackContextMenu" );
		PostMessage( m_pMessageParent, kv );
	}
}