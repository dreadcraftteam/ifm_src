//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TOOLVIEWPORTFULLSCREENPAGE_H
#define TOOLVIEWPORTFULLSCREENPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "ToolViewportBase.h"

//-----------------------------------------------------------------------------
// Purpose: This is a fullscreen version which is used to position the engine
//-----------------------------------------------------------------------------
class CToolViewportFullscreenPage : public CToolViewportBase
{
	DECLARE_CLASS_SIMPLE( CToolViewportFullscreenPage, CToolViewportBase );

public:
	CToolViewportFullscreenPage( Panel *parent, const char *panelName );
	~CToolViewportFullscreenPage();

	virtual void PerformLayout();

	void SetControlsVisible( bool bVisible );

protected:

	virtual void OnFullscreenControls();
};

#endif // TOOLVIEWPORTFULLSCREENPAGE_H
