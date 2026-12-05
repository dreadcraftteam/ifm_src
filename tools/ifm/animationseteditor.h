//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMATIONSETEDITOR_H
#define ANIMATIONSETEDITOR_H
#ifdef _WIN32
#pragma once
#endif

#include "AnimationSetEditorController.h"
#include "movieobjects/animsetattributevalue.h"
#include "tier1/UtlDict.h"
#include "tier1/UtlString.h"
#include "datamodel/dmattributevar.h"
#include "dme_controls/BaseAnimationSetEditor.h"
#include "vgui_controls/fileopenstatemachine.h"

class CDmeFilmClip;
class CMovieDoc;
class CDmeClip;


class CAnimationSetEditor : public CBaseAnimationSetEditor, public IAnimationSetControlSelectionChangedListener, public vgui::IFileOpenStateMachineClient
{
public:

	DECLARE_CLASS_SIMPLE( CAnimationSetEditor, CBaseAnimationSetEditor );
	
	CAnimationSetEditor( vgui::Panel *parent, char const *panelName, CAnimationSetControl *pAnimationSetController );
	~CAnimationSetEditor();

	CAnimationSetControl				*GetController();

	virtual void						CreateToolsSubPanels();
	virtual void						OpenTreeViewContextMenu( KeyValues *pItemData );

	void								ChangeAnimationSetClip( CDmeFilmClip *pFilmClip );
	virtual void						SetRecordingState( RecordingState_t state, bool updateSettings );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_INT_INT( OnDataChanged, "DataChanged", notifyFlags, nNotifySource );
	MESSAGE_FUNC( OnSelectedClipChanged, "SelectedClipChanged" );

	MESSAGE_FUNC_PARAMS( OnInputCompleted, "InputCompleted", params );
	MESSAGE_FUNC_PARAMS( OnRenameAnimationSet, "RenameAnimationSet", params );
	MESSAGE_FUNC_PARAMS( OnSetAnimationSetName, "SetAnimationSetName", params );
	MESSAGE_FUNC( OnDeleteAnimationSet, "DeleteAnimationSet" );
	MESSAGE_FUNC( OnCopyAnimationSet, "CopyAnimationSet" );
	MESSAGE_FUNC( OnPasteAnimationSet, "PasteAnimationSet" );

	MESSAGE_FUNC_PARAMS( OnReattachToModel, "ReattachToModel", params );
	MESSAGE_FUNC_PARAMS( OnRebuildControlGroups, "RebuildControlGroups", params );
	MESSAGE_FUNC_PARAMS( OnBakeProceduralBones, "BakeProceduralBones", params );
	MESSAGE_FUNC_PARAMS( OnEnableProceduralBones, "EnableProceduralBones", params );
	MESSAGE_FUNC_PARAMS( OnAddLocalViewTargetControl, "AddLocalViewTargetControl", params );
	MESSAGE_FUNC_PARAMS( OnAddEyeConvergenceControl, "AddEyeConvergenceControl", params );
	MESSAGE_FUNC_PARAMS( OnAddViewTargetControl, "AddViewTargetControl", params );
	MESSAGE_FUNC( OnResampleAtBookmarks, "ResampleAtBookmarks" );
	MESSAGE_FUNC_INT( OnResetTransformPivot, "ResetTransformPivot", viewCenter );
	MESSAGE_FUNC_PARAMS( OnSetWorkCameraParent, "SetWorkCameraParent", params );
	MESSAGE_FUNC_PARAMS( OnSetOverrideParent, "SetOverrideParent", params );
	MESSAGE_FUNC_PARAMS( OnToggleDagLock, "ToggleDagLock", params );
	MESSAGE_FUNC_PARAMS( OnOpenLockContextMenu, "OpenLockContextMenu", params );
	MESSAGE_FUNC_PARAMS( OnSelectDag, "SelectDag", params );
	MESSAGE_FUNC_PARAMS( OnAttachToTransform, "AttachToTransform", params );
	MESSAGE_FUNC_PARAMS( OnMoveToTransform, "MoveToTransform", params );
	MESSAGE_FUNC_PARAMS( OnLockToTransform, "LockToTransform", params );
	MESSAGE_FUNC( OnAttachToView, "AttachToView" );
	MESSAGE_FUNC( OnRemoveConstraints, "RemoveConstraints" );
	MESSAGE_FUNC( OnBakeConstraints, "BakeConstraints" );
	MESSAGE_FUNC_PARAMS( OnFileSelected, "FileSelected", params );
	MESSAGE_FUNC_PARAMS( OnExportAnimation, "ExportAnimation", params );
	MESSAGE_FUNC_PARAMS( OnImportConfirmed, "ImportConfirmed", params );
	MESSAGE_FUNC_PARAMS( OnImportAnimation, "ImportAnimation", params );
	MESSAGE_FUNC_PARAMS( OnExportFacialAnimation, "ExportFacialAnimation", params );
	MESSAGE_FUNC_PARAMS( OnImportAnimationSelected, "DmeSelected", params );
	MESSAGE_FUNC_PARAMS( OnImportAnimationCancelled, "DmeSelectionCancelled", params );
	MESSAGE_FUNC_PARAMS( OnImportSequence, "OnImportSequence", params );
	MESSAGE_FUNC_PARAMS( OnSequenceSelected, "SequenceSelected", params );
	MESSAGE_FUNC_PARAMS( OnLoadRigScript, "LoadRigScript", params );
	MESSAGE_FUNC_PARAMS( OnRunScript, "OnRunScript", params );
	MESSAGE_FUNC_PARAMS( OnDetachRig, "OnDetachRig", params );
	MESSAGE_FUNC_PARAMS( OnDetachAllRigs, "OnDetachAllRigs", params );
	MESSAGE_FUNC_PARAMS( OnAddFireWeaponEffects, "AddFireWeaponEffects", params );
	MESSAGE_FUNC_PARAMS( OnViewThroughLight, "ViewThroughLight", params );
	MESSAGE_FUNC( OnToggleShowHiddenGroups, "ToggleShowHiddenGroups" );
	MESSAGE_FUNC_PARAMS( OnToggleGroupVisible, "ToggleGroupVisible", params );
	MESSAGE_FUNC_PARAMS( OnToggleGroupSelectable, "ToggleGroupSelectable", params );
	MESSAGE_FUNC_PARAMS( OnAnimationSetModelPicked, "AnimationSetModelPicked", params );

	MESSAGE_FUNC( OnCreateAnimationSetAndCamera, "CreateAnimationSetAndCamera" );
	MESSAGE_FUNC( OnCreateAnimationSetAndLight, "CreateAnimationSetAndLight" );
	MESSAGE_FUNC( OnCreateAnimationSetAndModel, "CreateAnimationSetAndModel" );
	MESSAGE_FUNC( OnCreateAnimationSetAndParticle, "CreateAnimationSetAndParticle" );
	MESSAGE_FUNC( OnCreateAnimationSetForElement, "CreateAnimationSetForElement" );

	MESSAGE_FUNC_PARAMS( OnNewAnimationSetMDLSelected, "AssetSelected", kv );

	MESSAGE_FUNC( OnMenuClose, "MenuClose" );

	// modification layer operations
	KEYBINDING_FUNC( cancelModification, KEY_ESCAPE, 0, OnKBCancelModificationLayer, "#cancelModification_help", 0 );
	KEYBINDING_FUNC( finishModification, KEY_ENTER,  0, OnKBFinishModificationLayer, "#finishModification_help", 0 );
	KEYBINDING_ADDBINDING( finishModification, KEY_D, vgui::MODIFIER_CONTROL );

	KEYBINDING_FUNC( ts_selectall,		KEY_A, vgui::MODIFIER_CONTROL,	OnSelectAll,						"#ts_selectall_help", 0 );
	KEYBINDING_FUNC( ts_invert,			KEY_I, vgui::MODIFIER_CONTROL,	OnTimeSelectionInvert,				"#ts_invert_help", 0 );	
	KEYBINDING_FUNC( presetQuickMenu,	KEY_W, 0,						OnActivatePresetQuickMenu,			"#presetQuickMenu_help", 0 );
	KEYBINDING_FUNC( repeatQuickPreset,	KEY_W, vgui::MODIFIER_ALT,		OnRepeatQuickPreset,				"#repeatQuickPreset_help", 0 );
	KEYBINDING_FUNC( createGroup,		KEY_G, vgui::MODIFIER_CONTROL,	OnCreateGroup,						"#createGroup_help", 0 );
	KEYBINDING_FUNC( groupVisible,		KEY_H, vgui::MODIFIER_CONTROL,  OnToggleSelectedGroupsVisible,		"#toggleGroupVisiblity_help", 0 );
	KEYBINDING_FUNC( groupSelectable,	KEY_F, vgui::MODIFIER_CONTROL,  OnToggleSelectedGroupsSelectable,	"#toggleGroupSelectable_help", 0 );

	// inherited from IAnimationSetControlSelectionChangedListener
	virtual void OnControlSelectionChanged();

	// Inherited from IFileOpenStateMachineClient
	virtual void SetupFileOpenDialog( vgui::FileOpenDialog *pDialog, bool bOpenFile, const char *pFileFormat, KeyValues *pContextKeyValues );
	virtual bool OnReadFileFromDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues );
	virtual bool OnWriteFileToDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues );

private:
	MESSAGE_FUNC_PARAMS( OnButtonToggled, "ButtonToggled", params );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	void OnNewAnimationSetPSSelected( KeyValues *pParams );
	void SetAnimationSetName( CDmeAnimationSet *pAnimSet, const char *pNewName );
	KeyValues *CreateCopyAnimationSetData( CDmeAnimationSet *pAnimSet );
	void DeleteAnimationSet( CDmeAnimationSet *pAnimSet );


	vgui::ToggleButton					*m_pState[ NUM_AS_RECORDING_STATES ];
	vgui::ToggleButton					*m_pSelectionModeType;
	vgui::ImageList						m_Images;

	vgui::DHANDLE< vgui::FileOpenStateMachine > m_hFileOpenStateMachine;

	CMovieDoc							*m_pDoc;
};


#endif // ANIMATIONSETEDITOR_H
