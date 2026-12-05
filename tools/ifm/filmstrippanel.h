//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef FILMSTRIPPANEL_H
#define FILMSTRIPPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"
#include "MovieDoc.h"
#include "MouseDragOperation.h"

class CEdgeOperation;
class CClipEditorBasePage;
class CClipEditorTimelinePage;
class CClipTimeline;
class IUpdateClip;
class CSequenceInThumb;
class CSequenceOutThumb;

namespace vgui
{
	class TextImage;
}

class CFilmStripPanel : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CFilmStripPanel, CMouseDraggablePanel );
public:
	CFilmStripPanel( vgui::Panel *parent, IUpdateClip *update, CClipEditorBasePage *page, CClipTimeline *pTimeline, CDmeTrackGroup *pTrackGroup );
	~CFilmStripPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void PaintBackground();

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseWheeled( int delta );
	virtual void OnMouseCaptureLost();

	virtual void OnMouseDragFinished();

	virtual vgui::HCursor GetCursor();

	void SetSequenceClip( CDmeClip *clip );
	CDmeClip* GetSequenceClip();
	virtual void		PerformLayout();
	virtual void		OnTick();

	void GetMoviePixelRange( int *pStartX, int *pEndX );

private:
	struct ThrowHistory_t
	{
		float			t; // realtime, not ifm time
		int				mx;
	};

	virtual void		PostChildPaint();

	bool				IsStoryBoard() const;

	CPanelAnimationVarAliasType( int, m_nBgTextureId1, "Texture1", "vgui/hud/800corner1", "textureid" );
	CPanelAnimationVarAliasType( int, m_nBgTextureId2, "Texture2", "vgui/hud/800corner2", "textureid" );
	CPanelAnimationVarAliasType( int, m_nBgTextureId3, "Texture3", "vgui/hud/800corner3", "textureid" );
	CPanelAnimationVarAliasType( int, m_nBgTextureId4, "Texture4", "vgui/hud/800corner4", "textureid" );

	void				AddMouseSample( float t, int x );

	// returns velocity in units of ifm time per real time
	float				ComputeThrowVelocity();

	void				FinishThrow( bool bReleaseCapture = true );
	void				FinishVerticalDrag( bool bReleaseCapture = true );
	void				OnCursorMovedVerticalDrag( int x, int y );
	void				OnCursorMovedThrow( int x, int y );

	CMovieDoc					*m_pDoc;
	CClipEditorBasePage			*m_pBasePage;
	CClipEditorTimelinePage		*m_pTimelinePage;
	CClipTimeline				*m_pTimeline;
	vgui::TextImage				*m_pSequenceName;

	bool						m_bThrowing;
	CUtlVector< ThrowHistory_t >m_History;
	bool						m_bVerticalDrag;
	int							m_nAutoVerticalDrag;
	int							m_nStartMouseY;

	int							m_nStartMouseX;
	DmeTime_t					m_startDocTime;
	float						m_flHistoryWindow;
	float						m_flStartThrowTime;

	vgui::HCursor				m_hCursor;
	vgui::HCursor				m_hThrowCursor;
	vgui::HCursor				m_hSelectAfterCursor;
	vgui::HCursor				m_hMultiSelectAfterCursor;

	bool						m_bSimpleBackground;
	CDmeHandle<CDmeTrackGroup>	m_hTrackGroup;
	CDmeHandle<CDmeClip>		m_hSequenceClip;
	CSequenceInThumb			*m_pSequenceInThumb;
	CSequenceOutThumb			*m_pSequenceOutThumb;
	CEdgeOperation				*m_pSeqClipRoll;

	vgui::HFont					m_SequenceNameFont;

	int							m_nMovieStartX;
	int							m_nMovieEndX;

	int							m_nXGap;
};

#endif // FILMSTRIPPANEL_H
