//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TRANSFORMMANIPULATOR_H
#define TRANSFORMMANIPULATOR_H
#ifdef _WIN32
#pragma once
#endif

#include "ToolViewportBase.h"
#include "dmearcballrenderable.h"
#include "movieobjects/dmechannel.h"
#include "vgui_controls/ImageList.h"

class CMovieDoc;
class CToolViewportBase;
class CDmeTransform;
class CDmeChannel;
class CDmeTransformPath;
class CDmeManipulatorAxesRenderable;
class C3DMoveTransformTool;
struct LogPreview_t;
struct Context_t;

namespace vgui
{
	class TextImage;
	class IScheme;
}

class CIFMTransformManipulator : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CIFMTransformManipulator, vgui::EditablePanel );
public:

	CIFMTransformManipulator( C3DMoveTransformTool *pParent, char const *panelName, CViewPortArea *pArea );
	virtual ~CIFMTransformManipulator();

	void SetPosition( float flNormalizedX, float flNormalizedY );
	bool IsDragging() const;

	virtual void DoThink();

	virtual void OnThink();

	void Render3DOverlay();

	bool WantsMouseOperations() const;

	bool		SnapCamera( bool bMoveCamera, bool bForce );

	void		ForceHide( bool bState );

	bool		IsMouseOver( int nScreenSpaceMouseX, int nScreenSpaceMouseY );

	bool		ShowHandlesDragging() const;

	AxisSet_t	GetCurrentAxes();

	void		TraceAgainstWorldAndPuppets( const Vector &start, const Vector &fwd, class CBaseTrace &tr, CDmeDag *pSkipDag );

protected:

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnCursorMoved( int mx, int my );
	virtual void OnKeyCodeTyped( vgui::KeyCode code );
	virtual void OnMouseWheeled( int delta );

	virtual vgui::HCursor	GetCursor();

	virtual void Paint();

	void GetNormalizedMouse( float& mx, float &my, bool virtualPos = false );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_INT( OnSetRotationMode, "SetRotationMode", mode );
	MESSAGE_FUNC_INT( OnSetFalloffRotation, "SetFalloffRotation", enable );
	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );
	MESSAGE_FUNC_PARAMS( OnSetTransformWriteMode, "SetTransformWriteMode", params );
	MESSAGE_FUNC( OnToggleTransformMode, "ToggleTransformMode" );

private:

	enum RotationMode_t
	{
		ROTATION_MODE_GLOBAL,
		ROTATION_MODE_LOCAL,
		ROTATION_MODE_TAPER,
		ROTATION_MODE_ISOLATED,
	};

	enum
	{
		DRAG_NONE = 0,
		DRAG_TRANSLATE,
		DRAG_PLANAR_ROTATION,
		DRAG_ORIENTATION,
		DRAG_PIVOT,
	};

	enum ConstraintLockMode_t
	{
		CLM_NONE = 0,
		CLM_TRANSLATE,
		CLM_ORIENTATION,
		CLM_TRANSFORM_SNAP,
	};	


	enum TranslateContriaint_t
	{
		TC_AXIS_X = 0,
		TC_AXIS_Y,
		TC_AXIS_Z,
		TC_AXIS_COUNT,
		TC_PLANE_YZ = TC_AXIS_COUNT,
		TC_PLANE_XZ,
		TC_PLANE_XY,
		TC_PLANE_COUNT
	};

	enum
	{
		TM_ALLOW_TXFORM			= 0x01,
		TM_ALLOW_ORIENTATION	= 0x02,

		TM_ALLOW_ANY = ( TM_ALLOW_TXFORM | TM_ALLOW_ORIENTATION ),
	};

	static const unsigned int DRAG_DT_HISTORY_COUNT = 8;


	int			GetDragModeForMouse( int lx, int ly );
	bool		IsMouseOverManipulator( int lx, int ly );
	
	void		CreateRingMeshes();
	void		DestroyRingMeshes();
	void		DrawRingMesh( CMatRenderContextPtr &pRenderContext, TranslateContriaint_t plane, const RadianEuler &rotation, const Vector &offset );

	float		GetRotationAngleFromMousePos( int mx, int my );
	void		AdjustColor( Color& clr, int mode );
	AxisSet_t	GetAxesForKeys( bool checkConstraintMode );
	void		ComputeLineSizes( const Vector& vecWorldPos, const Vector& vecNormal, int nScreenSpaceMouseX, int nScreenSpaceMouseY, float *pflLength, float *pflWidth, float *pflInnerLength );
	void		GetTraceForMouse( Vector& org, Vector& fwd );
	void		GetTraceForMouse( float mx, float my, Vector& org, Vector& fwd );
	void		GetTimeSelectionParams( DmeLog_TimeSelection_t& params ) const;

	void		AbortDrag();

	void		OnStartDrag();
	void		OnContinueDrag();
	void		OnFinishDrag();
		
	void		UpdateCurveEditing( bool bFinal );

	int			DetermineAllowableManipulations();
	int			GetAllowableManipulationsForControl( const LogPreview_t *lp ) const;
	bool		ShouldPaint();
	bool		ShouldDrawTransformModeButton();

	int			SelectedConstraintAxis( const Vector& org, const Vector &fwd, const Vector& pivotWorldSpace, const Vector& normal, const matrix3x4_t transformBasis ) const;

	bool		AllowPivotOffset() const;
	bool		AllowAncestorManipulation() const;
	void		AddRotationModeMenuItem( vgui::Menu *pMenu, const char *pItemName, RotationMode_t rotationMode );
	void		AddTransformMenuItem( vgui::Menu *pMenu, const char *pItemName, TransformWriteMode_t writeMode );
	void		CalculateDistanceFactors( const Context_t *pPrimaryContext, CUtlLinkedList< LogPreview_t* > &controls, CUtlVector< int > &distances, CUtlVector< float > &distanceFactors ) const;
	float		CalcSmoothDt( float dt );
	void		ApplyRotationToContext( Quaternion &deltaRotation, const Vector &pivotOffset, LogPreview_t *lp ) const;
	Quaternion	ApplyIsolatedRotation( const Quaternion &deltaRot, int ctxDist, float dt ) const;

	void		SwitchToWorkCameraAndSnapCamera();
	void		ApplyMouseDeltaAsCameraRotation( float dx, float dy );
	Quaternion	ComputeDeltaQuaternion( const Vector &v1, const Vector &v2 );
	void		RotateContext( 
					int context, LogPreview_t *lp,
					const Vector &vBoneSpacePivot, const Quaternion &qDeltaRotation, 
					float smoothDt, const CUtlVector< int > &distances, const CUtlVector< float > &distanceFactors );

	C3DMoveTransformTool *m_pParent;

	int			m_DragMode;
	int			m_nDragPos[ 2 ];
	int			m_nClickPos[ 2 ];
	int			m_nVirtualPos[ 2 ];
	float		m_flDelta[ 2 ];
	int			m_nClickOffset[ 2 ];  // How far away from center of Panel the original click was
	int			m_nRadius;


	struct ManipulatorContext_t
	{
		ManipulatorContext_t() : m_flDepthScale( 0.0f )
		{
			m_AccumulatedDepthChange.Init();
			m_PreviousDepthChange.Init();
			m_nLatchMouse[ 0 ] = m_nLatchMouse[ 1 ] = 0;
			m_nLatchVirtualPos[ 0 ] = m_nLatchVirtualPos[ 1 ] = 0;
		}

		// During translate, these variables help us maintain the position when toggling the "alt" key depth change mode on / off
		int							m_nLatchMouse[ 2 ];
		int							m_nLatchVirtualPos[ 2 ];
		Vector						m_AccumulatedDepthChange;
		Vector						m_PreviousDepthChange;
		float						m_flDepthScale;
	};

	ManipulatorContext_t	m_manipContext; // state that was in Context_t that shouldn't have been

	matrix3x4_t m_CameraToWorld;

	float		m_flPlanarRotation;
	float		m_flPlanarRotationStart;
	float		m_flPlanarRotationOffset;
	float		m_flDragLastTime;
	float		m_flDragDtHistory[ DRAG_DT_HISTORY_COUNT ];
	float		m_flManipWorldRadius;
	CMovieDoc	*m_pDoc;
	CViewPortArea *m_pViewPortArea;
	int				m_nDragStart[ 2 ];
	bool			m_bOldAltDown;
	bool			m_bOldCtrlDown;
	AxisSet_t		m_OriginalAxes;
	Vector			m_vLatchedCameraFwd;
	bool			m_bTranslatingAroundCamera;
	bool			m_bAllowCameraLookAtAndSurfaceSnapModes;

	CMaterialReference			m_pWhite;
	bool						m_bUseLayerRecording : 1;
	bool						m_bWouldTranslate : 1;
	bool						m_bSaveProgressive : 1;
	bool						m_bForceHide : 1;
	bool						m_bManipulateInFalloff : 1;	// Apply the rotation through the falloff instead of interpolating
	bool						m_bPivotSnap : 1; // Flag set when entering pivot snap mode
	bool						m_bCurveEditMode : 1; // Flag set when the manipulator is being used in conjunction with the graph editor

	ConstraintLockMode_t		m_ConstraintLockMode;
	int							m_ConstraintLockDragType;	// DRAG_NONE, etc.
	TranslateContriaint_t		m_ConstraintTranslateType;	// Axis or plane to which translation is constrained

	RotationMode_t				m_RotationMode;	// Mode specifying how rotation is to be applied to multiple selections
	
	CDmeArcBallHelper			*m_pArcBallHelper;

	matrix3x4_t	m_AxesMatrix;
	bool		m_bAxesVisible;

	Vector		m_vecSavedPivotWorldSpace;

	int			m_nAllowableManipulations;
	vgui::TextImage	*m_pLabel;
	vgui::Button	*m_pModeButton;
	vgui::ImageList	m_ModeImages;
	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;

	CUtlVector< ModifyChannel > m_ActiveChannels;	// List of channels and specific components which are actively being modified by the the manipulator

	IMesh		*m_pMeshRing[ 3 ];		// Array of meshes used to display the manipulator ring for each of the axis planes
	IMesh		*m_pMeshRingSelected;	// Pointer to the mesh used to display the manipulator ring for the selected plane

};


#endif // TRANSFORMMANIPULATOR_H

