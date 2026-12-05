//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICEDITOROVERLAYVIEW_H
#define COMICEDITOROVERLAYVIEW_H
#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"

class CComicEditorOverlayView : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CComicEditorOverlayView, CMouseDraggablePanel );

public:

	CComicEditorOverlayView( vgui::Panel *parent, const char *panelName );
	~CComicEditorOverlayView();

	virtual void SetPageInfo( int selectedPageNumber, int totalPageCount );
	virtual void SetZoomInfo( int zoomFactor );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint();

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMouseTriplePressed( vgui::MouseCode code );
	// virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseCaptureLost();
	virtual void OnMouseWheeled( int delta );

	virtual void OnKeyCodeTyped( vgui::KeyCode code );
	virtual void OnKeyTyped( wchar_t unichar );
	virtual void OnKeyCodePressed ( vgui::KeyCode code );
	virtual void OnKeyCodeReleased( vgui::KeyCode code );

	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );

private:

	vgui::HFont	m_PageFont; 
	wchar_t m_pPageString[ 64 ];
	int m_nPageStringTextWidth;
	int m_nPageStringTextHeight;

	wchar_t m_pZoomString[ 10 ];
	int m_nZoomStringTextWidth;
	int m_nZoomStringTextHeight;
};

#endif // COMICEDITOROVERLAYVIEW_H
