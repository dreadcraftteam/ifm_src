//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicselectcontentforpaneldialog.h"
#include "comicbooklogging.h"
#include "comicbookdefines.h"
#include "comicbookcontroller.h"
#include "comicsfmhelper.h"
#include "MovieDoc.h"
#include "vgui/IVGui.h"
#include "ClipScrubber.h"
#include "TimeCode.h"
#include "ViewPortArea.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/Button.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

CComicSelectContentForPanelDialog::CComicSelectContentForPanelDialog( vgui::Panel *pParent, const char *pTitle ) : 
BaseClass( pParent, "ComicSelectContentForPanelDialog" )
{
	SetSizeable( false );
	SetCloseButtonVisible( false );

	m_pViewportArea = new CViewPortArea( this, "Engine", false );

	m_pTimeCode = new CTimeCode( this, "TimeCode" );
	m_pTimeCode->SetZPos( 1 ); // XXX really necessary ?
	m_pTimeCode->SetShotTimeVisible( false );
	m_pTimeCode->SetShotNameVisible( false );
	m_pScrubber = new CClipScrubber( this, "Clip Slider" );
	m_pScrubber->SetZPos( 1 ); // XXX really necessary ?

	m_pAddButton = new vgui::Button( this, "AddButton", "#CC_SelectContentForPanelDialog_AddButton", this, "Add" );
	m_pDoneButton = new vgui::Button( this, "DoneButton", "#CC_SelectContentForPanelDialog_DoneButton", this, "Done" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );
	SetBlockDragChaining( true );

	LoadControlSettingsAndUserConfig( "resource/cc_selectcontentforpaneldialog.res" );

	SetTitle( "#CC_SelectContentForPanelDialog_Title", false );
}

CComicSelectContentForPanelDialog::~CComicSelectContentForPanelDialog()
{

}

//-----------------------------------------------------------------------------

void CComicSelectContentForPanelDialog::DoModal( CDmeComicPage *page, float firstXPosition, float firstYPosition )
{	
	m_nCreatedPanelsCounter = 0;
	m_flFirstXPosition = firstXPosition;
	m_flFirstYPosition = firstYPosition;
	m_PageWhenStarting = page;

	m_pScrubber->OnDataChanged(); // just to be sure everything is set up nicely

	CMovieDoc *currentDocument = CComicSFMHelper::GetMainDocumentFromMovieMaker();
	if( currentDocument )
	{
		m_bMotionBlurWasOn = currentDocument->IsSessionMotionBlurEnabled();
		currentDocument->SetSessionMotionBlurEnabled( false );
	}
	else
	{
		m_bMotionBlurWasOn = false;
	}

	BaseClass::DoModal();
	DebugLog( " After DoModal ");
}

//-----------------------------------------------------------------------------

void CComicSelectContentForPanelDialog::OnClose()
{
	BaseClass::OnClose();
	DebugLog( "" );

	CMovieDoc *currentDocument = CComicSFMHelper::GetMainDocumentFromMovieMaker();
	if( currentDocument )
	{
		currentDocument->SetSessionMotionBlurEnabled( m_bMotionBlurWasOn );
	}
}


//------------------------------------------------------------------------------

void CComicSelectContentForPanelDialog::OnCommand( const char *pCommand )
{
	DebugLog( "%s", pCommand );
	if ( !V_stricmp( pCommand, "Add" ) )
	{
		if( CComicBookController::SharedController()->GetSelectedComicPage() != m_PageWhenStarting )
		{
			m_flFirstXPosition = UNKNOWN_COORDINATE;
			m_flFirstYPosition = UNKNOWN_COORDINATE;
		}
		
		KeyValues *pActionKeys = new KeyValues( "AddPanelWithSelectedContent" );
		
		DmeTime_t selectedTime = CComicSFMHelper::GetCurrentTimeFromMovieMaker();
		int selectedTMS = selectedTime.GetTenthsOfMS();
		pActionKeys->SetInt( "tms", selectedTMS );
		CDmeFilmClip *selectedShot = CComicSFMHelper::GetCurrentShotFromMovieMaker();
		pActionKeys->SetPtr( "shot", selectedShot );
		
		pActionKeys->SetFloat( "x", m_flFirstXPosition );
		pActionKeys->SetFloat( "y", m_flFirstYPosition );
		pActionKeys->SetBool( "ensureNoOverlapping", m_nCreatedPanelsCounter > 0 );
		
		// CloseModal();
		PostActionSignal( pActionKeys );
		
		m_nCreatedPanelsCounter++;

		// caused by how we draw with the renderer, we need to jump to where we came from
		// CComicSFMHelper::JumpToGlobalTimeInMovieMaker( selectedTime, true );
		return;
	} 
	else if ( !V_stricmp( pCommand, "Done" ) )
	{
		// XXX Select the last created object somehow
		
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}