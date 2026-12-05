//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMSETATTRIBUTESLIDERPANEL_H
#define ANIMSETATTRIBUTESLIDERPANEL_H
#ifdef _WIN32
#pragma once
#endif


#include "tier1/UtlString.h"
#include "vgui/KeyCode.h"
#include "ipreviewchangedlistener.h"
#include "dme_controls/BaseAnimSetAttributeSliderPanel.h"
#include "AnimationSetEditorController.h"

class CMovieDoc;
struct FaderPreview_t;

class CAnimSetAttributeSliderPanel : public CBaseAnimSetAttributeSliderPanel
{
	DECLARE_CLASS_SIMPLE( CAnimSetAttributeSliderPanel, CBaseAnimSetAttributeSliderPanel );
public:
	CAnimSetAttributeSliderPanel( vgui::Panel *parent, char const *className, CBaseAnimationSetEditor *editor );
	~CAnimSetAttributeSliderPanel();

	virtual CAnimationSetControl*	GetController() { return ( CAnimationSetControl* )m_pController; }

	virtual void StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const float &flValue );
	virtual void StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const Vector &vecValue );
	virtual void StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const Quaternion &qValue );
	virtual void GetTypeInValueForControl( CDmElement *pControl, bool bOrientation, AttributeValue_t &typeInValue, const AttributeValue_t &sliderValue );


	virtual void ChangeAnimationSetClip( CDmeFilmClip *pFilmClip );
	virtual void SetupForPreset( FaderPreview_t &fader );

	virtual void						UpdatePreview( char const *pchFormat, ... );
	virtual void						DispatchCurve( int nCurveType );

	virtual void OnControlSelectionChanged();


protected:
	virtual void OnThink();


private:
	void								PerformRecomputePreview();

	void SetupForDefaultPreset();

	template< class T >
	void _StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const T& value );

	void								SetTimeSelectionParametersForRecordingChannels();
	void								ActivateControlSetInMode( int mode, int otherChannelsMode, int hiddenChannelsMode, CAttributeSlider *whichSlider = NULL, bool bVisible = false );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	virtual bool		ApplySliderValues( bool force );
	virtual void		UpdateControlSetMode( bool changingvalues, bool previewing, CAttributeSlider *dragSlider );

	bool StartCurveEditing( CAttributeSlider *pSlider );
	void UpdateCurveEditing( CAttributeSlider *pSlider, bool bFinal );

	CMovieDoc							*m_pDoc;

	bool								m_bRecordVisibleSliders : 1;
	bool								m_bInCurveEditOperation : 1;
	int									m_nActiveControlSetMode;
};

#endif // ANIMSETATTRIBUTESLIDERPANEL_H
