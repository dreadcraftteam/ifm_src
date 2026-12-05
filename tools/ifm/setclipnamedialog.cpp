//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "SetClipNameDialog.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Button.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"


using namespace vgui;


	
//-----------------------------------------------------------------------------
//
// Purpose: Modal picker frame
//
//-----------------------------------------------------------------------------
CSetClipNameDialog::CSetClipNameDialog( vgui::Panel *pParent, const char *pTitle ) : 
	BaseClass( pParent, "SetClipNameDialog" )
{
	m_pContextKeyValues = NULL;
	SetSizeable( false );
	SetCloseButtonVisible( false );
	m_pOkButton = new Button( this, "OkButton", "#VGui_OK", this, "Ok" );
	m_pCancelButton = new Button( this, "CancelButton", "#VGui_Cancel", this, "Cancel" );
	m_pNewClipName = new TextEntry( this, "ClipName" );
	m_pNewClipName->SetCatchEnterKey( false );
	m_pRenumberClips = new CheckButton( this, "RenumberClips", "Renumber Clips" );
	m_pFirstNumber = new TextEntry( this, "FirstNumber" );
	m_pIncrement = new TextEntry( this, "Increment" );
	m_pNumDigits = new TextEntry( this, "NumDigits" );
	SetBlockDragChaining( true );
	 
	LoadControlSettingsAndUserConfig( "resource/setclipnamedialog.res" );

	m_Title = pTitle;
	m_pIncrement->SetText( "1" );
	m_pNumDigits->SetText( "3" );
	SetTitle( pTitle, false );
}

CSetClipNameDialog::~CSetClipNameDialog()
{
	CleanUpMessage();
}


//-----------------------------------------------------------------------------
// Deletes the message
//-----------------------------------------------------------------------------
void CSetClipNameDialog::CleanUpMessage()
{
	if ( m_pContextKeyValues )
	{
		m_pContextKeyValues->deleteThis();
		m_pContextKeyValues = NULL;
	}
}


//-----------------------------------------------------------------------------
// Called when the check button is checked
//-----------------------------------------------------------------------------
void CSetClipNameDialog::OnCheckButtonChecked( int state )
{
	bool bState = state ? true : false;
	m_pFirstNumber->SetEnabled( bState );
	m_pIncrement->SetEnabled( bState );
	m_pNumDigits->SetEnabled( bState );
}


//-----------------------------------------------------------------------------
// Purpose: Activate the dialog
//-----------------------------------------------------------------------------
void CSetClipNameDialog::DoModal( const char *pName, int nFirstNumber, int nClipCount, KeyValues *pContextKeyValues )
{
	CleanUpMessage();

	if ( nFirstNumber <= 0 )
	{
		nFirstNumber = 1;
	}

	char pTempBuf[256];
	Q_snprintf( pTempBuf, sizeof(pTempBuf), "%d", nFirstNumber );
	m_pFirstNumber->SetText( pTempBuf );

	bool bAllowRenumber = ( nClipCount > 1 );
	m_pRenumberClips->SetEnabled( bAllowRenumber );
	bool bIsRenumbering = bAllowRenumber && m_pRenumberClips->IsSelected();
	m_pFirstNumber->SetEnabled( bIsRenumbering );
	m_pIncrement->SetEnabled( bIsRenumbering );
	m_pNumDigits->SetEnabled( bIsRenumbering );

	m_pNewClipName->SetText( pName );
	m_pNewClipName->SelectAllText( true );
	m_pNewClipName->RequestFocus();

	char buf[256];
	Q_snprintf( buf, sizeof(buf), "%s (%d clips)", m_Title.Get(), nClipCount );
	SetTitle( buf, false );

	m_pContextKeyValues = pContextKeyValues;
	BaseClass::DoModal();
}


//-----------------------------------------------------------------------------
// On command
//-----------------------------------------------------------------------------
void CSetClipNameDialog::OnCommand( const char *pCommand )
{
	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		KeyValues *pActionKeys = new KeyValues( "SetClipName" );
		 
		char pBuf[512];
		m_pNewClipName->GetText( pBuf, sizeof(pBuf) );
		pActionKeys->SetString( "name", pBuf );

		bool bRenumberClips = m_pRenumberClips->IsEnabled() && m_pRenumberClips->IsSelected();
		pActionKeys->SetInt( "renumberClips", bRenumberClips );
		if ( bRenumberClips )
		{
			m_pFirstNumber->GetText( pBuf, sizeof(pBuf) );
			int nFirstNumber = pBuf[0] ? atoi(pBuf) : 1;
			pActionKeys->SetInt( "firstNumber", nFirstNumber );

			m_pIncrement->GetText( pBuf, sizeof(pBuf) );
			pActionKeys->SetInt( "increment", atoi(pBuf) );

			m_pNumDigits->GetText( pBuf, sizeof(pBuf) );
			pActionKeys->SetInt( "numDigits", atoi(pBuf) );
		}

		if ( m_pContextKeyValues )
		{
			pActionKeys->AddSubKey( m_pContextKeyValues );
			m_pContextKeyValues = NULL;
		}

		CloseModal();
		PostActionSignal( pActionKeys );
		return;
	}

	if ( !Q_stricmp( pCommand, "Cancel" ) )
	{
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}

	
