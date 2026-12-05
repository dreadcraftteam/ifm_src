//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef CAMERAHELPER_H
#define CAMERAHELPER_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui/Cursor.h"
#include "vgui/IInput.h"
#include "vgui/MouseCode.h"
#include "vgui/KeyCode.h"
#include "vgui/IVGui.h"
#include "MovieDoc.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmeexpressionoperator.h"
#include "movieobjects/dmetransform.h"
#include "movieobjects/dmetransformcontrol.h"
#include "sfmobjects/grapheditor.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "dme_controls/RecordingState.h"
#include "AnimationSetEditor.h"
#include "AnimSetAttributeSliderPanel.h"
#include "ClipEditorTimelinePage.h"
#include "dme_controls/attributeslider.h"

template< class T >
class CameraHelper
{
public:
	CameraHelper( T *pOuter );

	bool GetCursor( vgui::HCursor& cursor );
	bool OnMouseDoublePressed( vgui::MouseCode code );
	bool OnMousePressed(vgui::MouseCode code);
	bool OnMouseReleased(vgui::MouseCode code);
	bool OnMouseWheeled(int delta);
	bool OnKeyCodeTyped(vgui::KeyCode code);
	void OnKillFocus();

	bool IsMouseCaptured() const;
	bool IsUpdatingCamera();

	void Think();
	void NoteChanged();

	void EnterOrtho( int nAxis, bool bAltKeyDown );
	bool HasMouseFocus() const;

	void OrthoLookAt( const Vector &lookat );

	void UpdateCamera( float f, float s, float u, float pitch, float yaw, float roll, float fov );

private:

	void WarpMouse( int &dx, int &dy );
	void AcceptCamera();
	float SmoothStep( float f );
	float KeyMovementHelper( vgui::KeyCode key, float &timeKeyPressed, float dt );
	void UpdateOrthoCamera( float f, float s, float u );
	void UpdatePosition( Vector &position, const QAngle &angles, float f, float s, float u );
	void UpdateAngles( QAngle &angles, float pitch, float yaw, float roll );
	void UpdateCameraTransform( float fws, float side, float up, float pitch, float yaw, float roll, float fov );
	void UpdateCameraTransform( const matrix3x4_t& transform, float fovChange );
	void UpdateCameraOrbit( int dx, int dy );
	void UpdateOrthoZoom( float distance, bool bForward );
	void ComputeOrbitDistance();

	void GetAbsCameraTransform( matrix3x4_t &matAbsTransform );
	void GetCameraTransform( matrix3x4_t &matAbsTransform );
	void SetCameraTransform( const matrix3x4_t &matAbsTransform );

	void StartRecording( bool bMustHaveTransform );
	void ContinueRecording( const matrix3x4_t& transform, float fovChange );
	void FinishRecording();

	void UpdateScaledChannel( CDmeChannel *pChannel, float flDelta );

	void UpdateCurveEditing( bool bFinal );

	bool m_bMouseCaptured;
	bool m_bLeftMouseDown;
	bool m_bCameraChanged;
	bool m_bDraggingFocalPlane;

	enum EOrbitMode
	{
		CAMERA_NONE,
		CAMERA_ORBIT,
		CAMERA_PAN,
		CAMERA_DOLLY,
	};

	EOrbitMode m_eOrbitMode;
	bool m_bCameraOrbitMode;
	bool m_bCurveEditMode;
	float m_flOrbitDistance;
	Vector	m_vecLookAt;
	Quaternion m_qPrevOrbit;

	int m_startX, m_startY;

	float m_timeWPressed;
	float m_timeSPressed;
	float m_timeAPressed;
	float m_timeDPressed;
	float m_timeZPressed;
	float m_timeXPressed;
	matrix3x4_t m_Transform;

	bool m_bRecording;
	CDmeChannel *m_pPosChannel;
	CDmeChannel *m_pRotChannel;
	CDmeChannel *m_pFOVXChannel;
	CDmeChannel *m_pFOVYChannel;
	CDmeChannel *m_pFocalDistChannel;

	T *m_pOuter;
};

template< class T >
CameraHelper< T >::CameraHelper( T *pOuter ) :
	m_pOuter( pOuter ),
	m_startX( -1 ), 
	m_startY( -1 ), 
	m_bMouseCaptured( false ), 
	m_bLeftMouseDown( false ), 
	m_bCameraChanged( false ),
	m_bDraggingFocalPlane( false ),
	m_bCameraOrbitMode( false ),
	m_bCurveEditMode( false ),
	m_timeWPressed( 0.0f ), 
	m_timeSPressed( 0.0f ), 
	m_timeAPressed( 0.0f ), 
	m_timeDPressed( 0.0f ), 
	m_timeZPressed( 0.0f ), 
	m_timeXPressed( 0.0f ),
	m_eOrbitMode( CAMERA_NONE ),
	m_flOrbitDistance( 0.0f ),
	m_vecLookAt( 0, 0, 0 ),
	m_bRecording( false ),
	m_pPosChannel( NULL ),
	m_pRotChannel( NULL ),
	m_pFOVXChannel( NULL ),
	m_pFOVYChannel( NULL ),
	m_pFocalDistChannel( NULL )
{
	SetIdentityMatrix( m_Transform );
}

template< class T >
float CameraHelper< T >::SmoothStep( float f )
{
	return 3*f*f - 2*f*f*f;
}

template< class T >
float CameraHelper< T >::KeyMovementHelper( vgui::KeyCode key, float &timeKeyPressed, float dt )
{
	if ( vgui::input()->IsKeyDown( key ) )
	{
		timeKeyPressed = min( timeKeyPressed + dt, 1.0f );
		return SmoothStep( timeKeyPressed ); // smoothly accelerate over 1 sec
	}
	else
	{
		timeKeyPressed = max( timeKeyPressed - 5.0f * dt, 0.0f );
		return SmoothStep( timeKeyPressed ); // smoothly decelerate over 0.2 sec
	}
}

template< class T >
bool CameraHelper< T >::HasMouseFocus() const
{
	return m_bMouseCaptured || 
		( m_bLeftMouseDown && vgui::input()->IsMouseDown( MOUSE_LEFT ) ||
		m_bCameraOrbitMode );
}

template< class T >
void CameraHelper< T >::NoteChanged()
{
	m_bCameraChanged = true;
}

template< class T >
bool CameraHelper< T >::IsUpdatingCamera()
{
	if ( !m_pOuter->HasFocus() )
		return false;

	if ( !HasMouseFocus() )
		return false;

	if ( m_bDraggingFocalPlane )
		return false;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return false;

	return true;
}


template< class T >
void CameraHelper< T >::WarpMouse( int &dx, int &dy )
{
	int mx, my;
	vgui::input()->GetCursorPos( mx, my );

	if ( m_startX < 0 || m_startY < 0 )
	{
		// Msg( "resetting mouse location to %d %d\n", mx, my );
		m_startX = mx;
		m_startY = my;
	}

	dx = mx - m_startX;
	dy = my - m_startY;

	vgui::input()->SetCursorPos( m_startX, m_startY );
}

inline CDmElement *GetControlForAttribute( CDmAttribute *pAttr )
{
	CDmeChannel *pChannel = FindChannelTargetingAttribute( pAttr );
	if ( !pChannel )
		return NULL;

	CDmElement *pFromElement = pChannel->GetFromElement();
// 	if ( !pFromElement ) // redundant, but logically more clear
// 		return NULL;
	CDmeExpressionOperator *pExprOp = CastElement< CDmeExpressionOperator >( pFromElement );
	if ( !pExprOp )
		return pFromElement;

	// we expect this expr op to take "value", "hi", "lo" and calculate "result"
	pChannel = FindChannelTargetingAttribute( pExprOp->GetAttribute( "value" ) );
	if ( !pChannel )
		return NULL;

	return pChannel->GetFromElement();
}


template< class T >
void CameraHelper< T >::StartRecording( bool bMustHaveTransform )
{
	RecordingState_t recordingState = g_pMovieMaker->GetRecordingState();
	if ( ( recordingState != AS_RECORD ) && ( recordingState != AS_CURVEEDIT ) )
		return;

	Assert( !m_bRecording );
	Assert( m_pPosChannel == NULL );
	Assert( m_pRotChannel == NULL );
	Assert( m_pFOVXChannel == NULL );
	Assert( m_pFOVYChannel == NULL );
	Assert( m_pFocalDistChannel == NULL );

	// Don't allow recording to be started again if it has already 
	// started, this could result in starting an extra undo operation.
	if ( m_bRecording )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	RecordingState_t rs = g_pMovieMaker->GetRecordingState();
	m_bCurveEditMode = ( rs == AS_CURVEEDIT );

	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pTarget = pDoc->GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	if ( !pTarget )
		return;

	CDmeTransform *pCamTransform = pTarget->GetTransform();

	CUtlLinkedList< LogPreview_t* > &selectedControls = g_pMovieMaker->GetAnimationSetController()->GetSelectedControlList();
	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *lp = selectedControls[ i ];

		CDmeChannel *pChannel = lp->m_hChannels[ LOG_PREVIEW_POSITION ];
		if ( pChannel && pChannel->GetToElement() == pCamTransform && ( ( lp->m_nComponentFlags & TRANSFORM_COMPONENT_POSITION ) != 0 ) )
		{
			m_pPosChannel = pChannel;
		}

		pChannel = lp->m_hChannels[ LOG_PREVIEW_ORIENTATION ];
		if ( pChannel && pChannel->GetToElement() == pCamTransform && ( ( lp->m_nComponentFlags & TRANSFORM_COMPONENT_ROTATION ) != 0 ) )
		{
			m_pRotChannel = pChannel;
		}

		if ( m_pPosChannel && m_pRotChannel )
			break;
	}


	if ( bMustHaveTransform && !m_pPosChannel && !m_pRotChannel )
		return;

	CDmAttribute *pFocalDistAttr = pTarget->GetAttribute( "focalDistance", AT_FLOAT );
	if ( pFocalDistAttr )
	{
		CDmElement *pFocalDistControl = GetControlForAttribute( pFocalDistAttr );
		if ( g_pMovieMaker->GetAnimationSetController()->IsControlSelected( pFocalDistControl ) )
        {
			m_pFocalDistChannel = pFocalDistControl->GetValueElement< CDmeChannel >( "channel" );
		}
	}
	
	if ( pFOVXAttr )
	{
		CDmElement *pFOVXControl = GetControlForAttribute( pFOVXAttr );
		if ( g_pMovieMaker->GetAnimationSetController()->IsControlSelected( pFOVXControl ) )
		{
			m_pFOVXChannel = pFOVXControl->GetValueElement< CDmeChannel >( "channel" );
		}
	}
	if ( pFOVYAttr )
	{
		CDmElement *pFOVYControl = GetControlForAttribute( pFOVYAttr );
		if ( g_pMovieMaker->GetAnimationSetController()->IsControlSelected( pFOVYControl ) )
		{
			m_pFOVYChannel = pFOVYControl->GetValueElement< CDmeChannel >( "channel" );
		}
	}

	if ( !m_pPosChannel && !m_pRotChannel && !m_pFOVXChannel && !m_pFOVYChannel && !m_pFocalDistChannel )
		return;

	g_pMovieMaker->CompleteModificationLayer();

	m_bRecording = true;

	if ( m_bCurveEditMode )
	{
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{
			pGraphEditor->StartOperation();
		}
	}
	else
	{
		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		params.SetRecordingMode( RECORD_ATTRIBUTESLIDER );
		params.m_flIntensity = 1.0f;
		g_pChannelRecordingMgr->StartModificationLayer( &params );
		g_pChannelRecordingMgr->StartLayerRecording( "Manipulate Camera" );

		if ( m_pFOVXChannel )
		{
			g_pChannelRecordingMgr->AddChannelToRecordingLayer( m_pFOVXChannel, LOG_COMPONENTS_ALL, pDoc->GetCurrentMovie(), pDoc->GetCurrentShot() );
			g_pChannelRecordingMgr->SetPresetValue( m_pFOVXChannel, NULL, NULL );
		}

		if ( m_pFOVYChannel )
		{
			g_pChannelRecordingMgr->AddChannelToRecordingLayer( m_pFOVYChannel, LOG_COMPONENTS_ALL, pDoc->GetCurrentMovie(), pDoc->GetCurrentShot() );
			g_pChannelRecordingMgr->SetPresetValue( m_pFOVYChannel, NULL, NULL );
		}

		if ( m_pFocalDistChannel )
		{
			g_pChannelRecordingMgr->AddChannelToRecordingLayer( m_pFocalDistChannel, LOG_COMPONENTS_ALL, pDoc->GetCurrentMovie(), pDoc->GetCurrentShot() );
			g_pChannelRecordingMgr->SetPresetValue( m_pFocalDistChannel, NULL, NULL );
		}

		if ( m_pPosChannel )
		{
			g_pChannelRecordingMgr->AddChannelToRecordingLayer( m_pPosChannel, LOG_COMPONENTS_ALL, pDoc->GetCurrentMovie(), pDoc->GetCurrentShot() );
			g_pChannelRecordingMgr->SetPresetValue( m_pPosChannel, NULL, NULL );
		}

		if ( m_pRotChannel )
		{
			g_pChannelRecordingMgr->AddChannelToRecordingLayer( m_pRotChannel, LOG_COMPONENTS_ALL, pDoc->GetCurrentMovie(), pDoc->GetCurrentShot() );
			g_pChannelRecordingMgr->SetPresetValue( m_pRotChannel, NULL, NULL );
		}
	}

	// Update the value position, rotation and transform values in the control to make sure they match
	// the current values of the transform, this eliminates pops that occur if the control value is out of sync.
	CDmeTransformControl *pTransformControl = NULL;
	
	if ( m_pPosChannel )
	{	
		CDmeTransformControl *pPosControl = CastElement< CDmeTransformControl >( m_pPosChannel->GetFromElement() );
		if ( pPosControl )
		{				
			const Vector &pos = pCamTransform->GetPosition();
			pPosControl->SetPosition( pos );
			pTransformControl = pPosControl;
		}
	}

	if ( m_pRotChannel )
	{	
		CDmeTransformControl *pRotControl = CastElement< CDmeTransformControl >( m_pRotChannel->GetFromElement() );
		if ( pRotControl )
		{
			const Quaternion &quat = pCamTransform->GetOrientation();
			pRotControl->SetOrientation( quat );
			if ( pTransformControl == NULL )
			{
				pTransformControl = pRotControl;
			}
		}
	}

	if ( pTransformControl )
	{	
		matrix3x4_t identityMat;
		SetIdentityMatrix( identityMat );
		pTransformControl->SetManipulationTransform( identityMat );
	}

	DmeTime_t previewTime = pDoc->GetTime();
	DmeLog_TimeSelection_t params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	// If the preview time is outside the time selection reset it to be the middle of the time selection, unless
	// time is advancing, in which case we want to allow it to be outside the time selection otherwise recording 
	// with with time running does not work correctly when the time is outside the time selection.
	if ( !params.IsTimeAdvancing() && !m_bCurveEditMode )
	{			
		if ( ( previewTime <= params.m_nTimes[ 0 ] && previewTime < params.m_nTimes[ 1 ] ) ||
			( previewTime >= params.m_nTimes[ 3 ] && previewTime > params.m_nTimes[ 2 ] ) )
		{
			previewTime = ( params.m_nTimes[ 1 ] + params.m_nTimes[ 2 ] ) * 0.5f;
			g_pChannelRecordingMgr->UpdateRecordingChannelHeadPositions( previewTime );
			pDoc->StartPreviewing( previewTime, false );
		}
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CameraHelper::StartRecording\n" );
}


template< class T >
void CameraHelper< T >::UpdateScaledChannel( CDmeChannel *pChannel, float flDelta )
{
	if ( !pChannel )
		return;

	float flNormalizedDelta = flDelta;
	if ( CDmeExpressionOperator *pExprOp = CastElement< CDmeExpressionOperator >( pChannel->GetToElement() ) )
	{
		float flRange = pExprOp->GetValue< float >( "hi" ) - pExprOp->GetValue< float >( "lo" );
		if ( flRange != 0.0f )
		{
			flNormalizedDelta /= flRange;
		}
	}

	CDmElement *pControl = pChannel->GetFromElement();
	if ( !pControl )
		return;

	pControl->SetValue( "value", pControl->GetValue< float >( "value" ) + flNormalizedDelta );

	if ( CAnimationSetEditor *pAnimSetEditor = g_pMovieMaker->GetAnimationSetEditor() )
	{
		if ( CBaseAnimSetAttributeSliderPanel *pSliderPanel = pAnimSetEditor->GetAttributeSlider() )
		{
			if ( CAttributeSlider *pSlider = pSliderPanel->FindSliderForControl( pControl ) )
			{
				pSlider->SetValue( ANIM_CONTROL_VALUE, pSlider->GetValue( ANIM_CONTROL_VALUE ) + flNormalizedDelta );
			}
		}
	}
}

template< class T >
void CameraHelper< T >::ContinueRecording( const matrix3x4_t& transform, float fovChange )
{
	CDisableUndoScopeGuard guard;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return;

	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pTarget = pDoc->GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	if ( !pTarget )
		return;

	if ( !m_pPosChannel && !m_pRotChannel && !m_pFOVXChannel && !m_pFOVYChannel && !m_pFocalDistChannel )
	{
		pTarget->GetTransform()->SetTransform( transform );
		if ( pFOVXAttr )
		{
			pFOVXAttr->SetValue( pFOVXAttr->GetValue< float >() + fovChange );
		}
		if ( pFOVYAttr )
		{
			pFOVYAttr->SetValue( pFOVYAttr->GetValue< float >() + fovChange );
		}
		return;
	}

	if ( !m_bCurveEditMode )
	{
		DmeLog_TimeSelection_t params;
		g_pChannelRecordingMgr->UpdateTimeAdvancing( pDoc->IsPaused(), pDoc->GetTime() );
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		g_pChannelRecordingMgr->UpdateRecordingTimeSelectionTimes( params );
	}

	if ( pFOVXAttr )
	{
		pFOVXAttr->SetValue( pFOVXAttr->GetValue< float >() + fovChange );
	}
	if ( pFOVYAttr )
	{
		pFOVYAttr->SetValue( pFOVYAttr->GetValue< float >() + fovChange );
	}

	UpdateScaledChannel( m_pFOVXChannel, fovChange );
	UpdateScaledChannel( m_pFOVYChannel, fovChange );

	pTarget->GetTransform()->SetTransform( transform );

	Vector pos = pTarget->GetTransform()->GetPosition();
	Quaternion quat = pTarget->GetTransform()->GetOrientation();

	if ( m_pPosChannel )
	{
		CDmeTransformControl *pPosControl = CastElement< CDmeTransformControl >( m_pPosChannel->GetFromElement() );
		if ( pPosControl )
		{
			pPosControl->SetPosition( pos );

			// Determine from the original transform and the new transform the delta transform that has been applied and 
			// provide it to the transform control so that it may be used in transform mode to properly update the position.
			CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pPosControl );
			if ( pTransformControl )
			{
				matrix3x4_t invTransform;
				matrix3x4_t deltaTransform;
				MatrixInvert( m_Transform, invTransform );
				MatrixMultiply( transform, invTransform, deltaTransform );
				pTransformControl->SetManipulationTransform( deltaTransform );
			}
		}
	}
	if ( m_pRotChannel )
	{
		CDmeTransformControl *pRotControl = CastElement< CDmeTransformControl >( m_pRotChannel->GetFromElement() );
		if ( pRotControl )
		{
			pRotControl->SetOrientation( quat );
		}
	}

	if ( m_bCurveEditMode )
	{
		UpdateCurveEditing( false );
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CameraHelper::ContinueRecording\n" );
}

template< class T >
void CameraHelper< T >::FinishRecording()
{
	if ( !m_bRecording )
		return;

	m_bRecording = false;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc )
	{
		pDoc->FinishPreviewing();
	}

	if ( m_bCurveEditMode )
	{
		UpdateCurveEditing( true );
	}
	else
	{
		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		g_pChannelRecordingMgr->FinishLayerRecording( params.m_flThreshold );
		g_pMovieMaker->OnLayerRecordingFinished();
	}

	m_pPosChannel = NULL;
	m_pRotChannel = NULL;
	m_pFOVXChannel = NULL;
	m_pFOVYChannel = NULL;
	m_pFocalDistChannel = NULL;

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CameraHelper::FinishRecording\n" );
}


extern ConVar sfm_movespeed;
extern ConVar sfm_orbitspeed;
extern ConVar sfm_rotatespeed;

template< class T >
void CameraHelper< T >::Think()
{
	// Bail out if we don't have focus
	VPANEL focus = input()->GetFocus();
	bool bFocusOnChild = focus && ipanel()->HasParent( focus, m_pOuter->GetVPanel() );

	if ( !m_pOuter->HasFocus() && !( m_pOuter->IsOrtho() && bFocusOnChild ) )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	// Draw pink focal plane if F is down, not if Alt is down
	bool bFDown   = input()->IsKeyDown( KEY_F );
	bool bAltDown = vgui::input()->IsKeyDown( KEY_RALT ) || vgui::input()->IsKeyDown( KEY_LALT ) ;
	pDoc->ForceFocalPlaneDrawing( bFDown && !bAltDown );

	bool lmb = input()->IsMouseDown( MOUSE_LEFT );
	bool mmb = input()->IsMouseDown( MOUSE_MIDDLE );
	bool rmb = input()->IsMouseDown( MOUSE_RIGHT );

	EOrbitMode ePrevMode = m_eOrbitMode;
	char const *pModeDesc = "None";

	CDmeCamera *pCamera = CastElement< CDmeCamera >( pDoc->GetCurrentCameraOrLight() );

	if ( bFDown && pCamera )
	{
		m_bCameraOrbitMode = false;
		m_eOrbitMode = CAMERA_NONE;

		if ( !m_bDraggingFocalPlane )								// If F wasn't down last time through (rising edge)
		{
			// Must finish current camera change before starting
			// focal plane manipulation to avoid issues with undo 
			AcceptCamera();

			m_bDraggingFocalPlane = true;
			vgui::input()->GetCursorPos( m_startX, m_startY );
			
			StartRecording( false );
			if ( !m_bRecording )
			{
				g_pDataModel->StartUndo( "Move focal plane", "Move focal plane" );
			}

			pDoc->SetMovingFocalPlane( true, pCamera );
		}
		else
		{
			if ( !m_bRecording )
			{
				g_pDataModel->AbortUndoableOperation();
				g_pDataModel->StartUndo( "Move focal plane", "Move focal plane" );
			}

			int dx, dy;
			WarpMouse( dx, dy );
			float flDelta = pDoc->MoveFocalPlane( dy, pCamera );	// Change since last frame
			
			if ( m_bRecording )
			{
				CDisableUndoScopeGuard guard;
				
				if ( m_pFocalDistChannel )
				{
					UpdateScaledChannel( m_pFocalDistChannel, flDelta );
				}

				if ( m_bCurveEditMode )
				{
					UpdateCurveEditing( false );
				}
			}
		}
	}
	else
	{
		if ( m_bDraggingFocalPlane )
		{
			m_bDraggingFocalPlane = false;
			pDoc->SetMovingFocalPlane( false, NULL );

			if ( m_bRecording )
			{
				FinishRecording();
			}
			else
			{				
				g_pDataModel->FinishUndo();
			}
		}

		m_bCameraOrbitMode = bAltDown && ( lmb || mmb || rmb ) /*&& !m_pOuter->IsOrtho()*/ && !m_pOuter->IsLassoSelecting();
		if ( !m_bCameraOrbitMode )
		{
			m_eOrbitMode = CAMERA_NONE;
		}
	}


	if ( !IsUpdatingCamera() && !m_pOuter->IsOrtho() && !m_bCameraOrbitMode )
		return;

	float frametime = enginetools->GetRealFrameTime();

	float movespeed = sfm_movespeed.GetFloat();
	float distance = movespeed * frametime;

	if ( !m_bCameraOrbitMode )
	{
		// No WASD in ortho
		if ( m_pOuter->IsOrtho() )
			return;

		float f = 0.0f;
		float s = 0.0f;
		float u = 0.0f;

		if ( input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL ) )
		{
			distance /= 16.0f;
		}
		if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) )
		{
			distance *= 16.0f;
		}

		f += 4.0f * distance * KeyMovementHelper( KEY_W, m_timeWPressed, frametime );
		f -= 4.0f * distance * KeyMovementHelper( KEY_S, m_timeSPressed, frametime );
		s -= 2.0f * distance * KeyMovementHelper( KEY_A, m_timeAPressed, frametime );
		s += 2.0f * distance * KeyMovementHelper( KEY_D, m_timeDPressed, frametime );
		u -= 2.0f * distance * KeyMovementHelper( KEY_X, m_timeXPressed, frametime );
		u += 2.0f * distance * KeyMovementHelper( KEY_Z, m_timeZPressed, frametime );

		int dx = 0, dy = 0;
		if ( !m_pOuter->IsOrtho() )
		{
			WarpMouse( dx, dy );
		}

		float flRotateSpeed = sfm_rotatespeed.GetFloat();

		float pitch = (float)dy * flRotateSpeed;
		float yaw = 0.0f;
		float roll = 0.0f;

		// R and left mouse does rolling
		bool bRDown = input()->IsKeyDown( KEY_R );
		if ( bRDown )
		{
			roll = (float)dx * flRotateSpeed;
		}
		else
		{
			yaw = -(float)dx * flRotateSpeed;
		}

		if ( f == 0.0f && s == 0.0f && u == 0.0f && roll == 0.0f && pitch == 0.0f && yaw == 0.0f && g_pMovieMaker->GetRecordingState() != AS_RECORD )
			return;

		UpdateCamera( f, s, u, pitch, yaw, roll, 0.0f );
	}
	else
	{
		int mode = 0;
		if ( lmb )
			mode |= 0x1;
		if ( mmb )
			mode |= 0x2;
		if ( rmb )
			mode |= 0x4;

		if ( m_pOuter->IsOrtho() && mode == CAMERA_ORBIT )
		{
			mode = CAMERA_PAN;
		}

		if ( ePrevMode == CAMERA_NONE && 
			mode != 0 )
		{
			vgui::input()->GetCursorPos( m_startX, m_startY );

			ComputeOrbitDistance();
		}

		int dx = 0, dy = 0;
		WarpMouse( dx, dy );

		switch ( mode )
		{
		default:
		case 0:
			break;
		case 1:
			// Orbiting
			{
				Assert( !m_pOuter->IsOrtho() );
				m_eOrbitMode = CAMERA_ORBIT;
				pModeDesc = "Orbit";
				UpdateCameraOrbit( -dx, -dy );

			}
			break;
		case 2:
			// Panning
			{
				m_eOrbitMode = CAMERA_PAN;
				pModeDesc = "Pan";
				if ( m_pOuter->IsOrtho() )
				{
					UpdateCameraTransform( dy, -dx, 0, 0, 0, 0, 0 );
				}
				else
				{
					UpdateCameraTransform( 0, -dx, dy, 0, 0, 0, 0 );
				}
				ComputeOrbitDistance();
			}
			break;
		case 3:
		case 4:
			// Dollying
			{
				m_eOrbitMode = CAMERA_DOLLY;
				pModeDesc = "Dolly";
				int mag = dx - dy;
				if ( m_pOuter->IsOrtho() )
				{
					UpdateOrthoZoom( (float)fabs( (float)mag ), mag > 0 );
				}
				else
				{
					UpdateCameraTransform( (float)mag, 0, 0, 0, 0, 0, 0 );
				}
				ComputeOrbitDistance();
			}
			break;
		}
	}

	if ( m_eOrbitMode != ePrevMode )
	{
		ePrevMode = m_eOrbitMode;
		// Msg( "Mode == %s\n", pModeDesc );
	}
}

template< class T >
bool CameraHelper< T >::OnMouseDoublePressed( vgui::MouseCode code )
{
	if( m_pOuter->GetArea()->IsHandlingMouseDoublePressed() )
	{
		m_pOuter->GetArea()->OnMouseDoublePressed( code );
	}
	else 
	{
		CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
		if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
			return false;


		OnMousePressed( code );

		if ( m_bMouseCaptured )
		{
			m_bMouseCaptured = false;
			input()->SetMouseCapture( NULL );
			m_pOuter->SetAllowKeyBindingChainToParent( true );
			m_startX = m_startY = -1;
			AcceptCamera();
		}
		else if ( code == MOUSE_LEFT )
		{
			m_bMouseCaptured = true;
			input()->SetMouseCaptureEx( m_pOuter->GetVPanel(), ( vgui::MouseCode )0 ); // passing 0 means don't auto-release mouse capture when a mouse button is pressed or released
			// while the mouse is pressed, capture all key events
			m_pOuter->SetAllowKeyBindingChainToParent( false );
		}
	}
	return true;
}

template< class T >
bool CameraHelper< T >::OnMousePressed( vgui::MouseCode code )
{
	bool bAltDown = vgui::input()->IsKeyDown( KEY_RALT ) || vgui::input()->IsKeyDown( KEY_LALT );

	// Any left click clears ortho, EXCEPT...
	if ( code == MOUSE_LEFT )
	{
		// Don't clear ortho if user is Alt-Middle clicking already -- instead this allows Dolly mode
		if ( !input()->IsMouseDown( MOUSE_MIDDLE ) || !bAltDown )
		{
			m_pOuter->ClearOrtho();
		}
	}

	if ( m_bMouseCaptured )
		return true;

	if ( ( code == MOUSE_RIGHT ) && ( !bAltDown ) )
	{
		KeyValues *kv = new KeyValues( "OpenContextMenu" );
		vgui::ivgui()->PostMessage( m_pOuter->GetVPanel(), kv, 0 );
		return true;
	}

	if ( code != MOUSE_LEFT )
		return false;

	// while the mouse is pressed, capture all key events
	m_pOuter->SetAllowKeyBindingChainToParent( false );
	m_pOuter->RequestFocus();
		   
	m_bLeftMouseDown = true;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return false;

	GetCameraTransform( m_Transform );

	// Ctrl-click casts a ray into the scene for autofocus
	if ( input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL ) )
	{
		// Get CViewPortArea local position
		int nVPX, nVPY;
		vgui::input()->GetCursorPos( nVPX, nVPY );
		m_pOuter->ScreenToLocal( nVPX, nVPY );

		// Get bounds of engine rendering in viewport
		int nEngineX, nEngineY, nEngineWidth, nEngineHeight;
		m_pOuter->GetArea()->GetEngineBounds( nEngineX, nEngineY, nEngineWidth, nEngineHeight );

		if ( ( nVPX > nEngineX ) && ( nVPX < (nEngineX + nEngineWidth) ) && ( nVPY > nEngineY ) && ( nVPY < (nEngineY + nEngineHeight) ) )
		{
			int x = nVPX - nEngineX;
			int y = nVPY - nEngineY;

			float fX = x / (float) nEngineWidth;
			float fY = y / (float) nEngineHeight;

//			Warning( "CViewPortArea click at (%d, %d).  Engine Origin: (%d, %d)  Width: %d  Height %d\n", nVPX, nVPY, nEngineX, nEngineY, nEngineWidth, nEngineHeight );
//			Warning( "Engine Local (%d, %d), (%1.3f, %1.3f)\n", x, y, fX, fY );

			pDoc->SetAutoFocusDepth( fX, fY );
		}
	}

	vgui::input()->GetCursorPos( m_startX, m_startY );

	StartRecording( true );

	return true;
}

template< class T >
bool CameraHelper< T >::OnMouseReleased( vgui::MouseCode code )
{
	if ( m_bMouseCaptured )
		return true;

	m_pOuter->SetAllowKeyBindingChainToParent( true );

	if ( code != MOUSE_LEFT )
		return false;

	m_bLeftMouseDown = false;

	// Restore mouse
	if ( m_startX >= 0 && m_startY >= 0 )
	{
		vgui::input()->SetCursorPos( m_startX, m_startY );
		m_startX = m_startY = -1;
	}

	AcceptCamera();
	return true;
}

template< class T >
void CameraHelper< T >::UpdateOrthoZoom( float distance, bool bForward )
{
	int sign = bForward ? -1 : 1;

	Assert( m_pOuter->IsOrtho() );

	CDmeCamera *pOrtho = m_pOuter->GetWorkCamera();
	if ( pOrtho )
	{
		int nAxis = pOrtho->m_nAxis;

		int nOrthoScale = (int)( 1000.0f * pOrtho->m_flScale[ nAxis ] + 0.5f );
		nOrthoScale = clamp ( nOrthoScale + sign * distance * m_pOuter->GetOrthoZoomFactor(), 1, 100000 );
		pOrtho->m_flScale[ nAxis ] = nOrthoScale / 1000.0f;
		m_pOuter->SetOrthoCamera();
		m_pOuter->GetArea()->GetDocument()->UpdateWorkCamera();
	}
}

template< class T >
bool CameraHelper< T >::OnMouseWheeled( int delta )
{
	if ( m_pOuter->IsOrtho() )
	{

		float distance = 1.0f;

		if ( input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL ) )
		{
			distance /= 10.0f;
		}
		if ( input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT ) )
		{
			distance *= 10.0f;
		}

		// Change ortho scaling
		UpdateOrthoZoom( distance, delta > 0 );
		return true;
	}

	if ( !HasMouseFocus() )
		return false;

	if ( !IsUpdatingCamera() )
		return false;

	if ( !m_bRecording )
	{
		StartRecording( false );
	}

	UpdateCamera( 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, delta );
	return true;
}

template< class T >
bool CameraHelper< T >::OnKeyCodeTyped( vgui::KeyCode code )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return false;

	switch ( code )
	{
	default:
		break;
	case KEY_ESCAPE:
		if ( IsMouseCaptured() )
		{
			m_bMouseCaptured = false;
			input()->SetMouseCapture( NULL );
			m_pOuter->SetAllowKeyBindingChainToParent( true );
			m_startX = m_startY = -1;
			AcceptCamera();
			return true;
		}
		break;
	case KEY_X:
	case KEY_Y:
	case KEY_Z:
		{
			if ( !IsMouseCaptured() && !IsUpdatingCamera() )
			{
				bool bAltDown = vgui::input()->IsKeyDown( KEY_RALT ) || vgui::input()->IsKeyDown( KEY_LALT ) ;
				EnterOrtho( code - KEY_X, bAltDown );
				return true;
			}
		}
		break;
	}

	return false;
}

template< class T >
void CameraHelper< T >::OnKillFocus()
{
	m_bMouseCaptured = false;
	m_bLeftMouseDown = false;
	m_bCameraOrbitMode = false;
	m_bDraggingFocalPlane = false;
	m_pOuter->SetAllowKeyBindingChainToParent( true );
	m_startX = m_startY = -1;
	AcceptCamera();
}

template< class T >
void CameraHelper< T >::GetAbsCameraTransform( matrix3x4_t &matTransform )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return;

	const CDmeDag *pDag = pDoc->GetCurrentCameraOrLight();
	if ( !pDag )
		return;

	pDag->GetAbsTransform( matTransform );
}


template< class T >
void CameraHelper< T >::GetCameraTransform( matrix3x4_t &matTransform )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return;

	const CDmeDag *pDag = pDoc->GetCurrentCameraOrLight();
	if ( !pDag )
		return;

	pDag->GetTransform()->GetTransform( matTransform );
}

template< class T >
void CameraHelper< T >::SetCameraTransform( const matrix3x4_t &matTransform )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return;

	CDmeDag *pDag = pDoc->GetCurrentCameraOrLight();
	if ( !pDag )
		return;

	pDag->GetTransform()->SetTransform( matTransform );
}


template< class T >
void CameraHelper< T >::UpdatePosition( Vector &position, const QAngle &angles, float f, float s, float u )
{
	Vector fwd, side, up;
	AngleVectors( angles, &fwd, &side, &up );

	position += fwd * f;
	position += side * s;
	position += up * u;
}

template< class T >
void CameraHelper< T >::UpdateAngles( QAngle &angles, float pitch, float yaw, float roll )
{
	angles.x += pitch;
	angles.x = clamp( angles.x, -89.0f, 89.0f );

	angles.z += roll;
	angles.z = clamp( angles.z, -179.0f, 179.0f );

	angles.y += yaw;
	if ( angles.y > 180.0f )
	{
		angles.y -= 360.0f;
	}
	else if ( angles.y <= -180.0f )
	{
		angles.y += 360.0f;
	}
}

template< class T >
void CameraHelper< T >::UpdateCameraTransform( float fws, float side, float up, float pitch, float yaw, float roll, float fov )
{
	if ( m_pOuter->IsOrtho() )
	{
		UpdateOrthoCamera( fws, side, up );
		return;
	}

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return;

	const CDmeDag *pDag = pDoc->GetCurrentCameraOrLight();
	if ( !pDag )
		return;

	matrix3x4_t absTransform;
	pDag->GetAbsTransform( absTransform );

	QAngle eyeAngles;
	Vector position;
	MatrixAngles( absTransform, eyeAngles, position );

	UpdateAngles( eyeAngles, pitch, yaw, roll );
	UpdatePosition( position, eyeAngles, fws, side, up );

	AngleMatrix( eyeAngles, position, absTransform );

	matrix3x4_t parentToWorld;
	pDag->GetParentWorldMatrix( parentToWorld );
	matrix3x4_t worldToParent;
	MatrixInvert( parentToWorld, worldToParent );

	matrix3x4_t transform;
	ConcatTransforms( worldToParent, absTransform, transform );

	UpdateCameraTransform( transform, fov );
}

template< class T >
void CameraHelper< T >::UpdateCameraTransform( const matrix3x4_t& transform, float fovChange )
{
	Assert( !m_pOuter->IsOrtho() );

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL || !pDoc->IsLevelLoaded() || pDoc->IsRecordingGameOrNarration() )
		return;

	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pDag = pDoc->GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	if ( !pDag )
		return;

	m_bCameraChanged = true;

	if ( m_bRecording )
	{
		ContinueRecording( transform, fovChange );
	}
	else
	{
		CDisableUndoScopeGuard guard;
		pDag->GetTransform()->SetTransform( transform );
		if ( pFOVXAttr )
		{
			pFOVXAttr->SetValue( pFOVXAttr->GetValue< float >() + fovChange );
		}
		if ( pFOVYAttr )
		{
			pFOVYAttr->SetValue( pFOVYAttr->GetValue< float >() + fovChange );
		}
	}

	pDoc->SetCameraDirty();
}

template< class T >
void CameraHelper< T >::UpdateCamera( float f, float s, float u, float pitch, float yaw, float roll, float fov )
{
	if ( m_bCameraOrbitMode )
		return;
	UpdateCameraTransform( f, s, u, pitch, yaw, roll, fov );
}

template< class T >
void CameraHelper< T >::AcceptCamera()
{
	if ( m_bRecording )
	{
		FinishRecording();
	}
	else
	{
		if ( !m_bCameraChanged )
			return;
		m_bCameraChanged = false;

		// THIS IS A HACK, need a Begin/End undoable operation guard
		// Finish undoable change
		matrix3x4_t final;
		GetCameraTransform( final );

		{
			CDisableUndoScopeGuard guard;
			SetCameraTransform( m_Transform );
		}

		{
			CUndoScopeGuard guard( "Change Camera" );
			SetCameraTransform( final );
		}
		m_Transform = final;
	}

	m_pOuter->GetArea()->GetDocument()->LatchWorkCamera();
}

template< class T >
bool CameraHelper< T >::IsMouseCaptured() const
{
	return m_bMouseCaptured;
}

template< class T >
bool CameraHelper< T >::GetCursor( vgui::HCursor& cursor )
{
	if ( !IsUpdatingCamera() && !m_bDraggingFocalPlane )
		return false;

	cursor = vgui::dc_blank;
	return true;
}

template< class T >
void CameraHelper< T >::EnterOrtho( int nAxis, bool bAltKeyDown )
{
	// Make sure we disable any camera motion we have going
	if ( !m_pOuter->IsOrtho() )
	{
		m_bMouseCaptured = false;
		m_bLeftMouseDown = false;
		m_bCameraOrbitMode = false;
		input()->SetMouseCapture( NULL );
		m_pOuter->SetAllowKeyBindingChainToParent( true );
		m_startX = m_startY = -1;
		AcceptCamera();
	}

	CDmeCamera *pOrtho = m_pOuter->GetWorkCamera();
	if ( !pOrtho )
		return;

	if ( !pOrtho->m_bOrtho )
	{
		for ( int i = 0 ; i < AXIS_COUNT; ++i )
		{
			pOrtho->m_vecLookAt[ i ] = m_pOuter->GetArea()->GetPivotPointWorldSpace();
			Assert( m_pOuter->GetArea()->GetPivotPointWorldSpace().IsValid() );
			Assert( pOrtho->m_vecLookAt[ i ]->IsValid() );
		}
	}

	// Negative axes are 3, 4, 5
	if ( bAltKeyDown )
	{
		nAxis += 3;
	}

	pOrtho->m_nAxis = nAxis;
	m_pOuter->SetOrthoCamera();
	m_pOuter->GetArea()->GetDocument()->LatchWorkCamera();
}

template< class T >
void CameraHelper< T >::UpdateOrthoCamera( float f, float s, float u )
{
	Assert( m_pOuter->IsOrtho() );

	CDmeCamera *pOrtho = m_pOuter->GetWorkCamera();
	if ( !pOrtho )
		return;

	Vector vUp( 0, 1, 0 );
	Vector vRight( 1, 0, 0 );

	switch ( pOrtho->m_nAxis )
	{
	case AXIS_X:
		// forward is 0 1 0
		vUp.Init( 0, 0, 1 );
		vRight.Init( 1, 0, 0 );
		break;
	case AXIS_Y:
		// forward is 0 0 1
		vUp.Init( 1, 0, 0 );
		vRight.Init( 0, -1, 0 );
		break;
	case AXIS_Z:
		// forward is 1 0 0
		vUp.Init( 0, 0, 1 );
		vRight.Init( 0, -1, 0 );
		break;
	case AXIS_X_NEG:
		// forward is 0 1 0
		vUp.Init( 0, 0, 1 );
		vRight.Init( -1, 0, 0 );
		break;
	case AXIS_Y_NEG:
		// forward is 0 0 1
		vUp.Init( -1, 0, 0 );
		vRight.Init( 0, -1, 0 );
		break;
	case AXIS_Z_NEG:
		// forward is 1 0 0
		vUp.Init( 0, 0, 1 );
		vRight.Init( 0, 1, 0 );
		break;
	default:
		Assert( !"Invalid camera axis" );
		break;
	}

	Vector vecLookAt = pOrtho->m_vecLookAt[ pOrtho->m_nAxis ];

	Assert( vecLookAt.IsValid() );
	vecLookAt += ( vUp * f + vRight * s );

	Assert( vecLookAt.IsValid() );
	pOrtho->m_vecLookAt[ pOrtho->m_nAxis ] = vecLookAt;

	m_pOuter->SetOrthoCamera();
	m_pOuter->GetArea()->GetDocument()->UpdateWorkCamera();
}

template< class T >
void CameraHelper< T >::UpdateCameraOrbit( int dx, int dy )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return;

	const CDmeDag *pDag = pDoc->GetCurrentCameraOrLight();
	if ( !pDag )
		return;

	Assert( !m_pOuter->IsOrtho() );

	if ( dx == 0 && 
		dy == 0 )
		return;

	matrix3x4_t absTransform;
	GetAbsCameraTransform( absTransform );

	/*
	QAngle eyeAngles;
	Vector position;
	Vector vpn, vright, vup;
	MatrixPosition( transform, position );
	MatrixVectors( transform, &vpn, &vright, &vup );
	
	// This is a point straight ahead at the same distance as the object
	Vector lookAt = position + m_flOrbitDistance * vpn;

	QAngle rotPitch( -dy, 0, 0 );
	Quaternion qrot;
	AngleQuaternion( rotPitch, qrot );

	Quaternion newOrbit;
	QuaternionMult( m_qPrevOrbit, qrot, newOrbit );

	QAngle ang;
	QuaternionAngles( newOrbit, ang );
	ang[ 2 ] = 0.0f;
	Quaternion flat;
	AngleQuaternion( ang, flat );

	QAngle rotYaw( 0, dx, 0 );
	AngleQuaternion( rotYaw, qrot );

	QuaternionMult( flat, qrot, newOrbit );

	matrix3x4_t matrix;
	QuaternionMatrix( newOrbit, matrix );
	MatrixVectors( matrix, &vpn, &vright, &vup );

	Vector newPos = lookAt - vpn * m_flOrbitDistance;

	for ( int i = 0; i < 4; ++i )
	{
		m_qPrevOrbit[ i ] = newOrbit[ i ];
	}

	AngleMatrix( newOrbit, newPos, transform );

	QuaternionAngles( newOrbit, rotYaw );

	*/

	float flScale = sfm_orbitspeed.GetFloat();

	float fx = (float)dx * flScale;
	float fy = -(float)dy * flScale;

	QAngle eyeAngles;
	Vector position;
	MatrixAngles( absTransform, eyeAngles, position );

	int sign = 0;
	if ( fy > 0 )
	{
		sign = 1;
	}
	else if ( fy < 0 )
	{
		sign = -1;
	}

	float oldPitch = eyeAngles[ 0 ];
	eyeAngles[ 0 ] += fy;
	float newPitch = eyeAngles[ 0 ];

	if ( fabs( fy ) > 0 )
	{
		if ( fabs( oldPitch ) < 89.0f && fabs( newPitch ) >= 89.0f )
		{
			eyeAngles[ 0 ] = oldPitch;
		}
	}

	eyeAngles[ 1 ] += fx;

	for ( int i = 0 ; i < 3; ++i )
	{
		AngleNormalize( eyeAngles[ i ] );
	}

	Quaternion q;
	AngleQuaternion( eyeAngles, q );

	Vector vpn;
	AngleVectors( eyeAngles, &vpn );

	Vector newPos = m_vecLookAt - vpn * m_flOrbitDistance;
	AngleMatrix( q, newPos, absTransform );

//	Msg( "%f %f %f\n", VectorExpand( eyeAngles ) );
	
	matrix3x4_t parentToWorld;
	pDag->GetParentWorldMatrix( parentToWorld );
	matrix3x4_t worldToParent;
	MatrixInvert( parentToWorld, worldToParent );
	matrix3x4_t transform;
	ConcatTransforms( worldToParent, absTransform, transform );

	UpdateCameraTransform( transform, 0 );
}

template< class T >
void CameraHelper< T >::ComputeOrbitDistance()
{
	if ( m_pOuter->IsOrtho() )
		return;

	matrix3x4_t matrix;
	GetAbsCameraTransform( matrix );

	Vector worldPos;
	MatrixAngles( matrix, m_qPrevOrbit, worldPos );

	// Find distance from position to manipulator pivot
	Vector lookAt;
	lookAt = m_pOuter->GetArea()->GetPivotPointWorldSpace();

	Vector delta = lookAt - worldPos;
	m_flOrbitDistance = delta.Length();

	Vector vpn, vright, vup;
	MatrixVectors( matrix, &vpn, &vright, &vup );

	// This is a point straight ahead at the same distance as the object
	m_vecLookAt = worldPos + m_flOrbitDistance * vpn;
}

template< class T >
void CameraHelper< T >::OrthoLookAt( const Vector &lookat )
{
	if ( !m_pOuter->IsOrtho() )
		return;
	CDmeCamera *pOrtho = m_pOuter->GetWorkCamera();
	if ( !pOrtho )
		return;
	pOrtho->m_vecLookAt[ pOrtho->m_nAxis ] = lookat;
	pOrtho->OrthoUpdate();
}


template< class T >
void CameraHelper< T >::UpdateCurveEditing( bool bFinal )
{	
	CEnableUndoScopeGuard enableUndoSG;

	CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
	if ( pGraphEditor == NULL )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc == NULL )
		return;

	DmeTime_t keyTime = pDoc->GetTime();

	CUtlVector< CDmeChannel * > channelList( 0, 4 );
	channelList.AddToTail( m_pPosChannel );
	channelList.AddToTail( m_pRotChannel );
	channelList.AddToTail( m_pFOVXChannel );
	channelList.AddToTail( m_pFOVYChannel );
	channelList.AddToTail( m_pFocalDistChannel );

	pGraphEditor->SetKeysForChannels( channelList, keyTime, bFinal );

	if ( bFinal )
	{
		pGraphEditor->FinishOperation();
	}
}
 
#endif // CAMERAHELPER_H
