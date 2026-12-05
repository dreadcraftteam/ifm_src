//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TOOLVIEWPORTPAGE_H
#define TOOLVIEWPORTPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "ToolViewportBase.h"

//-----------------------------------------------------------------------------
// Purpose: This is a "frame" which is used to position the engine
//-----------------------------------------------------------------------------
class CToolViewportPage : public CToolViewportBase
{
	DECLARE_CLASS_SIMPLE( CToolViewportPage, CToolViewportBase );

public:
	CToolViewportPage( Panel *parent, const char *panelName );
	~CToolViewportPage();
};

//-----------------------------------------------------------------------------
// Returns the current viewport
//-----------------------------------------------------------------------------
void MovieMaker_GetViewport( bool& enabled, int& x, int& y, int& w, int& h );

#endif // TOOLVIEWPORTPAGE_H
