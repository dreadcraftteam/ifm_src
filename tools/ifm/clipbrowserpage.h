//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef CLIPBROWSERPAGE_H
#define CLIPBROWSERPAGE_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/PropertyPage.h"
#include "vgui/KeyCode.h"

class CMovieDoc;
class CDmElement;
class CClipImagePanel;
class CClipBrowserClientArea;

namespace vgui
{
	class Button;
}

class CClipBrowserPage : public vgui::PropertyPage
{
	DECLARE_CLASS_SIMPLE( CClipBrowserPage, vgui::PropertyPage );

public:

	CClipBrowserPage( vgui::Panel *parent, const char *panelName );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_PARAMS( OnOpenContextMenu, "OpenContextMenu", params  );

	virtual void		PerformLayout();

	virtual void		OnCommand( char const *cmd );

	virtual void				ActivateBuildMode();

	void				OnAdd();
	void				OnEdit();
	void				OnEditDelete();

	KEYBINDING_FUNC( deselectall, KEY_ESCAPE, 0, OnKBDeselectAll, "#deselectall_help", 0 );

	KEYBINDING_FUNC( deleteclipr, KEY_DELETE, 0, OnKBRemoveClipRight, "#deleteclipr_help", 0 );
	KEYBINDING_ADDBINDING( deleteclipr, KEY_PAD_DECIMAL, 0 );
	KEYBINDING_FUNC( deleteclipl, KEY_BACKSPACE, 0, OnKBRemoveClipLeft, "#deleteclipl_help", 0 );

private:

	void				OnTweak();

	CClipBrowserClientArea	*m_pBrowserClientArea;
	vgui::Button			*m_pAdd;
	vgui::Button			*m_pEdit;
	vgui::Button			*m_pDelete;
	vgui::Button			*m_pTweak;

	CMovieDoc				*m_pDoc;
	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;
};

#endif // CLIPBROWSERPAGE_H
