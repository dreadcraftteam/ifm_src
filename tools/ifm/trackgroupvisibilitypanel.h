//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TRACKGROUPVISIBILITYPANEL_H
#define TRACKGROUPVISIBILITYPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CDmeClip;

namespace vgui
{
	class Button;
	class CheckButtonList;
}


//-----------------------------------------------------------------------------
// Purpose: Main app window
//-----------------------------------------------------------------------------
class CTrackGroupVisibilityPanel : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CTrackGroupVisibilityPanel, vgui::Frame );

public:
	CTrackGroupVisibilityPanel( vgui::Panel *pParent );

	// Inherited from Frame
	virtual void OnCommand( const char *pCommand );

	// Purpose: Activate the dialog
	void DoModal( CDmeClip *pClip );

private:
	// Revert changes
	void RevertChanges( );

	MESSAGE_FUNC_INT( OnCheckButtonChecked, "CheckButtonChecked", itemid );

	vgui::CheckButtonList *m_pCheckButtonList;
	vgui::Button *m_pOkButton;
	vgui::Button *m_pCancelButton;
};


#endif // TRACKGROUPVISIBILITYPANEL_H
