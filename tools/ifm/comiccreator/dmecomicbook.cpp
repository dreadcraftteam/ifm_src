//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicbook.h"
#include "comicbookcontroller.h"
#include "comicbookdefines.h"
#include "comicbooklogging.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicBook, CDmeComicBook );

//-----------------------------------------------------------------------------


void CDmeComicBook::OnConstruction()
{
	m_Title.InitAndSet( this, "title", "New Title" );

	m_Pages.Init( this, "pages", FATTRIB_HAS_CALLBACK );
	m_SelectedPage.Init( this, "selectedPage", FATTRIB_HAS_CALLBACK );
}




void CDmeComicBook::OnDestruction()
{
}

//------------------------------------------------------------------------------

CDmaElementArray< CDmeComicPage> &CDmeComicBook::GetPages()
{
	return m_Pages;
}

CDmeComicPage *CDmeComicBook::GetSelectedPage()
{
	return m_SelectedPage;
}

void CDmeComicBook::SetSelectedPage( CDmeComicPage*newValue )
{
	m_SelectedPage.Set( newValue );
}

void CDmeComicBook::AddPage( CDmeComicPage *pNewPage, CDmeComicPage *anchorPage, bool insertAfter )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add Page", 0 );
	int index = m_Pages.InvalidIndex();
	if( anchorPage )
	{
		index = m_Pages.Find( anchorPage );
	}
	if( index == m_Pages.InvalidIndex() || (insertAfter && index == m_Pages.Count() - 1 ))
	{
		m_Pages.AddToTail( pNewPage );
	}
	else
	{
		if( insertAfter )
		{
			index = index + 1;
		}
		m_Pages.InsertBefore( index, pNewPage );
	}
}

bool CDmeComicBook::RemovePage( CDmeComicPage *page )
{
	int index = m_Pages.Find(page);
	if( index >= 0 ) 
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove Page", 0 );
		page->RemoveShotsFromAllPanels();
		m_Pages.Remove( index );
		return true;
	} 
	else 
	{
		return false;
	}
}

int CDmeComicBook::GetPageCount()
{
	return m_Pages.Count();
}

CDmeComicPage *CDmeComicBook::GetPageWithPageNumber( int nPageNumber )
{
	if( nPageNumber <= m_Pages.Count() )
	{
		return m_Pages.Get( nPageNumber - 1);
	}
	else
	{
		return NULL;
	}
}

//-----------------------------------------------------------------------------

void CDmeComicBook::OnAttributeChanged( CDmAttribute *pAttribute )
{
	CComicBookController *controller = CComicBookController::SharedController();

	if( pAttribute == m_SelectedPage.GetAttribute() ) 
	{
		controller->UpdatePageTransportPageContent( true );
	}
	else if( pAttribute == m_Pages.GetAttribute() ) 
	{
		if( m_SelectedPage && m_Pages.Find( m_SelectedPage.GetElement() ) == m_Pages.InvalidIndex() )
		{
			SetSelectedPage( NULL );
			// controller->UpdatePageTransportPageContent( true );
		}
		else
		{
			// controller->UpdatePageTransportPageContent( true );
		}
	} 
}

//-----------------------------------------------------------------------------

void CDmeComicBook::FindPanelsForShotAndGlobalTime( CDmeFilmClip *shot , DmeTime_t *globalShotTime, CUtlVector< CDmeComicPanel *>& panels )
{
	int pagesCount = this->GetPages().Count();
	for( int i = 0; i < pagesCount; i++ ) 
	{
		this->GetPages()[i]->FindPanelsForShotAndGlobalTime( shot, globalShotTime, panels );
	}		
}