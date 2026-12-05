//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICPAGETRANSPORTPAGE_H
#define COMICPAGETRANSPORTPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "comicmodes.h"

class CComicBookController;
class CComicPageTransportView;
class CComicButtonLabel;
class CComicButtonTextEntry;
class CDmeComicPage;
class CCairoContext;
class CComicCustomPageDialog;

class CComicPageTransportPage : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CComicPageTransportPage, vgui::EditablePanel );

public:

	CComicPageTransportPage( vgui::Panel *pParent, const char *pPanelName );
	~CComicPageTransportPage();

	virtual void OnDocumentHasChanged();

	virtual void UpdatePageNumberTextEntry();
	virtual void UpdatePageTransportPageWithContext( CDmeComicPage *page, CCairoContext *sourceContext, float scaleFactor );
	virtual void UpdateContent( bool performRelayout );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnSizeChanged( int nNewWidth, int nNewHeight );
	virtual bool HasContextMenu();
	virtual void EnsureSelectedPageIsVisible();

	MESSAGE_FUNC_PARAMS( OnScrollBarSliderMoved, "ScrollBarSliderMoved", params );

	MESSAGE_FUNC_PARAMS( OnTextNewLine, "TextNewLine", params );
	MESSAGE_FUNC_PARAMS( OnOpenContextMenu, "OpenContextMenu", params  );

	MESSAGE_FUNC( OnCreateNewComic, "CreateNewComic" );
	MESSAGE_FUNC( OnCreate15Pages, "Create15Pages" );
	MESSAGE_FUNC( OnCreateNewPage, "CreateNewPage" );
	MESSAGE_FUNC_INT_INT( OnAddPageWithDimension, "AddPageWithDimension", x, y);
	MESSAGE_FUNC( OnShowCustomPageDialog, "ShowCustomPageDialog" );
	MESSAGE_FUNC_INT( OnSetLayout, "SetLayout", direction);

	MESSAGE_FUNC( OnCut, "Cut" );
	MESSAGE_FUNC( OnCopy, "Copy" );
	MESSAGE_FUNC( OnPaste, "Paste" );
	MESSAGE_FUNC( OnDelete, "Delete" );
	MESSAGE_FUNC( OnSelectAll, "SelectAll" );

	MESSAGE_FUNC( OnGoFirstPage, "GoFirstPage" );
	MESSAGE_FUNC( OnGoLastPage, "GoLastPage" );
	MESSAGE_FUNC( OnGoPreviousPage, "GoPreviousPage" );
	MESSAGE_FUNC( OnGoNextPage, "GoNextPage" );
	MESSAGE_FUNC( OnGoSelectedPage, "GoSelectedPage" );
	MESSAGE_FUNC( OnGoVisiblePagesForward, "GoVisiblePagesForward" );
	MESSAGE_FUNC( OnGoVisiblePagesBackward, "GoVisiblePagesBackward" );

	MESSAGE_FUNC( OnShowComicSettingsInMovieMaker, "ShowComicSettingsInMovieMaker" );

	MESSAGE_FUNC_PARAMS( OnAddCustomPage, "AddCustomPage", params  );

private:
	KEYBINDING_FUNC_NODECLARE( cc_space, KEY_SPACE, 0, OnGoNextPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_backspace, KEY_BACKSPACE, 0, OnGoPreviousPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_home, KEY_HOME, 0, OnGoFirstPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_end, KEY_END, 0, OnGoLastPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_pageup, KEY_PAGEUP, 0, OnGoVisiblePagesBackward, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_pagedown, KEY_PAGEDOWN, 0, OnGoVisiblePagesForward, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_cut, KEY_X, vgui::MODIFIER_CONTROL, OnCut, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_copy,	KEY_C, vgui::MODIFIER_CONTROL, OnCopy, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_paste,	KEY_V, vgui::MODIFIER_CONTROL, OnPaste,	"", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_delete, KEY_DELETE, 0, OnDelete, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectall, KEY_A, vgui::MODIFIER_CONTROL, OnSelectAll, "", 0 );

	void UpdateScrollerRange();
	void CreateUI();
	vgui::Menu *CreateLayoutMenu( vgui::Menu *parentMenu );

	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;
	vgui::DHANDLE< CComicCustomPageDialog > m_hCustomPageDialog;

	CComicPageTransportView *m_pPageTransportView;

	CComicButtonLabel *m_pTotalPagesLabel;
	CComicButtonTextEntry *m_pCurrentPageNumberTextEntry;

	vgui::ScrollBar *GetActiveScrollBar();
	vgui::ScrollBar *m_pVerticalScrollBar;
	vgui::ScrollBar *m_pHorizontalScrollBar;
};

#endif // COMICPAGETRANSPORTPAGE_H
