//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICSELECTCONTENTFORPANELDIALOG_H
#define COMICSELECTCONTENTFORPANELDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Frame.h"

class CViewPortArea;
class CClipScrubber;
class CTimeCode;
class CDmeComicPage;

class CComicSelectContentForPanelDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CComicSelectContentForPanelDialog, vgui::Frame );

public:
	CComicSelectContentForPanelDialog( vgui::Panel *pParent, const char *pTitle );
	~CComicSelectContentForPanelDialog();

	virtual void OnClose();
	virtual void OnCommand( const char *pCommand );
	void DoModal( CDmeComicPage *page, float firstXPosition, float firstYPosition );

private:
	bool m_bMotionBlurWasOn;

	CViewPortArea *m_pViewportArea;
	CClipScrubber *m_pScrubber;
	CTimeCode *m_pTimeCode;
	
	vgui::Button *m_pAddButton;
	vgui::Button *m_pDoneButton;

	int m_nCreatedPanelsCounter;
	float m_flFirstXPosition;
	float m_flFirstYPosition;
	CDmeComicPage *m_PageWhenStarting ;

};

#endif // COMICSELECTCONTENTFORPANELDIALOG_H