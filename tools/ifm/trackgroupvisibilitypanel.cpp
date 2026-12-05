//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "TrackGroupVisibilityPanel.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/CheckButtonList.h"
#include "vgui_controls/Button.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"
#include "moviedoc.h"
#include "dme_controls/dmecontrols_utils.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


using namespace vgui;


//-----------------------------------------------------------------------------
//
// Purpose: Modal picker frame
//
//-----------------------------------------------------------------------------
CTrackGroupVisibilityPanel::CTrackGroupVisibilityPanel( vgui::Panel *pParent ) : BaseClass( pParent, "TrackGroupVisibilityPanel" )
{
	SetDeleteSelfOnClose( true );
	m_pCheckButtonList = new CheckButtonList( this, "CheckButtonList" );
	m_pCheckButtonList->AddActionSignalTarget( this );
	m_pOkButton = new Button( this, "OkButton", "#vgui_ok", this, "Ok" );
	m_pCancelButton = new Button( this, "CancelButton", "#vgui_cancel", this, "Cancel" );
	SetBlockDragChaining( true );

	LoadControlSettingsAndUserConfig( "resource/trackgroupvisibilitypanel.res" );
}


//-----------------------------------------------------------------------------
// Purpose: Activate the dialog
//-----------------------------------------------------------------------------
void CTrackGroupVisibilityPanel::DoModal( CDmeClip *pClip )
{
	m_pCheckButtonList->RemoveAll();

 	CDmeTrackGroup *pTrackGroup = pClip->GetFilmTrackGroup();
	if ( pTrackGroup )
	{
		KeyValues *pKeyValues = new KeyValues( "Film" );
		SetElementKeyValue( pKeyValues, "TrackGroup", pTrackGroup );
		pKeyValues->SetInt( "initialState", pTrackGroup->IsVisible() );
		m_pCheckButtonList->AddItem( "Film", pTrackGroup->IsVisible(), pKeyValues );
	}

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		pTrackGroup = pClip->GetTrackGroup(i);
		KeyValues *pKeyValues = new KeyValues( pTrackGroup->GetName() );
		SetElementKeyValue( pKeyValues, "TrackGroup", pTrackGroup );
		pKeyValues->SetInt( "initialState", pTrackGroup->IsVisible() );
		m_pCheckButtonList->AddItem( pTrackGroup->GetName(), pTrackGroup->IsVisible(), pKeyValues );
	}

	BaseClass::DoModal();
}


//-----------------------------------------------------------------------------
// Called when a button is checked
//-----------------------------------------------------------------------------
void CTrackGroupVisibilityPanel::OnCheckButtonChecked( int itemid )
{ 
	KeyValues *pKeyValues = m_pCheckButtonList->GetItemData( itemid );
	bool bIsChecked = m_pCheckButtonList->IsItemChecked( itemid );
	CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( pKeyValues, "TrackGroup" );
	if ( pTrackGroup )
	{
		{
			CDisableUndoScopeGuard guard;
			pTrackGroup->SetVisible( bIsChecked );
		}
		PostActionSignal( new KeyValues( "TrackGroupVisibilityChanged" ) );
	}
}

	
//-----------------------------------------------------------------------------
// Revert changes
//-----------------------------------------------------------------------------
void CTrackGroupVisibilityPanel::RevertChanges( )
{
	{
		CDisableUndoScopeGuard guard;
		int c = m_pCheckButtonList->GetItemCount();
		for ( int i = 0; i < c; ++i )
		{
			KeyValues *pKeyValues = m_pCheckButtonList->GetItemData( i );
			CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( pKeyValues, "TrackGroup" );
			if ( pTrackGroup )
			{
				pTrackGroup->SetVisible( pKeyValues->GetInt( "initialState", 1 ) != 0 );
			}
		}
	}
	PostActionSignal( new KeyValues( "TrackGroupVisibilityChanged" ) );
}


//-----------------------------------------------------------------------------
// On command
//-----------------------------------------------------------------------------
void CTrackGroupVisibilityPanel::OnCommand( const char *pCommand )
{
	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		CloseModal();
		return;
	}

	if ( !Q_stricmp( pCommand, "Cancel" ) )
	{
		RevertChanges();
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}

	
