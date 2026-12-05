//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "transformmanipulator.h"
#include "ToolViewportbase.h"
#include "tier1/KeyValues.h"
#include "MovieDoc.h"
#include "3dmovetransformtool.h"
#include "DmePuppet.h"
#include "AnimationSetEditor.h"
#include "ClipEditorTimelinePage.h"
#include "ViewPortArea.h"
#include "vgui/ISurface.h"
#include "worldsize.h"
#include "vgui_controls/TextImage.h"
#include "animsettimelineoverlaypanel.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/grapheditor.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "movieobjects/dmegamemodel.h"
#include "sfm_renderutils.h"
#include "engine/ivdebugoverlay.h"
#include "materialsystem/imesh.h"
#include "collisionutils.h"
#include "engine/ienginetrace.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define MANIPULATOR_DISABLED_ALPHA	63

#define MANIPULATORCOLOR() Color( 255, 155, 0, 255 )
#define MANIPULATORCOLORDISABLED() Color( 100, 100, 100, MANIPULATOR_DISABLED_ALPHA )
#define MANIPULATORCOLOR_X Color( 255, 0, 0, 255 ) 
#define MANIPULATORCOLOR_Y Color( 0, 255, 0, 255 ) 
#define MANIPULATORCOLOR_Z Color( 0, 0, 255, 255 ) 
#define MANIPULATORCOLOR_SELECTED Color( 255, 255, 0, 255 ) 

#define SFM_MANIPULATOR_RADIUS			( 100 )
#define SFM_PIVOTRADIUS					( 15 )
#define SFM_PIVOT_SNAP_PIXELS			( 100 )
#define SFM_TRANSLATEHANDLE_RADIUS		( 12 )
#define SFM_PLANAR_ROTATE_RADIUS_DELTA	( 10 )
#define SFM_PLANAR_DRAG_RADIUS_FRACTION	( 0.333f )
#define SFM_TRANSFORM_MODE_BUTTON_X		( 47 )
#define SFM_TRANSFORM_MODE_BUTTON_Y		( 14 )

static ConVar sfm_txformsensitivity( "sfm_txformsensitivity", ".25", 0, "Rotation manipulator mouse sensitivity scale." );


using namespace vgui;

CIFMTransformManipulator::CIFMTransformManipulator( C3DMoveTransformTool *pParent, char const *panelName, CViewPortArea *pArea ) :
	BaseClass( pParent, panelName ),
	m_pParent( pParent ),
	m_DragMode( DRAG_NONE ),
	m_nRadius( SFM_MANIPULATOR_RADIUS ),
	m_flPlanarRotation( 0.0f ),
	m_flPlanarRotationStart( FLT_MIN ),
	m_flPlanarRotationOffset( 0.0f ),
	m_flManipWorldRadius( 1.0f ),
	m_pDoc( NULL ),
	m_pViewPortArea( pArea ),
	m_bUseLayerRecording( false ),
	m_bWouldTranslate( false ),
	m_ConstraintLockMode( CLM_NONE ),
	m_ConstraintLockDragType( DRAG_NONE ),
	m_ConstraintTranslateType( TC_AXIS_X ),
	m_RotationMode( ROTATION_MODE_GLOBAL ),
	m_nAllowableManipulations( 0 ),
	m_bForceHide( false ),
	m_bManipulateInFalloff( true ),
	m_bPivotSnap( false ),
	m_bCurveEditMode( false ),
	m_pLabel( NULL ),
	m_pModeButton( NULL ),
	m_ModeImages( false ),
	m_pMeshRingSelected( NULL ),
	m_OriginalAxes( NoAxes ),
	m_vLatchedCameraFwd( 0, 0, 0 ),
	m_bTranslatingAroundCamera( false ),
	m_bOldCtrlDown( false ),
	m_bOldAltDown( false ),
	m_bAllowCameraLookAtAndSurfaceSnapModes( false )
{
	SetPaintEnabled( true );

	SetKeyBoardInputEnabled( true );
	SetAllowKeyBindingChainToParent( true );
	

	m_nDragPos[ 0 ] = m_nDragPos[ 1 ] = 0;
	m_nClickPos[ 0 ] = m_nClickPos[ 1 ] = 0;
	m_nVirtualPos[ 0 ] = m_nVirtualPos[ 1 ] = 0;
	m_nClickOffset[ 0 ] = m_nClickOffset[ 1 ] = 0;
	m_flDelta[ 0 ] = m_flDelta[ 1 ] = 0;
	m_vecSavedPivotWorldSpace.Init();
	SetIdentityMatrix( m_CameraToWorld );

	SetSize( 2 * ( m_nRadius + SFM_PIVOTRADIUS ), 2 * ( m_nRadius + SFM_PIVOTRADIUS ) );

	g_pMovieMaker->AddDocumentChangedListener( this );

	m_pWhite.Init( "vgui/white", TEXTURE_GROUP_OTHER, false );
	if ( !m_pWhite )
	{
		Warning("Unable to load material vgui/white!\n");
	}

	m_bAxesVisible = false;

	m_pArcBallHelper = new CDmeArcBallHelper();

	m_pLabel = new TextImage( "" );

	m_ModeImages.AddImage( scheme()->GetImage( "tools/ifm/icon_manipulator_offset", false ) );
	m_ModeImages.AddImage( scheme()->GetImage( "tools/ifm/icon_manipulator_overwrite", false ) );
	m_ModeImages.AddImage( scheme()->GetImage( "tools/ifm/icon_manipulator_transform", false ) );

	m_pModeButton = new vgui::Button( this, "modeButton", "" );
	m_pModeButton->SetCommand( new KeyValues( "ToggleTransformMode" ) );
	m_pModeButton->AddActionSignalTarget( this );

	CreateRingMeshes();

}

CIFMTransformManipulator::~CIFMTransformManipulator()
{
	DestroyRingMeshes();

	if ( m_pWhite )
	{
		m_pWhite.Shutdown();
	}

	delete m_pArcBallHelper;
}


void CIFMTransformManipulator::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pLabel->SetFont( pScheme->GetFont( "DefaultSmallDropShadow" ) );
	m_pLabel->SetColor( Color( 255, 255, 255, 255 ) );
	m_pLabel->SetText( "#SFM_NoTransformsSelected" );
	m_pLabel->ResizeImageToContent();

	m_pModeButton->SetButtonBorderEnabled( false );
	m_pModeButton->SetDefaultBorder( NULL );
	m_pModeButton->SetDepressedBorder( NULL );

}


void CIFMTransformManipulator::PerformLayout()
{
	BaseClass::PerformLayout();

	int w = GetWide();
	m_pModeButton->SetBounds( w - SFM_TRANSFORM_MODE_BUTTON_X + 4, SFM_TRANSFORM_MODE_BUTTON_Y + 4, 24, 24 );
	m_pModeButton->SetVisible( ShouldDrawTransformModeButton() );
}


bool CIFMTransformManipulator::WantsMouseOperations() const
{
	return CLM_NONE != m_ConstraintLockMode || m_DragMode != DRAG_NONE;
}

bool CIFMTransformManipulator::IsDragging() const
{
	return ( m_DragMode != DRAG_NONE ) ? true : false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
	}
}

bool CIFMTransformManipulator::SnapCamera( bool bMoveCamera, bool bForce )
{
	if ( !bForce &&
		( m_DragMode != DRAG_NONE ) )
		return false;

	CMovieDoc *pDoc = m_pViewPortArea->GetDocument();
	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pCam = pDoc->GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	Assert( pDoc && pCam );
	if ( !pDoc || !pCam )
		return false;

	Vector wsPivot = m_pViewPortArea->GetPivotPointWorldSpace();

	matrix3x4_t viewtoworld;
	pCam->GetAbsTransform( viewtoworld );

	Vector wsCamera;
	MatrixPosition( viewtoworld, wsCamera );

	if ( !bMoveCamera )
	{
		Vector delta = wsPivot - wsCamera;
		delta.NormalizeInPlace();

		QAngle ang;
		VectorAngles( delta, ang );

		QAngle oldAngles;
		MatrixAngles( viewtoworld, oldAngles );

		AngleMatrix( ang, wsCamera, viewtoworld );
	}
	else
	{
		CUtlVector< CDmeGameModel * > models;

		CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();
		for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
		{
			LogPreview_t *lp = selectedControls[ i ];
			Context_t *ctx = lp->m_pTransformContext;
			if ( !ctx )
				continue;

			// Determine if the context can actually be manipulated given the current state
			if ( GetAllowableManipulationsForControl( lp ) == 0 )
				continue;

			CDmeGameModel *pGameModel = ctx->m_hDrag->FindParentDagOfType< CDmeGameModel >();
			if ( !pGameModel )
				continue;

			if ( models.Find( pGameModel ) == models.InvalidIndex() )
			{
				models.AddToTail( pGameModel );
			}
		}

		if ( models.Count() > 0 )
		{
			// FIXME:  Once we have multiple .mdls in animation sets, then we'll need to do something trickier.
			Assert( models.Count() == 1 );
			CDmeGameModel *gameModel = models[ 0 ];

			// Get model bounds
			CDmeTransform *txform = gameModel->GetTransform();
			if ( txform )
			{
				Vector		posModel;
				matrix3x4_t matrix;
				txform->GetTransform( matrix );
				MatrixPosition( matrix, posModel );

				// Get position between manipulator and model
				Vector targetPos = ( posModel + wsPivot ) * 0.5f;
				Vector separation = wsPivot - posModel;
				// Figure out maximal distance
				float distance = separation.Length() * 1.25f;
				if ( distance < 1.0f )
				{
					distance = 32.0f;
				}

				// Now figure out how far back to pull from that point to be able to see both the pivot and the model (with some buffering)

				float fovX = pFOVXAttr->GetValue< float >();
				float halfAngleDegrees = fovX * 0.5f;
				float halfAngleRadians = DEG2RAD( halfAngleDegrees );

				// tan = opp / adj
				float lineLength = ( distance * 0.5f ) / tan( halfAngleRadians );

				// Figure out how far back from pt we need to be to project distance onto edges of screen

				Vector delta = targetPos - wsCamera;
				delta.NormalizeInPlace();

				QAngle ang;
				VectorAngles( delta, ang );

				VectorMA( targetPos, lineLength, -delta, wsCamera );

				AngleMatrix( ang, wsCamera, viewtoworld );
			}
		}
	}

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Snap Camera" );
	pCam->SetAbsTransform( viewtoworld );

	pDoc->SetCameraDirty();

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: UNDONE: Clean this up some, handle off-screen vertices
// Input  : *point - 
//			*screen - 
// Output : int
//-----------------------------------------------------------------------------
bool ScreenTransformFromMatrix( const VMatrix &worldToScreen, const Vector& point, Vector& screen )
{
	// UNDONE: Clean this up some, handle off-screen vertices
	float w;

	screen.x = worldToScreen[0][0] * point[0] + worldToScreen[0][1] * point[1] + worldToScreen[0][2] * point[2] + worldToScreen[0][3];
	screen.y = worldToScreen[1][0] * point[0] + worldToScreen[1][1] * point[1] + worldToScreen[1][2] * point[2] + worldToScreen[1][3];
	//	z		 = worldToScreen[2][0] * point[0] + worldToScreen[2][1] * point[1] + worldToScreen[2][2] * point[2] + worldToScreen[2][3];
	w		 = worldToScreen[3][0] * point[0] + worldToScreen[3][1] * point[1] + worldToScreen[3][2] * point[2] + worldToScreen[3][3];

	// Just so we have something valid here
	screen.z = 0.0f;

	bool behind;
	if( w < 0.001f )
	{
		behind = true;
		screen.x *= 100000;
		screen.y *= 100000;
	}
	else
	{
		behind = false;
		float invw = 1.0f / w;
		screen.x *= invw;
		screen.y *= invw;
	}

	return behind;
}

bool ScreenTransform( const Vector& point, Vector& screen )
{
	const VMatrix &worldToScreen = g_pMovieMaker->GetCachedWorldToScreenMatrix();
	return ScreenTransformFromMatrix( worldToScreen, point, screen );
}

bool ScreenTransformToPanelFromMatrix( const VMatrix &worldToScreen, const Vector& point, int w, int h, int &x, int &y )
{
	Vector screen;
	bool bClipped = ScreenTransformFromMatrix( worldToScreen, point, screen );
	float fx =  0.5f * screen[0] + 0.5f;
	float fy = -0.5f * screen[1] + 0.5f;

	x = (int)( fx * ( w - 1 ) + 0.5f );
	y = (int)( fy * ( h - 1 ) + 0.5f );
	return bClipped;
}


bool ScreenTransformToPanel( const Vector& point, int w, int h, int &x, int &y )
{
	Vector screen;
	bool bClipped = ScreenTransform( point, screen );
	float fx =  0.5f * screen[0] + 0.5f;
	float fy = -0.5f * screen[1] + 0.5f;

	x = (int)( fx * ( w - 1 ) + 0.5f );
	y = (int)( fy * ( h - 1 ) + 0.5f );
	return bClipped;
}

bool ScreenTransformNormalized( const Vector& point, float &x, float &y )
{
	Vector screen;
	bool bClipped = ScreenTransform( point, screen );

	// Convert from -1...1 to 0...1 space
	x =  0.5f * screen[0] + 0.5f;
	y = -0.5f * screen[1] + 0.5f;

	return bClipped;
}


void CIFMTransformManipulator::DoThink()
{
	m_nAllowableManipulations = DetermineAllowableManipulations();

	RecordingState_t rs = g_pMovieMaker->GetRecordingState();
	m_bCurveEditMode = ( rs == AS_CURVEEDIT ? true : false );
	
	bool bActive = false;

	if ( m_pDoc != NULL )
	{
		if ( m_bCurveEditMode )
		{
			bActive = true;
		}
		else
		{
			const CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
			bActive = ( pTimeSelection != NULL ) ? pTimeSelection->IsEnabled() : false;
		}
	}

	if ( !bActive )
	{
		SetVisible( false );
		return;
	}

	// Actively being dragged, don't mess with position/visibility
	if ( m_DragMode != DRAG_NONE )
		return;

	// Take current time and position control based on whether any paths are enabled
	Vector pos = m_pViewPortArea->GetPivotPointWorldSpace();

	// Now convert the world pos into screen relative space
	Vector screen;
	if ( !ScreenTransform( pos, screen ) )
	{
		// Convert from -1...1 to 0...1 space
		float x =  0.5f * screen[0] + 0.5f;
		float y = -0.5f * screen[1] + 0.5f;

		if ( x < -.5f || y < -.5f || x > 1.5f || y > 1.5f )
		{
			SetVisible( false );
		}
		else
		{
			SetPosition( x, y );
			
			// Call solve to get the absolute position updated so that the following ScreenToLocal calls return
			// the correct result for the new position without having to wait for the panel to be redrawn.
			ipanel()->Solve(GetVPanel());
			SetVisible( !m_bForceHide );

			int mx, my;
			input()->GetCursorPos( mx, my );
			ScreenToLocal( mx, my );

			int checkDrag = GetDragModeForMouse( mx, my );
			m_bWouldTranslate = checkDrag == DRAG_TRANSLATE;
		}
	}
	else
	{
		SetVisible( false );
	}

	// If the mode of the manipulator is such that a pivot offset is not currently 
	// allowed, but some manipulation is, reset the pivot if it has an offset.
	if ( !AllowPivotOffset() && ( m_nAllowableManipulations != 0 ) )
	{
		if ( m_pViewPortArea->IsPivotOffset() && ( m_DragMode == DRAG_NONE ) )
		{
			m_pViewPortArea->OnPreviewChanged( PCL_RESET_PIVOTS, "CIFMTransformManipulator::DoThink()" );
		}
	}

	if ( m_pModeButton )
	{
		m_pModeButton->SetVisible( ShouldDrawTransformModeButton() );
	}

}

void CIFMTransformManipulator::SetPosition( float flNormalizedX, float flNormalizedY )
{
	float x, y;
	int w, h;
	GetParent() ->GetSize( w, h );

	x = (float)( w - 1 ) * flNormalizedX;
	y = (float)( h - 1 ) * flNormalizedY;

	x -= (float)m_nRadius;
	y -= (float)m_nRadius;

	x -= (float)SFM_PIVOTRADIUS;
	y -= (float)SFM_PIVOTRADIUS;

	int nX = (int)( x + 0.5f );
	int nY = (int)( y + 0.5f );
	BaseClass::SetPos( nX, nY );
}

HCursor	CIFMTransformManipulator::GetCursor()
{
	if ( !IsDragging() || !ShouldPaint() )
	{
		Panel* pParent = GetParent();
		if ( pParent )
			return pParent->GetCursor();

		return BaseClass::GetCursor();
	}

	if ( ( m_DragMode == DRAG_PIVOT ) && ( m_ConstraintLockMode == CLM_TRANSFORM_SNAP ) )
	{
		return BaseClass::GetCursor();
	}

	return vgui::dc_blank;
}

void CIFMTransformManipulator::OnCursorMoved( int mx, int my )
{
	if ( !IsDragging() )
	{
		CallParentFunction( new KeyValues( "CursorMoved", "x", mx, "y", my ) );
	}
}

void CIFMTransformManipulator::OnKeyCodeTyped( KeyCode code )
{
	CallParentFunction( new KeyValues( "KeyCodeTyped", "code", code ) );
}

void CIFMTransformManipulator::OnMouseWheeled( int delta )
{
	CallParentFunction( new KeyValues( "MouseWheeled", "delta", delta ) );
}

void CIFMTransformManipulator::OnMouseDoublePressed( MouseCode code )
{
	if ( m_DragMode != DRAG_NONE || code != MOUSE_LEFT )
	{
		CallParentFunction( new KeyValues( "MouseDoublePressed", "code", code ) );
		return;
	}

	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );

	// Compute drag mode
	int mode = GetDragModeForMouse( mx, my );
	switch ( mode )
	{
	default:
		// Do nothing for most cases, swallow the click
		break;
	case DRAG_PIVOT:
		{
			// Force pivot point to reset
			m_pViewPortArea->OnPreviewChanged( PCL_RESET_PIVOTS, "PreviewUpdate:  CIFMTransformManipulator -> OnMouseDoublePressed\n" );
		}
		break;
	case DRAG_NONE:
		{
			CallParentFunction( new KeyValues( "MouseDoublePressed", "code", code ) );
		}
		break;
	}
}

bool CIFMTransformManipulator::IsMouseOverManipulator( int lx, int ly )
{
	int w, h;
	GetSize( w, h );

	int midx = w >> 1;
	int midy = h >> 1;
	int ofsx = lx - midx;
	int ofsy = ly - midy;
	int distanceToCenter = (int)sqrt( (float)(ofsx * ofsx + ofsy * ofsy) );

	return ( distanceToCenter <= m_nRadius );
}

int CIFMTransformManipulator::GetDragModeForMouse( int lx, int ly )
{
	// Determine mode based on where drag was
	int w, h;
	GetSize( w, h );

	int midx = w >> 1;
	int midy = h >> 1;

	int ofsx = lx - midx;
	int ofsy = ly - midy;

	if ( CLM_NONE != m_ConstraintLockMode )
	{
		return m_ConstraintLockDragType;
	}

	if ( !m_nAllowableManipulations )
	{
		return DRAG_NONE;
	}

	int distanceToCenter = (int)sqrt( (float)(ofsx * ofsx + ofsy * ofsy) );
	if ( distanceToCenter > m_nRadius )
	{
		if ( AllowPivotOffset() )
		{		
			if ( lx >= 0 && lx < ( midx - m_nRadius ) )
			{
				float flAngle = RAD2DEG( atan2( (float)-ofsx, (float)ofsy ) );
				if ( flAngle >= 85.0f && flAngle <= 95.0f )
				{
					return DRAG_PIVOT;
				}
			}
		}

		return DRAG_NONE;
	}

	if ( distanceToCenter >= ( m_nRadius - SFM_PLANAR_ROTATE_RADIUS_DELTA ) )
	{
		return DRAG_PLANAR_ROTATION;
	}

	if ( distanceToCenter > SFM_TRANSLATEHANDLE_RADIUS || !( m_nAllowableManipulations & TM_ALLOW_TXFORM ) ) 
	{
		return DRAG_ORIENTATION;
	}
	
	if ( m_nAllowableManipulations & TM_ALLOW_TXFORM )
	{
		return DRAG_TRANSLATE;
	}

	return DRAG_NONE;
}

void CIFMTransformManipulator::OnMousePressed( MouseCode code )
{
	if ( !m_pDoc )
		return;

	if ( m_DragMode != DRAG_NONE )
		return;

	int sx, sy;
	input()->GetCursorPos( sx, sy );

	if ( !m_nAllowableManipulations || code != MOUSE_LEFT )
	{
		// If the right mouse button was pressed inside the manipulator
		// circle display the context menu for the manipulator.
		if ( m_nAllowableManipulations != 0 && code == MOUSE_RIGHT )
		{	
			int lx = sx;
			int ly = sy;
			ScreenToLocal( lx, ly );
			if ( IsMouseOverManipulator( lx, ly ) )
			{
				OnOpenContextMenu();
				return;
			}
		}

		CallParentFunction( new KeyValues( "MousePressed", "code", code ) );
		return;
	}


	m_nClickPos[ 0 ] = sx;
	m_nClickPos[ 1 ] = sy;
	m_nVirtualPos[ 0 ] = sx;
	m_nVirtualPos[ 1 ] = sy;

	int lx = sx;
	int ly = sy;

	ScreenToLocal( lx, ly );
	m_pParent->ScreenToLocal( sx, sy );

	m_nDragPos[ 0 ] = sx;
	m_nDragPos[ 1 ] = sy;

	m_flDelta[ 0 ] = m_flDelta[ 1 ] = 0;

	// Determine mode based on where drag was
	int w, h;
	GetSize( w, h );

	int midx = w >> 1;
	int midy = h >> 1;

	m_nClickOffset[ 0 ] = lx - midx;
	m_nClickOffset[ 1 ] = ly - midy;

	// Compute drag mode
	m_DragMode = GetDragModeForMouse( lx, ly );

	m_OriginalAxes = NoAxes;

	switch ( m_DragMode )
	{
	default:
	case DRAG_NONE:
		// Nothing to do, just exit
		CallParentFunction( new KeyValues( "MousePressed", "code", code ) );
		return;
	case DRAG_PIVOT:
		m_bUseLayerRecording = false;
		break;
	case DRAG_PLANAR_ROTATION:
		{
			ScreenToLocal( sx, sy );
			m_flPlanarRotationStart = GetRotationAngleFromMousePos( lx, ly );
			m_flPlanarRotation = m_flPlanarRotationStart;
			m_flPlanarRotationOffset = 0;
			m_bUseLayerRecording = true;
		}
		break;
	case DRAG_ORIENTATION:
		{
			Vector org, fwd;
			GetTraceForMouse( org, fwd );
			m_OriginalAxes = GetAxesForKeys( true );
			m_pArcBallHelper->Update( m_OriginalAxes, org, fwd );
			m_pArcBallHelper->StartDrag();

			m_bUseLayerRecording = true;
		}
		break;
	case DRAG_TRANSLATE:
		{
			m_bUseLayerRecording = true;
			m_OriginalAxes = GetAxesForKeys( false );
		}
		break;
	}

	
	// Never use the recording layer while in curve editing mode
	if ( m_bCurveEditMode )
	{
		m_bUseLayerRecording = false;
	}
	
	RequestFocus();

	// Set the mouse capture, and make it ignore other mouse button clicks. Forcing the capture to ignore other button 
	// click solves an issue where the capture would be lost if another mouse button was pressed while dragging the
	// manipulator, resulting in the manipulator missing the mouse release and not properly completing the drag operation.
	input()->SetMouseCaptureEx( GetVPanel(), MOUSE_LEFT );	

	OnStartDrag();
}


void CIFMTransformManipulator::OnMouseReleased( MouseCode code )
{
	// If not dragging pass the mouse event to the parent.
	if ( m_DragMode == DRAG_NONE )
	{
		CallParentFunction( new KeyValues( "MouseReleased", "code", code ) );
		return;
	}

	// If dragging ignore all released messages except the left button which will finish the drag.
	if ( code != MOUSE_LEFT )
		return;

	// Unfreeze the work camera before completing the drag so that the undo will be contained within
	// the drag undo, allowing an undo of the drag operation to properly restore the work camera.
	{
		CEnableUndoScopeGuard undosg;
		m_pDoc->UnFreezeWorkCamera();
	}

	switch ( m_DragMode )
	{
	default:
		break;
	case DRAG_ORIENTATION:
		m_pArcBallHelper->EndDrag();
		OnFinishDrag();
		break;
	case DRAG_PLANAR_ROTATION:
		OnFinishDrag();
		break;
	case DRAG_TRANSLATE:
		OnFinishDrag();
		break;
	case DRAG_PIVOT:
		OnFinishDrag();
		break;
	}

	m_DragMode = DRAG_NONE;
	input()->SetMouseCapture( 0 );

	g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "CIFMTransformManipulator::OnFinishDrag()\n" );
}

void CIFMTransformManipulator::GetTraceForMouse( Vector& org, Vector& fwd )
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	m_pParent->ScreenToLocal( mx, my );
	GetTraceForMouse( (float)mx, (float)my, org, fwd );
}

void CIFMTransformManipulator::GetTraceForMouse( float mx, float my, Vector& org, Vector& fwd )
{
	int w, h;
	m_pParent->GetSize( w, h );
	CreatePickingRay( (float)mx, (float)my, w, h, org, fwd );
}

float CIFMTransformManipulator::GetRotationAngleFromMousePos( int mx, int my )
{
	float rot;

	int w, h;
	GetSize( w, h );
	w >>= 1;
	h >>= 1;

	rot = atan2( -(float)( mx - w ) , (float)( my - h ) );
	rot += DEG2RAD( 90.0f );
	return rot;
}


//-----------------------------------------------------------------------------
// Purpose: creates arrow mesh along z axis
//-----------------------------------------------------------------------------
void CreateArrowMesh( IMesh *pMesh, float flCylinderLength, float flCylinderRadius, float flArrowLength, float flArrowRadius, Color color, int nSides )
{
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, 6 * nSides );

	uchar *col = ( uchar* )&color;

	for ( int i = 0; i < nSides; ++i )
	{
		float flAngle = i * 2.0f * M_PI / nSides;
		float s = sin( flAngle );
		float c = cos( flAngle );

		meshBuilder.Position3f( s * flCylinderRadius, c * flCylinderRadius, 0.0f );
		meshBuilder.Color4ubv( col );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

		meshBuilder.Position3f( s * flCylinderRadius, c * flCylinderRadius, flCylinderLength );
		meshBuilder.Color4ubv( col );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

		meshBuilder.Position3f( s * flArrowRadius, c * flArrowRadius, flCylinderLength );
		meshBuilder.Color4ubv( col );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	}

	// arrow base
	meshBuilder.Position3f( 0.0f, 0.0f, 0.0f );
	meshBuilder.Color4ubv( col );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

	// arrow tip
	meshBuilder.Position3f( 0.0f, 0.0f, flCylinderLength + flArrowLength );
	meshBuilder.Color4ubv( col );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

	for ( ushort i = 0; i < nSides; ++i )
	{
		ushort j = ( i + 1 ) % nSides;

		// base
		meshBuilder.FastIndex( 3 * nSides );
		meshBuilder.FastIndex( 3 * j );
		meshBuilder.FastIndex( 3 * i );

		// cylinder shaft
		meshBuilder.FastIndex( 3 * i );
		meshBuilder.FastIndex( 3 * j );
		meshBuilder.FastIndex( 3 * i + 1 );
		meshBuilder.FastIndex( 3 * j );
		meshBuilder.FastIndex( 3 * j + 1 );
		meshBuilder.FastIndex( 3 * i + 1 );

		// cone base
		meshBuilder.FastIndex( 3 * i + 1 );
		meshBuilder.FastIndex( 3 * j + 1 );
		meshBuilder.FastIndex( 3 * i + 2 );
		meshBuilder.FastIndex( 3 * j + 1 );
		meshBuilder.FastIndex( 3 * j + 2 );
		meshBuilder.FastIndex( 3 * i + 2 );

		// tip
		meshBuilder.FastIndex( 3 * i + 2 );
		meshBuilder.FastIndex( 3 * j + 2 );
		meshBuilder.FastIndex( 3 * nSides + 1 );
	}

	meshBuilder.End();
}


//-----------------------------------------------------------------------------
// Purpose: Create a ring in the xy plane
//-----------------------------------------------------------------------------
void CreateRingMesh( IMesh *pMesh, float flInnerRadius, float flOuterRadius, Color colorX, Color colorY, float flColorAngleOffset, int nSides, bool blendColor )
{
	if ( pMesh == NULL )
		return;

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, nSides * 6 * 2 );

	const float inv255 = 1.0f / 255.0f;
	Vector vecColorX = Vector( (float)(colorX.r()) * inv255, (float)(colorX.g()) * inv255, (float)(colorX.b()) * inv255 );
	Vector vecColorY = Vector( (float)(colorY.r()) * inv255, (float)(colorY.g()) * inv255, (float)(colorY.b()) * inv255 );


	float flRadialWidth = flOuterRadius - flInnerRadius;
	float flRadiusInnerEdge = flInnerRadius;
	float flRadiusInner     = flInnerRadius + flRadialWidth * 0.25f;
	float flRadiusOuter     = flInnerRadius + flRadialWidth * 0.75f;
	float flRadiusOuterEdge = flOuterRadius;

	for ( int i = 0; i < nSides; ++i )
	{
		float flAngle = ( i * 2.0f * M_PI / nSides );
		float flColorAngle = flAngle + flColorAngleOffset;
		float s = sin( flAngle );
		float c = cos( flAngle );

		Color color = colorX;
		if ( blendColor )
		{
			float colorFactor = ( cos( flColorAngle ) * 0.5 ) + 0.5f;
			float xFactor = ( 1.0f - colorFactor ) * (1.0f - colorFactor ) * ( 1.0f - colorFactor );
			float yFactor = colorFactor * colorFactor * colorFactor;
			Vector vecColor = ( vecColorX * xFactor ) + ( vecColorY * yFactor );
			color = Color( (int)( vecColor.x * 255.0f ), (int)( vecColor.y * 255.0f ), (int)( vecColor.z * 255.0f ), 255 );	
		}
		Color edgeColor( color.r(), color.g(), color.b(), 0 );	

		
		meshBuilder.Position3f( s * flRadiusInnerEdge, c * flRadiusInnerEdge, 0.0f );
		meshBuilder.Color4ubv( ( uchar* )&edgeColor );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

		meshBuilder.Position3f( s * flRadiusInner, c * flRadiusInner, 0.0f );
		meshBuilder.Color4ubv( ( uchar* )&color );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

		meshBuilder.Position3f( s * flRadiusOuter, c * flRadiusOuter, 0.0f );
		meshBuilder.Color4ubv( ( uchar* )&color );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

		meshBuilder.Position3f( s * flRadiusOuterEdge, c * flRadiusOuterEdge, 0.0f );
		meshBuilder.Color4ubv( ( uchar* )&edgeColor );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	}

	for ( ushort i = 0; i < ( nSides - 1 ); ++i )
	{
		ushort vert = i * 4;

		for ( int j = 0; j < 3; ++j )
		{
			// Front
			meshBuilder.FastIndex( vert + j + 4 );
			meshBuilder.FastIndex( vert + j + 1 );
			meshBuilder.FastIndex( vert + j + 0 );

			meshBuilder.FastIndex( vert + j + 4 );
			meshBuilder.FastIndex( vert + j + 5 );
			meshBuilder.FastIndex( vert + j + 1 );

			// Back
			meshBuilder.FastIndex( vert + j + 0 );
			meshBuilder.FastIndex( vert + j + 1 );
			meshBuilder.FastIndex( vert + j + 4 );

			meshBuilder.FastIndex( vert + j + 1 );
			meshBuilder.FastIndex( vert + j + 5 );
			meshBuilder.FastIndex( vert + j + 4 );
		}
	}

	ushort vert = ( nSides - 1 ) * 4;
	for ( int j = 0; j < 3; ++j )
	{
		// Front
		meshBuilder.FastIndex( j + 0);
		meshBuilder.FastIndex( vert + j + 1 );
		meshBuilder.FastIndex( vert + j + 0 );

		meshBuilder.FastIndex( j + 0 );
		meshBuilder.FastIndex( j + 1 );
		meshBuilder.FastIndex( vert + j + 1 );

		// Back
		meshBuilder.FastIndex( vert + j + 0 );
		meshBuilder.FastIndex( vert + j + 1 );
		meshBuilder.FastIndex( j + 0 );

		meshBuilder.FastIndex( vert + j + 1 );
		meshBuilder.FastIndex( j + 1 );
		meshBuilder.FastIndex( j + 0 );
	}


	meshBuilder.End();
}


//-----------------------------------------------------------------------------
// Purpose: Create the static meshes used in rendering the rings that show the
// selection area for planar manipulation.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::CreateRingMeshes()
{
	const Color selectionColor = MANIPULATORCOLOR_SELECTED;
	const Color colorX = MANIPULATORCOLOR_X;
	const Color colorY = MANIPULATORCOLOR_Y;
	const Color colorZ = MANIPULATORCOLOR_Z;

	const float flRingRadius = SFM_PLANAR_DRAG_RADIUS_FRACTION;
	const float flInnerRadius = flRingRadius * 0.8f;

	const VertexFormat_t vertexFormat =	VERTEX_POSITION | VERTEX_COLOR | VERTEX_NORMAL | VERTEX_TEXCOORD_SIZE(0,2) 
										| VERTEX_BONEWEIGHT(2) | VERTEX_BONE_INDEX | VERTEX_USERDATA_SIZE(4);

	CMatRenderContextPtr pRenderContext( materials );

	m_pMeshRing[ 0 ] = pRenderContext->CreateStaticMesh( vertexFormat, "manipRingYZ", m_pWhite );
	CreateRingMesh( m_pMeshRing[ 0 ], flRingRadius, flInnerRadius, colorY, colorZ, M_PI * 0.75f, 32, true );

	m_pMeshRing[ 1 ] = pRenderContext->CreateStaticMesh( vertexFormat, "manipRingXZ", m_pWhite );
	CreateRingMesh( m_pMeshRing[ 1 ], flRingRadius, flInnerRadius, colorX, colorZ, M_PI * 0.25f, 32, true );

	m_pMeshRing[ 2 ] = pRenderContext->CreateStaticMesh( vertexFormat, "manipRingXY", m_pWhite );
	CreateRingMesh( m_pMeshRing[ 2 ], flRingRadius, flInnerRadius, colorX, colorY, M_PI * 0.25f, 32, true );

	m_pMeshRingSelected = pRenderContext->CreateStaticMesh( vertexFormat, "manipRingSelected", m_pWhite );
	CreateRingMesh( m_pMeshRingSelected, flRingRadius, flInnerRadius, selectionColor, selectionColor, 0, 32, false );

}


//-----------------------------------------------------------------------------
// Purpose: Destroy the static meshes created for use in rendering the 
// manipulator
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::DestroyRingMeshes()
{
	CMatRenderContextPtr pRenderContext( materials );

	pRenderContext->DestroyStaticMesh( m_pMeshRing[ 0 ] );
	pRenderContext->DestroyStaticMesh( m_pMeshRing[ 1 ] );
	pRenderContext->DestroyStaticMesh( m_pMeshRing[ 2 ] );
	pRenderContext->DestroyStaticMesh( m_pMeshRingSelected );
}


//-----------------------------------------------------------------------------
// Purpose: Draw the specified plane selection ring, checking to see if it is 
// the currently selected plane, and drawing the highlighted version if so.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::DrawRingMesh( CMatRenderContextPtr &pRenderContext, TranslateContriaint_t plane, const RadianEuler &rotation, const Vector &offset )
{
	if ( plane < TC_PLANE_YZ || plane > TC_PLANE_XY )
		return;

	matrix3x4_t localMatrix;
	matrix3x4_t scaleMatrix;
	AngleMatrix( rotation, offset, localMatrix );
	SetScaleMatrix( m_flManipWorldRadius, m_flManipWorldRadius, m_flManipWorldRadius, scaleMatrix );

	pRenderContext->PushMatrix();
	pRenderContext->MultMatrix( scaleMatrix );
	pRenderContext->MultMatrix( localMatrix );
	pRenderContext->MultMatrix( m_AxesMatrix );

	pRenderContext->Bind( m_pWhite );
	if ( m_ConstraintTranslateType == plane )
	{
		m_pMeshRingSelected->Draw();
	}
	else
	{
		m_pMeshRing[ plane - TC_PLANE_YZ ]->Draw();
	}

	pRenderContext->PopMatrix();
}

void CIFMTransformManipulator::Render3DOverlay()
{
	if ( m_bAxesVisible )
	{
		int w, h;
		m_pParent->GetSize( w, h );
		Vector2D mid( w * 0.5f, h * 0.5f );

		// If in plot point mode and doing a constrained translation the manipulation needs
		// to be sized based on the location of the selected position instead of the pivot.
		Vector world0;
		if ( m_DragMode == DRAG_ORIENTATION )
		{
			world0 = m_vecSavedPivotWorldSpace;
		}
		else
		{
			world0 = m_pViewPortArea->GetPivotPointWorldSpace();
		}

		Vector worldX( world0.x + 1.0f, world0.y, world0.z );
		Vector worldY( world0.x, world0.y + 1.0f, world0.z );
		Vector worldZ( world0.x, world0.y, world0.z + 1.0f );

		const VMatrix &worldToScreen = g_pMovieMaker->GetCachedWorldToScreenMatrix();
		Vector screen0, screenX, screenY, screenZ;
		worldToScreen.V3Mul( world0, screen0 );
		worldToScreen.V3Mul( worldX, screenX );
		worldToScreen.V3Mul( worldY, screenY );
		worldToScreen.V3Mul( worldZ, screenZ );

		Vector2D screen0_2D = screen0.AsVector2D() * mid; // + mid
		Vector2D screenX_2D = screenX.AsVector2D() * mid; // + mid
		Vector2D screenY_2D = screenY.AsVector2D() * mid; // + mid
		Vector2D screenZ_2D = screenZ.AsVector2D() * mid; // + mid

		float distXsqr = screen0_2D.DistToSqr( screenX_2D );
		float distYsqr = screen0_2D.DistToSqr( screenY_2D );
		float distZsqr = screen0_2D.DistToSqr( screenZ_2D );
		float dist = sqrt( distXsqr + distYsqr + distZsqr );


		m_flManipWorldRadius = SFM_MANIPULATOR_RADIUS / dist;
		float flAxisRadis = m_flManipWorldRadius * 0.05f;
		float flSelectedAxisRadius = m_flManipWorldRadius *  0.1f;

		CMatRenderContextPtr pRenderContext( materials );

		// Draw the rings which display the area that can be used to perform a planar drag.
		const float flOffsetDist = m_flManipWorldRadius * SFM_PLANAR_DRAG_RADIUS_FRACTION * 2.0f;
		DrawRingMesh( pRenderContext, TC_PLANE_YZ, RadianEuler( 0, 0.5f * M_PI, 0 ), Vector( 0, flOffsetDist, flOffsetDist ) );
		DrawRingMesh( pRenderContext, TC_PLANE_XZ, RadianEuler( 0.5f * M_PI, 0, 0 ), Vector( flOffsetDist, 0, flOffsetDist ) );
		DrawRingMesh( pRenderContext, TC_PLANE_XY, RadianEuler( 0, 0, 0 ),			 Vector( flOffsetDist, flOffsetDist, 0 ) );

		{
			// z
			pRenderContext->PushMatrix();
			pRenderContext->MultMatrix( m_AxesMatrix );
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
			float r = ( m_ConstraintTranslateType == TC_AXIS_Z ) ? flSelectedAxisRadius : flAxisRadis;
			Color activeColor = ( m_ConstraintTranslateType == TC_AXIS_Z ) ? MANIPULATORCOLOR_SELECTED : MANIPULATORCOLOR_Z;
			CreateArrowMesh( pMesh, m_flManipWorldRadius, 0.5f * r, m_flManipWorldRadius * 0.25f, r, activeColor, 8 );
			pMesh->Draw();
			pRenderContext->PopMatrix();
		}

		{
			// y
			pRenderContext->PushMatrix();
			matrix3x4_t rotx;
			AngleMatrix( RadianEuler( -0.5f * M_PI, 0, 0 ), vec3_origin, rotx );
 			pRenderContext->MultMatrix( rotx );
			pRenderContext->MultMatrix( m_AxesMatrix );
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
			float r = ( m_ConstraintTranslateType == TC_AXIS_Y ) ? flSelectedAxisRadius : flAxisRadis;
			Color activeColor = ( m_ConstraintTranslateType == TC_AXIS_Y ) ? MANIPULATORCOLOR_SELECTED :MANIPULATORCOLOR_Y;
			CreateArrowMesh( pMesh, m_flManipWorldRadius, 0.5f * r, m_flManipWorldRadius * 0.25f, r, activeColor, 8 );
			pMesh->Draw();
			pRenderContext->PopMatrix();
		}

		{
			// x
			pRenderContext->PushMatrix();
			matrix3x4_t roty;
			AngleMatrix( RadianEuler( 0, 0.5f * M_PI, 0 ), vec3_origin, roty );
			pRenderContext->MultMatrix( roty );
			pRenderContext->MultMatrix( m_AxesMatrix );
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pWhite );
			float r = ( m_ConstraintTranslateType == TC_AXIS_X ) ? m_flManipWorldRadius * 0.1f : m_flManipWorldRadius * 0.05f;
			Color activeColor = ( m_ConstraintTranslateType == TC_AXIS_X ) ? MANIPULATORCOLOR_SELECTED : MANIPULATORCOLOR_X;
			CreateArrowMesh( pMesh, m_flManipWorldRadius, 0.5f * r, m_flManipWorldRadius * 0.25f, r, activeColor, 8 );
			pMesh->Draw();
			pRenderContext->PopMatrix();
		}
	}

	if ( m_pArcBallHelper->IsVisible() )
	{
		m_pArcBallHelper->Render();
	}
}

void CIFMTransformManipulator::OnThink()
{
	int x, y;

	float mx, my;
	GetNormalizedMouse( mx, my );

	m_flDelta[ 0 ] = mx - (float)m_nDragPos[ 0 ];
	m_flDelta[ 1 ] = my - (float)m_nDragPos[ 1 ];

	bool bAltDown = (input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT));
	bool bCtrlDown = (input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RALT));

	switch ( m_DragMode )
	{
	default:
		break;
	case DRAG_TRANSLATE:
		{
			m_nDragPos[ 0 ] = mx;
			m_nDragPos[ 1 ] = my;

			int ctrlDown = input()->IsKeyDown( KEY_LCONTROL )	||  input()->IsKeyDown( KEY_RCONTROL );
			if ( !ctrlDown )
			{
				GetPos( x, y );
				SetPos( x + m_flDelta[ 0 ], y + m_flDelta[ 1 ] );
			}
			OnContinueDrag();
		}
		break;
	case DRAG_PIVOT:
		{
			m_nDragPos[ 0 ] = mx;
			m_nDragPos[ 1 ] = my;
			OnContinueDrag();
		}
		break;
	case DRAG_PLANAR_ROTATION:
		{
			int sx = mx, sy = my;
			m_pParent->LocalToScreen( sx, sy );
			ScreenToLocal( sx, sy );
			float flNewAngle = GetRotationAngleFromMousePos( sx, sy );
			float flDelta = flNewAngle - m_flPlanarRotation;
			m_flPlanarRotation = flNewAngle;

			// Bound the delta to the -PI to PI range
			flDelta -= ( ( flDelta >  M_PI_F ) ? 2.0f * M_PI_F : 0 );
			flDelta += ( ( flDelta < -M_PI_F ) ? 2.0f * M_PI_F : 0 );

			// Apply the delta to the total offset and bound the total offset to the -2*PI to 2*PI range
			m_flPlanarRotationOffset += flDelta;
			m_flPlanarRotationOffset -= ( ( m_flPlanarRotationOffset > (  2.0f * M_PI_F ) ) ? 2.0f * M_PI_F : 0 );
			m_flPlanarRotationOffset += ( ( m_flPlanarRotationOffset < ( -2.0f * M_PI_F ) ) ? 2.0f * M_PI_F : 0 );

			OnContinueDrag();
		}
		break;
	case DRAG_ORIENTATION:
		{
			m_nDragPos[ 0 ] = mx;
			m_nDragPos[ 1 ] = my;
			OnContinueDrag();
		}
		break;
	}

	m_bOldAltDown = bAltDown;
	m_bOldCtrlDown = bCtrlDown;
}

void CIFMTransformManipulator::AdjustColor( Color& clr, int mode )
{
	bool bIsBeingDragged = m_DragMode != DRAG_NONE;

	if ( !bIsBeingDragged )
	{
		int mx, my;
		input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );
		int checkDrag = GetDragModeForMouse( mx, my );
		if ( mode != checkDrag )
		{
			clr[ 3 ] *= 0.75f;
		}
	}
	else
	{
		clr[ 3 ] *= 0.3f;
	}

	if ( ( !m_nAllowableManipulations ) || ( mode == DRAG_PIVOT && !AllowPivotOffset() ) )
	{
		int avg = clr[ 0 ] + clr[ 1 ] + clr[ 2 ];
		avg *= 0.3333f;
		clr[ 0 ] = clr[ 1 ] = clr[ 2 ] = avg;
	}
}

AxisSet_t CIFMTransformManipulator::GetCurrentAxes()
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	int dragType = GetDragModeForMouse( mx, my );

	if ( dragType == DRAG_TRANSLATE || dragType == DRAG_ORIENTATION )
	{
		if ( m_DragMode != DRAG_NONE )
		{
			return m_OriginalAxes;
		}
		return GetAxesForKeys( false );
	}

	return NoAxes;
}


AxisSet_t CIFMTransformManipulator::GetAxesForKeys( bool checkConstraintMode )
{
	int shiftDown = input()->IsKeyDown( KEY_LSHIFT )	||  input()->IsKeyDown( KEY_RSHIFT );
	int ctrlDown = input()->IsKeyDown( KEY_LCONTROL )	||  input()->IsKeyDown( KEY_RCONTROL );
	int altDown = input()->IsKeyDown( KEY_LALT )		||  input()->IsKeyDown( KEY_RALT );
	
	AxisSet_t whichAxes = NoAxes;
	if ( shiftDown )
	{
		if ( ctrlDown )
		{
			whichAxes = WorldAxes;
		}
		else if ( altDown )
		{
			whichAxes = CameraAxes;
		}
		else
		{
			whichAxes = BodyAxes;
		}
	}

	// Only show/allow constraints if the mouse is over the drag manipulator UI in some fashion
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	int dragType = m_DragMode;
	if ( dragType == DRAG_NONE )
	{
		dragType = GetDragModeForMouse( mx, my );
	}

	if ( ( dragType == DRAG_NONE ) || ( dragType == DRAG_PIVOT ) )
	{
		whichAxes = NoAxes;
	}

	// If a drag mode isn't set, then set one if we are holding down any modifier keys and are hovering over 
	//  either the translate or the orientation/arcball controller regions
	if ( checkConstraintMode )
	{
		if ( ( m_ConstraintLockMode == CLM_NONE ) && shiftDown )
		{		
			if ( dragType == DRAG_ORIENTATION || dragType == DRAG_TRANSLATE )
			{
				m_ConstraintLockDragType = dragType;
				m_ConstraintLockMode = CLM_TRANSLATE;

				if ( dragType == DRAG_ORIENTATION )
				{	
					m_ConstraintLockMode = CLM_ORIENTATION;
				}
			}
			else if ( dragType == DRAG_PIVOT )
			{
				m_ConstraintLockMode = CLM_TRANSFORM_SNAP;
			}
		}
		else if ( !shiftDown )
		{
			m_ConstraintLockMode = CLM_NONE;
			m_ConstraintLockDragType = DRAG_NONE;
		}
	}

	return whichAxes;
}

void CIFMTransformManipulator::ComputeLineSizes( const Vector& vecWorldPos, const Vector& vecNormal, int nScreenSpaceMouseX, int nScreenSpaceMouseY, float *pflLength, float *pflWidth, float *pflInnerLength )
{
	Assert( pflLength );
	Assert( pflWidth );
	Assert( pflInnerLength );

#define NUM_CHECKS 4
	Vector hitPos[ NUM_CHECKS ];
	Vector probe[ NUM_CHECKS ];

	int ctrx, ctry;
	ctrx = nScreenSpaceMouseX;
	ctry = nScreenSpaceMouseY;

	m_pParent->ScreenToLocal( ctrx, ctry );

	// Figure out the radius of the 3d cross based on it's position at the pivot plane

	// Get picking rays for the center of the manipulator and right of center just before the edge of the circle of the manipulator, 
	//  then trace them against the screen facing plane at the pivot center and get the distance between the projected points to use
	//  as the arrow radius.
	probe[0].Init( ctrx, ctry, 0.0f );
	probe[1].Init( ctrx + SFM_MANIPULATOR_RADIUS + 2, ctry, 0.0f );
	probe[2].Init( ctrx + SFM_MANIPULATOR_RADIUS - SFM_PLANAR_ROTATE_RADIUS_DELTA - 10, ctry, 0.0f );
	probe[3].Init( (float)ctrx + 1.5f, ctry, 0.0f );

	int w, h;
	m_pParent->GetSize( w, h );

	for ( int p = 0; p < NUM_CHECKS; ++p )
	{
		Vector rayOrg;
		Vector rayDir;

        CreatePickingRay( probe[ p ].x, probe[ p ].y ,w, h, rayOrg, rayDir);
		Vector end;
		end = rayOrg + MAX_TRACE_LENGTH * rayDir;

		float dot = vecNormal.Dot( rayDir );
		float t = 0.0f;
		if ( fabs( dot ) != 0.0f )
		{
			t = vecNormal.Dot( vecWorldPos - rayOrg ) / dot;
		}
		hitPos[ p ] = rayOrg + rayDir * t;
	}

	Vector delta1 = hitPos[ 1 ] - hitPos[ 0 ];
	Vector delta2 = hitPos[ 2 ] - hitPos[ 0 ];
	Vector delta3 = hitPos[ 3 ] - hitPos[ 0 ];

	*pflLength = delta1.Length();
	*pflInnerLength = delta2.Length();
	*pflWidth = delta3.Length();
}

bool CIFMTransformManipulator::ShouldPaint()
{
	if ( !m_pDoc )
		return false;

	RecordingState_t rs = g_pMovieMaker->GetRecordingState();

	bool bTimeAdvancing = !m_pDoc->IsPaused();
	bool bDraggingTransformManipulator = m_DragMode != DRAG_NONE && rs == AS_RECORD;

	// Don't draw the manipulator if time is advancing, or we're scrubbing (what about single stepping?)
	if ( ( bTimeAdvancing && !bDraggingTransformManipulator ) || ( m_pDoc->IsScrubbing() && !m_pDoc->IsStepping() ) || ( m_pDoc->IsPreviewing() ) )
		return false;

	if ( !m_nAllowableManipulations )
	{
		return false;
	}
	return true;
}


bool CIFMTransformManipulator::ShouldDrawTransformModeButton()
{
	// Currently the transform mode button is only hidden when in curve editor mode
	return !m_bCurveEditMode;
}


//-----------------------------------------------------------------------------
// Purpose: Given the provided picking ray and the the specified manipulator
// position and orientation, determine which component of the manipulator the
// picking ray is intersecting and return the corresponding translation 
// constrain type.
//-----------------------------------------------------------------------------
int CIFMTransformManipulator::SelectedConstraintAxis( const Vector& org, const Vector &fwd, const Vector& pivotWorldSpace, const Vector& normal, const matrix3x4_t transformBasis ) const
{
	const float flOffsetDist = m_flManipWorldRadius * SFM_PLANAR_DRAG_RADIUS_FRACTION * 2.0f;
	const float flRingRadius = m_flManipWorldRadius * SFM_PLANAR_DRAG_RADIUS_FRACTION;
	const float flRingRadiusSq = flRingRadius * flRingRadius;

	// Intersect picking ray with plane facing camera at the old world space pivot position
	float dot = normal.Dot( fwd );
	if ( dot <= 0.0f )
		return -1;

	int constraintAxis = TC_AXIS_X;

	float t = normal.Dot( pivotWorldSpace - org ) / dot;
	Vector newPos = org + fwd * t;
	float bestDist = FLT_MAX;
	Vector bestPoint = newPos;

	Vector end;
	end = org + MAX_TRACE_LENGTH * fwd;

	Vector vaxes[3];
	MatrixGetColumn( transformBasis, 0, vaxes[ 0 ] );
	MatrixGetColumn( transformBasis, 1, vaxes[ 1 ] );
	MatrixGetColumn( transformBasis, 2, vaxes[ 2 ] );

	
	for ( int iPlane = 0; iPlane < 3; ++iPlane )
	{
		// Find the intersection of the picking ray on the plane 
		const Vector &planeNormal = vaxes[ iPlane ];
		float planeDist = planeNormal.Dot( pivotWorldSpace );
		float distToPlane = IntersectRayWithPlane( org, fwd, planeNormal, planeDist );

		if ( distToPlane > 0 )
		{
			// Calculate that actual point of intersection using the intersection distance.
			Vector pointOnPlane = org + fwd * distToPlane;
		
			// Find the center point of the selection circle
			const Vector &axisA = vaxes[ ( iPlane + 1 ) % 3 ];
			const Vector &axisB = vaxes[ ( iPlane + 2 ) % 3 ];
			Vector centerPoint = pivotWorldSpace + ( axisA * flOffsetDist ) + ( axisB * flOffsetDist );

			// Test distance of the intersection point from the center 
			// point and determine if it is within the selection radius.
			float distOnPlaneSq = centerPoint.DistToSqr( pointOnPlane );

			if ( distOnPlaneSq < flRingRadiusSq )
			{				
				return iPlane + TC_PLANE_YZ;
			}
		}
	}

	Vector pos = pivotWorldSpace;

	for ( int axis = 0; axis < 3; ++axis )
	{
		Vector endpoint;
		Vector dir = vaxes[ axis ];
		endpoint = pos + dir * 32.0f;

		float t1 = 0.0f;
		float t2 = 0.0f;

		Vector s1, s2;

		if ( CalcLineToLineIntersectionSegment( org, end, pos, endpoint, &s1, &s2, &t1, &t2 ) )
		{
			Vector delta = s2 - s1;
			float dist = delta.LengthSqr();

			if ( dist < bestDist )
			{
				bestDist = dist;
				bestPoint = s2;
				constraintAxis = axis;
			}
		}
	}

	return constraintAxis;
}


void CIFMTransformManipulator::Paint()
{
	VPROF_BUDGET( "CIFMTransformManipulator::Paint", "SFM" );

	if ( !ShouldPaint() )
		return;

	int w, h;
	GetSize( w, h );

	// TODO - this should really happen automatically for *every* vgui panel before Paint and PaintBackground
	CPushPopScissorRect pushPopScissorRect( m_pViewPortArea );

	BaseClass::Paint();

	bool bUpdateCLM = true;
	switch ( m_DragMode )
	{
	default:
		break;
	case DRAG_TRANSLATE:
		bUpdateCLM = false;
		break;
	}

	AxisSet_t whichAxes = GetAxesForKeys( bUpdateCLM );

	bool bIsBeingDragged = m_DragMode != DRAG_NONE;

	int midx = w >> 1;
	int midy = h >> 1;

	int sx, sy;
	sx = midx;
	sy = midy;
	LocalToScreen( sx, sy );

	Color manipulatorColor = MANIPULATORCOLOR();
	Color manipulatorDisabled = MANIPULATORCOLORDISABLED();
	manipulatorColor[ 3 ] = 120;
	manipulatorDisabled[ 3 ] = 120;

	TransformWriteMode_t transformMode = g_pChannelRecordingMgr->GetTransformWriteMode();

	if ( ( m_DragMode != DRAG_TRANSLATE ) && ( m_ConstraintLockMode != CLM_TRANSLATE ) )
	{
		Color clr = manipulatorColor;
		if ( !( m_nAllowableManipulations & TM_ALLOW_ORIENTATION ) && ( transformMode == TRANSFORM_WRITE_MODE_OVERWRITE ) )
		{
			clr = manipulatorDisabled;
		}

		AdjustColor( clr, DRAG_PLANAR_ROTATION );

		DrawRing( m_pWhite, sx, sy, m_nRadius - SFM_PLANAR_ROTATE_RADIUS_DELTA, m_nRadius, 32, clr, clr );

		clr = manipulatorColor;
		AdjustColor( clr, DRAG_PIVOT );
	
		DrawRingHandle( m_pWhite, sx, sy, (float)m_nRadius - 0.1f, (float)m_nRadius + 6.0f, 6, 175, 185, 18, clr, clr );			

		if ( ShouldDrawTransformModeButton() )
		{
			vgui::IImage *pToggleImage = m_ModeImages.GetImage( transformMode );
			if ( pToggleImage )
			{
				pToggleImage->SetPos( w - SFM_TRANSFORM_MODE_BUTTON_X, SFM_TRANSFORM_MODE_BUTTON_Y );
				pToggleImage->Paint();
			}			
		}
	}

	if ( m_DragMode == DRAG_PLANAR_ROTATION )
	{
		float ghostArc = 0.5f;
		float thumbArc = 2.0f;

		Color outer = manipulatorColor;
		Color inner = manipulatorColor;
		
		inner[ 3 ] = 200;
		outer[ 3 ] = 255;

		AdjustColor( inner, DRAG_PLANAR_ROTATION );
		AdjustColor( outer, DRAG_PLANAR_ROTATION );

		int radius = m_nRadius;

		DrawRingPart( m_pWhite, sx, sy, 
			radius - SFM_PLANAR_ROTATE_RADIUS_DELTA - 2, radius + 2, 
			RAD2DEG( m_flPlanarRotationStart ) - ghostArc, RAD2DEG( m_flPlanarRotationStart ) + ghostArc, 4, 
			Color( 255, 255, 255, 31 ), Color( 255, 255, 255, 96 ) );
		DrawRingPart( m_pWhite, sx, sy, 
			radius - SFM_PLANAR_ROTATE_RADIUS_DELTA - 2, radius + 2, 
			RAD2DEG( m_flPlanarRotation ) - thumbArc, RAD2DEG( m_flPlanarRotation ) + thumbArc, 8, 
			inner, outer );
	}

	int translateHandleRadius = SFM_TRANSLATEHANDLE_RADIUS;
	int translateHandleRadiusInset = translateHandleRadius - 1;

	int translateAlpha = 192;
	matrix3x4_t boneToWorld;
	SetIdentityMatrix( boneToWorld );

	// Use orientation of the primary context when displaying the manipulator for local space.
	LogPreview_t *lp = g_pMovieMaker->GetAnimationSetController()->GetPrimaryTransformContext();
	Context_t *ctx = lp ? lp->m_pTransformContext : NULL;
	if ( ctx )
	{
		if ( ctx->m_hDrag )
		{
			ctx->m_hDrag->GetAbsTransform( boneToWorld );
		}
	}

	matrix3x4_t viewtoworld;
	SetIdentityMatrix( viewtoworld );
	m_pDoc->GetCameraTransform( viewtoworld );

	QAngle ang;
	Vector pos;

	float flLineLength = 32.0f;
	float flLineLengthInner = 32.0f;
	float flLineRadius = 2.0f;

	Vector normal;
	MatrixGetColumn( viewtoworld, 0, normal );

	Vector vecPivotWorldSpace = m_pViewPortArea->GetPivotPointWorldSpace();

	
	// Update the saved pivot position so that it stays in the same location relative to the camera
	matrix3x4_t savedWorldToView;
	matrix3x4_t viewOffset;
	Vector offsetPivotWorldSpace;
	MatrixInvert( m_CameraToWorld, savedWorldToView );
	MatrixMultiply( viewtoworld, savedWorldToView, viewOffset );
	Vector3DMultiplyPosition( VMatrix( viewOffset ), m_vecSavedPivotWorldSpace, offsetPivotWorldSpace );


	if ( m_DragMode == DRAG_ORIENTATION )
	{
		ComputeLineSizes( offsetPivotWorldSpace, normal, sx, sy, &flLineLength, &flLineRadius, &flLineLengthInner );
	}
	else
	{
		ComputeLineSizes( vecPivotWorldSpace, normal, sx, sy, &flLineLength, &flLineRadius, &flLineLengthInner );
	}


	matrix3x4_t matrix;

	// Draw the axes instead
	switch ( whichAxes )
	{
	default:
	case NoAxes:
	case CameraAxes:
		{
			MatrixCopy( viewtoworld, matrix );
		}
		break;
	case BodyAxes:
		{
			MatrixCopy( boneToWorld, matrix );
		}
		break;
	case WorldAxes:
		{
			SetIdentityMatrix( matrix );
		}
		break;
	}

	// Override position with the pivot position instead
	if ( m_DragMode == DRAG_ORIENTATION )
	{
		MatrixSetColumn( offsetPivotWorldSpace, 3, matrix );
	}
	else
	{
		MatrixSetColumn( vecPivotWorldSpace, 3, matrix );
	}


	float fx, fy;
	GetNormalizedMouse( fx, fy, false );

	Vector org, fwd;
	GetTraceForMouse( fx, fy, org, fwd );

	// See if mouse is over drag handle
	if ( ctx && 
		 ( whichAxes != NoAxes ) && 
		 m_bWouldTranslate && 
		 ( m_ConstraintLockMode == CLM_TRANSLATE ) && 
		 !bIsBeingDragged )
	{
		translateAlpha = 100;


		// Now figure out which axis to highlight
		int constraintAxis = SelectedConstraintAxis( org, fwd, vecPivotWorldSpace, normal, matrix );

		if ( constraintAxis >= 0 )
		{
			m_ConstraintTranslateType = static_cast< TranslateContriaint_t >( constraintAxis );
		}

		m_bAxesVisible = !m_bForceHide;
		m_AxesMatrix = matrix;
	}
	else
	{
		m_bAxesVisible = false;

		if ( ( m_DragMode == DRAG_NONE || m_DragMode == DRAG_PIVOT ) && m_ConstraintLockMode != CLM_ORIENTATION )
		{
			Color clr( 0, 0, 0, translateAlpha );
			if ( !( m_nAllowableManipulations & TM_ALLOW_TXFORM ) )
			{
				clr[ 3 ] = MANIPULATOR_DISABLED_ALPHA;
			}
			AdjustColor( clr, DRAG_TRANSLATE );

			surface()->DrawSetColor( clr );
			surface()->DrawOutlinedRect( midx - translateHandleRadius, midy - translateHandleRadius, midx + translateHandleRadius, midy + translateHandleRadius );

			clr = Color( 255, 255, 0, translateAlpha );
			if ( !( m_nAllowableManipulations & TM_ALLOW_TXFORM ) )
			{
				clr = Color( 100, 100, 100, MANIPULATOR_DISABLED_ALPHA );
			}

			AdjustColor( clr, DRAG_TRANSLATE );

			surface()->DrawSetColor( clr );
			surface()->DrawFilledRect( midx - translateHandleRadiusInset, midy - translateHandleRadiusInset, midx + translateHandleRadiusInset, midy + translateHandleRadiusInset );			
		}
	}
	
	m_pArcBallHelper->Init( matrix, viewtoworld, flLineLengthInner, flLineRadius );

	if ( m_ConstraintLockMode == CLM_ORIENTATION || m_DragMode == DRAG_ORIENTATION )
	{
		m_pArcBallHelper->SetVisible( !m_bForceHide );
	}
	else
	{
		m_pArcBallHelper->SetVisible( false );
	}

	m_pArcBallHelper->Update( whichAxes, org, fwd );
}

int CIFMTransformManipulator::DetermineAllowableManipulations()
{
	int nAllowable = 0;

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();
	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *lp = selectedControls[ i ];

		// Determine if the context can actually be manipulated given the current state
		nAllowable |= GetAllowableManipulationsForControl( lp );
		
		// If all flags are set, early out
		if ( nAllowable == TM_ALLOW_ANY )
			break;
	}

	// Disable drag ops if mousewaving on the underlying viewport
	if ( m_pViewPortArea->IsMouseWaving() )
	{
		nAllowable = 0;
	}

	return nAllowable;
}


int CIFMTransformManipulator::GetAllowableManipulationsForControl( const LogPreview_t *lp ) const
{
	if ( !lp->m_hControl )
		return 0;

	Context_t *ctx = lp->m_pTransformContext;
	if ( !ctx )
		return 0;

	// Don't manipulate child if parent is already being manipulated,
	// otherwise the result of the manipulation is doubled.
	if ( ctx->m_bHasAncestorsBeingManipulated && !AllowAncestorManipulation() )
		return 0;

	// Are any components of the context's target selected?
	if ( lp->m_nComponentFlags == 0 ) 
		return 0;

	// Don't allow manipulation of a context which is an ancestor of the dag defining the 
	// current view as this will change the view and result in an accelerating manipulation.
	CDmeDag *pCameraOrLight = m_pDoc->GetCurrentCameraOrLight();
	if ( ctx->m_hDrag->StepsToChild( pCameraOrLight ) != -1 )
		return 0;

	int nAllowable = 0;
	nAllowable |= ( ( lp->m_nComponentFlags & TRANSFORM_COMPONENT_POSITION ) > 0 ) ? TM_ALLOW_TXFORM	  : 0;
	nAllowable |= ( ( lp->m_nComponentFlags & TRANSFORM_COMPONENT_ROTATION ) > 0 ) ? TM_ALLOW_ORIENTATION : 0;
	

	return nAllowable;
}

void CIFMTransformManipulator::GetNormalizedMouse( float& mx, float &my, bool virtualPos )
{
	int mouseNow[ 2 ];

	if ( virtualPos )
	{	
		int realMousePos[ 2 ];
		input()->GetCursorPos( realMousePos[ 0 ], realMousePos[ 1 ] );
		input()->SetCursorPos( m_nClickPos[ 0 ], m_nClickPos[ 1 ]);
	
		m_nVirtualPos[ 0 ] += realMousePos[ 0 ] - m_nClickPos[ 0 ];
		m_nVirtualPos[ 1 ] += realMousePos[ 1 ] - m_nClickPos[ 1 ];

		mouseNow[ 0 ] = m_nVirtualPos[ 0 ];
		mouseNow[ 1 ] = m_nVirtualPos[ 1 ];
	}
	else
	{
		input()->GetCursorPos( mouseNow[ 0 ], mouseNow[ 1 ] );
	}

	m_pParent->ScreenToLocal( mouseNow[ 0 ], mouseNow[ 1 ] );

	bool bShouldNormalize = false;
	switch ( m_DragMode )
	{
	default:
		break;
	case DRAG_NONE:
		{
			m_nDragPos[ 0 ] = m_nDragStart[ 0 ] = mouseNow[ 0 ];
			m_nDragPos[ 1 ] = m_nDragStart[ 1 ] = mouseNow[ 1 ];
			m_nClickOffset[ 0 ] = m_nClickOffset[ 1 ] = 0;
		}
		break;
	case DRAG_PLANAR_ROTATION:
	case DRAG_ORIENTATION:
		{
			bShouldNormalize = true;
		}
		break;
	}

	float m[ 2 ];
	for ( int i = 0; i < 2; ++i )
	{
		if ( bShouldNormalize )
		{
			m[ i ] = (float)mouseNow[ i ] - (float)m_nDragStart[ i ];
			m[ i ] *= sfm_txformsensitivity.GetFloat();
			m[ i ] += (float)m_nDragStart[ i ];
		}
		else
		{
			m[ i ] = (float)mouseNow[ i ];
		}
	}

	mx = m[ 0 ];
	my = m[ 1 ];
}


void CIFMTransformManipulator::GetTimeSelectionParams( DmeLog_TimeSelection_t& params ) const
{
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	params.SetRecordingMode( RECORD_ATTRIBUTESLIDER );
	params.m_flIntensity = 1.0f;

	if ( m_DragMode == DRAG_ORIENTATION || m_DragMode == DRAG_PLANAR_ROTATION || m_bTranslatingAroundCamera )
	{
		params.m_bManipulateInFalloff = m_bManipulateInFalloff;
	}
}


bool CIFMTransformManipulator::ShowHandlesDragging() const
{
	// Show the handles while dragging if the rotation mode is wave.
	return m_DragMode == DRAG_PIVOT;
}


void CIFMTransformManipulator::AbortDrag()
{
	input()->SetMouseCapture( 0 );

	if ( m_DragMode == DRAG_NONE )
		return;

	g_pMovieMaker->SetTransformBeingDragged( false );
	m_ActiveChannels.RemoveAll();

	// Unfreeze the work camera before aborting the drag so that the undo will work properly.
	{
		CEnableUndoScopeGuard undosg;
		m_pDoc->UnFreezeWorkCamera();
	}

	if ( m_bCurveEditMode )
	{
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{
			pGraphEditor->AbortOperation();
		}
	}
	else if ( m_bUseLayerRecording )
	{
		g_pChannelRecordingMgr->CancelLayerRecording();
	}
	m_bUseLayerRecording = false;

	m_pArcBallHelper->EndDrag();

	m_DragMode = DRAG_NONE;

	m_pDoc->SetShowTransformManipulatorDepthPlane( false );
}


void CIFMTransformManipulator::OnStartDrag()
{
	g_pMovieMaker->SetTransformBeingDragged( true );

	if ( m_bCurveEditMode )
	{
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{	
			DmeTime_t keyTime = m_pDoc->GetTime();
			pGraphEditor->StartOperation();
		}
	}
	else if ( m_bUseLayerRecording )
	{
		DmeLog_TimeSelection_t params;
		GetTimeSelectionParams( params );
		g_pChannelRecordingMgr->StartModificationLayer( &params, true );
		g_pChannelRecordingMgr->StartLayerRecording( "Manipulate Transform" );
	}

	m_pDoc->FreezeWorkCamera();

	g_pMovieMaker->GetAnimationSetController()->UpdateTransforms( true, true );
	g_pMovieMaker->GetAnimationSetController()->ComputeContextsAncestorBeingManipulated();
//	m_pViewPortArea->UpdatePathPoints();

	m_pDoc->GetCameraTransform( m_CameraToWorld );

	Vector pivot = m_pViewPortArea->GetPivotPointWorldSpace();
	m_vecSavedPivotWorldSpace = pivot;

	Vector campos;
	MatrixGetColumn( m_CameraToWorld, 3, campos );
	// How "big" is the offset between the camera and the pivot, use that to scale how fast the depth changes
	Vector delta = campos - m_vecSavedPivotWorldSpace;
	float flDepthScale = max( 0.001f, delta.Length() / 400.0 );

	m_nDragStart[ 0 ] = m_nDragPos[ 0 ];
	m_nDragStart[ 1 ] = m_nDragPos[ 1 ];
	m_bOldAltDown = (input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT));
	m_bOldCtrlDown = (input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL));
	bool bShiftDown = (input()->IsKeyDown(KEY_LSHIFT) || input()->IsKeyDown(KEY_RSHIFT));
	m_flDragLastTime = enginetools->GetRealTime();
	m_vLatchedCameraFwd.Init();
	m_bTranslatingAroundCamera = false;
	// Don't allow the new camera stuff if either ctrl or shift was held down on click
	m_bAllowCameraLookAtAndSurfaceSnapModes = ( !m_bOldCtrlDown && !bShiftDown );

	m_manipContext.m_nLatchMouse[ 0 ] = m_nDragPos[ 0 ];
	m_manipContext.m_nLatchMouse[ 1 ] = m_nDragPos[ 1 ];
	m_manipContext.m_nLatchVirtualPos[ 0 ] = m_nVirtualPos[ 0 ];
	m_manipContext.m_nLatchVirtualPos[ 1 ] = m_nVirtualPos[ 1 ];
	m_manipContext.m_AccumulatedDepthChange.Init();
	m_manipContext.m_PreviousDepthChange.Init();
	m_manipContext.m_flDepthScale = flDepthScale;


	// Clear the drag delta time history so that times from the last drag 
	// operation are not averaged in at the start the new drag operation.
	for ( int i = 0; i < DRAG_DT_HISTORY_COUNT; ++i )
	{
		m_flDragDtHistory[ i ] = -1.0f;
	}

	// Get the current transform write mode from the recording manager. The channels
	// that will be written to are dependent on the write mode in some cases.
	TransformWriteMode_t transformMode = g_pChannelRecordingMgr->GetTransformWriteMode();

	// Fill in list of channels being manipulated based on dragging mode
	m_ActiveChannels.RemoveAll();

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();
	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *lp = selectedControls[ i ];

		// Determine if the context can actually be manipulated given the current state
		if ( GetAllowableManipulationsForControl( lp ) == 0 )
			continue;

		if ( m_bUseLayerRecording || m_bCurveEditMode )
		{
			if ( lp->m_hChannels[ LOG_PREVIEW_POSITION ] )
			{
				m_ActiveChannels.AddToTail( ModifyChannel( lp->m_hChannels[ LOG_PREVIEW_POSITION ], lp->GetLogComponentFlagsForChannel( LOG_PREVIEW_POSITION ) ) );
			}
			bool bIsRotationDragMode = ( m_DragMode == DRAG_PLANAR_ROTATION ) || ( m_DragMode == DRAG_ORIENTATION );
			// write to the rotation if dragging rotation or dragging position and in overwrite mode
			if ( lp->m_hChannels[ LOG_PREVIEW_ORIENTATION ] && ( bIsRotationDragMode || transformMode == TRANSFORM_WRITE_MODE_OVERWRITE ) )
			{
				m_ActiveChannels.AddToTail( ModifyChannel( lp->m_hChannels[ LOG_PREVIEW_ORIENTATION ], lp->GetLogComponentFlagsForChannel( LOG_PREVIEW_ORIENTATION ) ) );
			}
		}
	}

	if ( m_bUseLayerRecording || m_bCurveEditMode )
	{
		if ( !m_ActiveChannels.Count() )
		{	// This will abort the drag
			AbortDrag();
			return;
		}

		CUtlVector< DmElementHandle_t > manipulatorChannels;
		for ( int check = 0; check < m_ActiveChannels.Count(); ++check )
		{
			CDmeChannel *ch = m_ActiveChannels[ check ].m_pChannel;
			Assert( ch );
			if ( ch == NULL )
				continue;

			if ( m_bUseLayerRecording )
			{
				g_pChannelRecordingMgr->AddChannelToRecordingLayer( ch, m_ActiveChannels[ check ].m_nComponentFlags, m_pDoc->GetCurrentMovie(), m_pDoc->GetCurrentShot() );
				g_pChannelRecordingMgr->SetPresetValue( ch, NULL, NULL );
			}
			manipulatorChannels.AddToTail( ch->GetHandle() );
		}
		m_pDoc->SetTransformManipulatorChannels( manipulatorChannels );
	}
}

void CIFMTransformManipulator::SwitchToWorkCameraAndSnapCamera()
{
	Assert( m_pDoc );
	if ( !m_pDoc->IsWorkCameraActive() )
	{
		CDmAttribute *pFOVXAttr = NULL, *pFOVYAttr = NULL;
		m_pDoc->GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
		CDmeCamera *pWorkCamera = m_pDoc->GetWorkCamera();
		if ( pWorkCamera )
		{
			pWorkCamera->GetTransform()->SetTransform( m_CameraToWorld );
			if ( pFOVXAttr )
			{
				pWorkCamera->SetFOVx( pFOVXAttr->GetValue< float >() );
			}
			m_pDoc->SetWorkCameraActive( true );
		}
	}
	SnapCamera( false, true );
}

void CIFMTransformManipulator::ApplyMouseDeltaAsCameraRotation( float dx, float dy )
{
	float flRotateSpeed = sfm_rotatespeed.GetFloat();

	float pitch = dy * flRotateSpeed;
	float yaw = -dx * flRotateSpeed;
	float roll = 0.0f;

	m_pParent->GetCameraHelper().UpdateCamera( 0.0f, 0.0f, 0.0f, pitch, yaw, roll, 0.0f );
}

Quaternion CIFMTransformManipulator::ComputeDeltaQuaternion( const Vector &v1, const Vector &v2 )
{
	Vector p1 = v1;
	Vector p2 = v2;

	p1.NormalizeInPlace();
	p2.NormalizeInPlace();

	Vector cross;
	cross = p1.Cross( p2 );
	float dot = p1.Dot( p2 );

	float sa = VectorNormalize( cross );
	float ca = dot;

	float flAngle = RAD2DEG( atan2( sa, ca ) );

	Quaternion delta;
	AxisAngleQuaternion( cross, flAngle, delta );
	return delta;
}

void CIFMTransformManipulator::RotateContext( int context, LogPreview_t *lp, const Vector &vBoneSpacePivot, const Quaternion &qDeltaRotation, float smoothDt, const CUtlVector< int > &distances, const CUtlVector< float > &distanceFactors )
{
	Quaternion deltaRot = qDeltaRotation;

	// Derive axis and angle
	float angle;
	Vector v;
	QuaternionAxisAngle( deltaRot, v, angle );

	Vector deltaPos = vBoneSpacePivot;

	// Rotate around view
	Vector rotationAxis;

	// In local rotation mode if the manipulator is using body axes, we want the relative (delta) manipulation
	// to apply to the local space of each of the transforms instead of converting the relative transform on 
	// primary selection to world space and applying that world space manipulation to all selected transforms.
	if ( ( m_RotationMode == ROTATION_MODE_LOCAL ) && ( m_OriginalAxes == BodyAxes ) )
	{
		LogPreview_t *lp = g_pMovieMaker->GetAnimationSetController()->GetPrimaryTransformContext();
		Context_t *pPrimaryContext = lp ? lp->m_pTransformContext : NULL;
		Assert( pPrimaryContext );
		if ( !pPrimaryContext )
			return;

		VectorRotate( v, pPrimaryContext->m_InitialWorldToBone, rotationAxis );
	}
	else
	{
		VectorRotate( v, lp->m_pTransformContext->m_InitialWorldToBone, rotationAxis );
	}

	// In taper rotation mode apply the distance falloff to the rotation amount
	if ( m_RotationMode == ROTATION_MODE_TAPER )
	{
		angle = angle * distanceFactors[ context ];
	}

	// Don't use the pivot in the local rotation modes
	if ( m_RotationMode != ROTATION_MODE_GLOBAL )
	{
		deltaPos = vec3_origin;
	}

	// Convert back to transform
	AxisAngleQuaternion( rotationAxis, angle, deltaRot );

	if ( m_RotationMode == ROTATION_MODE_ISOLATED )
	{
		deltaRot = ApplyIsolatedRotation( deltaRot, distances[ context ], smoothDt );
	}

	ApplyRotationToContext( deltaRot, deltaPos, lp );
}

void CIFMTransformManipulator::OnContinueDrag()
{
	Assert( m_DragMode != DRAG_NONE );
	
	// Make sure the manipulator has not lost the mouse capture. As long as the manipulator 
	// is dragging it should have the mouse capture, but there are certain lower level
	// operations such as pressing the escape key that can clear the capture, so it is reset here.
	input()->SetMouseCaptureEx( GetVPanel(), MOUSE_LEFT );

	bool bAltDown = (input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT));
	bool shiftDown = input()->IsKeyDown( KEY_LSHIFT )	||  input()->IsKeyDown( KEY_RSHIFT );
	bool ctrlDown = input()->IsKeyDown( KEY_LCONTROL )	||  input()->IsKeyDown( KEY_RCONTROL );

	bool bCameraAimMode = false;
	bool bSnapToSurfaceMode = false;

	if ( m_bAllowCameraLookAtAndSurfaceSnapModes &&
		( m_DragMode == DRAG_TRANSLATE ||
		  m_DragMode == DRAG_ORIENTATION ) )
	{
		if ( ctrlDown )
		{
			bCameraAimMode = true;
		}
		if ( shiftDown )
		{
			bSnapToSurfaceMode = true;
		}
	}

	m_bTranslatingAroundCamera = bCameraAimMode && !bSnapToSurfaceMode;

	// Finalize any previously recording layers.
	if ( m_bUseLayerRecording )
	{
		DmeLog_TimeSelection_t params;
	
		// We're going to act like we're doing an orientation
		g_pChannelRecordingMgr->UpdateTimeAdvancing( m_pDoc->IsPaused(), m_pDoc->GetTime() );
		GetTimeSelectionParams( params );
		g_pChannelRecordingMgr->UpdateRecordingTimeSelectionTimes( params );
		// Twiddling the m_bTranslatingAroundCamera flag can cause this to be enabled or disabled 
		// so we'll push the updated value into the currently active recording layer
		g_pChannelRecordingMgr->UpdateActiveLayerManipulateInFalloff( params.m_bManipulateInFalloff );
	}

	// Assume no
	m_pDoc->SetShowTransformManipulatorDepthPlane( false );

	float flCurrentTime = enginetools->GetRealTime();
	float dt = flCurrentTime - m_flDragLastTime;
	m_flDragLastTime = flCurrentTime;
	float smoothDt = CalcSmoothDt( dt );

	float mx, my;
	GetNormalizedMouse( mx, my, ( m_DragMode == DRAG_TRANSLATE ) && !bCameraAimMode );

	mx -= (float)m_nClickOffset[0];
	my -= (float)m_nClickOffset[1];

	int w, h;
	m_pParent->GetSize( w, h );
	Vector org, fwd;
	CreatePickingRay( mx, my, w, h, org, fwd );
	Vector end = org + MAX_TRACE_LENGTH * fwd;

	bool bContinue = true;
	bool first = true;

	Vector vDepthChange( 0, 0, 0 );

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();

	LogPreview_t *lp = g_pMovieMaker->GetAnimationSetController()->GetPrimaryTransformContext();
	Context_t *pPrimaryContext = lp ? lp->m_pTransformContext : NULL;

	// If the rotation mode requires it, calculate the distance
	// factor for each of the currently selected contexts.
	CUtlVector< int > distances;
	CUtlVector< float > distanceFactors;
	if ( pPrimaryContext && ( m_RotationMode == ROTATION_MODE_TAPER || m_RotationMode == ROTATION_MODE_ISOLATED ) )
	{
		CalculateDistanceFactors( pPrimaryContext, selectedControls, distances, distanceFactors );
	}

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *lp = selectedControls[ i ];
		Context_t *ctx = lp->m_pTransformContext;
		if ( !ctx )
			continue;

		// Determine if the context can actually be manipulated given the current state
		if ( GetAllowableManipulationsForControl( lp ) == 0 )
			continue;

		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
		if ( !pTransformControl )
			continue;

		Vector rotationAxisWorldSpace, rotationAxisBoneSpace;
		MatrixGetColumn( m_CameraToWorld, 0, rotationAxisWorldSpace );
		VectorRotate( rotationAxisWorldSpace, ctx->m_InitialWorldToBone, rotationAxisBoneSpace );

		Vector vecPivotBoneSpace( 0, 0, 0 );
		if ( m_vecSavedPivotWorldSpace != vec3_origin )
		{
			// Translate worldspace pivot into bone space
			Vector bonePos;
			MatrixGetColumn( ctx->m_InitialBoneToWorld, 3, bonePos );
			Vector newPivot = ( m_vecSavedPivotWorldSpace - bonePos );
			VectorRotate( newPivot, ctx->m_InitialWorldToBone, vecPivotBoneSpace );
		}

		switch ( m_DragMode )
		{
		default:
			// Nothing to do
			Assert( 0 );
			return; 
		case DRAG_TRANSLATE:
			{
				matrix3x4_t mTranslationSpace;

				Vector vWorldSpacePivot = m_vecSavedPivotWorldSpace;

				Context_t *pTranslateCtx = pPrimaryContext ? pPrimaryContext : ctx;

				switch ( m_OriginalAxes )
				{
				default:
				case NoAxes:
				case CameraAxes:
					{ 
						// Orient toward camera plane at the world space bone position
						Vector p;
						// Get bone position
						MatrixGetColumn( pTranslateCtx->m_InitialBoneToWorld, 3, p );
						// Copy camera orientation
						MatrixCopy( m_CameraToWorld, mTranslationSpace );
						// Now force bone position
						MatrixSetColumn( p, 3, mTranslationSpace );
					}
					break;
				case WorldAxes:
					{
						Vector p;
						// Get bone position
						MatrixGetColumn( pTranslateCtx->m_InitialBoneToWorld, 3, p );
						// Remove orientation
						SetIdentityMatrix( mTranslationSpace );
						// Force position
						MatrixSetColumn( p, 3, mTranslationSpace );
					}
					break;
				case BodyAxes:
					{
						// Force usage of bone local txform
						MatrixCopy( pTranslateCtx->m_InitialBoneToWorld, mTranslationSpace );
					}
					break;
				}

				Vector vDesiredWorldPosition;

				bool bNewPosIsValid = false;

				if ( bCameraAimMode || bSnapToSurfaceMode )
				{
					bNewPosIsValid = true; // We always figure out a valid position in these modes

					Vector cameraPos( 0, 0, 0 );
					Vector vpn( 0, 0, 0 );

					if ( bCameraAimMode )
					{
						bool bControlChanged = ctrlDown != m_bOldCtrlDown;
						if ( bControlChanged && ctrlDown )
						{
							// Switch to work camera and snap work camera to latched m_CameraToWorld
							SwitchToWorkCameraAndSnapCamera();
							matrix3x4_t m;
							m_pDoc->GetCameraTransform( m );
							MatrixGetColumn( m, 0, m_vLatchedCameraFwd );
							// Zero out the delta
							m_flDelta[ 0 ] = m_flDelta[ 1 ] = 0.0f;
						}
						
						// Now apply rotation
						ApplyMouseDeltaAsCameraRotation( m_flDelta[ 0 ], m_flDelta[ 1 ] );

						// Get the updated camera to world transform
						matrix3x4_t mCurrentCameraToWorld;
						m_pDoc->GetCameraTransform( mCurrentCameraToWorld );

						// Get camera position and forward vector
						MatrixPosition( mCurrentCameraToWorld, cameraPos );

						// Get the updated view plane normal
						MatrixGetColumn( mCurrentCameraToWorld, 0, vpn );

						// If just rotating, then make the object move as if the 
						//  pivot is at the camera position and we are rotating the object
						if ( m_bTranslatingAroundCamera )
						{
							// Place pivot at camera position temporarily
							vWorldSpacePivot = cameraPos;

							Quaternion deltaRot;
							deltaRot = ComputeDeltaQuaternion( m_vLatchedCameraFwd, vpn );

							// Move pivot into bone space
							Vector bonePos;
							MatrixGetColumn( ctx->m_InitialBoneToWorld, 3, bonePos );
							Vector newPivot = ( vWorldSpacePivot - bonePos );
							VectorRotate( newPivot, ctx->m_InitialWorldToBone, vecPivotBoneSpace );

							RotateContext( i, lp, vecPivotBoneSpace, deltaRot, smoothDt, distances, distanceFactors );
						}
						else
						{
							float distance = ( m_vecSavedPivotWorldSpace - cameraPos ).Length();
							// Assume object just out in front of camera
							vDesiredWorldPosition = cameraPos + vpn * distance;
						}
					}

					if ( bSnapToSurfaceMode )
					{
						Vector traceStart;
						Vector traceDir;

						if ( bCameraAimMode )
						{
							traceStart = cameraPos;
							traceDir = vpn;
						}
						else
						{
							// Use picking ray
							traceStart = org;
							traceDir = fwd;
						}

						CDmeGameModel *pGameModel = ctx->m_hDrag->FindParentDagOfType< CDmeGameModel >();

						CBaseTrace tr;
						TraceAgainstWorldAndPuppets( traceStart, traceDir, tr, pGameModel );
						vDesiredWorldPosition = tr.endpos;
					}

					// Break out early if we did a camera rotation only
					if ( m_bTranslatingAroundCamera )
						break;
				}
				else if ( m_OriginalAxes == NoAxes || m_ConstraintLockMode == CLM_NONE )
				{
					// Intersect picking ray with plane facing camera 
					// positioned at the bone's position
					Vector pos, vpn;
					MatrixGetColumn( mTranslationSpace, 0, vpn );
					MatrixGetColumn( mTranslationSpace, 3, pos );
					
					// Only mess with manipulator, etc on first transform
					if ( first )
					{
						// Holding alt causes us to move the final position point in/out of the screen along pick ray
						if ( bAltDown )
						{
							int dx = m_nDragPos[ 0 ] - m_manipContext.m_nLatchMouse[ 0 ];
							int dy = m_nDragPos[ 1 ] - m_manipContext.m_nLatchMouse[ 1 ];

							// Drive movement along vpn
							vDepthChange = vpn * m_manipContext.m_flDepthScale * (float)( dx + dy );
							m_manipContext.m_PreviousDepthChange += vDepthChange;

							// Warp the virtual mouse back to last non-depth drag position
							int mx = m_nVirtualPos[ 0 ] = m_manipContext.m_nLatchVirtualPos[ 0 ];
							int my = m_nVirtualPos[ 1 ] = m_manipContext.m_nLatchVirtualPos[ 1 ]; 

							// Use the last drag position to create a new picking ray
							m_pParent->ScreenToLocal( mx, my );
							CreatePickingRay( (float)mx - (float)m_nClickOffset[0], (float)my - (float)m_nClickOffset[1], w, h, org, fwd );
							end = org + MAX_TRACE_LENGTH * fwd;
						}
						else
						{
							m_manipContext.m_AccumulatedDepthChange += m_manipContext.m_PreviousDepthChange;
							m_manipContext.m_PreviousDepthChange.Init();

							// Update the latch mouse position, note this must get the mouse position and not use the drag 
							// position because the drag position may differ from the current mouse position if the mouse 
							// is moving, causing the depth drag to drift if the mouse is moving when alt is pressed.
							int curMx, curMy;
							input()->GetCursorPos( curMx, curMy );
							m_pParent->ScreenToLocal( curMx, curMy );
							m_manipContext.m_nLatchMouse[ 0 ] = curMx;
							m_manipContext.m_nLatchMouse[ 1 ] = curMy;

							m_manipContext.m_nLatchVirtualPos[ 0 ] = m_nVirtualPos[ 0 ];
							m_manipContext.m_nLatchVirtualPos[ 1 ] = m_nVirtualPos[ 1 ];
						}
						
						vDepthChange = m_manipContext.m_AccumulatedDepthChange + m_manipContext.m_PreviousDepthChange;
					}

					float dot = vpn.Dot( fwd );
					if ( fabs( dot ) > 0.00001f )
					{
						float distance = vpn.Dot( vWorldSpacePivot - org ) / dot;
						vDesiredWorldPosition = org + vDepthChange + fwd * distance;
						bNewPosIsValid = true;
					}
				}
				else 
				{
					Vector vaxes[ 3 ];
					Vector pos = vWorldSpacePivot;
					MatrixGetColumn( mTranslationSpace, 0, vaxes[ 0 ] );
					MatrixGetColumn( mTranslationSpace, 1, vaxes[ 1 ] );
					MatrixGetColumn( mTranslationSpace, 2, vaxes[ 2 ] );
					
					if ( ( m_ConstraintTranslateType >= 0 ) && ( m_ConstraintTranslateType < TC_AXIS_COUNT ) )
					{
						Vector endpoint;
						Vector dir = vaxes[ m_ConstraintTranslateType ];
						endpoint = pos + dir * 32.0f;

						float t1 = 0.0f;
						float t2 = 0.0f;
						Vector s1, s2;

						if ( CalcLineToLineIntersectionSegment( org, end, pos, endpoint, &s1, &s2, &t1, &t2 ) )
						{
							vDesiredWorldPosition = s2;
							bNewPosIsValid = true;
						}
					}
					else if ( ( m_ConstraintTranslateType >= TC_PLANE_YZ ) && ( m_ConstraintTranslateType < TC_PLANE_COUNT ) )
					{
						// Construct a plane with the selected normal and passing through the pivot position
						int axis = m_ConstraintTranslateType - TC_PLANE_YZ;
						Vector &planeNormal = vaxes[ axis ];
						float planeDist = planeNormal.Dot( pos );
						float flMaxDist = ( planeNormal.Dot( org ) - planeDist ) * 1000.0f;

						// Calculate the intersection of the trace ray with the plane
						float distanceToPlane = IntersectRayWithPlane( org, fwd, planeNormal, planeDist );

						// If intersection distance is reasonable just use the direct intersection, but if the picking
						// ray is nearly parallel with the plane or pointing away from the plane the distances will be 
						// huge or negative, in this case limit the distance to maximum distance which is based on the
						// distance of the origin of the picking ray from the distance.
						if ( ( distanceToPlane > 0 ) || ( distanceToPlane > flMaxDist ) )
						{
							vDesiredWorldPosition = org + fwd * distanceToPlane;
						}
						else
						{	
							// Find the point on the plane closest to the max distance point.
							Vector maxDistPoint = org + fwd * flMaxDist;
							float  distToPlane  = planeNormal.Dot( maxDistPoint ) - planeDist;
							vDesiredWorldPosition = maxDistPoint - ( planeNormal * distToPlane );
						}

						bNewPosIsValid = true;
					}
				}

				// If the new position is valid, calculate the delta translation to apply.
				if ( bNewPosIsValid )
				{				
					// Compute the translation in world space
					Vector vWorldDelta = vDesiredWorldPosition - vWorldSpacePivot;
					
					// Convert the translation vector to the parent space of the dag
					Vector vParentDelta;
					VectorRotate( vWorldDelta, ctx->m_InitialTranslationWorldToParent, vParentDelta );
								
					// Compute the final new position by adding the delta to the current bone position
					Vector vBonePosition;
					MatrixPosition( ctx->m_InitialBoneMatrix, vBonePosition );
					Vector vFinalPosition = vBonePosition + vParentDelta;

					// Construct a matrix containing the translation vector in the space of the parent parent space
					matrix3x4_t mParentTranslation;
					SetIdentityMatrix( mParentTranslation );
					PositionMatrix( vParentDelta, mParentTranslation );
								
					// Apply delta to pos
					CDisableUndoScopeGuard guard;
					CDmeTransformControl *pTranformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
					if ( pTranformControl )
					{
						pTranformControl->SetPosition( vFinalPosition );
					}

					ctx->m_hDrag->GetTransform()->SetPosition( vFinalPosition );
					pTransformControl->SetManipulationTransform( mParentTranslation );
				}
			}
			break;
	
		case DRAG_PLANAR_ROTATION:
			{
				float flAngleDelta = m_flPlanarRotationOffset;
				Vector deltaPos = vecPivotBoneSpace;
				Quaternion deltaRot = quat_identity;

				// If in local rotation mode do not apply the pivot
				if ( m_RotationMode != ROTATION_MODE_GLOBAL )
				{
					deltaPos = vec3_origin;
				}

				// In taper rotation mode apply the distance falloff to the rotation amount
				if ( m_RotationMode == ROTATION_MODE_TAPER )
				{
					flAngleDelta = flAngleDelta * distanceFactors[ i ];
				} 

				float deg = RAD2DEG( flAngleDelta );
				AxisAngleQuaternion( rotationAxisBoneSpace, deg, deltaRot );

				if ( m_RotationMode == ROTATION_MODE_ISOLATED )
				{
					deltaRot = ApplyIsolatedRotation( deltaRot, distances[ i ], smoothDt );
				}

				ApplyRotationToContext( deltaRot, deltaPos, lp );
			}
			break;
		case DRAG_ORIENTATION:
			{
				Quaternion deltaRot = quat_identity;

				if ( bCameraAimMode )
				{
					Vector cameraPos( 0, 0, 0 );
					Vector vpn( 0, 0, 0 );

					bool bControlChanged = ctrlDown != m_bOldCtrlDown;
					if ( bControlChanged && ctrlDown )
					{
						// Switch to work camera and snap work camera to latched m_CameraToWorld
						SwitchToWorkCameraAndSnapCamera();
						matrix3x4_t m;
						m_pDoc->GetCameraTransform( m );
						MatrixGetColumn( m, 0, m_vLatchedCameraFwd );
						// Zero out the delta
						m_flDelta[ 0 ] = m_flDelta[ 1 ] = 0.0f;
					}

					// Now apply rotation
					ApplyMouseDeltaAsCameraRotation( m_flDelta[ 0 ], m_flDelta[ 1 ] );

					// Get the updated camera to world transform
					matrix3x4_t mCurrentCameraToWorld;
					m_pDoc->GetCameraTransform( mCurrentCameraToWorld );

					// Get camera position and forward vector
					MatrixPosition( mCurrentCameraToWorld, cameraPos );

					// Get the updated view plane normal
					MatrixGetColumn( mCurrentCameraToWorld, 0, vpn );

					// Place pivot at camera position temporarily
					Vector vWorldSpacePivot = cameraPos;

					deltaRot = ComputeDeltaQuaternion( m_vLatchedCameraFwd, vpn );

					// Move pivot into bone space
					Vector bonePos;
					MatrixGetColumn( ctx->m_InitialBoneToWorld, 3, bonePos );
					Vector newPivot = ( vWorldSpacePivot - bonePos );
					VectorRotate( newPivot, ctx->m_InitialWorldToBone, vecPivotBoneSpace );
				}
				else
				{
					m_pArcBallHelper->GetDelta( &deltaRot );
				}

				RotateContext( i, lp, vecPivotBoneSpace, deltaRot, smoothDt, distances, distanceFactors );
			}
			break;
	case DRAG_PIVOT:
			{
				// Intersect picking ray with plane facing camera at the old world space pivot position
				Vector pos, vpn;
				MatrixGetColumn( m_CameraToWorld, 0, vpn ); // ray straight out along eyes
				MatrixGetColumn( m_CameraToWorld, 3, pos ); // world position of eye

				if ( m_bOldAltDown != bAltDown )
				{
					// Need to leave depth where it was previously moved to
					m_vecSavedPivotWorldSpace = m_pViewPortArea->GetPivotPointWorldSpace();
				}

				if ( bAltDown )
				{
					// Make sure depth plane is showing
					m_pDoc->SetShowTransformManipulatorDepthPlane( true );

					float flWorldDist = min( 10000.0f, pos.DistTo( m_pViewPortArea->GetPivotPointWorldSpace() ) );
					float flWorldUnits = ( m_flDelta[ 0 ] + m_flDelta[ 1 ] ) * dt * flWorldDist * 0.1f;
					// Drive movement along vpn
					Vector vecPivotWorldSpace = m_pViewPortArea->GetPivotPointWorldSpace() + vpn * flWorldUnits;
					Vector screen;
					// Don't drive behind minview plane!!!
					if ( !ScreenTransform( vecPivotWorldSpace, screen ) )
					{
						// Update pivot position (moving along eyes -- so just moving it closer/farther from it's last position)
						m_pViewPortArea->SetPivotPointWorldSpace( vecPivotWorldSpace );
						m_vecSavedPivotWorldSpace = vecPivotWorldSpace;

						// Make sure manipulator renders at correct location
						float x =  0.5f * screen[0] + 0.5f;
						float y = -0.5f * screen[1] + 0.5f;
						SetPosition( x, y );
						
						// Get in parent local space
						int fixx = x * (w - 1) + m_nClickOffset[ 0 ] + 0.5f;
						int fixy = y * (h - 1) + m_nClickOffset[ 1 ] + 0.5f;
						m_pParent->LocalToScreen( fixx , fixy );
						// Teleport cursor
						input()->SetCursorPos( fixx, fixy );

						// Restart "delta" mechanism
						GetNormalizedMouse( x, y );
						m_nDragPos[ 0 ] = x;
						m_nDragPos[ 1 ] = y;
					}
				}
				else if ( m_ConstraintLockMode == CLM_TRANSFORM_SNAP )
				{
					// Move the mouse to the center of the manipulator when starting pivot snapping.
					if ( !m_bPivotSnap )
					{
						int w, h;
						int mx, my;
						GetSize( w, h );
						GetPos( mx, my );
						mx = mx + ( w / 2 );
						my = my + ( h / 2 );
						m_pParent->LocalToScreen( mx, my );
						input()->SetCursorPos( mx, my );
						m_bPivotSnap = true;

						// Reset the delta offset
						float x, y;
						GetNormalizedMouse( x, y );
						m_nDragPos[ 0 ] = x;
						m_nDragPos[ 1 ] = y;
					}
					else
					{
						int mx, my;
						input()->GetCursorPos( mx, my );

						// Find the transform context nearest to the cursor location in screen space.
						m_pParent->ScreenToLocal( mx, my );
						LogPreview_t *lp = m_pParent->FindNearestControl( mx , my, SFM_PIVOT_SNAP_PIXELS, true, true, true );
						const Context_t *pTransformContext = lp ? lp->m_pTransformContext : NULL;

						// Only update the pivot if the mouse has moved so that the pivot doesn't move 
						// immediately when you press shift, but waits until the mouse moves. Note that
						// the transform is still found so that it updates and is displayed continuously.
						if ( ( abs( m_flDelta[ 0 ] ) > 0 ) || ( abs( m_flDelta[ 1 ] ) > 0  ) )
						{
							if ( pTransformContext )
							{
								const Vector &vWorldPos = pTransformContext->m_CurrentWorldPosition;
								Vector vScreenPos;
								if ( !ScreenTransform( vWorldPos, vScreenPos ) )
								{
									// Update pivot position 
									m_pViewPortArea->SetPivotPointWorldSpace( vWorldPos );
									m_vecSavedPivotWorldSpace = vWorldPos;

									// Make sure manipulator renders at correct location
									float x =  0.5f * vScreenPos[0] + 0.5f;
									float y = -0.5f * vScreenPos[1] + 0.5f;
									SetPosition( x, y );
								}	
							}
						}
					}					
				}
				else
				{
					int x, y;
					int w, h;
					GetSize( w, h );
					GetPos( x, y );

					if ( m_bPivotSnap )
					{
						// Reset the mouse position to pivot handle
						int mx = x + (w / 2) + m_nClickOffset[ 0 ];
						int my = y + (h / 2) + m_nClickOffset[ 1 ];
						m_pParent->LocalToScreen( mx, my );
						input()->SetCursorPos( mx, my );

						// Reset the delta offset
						float x, y;
						GetNormalizedMouse( x, y );
						m_nDragPos[ 0 ] = x;
						m_nDragPos[ 1 ] = y;

						m_bPivotSnap = false;	
					}
					else
					{
						float dot = vpn.Dot( fwd );
						if ( dot > 0.0f )
						{
							float distance = vpn.Dot( m_vecSavedPivotWorldSpace - org ) / dot;
							Vector pos = org + fwd * distance;
							m_pViewPortArea->SetPivotPointWorldSpace( pos );

							float x, y;
							if ( !ScreenTransformNormalized( pos, x, y ) )
							{
								SetPosition( x, y );
							}
						}
					}
				}
			}

			// For pivot we only need to enter into this loop the first time
			bContinue = false;
			break;
		}

		first = false;
	}

	// If the manipulation is being done in curve editing mode update the keys
	// on the active channels to actually apply the manipulation to the logs.
	if ( m_bCurveEditMode )
	{
		UpdateCurveEditing( false );
	}

	if ( m_DragMode != DRAG_NONE )
	{
		g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "CIFMTransformManipulator::OnContinueDrag\n" );
	}
}


void CIFMTransformManipulator::OnFinishDrag()
{
	g_pMovieMaker->SetTransformBeingDragged( false );

	// Finish the curve editing operation
	if ( m_bCurveEditMode )
	{
		UpdateCurveEditing( true );
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{
			pGraphEditor->FinishOperation();
		}
	}
	else if ( m_bUseLayerRecording )
	{
		// Finalize any previously recording layers!!!
		DmeLog_TimeSelection_t params;
		GetTimeSelectionParams( params );
		g_pChannelRecordingMgr->FinishLayerRecording( params.m_flThreshold );
		g_pMovieMaker->OnLayerRecordingFinished();
	}

	m_ActiveChannels.RemoveAll();
	m_bUseLayerRecording = false;

	m_pDoc->SetShowTransformManipulatorDepthPlane( false );
}


//-----------------------------------------------------------------------------
// Update the key values on the active curves in the graph editor which 
// correspond the the channels being manipulated.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::UpdateCurveEditing( bool bFinal )
{
	CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
	if ( ( pGraphEditor == NULL ) && ( m_pDoc == NULL ) )
		return;
	
	DmeTime_t keyTime = m_pDoc->GetTime();

	int nNumChannels = m_ActiveChannels.Count();
	CUtlVector< CDmAttribute * > attributesList( 0, nNumChannels );
	CUtlVector< CDmeChannel * > channelList( 0, nNumChannels );
	CUtlVector< LogComponents_t > componentFlagList( 0, nNumChannels );

	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		ModifyChannel &activeChannel = m_ActiveChannels[ iChannel ];

		CDmeChannel *pChannel = activeChannel.m_pChannel;
		if ( pChannel == NULL )
			continue;
		
		CDmAttribute *pAttr = pChannel->GetFromAttribute();
		

		if ( pAttr )
		{
			channelList.AddToTail( pChannel );
			attributesList.AddToTail( pAttr );
			componentFlagList.AddToTail( activeChannel.m_nComponentFlags );
		}
	}

	pGraphEditor->SetKeysForChannels( attributesList, channelList, componentFlagList, keyTime, bFinal );
}



//-----------------------------------------------------------------------------
// Purpose: Apply the specified local rotation to the transform of the provided
// context using the specified pivot offset.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::ApplyRotationToContext( Quaternion &deltaRotation, const Vector &pivotOffset, LogPreview_t *lp ) const
{
	Context_t *ctx = lp->m_pTransformContext;
	Assert( ctx );
	if ( !ctx )
		return;

	// Construct the transform matrix for the rotation
	matrix3x4_t xform;
	AngleMatrix( deltaRotation, xform );

	// Deal with the pivot point
	matrix3x4_t m1, m2;
	AngleMatrix( vec3_angle, pivotOffset, m1 );
	AngleMatrix( vec3_angle, -pivotOffset, m2 );

	matrix3x4_t  temp;
	ConcatTransforms( m1, xform, temp );
	ConcatTransforms( temp, m2, xform );

	// Concatenate the rotation transform with the local transform
	ConcatTransforms( ctx->m_InitialBoneMatrix, xform, xform );

	// Construct the relative transform matrix
	matrix3x4_t transformMatrix;
	matrix3x4_t invBoneMatrix;
	MatrixInvert( ctx->m_InitialBoneMatrix, invBoneMatrix );
	ConcatTransforms( xform, invBoneMatrix, transformMatrix );

	// Extract new orientation
	Vector newPosition;
	Quaternion newOrientation;
	MatrixAngles( xform, newOrientation, newPosition );

	CDisableUndoScopeGuard guard;

	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl );
	pTransformControl->SetPosition( newPosition );
	pTransformControl->SetOrientation( newOrientation );
	ctx->m_hDrag->GetTransform()->SetPosition( newPosition );
	ctx->m_hDrag->GetTransform()->SetOrientation( newOrientation );

	// Transform the delta rotation into from the local space of the transform
	// to the space of its parent, making sure to preserve the rotation direction.
	Quaternion parentRotation;
	Vector axis, parentAxis;
	float angle = RAD2DEG( 2 * acos( deltaRotation.w ) );
	axis.x = deltaRotation.x;
	axis.y = deltaRotation.y;
	axis.z = deltaRotation.z;
	VectorNormalize( axis );
	VectorRotate( axis, ctx->m_InitialBoneMatrix, parentAxis );
	AxisAngleQuaternion( parentAxis, angle, parentRotation );

	pTransformControl->SetManipulationTransform( transformMatrix );
	pTransformControl->SetManipulationRotationLocal( deltaRotation );
	pTransformControl->SetManipulationRotationParent( parentRotation );
	pTransformControl->SetManipulationPivot( pivotOffset );
}


void CIFMTransformManipulator::ForceHide( bool bForceHide )
{
	m_bForceHide = bForceHide;
	if ( m_bForceHide )
	{
		SetVisible( false );
		m_bAxesVisible = false;
		m_pArcBallHelper->SetVisible( false );
	}
}

bool CIFMTransformManipulator::IsMouseOver( int nScreenSpaceMouseX, int nScreenSpaceMouseY )
{
	ScreenToLocal( nScreenSpaceMouseX, nScreenSpaceMouseY );

	// Compute drag mode
	int mode = GetDragModeForMouse( nScreenSpaceMouseX, nScreenSpaceMouseY );
	return ( mode == DRAG_NONE ) ? false : true;
}


//-----------------------------------------------------------------------------
// Purpose: Determine if the pivot should be allowed to be offset based on the 
// current state of the manipulator
//-----------------------------------------------------------------------------
bool CIFMTransformManipulator::AllowPivotOffset() const
{
	return ( ( m_nAllowableManipulations & TM_ALLOW_TXFORM ) && ( m_RotationMode == ROTATION_MODE_GLOBAL ) );
}


//-----------------------------------------------------------------------------
// Purpose: Determine if ancestors should be allowed to be manipulated in the
// current mode.
//-----------------------------------------------------------------------------
bool CIFMTransformManipulator::AllowAncestorManipulation() const
{
	return ( ( m_DragMode == DRAG_PLANAR_ROTATION || m_DragMode == DRAG_ORIENTATION || m_DragMode == DRAG_NONE ) && ( m_RotationMode != ROTATION_MODE_GLOBAL ) );
}


//-----------------------------------------------------------------------------
// Purpose: Add a rotation mode option to the specified menu
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::AddRotationModeMenuItem( vgui::Menu *pMenu, const char *pItemName, RotationMode_t rotationMode )
{
	int id = pMenu->AddCheckableMenuItem( pItemName, new KeyValues( "SetRotationMode", "mode", rotationMode ), this );
	pMenu->SetMenuItemChecked( id, ( m_RotationMode == rotationMode ) );
}


//-----------------------------------------------------------------------------
// Purpose: Add a transform mode option to the specified menu
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::AddTransformMenuItem( vgui::Menu *pMenu, const char *pItemName, TransformWriteMode_t writeMode )
{
	int id = pMenu->AddCheckableMenuItem( pItemName, new KeyValues( "SetTransformWriteMode", "mode", writeMode ), this );
	if ( g_pChannelRecordingMgr )
	{
		pMenu->SetMenuItemChecked( id, ( g_pChannelRecordingMgr->GetTransformWriteMode() == writeMode ) );
	}
	pMenu->SetItemEnabled( id, true );
}


//-----------------------------------------------------------------------------
// Purpose: Construct the context menu for the manipulator
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::OnOpenContextMenu()
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	
	// Add the transform mode mode menu
	Menu *pTransformModeMenu = new Menu( this, "TransformModeMenu" );
	AddTransformMenuItem( pTransformModeMenu, "#TRANSFORM_MODE_OFFSET",    TRANSFORM_WRITE_MODE_OFFSET );
	AddTransformMenuItem( pTransformModeMenu, "#TRANSFORM_MODE_TRANSFORM", TRANSFORM_WRITE_MODE_TRANSFORM );
	AddTransformMenuItem( pTransformModeMenu, "#TRANSFORM_MODE_OVERWRITE", TRANSFORM_WRITE_MODE_OVERWRITE );

	m_hContextMenu->AddCascadingMenuItem( "#TRANSFORM_MODE", this, pTransformModeMenu );

	// Rotation mode menu
	Menu *pRotationModeMenu = new Menu( this, "RotationModeMenu" );
	m_hContextMenu->AddCascadingMenuItem( "#ROTATION_MODE", this, pRotationModeMenu );

	AddRotationModeMenuItem( pRotationModeMenu, "#ROTATION_MODE_GLOBAL",	ROTATION_MODE_GLOBAL );
	AddRotationModeMenuItem( pRotationModeMenu, "#ROTATION_MODE_LOCAL",		ROTATION_MODE_LOCAL );
	AddRotationModeMenuItem( pRotationModeMenu, "#ROTATION_MODE_TAPER",		ROTATION_MODE_TAPER );
	AddRotationModeMenuItem( pRotationModeMenu, "#ROTATION_MODE_ISOLATED",	ROTATION_MODE_ISOLATED );
	// Falloff mode menu
	Menu *pFalloffModeMenu = new Menu( this, "FalloffModeMenu" );
	m_hContextMenu->AddCascadingMenuItem( "#FALLOFF_MODE", this, pFalloffModeMenu );

	int id = pFalloffModeMenu->AddCheckableMenuItem( "#FALLOFF_MODE_MANIPULATION", new KeyValues( "SetFalloffRotation", "enable", true ), this );
	pFalloffModeMenu->SetMenuItemChecked( id, m_bManipulateInFalloff );
	pFalloffModeMenu->SetItemEnabled( id, true );

	id = pFalloffModeMenu->AddCheckableMenuItem( "#FALLOFF_MODE_INTERPOLATION", new KeyValues( "SetFalloffRotation", "enable", false), this );
	pFalloffModeMenu->SetMenuItemChecked( id, !m_bManipulateInFalloff );
	pFalloffModeMenu->SetItemEnabled( id, true );

	m_pViewPortArea->AlterContextMenu( m_hContextMenu, true );

	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get() );
}


//-----------------------------------------------------------------------------
// Purpose: Set the transform write mode of both the position and rotation.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::OnSetTransformWriteMode( KeyValues *params )
{
	if ( g_pChannelRecordingMgr )
	{
		g_pChannelRecordingMgr->SetTransformWriteMode( static_cast< TransformWriteMode_t >( params->GetInt( "mode" ) ) );
	}
}

void CIFMTransformManipulator::OnToggleTransformMode()
{
	TransformWriteMode_t transformWriteMode = g_pChannelRecordingMgr->GetTransformWriteMode();


	TransformWriteMode_t nextTransformWriteMode = TRANSFORM_WRITE_MODE_OFFSET;

	switch ( transformWriteMode )
	{
		case TRANSFORM_WRITE_MODE_OFFSET:
			nextTransformWriteMode = TRANSFORM_WRITE_MODE_OVERWRITE;
			break;
		case TRANSFORM_WRITE_MODE_OVERWRITE:
			nextTransformWriteMode = TRANSFORM_WRITE_MODE_TRANSFORM;
			break;
		case TRANSFORM_WRITE_MODE_TRANSFORM:
			nextTransformWriteMode = TRANSFORM_WRITE_MODE_OFFSET;
			break;
		default:
			break;
	}

	g_pChannelRecordingMgr->SetTransformWriteMode( nextTransformWriteMode );
}


//-----------------------------------------------------------------------------
// Purpose: Handle a message requesting to change the rotation mode of the 
// manipulator.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::OnSetRotationMode( int mode )
{
	m_RotationMode = static_cast<RotationMode_t>( mode );
}


//-----------------------------------------------------------------------------
// Purpose: Toggle the current state of the rotation falloff flag which 
// controls if the rotation will be applied in the falloff or just interpolated.
//
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::OnSetFalloffRotation( int enable )
{
	m_bManipulateInFalloff = ( enable > 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Calculate the dag hierarchy distance of the transform of each 
// context from the primary context in the dag and store the distance a 
// normalized value where 1.0f is closest and 0.0f is farthest.
//-----------------------------------------------------------------------------
void CIFMTransformManipulator::CalculateDistanceFactors( const Context_t *pPrimaryContext, CUtlLinkedList< LogPreview_t* > &controls, CUtlVector< int > &distances, CUtlVector< float > &distanceFactors ) const
{
	int nMaxControls = controls.MaxElementIndex();

	// Initialize all distance factors to 0 so that there will 
	// always be a valid value for each context passed in.

	distanceFactors.EnsureCount( nMaxControls );
	distances.EnsureCount( nMaxControls );
	for ( int i = 0; i < nMaxControls; ++i )
	{
		distances[ i ] = -1;
		distanceFactors[ i ] = 0.0f;
	}

	// Make sure the primary context is valid.
	if ( pPrimaryContext == NULL )
		return;

	const CDmeDag *pPrimaryTransform = pPrimaryContext->m_hDrag.Get();
	if ( pPrimaryTransform == NULL )
		return;

	CUtlVector< const CDmeDag* > baseTransforms;
	baseTransforms.AddToTail( pPrimaryTransform );

	const CDmeDag *pParent = pPrimaryTransform->GetParent();
	if ( pParent )
	{
		int nChildren = pParent->GetChildCount();
		for ( int iChild = 0; iChild < nChildren; ++iChild )
		{
			const CDmeDag *pChild = pParent->GetChild( iChild );
			if ( pChild != pPrimaryTransform )
			{
				baseTransforms.AddToTail( pChild );
			}
		}
	}

	// Find the minimum number of steps in the dag hierarchy of each of the selected contexts from the primary context or any of its siblings.
	int nBaseTransforms = baseTransforms.Count();
	for ( int iBase = 0; iBase < nBaseTransforms; ++iBase )
	{
		const CDmeDag *pBaseTransform = baseTransforms[ iBase ];

		for ( int iControl = controls.Head(); iControl != controls.InvalidIndex(); iControl = controls.Next( iControl ) )
		{
			LogPreview_t *lp = controls[ iControl ];
			Context_t *ctx = lp->m_pTransformContext;
			if ( ctx && ctx->m_hDrag )
			{
				int dist = ctx->m_hDrag->StepsToChild( pBaseTransform );
				if ( dist < 0 )
				{
					dist = pBaseTransform->StepsToChild( ctx->m_hDrag );
				}

				if ( ( dist >= 0 ) && ( ( dist < distances[ iControl ] ) || distances[ iControl ] < 0 ) )
				{
					distances[ iControl ] = dist;
				}
			}		
		}
	}

	// Find the maximum distance of any node.
	int maxDistance = -1;
	for ( int iDist = 0; iDist < nMaxControls; ++iDist )
	{
		if ( distances[ iDist ] > maxDistance )
		{
			maxDistance = distances[ iDist ];
		}
	}

	// If the primary transform is not a child of any of the transforms
	// in the list just leave all the distance factors at 0.
	if ( maxDistance < 0 )
		return;

	// If the max distance is 0, make it 1 to simplify calculations since the 
	// result will be the same since all distance values must either be 0 or -1.
	float flMaxDist = max( (float)maxDistance, 1.0f );

	for ( int i = 0; i < nMaxControls; ++i )
	{
		if ( distances[ i ] >= 0 )
		{
			distanceFactors[ i ] = min( 1.0f, 1.1f - ( (float)distances[ i ] / flMaxDist ) );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Calculate a smoothed delta which is the average of the delta times
// of the current frame and a number of previous frames.
//----------------------------------------------------------------------------
float CIFMTransformManipulator::CalcSmoothDt( float dt )
{
	float dtSum = dt;
	int dtCount = 1;
	for ( int i = 0; i < ( DRAG_DT_HISTORY_COUNT - 1 ); ++i )
	{
		m_flDragDtHistory[ i ] = m_flDragDtHistory[ i + 1 ];

		if ( m_flDragDtHistory[ i ] > 0 )
		{
			dtSum += m_flDragDtHistory[ i ];
			++dtCount;
		}
	}
	m_flDragDtHistory[ DRAG_DT_HISTORY_COUNT - 1 ] = dt;
	float averageDt = dtSum / ( float )( dtCount );

	return averageDt;
}


//-----------------------------------------------------------------------------
// Purpose:
//		Apply the specified rotation to contexts whose ancestors aren't selected,
//		and the counter-rotation to those whose ancestors are
//-----------------------------------------------------------------------------
Quaternion CIFMTransformManipulator::ApplyIsolatedRotation( const Quaternion &deltaRot, int ctxDist, float dt ) const
{
	if ( ctxDist <= 0 )
		return deltaRot;

	if ( ctxDist > 1 )
		return quat_identity;

	Quaternion q;
	QuaternionInvert( deltaRot, q );
	return q;
}

void CIFMTransformManipulator::TraceAgainstWorldAndPuppets( const Vector &start, const Vector &fwd, CBaseTrace &tr, CDmeDag *pSkipDag )
{
	Assert( m_pDoc );

	// Initialize the ray to trace
	Ray_t ray;
	Vector end = start + MAX_TRACE_LENGTH * fwd;
	ray.Init( start, end );

	// Trace the ray against opaque world and prop geometry
	CTraceFilterHitAll traceFilter;
	enginetools->TraceRay( ray, MASK_OPAQUE, &traceFilter, &tr );

	if ( tr.fraction == 0.0f || tr.startsolid )
	{
		return;
	}
	
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeDag * > skip;
	if ( pSkipDag )
	{
		skip.AddToTail( pSkipDag );
	}

	// Now trace world-clipped ray against the scene puppets
	IFMTraceResult_t probe;
	if ( m_pDoc->TraceScenePuppet( start, end, probe, NULL, &skip ) )
	{
		tr.endpos = probe.m_Point;
	}
}