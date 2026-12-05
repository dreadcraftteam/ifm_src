//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "comicbookdefines.h"
#include "comiceditorpage.h"
#include "comicpagetransportpage.h"
#include "comictemplatespage.h"
#include "dmecomicpage.h"
#include "cairocontext.h"
#include "comicbooklogging.h"
#include "comicpagetransportpageimage.h"
#include "toolutils/savewindowpositions.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

bool CComicBookController::IsDuringPagesCreation()
{
	return m_bIsDuringPagesCreation;
}

void CComicBookController::CreatePages()
{
	m_bIsDuringPagesCreation = true;
	m_pComicEditorPage = new CComicEditorPage( NULL, COMICEDITORPAGE_MENUTEXT );
	m_pComicPageTransportPage = new CComicPageTransportPage( NULL, COMICPAGETRANSPORTPAGE_MENUTEXT );
	m_pComicTemplatesPage = new CComicTemplatesPage( NULL, COMICTEMPLATESPAGE_MENUTEXT );
	m_bIsDuringPagesCreation = false;
}

void CComicBookController::DestroyPages()
{
	if ( m_pComicEditorPage.Get() )
	{
		delete m_pComicEditorPage.Get();
		m_pComicEditorPage = NULL;
	}
	if ( m_pComicTemplatesPage.Get() )
	{
		delete m_pComicTemplatesPage.Get();
		m_pComicTemplatesPage = NULL;
	}
	if ( m_pComicPageTransportPage.Get() )
	{
		delete m_pComicPageTransportPage.Get();
		m_pComicPageTransportPage = NULL;
	}	
}

//------------------------------------------------------------------------------

void CComicBookController::SetEditorPage( CComicEditorPage *pPage )
{
	m_pComicEditorPage = pPage;
}

CComicEditorPage *CComicBookController::GetEditorPage()
{
	return m_pComicEditorPage;
}

void CComicBookController::SetPageTransportPage( CComicPageTransportPage *pPage )
{
	m_pComicPageTransportPage = pPage;
}

CComicPageTransportPage *CComicBookController::GetPageTransportPage()
{
	return m_pComicPageTransportPage;
}

void CComicBookController::SetTemplatesPage( CComicTemplatesPage *pPage )
{
	m_pComicTemplatesPage = pPage;
}

CComicTemplatesPage *CComicBookController::GetTemplatesPage()
{
	return m_pComicTemplatesPage;
}

//-----------------------------------------------------------------------------

void CComicBookController::UpdatePageTransportPageWithContext( CDmeComicPage *page,
															  CCairoContext *sourceContext, 
															  float scaleFactor )
{
	UpdatePagePreviewDatabaseWithPageAndContext( page, sourceContext, scaleFactor );
	if( m_pComicPageTransportPage && page && sourceContext ) 
	{
		m_pComicPageTransportPage->UpdatePageTransportPageWithContext( page, sourceContext, scaleFactor );

	}
}

CCairoContext *CComicBookController::GetPreviewContextForPage( CDmeComicPage *page )
{
	CCairoContext *returnContext = NULL;
	if( page != NULL )
	{
		int index = m_PagePreviewToCairoContextDatabase.Find( page );
		if( index != m_PagePreviewToCairoContextDatabase.InvalidIndex() )
		{
			returnContext = m_PagePreviewToCairoContextDatabase[index];
		}
	}
	return returnContext;
}

int CComicBookController::GetPagePreviewMaximumWidth()
{
	return m_nPagePreviewMaximumWidth;
}

int CComicBookController::GetPagePreviewMaximumHeight()
{
	return m_nPagePreviewMaximumHeight;
}


void CComicBookController::UpdatePagePreviewDatabaseWithPageAndContext( CDmeComicPage *page,
																	    CCairoContext *sourceContext,
																		float scaleFactor,
																		bool createEmptyPage
																		)
{
	if( page )
	{
		int index = m_PagePreviewToCairoContextDatabase.Find( page );
		CCairoContext *currentPageCacheContext = NULL;

		if( sourceContext == NULL && createEmptyPage == false)
		{
			if( index != m_PagePreviewToCairoContextDatabase.InvalidIndex() )
			{
				currentPageCacheContext = m_PagePreviewToCairoContextDatabase[index];
				m_PagePreviewToCairoContextDatabase.RemoveAt( index );
				delete currentPageCacheContext, currentPageCacheContext = NULL;
				m_nPagePreviewMaximumWidth = 0;
				m_nPagePreviewMaximumHeight = 0;
				
				for ( int i = m_PagePreviewToCairoContextDatabase.FirstInorder(); i != m_PagePreviewToCairoContextDatabase.InvalidIndex(); i = m_PagePreviewToCairoContextDatabase.NextInorder( i ) )
				{
					currentPageCacheContext = m_PagePreviewToCairoContextDatabase[ i ];
					m_nPagePreviewMaximumWidth = max( m_nPagePreviewMaximumWidth, currentPageCacheContext->GetWidth() );
					m_nPagePreviewMaximumHeight = max( m_nPagePreviewMaximumHeight, currentPageCacheContext->GetHeight() );
				}
				UpdatePageTransportPageContent( true );
			}
		}
		else
		{	
			float pageWidth = (float)page->GetPageWidthInPixel();
			float pageHeight = (float)page->GetPageHeightInPixel();

			if( index == m_PagePreviewToCairoContextDatabase.InvalidIndex() 
				|| sourceContext == NULL )
			{
				int smallPageWidth = pageWidth * TransportPageImageMaximumScale;
				int smallPageHeight = pageHeight * TransportPageImageMaximumScale;
				currentPageCacheContext = new CCairoContext( RENDER_TO_PIXEL_SURFACE, smallPageWidth , smallPageHeight);
				currentPageCacheContext->Save();
				currentPageCacheContext->SetColor( 255, 124, 106, 255 );
				currentPageCacheContext->Rectangle(0, 0, smallPageWidth, smallPageHeight );
				currentPageCacheContext->Fill();
				currentPageCacheContext->Restore();
				m_PagePreviewToCairoContextDatabase.InsertOrReplace( page, currentPageCacheContext );
				m_nPagePreviewMaximumWidth = max( m_nPagePreviewMaximumWidth, smallPageWidth );
				m_nPagePreviewMaximumHeight = max( m_nPagePreviewMaximumHeight, smallPageHeight );
				UpdatePageTransportPageContent( true );
			}
			else
			{
				currentPageCacheContext = m_PagePreviewToCairoContextDatabase[index];
			}
			

			if( sourceContext )
			{
				float previewScaleFactor = TransportPageImageMaximumScale / scaleFactor;
				currentPageCacheContext->Save();
				currentPageCacheContext->Scale( previewScaleFactor, previewScaleFactor );
				currentPageCacheContext->SetSourceSurface( sourceContext->GetCairoSurface(), 0.0, 0.0 );
				currentPageCacheContext->Paint();
				currentPageCacheContext->Restore();
			}
		}
	
	}
}

void CComicBookController::UpdatePageTransportPageContent( bool performRelayout )
{
	if( m_pComicPageTransportPage ) 
	{
		m_pComicPageTransportPage->UpdateContent( performRelayout );
	}
}
