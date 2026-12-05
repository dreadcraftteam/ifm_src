//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: Dialog to set the clip name
//
//=============================================================================

#ifndef SETCLIPNAMEDIALOG_H
#define SETCLIPNAMEDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"
#include "tier1/utlstring.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
namespace vgui
{
	class Button;
}



//-----------------------------------------------------------------------------
// Purpose: Modal dialog for picker
//-----------------------------------------------------------------------------
class CSetClipNameDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CSetClipNameDialog, vgui::Frame );

public:
	CSetClipNameDialog( vgui::Panel *pParent, const char *pTitle );
	~CSetClipNameDialog();

	// Inherited from Frame
	virtual void OnCommand( const char *pCommand );

	// Purpose: Activate the dialog
	// The message "SetClipName" will be sent if something is picked.
	// You can pass in keyvalues to get added to the message also.
	void DoModal( const char *pName, int nFirstNumber, int nClipCount, KeyValues *pContextKeyValues = NULL );

private:
	MESSAGE_FUNC_INT( OnCheckButtonChecked, "CheckButtonChecked", state );

	// Deletes the message
	void CleanUpMessage();

	vgui::Button *m_pOkButton;
	vgui::Button *m_pCancelButton;
	vgui::CheckButton *m_pRenumberClips;
	vgui::TextEntry *m_pNewClipName;
	vgui::TextEntry *m_pFirstNumber;
	vgui::TextEntry *m_pIncrement;
	vgui::TextEntry *m_pNumDigits;
	KeyValues *m_pContextKeyValues;
	CUtlString m_Title;
};


#endif // SETCLIPNAMEDIALOG_H
