//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "ClipEditorStoryboardPage.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/Menu.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui/IVGui.h"
#include "vgui/ISystem.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "datamodel/dmelement.h"
#include "vgui_controls/tgaimagepanel.h"
#include "MouseMessageForwardingPanel.h"
#include "movieobjects/DmeCamera.h"
#include "movieobjects/DmeTimeFrame.h"
#include "movieobjects/DmeClip.h"
#include "movieobjects/DmeTransform.h"
#include "vgui/Cursor.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "ifm_dragdrop.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

static ConVar ifm_snapanimtime_storyboard( "ifm_snapanimtime_storyboard", "0.4", FCVAR_ARCHIVE, "How fast manipulated items snap to their new positions." );

//-----------------------------------------------------------------------------
// Purpose: Describes the layout of a same game pic
//-----------------------------------------------------------------------------
class CStoryBoardClipImagePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CStoryBoardClipImagePanel, vgui::EditablePanel );
public:
	CStoryBoardClipImagePanel( CClipEditorStoryboardPage *parent, const char *name );

	void UpdateClip( CDmeClip *clip );
	CMovieDoc *GetDocument();
	void SetClipInfo( const StoryBoardClipDescription_t &clip );
	void SetPanelSelected( bool selected );
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );

	CDmeClip *GetClip();

	virtual void OnCreateDragData( KeyValues *msg );

	// For handling multiple selections...
	virtual void OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables );

	// Can have cameras dropped onto it
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );

	void Update();

private:
	CClipEditorStoryboardPage	*m_pParent;
	vgui::Label					*m_pClipName;
	vgui::Label					*m_pClipText;
	CTGAImagePanel				*m_pClipImage;
	
	// things to change color when the selection changes
	ImagePanel					*m_pClipImageBackground;
	Color						m_TextColor;

	Color						m_SelectedColor;
	Color						m_DefaultColor;

	CDmeHandle< CDmeClip >		m_hClip;
};

CStoryBoardClipImagePanel::CStoryBoardClipImagePanel
( 
	CClipEditorStoryboardPage *parent, 
	const char *name 
) : 
	BaseClass( parent, name )
{
	m_pParent = parent;
	m_pClipImage = new CTGAImagePanel( this, "ClipImage" );
	m_pClipImageBackground = new ImagePanel( this, "ClipImageBackground" );
	m_pClipName = new Label( this, "ClipName", "" );
	m_pClipText = new Label( this, "ClipText", "" );

	m_pClipImageBackground->SetZPos( -1 );

	SetKeyBoardInputEnabled( false );

	CMouseMessageForwardingPanel *panel = new CMouseMessageForwardingPanel(
		this, 
		"MouseMessageForwardingPanel" );
	panel->SetZPos(2);

	SetSize( 100, 60 );

	LoadControlSettings( "resource\\BxClipImageStoryboardPanel.res" );

	SetDragEnabled( true );
	SetDropEnabled( true );
}

void CStoryBoardClipImagePanel::OnCreateDragData( KeyValues *msg )
{
	if ( m_hClip.Get() )
	{
		AddStandardElementKeys( msg, m_hClip );
	}
}

// For handling multiple selections...
void CStoryBoardClipImagePanel::OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables )
{
	m_pParent->GetSelectedPanels( this, draggables );
}

// Can have cameras dropped onto it
bool CStoryBoardClipImagePanel::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	if ( !m_pParent->GetDocument() )
		return false;

	CUtlVector< CDmeCamera * > list;
	return IFM_IsDroppingElements< CDmeCamera >( list, msglist );
}

void CStoryBoardClipImagePanel::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	CMovieDoc *doc = m_pParent->GetDocument();
	if ( !doc )
		return;

	CUtlVector< CDmeCamera * > cameras;
	if ( !IFM_IsDroppingElements< CDmeCamera >( cameras, msglist ) )
		return;

	CDmeFilmClip *filmClip = CastElement< CDmeFilmClip >( GetClip() );

	// Only use first camera
	CDmeCamera *newCamera = cameras[ 0 ];

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set camera" );

	// Copy camera?
	doc->SetCameraOnClip( filmClip, newCamera );
}

void CStoryBoardClipImagePanel::UpdateClip( CDmeClip *clip )
{
	m_pParent->UpdateClip( clip );
}

CMovieDoc *CStoryBoardClipImagePanel::GetDocument()
{
	return m_pParent->GetDocument();
}

void CStoryBoardClipImagePanel::Update()
{
	char const *pName = GetControlString( "ClipName", "" );
	if ( Q_stricmp( pName, m_hClip->GetName() ) )
	{
		SetControlString( "ClipName", m_hClip->GetName() );
	}

	char tga[ MAX_PATH ];
	GetDocument()->GetThumbnailFileForClip( CastElement< CDmeFilmClip >( m_hClip ), tga, sizeof( tga ) );
	char const *pCurrentFileName = m_pClipImage->GetTGAFilename();
	if ( Q_stricmp( pCurrentFileName, tga ) )
	{
		 m_pClipImage->SetTGAFilename( tga );
	}

	// set the clip text ( only use up to the first cr )
	if ( !m_hClip->GetClipText() )
	{
		m_pClipText->SetText( "" );
	}
	else
	{
		int nLen = Q_strlen( m_hClip->GetClipText() ) + 1;
		char *pClipText = (char*)_alloca( nLen );
		Q_strncpy( pClipText, m_hClip->GetClipText(), nLen );
		char *pCr = strchr( pClipText, '\n' );
		if ( pCr )
		{
			*pCr = 0;
		}
		m_pClipText->SetText( pClipText );
	}
}

void CStoryBoardClipImagePanel::SetClipInfo( const StoryBoardClipDescription_t &clip )
{
	m_hClip = clip.m_pClip;

	// set the bitmap to display
	m_pClipImage->SetTGAFilename( clip.m_szFileName );

	// set the title text
	SetControlString( "ClipName", clip.m_szShortName );

	// set the clip text ( only use up to the first cr )
	if ( !m_hClip->GetClipText() )
	{
		m_pClipText->SetText( "" );
	}
	else
	{
		int nLen = Q_strlen( m_hClip->GetClipText() ) + 1;
		char *pClipText = (char*)_alloca( nLen );
		Q_strncpy( pClipText, m_hClip->GetClipText(), nLen );
		char *pCr = strchr( pClipText, '\n' );
		if ( pCr )
		{
			*pCr = 0;
		}
		m_pClipText->SetText( pClipText );
	}
}

void CStoryBoardClipImagePanel::SetPanelSelected( bool selected )
{
	if ( selected )
	{
		m_pClipImageBackground->SetFillColor( m_SelectedColor );
		m_pClipName->SetFgColor( m_TextColor );
	}
	else
	{
		m_pClipImageBackground->SetFillColor( m_DefaultColor );
		m_pClipName->SetFgColor( m_TextColor );
	}
}

void CStoryBoardClipImagePanel::OnMouseReleased( vgui::MouseCode code )
{
	BaseClass::OnMouseReleased( code );

	if ( code != MOUSE_LEFT )
		return;

	bool ctrldown = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );
	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	if ( !ctrldown && !shiftdown )
	{
		m_pParent->AddClipToSelection( false, GetClip() );
	}

	m_pParent->RequestFocus();
}

void CStoryBoardClipImagePanel::OnMousePressed( vgui::MouseCode code )
{
	CUtlVector< CDmeFilmClip * > selected;
	GetDocument()->GetSelectedClips( SELECT_MOVIE, selected );

	bool isSelected = selected.Find( ( CDmeFilmClip * )GetClip() ) != selected.InvalidIndex();

	// Clicking any thumbnail/clip pauses playback
	if ( GetDocument() )
	{
		GetDocument()->Pause();
	}

	bool ctrldown = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );
	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	bool altdown = input()->IsKeyDown( KEY_LALT ) ||  input()->IsKeyDown( KEY_RALT );

	bool shiftonly = shiftdown && !ctrldown && !altdown;
	bool ctrlonly = ctrldown && !shiftdown && !altdown;
	bool nomodifiers = !ctrldown && !shiftdown && !altdown;

	if ( code == MOUSE_LEFT )
	{
		if ( ctrlonly )
		{
			m_pParent->SetLastClickedClip( GetClip() );
			if ( isSelected )
			{
				m_pParent->RemoveClipFromSelection( GetClip() );
			}
			else
			{
				m_pParent->AddClipToSelection( true, GetClip() );
			}
		}
		else if ( shiftonly )
		{
			if ( m_pParent->GetLastClickedClip() != NULL )
			{
				m_pParent->RangeSelectFilmClips( GetClip() );
			}
			else
			{
				m_pParent->SetLastClickedClip( GetClip() );
				m_pParent->AddClipToSelection( false, GetClip() );
			}
		}
		else if ( nomodifiers )
		{
			if ( !isSelected )
			{
				m_pParent->SetLastClickedClip( GetClip() );
				m_pParent->AddClipToSelection( false, GetClip() );
			}
		}
	}
	else
	{
		if ( code == MOUSE_RIGHT )
		{
			if ( !isSelected )
			{
				m_pParent->SetLastClickedClip( GetClip() );
				m_pParent->AddClipToSelection( false, GetClip() );
			}
		}

		CallParentFunction( new KeyValues("MousePressed", "code", code) );
	}

	m_pParent->RequestFocus();
}

void CStoryBoardClipImagePanel::ApplySchemeSettings( IScheme *pScheme )
{
	m_TextColor = pScheme->GetColor( "Label.TextColor", Color(255, 255, 255, 255) );
	m_SelectedColor = pScheme->GetColor( "Clip.Selected", Color(255, 255, 255, 255) );
	m_DefaultColor= pScheme->GetColor( "Clip.Unselected", Color( 100, 100, 100, 128 ) );
	m_pClipText->SetFgColor( m_TextColor );

	BaseClass::ApplySchemeSettings( pScheme );
}

void CStoryBoardClipImagePanel::OnMouseDoublePressed( vgui::MouseCode code )
{
	CMovieDoc *doc = GetDocument();
	CDmeClip *pClip = GetClip();
	if ( doc && pClip )
	{
		doc->PushCurrentClip( pClip );
		m_pParent->OnNewClip();
	}
}

CDmeClip *CStoryBoardClipImagePanel::GetClip() 
{ 
	return m_hClip.Get(); 
}



//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CClipEditorStoryboardPage::CClipEditorStoryboardPage( vgui::Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_nBorder( 12 ),
	m_pFilmStrip( NULL )
{
	SetDropEnabled( true );

	SetNonlinear( true );

	OnNewClip();

	LoadControlSettings( "resource\\BxClipEditorStoryboardPage.res" );

	// Make the storyboard page hidden initially, this way it will not be visible if it is not part of the active
	// configuration. This fixes a bug where head positioning was broken due to the storyboard page not being part of 
	// the window configuration, but still being visible and setting the head position using invalid window dimensions.
	SetVisible( false );
}


//-----------------------------------------------------------------------------
// Call this when a new clip is set  
//-----------------------------------------------------------------------------
void CClipEditorStoryboardPage::OnNewClip()
{
	if ( m_pFilmStrip )
	{
		delete m_pFilmStrip;
		m_pFilmStrip = NULL;
	}

	if ( !m_pDoc )
		return;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeTrackGroup *pTrackGroup = pCurrentClip ? pCurrentClip->GetFilmTrackGroup() : NULL;
	if ( pTrackGroup )
	{
		m_pFilmStrip = new CFilmStripPanel( this, NULL, this, NULL, pTrackGroup );
		m_pFilmStrip->SetZPos( -1 );
	}
}


//-----------------------------------------------------------------------------
// Converts a pixel to time
//-----------------------------------------------------------------------------
int CClipEditorStoryboardPage::GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle /* = ROUND_NEAREST */ ) const
{
	if ( !m_pDoc )
		return 0;

	int c = m_ClipPanelList.Count();
	if ( !c )
		return 0;

	int panelWidthWithTransitions = GetClipPanel( 0 )->m_pPanel->GetWide() + m_nBorder;

	// Figure out which clip is under the current time
	int curClip;
	float flClipFrac;

	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( t, false );
	m_pDoc->GetActiveClipFractionForTime( m_pDoc->GetCurrentClip(), localTime, curClip, flClipFrac );

	float flCurClipPixel = flClipFrac * (float)( panelWidthWithTransitions );

	int curClipPixel = RoundFloatToInt( flCurClipPixel, roundStyle );
	int startOfCurClip = curClip * panelWidthWithTransitions;
	int windowOffset = curClipPixel + startOfCurClip;

	int startx = m_nTimeZeroPosition + windowOffset;
	return startx;
}

void CClipEditorStoryboardPage::SetPixelForTime( int pixel, DmeTime_t t )
{
	int nPixelForTime = GetPixelForTime( t );
	m_nTimeZeroPosition += pixel - nPixelForTime;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pixel - 
// Output : DmeTime_t
//-----------------------------------------------------------------------------
DmeTime_t CClipEditorStoryboardPage::GetTimeForPixel( int pixel ) const
{
	if ( !m_pDoc )
		return DmeTime_t( 0 );

	int c = m_ClipPanelList.Count();
	if ( !c )
		return DmeTime_t( 0 );

	int panelWidthWithTransitions = GetClipPanel( 0 )->m_pPanel->GetWide() + m_nBorder;

	int xOffset = pixel - m_nTimeZeroPosition;
	int nClip = xOffset / panelWidthWithTransitions;
	xOffset = xOffset % panelWidthWithTransitions;

	if ( nClip < 0 )
		return DmeTime_t( 0 );
	if ( nClip >= c )
		return m_pDoc->GetCurrentMovie()->GetEndTime() - DMETIME_MINDELTA;

	DmeTime_t localstart    = GetClipPanel( nClip )->m_pPanel->GetClip()->GetStartTime();
	DmeTime_t localduration = GetClipPanel( nClip )->m_pPanel->GetClip()->GetDuration();
	DmeTime_t start    = m_pDoc->FromCurrentMediaTime( localstart, false );
	DmeTime_t duration = m_pDoc->FromCurrentMediaDuration( localduration );

	float flNextClipPixelFraction = xOffset / float( panelWidthWithTransitions );
	return start + duration * flNextClipPixelFraction;
}

void CClipEditorStoryboardPage::PerformLayout()
{
	BaseClass::PerformLayout();

	if ( !m_pFilmStrip )
		return;

	int w, h;
	GetSize( w, h );

	int ypos = 40;

	int stripBoundary = 20;

	if ( !m_pDoc )
	{
		m_pFilmStrip->SetVisible( false );
		m_pFilmStrip->SetBounds( 0, ypos - stripBoundary, w, h - ypos - stripBoundary );
		return;
	}

	int i, c;
    
	c = m_ClipPanelList.Count();
	if ( !c )
	{
		m_pFilmStrip->SetVisible( true );
		m_pFilmStrip->SetBounds( m_nTimeZeroPosition, ypos - stripBoundary, w, h - ypos - stripBoundary );
		return;
	}

	m_pFilmStrip->SetVisible( true );

	int panelWidthWithTransitions = GetClipPanel( 0 )->m_pPanel->GetWide() + m_nBorder;
	int startx = GetPixelForTime( m_pDoc->GetCurrentMovie()->GetStartTime() );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	int clipHeight = 0;

	bool isTransitioning = m_PrevClips.Count() != 0;

	for ( i = 0; i < c; ++i )
	{
		int x = startx + ( panelWidthWithTransitions * i );

		ClipPanel_t *info = GetClipPanel( i );

		CStoryBoardClipImagePanel *panel = info->m_pPanel;
		clipHeight = panel->GetTall();

		info->m_rcDesiredPos.x		= x;
		info->m_rcDesiredPos.y		= ypos;
		info->m_rcDesiredPos.width	= panel->GetWide();
		info->m_rcDesiredPos.height = clipHeight;

		if ( !isTransitioning )
		{
			panel->SetPos( x, ypos );
		}

		CDmeClip *clip = panel->GetClip();
		
		int idx = selected.Find( ( CDmeFilmClip * )clip );
		bool isSelected = idx  != selected.InvalidIndex();
		panel->SetPanelSelected( isSelected );
	}

	m_pFilmStrip->SetBounds( 0, ypos - stripBoundary, w, clipHeight + 20 + stripBoundary );
	m_pFilmStrip->PerformLayout();

	AnimatePanels();
}

bool CClipEditorStoryboardPage::CheckForClipChanges()
{
	// See if things changed
	int oldCount = m_ClipPanelList.Count();
	int newCount = 0;
	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeTrack *pFilmTrack = NULL;
	if ( pCurrentClip )
	{
		pFilmTrack = pCurrentClip->GetFilmTrack();
		newCount = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
	}

	if ( oldCount != newCount )
	{
		return true;
	}
	else
	{
		Assert( pFilmTrack );
		for ( int i = 0; i < oldCount;  ++i )
		{
			ClipPanel_t *pClipPanel = GetClipPanel( i );
			CDmeClip *pClip = pFilmTrack->GetClip( i );

			// Clip changed, reset things
			if ( pClipPanel->m_pPanel->GetClip() != pClip )
			{
				return true;
			}
		}
	}

	return false;
}

void CClipEditorStoryboardPage::UpdateClips()
{
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c;  ++i )
	{
		GetClipPanel( i )->m_pPanel->Update();
	}
}

void CClipEditorStoryboardPage::OnDataChanged( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	// See if things changed
	bool changed = CheckForClipChanges();
	if ( !changed )
	{
		UpdateClips();
		return;
	}

	OnNewClip();

	LatchPrevClips();
	StartAnimation();

	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c;  ++i )
	{
		GetClipPanel( i )->m_pPanel->MarkForDeletion();
	}
	m_ClipPanelList.RemoveAll();

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	CDmeTrack *pFilmTrack = pCurrentClip->GetFilmTrack();
	c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
	for ( int j = 0; j < c; ++j )
	{
		CDmeClip *pClip = pFilmTrack->GetClip( j );
		if ( !pClip )
			continue;
		StoryBoardClipDescription_t desc;
		desc.m_pClip = pClip;
		Q_strncpy( desc.m_szShortName, pClip->GetName(), sizeof( desc.m_szShortName ) );
		m_pDoc->GetThumbnailFileForClip( CastElement< CDmeFilmClip >( pClip ), desc.m_szFileName, sizeof( desc.m_szFileName ) );
		AddClipToList( desc );
	}

	if ( m_pFilmStrip )
	{
		m_pFilmStrip->SetSequenceClip( m_pDoc->GetCurrentClip() );
	}

	PerformLayout();
}

//-----------------------------------------------------------------------------
// Purpose: Adds an item to the list
//-----------------------------------------------------------------------------
void CClipEditorStoryboardPage::AddClipToList( const StoryBoardClipDescription_t& clip )
{
	// create the new panel and add to the list
	CStoryBoardClipImagePanel *clipImagePanel = new CStoryBoardClipImagePanel( this, "ClipImagePanel" );
	clipImagePanel->SetClipInfo( clip );

	ClipPanel_t cp;
	cp.m_pPanel = clipImagePanel;
	cp.m_pPanel->GetBounds( cp.m_rcDesiredPos.x, cp.m_rcDesiredPos.y, cp.m_rcDesiredPos.width, cp.m_rcDesiredPos.height );
	m_ClipPanelList.AddToTail( cp );
}

extern bool ObjectNameLessFunc( CDmElement * const &lhs, CDmElement * const &rhs );

void CClipEditorStoryboardPage::UpdateClip( CDmeClip *clip, bool forceLayout /*= true*/ )
{
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		CStoryBoardClipImagePanel *clipImage = GetClipPanel( i )->m_pPanel;
		if ( !clipImage )
		{
			continue;
		}

		CDmeClip *panelClip = clipImage->GetClip();
		if ( clip != panelClip )
		{
			continue;
		}

		StoryBoardClipDescription_t desc;
		desc.m_pClip = clip;
		Q_strncpy( desc.m_szShortName, clip->GetName(), sizeof( desc.m_szShortName ) );

		m_pDoc->GetThumbnailFileForClip( ( CDmeFilmClip * )clip, desc.m_szFileName, sizeof( desc.m_szFileName ) );

		clipImage->SetClipInfo( desc );
	}
}

void CClipEditorStoryboardPage::OnSelectedClipChanged()
{
	if ( !m_pDoc )
	{
		return;
	}

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	int i, c;

	c = m_ClipPanelList.Count();
	if ( !c )
	{
		return;
	}

	for ( i = 0; i < c; ++i )
	{
		CDmeClip *clip = GetClipPanel( i )->m_pPanel->GetClip();
		int idx = selected.Find( ( CDmeFilmClip * )clip );
		bool isSelected = idx  != selected.InvalidIndex();
		GetClipPanel( i )->m_pPanel->SetPanelSelected( isSelected );
	}
}

CClipEditorStoryboardPage::ClipPanel_t *CClipEditorStoryboardPage::GetClipPanel( int index )
{
	return &m_ClipPanelList[ index ];
}

const CClipEditorStoryboardPage::ClipPanel_t *CClipEditorStoryboardPage::GetClipPanel( int index ) const
{
	return &m_ClipPanelList[ index ];
}

void CClipEditorStoryboardPage::GetSelectedPanels( CStoryBoardClipImagePanel *skip, CUtlVector< Panel * >& list )
{
	if ( !m_pDoc )
	{
		return;
	}
	int i, c;

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	c = m_ClipPanelList.Count();
	if ( !c )
	{
		return;
	}

	for ( i = 0; i < c; ++i )
	{
		CStoryBoardClipImagePanel *image = GetClipPanel( i )->m_pPanel;
		if ( image == skip )
			continue;

		CDmeClip *clip = image->GetClip();

		int idx = selected.Find( ( CDmeFilmClip * )clip );
		if ( idx == selected.InvalidIndex() )
			continue;

		list.AddToTail( (Panel *)image );
	}
}

void CClipEditorStoryboardPage::OnOpenContextMenu( KeyValues *params )
{
	/*
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	m_hContextMenu->AddMenuItem( "item1", new KeyValues( "item1command" ), this );
	m_hContextMenu->AddMenuItem( "item2", new KeyValues( "Command", "command", "item2" ), this );

	m_hContextMenu->AddSeparator();
	m_hContextMenu->AddMenuItem( "item3", new KeyValues( "Command", "command", "item3" ), this );

	Panel *rpanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get(), rpanel );
	*/
}

void CClipEditorStoryboardPage::GetDropCaretTopBottom( int& top, int& bottom )
{
	top = 10;
	bottom = GetTall() - 10;

	if ( !m_pDoc )
	{
		return;
	}

	int c = m_ClipPanelList.Count();
	if ( !c )
	{
		return;
	}

	int dummy;
	GetClipPanel( 0 )->m_pPanel->GetPos( dummy, top );
	bottom = top + GetClipPanel( 0 )->m_pPanel->GetTall();
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CClipEditorStoryboardPage::OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels )
{
	// FIXME, this code is duplicated, move to helper function!!!

	BaseClass::OnDroppablePanelPaint( msglist, dragPanels );

	m_ClipDropPos.Reset();

	if ( !m_pDoc )
		return;

	CDmeTrackGroup* pTrackGroup = m_pDoc->GetCurrentClip()->GetFilmTrackGroup();
	if ( !pTrackGroup )
		return;

	CUtlVector< CDmeClip * > dropClips;
	if ( !IFM_IsDroppingClips( pTrackGroup, pTrackGroup->GetFilmTrack(), dropClips, msglist ) )
		return;

	int w, h;
	GetSize( w, h );
	int x = 0, y = 0;
	LocalToScreen( x, y );

	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );

	DmeTime_t t = GetTimeForPixel( mx );
	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( t, false );

	DetermineFilmClipDropPoint( localTime, dropClips, m_ClipDropPos );
	mx = GetPixelForDropTime( m_ClipDropPos );

	int doubleBlink = m_nCursorBlinkMsec * 2;
	int remainder = vgui::system()->GetTimeMillis() % doubleBlink;
	int blink = ( remainder <= m_nCursorBlinkMsec ) ? 0 : 1;

	surface()->DrawSetColor( m_Blink[ blink ] );

	x += mx;

	int top, bottom;
	GetDropCaretTopBottom( top, bottom );

	surface()->DrawFilledRect( x-1,	y + top+1, x,	y + bottom-1 );
	surface()->DrawFilledRect( x,	y + top, x + 1,		y + bottom );
	surface()->DrawFilledRect( x+1,	y + top+1, x+2,	y + bottom-1 );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CClipEditorStoryboardPage::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	if ( !m_pDoc )
		return false;

	CDmeTrackGroup *pTrackGroup = m_pDoc->GetCurrentClip()->GetFilmTrackGroup();
	if ( !pTrackGroup )
		return false;

	CUtlVector< CDmeClip * > clips;
	return IFM_IsDroppingClips( pTrackGroup, pTrackGroup->GetFilmTrack(), clips, msglist );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CClipEditorStoryboardPage::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	if ( !m_pDoc )
		return;

	CDmeTrackGroup *pTrackGroup = m_pDoc->GetCurrentClip()->GetFilmTrackGroup();
	if ( !pTrackGroup )
		return;

	CUtlVector< CDmeClip * > clips;
	if ( !IFM_IsDroppingClips( pTrackGroup, pTrackGroup->GetFilmTrack(), clips, msglist ) )
		return;

	int i;
	int c = clips.Count();

	CUtlVector< CDmeClip * > dmeclips;
	for ( i = 0; i < c; ++i )
	{
		dmeclips.AddToTail( clips[ i ] );
	}

	DropFilmClipsAtTime( pTrackGroup->GetFilmTrack(), dmeclips, m_ClipDropPos );
}

void CClipEditorStoryboardPage::StartAnimation()
{
	m_flAnimStartTime = system()->GetCurrentTime();
}

void CClipEditorStoryboardPage::LatchPrevClips()
{
	if ( m_bSuppressLatchPrevious )
		return;

	m_PrevClips.RemoveAll();

	int i, c;
	c = m_ClipPanelList.Count();
	for ( i = 0 ; i < c; ++i )
	{
		CStoryBoardClipImagePanel *oldPanel = m_ClipPanelList[ i ].m_pPanel;
		if ( !oldPanel )
			continue;

		// If any old panel is being manipulated, lock the state changes
		if ( oldPanel->IsBeingDragged() )
		{
			m_bSuppressLatchPrevious = true;
		}

		OldClipPanel_t oldInfo;

		oldPanel->GetBounds( oldInfo.m_rcBounds.x, oldInfo.m_rcBounds.y, oldInfo.m_rcBounds.width, oldInfo.m_rcBounds.height );
		oldInfo.m_hClip = oldPanel->GetClip();

		m_PrevClips.AddToTail( oldInfo );
	}
}

void CClipEditorStoryboardPage::InterpolateRect( float frac, const Rect_t &src, const Rect_t &dst, Rect_t& out )
{
	out.x		= Lerp( frac, src.x, dst.x );
	out.y		= Lerp( frac, src.y, dst.y );
	out.width	= Lerp( frac, src.width, dst.width );
	out.height	= Lerp( frac, src.height, dst.height );
}

CClipEditorStoryboardPage::OldClipPanel_t *CClipEditorStoryboardPage::FindPrevInfo( CDmeClip *clip )
{
	int c = m_PrevClips.Count();
	for ( int i = 0; i < c; ++i )
	{
		OldClipPanel_t *info = &m_PrevClips[ i ];
		if ( info->m_hClip.Get() == clip )
			return info;
	}
	return NULL;
}

void CClipEditorStoryboardPage::AnimatePanels()
{
	if ( m_flAnimStartTime <= 0.0f )
		return;

	float elapsed = system()->GetCurrentTime() - m_flAnimStartTime;

	float snapTime = ifm_snapanimtime_storyboard.GetFloat();
	snapTime = max( 0.0f, snapTime );
	if ( snapTime > 0.0f &&
		elapsed <= snapTime )
	{
		float frac = clamp( elapsed / snapTime, 0.0f, 1.0f );

		// simple spline
		frac = 3 * frac * frac - 2 * frac * frac * frac;
		int c = m_ClipPanelList.Count();
		for ( int i = 0; i < c; ++i )
		{
			ClipPanel_t *item = &m_ClipPanelList[ i ];

			Rect_t current;

			OldClipPanel_t *old = FindPrevInfo( item->m_pPanel->GetClip() );
			if ( !old )
			{
				current = item->m_rcDesiredPos;
				item->m_pPanel->SetAlpha( ( int )( frac * 255.0f  ) );
			}
			else
			{
				InterpolateRect( frac, old->m_rcBounds, item->m_rcDesiredPos, current );
			}
			item->m_pPanel->SetBounds( current.x, current.y, current.width, current.height );
		}

		// Keep thinking...
		return;
	}

	// Done, snap everyting to correct pos
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		ClipPanel_t *item = &m_ClipPanelList[ i ];
		item->m_pPanel->SetAlpha( 255.0f );
		item->m_pPanel->SetBounds( item->m_rcDesiredPos.x, item->m_rcDesiredPos.y, item->m_rcDesiredPos.width, item->m_rcDesiredPos.height );
	}

	m_PrevClips.RemoveAll();
	m_flAnimStartTime = -1.0f;
	m_bSuppressLatchPrevious = false;
}

void CClipEditorStoryboardPage::OnTick()
{
	BaseClass::OnTick();

	AnimatePanels();
}
