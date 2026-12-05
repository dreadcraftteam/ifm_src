//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comictemplatespage.h"
#include "comicbookcontroller.h"
#include "comictemplatescontentview.h"
#include "comicbooklogging.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

CComicTemplatesPage::CComicTemplatesPage( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName )
{
	CreateUI();
}

CComicTemplatesPage::~CComicTemplatesPage()
{

}

void CComicTemplatesPage::OnDocumentHasChanged()
{
	DebugLog("");
}

//-----------------------------------------------------------------------------

bool CComicTemplatesPage::HasContextMenu()
{
	return false;
}

//-----------------------------------------------------------------------------
void CComicTemplatesPage::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

}

void CComicTemplatesPage::CreateUI() 
{
	m_ContentView = new CComicTemplatesContentView( this, "Unimportant" );
	m_ContentView->SetPos( 10, 10 );
	m_ContentView->SetSize( 300, 300 );

}

void CComicTemplatesPage::OnCommand( const char *command )
{

}

