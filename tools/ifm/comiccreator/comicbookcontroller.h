//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICBOOKCONTROLLER_H
#define COMICBOOKCONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

#include "comicmodes.h"
#include "comicbookdefines.h"

#ifdef CCTESTBED
#include "cctestbedenvironment.h"
#else
#include "MovieMaker.h"
#include "MovieDoc.h"
#endif

class CDmeComicSettings;
class CComicEditorPage;
class CComicPageTransportPage;
class CComicTemplatesPage;
class CDmeComicPage;
class IWindowPositionMgr;
class CIFMTool;
class CMovieDoc;
class CDmElement;
class CDmeComicBook;
class CDmeComicPage;
class CDmeComicPanel;
class CDmeComicBalloon;
class CCairoContext;
class CDmeFilmClip;
class IDataModel;
class CDmeClip;
class CDmeComicSettings;
class CComicBookPasteboard;
class CComicCustomPageDialog;

class CComicBookController 
{
public:
	static CComicBookController *SharedController();
	~CComicBookController();


	// Pasteboard
	static CComicBookPasteboard *GeneralPasteboard();
	void ActionPasteUnicodeStringFromPasteboard( bool ignoreFirstBalloon = false );

	// Data
	DmFileId_t GetActiveFileId();
	CDmeComicBook *GetActiveComicBook();
	CDmeComicPage *GetSelectedComicPage();
	CDmeComicSettings *GetComicSettings();

	// Notification from MovieMaker
	virtual void OnLDRResultWritten( int nCurrentSample, int nTotalSamples );
	virtual void OnMovieMakerDocumentHasChanged();
	virtual void OnMovieMakerGotDirty();
	virtual void OnMovieMakerShotGotRemoved( CDmeClip *aShot );

	// Pages
	void CreatePages();
	bool IsDuringPagesCreation();
	void DestroyPages();

	void SetEditorPage( CComicEditorPage *pPage );
	CComicEditorPage *GetEditorPage();
	
	void SetPageTransportPage( CComicPageTransportPage *pPage );
	CComicPageTransportPage *GetPageTransportPage();
	void UpdatePageTransportPageWithContext( CDmeComicPage *page, CCairoContext *sourceContext, float scaleFactor );
	void UpdatePageTransportPageContent( bool performRelayout );

	void SetTemplatesPage( CComicTemplatesPage *pPage );
	CComicTemplatesPage *GetTemplatesPage();

	// Actions
	void ActionCreateNewComic( int pageWidth = 0, int pageHeight = 0 );
	CDmeComicPage *ActionAddNewPage( int pageWidth = 0, int pageHeight = 0, bool withBalloon = false );
	void ActionDeletePage( CDmeComicPage *pPage );
	void ActionSelectPage( CDmeComicPage *pPage );
	CDmeComicPanel *ActionAddNewPanel( float x = UNKNOWN_COORDINATE, float y = UNKNOWN_COORDINATE,
		CDmeFilmClip *aShot = NULL, DmeTime_t globalShotTime = DmeTime_t(0), bool ensureNoOverlapping = false );
	CDmeComicBalloon *ActionAddNewBalloon( float x = UNKNOWN_COORDINATE, float y = UNKNOWN_COORDINATE );
	void ActionGotoNextPage( );
	void ActionGotoPreviousPage( );
	void ActionGotoFirstPage( );
	void ActionGotoLastPage( );
	void ActionGotoSelectedPage( );
	void ActionGoVisiblePagesForward();
	void ActionGoVisiblePagesBackward();
	void ActionOpenElementInMovieMaker( CDmElement *element, bool bringToFront );
	void ActionOpenComicSettingsInMovieMaker( bool bringToFront );
	void ActionToggleEditorOverlayVisibility();

	bool CComicBookController::GetEditorOverlayIsVisible();

	// Mode
	void EnterMode( ComicEditorMode_t newMode );
	ComicEditorMode_t GetMode( );
	static ComicEditorMode_t Mode( );
	bool CanSelectPanelsInLayoutMode();
	void SetCanSelectPanelsInLayoutMode( bool newValue );
	bool CanSelectBalloonsInLayoutMode();
	void SetCanSelectBalloonsInLayoutMode( bool newValue );

	// Database for Page preview
	CCairoContext *GetPreviewContextForPage( CDmeComicPage *page );
	void UpdatePagePreviewDatabaseWithPageAndContext( CDmeComicPage *page, CCairoContext *sourceContext, float scaleFactor, bool createEmptyPage = false );
	int GetPagePreviewMaximumWidth();
	int GetPagePreviewMaximumHeight();

	// MISC
	void DefaultPageWidthAndHeightHasChanged( int pageWidth, int pageHeight );
	
private:
	CComicBookController();

	vgui::DHANDLE< CComicEditorPage > m_pComicEditorPage;
	vgui::DHANDLE< CComicPageTransportPage > m_pComicPageTransportPage;
	vgui::DHANDLE< CComicTemplatesPage > m_pComicTemplatesPage;
	bool m_bIsDuringPagesCreation;

	DmeTime_t m_LastPanelTime;
	
	CComicBookPasteboard *m_GeneralPasteboard;

	ComicEditorMode_t m_nMode;
	bool m_bCanSelectPanelsInLayoutMode;
	bool m_bCanSelectBalloonsInLayoutMode;

	// databases
	CUtlMap< CDmeComicPage*, CCairoContext* > m_PagePreviewToCairoContextDatabase;
	int m_nPagePreviewMaximumWidth;
	int m_nPagePreviewMaximumHeight;

};

#endif // COMICBOOKCONTROLLER_H
