//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comiceditorpage.h"
#include "dmecomicbook.h"
#include "comicbookcontroller.h"
#include "comicbookdefines.h"
#include "comicbooklogging.h"
#include "comiceditorcontentview.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "comicpageview.h"
#include "cairoview.h"
#include "comicvguihelper.h"
#include "dmecomicpage.h"
#include "comicviewportarea.h"
#include "comictogglebutton.h"
#include "comicsfmhelper.h"
#include "comiceditoroverlayview.h"
#include "vgui_controls/Button.h"
#include "tier1/KeyValues.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmeusersettings.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

#define ModeButtonClusterID 100
#define TypeButtonClusterID 200

CComicEditorPage::CComicEditorPage( vgui::Panel *pParent, const char *pPanelName ) :
BaseClass( pParent, pPanelName)
{
	SetAllowKeyBindingChainToParent( false );

	CDmeUserSettings::InitSettingsValue( "ComicCreator\\Editor\\showHUD", true );
	CDmeUserSettings::SharedUserSettings()->AddUserSettingsChangedListener( this );

	m_ViewPortArea = NULL;
	CreateUI();

}

 CComicEditorPage::~CComicEditorPage()
 {
 }


void CComicEditorPage::OnDocumentHasChanged()
{
	DebugLog( "" );
	m_pPageView->ResetLastDrawnComicPage();
	m_pPageView->DeselectAllSelectedObjects( true );
}

void CComicEditorPage::OnUserSettingsChanged( KeyValues *data )
{
	const char *registryPath = data->GetString( "registryPath", NULL );
	if( registryPath && StringHasPrefix( registryPath, "ComicCreator\\Editor\\" ) )
	{
		m_pOverlayView->SetVisible( CDmeUserSettings::GetSettingsValue< bool >( "ComicCreator\\Editor\\showHUD", true ) );	
	}
}
 //-----------------------------------------------------------------------------

 bool CComicEditorPage::HasContextMenu()
 {
	 return false;
 }

//-----------------------------------------------------------------------------
 void CComicEditorPage::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
}

//-----------------------------------------------------------------------------

 void CComicEditorPage::OnOpenContextMenu()
 {
	 if( CComicBookController::Mode() == COMIC_VIEWPORT_SUBMODE )
	 {
		m_ViewPortArea->OnOpenContextMenu();
	 }
 }
//-----------------------------------------------------------------------------

void CComicEditorPage::CreateUI() 
{
	m_ViewPortArea = new CComicViewPortArea( this, "ComicViewPort", NULL );
	m_ViewPortArea->SetVisible( false );

	m_pContentView = new CComicEditorContentView( this, UNIMPORTANT_PANELNAME );
	m_pContentView->SetAutoResize( PIN_TOPLEFT, AUTORESIZE_DOWNANDRIGHT, 1, 1, -1, -1 );
	
	m_pOverlayView = new CComicEditorOverlayView( this, UNIMPORTANT_PANELNAME );
	// m_pOverlayView->SetAutoResize( PIN_BOTTOMLEFT, AUTORESIZE_RIGHT, 0, 0, 0, -200 );

	m_pPageView = new CComicPageView( m_pContentView, UNIMPORTANT_PANELNAME, 1920, 1080 );
	m_pPageView->SetPos( 0, 0 );
	m_pPageView->SetSize( 100, 100 );
	m_pPageView->SetVisible( true );
	m_pPageView->SetViewPortArea( m_ViewPortArea );

	// ModeButton
	m_pModeButton[ COMIC_LAYOUT_MODE ] = new CComicToggleButton( m_pOverlayView, "ComicLayoutModeButtonID", "#CC_EditorPage_ComicLayoutMode" );
	m_pModeButton[ COMIC_LAYOUT_MODE]->SetImageNames( 
		"tools/ifm/icon_comiceditor_layout_mode",
		"tools/ifm/icon_comiceditor_layout_mode_active" );
	m_pModeButton[ COMIC_LAYOUT_MODE ]->SetTag( COMIC_LAYOUT_MODE );
	
	m_pModeButton[ COMIC_TEXT_MODE] = new CComicToggleButton( m_pOverlayView, "ComicTextModeButtonID", "#CC_EditorPage_ComicTextMode" );
	m_pModeButton[ COMIC_TEXT_MODE ]->SetImageNames( 
		"tools/ifm/icon_comiceditor_text_mode",
		"tools/ifm/icon_comiceditor_text_mode_active" );
	m_pModeButton[ COMIC_TEXT_MODE ]->SetTag( COMIC_TEXT_MODE );

	m_pModeButton[ COMIC_CONTENT_MODE ] = new CComicToggleButton( m_pOverlayView, "ComicContentModeButtonID", "#CC_EditorPage_ComicContentMode" );
	m_pModeButton[ COMIC_CONTENT_MODE ]->SetImageNames( 
		"tools/ifm/icon_comiceditor_content_mode",
		"tools/ifm/icon_comiceditor_content_mode_active" );
	m_pModeButton[ COMIC_CONTENT_MODE ]->SetTag( COMIC_CONTENT_MODE );

	for (int i = 0 ; i < COMIC_MODES_COUNT; ++i )
	{
		m_pModeButton[ i ]->SetContentAlignment( vgui::Label::a_center );
		m_pModeButton[ i ]->AddActionSignalTarget( this );
		m_pModeButton[ i ]->SetVisible( true );
		m_pModeButton[ i ]->SetClusterID( ModeButtonClusterID );
		m_pModeButton[ i ]->SetEnsureExactlyOneIsSelected( true );
		m_pModeButton[ i ]->SetSelected( i == CComicBookController::Mode() );
		m_pModeButton[ i ]->SetVisible( false );
		m_pModeButton[ i ]->SetPaintBorderEnabled( false );
	}

	// TypeButton
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ] = new CComicToggleButton( m_pOverlayView, "ComicPanelModeButtonID", "#CC_EditorPage_ComicPanelMode" );
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE]->SetImageNames( 
		"tools/ifm/icon_comiceditor_panel_mode",
		"tools/ifm/icon_comiceditor_panel_mode_active" );
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetTag( COMIC_PANEL_LAYOUTTYPE );
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetSelected( CComicBookController::SharedController()->CanSelectPanelsInLayoutMode() );

	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE] = new CComicToggleButton( m_pOverlayView, "ComicBalloonModeButtonID", "#CC_EditorPage_ComicBalloonMode" );
	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetImageNames( 
		"tools/ifm/icon_comiceditor_balloon_mode",
		"tools/ifm/icon_comiceditor_balloon_mode_active" );
	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetTag( COMIC_BALLOON_LAYOUTTYPE);
	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetSelected( CComicBookController::SharedController()->CanSelectBalloonsInLayoutMode() );

	for (int i = 0 ; i < COMIC_LAYOUTTYPES_COUNT; ++i )
	{
		m_pTypeButton[ i ]->AddActionSignalTarget( this );
		m_pTypeButton[ i ]->SetContentAlignment( vgui::Label::a_center );
		m_pTypeButton[ i ]->SetVisible( true );
		m_pTypeButton[ i ]->SetClusterID( TypeButtonClusterID );
		m_pTypeButton[ i ]->SetEnsureAtLeastOneIsSelected( true );
		m_pTypeButton[ i ]->SetVisible( false );
		m_pTypeButton[ i ]->SetPaintBorderEnabled( false );
	}

	OnModeHasChanged();
}

void CComicEditorPage::OnButtonToggled( KeyValues *params )
{
	int clusterID = params->GetInt( "clusterID" );
	CComicBookController *controller = CComicBookController::SharedController();
	if( clusterID == ModeButtonClusterID )
	{
		ComicEditorMode_t newMode = (ComicEditorMode_t)params->GetInt( "tag" );	
		
		controller->EnterMode( newMode );
	}
	else if( clusterID == TypeButtonClusterID )
	{
		ComicEditorLayoutTypes_t layoutType = (ComicEditorLayoutTypes_t)params->GetInt( "tag" );	
		bool state = params->GetBool( "state" );
		if( layoutType == COMIC_PANEL_LAYOUTTYPE)
		{
			controller->SetCanSelectPanelsInLayoutMode( state );
		} 
		else if( layoutType == COMIC_BALLOON_LAYOUTTYPE )
		{
			controller->SetCanSelectBalloonsInLayoutMode( state );
		}
		m_pPageView->UpdateSelectionAccordingToLayoutModes();
	}
	m_pPageView->RequestFocus();
}


void CComicEditorPage::OnModeHasChanged( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	CDmeComicMetaObject *singleObject = NULL;
	if( m_pPageView->IsSingleSelection() )
	{
		singleObject = m_pPageView->GetSelectedObjects()->Head();
	}
	else if( m_pPageView->IsInSingleEditSelectionMode() )
	{
		singleObject = m_pPageView->GetSingleEditSelectedObject();
	}
	
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetEnabled( false );
	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetEnabled( false );

	if( m_pPageView->GetPage() )
	{
		
		if( currentMode == COMIC_VIEWPORT_SUBMODE )
		{
			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetSelected( false );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetSelected( false );
			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetVisible( false );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetVisible( false );
			if( !m_pModeButton[ COMIC_CONTENT_MODE ]->IsSelected() )
			{
				m_pModeButton[ COMIC_CONTENT_MODE ]->SetSelected( true );
			}
			m_ViewPortArea->SetVisible( true );
			m_pOverlayView->SetVisible( false );
			m_pPageView->SetVisible( false );
			if( singleObject && singleObject->IsA< CDmeComicPanel >() )
			{
				CDmeComicPanel *singlePanel = CastElement< CDmeComicPanel >(singleObject);
				m_ViewPortArea->SetPanel( singlePanel ); 
				m_pPageView->SetSelectedObject( singlePanel );
			}
			m_ViewPortArea->RequestFocus();
		}
		else
		{
			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetVisible( true );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetVisible( true );
			if( m_ViewPortArea )
			{
				m_ViewPortArea->SetVisible( false );
			}
			m_pPageView->SetVisible( true );

			m_pOverlayView->SetVisible( CDmeUserSettings::GetSettingsValue< bool >( "ComicCreator\\Editor\\showHUD", true ) );
			m_pPageView->RequestFocus();
		}

		if( currentMode == COMIC_CONTENT_MODE )  
		{

			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetSelected( true );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetSelected( false );
			if( singleObject && singleObject->IsA< CDmeComicPanel >() )
			{
				m_pPageView->SetSelectedObject( singleObject );
			}
			else
			{
				m_pPageView->SetSelectedObject( NULL );
			}
		}
		else if( currentMode == COMIC_TEXT_MODE )
		{
			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetSelected( false );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetSelected( true );

			if( singleObject  && singleObject->IsA< CDmeComicBalloon >() )
			{
				m_pPageView->SetSelectedObject( singleObject );
			}
			else
			{
				m_pPageView->SetSelectedObject( NULL );
			}
		}
		else if( currentMode == COMIC_LAYOUT_MODE )
		{	
			CComicBookController *controller = CComicBookController::SharedController();

			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetSelected( controller->CanSelectPanelsInLayoutMode() );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetSelected( controller->CanSelectBalloonsInLayoutMode() );
			m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetEnabled( true );
			m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetEnabled( true );

			if( (singleObject  && singleObject->IsA< CDmeComicPanel >() && controller->CanSelectPanelsInLayoutMode()) 
				|| (singleObject  && singleObject->IsA< CDmeComicBalloon >() && controller->CanSelectBalloonsInLayoutMode() ))
			{
				m_pPageView->SetSelectedObject( singleObject );
			}
			else
			{
				m_pPageView->SetSelectedObject( NULL );
			}
		}
		if( currentMode != COMIC_VIEWPORT_SUBMODE && !m_pModeButton[ currentMode ]->IsSelected() )
		{
			m_pModeButton[ currentMode ]->SetSelected( true );
		}
	}
	else
	{
		m_pPageView->SetSelectedObject( NULL );
	}
	m_pPageView->SetNeedsRedraw( true );
}

//-----------------------------------------------------------------------------

void CComicEditorPage::PerformLayout()
{
	BaseClass::PerformLayout();

	int nContentWidth, nContentHeight;
	m_pContentView->GetSize( nContentWidth, nContentHeight );

	int nDistanceToBottom = 5;
	int nDistanceFromTop = 5;
	int nDistanceFromLeftAndRight = 5;

	if(m_pPageView->GetPage()) 
	{
		int nPageHeight = nContentHeight - nDistanceFromTop - nDistanceToBottom;
		float flPageRatio = m_pPageView->GetPage()->GetPageSizeRatio();
		int nPageWidth = nPageHeight * flPageRatio;

		if( nPageWidth > (nContentWidth - nDistanceFromLeftAndRight - nDistanceFromLeftAndRight) ) 
		{
			nPageWidth = nContentWidth - nDistanceFromLeftAndRight - nDistanceFromLeftAndRight;
			nPageHeight = nPageWidth / flPageRatio;
		}		
		
		// page stay always on top
		m_pPageView->SetBounds( (nContentWidth - nPageWidth) / 2, nDistanceFromTop, nPageWidth, nPageHeight );

		if( m_ViewPortArea )
		{
			float layoffRatio = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker() / (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker();
			int viewPortAreaWidth = nContentWidth;
			int viewPortAreaHeight = (float)nContentWidth  / layoffRatio;
			if( viewPortAreaHeight > (nContentHeight - nDistanceFromTop - nDistanceToBottom ) )
			{
				viewPortAreaHeight = nContentHeight - nDistanceFromTop - nDistanceToBottom;
				viewPortAreaWidth = viewPortAreaHeight * layoffRatio;
			}
			m_ViewPortArea->SetBounds((nContentWidth - viewPortAreaWidth) / 2 , nDistanceFromTop, viewPortAreaWidth, viewPortAreaHeight );
		}

	} else {
		m_pPageView->SetBounds( 0, 0, nContentWidth, nContentHeight );
	}

	// Overlay / HUD
	int viewWidth, viewHeight;
	GetSize( viewWidth, viewHeight );
	int overlayHeight = 48;
	m_pOverlayView->SetBounds( 0, viewHeight - overlayHeight, viewWidth, overlayHeight );

	int buttonWidth = 32;
	int ypos = overlayHeight - 8 - buttonWidth;
	int xpos = (viewWidth - ( COMIC_MODES_COUNT * buttonWidth)) * 0.5;

	for( int i=0; i<COMIC_MODES_COUNT; i++ )
	{
		m_pModeButton[ i ]->SetBounds( xpos, ypos, buttonWidth, buttonWidth );
		xpos += buttonWidth;
	}

	xpos = buttonWidth;
	for( int i=0; i<COMIC_LAYOUTTYPES_COUNT; i++ )
	{
		m_pTypeButton[ i ]->SetBounds( xpos, ypos, buttonWidth, buttonWidth );
		xpos += buttonWidth;
	}
}

void CComicEditorPage::SelectedPageWillChange( CDmeComicPage *pPage )
{
	if( m_pPageView->HasSelectedObjects() ) 
	{
		m_pPageView->DeselectAllSelectedObjects( false );	
		m_pPageView->SetNeedsRedraw( true );
		// force redraw: In any other GUI a bad idea, in VGUI possible
		m_pPageView->Paint();
	}
}

void CComicEditorPage::SelectedPageHasChanged( CDmeComicPage *pPage )
{
	CDmeComicPage *currentPage = m_pPageView->GetPage();
	bool pageIsAvailable = (currentPage != NULL);

	m_pModeButton[ COMIC_LAYOUT_MODE]->SetVisible( pageIsAvailable );
	m_pModeButton[ COMIC_TEXT_MODE]->SetVisible( pageIsAvailable );
	m_pModeButton[ COMIC_CONTENT_MODE]->SetVisible( pageIsAvailable );
	m_pTypeButton[ COMIC_PANEL_LAYOUTTYPE ]->SetVisible( pageIsAvailable );
	m_pTypeButton[ COMIC_BALLOON_LAYOUTTYPE ]->SetVisible( pageIsAvailable );

	// m_pPageView->SetVisible( pageIsAvailable );

	if( currentPage ) 
	{
		OnModeHasChanged();
	} 
	if( pageIsAvailable )
	{
		m_pOverlayView->SetPageInfo( pPage->GetPageNumber(), pPage->GetBook()->GetPageCount() );
		// m_pOverlayView->SetZoomInfo( (int)(m_pPageView->GetScaleFactor() * 100));
		m_pOverlayView->SetZoomInfo( 0 );
	}
	else
	{
		m_pOverlayView->SetPageInfo( 0, 0 );
		m_pOverlayView->SetZoomInfo( 0 );
	}
	this->PerformLayout();

	m_pPageView->SetNeedsRedraw( true );

}

void CComicEditorPage::SelectObject( CDmeComicMetaObject *objectToSelect )
{
	m_pPageView->SetSelectedObject( objectToSelect );
}

//-----------------------------------------------------------------------------
void CComicEditorPage::OnSizeChanged( int nNewWidth, int nNewHeight )
{
	DebugLog( "New Size %d %d", nNewWidth, nNewHeight );
}

void CComicEditorPage::OnSetFocus()
{
	BaseClass::OnSetFocus( );
	DebugLog( "XXX: Fix OnSetFocus" );
}

//-----------------------------------------------------------------------------

CComicPageView *CComicEditorPage::GetPageView()
{
	return m_pPageView;
}

//-----------------------------------------------------------------------------


