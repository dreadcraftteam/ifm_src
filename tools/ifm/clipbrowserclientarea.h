//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef CLIPBROWSERCLIENTAREA_H
#define CLIPBROWSERCLIENTAREA_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmehandle.h"
#include "vgui_controls/EditablePanel.h"
#include "MovieDoc.h"

class CDmElement;
class CClipImagePanel;
class CDmeClip;
class CClipBrowserPage;
namespace vgui
{
	class ScrollBar;
}

class CClipBrowserClientArea : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CClipBrowserClientArea, vgui::EditablePanel );

public:

	CClipBrowserClientArea( CClipBrowserPage *parent, const char *panelName );

	virtual void		PerformLayout();
	virtual void		OnCommand( char const *cmd );
	virtual	void		OnMousePressed( vgui::MouseCode code );
	virtual bool		IsDroppable( CUtlVector< KeyValues * >& msglist );
	virtual void		OnPanelDropped( CUtlVector< KeyValues * >& msglist );

	int					FindClipInList( CDmeClip *pClip ) const;
	void				AddClipToList( CDmeClip *pClip );

	void				OnTweak();

	MESSAGE_FUNC_PARAMS( OnDataChanged, "DataChanged", params );
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	void				OnKBDeselectAll();
	void				OnRemoveClip( bool selectRight );

	void				GetSelectedPanels( CClipImagePanel *skip, CUtlVector< Panel * >& list );

	CMovieDoc			*GetDocument();

	void				StartSelection( CClipImagePanel *pClipPanel, int nModifiers );
	void				FinishSelection( bool bDragStarted = false );
	void				ClearSelection();
	void				GetSelectedClips( CUtlVector< CDmeClip * > &selected );

private:

	CUtlVector< CClipImagePanel * > m_ClipPanelList;

	MESSAGE_FUNC( OnScrollBarSliderMoved, "ScrollBarSliderMoved" );

	void				CreateActionMenu();


	int					m_nStartingY;
	int					m_nColumns;
	int					m_nRows;
	int					m_nBorder;

	CMovieDoc			*m_pDoc;

	CPivotedSelection< CClipImagePanel* > m_selection;

	vgui::ScrollBar		*m_pScrollbar;

	vgui::DHANDLE< vgui::Menu > m_hActionMenu; // Action Menu
	CClipBrowserPage	*m_pBrowser;
};


#endif // CLIPBROWSERCLIENTAREA_H
