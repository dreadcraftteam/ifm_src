//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTEMPLATESCONTENTVIEW_H
#define COMICTEMPLATESCONTENTVIEW_H
#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"

class CMouseDragOperation_ComicTemplate;

class CComicTemplatesContentView : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CComicTemplatesContentView, CMouseDraggablePanel );

public:

	CComicTemplatesContentView( vgui::Panel *parent, const char *panelName );
	~CComicTemplatesContentView();

	void Paint();

	void SetDragOperationsEnabled( bool state );
	bool IsBeingDragged();
	void OnMouseDragFinished();
	void OnStartDragging();
	void OnCreateDragData( KeyValues *msg );

private:

	CMouseDragOperation_ComicTemplate *m_MouseDragOperation_ComicTemplate;
};

#endif // COMICTEMPLATESCONTENTVIEW_H
