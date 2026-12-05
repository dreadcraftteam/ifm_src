//====== Copyright © 1996-2007, Valve Corporation, All rights reserved. =======
//
// Purpose: Dialog to set Progressive Refinement options for the session
//
//=============================================================================

#ifndef SETPROGRESSIVEREFINEMENTEDIALOG_H
#define SETPROGRESSIVEREFINEMENTEDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"

#define AOMODE_DISABLED				0
#define AOMODE_AMBIENT_OCCLUSION	1
#define AOMODE_OUTLINE				2
#define AOMODE_BOTH					3

//-----------------------------------------------------------------------------
// Forward declarations 
//-----------------------------------------------------------------------------
class CMovieDoc;
namespace vgui
{
	class CheckButton;
	class ComboBox;
};

//-----------------------------------------------------------------------------
// Purpose: Modal dialog for picker
//-----------------------------------------------------------------------------
class CSetProgressiveRefinementDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CSetProgressiveRefinementDialog, vgui::Frame );

public:
	CSetProgressiveRefinementDialog( vgui::Panel *pParent, const char *pTitle, CMovieDoc *pDoc );
	~CSetProgressiveRefinementDialog();

	// Inherited from Frame
	virtual void OnCommand( const char *pCommand );

	virtual void OnThink();

	void DoModal();

private:
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	CMovieDoc		  *m_pDoc;

	struct PRState_t
	{
		bool m_bPREnabled;
		bool m_bDoFEnabled;
		bool m_bMotionBlurEnabled;
		bool m_bAntialiasingEnabled;
		int m_nDoFQuality;
		int m_nMotionBlurQuality;
		int m_nAOMode;
		bool m_bShowAmbientOcclusion;

		bool operator!=( const PRState_t &state ) const { return !( *this == state ); }
		bool operator==( const PRState_t &state ) const
		{
			return	m_bPREnabled == state.m_bPREnabled &&
					m_bDoFEnabled == state.m_bDoFEnabled &&
					m_bMotionBlurEnabled == state.m_bMotionBlurEnabled &&
					m_bAntialiasingEnabled == m_bAntialiasingEnabled &&
					m_nDoFQuality == state.m_nDoFQuality &&
					m_nMotionBlurQuality == state.m_nMotionBlurQuality &&
					m_nAOMode == state.m_nAOMode &&
					m_bShowAmbientOcclusion == state.m_bShowAmbientOcclusion;
		}
	};

	void GetMovieDocPRState( PRState_t &state );
	void SetMovieDocPRState( const PRState_t &state );
	void GetUIPRState( PRState_t &state );
	void SetUIPRState( const PRState_t &state );

	// Track UI state from OnThink to OnThink, so we can decide to refresh the engine window
	PRState_t m_currentState;
	PRState_t m_originalState;

	vgui::CheckButton *m_pProgressiveRefinementEnabled;
	vgui::CheckButton *m_pDoFEnabledCheckBox;
	vgui::CheckButton *m_pMotionBlurEnabledCheckBox;
	vgui::CheckButton *m_pAntialiasingEnabledCheckBox;
	vgui::CheckButton *m_pShowAmbientOcclusion;

	vgui::ComboBox *m_pDoFQualityComboBox;
	vgui::ComboBox *m_pMotionBlurQualityComboBox;
	vgui::ComboBox *m_pAmbientOcclusionComboBox;
};


#endif // SETPROGRESSIVEREFINEMENTEDIALOG_H
