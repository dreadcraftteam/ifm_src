//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef STATUSBARCOLORPICKER_H
#define STATUSBARCOLORPICKER_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "tier1/UtlVector.h"

class CStatusBarColorPanel;

class CStatusBarColorPicker : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CStatusBarColorPicker, vgui::EditablePanel );
public:

	CStatusBarColorPicker( Panel *parent );

	virtual void PerformLayout();

	int	ComputeRequiredWidth();

	const static int BoxSize = 8;
	const static int BoxGap = 2;

	void SetColors( );

private:
	CUtlVector< CStatusBarColorPanel * >	m_Colors;
};

#endif // STATUSBARCOLORPICKER_H
