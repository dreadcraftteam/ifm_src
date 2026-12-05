//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpagetransportpage.h"
#include "comicbookdefines.h"
#include "comicbookcontroller.h"
#include "comicbookpasteboard.h"
#include "comicpagetransportview.h"
#include "comicbooklogging.h"
#include "comicbuttonlabel.h"
#include "comicbuttontextentry.h"
#include "dmecomicbook.h"
#include "dmecomicpage.h"
#include "comicmodes.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "comiccustompagedialog.h"
#include "dmecomicsettings.h"

#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/ScrollBar.h"
#include <tier1/KeyValues.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

using namespace vgui;


CComicPageTransportPage::CComicPageTransportPage( vgui::Panel *pParent, const char *pPanelName ) :
BaseClass( pParent, pPanelName)
{
	CreateUI();
}

CComicPageTransportPage::~CComicPageTransportPage()
{
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::OnDocumentHasChanged()
{
	m_pPageTransportView->ResetPageImages();
	m_pPageTransportView->SetFirstVisiblePageNumber( 1, true );
	UpdatePageNumberTextEntry();
	UpdateScrollerRange();
	m_pPageTransportView->Repaint();
}

//-----------------------------------------------------------------------------

bool CComicPageTransportPage::HasContextMenu()
{
	return true;
}

//-----------------------------------------------------------------------------
void CComicPageTransportPage::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

}


void CComicPageTransportPage::OnSizeChanged( int nNewWidth, int nNewHeight )
{
	BaseClass::OnSizeChanged( nNewWidth, nNewHeight );
	if( nNewHeight > 0 ) 
	{
		UpdateScrollerRange();
		Repaint();
		
	}
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::EnsureSelectedPageIsVisible()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicPage *selectedPage = controller->GetSelectedComicPage();

	int nVisiblePages = m_pPageTransportView->GetVisiblePages();

	if( selectedPage && nVisiblePages > 0)
	{
		int nFirstVisiblePageNumber = m_pPageTransportView->GetFirstVisiblePageNumber();
		int nVisiblePages = m_pPageTransportView->GetVisiblePages();
		int nLastVisiblePageNumber = nFirstVisiblePageNumber + nVisiblePages - 1;
		int nSelectedPageNumber = selectedPage->GetPageNumber();
		int nNewPageNumber = nFirstVisiblePageNumber;
	if( nSelectedPageNumber < nFirstVisiblePageNumber )
		{
			nNewPageNumber = nSelectedPageNumber;
			m_pPageTransportView->SetFirstVisiblePageNumber( nNewPageNumber );
		}
		else if( nSelectedPageNumber > nLastVisiblePageNumber )
		{
			nNewPageNumber = max( 1, nSelectedPageNumber - nVisiblePages + 1 );
			m_pPageTransportView->SetFirstVisiblePageNumber( nNewPageNumber );
		}
		if( nFirstVisiblePageNumber != nNewPageNumber )
		{
			m_pPageTransportView->PerformLayout();
			vgui::ScrollBar *activeScrollBar = GetActiveScrollBar();
			if( activeScrollBar )
			{
				activeScrollBar->SetValue( nNewPageNumber );
			}
		}
	}
}


vgui::ScrollBar *CComicPageTransportPage::GetActiveScrollBar()
{
	ComicTransportLayoutTypes_t layoutType = m_pPageTransportView->GetLayoutType();
	if( layoutType == TRANSPORT_LAYOUT_HORIZONTAL )
	{
		return m_pHorizontalScrollBar;
	}
	else if( layoutType == TRANSPORT_LAYOUT_VERTICAL )
	{
		return m_pVerticalScrollBar;
	}
	else
	{
		return NULL;
	}
}

void CComicPageTransportPage::OnScrollBarSliderMoved( KeyValues *pParams )
{
	// XXX SLA: we are not using the position, because its different from the value. Argh !!!
	vgui::ScrollBar *activeScrollBar = GetActiveScrollBar();
	vgui::Panel *pPanel = (vgui::Panel *)pParams->GetPtr( "panel" );
	
	// DebugLog( "%d %p %p", activeScrollbar->GetValue(), pPanel, activeScrollbar );
	if( pPanel == activeScrollBar )
	{
		int scrollerValue = activeScrollBar->GetValue();
		if( scrollerValue != m_pPageTransportView->GetFirstVisiblePageNumber() )
		{
			m_pPageTransportView->SetFirstVisiblePageNumber( scrollerValue );
			m_pPageTransportView->PerformLayout();
		}
	}
}


void CComicPageTransportPage::UpdateScrollerRange()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *book = controller->GetActiveComicBook();
	// CDmeComicPage *selectedPage = controller->GetSelectedComicPage();
	int pageCount = book ? book->GetPageCount() : 0;
	// int selectedPageNumber = selectedPage ? selectedPage->GetPageNumber() : 0;

	vgui::ScrollBar *activeScrollBar = GetActiveScrollBar();

	int rangeMinimum = min( 1, pageCount);
	int rangeMaximum = max( 1, pageCount);
	// XXX SLA: this looks like a bug to me, but to make it work...
	int rangeWindow =  m_pPageTransportView->GetVisiblePages();

	activeScrollBar->SetRange( rangeMinimum , rangeMaximum );
	activeScrollBar->SetRangeWindow( rangeWindow );
	activeScrollBar->SetValue( m_pPageTransportView->GetFirstVisiblePageNumber() );
	activeScrollBar->Repaint();
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::CreateUI() 
{
	m_pPageTransportView = new CComicPageTransportView( this, UNIMPORTANT_PANELNAME );
	m_pPageTransportView->SetAutoResize( PIN_TOPLEFT, AUTORESIZE_DOWNANDRIGHT, 10, 10, -15, -15 );

	m_pCurrentPageNumberTextEntry = new CComicButtonTextEntry( this, "CurrentPageNumberTextEntryID" );
	m_pCurrentPageNumberTextEntry->SetText( "0" );
	m_pCurrentPageNumberTextEntry->SelectAllText( true );
	m_pCurrentPageNumberTextEntry->SetSize( 30, 14 );
	m_pCurrentPageNumberTextEntry->SetPinCorner( PIN_BOTTOMLEFT, 0, 0 );
	m_pCurrentPageNumberTextEntry->SendNewLine( true );
	m_pCurrentPageNumberTextEntry->SelectAllOnFocusAlways( true );
	m_pCurrentPageNumberTextEntry->SetAllowNumericInputOnly( true );
	m_pCurrentPageNumberTextEntry->SetMultiline( false );
	m_pCurrentPageNumberTextEntry->SetMaximumCharCount( 3 );
	m_pCurrentPageNumberTextEntry->RequestFocus();
	m_pCurrentPageNumberTextEntry->SetEnabled( false );

	m_pTotalPagesLabel = new CComicButtonLabel( this, "TotalPagesLabelID", "/ 0" );
	m_pTotalPagesLabel->SetSize( 40, 14 );
	m_pTotalPagesLabel->SetPinCorner( PIN_BOTTOMLEFT, 30, 0 );
	m_pTotalPagesLabel->SetTextInset( 5, 0 );

	m_pVerticalScrollBar = new ScrollBar (this, "VerticalScrollerID", true);	m_pVerticalScrollBar->SetPos(500, 20);	m_pVerticalScrollBar->SetSize (20, 100);	m_pVerticalScrollBar->SetAutoResize(PIN_TOPRIGHT, AUTORESIZE_DOWN, 0, 0 , 0, 0);	m_pVerticalScrollBar->SetRange(0, 0);	m_pVerticalScrollBar->SetButtonPressedScrollValue(1);	m_pVerticalScrollBar->SetValue(0);	m_pVerticalScrollBar->SetVisible( false );

	m_pHorizontalScrollBar = new ScrollBar (this, "HorizontalScrollerID", false);	m_pHorizontalScrollBar->SetAutoResize( PIN_BOTTOMLEFT, AUTORESIZE_RIGHT, 70, 0, 0, -14);	m_pHorizontalScrollBar->SetRange(0, 0);	m_pHorizontalScrollBar->SetButtonPressedScrollValue(1);	m_pHorizontalScrollBar->SetValue(0);	m_pHorizontalScrollBar->SetVisible( true );

	UpdatePageNumberTextEntry();
	UpdateScrollerRange();
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::OnTextNewLine( KeyValues *pParams )
{
	vgui::Panel *pPanel = (vgui::Panel *)pParams->GetPtr( "panel" );
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *book = controller->GetActiveComicBook();

	if( book && pPanel == m_pCurrentPageNumberTextEntry ) 
	{
		int pageCount = book->GetPageCount();
		char currentText[ 255 ];
		m_pCurrentPageNumberTextEntry->GetText( currentText, 255 );
		int currentNumber = V_atoi( currentText );
		if( currentNumber > 0 && currentNumber <= pageCount ) 
		{
			controller->ActionSelectPage(book->GetPages()[ currentNumber-1 ]);
		}
		m_pCurrentPageNumberTextEntry->SelectAllText( true );
		m_pCurrentPageNumberTextEntry->RequestFocus();
	}
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::UpdatePageNumberTextEntry()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *book = controller->GetActiveComicBook();
	CDmeComicPage *selectedPage = controller->GetSelectedComicPage();
	int pageCount = book ? book->GetPageCount() : 0;
	int selectedPageNumber = selectedPage ? selectedPage->GetPageNumber() : 0;

	char pageString[ 10 ];
	V_snprintf( pageString, sizeof( pageString ), "/ %d", pageCount );
	m_pTotalPagesLabel->SetText( pageString );

	// always display page number of selected page
	V_snprintf( pageString, sizeof( pageString ), "%d", selectedPageNumber );
	m_pCurrentPageNumberTextEntry->SetText( pageString );

	if( pageCount > 0 ) 
	{
		m_pCurrentPageNumberTextEntry->SetEnabled( true );
		m_pCurrentPageNumberTextEntry->SetEditable( true );
	} 
	else 
	{
		m_pCurrentPageNumberTextEntry->SetEnabled( false );
		m_pCurrentPageNumberTextEntry->SetEditable( false );
	}
}

void CComicPageTransportPage::UpdatePageTransportPageWithContext( CDmeComicPage *page,
																  CCairoContext *sourceContext, 
																  float scaleFactor)
{	
	m_pPageTransportView->UpdateSourceContextOfPage( sourceContext, page, scaleFactor );
}

void CComicPageTransportPage::UpdateContent( bool performRelayout )
{
	if( performRelayout )
	{
		m_pPageTransportView->PerformLayout();
	}
	UpdatePageNumberTextEntry();
	UpdateScrollerRange();
	Repaint();
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::OnCreateNewComic( )
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionCreateNewComic();
}

void CComicPageTransportPage::OnCreate15Pages( )
{
	for( int i = 0; i < 15; i++ )
	{
		CComicBookController::SharedController()->ActionAddNewPage();
	}
}

void CComicPageTransportPage::OnCreateNewPage( )
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionAddNewPage();
}

void CComicPageTransportPage::OnAddPageWithDimension(int x, int y )
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionAddNewPage( x, y );
}

void CComicPageTransportPage::OnSetLayout( int direction)
{
	DebugLog( "" );
	m_pPageTransportView->SetLayoutType( (ComicTransportLayoutTypes_t)direction );
	// scrollbar handling here: so no smart logic, when the value gets changed...
	m_pVerticalScrollBar->SetVisible( direction == TRANSPORT_LAYOUT_VERTICAL );
	m_pHorizontalScrollBar->SetVisible( direction == TRANSPORT_LAYOUT_HORIZONTAL );

	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *activeComicBook = controller->GetActiveComicBook();
	if( activeComicBook && activeComicBook->GetPageCount() > 0 )
	{
		m_pPageTransportView->SetFirstVisiblePageNumber( 1 );
		activeComicBook->SetSelectedPage( activeComicBook->GetPages()[0] );
	}
	m_pPageTransportView->PerformLayout();
	UpdateScrollerRange();
}

void CComicPageTransportPage::OnCut()
{
	DebugLog( "" );
	OnCopy();
	OnDelete();
	UpdateContent( true );
}

void CComicPageTransportPage::OnCopy()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicPage *selectedPage = controller->GetSelectedComicPage();
	if( selectedPage )
	{
		CUtlVector< CDmeComicPage *>copiedList;
		CUtlVector< CDmeComicPage *>selectedList;
		selectedList.AddToTail( selectedPage );
		CopyElements( selectedList, copiedList, TD_DEEP );
		if( copiedList.Count() > 0 )
		{
			CComicBookController::GeneralPasteboard()->SetObjects( copiedList );
		}
	}
}

void CComicPageTransportPage::OnPaste()
{
	DebugLog( "" );
	
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
	DebugLog("XXX Get %d elements on pasteboard", keyValuesList.Count() );
	CComicVGUIHelper::DescribeMessageList( keyValuesList );
	m_pPageTransportView->HandleDropKeyValuesListOnView( keyValuesList, UNKNOWN_COORDINATE, UNKNOWN_COORDINATE );
	UpdateContent( true );
}

void CComicPageTransportPage::OnDelete()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicPage *currentPage = controller->GetSelectedComicPage();
	controller->ActionDeletePage( currentPage );
}

void CComicPageTransportPage::OnSelectAll()
{
	DebugLog( "" );
}

void CComicPageTransportPage::OnGoFirstPage()
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionGotoFirstPage();
}

void CComicPageTransportPage::OnGoLastPage()
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionGotoLastPage();
}

void CComicPageTransportPage::OnGoPreviousPage()
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionGotoPreviousPage();
}

void CComicPageTransportPage::OnGoNextPage()
{
	DebugLog( "" );
	CComicBookController::SharedController()->ActionGotoNextPage();
}

void CComicPageTransportPage::OnGoSelectedPage()
{
	CComicBookController::SharedController()->ActionGotoSelectedPage();
}

void CComicPageTransportPage::OnGoVisiblePagesForward()
{
	DebugLog( "" );
	CComicBookController *pController = CComicBookController::SharedController();
	CDmeComicBook *pBook = pController->GetActiveComicBook();
	int nPageCount = pBook ? pBook->GetPageCount() : 0;
	int nFirstVisiblePageNumber = m_pPageTransportView->GetFirstVisiblePageNumber();
	int nVisiblePages = m_pPageTransportView->GetVisiblePages();
	int nNewPageNumber = nFirstVisiblePageNumber + nVisiblePages;


	if( nPageCount > nVisiblePages )
	{
		if( nNewPageNumber + nVisiblePages > nPageCount )
		{
			nNewPageNumber = max( 1, nPageCount - nVisiblePages + 1);
		}
		m_pPageTransportView->SetFirstVisiblePageNumber( nNewPageNumber );	
		vgui::ScrollBar *activeScrollBar = GetActiveScrollBar();
		if( activeScrollBar )
		{
			activeScrollBar->SetValue( nNewPageNumber );
		}
	}
}

void CComicPageTransportPage::OnGoVisiblePagesBackward()
{
	DebugLog( "" );
	CComicBookController *pController = CComicBookController::SharedController();
	CDmeComicBook *pBook = pController->GetActiveComicBook();
	int nPageCount = pBook ? pBook->GetPageCount() : 0;
	int nFirstVisiblePageNumber = m_pPageTransportView->GetFirstVisiblePageNumber();
	int nVisiblePages = m_pPageTransportView->GetVisiblePages();
	int nNewPageNumber = max( 1, nFirstVisiblePageNumber - nVisiblePages );

	if( nPageCount > nVisiblePages )
	{
		m_pPageTransportView->SetFirstVisiblePageNumber( nNewPageNumber );	
		vgui::ScrollBar *activeScrollBar = GetActiveScrollBar();
		if( activeScrollBar )
		{
			activeScrollBar->SetValue( nNewPageNumber );
		}
	}
}

void CComicPageTransportPage::OnShowComicSettingsInMovieMaker( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	controller->ActionOpenComicSettingsInMovieMaker( true);
}

//-----------------------------------------------------------------------------

vgui::Menu *CComicPageTransportPage::CreateLayoutMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Layout" );
	int id = 0;

	ComicTransportLayoutTypes_t layoutType = m_pPageTransportView->GetLayoutType();
	id = returnMenu->AddCheckableMenuItem( "#CC_Menu_LayoutHorizontal", new KeyValues( "SetLayout", "direction", (int)TRANSPORT_LAYOUT_HORIZONTAL ), this );
	returnMenu->SetMenuItemChecked( id, layoutType == TRANSPORT_LAYOUT_HORIZONTAL );
	id = returnMenu->AddCheckableMenuItem( "#CC_Menu_LayoutVertical", new KeyValues( "SetLayout", "direction", (int)TRANSPORT_LAYOUT_VERTICAL ), this );
	returnMenu->SetMenuItemChecked( id, layoutType == TRANSPORT_LAYOUT_VERTICAL );

	return returnMenu;
}

void CComicPageTransportPage::OnOpenContextMenu( KeyValues *params )
{
	DebugLog( "" );
	if ( m_hContextMenu.Get() ) 
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}
	m_hContextMenu = new vgui::Menu( this, "Action Menu" );

	int id = 0;
	id = m_hContextMenu->AddMenuItem( "#CC_Menu_CreateNewComic", new KeyValues( "CreateNewComic" ), this );
	m_hContextMenu->SetItemEnabled( id, true );
	id = m_hContextMenu->AddMenuItem( "Create 15 pages for testing", new KeyValues( "Create15Pages" ), this );
	m_hContextMenu->AddSeparator();
	m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Layout", this, CreateLayoutMenu( m_hContextMenu) );

	Panel *relativePanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CComicSFMHelper::PlaceContextMenuInMovieMaker( this, m_hContextMenu.Get(), relativePanel );
}

//-----------------------------------------------------------------------------

void CComicPageTransportPage::OnShowCustomPageDialog( )
{
	if ( !m_hCustomPageDialog.Get() )
	{
		m_hCustomPageDialog = new CComicCustomPageDialog( this, "#CC_CustomPageDialog_Title" );
		m_hCustomPageDialog->AddActionSignalTarget( this );
	}
	CDmeComicSettings *pSettings = CComicBookController::SharedController()->GetComicSettings();
	int defaultPageWidth = pSettings->GetDefaultPageWidthInPixel();
	int defaultPageHeight = pSettings->GetDefaultPageHeightInPixel();

	m_hCustomPageDialog->DoModal( defaultPageWidth, defaultPageHeight );
}

void CComicPageTransportPage::OnAddCustomPage( KeyValues *params )
{
	CComicVGUIHelper::DescribeKeyValues( params );
	int pageWidth = max( 200, min( COMICPAGEVIEW_BACKEND_WIDTH, params->GetInt( "PageWidth") ));
	int pageHeight = max( 200, min( COMICPAGEVIEW_BACKEND_HEIGHT, params->GetInt( "PageHeight") ));

	CComicBookController *controller = CComicBookController::SharedController();
	controller->ActionAddNewPage( pageWidth, pageHeight );
}
