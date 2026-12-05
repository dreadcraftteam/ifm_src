//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "comicbookpasteboard.h"
#include "dmecomicpanel.h"
#include "dmecomicbook.h"
#include "dmecomicpage.h"
#include "comiceditorpage.h"
#include "comicpagetransportpage.h"
#include "comictemplatespage.h"
#include "comicbooklogging.h"
#include "comicsfmhelper.h"
#include "comicrendertask.h"
#include "comictemplatecontroller.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicBookController::OnLDRResultWritten( int nCurrentSample, int nTotalSamples )
{
	bool isFirstSample = (nCurrentSample == 0);
	bool isFinalSample = (nCurrentSample == nTotalSamples - 1);

	if( isFirstSample || isFinalSample ) 
	{
		DmeTime_t currentTime = CComicSFMHelper::GetCurrentTimeFromMovieMaker( );
		CComicRenderTask::UpdateRenderingForTime( currentTime, NULL );	
		if( isFinalSample ) 
		{
			CComicRenderTask::FinalizeRenderingForTime( currentTime );
		} 
	}
}

//==============================================================================

void CComicBookController::OnMovieMakerDocumentHasChanged()
{
	DebugLog( "new document got loaded" );

	// to ensure availability of settings and templates
	this->GetComicSettings();
	CComicTemplateController::SharedTemplates();

	GeneralPasteboard()->Reset( );

	m_PagePreviewToCairoContextDatabase.RemoveAll();
	m_PagePreviewToCairoContextDatabase.Purge();
	
	CDmeComicBook *activeComicBook = GetActiveComicBook();
	if( activeComicBook )
	{
		for( int i = 0; i < activeComicBook->GetPageCount(); i++)
		{	
			UpdatePagePreviewDatabaseWithPageAndContext( activeComicBook->GetPages()[i], NULL, 1.0, true );
		}
	}

	if(m_pComicEditorPage) 
	{
		m_pComicEditorPage->OnDocumentHasChanged();
	}
	if(m_pComicPageTransportPage) 
	{
		m_pComicPageTransportPage->OnDocumentHasChanged();
	}
	if(m_pComicTemplatesPage) 
	{
		m_pComicTemplatesPage->OnDocumentHasChanged();
	}

	ActionGotoFirstPage();
}

void CComicBookController::OnMovieMakerGotDirty()
{
	DebugLog( "" );
	DmeTime_t currentPanelTime = CComicSFMHelper::GetCurrentTimeFromMovieMaker();
	if( currentPanelTime != m_LastPanelTime && currentPanelTime.IsValid())
	{
		DebugLog( "panel time has changed" );
	}
	m_LastPanelTime = currentPanelTime;
}

void CComicBookController::OnMovieMakerShotGotRemoved( CDmeClip *aShot )
{
	DebugLog( "" );
	CDmeComicBook *activeComicBook = GetActiveComicBook();
	if( activeComicBook && aShot->IsA< CDmeFilmClip >())
	{
		CUtlVector< CDmeComicPanel * > panelList;
		activeComicBook->FindPanelsForShotAndGlobalTime( CastElement< CDmeFilmClip >(aShot), NULL, panelList );

		int countPanelList = panelList.Count();
		if( countPanelList > 0 ) 
		{
			for( int i=0; i < countPanelList; i++ ) 
			{
				panelList[i]->SetShot( NULL );
				panelList[i]->GetPage()->SetDirty( true );
			}
		} 

	}
}