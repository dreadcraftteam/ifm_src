//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTOGGLEBUTTON_H
#define COMICTOGGLEBUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/togglebutton.h"
#include "vgui_controls/ImageList.h"
#include "vgui/IScheme.h"

using namespace vgui;

class CComicToggleButton : public ToggleButton
{
	DECLARE_CLASS_SIMPLE( CComicToggleButton, ToggleButton);

public:

	CComicToggleButton( Panel *parent, const char *panelName, const char *text );
	~CComicToggleButton();

	virtual void ApplySchemeSettings( IScheme *pScheme );
	virtual void DoClick();
	virtual void SetSelected( bool state );

	virtual void SetImageNames( const char *normalName, const char *selectedName );
	virtual void SetClusterID( int newValue );
	virtual int GetClusterID( );
	virtual void SetTag( int newValue );
	virtual int GetTag( );
	virtual void SetEnsureExactlyOneIsSelected( bool newValue );
	virtual void SetEnsureAtLeastOneIsSelected( bool newValue );

protected:

private:
	int SelectedButtonsInClusterCount();

	int m_nClusterID;
	int m_nTag;
	vgui::ImageList	m_Images;

	bool m_bEnsureExactlyOneIsSelected;
	bool m_bEnsureAtLeastOneIsSelected;
};

#endif // COMICTOGGLEBUTTON_H
