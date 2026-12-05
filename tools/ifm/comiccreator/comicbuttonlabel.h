//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICBUTTONLABEL_H
#define COMICBUTTONLABEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/label.h"
#include "vgui/IScheme.h"

using namespace vgui;

class CComicButtonLabel : public Label
{
	DECLARE_CLASS_SIMPLE( CComicButtonLabel, Label );

public:

	CComicButtonLabel( Panel *parent, const char *panelName, const char *text );
	~CComicButtonLabel();

	virtual void ApplySchemeSettings( IScheme *pScheme );

	virtual void Paint();

protected:

private:

	Color m_BrightColor;
};

#endif // COMICBUTTONLABEL_H
