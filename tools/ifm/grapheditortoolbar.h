//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Declaration of CGraphEditorPanel, a vgui panel which provides an interface
// to the graph editor.
//
//=============================================================================

#ifndef GRAPHEDITORTOOLBAR_H
#define GRAPHEDITORTOOLBAR_H
#ifdef _WIN32
#pragma once
#endif

#include "sfmobjects/grapheditor.h"
#include "sfmobjects/grapheditorview.h"
#include "vgui_controls/editablepanel.h"



typedef void (*FnGraphToolbarButtonPress )( int nButtonId, bool bDown, void *pData );

//-----------------------------------------------------------------------------
// The CGraphEditorToolbar class is an vgui panel which is displayed with the 
// graph editor panel and provides an interface for selecting graph editor 
// modes and providing an interface to graph editor operations.
//
//-----------------------------------------------------------------------------
class CGraphEditorToolbar : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CGraphEditorToolbar, vgui::EditablePanel );

public:

	// Constructor
	CGraphEditorToolbar( vgui::Panel *pParent, const char *pPanelName );

	// Apply the settings from the provided scheme file
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// Update the layout of the tool bar, re-positioning the buttons based on the dimensions of the tool bar
	virtual void PerformLayout();

	// Draw the toolbar
	virtual void Paint();
	
	// Get the desired width of the toolbar for the specified height
	int GetDesiredWidth( int height );

	// Add a button to the toolbar
	void AddButton( const char *name, const char *image, int nButtonId, int nGroup, int nColumn, bool toggle, FnGraphToolbarButtonPress pfnCallback, void *pData, const char *pToolTipText );

	// Set the pressed state of the specified button on the toolbar
	void SetButtonPressed( int nButtonId, bool bPressed ) const;

private:

	void ToggleButtonInGroup( vgui::Panel *pButton, int nGroup ) const;


	MESSAGE_FUNC_PARAMS( OnButtonToggled, "ButtonToggled", params );
	MESSAGE_FUNC_INT( OnButtonPressed, "ButtonPressed", buttonIndex );

	struct ButtonEntry_t
	{	
		CUtlString					m_Name;				// Name assigned to the button
		CUtlString					m_ToolTipText;		// String to be displayed as the button's tool tip text
		int							m_nIdentifier;		// Button identifier
		int							m_nGroup;			// Index of the button group to which the button belongs
		int							m_nColumn;			// Index of the column to place the button in
		bool						m_bToggle;			// Flag indicating if the button is a toggle button
		FnGraphToolbarButtonPress	m_pfnCallback;		// Pointer to the function to be called when the button is pressed
		void						*m_pCallbackData;	// Pointer to be passed to callback function
		vgui::Button				*m_pButton;			// Pointer to the button ui element
		vgui::IImage				*m_pImage;			// Pointer to image to be used on the button
	};

	int								m_nWidth;			// Width of the toolbar
	CUtlVector< ButtonEntry_t >		m_ButtonSet;		// Array of buttons in the toolbar

	static const int MAX_COLUMNS = 2;
};


#endif // GRAPHEDITORTOOLBAR_H
