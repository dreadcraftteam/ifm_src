//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookpasteboard.h"
#include "comicmodelfactory.h"
#include "comicbookcontroller.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpage.h"
#include "dmecomictextchar.h"
#include "comicbooklogging.h"
#include "comicsfmhelper.h"
#include "datamodel/dmelement.h"
#include "dme_controls/dmecontrols_utils.h"
#include "vgui/ISystem.h"
#include "vstdlib/vstrtools.h"

#ifndef POSIX
#define USE_WINDOWS_CLIPBOARD
#endif

#if defined( USE_WINDOWS_CLIPBOARD )
#include <windows.h>
#endif

#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

CComicBookPasteboard::CComicBookPasteboard( )
{
	// This storage element has just one attribute, that holds the elements, that go
	// to the clipboard. With this it is ensured, that they don't get thrown away, 
	// because nobody is referring to them: This is the 'referrer'...
	m_ClipboardStorage = CreateElement< CDmElement >( "ClipboardStorage", DMFILEID_INVALID );
	m_ClipboardStorage->AddAttributeElementArray< CDmElement >( "children" );



}

CComicBookPasteboard::~CComicBookPasteboard()
{
	DebugLog(" Destructor ");
}

//------------------------------------------------------------------------------

void CComicBookPasteboard::Reset()
{
	CComicSFMHelper::GetDataModelFromMovieMaker()->EmptyClipboard();
	CDmAttribute *pAttribute = m_ClipboardStorage->GetAttribute( "children" );
	if( pAttribute )
	{
		CDmrElementArray<CDmElement> attributeArray( pAttribute );
		attributeArray.RemoveAll();
	}
}

//-----------------------------------------------------------------------------



void CComicBookPasteboard::GetClipboardData( CUtlVector< KeyValues * >& keyValuesList)
{
	if( SystemClipboardContainsUnicode() )
	{
		wchar_t pUnicodeString[ UNICODE_PASTEBOARD_LENGTH ];
		GetUnicodeFromSystemClipboard( pUnicodeString, UNICODE_PASTEBOARD_LENGTH );
		CComicSFMHelper::GetDataModelFromMovieMaker()->GetClipboardData( keyValuesList );
		
		// XXX this is necessary because there is no real unicode support
		if( keyValuesList.Count() > 0 )
		{
			// CComicVGUIHelper::DescribeMessageList( keyValuesList );
			const char *pPotentialID = keyValuesList[0]->GetString( "text", "" );
			const char *pPotentialType = keyValuesList[0]->GetString( "type", "" );
			char pUTF8String[100];
			V_UnicodeToUTF8( pUnicodeString, pUTF8String, 100);

			bool isDMEObject = V_strlen( pPotentialID ) > 0 
				&& V_strcmp( pPotentialID, pUTF8String) == 0
				&& V_strlen( pPotentialType ) > 0;

			if( !isDMEObject ) 
			{
				keyValuesList.RemoveAll();
				// XXX Memory leak ???			
				KeyValues *keyValues = new KeyValues( "Clipboard", "unicode", pUnicodeString );
				keyValuesList.AddToTail( keyValues );
			}
		}
	}
	else
	{
		CComicSFMHelper::GetDataModelFromMovieMaker()->GetClipboardData( keyValuesList );
	}

}

//-----------------------------------------------------------------------------

bool CComicBookPasteboard::IsUnicodeString()
{
	bool returnValue = false;
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
	if( keyValuesList.Count() == 1 )
	{
		if( !keyValuesList[0]->IsEmpty( "unicode" ) )
		{
			returnValue = true;
		}
	}
	return returnValue;
}

bool CComicBookPasteboard::IsAllTextChars()
{
	bool returnValue = true;
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );

	if( keyValuesList.Count() == 0 )
	{ 
		returnValue = false;
	}
	else {
		for( int i=0; i<keyValuesList.Count(); i++)
		{
			KeyValues *currentKeyValues = keyValuesList[i];
			if( !CComicSFMHelper::IsKeyValues< CDmeComicTextChar >( currentKeyValues ) )
			{
				returnValue = false;
			}
		}
	}
	return returnValue;
}


//-----------------------------------------------------------------------------
//  [10/26/2009 Stefan] XXX This should go away after a rewrite of the clipboard
//  The normal SFM clipboard does not handle unicode and no bitmaps and is implemented
//  with some gaps.


bool CComicBookPasteboard::SystemClipboardContainsUnicode()
{
#if defined( USE_WINDOWS_CLIPBOARD )
	return ::IsClipboardFormatAvailable( CF_UNICODETEXT ) != 0;
#else
	return false;
#endif
}

bool CComicBookPasteboard::SystemClipboardContainsBitmap()
{
#if defined( USE_WINDOWS_CLIPBOARD )
	return ::IsClipboardFormatAvailable( CF_BITMAP ) != 0;
#else
	return false;
#endif
}

int CComicBookPasteboard::GetUnicodeFromSystemClipboard( wchar_t *pUnicodeString, int nUnicodeMaxLength )
{
#if defined( USE_WINDOWS_CLIPBOARD )
	int returnValue = 0;
	if ( ::OpenClipboard( ::GetDesktopWindow() ) )
	{
		HANDLE hmem = ::GetClipboardData(CF_UNICODETEXT);
		if ( hmem )
		{
			int hmemLength = ::GlobalSize(hmem);
			if (hmemLength  > 0)
			{
				void *ptr = ::GlobalLock(hmem);
				if (ptr)
				{
					V_memcpy( pUnicodeString, ((wchar_t *)ptr) , MIN( hmemLength, nUnicodeMaxLength ));
					returnValue = hmemLength  / sizeof(wchar_t);
					GlobalUnlock(hmem);
				}
			}
		}

		CloseClipboard();
	}
	return returnValue;
#else
	return 0;
#endif
}


