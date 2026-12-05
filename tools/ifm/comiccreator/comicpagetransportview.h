//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICPAGETRANSPORTVIEW_H
#define COMICPAGETRANSPORTVIEW_H
#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"
#include "comicmodes.h"

class CComicBookController;
class CComicPageTransportPageImage;
class CDmeComicPage;
class CCairoContext;

class CComicPageTransportView : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CComicPageTransportView, CMouseDraggablePanel );

public:

	CComicPageTransportView( vgui::Panel *parent, const char *panelName );
	~CComicPageTransportView();

	virtual void SetLayoutType( ComicTransportLayoutTypes_t layoutType );
	virtual ComicTransportLayoutTypes_t GetLayoutType();
	
	virtual void SetFirstVisiblePageNumber( int newValue, bool needsRefresh = true );
	virtual int GetFirstVisiblePageNumber( );
	
	virtual int GetVisiblePages();
	
	virtual void UpdateSourceContextOfPage( CCairoContext *sourceContext, CDmeComicPage *page, float scaleFactor );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnSizeChanged( int nNewWidth, int nNewHeight );
	virtual void OnMousePressed( vgui::MouseCode code );

	virtual void PerformLayout();
	virtual void Paint();
	virtual void Repaint();

	virtual void ResetPageImages();

	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );

	virtual void HandleDropKeyValuesListOnView( CUtlVector< KeyValues * >& keyValuesList,
		float scaledX, 
		float scaledY);
	virtual void HandleDropComicPageOnView( CDmeComicPage *droppedPage, 
		float scaledX,
		float scaledY );

	static vgui::Menu *CreateAddPageMenu( vgui::Menu *parentMenu, vgui::Panel *target );
	static vgui::Menu *CreateEditMenu( vgui::Menu *parentMenu, vgui::Panel *target );
	static vgui::Menu *CreateLayoutMenu( vgui::Menu *parentMenu, vgui::Panel *target, ComicTransportLayoutTypes_t layoutType );
	static vgui::Menu *CreatePageGoMenu( vgui::Menu *parentMenu, vgui::Panel *target );

private:


	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;

	vgui::HFont	m_NoComicFont; 
	wchar_t m_pNoComicBookString[ 64 ];

	CUtlVector< CComicPageTransportPageImage *> m_PageImages;
	int m_nFirstVisiblePageNumber;

	ComicTransportLayoutTypes_t m_nLayoutType;
	float m_nPreviewScaleFactor;
};

#endif // COMICPAGETRANSPORTVIEW_H
