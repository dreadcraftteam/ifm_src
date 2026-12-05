//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICEDITORPAGE_H
#define COMICEDITORPAGE_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"

#include "comicbookcontroller.h" // for modes
#include "movieobjects/idmeusersettingschangedlistener.h"

class CComicBookController;
class CComicEditorContentView;
class CComicPageView;
class CDmeComicPage;
class CDmeComicMetaObject;
class CComicViewPortArea;
class CComicToggleButton;
class CComicEditorOverlayView;

class CComicEditorPage : public vgui::EditablePanel, public IDmeUserSettingsChangedListener 
{
	DECLARE_CLASS_SIMPLE( CComicEditorPage, vgui::EditablePanel );

public:

	CComicEditorPage( vgui::Panel *pParent, const char *pPanelName );
	~CComicEditorPage();

	virtual void OnDocumentHasChanged();
	virtual void OnUserSettingsChanged( KeyValues *data );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual bool HasContextMenu();

	virtual void SelectedPageWillChange( CDmeComicPage *pPage );
	virtual void SelectedPageHasChanged( CDmeComicPage *pPage );
	virtual void SelectObject( CDmeComicMetaObject *objectToSelect );

	virtual void OnSizeChanged( int nNewWidth, int nNewHeight );
	virtual void PerformLayout();

	virtual CComicPageView *GetPageView();

	virtual void OnModeHasChanged( );
	virtual void OnSetFocus();

private:
	MESSAGE_FUNC_PARAMS( OnButtonToggled, "ButtonToggled", params );
	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );

	virtual void CreateUI();
	
	CComicBookController *m_pComicBookController;
	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;

	CComicEditorContentView *m_pContentView;
	CComicEditorOverlayView *m_pOverlayView;
	CComicPageView *m_pPageView;
	
	CComicToggleButton *m_pModeButton[ COMIC_MODES_COUNT ];
	CComicToggleButton *m_pTypeButton[ COMIC_LAYOUTTYPES_COUNT ];

	CComicViewPortArea *m_ViewPortArea;

	bool m_bCanSelectPanelsInLayoutModeStorage;
	bool m_bCanSelectBalloonsInLayoutModeStorage;


};

#endif // COMICEDITORPAGE_H
