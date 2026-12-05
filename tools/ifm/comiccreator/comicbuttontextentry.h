//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICBUTTONTEXTENTRY_H
#define COMICBUTTONTEXTENTRY_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/textentry.h"
#include "vgui/IScheme.h"

using namespace vgui;

class CComicButtonTextEntry : public TextEntry
{
	DECLARE_CLASS_SIMPLE( CComicButtonTextEntry, TextEntry );

public:

	CComicButtonTextEntry( vgui::Panel *parent, const char *panelName );
	~CComicButtonTextEntry();

	virtual void ApplySchemeSettings( IScheme *pScheme );

	virtual void PaintBorder();
	virtual void PaintBackground();
	virtual void Paint();

protected:
	
private:

	Color m_BrightColor;
};

#endif // COMICBUTTONTEXTENTRY_H
