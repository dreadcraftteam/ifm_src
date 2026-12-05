//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMATIONSETCREATEDIALOG_H
#define ANIMATIONSETCREATEDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "vgui_controls/Frame.h"
#include "vgui_controls/InputDialog.h"
#include "datamodel/dmehandle.h"
#include "tier1/utlstring.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CDmeFilmClip;
class CAnimationSetModelPickerPanel;
class CDmeDag;
class CViewPortArea;


//-----------------------------------------------------------------------------
// Purpose: particle system picker dialog
//-----------------------------------------------------------------------------
class CParticleSystemPickerFrame : public vgui::BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( CParticleSystemPickerFrame, vgui::BaseInputDialog );

public:
	CParticleSystemPickerFrame( vgui::Panel *pParent, const char *pTitle );

	// Purpose: Activate the dialog
	// the message "AnimationSetModelPicked" will be sent if one was picked
	// Pass in a message to add as a subkey to the DmeSelected message
	void DoModal( KeyValues *pContextKeyValues = NULL );

protected:
	virtual void PerformLayout( int x, int y, int w, int h );
	virtual void WriteDataToKeyValues( KeyValues *pKV, bool bOk );

	MESSAGE_FUNC_CHARPTR( OnTextChanged, "TextChanged", text );

private:
	void PopulateFileList();
	void PopulateParticleSystemList();

	vgui::Label *m_pFileLabel;
	vgui::Label *m_pPSLabel;
	vgui::Label *m_pStartLabel;
	vgui::Label *m_pDurationLabel;
	vgui::Label *m_pLifetimeLabel;

	vgui::ComboBox	*m_pFileList;
	vgui::ComboBox	*m_pParticleSystemList;
	vgui::TextEntry *m_pStartText;
	vgui::TextEntry *m_pDurationText;
	vgui::TextEntry *m_pLifetimeText;
};


//-----------------------------------------------------------------------------
// Purpose: animation set model picker dialog
//-----------------------------------------------------------------------------
class CAnimationSetModelPickerFrame : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CAnimationSetModelPickerFrame, vgui::Frame );

public:
	CAnimationSetModelPickerFrame( vgui::Panel *pParent, const char *pTitle, CDmeFilmClip *clip, CViewPortArea *pViewportArea );
	virtual ~CAnimationSetModelPickerFrame();

	// overridden frame functions
	virtual void Activate();
	virtual void OnCommand( const char *pCommand );
	virtual void OnKeyCodeTyped( vgui::KeyCode code );
	virtual void OnThink();

	// Purpose: Activate the dialog
	// the message "AnimationSetModelPicked" will be sent if one was picked
	// Pass in a message to add as a subkey to the DmeSelected message
	void DoModal( KeyValues *pContextKeyValues = NULL );

private:
	MESSAGE_FUNC( OnTextChanged, "TextChanged" );

	void CleanUpMessage();
	void PopulateBrowser();	

	CDmeHandle< CDmeFilmClip > m_hFilmClip;
	vgui::TextEntry *m_pFilterList;
	CUtlString m_Filter;
	vgui::ListPanel	*m_pModelBrowser;
	vgui::Button *m_pOpenButton;
	vgui::Button *m_pCancelButton;
	vgui::HCursor m_hEyeDropperCursor;
	KeyValues *m_pContextKeyValues;
	CUtlVector< CDmeDag * > m_DagPickList;
	CViewPortArea *m_pViewportArea;
	bool m_bMouseDown;
	bool m_bAnimsetsCreated;
};

#endif // ANIMATIONSETCREATEDIALOG_H
