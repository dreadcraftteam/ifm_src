//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICCUSTOMPAGEDIALOG_H
#define COMICCUSTOMPAGEDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"

class CComicCustomPageDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CComicCustomPageDialog, vgui::Frame );

public:
	CComicCustomPageDialog( vgui::Panel *pParent, const char *pTitle );
	~CComicCustomPageDialog();

	virtual void OnCommand( const char *pCommand );
	void DoModal( int defaultPageWidth, int defaultPageHeight );

private:
	vgui::Button *m_pOkButton;
	vgui::Button *m_pCancelButton;
	vgui::TextEntry *m_pPageWidthTextEntry;
	vgui::TextEntry *m_pPageHeightTextEntry;

};

#endif // COMICCUSTOMPAGEDIALOG_H