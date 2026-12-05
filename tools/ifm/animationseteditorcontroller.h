//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMATIONSETEDITORCONTROLLER_H
#define ANIMATIONSETEDITORCONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

#include "dme_controls/BaseAnimationSetEditorController.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "ipreviewchangedlistener.h"


struct LogPreview_t;
struct MDLSquenceLayer_t;

enum ChangeFlag_t
{
	CHANGE_FLAG_SET,
	CHANGE_FLAG_CLEAR,
	CHANGE_FLAG_TOGGLE,
};


class CAnimationSetEditor;
class CAnimationSetControl : public CBaseAnimationSetControl
{
public:
	CAnimationSetControl();

	virtual void ChangeAnimationSetClip( CDmeFilmClip *pFilmClip );
	virtual void OnControlsAddedOrRemoved();
	virtual void OnSliderRangeRemapped();

	bool AreMultipleTransformsSelected();
	void GetSelectedDagNodes( CUtlVector< CDmeDag* > &dagList );

	void GetSelectedControlGroups( CUtlVector< CDmeControlGroup * > &groupList ) const;
	bool ChangeSelectedControlGroupsVisible( ChangeFlag_t changeType );
	bool ChangeSelectedControlGroupsSelectable( ChangeFlag_t changeType );

	CUtlLinkedList< LogPreview_t* >& GetSelectedControlList();
	CUtlVector< LogPreview_t* >& GetFullControlList();

	// Selects an animation to import
	void SelectImportAnimation( CDmeAnimationList *pAnimationList, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFileName = NULL );

	// Imports a specific channels clip into the animation set
	void ImportAnimations( CDmeChannelsClip *pChannelsClip, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFilename = NULL );
	void ShowImportAnimationConfirmationDialog( CDmeChannelsClip *pChannelsClip, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFilename = NULL );

	void OnExportAnimation_FileSelected( KeyValues *kv );
	void OnImportAnimation_FileSelected( KeyValues *kv );

	void ExportAnimation( const char *pFileName, const char *pAnimName, const CUtlVector< CDmeChannel* > &channels, CDmeGameModel *pGameModel );

	void GetSelectedAnimationSets( CUtlVector< CDmeAnimationSet* > &animationSetList ) const;
	void GetAnimationSetScriptList( CUtlVector< CUtlString > &scriptList );
	void GetDagScriptList( CUtlVector< CUtlString > &scritpList );

	virtual RecordingState_t GetRecordingState() const;
	RecordingState_t GetPreviousRecordingState() const;
	void SetRecordingState( RecordingState_t state, bool updateSettings );

	void OnLoadRigScript_FileSelected( KeyValues *kv );
	bool RunScript( const char *pchFileName, CDmeAnimationSet *pAnimSet );
	bool RunScript( const CUtlBuffer &scriptBuffer, CDmeAnimationSet *pAnimSet );
	void SetOverrideParentOnDag( CDmeDag *pTargetDag, CDmeDag *pParentDag, bool bPosition, bool bRotation );
	void ToggleOverrideParentOnDag( CDmeDag *pTargetDag, bool bPosition, bool bRotation );
	void AttachSelectedTransformsToTarget( const CDmeDag *pTargetDag, const Vector& offset, bool bMaintainOffset );
	void MoveSelectedTransformsToTarget( CDmeDag *pTargetDag );
	void RemoveConstraintsFromSelectedDags();
	void BakeConstraintsOnSelectedDags();
	void ResetTransformPivot( bool bViewCenter );

	DmeTime_t GetHeadTimeInShotTime() const;


	void ImportSequence( CUtlVector< KeyValues * > &importData, DmeTime_t &importDuration, const char *pSequenceName, const CUtlVector< float > *pPoseParameters = NULL, const CUtlVector< MDLSquenceLayer_t > *pLayers = NULL, bool bRootMotion = true );

	// moved from CAnimSetAttributeSliderPanel
	void PerformRecomputePreview();

	virtual void ProceduralPreset_UpdateCrossfade( AttributeDict_t *values, int nPresetType );

	// from CViewPortArea:
	LogPreview_t			*GetPrimaryTransformContext();
	CDmeTransformControl	*GetMostRecentlySelectedTransformControl();

	// from C3DMoveTransformTool:
	void		UpdateTransforms( bool bForceAll, bool bInitialAndCurrent );
	void		SelectTransform( LogPreview_t *pTransform, ESelectionMode selectMode );

	void	ComputeContextsAncestorBeingManipulated();
	bool	AreAnyControlsForOperatorsSelected( const CUtlVector< CDmeOperator * > &operatorList ) const;

protected:

	virtual void GetAnimatedPresetTimeParameters( DmeTime_t &tHead, DmeTime_t &tStart, DmeTime_t &tEnd );

	virtual void FireControlSelectionChangedListeners();
	virtual void FireRebuildControlHierarchyListeners();

	virtual SelectionInfo_t *FindSelectionInfoForControl( const CDmElement *pControl );

	void GetControlsForAnimSet( CDmeAnimationSet *pAnimSet, CUtlVector< LogPreview_t* > &list, bool bTransformOnly );

	int BuildVisibleChannelList( CUtlVector< CDmeChannel* > &channels, CDmeAnimationSet *pAnimSet );
	int BuildFullChannelList   ( CUtlVector< CDmeChannel* > &channels, CDmeAnimationSet *pAnimSet );
	
	void GetSelectedControlGroups_R( CDmeControlGroup *pControlGroup, CUtlVector< CDmeControlGroup * > &groupList ) const;

	RecordingState_t					m_RecordingState;
	RecordingState_t					m_PreviousRecordingState;
	bool								m_bRequestedRebuildHierarchy;

	CUtlVector< LogPreview_t* >			m_FullControlList;

	// from CViewPortArea:
	bool	AreAnyAncestorsInList( CUtlLinkedList< LogPreview_t* >& fullList, int checkIndex ) const;
};

#endif // ANIMATIONSETEDITORCONTROLLER_H
