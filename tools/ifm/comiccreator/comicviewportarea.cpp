//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicviewportarea.h"
#include "comicbookdefines.h"
#include "comicbookcontroller.h"
#include "comicmodes.h"
#include "comicbooklogging.h"
#include "comiceditorpage.h"
#include "dmecomicpanel.h"
#include "comicpageview.h"
#include "dmecomicsettings.h"
#include "comicsfmhelper.h"
#include "3dmovetransformtool.h"
#include "3dcameratool.h"
#include "vgui/ISurface.h"
#include <tier1/KeyValues.h>
#include <vgui_controls/Menu.h>
#include <vgui_controls/MenuItem.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

using namespace vgui;


CComicViewPortArea::CComicViewPortArea( Panel *parent, const char *panelName, bool bFullScreen ) :
BaseClass( parent, panelName, bFullScreen),
m_Panel( NULL )
{
	SetAllowKeyBindingChainToParent( false );
	SetMouseInputEnabled( true );
}

CComicViewPortArea::~CComicViewPortArea()
{
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::SetPanel( CDmeComicPanel *panel )
{
	m_Panel = panel;
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );
	OnSizeChanged( viewWidth, viewHeight );
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::OnThink()
{
	OnActivateTool( TOOL_TRANSFORM );
	BaseClass::OnThink();
	// GetActiveTool()->ToolThink();
}

//-----------------------------------------------------------------------------
bool CComicViewPortArea::IsKeyOverridden( vgui::KeyCode code, int modifiers )
{
	DebugLog( " " );
	return false;
}

void CComicViewPortArea::OnKeyCodePressed ( vgui::KeyCode code )
{
	BaseClass::OnKeyCodePressed( code );
}

void CComicViewPortArea::OnSetFocus()
{
	BaseClass::OnSetFocus( );
	DebugLog( "XXX Fix OnSetFocus" );
}

void CComicViewPortArea::OnSizeChanged( int newWidth, int newHeight )
{
	BaseClass::OnSizeChanged( newWidth, newHeight );
	DebugLog( "" );

	if( m_Panel )
	{
		float fovFactor = m_Panel->GetFieldOfViewFactor();
		float cutoutX, cutoutY, cutoutW, cutoutH;
		m_Panel->GetPanelCutout( &cutoutX, &cutoutY, &cutoutW, &cutoutH );

		int layoffWidth = CComicSFMHelper::GetLayoffWidthFromMovieMaker( );

		float myScaleFactor = (float)newWidth / (float)layoffWidth / fovFactor;
		// Calculate 'zoomfactor', because cutout coordinates are in layoff coordinates !!!
		m_nRealCutoutX = (int)(cutoutX * myScaleFactor );
		m_nRealCutoutY = (int)(cutoutY * myScaleFactor );
		m_nRealCutoutW = (int)(cutoutW * myScaleFactor );
		m_nRealCutoutH = (int)(cutoutH * myScaleFactor );
	}
}

void CComicViewPortArea::OnMousePressed( vgui::MouseCode code )
{
	HandlePotentialOpenContextMenu( );
	if( code == MOUSE_RIGHT )
	{
		OnOpenContextMenu();
	}
	else
	{
		BaseClass::OnMousePressed( code );
	}
	RequestFocus();
}

bool CComicViewPortArea::IsHandlingMouseDoublePressed()
{
	return true;
}

void CComicViewPortArea::OnMouseDoublePressed( vgui::MouseCode code )
{
	DebugLog( "" );
	OnExitViewPortSubmode();
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::HandlePotentialOpenContextMenu()
{
	if(m_hContextMenu != NULL && m_hContextMenu->IsVisible()) 
	{
		m_hContextMenu->SetVisible(false);
	}
}

vgui::Menu *CComicViewPortArea::CreateEntityVisibilityMenu()
{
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

	return pEntityVisibilityMenu;
}

vgui::Menu *CComicViewPortArea::CreateRecordedVisibilityMenu()
{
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
	return pRecordedVisibilityMenu;
}

vgui::Menu *CComicViewPortArea::CreateTimeDisplayMenu()
{
	Menu *pTimeDisplayMenu = new Menu( this, "TimeDisplayMenu" );
	TimeDisplayMode_t timeDisplayMode = GetDocument()->GetTimeDisplayMode();

	AddCheckableMenuItem( pTimeDisplayMenu, "Total Seconds",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TOTAL_SECONDS ),	this, timeDisplayMode == TDM_TOTAL_SECONDS );
	AddCheckableMenuItem( pTimeDisplayMenu, "Total Frames",		new KeyValues( "SetTimeDisplayMode", "mask", TDM_TOTAL_FRAMES ),	this, timeDisplayMode == TDM_TOTAL_FRAMES );
	AddCheckableMenuItem( pTimeDisplayMenu, "Timecode:Seconds",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TIMECODE_SECONDS ),this, timeDisplayMode == TDM_TIMECODE_SECONDS );
	AddCheckableMenuItem( pTimeDisplayMenu, "Timecode:Frames",	new KeyValues( "SetTimeDisplayMode", "mask", TDM_TIMECODE_FRAMES ),	this, timeDisplayMode == TDM_TIMECODE_FRAMES );
	return pTimeDisplayMenu;
}

void CComicViewPortArea::OnOpenContextMenu()
{
	bool isEngineViewPort = false;

	if ( m_hContextMenu.Get() ) 
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}
	m_hContextMenu = new vgui::Menu( this, "#CC_ContextMenu_ComicViewPortArea" );
	

	int id = 0;
	m_hContextMenu->AddCascadingMenuItem( "Draw Game Entities In Tool", this, CreateEntityVisibilityMenu() );
	m_hContextMenu->AddSeparator();
	m_hContextMenu->AddCascadingMenuItem( "Draw Recorded Elements In Tool", this, CreateRecordedVisibilityMenu() );
	m_hContextMenu->AddSeparator();
	
	// FIXME: Remove after merging from staging
	extern bool g_bRaycastingParticles;
	AddCheckableMenuItem( m_hContextMenu, "Expensive Particle Sim",	"RaycastingParticles",	this, g_bRaycastingParticles );
	AddCheckableMenuItem( m_hContextMenu, "Enable Lighting",		"EnableLighting",		this, GetDocument()->IsLightingEnabled() );
	m_hContextMenu->AddSeparator();

	AddCheckableMenuItem( m_hContextMenu, "Draw Puppets In Game",	"DrawPuppetsInGame",	this, GetDocument()->IsDrawingPuppetsInGame() );
	AddCheckableMenuItem( m_hContextMenu, "Draw HUD",				"DrawHUD",				this, GetDocument()->GetDrawHUD() );
	AddCheckableMenuItem( m_hContextMenu, "Show Focal Plane",		"ShowFocalPlane",		this, GetDocument()->IsSessionShowingFocalPlane() );
	AddCheckableMenuItem( m_hContextMenu, "Show Camera Frustum",	"ShowCameraFrustum",	this, GetDocument()->IsSessionShowingCameraFrustum() );
	AddCheckableMenuItem( m_hContextMenu, "Show View Targets",		"ShowViewTargets",		this, GetDocument()->IsSessionShowingViewTargets() );
	//	AddCheckableMenuItem( m_hContextMenu, "Real-Time Motion Blur",	"EngineCameraEffects",	this, GetDocument()->IsSessionEngineCameraEffectsEnabled(), bFloatHDR );

	m_hContextMenu->AddSeparator();
	if( isEngineViewPort )
	{
		// AddCheckableMenuItem( m_hContextMenu, "Fullscreen Controls",	"FullscreenControls",	this, m_bFullscreenControlsVisible );
	}

	m_hContextMenu->AddMenuItem( "Teleport Player To Camera", new KeyValues( "TeleportPlayerToCamera" ), this);
	AddCheckableMenuItem( m_hContextMenu, "Teleport Sets FOV",		"TeleportSetsFOV",		this, GetDocument()->GetTeleportSetsFOV() );
	m_hContextMenu->AddMenuItem( "Reset Player Roll And FOV", new KeyValues( "ResetPlayerRollAndFOV" ), this);
	
	if( isEngineViewPort )
	{
		// AddCheckableMenuItem( m_hContextMenu, "Trigger Game Effects In Reverse", "TriggerTempEntsOnDeactivate", this, m_bTriggerTempEntsOnDeactivate );
	}

	m_hContextMenu->AddSeparator();	// -- Rendering items below separator --------------------------------

	if( isEngineViewPort )
	{
		m_hContextMenu->AddCascadingMenuItem( "Time display", this, CreateTimeDisplayMenu() );
		m_hContextMenu->AddMenuItem( "Snap To 720p", new KeyValues( "SnapTo720p" ), this);

		// If we have a document, query rendering state
		if ( GetDocument() )
		{
			bool bStereoFlip = GetDocument()->IsSessionStereoFlipEnabled();
			AddCheckableMenuItem( m_hContextMenu, "Stereo Flip", new KeyValues( "ToggleStereoFlip", "mask", bStereoFlip ? 1 : 0 ), this, bStereoFlip );
		}
	}

	m_hContextMenu->AddMenuItem( "Render Settings...", new KeyValues( "ProgressiveRefinementSettings" ), this );

	if( isEngineViewPort )
	{
		m_hContextMenu->AddSeparator();

		if ( GetDocument() == NULL || !GetDocument()->IsLevelLoaded() )
		{
			int i = m_hContextMenu->AddMenuItem( "Load Map", new KeyValues( "LoadMap" ), this );
			if ( GetDocument() == NULL )
			{
				vgui::MenuItem *pItem = m_hContextMenu->GetMenuItem( i );
				pItem->SetEnabled( false );
			}
		}
		else
		{
			m_hContextMenu->AddMenuItem( "Unload Map", new KeyValues( "UnloadMap" ), this );
		}
	}

	this->AlterContextMenu( m_hContextMenu, false );

	m_hContextMenu->AddSeparator();
	id = m_hContextMenu->AddMenuItem( "#CC_Menu_ExitViewPortMode", new KeyValues( "OnExitViewPortSubmode" ), this );

	CComicSFMHelper::PlaceContextMenuInMovieMaker( this, m_hContextMenu.Get(), NULL );

}

//-----------------------------------------------------------------------------


void CComicViewPortArea::OnDrawRecordedRenderableInTool( int nMask )
{
	bool bDrawRecordedRenderableInTool = !GetDocument()->IsDrawingRecordedRenderableInTool( ( ToolRenderFlags_t )nMask );
	GetDocument()->SetDrawRecordedRenderablesInTool( ( ToolRenderFlags_t )nMask, bDrawRecordedRenderableInTool );
}

void CComicViewPortArea::OnDrawGameRenderableInTool( int nMask )
{
	bool bDrawGameRenderableInTool = !GetDocument()->IsDrawingGameRenderableInTool( ( GameRenderFlags_t )nMask );
	GetDocument()->SetDrawGameRenderablesInTool( ( GameRenderFlags_t )nMask, bDrawGameRenderableInTool );
}

void CComicViewPortArea::OnDrawPuppetsInGame()
{
	bool bDrawPuppetsInGame = !GetDocument()->IsDrawingPuppetsInGame();
	GetDocument()->SetDrawPuppetsInGame( bDrawPuppetsInGame );
}

// FIXME: REMOVE!
void CComicViewPortArea::OnRaycastingParticles()
{
	extern bool g_bRaycastingParticles;
	g_bRaycastingParticles = !g_bRaycastingParticles;
}

void CComicViewPortArea::OnEnableLighting()
{
	GetDocument()->EnableLighting( !GetDocument()->IsLightingEnabled() );
}

void CComicViewPortArea::OnDrawHUD()
{
	GetDocument()->SetDrawHUD( !GetDocument()->GetDrawHUD() );
}

void CComicViewPortArea::OnShowFocalPlane()
{
	GetDocument()->SetSessionShowingFocalPlane( !GetDocument()->IsSessionShowingFocalPlane() );
}

void CComicViewPortArea::OnShowCameraFrustum()
{
	GetDocument()->SetSessionShowingCameraFrustum( !GetDocument()->IsSessionShowingCameraFrustum() );
}

void CComicViewPortArea::OnShowViewTargets()
{
	GetDocument()->SetSessionShowingViewTargets( !GetDocument()->IsSessionShowingViewTargets() );
}

void CComicViewPortArea::OnEngineCameraEffects()
{
	GetDocument()->SetSessionEngineCameraEffectsEnabled( !GetDocument()->IsSessionEngineCameraEffectsEnabled() );
}

void CComicViewPortArea::OnTeleportSetsFOV()
{
	GetDocument()->SetTeleportSetsFOV( !GetDocument()->GetTeleportSetsFOV() );
}

void CComicViewPortArea::OnTeleportPlayerToCamera()
{
	if ( GetDocument() )
	{
		GetDocument()->TeleportPlayerToCamera();
	}
}

void CComicViewPortArea::OnResetPlayerRollAndFOV()
{
	if ( GetDocument() )
	{
		GetDocument()->ResetPlayerRollAndFOV();
	}
}

void CComicViewPortArea::OnSetTimeDisplayMode( int nMask )
{
	if ( GetDocument() )
	{
		GetDocument()->SetTimeDisplayMode( (TimeDisplayMode_t)nMask );
	}
}

void CComicViewPortArea::OnProgressiveRefinementSettings()
{
	if ( GetDocument() )
	{
		g_pMovieMaker->OnSetProgressiveRefinementDialog();
	}
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::OnExitViewPortSubmode()
{
	DebugLog( "" );
	// XXX maybe set some m_Panel values...
	m_Panel = NULL;
	CComicBookController *controller = CComicBookController::SharedController();
	controller->EnterMode( COMIC_CONTENT_MODE );
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::GetEngineBounds( int& x, int& y, int& w, int& h )
{
	x = 0;
	y = 0;
	GetSize( w, h );
}

//-----------------------------------------------------------------------------

void CComicViewPortArea::PaintBackground()
{
	BaseClass::PaintBackground( );

	if( m_Panel )
	{
		int viewWidth, viewHeight;
		this->GetSize( viewWidth, viewHeight );

		surface()->DrawSetColor( CDmeComicSettings::ViewPortPanelCutoutColor() );

		surface()->DrawFilledRect( 0, 0, viewWidth, m_nRealCutoutY );
		surface()->DrawFilledRect( 0, m_nRealCutoutY + m_nRealCutoutH, viewWidth, viewHeight);
		surface()->DrawFilledRect( 0, m_nRealCutoutY, m_nRealCutoutX, m_nRealCutoutY + m_nRealCutoutH );
		surface()->DrawFilledRect( m_nRealCutoutX + m_nRealCutoutW, m_nRealCutoutY, viewWidth, m_nRealCutoutY + m_nRealCutoutH );
	}
}



