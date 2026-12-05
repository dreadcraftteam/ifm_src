//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "dmecomicbook.h"
#include "dmecomicpage.h"
#include "comiceditorpage.h"
#include "comicpagetransportpage.h"
#include "comictemplatespage.h"
#include "comicpageview.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "comicmodelfactory.h"
#include "dmecomicsettings.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "comicrendertask.h"
#include "comiccustompagedialog.h"
#include "comicbookpasteboard.h"
#include "movieobjects/dmeusersettings.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

void CComicBookController::ActionCreateNewComic( int pageWidth, int pageHeight )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Create New Comic" );

	CDmeComicBook *pCurrentComicBook = GetActiveComicBook();
	if( pCurrentComicBook ) 
	{
		CComicVGUIHelper::DisplayModalMessageBox( "#CC_ActiveComicAlreadyExists_Title", "#CC_ActiveComicAlreadyExixts_Message" );
	} 
	else 
	{
		if( pageWidth == 0 || pageHeight == 0 )
		{
			CDmeComicSettings *pSettings = GetComicSettings();
			pageWidth = pSettings->GetDefaultPageWidthInPixel();
			pageHeight = pSettings->GetDefaultPageHeightInPixel();
		}
		CDmeComicBook *pNewComicBook = CComicModelFactory::CreateNewComicBook(
			"#CC_ComicBookTitle", pageWidth, pageHeight);
		ActionSelectPage( pNewComicBook->GetPages().Element(0) );
	}
	CComicSFMHelper::GetMainToolFromMovieMaker()->RefreshProperties();

	m_pComicEditorPage->GetPageView()->RequestFocus();
}

CDmeComicPage *CComicBookController::ActionAddNewPage( int pageWidth, int pageHeight, bool withBalloon )
{
	CDmeComicBook *pCurrentComicBook = GetActiveComicBook();
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add New Page" );
	CDmeComicPage *pNewPage = NULL;
	if( pCurrentComicBook ) 
	{
		if( pageWidth == 0 || pageHeight == 0 )
		{
			CDmeComicSettings *pSettings = GetComicSettings();
			pageWidth = pSettings->GetDefaultPageWidthInPixel();
			pageHeight = pSettings->GetDefaultPageHeightInPixel();
		}
		pNewPage = CComicModelFactory::CreateNewComicPage( pCurrentComicBook, 
			pCurrentComicBook->GetSelectedPage(), 
			true,
			pageWidth, 
			pageHeight);
		ActionSelectPage( pNewPage );
	} 
	else 
	{
		ActionCreateNewComic( pageWidth, pageHeight );		
	}
	CDmeComicPage *currentPage = GetSelectedComicPage();
	if( withBalloon && currentPage ) 
	{
		float defaultX = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderX", 30.f );
		float defaultY = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderY", 30.f );

		CDmeComicBalloon *pNewBalloon = CComicModelFactory::CreateNewComicBalloon( currentPage, defaultX, defaultY, false );
		m_pComicEditorPage->SelectObject( pNewBalloon );
		m_pComicEditorPage->GetPageView()->SetNeedsRedraw( true );
	}

	CComicSFMHelper::GetMainToolFromMovieMaker()->RefreshProperties();
	m_pComicEditorPage->GetPageView()->RequestFocus();
	return pNewPage;
}

void CComicBookController::ActionDeletePage( CDmeComicPage *pPage )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Delete Page" );

	CDmeComicBook *pCurrentComicBook = GetActiveComicBook();
	if( pCurrentComicBook && pPage ) 
	{
		bool pageToRemoveIsSelectedPage = (pCurrentComicBook->GetSelectedPage() == pPage);
		bool pageToRemoveIsLastPage = pPage->IsLastPage();
		int pageNumber = pageToRemoveIsLastPage ? pPage->GetPageNumber() - 1 : pPage->GetPageNumber();
		bool success = pCurrentComicBook->RemovePage( pPage );
		UpdatePagePreviewDatabaseWithPageAndContext( pPage, NULL, 1.0);
		if( success && pageToRemoveIsSelectedPage && pageNumber > 0)
		{
			ActionSelectPage( pCurrentComicBook->GetPageWithPageNumber( pageNumber ));
		}
		else
		{
			ActionSelectPage( NULL );
		}
	}
}

void CComicBookController::ActionSelectPage( CDmeComicPage *pPage )
{
	CDmeComicBook *pCurrentComicBook = GetActiveComicBook();
	if( pCurrentComicBook ) 
	{
		m_pComicEditorPage->SelectedPageWillChange( pPage );
		pCurrentComicBook->SetSelectedPage( pPage );
		m_pComicEditorPage->SelectedPageHasChanged( pPage );
		m_pComicPageTransportPage->EnsureSelectedPageIsVisible();
		m_pComicEditorPage->GetPageView()->RequestFocus();
	}
}

CDmeComicPanel *CComicBookController::ActionAddNewPanel(float x, float y, CDmeFilmClip *aShot, DmeTime_t globalShotTime, bool ensureNoOverlapping )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add New Panel" );

	CDmeComicPage *currentPage = GetSelectedComicPage();
	CDmeComicPanel *pNewPanel = NULL;
	if(currentPage) 
	{
		bool renderingIsAvailable = (aShot != NULL);
		CDmeFilmClip *currentShot = aShot;
		DmeTime_t currentHeadTime = globalShotTime;

		if( aShot == NULL )
		{
			currentShot = CComicSFMHelper::GetCurrentShotFromMovieMaker( );
			currentHeadTime =  CComicSFMHelper::GetCurrentTimeFromMovieMaker();
		}

		if( currentShot == NULL || !currentHeadTime.IsValid()  )
		{
			CComicVGUIHelper::DisplayModalMessageBox( "#CC_NewPanelNoShotExists_Title", "#CC_NewPanelNoShotExists_Message" );	
		}
		else
		{
			float fov = CComicSFMHelper::GetFieldOfViewForShot( currentShot );
			pNewPanel = CComicModelFactory::CreateNewComicPanel( currentPage, x, y, fov, ensureNoOverlapping );
			pNewPanel->AssignCopyOfShot( currentShot, currentHeadTime, false, false );
			m_pComicEditorPage->GetPageView()->RequestFocus();

			if( renderingIsAvailable )
			{
				CComicRenderTask::UpdateRenderingForTime( pNewPanel->GetGlobalShotTime(), pNewPanel );
			}
			else if( currentShot )
			{
				CComicRenderTask::RequestRenderingOfPanelInMovieMaker( pNewPanel );
				m_pComicEditorPage->SelectObject( pNewPanel );
			}
		}
	}
	return pNewPanel;
}



CDmeComicBalloon *CComicBookController::ActionAddNewBalloon( float x, float y)
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add New Balloon" );

	CDmeComicPage *currentPage = GetSelectedComicPage();
	CDmeComicBalloon *pNewBalloon = NULL;

	if( currentPage ) 
	{
		pNewBalloon = CComicModelFactory::CreateNewComicBalloon( currentPage, x, y );
		m_pComicEditorPage->SelectObject( pNewBalloon );
		EnterMode( COMIC_TEXT_MODE );
		m_pComicEditorPage->GetPageView()->RequestFocus();
	}

	return pNewBalloon;
}

//------------------------------------------------------------------------------

void CComicBookController::ActionGotoPreviousPage()
{
	CDmeComicBook *activeComicBook = GetActiveComicBook();
	CDmeComicPage *currentPage = GetSelectedComicPage();
	int newPageNumber = currentPage != NULL ? currentPage->GetPageNumber() - 1 : 0;

	if( newPageNumber > 0 && activeComicBook ) 
	{
		CDmeComicPage *newPage = activeComicBook->GetPages()[newPageNumber - 1];
		ActionSelectPage( newPage );
	} 
}

void CComicBookController::ActionGotoNextPage()
{
	CDmeComicBook *activeComicBook = GetActiveComicBook();
	CDmeComicPage *currentPage = GetSelectedComicPage();
	int newPageNumber = currentPage != NULL ? currentPage->GetPageNumber() + 1 : 0;

	if( activeComicBook && newPageNumber <= activeComicBook->GetPageCount() ) 
	{
		CDmeComicPage *newPage = activeComicBook->GetPages()[newPageNumber - 1];
		ActionSelectPage( newPage );
	}
}

void CComicBookController::ActionGotoFirstPage()
{
	CDmeComicBook *activeComicBook = GetActiveComicBook();

	if( activeComicBook && activeComicBook->GetPageCount() > 0 ) 
	{
		CDmeComicPage *newPage = activeComicBook->GetPages()[0];
		ActionSelectPage( newPage );
	}
}

void CComicBookController::ActionGotoLastPage()
{
	CDmeComicBook *activeComicBook = GetActiveComicBook();

	if( activeComicBook && activeComicBook->GetPageCount() > 0 ) 
	{
		int lastPageNumber = activeComicBook->GetPageCount();
		CDmeComicPage *newPage = activeComicBook->GetPages()[lastPageNumber - 1];
		ActionSelectPage( newPage );
	}
}

void CComicBookController::ActionGoVisiblePagesForward()
{
	GetPageTransportPage()->OnGoVisiblePagesForward();
}

void CComicBookController::ActionGoVisiblePagesBackward()
{
	GetPageTransportPage()->OnGoVisiblePagesBackward();

}

void CComicBookController::ActionGotoSelectedPage( )
{	
	GetPageTransportPage()->EnsureSelectedPageIsVisible();
}

//-----------------------------------------------------------------------------

void CComicBookController::ActionOpenElementInMovieMaker( CDmElement *element, bool bringToFront )
{		
	CComicSFMHelper::ShowElementInMovieMaker( element, bringToFront );
}

void CComicBookController::ActionOpenComicSettingsInMovieMaker( bool bringToFront )
{
	CComicSFMHelper::ShowElementInMovieMaker( GetComicSettings(), bringToFront );
}

//-----------------------------------------------------------------------------

bool CComicBookController::GetEditorOverlayIsVisible()
{
	return CDmeUserSettings::GetSettingsValue< bool >( "ComicCreator\\Editor\\showHUD", true );
}

void CComicBookController::ActionToggleEditorOverlayVisibility()
{
	CDmeUserSettings::SetSettingsValue( "ComicCreator\\Editor\\showHUD", !GetEditorOverlayIsVisible() );
}

//-----------------------------------------------------------------------------

void CComicBookController::ActionPasteUnicodeStringFromPasteboard( bool ignoreFirstBalloon )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Paste Text"  );

	CDmeComicPage *currentPage = GetSelectedComicPage();
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
	CDmeComicBalloon *pNewBalloon = NULL;
	
	bool pasteboardIsUnicodeString = CComicBookController::GeneralPasteboard()->IsUnicodeString();

	if( currentPage && pasteboardIsUnicodeString)
	{
		const wchar_t *pUnicodeString = keyValuesList[0]->GetWString( "unicode" );
		wchar_t pUnicodeCopy[ UNICODE_PASTEBOARD_LENGTH ];
		V_wcsncpy( pUnicodeCopy, pUnicodeString, UNICODE_PASTEBOARD_LENGTH );
		
		wchar_t *currentBalloonText;
		wchar_t *delimiters = L"\r";
		wchar_t *nextToken;

		bool shouldCreateNewBalloon = true;
		bool lastLineWasOnlyLineFeed = false;
		bool thisLineIsOnlyLineFeed = false;
		bool isFirstBalloon = true;

		currentBalloonText = wcstok_s( pUnicodeCopy, delimiters, &nextToken );
		while( currentBalloonText != NULL )
		{
			currentPage = GetSelectedComicPage(); // might have changes through creation if balloons
			int currentBalloonTextLength = V_wcslen(currentBalloonText);

			thisLineIsOnlyLineFeed =  (currentBalloonTextLength == 1 && currentBalloonText[0] == L'\n');
			if( thisLineIsOnlyLineFeed )
			{
				shouldCreateNewBalloon = true;
				if( lastLineWasOnlyLineFeed ) 
				{
					int thisPageWidth = currentPage->GetPageWidthInPixel();
					int thisPageHeight = currentPage->GetPageHeightInPixel();
					UpdatePagePreviewDatabaseWithPageAndContext( currentPage, NULL, 1.0, true );
					ActionAddNewPage( thisPageWidth, thisPageHeight, false );
				}
			}
			if( !thisLineIsOnlyLineFeed )
			{
				if( shouldCreateNewBalloon )
				{
					if( ignoreFirstBalloon && isFirstBalloon )
					{
						isFirstBalloon = false;
					}
					else
					{
						pNewBalloon = CComicModelFactory::CreateNewComicBalloon( GetSelectedComicPage(), UNKNOWN_COORDINATE, UNKNOWN_COORDINATE, false );
						isFirstBalloon = false;
					}				
					shouldCreateNewBalloon = false;
				}
				if( pNewBalloon )
				{
					if( !lastLineWasOnlyLineFeed )
					{
						pNewBalloon->GetTextBox()->InsertUnicodeString( L"\r" ); // must insert new line
					}
					pNewBalloon->GetTextBox()->InsertUnicodeString( currentBalloonText );
				}
			}
			lastLineWasOnlyLineFeed = thisLineIsOnlyLineFeed;
			currentBalloonText = wcstok_s( NULL, delimiters, &nextToken );
		}
	}
	
	if( pNewBalloon )
	{
		m_pComicEditorPage->SelectObject( pNewBalloon );
		m_pComicEditorPage->GetPageView()->SetNeedsRedraw( true );
		CComicSFMHelper::GetMainToolFromMovieMaker()->RefreshProperties();
		m_pComicEditorPage->GetPageView()->RequestFocus();
	}
	EnterMode( COMIC_TEXT_MODE );
}

