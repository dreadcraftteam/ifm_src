//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//===========================================================================//

#ifndef TRACKGROUPSPLITTER_H
#define TRACKGROUPSPLITTER_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include "vgui/keycode.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CTrackGroupSplitterHandle;
class CTrackGroupBar;
class CClipTimeline;
class CDmeTrackGroup;
class CDmeTrack;
class CDmeClip;

namespace vgui
{
	class IScheme;
}


//-----------------------------------------------------------------------------
// Purpose: Thin line used to divide sections, can be moved dragged!
//-----------------------------------------------------------------------------
class CTrackGroupSplitter : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CTrackGroupSplitter, vgui::EditablePanel );

public:
	// nCount is the number of splitters to create.
	CTrackGroupSplitter( vgui::Panel *parent, vgui::Panel *pMessageParent, const char *name );
	~CTrackGroupSplitter();

	// Adds a new child
	void AddTimeline( CClipTimeline *pClipTimeLine );
	void RemoveTimeline( CClipTimeline *pClipTimeline );
	void RemoveAllTimelines();

	// Evenly respace all splitters
	void SetToDefaultLayout( );

	// Inherited from Panel
	virtual void PerformLayout();
	virtual void PaintBorder();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );
	virtual void OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels );
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );

	// Sets the splitter color
	void SetSplitterColor( Color c );

	// Enables borders on the splitters
	void EnableBorders( bool bEnable );

	// Ensures timelines are in the right order
	void SortTimelines();

	// Toggles expansion of a single trackgroup
	void ToggleExpandTrackGroup();

	// Is a particular trackgroup expanded?
	bool IsTrackGroupExpanded();

	// Returns the track, track group under the cursor
	CClipTimeline *GetClipTimelineUnderCursor();
	CDmeTrackGroup *GetTrackGroupUnderCursor();
	CDmeTrack *GetTrackUnderCursor();
	CDmeClip *GetClipUnderCursor();

	int ComputeRequiredSize( int nViewPortPixels );

	const Color &GetSplitterColor() const;

	bool IsPreviewingDrag() const;

protected:

	virtual void PaintBackground();
	virtual void OnMousePressed(vgui::MouseCode code);
	virtual void OnMouseWheeled( int delta );

private:
	struct SplitterInfo_t
	{
		CTrackGroupBar *m_pBar;	// This panel is to the left or above the handle
		CClipTimeline *m_pClipTimeline;
		CTrackGroupSplitterHandle *m_pHandle;
		int m_nPreviewPos;
	};

	// Determines the splitter under the track group
	int GetSplitterUnderCursor();

	// Called to perform layout	in expanded mode
	void PerformLayoutExpandedMode( );

	void ActivatePreview( bool bPreview );
	void MinimizeAll( bool bMinimize );
	CDmeTrackGroup* GetTrackGroup( int nChildIndex );
	void SetSplitterPosition( int nIndex, int nPos );
	int GetPreviewHeight( int i );
	void InsertTrackGroupBefore( CDmeTrackGroup *pTrackGroup, CDmeTrackGroup *pBefore );

	// Computes the track group index for a trackgroup
	int ComputeTrackGroupIndex( CDmeTrackGroup *pTrackGroup );

	// Is the mouse over an empty area?
	bool IsMouseOverEmptyArea();
	// Returns the location of the start of the empty area
	int GetEmptyAreaStart();
	
	void OpenEmptyTrackContextMenu();
	
	vgui::Panel *m_pMessageParent;
	int m_nExpandedTrackGroup;
	float m_flExpandedTrackGroupSavedScale;
	bool m_bPreviewingDrag;
	CUtlVector< SplitterInfo_t > m_Splitters;
	Color m_SplitterColor;
	int m_nVerticalPixels;

	friend class CTrackGroupSplitterHandle;
	friend class CTrackGroupBar;
};



#endif // TRACKGROUPSPLITTER_H
