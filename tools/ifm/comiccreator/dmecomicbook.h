//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICBOOK_H
#define DMECOMICBOOK_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"
#include "dmecomicpage.h"

class CDmeComicPage;

class CDmeComicBook : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicBook, CDmElement );

public:
	
	virtual CDmaElementArray< CDmeComicPage > &GetPages();
	virtual CDmeComicPage *GetSelectedPage();
	virtual void SetSelectedPage( CDmeComicPage *newValue );
	virtual void AddPage( CDmeComicPage *object, CDmeComicPage *anchorPage = NULL, bool insertAfter = true );
	virtual bool RemovePage( CDmeComicPage *object ); 
	virtual int GetPageCount();
	virtual CDmeComicPage *GetPageWithPageNumber( int nPageNumber );

	virtual	void OnAttributeChanged( CDmAttribute *pAttribute );

	virtual void FindPanelsForShotAndGlobalTime( CDmeFilmClip *shot , DmeTime_t *globalShotTime, CUtlVector< CDmeComicPanel *>& panels );

protected:

private:
	CDmaString m_Title;

	CDmaElementArray< CDmeComicPage > m_Pages;
	CDmaElement< CDmeComicPage > m_SelectedPage;
};


#endif // DMECOMICBOOK_H