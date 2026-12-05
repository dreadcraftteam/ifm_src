//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: Renders the time selection (over the timeline panels)
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef TIMESELECTIONUIPANEL_H
#define TIMESELECTIONUIPANEL_H

#ifdef _WIN32
#pragma once
#endif


#include "mousedragoperation.h"
#include "tier1/timeutils.h"
#include "timeselectionops.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CModifyTimeSelectionOperation;
class CTimeMoveOperation;
class CTimeSelectionOperation;
class CAnimSetTimelineOverlayPanel;
class CTSDragPanel;
class CDmeTimeSelection;

namespace vgui
{
	class Menu;
}

enum DragOp_t
{
	DRAG_OP_RESIZE_PRE_FALLOFF_LEFTEDGE = 0,
	DRAG_OP_RESIZE_MIDDLE_AND_PRE_FALLOFF,
	DRAG_OP_RESIZE_MIDDLE_AND_POST_FALLOFF,
	DRAG_OP_RESIZE_POST_FALLOFF_RIGHTEDGE,
	DRAG_OP_RESIZE_COUNT,

	DRAG_OP_MAINTAIN_PRE_FALLOFF = 0,
	DRAG_OP_MAINTAIN_MIDDLE,
	DRAG_OP_MAINTAIN_POST_FALLOFF,
	DRAG_OP_MAINTAIN_COUNT,
};


struct DragParams_t
{
	DragParams_t() :
		m_nModeStartX( 0 ),
		m_PreviewTime( 0.0f ),
		m_flTimeScale( 1.0f ),
		m_flRevealAmount( 0.0f )
	{
	}
	int					m_nModeStartX;
	DmeTime_t			m_PreviewTime;
	float				m_flTimeScale;
	float				m_flRevealAmount;
};



enum WaveOp_t
{
	WAVE_OP_NONE = 0,
	WAVE_OP_PREVIEW,
	WAVE_OP_PREVIEW_BOOKMARKS,
	WAVE_OP_SCRUB_TIME,
	WAVE_OP_SCRUB_BOOKMARKS,
	WAVE_OP_MODIFY_FALLOFF_IN,
	WAVE_OP_MODIFY_FALLOFF_OUT,
	WAVE_OP_MODIFY_HOLD_IN,
	WAVE_OP_MODIFY_HOLD_OUT,
	WAVE_OP_MODIFY_PEAK_MOVE,
	WAVE_OP_RETIME_FALLOFF_IN,
	WAVE_OP_RETIME_FALLOFF_OUT,
	WAVE_OP_RETIME_HOLD_IN,
	WAVE_OP_RETIME_HOLD_OUT,
	WAVE_OP_RETIME_PEAK_MOVE,
	WAVE_OP_COUNT,
};

struct WaveOpInfo_t
{
	WaveOp_t			m_WaveOperationType;
	char				*m_pOperationName;
	TimeOpType_t		m_TimeOperationType;
	TimeOpClass_t		m_TimeOperationClass;
	vgui::KeyCode		m_KeyCode;
	bool				m_bAltRequired;
};

#define WAVEOPEXPAND( x )  x, #x


//-----------------------------------------------------------------------------
// Helper class for managing a table of mouse wave time selection operations.
//-----------------------------------------------------------------------------
class CTimeSelectionWaveOpTable
{

public:

	// Get the name for the specified wave mode.	
	static char const *GetWaveOperationName( WaveOp_t mode );
	
	// Determine if any of the wave keys are currently pressed
	static bool IsWaveKeyDown();

	// Get the wave operation type for the current key combination
	static WaveOp_t GetWaveOperationForKeys();

};



//-----------------------------------------------------------------------------
// Renders the time selection (over the timeline panels)
//-----------------------------------------------------------------------------
class CTimeSelectionUIPanel : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CTimeSelectionUIPanel, CMouseDraggablePanel );

	// Methods inherited from Panel
public:
	virtual void	HandleMouseWheel( int delta );
	virtual void	OnMouseDoublePressed( vgui::MouseCode code );
	virtual void	OnMousePressed( vgui::MouseCode code );
	virtual void	OnMouseReleased( vgui::MouseCode code );
	virtual void	OnCursorMoved( int x, int y );
	virtual void	OnThink();
	virtual void	PerformLayout();
	virtual void	RequestFocus( int direction = 0 );

	virtual vgui::HCursor GetCursor();

	// Other public methods
public:

	CTimeSelectionUIPanel( vgui::Panel *parent, const char *name, CAnimSetTimelineOverlayPanel *page );
	virtual ~CTimeSelectionUIPanel();

	bool		IsMouseInBookmarkArea();
	bool		IsMouseOverBookmark();

	int			GetFilter() const;

	void		OnCurve( int curve, bool bForceBilateral );

	void		OpenContextMenu();

	void		StartTimeMoveOperation();

protected:
	CAnimSetTimelineOverlayPanel	*m_pPage;

private:
	MESSAGE_FUNC( OnBackgroundColor, "OnBackgroundColor" );
	MESSAGE_FUNC_PARAMS( OnColorPickerPicked, "ColorPickerPicked", params );
	MESSAGE_FUNC_INT( OnSetFilter, "OnSetFilter", filter );

	virtual void	OnMouseDragStarted();
	virtual void	OnMouseDragFinished();
	virtual void	OnMouseDragContinued();

	bool			ClipboardHasCurveData();
	int				AddMenuItem( vgui::Menu *pContextMenu, const char *pszItemText, KeyValues *pMessage, const char *pszKeybindingName );
	// Helper to set bounds, and if panel would be fully invisible, to hide it instead
	void			PositionOperationPanel( Panel *pOpPanel, int x, int y, int w, int h );

	static const char *NameForFilter( int filter );

private:
	

	struct DraggerLayout_t
	{
		int m_nPixel[DRAG_OP_RESIZE_COUNT];
		int m_nSplitterMin[DRAG_OP_RESIZE_COUNT];
		int m_nSplitterMax[DRAG_OP_RESIZE_COUNT];
		bool m_bVisible[DRAG_OP_RESIZE_COUNT];
		int m_nMaintainMin[DRAG_OP_MAINTAIN_COUNT];
		int m_nMaintainMax[DRAG_OP_MAINTAIN_COUNT];
		bool m_bMaintainVisible[DRAG_OP_MAINTAIN_COUNT];
	};

	// Compute the initial layout for the dragger panels
	void ComputeDraggerLayout( DraggerLayout_t *pLayout );

	// Fixes up control layout based on visibility
	void FixupControlLayout( CDmeTimeSelection *pTimeSelection, DraggerLayout_t *pLayout, int nMinHandleSize );

	// Pushes a splitter to the left/right
	void PushSplitterLeft( DraggerLayout_t *pLayout, int nSplitter, int nClamp, int nMinHandleSize );
	void PushSplitterRight( DraggerLayout_t *pLayout, int nSplitter, int nClamp, int nMinHandleSize );

	// Pushes a splitter to the left or right depending..
	void PushSplitter( DraggerLayout_t *pLayout, int nSplitter, int nMinHandleSize, int *pFreeSpace );

	// Preview mode
	void ActivateDragOps( bool bEnable );
	DmeTime_t GetSnapTime( DmeTime_t dragTime );

	// Handle the processing of mouse waving input
	void HandleMouseWave();

	// Later!!! CDmeHandle< CDmeTimeSelection > m_hTimeSelection;

	CModifyTimeSelectionOperation	*m_pDragOp[DRAG_OP_RESIZE_COUNT];
	CModifyTimeSelectionOperation	*m_pDragOpSnap[DRAG_OP_RESIZE_COUNT];
	CModifyTimeSelectionOperation	*m_pDragOpMaintainFalloff[DRAG_OP_MAINTAIN_COUNT+1];
	CTimeMoveOperation				*m_pDragOpTimeMove[DRAG_OP_RESIZE_COUNT];
	CTimeMoveOperation				*m_pDragOpMoveSnap[DRAG_OP_RESIZE_COUNT];
	CTimeMoveOperation				*m_pDragOpMaintainMove[DRAG_OP_MAINTAIN_COUNT+1];
	CModifyTimeSelectionOperation	*m_pDragOpMaintainAllFalloff[2];
	CTimeMoveOperation				*m_pDragOpMaintainAllMove[2];
	CTimeSelectionOperation			*m_pDragOpNewTimeSelection;

	CBaseTimeSelectionOperation		*m_pWaveOperations[WAVE_OP_COUNT];
	int								m_WaveOpIndices[WAVE_OP_COUNT];

	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;
	int					m_nFilter;
	WaveOp_t			m_nCurrentWaveOp;
	DragParams_t		m_Drag;
	CTSDragPanel		*m_pResizeDragOpPanel[DRAG_OP_RESIZE_COUNT];
	CTSDragPanel		*m_pMaintainDragOpPanel[DRAG_OP_MAINTAIN_COUNT+1];
	CTSDragPanel		*m_pMaintainAllDragOpPanel[2];
	vgui::HCursor		m_hRegionCursor;
	vgui::HCursor		m_hDoubleLineCursor;
	bool				m_bInPreviewMode : 1;

};

#endif // TIMESELECTIONUIPANEL_H