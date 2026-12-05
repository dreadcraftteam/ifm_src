//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef IFM_INOUTTHUMB_H
#define IFM_INOUTTHUMB_H
#ifdef _WIN32
#pragma once
#endif

#include "MouseDragOperation.h"
#include "MovieDoc.h"

class CInOutOperation;
class IUpdateClip;
class CClipEditorTimelinePage;

class CInOutThumb : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CInOutThumb, CMouseDraggablePanel );

public:
	CInOutThumb( vgui::Panel *parent, IUpdateClip *update, CClipEditorTimelinePage *page, const char *name, bool leftEdge, CDmeTrackGroup *pTrackGroup );
	~CInOutThumb();

	CDmeClip	*GetPrevClip();
	CDmeClip	*GetNextClip();

	void		SetPrevClip( CDmeClip *clip );
	void		SetNextClip( CDmeClip *clip );

	void		SetSibling( CInOutThumb *sibling );
	CInOutThumb *GetSibling();

protected:

	virtual void	OnMousePressed( vgui::MouseCode code );

	virtual void	OnMouseDragStarted();
	virtual void	OnMouseDragFinished();
	virtual void	OnMouseDragContinued();
private:

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	bool					IsClickable();
	virtual vgui::HCursor	GetCursor();

	IUpdateClip				*m_pUpdate;

	CInOutOperation			*m_pInOutDrag_Roll_Stick;
	CInOutOperation			*m_pInOutDrag_Roll_Roll;
	CInOutOperation			*m_pInOutDrag_Stick_Stick;
	CInOutOperation			*m_pInOutDrag_Stick_Roll;
	CInOutOperation			*m_pInOutDrag_Scale_Scale;

	CDmeClip				*m_pPrevClip;
	CDmeClip				*m_pNextClip;
	bool					m_bLeft;

	CInOutThumb				*m_pSibling;
	CMovieDoc				*m_pDoc;
	CClipEditorTimelinePage	*m_pPage;
	CDmeHandle< CDmeTrackGroup > m_hTrackGroup;
};
#endif // IFM_INOUTTHUMB_H
