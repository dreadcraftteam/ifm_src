//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "dmecomicbook.h"
#include "comicmodelfactory.h"
#include "dmecomicsettings.h"
#include "comicsfmhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

DmFileId_t CComicBookController::GetActiveFileId()
{
	// CDmElement *pRoot = CComicSFMHelper::GetRootObjectFromMovieMaker();
	// DmFileId_t pRootFileId = pRoot ? pRoot->GetFileId() : DMFILEID_INVALID;

	CDmeComicBook *pActiveBook = GetActiveComicBook();
	DmFileId_t fileId = pActiveBook ? pActiveBook ->GetFileId() : DMFILEID_INVALID;

	return fileId;
}

CDmeComicBook *CComicBookController::GetActiveComicBook()
{
	CDmElement *pRoot = CComicSFMHelper::GetRootObjectFromMovieMaker();
	return pRoot ? pRoot->GetValueElement< CDmeComicBook >( "activeComicBook" ) : NULL;
}

CDmeComicPage *CComicBookController::GetSelectedComicPage()
{
	CDmeComicBook *pBook = GetActiveComicBook();
	return pBook ? pBook->GetValueElement< CDmeComicPage >( "selectedPage" ) : NULL;
}


CDmeComicSettings *CComicBookController::GetComicSettings()
{
	CDmElement *pRootObject = CComicSFMHelper::GetRootObjectFromMovieMaker();
	CDmeComicSettings *pComicSettings = NULL;

	if(pRootObject) 
	{
		CDmElement *pRootSettings = pRootObject->GetValueElement< CDmElement >( "settings" );
		if(pRootSettings) 
		{
			pComicSettings = pRootSettings->GetValueElement< CDmeComicSettings >("comicSettings");
			if(!pComicSettings) 
			{
				pComicSettings = CComicModelFactory::CreateNewComicSettings( pRootObject->GetFileId(), pRootSettings );
			}
		}
	}
	return pComicSettings;
}


