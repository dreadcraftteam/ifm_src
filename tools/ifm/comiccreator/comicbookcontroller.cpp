//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "comicbooklogging.h"
#include "comiceditorpage.h"
#include "comicpagetransportpage.h"
#include "comictemplatespage.h"
#include "comicbookpasteboard.h"
#include "comicsfmhelper.h"
#include "dmecomicsettings.h"
#include "comicmoviemakerstate.h"
#include "comictemplatecontroller.h"
#include "toolutils/savewindowpositions.h"
#include "datamodel/dmelement.h"
#include "dme_controls/RecordingState.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------


CComicBookController::CComicBookController( ) :
	m_PagePreviewToCairoContextDatabase( DefLessFunc( CDmeComicPage * ) ),
	m_nPagePreviewMaximumWidth( 0 ),
	m_nPagePreviewMaximumHeight( 0 )
{
	m_LastPanelTime = DMETIME_INVALID;

	m_GeneralPasteboard = new CComicBookPasteboard();
	
	m_nMode = COMIC_LAYOUT_MODE;
	m_bCanSelectPanelsInLayoutMode = true;
	m_bCanSelectBalloonsInLayoutMode = true;

	// g_pDataModel->TraceUndo( true );
}

CComicBookController::~CComicBookController()
{
	DebugLog(" Destructor ");

	m_pComicEditorPage = NULL;
	m_pComicPageTransportPage = NULL;
	m_pComicTemplatesPage = NULL;
}

CComicBookController* CComicBookController::SharedController()
{
	static CComicBookController *s_SharedComicBookController;
	if(!s_SharedComicBookController) 
	{
		s_SharedComicBookController = new CComicBookController();
	}
	return s_SharedComicBookController;
}

//------------------------------------------------------------------------------

CComicBookPasteboard *CComicBookController::GeneralPasteboard()
{
	return CComicBookController::SharedController()->m_GeneralPasteboard;
}

//-----------------------------------------------------------------------------

void CComicBookController::EnterMode( ComicEditorMode_t newMode )
{
	if( (newMode == COMIC_CONTENT_MODE || newMode == COMIC_VIEWPORT_SUBMODE)
		&& (m_nMode == COMIC_LAYOUT_MODE || m_nMode == COMIC_TEXT_MODE ) )
	{
		CComicMovieMakerState::SaveAndSetupMovieMakerForComic();
	}
	else if( (newMode == COMIC_LAYOUT_MODE || newMode == COMIC_TEXT_MODE)
		&& (m_nMode == COMIC_CONTENT_MODE || m_nMode == COMIC_VIEWPORT_SUBMODE ) )
	{
		CComicMovieMakerState::Restore();
	}
	
	m_nMode = newMode;
	
	if( m_pComicEditorPage )
	{
		m_pComicEditorPage->OnModeHasChanged();
	}
}

ComicEditorMode_t CComicBookController::GetMode( )
{
	return m_nMode;
}

ComicEditorMode_t CComicBookController::Mode( )
{
	return CComicBookController::SharedController()->GetMode();
}


bool CComicBookController::CanSelectPanelsInLayoutMode()
{
	return m_bCanSelectPanelsInLayoutMode;
}

void CComicBookController::SetCanSelectPanelsInLayoutMode( bool newValue )
{
	m_bCanSelectPanelsInLayoutMode = newValue;
}


bool CComicBookController::CanSelectBalloonsInLayoutMode()
{
	return m_bCanSelectBalloonsInLayoutMode;
}

void CComicBookController::SetCanSelectBalloonsInLayoutMode( bool newValue )
{
	m_bCanSelectBalloonsInLayoutMode = newValue;
}

//-----------------------------------------------------------------------------

void CComicBookController::DefaultPageWidthAndHeightHasChanged( int pageWidth, int pageHeight )
{
	DebugLog( "%d %d", pageWidth, pageHeight );
	m_pComicPageTransportPage->UpdateContent( true );
}

//-----------------------------------------------------------------------------

