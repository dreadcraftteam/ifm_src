//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TOOLREPLAYEDITORPAGE_H
#define TOOLREPLAYEDITORPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "ToolViewportBase.h"

//-----------------------------------------------------------------------------
// Purpose: This is a fullscreen version which is used to position the engine
//-----------------------------------------------------------------------------
class CReplayEditorPage : public CToolViewportBase
{
	DECLARE_CLASS_SIMPLE( CReplayEditorPage, CToolViewportBase );

public:
	CReplayEditorPage( Panel *parent, const char *panelName );
	~CReplayEditorPage();

	virtual bool IsFullscreenViewport() const { return true; }
	virtual void PerformLayout();

	void SetControlsVisible( bool bVisible );

	virtual void OnKeyCodePressed ( vgui::KeyCode code );
	virtual void OnKeyCodeReleased( vgui::KeyCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMousePressed ( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );

protected:

	virtual void OnFullscreenControls();
};

#endif // TOOLREPLAYEDITORPAGE_H
