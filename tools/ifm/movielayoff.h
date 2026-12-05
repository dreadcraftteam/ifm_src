//======= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
//===============================================================================

#ifndef MOVIELAYOFF_H
#define MOVIELAYOFF_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"
#include "tier1/timeutils.h"

//-----------------------------------------------------------------------------
// Forward declarations 
//-----------------------------------------------------------------------------
class CMovieDoc;
namespace vgui
{
	class Button;
	class CheckButton;
	class RadioButton;
	class TextEntry;
	class ComboBox;
};


//-----------------------------------------------------------------------------
// Layoff options dialog
//-----------------------------------------------------------------------------
class CMovieLayoff : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CMovieLayoff, vgui::Frame );

public:
	CMovieLayoff( vgui::Panel *parent, char const *panelName, CMovieDoc *pDoc );

	void UpdateDefaults();

	virtual void OnCommand( char const *cmd );
	virtual void OnTick();

private:
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );
	MESSAGE_FUNC_PARAMS( OnTextChanged, "TextChanged", data );

	void OnChooseFile();
	void OnProgressiveRefinementSettings();
	void OnTimeComboChanged( KeyValues *data );
	void OnSizeComboChanged( KeyValues *data );
	void UpdateTimeUIElements( bool bSpecifyTime, DmeTime_t startTime, DmeTime_t endTime );

	CMovieDoc			*m_pDoc;

	vgui::Label			*m_pStartLabel;
	vgui::Label			*m_pEndLabel;
	vgui::TextEntry		*m_pFileName;
	vgui::Button		*m_pChooseFile;
	vgui::Button		*m_pCacheVid;
	vgui::Button		*m_pRecord;
	vgui::Button		*m_pCancel;
	vgui::TextEntry		*m_pOutputFramerate;
	vgui::TextEntry		*m_pStartFrame;
	vgui::TextEntry		*m_pEndFrame;
	vgui::CheckButton	*m_pAVI;
	vgui::CheckButton	*m_pTGA;
	vgui::CheckButton	*m_pPFM;
	vgui::CheckButton	*m_pWav;
	vgui::CheckButton	*m_pShutterspeedOverride;
	vgui::CheckButton	*m_pStereoscopic;
	vgui::TextEntry		*m_pShutterspeed;

	// These get implicitly grouped since they have a common parent.
	// If we ever want another group of radio buttons in this dialog, we'll have to do
	// some more work, creating invisible panels to separately group the radio buttons...
	vgui::RadioButton	*m_pStereoSingleFile;
	vgui::RadioButton	*m_pStereoTwoFiles;

	vgui::CheckButton	*m_pRenderOnlySelectedClips;

	vgui::CheckButton	*m_pDrawPlayers;
	vgui::CheckButton	*m_pDrawNPCs;
	vgui::CheckButton	*m_pDrawOtherEntities;
	vgui::CheckButton	*m_pDrawRopes;
	vgui::CheckButton	*m_pDrawBeams;
	vgui::CheckButton	*m_pDrawGameParticleSystems;
	vgui::CheckButton	*m_pDrawWorldBrushes;
	vgui::CheckButton	*m_pDrawWorldProps;

	vgui::CheckButton	*m_pDrawPuppets;
	vgui::CheckButton	*m_pDrawEffects;
	vgui::CheckButton	*m_pDrawParticleSystems;
	vgui::CheckButton	*m_pDrawLights;

	vgui::CheckButton	*m_pClearDecals;
	vgui::ComboBox		*m_pFrame;
	vgui::ComboBox		*m_pSizeType;
	vgui::TextEntry		*m_pOutputWidth;
	vgui::TextEntry		*m_pOutputHeight;
	vgui::Button		*m_pProgressiveRefinementSettings;

	bool				m_bSpecifyTime;
	bool				m_bSelectedClips;
	DmeTime_t			m_StartTime;
	DmeTime_t			m_EndTime;

};

class CMovieLayoffProgress : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CMovieLayoffProgress, vgui::Frame );

public:
	CMovieLayoffProgress( vgui::Panel *parent, char const *panelName, CMovieDoc *pDoc );
	virtual void OnCommand( char const *cmd );
	virtual void DoModal();

	void SetProgressFraction( float fraction );

private:
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	CMovieDoc	*m_pDoc;

	vgui::Label	*m_pPercentCompleteLabel;
	vgui::Label	*m_pTimeRemainingLabel;

	float		m_startTime;
};

#endif // MOVIELAYOFF_H