//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "ClipBrowserClientArea.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ScrollBar.h"
#include "vgui_controls/Menu.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "datamodel/dmelement.h"
#include "vgui_controls/tgaimagepanel.h"
#include "MouseMessageForwardingPanel.h"
#include "ClipBrowserPage.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmecamera.h"
#include "toolviewportpage.h"
#include "moviemaker.h"
#include "dme_controls/dmecontrols_utils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


using namespace vgui;

struct ClipDescription_t
{
	char m_szShortName[64];
	char m_szFileName[128];
	char m_szDuration[32];
	char m_szCamera[ 128 ];
	CDmeClip *m_pClip;
};

//-----------------------------------------------------------------------------
// Purpose: Describes the layout of a same game pic
//-----------------------------------------------------------------------------
class CClipImagePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CClipImagePanel, vgui::EditablePanel );
public:
	CClipImagePanel( CClipBrowserClientArea *parent, const char *name );
	void SetClipInfo( const ClipDescription_t &clip );
	void SetPanelSelected( bool selected );

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnCreateDragData( KeyValues *msg );
	virtual void OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables );

	CMovieDoc *GetDocument();
	CDmeClip *GetClip();

private:
	CClipBrowserClientArea		*m_pParent;
	vgui::Label					*m_pClipName;
	vgui::Label					*m_pClipCamera;
	CTGAImagePanel				*m_pClipImage;
	
	// things to change color when the selection changes
	ImagePanel					*m_pClipImageBackground;
	Label						*m_pClipDurationLabel;

	Color						m_TextColor;

	Color						m_SelectedColor;
	Color						m_DefaultColor;

	CDmeClip					*m_pClip;
};


CClipImagePanel::CClipImagePanel( CClipBrowserClientArea *parent, const char *name ) : 
	BaseClass( parent, name ), m_pClip( 0 )
{
	SetDragEnabled( true );

	m_pParent = parent;
	m_pClipImage = new CTGAImagePanel( this, "ClipImage" );
	m_pClipImageBackground = new ImagePanel( this, "ClipImageBackground" );
	m_pClipName = new Label( this, "ClipName", "" );
	m_pClipCamera = new Label( this, "ClipCamera", "" );
	m_pClipDurationLabel = new Label( this, "ClipDuration", "" );

	m_pClipImageBackground->SetZPos( -1 );

//#define BX_CLIPIMAGE_TWEAK
#if !defined( BX_CLIPIMAGE_TWEAK )
	CMouseMessageForwardingPanel *panel = new CMouseMessageForwardingPanel(this, "MouseMessageForwardingPanel");
	panel->SetZPos(2);
#endif
	SetSize( 100, 60 );

	LoadControlSettings( "resource\\BxClipImagePanel.res" );

#if defined( BX_CLIPIMAGE_TWEAK )
	static bool go = false;
	if ( !go )
	{
		go = true;
	//	ActivateBuildMode();
	}
#endif
}

void CClipImagePanel::SetClipInfo( const ClipDescription_t &clip )
{
	m_pClip = clip.m_pClip;

	// set the bitmap to display
	m_pClipImage->SetTGAFilename( clip.m_szFileName );

	// set the title text
	SetControlString( "ClipName", clip.m_szShortName );
	SetControlString( "ClipDuration", clip.m_szDuration );

	char txt[ 256 ];
	Q_snprintf( txt, sizeof( txt ), "cam: %s", clip.m_szCamera );

	SetControlString( "ClipCamera", txt );
}

void CClipImagePanel::SetPanelSelected( bool selected )
{
	if ( selected )
	{
		// set the text color to be orange, and the pic border to be orange
		m_pClipImageBackground->SetFillColor( m_SelectedColor );
		m_pClipName->SetFgColor( m_TextColor );
		m_pClipDurationLabel->SetFgColor( m_TextColor );
		m_pClipCamera->SetFgColor( m_TextColor );
	}
	else
	{
		m_pClipImageBackground->SetFillColor( m_DefaultColor );
		m_pClipName->SetFgColor( m_TextColor );
		m_pClipDurationLabel->SetFgColor( m_TextColor );
		m_pClipCamera->SetFgColor( m_TextColor );
	}
}

int GetModifiers();

void CClipImagePanel::OnMousePressed( vgui::MouseCode code )
{
	if ( code == MOUSE_LEFT || code == MOUSE_RIGHT )
	{
		bool bContextMenuButton = code == MOUSE_RIGHT;
		int nModifiers = bContextMenuButton ? 0 : ::GetModifiers();
		m_pParent->StartSelection( this, nModifiers );
		if ( bContextMenuButton )
		{
			m_pParent->FinishSelection( true );
		}
		InvalidateLayout();
	}

	if ( code != MOUSE_LEFT )
	{
		CallParentFunction( new KeyValues("MousePressed", "code", code) );
	}

	RequestFocus();
}

void CClipImagePanel::OnMouseDoublePressed( vgui::MouseCode code )
{
	OnMousePressed( code );
}

void CClipImagePanel::OnMouseReleased( vgui::MouseCode code )
{
	m_pParent->FinishSelection();
}

void CClipImagePanel::OnCursorMoved( int x, int y )
{
	if ( input()->IsMouseDown( MOUSE_LEFT ) )
	{
		m_pParent->FinishSelection( true );
	}
}

void CClipImagePanel::ApplySchemeSettings( IScheme *pScheme )
{
	m_TextColor = pScheme->GetColor( "Label.TextColor", Color(255, 255, 255, 255) );
	m_SelectedColor = pScheme->GetColor( "Clip.Selected", Color( 100, 100, 100, 128 ) );
	m_DefaultColor = pScheme->GetColor( "Clip.Unselected", Color( 100, 100, 100, 128 ) );

	BaseClass::ApplySchemeSettings( pScheme );
}

void CClipImagePanel::OnCreateDragData( KeyValues *msg )
{
	if ( m_pClip )
	{
		AddStandardElementKeys( msg, m_pClip );
	}
}

// For handling multiple selections...
void CClipImagePanel::OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables )
{
	m_pParent->GetSelectedPanels( this, draggables );
}

CMovieDoc *CClipImagePanel::GetDocument()
{
	return m_pParent->GetDocument();
}

CDmeClip *CClipImagePanel::GetClip() 
{ 
	return m_pClip; 
}


//-----------------------------------------------------------------------------
//
// Panel that contains a list of clip previews
//
//-----------------------------------------------------------------------------
CClipBrowserClientArea::CClipBrowserClientArea( CClipBrowserPage *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_nStartingY( 0 ),
	m_nColumns( 1 ),
	m_nRows( 1 ),
	m_nBorder( 8 ),
	m_pDoc( NULL ),
	m_pScrollbar( NULL ),
	m_pBrowser( parent ),
	m_selection( NULL )
{
	m_pScrollbar = new ScrollBar( this, "BxClipScrollbar", true );
	SetDropEnabled( true );
	LoadControlSettings( "resource\\BxClipBrowserClientArea.res" );

	g_pMovieMaker->AddDocumentChangedListener( this );
}

bool CClipBrowserClientArea::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	int nCount = msglist.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		KeyValues *data = msglist[ i ];
		CDmElement *ptr = reinterpret_cast< CDmElement * >( g_pDataModel->GetElement( DmElementHandle_t( data->GetInt( "dmeelement", DMELEMENT_HANDLE_INVALID ) ) ) );
		if ( !ptr )
			return false;

		if ( !CastElement< CDmeClip >( ptr ) )
			return false;
	}
	return true;
}

void CClipBrowserClientArea::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	int nCount = msglist.Count();
	CDmeClip **ppClips = ( CDmeClip** )_alloca( nCount * sizeof( CDmeClip* ) );
	int nActualCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		KeyValues *data = msglist[ i ];
		CDmElement *ptr = reinterpret_cast< CDmElement * >( g_pDataModel->GetElement( DmElementHandle_t( data->GetInt( "dmeelement", DMELEMENT_HANDLE_INVALID ) ) ) );
		if ( !ptr )
			continue;

		CDmeClip *pClip = CastElement< CDmeClip >( ptr );
		if ( !pClip )
			continue;

		ppClips[ nActualCount ] = pClip;
		++nActualCount;
	}

	m_pDoc->AddClipsToClipBin( nActualCount, ppClips );
}

void CClipBrowserClientArea::OnScrollBarSliderMoved()
{
	InvalidateLayout();
}

void CClipBrowserClientArea::PerformLayout()
{
	BaseClass::PerformLayout();

	if ( !m_pDoc )
		return;

	m_nStartingY = m_pScrollbar->GetValue();
	m_nColumns = 1;
	m_nRows = 1;

	int sbsize = 18;

	int nClipPanels = m_ClipPanelList.Count();
	if ( nClipPanels > 0 )
	{
		int objectWidth, objectHeight;

		m_ClipPanelList[ 0 ]->GetSize( objectWidth, objectHeight );

		int worksSpaceW = GetWide() - 2 * m_nBorder - sbsize;
		int itemW = objectWidth + m_nBorder;

		m_nColumns = max( 1, worksSpaceW / itemW );
		m_nRows = ( nClipPanels / m_nColumns ) + 1;

		int windowTall = GetTall() - 30;

		m_pScrollbar->SetRange( 0, m_nRows * objectHeight );
		m_pScrollbar->SetRangeWindow( windowTall );
		m_pScrollbar->SetVisible( windowTall <= m_nRows * objectHeight );

		for ( int i = 0; i < nClipPanels; ++i )
		{
			int row = i / m_nColumns;
			int col = i % m_nColumns;

			int xPos = m_nBorder + ( objectWidth + m_nBorder ) * col;
			int yPos = 30 + row * objectHeight - m_nStartingY;

			CClipImagePanel *pClipPanel = m_ClipPanelList[ i ];
			pClipPanel->SetPos( xPos, yPos );
			pClipPanel->SetPanelSelected( m_selection.IsSelected( pClipPanel ) );
		}
	}

	int w, h;
	GetSize( w, h );

	m_pScrollbar->SetBounds( w - sbsize, 0, sbsize, h );
}


int CClipBrowserClientArea::FindClipInList( CDmeClip *pClip ) const
{
	int nClipPanels = m_ClipPanelList.Count();
	for ( int i = 0; i < nClipPanels; ++i )
	{
		CClipImagePanel *pClipPanel = m_ClipPanelList[ i ];
		if ( !pClipPanel )
			continue;

		if ( pClipPanel->GetClip() == pClip )
			return i;
	}

	return -1;
}

//-----------------------------------------------------------------------------
// Purpose: Adds an item to the list
//-----------------------------------------------------------------------------
void CClipBrowserClientArea::AddClipToList( CDmeClip *pClip )
{
	// create the new panel and add to the list
	CClipImagePanel *clipImagePanel = new CClipImagePanel( this, "ClipImagePanel" );

	ClipDescription_t desc;
	desc.m_pClip = pClip;
	Q_strncpy( desc.m_szShortName, pClip->GetName(), sizeof( desc.m_szShortName ) );

	desc.m_szDuration[ 0 ] = 0;
	CDmeTimeFrame *timeFrame = pClip->GetTimeFrame();
	if ( timeFrame )
	{
		Q_snprintf( desc.m_szDuration, sizeof( desc.m_szDuration ), "%.3f s.", timeFrame->GetDuration().GetSeconds() );
	}

	CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip );

	desc.m_szCamera[ 0 ] = 0;
	CDmeCamera *camera = pFilmClip ? pFilmClip->GetCamera() : NULL;
	if ( camera )
	{
		Q_strncpy( desc.m_szCamera, camera->GetName(), sizeof( desc.m_szCamera ) );
	}

	desc.m_szFileName[ 0 ] = 0;
	if ( pFilmClip )
	{
		m_pDoc->GetThumbnailFileForClip( pFilmClip, desc.m_szFileName, sizeof( desc.m_szFileName ) );
	}
	clipImagePanel->SetClipInfo( desc );

	m_ClipPanelList.AddToTail( clipImagePanel );

}

void CClipBrowserClientArea::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
		m_pDoc->AddSelectedClipChangedListenter( this );
	}
	InvalidateLayout();
}

void CClipBrowserClientArea::OnDataChanged( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	int nClipBinClips = m_pDoc->NumClipBinClips();
	for ( int ci = 0; ci < nClipBinClips; ++ci )
	{
		CDmeClip *pClip = m_pDoc->GetClipBinClip( ci );
		int pi = FindClipInList( pClip );
		if ( pi == ci )
			continue;

		if ( pi == -1 )
		{
			AddClipToList( pClip );
		}
		else
		{
			CClipImagePanel *pClipPanel = m_ClipPanelList[ pi ];
			m_ClipPanelList[ pi ] = m_ClipPanelList[ ci ];
			m_ClipPanelList[ ci ] = pClipPanel;
		}
	}

	int nClipPanels = m_ClipPanelList.Count();
	for ( int pi = nClipPanels - 1; pi >= nClipBinClips; --pi )
	{
		delete m_ClipPanelList[ pi ];
		m_ClipPanelList.Remove( pi );
	}

	InvalidateLayout();
}

void CClipBrowserClientArea::OnTweak()
{
	if ( m_ClipPanelList.Count() <= 0 )
	{
		return;
	}

	m_ClipPanelList[0]->ActivateBuildMode();
}

void CClipBrowserClientArea::StartSelection( CClipImagePanel *pClipPanel, int nModifiers )
{
	if ( m_selection.StartSelection( pClipPanel, nModifiers ) )
	{
		int clickIndex = m_ClipPanelList.Find( pClipPanel );
		if ( clickIndex == m_ClipPanelList.InvalidIndex() )
			return;

		int pivotIndex = m_ClipPanelList.Find( m_selection.GetPivot() ); // pivot can be NULL, but then just won't be found...
		if ( pivotIndex == m_ClipPanelList.InvalidIndex() )
		{
			m_selection.SetPivot( pClipPanel );
			return;
		}

		int begin = min( clickIndex, pivotIndex );
		int end = max( clickIndex, pivotIndex );
		for ( int i = begin; i <= end; ++i )
		{
			CClipImagePanel *pPanel = m_ClipPanelList[ i ];
			if ( !pPanel )
				continue;

			m_selection.ContinueSelection( pPanel );
		}
	}
	InvalidateLayout();
}

void CClipBrowserClientArea::FinishSelection( bool bDragStarted /*= false*/ )
{
	m_selection.FinishSelection( bDragStarted );
	InvalidateLayout();
}

void CClipBrowserClientArea::ClearSelection()
{
	m_selection.ClearSelection();
	InvalidateLayout();
}

void CClipBrowserClientArea::GetSelectedClips( CUtlVector< CDmeClip * > &selected )
{
	int nSelected = m_selection.GetSelectionCount();
	for ( int i = 0; i < nSelected; ++i )
	{
		CClipImagePanel *pClipPanel = m_selection.GetSelection( i );
		if ( !pClipPanel )
			continue;

		CDmeClip *pClip = pClipPanel->GetClip();
		if ( !pClip )
			continue;

		selected.AddToTail( pClip );
	}
}

void CClipBrowserClientArea::OnMousePressed( MouseCode code )
{
	bool bShift = input()->IsKeyDown( KEY_LSHIFT   ) ||  input()->IsKeyDown( KEY_RSHIFT   );
	bool bCtrl  = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );

	if ( code == MOUSE_RIGHT )
	{
		CreateActionMenu();
	}
	else if ( code == MOUSE_LEFT && !bShift && !bCtrl )
	{
		m_selection.ClearSelection();
		InvalidateLayout();
	}
}

void CClipBrowserClientArea::CreateActionMenu()
{
	if ( m_hActionMenu.Get() )
	{
		delete m_hActionMenu.Get();
		m_hActionMenu = NULL;
	}

	m_hActionMenu = new Menu( this, "ActionMenu" );
	m_hActionMenu->SetAllowKeyBindingChainToParent( false );

	if ( m_hActionMenu )
	{
		m_hActionMenu->AddSeparator();
	}
	else
	{
		m_hActionMenu = new Menu( this, "ActionMenu" );
	}

	m_hActionMenu->AddMenuItem( "#BxAdd", new KeyValues( "Command", "command", "add" ), this );

	if ( m_selection.GetSelectionCount() > 0 )
	{
		m_hActionMenu->AddMenuItem( "#BxRemove", new KeyValues( "Command", "command", "remove" ), this );
	}

	CIFMTool::PlaceContextMenu( this, m_hActionMenu.Get() );
}

void CClipBrowserClientArea::OnCommand( char const *cmd )
{
	if ( !Q_stricmp( cmd, "add" ) )
	{
		m_pBrowser->OnAdd();
	}
	else if ( !Q_stricmp( cmd, "remove" ) )
	{
		m_pBrowser->OnEditDelete();
	}
	else
	{
		BaseClass::OnCommand( cmd );
	}
}

void CClipBrowserClientArea::GetSelectedPanels( CClipImagePanel *skip, CUtlVector< Panel * >& list )
{
	if ( !m_pDoc )
		return;

	int nSelected = m_selection.GetSelectionCount();
	for ( int i = 0; i < nSelected; ++i )
	{
		CClipImagePanel *pClipPanel = m_selection.GetSelection( i );
		if ( !pClipPanel )
			continue;

		list.AddToTail( pClipPanel );
	}
}


CMovieDoc *CClipBrowserClientArea::GetDocument()
{
	return m_pDoc;
}

void CClipBrowserClientArea::OnKBDeselectAll()
{
	KeyBindingMap_t *kbMap = LookupBindingByKeyCode( KEY_ESCAPE, 0 );
	bool isBoundToEscape = false;
	if ( kbMap && !Q_stricmp( kbMap->bindingname, "deselectall" ) )
	{
		isBoundToEscape = true;
	}

	if ( !m_pDoc )
	{
		if ( isBoundToEscape )
		{
			input()->OnKeyCodeUnhandled( KEY_ESCAPE );
		}
		return;
	}

	if ( m_selection.GetSelectionCount() == 0 )
	{
		if ( isBoundToEscape )
		{
			input()->OnKeyCodeUnhandled( KEY_ESCAPE );
		}
		return;
	}

	m_selection.ClearSelection();
	InvalidateLayout();
}

void CClipBrowserClientArea::OnRemoveClip( bool selectRight )
{
	if ( !m_pDoc )
		return;

	CClipImagePanel *pClipPanelToSelect = NULL;
	int nClipPanels = m_ClipPanelList.Count();
	if ( nClipPanels == 0 )
		return;

	bool bClipRemoved = false;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );
	for ( int i = 0; i < nClipPanels; ++i )
	{
		CClipImagePanel *pClipPanel = m_ClipPanelList[ i ];
		if ( pClipPanel )
		{
			if ( !m_selection.IsSelected( pClipPanel ) )
			{
				if ( bClipRemoved && pClipPanelToSelect == NULL )
				{
					pClipPanelToSelect = pClipPanel;
				}
				continue;
			}
			CDmeClip *pClip = pClipPanel->GetClip();
			if ( pClip )
			{
				m_pDoc->RemoveClipFromClipBin( pClip );
			}
		}

		bClipRemoved = true;
		delete pClipPanel;
		m_ClipPanelList.Remove( i );
		--i;
		--nClipPanels;
	}

	if ( !bClipRemoved )
		return;

	m_selection.ClearSelection();

	if ( pClipPanelToSelect == NULL && nClipPanels > 0 )
	{
		pClipPanelToSelect = m_ClipPanelList[ nClipPanels - 1 ];
	}
	if ( pClipPanelToSelect )
	{
		m_selection.AddToSelection( pClipPanelToSelect, true );
	}

	InvalidateLayout();
}