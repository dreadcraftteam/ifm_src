//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmepackoperators.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmeexpressionoperator.h"
#include "movieobjects/dmetransformcontrol.h"
#include "moviedoc.h"
#include "studio.h"
#include "datacache/idatacache.h"
#include "datacache/imdlcache.h"
#include "tier3/tier3.h"
#include "iscenetokenprocessor.h"
#include "engine/ivmodelinfo.h"
#include "moviemaker.h"
#include "DmePuppet.h"
#include "bone_setup.h"
#include "toolframework/ienginetool.h"
#include "toolutils/enginetools_int.h"
#include "vstdlib/random.h"
#include "tier3/scenetokenprocessor.h"
#include "sfmobjects/flexcontrolbuilder.h"
#include "sfm_utils.h"
#include "dmegameparticlesystem.h"
#include "tier1/fmtstr.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "createsfmanimation.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ANIMATION_SET_DEFAULT_GROUP_MAPPING_FILE	"cfg/SFM_DefaultAnimationGroups.txt"


void CleanupModelName( char *pOutStr, int nOutLen, const char *pModelName );

static void DeleteChannelsDrivingElement( CDmElement *pElement, bool bRemoveControls )
{
	CUtlVector< CDmeChannel* > channels( 0, 4 );
	FindAncestorsReferencingElement( pElement, channels );

	int nChannels = channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = channels[ i ];

		// we can have multiple channelsclips owning a channel if the clip has been split
		CUtlVector< CDmeChannelsClip* > channelsclips( 0, 2 );
		FindAncestorsReferencingElement( pChannel, channelsclips );
		int nChannelsClips = channelsclips.Count();
		for ( int j = 0; j < nChannelsClips; ++j )
		{
			CDmeChannelsClip *pChannelsClip = channelsclips[ j ];
			if ( !pChannelsClip )
				continue;

			pChannelsClip->RemoveChannel( pChannel );
		}

		if ( bRemoveControls )
		{
			CDmElement *pFromElement = pChannel->GetFromElement();
			CDmeAnimationSet *pAnimSet = FindAncestorReferencingElement< CDmeAnimationSet >( pFromElement );
			if ( pAnimSet )
			{
				pAnimSet->RemoveControl( pFromElement );
			}
		}

		DestroyElement( pChannel, TD_DEEP ); // delete channel, loglayers, and logs, but not from/to elements

	}
}


static void RenameChannelsDrivingTransform( CDmeTransform *pTransform, int nOldBoneIndex, int nNewBoneIndex )
{
	CUtlVector< CDmeChannel* > channels( 0, 4 );
	FindAncestorsReferencingElement( pTransform, channels );

	int nChannels = channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = channels[ i ];
		char oldname[ 256 ];
		V_strncpy( oldname, pChannel->GetName(), sizeof( oldname ) );
		char *pTemp = V_strrchr( oldname, ' ' );
		if ( !pTemp || *pTemp == '\0' )
			continue;

		*pTemp++ = '\0'; // break string into prefix and bone index

		Assert( V_atoi( pTemp ) == nOldBoneIndex );
		char newname[ 256 ];
		V_snprintf( newname, sizeof( newname ), "%s %d", oldname, nNewBoneIndex );
		pChannel->SetName( newname );
	}
}


static void DeleteBone( CDmeGameModel *pGameModel, int bi )
{
	CDmeTransform *pTransform = pGameModel->GetBone( bi );
	DeleteChannelsDrivingElement( pTransform, true );
	CDmeDag *pDag = FindAncestorReferencingElement< CDmeDag >( pTransform );
	Assert( pDag );
	if ( !pDag )
		return;

	RemoveDagFromParents( pDag );
	DeleteChannelsDrivingElement( pDag, false );
	DestroyElement( pDag, TD_SHALLOW ); // delete dag and transform
}

void AddBoneFromStudioHdr( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, CDmeFilmClip *pShot, CDmeChannelsClip *pChannelsClip, int bi )
{
	studiohdr_t *pHdr = pGameModel->GetStudioHdr();

	pGameModel->AddBones( pHdr, bi, 1 );

	CreateChannelsAndControlsForBone( pAnimationSet, pGameModel, pShot, pChannelsClip, bi );
}


void CreateChannelsAndControlsForBone( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, CDmeFilmClip *pShot, CDmeChannelsClip *pChannelsClip, int bi )
{
	studiohdr_t *pHdr = pGameModel->GetStudioHdr();

	// Add the control to the controls group
	SetupBoneTransform( pChannelsClip, pChannelsClip, pAnimationSet, pGameModel, pHdr, bi, false );
}


//-----------------------------------------------------------------------------
// Removes controls and associated channels from an animation set which are for
// bones that are procedurally updated.
//-----------------------------------------------------------------------------
void RemoveProcduralBoneControls( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel )
{
	CStudioHdr studioHdr( pGameModel->GetStudioHdr() );
	if ( !studioHdr.IsValid() )
		return;

	int nNumbones = pGameModel->NumBones();
	for ( int iBone = 0; iBone < nNumbones; ++iBone )
	{
		if ( studioHdr.boneFlags( iBone ) & BONE_ALWAYS_PROCEDURAL )
		{			
			CDmeTransform *pTransform = pGameModel->GetBone( iBone );
			if ( pTransform )
			{
				DeleteChannelsDrivingElement( pTransform, true );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Reattaches joint transforms to a model
//-----------------------------------------------------------------------------
void ReattachJointControls( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, CDmeFilmClip *pShot, CDmeChannelsClip *pChannelsClip )
{
	int nPreviousBoneCount = (int)pGameModel->NumBones();

	CStudioHdr studioHdr( pGameModel->GetStudioHdr() );
	if ( !studioHdr.IsValid() )
		return;

	int nCurrentBoneCount = studioHdr.numbones();

	DmElementHandle_t *bones = ( DmElementHandle_t* )_alloca( nCurrentBoneCount * sizeof( DmElementHandle_t ) );
	for ( int i = 0; i < nCurrentBoneCount; ++i )
	{
		bones[ i ] = DMELEMENT_HANDLE_INVALID;
	}

	for ( int i = 0; i < nPreviousBoneCount; ++i )
	{
		CDmeTransform *pTransform = pGameModel->GetBone( i );
		if ( !pTransform )
			continue;

		const char *pTransformName = pTransform->GetName();

		// TODO - replace sscanf_s with something more fault tolerant
		// for example, what happens if the transform name has extra spaces, like "my model_bone 0 (left eye)"

		int nOldBoneIndex;
		char prefix[ 64 ];
		char bonename[ 64 ];
		int nArgsRead = sscanf_s( pTransformName, "%s %d (%s)", prefix, sizeof( prefix ), &nOldBoneIndex, bonename, sizeof( bonename ) );
		if ( nArgsRead != 3 )
		{
			Warning( "Unable to parse transform name %s into bone index and bone name\n", pTransformName );
			DeleteBone( pGameModel, i );
			continue;
		}
		int nLen = V_strlen( bonename );
		Assert( bonename[ nLen - 1 ] == ')' );
		if ( bonename[ nLen - 1 ] == ')' )
		{
			bonename[ nLen - 1 ] = '\0';
		}

		int nNewBoneIndex = Studio_BoneIndexByName( &studioHdr, bonename );
		if ( nNewBoneIndex < 0 )
		{
			Msg( "Transform %s removed\n", pTransformName );
			DeleteBone( pGameModel, i );
			continue;
		}

		CDmeTransform *pParentTransform = GetParentTransform( pTransform );
		if ( !pParentTransform )
		{
			// This will occur if a bone has been re-parented in the model and the parent of the bone has been removed,
			// we are not currently supporting maintaining animation data through re-parenting so treat the bone as if
			// it has been re-named and just delete the existing one and recreate a new one from the model.
			Warning( "Unable to find parent transform for existing bone %s, bone will be re-created from model\n", pTransformName );
			DeleteBone( pGameModel, i );
			continue;
		}

		// bone found
		Assert( i == nOldBoneIndex );
		bones[ nNewBoneIndex ] = pTransform->GetHandle();

		if ( nOldBoneIndex != nNewBoneIndex )
		{
			Msg( "Transform %s renamed to", pTransformName );

			char newTransformName[ 256 ];
			V_snprintf( newTransformName, sizeof( newTransformName ), "%s %d (%s)", prefix, nNewBoneIndex, bonename );
			pTransform->SetName( newTransformName );

			Msg( "%s\n", newTransformName );

			RenameChannelsDrivingTransform( pTransform, nOldBoneIndex, nNewBoneIndex );
		}

		int nNewParent = studioHdr.pBone( nNewBoneIndex )->parent;


		bool bRoot = pParentTransform == pGameModel->GetTransform();
		if ( bRoot && nNewParent < 0 )
		{
			Assert( pParentTransform == pGameModel->GetTransform() );
		}
		else if ( bRoot || nNewParent < 0 || bones[ nNewParent ] != pParentTransform->GetHandle() )
		{
			Warning( "Reparenting currently unsupported: transform %s reparented from transform %s to transform %d\n", pTransformName, pParentTransform->GetName(), nNewParent );
			continue;
		}
	}

	// Create channels to attach to the channels clip
	pGameModel->RemoveAllBones();
	for ( int i = 0; i < nCurrentBoneCount; ++i )
	{
		if ( bones[ i ] != DMELEMENT_HANDLE_INVALID )
		{
			pGameModel->AddBone( GetElement< CDmeTransform >( bones[ i ] ) );
			if ( pAnimationSet )
			{
				CreateChannelsAndControlsForBone( pAnimationSet, pGameModel, pShot, pChannelsClip, i );
			}
		}
		else
		{
			AddBoneFromStudioHdr( pAnimationSet, pGameModel, pShot, pChannelsClip, i );
		}
	}

	if ( pAnimationSet )
	{
		pAnimationSet->UpdateTransformDefaults();
	}
}


//-----------------------------------------------------------------------------
// Finds a channels clip targetting the game model
//-----------------------------------------------------------------------------
static CDmeChannelsClip* FindClipTargetingGameModel( CDmeFilmClip *pClip, CDmeGameModel *pTargetModel )
{
	CDmAttribute *pTargetFlexes = pTargetModel->GetAttribute( "flexWeights" );
	if ( !pTargetFlexes )
		return NULL;

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int i = 0; i < nChannels; ++i )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
				if ( !pChannel )
					continue;

				CDmElement *pToElement = pChannel->GetToElement();

				if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pToElement ) )
				{
					if ( pGameModel == pTargetModel )
						return pChannelsClip;
					continue;
				}

				if ( CDmeTransform *pTransform = CastElement< CDmeTransform >( pToElement ) )
				{
					if ( pTransform == pTargetModel->GetTransform() )
						return pChannelsClip;
					if ( pTargetModel->FindBone( pTransform ) >= 0 )
						return pChannelsClip;
					continue;
				}

				if ( CDmeGlobalFlexControllerOperator *pOp = CastElement< CDmeGlobalFlexControllerOperator >( pToElement ) )
				{
					// Now see if it's targeting the game model
					if ( pOp->m_gameModel != pTargetModel )
						continue;

					if ( g_pDataModel->GetAttribute( pOp->m_ToAttributeHandle ) != pTargetFlexes )
						continue;

					// Found the one targeting this flex index on the gameModel!!!
					return pChannelsClip;
				}
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Remove all control groups and rebuild them from the defaults
//-----------------------------------------------------------------------------
void RebuildControlGroupsForAnimationSet( CDmeAnimationSet* pAnimationSet )
{
	CDmeControlGroup *pControlGroup = pAnimationSet->GetRootControlGroup();
	if ( pControlGroup )
	{
		pControlGroup->RemoveAllChildrenAndControls();
		BuildGroupMappings( pAnimationSet );
	}
}


//-----------------------------------------------------------------------------
// Used when a model changes and needs animation sets reattached to it
//-----------------------------------------------------------------------------
void ReattachAnimationSetToGameModel( CDmeAnimationSet* pAnimationSet, CDmeFilmClip *pClip )
{
	// FIXME: Hack! Get the game model from the animation set
	// This is a hack because the animation set can have more than 1 game model eventually
	CDmeGameModel *pGameModel = pAnimationSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !pGameModel )
	{
		Warning( "Could not find game model associated with animation set %s!\n", pAnimationSet->GetName() );
		return;
	}

	// Finds a channels clip under the film clip targetting the game model
	CDmeChannelsClip *pChannelsClip = FindClipTargetingGameModel( pClip, pGameModel );
	if ( !pChannelsClip )
	{
		Warning( "Could not find channels clip associated with animation set %s!\n", pAnimationSet->GetName() );
		return;
	}

	// Does everything associated with building facial controls on a model
	CDmeFilmClip *pMovie = g_pMovieMaker->GetDocument()->GetCurrentMovie();
	CFlexControlBuilder builder;
	builder.CreateAnimationSetControls( pMovie, pAnimationSet, pGameModel, pClip, pChannelsClip, true );

	// Does everything associated with joint transform controls on a model
	ReattachJointControls( pAnimationSet, pGameModel, pClip, pChannelsClip );

	// Remove any controls for procedural bones from the animation set
	if ( pGameModel->ShouldEvaluateProceduralBones() == true )
	{
		RemoveProcduralBoneControls( pAnimationSet, pGameModel );
	}

	// Rebuilds the group mappings
	BuildGroupMappings( pAnimationSet );
}


CDmeAnimationSet *CreateAnimationSetForModel( CMovieDoc *doc, const char *animationSetName,
											  CDmeGameModel *pGameModel, CDmeFilmClip *clip,
											  bool bAttachToGameRecording )
{
	Assert( animationSetName );
	Assert( doc );
	Assert( pGameModel );
	Assert( clip );

	const char *modelname = pGameModel->GetModelName();
	studiohdr_t *hdr = pGameModel->GetStudioHdr();
	if ( !hdr )
	{
		Msg( "CAnimationSetEditor::CreateAnimationSetForModel: unable to get studiohdr_t for model %s\n", modelname );
		return NULL;
	}

	if ( hdr->numflexcontrollers == 0 )
	{
		Warning( "CAnimationSetEditor::CreateAnimationSetForModel: model has no facial animation model %s [%s]\n", modelname, hdr->name );
	}

	if ( !bAttachToGameRecording )
	{
		// FIXME: Is this correct, to check if it's already in the list???
		CDmeDag *pScene = clip->GetScene( true );
		CDmeDag *pParentDag = pScene->FindOrAddChild( animationSetName );
		if ( pParentDag->FindChild( pGameModel ) == -1 )
		{
			pParentDag->AddChild( pGameModel );
		}
	}

	CDmeFilmClip *pMovie = doc->GetCurrentMovie();
	CDmeAnimationSet *pAnimationSet = CreateAnimationSet( pMovie, clip, pGameModel, animationSetName, bAttachToGameRecording, doc->GetSharedPresetGroupSettings() );

	if ( pAnimationSet )
	{
		clip->GetAnimationSets().AddToTail( pAnimationSet );
	}

	return pAnimationSet;
}


CDmeAnimationSet *CreateAnimationSet( CDmeFilmClip *pClip, const char *pSetName, CDmeGameParticleSystem *pParticleSystem )
{
	if ( !pClip || !pParticleSystem )
		return NULL;

	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeControlGroup *pGroup = NULL;
	CDmeAnimationSet *pAnimationSet = CreateEmptyAnimationSet( pClip, pSetName, &pChannelsClip, &pGroup );

	CDmeChannelsClip *pSrcChannelsClip = NULL;
	CDmeChannel *pChannel = FindChannelTargetingElement( pClip, pParticleSystem, "simulationTime", &pSrcChannelsClip );
	if ( pChannel && pSrcChannelsClip )
	{
// 		RetimeLogData( pSrcChannelsClip, pChannelsClip, pChannel->GetLog() );
		pSrcChannelsClip->GetTimeFrame()->CopyAttributesTo( pChannelsClip->GetTimeFrame() );
	}

	// Associate this animation set with a specific camera
	pAnimationSet->SetValue( "particle system", pParticleSystem );

	AddTransformControlsToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pParticleSystem->GetTransform(), "transform" );
	int nControlPoints = pParticleSystem->GetChildCount();
	for ( int i = 0; i < nControlPoints; ++i )
	{
		CDmeDag *pControlPoint = pParticleSystem->GetChild( i );
		if ( !pControlPoint )
			continue;

		AddTransformControlsToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pControlPoint->GetTransform(), pControlPoint->GetName() );
	}

	return pAnimationSet;
}


CDmeAnimationSet *CreateModelAnimationSet( CDmeFilmClip *pClip, const char *pSetName, const char *pModelName,  
	CDmeGameModel *pGameModel, bool bAttachToGameRecording, bool bCreateAtCamera )
{
	if ( !pClip )
		return NULL;

	Assert(  g_pMovieMaker );
	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return NULL;

	CDmeFilmClip *active = doc->GetCurrentMovie();
	if ( !active )
		return NULL;

	if ( !pGameModel )
	{
		char pRelativeName[MAX_PATH];
		Q_snprintf( pRelativeName, sizeof(pRelativeName), "models/%s", pModelName );

		// Find the hdr
		enginetools->PrecacheModel( pRelativeName );
		const model_t *model = modelinfoclient->FindOrLoadModel( pRelativeName );
		if ( model == NULL )
		{
			Msg( "CAnimationSetEditor::CreateAnimationSet: unable to find model %s\n", pRelativeName );
			return NULL;
		}

		studiohdr_t *hdr = modelinfoclient->GetStudiomodel( model );
		if ( !hdr )
		{
			Msg( "CAnimationSetEditor::CreateAnimationSet: unable to get studiohdr_t for model %s\n", pRelativeName );
			return NULL;
		}

		doc->CreateEditorCameraForShot( pClip );

		char basename[ 256 ];
		Q_FileBase( pModelName, basename, sizeof( basename ) );
		pGameModel = doc->CreateEditorGameModel( pClip, hdr, basename, pRelativeName, bCreateAtCamera );
	}

	Assert( pGameModel );

	if ( pGameModel )
	{
		// Create default animation set with all of the various controls, etc.
		return CreateAnimationSetForModel( doc, pSetName, pGameModel, pClip, bAttachToGameRecording );
	}
	return NULL;
}

CDmeAnimationSet *CreateAndNameAnimationSet( CDmeFilmClip *pClip, CDmeDag *pTarget )
{
	const char *pModelName = pTarget->GetName();
	if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pTarget ) )
	{
		pModelName = pGameModel->GetModelName();
	}

	char animSetNameBase[512];
	Q_FileBase( pModelName, animSetNameBase, sizeof( animSetNameBase ) );

	int nIndex = GenerateUniqueNameIndex( animSetNameBase, pClip->GetAnimationSets().Get(), 1 );
	CFmtStr animSetName( ( nIndex == 1 ) ? "%s" : "%s%d", animSetNameBase, nIndex );

	CDmeAnimationSet *pAnimSet = NULL;
	if ( CDmeCamera *pCamera = CastElement< CDmeCamera >( pTarget ) )
	{
		pAnimSet = CreateAnimationSet( pClip, animSetName, pCamera );
		pClip->GetAnimationSets().AddToTail( pAnimSet );
	}
	else if ( CDmeProjectedLight *pLight = CastElement< CDmeProjectedLight >( pTarget ) )
	{
		pAnimSet = CreateAnimationSet( pClip, animSetName, pLight );
		pClip->GetAnimationSets().AddToTail( pAnimSet );
	}
	else if ( CDmeGameParticleSystem *pParticleSystem = CastElement< CDmeGameParticleSystem >( pTarget ) )
	{
		pAnimSet = CreateAnimationSet( pClip, animSetName, pParticleSystem );
		pClip->GetAnimationSets().AddToTail( pAnimSet );
	}
	else if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pTarget ) )
	{
		pAnimSet = CreateModelAnimationSet( pClip, animSetName, "", pGameModel, true, false );
	}

	return pAnimSet;
}


void BakeProceduralBones( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel )
{
	CUndoScopeGuard	undoSG( "Bake procedural bones" );

	struct ProceduralBoneBakeData_t
	{
		int							nBoneIndex;
		CUtlVector< DmeTime_t >		sampleTimes;
		CUtlVector< Vector >		samplePositions;
		CUtlVector< Quaternion >	sampleOrientations;
	};

	if ( ( pAnimationSet == NULL ) || ( pGameModel == NULL ) )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	CDmeFilmClip *pShot = FindFilmClipContainingDag( pGameModel );
	CDmePuppet *pPuppet = pDoc->FindPuppetFromGameModel( pGameModel );
	CDmeChannelsClip *pChannelsClip = FindChannelsClip( pAnimationSet );

	if ( ( pMovie == NULL ) || ( pShot == NULL ) || ( pPuppet == NULL ) || ( pChannelsClip == NULL ) )
		return;

	CStudioHdr studioHdr( pGameModel->GetStudioHdr() );
	if ( !studioHdr.IsValid() )
		return;

	// Compute the time range for which samples will be generated, this is the intersection of the
	// time of the shot plus 5 seconds on each end and the time frame of the channels clip.
	DmeFramerate_t frameRate = pDoc->GetFrameRate();
	DmeTime_t shotBorderTime = DmeTime_t( 5.0f );
	DmeTime_t clipStartTime = pShot->FromChildMediaTime( pChannelsClip->GetStartTime(), false );
	DmeTime_t clipEndTime = pShot->FromChildMediaTime( pChannelsClip->GetEndTime(), false );
	DmeTime_t startTime = MAX( pShot->GetStartTime() - shotBorderTime, clipStartTime );
	DmeTime_t endTime = MIN( pShot->GetEndTime() + shotBorderTime, clipEndTime );

	// Compute an approximate number of samples which will be stored, this is used 
	// to pre-allocate the sample storage arrays so that they are not dynamically resized.
	int nAproxNumSamples = ( ( endTime - startTime ) / frameRate.GetTimePerFrame() ) + 4;

	// The only part of this operation which should 
	// be undoable is the final update of the log.
	CDisableUndoScopeGuard disableUndoSg;

	// Iterate through all of the bones in the model, for the procedural bones an an entry to the procedural bone
	// data array where the data generated by the procedural bone calculations will be held. For normal animated 
	// bones find the operators that the associated dag node is dependent on and add them to a list of operators 
	// and channels that will need to be evaluated in order to get the correct values for the procedural bones.
	CUtlVector< ProceduralBoneBakeData_t > proceduralBoneData( 0, 32 );
	CUtlVector< CDmeOperator* > dagOperatorList( 0, 32 );
	CUtlVector< CDmeChannel* > channelList( 0, 128 );
	CUtlVector< CDmeOperator* > operatorList( 0, 32 );
		
	int nNumbones = pGameModel->NumBones();
	for ( int iBone = 0; iBone < nNumbones; ++iBone )
	{
		if ( studioHdr.boneFlags( iBone ) & BONE_ALWAYS_PROCEDURAL )
		{		
			int index = proceduralBoneData.AddToTail();
			ProceduralBoneBakeData_t &newEntry = proceduralBoneData[ index ];
			newEntry.nBoneIndex = iBone;
			newEntry.sampleTimes.EnsureCapacity( nAproxNumSamples );
			newEntry.samplePositions.EnsureCapacity( nAproxNumSamples );
			newEntry.sampleOrientations.EnsureCapacity( nAproxNumSamples );
		}
		else
		{
			CDmeTransform *pTransform = pGameModel->GetBone( iBone );
			CDmeDag *pDag = FindAncestorReferencingElement< CDmeDag >( pTransform );

			// Find all of the operators the bone is dependent on
			dagOperatorList.RemoveAll();
			pDag->FindRelevantOperators( dagOperatorList );

			// Split the operators into channels and general operators 
			// and add them to the combine list for the whole model.
			int nDagOperators = dagOperatorList.Count();
			for ( int iOperator = 0; iOperator < nDagOperators; ++iOperator )
			{
				CDmeOperator *pOperator = dagOperatorList[ iOperator ];
				CDmeChannel *pChannel = CastElement< CDmeChannel >( pOperator );

				if ( ( pChannel ) && ( channelList.Find( pChannel ) == channelList.InvalidIndex() ) )
				{
					channelList.AddToTail( pChannel );
				}
				else if ( ( pOperator ) && ( operatorList.Find( pOperator ) == operatorList.InvalidIndex() ) )
				{
					operatorList.AddToTail( pOperator );
				}
			}			
		}
	}

	// Build a clip stack for the animation set's channels clip
	DmeClipStack_t animSetClipStack;
	pChannelsClip->BuildClipStack( &animSetClipStack, pMovie, pShot );

	// Build a clip stack for each channel in the list and save the current time of each of the channels.
	CUtlVector< DmeClipStack_t > channelClipStackList;
	CUtlVector< DmeTime_t > channelOriginalTimeList;
	BuildClipStackList( channelList, channelClipStackList, channelOriginalTimeList, pMovie, pShot );

	// Clear the jiggle bone state so that the current
	// state does not interfere with the baked values.
	pPuppet->ResetJiggleBoneState();

	DmeTime_t sampleTime = startTime;
	while ( sampleTime <= endTime )
	{
		DmeTime_t localTime = animSetClipStack.ToChildMediaTime( sampleTime, false );
		PlayChannelsAtTime( sampleTime, channelList, operatorList, channelClipStackList, true );

		// Run the bone setup so that the procedural bones are calculated
		pPuppet->EvaluateBones( MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, sampleTime );

		int nNumProceduralBones = proceduralBoneData.Count();
		for ( int iProcBone = 0; iProcBone < nNumProceduralBones; ++iProcBone )
		{
			ProceduralBoneBakeData_t& procBone = proceduralBoneData[ iProcBone ];
			const matrix3x4_t &boneWorldMatrix = pPuppet->GetBone( procBone.nBoneIndex );
			mstudiobone_t *pBone = studioHdr.pBone( procBone.nBoneIndex );
			
			matrix3x4_t parentMatrix;
			SetIdentityMatrix( parentMatrix );
			if ( pBone->parent != -1 )
			{
				parentMatrix = pPuppet->GetBone( pBone->parent );
			}

			matrix3x4_t localMatrix = boneWorldMatrix;
			matrix3x4_t invParentMatrix;
			MatrixInvert( parentMatrix, invParentMatrix );
			ConcatTransforms( invParentMatrix, boneWorldMatrix, localMatrix );

			Vector pos;
			Quaternion rot;
			MatrixPosition( localMatrix, pos );
			MatrixQuaternion( localMatrix, rot );
			
			procBone.sampleTimes.AddToTail( localTime );
			procBone.samplePositions.AddToTail( pos );
			procBone.sampleOrientations.AddToTail( rot );
		}
		
		// There should be exactly one sample at the last time even if it is not on frame, so the 
		// sample time is clamped to the end time below, but if it is already at the end time stop.
		if ( sampleTime >= endTime )
			break;

		sampleTime = MIN( sampleTime.TimeAtNextFrame( frameRate ), endTime );
	}

	// Restore all of the channels to the original times so that this operation does not have side effects.
	PlayChannelsAtLocalTimes( channelOriginalTimeList, channelList, operatorList, false );


	{
		CEnableUndoScopeGuard enableUndoSG;
	
		// Disable procedural bone evaluation
		pGameModel->SetEvaluateProceduralBones( false );

		int nNumProceduralBones = proceduralBoneData.Count();
		for ( int iProcBone = 0; iProcBone < nNumProceduralBones; ++iProcBone )
		{
			ProceduralBoneBakeData_t& procBone = proceduralBoneData[ iProcBone ];
			
			CDmeTransform *pTransform = pGameModel->GetBone( procBone.nBoneIndex );
			mstudiobone_t *pBone = studioHdr.pBone( procBone.nBoneIndex );

			// Create the transform channels for the bone if they do not exist
			CreateTransformChannels( pTransform, pBone->pszName(), pChannelsClip );

			CDmeChannel *pPosChannel = FindChannelTargetingTransform( pChannelsClip, pTransform, CONTROL_TYPE_POSITION );
			CDmeChannel *pRotChannel = FindChannelTargetingTransform( pChannelsClip, pTransform, CONTROL_TYPE_ORIENTATION );
			Assert( pPosChannel );
			Assert( pRotChannel );

			if ( pPosChannel )
			{
				CDmeLog *pPosLog = pPosChannel->GetLog();
				if ( pPosLog )
				{				
					CDmeTypedLogLayer< Vector > *pPosLayer = CastElement< CDmeTypedLogLayer< Vector > >( pPosLog->GetLayer( 0 ) );
					if ( pPosLayer )
					{
						pPosLayer->SetAllKeys( procBone.sampleTimes, procBone.samplePositions );
						pPosLog->RemoveRedundantKeys( false );
					}
				}
			}

			if ( pRotChannel )
			{
				CDmeLog *pRotLog = pRotChannel->GetLog();
				if ( pRotLog )
				{
					CDmeTypedLogLayer< Quaternion > *pRotLayer = CastElement< CDmeTypedLogLayer< Quaternion > >( pRotLog->GetLayer( 0 ) );
					if ( pRotLayer )
					{
						pRotLayer->SetAllKeys( procBone.sampleTimes, procBone.sampleOrientations );
						pRotLog->RemoveRedundantKeys( false );
					}
				}
			}

			// Add the control to the controls group
			SetupBoneTransform( pChannelsClip, pChannelsClip, pAnimationSet, pGameModel, studioHdr, procBone.nBoneIndex, true );
		}

		// Rebuilds the group mappings
		BuildGroupMappings( pAnimationSet );
	}
}


void EnableProceduralBones( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel )
{
	CUndoScopeGuard	undoSG( "Enable procedural bones" );

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	CDmeFilmClip *pShot = FindFilmClipContainingDag( pGameModel );

	if  ( ( pAnimationSet == NULL ) || ( pGameModel == NULL ) || ( pDoc == NULL ) || ( pShot == NULL ) )
		return;

	CStudioHdr studioHdr( pGameModel->GetStudioHdr() );
	if ( !studioHdr.IsValid() )
		return;
	

	int nNumbones = pGameModel->NumBones();
	for ( int iBone = 0; iBone < nNumbones; ++iBone )
	{
		if ( studioHdr.boneFlags( iBone ) & BONE_ALWAYS_PROCEDURAL )
		{		
			CDmeTransform *pTransform = pGameModel->GetBone( iBone );

			CUtlVector< CDmeChannel * > channelList;
			FindAncestorsReferencingElement( pTransform, channelList );

			int nNumChannels = channelList.Count();
			for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
			{
				CDmeChannel *pChannel = channelList[ iChannel ];
				if ( pChannel == NULL )
					continue;
				
				// Remove the control for the channel from the animation set 
				CDmElement *pControl = pChannel->GetFromElement();
				pAnimationSet->RemoveControl( pControl );

				// Remove the channel from any channels clips it may be in
				CUtlVector< CDmeChannelsClip * > clipList;
				FindAncestorsReferencingElement( pChannel, clipList );
				
				int nNumClips = clipList.Count();
				for ( int iClip = 0; iClip < nNumClips; ++iClip )
				{
					CDmeChannelsClip *pClip = clipList[ iClip ];
					if ( pClip )
					{
						pClip->RemoveChannel( pChannel );
					}
				}

				// Destroy the channel
				DestroyElement( pChannel );
			}

			// Reset the bone to its default position and orientation, if this is not done the 
			// jiggle bone default will be set based on the current state instead of the default.
			mstudiobone_t *pBone = studioHdr.pBone( iBone );
			pTransform->SetPosition( pBone->pos );
			pTransform->SetOrientation( pBone->rot );
		}
	}

	// Clear the jiggle bone state to make sure everything is properly re-initalized.
	CDmePuppet *pPuppet = pDoc->FindPuppetFromGameModel( pGameModel );
	if ( pPuppet )
	{
		pPuppet->ResetJiggleBoneState();
	}


	pGameModel->SetEvaluateProceduralBones( true );
}


struct SliderSetting_t
{
	float value;
	float weight;
};

class CSliderSettings
{
public:
	CSliderSettings() {}
	CSliderSettings( const CSliderSettings& src )
	{
		values = src.values;
	}
	CUtlVector< SliderSetting_t >	values;
};

class CHL2Expressions
{
public:
	CUtlVector< CUtlString >			m_flexMap;
	CUtlDict< CSliderSettings, int >	m_flexSettings;
};

static LocalFlexController_t FindFlexController( studiohdr_t *hdr, const char *name )
{
	LocalFlexController_t c = (LocalFlexController_t)hdr->numflexcontrollers;
	for ( LocalFlexController_t i = LocalFlexController_t(0); i < c; ++i )
	{
		const char *ctrlName = hdr->pFlexcontroller( i )->pszName();
		if ( !Q_stricmp( ctrlName, name ) )
			return i;
	}
	return LocalFlexController_t(-1);
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *inpath - 
//-----------------------------------------------------------------------------
static bool LoadHL2ExpressionClass( studiohdr_t *hdr, const char *inpath, CHL2Expressions& expressions )
{
	ISceneTokenProcessor *parser = GetTokenProcessor();

	char filename[ 512 ];
	Q_strncpy( filename, inpath, sizeof( filename ) );

	Msg( "Loading expressions from %s\n", filename );

	// Import actual data
	CUtlBuffer buf;
	if ( !g_pFileSystem->ReadFile( filename, "GAME", buf ) )
	{
		Msg( "Unable to read phoneme file '%s'\n", filename );
		return false;
	}

	SetTokenProcessorBuffer( (const char *)buf.Base() );

	bool bHasWeighting = false;

	while ( true )
	{
		parser->GetToken( true );
		if ( Q_strlen( parser->CurrentToken() ) <= 0 )
		{
			break;
		}

		if ( !Q_stricmp( parser->CurrentToken(), "$keys" ) )
		{
			// Parse everything on line into mapping vector which enumerates all of the relevant facial sliders
			while ( parser->TokenAvailable() )
			{
				parser->GetToken( false );

				CUtlString s;
				s = parser->CurrentToken();
				expressions.m_flexMap.AddToTail( s );
			}
		}
		else if ( !Q_stricmp( parser->CurrentToken(), "$group" ) )
		{
			// name
			parser->GetToken( false );
			while ( parser->TokenAvailable() )
			{
				parser->GetToken( false );
				parser->GetToken( false );
			}
		}
		else if ( !Q_stricmp( parser->CurrentToken(), "$groupname" ) )
		{
			// name
			parser->GetToken( false );
			// description
			parser->GetToken( false );
		}
		else if ( !Q_stricmp( parser->CurrentToken(), "$hasweighting" ) )
		{
			bHasWeighting = true;
		}
		else
		{
			char name[ 256 ];
			int index;

			Q_strncpy( name, parser->CurrentToken(), sizeof( name ) );

			CSliderSettings ss;

			// phoneme index
			parser->GetToken( false );
			if ( parser->CurrentToken()[ 1 ] == 'x' )
			{
				sscanf( &parser->CurrentToken()[ 2 ], "%x", &index );
			}
			else
			{
				index = (int)parser->CurrentToken()[ 0 ];
			}

			// key values
			for (int i = 0; i < expressions.m_flexMap.Count(); i++)
			{
				SliderSetting_t setting;

				parser->GetToken( false );

				setting.value = Q_atof( parser->CurrentToken() );

				LocalFlexController_t flexControllerIndex = FindFlexController( hdr, expressions.m_flexMap[ i ].Get() );
				if ( flexControllerIndex != -1 )
				{
					mstudioflexcontroller_t *pflex = hdr->pFlexcontroller( flexControllerIndex );
					// Rescale
					if ( pflex->max != pflex->min )
					{
						setting.value = (setting.value - pflex->min) / (pflex->max - pflex->min);
						setting.value = clamp( setting.value, 0.0f, 1.0f );
					}
				}

				setting.weight = 1.0f;

				if ( bHasWeighting )
				{
					parser->GetToken( false );
					setting.weight = Q_atof( parser->CurrentToken() );
				}

				// One for each entry in flex Map
				ss.values.AddToTail( setting );
			}

			// description
			parser->GetToken( false );

			expressions.m_flexSettings.Insert( name, ss );
		}
	}

	return true;
}

static void CreatePresetFromHL2Sliders( CDmeAnimationSet *pAnimSet, CDmePresetGroup *pPresetGroup, const char *pPresetName, CDmaElementArray< CDmElement > &controls, CHL2Expressions& expressions, int settingIndex )
{
	CSliderSettings &settings = expressions.m_flexSettings[ settingIndex ];

	CDmePreset *element = pPresetGroup->FindOrAddPreset( pPresetName );
	Assert( element );

	CDmaElementArray< CDmElement > &values = element->GetControlValues();

	int c = settings.values.Count();
	for ( int i = 0; i < c; ++i )
	{
		const SliderSetting_t& setting = settings.values[ i ];

		bool bStereo = false;
		float value = 0.0f;
		float leftValue = 0.0f;
		float rightValue = 0.0f;

		// Figure out slider name for this setting
		const char *name = expressions.m_flexMap[ i ].String();

		const char *pShortName = StringAfterPrefix( name, "right_" );
		if ( pShortName && StringHasPrefix( expressions.m_flexMap[ i + 1 ].String(), "left_" ) )
		{
			bStereo = true;
			leftValue = setting.value;
			rightValue = settings.values[ i + 1 ].value;
			++i;
		}
		else
		{
			pShortName = name;
			value = setting.value;
		}

		// Find control with appropriate name
		CDmElement *ctrl = pAnimSet->FindControl( pShortName );
		if ( !ctrl )
			continue;

		CDmElement *val = CreateElement< CDmElement >( ctrl->GetName(), pAnimSet->GetFileId() );

		if ( bStereo )
		{
			val->SetValue< float >( "leftValue", leftValue );
			val->SetValue< float >( "rightValue", rightValue );
		}
		else
		{
			val->SetValue< float >( "value", value );
		}

		values.AddToTail( val );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pAnimSet - 
//-----------------------------------------------------------------------------
void ImportHL2PhonemePresets( CDmeAnimationSet *pAnimSet )
{
	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	if ( !pAnimSet )
		return;

	CDmeGameModel *gameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !gameModel )
		return;

	// Get the studio hdr from the game model
	const char *modelname = gameModel->GetModelName();
	const model_t *model = modelinfoclient->FindOrLoadModel( modelname );
	if ( model == NULL )
	{
		Warning( "CAnimationSetEditor::ImportHL2PhonemePresets: unable to find model %s\n", modelname );
		return;
	}


	studiohdr_t *hdr = modelinfoclient->GetStudiomodel( model );
	if ( !hdr )
	{
		Warning( "CAnimationSetEditor::ImportHL2PhonemePresets: unable to get studiohdr_t for model %s\n", modelname );
		return;
	}


	CHL2Expressions expressions;
	if ( !LoadHL2ExpressionClass( hdr, "expressions/phonemes.txt", expressions ) )
		return;

	CUndoScopeGuard guard( "Create Random Phoneme Presets" );

	CDmaElementArray< CDmePhonemeMapping > &pmap = pAnimSet->GetPhonemeMap();
	if ( pmap.Count() <= 0 )
	{
		pAnimSet->RestoreDefaultPhonemeMap();
	}

	CDmaElementArray< CDmElement > &controls = pAnimSet->GetControls();
	CDmePresetGroup *pPhonemePresets = pAnimSet->FindOrAddPresetGroup( "phoneme" );

	for ( int i = 0; i < pmap.Count(); ++i )
	{
		CDmePhonemeMapping *mapping = pmap[ i ];
		if ( !mapping )
			continue;

		// See if there is a preset already present
		char presetName[ 128 ];
		Q_strncpy( presetName, mapping->GetValueString( "preset" ), sizeof( presetName ) );

		// Find it
		CDmePreset *preset = pPhonemePresets->FindPreset( presetName );
		if ( preset )
			continue;

		int idx = expressions.m_flexSettings.Find( mapping->GetName() );
		if ( idx == expressions.m_flexSettings.InvalidIndex() )
		{
			Warning( "Couldn't find flex map for '%s' in HL2 data file\n", presetName );
			continue;
		}

		// Create a new one
		CreatePresetFromHL2Sliders( pAnimSet, pPhonemePresets, presetName, controls, expressions, idx );
	}
}
