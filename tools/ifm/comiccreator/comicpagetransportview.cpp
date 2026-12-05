//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpagetransportview.h"
#include "comicpagetransportpage.h"
#include "comicpagetransportpageimage.h"
#include "comicbookcontroller.h"
#include "dmecomicbook.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "dmecomicsettings.h"
#include "MouseDragOperation.h"
#include "comicsfmhelper.h"
#include "vgui/ISurface.h"
#include <vgui/IPanel.h>
#include <vgui/VGUI.h>
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

CComicPageTransportView::CComicPageTransportView( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName),
m_nFirstVisiblePageNumber( 1 ),
m_nLayoutType( TRANSPORT_LAYOUT_HORIZONTAL ),
m_nPreviewScaleFactor( 1.0 )
{	
	SetDragEnabled( false );
	SetDropEnabled( false );
	
	CComicVGUIHelper::LocalizeWCHAR( L"#CC_PageTransportPage_NoActiveComicBook", 64, m_pNoComicBookString );
}

CComicPageTransportView::~CComicPageTransportView()
{

}

//-----------------------------------------------------------------------------

void CComicPageTransportView::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_NoComicFont = pScheme->GetFont( "DmePropertyVeryLarge", IsProportional() );

}

//==============================================================================

void CComicPageTransportView::SetLayoutType( ComicTransportLayoutTypes_t layoutType )
{
	if( m_nLayoutType = layoutType )
	{
		m_nLayoutType = layoutType;
	}
}


ComicTransportLayoutTypes_t CComicPageTransportView::GetLayoutType()
{
	return m_nLayoutType;
}


void CComicPageTransportView::SetFirstVisiblePageNumber( int newValue, bool needsRefresh )
{
	m_nFirstVisiblePageNumber = newValue;
	if(needsRefresh) 
	{
		PerformLayout( );
	}
}

int CComicPageTransportView::GetFirstVisiblePageNumber()
{
	return m_nFirstVisiblePageNumber;
}

int CComicPageTransportView::GetVisiblePages()
{
	int viewWidth, viewHeight;
	GetSize( viewWidth, viewHeight );

	int currentMeasure = 0;
	int counter = 0;
	for( counter=0; counter < m_PageImages.Count(); counter++ )
	{
		int pageImageWidth, pageImageHeight;
		m_PageImages[counter]->GetSize(pageImageWidth, pageImageHeight );
		if( m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL )
		{
			currentMeasure += pageImageWidth;
			if( currentMeasure >= viewWidth )
			{
				break;
			}
		}
		else if( m_nLayoutType == TRANSPORT_LAYOUT_VERTICAL )
		{
			currentMeasure += pageImageHeight;
			if( currentMeasure >= viewHeight )
			{
				break;
			}
		}
	}

	return counter;
}

//=============================================================================

void CComicPageTransportView::ResetPageImages()
{
	float previewFactor = TransportPageImageMaximumScale * m_nPreviewScaleFactor;
	int previewPagesCount = m_PageImages.Count();
	for( int i = 0; i < previewPagesCount; i++ )
	{
		m_PageImages[i]->SetPage( NULL, previewFactor );
	}
}

void CComicPageTransportView::PerformLayout()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *comicBook = controller->GetActiveComicBook();
	int viewWidth, viewHeight;
	GetSize( viewWidth, viewHeight );

	if( !comicBook || viewHeight < 30 )
	{
		return;
	}

	int previewPagesCount = m_PageImages.Count();
	float previewFactor = TransportPageImageMaximumScale * m_nPreviewScaleFactor;
	int comicBookPageCount = comicBook ? comicBook->GetPageCount() : 0;

	int currentMeasure = 0;
	int maximumMeasure = (m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL) ? viewWidth : viewHeight;
	int currentPreviewPageCounter = 0;
	CComicPageTransportPageImage *currentPageImage = NULL;
	int currentPageImageWidth, currentPageImageHeight;
	CDmeComicPage *currentPage = NULL;
	int currentX = 0;
	int currentY = 0;

	CDmeComicSettings *pSettings = controller->GetComicSettings();
	int nDefaultPreviewPageWidth = pSettings->GetDefaultPageWidthInPixel() * previewFactor;
	int nDefaultPreviewPageHeight = pSettings->GetDefaultPageHeightInPixel() * previewFactor;
	int nPreviewPageMaximumWidth = max( nDefaultPreviewPageWidth, controller->GetPagePreviewMaximumWidth() * m_nPreviewScaleFactor);
	int nPreviewPageMaximumHeight = max( nDefaultPreviewPageHeight, controller->GetPagePreviewMaximumHeight() * m_nPreviewScaleFactor);
	int completeBorderWidth = CComicPageTransportPageImage::GetCompleteBorderWidth();
	int completeBorderHeight = CComicPageTransportPageImage::GetCompleteBorderHeight();

	while( currentMeasure < maximumMeasure )
	{
		if( (comicBookPageCount == 0) || m_nFirstVisiblePageNumber == 0 || (currentPreviewPageCounter + m_nFirstVisiblePageNumber > comicBookPageCount ) )
		{
			currentPage = NULL;
		}
		else
		{
			currentPage = comicBook->GetPages()[currentPreviewPageCounter + m_nFirstVisiblePageNumber - 1];
		}

		if( currentPreviewPageCounter >= previewPagesCount )
		{			
			currentPageImage = new CComicPageTransportPageImage( this, "TransportPageImage");
			m_PageImages.AddToTail( currentPageImage );
		}
		else
		{
			currentPageImage = m_PageImages[currentPreviewPageCounter];
		}

		currentPageImage->SetPage( currentPage, previewFactor );
		currentPageImageWidth = currentPage ? currentPage->GetPageWidthInPixel() * previewFactor : nDefaultPreviewPageWidth;
		currentPageImageHeight = currentPage ? currentPage->GetPageHeightInPixel() * previewFactor : nDefaultPreviewPageHeight;

		if( comicBookPageCount > 0 )
		{
			if( m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL )
			{
				currentPageImageHeight = nPreviewPageMaximumHeight;
			}
			else
			{
				currentPageImageWidth = nPreviewPageMaximumWidth;
			}
		}

		currentPageImage->SetPos( currentX, currentY );
		currentPageImage->SetSize( currentPageImageWidth + completeBorderWidth, 
			currentPageImageHeight +  completeBorderHeight );

		currentX += m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL ? currentPageImageWidth + completeBorderWidth: 0;
		currentY += m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL ? 0 : currentPageImageHeight + completeBorderHeight;
		currentMeasure = m_nLayoutType == TRANSPORT_LAYOUT_HORIZONTAL ? currentX : currentY;
		currentPageImage->SetVisible( true );
		currentPageImage->Repaint();

		currentPreviewPageCounter++;
	}

	// the rest is not visible: otherwise we will see artifacts
	while( currentPreviewPageCounter < m_PageImages.Count() )
	{
		m_PageImages[ currentPreviewPageCounter++ ]->SetVisible( false );
	}
}

void CComicPageTransportView::OnSizeChanged( int nNewWidth, int nNewHeight )
{
	if( nNewHeight > 0 ) 
	{	
		CComicBookController *controller = CComicBookController::SharedController();
		int nMaximumPreviewWidth = controller->GetPagePreviewMaximumWidth() + CComicPageTransportPageImage::GetCompleteBorderWidth();
		int nMaximumPreviewHeight = controller->GetPagePreviewMaximumHeight() + CComicPageTransportPageImage::GetCompleteBorderHeight();

		if( nNewHeight <= nMaximumPreviewHeight && m_nLayoutType != TRANSPORT_LAYOUT_HORIZONTAL )
		{
			CComicPageTransportPage *parent = (CComicPageTransportPage *)( this->GetParent());
			parent->OnSetLayout( TRANSPORT_LAYOUT_HORIZONTAL );
		}
		else if( nNewWidth <= nMaximumPreviewWidth && m_nLayoutType != TRANSPORT_LAYOUT_VERTICAL)
		{
			CComicPageTransportPage *parent = (CComicPageTransportPage *)( this->GetParent());
			parent->OnSetLayout( TRANSPORT_LAYOUT_VERTICAL );
		}
	}
	BaseClass::OnSizeChanged( nNewWidth, nNewHeight );
	if( nNewHeight > 0 )
	{
		Repaint();
	}
}

void CComicPageTransportView::OnMousePressed( vgui::MouseCode code )
{
	BaseClass::OnMousePressed(code);

	if( code == MOUSE_RIGHT )
	{
		OnOpenContextMenu( );
	}
}

//-----------------------------------------------------------------------------

vgui::Menu *CComicPageTransportView::CreateAddPageMenu( vgui::Menu *parentMenu, vgui::Panel *target )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_AddPage" );
	int id = 0;

	// CComicPageTransportPage *parent = (CComicPageTransportPage *)( this->GetParent());

	id = returnMenu->AddCheckableMenuItem( "1920 x 1080", new KeyValues( "AddPageWithDimension", "x", 1920, "y", 1080 ), target  );
	id = returnMenu->AddCheckableMenuItem( "1920 x 810", new KeyValues( "AddPageWithDimension", "x", 1920, "y", 810 ), target  );
	id = returnMenu->AddCheckableMenuItem( "1920 x 540", new KeyValues( "AddPageWithDimension", "x", 1920, "y", 540 ), target  );
	id = returnMenu->AddCheckableMenuItem( "1920 x 270", new KeyValues( "AddPageWithDimension", "x", 1920, "y", 270 ), target );
	id = returnMenu->AddCheckableMenuItem( "1080 x 1920", new KeyValues( "AddPageWithDimension", "x", 1080, "y", 1920 ), target );
	id = returnMenu->AddCheckableMenuItem( "810 x 1920", new KeyValues( "AddPageWithDimension", "x", 810, "y", 1920 ), target );
	id = returnMenu->AddCheckableMenuItem( "540 x 1920", new KeyValues( "AddPageWithDimension", "x", 540, "y", 1920 ), target );
	id = returnMenu->AddCheckableMenuItem( "270 x 1920", new KeyValues( "AddPageWithDimension", "x", 270, "y", 1920 ), target );
	id = returnMenu->AddCheckableMenuItem( "1920 x 1920", new KeyValues( "AddPageWithDimension", "x", 1920, "y", 1920 ), target );
	returnMenu->AddSeparator();
	id = returnMenu->AddCheckableMenuItem( "#CC_Menu_AddCustomPage", new KeyValues( "ShowCustomPageDialog" ), target );
	returnMenu->SetItemEnabled( id, true );

	return returnMenu;
}

vgui::Menu *CComicPageTransportView::CreateLayoutMenu( vgui::Menu *parentMenu, vgui::Panel *target, ComicTransportLayoutTypes_t layoutType )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Layout" );
	int id = 0;

	id = returnMenu->AddCheckableMenuItem( "#CC_Menu_LayoutHorizontal", new KeyValues( "SetLayout", "direction", (int)TRANSPORT_LAYOUT_HORIZONTAL ), target );
	returnMenu->SetMenuItemChecked( id, layoutType == TRANSPORT_LAYOUT_HORIZONTAL );
	id = returnMenu->AddCheckableMenuItem( "#CC_Menu_LayoutVertical", new KeyValues( "SetLayout", "direction", (int)TRANSPORT_LAYOUT_VERTICAL ), target );
	returnMenu->SetMenuItemChecked( id, layoutType == TRANSPORT_LAYOUT_VERTICAL );

	return returnMenu;
}

vgui::Menu *CComicPageTransportView::CreateEditMenu( vgui::Menu *parentMenu, vgui::Panel *target )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Edit" );
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_Cut", new KeyValues( "Cut" ), target );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Copy", new KeyValues( "Copy" ), target );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Paste", new KeyValues( "Paste" ), target );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Delete", new KeyValues( "Delete" ), target );
	returnMenu->SetItemEnabled( id, true );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_SelectAll", new KeyValues( "SelectAll" ), target );
	returnMenu->SetItemEnabled( id, false );
	return returnMenu;
}

vgui::Menu *CComicPageTransportView::CreatePageGoMenu( vgui::Menu *parentMenu, vgui::Panel *target )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_GoPage" );
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_GoFirstPage", new KeyValues( "GoFirstPage" ), target );
	id = returnMenu->AddMenuItem( "#CC_Menu_GoLastPage", new KeyValues( "GoLastPage" ), target );
	id = returnMenu->AddMenuItem( "#CC_Menu_GoPreviousPage", new KeyValues( "GoPreviousPage" ), target );
	id = returnMenu->AddMenuItem( "#CC_Menu_GoNextPage", new KeyValues( "GoNextPage" ), target);
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_GoVisiblePagesBackward", new KeyValues( "GoVisiblePagesBackward" ), target );
	id = returnMenu->AddMenuItem( "#CC_Menu_GoVisiblePagesForward", new KeyValues( "GoVisiblePagesForward" ), target );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_GoSelectedPage", new KeyValues( "GoSelectedPage" ), target );

	return returnMenu;
}

void CComicPageTransportView::OnOpenContextMenu( )
{
	DebugLog( "" );
	if ( m_hContextMenu.Get() ) 
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}
	m_hContextMenu = new vgui::Menu( this, "Action Menu" );

	int id = 0;
	char addPageString[255];
	char localizedString[100];
	CDmeComicSettings *pSettings = CComicBookController::SharedController()->GetComicSettings();
	CComicVGUIHelper::Localize( "#CC_Menu_CreateNewPage", 100, localizedString );
	V_snprintf( addPageString, 255, "%s (%dx%d)", localizedString, 
		pSettings->GetDefaultPageWidthInPixel(), 
		pSettings->GetDefaultPageHeightInPixel());

	id = m_hContextMenu->AddMenuItem( addPageString, new KeyValues( "CreateNewPage" ), this->GetParent() );
	// m_hContextMenu->SetItemEnabled( id, true );
	m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_AddPage", this, CreateAddPageMenu( m_hContextMenu, this->GetParent()) );
	m_hContextMenu->AddSeparator();
	id = m_hContextMenu->AddMenuItem( "#CC_Menu_CreateNewComic", new KeyValues( "CreateNewComic" ), this->GetParent() );
	m_hContextMenu->AddSeparator();
	m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Edit", this, CreateEditMenu( m_hContextMenu, this->GetParent()) );
	m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Layout", this, CreateLayoutMenu( m_hContextMenu, this->GetParent(), GetLayoutType() ) );
	m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_GoPage", this, CreatePageGoMenu( m_hContextMenu, this->GetParent()) );	
	m_hContextMenu->AddSeparator();
	id = m_hContextMenu->AddMenuItem( "#CC_Menu_ComicSettings", new KeyValues( "ShowComicSettingsInMovieMaker" ), this->GetParent() );

	CComicSFMHelper::PlaceContextMenuInMovieMaker( this, m_hContextMenu.Get(), NULL );
}

//=============================================================================

void CComicPageTransportView::Repaint()
{
	for( int i=0; i < m_PageImages.Count(); i++ ) 
	{
		m_PageImages[i]->Repaint( );
	}
	BaseClass::Repaint();
}

void CComicPageTransportView::Paint()
{
	int width, height;
	GetSize( width, height );

	CDmeComicBook *comicBook = CComicBookController::SharedController()->GetActiveComicBook();
	if( comicBook )
	{
		// BaseClass::Paint();
	}
	else 
	{
		vgui::surface()->DrawSetTextColor( Color (39, 39, 39, 255) );
		vgui::surface()->DrawSetTextFont( m_NoComicFont );
		vgui::surface()->DrawSetTextPos( 10, 20 );
		vgui::surface()->DrawPrintText( m_pNoComicBookString, V_wcslen( m_pNoComicBookString ) );
	}
	
}

//-----------------------------------------------------------------------------

void CComicPageTransportView::UpdateSourceContextOfPage( CCairoContext *sourceContext, CDmeComicPage *page, float scaleFactor )
{
	if( page && sourceContext ) 
	{
		for( int i=0; i < m_PageImages.Count(); i++ ) 
		{
			if( m_PageImages[i]->GetPage() == page ) 
			{
				m_PageImages[i]->Repaint();
				m_PageImages[i]->Paint();
				break;
			}
		}
	}
}



//-----------------------------------------------------------------------------

void CComicPageTransportView::HandleDropComicPageOnView( CDmeComicPage *droppedPage, 
														 float scaledX,
														 float scaledY )
{
	DebugLog( "DROP %p", droppedPage );
	if( scaledX < 0.0 && scaledY < 0.0 )
	{
		// insert after selected page and select
		// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Drop comic page", 0 );
		CComicBookController *controller = CComicBookController::SharedController();
		CDmeComicBook *activeBook = controller->GetActiveComicBook();
		CDmeComicPage *selectedPage = controller->GetSelectedComicPage();
		activeBook->AddPage( droppedPage, selectedPage, true );
	}
}

void CComicPageTransportView::HandleDropKeyValuesListOnView( CUtlVector< KeyValues * >& keyValuesList,
																float scaledX, 
																float scaledY)
{
	for( int i=0; i<keyValuesList.Count(); i++ )
	{
		KeyValues *currentKeyValues = keyValuesList[i];
		if( CComicSFMHelper::IsKeyValues< CDmeComicPage >( currentKeyValues ) )
		{
			CDmeComicPage *droppedPage = NULL;
			bool success = CComicSFMHelper::GetFromKeyValues< CDmeComicPage >( currentKeyValues, droppedPage );
			if( success )
			{
				droppedPage = droppedPage->Copy( TD_DEEP );
				CComicBookController *controller = CComicBookController::SharedController();
				droppedPage->SetFileId( controller->GetActiveFileId(), TD_ALL, TD_DEEP );
				droppedPage->EnsureShotsOfPageAreInDocument(  );
				HandleDropComicPageOnView( droppedPage, scaledX, scaledY );
			}
		}
	}
}