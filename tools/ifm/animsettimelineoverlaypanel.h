//====== Copyright © 1996-2007, Valve Corporation, All rights reserved. =======
//
// Purpose: A panel which sits over the timelines and edits animation set data 
//
//=============================================================================

#ifndef ANIMSETTIMELINEOVERLAYPANEL_H
#define ANIMSETTIMELINEOVERLAYPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/KeyValues.h"
#include "materialsystem/materialsystemutil.h"
#include "vgui_controls/editablepanel.h"
#include "movieobjects/dmetimeselection.h"
#include "dme_controls/recordingstate.h"
#include "rollstickhelper.h"
#include "ipreviewchangedlistener.h"
#include "dme_controls/BaseAnimationSetEditorController.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CTimeSelectionUIPanel;
class CDmeTransformPath;
class DmeLog_TimeSelection_t;
class CDmeTimeSelection;
class CClipEditorTimelinePage;
class CMovieDoc;
class CDmeLogLayer;


//-----------------------------------------------------------------------------
// This is a rendering related cache
//-----------------------------------------------------------------------------
struct CurveData_t
{
	CurveData_t() : clockwise( false )
	{
	}

	void Reset()
	{
		data.RemoveAll();
		linePoints.RemoveAll();
		clockwise = false;
	}

	CUtlVector< Vector2D >	data;
	CUtlVector< Vector2D >	linePoints;
	bool					clockwise;
};


//-----------------------------------------------------------------------------
// Used when dragging the time selection
//-----------------------------------------------------------------------------
struct TimeSelectionDrag_t
{
	TimeSelectionDrag_t() : 
		m_bDragging( false ),
		m_nDragStartX( -1 ),
		m_DragStartTime( DmeTime_t( 0 ) ),
		m_bWasAttachedMode( false ),
		m_OriginalDocumentTime( DmeTime_t( 0 ) )
	{
		m_SaveFalloffs[ 0 ] = m_SaveFalloffs[ 1 ] = DmeTime_t( 0 );
	}
	bool				m_bDragging;
	int					m_nDragStartX;
	DmeTime_t			m_DragStartTime;
	DmeTime_t			m_SaveFalloffs[2];
	bool				m_bWasAttachedMode;
	DmeTime_t			m_SaveData[TS_TIME_COUNT];
	DmeTime_t			m_OriginalDocumentTime;
};

enum TimeSelectionEdge_t
{
	TIME_SELECTION_EDGE_NONE,
	TIME_SELECTION_EDGE_LEFT,
	TIME_SELECTION_EDGE_RIGHT,
};

class ITimeSelectionOperationPanel
{
public:
	virtual vgui::Panel				*GetPanel() = 0;
	virtual CDmeTimeSelection		*GetTimeSelection() = 0;
	virtual const CDmeTimeSelection	*GetTimeSelection() const = 0;
	virtual CClipEditorTimelinePage	*GetPage() = 0;
	virtual void					UpdateTimeSelection() = 0;
	virtual DmeTime_t				GetTimeForPixel( int pixel ) const = 0;
	virtual int						GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST ) const = 0;
	// Returns pixels for various special times in the time selection 
	virtual void					GetPixelsForTimes( DmeTime_t curtime, int p[ TS_TIME_COUNT ] ) = 0;
	virtual TimeSelectionEdge_t		GetEdgeForPixel( int pixel )const = 0;
};

//-----------------------------------------------------------------------------
// A panel which sits over the timelines and edits animation set data 
//-----------------------------------------------------------------------------
class CAnimSetTimelineOverlayPanel : public vgui::EditablePanel, public IPreviewChangedListener, public IAnimationSetControlSelectionChangedListener, public ITimeSelectionOperationPanel
{
	DECLARE_CLASS_SIMPLE( CAnimSetTimelineOverlayPanel, vgui::EditablePanel );

	// Methods inherited from EditablePanel
public:
	virtual void PaintBackground();
	virtual void Paint();
	virtual void PerformLayout();
	virtual void OnKeyCodeReleased( vgui::KeyCode code );
	virtual void OnMouseWheeled( int delta );
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsKeyOverridden( vgui::KeyCode code, int modifiers );

public:
	// Methods inherited from IPreviewChangedListener
	virtual void OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason );

	// IAnimationSetControlSelectionChangedListener
	virtual void OnControlSelectionChanged();
	virtual void OnRebuildControlHierarchy();

	// Other public methods
public:
	// constructor, destructor
	CAnimSetTimelineOverlayPanel( vgui::Panel *pParent, const char *pPanelName, CClipEditorTimelinePage *pOwner );
	virtual ~CAnimSetTimelineOverlayPanel();

	// ITimeSelectionOperationPanel
	virtual vgui::Panel					*GetPanel();
	virtual CDmeTimeSelection			*GetTimeSelection();
	virtual const CDmeTimeSelection		*GetTimeSelection() const;
	virtual CClipEditorTimelinePage		*GetPage();
	virtual void						UpdateTimeSelection();
	virtual DmeTime_t					GetTimeForPixel( int pixel ) const;
	virtual int							GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST ) const;
	// Returns pixels for various special times in the time selection 
	virtual void						GetPixelsForTimes( DmeTime_t curtime, int p[ TS_TIME_COUNT ] );
	virtual TimeSelectionEdge_t			GetEdgeForPixel( int pixel ) const;

	Panel*				GetHeadParentPanel();

	// Called whenever the head position changes
	
	void				GetAlphaForTickMark( DmeTime_t t, DmeTime_t curtime, byte& alpha );

	float				GetPixelsPerSecond() const;

	bool				ShouldDrawSampleDots() const;

	bool				ShouldDeleteAddSamples() const;

	void				OnTimeChanged();
	void				OnDataChanged( KeyValues *pParams ); 

	void				SetCurveDisplayBounds( int x, int y, int w, int h );

	CMovieDoc			*GetDocument();

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	void				StartTimeMoveOperation();

	void				UpdateModificationTimeSelection();

private:
	enum
	{
		LEFT_TOP = 0,
		LEFT_BOTTOM,
		RIGHT_TOP,
		RIGHT_BOTTOM
	};

	struct PreviewHelper_t
	{
		PreviewHelper_t() : m_bValid( false ) {}

		bool														m_bValid;
		CDmeHandle< CDmeLog >										m_hAssociatedLog;
		CUtlVector< CDmeHandle< CDmeTypedLogLayer< float > > >		m_hPreviewLayers;
	};

	MESSAGE_FUNC( OnCut, "OnCut" );
	MESSAGE_FUNC( OnCopy, "OnCopy" );
	MESSAGE_FUNC( OnPaste, "OnPaste" );
	MESSAGE_FUNC( OnCenter, "OnCenter" );
	MESSAGE_FUNC( OnEditDelete, "OnEditDelete" );
	MESSAGE_FUNC( OnSnapshot, "OnSnapshot" );
	MESSAGE_FUNC( OnSmooth, "OnSmooth" );
	MESSAGE_FUNC( OnJitter, "OnJitter" );
	MESSAGE_FUNC( OnKBToggleDrawPoints, "OnKBToggleDrawPoints" );
	MESSAGE_FUNC( OnResimplify, "OnResimplify" );
	MESSAGE_FUNC( OnPasteReverse, "OnPasteReverse" );
	MESSAGE_FUNC( OnToggleDeleteAddsSamples, "OnToggleDeleteAddsSamples" );

public:
	KEYBINDING_FUNC( ts_curve_1,		KEY_1, 0,								OnCurve1,			"#ts_curve1_help", 0 );
	KEYBINDING_FUNC( ts_curve_2,		KEY_2, 0,								OnCurve2,			"#ts_curve2_help", 0 );
	KEYBINDING_FUNC( ts_curve_3,		KEY_3, 0,								OnCurve3,			"#ts_curve3_help", 0 );
	KEYBINDING_FUNC( ts_curve_4,		KEY_4, 0,								OnCurve4,			"#ts_curve4_help", 0 );

	void		OnCurve( int curve, bool bForceBilateral );
	KEYBINDING_FUNC( ts_selectall,		KEY_A, vgui::MODIFIER_CONTROL,			OnSelectAll,		"#ts_selectall_help", 0 );
	KEYBINDING_FUNC( ts_invert,			KEY_I, vgui::MODIFIER_CONTROL, OnTimeSelectionInvert, "#ts_invert_help", 0 );

	KEYBINDING_FUNC( presetQuickMenu,	KEY_W, 0,					OnActivatePresetQuickMenu,	"#presetQuickMenu_help", 0 );
	KEYBINDING_FUNC( repeatQuickPreset,	KEY_W, vgui::MODIFIER_ALT,	OnRepeatQuickPreset,		"#repeatQuickPreset_help", 0 );

private:
	KEYBINDING_FUNC( ts_escape,			KEY_ESCAPE, 0,							OnEscape,			"#ts_escape_help", 0 );
	KEYBINDING_FUNC( toggle_playback_head,	KEY_H,		0,						OnToggleAttachedMode,	"#toggle_playback_head", 0 );

	KEYBINDING_FUNC_NODECLARE( ts_delete_keys,	KEY_DELETE, 0,					OnEditDelete,		"#ts_delete_keys_help", 0 );
	KEYBINDING_FUNC_NODECLARE( ts_cut,			KEY_X, vgui::MODIFIER_CONTROL,	OnCut,				"#ts_cut_help", 0 );
	KEYBINDING_FUNC_NODECLARE( ts_copy,			KEY_C, vgui::MODIFIER_CONTROL,	OnCopy,				"#ts_copy_help", 0 );
	KEYBINDING_FUNC_NODECLARE( ts_paste,		KEY_V, vgui::MODIFIER_CONTROL,	OnPaste,			"#ts_paste_help", 0 );
	KEYBINDING_FUNC_NODECLARE( ts_snapshot,		KEY_C, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT,	OnSnapshot,			"#ts_snapshot_help", 0 );
	KEYBINDING_FUNC_NODECLARE( ts_center,		KEY_C, 0,						OnCenter,			"#ts_center_help", 0 );

	KEYBINDING_ADDBINDING( ts_delete_keys, KEY_BACKSPACE, 0 );
	KEYBINDING_ADDBINDING_MULTIPLE( ts_delete_keys, KEY_PAD_DECIMAL, 0, ts_delete_keys2 );

	// Modification layer operations
	KEYBINDING_FUNC( cancelModification, KEY_ESCAPE, 0, OnKBCancelModificationLayer, "#cancelModification_help", 0 );
	KEYBINDING_FUNC( finishModification, KEY_ENTER, 0, OnKBFinishModificationLayer, "#finishModification_help", 0 );
	KEYBINDING_ADDBINDING( finishModification, KEY_D, vgui::MODIFIER_CONTROL );

	// Methods related to time selection
	void DrawTimeSelection();

	// Methods related to drawing log previews
	PreviewHelper_t		*FindHelperForLog( CDmeLog *log );
	void				DrawLogPreview();
	void				DrawLogLayer( const DmeClipStack_t &channelToRoot, DmeTime_t doctime, int x, int y, int w, int h, const Color& lineColor, CDmeTypedLogLayer< float > *pLayer, bool bIsBaseLayer );
	int					GetKeyPixel( CDmeLogLayer *pLayer, int nKey, const DmeClipStack_t &clipStack );
	float				GetValueAtPixel( CDmeTypedLogLayer< float > *pLayer, int nPixel, const DmeClipStack_t &clipStack );

	// Draws a single log preview
	void DrawSingleLogPreview( LogPreview_t &lp, int x, int y, int w, int h );

	void BuildPreviewLayersForType( PreviewHelper_t *helper, CDmeLog *baseLog, int nSourceLayer, int nChannels );

	const CAttributeSlider *GetActiveAttributeSlider() const;

	bool IsTimeSelectionModeEnabled() const;

private:
	CClipEditorTimelinePage	*m_pOwner;
	CMovieDoc				*m_pDoc;

	CTimeSelectionUIPanel	*m_pTimeSelection; // top and bottom, left and right
	CurveData_t				m_CurveData[ 4 ]; // top, bottom left side and top, bottom right side
	int						m_nWindowPos[ 2 ];
	TimeSelectionDrag_t		m_TimeSelectionDrag;
	CMaterialReference		m_pWhite;

	// Curve preview colors
	Color					m_CurveColor[2];
	Color					m_CurveOtherColor;

	// Rect containing the curve display area
	int						m_nCurveX;
	int						m_nCurveY;
	int						m_nCurveWidth;
	int						m_nCurveHeight;

	CUtlVector< PreviewHelper_t > m_PreviewHelper;
	CDmeHandle< CDmeTypedLog< float > > m_hPreviewHelperLog;
	float					m_flForceRebuildRequestTime;

	bool					m_bForceRebuildPreviewHelpers : 1;
	bool					m_bDrawSampleDots : 1;
	bool					m_bDeleteAddsSamples : 1;
};


//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------
inline CMovieDoc *CAnimSetTimelineOverlayPanel::GetDocument()
{
	return m_pDoc;
}

inline CClipEditorTimelinePage *CAnimSetTimelineOverlayPanel::GetPage()
{
	return m_pOwner;
}


//-----------------------------------------------------------------------------
// Returns the current time selection
//-----------------------------------------------------------------------------
inline CDmeTimeSelection *CAnimSetTimelineOverlayPanel::GetTimeSelection()
{
	return m_pDoc ? m_pDoc->GetSettingsElement< CDmeTimeSelection >( "timeSelection" ) : NULL;
}

inline const CDmeTimeSelection *CAnimSetTimelineOverlayPanel::GetTimeSelection() const
{
	return m_pDoc ? m_pDoc->GetSettingsElement< CDmeTimeSelection >( "timeSelection" ) : NULL;
}


inline bool CAnimSetTimelineOverlayPanel::IsTimeSelectionModeEnabled() const
{
	const CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	return pTimeSelection && pTimeSelection->IsEnabled();
}


#endif // ANIMSETTIMELINEOVERLAY_H
