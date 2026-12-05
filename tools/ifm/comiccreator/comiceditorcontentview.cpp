//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comiceditorcontentview.h"
#include "comicbooklogging.h"
#include <tier1/KeyValues.h>
#include "vgui/ISurface.h"
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

CComicEditorContentView::CComicEditorContentView( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName)
{
	SetAllowKeyBindingChainToParent( false );

	SetDragEnabled( false );
	SetDropEnabled( false );
}

CComicEditorContentView::~CComicEditorContentView()
{

}



void CComicEditorContentView::Paint()
{
	BaseClass::Paint();

	// int width, height;
	// GetSize( width, height );
	// vgui::surface()->DrawSetColor(Color (255, 0, 0, 255));
	// vgui::surface()->DrawFilledRect( 0, 0, width, height );
	// vgui::surface()->DrawSetColor(Color (200, 200, 200, 255));
	// vgui::surface()->DrawFilledRect( 1, 1, width-2, height-2 );
}

bool CComicEditorContentView::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	return false;
}

void CComicEditorContentView::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	DebugLog( "OnPanelDropped" );
}