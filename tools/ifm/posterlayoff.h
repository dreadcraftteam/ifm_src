//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef POSTERLAYOFF_H
#define POSTERLAYOFF_H
#ifdef _WIN32
#pragma once
#endif


#include "vgui_controls/Frame.h"


//-----------------------------------------------------------------------------
// Forward declarations 
//-----------------------------------------------------------------------------
class CMovieDoc;
class IMatSystemSurface;
namespace vgui
{
	class Button;
	class CheckButton;
	class TextEntry;
	class ComboBox;
};


//-----------------------------------------------------------------------------
// Layoff poster options dialog
//-----------------------------------------------------------------------------
class CPosterLayoff : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CPosterLayoff, vgui::Frame );

public:
	CPosterLayoff( vgui::Panel *parent, char const *panelName, CMovieDoc *pDoc );

	virtual void OnCommand( char const *cmd );
	virtual void OnTick();
	virtual void Paint();

	// Shows the dialog in a modal fashion
	virtual void DoModal();

private:
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );
	MESSAGE_FUNC_PARAMS( OnTextChanged, "TextChanged", data );
	MESSAGE_FUNC_PARAMS( OnCheckButtonChecked, "CheckButtonChecked", kv );


	void OnChooseFile();
	void OnProgressiveRefinementSettings();
	void OnTimeComboChanged( KeyValues *data );
	void OnSizeComboChanged( KeyValues *data, vgui::TextEntry *pTextEntry, bool &bSizeInPixels );
	void OnConstrainAspectChanged();
	void OnButtonToggled( KeyValues *kv );

	virtual void OnClose();

	void RefreshThumbnail();

	int GetDPI( );							// Returns the current DPI

	int GetWidthInPixels();					// 
	int GetHeightInPixels();				// Get and Set
	void SetWidthInPixels( int nPixels );	// dimensions in pixels
	void SetHeightInPixels( int nPixels );	//

	CMovieDoc			*m_pDoc;

	vgui::Label			*m_pFrameLabel;
	vgui::TextEntry		*m_pFileName;
	vgui::Button		*m_pChooseFile;
	vgui::Button		*m_pRecord;
	vgui::Button		*m_pCancel;
	vgui::TextEntry		*m_pFrame;
	vgui::ComboBox		*m_pFrameType;
	vgui::ComboBox		*m_pWidthType;
	vgui::ComboBox		*m_pHeightType;
	vgui::TextEntry		*m_pOutputWidth;
	vgui::TextEntry		*m_pOutputHeight;
	vgui::TextEntry		*m_pOutputDPI;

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

	vgui::CheckButton	*m_pConstrainAspectRatio;

	vgui::CheckButton	*m_pClearDecals;

	vgui::Button		*m_pProgressiveRefinementSettings;

	bool				m_bSpecifyTime;
	bool				m_bWidthInPixels;
	bool				m_bHeightInPixels;
	int					m_nPosterOutputTexture;
	int					m_nWidth;
	int					m_nHeight;
	float				m_flAspectRatio;
	bool				m_bConstrainAspectRatio;
};

#endif // POSTERLAYOFF_H