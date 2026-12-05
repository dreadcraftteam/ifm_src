//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Declaration of CGraphEditorPanel, a vgui panel which provides an interface
// to the graph editor.
//
//=============================================================================
#include "cbase.h"
#include "grapheditorpanel.h"
#include "MovieMaker.h"
#include "MovieDoc.h"
#include "AnimationSetEditor.h"
#include "ClipEditorTimelinePage.h"
#include "sfm_renderutils.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/dmegrapheditorstate.h"
#include "movieobjects/dmebookmark.h"
#include "vgui/ISurface.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CGraphEditorPanel::CGraphEditorPanel( vgui::Panel *pParent, const char *pPanelName, CClipEditorTimelinePage *pOwner )
: vgui::EditablePanel( pParent, pPanelName )
, m_pOwner( pOwner )
, m_pDoc( NULL )
, m_pCurrentShot( NULL )
, m_pToolbar( NULL )
, m_GraphEditorView( m_GraphEditor )
, m_PrimaryOperationType( GRAPH_OPERATION_NONE )
, m_SelectionMode( SELECT_SET )
, m_OperationButton( BUTTON_CODE_NONE )
, m_bOpRequiresAlt( false )
, m_bOpRequiresCtrl( false )
, m_bOpRequiresShift( false )
, m_bShiftDown( false )
, m_bPreviewKeyPressed( false )
, m_bAllowPreview( false )
, m_bShowToolbar( true )
, m_bEditPreview( false )
, m_bPasteConnect( false )
, m_PasteMode( CGraphEditor::PASTE_OVERWRITE )
, m_nPreviewPosX( 0 )
{
	// Set the callbacks used by the graph editor view to move and scale time. Callbacks are used
	// because the time movement is actually performed by the ClipEditorTimelinePage which the
	// graph editor view does not know about. 
	m_GraphEditorView.SetCallbacks( SetHeadTime, MoveHeadLocation, ScaleTimeAboutHead, SetTimeSelection, m_pOwner );

	// Add the graph editor panel to the list of panels to be notified when the document changes.
	g_pMovieMaker->AddDocumentChangedListener( this );

	// Add the graph editor panel to the animation set editor controller's list of listeners for both 
	// control selection changes and override parent changes. This allows the graph editor to update
	// the set of active curves when the selection in the animation set editor changes and to update 
	// curves in response to the change of an override parent on a dag.
	CAnimationSetControl *pAnimSetController = g_pMovieMaker->GetAnimationSetController();
	if ( pAnimSetController )
	{
		pAnimSetController->AddControlSelectionChangedListener( this );
		pAnimSetController->AddOverrideParentChangedListener( this );
	}

	SetPaintBackgroundEnabled( true );

	// Create the toolbar 
	m_pToolbar = new CGraphEditorToolbar( this, "GraphEditor" );
	if ( m_pToolbar )
	{
		m_pToolbar->SetVisible( true );
		m_pToolbar->SetZPos( 1 );

		m_pToolbar->AddButton( "ModeSelect",		"tools/ifm/icon_grapheditor_select",	BUTTON_MODE_SELECT,			BUTTON_GROUP_MODE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_select" );
		m_pToolbar->AddButton( "ModeMove",			"tools/ifm/icon_grapheditor_move",		BUTTON_MODE_MOVE,			BUTTON_GROUP_MODE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_move" );
		m_pToolbar->AddButton( "ModePan",			"tools/ifm/icon_grapheditor_pan",		BUTTON_MODE_PAN,			BUTTON_GROUP_MODE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_pan" );
		m_pToolbar->AddButton( "ModeScale",			"tools/ifm/icon_grapheditor_scale",		BUTTON_MODE_SCALE,			BUTTON_GROUP_MODE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_scale" );
		m_pToolbar->AddButton( "ModeZoom",			"tools/ifm/icon_grapheditor_zoom",		BUTTON_MODE_ZOOM,			BUTTON_GROUP_MODE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_zoom" );
		m_pToolbar->AddButton( "OffsetToggle",  	"tools/ifm/icon_grapheditor_offset",	BUTTON_OFFSET_TOGGLE,		BUTTON_GROUP_NONE,	0, true, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_offsetToggle" );	

		m_pToolbar->AddButton( "TangentsLinear",	"tools/ifm/icon_grapheditor_linear",		BUTTON_TANGENTS_LINEAR,		BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_linear" );
		m_pToolbar->AddButton( "TangentsFlat",		"tools/ifm/icon_grapheditor_flat",			BUTTON_TANGENTS_FLAT,		BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_flat" );
		m_pToolbar->AddButton( "TangentsSpline",	"tools/ifm/icon_grapheditor_spline",		BUTTON_TANGENTS_SPLINE,		BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_spline" );
		m_pToolbar->AddButton( "TangentsStep",		"tools/ifm/icon_grapheditor_step",			BUTTON_TANGENTS_STEP,		BUTTON_GROUP_NONE,  1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_step" );
		m_pToolbar->AddButton( "TangentsUnified",	"tools/ifm/icon_grapheditor_unified",		BUTTON_TANGENTS_UNIFIED,	BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_unified" );
		m_pToolbar->AddButton( "TangentsIsometric",	"tools/ifm/icon_grapheditor_isometric",		BUTTON_TANGENTS_ISOMETRIC,	BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_isometric" );
		m_pToolbar->AddButton( "TangentsWeighted",	"tools/ifm/icon_grapheditor_weighted",		BUTTON_TANGENTS_WEIGHTED,	BUTTON_GROUP_NONE,	1, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_weighted" );
		m_pToolbar->AddButton( "TangentsUnweighted","tools/ifm/icon_grapheditor_unweighted",	BUTTON_TANGENTS_UNWEIGHTED,	BUTTON_GROUP_NONE,	0, false, OnToolbarButtonPress, this, "#GRAPH_EDITOR_TIP_unweighted" );
	}
	
	m_hZoomCursor			 = vgui::surface()->CreateCursorFromFile( "resource/magnify.cur" );
	m_hZoomHorizontalCursor	 = vgui::surface()->CreateCursorFromFile( "resource/ifm_zoom_horizontal.cur" );
	m_hZoomVerticalCursor	 = vgui::surface()->CreateCursorFromFile( "resource/ifm_zoom_vertical.cur" );
	m_hSelectAddCursor		 = vgui::surface()->CreateCursorFromFile( "resource/ifm_select_add.cur" );
	m_hSelectRemoveCursor	 = vgui::surface()->CreateCursorFromFile( "resource/ifm_select_remove.cur" );
	m_hSelectToggleCursor	 = vgui::surface()->CreateCursorFromFile( "resource/ifm_select_toggle.cur" );
	m_hPanCursor			 = vgui::surface()->CreateCursorFromFile( "resource/ifm_move.cur" );
	m_hPanHorizontalCursor   = vgui::surface()->CreateCursorFromFile( "resource/ifm_move_horizontal.cur" );
	m_hPanVerticalCursor     = vgui::surface()->CreateCursorFromFile( "resource/ifm_move_vertical.cur" );
	m_hScaleCursor			 = vgui::surface()->CreateCursorFromFile( "resource/ifm_scale_all.cur" );
	m_hScaleHorizontalCursor = vgui::surface()->CreateCursorFromFile( "resource/ifm_scale_horizontal.cur" );
	m_hScaleVerticalCursor	 = vgui::surface()->CreateCursorFromFile( "resource/ifm_scale_vertical.cur" );

	SetPrimaryOperation( GRAPH_OPERATION_SELECT );
}


//-----------------------------------------------------------------------------
// Destructor
//-----------------------------------------------------------------------------
CGraphEditorPanel::~CGraphEditorPanel()
{
	CAnimationSetControl *pAnimSetController = g_pMovieMaker->GetAnimationSetController();
	if ( pAnimSetController )
	{
		pAnimSetController->RemoveControlSelectionChangedListener( this );
		pAnimSetController->RemoveOverrideParentChangedListener( this );
	}

	if ( m_pToolbar )
	{
		m_pToolbar->MarkForDeletion();
	}
}



//-----------------------------------------------------------------------------
// Respond to changes in the document data. Provides the graph editor with the
// current state element which belongs to the active document.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	m_GraphEditor.SetStateElement( g_pMovieMaker->GetGraphEditorState() );

	if ( m_pDoc )
	{
		m_GraphEditor.SetFramerate( m_pDoc->GetFrameRate() );
	}

	// Update the current shot and the corresponding 
	// clip stack to be used by the graph editor.
	UpdateCurrentShot();
}


//-----------------------------------------------------------------------------
// Handle the clipboard cut event
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnCut()
{
	if ( m_pOwner == NULL )
		return;

	if ( m_pOwner->OnCopyBookmarks( true ) )
		return;

	m_GraphEditor.CutSelectedKeys();
}


//-----------------------------------------------------------------------------
// Handle the clipboard copy event
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnCopy() 
{
	if ( m_pOwner == NULL )
		return;

	if ( m_pOwner->OnCopyBookmarks() )
		return;

	m_GraphEditor.CopySelectedKeys();
}


//-----------------------------------------------------------------------------
// Handle the clipboard paste event
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnPaste()
{
	if ( ( m_pOwner == NULL ) || ( m_pDoc == NULL ) )
		return;

	if ( m_pOwner->OnPasteBookmarks() )
		return;

	DmeTime_t headTime = m_pDoc->GetTime();
	m_GraphEditor.PasteKeysFromClipboard( headTime, m_PasteMode, m_bPasteConnect );

}


//-----------------------------------------------------------------------------
// Update the currently selected shot on which the graph editor is operating.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::UpdateCurrentShot()
{	
	if ( ( m_pDoc == NULL ) || ( g_pMovieMaker == NULL ) )
	{
		m_pCurrentShot = NULL;
		m_clipstack.RemoveAll();
		m_GraphEditor.SetClipstack( m_clipstack );
		return;
	}

	CDmeClip *pMovie = m_pDoc->GetCurrentMovie();
	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();

	// If the shot has changed, update the clip stack for the current shot 
	// defining the local time in which the graph editor is operating.
	if ( pShot != m_pCurrentShot )
	{
		CDisableUndoScopeGuard disableUndoSg;

		m_pCurrentShot = pShot;

		// If the shot has change clear out all of the curves to keep the list from getting too 
		// large, this does mean that after switching shots the quaternion->Euler conversion and 
		// the key tangent construction will have to be re-constructed, which may result in 
		// differences from the last time the curve was active in the graph editor.
		m_GraphEditor.RemoveAllCurves();

	}

	m_clipstack.RemoveAll();
	if ( pShot && pMovie )
	{
		pShot->BuildClipStack( &m_clipstack, pMovie, m_pDoc->GetCurrentClip() );
	}

	UpdateGraphTimeRange();
	
	m_GraphEditor.SetClipstack( m_clipstack );
}


//-----------------------------------------------------------------------------
// Apply the settings from the specified scheme to the panel.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	CLogGraph::ColorSettings_t colorSettings;
	colorSettings.m_BackgroundColor 	= pScheme->GetColor( "SFM.GraphEditorBackgroundColor", Color( 128, 128, 128, 255 ) );
	colorSettings.m_TimeBoundsColor 	= pScheme->GetColor( "SFM.GraphEditorTimeBoundsColor", Color( 128, 128, 128, 128 ) );
	colorSettings.m_GridColor			= pScheme->GetColor( "SFM.GraphEditorGridColor", Color( 64, 64, 64, 255 ) );
	colorSettings.m_FontColor			= pScheme->GetColor( "SFM.GraphEditorFontColor", Color( 255, 255, 255, 255 ) );
	colorSettings.m_CurveColor			= pScheme->GetColor( "SFM.GraphEditorCurveColor", Color( 192, 192, 192, 255 ) );	
	colorSettings.m_SegmentColor		= pScheme->GetColor( "SFM.GraphEditorSegmentColor", Color( 32, 255, 255, 255 ) );
	colorSettings.m_SelectionColor		= pScheme->GetColor( "SFM.GraphEditorSelectionColor", Color( 192, 192, 192, 128 ) );	
	colorSettings.m_CrossHairColor		= pScheme->GetColor( "SFM.GraphEditorCrossHairColor", Color( 0, 0, 0, 255 ) );
	colorSettings.m_KeyColor			= pScheme->GetColor( "SFM.GraphEditorKeyColor", Color( 0, 0, 0, 255 ) );		
	colorSettings.m_KeySelectedColor	= pScheme->GetColor( "SFM.GraphEditorKeySelectedColor", Color( 255, 255, 32, 255 ) );
	colorSettings.m_KeyAddColor			= pScheme->GetColor( "SFM.GraphEditorKeyAddColor", Color( 32, 255, 32, 255 ) );	
	colorSettings.m_KeyRemoveColor		= pScheme->GetColor( "SFM.GraphEditorKeyRemoveColor",  Color( 64, 64, 255, 255 ) );	
	colorSettings.m_TangentColor		= pScheme->GetColor( "SFM.GraphEditorTangentColor", Color( 96, 64, 64, 255 ) );	
	colorSettings.m_BrokenTangentColor	= pScheme->GetColor( "SFM.GraphEditorBrokenTangentColor", Color( 96, 64, 192, 255 ) );	
	colorSettings.m_CurveColorX			= pScheme->GetColor( "SFM.GraphEditorCurveColorX", Color( 255, 0, 0, 255 ) );	
	colorSettings.m_CurveColorY			= pScheme->GetColor( "SFM.GraphEditorCurveColorY", Color( 0, 255, 0, 255 ) );	
	colorSettings.m_CurveColorZ			= pScheme->GetColor( "SFM.GraphEditorCurveColorZ", Color( 0, 0, 255, 255 ) );	

	m_GraphEditorView.GetLogGraph().SetColors( colorSettings );	
	m_GraphEditorView.GetLogGraph().SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
}


//-----------------------------------------------------------------------------
// Update the layout of the window based on the current position and size
//-----------------------------------------------------------------------------
void CGraphEditorPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	Rect_t graphArea = m_GraphEditorView.GetArea();
	m_pToolbar->SetBounds( 0, graphArea.y, graphArea.x, graphArea.height );
}


//-----------------------------------------------------------------------------
// Draw the background for the panel
//-----------------------------------------------------------------------------
void CGraphEditorPanel::PaintBackground()
{	
	VPROF_BUDGET( "CGraphEditorPanel::PaintBackground", "SFM" );

	int xScreenPos = 0;
	int yScreenPos = 0;
	LocalToScreen( xScreenPos, yScreenPos );


	bool bFrameSnap = false;
	DmeFramerate_t framerate( 30 );
	if ( m_pDoc )
	{
		bFrameSnap = m_pDoc->IsUsingFrameSnapping();
		framerate = m_pDoc->GetFrameRate();
	}

	TimeDisplayMode_t timeDisplayMode = m_pDoc->GetTimeDisplayMode();
	bool bDisplayFrames = ( timeDisplayMode == TDM_TOTAL_FRAMES ) || ( timeDisplayMode == TDM_TIMECODE_FRAMES );
	

	Rect_t graphArea = m_GraphEditorView.GetArea();
	CPushPopScissorRect pushPopScissorRect( this, graphArea.x, graphArea.y, graphArea.width, graphArea.height );

	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	
	if ( pShot )
	{
		DmeTime_t startTime = pShot->ToChildMediaTime( pShot->GetStartTime(), false );
		DmeTime_t endTime = pShot->ToChildMediaTime( pShot->GetStartTime() + pShot->GetDuration(), false );
		m_GraphEditorView.SetActiveTimeRange( startTime, endTime );
	}

	m_GraphEditorView.SetScreenPosition( xScreenPos, yScreenPos );
	m_GraphEditorView.DrawBackground( framerate, bDisplayFrames, bFrameSnap, m_clipstack );
}


//-----------------------------------------------------------------------------
// Draw the currently active curves
//-----------------------------------------------------------------------------
void CGraphEditorPanel::Paint()
{
	VPROF_BUDGET( "CGraphEditorPanel::Paint", "SFM" );

	BaseClass::Paint();

	if ( m_pOwner == NULL )
		return;

	// Make sure the graph is not drawn if the timeline page is completely faded out.
	if ( m_pOwner->GetAlpha() <= 0 )
		return;

	Rect_t graphArea = m_GraphEditorView.GetArea();
	CPushPopScissorRect pushPopScissorRect( this, graphArea.x, graphArea.y, graphArea.width, graphArea.height );

	m_GraphEditorView.Draw();
	m_GraphEditorView.DrawSelection();
	
}


//-----------------------------------------------------------------------------
// Get the cursor to display for the panel
//-----------------------------------------------------------------------------
vgui::HCursor CGraphEditorPanel::GetCursor()
{
	// Ignore the graph editor mode if the cursor is 
	// not actually over the graph display area.
	if ( IsCursorInGraphArea() == false )
	{
		return BaseClass::GetCursor();
	}

	GraphOperationType_t currentOperation = m_GraphEditorView.GetCurrentOperation();
	CGraphEditorView::AxisMode_t axisMode = m_GraphEditorView.GetAxisMode();

	if ( ( currentOperation == GRAPH_OPERATION_DRAG_KEYS ) || ( m_PrimaryOperationType == GRAPH_OPERATION_DRAG_KEYS ) )
	{
		switch ( axisMode )
		{
			case CGraphEditorView::AXIS_MODE_X:
				return vgui::dc_sizewe;
			case CGraphEditorView::AXIS_MODE_Y:
				return vgui::dc_sizens;
			default:
				return vgui::dc_sizeall;
		}		
	}
	else if ( ( currentOperation == GRAPH_OPERATION_SCALE_KEYS) || ( m_PrimaryOperationType == GRAPH_OPERATION_SCALE_KEYS ) )
	{
		switch ( axisMode )
		{
			case CGraphEditorView::AXIS_MODE_X:
				return m_hScaleHorizontalCursor;
			case CGraphEditorView::AXIS_MODE_Y:
				return m_hScaleVerticalCursor;
			default:
				return m_hScaleCursor;
		}		
	}
	else if ( ( currentOperation == GRAPH_OPERATION_PAN ) || ( m_PrimaryOperationType == GRAPH_OPERATION_PAN ) )
	{
		switch ( axisMode )
		{
			case CGraphEditorView::AXIS_MODE_X:
				return m_hPanHorizontalCursor;
			case CGraphEditorView::AXIS_MODE_Y:
				return m_hPanVerticalCursor;
			default:
				return m_hPanCursor;
		}

	}
	else if ( ( currentOperation == GRAPH_OPERATION_ZOOM ) || ( m_PrimaryOperationType == GRAPH_OPERATION_ZOOM ) )
	{
		switch ( axisMode )
		{
			case CGraphEditorView::AXIS_MODE_X:
				return m_hZoomHorizontalCursor;
			case CGraphEditorView::AXIS_MODE_Y:
				return m_hZoomVerticalCursor;
			default:
				return m_hZoomCursor;
		}	
	}
	else if ( ( currentOperation == GRAPH_OPERATION_SELECT ) || ( m_PrimaryOperationType == GRAPH_OPERATION_SELECT ) )
	{
		switch ( m_SelectionMode )
		{
			case SELECT_ADD:
				return m_hSelectAddCursor;
			case SELECT_REMOVE:
				return m_hSelectRemoveCursor;
			case SELECT_TOGGLE:
				return m_hSelectToggleCursor;
			default:
				return vgui::dc_arrow;
		}
	}

	
	return BaseClass::GetCursor();
}


//-----------------------------------------------------------------------------
// Set the visibility state of the graph editor panel
//-----------------------------------------------------------------------------
void CGraphEditorPanel::SetVisible( bool bVisible )
{
	BaseClass::SetVisible( bVisible );

	// If the panel is being hidden remove all of the curves from the graph 
	// editor's list of active curves, this way the curves will call finalize
	// on each of the active curves, storing the crc of the log so that when
	// the graph editor is re-opened we can determine which logs have changed 
	// requiring the curves to be regenerated.
	if ( bVisible == false )
	{
		m_GraphEditor.DeactivateAllCurves();
		m_StoredSelection.RemoveAll();
	}
}


//-----------------------------------------------------------------------------
// Perform per-frame updates
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnThink()
{
	UpdateCurrentShot();

	bool bAltDown	 = vgui::input()->IsKeyDown( KEY_LALT ) ||  vgui::input()->IsKeyDown( KEY_RALT );
	bool bCtrlDown	 = vgui::input()->IsKeyDown( KEY_LCONTROL ) ||  vgui::input()->IsKeyDown( KEY_RCONTROL );
	bool bShiftDown  = vgui::input()->IsKeyDown( KEY_LSHIFT ) ||  vgui::input()->IsKeyDown( KEY_RSHIFT );

	// Check to make sure all of the keys required for the current 
	// operation are pressed, if not finish the operation.
	if ( ( m_bOpRequiresAlt   && !bAltDown   ) || 
		 ( m_bOpRequiresCtrl  && !bCtrlDown  ) ||
		 ( m_bOpRequiresShift && !bShiftDown ) )
	{
		FinishOperation();
	}

	// Get the current cursor position and convert it into local coordinates of the panel.
	int nCursorPosX;
	int nCursorPosY;
	vgui::input()->GetCursorPos( nCursorPosX, nCursorPosY );
	ScreenToLocal( nCursorPosX, nCursorPosY );

	// Only allow preview to start when the key is pressed while no operation is taking place. 
	// To do this preview key state is only set to true when the key is actually pressed, and
	// is immediately set to false if there is an active operation mode.
	if ( bShiftDown && !m_bShiftDown )
	{
		m_bPreviewKeyPressed = true;
	}
	m_bShiftDown = bShiftDown;

	if ( ( bShiftDown == false ) || ( m_GraphEditorView.GetCurrentOperation() != GRAPH_OPERATION_NONE ) )
	{
		m_bPreviewKeyPressed = false;
	}

	if ( m_bPreviewKeyPressed == false )
	{
		m_bAllowPreview = false;
		m_nPreviewPosX = nCursorPosX;
	}

	// Update the current selection based on the key state
	UpdateSelectionMode( bAltDown, bCtrlDown );
	
	// Update the currently active operation
	bool bPreviewUpdate = UpdateOperation( false ); 

	if ( m_GraphEditor.IsDragging() )
	{
		DmeTime_t timeSelectionTimes[ TS_TIME_COUNT ];
		if ( m_GraphEditor.ComputeTimeSelction( timeSelectionTimes ) )
		{
			if ( m_bEditPreview )
			{
				m_pDoc->StartPreviewing( timeSelectionTimes[ TS_LEFT_HOLD ], true );
			}
		}
		m_pOwner->SetTimeSelection( timeSelectionTimes, false );
	}


	if ( bPreviewUpdate )
	{
		g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "PreviewUpdate: Graph editor operation\n" );
	}
}


//-----------------------------------------------------------------------------
// Update the current selection mode based on the key state
//-----------------------------------------------------------------------------
void CGraphEditorPanel::UpdateSelectionMode( bool bAltDown, bool bCtrlDown )
{
	if ( bAltDown && bCtrlDown )
	{
		m_SelectionMode = SELECT_ADD;
	}
	else if ( bAltDown )
	{
		m_SelectionMode = SELECT_REMOVE;
	}
	else if ( bCtrlDown )
	{
		m_SelectionMode = SELECT_TOGGLE;
	}
	else
	{
		m_SelectionMode = SELECT_SET;		
	}
}


//-----------------------------------------------------------------------------
// Get the button id of the button associated with the specified graph 
// operation type
//-----------------------------------------------------------------------------
int CGraphEditorPanel::GetButtonForOperationType( GraphOperationType_t operationType ) const
{
	switch ( operationType )
	{
		case GRAPH_OPERATION_SELECT:
			return BUTTON_MODE_SELECT;

		case GRAPH_OPERATION_ZOOM:
			return BUTTON_MODE_ZOOM;

		case GRAPH_OPERATION_PAN:
			return BUTTON_MODE_PAN;

		case GRAPH_OPERATION_DRAG_KEYS:
			return BUTTON_MODE_MOVE;

		case GRAPH_OPERATION_SCALE_KEYS:
			return BUTTON_MODE_SCALE;
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Set the current primary operation type
//-----------------------------------------------------------------------------
void CGraphEditorPanel::SetPrimaryOperation( GraphOperationType_t operationType )
{
	m_PrimaryOperationType = operationType;

	int nButtonId = GetButtonForOperationType( operationType );
	if ( nButtonId >= 0 )
	{
		m_pToolbar->SetButtonPressed( nButtonId, true );
	}

}


//-----------------------------------------------------------------------------
// Toggle the offset mode
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ToggleOffsetMode()
{
	bool bOffsetMode = !m_GraphEditor.IsOffsetModeEnabled();
	m_GraphEditor.EnableOffsetMode( bOffsetMode );
	m_pToolbar->SetButtonPressed( BUTTON_OFFSET_TOGGLE, bOffsetMode );
}


//-----------------------------------------------------------------------------
// Start the operation associated with the specified button if there is not an 
// active operation
//-----------------------------------------------------------------------------
bool CGraphEditorPanel::StartOperation( vgui::MouseCode button )
{

	bool bNewOperation = false;
	bool bAltDown = vgui::input()->IsKeyDown( KEY_LALT ) ||  vgui::input()->IsKeyDown( KEY_RALT );
	bool bCtrlDown = vgui::input()->IsKeyDown( KEY_LCONTROL ) ||  vgui::input()->IsKeyDown( KEY_RCONTROL );
	
	switch ( button )
	{
		case MOUSE_LEFT:
			bNewOperation = m_GraphEditorView.StartOperation( m_PrimaryOperationType );
			break;
		case MOUSE_MIDDLE:
			if ( bAltDown )
			{
				bNewOperation = m_GraphEditorView.StartOperation( GRAPH_OPERATION_PAN );
				m_bOpRequiresAlt = true;
			}
			else if ( m_PrimaryOperationType == GRAPH_OPERATION_SCALE_KEYS )
			{
				bNewOperation = m_GraphEditorView.StartOperation( GRAPH_OPERATION_SCALE_KEYS );
			}
			else
			{
				bNewOperation = m_GraphEditorView.StartOperation( GRAPH_OPERATION_DRAG_KEYS );
			}
			break;
		case MOUSE_RIGHT:
			if ( bAltDown )
			{
				bNewOperation = m_GraphEditorView.StartOperation( GRAPH_OPERATION_ZOOM );
				m_bOpRequiresAlt = true;
			}
			else if ( bCtrlDown )
			{
				bNewOperation = m_GraphEditorView.StartOperation( GRAPH_OPERATION_SCALE_KEYS );
				m_bOpRequiresCtrl = true;
			}
			break;
		default:
			break;
	}

	if ( bNewOperation )
	{
		m_OperationButton = button;
	}

	return bNewOperation;
}


//-----------------------------------------------------------------------------
// Update the current operation
//-----------------------------------------------------------------------------
bool CGraphEditorPanel::UpdateOperation( bool bFinal )
{
	bool bAltDown	 = vgui::input()->IsKeyDown( KEY_LALT ) ||  vgui::input()->IsKeyDown( KEY_RALT );
	bool bCtrlDown	 = vgui::input()->IsKeyDown( KEY_LCONTROL ) ||  vgui::input()->IsKeyDown( KEY_RCONTROL );
	bool bShiftDown  = vgui::input()->IsKeyDown( KEY_LSHIFT ) ||  vgui::input()->IsKeyDown( KEY_RSHIFT );
	bool bLeftDown	 = vgui::input()->IsMouseDown( MOUSE_LEFT );
	bool bMiddleDown = vgui::input()->IsMouseDown( MOUSE_MIDDLE );
		
	// Get the current cursor position and convert it into local coordinates of the panel.
	int nCursorPosX;
	int nCursorPosY;
	vgui::input()->GetCursorPos( nCursorPosX, nCursorPosY );
	ScreenToLocal( nCursorPosX, nCursorPosY );

	// Get the current document time ( the time which is controlled by the position of the head )
	DmeTime_t currentTime = m_pDoc ? m_pDoc->GetTime() : DmeTime_t( 0 );
	bool bFrameSnap = m_pDoc ? m_pDoc->IsUsingFrameSnapping() : false;
	

	// The panning operation which is normally alt + middle may be interrupted by the
	// zoom operation if the left mouse button is also pressed, however as soon as 
	// the right mouse button is released the panning operation should be resumed.
	bool bHasMouseCapture = ( vgui::input()->GetMouseCapture() == GetVPanel() );
	GraphOperationType_t currentOp = m_GraphEditorView.GetCurrentOperation();
	if ( bAltDown && bHasMouseCapture && ( currentOp != GRAPH_OPERATION_NONE ) )
	{
		GraphOperationType_t newOp = currentOp;

		if ( bLeftDown && bMiddleDown )
		{
			newOp = GRAPH_OPERATION_ZOOM;
		}
		else if ( !bLeftDown && bMiddleDown && ( currentOp == GRAPH_OPERATION_ZOOM ) )
		{
			newOp = GRAPH_OPERATION_PAN;
		}
		else if ( bLeftDown && !bMiddleDown && ( currentOp == GRAPH_OPERATION_ZOOM ) )
		{
			newOp = m_PrimaryOperationType;
		}
		
		if ( newOp != currentOp )
		{
			m_GraphEditorView.UpdateOperation( nCursorPosX, nCursorPosY, bCtrlDown, bAltDown, bShiftDown, bFrameSnap, currentTime, m_SelectionMode, true );
			m_GraphEditorView.FinishOperation();
			m_GraphEditorView.StartOperation( newOp );
			m_bOpRequiresCtrl = false;
			m_bOpRequiresShift = false;
			m_bOpRequiresAlt = ( newOp != m_PrimaryOperationType );
		}
	}


	// Update the currently active operation
	bool bUpdate = m_GraphEditorView.UpdateOperation( nCursorPosX, nCursorPosY, bCtrlDown, bAltDown, bShiftDown, bFrameSnap, currentTime, m_SelectionMode, bFinal );

	if ( bFinal )
	{
		m_GraphEditorView.FinishOperation();
	}

	return bUpdate;
}


//-----------------------------------------------------------------------------
// Finish the current operation
//-----------------------------------------------------------------------------
void CGraphEditorPanel::FinishOperation()
{
	UpdateOperation( true );
	m_OperationButton = BUTTON_CODE_NONE;
	m_bOpRequiresAlt = false;
	m_bOpRequiresCtrl = false;
	m_bOpRequiresShift = false;
		
	// Release the mouse capture if we still have it.
	if ( vgui::input()->GetMouseCapture() == GetVPanel() )
	{
		vgui::input()->SetMouseCapture( NULL );
	}
}


//-----------------------------------------------------------------------------
// Handle mouse button press events
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnMousePressed( vgui::MouseCode button )
{
	bool bAltDown = vgui::input()->IsKeyDown( KEY_LALT ) ||  vgui::input()->IsKeyDown( KEY_RALT );
	bool bCtrlDown = vgui::input()->IsKeyDown( KEY_LCONTROL ) ||  vgui::input()->IsKeyDown( KEY_RCONTROL );

	if ( IsCursorInGraphArea() == false )
	{
		m_pOwner->OnMousePressed( button );
		return;
	}	

	BaseClass::OnMousePressed( button );

	m_pOwner->ClearBookmarkSelection();
	
	if ( StartOperation( button ) )
	{
		vgui::input()->SetMouseCaptureEx( GetVPanel(), button );
	}
	else if ( button == MOUSE_RIGHT )
	{
		if ( !bAltDown && !bCtrlDown )
		{
			KeyValues *kv = new KeyValues( "OpenContextMenu" );
			PostMessage( m_pOwner->GetVPanel(), kv, 0 );
		}
	}
}


//-----------------------------------------------------------------------------
// Handle mouse button release events
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnMouseReleased( vgui::MouseCode button )
{

	if ( button == m_OperationButton )
	{
		FinishOperation();
	}

	BaseClass::OnMouseReleased( button );
}


//-----------------------------------------------------------------------------
// Handle mouse button double click events
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnMouseDoublePressed( vgui::MouseCode button )
{
	if ( button == MOUSE_LEFT )
	{
		// If the mouse is double clicked when over a currently 
		// selected curve, make that curve the only selected control.

		// Check to see if there is more than one active curve, if there is 
		// only one active curve there is no reason to update the selection.
		bool bAllowSelect = true;
		int nNumActiveCurves = m_GraphEditor.GetNumActiveCurves();
		if ( nNumActiveCurves == 1 )
		{
			CUtlVector< CDmeGraphEditorCurve * > activeCurves( 0, 1 );
			m_GraphEditor.GetActiveCurves( activeCurves );
			CDmeGraphEditorCurve *pCurve = activeCurves[ 0 ];

			// Now count the number of active components, if there is only one don't do the selection.
			int nNumVisibleComponents = 0;
			if ( pCurve )
			{
				int nNumComponents = pCurve->GetNumComponents();
				for ( int i = 0; ( i < nNumComponents ) && ( nNumVisibleComponents < 2 ); ++i )
				{	
					if ( pCurve->IsComponentVisible( i ) )
					{
						++nNumVisibleComponents;
					}
				}
			}
			bAllowSelect = ( nNumVisibleComponents > 1 );
		}

		if ( bAllowSelect )
		{		
			// Get the current cursor position and convert it into local coordinates of the panel.
			int nCursorPosX;
			int nCursorPosY;
			vgui::input()->GetCursorPos( nCursorPosX, nCursorPosY );
			ScreenToLocal( nCursorPosX, nCursorPosY );

			// Find all of the curves that are at the specified location
			CUtlVector< CDmeGraphEditorCurve * > curveList;
			CUtlVector< LogComponents_t > componentFlagList;
			m_GraphEditorView.FindCurvesAtPosition( nCursorPosX, nCursorPosY, curveList, componentFlagList );

			// Find the first of the curves at the specified location which is currently selected
			CDmeGraphEditorCurve *pSelectCurve = NULL;
			LogComponents_t nSelectComponentFlags = LOG_COMPONENTS_NONE;
			int nNumCurves = curveList.Count();
			for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
			{
				CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
				if ( pCurve == NULL )
					continue;

				LogComponents_t nComponentFlags = componentFlagList[ iCurve ];

				int nNumComponents = pCurve->GetNumComponents();
				for ( int iComp = 0; iComp < nNumComponents; ++iComp )
				{				
					LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );
					// Skip any components of the which did not intersect the specified location.
					if ( ( nCompFlag & nComponentFlags ) == 0 )
						continue;

					// Skip any component which is not currently selected
					if ( !pCurve->IsComponentSelected( iComp ) )
						continue;
						
					nSelectComponentFlags = nCompFlag;
					break;		
				}

				// If a selected component of the curve was found, 
				// save the pointer to the curve and stop the search.
				if ( nSelectComponentFlags > 0 )
				{				
					pSelectCurve = pCurve;
					break;
				}
			}

			// If a previously selected curve was found at the location make it the current selection
			if ( ( pSelectCurve != NULL ) && ( nSelectComponentFlags > 0 ) )
			{
				CAnimationSetControl *pAnimSetController = g_pMovieMaker->GetAnimationSetController();
				if ( pAnimSetController )
				{
					CDmeChannel *pChannel = pSelectCurve->GetChannel();
					if ( pChannel )
					{
						CDmElement *pControl = pChannel->GetFromElement();
						CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );
						bool bIsOrientation = ( pTransformControl && pTransformControl->GetOrientationChannel() == pChannel );

						TransformComponent_t nControlFlags = SelectionInfo_t::ConvertLogFlagsToTransformFlags( nSelectComponentFlags, bIsOrientation );
						
						// Get a copy of the current selection
						CUtlVector< SelectionInfo_t > tempSelectionList;
						pAnimSetController->SaveSelection( tempSelectionList );

						pAnimSetController->SelectControl( pControl, SELECTION_SET, nControlFlags, true ); 
						
						// Selecting the control will clear m_StoredSelection, so we 
						// want to update it after the selection has been changed.
						m_StoredSelection = tempSelectionList;
					}
				}
			}
		}
		else if ( m_StoredSelection.Count() > 0 )
		{			
			CAnimationSetControl *pAnimSetController = g_pMovieMaker->GetAnimationSetController();
			if ( pAnimSetController )
			{
				pAnimSetController->RestoreSelection( m_StoredSelection );
			}
		}
	}

	BaseClass::OnMouseDoublePressed( button );
}

//-----------------------------------------------------------------------------
// Handle the loss of the mouse capture
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnMouseCaptureLost()
{
	if ( m_GraphEditorView.GetCurrentOperation() != GRAPH_OPERATION_NONE )
	{
		FinishOperation();
	}
}


//-----------------------------------------------------------------------------
// Handle mouse wheel movement events
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnMouseWheeled( int delta )
{
	if ( m_pDoc->IsPreviewing() )
		return;

	// Only allow mouse wheel scroll while not actively doing anything else,
	// otherwise it happens accidentally and is annoying particularly with
	// middle mouse button operations.
	if ( m_GraphEditorView.GetCurrentOperation() != GRAPH_OPERATION_NONE )
		return;

	bool bAltDown = vgui::input()->IsKeyDown( KEY_LALT ) ||  vgui::input()->IsKeyDown( KEY_RALT );
	bool bCtrlDown = vgui::input()->IsKeyDown( KEY_LCONTROL ) ||  vgui::input()->IsKeyDown( KEY_RCONTROL );

	if ( bCtrlDown || bAltDown )
	{		
		int mx = 0;
		int my = 0;
		vgui::input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );

		m_GraphEditorView.ApplyVerticalScale( delta, my );
	}
	
	if ( !bCtrlDown )
	{
		if ( m_pOwner )
		{
			float factor = pow( 1.1, delta );
			m_pOwner->ScaleAboutHead( factor );
		}
	}
}


//-----------------------------------------------------------------------------
// Handle cursor movement events
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnCursorMoved( int x, int y )
{
	// Update the cursor delta movement if the preview key has been 
	// pressed to determine if the cursor has moved far enough while 
	// the key has been pressed in order to start the preview.
	if ( m_bPreviewKeyPressed && !m_bAllowPreview )
	{
		int nDeltaX = abs( x - m_nPreviewPosX );
		if ( nDeltaX > 16 )
		{
			m_bAllowPreview = true;
		}
	}
}

//-----------------------------------------------------------------------------
// Determine if preview is allowed in the current state
//-----------------------------------------------------------------------------
bool CGraphEditorPanel::AllowPreview()
{
	if ( m_bAllowPreview == false )
		return false;

	if ( IsVisible() == false )
		return false;

	if ( m_GraphEditorView.GetCurrentOperation() != GRAPH_OPERATION_NONE )
		return false;
	
	bool bMiddle = vgui::input()->IsMouseDown( MOUSE_MIDDLE );
	bool bAlt = vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT );
	bool bControl = vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL );

	return ( !bAlt && !bControl && !bMiddle );
}


//-----------------------------------------------------------------------------
// Adjust the range and scale of the graph so that the currently selected keys
// fill the graph area.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ZoomToSelection( CDmeClip *pShot )
{
	float	  minValue = 0;
	float	  maxValue = 0;
	DmeTime_t minTime = DMETIME_ZERO;
	DmeTime_t maxTime = DMETIME_ZERO;

	if ( m_GraphEditorView.ComputeSelectionBounds( minTime, maxTime, minValue, maxValue ) )
	{
		if ( minValue < maxValue )
		{
			m_GraphEditorView.SetVerticalRange( minValue, maxValue );
		}

		// If the time bounds are not valid and a shot was specified, use the shot time.
		if ( ( minTime > maxTime ) && ( pShot ) )
		{				
			minTime = pShot->ToChildMediaTime( pShot->GetStartTime(), false );
			maxTime = pShot->ToChildMediaTime( pShot->GetStartTime() + pShot->GetDuration(), false );
		}

		// Compute the amount of time the toolbar will cover so that the min time can be 
		// offset by this amount to keep the toolbar from covering part of the selection.
		if ( m_bShowToolbar )
		{
			int nToolbarWidth = m_pToolbar->GetWide();
			int nWidth = m_pOwner->GetTimeDisplayWidth();
			float flPixelsPerSecond = (float)nWidth / ( maxTime - minTime ).GetSeconds();
			DmeTime_t offsetTime( nToolbarWidth / flPixelsPerSecond );
			minTime = minTime - offsetTime;
		}

		if ( minTime < maxTime )
		{
			minTime = m_clipstack.FromChildMediaTime( minTime, false );
			maxTime = m_clipstack.FromChildMediaTime( maxTime, false );
			m_pOwner->SetTimeRange( minTime, maxTime );
		}
	}
}


//-----------------------------------------------------------------------------
// Update the list of currently visible logs
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnControlSelectionChanged()
{
	if ( !IsVisible() )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();

	int nMaxChannels = selectedControls.Count() * LOG_PREVIEW_MAX_CHANNEL_COUNT;
	CUtlVector< CDmeChannel * > channelList( 0, nMaxChannels );
	CUtlVector< LogComponents_t > channelComponents( 0, nMaxChannels );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *pLogPreview = selectedControls[ i ];

		for ( int iChannel = 0; iChannel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++iChannel )
		{
			CDmeChannel* pChannel = pLogPreview->GetSelectedChannel( iChannel );
			if ( pChannel )
			{
				channelList.AddToTail( pChannel );
				channelComponents.AddToTail( pLogPreview->GetLogComponentFlagsForChannel( iChannel ) );
			}
		}	
	}

	bool bFrameSnap = false;
	if ( m_pDoc )
	{
		bFrameSnap = m_pDoc->IsUsingFrameSnapping();
	}

	m_GraphEditor.SetActiveChannels( channelList, channelComponents, bFrameSnap );
	ZoomToSelection( NULL );

	m_StoredSelection.RemoveAll();
}



//-----------------------------------------------------------------------------
// Update any active curves which belong to the specified dag
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnOverrideParentChanged( CDmeDag *pChildDag )
{
	CDmeTransform *pTransform = pChildDag->GetTransform();
	if ( pTransform )
	{
		// Find the channels referencing the transform of the dag
		CUtlVector< CDmeChannel* > channelList( 0, 4 );
		FindAncestorsReferencingElement( pTransform, channelList );

		// Update the curves corresponding to the channels referencing the transform
		m_GraphEditor.UpdateActiveCurvesFromChannels( channelList );
	}

}


//-----------------------------------------------------------------------------
// Set the area in which the curve graph may be drawn
//-----------------------------------------------------------------------------
void CGraphEditorPanel::SetGraphDisplayArea( int x, int y, int width, int height )
{
	int nToolbarWidth = 0;
	if ( m_bShowToolbar && m_pToolbar )
	{
		m_pToolbar->PerformLayout();
		nToolbarWidth = m_pToolbar->GetDesiredWidth( height );
	}
	
	int nPosX = x + nToolbarWidth;
	int nAdjustedWidth = width - nToolbarWidth;
	m_GraphEditorView.SetGraphDisplayBounds( nPosX, y, nAdjustedWidth, height );

	DmeTime_t minTime = m_pOwner->GetTimeForPixel( nPosX );
	DmeTime_t maxTime = m_pOwner->GetTimeForPixel( nPosX + nAdjustedWidth );
	m_MinTime = minTime;
	m_MaxTime = maxTime;
	UpdateCurrentShot();
	UpdateGraphTimeRange();
}


//-----------------------------------------------------------------------------
// Update the time range of the graph
//-----------------------------------------------------------------------------
void CGraphEditorPanel::UpdateGraphTimeRange()
{
	if ( m_pCurrentShot )
	{
		DmeTime_t minTime = m_MinTime;
		DmeTime_t maxTime = m_MaxTime;

		if ( m_clipstack.GetClipCount() > 0 )
		{
			minTime = m_clipstack.ToChildMediaTime( m_MinTime, false );
			maxTime = m_clipstack.ToChildMediaTime( m_MaxTime, false );
		}

		m_GraphEditorView.SetGraphTimeRange( minTime, maxTime );
	}
}


//-----------------------------------------------------------------------------
// Clear the key selection including tangents
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ClearKeySelection()
{
	CUtlVector< CDmeCurveKey * > emptyList;
	m_GraphEditor.SelectKeys( emptyList, SELECT_SET );
}


//-----------------------------------------------------------------------------
// Delete the currently selected keys
//-----------------------------------------------------------------------------
void CGraphEditorPanel::DeleteSelectedKeys()
{
	if ( m_GraphEditor.DeleteSelectedKeys() )
	{
		g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "PreviewUpdate: Graph editor delete keys\n" );
	}
}

//-----------------------------------------------------------------------------
// Add the specified bookmark to all active curves
//-----------------------------------------------------------------------------
void CGraphEditorPanel::AddBookmark( CDmeBookmark *pBookmark )
{
	m_GraphEditor.AddBookmark( pBookmark );
}


//-----------------------------------------------------------------------------
// Remove the specified bookmark from all active curves
//-----------------------------------------------------------------------------
void CGraphEditorPanel::RemoveBookmark( CDmeBookmark *pBookmark )
{
	m_GraphEditor.RemoveBookmark( pBookmark );
}


//-----------------------------------------------------------------------------
// Update the time of the bookmark, making sure the associated curve times 
// match.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::UpdateBookmarkTime( const CDmeBookmark *pBookmark, DmeTime_t oldTime )
{
	m_GraphEditor.UpdateBookmarkTime( pBookmark, oldTime );
}

//-----------------------------------------------------------------------------
// Perform operations required after moving bookmark
//-----------------------------------------------------------------------------
void CGraphEditorPanel::FinishMovingBookmarks()
{
	m_GraphEditor.ComputeSelectedKeyTangents();
}

//-----------------------------------------------------------------------------
// Get the bookmark set in use by the graph editor, this is the composite of 
// all the bookmarks on the active curves.
//-----------------------------------------------------------------------------
CDmaElementArray< CDmeBookmark > *CGraphEditorPanel::GetBookmarkSet()
{	
	return m_GraphEditor.GetBookmarkSet();
}


//-----------------------------------------------------------------------------
// Determine if the cursor is currently within the graph display area
//-----------------------------------------------------------------------------
bool CGraphEditorPanel::IsCursorInGraphArea() const
{	
	int mx = 0;
	int my = 0;
	vgui::input()->GetCursorPos( mx, my );

	const vgui::Panel *pConstPanel = this;
	vgui::Panel *pPanel = const_cast< vgui::Panel* >( pConstPanel );
	pPanel->ScreenToLocal( mx, my );

	return m_GraphEditorView.IsPointInGraphArea( mx, my );
}


//-----------------------------------------------------------------------------
// Set the head time to the new time respecting the current frame snapping mode
//-----------------------------------------------------------------------------
void CGraphEditorPanel::SetHeadTime( DmeTime_t newTime, void *pData )
{
	CClipEditorTimelinePage *pTimelinePage = reinterpret_cast< CClipEditorTimelinePage * >( pData );
	if ( pTimelinePage )
	{
		pTimelinePage->SetHeadTime( newTime, true, true );
	}
}


//-----------------------------------------------------------------------------
// Move the position the head is located at, but do not modify the head time
//-----------------------------------------------------------------------------
void CGraphEditorPanel::MoveHeadLocation( int nDelta, void *pData )
{
	CClipEditorTimelinePage *pTimelinePage = reinterpret_cast< CClipEditorTimelinePage * >( pData );
	if ( pTimelinePage )
	{
		pTimelinePage->MovePixelForHead( nDelta );
	}
}


//-----------------------------------------------------------------------------
// Scale the time about the current head position
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ScaleTimeAboutHead( float flScaleFactor, void *pData )
{
	CClipEditorTimelinePage *pTimelinePage = reinterpret_cast< CClipEditorTimelinePage * >( pData );
	if ( pTimelinePage )
	{
		pTimelinePage->ScaleAboutHead( flScaleFactor );
	}
}



//------------------------------------------------------------------------
// Set the current time selection
//------------------------------------------------------------------------
void CGraphEditorPanel::SetTimeSelection( DmeTime_t times[ TS_TIME_COUNT ], void *pData )
{
	CClipEditorTimelinePage *pTimelinePage = reinterpret_cast< CClipEditorTimelinePage * >( pData );
	if ( pTimelinePage )
	{
		pTimelinePage->SetTimeSelection( times, false );
	}
}


//-----------------------------------------------------------------------------
// Button press callback function
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnToolbarButtonPress( int nButtonId, bool bDown, void *pData )
{
	CGraphEditorPanel *pPanel = reinterpret_cast< CGraphEditorPanel* >( pData );

	if ( pPanel )
	{
		switch ( nButtonId )
		{
			case BUTTON_MODE_SELECT:
				pPanel->SetPrimaryOperation( GRAPH_OPERATION_SELECT );
				break;
			case BUTTON_MODE_MOVE:
				pPanel->SetPrimaryOperation( GRAPH_OPERATION_DRAG_KEYS );
				break;
			case BUTTON_MODE_SCALE:
				pPanel->SetPrimaryOperation( GRAPH_OPERATION_SCALE_KEYS );
				break;
			case BUTTON_MODE_ZOOM:
				pPanel->SetPrimaryOperation( GRAPH_OPERATION_ZOOM );
				break;
			case BUTTON_MODE_PAN:
				pPanel->SetPrimaryOperation( GRAPH_OPERATION_PAN );
				break;
			case BUTTON_OFFSET_TOGGLE:
				pPanel->ToggleOffsetMode();
				break;
			case BUTTON_TANGENTS_LINEAR:
				pPanel->ModifyTangents( TANGENTS_LINEAR );
				break;
			case BUTTON_TANGENTS_FLAT:
				pPanel->ModifyTangents( TANGENTS_FLAT );
				break;
			case BUTTON_TANGENTS_SPLINE:
				pPanel->ModifyTangents( TANGENTS_SPLINE );
				break;
			case BUTTON_TANGENTS_UNIFIED:
				pPanel->ModifyTangents( TANGENTS_UNIFIED );
				break;
			case BUTTON_TANGENTS_ISOMETRIC:
				pPanel->ModifyTangents( TANGENTS_ISOMETRIC );
				break;
			case BUTTON_TANGENTS_STEP:
				pPanel->ModifyTangents( TANGENTS_STEP );
				break;
			case BUTTON_TANGENTS_WEIGHTED:
				pPanel->ModifyTangents( TANGENTS_WEIGHTED );
				break;
			case BUTTON_TANGENTS_UNWEIGHTED:
				pPanel->ModifyTangents( TANGENTS_UNWEIGHTED );
				break;
			default:
				break;
		}
	}
}


//-----------------------------------------------------------------------------
// Add graph editor specific menu items to the time line page's context menu
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ExtendPageContextMenu( vgui::DHANDLE< vgui::Menu > hMenu )
{
	AddCheckableMenuItem( hMenu, "#GRAPH_EDITOR_showToolbar",	new KeyValues( "GraphEditorToggleToolbar" ), this, m_bShowToolbar );
	AddCheckableMenuItem( hMenu, "#GRAPH_EDITOR_editPreview",	new KeyValues( "GraphEditorToggleEditPreview" ), this, m_bEditPreview );
	AddCheckableMenuItem( hMenu, "#GRAPH_EDITOR_pasteConnect",	new KeyValues( "GraphEditorTogglePasteConnect" ), this, m_bPasteConnect );
	

	vgui::Menu *pPasteModeMenu = new vgui::Menu( this, "PasteModeMenu" );
	hMenu->AddCascadingMenuItem( "#GRAPH_EDITOR_pasteMode", this, pPasteModeMenu );

	AddCheckableMenuItem( pPasteModeMenu, "#GRAPH_EDITOR_pasteModeOverwrite", new KeyValues( "GraphEditorSetPasteMode", "mode", CGraphEditor::PASTE_OVERWRITE ), this, ( m_PasteMode == CGraphEditor::PASTE_OVERWRITE ) );
	AddCheckableMenuItem( pPasteModeMenu, "#GRAPH_EDITOR_pasteModeInsert", new KeyValues( "GraphEditorSetPasteMode", "mode", CGraphEditor::PASTE_INSERT), this, ( m_PasteMode == CGraphEditor::PASTE_INSERT ) );
	AddCheckableMenuItem( pPasteModeMenu, "#GRAPH_EDITOR_pasteModeMerge", new KeyValues( "GraphEditorSetPasteMode", "mode", CGraphEditor::PASTE_MERGE ), this, ( m_PasteMode == CGraphEditor::PASTE_MERGE ) );


	vgui::Menu *pKeyModeMenu = new vgui::Menu( this, "KeyModeMenu" );
	hMenu->AddCascadingMenuItem( "#GRAPH_EDITOR_keyMode", this, pKeyModeMenu );
	AddCheckableMenuItem( pKeyModeMenu, "#GRAPH_EDITOR_keyModeInterpolate", new KeyValues( "GraphEditorSetKeyStepped", "stepped", false ), this, !m_GraphEditor.IsAddingKeysStepped() );
	AddCheckableMenuItem( pKeyModeMenu, "#GRAPH_EDITOR_keyModeStepped",     new KeyValues( "GraphEditorSetKeyStepped", "stepped", true ), this, m_GraphEditor.IsAddingKeysStepped() );

}


//-----------------------------------------------------------------------------
// Toggle the display of the graph editor toolbar
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnToggleToolbar()
{
	m_bShowToolbar = !m_bShowToolbar;
	if ( m_pOwner )
	{
		m_pOwner->InvalidateLayout();
		InvalidateLayout();
	}
}


//-----------------------------------------------------------------------------
// Toggle the edit preview functionality. When enabled manipulating a key will 
// set the preview time to the time of the key, but the head position will 
// never be modified.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnToggleEditPreview()
{
	m_bEditPreview = !m_bEditPreview;
}


//-----------------------------------------------------------------------------
// Toggle the paste connect mode. When in connect mode pasting keys will result
// in the value of all of the keys being offset by the amount which makes the
// first key match the value of the location where it is being inserted.
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnTogglePasteConnect()
{
	m_bPasteConnect = !m_bPasteConnect;
}


//-----------------------------------------------------------------------------
// Set the active paste mode. 
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnSetPasteMode( KeyValues *params )
{
	m_PasteMode = ( CGraphEditor::PasteMode_t )( params->GetInt( "mode", CGraphEditor::PASTE_MERGE ) );
}


//-----------------------------------------------------------------------------
// Enable or disable inserting new keys in stepped mode
//-----------------------------------------------------------------------------
void CGraphEditorPanel::OnSetKeyStepped( KeyValues *params )
{
	bool bAddKeysStepped = params->GetBool( "stepped", false );
	m_GraphEditor.SetAddKeysStepped( bAddKeysStepped );
}


//-----------------------------------------------------------------------------
// Modify the currently selected tangents according to the specified operation
//-----------------------------------------------------------------------------
void CGraphEditorPanel::ModifyTangents( TangentOperation_t operationType, bool bUpdateLog )
{
	float flUnitsPerPixel = m_GraphEditorView.GetLogGraph().GetUnitsPerPixel();
	float flTimePerPixel = m_GraphEditorView.GetLogGraph().GetTimePerPixel();
	float flUnitsPerSecond = ( flUnitsPerPixel * 10000.0f ) / flTimePerPixel;

	if ( m_GraphEditor.ModifyTangents( operationType, flUnitsPerSecond, bUpdateLog ) )
	{
		g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "PreviewUpdate: Graph editor modify tangents\n" );
	}
}


void CGraphEditorPanel::OnKBModeSelect()
{
	SetPrimaryOperation( GRAPH_OPERATION_SELECT );
}

void CGraphEditorPanel::OnKBModeDrag()
{
	SetPrimaryOperation( GRAPH_OPERATION_DRAG_KEYS );
}

void CGraphEditorPanel::OnKBModeScale()
{
	SetPrimaryOperation( GRAPH_OPERATION_SCALE_KEYS	);
}

void CGraphEditorPanel::OnKBModePan()
{
	SetPrimaryOperation( GRAPH_OPERATION_PAN );
}

void CGraphEditorPanel::OnKBModeZoom()
{
	SetPrimaryOperation( GRAPH_OPERATION_ZOOM );
}

void CGraphEditorPanel::OnKBTangentsFlat()
{
	ModifyTangents( TANGENTS_FLAT );
}

void CGraphEditorPanel::OnKBTangentsLinear()
{
	ModifyTangents( TANGENTS_LINEAR );
}

void CGraphEditorPanel::OnKBTangentsSpline()
{
	ModifyTangents( TANGENTS_SPLINE );
}

void CGraphEditorPanel::OnKBTangentsUnified()
{
	ModifyTangents( TANGENTS_UNIFIED );
}

void CGraphEditorPanel::OnKBTangentsIso()
{
	ModifyTangents( TANGENTS_ISOMETRIC );
}

void CGraphEditorPanel::OnKBTangentsStep()
{
	ModifyTangents( TANGENTS_STEP );
}

void CGraphEditorPanel::OnKBTangentsWeighted()
{
	ModifyTangents( TANGENTS_WEIGHTED );
}

void CGraphEditorPanel::OnKBTangentsUnweighted()
{
	ModifyTangents( TANGENTS_UNWEIGHTED );
}

void CGraphEditorPanel::OnKBTangentsFlatFree()
{
	ModifyTangents( TANGENTS_FLAT, !m_GraphEditor.IsOffsetModeEnabled() );
}

void CGraphEditorPanel::OnKBTangentsLinearFree()
{
	ModifyTangents( TANGENTS_LINEAR, !m_GraphEditor.IsOffsetModeEnabled() );
}

void CGraphEditorPanel::OnKBTangentsSplineFree()
{
	ModifyTangents( TANGENTS_SPLINE, !m_GraphEditor.IsOffsetModeEnabled() );
}

void CGraphEditorPanel::OnKBTangentsUnifiedFree()
{
	ModifyTangents( TANGENTS_UNIFIED, !m_GraphEditor.IsOffsetModeEnabled() );
}

void CGraphEditorPanel::OnKBTangentsIsoFree()
{
	ModifyTangents( TANGENTS_ISOMETRIC, !m_GraphEditor.IsOffsetModeEnabled() );
}

void CGraphEditorPanel::OnKBTangentsStepFree()
{
	ModifyTangents( TANGENTS_STEP, !m_GraphEditor.IsOffsetModeEnabled() );
}


void CGraphEditorPanel::OnKBFrameSelection()
{
	ZoomToSelection( m_pCurrentShot );
}

void CGraphEditorPanel::OnKBDeleteKeys()
{
	// First try to delete any bookmarks that are selected, if 
	// no bookmarks are selected then delete the selected keys.
	if ( m_pOwner != NULL )
	{
		if ( m_pOwner->OnDeleteBookmarks() )
			return;
	}

	DeleteSelectedKeys();
}

void CGraphEditorPanel::OnKBAddBookmarkAtHead()
{
	if ( m_pOwner == NULL )
		return;

	m_pOwner->OnAddBookmarkAtHead();
}

