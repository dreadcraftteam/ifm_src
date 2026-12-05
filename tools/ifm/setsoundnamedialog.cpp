//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "SetSoundNameDialog.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/FileOpenDialog.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Button.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "moviemaker.h"
#include "tier2/fileutils.h"

using namespace vgui;


	
//-----------------------------------------------------------------------------
//
// Purpose: Modal picker frame
//
//-----------------------------------------------------------------------------
CUtlString CSetSoundNameDialog::s_LastDirectory;


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CSetSoundNameDialog::CSetSoundNameDialog( vgui::Panel *pParent, const char *pTitle ) : 
	BaseClass( pParent, "SetSoundNameDialog" )
{
	m_pContextKeyValues = NULL;
	SetSizeable( false );
	SetCloseButtonVisible( false );
	m_pOkButton = new Button( this, "OkButton", "#VGui_OK", this, "Ok" );
	m_pCancelButton = new Button( this, "CancelButton", "#VGui_Cancel", this, "Cancel" );
	m_pNewSoundName = new TextEntry( this, "SoundName" );
	m_pFirstNumber = new TextEntry( this, "FirstNumber" );
	m_pRenameClips = new CheckButton( this, "RenameClips", "Rename Clips" );
	m_pIncrement = new TextEntry( this, "Increment" );
	m_pNumDigits = new TextEntry( this, "NumDigits" );
	m_pNewSoundDirectory = new TextEntry( this, "SoundDirectory" );
	m_pSoundDirectoryPicker = new Button( this, "SoundDirectoryPicker", "...", this, "PickSoundDirectory" );
	SetBlockDragChaining( true );
	 
	LoadControlSettingsAndUserConfig( "resource/setsoundnamedialog.res" );

	m_Title = pTitle;
	m_pIncrement->SetText( "1" );
	m_pNumDigits->SetText( "3" );
	SetTitle( pTitle, false );
}

CSetSoundNameDialog::~CSetSoundNameDialog()
{
	CleanUpMessage();
}


//-----------------------------------------------------------------------------
// Deletes the message
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::CleanUpMessage()
{
	if ( m_pContextKeyValues )
	{
		m_pContextKeyValues->deleteThis();
		m_pContextKeyValues = NULL;
	}
}


//-----------------------------------------------------------------------------
// Called when a directory has been selected by the FileOpenDialog
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::OnFileSelected( KeyValues *pParams )
{
	const char *pDirectory = pParams->GetString( "fullpath" );
	m_pNewSoundDirectory->SetText( pDirectory );
}


//-----------------------------------------------------------------------------
// Called when the pick sound directory button is checked
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::OnPickSoundDirectory()
{
	// Compute starting directory
	char pStartingDir[ MAX_PATH ];
	m_pNewSoundDirectory->GetText( pStartingDir, sizeof(pStartingDir) );

	vgui::FileOpenDialog *pFileOpenDialog = new vgui::FileOpenDialog( this, 
		"Select Sound File(s) Directory", FOD_SELECT_DIRECTORY );
	pFileOpenDialog->SetStartDirectory( pStartingDir );
	pFileOpenDialog->AddActionSignalTarget( this );
	pFileOpenDialog->DoModal( true );
}


//-----------------------------------------------------------------------------
// Purpose: Activate the dialog
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::DoModal( const char *pName, int nFirstNumber, int nSoundCount, KeyValues *pContextKeyValues )
{
	CleanUpMessage();

	if ( nFirstNumber <= 0 )
	{
		nFirstNumber = 1;
	}

	char pTempBuf[256];
	Q_snprintf( pTempBuf, sizeof(pTempBuf), "%d", nFirstNumber );
	m_pFirstNumber->SetText( pTempBuf );

	bool bAllowRenumber = ( nSoundCount > 1 );
	if ( !bAllowRenumber )
	{
		m_pFirstNumber->SetEnabled( false );
		m_pIncrement->SetEnabled( false );
		m_pNumDigits->SetEnabled( false );
	}

	const char *pStartingDir;
	char pStartingDirBuf[MAX_PATH];
	char pStartingName[MAX_PATH];
	Q_FileBase( pName, pStartingName, sizeof(pStartingName) );

	if ( !s_LastDirectory.Length() )
	{
		Q_ExtractFilePath( pName, pStartingDirBuf, sizeof(pStartingDirBuf) );
		pStartingDir = pStartingDirBuf;
	}
	else
	{
		pStartingDir = s_LastDirectory.Get();
	}
	m_pNewSoundDirectory->SetText( pStartingDir );

	m_pNewSoundName->SetText( pStartingName );
	m_pNewSoundName->SelectAllText( true );
	m_pNewSoundName->RequestFocus();

	char buf[256];
	Q_snprintf( buf, sizeof(buf), "%s (%d sounds)", m_Title.Get(), nSoundCount );
	SetTitle( buf, false );

	m_pContextKeyValues = pContextKeyValues;
	BaseClass::DoModal();
}


//-----------------------------------------------------------------------------
// Computes the full path of the new sound
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::GetNewSoundFullPath( char *pBuf, int nBufSize )
{
	char pNameBuf[MAX_PATH];
	char pDirBuf[MAX_PATH];
	m_pNewSoundName->GetText( pNameBuf, sizeof(pNameBuf) );
	m_pNewSoundDirectory->GetText( pDirBuf, sizeof(pDirBuf) );
	Q_AppendSlash( pDirBuf, sizeof( pDirBuf ) );
	Q_ComposeFileName( pDirBuf, pNameBuf, pBuf, nBufSize );
}


//-----------------------------------------------------------------------------
// On command
//-----------------------------------------------------------------------------
void CSetSoundNameDialog::OnCommand( const char *pCommand )
{
	if ( !Q_stricmp( pCommand, "PickSoundDirectory" ) )
	{
		OnPickSoundDirectory();
		return;
	}

	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		KeyValues *pActionKeys = new KeyValues( "SetSoundName" );
		 
		char pBuf[MAX_PATH];
		GetNewSoundFullPath( pBuf, sizeof(pBuf) );
		pActionKeys->SetString( "name", pBuf );

		char pDirBuf[MAX_PATH];
		m_pNewSoundDirectory->GetText( pDirBuf, sizeof(pDirBuf) );
		s_LastDirectory	= pDirBuf;

		bool bRenumberSounds = m_pFirstNumber->IsEnabled();
		pActionKeys->SetInt( "renameClips", m_pRenameClips->IsSelected() );
		pActionKeys->SetInt( "renumberSounds", bRenumberSounds );
		if ( bRenumberSounds )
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

	
