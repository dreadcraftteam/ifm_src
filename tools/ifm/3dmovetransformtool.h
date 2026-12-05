//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef x3DMOVETRANSFORMTOOL_H
#define x3DMOVETRANSFORMTOOL_H
#ifdef _WIN32
#pragma once
#endif

#include "base3dviewporttool.h"
#include "CameraHelper.h"
#include "ipreviewchangedlistener.h"
#include "viewportarea.h"
#include "animsettimelineoverlaypanel.h"
#include "timeselectionuipanel.h"

class CViewPortArea;
class CToolViewportBase;
class CIFMTransformManipulator;
class CModifyTimeSelectionOperation;
class C3DMoveTransformTool;
class CBaseTimeSelectionOperation;
class CBaseAnimSetControlGroupPanel;
class CBaseAnimSetAttributeSliderPanel;
class CDmeBookmark;

class C3dMoveMouseDragOperationsMgr : public CMouseDragOperationsMgr
{
	typedef CMouseDragOperationsMgr BaseClass;

public:
	C3dMoveMouseDragOperationsMgr( C3DMoveTransformTool *pTool );

	void					SetOp( const CMouseDragOperation *pOp );

	virtual int				FindOperation( vgui::MouseCode mousecode, int modifiers );
private:

	C3DMoveTransformTool		*m_pTool;
	int							m_nForceOp;
};

class C3DMoveTransformTool : public CBase3DViewportTool, public IPreviewChangedListener, public ITimeSelectionOperationPanel
{
	DECLARE_CLASS_SIMPLE( C3DMoveTransformTool, CBase3DViewportTool );

public:

	C3DMoveTransformTool( CViewPortArea *pViewPortArea, bool bFullScreen );
	~C3DMoveTransformTool();

// ITimeSelectionOperationPanel
	virtual vgui::Panel				*GetPanel();
	virtual CDmeTimeSelection		*GetTimeSelection();
	virtual const CDmeTimeSelection	*GetTimeSelection() const;
	virtual CClipEditorTimelinePage	*GetPage();
	virtual void					UpdateTimeSelection();
	virtual DmeTime_t				GetTimeForPixel( int pixel ) const;
	virtual int						GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST ) const;
	// Returns pixels for various special times in the time selection 
	virtual void					GetPixelsForTimes( DmeTime_t curtime, int p[ TS_TIME_COUNT ] );
	virtual TimeSelectionEdge_t		GetEdgeForPixel( int pixel )const;


//
	virtual char const *GetToolName();
	virtual char const *IconFile();

	virtual void OnCursorMoved( int mx, int my );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMousePressed(vgui::MouseCode code);
	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnMouseWheeled(int delta);
	virtual void OnKeyCodeTyped( vgui::KeyCode code );
	virtual void OnKeyCodePressed( vgui::KeyCode code );
	virtual void OnKeyCodeReleased( vgui::KeyCode code );

	virtual vgui::HCursor	GetCursor();

	virtual void Paint();

	virtual void ToolThink();

	virtual void		AlterContextMenu( vgui::Menu *pMenu, bool pathMenu );

	// IPreviewChangedListener
	virtual void		OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason );

	virtual bool		IsKeyOverridden( vgui::KeyCode code, int modifiers );

	virtual void		GetDisplayName( char *buf, size_t bufsize );

	virtual bool		IsBeingManipulated() const;


	virtual	bool		PreviewAllowed() const;

	void				Render3DOverlay();

	bool				IsTransformBeingManipulated() const;
	bool				IsLassoSelecting() const;
	LogPreview_t		*FindNearestControl( int x, int y, float flMaxDist, bool bSnapOnly, bool bSelectHidden, bool bSetHighlight );

	void				SnapCameraToManipulator( bool bMoveCamera );

	CameraHelper< C3DMoveTransformTool > &GetCameraHelper();

protected:

	KEYBINDING_FUNC( ts_curve_1,		KEY_1, 0,											OnCurve1,					"#ts_curve1_help", 0 );
	KEYBINDING_FUNC( ts_curve_2,		KEY_2, 0,											OnCurve2,					"#ts_curve2_help", 0 );
	KEYBINDING_FUNC( ts_curve_3,		KEY_3, 0,											OnCurve3,					"#ts_curve3_help", 0 );
	KEYBINDING_FUNC( ts_curve_4,		KEY_4, 0,											OnCurve4,					"#ts_curve4_help", 0 );
	KEYBINDING_FUNC( lookAtManipulator,	KEY_V, 0,											OnLookAtManipulator,		"#lookAtManipulator_help", 0 );
	KEYBINDING_FUNC( snapCameraToManip,	KEY_V, vgui::MODIFIER_CONTROL | vgui::MODIFIER_ALT, OnSnapCameraToManipulator,	"#snapCameraToManipulator_help", 0 );
	KEYBINDING_FUNC( centerManipulator, KEY_V, vgui::MODIFIER_ALT,							OnCenterPivotInView,		"#centerPivot_help", 0 );


private:

	enum EMode
	{
		MODE_TRANSFORMING = 0,
		MODE_SELECTING,
		MODE_SETTINGPLOTPOINT, // Middle mouse pressed
		MODE_RUNNINGTIMESELECTION,
	};

	enum ERunningTimeSelection
	{
		RTS_NONE = 0,
		RTS_LEFT_FALLOFF_SET,
		RTS_HOLD_STARTED,
		RTS_HOLD_COMPLETED,
		RTS_RIGHT_FALLOFF_SET
	};

	CAnimationSetControl *GetAnimSetController();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void UpdateHighlight();
	void ClearHighlight();
	LogPreview_t *UpdateHighlight( int mx, int my, float *pflMinDist );
	void UpdatePlotPoint();
	LogPreview_t *FindNearestControl( int x, int y, float flMaxDist, float &flMinDist,
									   bool bSelectedOnly, bool bSnapOnly, bool bSelectHidden, bool bSetHighlight );

	// Left mouse click
	ESelectionMode GetSelectionMode() const;

	// Right mouse click
	void SelectPlotPoint();
	void DispatchCurve( int nCurveType );
	void HandleMouseWave();
	void OnStartMouseWaving( WaveOp_t eMode );
	void OnContinueMouseWaving( WaveOp_t eMode );
	void OnFinishMouseWaving( WaveOp_t eMode );
	CMouseDragOperationsMgr&	GetDragMgr();
	void ConvertWaveToOpType( WaveOp_t eMode, CBaseTimeSelectionOperation **ppOp );
	bool ForceDragMode( WaveOp_t eMode );
	bool PointInLasso( int mx, int my );
	void AddLassoPoint( int mx, int my );
	void PaintLasso();
	void SelectLassoedTransforms();
	void HighlightLassoedTransforms();
	bool IsTimeWave( WaveOp_t eMode ) const;
	CDmeBookmark *FindWaveOverBookmark( int dx );

	virtual bool		IsKeyRebound( vgui::KeyCode code, int modifiers );

	// While time running, hitting and release T sets left falloff
	//  next HOLD of t sets HOLD region
	//  stopping time or hitting t again sets right falloff and stops time and centers head in the hold area
	void RunningTimeSelectionThink();



	ERunningTimeSelection	m_RunningTimeSelectionMode;
	DmeTime_t				m_RunningTimeSelectionTimes[ TS_TIME_COUNT ];
	DmeTime_t				m_SavedTimeSelectionTimes[ TS_TIME_COUNT ];
	bool					m_bRunningTimeSelectionKeyPressed;

	CIFMTransformManipulator *m_pManipulator;
	CameraHelper< C3DMoveTransformTool >	m_CameraHelper;

	vgui::TextImage				*m_pLabel;

	EMode						m_Mode;


	IFMTraceResult_t			m_Probe;
	// For dragging out a mouse selection
	bool						m_bLassoSelecting;
	bool						m_bLassoSelectionStarted;
	int							m_nLassoStart[ 2 ];
	CUtlVector< Vector2D >		m_LassoPoints;

	WaveOp_t						m_eWaveMode;
	DmeTime_t						m_tOldDocumentTime;
	int								m_nStartX;
	CDmaElementArray< CDmeBookmark > *m_pWaveBookmarks;
	CDmeFilmClip					 *m_pWaveBookmarksFilmClip;
	// This bool is set when you release the mouse after driving the camera with WASD so that the ASD keys don't mess with the time selection accidently.
	//  Instead, the wave mode is disabled until all wav keys have been released
	bool							m_bWaitingForWaveKeycodeDebounce;

	EPreviewChangeType				m_nPendingUpdateType;

	// Right now we don't have wave "hotkeys" for all of these modes, but maybe we will in the future so they are here now in case we want to use them
	CModifyTimeSelectionOperation	*m_pDragOp[DRAG_OP_RESIZE_COUNT];
	CModifyTimeSelectionOperation	*m_pDragOpSnap[DRAG_OP_RESIZE_COUNT];
	CModifyTimeSelectionOperation	*m_pDragOpMaintainFalloff[DRAG_OP_MAINTAIN_COUNT+1];
	CTimeMoveOperation				*m_pDragOpTimeMove[DRAG_OP_RESIZE_COUNT];
	CTimeMoveOperation				*m_pDragOpMoveSnap[DRAG_OP_RESIZE_COUNT];
	CTimeMoveOperation				*m_pDragOpMaintainMove[DRAG_OP_MAINTAIN_COUNT+1];
	CModifyTimeSelectionOperation	*m_pDragOpMaintainAllFalloff[2];
	CTimeMoveOperation				*m_pDragOpMaintainAllMove[2];

	// Special one which returns a single op which is based on m_eWaveMode rather than the chording/mouse press
	C3dMoveMouseDragOperationsMgr	m_DragMgr;

	// Selection cursors
	vgui::HCursor		m_hSelectAddCursor;
	vgui::HCursor		m_hSelectRemoveCursor;
	vgui::HCursor		m_hSelectToggleCursor;

	// Scheme colors
	Color				m_InfoColor;
	Color				m_SelectedColor;
	Color				m_AddSelectionColor;
	Color				m_RemoveSelectionColor;
	Color				m_SelectPreviewColor;
};

#endif // 3DMOVETRANSFORMTOOL_H
