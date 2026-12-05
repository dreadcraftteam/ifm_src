//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICVIEWPORTAREA_H
#define COMICVIEWPORTAREA_H
#ifdef _WIN32
#pragma once
#endif

#include "ViewPortArea.h"

class CDmeComicPanel;

class CComicViewPortArea : public CViewPortArea
{
	DECLARE_CLASS_SIMPLE( CComicViewPortArea, CViewPortArea );

public:

	CComicViewPortArea( vgui::Panel *parent, const char *panelName, bool bFullScreen );
	virtual ~CComicViewPortArea();

	virtual void OnThink();
	virtual bool IsKeyOverridden( vgui::KeyCode code, int modifiers );
	virtual void OnKeyCodePressed ( vgui::KeyCode code );
	virtual void OnSetFocus();
	virtual void OnSizeChanged( int newWidth, int newHeight );
	virtual void OnMousePressed( vgui::MouseCode code );
	bool IsHandlingMouseDoublePressed();
	virtual void OnMouseDoublePressed( vgui::MouseCode code );

	virtual void HandlePotentialOpenContextMenu();

	virtual void GetEngineBounds( int& x, int& y, int& w, int& h );

	virtual void PaintBackground();

	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );

	// MESSAGE_FUNC_INT( OnToggleStereoFlip, "ToggleStereoFlip", mask );
	MESSAGE_FUNC_INT( OnDrawGameRenderableInTool, "DrawGameRenderableInTool", mask );
	MESSAGE_FUNC_INT( OnDrawRecordedRenderableInTool, "DrawRecordedRenderableInTool", mask );
	MESSAGE_FUNC( OnDrawPuppetsInGame, "DrawPuppetsInGame" );
	MESSAGE_FUNC( OnRaycastingParticles, "RaycastingParticles" );
	MESSAGE_FUNC( OnEnableLighting, "EnableLighting" );
	MESSAGE_FUNC( OnDrawHUD, "DrawHUD" );
	MESSAGE_FUNC( OnShowFocalPlane, "ShowFocalPlane" );
	MESSAGE_FUNC( OnShowCameraFrustum, "ShowCameraFrustum" );
	MESSAGE_FUNC( OnShowViewTargets, "ShowViewTargets" );
	MESSAGE_FUNC( OnEngineCameraEffects, "EngineCameraEffects" );
	// MESSAGE_FUNC( OnFullscreenControls, "FullscreenControls" );
	MESSAGE_FUNC( OnTeleportSetsFOV, "TeleportSetsFOV" );
	MESSAGE_FUNC( OnTeleportPlayerToCamera, "TeleportPlayerToCamera" );
	MESSAGE_FUNC( OnResetPlayerRollAndFOV, "ResetPlayerRollAndFOV" );
	// MESSAGE_FUNC( OnTriggerTempEntsOnDeactivate, "TriggerTempEntsOnDeactivate" );
	MESSAGE_FUNC_INT( OnSetTimeDisplayMode, "SetTimeDisplayMode", mask );
	// MESSAGE_FUNC( OnSnapTo720p, "SnapTo720p" );
	MESSAGE_FUNC( OnProgressiveRefinementSettings, "ProgressiveRefinementSettings" );
	MESSAGE_FUNC( OnExitViewPortSubmode, "OnExitViewPortSubmode" );


	KEYBINDING_FUNC_NODECLARE( cc_exitviewportmode, KEY_ESCAPE, 0, OnExitViewPortSubmode, "", 0 );
	KEYBINDING_ADDBINDING( cc_exitviewportmode, KEY_BACKSPACE, 0 );
	KEYBINDING_ADDBINDING_MULTIPLE( cc_exitviewportmode, KEY_SPACE, 0, cc_exitviewportmode2 );

	virtual void SetPanel( CDmeComicPanel *panel );

protected:

private:
	vgui::Menu *CComicViewPortArea::CreateEntityVisibilityMenu();
	vgui::Menu *CComicViewPortArea::CreateRecordedVisibilityMenu();
	vgui::Menu *CComicViewPortArea::CreateTimeDisplayMenu();

	CDmeComicPanel *m_Panel;
	
	int m_nRealCutoutX;
	int m_nRealCutoutY;
	int m_nRealCutoutW;
	int m_nRealCutoutH;

	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;
};

#endif // COMICVIEWPORTAREA_H
