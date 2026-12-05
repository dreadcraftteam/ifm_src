//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbuttonlabel.h"
#include "comicbooklogging.h"
#include <vgui/ISurface.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!


CComicButtonLabel::CComicButtonLabel( Panel *parent, const char *panelName, const char *text ) :
BaseClass( parent, panelName, text)
{	
}


CComicButtonLabel::~CComicButtonLabel()
{

}

//-----------------------------------------------------------------------------

void CComicButtonLabel::ApplySchemeSettings(IScheme *pScheme) 
{
	BaseClass::ApplySchemeSettings( pScheme );
	m_BrightColor = pScheme->GetColor( "Border.Bright", Color(255, 255, 255, 0) );
}

//-----------------------------------------------------------------------------

void CComicButtonLabel::Paint()
{
	BaseClass::Paint();

	int width, height;
	GetSize( width, height );

	surface()->DrawSetColor( m_BrightColor );
	surface()->DrawFilledRect( 0, 0, width, 1 );
}