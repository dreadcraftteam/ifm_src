//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICEDITORCONTENTVIEW_H
#define COMICEDITORCONTENTVIEW_H
#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"


class CComicEditorContentView : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CComicEditorContentView, CMouseDraggablePanel );

public:

	CComicEditorContentView( vgui::Panel *parent, const char *panelName );
	~CComicEditorContentView();

	void Paint();
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );

private:


};

#endif // COMICEDITORCONTENTVIEW_H
