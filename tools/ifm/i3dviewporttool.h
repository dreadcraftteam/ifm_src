//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef I3DVIEWPORTTOOL_H
#define I3DVIEWPORTTOOL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui/KeyCode.h"
#include "vgui/MouseCode.h"
#include "vgui_controls/EditablePanel.h"

namespace vgui
{ 
	class Panel;
	class IImage;
}

// All 3d Viewport tools should derive from this
class I3DViewportTool : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( I3DViewportTool, vgui::EditablePanel );
public:
	I3DViewportTool( vgui::Panel *parent, char const *panelName ) : BaseClass( parent, panelName ) {}
	virtual ~I3DViewportTool() {};

	// Tool name
	virtual char const *GetToolName() = 0;

	// Called at startup/shutdown
	virtual void Init() = 0;
	virtual void Shutdown() = 0;

	// Called when tool becomes active/inactive
	virtual void ActivateTool() = 0;
	virtual void DeactivateTool() = 0;

	virtual void ToolThink() = 0;
	virtual vgui::IImage *GetButtonIcon() = 0;

	// vgui::Panel overrides
	virtual void OnMousePressed( vgui::MouseCode code ) = 0;
	virtual void OnMouseDoublePressed( vgui::MouseCode code ) = 0;
	virtual void OnMouseReleased( vgui::MouseCode code ) = 0;
	virtual void OnCursorMoved( int mx, int my ) = 0;
	virtual void OnMouseWheeled( int delta ) = 0;
	virtual void OnKeyCodeTyped( vgui::KeyCode code ) = 0;

	virtual void Paint() = 0;
	virtual vgui::HCursor GetCursor() = 0;

	virtual void AlterContextMenu( vgui::Menu *pMenu, bool pathMenu ) = 0;
};

#endif // I3DVIEWPORTTOOL_H
