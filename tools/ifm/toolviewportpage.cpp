//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "ToolViewportPage.h"
#include "vgui/ISurface.h"
#include "vgui_controls/PropertySheet.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

static CToolViewportPage *g_pViewport = NULL;

//-----------------------------------------------------------------------------
//
// Version of the tool viewport which is in a tool window
//
//-----------------------------------------------------------------------------
CToolViewportPage::CToolViewportPage( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName, false )
{
	g_pViewport = this;
	LoadControlSettings( "resource/BxViewport.res" );
}

CToolViewportPage::~CToolViewportPage()
{
	g_pViewport = NULL;
}

void MovieMaker_GetViewport( bool& enabled, int& x, int& y, int& w, int& h )
{
	if ( g_pMovieMaker->IsFullscreen() )
	{
		enabled = true;
		x = y = 0;
		surface()->GetScreenSize( w, h );
		return;
	}

	enabled = false;
	x = y = w = h = 0;

	if ( !g_pViewport )
		return;

	if ( g_pViewport->GetParent() )
	{
		PropertySheet *sheet = dynamic_cast< PropertySheet * >( g_pViewport->GetParent() );

		enabled = true;
		if ( sheet && sheet->GetActivePage() == g_pViewport )
		{
			int screenw, screenh;
			surface()->GetScreenSize( screenw, screenh );

			g_pViewport->GetEngineBounds( x, y, w, h );

			y = screenh - ( y + h );
		}
		else
		{
			// HACK HACK:  Passing in all zeros, even with enabled = true, causes the engine to render full screen!!!
			// This draws a single pixel in the lower left corner of the screen.  Should fix this!!!
			y = 1;
			w = 1;
			h = 1;
		}
	}
}