//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTBOOKPASTEBOARD_H
#define COMICTBOOKPASTEBOARD_H
#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"
#include "comicbooklogging.h"
#include "datamodel/dmelement.h"
#include "dme_controls/dmecontrols_utils.h"
#include "comicsfmhelper.h"

class CDmeComicMetaObject;
class CDmeComicPage;

class CComicBookPasteboard 
{
public:
	CComicBookPasteboard();
	~CComicBookPasteboard();

	virtual void Reset();

	template< class T >
	void SetObjects( CUtlVector< T *> &someList )
	{
		CDmAttribute *pAttribute = m_ClipboardStorage->GetAttribute( "children" );
		if( pAttribute )
		{
			CDmrElementArray<CDmElement> attributeArray( pAttribute );
			attributeArray.RemoveAll();

			DebugLog( "Put %d elements on pasteboard", someList.Count() );

			CUtlVector< KeyValues * > clipboardList;

			for( int i=0; i< someList.Count(); i++ )
			{
				T *currentElement = someList[i];
				currentElement->SetFileId( DMFILEID_INVALID, TD_ALL, TD_DEEP );
				attributeArray.AddToTail( currentElement );

				KeyValues *currentClipboardData = new KeyValues( "Clipboard" );
				AddStandardElementKeys( currentClipboardData, currentElement );
				clipboardList.AddToTail( currentClipboardData );
			}

			CComicSFMHelper::GetDataModelFromMovieMaker()->SetClipboardData( clipboardList );
		}
	}

	virtual void GetClipboardData( CUtlVector< KeyValues * >& keyValuesList);
	
	virtual bool IsAllTextChars();
	virtual bool IsUnicodeString();

private:
	bool SystemClipboardContainsUnicode();
	bool SystemClipboardContainsBitmap();
	int GetUnicodeFromSystemClipboard( wchar_t *pUnicodeString, int nUnicodeMaxLength ); 

	CDmElement *m_ClipboardStorage;

};

#endif // COMICBOOKPASTEBOARD_H
