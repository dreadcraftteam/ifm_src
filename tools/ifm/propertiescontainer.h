//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef PROPERTIESCONTAINER_H
#define PROPERTIESCONTAINER_H
#ifdef _WIN32
#pragma once
#endif

#include "toolutils/basepropertiescontainer.h"
#include "datamodel/dmehandle.h"
#include "movieobjects/idmeusersettingschangedlistener.h"

class CDmeLog;
class CDmeGameModel;
class CDmeAnimationSet;
class CDmeControlGroup;
class CDmeParticleSystemDefinition;

namespace vgui
{
	class Menu;
	class Panel;
};

class CPropertiesContainer : public CElementPropertiesTreeInternal, public IDmeUserSettingsChangedListener
{
	DECLARE_CLASS_SIMPLE( CPropertiesContainer, CElementPropertiesTreeInternal);

public:
	CPropertiesContainer( vgui::Panel *parent, const char *pName );

	virtual void GenerateContextMenu( int itemIndex, int x, int y );
	void SetDmeElement( CDmElement *pElement );
	void SetupWidgetInfo( AttributeWidgetInfo_t *pInfo, CDmElement *obj, CDmAttribute *pAttribute, int nArrayIndex );

	KEYBINDING_FUNC( OnGroup, KEY_G, 0, OnKeyGroup, "#elementpropertiestree_ongroup_help", 0 );
	KEYBINDING_FUNC( OnToggleVisibility, KEY_V, 0, OnKeyToggleVisibility, "#elementpropertiestree_ontogglevisibility_help", 0 );

	KEYBINDING_FUNC( OnAddItem, KEY_A, 0, OnKeyAddItem, "#elementpropertiestree_onadditem_help", 0 );

	MESSAGE_FUNC( OnRemoveOrphanedChannelsClips, "RemoveOrphanedChannelsClips" );
	MESSAGE_FUNC( OnAdoptOrphanedSceneElements, "AdoptOrphanedSceneElements" );
	MESSAGE_FUNC( OnRemoveRedundantKeysInLogs, "RemoveRedundantKeysInLogs" );
	MESSAGE_FUNC( OnRemoveConstantValuedChannels, "RemoveConstantValuedChannels" );
	MESSAGE_FUNC( OnShowChannelGraph, "ShowChannelGraph" );
	MESSAGE_FUNC( OnShowLogFilterDialog, "ShowLogFilterDialog" );
	MESSAGE_FUNC( OnCompressLogs, "OnCompressLogs" );
	MESSAGE_FUNC( OnDecompressLogs, "OnDecompressLogs" );
	MESSAGE_FUNC( OnToggleLayerCompression, "OnToggleLayerCompression" );
	MESSAGE_FUNC( OnShowLogGenerationDialog, "ShowLogGenerationDialog" );
	MESSAGE_FUNC_PARAMS( OnFilterLog, "FilterLog", pParams );
	MESSAGE_FUNC( OnCancelFilter, "CancelFilter" );
	MESSAGE_FUNC_PARAMS( OnGenerateLog, "GenerateLog", pParams );
	MESSAGE_FUNC( OnCancelLogGeneration, "CancelLogGeneration" );
	MESSAGE_FUNC( OnShowTrimHandlesDialog, "TrimHandles" );
	MESSAGE_FUNC_PARAMS( OnInputCompleted, "InputCompleted", pParams );

	MESSAGE_FUNC_INT( OnShowAddAttributeToAnimationSetDialog, "OnShowAddAttributeToAnimationSetDialog", hElement );

	MESSAGE_FUNC_PARAMS( OnOpenContextMenu, "OpenContextMenu", params );

	MESSAGE_FUNC( OnFaceModel, "OnFaceModel" );
	MESSAGE_FUNC( OnTeleportModel, "OnTeleportModel" );
	MESSAGE_FUNC( OnAddIllumPositionDag, "OnAddIllumPositionDag" );
	MESSAGE_FUNC( OnAddFireWeaponEffects, "OnAddFireWeaponEffects" );
	MESSAGE_FUNC_INT( OnAddLRFireWeaponEffects, "OnAddLRFireWeaponEffects", left );
	virtual void OnFileSelected( KeyValues *params ); // overriding CElementPropertiesTreeInternal::MESSAGE_FUNC_PARAMS( OnFileSelected )
	MESSAGE_FUNC( OnMoveCurrentCameraHere, "OnMoveCurrentCameraHere" );
	MESSAGE_FUNC( OnBakeStaticTransforms, "BakeStaticTransforms" );
	MESSAGE_FUNC_INT( OnAddTransformControlToAnimationSetDialog, "OnAddTransformControlToAnimationSetDialog", hElement );
	MESSAGE_FUNC_INT( OnCreateAnimationSet, "CreateAnimationSet", hElement );

	MESSAGE_FUNC( OnDumpLog, "OnDumpLog" );
	MESSAGE_FUNC( OnCreateParticleSystemInstance, "CreateParticleSystemInstance" );
	MESSAGE_FUNC( OnResetPhonemeMappings, "ResetPhonemeMappings" );
	MESSAGE_FUNC( OnImportHL2PhonemePresets, "ImportHL2PhonemePresets" );

	MESSAGE_FUNC( OnToggleShowMemoryUsage, "OnToggleShowMemoryUsage" );
	MESSAGE_FUNC( OnToggleShowUniqueID, "OnToggleShowUniqueID" );
	
	MESSAGE_FUNC_PARAMS( OnUserSettingsChanged, "OnUserSettingsChanged", message );

private:
	CDmeEditorAttributeInfo *CPropertiesContainer::GetDefaultEditorAttributeInfo( CDmAttribute *pAttribute );

	void GetSelectionElements( CUtlVector< CDmElement * > &list );

	void FilterLog( CDmeLog *pLog, float flSamplesPerSecond, int nSampleRadius );

	void PopulateMenuWithAnimationSets( vgui::Menu *pMenu, CDmeFilmClip *pFilmClip, const char *pMsgName, bool bAddItemForCreateNew );
	CAppUndoScopeGuard *FindOrAddAnimationSetFromParams( int hElement, CDmeAnimationSet *&pAnimSet, CDmeFilmClip *&pFilmClip, CDmeChannelsClip *&pChannelsClip, CDmeControlGroup *&pSelectionGroup );

	void ExportParticleSystemDefinitions( const char *pFullPath );
	void CollectParticleSystemDefinitions( CDmElement *pElement, CDmrElementArray< CDmeParticleSystemDefinition > &collection );

	MESSAGE_FUNC( OnShowRoot, "OnShowRoot" );
	MESSAGE_FUNC( OnShowUserSettings, "OnShowUserSettings" );
	MESSAGE_FUNC( OnToggleLines, "OnToggleLines" );
	MESSAGE_FUNC( OnToggleDrawAlternateRowColors, "OnToggleDrawAlternateRowColors" );
	MESSAGE_FUNC( OnFontSizeBigger, "OnFontSizeBigger" );
	MESSAGE_FUNC( OnFontSizeSmaller, "OnFontSizeSmaller" );
	MESSAGE_FUNC( OnToggleHideSubColumn, "OnToggleHideSubColumn" );

	DmElementHandle_t m_hContextParentElement;
	DmElementHandle_t m_hContextSelectedElement;
	CUtlString		  m_sContextAttributeName;

	vgui::DHANDLE< vgui::Menu >	m_hRootContextMenu;
	vgui::DHANDLE< vgui::Frame > m_hShowLogFilterDialog;
	vgui::DHANDLE< vgui::Frame > m_hLogGenerationDialog;

	void RefreshDrawingGridFromUserSettings();
	void RefreshDrawingAlternateRowColorsFromUserSettings();
	void RefreshHideTypeSubColumnFromUserSettings();
	void RefreshFontSizeFromUserSettings();
	void RefreshShowMemoryUsageFromUserSettings();
	void RefreshShowUniqueIDFromUserSettings();

};

#endif // PROPERTIESCONTAINER_H
