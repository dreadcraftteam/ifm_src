//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Declaration of CGraphEditorPanel, a vgui panel which provides an interface
// to the graph editor.
//
//=============================================================================

#ifndef GRAPHEDITORPANEL_H
#define GRAPHEDITORPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "grapheditortoolbar.h"
#include "ipreviewchangedlistener.h"
#include "sfmobjects/grapheditor.h"
#include "sfmobjects/grapheditorview.h"
#include "vgui_controls/editablepanel.h"
#include "sfmobjects/loggraph.h"
#include "dme_controls/BaseAnimationSetEditorController.h"

// Forward declarations
struct LogPreview_t;
class CDmeGraphEditorState;
class CClipEditorTimelinePage;
class CMovieDoc;


//-----------------------------------------------------------------------------
// The CGraphEditorPanel class is an vgui panel which is designed to be a child
// of the CClipEditorTimelinePanel and provide editing of log data through a 
// curve manipulation interface.
//-----------------------------------------------------------------------------
class CGraphEditorPanel : public vgui::EditablePanel, public IAnimationSetControlSelectionChangedListener, public IOverrideParentChangedListener
{
	DECLARE_CLASS_SIMPLE( CGraphEditorPanel, vgui::EditablePanel );

	enum ButtonGroup_t
	{
		BUTTON_GROUP_NONE = -1,
		BUTTON_GROUP_MODE = 0,
		BUTTON_GROUP_TANGENTS,
	};

	enum ButtonIdentifer_t
	{
		BUTTON_MODE_SELECT,
		BUTTON_MODE_MOVE,
		BUTTON_MODE_SCALE,
		BUTTON_MODE_ZOOM,
		BUTTON_MODE_PAN,
		BUTTON_OFFSET_TOGGLE,

		BUTTON_TANGENTS_LINEAR,
		BUTTON_TANGENTS_FLAT,
		BUTTON_TANGENTS_SPLINE,
		BUTTON_TANGENTS_UNIFIED,
		BUTTON_TANGENTS_ISOMETRIC,
		BUTTON_TANGENTS_STEP,
		BUTTON_TANGENTS_WEIGHTED,
		BUTTON_TANGENTS_UNWEIGHTED,
	};

public:

	// Constructor
	CGraphEditorPanel( vgui::Panel *pParent, const char *pPanelName, CClipEditorTimelinePage *pOwner );

	// Destructor
	~CGraphEditorPanel();

	// Apply the settings from the specified scheme to the panel.
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// Update the layout of the window based on the current position and size
	virtual void PerformLayout();

	// Draw the background for the panel
	virtual void PaintBackground();

	// Draw the currently active curves
	virtual void Paint();

	// Get the cursor to display for the panel
	virtual vgui::HCursor GetCursor();

	// Set the visibility state of the graph editor panel
	virtual void SetVisible( bool bVisible );

	// Perform per-frame updates
	virtual void OnThink();

	// Handle mouse button press events
	virtual void OnMousePressed( vgui::MouseCode button );

	// Handle mouse button release events
	virtual void OnMouseReleased( vgui::MouseCode button );

	// Handle mouse button double click events
	virtual void OnMouseDoublePressed( vgui::MouseCode button );

	// Handle the loss of the mouse capture
	virtual void OnMouseCaptureLost();

	// Handle mouse wheel movement events
	virtual void OnMouseWheeled( int delta );

	// Handle cursor movement events
	virtual void OnCursorMoved( int x, int y );

	// Determine if preview is allowed in the current state
	bool AllowPreview();

	// Adjust the range and scale of the graph so that the currently selected keys fill the graph area.
	void ZoomToSelection( CDmeClip *pShot );

	// Update the list of currently visible logs
	virtual void OnControlSelectionChanged();

	// Update any active curves which belong to the specified dag
	virtual void OnOverrideParentChanged( CDmeDag *pChildDag );

	// Set the area in which the graph may be drawn
	void SetGraphDisplayArea( int x, int y, int width, int height );

	// Clear the key selection including tangents
	void ClearKeySelection();

	// Delete the currently selected keys
	void DeleteSelectedKeys();

	// Add the specified bookmark to all active curves
	void AddBookmark( CDmeBookmark *pBookmark );

	// Remove the specified bookmark from all active curves
	void RemoveBookmark( CDmeBookmark *pBookmark );

	// Update the time of the bookmark, making sure the associated curve times match.
	void UpdateBookmarkTime( const CDmeBookmark *pBookmark, DmeTime_t oldTime );

	// Perform operations required after moving bookmark
	void FinishMovingBookmarks(); 

	// Get the bookmark set in use by the graph editor panel, this composite of all the bookmarks on the active curves.
	CDmaElementArray< CDmeBookmark > *GetBookmarkSet();

	// Set the head time to the new time respecting the current frame snapping mode
	static void SetHeadTime( DmeTime_t newTime, void *pTimelinePage );

	// Move the position the head is located at, but do not modify the head time
	static void MoveHeadLocation( int nDelta, void *pTimelinePage );

	// Scale the time about the current head position
	static void ScaleTimeAboutHead( float flScaleFactor, void *pTimelinePage );

	// Set the current time selection
	static void SetTimeSelection( DmeTime_t times[ TS_TIME_COUNT ], void *pTimelinePage );

	// Process a toolbar button press event
	static void OnToolbarButtonPress( int nButtonId, bool bDown, void *pData );	
	
	// Add graph editor specific menu items to the time line page's context menu
	void ExtendPageContextMenu( vgui::DHANDLE< vgui::Menu > hMenu );

	// Get the graph editor used by the panel
	CGraphEditor &GetGraphEditor() { return m_GraphEditor; };

private:

	// Update the currently selected shot on which the graph editor is operating.
	// Update the clip stack for the current shot defining the local time in which the graph editor is operating.
	void UpdateCurrentShot();

	// Set the time range of the graph
	void UpdateGraphTimeRange();

	// Determine if the cursor is currently within the graph display area
	bool IsCursorInGraphArea() const;

	// Update the current selection mode based on the key state
	void UpdateSelectionMode( bool bAltDown, bool bCtrlDown );

	// Get the button id of the button associated with the specified graph operation type
	int GetButtonForOperationType( GraphOperationType_t operationType ) const;

	// Toggle the offset mode
	void ToggleOffsetMode();

	// Set the current primary operation type
	void SetPrimaryOperation( GraphOperationType_t operationType );

	// Start the operation associated with the specified button if there is not an active operation
	bool StartOperation( vgui::MouseCode button );

	// Update the current operation
	bool UpdateOperation( bool bFinal );

	// Finish the current operation
	void FinishOperation();

	// Modify the currently selected tangents according to the specified operation
	void ModifyTangents( TangentOperation_t operationType, bool bUpdateLog = true );

	MESSAGE_FUNC( OnCut, "OnCut" );
	MESSAGE_FUNC( OnCopy, "OnCopy" );
	MESSAGE_FUNC( OnPaste, "OnPaste" );
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	MESSAGE_FUNC( OnToggleToolbar, "GraphEditorToggleToolbar" );
	MESSAGE_FUNC( OnToggleEditPreview, "GraphEditorToggleEditPreview" );
	MESSAGE_FUNC( OnTogglePasteConnect, "GraphEditorTogglePasteConnect" );
	MESSAGE_FUNC_PARAMS( OnSetPasteMode, "GraphEditorSetPasteMode", params );
	MESSAGE_FUNC_PARAMS( OnSetKeyStepped, "GraphEditorSetKeyStepped", params );


	// Graph editor specific key bindings
	KEYBINDING_FUNC( modeSelect,			KEY_Q, 				0, OnKBModeSelect,			"#graphEditor_ModeSelect_help",			0 );
	KEYBINDING_FUNC( modeDrag,				KEY_W, 				0, OnKBModeDrag,			"#graphEditor_ModeDrag_help",			0 );
	KEYBINDING_FUNC( modePan,				KEY_E, 				0, OnKBModePan,				"#graphEditor_ModePan_help",			0 );
	KEYBINDING_FUNC( modeScale,				KEY_R, 				0, OnKBModeScale,			"#graphEditor_ModeScale_help",			0 );
	KEYBINDING_FUNC( modeZoom,				KEY_T, 				0, OnKBModeZoom,			"#graphEditor_ModeZoom_help",			0 );

	KEYBINDING_FUNC( linearTangents,		KEY_1,				0, OnKBTangentsLinear,		"#graphEditor_TangentsLinear_help",		0 );
	KEYBINDING_FUNC( flatTangents,			KEY_2, 				0, OnKBTangentsFlat,		"#graphEditor_TangentsFlat_help",		0 );
	KEYBINDING_FUNC( splineTangents,		KEY_3,				0, OnKBTangentsSpline,		"#graphEditor_TangentsSpline_help",		0 );
	KEYBINDING_FUNC( stepTangents,			KEY_4,				0, OnKBTangentsStep,		"#graphEditor_TangentsStep_help",		0 );
	KEYBINDING_FUNC( unifiedTangents,		KEY_5,				0, OnKBTangentsUnified,		"#graphEditor_TangentsUnified_help",	0 );
	KEYBINDING_FUNC( isoTangents,			KEY_6,				0, OnKBTangentsIso,			"#graphEditor_TangentsIso_help",		0 );
	KEYBINDING_FUNC( weightedTangents,		KEY_7,				0, OnKBTangentsWeighted,    "#graphEditor_TangentsWeighed_help",	0 );
	KEYBINDING_FUNC( unweightedTangents,	KEY_8,				0, OnKBTangentsUnweighted,	"#graphEditor_TangentsUnweighted_help", 0 );

	KEYBINDING_FUNC( linearTangentsFree,	KEY_1, vgui::MODIFIER_CONTROL, OnKBTangentsLinearFree,	"#graphEditor_TangentsLinear_help",		0 );
	KEYBINDING_FUNC( flatTangentsFree,		KEY_2, vgui::MODIFIER_CONTROL, OnKBTangentsFlatFree,	"#graphEditor_TangentsFlat_help",		0 );
	KEYBINDING_FUNC( splineTangentsFree,	KEY_3, vgui::MODIFIER_CONTROL, OnKBTangentsSplineFree,	"#graphEditor_TangentsSpline_help",		0 );
	KEYBINDING_FUNC( stepTangentsFree,		KEY_4, vgui::MODIFIER_CONTROL, OnKBTangentsStepFree,	"#graphEditor_TangentsStep_help",		0 );
	KEYBINDING_FUNC( unifiedTangentsFree,	KEY_5, vgui::MODIFIER_CONTROL, OnKBTangentsUnifiedFree,	"#graphEditor_TangentsUnified_help",	0 );
	KEYBINDING_FUNC( isoTangentsFree,		KEY_6, vgui::MODIFIER_CONTROL, OnKBTangentsIsoFree,		"#graphEditor_TangentsIso_help",		0 );


	KEYBINDING_FUNC( frameSelection,		KEY_F, 				0, OnKBFrameSelection,		"#graphEditor_FrameSelection_help",		0 );
	KEYBINDING_FUNC( deleteKeys,			KEY_DELETE,			0, OnKBDeleteKeys,			"#graphEditor_DeleteKeys_help",			0 );
	KEYBINDING_ADDBINDING( deleteKeys,		KEY_PAD_DECIMAL,	0 );

	// Timeline key bindings, these are duplicated in the graph editor because when the graph editor is active key bindings for the 
	// timeline are skipped as most of them should be ignored, so only following key bindings will still be active in the graph editor.
	KEYBINDING_FUNC( bookmarkHead,			KEY_M, 0, OnKBAddBookmarkAtHead, "#add_bookmark_at_head_help",	0 );

	CClipEditorTimelinePage		*m_pOwner;					// Pointer to the timeline page to which the graph editor belongs
	CMovieDoc					*m_pDoc;					// Pointer to the current movie document
	CDmeFilmClip				*m_pCurrentShot;			// The current shot 
	CGraphEditorToolbar			*m_pToolbar;				// Pointer to the toolbar
	CGraphEditor				m_GraphEditor;				// Graph editor instance used to manipulate the logs using curves
	CGraphEditorView			m_GraphEditorView;			// Interface to the graph editor which manges manipulation and display of the graph

	DmeTime_t					m_MinTime;					// Minimum time currently being displayed by the timeline 
	DmeTime_t					m_MaxTime;					// Maximum time currently being displayed by the timeline
	DmeClipStack_t				m_clipstack;				// Clip stack from global time to the local time of the graph

	GraphOperationType_t		m_PrimaryOperationType;		// Type of operation to be started when the primary mouse button is pressed
	SelectionMode_t				m_SelectionMode;			// Current selection mode based on key state
	vgui::MouseCode				m_OperationButton;			// Button used to start the current operation
	bool						m_bOpRequiresAlt;			// Flag indicating if the current operation requires the alt key to be pressed
	bool						m_bOpRequiresCtrl;			// Flag indicating if the current operation requires the control key to be pressed
	bool						m_bOpRequiresShift;			// Flag indicating if the current operation requires the shift key to be pressed
	bool						m_bShiftDown;				// Shift key state for either left or right key being down
	bool						m_bPreviewKeyPressed;		// Flag indicating if the preview key has been pressed at a valid time
	bool						m_bAllowPreview;			// Flag indicating that previewing should be allowed
	bool						m_bShowToolbar;				// Flag indicating if the toolbar is visible
	bool						m_bEditPreview;				// Flag indicating if the preview is to be set to to the time of the key being edited
	bool						m_bPasteConnect;			// Flag indicating if the paste operation will offset the key values to match the value at the head
	CGraphEditor::PasteMode_t	m_PasteMode;				// Mode specifying how the paste operation will handle existing keys that overlap with the keys to be pasted
	int							m_nPreviewPosX;				// Position of the cursor on x when the preview key was pressed 

	vgui::HCursor				m_hZoomCursor;				// Cursor to be displayed while zooming
	vgui::HCursor				m_hZoomHorizontalCursor;	// Cursor to be displayed while zooming only horizontally
	vgui::HCursor				m_hZoomVerticalCursor;		// Cursor to be displayed while zooming only vertically
	vgui::HCursor				m_hSelectAddCursor;			// Cursor to be displayed while adding to the selection
	vgui::HCursor				m_hSelectRemoveCursor;		// Cursor to be displayed while removing from the selection
	vgui::HCursor				m_hSelectToggleCursor;		// Cursor to be displayed while toggling the selection
	vgui::HCursor				m_hPanCursor;				// Cursor to be displayed while panning the graph
	vgui::HCursor				m_hPanHorizontalCursor;		// Cursor to be displayed while panning the graph horizontally
	vgui::HCursor				m_hPanVerticalCursor;		// Cursor to be displayed while panning the graph vertically
	vgui::HCursor				m_hScaleCursor;				// Cursor to be displayed while panning the graph
	vgui::HCursor				m_hScaleHorizontalCursor;	// Cursor to be displayed while panning the graph horizontally
	vgui::HCursor				m_hScaleVerticalCursor;		// Cursor to be displayed while panning the graph vertically
	
	CUtlVector< SelectionInfo_t > m_StoredSelection;		// Selection saved before single selecting a curve that may be restored by double clicking off of the active curve


};


#endif // GRAPHEDITORPANEL_H
