//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef BXTIMECODE_H
#define BXTIMECODE_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"

namespace vgui
{
	class Label;
}

class CMovieDoc;

class CTimeCode : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CTimeCode, vgui::EditablePanel );

public:

	CTimeCode( vgui::Panel *parent, char const *panelName );
	~CTimeCode();

	virtual void OnTick();

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	virtual void SetCurrentTimeVisible( bool isVisible );
	virtual void SetShotTimeVisible( bool isVisible );
	virtual void SetShotNameVisible( bool isVisible );

private:

	void UpdateTimeDisplay();

	CMovieDoc		*m_pDoc;

	vgui::Label		*m_pCurTimeLabel;
	vgui::Label		*m_pCurTime;
	vgui::Label		*m_pShotTimeLabel;
	vgui::Label		*m_pShotTime;
	vgui::Label		*m_pShotName;
};

#endif // BXTIMECODE_H