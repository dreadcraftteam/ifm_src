//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbuttontextentry.h"
#include "comicbooklogging.h"
#include <vgui/ISurface.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

CComicButtonTextEntry::CComicButtonTextEntry( vgui::Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName)
{	
}


CComicButtonTextEntry::~CComicButtonTextEntry()
{

}

//-----------------------------------------------------------------------------

void CComicButtonTextEntry::ApplySchemeSettings( IScheme *pScheme ) 
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_BrightColor = pScheme->GetColor("Border.Bright", Color( 255, 255, 255, 0 ));
}

//-----------------------------------------------------------------------------

void CComicButtonTextEntry::PaintBorder()
{

}

void CComicButtonTextEntry::PaintBackground()
{
	BaseClass::PaintBackground();
	int width, height;
	GetSize( width, height );

	surface()->DrawSetColor( m_BrightColor );
	surface()->DrawFilledRect( -1, 0, width, 1 );

}

void CComicButtonTextEntry::Paint()
{
	// BaseClass::Paint();

}