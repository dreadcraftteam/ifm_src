//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "3dmovetransformtool.h"
#include "transformmanipulator.h"
#include "viewportarea.h"
#include "vgui_controls/TextImage.h"
#include "vgui/ISurface.h"
#include "vgui/ILocalize.h"
#include "dmetransformpath.h"
#include "AnimationSetEditor.h"
#include "AnimSetAttributeSliderPanel.h"
#include "worldsize.h"
#include "animsettimelineoverlaypanel.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/grapheditor.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmebookmark.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmerighandle.h"
#include "dmepuppet.h"
#include "ClipEditorTimelinePage.h"
#include "TimeSelectionOps.h"
#include "materialsystem/imesh.h"
#include "sfm_renderutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

bool ScreenTransformToPanel( const Vector& point, int w, int h, int &x, int &y );

static ConVar sfm_showplotpointtriangle( "sfm_showplotpointtriangle", "0", 0, "Show hover triange when middle mouse plot point setting ( 2 == full wireframe )." );

#define SELECTION_3D_MAX_TRACE_PIXELS ( 100 )
#define SELECTION_3D_MAX_TRACE_SQR ( 32.0f * 32.0f )
static const int LASSO_START_DELTA = 8;
static const int RUNNING_TIME_SELECTION_KEY = KEY_T;

C3dMoveMouseDragOperationsMgr::C3dMoveMouseDragOperationsMgr( C3DMoveTransformTool *pTool ) :
	m_pTool( pTool ),
	m_nForceOp( -1 )
{
}

void C3dMoveMouseDragOperationsMgr::SetOp( const CMouseDragOperation *pOp )
{
	int nNewIndex = FindIndex( pOp );
	if ( nNewIndex != m_nForceOp )
	{
		m_nForceOp = nNewIndex;
		ForceRecheckOps();
	}
}

int C3dMoveMouseDragOperationsMgr::FindOperation( vgui::MouseCode mousecode, int modifiers )
{
	if ( m_nForceOp == -1 )
	{
		Assert( 0 );
		return -1;
	}

	return m_nForceOp;
}

C3DMoveTransformTool::C3DMoveTransformTool( CViewPortArea *pViewPortArea, bool bFullScreen ) :
	BaseClass( pViewPortArea, bFullScreen ),
	m_CameraHelper( this ),
	m_Mode( MODE_TRANSFORMING ),
	m_eWaveMode( WAVE_OP_NONE ),
	m_tOldDocumentTime( DMETIME_INVALID ),
	m_DragMgr( this ),
	m_bWaitingForWaveKeycodeDebounce( false ),
	m_bLassoSelecting( false ),
	m_bLassoSelectionStarted( false ),
	m_bRunningTimeSelectionKeyPressed( false ),
	m_pWaveBookmarks( NULL ),
	m_pWaveBookmarksFilmClip( NULL ),
	m_nStartX( -1 ),
	m_nPendingUpdateType( (EPreviewChangeType)0 )
{
	m_nLassoStart[ 0 ] = m_nLassoStart[ 1 ] = 0;
	m_pManipulator = new CIFMTransformManipulator( this, "TransformManipulator", pViewPortArea );
	m_pLabel = new TextImage( "" );
	g_pMovieMaker->AddPreviewChangedListener( this );

	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		m_pDragOp		 [i] = new CModifyTimeSelectionOperation( "Drag TS", this, (TimeOpType_t)i, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpTimeMove[i] = new CTimeMoveOperation			( "Move Time",		this, (TimeOpType_t)i, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpSnap	 [i] = new CModifyTimeSelectionOperation( "Scale TS", this, (TimeOpType_t)i, TIME_OP_SCALE_YES, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pDragOpMoveSnap[i] = new CTimeMoveOperation			( "Scale/Move Time",		this, (TimeOpType_t)i, TIME_OP_SCALE_YES, TIME_OP_CONSTRAIN_HOLD_YES );

		GetDragMgr().AddOperation( m_pDragOp[i],					MOUSE_LEFT,	0,				vgui::dc_arrow );
		GetDragMgr().AddOperation( m_pDragOpTimeMove[i],			MOUSE_LEFT,	MODIFIER_ALT,	vgui::dc_arrow );
		GetDragMgr().AddOperation( m_pDragOpSnap[i],				MOUSE_LEFT,	MODIFIER_CONTROL,					vgui::dc_arrow );
		GetDragMgr().AddOperation( m_pDragOpMoveSnap[i],			MOUSE_LEFT,	MODIFIER_CONTROL | MODIFIER_ALT,	vgui::dc_arrow );
	}

	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		m_pDragOpMaintainFalloff[i] = new CModifyTimeSelectionOperation	( "Maintain TS", this, (TimeOpType_t)( i + OPTYPE_FIRST_MAINTAIN ), TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpMaintainMove	[i] = new CTimeMoveOperation			( "Maintain Move",		this, (TimeOpType_t)( i + OPTYPE_FIRST_MAINTAIN ), TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		GetDragMgr().AddOperation( m_pDragOpMaintainFalloff[i],	MOUSE_LEFT,	0,				vgui::dc_arrow );
		GetDragMgr().AddOperation( m_pDragOpMaintainMove[i],		MOUSE_LEFT,	MODIFIER_ALT,	vgui::dc_arrow );
	}

	for ( int i = 0; i < 2; ++i )
	{
		m_pDragOpMaintainAllFalloff[i] = new CModifyTimeSelectionOperation( "Alter",	this, OPTYPE_ENTIRE_SELECTION, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pDragOpMaintainAllMove   [i] = new CTimeMoveOperation			  ( "Move",		this, OPTYPE_ENTIRE_SELECTION, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_YES );
		GetDragMgr().AddOperation( m_pDragOpMaintainAllFalloff[i],	MOUSE_LEFT,	0,				vgui::dc_arrow );
		GetDragMgr().AddOperation( m_pDragOpMaintainAllMove[i],		MOUSE_LEFT,	MODIFIER_ALT,	vgui::dc_arrow );
	}

	for ( int i = 0; i < ARRAYSIZE( m_RunningTimeSelectionTimes ); ++i )
	{
		m_RunningTimeSelectionTimes[ i ] = DMETIME_INVALID;
		m_SavedTimeSelectionTimes[ i ] = DMETIME_INVALID;
	}
	m_RunningTimeSelectionMode = RTS_NONE;

	m_hSelectAddCursor		= surface()->CreateCursorFromFile( "resource/ifm_select_add.cur" );
	m_hSelectRemoveCursor	= surface()->CreateCursorFromFile( "resource/ifm_select_remove.cur" );
	m_hSelectToggleCursor	= surface()->CreateCursorFromFile( "resource/ifm_select_toggle.cur" );;
}

C3DMoveTransformTool::~C3DMoveTransformTool()
{
	g_pMovieMaker->RemovePreviewChangedListener( this );
	delete m_pLabel;

	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		delete m_pDragOp[i];
		delete m_pDragOpTimeMove[i];
		delete m_pDragOpSnap[i];
		delete m_pDragOpMoveSnap[i];
	}

	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		delete m_pDragOpMaintainFalloff[i];
		delete m_pDragOpMaintainMove[i];
	}

	for ( int i = 0; i < 2; ++i )
	{
		delete m_pDragOpMaintainAllFalloff[i];
		delete m_pDragOpMaintainAllMove[i];
	}
}

bool C3DMoveTransformTool::IsTimeWave( WaveOp_t eMode ) const
{
	switch ( eMode )
	{
	default:
		break;
	case WAVE_OP_PREVIEW:
	case WAVE_OP_PREVIEW_BOOKMARKS:
	case WAVE_OP_SCRUB_TIME:
	case WAVE_OP_SCRUB_BOOKMARKS:
		return true;
	}
	return false;
}

HCursor	C3DMoveTransformTool::GetCursor()
{
	HCursor cursor;
	bool set = m_CameraHelper.GetCursor( cursor );
	if ( set )
		return cursor;

	if ( m_Mode == MODE_SELECTING )
	{
		ESelectionMode selectMode = GetSelectionMode();
		switch ( selectMode )
		{
		case SELECTION_ADD:
			return m_hSelectAddCursor;
		case SELECTION_REMOVE:
			return m_hSelectRemoveCursor;
		case SELECTION_TOGGLE:
			return m_hSelectToggleCursor;
		default:
			break;
		}
	}
	else 
	{
		switch ( m_eWaveMode )
		{
		default:
			break;
		case WAVE_OP_PREVIEW:
		case WAVE_OP_PREVIEW_BOOKMARKS:
		case WAVE_OP_SCRUB_TIME:
		case WAVE_OP_SCRUB_BOOKMARKS:
			return dc_blank;
		}
	}	
	return BaseClass::GetCursor();
}


void C3DMoveTransformTool::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pLabel->SetFont( pScheme->GetFont( "DefaultSmallDropShadow" ) );

	m_InfoColor				= pScheme->GetColor( "SFM.TransformToolInfoColor",			  Color( 192, 192, 192, 255 ) );
	m_SelectedColor			= pScheme->GetColor( "SFM.TransformToolSelectedColor",		  Color( 192,  32,  32, 255 ) );
	m_AddSelectionColor		= pScheme->GetColor( "SFM.TransformToolAddSelectionColor",	  Color( 32,  192,  32, 255 ) );
	m_RemoveSelectionColor	= pScheme->GetColor( "SFM.TransformToolRemoveSelectionColor", Color( 64,  128, 255, 255 ) );
	m_SelectPreviewColor	= pScheme->GetColor( "SFM.TransformToolSelectPreviewColor",	  Color( 192, 192, 208, 128 ) );
}

bool C3DMoveTransformTool::IsTransformBeingManipulated() const
{
	if ( m_Mode == MODE_TRANSFORMING && 
		m_pManipulator->IsDragging() )
		return true;

	return false;
}

bool C3DMoveTransformTool::IsBeingManipulated() const
{
	return IsTransformBeingManipulated() || IsLassoSelecting() || m_CameraHelper.HasMouseFocus();
}


bool C3DMoveTransformTool::PreviewAllowed() const
{
	if ( m_pManipulator )
	{
		if ( m_pManipulator->GetVPanel() == input()->GetMouseOver() )
			return false;

		if ( m_pManipulator->GetCurrentAxes() != NoAxes ) 
			return false;
	}
	
	// Don't allow previewing while selecting
	if ( m_Mode == MODE_SELECTING )
		return false;

	return true;
}


void C3DMoveTransformTool::Render3DOverlay()
{
	m_pManipulator->Render3DOverlay();
}


void C3DMoveTransformTool::ToolThink()
{
	BaseClass::ToolThink();

	// See if the 3d viewport has focus, and if so, and holding the Alt key down, then we'll downscale the simulation rate by 50%
	VPANEL focus = input()->GetFocus();
	bool bFocusOnChild = focus && ipanel()->HasParent( focus, m_pArea->GetVPanel() );
	bool bFocusInViewport = ( m_pArea->HasFocus() || bFocusOnChild );

	CMovieDoc *pDoc = m_pArea->GetDocument();
	if ( pDoc )
	{
		bool bAltdown = input()->IsKeyDown( KEY_LALT ) ||  input()->IsKeyDown( KEY_RALT );
		pDoc->SetAltKeyTimeDownScale( bFocusInViewport && bAltdown );
	}

	m_CameraHelper.Think();
	bool bUpdatingCamera = m_CameraHelper.IsUpdatingCamera();
	bool bPresetFaderBeingDragged = false;

	CAnimationSetControl *asc = g_pMovieMaker->GetAnimationSetController();
	if ( asc )
	{
		bPresetFaderBeingDragged = asc->IsPresetFaderBeingDragged();
	}

	bool bGraphEditorDragging = false;
	CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
	if ( pGraphEditor )
	{
		bGraphEditorDragging = pGraphEditor->IsDragging();
	}

	
	int sx, sy;
	input()->GetCursorPos( sx, sy );
	bool bMouseInBounds = IsWithin( sx, sy );
	bool bShiftDown = ( input()->IsKeyDown(KEY_LSHIFT) || input()->IsKeyDown(KEY_RSHIFT) );
	bool bCtrlDown = ( input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL) );
	bool bAltDown = ( input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT) );

	// If actively dragging manipulator or camera, don't mess with mode
	if ( bMouseInBounds && !bUpdatingCamera && !bShiftDown &&
		!m_pManipulator->IsDragging() && ( m_Mode != MODE_SETTINGPLOTPOINT ) )
	{
		EMode desired = bCtrlDown ? MODE_SELECTING : MODE_TRANSFORMING;
		if ( desired != m_Mode )
		{
			m_Mode = desired;

			// Force an update of the transforms when entering selection
			// mode so they show up in the correct position.
			if ( m_Mode == MODE_SELECTING ) 
			{
				m_nPendingUpdateType = PCL_UPDATE_PIVOTS;
			}
		}
	}
	else if ( ( m_Mode == MODE_SELECTING ) && ( !bCtrlDown ) )
	{
		m_Mode = MODE_TRANSFORMING;
	}

	m_pArea->SetSelectingTransforms( m_Mode == MODE_SELECTING );
	m_pArea->SetUpdatingCamera( bUpdatingCamera );
	m_pArea->SetDoingRunningTimeSelection( m_Mode == MODE_RUNNINGTIMESELECTION );

	bool bCameraPan = bAltDown && !m_pManipulator->IsDragging() && !bShiftDown;
	m_pManipulator->ForceHide( bUpdatingCamera || m_Mode == MODE_SELECTING || m_Mode == MODE_SETTINGPLOTPOINT || bPresetFaderBeingDragged || bGraphEditorDragging || bCameraPan );
	m_pManipulator->DoThink();

	RunningTimeSelectionThink();

	switch ( m_Mode )
	{
	default:
		break;
	case MODE_SELECTING:
	case MODE_SETTINGPLOTPOINT:
		if ( !m_CameraHelper.IsUpdatingCamera() &&
			!m_CameraHelper.IsMouseCaptured() )
		{
			OnCursorMoved( -1, -1 );
		}
		break;
	case MODE_TRANSFORMING:
		{
			ClearHighlight();
			// Handle "wave" type commands
			HandleMouseWave();
		}
		break;
	}

	if ( pDoc )
	{
		pDoc->RefreshEngineWindow();
	}
}

char const *C3DMoveTransformTool::GetToolName()
{
	if ( m_pManipulator )
	{
		AxisSet_t axisSet = m_pManipulator->GetCurrentAxes();
		switch ( axisSet )
		{
		case CameraAxes:
			return "#SFM_3D_ManipulatorTool_Camera";
		case BodyAxes:
			return "#SFM_3D_ManipulatorTool_Body";
		case WorldAxes:
			return "#SFM_3D_ManipulatorTool_World";
		default:
			break;
		}
	}

	return "#SFM_3D_ManipulatorTool";
}

char const *C3DMoveTransformTool::IconFile()
{
	return "tools/ifm/icon_3d_transform";
}

void C3DMoveTransformTool::OnMouseDoublePressed( MouseCode code )
{
	if ( m_Mode == MODE_SELECTING )
		return;

	m_CameraHelper.OnMouseDoublePressed( code );
}

CAnimationSetControl *C3DMoveTransformTool::GetAnimSetController()
{
	return g_pMovieMaker->GetAnimationSetController();
}


ESelectionMode C3DMoveTransformTool::GetSelectionMode() const
{
// 	bool bCtrlDown  = input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL );
	bool bAltDown   = input()->IsKeyDown( KEY_LALT ) || input()->IsKeyDown( KEY_RALT );
	bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );

	if ( bAltDown && bShiftDown )
		return SELECTION_ADD;

	if ( bAltDown )
		return SELECTION_REMOVE;

	if ( bShiftDown )
		return SELECTION_TOGGLE;

	return SELECTION_SET;
}


void C3DMoveTransformTool::SelectPlotPoint()
{
	if ( m_Probe.m_Point == vec3_origin )
		return;

	if ( m_Probe.m_BoneIndices.Count() == 0 )
		return;

	// Find closest bone

	CUtlVector< LogPreview_t* > &fullControlList = g_pMovieMaker->GetAnimationSetController()->GetFullControlList();

	float flMinDist = FLT_MAX;
	int iBestTransform = -1;
	Vector vecBestPosition( 0, 0, 0 );

	for ( int i = 0; i < m_Probe.m_BoneIndices.Count(); ++i )
	{
		int nBoneIndex = m_Probe.m_BoneIndices[ i ];
		// Find the bone in the transform list
		CDmeGameModel *pGameModel = GetElement< CDmeGameModel >( m_Probe.m_hModel );
		if ( !pGameModel )
			continue;

		CDmePuppet *pPuppet = m_pArea->GetDocument()->FindPuppetFromGameModel( pGameModel );
		if ( !pPuppet )
			continue;

		char const *pchBoneName = pPuppet->GetBoneName( nBoneIndex );
		if ( !pchBoneName )
			continue;

		for ( int j = 0; j < fullControlList.Count(); ++j )
		{
			const LogPreview_t *lp = fullControlList[ j ];
			const Context_t *ctx = lp->m_pTransformContext;
			if ( !ctx )
				continue;

			const CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
			if ( pTransformControl == NULL )
				continue;

			if ( Q_stricmp( ctx->m_basename.Get(), pchBoneName ) )
				continue;
			
			const Vector &bonePos = ctx->m_CurrentWorldPosition;
			Vector delta = bonePos - m_Probe.m_Point;

			float distSqr = delta.LengthSqr();
			if ( distSqr < flMinDist )
			{
				flMinDist = distSqr;
				iBestTransform = j;
				vecBestPosition = bonePos;
			}
		}
	}

	if ( iBestTransform == -1 )
		return;

	LogPreview_t *lp = fullControlList[ iBestTransform ];
	m_pArea->SetPlotPointWorldSpace( lp->m_hControl, m_Probe.m_Point );
	
	UpdateHighlight();

	bool bCtrlDown = ( input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL) );
	if ( bCtrlDown )
	{
		// Set the pivot point == to the plot point, too
		m_pArea->SetPivotToPlotPoint();
	}
}

bool C3DMoveTransformTool::IsLassoSelecting() const
{
	return m_bLassoSelecting;
}

void C3DMoveTransformTool::OnMousePressed( MouseCode code )
{
	// Allow the base viewport tool class to handle mouse clicks 
	BaseClass::OnMousePressed( code );

	if ( m_Mode == MODE_TRANSFORMING && code == MOUSE_LEFT )
	{
		m_CameraHelper.OnMousePressed( code );
		return;
	}

	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );

	float flMinDist = FLT_MAX;
	UpdateHighlight( mx, my, &flMinDist );
	
	bool bAltDown = input()->IsKeyDown( KEY_LALT ) ||  input()->IsKeyDown( KEY_RALT );

	switch ( code )
	{
	default:
		break;
	case MOUSE_LEFT:
		{
			if ( !m_bLassoSelecting )
			{
				m_bLassoSelecting = true;
				m_bLassoSelectionStarted = false;
				m_nLassoStart[ 0 ] = mx;
				m_nLassoStart[ 1 ] = my;
				m_LassoPoints.RemoveAll();
				AddLassoPoint( mx, my );
			}
		}
		break;
	case MOUSE_MIDDLE:
		{
			if ( !bAltDown )
			{
				m_Mode = MODE_SETTINGPLOTPOINT;
				UpdatePlotPoint();
				SelectPlotPoint();
			}
		}	
		break;
	case MOUSE_RIGHT:
		{
			if ( !bAltDown )
			{
				OnOpenContextMenu();
			}
		}
		break;
	}
}

void C3DMoveTransformTool::OnMouseReleased( MouseCode code )
{
	if ( m_CameraHelper.OnMouseReleased( code ) )
	{
		if ( CTimeSelectionWaveOpTable::IsWaveKeyDown() )
		{
			m_bWaitingForWaveKeycodeDebounce = true;
		}
	}

	UpdateHighlight();

	switch ( code )
	{
	default:
		break;
	case MOUSE_LEFT:
		{
			if ( m_bLassoSelecting )
			{
				SelectLassoedTransforms();
				m_bLassoSelecting = false;
				m_bLassoSelectionStarted = false;
			}
		}
	case MOUSE_MIDDLE:
		if ( m_Mode == MODE_SETTINGPLOTPOINT )
		{
				// Finished
			m_Mode = MODE_TRANSFORMING;
		}
		break;
	}
}

void C3DMoveTransformTool::OnMouseWheeled( int delta )
{
	if ( m_CameraHelper.OnMouseWheeled( delta ) )
		return;

	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();

	if ( pTimelinePage )
	{
		pTimelinePage->PassMouseWheelToActiveTool( delta );
	}
}

bool C3DMoveTransformTool::IsKeyOverridden( KeyCode code, int modifiers )
{
	// Only capture the escape key when selecting
	if ( m_Mode == MODE_SELECTING )
	{
		if ( code == KEY_ESCAPE )
			return true;
	}

	return false;
}


void C3DMoveTransformTool::OnCenterPivotInView()
{
	CAnimationSetControl* pAnimSetController = GetAnimSetController();
	if ( pAnimSetController )
	{
		pAnimSetController->ResetTransformPivot( true );
	}
}


void C3DMoveTransformTool::OnLookAtManipulator()
{
	SnapCameraToManipulator( false );
}


void C3DMoveTransformTool::OnSnapCameraToManipulator()
{
	SnapCameraToManipulator( true );
}


void C3DMoveTransformTool::SnapCameraToManipulator( bool bMoveCamera )
{
	// Snap camera to look at pivot point
	if ( IsOrtho() )
	{
		Vector wsPivot = GetArea()->GetPivotPointWorldSpace();
		m_CameraHelper.OrthoLookAt( wsPivot );
		return;
	}
	else
	{
		if ( m_pManipulator->SnapCamera( bMoveCamera, false ) )
		{
			return;
		}
	}
}


void C3DMoveTransformTool::OnKeyCodeTyped( KeyCode code )
{
	if ( m_CameraHelper.OnKeyCodeTyped( code ) )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return;

	bool bAltdown = input()->IsKeyDown( KEY_LALT ) ||  input()->IsKeyDown( KEY_RALT );

	switch ( code )
	{
	default:
		break;
	case KEY_M:
		{
			CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
			if ( pTimeline )
			{
				if ( bAltdown )
				{
					pTimeline->OnAddBookmarksAtTimeSelection();
				}
				else
				{
					pTimeline->OnAddBookmarkAtHead();
				}	
			}
			return;
		}
	}

	// unhandled
	BaseClass::OnKeyCodeTyped( code );
}

void C3DMoveTransformTool::Paint()
{
	BaseClass::Paint();

	if ( m_CameraHelper.IsUpdatingCamera() )
		return;

	if ( !m_pArea->GetDocument()->IsPaused() )
	{
		return;
	}

	CAnimationSetControl* pAnimSetController = GetAnimSetController();
	if ( pAnimSetController == NULL )
		return;

	if ( m_nPendingUpdateType )
	{
		pAnimSetController->UpdateTransforms( m_Mode == MODE_SELECTING, false );
		m_nPendingUpdateType = (EPreviewChangeType)0;
	}

	bool bTxformBeingManipulated = m_pArea->IsTransformBeingManipulated();

	int w, h;
	GetSize( w, h );

	int fontTall = surface()->GetFontTall( m_pLabel->GetFont() );

	ESelectionMode selectMode = GetSelectionMode();
	Color selectColor = Color( m_InfoColor.r(), m_InfoColor.g(), m_InfoColor.b(), 128 );

	if ( m_pArea->ShowTransformLocators() )
	{
		CUtlVector< LogPreview_t* > &fullControlList = pAnimSetController->GetFullControlList();
		int c = fullControlList.Count();
		for ( int i = 0; i < c; ++i )
		{
			const LogPreview_t *lp = fullControlList[ i ];
			const Context_t *ctx = lp->m_pTransformContext;
			if ( !ctx )
				continue;

			bool showLabel = m_pArea->ShowTransformLabels();

			// Don't display the transform if it is not selected or highlighted. 
			if ( ( lp->m_nComponentFlags == 0 ) && !ctx->m_bHighlight && ( m_Mode != MODE_SELECTING ) )
				continue;
			
			// Otherwise, hide all when dragging manipulator unless the 
			// manipulator requests the handles are displayed while dragging.
			if ( ( bTxformBeingManipulated && !m_pManipulator->ShowHandlesDragging() ) && !ctx->m_hDrag->IsA< CDmeRigHandle >() )
				continue;

			// Skip controls that cannot be selected in the viewport, unless they are already selected
			bool bControlSelectable = pAnimSetController->IsControlSelectable( lp->m_hControl );
			if ( ( ( lp->m_nComponentFlags == 0 ) && !ctx->m_bHighlight ) && !bControlSelectable )
				continue;

			// If a control is not selectable the only selection option is remove.
			ESelectionMode controlSelectMode = bControlSelectable ? selectMode : SELECTION_REMOVE;

			const Vector &pos = ctx->m_CurrentWorldPosition;

			int px, py;
			bool clipped = WorldToLocal( pos, px, py );
			if ( !clipped )
			{
				Color txColor = ( lp->m_nComponentFlags != 0 ) ? m_SelectedColor : m_SelectPreviewColor;
				int iRadius = 5;
				int iInnerRadius = 2;

				if ( ctx->m_bHighlight )
				{			
					if ( m_Mode == MODE_SELECTING )
					{
						showLabel = true;
						if ( controlSelectMode == SELECTION_TOGGLE )
						{
							txColor = ( lp->m_nComponentFlags != 0 ) ? m_RemoveSelectionColor : m_AddSelectionColor;
						}
						else if ( controlSelectMode == SELECTION_REMOVE )
						{
							if ( lp->m_nComponentFlags == 0 )
								continue;
							txColor = m_RemoveSelectionColor;
						}
						else if ( controlSelectMode == SELECTION_ADD || controlSelectMode == SELECTION_SET )
						{
							txColor = m_AddSelectionColor;
						}
					}
					else if ( ( m_Mode == MODE_SETTINGPLOTPOINT ) || ( m_Mode == MODE_TRANSFORMING ) )
					{
						showLabel = true;
						txColor = m_InfoColor;
					}
				}
				
				surface()->DrawSetColor( txColor );
			
				if ( px >= -iRadius && py >= -iRadius && px < w + iRadius && py < h + iRadius )
				{
					int sx = px;
					int sy = py;
					LocalToScreen( sx, sy );
					DrawRing( m_pWhite, sx, sy, iInnerRadius, iRadius, 32, txColor, txColor );
				}

				// Draw label
				if ( showLabel )
				{
					m_pLabel->SetColor( txColor );
					m_pLabel->SetText( ctx->m_basename.String() );
					m_pLabel->ResizeImageToContent();
					m_pLabel->SetPos( px, py  + fontTall );
					m_pLabel->Paint();
				}			
				
			}
		}
	}

	if ( !bTxformBeingManipulated &&
		 m_Mode == MODE_SETTINGPLOTPOINT &&
		 m_Probe.m_Point != vec3_origin )
	{
		int val = sfm_showplotpointtriangle.GetInt();
		// This will draw a 2d (vgui) version of the full wireframe
		if ( val == 2 )
		{
			CAnimationSetControl *asc = g_pMovieMaker->GetAnimationSetController();
			if ( asc )
			{
				CAnimSetGroupAnimSetTraversal traversal( asc->GetAnimationSetClip() );
				while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
				{
					CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
					if ( !pGameModel )
						continue;

					CDmePuppet *pPuppet = m_pArea->GetDocument()->FindPuppetFromGameModel( pGameModel );
					if ( !pPuppet )
						continue;

					pPuppet->DrawWireFrameVGui( this );
				}
			}
		}

		// Show picked triangle, if any
		if ( val == 1 )
		{
			if ( m_Probe.m_flFraction < 1.0f )
			{
				Vector2D verts[ 3 ];

				// Draw the triangle, too
				for ( int i = 0; i < 3; ++i )
				{
					int px, py;
					WorldToLocal( m_Probe.m_Triangle[ i ], px, py );
					verts[ i ][ 0 ] = px;
					verts[ i ][ 1 ] = py;
				}

				surface()->DrawSetColor( Color( 255, 0, 0, 255 ) );
				for ( int i = 0; i < 3; ++i )
				{
					int n = ( i + 1 ) % 3;
					surface()->DrawLine( verts[ i ][ 0 ], verts[ i ][ 1 ],
										 verts[ n ][ 0 ], verts[ n ][ 1 ] );
				}
			}
		}

		// Highlight pick point
		int px, py;
		bool clipped = WorldToLocal( m_Probe.m_Point, px, py );
		if ( !clipped )
		{
			int iRadius = 2;

			if ( px >= -iRadius && 
				py >= -iRadius && 
				px < w + iRadius && 
				py < h + iRadius )
			{
				int sx = px;
				int sy = py;
				LocalToScreen( sx, sy );
				// surface()->DrawOutlinedCircle( px, py, iRadius, 32 );
				DrawRing( m_pWhite, sx, sy, iRadius / 2, iRadius, 32, Color( 255, 255, 100, 255 ), Color( 100, 255, 255, 255 ) );
			}
		}
	}

	if ( !bTxformBeingManipulated )
	{
		PaintLasso();
	}
}

void C3DMoveTransformTool::OnCursorMoved( int mx, int my )
{
	if ( m_CameraHelper.IsUpdatingCamera() )
	{
		return;
	}

	switch ( m_Mode )
	{
	default:
		Assert( 0 );
	case MODE_TRANSFORMING:
		{
			ClearHighlight();
			// Handle "wave" type commands
			HandleMouseWave();
		}
		break;
	case MODE_SETTINGPLOTPOINT:
		{
			UpdatePlotPoint();
			SelectPlotPoint();
		}
		break;
	case MODE_SELECTING:
		{
			UpdateHighlight();
			if ( m_bLassoSelecting )
			{
				input()->GetCursorPos( mx, my );
				ScreenToLocal( mx, my );
				AddLassoPoint( mx, my );
			}
		}
		break;
	}
}


bool C3DMoveTransformTool::IsKeyRebound( KeyCode code, int modifiers )
{
	// This is a hack to get K not to Split the clips
	if ( code == KEY_K )
		return false;

	return BaseClass::IsKeyRebound( code, modifiers );
}


void C3DMoveTransformTool::HandleMouseWave()
{
	int mx, my;
	int sx, sy;
	input()->GetCursorPos( sx, sy );
	mx = sx;
	my = sy;
	ScreenToLocal( mx, my );

	m_pArea->SetMouseWaving( false );

	if ( mx < 0 || my < 0 || mx >= GetWide() || my >= GetTall() )
	{
		OnFinishMouseWaving( m_eWaveMode );
		return;
	}

	if ( m_CameraHelper.IsUpdatingCamera() || m_pManipulator->WantsMouseOperations() )
	{
		OnFinishMouseWaving( m_eWaveMode );
		return;
	}

	CMovieDoc *pDoc = m_pArea->GetDocument();
	if ( !pDoc )
	{
		OnFinishMouseWaving( m_eWaveMode );
		return;
	}

	bool bShiftDown = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	bool bIsWaveKeyDown = CTimeSelectionWaveOpTable::IsWaveKeyDown();
	if ( !bIsWaveKeyDown )
	{
		m_bWaitingForWaveKeycodeDebounce = false;
	}
	if ( m_bWaitingForWaveKeycodeDebounce )
	{
		bIsWaveKeyDown = false;
		bShiftDown = false;
	}
	
	if ( bIsWaveKeyDown )
	{
		m_pArea->SetMouseWaving( true );

		WaveOp_t eMode = CTimeSelectionWaveOpTable::GetWaveOperationForKeys();

		Assert( eMode != WAVE_OP_NONE );

		// Set up the 
		ForceDragMode( eMode );

		// If we haven't started yet
		if ( m_eWaveMode == WAVE_OP_NONE )
		{
			OnStartMouseWaving( eMode );
		}

		m_eWaveMode = eMode;
		// Continue with drag
		OnContinueMouseWaving( m_eWaveMode );
		return;
	}

	OnFinishMouseWaving( m_eWaveMode );
}

DmeTime_t C3DMoveTransformTool::GetTimeForPixel( int mx ) const
{
	float frac = (float)mx / (float)( const_cast< C3DMoveTransformTool * >( this )->GetWide() - 1 );
	// Now base this on what's visible in the current timeline
	const CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	if ( !pTimeline )
		return DMETIME_ZERO;
	DmeTime_t t = pTimeline->GetTimeForPixelFraction( frac );
	return t;
}

void C3DMoveTransformTool::UpdateHighlight()
{
	if ( m_bLassoSelecting && m_bLassoSelectionStarted )
	{
		HighlightLassoedTransforms();
		return;
	}

	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	UpdateHighlight( mx, my, NULL );
}

void C3DMoveTransformTool::UpdatePlotPoint()
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );

	Vector pos, end;
	CreatePickingRayForLocation( mx, my, pos, end );
	m_pArea->GetDocument()->TraceAnimationSetPuppet( pos, end, m_Probe );
}

LogPreview_t *C3DMoveTransformTool::FindNearestControl( int x, int y, float flMaxDist, bool bSnapOnly, bool bSelectHidden, bool bSetHighlight )
{
	float flMinDist = FLT_MAX;
	return FindNearestControl( x, y, flMaxDist, flMinDist, false, bSnapOnly, bSelectHidden, bSetHighlight );
}


LogPreview_t *C3DMoveTransformTool::FindNearestControl( int x, int y, float flMaxDist, float &flMinDist, 
	bool bSelectedOnly, bool bSnapOnly, bool bSelectHidden, bool bSetHighlight )
{
	// Construct the picking ray and then find the end point. The width and height
	// of the parent must be used since that defines the viewport size.
	int nViewWidth, nViewHeight;
	GetSize( nViewWidth, nViewHeight );
	Vector vOrg, vFwd;
	CreatePickingRay( (float)x, (float)y, nViewWidth, nViewHeight, vOrg, vFwd );
	Vector vEnd = vOrg + MAX_TRACE_LENGTH * vFwd;


	CBaseAnimationSetControl* pAnimSetController = GetAnimSetController();
	if ( pAnimSetController == NULL )
		return NULL;

	LogPreview_t *pNearestControl = NULL;

	flMinDist = flMaxDist;

	CUtlVector< LogPreview_t* > &fullControlList = g_pMovieMaker->GetAnimationSetController()->GetFullControlList();
	int nTransforms = fullControlList.Count();
	for ( int iTransform = 0; iTransform < nTransforms; ++iTransform )
	{
		LogPreview_t *lp = fullControlList[ iTransform ];
		Context_t *pContext = lp->m_pTransformContext;
		if ( !pContext )
			continue;

		const CDmElement *pControl = lp->m_hControl.Get();
		if ( pControl == NULL ) 
			continue;

		// Only consider transform controls
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
		if ( pTransformControl == NULL )
			continue;

		// Skip controls in hidden display sets
		if ( !bSelectHidden && !pAnimSetController->IsControlSelectable( pControl ) && ( lp->m_nComponentFlags == 0 ) )
			continue;

		// If the selected only option is set, skip any transforms 
		// whose contexts are not marked visible (selected).
		if ( bSelectedOnly && ( lp->m_nComponentFlags == 0 ) )
			continue;

		// Check if snap is enabled for the control if the snap only option is specified.
		if ( bSnapOnly && !pAnimSetController->IsControlSnapTarget( pControl ) )
			continue;

		// Get the position of the bone in world space and convert it a 2d position within the view panel.
		int nScreenX = 0;
		int nScreenY = 0;

		const Vector &vWorldPos = pContext->m_CurrentWorldPosition;
		ScreenTransformToPanel( vWorldPos, nViewWidth, nViewHeight, nScreenX, nScreenY );

		// Calculate the distance in screen space
		float flDistSqr = sqrt( (float)( Square( nScreenX - x ) + Square( nScreenY - y ) ) );

		// If the transform is closer than the current closest 
		// then make it the new best and update the min distance.
		if ( flDistSqr < flMinDist )
		{
			flMinDist = flDistSqr;
			pNearestControl = lp;
		}
	}

	if ( bSetHighlight && pNearestControl )
	{
		pNearestControl->m_pTransformContext->m_bHighlight = true;
	}

	return pNearestControl;
}


LogPreview_t *C3DMoveTransformTool::UpdateHighlight( int mx, int my, float *pflMinDist )
{
	ClearHighlight();

	bool bSelectedOnly = ( GetSelectionMode() == SELECTION_REMOVE );
	float flMinDist = FLT_MAX;
	LogPreview_t *lp = FindNearestControl( mx, my, SELECTION_3D_MAX_TRACE_PIXELS, flMinDist, bSelectedOnly, false, false, true );

	// If a min distance pointer was provided set value it references to the
	// distance that between the closest transform and the input position.
	if ( pflMinDist )
	{
		*pflMinDist = flMinDist;
	}

	return lp;
}

void C3DMoveTransformTool::ClearHighlight()
{
	CUtlVector< LogPreview_t* > &fullControlList = g_pMovieMaker->GetAnimationSetController()->GetFullControlList();
	for ( int i = 0; i < fullControlList.Count(); ++i )
	{
		if ( Context_t *ctx = fullControlList[ i ]->m_pTransformContext )
		{
			ctx->m_bHighlight = false;
		}
	}
}

void C3DMoveTransformTool::AlterContextMenu( vgui::Menu *pMenu, bool pathMenu )
{
	if ( pathMenu )
	{
		AppendTransformPathOptionsSubMenu( pMenu );
	}
	else
	{
		AppendViewOptionsSubMenu( pMenu );
	}
}

void C3DMoveTransformTool::OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason )
{
	VPROF_BUDGET( "C3DMoveTransformTool::OnPreviewChanged", "SFM" );

	if ( !IsVisible() )
		return;

	// Defer recomputation until we go to render (so that Operators which act on constraints have run, too)
	m_nPendingUpdateType = eChangeType;
	// Msg( "C3DMoveTransformTool::OnPreviewChanged[%d] %d:  %s -> %s", m_Transforms.Count(), enginetools->ClientTick(), GetName(), pchReason );
}

void C3DMoveTransformTool::GetDisplayName( char *buf, size_t bufsize )
{
	char sz[ 128 ];
	m_pArea->GetPlotPointLabel( sz, sizeof( sz ) );

	wchar_t *label = g_pVGuiLocalize->Find( GetToolName() );
	if ( label )
	{
		Q_snprintf( buf, bufsize, "%S : %s", label, sz );
	}
	else
	{
		Q_snprintf( buf, bufsize, "%s : %s", GetToolName(), sz );
	}
}

void C3DMoveTransformTool::DispatchCurve( int nCurveType )
{
	if ( !m_pManipulator->IsDragging() )
		return;

	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();

	if ( pTimelinePage )
	{
		CDisableNotifyScopeGuard notify;
		pTimelinePage->SetCurveType( nCurveType, true );
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Change curve type\n" );
}

//-----------------------------------------------------------------------------
// Manipulate in/out curve types
//-----------------------------------------------------------------------------
void C3DMoveTransformTool::OnCurve1()
{
	DispatchCurve( 1 );
}

void C3DMoveTransformTool::OnCurve2()
{
	DispatchCurve( 2 );
}

void C3DMoveTransformTool::OnCurve3()
{
	DispatchCurve( 3 );
}

void C3DMoveTransformTool::OnCurve4()
{
	DispatchCurve( 4 );
}


Panel *C3DMoveTransformTool::GetPanel()
{
	return this;
}

CDmeTimeSelection *C3DMoveTransformTool::GetTimeSelection()
{
	CMovieDoc *pDoc = m_pArea->GetDocument();
	return pDoc ? pDoc->GetSettingsElement< CDmeTimeSelection >( "timeSelection" ) : NULL;
}

const CDmeTimeSelection	*C3DMoveTransformTool::GetTimeSelection() const
{
	CMovieDoc *pDoc = m_pArea->GetDocument();
	return pDoc ? pDoc->GetSettingsElement< CDmeTimeSelection >( "timeSelection" ) : NULL;
}

CClipEditorTimelinePage	*C3DMoveTransformTool::GetPage()
{
	CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	return pTimeline;
}

void C3DMoveTransformTool::UpdateTimeSelection()
{
	CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	if ( pTimeline != NULL )
	{
		pTimeline->UpdateTimeSelection();
	}
}

int C3DMoveTransformTool::GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle /*= ROUND_NEAREST*/ ) const
{
	int w = const_cast< C3DMoveTransformTool * >( this )->GetWide();
	// Now base this on what's visible in the current timeline
	const CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	if ( !pTimeline )
		return 0;
	int pix = pTimeline->GetPixelForTime( t, roundStyle );
	int tlWide = const_cast< CClipEditorTimelinePage * >( pTimeline )->GetWide();
	float frac = (float)pix / (float)(tlWide -1);

	return frac * w;
}


// Returns pixels for various special times in the time selection 
void C3DMoveTransformTool::GetPixelsForTimes( DmeTime_t curtime, int p[ TS_TIME_COUNT ] )
{
	DmeTime_t t[TS_TIME_COUNT];
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( pTimeSelection )
	{
		pTimeSelection->GetTimeSelectionTimes( curtime, t );
		for ( int i = 0; i < TS_TIME_COUNT; ++i )
		{
			p[ i ] = GetPixelForTime( t[ i ] );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Determine if the specified pixel is within the left or right time
// selection edge used to perform infinite time selection to the left or right.
// This means nothing in the context of the 3DMoveTransformTool, so it will 
// always return none.
//-----------------------------------------------------------------------------
TimeSelectionEdge_t	C3DMoveTransformTool::GetEdgeForPixel( int pixel )const
{
	return TIME_SELECTION_EDGE_NONE;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : CMouseDragOperationsMgr&
//-----------------------------------------------------------------------------
CMouseDragOperationsMgr& C3DMoveTransformTool::GetDragMgr()
{
	return m_DragMgr;
}

// FIXME:  Instead of mapping them this way, we could just set up one list of ops that matches the WAVE_OP_* enum...
void C3DMoveTransformTool::ConvertWaveToOpType( WaveOp_t eMode, CBaseTimeSelectionOperation **ppOp )
{
	*ppOp = NULL;

	switch ( eMode )
	{
	default:
		break;
	case WAVE_OP_MODIFY_FALLOFF_IN:
		*ppOp = m_pDragOp[ OPTYPE_LEFTFALLOFF ];
		break;
	case WAVE_OP_MODIFY_FALLOFF_OUT:
		*ppOp = m_pDragOp[ OPTYPE_RIGHTFALLOFF ];
		break;
	case WAVE_OP_MODIFY_HOLD_IN:
		*ppOp = m_pDragOp[ OPTYPE_LEFTHOLD ];
		break;
	case WAVE_OP_MODIFY_HOLD_OUT:
		*ppOp = m_pDragOp[ OPTYPE_RIGHTHOLD ];
		break;
	case WAVE_OP_MODIFY_PEAK_MOVE:
		*ppOp = m_pDragOpMaintainFalloff[ DRAG_OP_MAINTAIN_MIDDLE ];
		break;

	case WAVE_OP_RETIME_FALLOFF_IN:
		*ppOp = m_pDragOpTimeMove[ OPTYPE_LEFTFALLOFF ];
		break;
	case WAVE_OP_RETIME_FALLOFF_OUT:
		*ppOp = m_pDragOpTimeMove[ OPTYPE_RIGHTFALLOFF ];
		break;
	case WAVE_OP_RETIME_HOLD_IN:
		*ppOp = m_pDragOpTimeMove[ OPTYPE_LEFTHOLD ];
		break;
	case WAVE_OP_RETIME_HOLD_OUT:
		*ppOp = m_pDragOpTimeMove[ OPTYPE_RIGHTHOLD ];
		break;
	case WAVE_OP_RETIME_PEAK_MOVE:
		*ppOp = m_pDragOpMaintainMove[ DRAG_OP_MAINTAIN_MIDDLE ];
		break;
	}
}

bool C3DMoveTransformTool::ForceDragMode( WaveOp_t eMode )
{
	CBaseTimeSelectionOperation *pOp = NULL;
	ConvertWaveToOpType( eMode, &pOp );
	if ( pOp )
	{
		m_DragMgr.SetOp( pOp );
		return true;
	}
	return false;
}

void C3DMoveTransformTool::OnStartMouseWaving( WaveOp_t eMode )
{
	CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	Assert( pTimeline );

	if ( IsTimeWave( eMode ) )
	{
		CMovieDoc *pDoc = m_pArea->GetDocument();
		if ( pDoc )
		{
			int mx, my;
			input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );

			m_nStartX = mx;
			m_tPreviewStartTime = GetTimeForPixel( mx );
			m_tOldDocumentTime = pDoc->GetTime();

			m_pWaveBookmarks = NULL;
			m_pWaveBookmarksFilmClip = pTimeline->GetBookmarks( m_pWaveBookmarks );
		}
	}
	else
	{
		m_DragMgr.StartOperation( this, MOUSE_LEFT );
	}
}

void C3DMoveTransformTool::OnContinueMouseWaving( WaveOp_t eMode )
{
	CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	Assert( pTimeline );

	if ( IsTimeWave( eMode ) )
	{
		CMovieDoc *pDoc = m_pArea->GetDocument();
		if ( pDoc )
		{
			int mx, my;
			input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );

			DmeTime_t t = GetTimeForPixel( mx );
			DmeTime_t dt = t - m_tPreviewStartTime;
			int dx = mx - m_nStartX;

			switch ( eMode )
			{
			default:
				break;
			case WAVE_OP_PREVIEW:
				// Handled already
				break;
			case WAVE_OP_SCRUB_TIME:
				{
					pDoc->JumpToTime( m_tOldDocumentTime + dt );
				}
				break;
			case WAVE_OP_PREVIEW_BOOKMARKS:
				{
					CDmeBookmark *pbm = FindWaveOverBookmark( dx );
					if ( pbm )
					{
						DmeTime_t bmtime = pTimeline->FromBookmarkLocalTime( pbm->GetTime(), m_pWaveBookmarksFilmClip );
						pDoc->StartPreviewing( bmtime, true );
					}
				}
				break;
			case WAVE_OP_SCRUB_BOOKMARKS:
				{
					CDmeBookmark *pbm = FindWaveOverBookmark( dx );
					if ( pbm )
					{
						pTimeline->CenterZeroDurationTimeSelectionOnBookmark( pbm );

						/*
						DmeTime_t bmtime = pTimeline->FromBookmarkLocalTime( pbm->GetTime(), m_bWaveBookmarksFromAnimSet );
						pDoc->StartPreviewing( bmtime, true );
						*/
					}
				}
				break;
			}
		}
	}
	else
	{
		// Cursor might not move, but modifiers can still change...
		m_DragMgr.ContinueOperation( true );
	}
}

void C3DMoveTransformTool::OnFinishMouseWaving( WaveOp_t eMode )
{
	if ( m_eWaveMode == WAVE_OP_NONE )
	{
		return;
	}

	if ( IsTimeWave( eMode ) )
	{
	}
	else
	{
		m_DragMgr.FinishOperation( MOUSE_LEFT );
	}
	m_eWaveMode = WAVE_OP_NONE;
}

void C3DMoveTransformTool::AddLassoPoint( int mx, int my )
{
	Vector2D v;
	v.x = mx;
	v.y = my;
	int c = m_LassoPoints.Count();
	// Don't keep adding the same point, though
	if ( c > 0 && 
		m_LassoPoints[ c - 1 ] == v )
		return;

	if ( c > 0 &&
		!m_bLassoSelectionStarted )
	{
		int dx = mx - m_nLassoStart[ 0 ];
		int dy = my - m_nLassoStart[ 1 ];

		if ( abs( dx ) > LASSO_START_DELTA ||
			 abs( dy ) > LASSO_START_DELTA )
		{
			m_bLassoSelectionStarted = true;
		}
	}
	m_LassoPoints.AddToTail( v );
}

bool C3DMoveTransformTool::PointInLasso( int mx, int my )
{
	int count = m_LassoPoints.Count();
	if ( count < 2 )
		return false;

	Vector2D *p1, *p2;

	float angletot=0.0f, len, dot, ang, cross, fp1[2], fp2[2];

	p1= &m_LassoPoints[count-1];
	p2= &m_LassoPoints[0];

	fp1[0] = (float)( p1->x - mx );
	fp1[1] = (float)( p1->y - my );
	len = sqrt( fp1[0]*fp1[0] + fp1[1]*fp1[1] );
	fp1[0] /= len;
	fp1[1] /= len;

 	for( int i = 0; i < count; ++i ) 
	{
		fp2[0] = (float)( p2->x - mx );
		fp2[1] = (float)( p2->y - my );
		len = sqrt( fp2[0]*fp2[0] + fp2[1]*fp2[1] );
		fp2[0] /= len;
		fp2[1] /= len;

		dot = fp1[0]*fp2[0] + fp1[1]*fp2[1];
		ang = fabs(acos(dot));

		cross = (float)((p1->y-p2->y)*(p1->x-mx) + (p2->x-p1->x)*(p1->y-my));

		if ( cross < 0.0 ) 
		{
			angletot -= ang;
		}
		else 
		{
			angletot += ang;
		}

		fp1[0] = fp2[0]; 
		fp1[1] = fp2[1];
		p1= p2;
		int next = ( i + 1 ) % count;
		p2= &m_LassoPoints[ next ];
	}

	if( fabs(angletot) > 4.0 ) 
		return true;
	return false;
}

void C3DMoveTransformTool::PaintLasso()
{
	if ( !m_bLassoSelecting )
		return;

	if ( !m_bLassoSelectionStarted )
		return;

	int count = m_LassoPoints.Count();
	if ( count < 3 )
		return;

	float zpos = surface()->GetZPos();

	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, count );

	int x = 0, y = 0;
	LocalToScreen( x, y );

	Color clr( 255, 255, 255, 100 );

	for ( int i = 0; i < count; ++i )
	{
		Vector2D *pt0 = &m_LassoPoints[ i ];

		meshBuilder.Position3f( x + pt0->x, y + pt0->y, zpos );
		meshBuilder.Color4ub( clr[0], clr[1], clr[2], clr[3] );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	}

	meshBuilder.End();
	pMesh->Draw();
}

void C3DMoveTransformTool::SelectLassoedTransforms()
{
	CAnimationSetControl *pController = GetAnimSetController();
	if ( !pController )
		return;

	ESelectionMode selectMode = GetSelectionMode();

	if ( !m_bLassoSelectionStarted )
	{
		// Do old style ctrl select logic
		float flMinDist = FLT_MAX;
		int mx, my;
		input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );
		LogPreview_t *lp = UpdateHighlight( mx, my, &flMinDist );
		
		if ( !lp || flMinDist > SELECTION_3D_MAX_TRACE_PIXELS )
		{
			pController->ClearSelection();
			ClearOrtho();
		}
		else
		{
			ESelectionMode controlSelectMode = pController->IsControlSelectable( lp->m_hControl ) ? selectMode : SELECTION_REMOVE;
			pController->SelectTransform( lp, controlSelectMode );
		}
		UpdateHighlight();
		return;
	}

	pController->SetRangeSelectionState( true );

	// Now walk through transforms and find closest one
	CUtlVector< LogPreview_t* > &fullControlList = g_pMovieMaker->GetAnimationSetController()->GetFullControlList();
	for ( int i = 0; i < fullControlList.Count(); ++i )
	{
		LogPreview_t *lp = fullControlList[ i ];
		Context_t *ctx = lp->m_pTransformContext;
		if ( !ctx )
			continue;

		bool bIsSelectable = pController->IsControlSelectable( lp->m_hControl );
		if ( !bIsSelectable && ( lp->m_nComponentFlags == 0) )
			continue;

		const Vector &bonePos = ctx->m_CurrentWorldPosition;

		int x, y;
		if ( !WorldToLocal( bonePos, x, y ) )
		{
			if ( PointInLasso( x, y ) )
			{
				ESelectionMode controlSelectMode = bIsSelectable ? selectMode : SELECTION_REMOVE;
				pController->SelectTransform( lp, controlSelectMode );

				// only set selection on the first control, otherwise we'll deselect everything but the last control
				if ( selectMode == SELECTION_SET )
				{
					selectMode = SELECTION_ADD;
				}
			}
		}
	}

	UpdateHighlight();
	pController->SetRangeSelectionState( false );
}

void C3DMoveTransformTool::HighlightLassoedTransforms()
{
	if ( !m_bLassoSelecting || !m_bLassoSelectionStarted )
		return;

	CAnimationSetControl *pController = GetAnimSetController();
	if ( !pController )
		return;

	// Now walk through transforms and find closest one
	CUtlVector< LogPreview_t* > &fullControlList = pController->GetFullControlList();
	for ( int i = 0; i < fullControlList.Count(); ++i )
	{
		LogPreview_t *lp = fullControlList[ i ];
		Context_t *ctx = lp->m_pTransformContext;
		if ( !ctx )
			continue;

		ctx->m_bHighlight = false;

		if ( !pController->IsControlSelectable( lp->m_hControl ) && ( lp->m_nComponentFlags == 0) )
			continue;

		const Vector &bonePos = ctx->m_CurrentWorldPosition;

		int x, y;
		if ( !WorldToLocal( bonePos, x, y ) )
		{
			if ( PointInLasso( x, y ) )
			{
				ctx->m_bHighlight = true;
			}
		}
	}
}

// Works as follows:
//  If time moving, pressing T starts the mode and sets the left falloff, release does nothing, 
//  next press and hold sets "hold" area and final press sets right falloff and stops time. 
//  Stopping time w/ space also closes off the mode
void C3DMoveTransformTool::RunningTimeSelectionThink()
{
	CMovieDoc *pDoc = m_pArea->GetDocument();
	if ( !pDoc )
		return;

	CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();

	if ( ( pTimeSelection == NULL ) || ( pTimelinePage == NULL ) )
		return;

	DmeTime_t curtime = pDoc->GetTime();

	if ( m_Mode == MODE_TRANSFORMING && 
		!m_pManipulator->IsDragging() && 
		m_bRunningTimeSelectionKeyPressed )
	{
		// Start!
		m_Mode = MODE_RUNNINGTIMESELECTION;
		m_RunningTimeSelectionMode = RTS_NONE;
		pTimeSelection->GetTimeSelectionTimes( curtime, m_SavedTimeSelectionTimes );
	}

	if ( m_Mode != MODE_RUNNINGTIMESELECTION )
		return;

	bool bTimeAdvancing = !pDoc->IsPaused();

	if ( !bTimeAdvancing && 
		m_RunningTimeSelectionMode != RTS_HOLD_COMPLETED )
	{
		// Abort time selection mode
		if ( m_RunningTimeSelectionMode != RTS_NONE )
		{
			m_RunningTimeSelectionMode = RTS_NONE;
			pTimelinePage->SetTimeSelectionTimes( curtime, m_SavedTimeSelectionTimes );
		}

		m_Mode = MODE_TRANSFORMING;
		return;
	}

	bool bUpdateTimeSelection = false;
	bool bJumpTime = false;

	switch ( m_RunningTimeSelectionMode )
	{
	default:
		break;
	case RTS_NONE:
		{
			if ( !m_bRunningTimeSelectionKeyPressed )
			{
				for ( int i = TS_LEFT_FALLOFF ; i < TS_TIME_COUNT; ++i )
				{
					m_RunningTimeSelectionTimes[ i ] = curtime;
				}
				m_RunningTimeSelectionMode = RTS_LEFT_FALLOFF_SET;
				bUpdateTimeSelection = true;
			}
		}
		break;
	case RTS_LEFT_FALLOFF_SET:
		{
			for ( int i = TS_LEFT_HOLD ; i < TS_TIME_COUNT; ++i )
			{
				m_RunningTimeSelectionTimes[ i ] = curtime;
			}
			bUpdateTimeSelection = true;

			if ( m_bRunningTimeSelectionKeyPressed )
			{
				m_RunningTimeSelectionMode = RTS_HOLD_STARTED;
			}
		}
		break;
	case RTS_HOLD_STARTED:
		{
			for ( int i = TS_RIGHT_HOLD ; i < TS_TIME_COUNT; ++i )
			{
				m_RunningTimeSelectionTimes[ i ] = curtime;
			}
			bUpdateTimeSelection = true;

			if( !m_bRunningTimeSelectionKeyPressed )
			{
				m_RunningTimeSelectionMode = RTS_HOLD_COMPLETED;
			}
		}
		break;
	case RTS_HOLD_COMPLETED:
		{
			for ( int i = TS_RIGHT_FALLOFF ; i < TS_TIME_COUNT; ++i )
			{
				m_RunningTimeSelectionTimes[ i ] = curtime;
			}
			bUpdateTimeSelection = true;

			// Done!!!
			if ( m_bRunningTimeSelectionKeyPressed || !bTimeAdvancing )
			{
				
				m_RunningTimeSelectionMode = RTS_NONE;
				bJumpTime = true;
				m_Mode = MODE_TRANSFORMING;
			}
		}
		break;
	}

	if ( bUpdateTimeSelection )
	{
		pTimelinePage->SetTimeSelectionTimes( curtime, m_RunningTimeSelectionTimes );
		if ( bJumpTime )
		{
			DmeTime_t headTime = ( m_RunningTimeSelectionTimes[ 1 ] + m_RunningTimeSelectionTimes[ 2 ] ) / 2;
			pDoc->JumpToTime( headTime, false );
		}
		pTimelinePage->UpdateTimeSelection();
	}
}

void C3DMoveTransformTool::OnKeyCodePressed( vgui::KeyCode code )
{
	switch ( code )
	{
	default:
		break;
	case RUNNING_TIME_SELECTION_KEY:
		m_bRunningTimeSelectionKeyPressed = true;
		break;
	}

	BaseClass::OnKeyCodePressed( code );
}

void C3DMoveTransformTool::OnKeyCodeReleased( vgui::KeyCode code )
{
	switch ( code )
	{
	default:
		break;
	case RUNNING_TIME_SELECTION_KEY:
		m_bRunningTimeSelectionKeyPressed = false;
		break;
	}

	BaseClass::OnKeyCodeReleased( code );
}

CDmeBookmark *C3DMoveTransformTool::FindWaveOverBookmark( int dx )
{
	CClipEditorTimelinePage *pTimeline = g_pMovieMaker->GetTimelinePage();
	Assert( pTimeline );

	// Find starting bookmark
	CDmeBookmark *pbm = m_pWaveBookmarks ? pTimeline->GetBookmarkAtTime( *m_pWaveBookmarks, m_pWaveBookmarksFilmClip, m_tPreviewStartTime, DMETIME_MAXTIME ) : NULL;
	if ( pbm )
	{
		int count = (*m_pWaveBookmarks).Count();
		// Find the index of that bookmark
		int nIndex = -1;
		for ( int i = 0; i < count; ++i )
		{
			CDmeBookmark *bm = (*m_pWaveBookmarks)[ i ];
			if ( bm == pbm )
			{
				nIndex = i;
				break;
			}
		}

		if ( nIndex != -1 )
		{
			int nGutterPixels = GetWide() * 0.15f;

			if ( dx > 0 )
			{
				int nAfter = count -1 - nIndex;
				if ( nAfter > 0 )
				{
					int rEdge = GetWide() - nGutterPixels;
					int nPixelsPerEntry = ( rEdge - m_nStartX ) / nAfter;

					int nOffset = clamp( dx / nPixelsPerEntry, 0, nAfter - 1 );

					nIndex += nOffset;
				}
			}
			else
			{
				int nBefore = nIndex - 1;
				if ( nBefore > 0 )
				{
					int lEdge = nGutterPixels;
					int nPixelsPerEntry = ( m_nStartX - lEdge ) / nBefore;
					int nOffset = clamp( -dx / nPixelsPerEntry, 0, nBefore - 1 );

					nIndex -= nOffset;
				}
			}
		}

		if ( nIndex >= 0 && nIndex < count )
		{
			pbm = (*m_pWaveBookmarks)[ nIndex ];
		}
	}

	return pbm;
}

CameraHelper< C3DMoveTransformTool > &C3DMoveTransformTool::GetCameraHelper()
{
	return m_CameraHelper;
}
