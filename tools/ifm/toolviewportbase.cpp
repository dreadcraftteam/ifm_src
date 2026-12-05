//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "ToolViewportbase.h"
#include "vgui/ISurface.h"
#include "vgui/IVGui.h"
#include "vgui/cursor.h"
#include "vgui/IInput.h"
#include "vgui_controls/ToolWindow.h"
#include "vgui_controls/PropertySheet.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/MenuItem.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/ToggleButton.h"
#include "dme_controls/BaseAnimSetPresetFaderPanel.h"
#include "toolutils/savewindowpositions.h"
#include "toolutils/enginetools_int.h"
#include "ClipPlayer.h"
#include "TimeCode.h"
#include "ClipScrubber.h"
#include "toolframework/ienginetool.h"
#include "moviemaker.h"
#include "materialsystem/imaterial.h"
#include "matsys_controls/assetpicker.h"
#include "datamodel/dmelement.h"
#include "movieobjects/DmeBookmark.h"
#include "movieobjects/DmeClip.h"
#include "movieobjects/DmeCamera.h"
#include "movieobjects/DmeLight.h"
#include "movieobjects/DmeTransform.h"
#include "movieobjects/DmeChannel.h"
#include "movieobjects/dmematerial.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "ifm_dragdrop.h"
#include "dmetransformpath.h"
#include "clipeditortimelinepage.h"
#include "cdll_int.h"
#include "engine/ivdebugoverlay.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMesh.h"
#include "worldsize.h"
#include "dmearcballrenderable.h"
#include "AnimationSetEditor.h"
#include "AnimSetAttributeSliderPanel.h"
#include "TransformManipulator.h"
#include "ViewPortArea.h"
#include "3dmovetransformtool.h"
#include "3dcameratool.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

bool ScreenTransform( const Vector& point, Vector& screen );

// camera update helper methods



//-----------------------------------------------------------------------------
//
// Base class for the tool viewport
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
Color CToolViewportBase::m_bgColor = Color( 0, 0, 0, 0 );
bool CToolViewportBase::m_bRebuildThumbnails = false;
bool CToolViewportBase::m_bDrawHUD = false;
bool CToolViewportBase::m_bFullscreenControlsVisible = true;
bool CToolViewportBase::m_bTeleportSetsFOV = true;
bool CToolViewportBase::m_bTriggerTempEntsOnDeactivate = false;

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CToolViewportBase::CToolViewportBase( Panel *parent, const char *panelName, bool bFullScreen ) :
BaseClass( parent, panelName ), m_bQuickPresetMenuActive( false ), m_nMouseResetPosX( -1 ), m_nMouseResetPosY( -1 ), m_PreviousSliderValue( 0.0f )
{
	m_pViewportArea = new CViewPortArea( this, "Engine", bFullScreen );

	m_pPlayer = new ClipPlayer( this, "Clip Player" );
	m_pPlayer->SetZPos( 1 );

	m_pTimeCode = new CTimeCode( this, "TimeCode" );
	m_pTimeCode->SetZPos( 1 );

	m_pScrubber = new CClipScrubber( this, "Clip Slider" );
	m_pScrubber->SetZPos( 1 );

	m_pActiveClipText = new Label( this, "ActiveClip", "<no clip>" );
	m_pActiveCameraText = new Label( this, "ActiveCamera", "<no camera>" );
	m_pActiveClipTextLabel = new Label( this, "ActiveClipLabel", "Active Clip:" );
	m_pActiveCameraTextButton = new Button( this, "ActiveCameraButton", "Active Camera:", this, "ToggleWorkCamera" );
	m_pActiveCameraTextButton->SetKeyBoardInputEnabled( false );
	m_pActiveShotText = new Label ( this, "ActiveShotText", "" );

	g_pMovieMaker->AddDocumentChangedListener( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	SetAllowKeyBindingChainToParent( true );
}

CToolViewportBase::~CToolViewportBase()
{
}

void CToolViewportBase::ActivateBuildMode()
{
	BaseClass::ActivateBuildMode();

	m_pPlayer->ActivateBuildMode();
	m_pTimeCode->ActivateBuildMode();
}

void CToolViewportBase::OnTick()
{
	BaseClass::OnTick();
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	const CDmeDag *pCamera = pDoc->GetCurrentCameraOrLight();

	bool bLightAsCamera = pCamera && pCamera->IsA< CDmeLight >();
	bool bWorkCamera = pDoc->IsWorkCameraActive();
	const char *pText = bLightAsCamera ? "Light Camera" : ( bWorkCamera ? "Work Camera:" : "Active Camera:" );
	m_pActiveCameraTextButton->SetText( pText );

	char sz[ 512 ];
	CDmeDag *pWorkCameraParent = pDoc->GetWorkCameraParent();
	if ( pCamera && pWorkCameraParent && pDoc->IsWorkCameraActive() )
	{
		Q_snprintf( sz, sizeof( sz ), "%s/%s", pCamera->GetName(), pWorkCameraParent->GetName() );
	}
	else
	{
		Q_snprintf( sz, sizeof( sz ), "%s", pCamera ? pCamera->GetName() : "<no camera>" );
	}
	m_pActiveCameraText->SetText( sz );

	CDmeFilmClip *pSequence = pDoc->GetCurrentMovie();
	m_pActiveClipText->SetText( pSequence ? pSequence->GetName() : "<no clip>" );

	if ( pSequence )
	{
		CDmeFilmClip *pShot = pDoc->FindFilmClipAtTime(pSequence, pDoc->GetPreviewTime());
		m_pActiveShotText->SetText( pShot ? pShot->GetClipText() : " " );
	}
}

void CToolViewportBase::OnCommand( const char *pCommand )
{
	if ( !V_strcmp( pCommand, "ToggleWorkCamera" ) )
	{
		CMovieDoc *pDoc = GetDocument();
		if ( !pDoc )
			return;

		bool bCopyToWorkCamera = input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL );
		if ( bCopyToWorkCamera )
		{
			pDoc->SetWorkCameraActive( true );

			CDmeFilmClip *pClip = pDoc->GetCurrentShot();
			CDmeCamera *pCamera = pClip ? pClip->GetCamera() : NULL;
			CDmeCamera *pWorkCamera = pDoc->GetWorkCamera();
			if ( pCamera && pWorkCamera && ( pCamera != pWorkCamera ) )
			{
				pCamera->CopyAttributesTo( pWorkCamera, TD_SHALLOW );

				matrix3x4_t mat;
				pCamera->GetAbsTransform( mat );
				pWorkCamera->SetAbsTransform( mat );
			}
		}
		else
		{
			if ( CastElement< CDmeLight >( pDoc->GetCurrentCameraOrLight() ) )
			{
				pDoc->SetWorkCameraActive( false );
				pDoc->UseLightAsCamera( NULL );
			}
			else
			{
				pDoc->SetWorkCameraActive( !pDoc->IsWorkCameraActive() );
			}
		}
	}
}

Color CToolViewportBase::GetBgColor()
{
	return m_bgColor;
}


void CToolViewportBase::GetEngineBounds( int& x, int& y, int& w, int& h )
{
	GetEngineBoundsLocal( x, y, w, h );
	m_pViewportArea->LocalToScreen( x, y );
}

void CToolViewportBase::GetEngineBoundsLocal( int& x, int& y, int& w, int& h )
{
	m_pViewportArea->GetEngineBounds( x, y, w, h );
}

bool CToolViewportBase::AreFullScreenControlsVisible()
{
	return m_bFullscreenControlsVisible;
}


void CToolViewportBase::OnOpenContextMenu( KeyValues *params )
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );

	Menu *pEntityVisibilityMenu = new Menu( this, "EntityVisibilityMenu" );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw Players",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_PLAYERS ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_PLAYERS ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw NPCs",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_NPCS ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_NPCS ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw Other Entities",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_OTHER_ENTITIES ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_OTHER_ENTITIES ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw Ropes",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_ROPES ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_ROPES ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw Beams",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_BEAMS ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_BEAMS ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw Particle Systems",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_PARTICLE_SYSTEMS ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_PARTICLE_SYSTEMS ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw World Brushes Models",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_WORLD_BRUSHES ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_WORLD_BRUSHES ) );
	AddCheckableMenuItem( pEntityVisibilityMenu, "Draw World Static Props",
		new KeyValues( "DrawGameRenderableInTool", "mask", RENDER_GAME_WORLD_PROPS ),
		this, GetDocument()->IsDrawingGameRenderableInTool( RENDER_GAME_WORLD_PROPS ) );
	m_hContextMenu->AddCascadingMenuItem( "Draw Game Entities In Tool", this, pEntityVisibilityMenu );

	m_hContextMenu->AddSeparator();

	Menu *pRecordedVisibilityMenu = new Menu( this, "RecordedVisibilityMenu" );
	AddCheckableMenuItem( pRecordedVisibilityMenu, "Draw Puppets",
		new KeyValues( "DrawRecordedRenderableInTool", "mask", RENDER_TOOL_PUPPETS ),
		this, GetDocument()->IsDrawingRecordedRenderableInTool( RENDER_TOOL_PUPPETS ) );
	AddCheckableMenuItem( pRecordedVisibilityMenu, "Draw Effects",
		new KeyValues( "DrawRecordedRenderableInTool", "mask", RENDER_TOOL_EFFECTS ),
		this, GetDocument()->IsDrawingRecordedRenderableInTool( RENDER_TOOL_EFFECTS ) );
	AddCheckableMenuItem( pRecordedVisibilityMenu, "Draw Particle Systems",
		new KeyValues( "DrawRecordedRenderableInTool", "mask", RENDER_TOOL_PARTICLE_SYSTEMS ),
		this, GetDocument()->IsDrawingRecordedRenderableInTool( RENDER_TOOL_PARTICLE_SYSTEMS ) );
	AddCheckableMenuItem( pRecordedVisibilityMenu, "Draw Lights",
		new KeyValues( "DrawRecordedRenderableInTool", "mask", RENDER_TOOL_LIGHTS ),
		this, GetDocument()->IsDrawingRecordedRenderableInTool( RENDER_TOOL_LIGHTS ), GetDocument()->IsLightingEnabled() );
	m_hContextMenu->AddCascadingMenuItem( "Draw Recorded Elements In Tool", this, pRecordedVisibilityMenu );

	m_hContextMenu->AddSeparator();

	// FIXME: Remove after merging from staging
	extern bool g_bRaycastingParticles;
	AddCheckableMenuItem( m_hContextMenu, "Expensive Particle Sim",	"RaycastingParticles",	this, g_bRaycastingParticles );
	AddCheckableMenuItem( m_hContextMenu, "Enable Lighting",		"EnableLighting",		this, GetDocument()->IsLightingEnabled() );
	m_hContextMenu->AddSeparator();

	AddCheckableMenuItem( m_hContextMenu, "Draw Puppets In Game",	"DrawPuppetsInGame",	this, GetDocument()->IsDrawingPuppetsInGame() );
	AddCheckableMenuItem( m_hContextMenu, "Draw HUD",				"DrawHUD",				this, m_bDrawHUD );
	AddCheckableMenuItem( m_hContextMenu, "Show Focal Plane",		"ShowFocalPlane",		this, GetDocument()->IsSessionShowingFocalPlane() );
	AddCheckableMenuItem( m_hContextMenu, "Show Camera Frustum",	"ShowCameraFrustum",	this, GetDocument()->IsSessionShowingCameraFrustum() );
	AddCheckableMenuItem( m_hContextMenu, "Show View Targets",		"ShowViewTargets",		this, GetDocument()->IsSessionShowingViewTargets() );
//	AddCheckableMenuItem( m_hContextMenu, "Real-Time Motion Blur",	"EngineCameraEffects",	this, GetDocument()->IsSessionEngineCameraEffectsEnabled(), bFloatHDR );

	m_hContextMenu->AddSeparator();
	AddCheckableMenuItem( m_hContextMenu, "Fullscreen Controls",	"FullscreenControls",	this, m_bFullscreenControlsVisible );

	m_hContextMenu->AddMenuItem( "Teleport Player To Camera", new KeyValues( "TeleportPlayerToCamera" ), this);
	AddCheckableMenuItem( m_hContextMenu, "Teleport Sets FOV",		"TeleportSetsFOV",		this, m_bTeleportSetsFOV );
	m_hContextMenu->AddMenuItem( "Reset Player Roll And FOV", new KeyValues( "ResetPlayerRollAndFOV" ), this);
	AddCheckableMenuItem( m_hContextMenu, "Trigger Game Effects In Reverse", "TriggerTempEntsOnDeactivate", this, m_bTriggerTempEntsOnDeactivate );

	m_hContextMenu->AddSeparator();	// -- Rendering items below separator --------------------------------


	Menu *pTimeDisplayMenu = new Menu( this, "TimeDisplayMenu" );
	TimeDisplayMode_t timeDisplayMode = GetDocument()->GetTimeDisplayMode();

	AddCheckableMenuItem( pTimeDisplayMenu, "Total Seconds",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TOTAL_SECONDS ),	this, timeDisplayMode == TDM_TOTAL_SECONDS );
	AddCheckableMenuItem( pTimeDisplayMenu, "Total Frames",		new KeyValues( "SetTimeDisplayMode", "mask", TDM_TOTAL_FRAMES ),	this, timeDisplayMode == TDM_TOTAL_FRAMES );
	AddCheckableMenuItem( pTimeDisplayMenu, "Timecode:Seconds",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TIMECODE_SECONDS ),this, timeDisplayMode == TDM_TIMECODE_SECONDS );
	AddCheckableMenuItem( pTimeDisplayMenu, "Timecode:Frames",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TIMECODE_FRAMES ),	this, timeDisplayMode == TDM_TIMECODE_FRAMES );
	m_hContextMenu->AddCascadingMenuItem( "Time display", this, pTimeDisplayMenu );
	
	
	m_hContextMenu->AddMenuItem( "Snap To 720p", new KeyValues( "SnapTo720p" ), this);

	// If we have a document, query rendering state
	if ( GetDocument() )
	{
		bool bStereoFlip = GetDocument()->IsSessionStereoFlipEnabled();
		AddCheckableMenuItem( m_hContextMenu, "Stereo Flip", new KeyValues( "ToggleStereoFlip", "mask", bStereoFlip ? 1 : 0 ), this, bStereoFlip );

		m_hContextMenu->AddMenuItem( "Render Settings...", new KeyValues( "ProgressiveRefinementSettings" ), this );
	}

	m_hContextMenu->AddSeparator();

	if ( GetDocument() == NULL || !GetDocument()->IsLevelLoaded() )
	{
		int i = m_hContextMenu->AddMenuItem( "Load Map", new KeyValues( "LoadMap" ), this );
		if ( GetDocument() == NULL )
		{
			MenuItem *pItem = m_hContextMenu->GetMenuItem( i );
			pItem->SetEnabled( false );
		}
	}
	else
	{
		m_hContextMenu->AddMenuItem( "Unload Map", new KeyValues( "UnloadMap" ), this );
	}

	GetViewportArea()->AlterContextMenu( m_hContextMenu, false );

	Panel *rpanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get(), rpanel );
}

void CToolViewportBase::OnAssetSelected( KeyValues *pParams )
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc == NULL )
		return;

	const char *pMapName = pParams->GetString( "asset", NULL );
	if ( !pMapName )
		return;

	{
		CDisableUndoScopeGuard guard;
		pDoc->SetMapName( pMapName );
	}
	GetDocument()->LoadLevel( );
}


void CToolViewportBase::OnLoadMap()
{
	if ( GetDocument() == NULL )
		return;

	const char *pCurrentMapName = GetDocument()->GetMapName();
	CAssetPickerFrame *pBspPicker = new CAssetPickerFrame( g_pMovieMaker->GetRootPanel(), "Select .BSP file", "BSP Files", "bsp", "maps", "bspName" );
	if ( pCurrentMapName && pCurrentMapName[ 0 ] )
	{
		pBspPicker->SetInitialSelection( pCurrentMapName );
		pBspPicker->SetFilter( pCurrentMapName );
	}
	pBspPicker->AddActionSignalTarget( this );
	pBspPicker->DoModal();
}

void CToolViewportBase::OnUnloadMap()
{
	if ( GetDocument() == NULL )
		return;

	GetDocument()->UnloadLevel();
}

void CToolViewportBase::OnToggleStereoFlip( int nMask )
{
	if ( GetDocument() == NULL )
		return;

	// Toggle nMask here...
	GetDocument()->SetSessionStereoFlipEnabled( nMask == 0 );

	// Force a refresh of the engine window so we see updated output
	GetDocument()->RefreshEngineWindow();
}

void CToolViewportBase::OnDrawRecordedRenderableInTool( int nMask )
{
	bool bDrawRecordedRenderableInTool = !GetDocument()->IsDrawingRecordedRenderableInTool( ( ToolRenderFlags_t )nMask );
	GetDocument()->SetDrawRecordedRenderablesInTool( ( ToolRenderFlags_t )nMask, bDrawRecordedRenderableInTool );
}

void CToolViewportBase::OnDrawGameRenderableInTool( int nMask )
{
	bool bDrawGameRenderableInTool = !GetDocument()->IsDrawingGameRenderableInTool( ( GameRenderFlags_t )nMask );
	GetDocument()->SetDrawGameRenderablesInTool( ( GameRenderFlags_t )nMask, bDrawGameRenderableInTool );
}

void CToolViewportBase::OnDrawPuppetsInGame()
{
	bool bDrawPuppetsInGame = !GetDocument()->IsDrawingPuppetsInGame();
	GetDocument()->SetDrawPuppetsInGame( bDrawPuppetsInGame );
}

// FIXME: REMOVE!
void CToolViewportBase::OnRaycastingParticles()
{
	extern bool g_bRaycastingParticles;
	g_bRaycastingParticles = !g_bRaycastingParticles;
}

void CToolViewportBase::OnEnableLighting()
{
	GetDocument()->EnableLighting( !GetDocument()->IsLightingEnabled() );
}

void CToolViewportBase::OnDrawHUD()
{
	m_bDrawHUD = !m_bDrawHUD;

	GetDocument()->SetDrawHUD( m_bDrawHUD );
}

void CToolViewportBase::OnShowFocalPlane()
{
	GetDocument()->SetSessionShowingFocalPlane( !GetDocument()->IsSessionShowingFocalPlane() );
}

void CToolViewportBase::OnShowCameraFrustum()
{
	GetDocument()->SetSessionShowingCameraFrustum( !GetDocument()->IsSessionShowingCameraFrustum() );
}

void CToolViewportBase::OnShowViewTargets()
{
	GetDocument()->SetSessionShowingViewTargets( !GetDocument()->IsSessionShowingViewTargets() );
}

void CToolViewportBase::OnEngineCameraEffects()
{
	GetDocument()->SetSessionEngineCameraEffectsEnabled( !GetDocument()->IsSessionEngineCameraEffectsEnabled() );
}

void CToolViewportBase::OnFullscreenControls()
{
	m_bFullscreenControlsVisible = !m_bFullscreenControlsVisible;
}

void CToolViewportBase::OnTeleportSetsFOV()
{
	m_bTeleportSetsFOV = !m_bTeleportSetsFOV;

	GetDocument()->SetTeleportSetsFOV( m_bTeleportSetsFOV );
}

void CToolViewportBase::OnTeleportPlayerToCamera()
{
	if ( GetDocument() )
	{
		GetDocument()->TeleportPlayerToCamera();
	}
}

void CToolViewportBase::OnResetPlayerRollAndFOV()
{
	if ( GetDocument() )
	{
		GetDocument()->ResetPlayerRollAndFOV();
	}
}

void CToolViewportBase::OnTriggerTempEntsOnDeactivate()
{
	m_bTriggerTempEntsOnDeactivate = !m_bTriggerTempEntsOnDeactivate;

	GetDocument()->SetTriggerTempEntsOnDeactivate( m_bTriggerTempEntsOnDeactivate );
}

void CToolViewportBase::OnKBPrevFrame()
{
	if ( GetDocument() )
	{
		GetDocument()->OnPrevFrame();
	}
}

void CToolViewportBase::OnKBNextFrame()
{
	if ( GetDocument() )
	{
		GetDocument()->OnNextFrame();
	}
}

void CToolViewportBase::OnSetTimeDisplayMode( int nMask )
{
	if ( GetDocument() )
	{
		GetDocument()->SetTimeDisplayMode( (TimeDisplayMode_t)nMask );
	}
	//m_pTimeCode->SetTimeDisplayMode(  );
}

void CToolViewportBase::OnSnapTo720p()
{
	if ( GetDocument() )
	{
		GetDocument()->OnSnapToVideoSize( 720, 1280 );
	}
}

void CToolViewportBase::OnProgressiveRefinementSettings()
{
	if ( GetDocument() )
	{
		g_pMovieMaker->OnSetProgressiveRefinementDialog();
	}
}
void CToolViewportBase::OnKBPrevHalfSecond()
{
	if ( GetDocument() )
	{
		GetDocument()->OnPrevHalfSecond();
	}
}

void CToolViewportBase::OnKBNextHalfSecond()
{
	if ( GetDocument() )
	{
		GetDocument()->OnNextHalfSecond();
	}
}

void CToolViewportBase::OnKBClipTop()
{
	if ( GetDocument() )
	{
		GetDocument()->OnClipTop();
	}
}

void CToolViewportBase::OnKBNextClipTop()
{
	if ( GetDocument() )
	{
		GetDocument()->OnNextClipTop();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CToolViewportBase::OnKBPrevEdit()
{
	if ( GetDocument() )
	{
		GetDocument()->OnPrevEdit();
	}
}

void CToolViewportBase::OnKBNextEdit()
{
	if ( GetDocument() )
	{
		GetDocument()->OnNextEdit();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CToolViewportBase::OnKBSequenceTop()
{
	if ( !GetDocument() )
		return;

	GetDocument()->OnFirstFrame();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CToolViewportBase::OnKBSequenceBottom()
{
	if ( !GetDocument() )
		return;

	GetDocument()->OnLastFrame();
}

//-----------------------------------------------------------------------------
// clip timeframe edit commands
//-----------------------------------------------------------------------------
void CToolViewportBase::OnStickInPosition()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc == NULL )
		return;

	pDoc->StickInPosition( pDoc->GetCurrentMediaTime() );
}

void CToolViewportBase::OnRollInPosition()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc == NULL )
		return;

	pDoc->RollInPosition( pDoc->GetCurrentMediaTime() );
}

void CToolViewportBase::OnStickOutPosition()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc == NULL )
		return;

	pDoc->StickOutPosition( pDoc->GetCurrentMediaTime() );
}

void CToolViewportBase::OnRollOutPosition()
{
	CMovieDoc *pDoc = GetDocument();
	if ( pDoc == NULL )
		return;

	pDoc->RollOutPosition( pDoc->GetCurrentMediaTime() );
}

void CToolViewportBase::OnKBSplitClip()
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	pDoc->SplitClipsAtTime( pDoc->GetCurrentMediaTime(), true );
}

void CToolViewportBase::OnKBBladeTool()
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	pDoc->SplitClipsAtTime( pDoc->GetCurrentMediaTime(), false );
}

void CToolViewportBase::OnKBCreateCamera()
{
	if ( !GetDocument() )
		return;

	CUndoScopeGuard guard( "Create Camera" );
	GetDocument()->CopyCurrentCameraIntoShot( GetDocument()->GetCurrentShot() );
}

void CToolViewportBase::OnKBCancelModificationLayer()
{
	g_pMovieMaker->CancelModificationLayer();
}

void CToolViewportBase::OnKBFinishModificationLayer()
{
	g_pMovieMaker->CompleteModificationLayer();
}

void CToolViewportBase::OnRepeatQuickPreset()
{
	if ( m_hPresetSlider.Get() )
	{
		StartDraggingPresetSlider( m_PreviousSliderValue );
		m_hPresetSlider->IgnoreCursorMovedEvents( true );
		PostMessage( m_hPresetSlider->GetVPanel(), new KeyValues( "MouseReleased", "code", MOUSE_LEFT ), FLT_MIN );
	}
}

void CToolViewportBase::OnActivatePresetQuickMenu()
{	
	// Don't do anything if already active
	if ( m_bQuickPresetMenuActive )
		return;

	CViewPortArea *pViewPortArea = GetViewportArea();
	if ( !pViewPortArea )
		return;

	if ( pViewPortArea->IsActiveToolBeingManipulated() )
		return;

	m_bQuickPresetMenuActive = true;

	// get cursor position, this is local to this text edit window
	int cursorX, cursorY;
	input()->GetCursorPos(cursorX, cursorY);

	// work out where the cursor is and therefore the best place to put the menu
	int wide, tall;
	surface()->GetScreenSize(wide, tall);

	const int dx = 2;
	const int dy = 4;

	for ( int i = 0; i < NUM_PRESET_MENUS; ++i )
	{
		Menu *pMenu = m_PresetMenus[ i ].Get();
		if ( !pMenu )
		{
			const char *pMenuItemNames[ NUM_PRESET_MENUS ][ 6 ] =
			{
				{ "Smooth",	"Stagger",	"Jitter",	"Sharpen",	"Soften",	"Spline" },
				{ "Reveal",	"Paste",	"Default",	"Zero",		"One",		"" },
				{ "Ramp",	"In",		"Out",		"Head",		"",			"" },
				{ "Steady",	"Release",	"Hold",		"Drop",		"",			"" },
			};

			pMenu = new Menu( this, "PresetMenu" );
			for ( int j = 0; j < ARRAYSIZE( pMenuItemNames[i] ); ++j )
			{
				if ( !*pMenuItemNames[i][j] )
					continue;

				int itemID = pMenu->AddMenuItem( pMenuItemNames[i][j], new KeyValues( "ShowPresetSlider", "pPresetName", pMenuItemNames[i][j] ), this );
				MenuItem *pMenuItem = pMenu->GetMenuItem( itemID );
				pMenuItem->SetButtonActivationType( Button::ACTIVATE_ONPRESSED );
			}
			m_PresetMenus[ i ] = pMenu;
		}

		pMenu->SetVisible( false );
		pMenu->SetParent( this );
		pMenu->AddActionSignalTarget( this );
		pMenu->SetVisible( true );

		// relayout the menu immediately so that we know it's size
		pMenu->InvalidateLayout(true);
		int menuWide, menuTall;
		pMenu->GetSize(menuWide, menuTall);

		PinCorner_e ePinCorner = ( PinCorner_e )i;
		if ( ePinCorner == PIN_TOPLEFT || ePinCorner == PIN_BOTTOMLEFT )
		{
			cursorX = min( cursorX - dx, wide - menuWide );
		}
		else
		{
			cursorX = max( cursorX + dx, menuWide );
		}
		if ( ePinCorner == PIN_TOPLEFT || ePinCorner == PIN_TOPRIGHT )
		{
			cursorY = min( cursorY - dy, tall - menuTall );
		}
		else
		{
			cursorY = max( cursorY + dy, menuTall );
		}
	}

	for ( int i = 0; i < NUM_PRESET_MENUS; ++i )
	{
		Menu *pMenu = m_PresetMenus[ i ].Get();
		int menuWide, menuTall;
		pMenu->GetSize(menuWide, menuTall);

		int x = cursorX + dx;
		int y = cursorY + dy;
		PinCorner_e ePinCorner = ( PinCorner_e )i;
		if ( ePinCorner == PIN_TOPRIGHT || ePinCorner == PIN_BOTTOMRIGHT )
		{
			x -= menuWide + 2 * dx;
		}
		if ( ePinCorner == PIN_BOTTOMLEFT || ePinCorner == PIN_BOTTOMRIGHT )
		{
			y -= menuTall + 2 * dy;
		}

		pMenu->SetPos( x, y );

		pMenu->RequestFocus();
	}
}

void CToolViewportBase::OnKeyCodePressed( vgui::KeyCode code )
{
	BaseClass::OnKeyCodePressed( code );
}

void CToolViewportBase::OnKeyCodeReleased( vgui::KeyCode code )
{
	if ( code == KEY_W )
	{
		m_bQuickPresetMenuActive = false; 
		bool bWasVisible = false;
		for ( int i = 0; i < NUM_PRESET_MENUS; ++i )
		{
			if ( m_PresetMenus[ i ].Get() && m_PresetMenus[ i ]->IsVisible() )
			{
				m_PresetMenus[ i ]->SetVisible( false );
				bWasVisible = true;
			}
		}
		if ( bWasVisible )
		{
			SetCursor( dc_arrow );
			input()->SetMouseCapture( NULL );
			return;
		}

		if ( m_hPresetSlider.Get() )
			return;
	}

	BaseClass::OnKeyCodePressed( code );
}

void CToolViewportBase::OnShowPresetSlider( const char *pPresetName )
{
	for ( int i = 0; i < NUM_PRESET_MENUS; ++i )
	{
		Menu *pMenu = m_PresetMenus[ i ].Get();
		if ( !pMenu )
			continue;

		pMenu->SetVisible( false );
	}

	CAnimationSetEditor *pAnimSetEditor = g_pMovieMaker->GetAnimationSetEditor();
	CBaseAnimSetPresetFaderPanel *pPresetFaderPanel = pAnimSetEditor ? pAnimSetEditor->GetPresetFader() : NULL;
	m_hPresetSlider = pPresetFaderPanel ? pPresetFaderPanel->FindPresetSlider( pPresetName ) : NULL;
	if ( !m_hPresetSlider.Get() )
	{
		RequestFocus();
		return;
	}

	StartDraggingPresetSlider( 0.0f );
}

void CToolViewportBase::StartDraggingPresetSlider( float flAmount )
{
	input()->GetCursorPos( m_nMouseResetPosX, m_nMouseResetPosY );

	int sx = m_hPresetSlider->GetWide() * flAmount, sy = 0;
	m_hPresetSlider->LocalToScreen( sx, sy );
	SetCursor( dc_blank );
	input()->SetCursorPos( sx, sy );

	m_hPresetSlider->AddActionSignalTarget( this );

	ipanel()->SendMessage( m_hPresetSlider->GetVPanel(), new KeyValues( "MousePressed", "code", MOUSE_LEFT ), GetVPanel() );

	m_hPresetSlider->SetPos( flAmount ); // this needs to be last, since OnMousePressed may call SetValue
}

void CToolViewportBase::OnSliderDragEnd( int position )
{
	float flValue = m_hPresetSlider->GetCurrent();
	
	// The value can be zero by simply starting the slider operation and not moving the mouse or moving back to start position
	if ( flValue != 0.0f ) 
	{
		m_PreviousSliderValue = flValue;
	}
	m_hPresetSlider->RemoveActionSignalTarget( this );

	RequestFocus();

	m_hPresetSlider->IgnoreCursorMovedEvents( true );
	m_hPresetSlider->Deactivate();

	input()->SetCursorPos( m_nMouseResetPosX, m_nMouseResetPosY );
	SetCursor( dc_arrow );
}

bool CToolViewportBase::ShouldRebuildThumbnails()
{
	return m_bRebuildThumbnails;
}

void CToolViewportBase::SetShouldRebuildThumbnails( bool state)
{
	m_bRebuildThumbnails = state;
}

CViewPortArea *CToolViewportBase::GetViewportArea()
{
	return m_pViewportArea;
}
void CToolViewportBase::OnSelectAll()
{
	g_pMovieMaker->GetTimelinePage()->OnKBSelectAll();
}

void CToolViewportBase::OnTimeSelectionInvert()
{
	g_pMovieMaker->GetTimelinePage()->OnTimeSelectionInvert();
}