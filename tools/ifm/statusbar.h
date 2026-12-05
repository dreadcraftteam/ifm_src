//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef STATUSBAR_H
#define STATUSBAR_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "datamodel/dmehandle.h"

class CDmeClip;
class CMovieDoc;
class CConsolePage;
class CStatusBarColorPicker;
class CFPSMenu;
namespace vgui
{
	class Label;
}

enum TransientHintPriority_t;
class CStatusBar : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CStatusBar, vgui::EditablePanel )
public:
	CStatusBar( vgui::Panel *parent, char const *panelName );

	void			UpdateMemoryUsage( float mbUsed );
	void			ShowHint( char const *txt ); // Set to NULL to clear it
	void			ShowTransientHint( TransientHintPriority_t priority, char const *pText ); // Gets cleared after one frame, the ShowHint text, though, overrides this

private:
	virtual void	PerformLayout();
	virtual void	ApplySchemeSettings(vgui::IScheme *pScheme);

	virtual void	OnThink();

	void ClearTransientHint();

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC( OnDataChanged, "DataChanged" );
	MESSAGE_FUNC( OnToggleSnapping, "ToggleSnapping" );
	MESSAGE_FUNC( OnToggleFrameSnapping, "ToggleFrameSnapping" );

	CConsolePage		*m_pConsole;
	vgui::Label			*m_pLabel;
	vgui::Label			*m_pInfo;
	vgui::Label			*m_pTransientHint;
	vgui::Label			*m_pMemory;
	CFPSMenu			*m_pFPS;
	vgui::Label			*m_pProgressiveRefinement;
	vgui::Label			*m_pGameTime;
	vgui::Button		*m_pFrameSnapping;
	vgui::Button		*m_pSnapping;
	vgui::Label			*m_pLastSnapReason;
	CMovieDoc			*m_pDoc;
	CStatusBarColorPicker	*m_pColorBar;
	float				m_flLastFPSSnapShot;
	bool				m_bFrameSnapping;
	bool				m_bSnapping;
	char				m_szLastSnapReason[ 128 ];
	float				m_flLastSnapReasonChangeTime;
	int					m_nTransientHintFrame;
	TransientHintPriority_t m_eTransientHintPriority;
};

#endif // STATUSBAR_H
