//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef VIEWPORTAREA_H
#define VIEWPORTAREA_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "tier1/UtlVector.h"
#include "ipreviewchangedlistener.h"
#include "datamodel/dmehandle.h"
#include "dmetransformpath.h"
#include "dme_controls/BaseAnimationSetEditor.h"

class KeyValues;
class CBase3DViewportTool;
class CDmeClip;
class C3DCameraTool;
class C3DMoveTransformTool;
class CMovieDoc;
class CDmeFilmClip;
class CDmeTransform;
class CDmeChannel;
class CDmeDag;
struct LogPreview_t;
class CDmeTransformPath;
class CDmeTransformControl;
class CDmeRigBaseConstraintOperator;
class CDmePuppet;

enum TransformPathDuration_t
{
	TPD_TIME_SELECTION,
	TPD_SHOT_TIMEFRAME,
};

//-----------------------------------------------------------------------------
//
// the actual renderable area
//
//-----------------------------------------------------------------------------
class CViewPortArea : public vgui::EditablePanel, public IPreviewChangedListener, public IAnimationSetControlSelectionChangedListener
{
	DECLARE_CLASS_SIMPLE( CViewPortArea, vgui::EditablePanel );

public:
	enum
	{
		TOOL_CAMERA = 0,
		TOOL_TRANSFORM,

		TOOL_COUNT,
	};

	CViewPortArea( vgui::Panel *parent, const char *panelName, bool bFullScreen );
	virtual ~CViewPortArea();

	virtual void PerformLayout();
	virtual void PaintBackground();
	virtual void GetEngineBounds( int& x, int& y, int& w, int& h );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );

	virtual void OnThink();

	void Render3DOverlay();

	// input messages
//	virtual void OnMouseDoublePressed( vgui::MouseCode code );
//	virtual void OnMousePressed(vgui::MouseCode code);
//	virtual void OnMouseReleased(vgui::MouseCode code);
//	virtual void OnMouseWheeled(int delta);
//	virtual void OnKeyCodeTyped(vgui::KeyCode code);

	CMovieDoc	*GetDocument();

	void OnActivateTool( int index );
	void ActivateToolForRecordingState( RecordingState_t state );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	CUtlVector< CBase3DViewportTool * >& GetTools();

	// IPreviewChangedListener
	virtual void OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason );

	// IAnimationSetControlSelectionChangedListener
	virtual void OnControlSelectionChanged();
	virtual void OnRebuildControlHierarchy();

	const Vector &GetPivotPointWorldSpace() const;
	void	SetPivotPointWorldSpace( const Vector& point );
	bool	IsPivotOffset();

	void		AlterContextMenu( vgui::Menu *pMenu, bool pathMenu );
	void		SetUpdatingCamera( bool bUpdating );
	void		SetSelectingTransforms( bool bSelecting );

	void		SetHidePathsWhenUpdatingCamera( bool bState );
	bool		ShouldHidePathsWhenUpdatingCamera() const;

	// Set to false to use "fps" based resampling
	void		SetUseKeyTimes( bool bState );
	bool		IsUsingKeyTimes() const;

	void		SetPathFramesPerSecond( float flFPS );
	float		GetPathFramesPerSecond() const;

	void		SetPlotPointWorldSpace( CDmElement *pControl, const Vector &vecWorldPos );

	void		GetPlotPointLabel( char *buf, size_t bufsize );

	void		SetOrthoCamera();
	bool		IsOrtho() const;
	void		ClearOrthoCamera();
	CDmeCamera	*GetWorkCamera();

	bool		IsActiveToolBeingManipulated() const;
	bool		IsTransformBeingManipulated() const;
	void		SetPivotToPlotPoint();

	bool		ShowTransformLabels() const;
	void		SetShowTransformLabels( bool bShow );

	bool		ShowTransformLocators() const;
	void		SetShowTransformLocators( bool bShow );

	bool		ShowTransformPath() const;
	void		SetShowTransformPath( bool bShow );

	bool		ShowPathBumpers() const;
	void		SetShowPathBumpers( bool bShow );


	void		SetMouseWaving( bool bWaving );
	bool		IsMouseWaving() const;

	void		SetDoingRunningTimeSelection( bool bSelecting );
	bool		IsDoingRunningTimeSelection() const;

	bool		ShowBookmarks() const;
	void		SetShowBookmarks( bool bShow );

	TransformPathDuration_t GetTransformPathDuration() const;
	void		SetTransformPathDuration( TransformPathDuration_t duration );

	bool		IsPlotPointRelativeToWorkCamera() const;
	void		SetPlotPointRelativeToWorkCamera( bool bRelative );

	bool		IsPlotPointShowingPulse() const;
	void		SetPlotPointShowingPulse( bool bUsePulse );

	CDmePuppet	*FindPuppetUnderCursor(  CUtlVector< CDmeDag *> *pSelectionList = NULL );

	virtual bool		IsHandlingMouseDoublePressed();

	void		UpdatePathPoints();

protected:

	void		UpdatePivotAndPlotPoint();
	void		PaintTransformPath();
	void		CheckForTimeChange();
	void		UpdateControlPivot();
	void		ResetControlPivot();
	void		UpdateWorldSpacePivotFromControl();

	void AddTool( CBase3DViewportTool *tool );
	CBase3DViewportTool *GetActiveTool();
	const CBase3DViewportTool *GetActiveTool() const;

//	virtual vgui::HCursor	GetCursor();

	// Paints the clip text
	void PaintText( const char *pText, const Color &color, bool bBottom = true, int nMaxLines = 1 );
	void PaintClipText( CDmeClip *pClip, DmeTime_t movieTime );

	// Paints the black borders around the engine window
	void PaintEngineBorders( int x, int y, int w, int h );

	// Paints the engine window	itself
	void PaintEngineWindow( int x, int y, int w, int h );

	// Paints the engine window	itself
	void PaintCachedAVI( CDmeFilmClip *pClip, int x, int y, int w, int h );

	void PreviewChangedHelper( EPreviewChangeType eChangeType, char const *pchReason, bool bRebuildHiearchy, bool bSelectionChanged );

	vgui::HFont					m_ClipTextFont;
	int							m_nCachedAVITexture;
	int							m_nEngineOutputTexture;
	CMovieDoc					*m_pDoc;

	CUtlVector< CBase3DViewportTool * >	m_Tools;

	C3DCameraTool				*m_pCameraTool;
	C3DMoveTransformTool		*m_pMoveTxFormTool;

	int							m_nActiveTool;

	CDmeTransformPath			m_PlotPoint;
	Vector						m_vWorldPivot;

	bool						m_bUpdatingCamera : 1;
	bool						m_bSelectingTransforms : 1;
	bool						m_bHidePathsWhenUpdatingCamera : 1;
	bool						m_bUseKeyTimes : 1;
	bool						m_bShowTransformLabels : 1;
	bool						m_bShowTransformLocators : 1;
	bool						m_bShowTransformPath : 1;
	bool						m_bShowPathBumpers : 1;
	bool						m_bShowBookmarks : 1;
	bool						m_bPlotPointRelativeToWorkCamera : 1;
	bool						m_bMouseWaving : 1;
	bool						m_bRunningTimeSelection : 1;
	bool						m_bPlotPointShowingPulse : 1;

	TransformPathDuration_t		m_transformPathDuration;

	float						m_flPathFramesPerSecond;

	int							m_PreviewChangeType;
	DmeTime_t					m_CurrentPreviewTime;
	DmeTime_t					m_SelectedPlotPointTime;
	CDmeHandle< CDmElement >	m_hCurPlotPointControl;
	CDmeHandle< CDmeTransform >	m_hSelectedTransform;
};

#endif // VIEWPORTAREA_H
