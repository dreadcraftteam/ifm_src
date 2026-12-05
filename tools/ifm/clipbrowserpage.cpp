//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "ClipBrowserPage.h"
#include "ClipBrowserClientArea.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ScrollBar.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/Menu.h"
#include "vgui/ISurface.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "datamodel/dmelement.h"
#include "datamodel/idatamodel.h"
#include "toolviewportpage.h"
#include "moviemaker.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetransform.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


using namespace vgui;


extern IClientTools *clienttools;


CClipBrowserPage::CClipBrowserPage( vgui::Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_pDoc( NULL ),
	m_pBrowserClientArea( NULL )
{
	m_pBrowserClientArea = new CClipBrowserClientArea( this, "BxClipBrowserClientArea" );

	m_pAdd = new Button( this, "AddClip", "Add...", this, "add" );
	m_pEdit = new Button( this, "EditClip", "Edit...", this, "edit" );
	m_pDelete = new Button( this, "DeleteClip", "Delete", this, "delete" );
	m_pTweak = new Button( this, "Tweak", "bm", this, "tweak" );

	LoadControlSettings( "resource\\BxClipBrowserPage.res" );

	m_pTweak->SetVisible( false );

	g_pMovieMaker->AddDocumentChangedListener( this );
}

void CClipBrowserPage::ActivateBuildMode()
{
	m_pTweak->SetVisible( true );
	BaseClass::ActivateBuildMode();
}

void CClipBrowserPage::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

void CClipBrowserPage::PerformLayout()
{
	BaseClass::PerformLayout();

	Assert( m_pBrowserClientArea );

	int w, h;
	GetSize( w, h );

	int inset = 75;

	m_pBrowserClientArea->SetBounds( 5, 5, ( w - 10 ) - inset, h - 20 );
}

void CClipBrowserPage::OnAdd()
{
	if ( !m_pDoc )
		return;

	m_pDoc->CreateNewFilmClipInBin();
}

void CClipBrowserPage::OnEdit()
{
	if ( !m_pDoc )
		return;

	// Only edits the primary one
	CUtlVector< CDmeClip * > selected;
	m_pBrowserClientArea->GetSelectedClips( selected );
	// Only edits primary clip
	if ( selected.Count() > 0 )
	{
		g_pMovieMaker->ShowElementInProperties( (CDmElement *)selected[ 0 ] );
	}
}

void CClipBrowserPage::OnEditDelete()
{
	// FIXME:  This can't work right now since the way clips are stored is
	// using a secondary array m_Clips instead of just using an array
	// attribute.  Once that's fixed, we can change this...
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeClip * > selected;
	m_pBrowserClientArea->GetSelectedClips( selected );
	if ( selected.Count() <= 0 )
		return;


	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Delete Clips" );
		int c = selected.Count();
		for ( int i = 0; i < c; ++i )
		{
			m_pDoc->RemoveClipFromClipBin( selected[ i ] );
		}
	}

	m_pBrowserClientArea->ClearSelection();
}

void CClipBrowserPage::OnTweak()
{
	m_pBrowserClientArea->OnTweak();
}

void CClipBrowserPage::OnCommand( char const *cmd )
{
	if ( !Q_stricmp( cmd, "add" ) )
	{
		OnAdd();
	}
	else if ( !Q_stricmp( cmd, "edit" ) )
	{
		OnEdit();
	}
	else if ( !Q_stricmp( cmd, "delete" ) )
	{
		OnEditDelete();
	}
	else if ( !Q_stricmp( cmd, "tweak" ) )
	{
		OnTweak();
	}
	else
	{
		BaseClass::OnCommand( cmd );
	}
}

void CClipBrowserPage::OnOpenContextMenu( KeyValues *params )
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	m_hContextMenu->AddMenuItem( "item1", new KeyValues( "Command", "command", "item1" ), this );
	m_hContextMenu->AddMenuItem( "item2", new KeyValues( "Command", "command", "item2" ), this );

	m_hContextMenu->AddSeparator();
	m_hContextMenu->AddMenuItem( "item3", new KeyValues( "Command", "command", "item3" ), this );

	Panel *rpanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get(), rpanel );
}

void CClipBrowserPage::OnKBDeselectAll()
{
	m_pBrowserClientArea->OnKBDeselectAll();
}

void CClipBrowserPage::OnKBRemoveClipRight()
{
	m_pBrowserClientArea->OnRemoveClip( true );
}

void CClipBrowserPage::OnKBRemoveClipLeft()
{
	m_pBrowserClientArea->OnRemoveClip( false );
}
