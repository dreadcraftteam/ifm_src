//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef BXCLIPPLAYER_H
#define BXCLIPPLAYER_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CMovieDoc;

namespace vgui
{
	class ImagePanel;
	class Button;
	class RadioButton;
	class CheckButton;
	class ToggleButton;
	class IScheme;
}

class CSliderNoTicks;
class CDmeTransform;
class CAssetPickerFrame;


//-----------------------------------------------------------------------------
// Purpose: panel of vcr controls
//-----------------------------------------------------------------------------
class ClipPlayer : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( ClipPlayer, vgui::EditablePanel );

public:

	ClipPlayer(vgui::Panel *parent, const char *panelName );

	virtual void OnCommand( char const *cmd );

	MESSAGE_FUNC_PARAMS	( OnDocumentChanged,"DocumentChanged", data );
	MESSAGE_FUNC		( OnRecordGame,		"RecordGame" );
	MESSAGE_FUNC		( OnCancelRecord,	"CancelRecord" );
	MESSAGE_FUNC		( OnShowBspPicker,	"ChooseMap" );
	MESSAGE_FUNC_PARAMS	( OnBspSelected,	"AssetSelected", data );
	MESSAGE_FUNC        ( OnChooseMidiSource, "ChooseMidiSource" );
	MESSAGE_FUNC        ( OnCancelChooseMidiSource, "CancelChooseMidiSource" );

	virtual void	ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void	OnTick();

	void			PerformLayout();

private:
	void			CreateRecordDialog();

	CMovieDoc		*m_pDoc;

	vgui::Button	*m_pFirstFrame;
	vgui::Button	*m_pPrevFrame;

	vgui::Button	*m_pTogglePlayback; // play/pause button

	vgui::Button	*m_pNextFrame;

	vgui::Button	*m_pRecordGame;

	vgui::Button	*m_pPrevClipTop;
	vgui::Button	*m_pNextClipTop;

	vgui::Button	*m_pLastFrame;

	vgui::Button	*m_pTrackMidiTime;

	vgui::Button	*m_pRepeatType;

	// share the record dialog between various clip players
	static vgui::Frame			*s_pRecordGameDialog;
	static CAssetPickerFrame	*s_pBspPickerFrame;
	static vgui::Frame			*s_pMidiSourceDialog;

	float				m_flParentAlpha;
};

#endif // BXCLIPPLAYER_H
