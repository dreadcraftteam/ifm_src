//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comiccustompagedialog.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Button.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

CComicCustomPageDialog::CComicCustomPageDialog( vgui::Panel *pParent, const char *pTitle ) : 
BaseClass( pParent, "ComicCustomPageDialog" )
{
	SetSizeable( false );
	SetCloseButtonVisible( false );

	m_pOkButton = new vgui::Button( this, "OkButton", "#VGui_OK", this, "Ok" );
	m_pCancelButton = new vgui::Button( this, "CancelButton", "#VGui_Cancel", this, "Cancel" );

	m_pPageWidthTextEntry = new vgui::TextEntry( this, "PageWidth" );
	m_pPageWidthTextEntry->SetCatchEnterKey( false );
	m_pPageHeightTextEntry = new vgui::TextEntry( this, "PageHeight" );
	m_pPageHeightTextEntry->SetCatchEnterKey( false );

	SetBlockDragChaining( true );

	LoadControlSettingsAndUserConfig( "resource/cc_comiccustompagedialog.res" );

	SetTitle( "#CC_CustomPageDialog_Title", false );
}

CComicCustomPageDialog::~CComicCustomPageDialog()
{

}

//-----------------------------------------------------------------------------

void CComicCustomPageDialog::DoModal( int defaultPageWidth, int defaultPageHeight )
{
	char pTempBuf[256];

	V_snprintf( pTempBuf, sizeof(pTempBuf), "%d", defaultPageWidth );
	m_pPageWidthTextEntry->SetText( pTempBuf );
	m_pPageWidthTextEntry->SelectAllText( true );
	m_pPageWidthTextEntry->RequestFocus();

	V_snprintf( pTempBuf, sizeof(pTempBuf), "%d", defaultPageHeight );
	m_pPageHeightTextEntry->SetText( pTempBuf );

	BaseClass::DoModal();
}

//-----------------------------------------------------------------------------

void CComicCustomPageDialog::OnCommand( const char *pCommand )
{
	if ( !V_stricmp( pCommand, "Ok" ) )
	{
		KeyValues *pActionKeys = new KeyValues( "AddCustomPage" );

		char pBuf[512];
		m_pPageWidthTextEntry->GetText( pBuf, sizeof(pBuf) );
		int nPageWidth = pBuf[0] ? atoi(pBuf) : 1920;
		pActionKeys->SetInt( "pageWidth", nPageWidth );
		m_pPageHeightTextEntry->GetText( pBuf, sizeof(pBuf) );
		int nPageHeight = pBuf[0] ? atoi(pBuf) : 1080;
		pActionKeys->SetInt( "pageHeight", nPageHeight );

		CloseModal();
		PostActionSignal( pActionKeys );
		return;
	}

	if ( !V_stricmp( pCommand, "Cancel" ) )
	{
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}