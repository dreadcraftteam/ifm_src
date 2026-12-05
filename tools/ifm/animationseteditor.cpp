//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "AnimationSetEditor.h"
#include "movieobjects/animsetattributevalue.h"
#include "vgui_controls/ComboBox.h"
#include "vgui_controls/ToggleButton.h"
#include "vgui_controls/FileOpenDialog.h"
#include "vgui/ILocalize.h"

// The tool subpanels
#include "dme_controls/BaseAnimSetControlGroupPanel.h"
#include "AnimSetAttributeSliderPanel.h"
#include "AnimSetPresetFaderPanel.h"

#include "movieobjects/dmeclip.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmerig.h"
#include "movieobjects/exportfacialanimation.h"
#include "moviemaker.h"
#include "moviedoc.h"
#include "dme_controls/dmecontrols_utils.h"
#include "vgui_controls/MessageBox.h"
#include "createsfmanimation.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "dmegameparticlesystem.h"
#include "ClipEditorTimelinePage.h"
#include "sfmobjects/sfmrigutils.h"
#include "toolviewportpage.h"
#include "tier2/fileutils.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "viewportarea.h"
#include "AnimationSetCreateDialog.h"
#include "matsys_controls/sequencepicker.h"
#include "matsys_controls/MDLPicker.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

bool ClipHasAnimationSetByThisName( CDmeFilmClip *clip, const char *name );


#define ANIMATION_SET_EDITOR_BUTTONTRAY_YPOS 12

CAnimationSetEditor::CAnimationSetEditor( vgui::Panel *parent, char const *className, CAnimationSetControl *pAnimationSetController ) :
	BaseClass( parent, className, pAnimationSetController ),
	m_Images( false ),
	m_pDoc( NULL )
{
	const char *modes[] =
	{
		"AS_OFF",
		"AS_PREVIEW",
		"AS_RECORD",
		"AS_PLAYBACK",
		"AS_CURVEEDIT",
	};

	const char *imagefiles[] =
	{
		"tools/ifm/icon_recordingmode_off",
		"tools/ifm/icon_recordingmode_preview",
		"tools/ifm/icon_recordingmode_record",
		"tools/ifm/icon_recordingmode_playback",
		"tools/ifm/icon_recordingmode_curveedit"
	};

	int i;
	for ( i = 0 ; i < NUM_AS_RECORDING_STATES; ++i )
	{
		m_pState[ i ] = new ToggleButton( this, modes[ i ], "" );
		m_pState[ i ]->SetContentAlignment( Label::a_center );
		m_pState[ i ]->AddActionSignalTarget( this );
		m_pState[ i ]->SetVisible( true );
		m_pState[ i ]->SetKeyBoardInputEnabled( false );
	}

	m_pSelectionModeType = new ToggleButton( this, "AnimSetSelectionModeType", "" );
	m_pSelectionModeType->SetContentAlignment( Label::a_center );
	m_pSelectionModeType->AddActionSignalTarget( this );
	m_pSelectionModeType->SetSelected( false );
	m_pSelectionModeType->SetKeyBoardInputEnabled( false );

	//	m_Images.AddImage( scheme()->GetImage( "tools/ifm/icon_lock", false ) );
	//	m_Images.AddImage( scheme()->GetImage( "tools/ifm/icon_eyedropper", false ) );
	//	m_Images.AddImage( scheme()->GetImage( "tools/ifm/icon_selectionmodeactive", false ) );
	m_Images.AddImage( scheme()->GetImage( "tools/ifm/icon_selectionmodeattached", false ) );
	for ( i = 0; i < NUM_AS_RECORDING_STATES; ++i )
	{
		m_Images.AddImage( scheme()->GetImage( imagefiles[ i ], false ) );
	}

	int w, h;
	m_Images.GetImage( 1 )->GetContentSize( w, h );
	m_Images.GetImage( 1 )->SetSize( w, h );
	m_Images.GetImage( 2 )->GetContentSize( w, h );
	m_Images.GetImage( 2 )->SetSize( w, h );

	m_pSelectionModeType->SetVisible( true );

	m_hFileOpenStateMachine = new vgui::FileOpenStateMachine( this, this );
	m_hFileOpenStateMachine->AddActionSignalTarget( this );

	SetRecordingState( AS_PLAYBACK, true );

	m_pController->AddControlSelectionChangedListener( this );
	g_pMovieMaker->AddDocumentChangedListener( this );
}

CAnimationSetEditor::~CAnimationSetEditor()
{
	m_pController->RemoveControlSelectionChangedListener( this );
}

CAnimationSetControl *CAnimationSetEditor::GetController()
{
	return ( CAnimationSetControl* )m_pController;
}

void CAnimationSetEditor::CreateToolsSubPanels()
{
	m_hControlGroup = new CBaseAnimSetControlGroupPanel( (Panel *)NULL, "AnimSetControlGroup", this, true );
	m_hPresetFader = new CAnimSetPresetFaderPanel( (Panel *)NULL, "AnimSetPresetFader", this );
	m_hAttributeSlider = new CAnimSetAttributeSliderPanel( (Panel *)NULL, "AnimSetAttributeSliderPanel", this );
}

void CAnimationSetEditor::OnActivatePresetQuickMenu()
{
	if ( g_pMovieMaker->GetViewport() )
	{
		g_pMovieMaker->GetViewport()->OnActivatePresetQuickMenu();
	}
}

void CAnimationSetEditor::OnRepeatQuickPreset()
{
	if ( g_pMovieMaker->GetViewport() )
	{
		g_pMovieMaker->GetViewport()->OnRepeatQuickPreset();
	}
}

void CAnimationSetEditor::OnCreateGroup()
{
	CUndoScopeGuard guard( "Create group" );

	m_hControlGroup->CreateGroupFromSelectedControls();
}

void CAnimationSetEditor::OnSelectAll()
{
	if ( g_pMovieMaker->GetTimelinePage()->IsAnimationSetOverlayVisible() )
	{
		g_pMovieMaker->GetTimelinePage()->OnKBSelectAll();
	}
}

void CAnimationSetEditor::OnTimeSelectionInvert()
{
	if ( g_pMovieMaker->GetTimelinePage()->IsAnimationSetOverlayVisible() )
	{
		g_pMovieMaker->GetTimelinePage()->OnTimeSelectionInvert();
	}
}

void CAnimationSetEditor::ChangeAnimationSetClip( CDmeFilmClip *pFilmClip )
{
	BaseClass::ChangeAnimationSetClip( pFilmClip );

	if ( m_pDoc )
	{
		m_pDoc->OnAnimationSetFilmClipChanged( pFilmClip );
	}
}

void CAnimationSetEditor::OnDataChanged( int notifyFlags, int nNotifySource )
{
	if ( ( notifyFlags & NOTIFY_CHANGE_TOPOLOGICAL ) == 0 )
		return;

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	GetSize( w, h );

	int ypos = ANIMATION_SET_EDITOR_BUTTONTRAY_YPOS;

	int xpos = w - 25;
	m_pSelectionModeType->SetBounds( xpos, ypos, 20, 20 );
	for ( int i = NUM_AS_RECORDING_STATES - 1; i >= 0 ; --i  )
	{
		xpos -= 23;
		m_pState[ i ]->SetBounds( xpos, ypos, 20, 20 );
	}
}

void CAnimationSetEditor::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pSelectionModeType->ClearImages();
	m_pSelectionModeType->AddImage( m_Images.GetImage( 1 ), 0 );

	for ( int i = 0; i < NUM_AS_RECORDING_STATES; ++i )
	{
		m_pState[ i ]->ClearImages();
		m_pState[ i ]->AddImage( m_Images.GetImage( i + 2 ), 0 );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnDocumentChanged( KeyValues *data )
{
	// Reset animation sets
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
		m_pDoc->AddSelectedClipChangedListenter( this );
	}

	bool bIsSelected = g_pMovieMaker->GetTimeSelectionModeType() != CIFMTool::MODE_DETACHED;
	m_pSelectionModeType->SetSelected( bIsSelected );
	m_pSelectionModeType->ForceDepressed( bIsSelected );
}

void CAnimationSetEditor::OnButtonToggled( KeyValues *params )
{
	Panel *ptr = reinterpret_cast< Panel * >( params->GetPtr( "panel" ) );
	if ( ptr == m_pSelectionModeType )
	{
		// FIXME, could do this with MESSAGE_FUNC_PARAMS and look up "panel" ptr and compare to figure out which button was manipulated...
		g_pMovieMaker->SetTimeSelectionModeType( !m_pSelectionModeType->IsSelected() ? CIFMTool::MODE_DETACHED : CIFMTool::MODE_ATTACHED );
	}
	else
	{
		for ( int i = 0; i < NUM_AS_RECORDING_STATES; ++i )
		{
			if ( ptr == m_pState[ i ] )
			{
				SetRecordingState( (RecordingState_t)i, true );
				break;
			}
		}
	}
}

void CAnimationSetEditor::OnSelectedClipChanged()
{
	// See if there's only one clip selected and we're not locked
	//	if ( m_pLockButton->IsSelected() )
	//		return;

	if ( !m_pDoc )
		return;

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	if ( selected.Count() != 1 )
		return;

	CDmeFilmClip *sel = selected[ 0 ];
	Assert( sel );
	if ( sel == m_pController->GetAnimationSetClip() )
		return;

	ChangeAnimationSetClip( sel );
}


void CAnimationSetEditor::SetRecordingState( RecordingState_t state, bool updateSettings )
{
	if ( updateSettings )
	{
		CUndoScopeGuard guard( "Change Recording State" );

		g_pMovieMaker->SetRecordingState( state );

		// Finish any currently active recording layer.
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->FinishModificationLayer();
	}

	GetController()->SetRecordingState( state, updateSettings );

	// Update the active tool in the viewport based on the new recording mode
	CToolViewportPage *pViewport = g_pMovieMaker->GetViewport();
	if ( pViewport )
	{
		CViewPortArea *pArea = pViewport->GetViewportArea();
		if ( pArea )
		{
			pArea->ActivateToolForRecordingState( state );
		}
	}

	// Reset buttons as needed
	for ( int i = 0; i < NUM_AS_RECORDING_STATES; ++i )
	{
		if ( (RecordingState_t)i == state )
		{
			m_pState[ i ]->SetSelected( true );
			m_pState[ i ]->ForceDepressed( true );
		}
		else
		{
			m_pState[ i ]->SetSelected( false );
			m_pState[ i ]->ForceDepressed( false );
		}
	}
}


//-----------------------------------------------------------------------------
// Called by the context menu to reattach the animation set to a model
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnReattachToModel( KeyValues *pParams )
{
	if ( CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" ) )
	{
		CUndoScopeGuard guard( "Reattach Model to Animation Set" );
		ReattachAnimationSetToGameModel( pAnimSet, m_pController->GetAnimationSetClip() );
	}

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnRebuildControlGroups( KeyValues *pParams )
{	
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );

	if ( pAnimSet )
	{
		CUndoScopeGuard guard( "Rebuild control groups" );
		RebuildControlGroupsForAnimationSet( pAnimSet );
	}

	OnControlsAddedOrRemoved();
}


void CAnimationSetEditor::OnBakeProceduralBones( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );

	if ( pAnimSet )
	{
		CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
		BakeProceduralBones( pAnimSet, pGameModel );
	}

	OnControlsAddedOrRemoved();
}


void CAnimationSetEditor::OnEnableProceduralBones( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );

	if ( pAnimSet )
	{
		CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
		EnableProceduralBones( pAnimSet, pGameModel );
	}

	OnControlsAddedOrRemoved();
}


void CAnimationSetEditor::OnAddLocalViewTargetControl( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CDmeFilmClip *pFilmClip = m_pController->GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	if ( pAnimSet->FindControl( "localViewTargetFactor" ) )
		return;

	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
		return;

	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pGameModel );
	if ( !pChannelsClip )
		return;

	CUndoScopeGuard guard( "Add localViewTarget Control" );
	AddLocalViewTargetControl( pFilmClip, pAnimSet, pGameModel, pChannelsClip );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnAddEyeConvergenceControl( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CDmeFilmClip *pFilmClip = m_pController->GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	if ( pAnimSet->FindControl( "eyes_convergence" ) )
		return;

	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
		return;

	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pGameModel );
	if ( !pChannelsClip )
		return;

	CUndoScopeGuard guard( "Add eyes_convergence Control" );
	AddEyeConvergenceControl( pAnimSet, pGameModel, pChannelsClip );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnAddViewTargetControl( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CDmeFilmClip *pFilmClip = m_pController->GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	if ( pAnimSet->FindControl( "viewTarget - pos" ) || pAnimSet->FindControl( "viewTarget - rot" ) )
		return;

	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
		return;

	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pGameModel );
	if ( !pChannelsClip )
		return;

	CUndoScopeGuard guard( "Add viewTarget Control" );
	AddViewTargetControl( pFilmClip, pAnimSet, pGameModel, pChannelsClip );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnAddFireWeaponEffects( KeyValues *pParams )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;	

	CDmeGameModel *pGameModel = GetElementKeyValue< CDmeGameModel >( pParams, "gameModel" );
	if ( !pGameModel )
		return;

	pDoc->AddFireWeaponEffects( pGameModel, pParams->FindKey( "left" ) != NULL, pParams->GetInt( "left" ) != 0 );
}

void CAnimationSetEditor::OnViewThroughLight( KeyValues	*pParams )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;	

	CDmeProjectedLight *pLight = GetElementKeyValue< CDmeProjectedLight >( pParams, "light" );
	if ( !pLight )
		return;

	pDoc->UseLightAsCamera( pLight );
}

void CAnimationSetEditor::OnResampleAtBookmarks()
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	pDoc->ResampleAtBookmarks();
}

void CAnimationSetEditor::OnKBCancelModificationLayer()
{
	g_pMovieMaker->CancelModificationLayer();
}

void CAnimationSetEditor::OnKBFinishModificationLayer()
{
	g_pMovieMaker->CompleteModificationLayer();
}


//-----------------------------------------------------------------------------
// Purpose: Reset the pivot offset of the currently active transform to the 
// local origin of the transform.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnResetTransformPivot( int viewCenter )
{
	GetController()->ResetTransformPivot( viewCenter != 0 );
}


//-----------------------------------------------------------------------------
// Set the parent dag of the work camera
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnSetWorkCameraParent( KeyValues *pParams )
{
	CDmeDag *pParentDag = GetElementKeyValue< CDmeDag >( pParams, "dag" );
	m_pController->SetWorkCameraParent( pParentDag );	
}


//-----------------------------------------------------------------------------
// Set the specified dag as the override parent of the currently selected dags
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnSetOverrideParent( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	CDmeDag *pParentDag = GetElementKeyValue< CDmeDag >( pParams, "parentDag" );
	bool bPosition = pParams->GetBool( "position" );
	bool bRotation = pParams->GetBool( "rotation" );
	GetController()->SetOverrideParentOnDag( pTargetDag, pParentDag, bPosition, bRotation );
}


//-----------------------------------------------------------------------------
// Toggle the override parent of the specified dag node. 
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleDagLock( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	bool bTogglePosition = pParams->GetBool( "position" );
	bool bToggleRotation = pParams->GetBool( "rotation" );
	GetController()->ToggleOverrideParentOnDag( pTargetDag, bTogglePosition, bToggleRotation );
}


//-----------------------------------------------------------------------------
// Create and display the right click context menu for the lock 
// ( parent override ) settings of the specified dag node
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnOpenLockContextMenu( KeyValues *pParams )
{
	
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	bool bPosition = pParams->GetBool( "position" );
	bool bRotation = pParams->GetBool( "rotation" );

	if ( pTargetDag == NULL )
		return;
	
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	KeyValues *pSelectParentKV = NULL;
	const CDmeDag *pOverrideParent = pTargetDag->GetOverrideParent();
	if ( pOverrideParent )
	{
		pSelectParentKV = new KeyValues( "SelectDag", "targetDag", pOverrideParent->GetHandle() );
	}

	int nSelectParentId = m_hContextMenu->AddMenuItem( "#SelectOverrideParent", pSelectParentKV, this );
	m_hContextMenu->SetItemEnabled( nSelectParentId, ( pSelectParentKV != NULL ) );

	
	// If the is a single dag selected and it may be set as the override parent of the target dag construct
	// the appropriate message to set the selected dag as the override parent and enable the menu item.
	KeyValues *pLockToSelectedKV = NULL;
	if ( !GetController()->AreMultipleTransformsSelected() )
	{
		CDmeTransformControl *pSelectedControl = GetController()->GetMostRecentlySelectedTransformControl();
		if ( pSelectedControl )
		{
			CDmeDag *pSelectedDag = pSelectedControl->GetDag();
			if ( pSelectedDag )
			{
				if ( !pTargetDag->IsAncestorOfDag( pSelectedDag ) && ( pTargetDag != pSelectedDag ) )
				{
					pLockToSelectedKV = new KeyValues( "SetOverrideParent" );
					pLockToSelectedKV->SetInt( "parentDag", pSelectedDag->GetHandle() );
					pLockToSelectedKV->SetInt( "targetDag", pTargetDag->GetHandle() );
					pLockToSelectedKV->SetBool( "position", bPosition );
					pLockToSelectedKV->SetBool( "rotation", bRotation );
				}
			}
		}
	}
	
	int nLockToSelectedId = m_hContextMenu->AddMenuItem( "#LockToSelected", pLockToSelectedKV, this );
	m_hContextMenu->SetItemEnabled( nLockToSelectedId, ( pLockToSelectedKV != NULL ) );

	Menu::PlaceContextMenu( this, m_hContextMenu.Get() );
}

//-----------------------------------------------------------------------------
// Select the control group for the specified dag node
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnSelectDag( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	if ( pTargetDag )
	{
		GetController()->SelectControlForDag( pTargetDag, SELECTION_SET );
	}
}

//-----------------------------------------------------------------------------
// Move the selected transforms to the position of selected transform at the 
// current head time.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnMoveToTransform( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	GetController()->MoveSelectedTransformsToTarget( pTargetDag );
}


//-----------------------------------------------------------------------------
// Process the message which requests that the selected transforms are modified
// to behave as if attached to the target transform for the selected time 
// selection.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnAttachToTransform( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	GetController()->AttachSelectedTransformsToTarget( pTargetDag, vec3_origin, true );
}


//-----------------------------------------------------------------------------
// Process the message which requests that the selected transforms are modified
// to be locked to the target transform for the selected time selection. The
// difference between this and the behavior of AttachToTransform is that the
// current position and orientation of the selected transforms are ignored such
// that the transforms exactly match the target for the time selection.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnLockToTransform( KeyValues *pParams )
{
	CDmeDag *pTargetDag = GetElementKeyValue< CDmeDag >( pParams, "targetDag" );
	GetController()->AttachSelectedTransformsToTarget( pTargetDag, vec3_origin, false );
}


//-----------------------------------------------------------------------------
// Process the message requesting that the constraints be removed from a 
// specified dag node. 
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnRemoveConstraints()
{
	GetController()->RemoveConstraintsFromSelectedDags();
}


//-----------------------------------------------------------------------------
// Process the message requesting to bake the constrained animation of the 
// specified dag into its transform logs
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnBakeConstraints()
{
	GetController()->BakeConstraintsOnSelectedDags();
}


//-----------------------------------------------------------------------------
// Attach the selected transform to the current view at the focal distance.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnAttachToView()
{
	const CDmeDag* pCameraOrLight = m_pDoc->GetCurrentCameraOrLight();
	if ( !pCameraOrLight )
		return;

	// Calculate the position relative to the camera where the target transform is to be placed.
	matrix3x4_t cameraMat;
	Vector viewDirection;
	pCameraOrLight->GetAbsTransform( cameraMat );
	MatrixGetColumn( cameraMat, 0, viewDirection );

	const CDmeCamera *pCamera = CastElement< CDmeCamera >( pCameraOrLight );
	float flFocalDistance = ( pCamera != NULL ) ? pCamera->GetFocalDistance() : 72.0f;
	Vector vecOffset = viewDirection * flFocalDistance;

	GetController()->AttachSelectedTransformsToTarget( pCameraOrLight, vecOffset, false );
}


//-----------------------------------------------------------------------------
// Purpose: Handle the menu option to import a sequence
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnImportSequence( KeyValues *params )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( params, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	// Get the Game model from the animation set
	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
		return;

	// Use the handle of the handle of the mdl from the game model to get the name.
	MDLHandle_t mdlHandle = pGameModel->GetModelHandle();
	const char *pMdlName = g_pMDLCache->GetModelName( mdlHandle );
	if ( !pMdlName || !*pMdlName )
		return;

	// Create the sequence picker frame to select the sequence which is to be imported.
	CSequencePickerFrame *pSequencePickerDialog = new CSequencePickerFrame( this, CSequencePicker::PICK_SEQUENCES | CSequencePicker::PICK_SEQUENCE_PARAMETERS );
	pSequencePickerDialog->AddActionSignalTarget( this );
	pSequencePickerDialog->DoModal( pMdlName );
}


//-----------------------------------------------------------------------------
// Purpose: Handle the selection of a sequence to be imported from the sequence
// picker frame.
// Input  : pKeyValues - key value parameters containing the name of the 
//			selected sequence.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnSequenceSelected( KeyValues *pKeyValues )
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();

	if ( ( pDoc == NULL ) || ( pTimelinePage == NULL ) )
		return;

	const char *pPoseName = pKeyValues->GetString( "sequence" );
	bool bRootMotion = pKeyValues->GetBool( "rootMotion", false );

	int nNumLayers = pKeyValues->GetInt( "numLayers", 0 );
	CUtlVector< MDLSquenceLayer_t > layers;
	
	char layerName[ 32 ];
	for ( int iLayer = 0; iLayer < nNumLayers; ++iLayer )
	{
		V_snprintf( layerName, sizeof( layerName ), "layer%i", iLayer );
		KeyValues *pLayerData = pKeyValues->FindKey( layerName, false );
		if ( pLayerData )
		{
			MDLSquenceLayer_t layer;
			layer.m_flWeight = pLayerData->GetFloat( "weight", 0.0f );
			layer.m_nSequenceIndex = pLayerData->GetInt( "sequence", -1 );
			if ( ( layer.m_nSequenceIndex >= 0 ) && ( layer.m_flWeight > 0 ) )
			{
				layers.AddToTail( layer );
			}
		}
	}


	int nNumParams = pKeyValues->GetInt( "numPoseParameters", 0 );
	CUtlVector< float > poseParameters( 0, nNumParams );

	char poseParameterName[ 32 ];
	for ( int i = 0; i < nNumParams; ++i )
	{
		V_snprintf( poseParameterName, sizeof( poseParameterName ), "poseParameter%i", i );
		poseParameters.AddToTail( pKeyValues->GetFloat( poseParameterName ) );
	}


	DmeTime_t currentTime = pDoc->GetTime();
	DmeTime_t importDuration = DMETIME_ZERO;
	CUtlVector< KeyValues * > importData;
	GetController()->ImportSequence( importData, importDuration, pPoseName, &poseParameters, &layers, bRootMotion );

	// Add the sample data key values list to the clipboard
	if ( importData.Count() > 0 )
	{		
		CUndoScopeGuard undoSg( "Import Sequence" );

		// Paste the samples using the modification layer
		pDoc->PasteSamplesFromKeyValuesInLayer( g_pMovieMaker->GetTimeSelection(), importData, true, false, false, -1.0f, false );
	}
	
	{
		CDisableUndoScopeGuard disableUndoSg;
		DestroyLayerData( importData );
	}
}


//-----------------------------------------------------------------------------
// Imports a specific channels clip into the animation set
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnImportConfirmed( KeyValues *pParams )
{
	KeyValues *pImportParams = pParams->FindKey( "context" );
	CDmeChannelsClip *pChannelsClip = GetElementKeyValue< CDmeChannelsClip >( pImportParams, "channelsClip" );

	if ( pParams->GetInt( "operationPerformed" ) != 0 )
	{
		CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pImportParams, "animset" );
		if ( !pAnimSet )
			return;

		bool bVisibleOnly = pImportParams->GetInt( "visibleOnly" ) != 0;
		const char *pFilename = pImportParams->GetString( "filename", NULL );

		GetController()->ImportAnimations( pChannelsClip, bVisibleOnly, pAnimSet, pFilename );
	}

	// Cleanup the file
	CDisableUndoScopeGuard sg;
	g_pDataModel->RemoveFileId( pChannelsClip->GetFileId() );
}

//-----------------------------------------------------------------------------
// Called by CDmePickerFrame in SelectImportAnimation
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnImportAnimationSelected( KeyValues *pParams )
{
	KeyValues *pContextKeyValues = pParams->FindKey( "context" );
	CDmeChannelsClip *pChannelsClip = GetElementKeyValue< CDmeChannelsClip >( pParams, "dme" );
	if ( pChannelsClip )
	{
		bool bVisibleOnly = pContextKeyValues->GetInt( "visibleOnly" ) != 0;
		CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pContextKeyValues, "animset" );
		GetController()->ShowImportAnimationConfirmationDialog( pChannelsClip, bVisibleOnly, pAnimSet, pContextKeyValues->GetString( "filename", NULL ) );
	}
	else
	{
		OnImportAnimationCancelled( pParams );
	}
}


//-----------------------------------------------------------------------------
// Called by CDmePickerFrame in SelectImportAnimation
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnImportAnimationCancelled( KeyValues *pParams )
{
	KeyValues *pContextKeyValues = pParams->FindKey( "context" );
	CDmElement *pAnimationList = GetElementKeyValue<CDmElement>( pContextKeyValues, "animationList" );

	// Cleanup the file
	if ( pAnimationList )
	{
		CDisableUndoScopeGuard sg;
		g_pDataModel->RemoveFileId( pAnimationList->GetFileId() );
	}
}

//-----------------------------------------------------------------------------
// Called by the FileOpenDialog in OnImportAnimation
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnFileSelected( KeyValues *kv )
{
	KeyValues *pContextKeyValues = kv->FindKey( "LoadRigScript" );
	if ( pContextKeyValues )
	{
		GetController()->OnLoadRigScript_FileSelected( kv );
		return;
	}

	if ( kv->FindKey( "ImportAnimation" ) )
	{
		GetController()->OnImportAnimation_FileSelected( kv );
		return;
	}

	if ( kv->FindKey( "ExportAnimation" ) )
	{
		GetController()->OnExportAnimation_FileSelected( kv );
		return;
	}

	Assert( 0 );
}

//-----------------------------------------------------------------------------
// Called by the context menu to export animation files
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnExportAnimation( KeyValues *pParams )
{
	// Compute starting directory
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	KeyValues *pContextKeyValues = pParams->MakeCopy();
	FileOpenDialog *pDialog = new FileOpenDialog( this, "Select Animation File Name", false, pContextKeyValues );
	//	pDialog->SetStartDirectoryContext( "animation_set_import_animation", pStartingDir );
	pDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pDialog->AddFilter( "*.dmx", "Animation file (*.dmx)", true );
	pDialog->AddActionSignalTarget( this );
	pDialog->DoModal();
}

//-----------------------------------------------------------------------------
// Called by the context menu to import animation files
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnImportAnimation( KeyValues *pParams )
{
	// Compute starting directory
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );

	char pStartingDir[ MAX_PATH ];
	if ( !pGameModel )
	{
		GetModContentSubdirectory( "models", pStartingDir, sizeof(pStartingDir) );
	}
	else
	{
		char pModelName[ MAX_PATH ];
		studiohdr_t *pStudioHdr = pGameModel->GetStudioHdr();
		Q_StripExtension( pStudioHdr->name, pModelName, sizeof(pModelName) );

		char pRelativePath[ MAX_PATH ];
		Q_snprintf( pRelativePath, sizeof(pRelativePath), "models/%s/animations/dmx", pModelName );
		GetModContentSubdirectory( pRelativePath, pStartingDir, sizeof(pStartingDir) );
		if ( !g_pFullFileSystem->IsDirectory( pStartingDir ) )
		{
			Q_snprintf( pRelativePath, sizeof(pRelativePath), "models/%s", pModelName );
			GetModContentSubdirectory( pRelativePath, pStartingDir, sizeof(pStartingDir) );
			if ( !g_pFullFileSystem->IsDirectory( pStartingDir ) )
			{
				GetModContentSubdirectory( "models", pStartingDir, sizeof(pStartingDir) );
			}
		}
	}

	KeyValues *pContextKeyValues = pParams->MakeCopy();
	FileOpenDialog *pDialog = new FileOpenDialog( this, "Select Animation File Name", true, pContextKeyValues );
	pDialog->SetStartDirectoryContext( "animation_set_import_animation", pStartingDir );
	pDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pDialog->AddFilter( "*.dmx", "Animation file (*.dmx)", true );
	pDialog->AddActionSignalTarget( this );
	pDialog->DoModal();
}


//-----------------------------------------------------------------------------
// Main entry point for exporting facial animation
//-----------------------------------------------------------------------------
void CAnimationSetEditor::SetupFileOpenDialog( vgui::FileOpenDialog *pDialog, 
												  bool bOpenFile, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	// Compute starting directory
	char pStartingDir[ MAX_PATH ];
	GetModSubdirectory( "scenes", pStartingDir, sizeof(pStartingDir) );

	Assert( !bOpenFile );
	pDialog->SetTitle( "Save Facial Animation As", true );

	Assert( !V_strcmp( pFileFormat, "facial_animation" ) );
	pDialog->SetStartDirectoryContext( "facial_animation_export", pStartingDir );
	pDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pDialog->AddFilter( "*.dmx", "Facial animation file (*.dmx)", true, pFileFormat );
}

bool CAnimationSetEditor::OnReadFileFromDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	Assert( 0 );
	return false;
}


//-----------------------------------------------------------------------------
// Called when it's time to write the file
//-----------------------------------------------------------------------------
bool CAnimationSetEditor::OnWriteFileToDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	// Recompute relative paths for each source now that we know the file name
	// NOTE: This also updates the name of the fileID in the datamodel system
	CDisableUndoScopeGuard guard;
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pContextKeyValues, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return false;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	CDmeFilmClip *pMovie = pDoc ? pDoc->GetCurrentMovie() : NULL;

	bool bOk = ExportFacialAnimation( pFileName, pMovie, m_pController->GetAnimationSetClip(), pAnimSet ); 
	return bOk;
}


//-----------------------------------------------------------------------------
// Main entry point for exporting facial animation
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnExportFacialAnimation( KeyValues *params )
{
	KeyValues *pContextKeyValues = params->MakeCopy();
	m_hFileOpenStateMachine->SaveFile( pContextKeyValues, NULL, "facial_animation", FOSM_SHOW_PERFORCE_DIALOGS );
}


//-----------------------------------------------------------------------------
// Purpose: Process the message to run the specified script. 
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnRunScript( KeyValues *kv )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( kv, "animset" );

	const char *pFilename = kv->GetString( "fullpath", NULL );
	GetController()->RunScript( pFilename, pAnimSet );

	bool bSelectAnimSet = kv->GetBool( "selectAnimationSet" );
	if ( bSelectAnimSet )
	{
		m_pController->OnControlsAddedOrRemoved();
		m_pController->SelectAnimationSet( pAnimSet );		
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_UPDATE_PIVOTS, "CAnimationSetEditor::OnRunScript" );
}


void CAnimationSetEditor::OnDetachRig( KeyValues *pParams )
{
	CDmeFilmClip *pShot = m_pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CDmeRig *pRig = GetElementKeyValue< CDmeRig >( pParams, "rig" );
	if ( pRig )
	{	
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Detach Animation Rig" );
		CSFMRigUtils::DetachRig( pRig, pShot );
		
		CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
		if ( pAnimSet )
		{
			m_pController->OnControlsAddedOrRemoved();
			m_pController->SelectAnimationSet( pAnimSet );
		}
	}
}

void CAnimationSetEditor::OnDetachAllRigs( KeyValues *pParams )
{
	CDmeFilmClip *pShot = m_pController->GetAnimationSetClip();
	if ( pShot == NULL )
		return;
	
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );

	if ( pAnimSet )
	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Detach all rigs" );
		CSFMRigUtils::DetachAllRigs( pAnimSet );
		RebuildControlGroupsForAnimationSet( pAnimSet );
		
		m_pController->OnControlsAddedOrRemoved();
		m_pController->SelectAnimationSet( pAnimSet);
	}
}


void CAnimationSetEditor::OnLoadRigScript( KeyValues *pParams )
{
	// Compute starting directory
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
	{
		return;
	}

	char pStartingDir[ MAX_PATH ];
	char pModelName[ MAX_PATH ];
	studiohdr_t *pStudioHdr = pGameModel->GetStudioHdr();
	Q_StripExtension( pStudioHdr->name, pModelName, sizeof(pModelName) );

	char pRelativePath[ MAX_PATH ];
	Q_snprintf( pRelativePath, sizeof(pRelativePath), "models/%s/scripts/sfm", pModelName );
	GetModContentSubdirectory( pRelativePath, pStartingDir, sizeof(pStartingDir) );
	if ( !g_pFullFileSystem->IsDirectory( pStartingDir ) )
	{
		Q_snprintf( pRelativePath, sizeof(pRelativePath), "models/%s", pModelName );
		GetModContentSubdirectory( pRelativePath, pStartingDir, sizeof(pStartingDir) );
		if ( !g_pFullFileSystem->IsDirectory( pStartingDir ) )
		{
			GetModContentSubdirectory( "models", pStartingDir, sizeof(pStartingDir) );
		}
	}

	KeyValues *pContextKeyValues = pParams->MakeCopy();
	FileOpenDialog *pDialog = new FileOpenDialog( this, "Select Python Script Name", true, pContextKeyValues );
	pDialog->SetStartDirectoryContext( "animation_set_load_python_script", pStartingDir );
	pDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pDialog->AddFilter( "*.py", "python file (*.py)", true );
	pDialog->AddActionSignalTarget( this );
	pDialog->DoModal();
}


void CAnimationSetEditor::OnControlSelectionChanged()
{
	// Make sure the modification layer is finished when the selection changes.
	if ( g_pChannelRecordingMgr )
	{
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->FinishModificationLayer();
	}
}


void NamedMenuItem( const char *menuItem, const char *name, char *buffer, int bufferSize )
{
	if ( ( buffer == NULL ) || ( bufferSize <= 0 ) )
		return;

	buffer[ 0 ] = NULL;	

	if ( ( menuItem == NULL ) || ( name == NULL ) )
		return;

	wchar_t *label = g_pVGuiLocalize->Find( menuItem );
	if ( label )
	{
		char itemText[ 128 ];
		g_pVGuiLocalize->ConvertUnicodeToANSI( label, itemText, sizeof( itemText ) );
		V_snprintf( buffer, bufferSize, "%s %s", itemText, name );
	}
	else
	{
		V_snprintf( buffer, bufferSize, "%s %s", menuItem, name );
	}
}


void AddControlGroupFlagsMenu( Menu *pMenu, CDmeControlGroup *pControlGroup, vgui::Panel *pParent )
{
	int nVisibleId = pMenu->AddCheckableMenuItem( "#GroupVisible", new KeyValues( "ToggleGroupVisible", "controlGroup", pControlGroup->GetHandle() ), pParent );
	pMenu->SetMenuItemChecked( nVisibleId, pControlGroup->Visible() );
	
	int nSelectableId = pMenu->AddCheckableMenuItem( "#GroupSelectable", new KeyValues( "ToggleGroupSelectable", "controlGroup", pControlGroup->GetHandle() ), pParent );
	pMenu->SetMenuItemChecked( nSelectableId, pControlGroup->Selectable() );
	
	CDmeControlGroup *pParentGroup = pControlGroup->FindParent();
	if ( pParentGroup )
	{
		pMenu->SetItemEnabled( nVisibleId, pParentGroup->IsVisible() );
		pMenu->SetItemEnabled( nSelectableId, pParentGroup->IsSelectable() );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Open the context menu responding to a right click within the
// animation set tree view area.
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OpenTreeViewContextMenu( KeyValues *pItemData )
{
	CDmeFilmClip *pAnimationSetClip = m_pController->GetAnimationSetClip();
	if ( !pAnimationSetClip )
		return;

	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	CDmElement *pElement = NULL;
	CDmeAnimationSet *pParentAnimSet = NULL;

	if ( pItemData )
	{		
		pElement = GetElementKeyValue< CDmElement >( pItemData, "handle" );
		pParentAnimSet = GetElementKeyValue< CDmeAnimationSet >( pItemData, "animset" );
	}

	if ( !pElement )
	{
		m_hContextMenu->AddMenuItem( "#BxCreateAnimationSetAndCamera",		new KeyValues( "CreateAnimationSetAndCamera" ),		this );
		m_hContextMenu->AddMenuItem( "#BxCreateAnimationSetAndLight",		new KeyValues( "CreateAnimationSetAndLight" ),		this );
		m_hContextMenu->AddMenuItem( "#BxCreateAnimationSetAndModel",		new KeyValues( "CreateAnimationSetAndModel" ),		this );
		m_hContextMenu->AddMenuItem( "#BxCreateAnimationSetAndParticle",	new KeyValues( "CreateAnimationSetAndParticle" ),	this );
		m_hContextMenu->AddMenuItem( "#BxCreateAnimationSetForElement",		new KeyValues( "CreateAnimationSetForElement" ),	this );

		int itemID = m_hContextMenu->AddMenuItem( "#PasteAnimationSet", new KeyValues( "PasteAnimationSet" ), this );

		bool bEnable = false;
		CUtlVector< KeyValues * > clipboard;
		g_pDataModel->GetClipboardData( clipboard );
		int nItems = clipboard.Count();
		for ( int i = 0; i < nItems; ++i )
		{
			KeyValues *pData = clipboard[ i ];
			if ( !pData )
				continue;

			CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pData, "animset" );
			CDmeDag *pTarget = GetElementKeyValue< CDmeDag >( pData, "target" );
			CDmeChannelsClip *pChannelsClip = GetElementKeyValue< CDmeChannelsClip >( pData, "channelsclip" );

			if ( pAnimSet && pTarget && pChannelsClip )
			{
				bEnable = true;
				break;
			}
		}

		m_hContextMenu->SetItemEnabled( itemID, bEnable );

		// Add the show hidden groups toggle
		m_hContextMenu->AddSeparator();
		itemID = m_hContextMenu->AddCheckableMenuItem( "#ShowHiddenGroups", new KeyValues( "ToggleShowHiddenGroups" ), this );
		m_hContextMenu->SetMenuItemChecked( itemID, m_pController->IsShowingHiddenControls() );
	}

	// Add the group visibility / selection state items
	CDmeControlGroup *pControlGroup = CastElement< CDmeControlGroup >( pElement );
	if ( pControlGroup )
	{
		AddControlGroupFlagsMenu( m_hContextMenu, pControlGroup, this );
		m_hContextMenu->AddSeparator();
	}


	if ( CDmeAnimationSet *pAnimSet = CastElement< CDmeAnimationSet >( pElement ) )
	{
		m_hContextMenu->AddSeparator();

		int nAnimSet = (int)pAnimSet->GetHandle();

		m_hContextMenu->AddMenuItem( "#RenameAnimationSet",			new KeyValues( "RenameAnimationSet", "animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#CopyAnimationSet",			new KeyValues( "CopyAnimationSet" ), this );
		m_hContextMenu->AddMenuItem( "#DeleteAnimationSet",			new KeyValues( "DeleteAnimationSet" ), this );

		m_hContextMenu->AddSeparator();

		CDmeControlGroup *pRootGroup = pAnimSet->GetRootControlGroup();

		if ( pRootGroup )
		{
			AddControlGroupFlagsMenu( m_hContextMenu, pRootGroup, this );
			m_hContextMenu->AddSeparator();
		}

		Menu *pPropertiesMenu = new Menu( this, "Properties" );
		m_hContextMenu->AddCascadingMenuItem( "#AnimSetProperties", this, pPropertiesMenu );
		
		pPropertiesMenu->AddMenuItem( "#BxShowAnimSetInProperties", CreateElementKeyValues( "ShowInProperties", "element", pAnimSet ), g_pMovieMaker );
		if ( CDmeDag *pTargetDag = GetAnimSetTargetDag( pAnimSet ) )
		{
			const char *pMenuItemText = "#BxShowDagInProperties";
			if ( pTargetDag->IsA< CDmeCamera >() )
			{
				pMenuItemText = "#BxShowCameraInProperties";
			}
			else if ( pTargetDag->IsA< CDmeLight >() )
			{
				pMenuItemText = "#BxShowLightInProperties";
			}
			else if ( pTargetDag->IsA< CDmeGameModel >() )
			{
				pMenuItemText = "#BxShowModelInProperties";
			}
			else if ( pTargetDag->IsA< CDmeGameParticleSystem >() )
			{
				pMenuItemText = "#BxShowParticleSystemInProperties";
			}
			pPropertiesMenu->AddMenuItem( pMenuItemText, CreateElementKeyValues( "ShowInProperties", "element", pTargetDag ), g_pMovieMaker );
		}

		if ( CDmeChannelsClip *pChannelsClip = FindChannelsClip( pAnimSet ) )
		{
			pPropertiesMenu->AddMenuItem( "#BxShowChannelsClipInProperties", CreateElementKeyValues( "ShowInProperties", "element", pChannelsClip ), g_pMovieMaker );
		}

		m_hContextMenu->AddMenuItem( "#ExportFacialAnimation",		new KeyValues( "ExportFacialAnimation",		"animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#ExportAnimation",			new KeyValues( "ExportAnimation",			"animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#ImportAnimation",			new KeyValues( "ImportAnimation",			"animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#ImportSequence",				new KeyValues( "OnImportSequence",			"animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#ReattachToModel",			new KeyValues( "ReattachToModel",			"animset", nAnimSet ), this );
		m_hContextMenu->AddMenuItem( "#RebuildControlGroups",		new KeyValues( "RebuildControlGroups",		"animset", nAnimSet ), this );

		{
			Menu *pRigSubMenu = new Menu( this, "Rig" );
			pRigSubMenu->AddMenuItem( "#SFM_LoadRigScript", new KeyValues( "LoadRigScript", "animset", nAnimSet ), this );

			// Create a sub menu with a list of all of the rigs that may be detached
			Menu *pRigDetachMenu = new Menu( this, "DetachRig" );
			if ( pRigDetachMenu )
			{
				CUtlVector< CDmeRig* > rigList;
				CollectRigsOnAnimationSet( pAnimSet, rigList );

				int nRigs = rigList.Count();
				for ( int i = 0; i < nRigs; ++i )
				{
					CDmeRig *pRig = rigList[ i ];
					KeyValues *pKV = new KeyValues( "OnDetachRig", "rig", (int)pRig->GetHandle() );
					SetElementKeyValue( pKV, "animset", pAnimSet );
					pRigDetachMenu->AddMenuItem( pRig->GetName(), pKV, this );
				}

				bool bHasRigComponents = false;
				if ( nRigs > 0 )
				{
					pRigDetachMenu->AddSeparator();
					bHasRigComponents = true;
				}
				else
				{
					bHasRigComponents = CSFMRigUtils::HasRigComponents( pAnimSet );				
				}

				if ( bHasRigComponents )
				{
					KeyValues *pKV = new KeyValues( "OnDetachAllRigs" );
					SetElementKeyValue( pKV, "animset", pAnimSet );
					pRigDetachMenu->AddMenuItem( "#DetachAll", pKV, this );
				}

				int detachId = pRigSubMenu->AddCascadingMenuItem( "#SFM_DetachRig", this, pRigDetachMenu );
				pRigSubMenu->SetItemEnabled( detachId, bHasRigComponents );
			}

			// Add the list of scripts that are available to be run on the animation set
			pRigSubMenu->AddSeparator();

			CUtlVector< CUtlString > scriptList;
			GetController()->GetAnimationSetScriptList( scriptList );

			int nScripts = scriptList.Count();
			for ( int iScript = 0; iScript < nScripts; ++iScript )
			{
				CUtlString &scriptPath= scriptList[iScript];
				char scriptName[ MAX_PATH ];
				V_FileBase( scriptPath, scriptName, sizeof(scriptName) );

				KeyValues *pKV = new KeyValues( "OnRunScript", "fullpath", scriptPath );
				pKV->SetBool( "selectAnimationSet", true );
				SetElementKeyValue( pKV, "animset", pAnimSet );
				pRigSubMenu->AddMenuItem( scriptName, pKV, this );
			}

			m_hContextMenu->AddCascadingMenuItem( "#SFM_RigTools_Menu", this, pRigSubMenu );
		}

		if ( CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" ) )
		{
			if ( pGameModel->FindAttachment( "muzzle_flash" ) > 0 )
			{
				KeyValues *pKV = new KeyValues( "AddFireWeaponEffects" );
				SetElementKeyValue( pKV, "gameModel", pGameModel );
				m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffects", pKV, this );
			}
			else if ( pGameModel->FindAttachment( "muzzle_flash_l" ) > 0 )
			{
				KeyValues *pLeftKV  = new KeyValues( "AddFireWeaponEffects", "left", true );
				SetElementKeyValue( pLeftKV,  "gameModel", pGameModel );
				m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffectsLeft", pLeftKV, this );

				KeyValues *pRightKV = new KeyValues( "AddFireWeaponEffects", "left", false );
				SetElementKeyValue( pRightKV, "gameModel", pGameModel );
				m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffectsRight", pRightKV, this );
			}

			if ( pGameModel->ShouldEvaluateProceduralBones() )
			{
				m_hContextMenu->AddMenuItem( "#BakeProceduralBones", new KeyValues( "BakeProceduralBones", "animset", nAnimSet ), this );
			}
			else
			{
				m_hContextMenu->AddMenuItem( "#EnableProceduralBones", new KeyValues( "EnableProceduralBones", "animset", nAnimSet ), this );
			}
		}

		CDmeProjectedLight *pLight = pAnimSet->GetValueElement< CDmeProjectedLight >( "light" );
		if ( pLight )
		{
			KeyValues *pKV = new KeyValues( "ViewThroughLight" );
			SetElementKeyValue( pKV, "light", pLight );
			m_hContextMenu->AddMenuItem( "#ViewThroughLight", pKV, this );
		}

	}
	else if ( pParentAnimSet )
	{
		KeyValues *pExportParams = new KeyValues( "ExportAnimation", "animset", (int)pParentAnimSet->GetHandle() );
		pExportParams->SetInt( "visibleOnly", 1 );
		m_hContextMenu->AddMenuItem( "#ExportAnimation", pExportParams, this );
		KeyValues *pImportParams = new KeyValues( "ImportAnimation", "animset", (int)pParentAnimSet->GetHandle() );
		pImportParams->SetInt( "visibleOnly", 1 );
		m_hContextMenu->AddMenuItem( "#ImportAnimation", pImportParams, this );
		m_hContextMenu->AddMenuItem( "#ImportSequence",	 new KeyValues( "OnImportSequence", "animset", ( int )pParentAnimSet->GetHandle() ), this );
	}


	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pElement );
	CDmeTransform *pTransform = NULL;
	if ( pTransformControl )
	{
		pTransform = pTransformControl->GetTransform();
	}

	if ( pTransform )
	{
		m_hContextMenu->AddSeparator();
		m_hContextMenu->AddMenuItem( "#SetWorkCameraLock", new KeyValues( "SetWorkCameraParent", "dag", ( int )( pTransform->GetDag()->GetHandle() ) ), this );
		m_hContextMenu->AddMenuItem( "#ClearWorkCameraLock", new KeyValues( "SetWorkCameraParent", "dag", NULL ), this );
		m_hContextMenu->AddMenuItem( "#ResetPivot",	new KeyValues( "ResetTransformPivot", "viewCenter", false ), this );
		m_hContextMenu->AddMenuItem( "#CenterPivot", new KeyValues( "ResetTransformPivot", "viewCenter", true ), this );

		// Create the Generate Samples sub-menu and the dag utilities script menu if the selected item is a control group that is associated with a dag
		CDmeDag *pDag = pTransform->GetDag();
		if ( pDag )
		{			
			char menuText[ 128 ];
			const char *pTransformName = pElement->GetName();

			// Construct the generate samples menu
			Menu *pGenerateSamplesMenu = new Menu( this, "GenerateSamplesMenu" );

			NamedMenuItem( "#AttachTransform", pTransformName, menuText, sizeof( menuText ) );
			int attachId = pGenerateSamplesMenu->AddMenuItem( menuText, new KeyValues( "AttachToTransform", "targetDag", pDag->GetHandle() ), this );

			NamedMenuItem( "#MoveToTransform", pTransformName, menuText, sizeof( menuText ) );
			int moveId = pGenerateSamplesMenu->AddMenuItem( menuText, new KeyValues( "MoveToTransform", "targetDag", pDag->GetHandle() ), this );

			NamedMenuItem( "#LockToTransform", pTransformName, menuText, sizeof( menuText ) );
			int lockId = pGenerateSamplesMenu->AddMenuItem( menuText, new KeyValues( "LockToTransform", "targetDag", pDag->GetHandle() ), this );


			if ( !GetController()->AreMultipleTransformsSelected() )
			{
				pGenerateSamplesMenu->SetItemEnabled( attachId, false );
				pGenerateSamplesMenu->SetItemEnabled( moveId, false );
				pGenerateSamplesMenu->SetItemEnabled( lockId, false );
			}

			pGenerateSamplesMenu->AddMenuItem( "#AttachToView", new KeyValues( "AttachToView" ), this );
			m_hContextMenu->AddCascadingMenuItem( "#GenerateSamples", this, pGenerateSamplesMenu );


			// Create the menu listing the available dag script utilities for the current number of selected dag nodes
			CUtlVector< CUtlString > dagScriptList;
			GetController()->GetDagScriptList( dagScriptList );			
			int nScripts = dagScriptList.Count();
			if ( nScripts > 0 )
			{			
				Menu *pDagUtilitiesMenu = new Menu( this, "DagUtilitiesMenu" );

				for ( int iScript = 0; iScript < nScripts; ++iScript )
				{
					CUtlString &scriptPath = dagScriptList[ iScript ];
					char scriptName[ MAX_PATH ];
					V_FileBase( scriptPath, scriptName, sizeof(scriptName) );

					KeyValues *pKV = new KeyValues( "OnRunScript", "fullpath", scriptPath );
					SetElementKeyValue( pKV, "animset", pParentAnimSet );
					SetElementKeyValue( pKV, "dagNode", pDag );
					pDagUtilitiesMenu->AddMenuItem( scriptName, pKV, this );
				}	

				m_hContextMenu->AddCascadingMenuItem( "#DagUtilities", this, pDagUtilitiesMenu );
			}
		}
	}


	if ( pElement != NULL )
	{		
		// Determine if any of the selected dag nodes have constraints attached
		bool bConstraints = false;
		CUtlVector< CDmeDag* > selectedDagList;
		GetController()->GetSelectedDagNodes( selectedDagList );

		int nNumSelectedDags = selectedDagList.Count();
		for ( int iDag = 0; iDag < nNumSelectedDags; ++iDag )
		{
			CDmeDag *pDag = selectedDagList[ iDag ];
			if ( CDmAnimUtils::DagHasConstraints( pDag ) )
			{
				bConstraints = true;
				break;
			}
		}

		// Create the constraints menu if any of the selected dags had constraints on them
		if ( bConstraints )
		{
			Menu *pConstraintsMenu = new Menu( this, "ConstraintsMenu" );
			pConstraintsMenu->AddMenuItem( "#RemoveConstraints", new KeyValues( "RemoveConstraints" ), this );
			pConstraintsMenu->AddMenuItem( "#BakeConstraints", new KeyValues( "BakeConstraints" ), this );
			m_hContextMenu->AddCascadingMenuItem( "#Constraints", this, pConstraintsMenu );
		}
	}

	Menu::PlaceContextMenu( this, m_hContextMenu.Get() );
}

void CAnimationSetEditor::SetAnimationSetName( CDmeAnimationSet *pAnimSet, const char *pNewName )
{
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Rename AnimationSet" );

	pAnimSet->SetName( pNewName );

	// this probably isn't strictly necessary anymore, but there may be some code that relies on the channelsclip and animationset being named the same
	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pAnimSet );
	Assert( pChannelsClip );
	if ( pChannelsClip )
	{
		pChannelsClip->SetName( pNewName );
	}

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnSetAnimationSetName( KeyValues *pParams )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pParams, "animset" );
	const char *pText = pParams->GetString( "text" );

	SetAnimationSetName( pAnimSet, pText );
}

void CAnimationSetEditor::OnInputCompleted( KeyValues *params )
{
	if ( KeyValues *pRenameAnimationSetKeyValues = params->FindKey( "RenameAnimationSet" ) )
	{
		CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pRenameAnimationSetKeyValues, "animset" );
		const char *pText = params->GetString( "text" );
	
		SetAnimationSetName( pAnimSet, pText );
		return;
	}

	OnNewAnimationSetPSSelected( params );
}

void CAnimationSetEditor::OnRenameAnimationSet( KeyValues *params )
{
	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( params, "animset" );
	Assert( pAnimSet );
	if ( !pAnimSet )
		return;

	vgui::InputDialog *pRenameDialog = new vgui::InputDialog( this, "Rename AnimationSet", "AnimationSet Name:", pAnimSet->GetName() );
	pRenameDialog->DoModal( params->MakeCopy() );
}

void CAnimationSetEditor::OnDeleteAnimationSet()
{
	CDmeFilmClip *pAnimationSetClip = m_pController->GetAnimationSetClip();
	if ( !pAnimationSetClip )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Delete AnimationSet" );

	CDmaElementArray< CDmeAnimationSet > &animsets = pAnimationSetClip->GetAnimationSets();
	for ( int i = animsets.Count() - 1; i >= 0; --i )
	{
		CDmeAnimationSet *pAnimSet = animsets[ i ];
		if ( !pAnimSet )
			continue;

		if ( m_pController->GetSelectionState( pAnimSet ) != SEL_ALL )
			continue;

		CDmeCamera *pCamera = CastElement< CDmeCamera >( GetAnimSetTargetDag( pAnimSet ) );
		if ( pCamera && pCamera == pAnimationSetClip->GetCamera() )
		{
			vgui::MessageBox *pMsgBox = new vgui::MessageBox( "Invalid Operation", "Can't delete the animationset for the current camera!", this );
			pMsgBox->DoModal();
			guard.Abort();
			return;
		}

		DeleteAnimationSet( pAnimSet );
		animsets.Remove( i );
	}

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::DeleteAnimationSet( CDmeAnimationSet *pAnimSet )
{
	CDmeDag *pTarget = GetAnimSetTargetDag( pAnimSet );

	CUtlVector< CDmeRig* > rigList;
	CollectRigsOnAnimationSet( pAnimSet, rigList );
	int nRigs = rigList.Count();
	for ( int j = 0; j < nRigs; ++j  )
	{
		CDmeRig *pRig = rigList[ j ];
		if ( !pRig )
			continue;

		pRig->RemoveAnimationSet( pAnimSet );
	}

	Assert( pTarget );
	if ( pTarget )
	{
		if ( CDmeDag *pParent = FindReferringElement< CDmeDag >( pTarget, "children", true, TD_DEEP ) )
		{
			if ( pParent->GetChildCount() == 1 && !V_strcmp( pParent->GetName(), pAnimSet->GetName() ) )
			{
				pTarget = pParent; // remove auto-created parent dag (and children) instead of just the animset dag
			}
		}

		RemoveDagFromParents( pTarget );
	}

	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pAnimSet );
	Assert( pChannelsClip );
	if ( pChannelsClip )
	{
		if ( CDmeTrack *pTrack = FindReferringElement< CDmeTrack >( pChannelsClip, "children" ) )
		{
			pTrack->RemoveClip( pChannelsClip );
		}

		// Remove any references to the animation set from channels in the channels clip before doing the destroy, otherwise 
		// we will get back to the animation set and destroy elements that should not be destroyed, such as the presets. The
		// animation set attribute used to be added to channels created by the scripting system. That has been removed but
		// sessions may still have channels with the rogue animation set attribute.
		int nChannels = pChannelsClip->m_Channels.Count();
		for ( int iChannel = 0; iChannel < nChannels; ++iChannel )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ iChannel ];
			if ( pChannel )
			{
				pChannel->RemoveAttribute( "animationset" );
			}
		}
	}	

	// need to delete the target dag to make sure that any constraints reading from the dag don't keep it alive
	DestroyElement( pTarget, TD_DEEP );

	// this deletes the target dags and the controls, so that the animseteditor knows to remove the selection items for them
	DestroyElement( pChannelsClip, TD_ALL );

	for ( int j = 0; j < nRigs; ++j  )
	{
		CDmeRig *pRig = rigList[ j ];
		if ( !pRig )
			continue;

		if ( !pRig->HasAnyAnimationSets() )
		{
			RemoveDagFromParents( pRig );
			DestroyElement( pRig, TD_DEEP );
		}
	}
}

void CAnimationSetEditor::OnCopyAnimationSet()
{
	CDmeFilmClip *pAnimationSetClip = m_pController->GetAnimationSetClip();
	if ( !pAnimationSetClip )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pSession = pDoc->GetCurrentMovie();
	DmeTime_t tSession = pSession->ToChildMediaTime( pDoc->GetTime(), false );
	DmeTime_t tShot = pAnimationSetClip->ToChildMediaTime( tSession, false );

	CUtlVector< KeyValues* > clipboard( 0, 16 );

	CAnimSetGroupAnimSetTraversal traversal( pAnimationSetClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		if ( m_pController->GetSelectionState( pAnimSet ) != SEL_ALL )
			continue;

		if ( KeyValues *pData = CreateCopyAnimationSetData( pAnimSet ) )
		{
			pData->SetInt( "headInShotTime", tShot.GetTenthsOfMS() );
			clipboard.AddToTail( pData );
		}
	}

	g_pDataModel->SetClipboardData( clipboard );
}


KeyValues *CAnimationSetEditor::CreateCopyAnimationSetData( CDmeAnimationSet *pAnimSet )
{
	CDmeDag *pTarget = GetAnimSetTargetDag( pAnimSet );
	Assert( pTarget );
	if ( !pTarget )
		return NULL;

	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pAnimSet );
	Assert( pChannelsClip );
	if ( !pChannelsClip )
		return NULL;

	CDmeChannelsClip *pTimeChannelsClip = NULL;
	if ( CDmeChannel *pChannel = FindChannelTargetingAttribute( pTarget->GetAttribute( "simulationTime" ) ) )
	{
		pTimeChannelsClip = FindAncestorReferencingElement< CDmeChannelsClip >( pChannel );
	}

	matrix3x4_t matParentToWorld;
	pTarget->GetParentWorldMatrix( matParentToWorld );

	CUtlVector< CDmElement* > origElements( 0, 8 );
	CUtlVector< CDmElement* > copyElements( 0, 8 );

	origElements.AddToTail( pAnimSet );
	origElements.AddToTail( pTarget );
	origElements.AddToTail( pChannelsClip );
	origElements.AddToTail( pTimeChannelsClip );

	CUtlVector< CDmeRig* > rigList;
	CollectRigsOnAnimationSet( pAnimSet, rigList );

	int nRigs = rigList.Count();
	int nRigIndex = origElements.Count();
	for ( int iRig = 0; iRig < nRigs; ++iRig )
	{
		origElements.AddToTail( rigList[ iRig ] );
	}

	CopyElements( origElements, copyElements );

	KeyValues *pData = new KeyValues( "Clipboard" );
	SetElementKeyValue( pData, "animset", copyElements[ 0 ] );
	SetElementKeyValue( pData, "target", copyElements[ 1 ] );
	SetElementKeyValue( pData, "channelsclip", copyElements[ 2 ] );
	SetElementKeyValue( pData, "timechannelsclip", copyElements[ 3 ] );

	KeyValues *pRigList = new KeyValues( "RigList" );
	for ( int iRig = 0; iRig < rigList.Count(); ++iRig )
	{
		CDmeRig *pRig = CastElement< CDmeRig >( copyElements[ nRigIndex + iRig ] );
		Assert( pRig );
		if ( pRig == NULL )
			continue;

		matrix3x4_t mRigParentToWorld;
		SetIdentityMatrix( mRigParentToWorld );
		CDmeRig *pOriginalRig = rigList[ iRig ];
		if ( pOriginalRig )
		{
			pOriginalRig->GetParentWorldMatrix( mRigParentToWorld );
		}

		KeyValues *pRigData = new KeyValues( pRig->GetName() );
		SetElementKeyValue( pRigData, "element", pRig );
		SetMatrixKeyValue( pRigData, "matParentToWorld", VMatrix( mRigParentToWorld ) );
		pRigList->AddSubKey( pRigData );
	}
	pData->AddSubKey( pRigList );
	

	SetMatrixKeyValue( pData, "matParentToWorld", VMatrix( matParentToWorld ) );

	return pData;
}

void EnsureClipExtendsThroughoutParent( CDmeClip *pChildClip, CDmeClip *pParentClip, DmeTime_t extends )
{
	DmeTime_t tChildStart = pParentClip->FromChildMediaTime( pChildClip->GetStartTime(), false );
	DmeTime_t tParentStart = pParentClip->GetStartTime() - extends;
	if ( tParentStart < tChildStart )
	{
		DmeTime_t tStart = pParentClip->ToChildMediaTime( tParentStart, false );
		DmeTime_t tOffset = pChildClip->ToChildMediaTime( tStart, false ) - pChildClip->GetStartInChildMediaTime();
		pChildClip->SetStartTime( tStart );
		pChildClip->SetTimeOffset( pChildClip->GetTimeOffset() + tOffset );
	}

	DmeTime_t tChildEnd = pParentClip->FromChildMediaTime( pChildClip->GetEndTime(), false );
	DmeTime_t tParentEnd = pParentClip->GetEndTime() + extends;
	DmeTime_t tEnd = MAX( tChildEnd, tParentEnd );
	tEnd = pParentClip->ToChildMediaTime( tEnd, false );
	pChildClip->SetDuration( tEnd - pChildClip->GetStartTime() );
}

void PasteAnimationSet( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet, CDmeDag *pTarget, CDmeChannelsClip *pChannelsClip, CDmeChannelsClip *pTimeChannelsClip, const matrix3x4_t &matParentToWorld, CUtlVector< CDmeRig * > &rigList, CUtlVector< VMatrix > &rigParentWorldMats )
{
	CDmaElementArray< CDmeAnimationSet > &animsets = pFilmClip->GetAnimationSets();
	MakeElementNameUnique( pAnimSet, animsets.Get() );
	animsets.AddToTail( pAnimSet );

	CDmeDag *pScene = pFilmClip->GetScene();
	CDmeDag *pParent = CreateElement< CDmeDag >( pAnimSet->GetName(), pScene->GetFileId() );
	pScene->AddChild( pParent );
	pParent->SetAbsTransform( matParentToWorld );

	pParent->AddChild( pTarget );

	CDmeTrack *pTrack = GetAnimationSetTrack( pFilmClip, true );
	pChannelsClip->SetName( pAnimSet->GetName() );
	EnsureClipExtendsThroughoutParent( pChannelsClip, pFilmClip, DmeTime_t( 5.0f ) );
	pTrack->AddClip( pChannelsClip );

	if ( pTimeChannelsClip )
	{
		pTimeChannelsClip->SetName( CFmtStr( "%s (time)", pAnimSet->GetName() ) );
		EnsureClipExtendsThroughoutParent( pTimeChannelsClip, pFilmClip, DmeTime_t( 5.0f ) );
		pTrack->AddClip( pTimeChannelsClip );
	}

	int nRigs = rigList.Count();
	for ( int iRig = 0; iRig < nRigs; ++iRig )
	{
		CDmeRig *pRig = rigList[ iRig ];
		if ( pRig == NULL )
			continue;
		
		MakeElementNameUnique( pRig, pScene->GetChildren() );
		pScene->AddChild( pRig );
		if ( iRig < rigParentWorldMats.Count() )
		{
			matrix3x4_t parentToWorld;
			rigParentWorldMats[ iRig ].Set3x4( parentToWorld );
			
			matrix3x4_t localMatrix;
			pRig->GetLocalMatrix( localMatrix );

			matrix3x4_t matAbsTransform;
			ConcatTransforms( parentToWorld, localMatrix, matAbsTransform );

			pRig->SetAbsTransform( matAbsTransform );
		}
	}
}

void CAnimationSetEditor::OnPasteAnimationSet()
{
	CDmeFilmClip *pAnimationSetClip = m_pController->GetAnimationSetClip();
	if ( !pAnimationSetClip )
		return;

	bool bSuccess = false;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Paste AnimationSet" );

	pAnimationSetClip->GetScene( true ); // create it if it doesn't exist

	CUtlVector< KeyValues * > clipboard;
	g_pDataModel->GetClipboardData( clipboard );
	int nItems = clipboard.Count();
	for ( int i = 0; i < nItems; ++i )
	{
		KeyValues *pData = clipboard[ i ];
		if ( !pData )
			continue;

		CUtlVector< CDmElement* > origElements( 0, 8 );
		origElements.AddToTail( GetElementKeyValue< CDmeAnimationSet >( pData, "animset" ) );
		origElements.AddToTail( GetElementKeyValue< CDmeDag			 >( pData, "target" ) );
		origElements.AddToTail( GetElementKeyValue< CDmeChannelsClip >( pData, "channelsclip" ) );
		origElements.AddToTail( GetElementKeyValue< CDmeChannelsClip >( pData, "timechannelsclip" ) );

		// Parse the rig list sub-key
		int nRigCount = 0;
		int nRigIndex = origElements.Count();
		KeyValues *pRigList = pData->FindKey( "RigList" );
		CUtlVector< VMatrix > rigParentToWorldMats( 0, 4 );

		if ( pRigList )
		{ 
			KeyValues *pRigData = pRigList->GetFirstSubKey();
			while ( pRigData )
			{
				CDmeRig *pRig = GetElementKeyValue< CDmeRig >( pRigData, "element" );
				if ( pRig )
				{
					origElements.AddToTail( pRig );
							
					VMatrix rigParentToWorld;
					GetMatrixKeyValue( pRigData, "matParentToWorld", rigParentToWorld );
					rigParentToWorldMats.AddToTail( rigParentToWorld );

					++nRigCount; 
				}
				pRigData = pRigData->GetNextKey();
			}
		}

		Assert( origElements[ 0 ] && origElements[ 1 ] && origElements[ 2 ] );
		if ( !origElements[ 0 ] || !origElements[ 1 ] || !origElements[ 2 ] )
			continue;

		CUtlVector< CDmElement* > copyElements( 0, 8 );
		CopyElements( origElements, copyElements );

		CDmeAnimationSet *pAnimSet		= CastElement< CDmeAnimationSet >( copyElements[ 0 ] );
		CDmeDag *pTarget				= CastElement< CDmeDag			>( copyElements[ 1 ] );
		CDmeChannelsClip *pChannelsClip	= CastElement< CDmeChannelsClip >( copyElements[ 2 ] );
		CDmeChannelsClip *pTimeChannelsClip	= CastElement< CDmeChannelsClip >( copyElements[ 3 ] );

		CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
		DmeTime_t tHeadInOldShotTime( pData->GetInt( "headInShotTime", DMETIME_INVALID.GetTenthsOfMS() ) );
		if ( pDoc && ( tHeadInOldShotTime != DMETIME_INVALID ) )
		{
			CDmeFilmClip *pSession = pDoc->GetCurrentMovie();
			DmeTime_t tSession = pSession->ToChildMediaTime( pDoc->GetTime(), false );
			DmeTime_t tHeadInNewShotTime = pAnimationSetClip->ToChildMediaTime( tSession, false );

			pChannelsClip->SetStartTime( pChannelsClip->GetStartTime() + tHeadInNewShotTime - tHeadInOldShotTime );
		}

		// Build the list of rigs 
		CUtlVector< CDmeRig * >	rigList( 0, nRigCount );
		if ( nRigCount > 0 )
		{
			for ( int iRig = 0; iRig < nRigCount; ++iRig )
			{
				CDmeRig *pRig = CastElement< CDmeRig >( copyElements[ nRigIndex + iRig ] );
				Assert( pRig );
				if ( pRig == NULL )
					continue;

				rigList.AddToTail( pRig );
			}
		}

		Assert( rigList.Count() == rigParentToWorldMats.Count() );

		VMatrix matParentToWorld;
		GetMatrixKeyValue( pData, "matParentToWorld", matParentToWorld );

		PasteAnimationSet( pAnimationSetClip, pAnimSet, pTarget, pChannelsClip, pTimeChannelsClip, matParentToWorld.As3x4(), rigList, rigParentToWorldMats );
		bSuccess = true;
	}

	if ( !bSuccess )
	{
		guard.Abort();
	}
}


//-----------------------------------------------------------------------------
// Toggle the display of hidden control groups
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleShowHiddenGroups()
{	
	CNotifyScopeGuard notfiySg( "CAnimationSetEditor::OnToggleShowHiddenGroups", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );

	bool bShowHiddenControls = !m_pController->IsShowingHiddenControls();
	m_pController->SetShowHiddenControls( bShowHiddenControls );
	if ( bShowHiddenControls == false )
	{
		m_pController->DeselectHiddenControls();
	}
	m_hControlGroup->RebuildTree( true );
}


//-----------------------------------------------------------------------------
// Toggle the visibility of the specified control group
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleGroupVisible( KeyValues *pParams )
{	
	CAnimationSetControl *pController = GetController();
	CDmeControlGroup *pGroup = GetElementKeyValue< CDmeControlGroup >( pParams, "controlGroup" );

	if ( pGroup && pController )
	{
		ChangeFlag_t changeType = pGroup->Visible() ? CHANGE_FLAG_CLEAR : CHANGE_FLAG_SET;
		if ( pController->ChangeSelectedControlGroupsVisible( changeType ) )
		{
			m_hControlGroup->RebuildTree( true );	
		}
	}
}


//-----------------------------------------------------------------------------
// Toggle the selectable state of the specified control group
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleGroupSelectable( KeyValues *pParams )
{
	CAnimationSetControl *pController = GetController();
	CDmeControlGroup *pGroup = GetElementKeyValue< CDmeControlGroup >( pParams, "controlGroup" );

	if ( pGroup && pController )
	{		
		ChangeFlag_t changeType = pGroup->Selectable() ? CHANGE_FLAG_CLEAR : CHANGE_FLAG_SET;
		if ( pController->ChangeSelectedControlGroupsSelectable( changeType ) )
		{
			m_hControlGroup->RebuildTree( true );
		}
	}
}


//-----------------------------------------------------------------------------
// Toggle the visible state of all of the currently selected control groups
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleSelectedGroupsVisible()
{	
	CAnimationSetControl *pController = GetController();

	if ( pController )
	{
		if ( pController->ChangeSelectedControlGroupsVisible( CHANGE_FLAG_TOGGLE ) )
		{			
			m_hControlGroup->RebuildTree( true );
		}
	}
}


//-----------------------------------------------------------------------------
// Toggle the selectable state of the currently selected control groups
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnToggleSelectedGroupsSelectable()
{
	CAnimationSetControl *pController = GetController();

	if ( pController )
	{
		if ( pController->ChangeSelectedControlGroupsSelectable( CHANGE_FLAG_TOGGLE ) )
		{
			m_hControlGroup->RebuildTree( true );
		}
	}
}


void PlaceInFrontOfCamera( CDmeDag *pDag, CDmeCamera *pCamera, float flDist )
{
	if ( !pCamera )
		return;

	matrix3x4_t dagMat, camMat;
	pDag->GetParentWorldMatrix( dagMat );
	pCamera->GetAbsTransform( camMat );
	Vector worldPos, localPos;
	VectorTransform( Vector( flDist, 0.0f, 0.0f ), camMat, worldPos );
	VectorITransform( worldPos, dagMat, localPos );
	pDag->GetTransform()->SetPosition( localPos );
}

int GetMaxControlPointRead( CParticleSystemDefinition *pDef )
{
	for ( int i = 63; i >= 0; --i )
	{
		if ( pDef->ReadsControlPoint( i ) )
			return i;
	}
	return -1;
}

int GetParticleSystemControlPointCount( const char *pParticleSystemName )
{
	CParticleSystemDefinition *pDef = g_pParticleSystemMgr->FindParticleSystem( pParticleSystemName );
	if ( !pDef )
		return 0;

	int nMaxControlPoint = GetMaxControlPointRead( pDef );

	int nChildren = pDef->m_Children.Count();
	for ( int ci = 0; ci < nChildren; ++ci )
	{
		CParticleSystemDefinition *pChildDef = g_pParticleSystemMgr->FindParticleSystem( pDef->m_Children[ ci ].m_Name );
		if ( !pChildDef )
			continue;

		int nMaxChildControlPoint = GetMaxControlPointRead( pChildDef );
		if ( nMaxChildControlPoint > nMaxControlPoint )
		{
			nMaxControlPoint = nMaxChildControlPoint;
		}
	}

	return nMaxControlPoint + 1;
}

void CAnimationSetEditor::OnCreateAnimationSetAndCamera()
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSetAndCamera" );

	CDmeDag *pScene = pClip->GetScene( true );

	CDmeDag *pCamerasDag = pScene->FindOrAddChild( "Cameras" );

	CDmeCamera *pCurrentCamera = pClip->GetCamera();
	const char *pSuffix = pCurrentCamera ? StringAfterPrefix( pCurrentCamera->GetName(), "camera" ) : NULL;
	int nIndex = pSuffix ? V_atoi( pSuffix ) + 1 : 1;
	nIndex = GenerateUniqueNameIndex( "camera", pCamerasDag->GetChildren(), nIndex );
	nIndex = GenerateUniqueNameIndex( "camera", pClip->GetAnimationSets().Get(), nIndex );

	CFmtStr newName( "camera%d", nIndex );

	CDmeCamera *pCamera = CreateElement< CDmeCamera >( newName, pClip->GetFileId() );
	pCamerasDag->AddChild( pCamera );

	if ( pCurrentCamera )
	{
		matrix3x4_t absTransform;
		pCurrentCamera->GetAbsTransform( absTransform );
		pCamera->SetAbsTransform( absTransform );
		pCamera->SetFOVx( pCurrentCamera->GetFOVx() );
	}

	CDmeAnimationSet *pAnimSet = CreateAnimationSet( pClip, newName, pCamera );
	if ( !pAnimSet )
	{
		guard.Abort();
		return;
	}

	pClip->GetAnimationSets().AddToTail( pAnimSet );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnCreateAnimationSetAndLight()
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSetAndLight" );

	CDmeDag *pScene = pClip->GetScene( true );

	CDmeDag *pLightsDag = pScene->FindOrAddChild( "Lights" );

	int nIndex = GenerateUniqueNameIndex( "light", pLightsDag->GetChildren(), 1 );
	nIndex = GenerateUniqueNameIndex( "light", pClip->GetAnimationSets().Get(), nIndex );
	CFmtStr newName( "light%d", nIndex );

	CDmeProjectedLight *pLight = CreateElement< CDmeProjectedLight >( newName, pClip->GetFileId() );
	pLightsDag->AddChild( pLight );

	if ( CDmeCamera *pCurrentCamera = pClip->GetCamera() )
	{
		matrix3x4_t absTransform;
		pCurrentCamera->GetAbsTransform( absTransform );
		pLight->SetAbsTransform( absTransform );
		pLight->SetFOV( pCurrentCamera->GetFOVx(), pCurrentCamera->GetFOVx() );
	}

	CDmeAnimationSet *pAnimSet = CreateAnimationSet( pClip, newName, pLight );
	if ( !pAnimSet )
	{
		guard.Abort();
		return;
	}

	pClip->GetAnimationSets().AddToTail( pAnimSet );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnCreateAnimationSetAndModel()
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CMDLPickerFrame *pMDLPickerDialog = new CMDLPickerFrame( g_pMovieMaker, "Select .MDL file" );
	pMDLPickerDialog->AddActionSignalTarget( this );
	pMDLPickerDialog->DoModal();
}

void CAnimationSetEditor::OnNewAnimationSetMDLSelected( KeyValues *pParams )
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	const char *pMDLName = pParams->GetString( "asset", NULL );
	if ( !pMDLName || !pMDLName[ 0 ] )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSetAndModel" );

	char pFixedName[ 512 ];
	Q_strncpy( pFixedName, pMDLName, sizeof( pFixedName ) );
	Q_FixSlashes( pFixedName, '/' );

	const char *pModelName = StringAfterPrefix( pFixedName, "models" );
	pModelName = pModelName ? pModelName + 1 : pFixedName; // +1 for the \ or /

	char animSetNameBase[512];
	Q_FileBase( pModelName, animSetNameBase, sizeof( animSetNameBase ) );

	int nIndex = GenerateUniqueNameIndex( animSetNameBase, pClip->GetAnimationSets().Get(), 1 );
	CFmtStr animSetName( "%s%d", animSetNameBase, nIndex );

	CDmeAnimationSet *pAnimSet = CreateModelAnimationSet( pClip, animSetName, pModelName, NULL, false, true );
	if ( !pAnimSet )
	{
		guard.Abort();
		return;
	}

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnCreateAnimationSetAndParticle()
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CParticleSystemPickerFrame *pPSPickerDialog = new CParticleSystemPickerFrame( g_pMovieMaker, "Select Particle System Definition" );
 	pPSPickerDialog->AddActionSignalTarget( this );
	pPSPickerDialog->DoModal();
}

void CAnimationSetEditor::OnNewAnimationSetPSSelected( KeyValues *pParams )
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSetAndParticleSystem" );

	const char *pParticleSystemType = pParams->GetString( "particleSystem" );

	DmeTime_t tStart( pParams->GetFloat( "start" ) );
	DmeTime_t tEmissionDuration( pParams->GetFloat( "emissionDuration" ) );
	DmeTime_t tRenderDuration( pParams->GetFloat( "renderDuration" ) );

	CDmeFilmClip *pSeq = m_pDoc->GetCurrentMovie();

	tStart = pSeq ->ToChildMediaTime( tStart, false );
	tStart = pClip->ToChildMediaTime( tStart, false );

	tEmissionDuration = pSeq ->ToChildMediaDuration( tEmissionDuration );
	tEmissionDuration = pClip->ToChildMediaDuration( tEmissionDuration );

	tRenderDuration = pSeq ->ToChildMediaDuration( tRenderDuration );
	tRenderDuration = pClip->ToChildMediaDuration( tRenderDuration );

	int nIndex = GenerateUniqueNameIndex( pParticleSystemType, pClip->GetAnimationSets().Get(), 1 );
	CFmtStr animSetName( "%s%d", pParticleSystemType, nIndex );

	CDmeTrackGroup *pTrackGroup = pClip->FindOrAddTrackGroup( STANDARD_CHANNEL_TRACK_GROUP );

	CDmeDag *pScene = pClip->GetScene( true ); // create it if it doesn't exist

	CDmeDag *pParentDag = NULL;
	CDmeGameParticleSystem *pParticleSystem = CreateParticleSystem( pScene, pTrackGroup, animSetName, pParticleSystemType, tStart, tEmissionDuration, tRenderDuration, &pParentDag );

	int nControlPointCount = GetParticleSystemControlPointCount( pParticleSystemType );
	if ( nControlPointCount == 64 )
	{
		nControlPointCount = 1; // HACK - some particle systems (*cough* L4D *cough*) specify ALL control points as used, and 1 seems like a common number
	}
	for ( int i = 0; i < nControlPointCount; ++i )
	{
		pParticleSystem->FindOrAddControlPoint( i );
	}

	PlaceInFrontOfCamera( pParentDag, pClip->GetCamera(), 60.0f  );

	CDmeAnimationSet *pAnimSet = CreateAnimationSet( pClip, animSetName, pParticleSystem );
	if ( !pAnimSet )
	{
		guard.Abort();
		return;
	}

	pClip->GetAnimationSets().AddToTail( pAnimSet );

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnCreateAnimationSetForElement()
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CAnimationSetModelPickerFrame *dlg = new CAnimationSetModelPickerFrame( g_pMovieMaker->GetRootPanel(), "#SFM_SelectModelForNewAnimationSet", pClip, g_pMovieMaker->GetViewport()->GetViewportArea() );
	dlg->AddActionSignalTarget( this );
	dlg->DoModal();
}

//-----------------------------------------------------------------------------
// Called by CAnimationSetModelPickerFrame from OnCreateAnimationSetForElement
//-----------------------------------------------------------------------------
void CAnimationSetEditor::OnAnimationSetModelPicked( KeyValues *pParams )
{
	CDmeFilmClip *pClip = m_pController->GetAnimationSetClip();
	if ( !pClip )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSet" );

	bool bSuccess = false;

	int nCount = pParams->GetInt( "count", 1 );
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeDag *pTarget = GetElementKeyValue< CDmeDag >( pParams, CFmtStr( "target%d", i ) );
		CDmeAnimationSet *pAnimSet = CreateAndNameAnimationSet( pClip, pTarget );
		if ( pAnimSet )
		{
			bSuccess = true;
		}
	}

	if ( !bSuccess )
	{
		guard.Abort();
		return;
	}

	OnControlsAddedOrRemoved();
}

void CAnimationSetEditor::OnMenuClose()
{
	if ( m_hContextMenu->IsVisible() == false  )
	{
		m_hControlGroup->UpdateSelection();
	}
}

