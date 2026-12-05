//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef BXCLIPEDITORSTORYBOARDPAGE_H
#define BXCLIPEDITORSTORYBOARDPAGE_H
#ifdef _WIN32
#pragma once
#endif

class CStoryBoardClipImagePanel;
class CDmeClip;

#include "ClipEditorBasePage.h"
#include "FilmStripPanel.h"

struct StoryBoardClipDescription_t
{
	char m_szShortName[64];
	char m_szFileName[128];
	CDmeClip *m_pClip;
};

class CClipEditorStoryboardPage : public CClipEditorBasePage
{
	DECLARE_CLASS_SIMPLE( CClipEditorStoryboardPage, CClipEditorBasePage );

public:

	CClipEditorStoryboardPage( vgui::Panel *parent, const char *panelName );

	virtual void		PerformLayout();
	void				AddClipToList( const StoryBoardClipDescription_t& clip );

	MESSAGE_FUNC_PARAMS( OnDataChanged, "DataChanged", params );
	MESSAGE_FUNC( OnSelectedClipChanged, "SelectedClipChanged" );
	MESSAGE_FUNC_PARAMS( OnOpenContextMenu, "OpenContextMenu", params );

	void				UpdateClip( CDmeClip *clip, bool forceLayout = true );

	void GetSelectedPanels( CStoryBoardClipImagePanel *skip, CUtlVector< Panel * >& list );
	virtual DmeTime_t	GetTimeForPixel( int pixel ) const;
	virtual int			GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST ) const;
	virtual void		SetPixelForTime( int pixel, DmeTime_t t );
	virtual void		OnNewClip();

private:
 	struct ClipPanel_t
	{
		ClipPanel_t()
			: m_pPanel( 0 )
		{
			m_rcDesiredPos.x = m_rcDesiredPos.y = m_rcDesiredPos.width = m_rcDesiredPos.height = 0;
		}

		CStoryBoardClipImagePanel *m_pPanel;
		Rect_t				m_rcDesiredPos;
	};

	struct OldClipPanel_t
	{
		CDmeHandle< CDmeClip >		m_hClip;
		Rect_t						m_rcBounds;
	};

	virtual void		GetDropCaretTopBottom( int& top, int& bottom );

	virtual void		OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool		IsDroppable( CUtlVector< KeyValues * >& msglist );

	// Mouse is now over a droppable panel
	virtual void		OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels );

	ClipPanel_t *GetClipPanel( int index );
	const ClipPanel_t *GetClipPanel( int index ) const;

// Steps:
// 1.  When layout gets changed, before destroying the m_ClipPanelList, for each panel:
// remember which clip it was using and the old x, y, w, h -- LatchPrevClips() -- calls m_PrevClips.RemoveAll
// 2.  Instead of calling SetBounds(or SetPos/SetSize) on current panel, call SetDesiredPosition which fills in m_DesiredPos
// 3.  Initiate an OnTick handler which:
//    a.  For each panel not in the old list, fade in alpha to desired global level over animation time
//    b.  For each panel existing in old list, animate x, y, w, h over animation time.  If values are at desired pos, then remove from OldClipPanels list
// 4.  When m_PrevClips is empty, disable the OnTick handler
	void							LatchPrevClips();
	void							StartAnimation();

	void							InterpolateRect( float frac, const Rect_t &src, const Rect_t &dst, Rect_t& out );
	virtual void					OnTick();
	void							AnimatePanels();

	OldClipPanel_t					*FindPrevInfo( CDmeClip *clip );

	bool							CheckForClipChanges();
	void							UpdateClips();

	float							m_flAnimStartTime;
	bool							m_bSuppressLatchPrevious;
	CUtlVector< OldClipPanel_t >	m_PrevClips;

	int					m_nBorder;
	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;
	CUtlVector< ClipPanel_t > m_ClipPanelList;
	CFilmStripPanel		*m_pFilmStrip;
};

#endif // BXCLIPEDITORSTORYBOARDPAGE_H
