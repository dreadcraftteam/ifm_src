//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// NOTE: This is a cut-and-paste hack job to get animation set construction
// working from a commandline tool. It came from tools/ifm/createsfmanimation.cpp
// This file needs to die almost immediately + be replaced with a better solution
// that can be used both by the sfm + sfmgen.
//
//=============================================================================

#include "sfmobjects/sfmanimationsetutils.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetimeselection.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmeexpressionoperator.h"
#include "movieobjects/dmepackoperators.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmerigconstraintoperators.h"
#include "movieobjects/dmerig.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "sfmobjects/flexcontrolbuilder.h"
#include "tier3/tier3.h"
#include "tier3/mdlutils.h"
#include "bone_setup.h"
#include "vstdlib/random.h"
#include "tier1/keyvalues.h"
#include "filesystem.h"
#include "tier1/fmtstr.h"


#define ANIMATION_SET_DEFAULT_GROUP_MAPPING_FILE	"cfg/SFM_DefaultAnimationGroups.txt"
#define STANDARD_CHANNEL_TRACK_GROUP	"channelTrackGroup"
#define STANDARD_ANIMATIONSET_CHANNELS_TRACK	"animSetEditorChannels"
#define CLIP_PREROLL_TIME DmeTime_t( 5.0f )
#define CLIP_POSTROLL_TIME DmeTime_t( 5.0f )

static const char EYES_CONTROL_GROUP[] = "Eyes";

const char *g_pSuffix[] = { "pos", "rot" };

DmAttributeType_t g_ChannelTypes[] = { AT_VECTOR3, AT_QUATERNION };


DEFINE_FIXEDSIZE_ALLOCATOR( Context_t, 128, CUtlMemoryPool::GROW_SLOW );

void Context_t::UpdatePosition( bool bInitialAndCurrent )
{
	VPROF_BUDGET( "Context_t::UpdatePosition", "SFM" );

	CDmeDag *pDag = m_hDrag;
	Assert( pDag );

	if ( pDag )
	{
		pDag->GetAbsPosition( m_CurrentWorldPosition );

		if ( bInitialAndCurrent )
		{
			pDag->GetAbsTransform( m_InitialBoneToWorld );
			MatrixInvert( m_InitialBoneToWorld, m_InitialWorldToBone );
			pDag->GetTransform()->GetTransform( m_InitialBoneMatrix );

			// Store the inverse of the translation specific parent to world matrix so that it may be used
			// by the manipulator to convert world space translations into the parent space of the dag.
			matrix3x4_t mTranslationParentToWorld;
			pDag->GetTranslationParentWorldMatrix( mTranslationParentToWorld );
			MatrixInvert( mTranslationParentToWorld, m_InitialTranslationWorldToParent );
		}
	}
}

void Context_t::InitContext( const LogPreview_t *lp )
{
	// Assume the worst
	m_bValid = false;
	if ( !lp || !lp->m_hControl.Get() )
		return;

	const CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( lp->m_hControl.Get() );
	if ( pTransformControl )
	{
		m_hDrag = pTransformControl->GetDag();
	}

	if ( !m_hDrag.Get() )
		return;

	m_basename = lp->m_hControl->GetName();

	// Update the position for the current time.
	UpdatePosition( true );

	// Mark valid
	m_bValid = true;
}


DEFINE_FIXEDSIZE_ALLOCATOR( LogPreview_t, 256, CUtlMemoryPool::GROW_SLOW );

LogPreview_t::LogPreview_t( CDmeAnimationSet *pAnimSet, CDmElement *pControl, TransformComponent_t nComponentFlags )
: SelectionInfo_t( pAnimSet, pControl, nComponentFlags ), m_pTransformContext( NULL )
{
	CDmeFilmClip *pShot = FindReferringElement< CDmeFilmClip >( pAnimSet, "animationSets", false );

	CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
	GetChannelsForControl( pControl, ctrlChannels );

	for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
	{
		CDmeChannel *ch = ctrlChannels[ channel ];
		if ( !ch )
			continue;

		CDmeLog *log = ch->GetLog();
		if ( !log )
			continue;

		m_hChannels[ channel ] = ch;
		m_hOwner = pShot ? CastElement< CDmeChannelsClip >( ch->FindOwnerClipForChannel( pShot ) ) : NULL;
	}

	if ( IsTransformControl( pControl ) )
	{
		m_pTransformContext = new Context_t();
		m_pTransformContext->InitContext( this );
	}
}

CDmeTrack *GetAnimationSetTrack( CDmeFilmClip *pFilmClip, bool bCreateIfMissing )
{
	CDmeTrackGroup *pTrackGroup = bCreateIfMissing ?
		pFilmClip->FindOrAddTrackGroup( STANDARD_CHANNEL_TRACK_GROUP ) :
		pFilmClip->FindTrackGroup( STANDARD_CHANNEL_TRACK_GROUP );

	if ( !pTrackGroup )
		return NULL;

	return bCreateIfMissing ?
		pTrackGroup->FindOrAddTrack( STANDARD_ANIMATIONSET_CHANNELS_TRACK, DMECLIP_CHANNEL ) :
		pTrackGroup->FindTrack( STANDARD_ANIMATIONSET_CHANNELS_TRACK );
}

//-----------------------------------------------------------------------------
// Creates channels clip for the animation set
//-----------------------------------------------------------------------------
CDmeChannelsClip* CreateChannelsClip( CDmeAnimationSet *pAnimationSet, CDmeFilmClip *pOwnerClip )
{
	CDmeTrackGroup *pTrackGroup = pOwnerClip->FindOrAddTrackGroup( "channelTrackGroup" );
	if ( !pTrackGroup )
	{
		Assert( 0 );
		return NULL;
	}

	CDmeTrack *pAnimSetEditorTrack = pTrackGroup->FindOrAddTrack( "animSetEditorChannels", DMECLIP_CHANNEL );
	Assert( pAnimSetEditorTrack );

	CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pAnimSetEditorTrack->FindNamedClip( pAnimationSet->GetName() ) );
	if ( !pChannelsClip )
	{
		pChannelsClip = CreateElement< CDmeChannelsClip >( pAnimationSet->GetName(), pAnimationSet->GetFileId() );
		pAnimSetEditorTrack->AddClip( pChannelsClip );
	}

	DmeTime_t childMediaTime = pOwnerClip->GetStartInChildMediaTime();
	pChannelsClip->SetStartTime( childMediaTime - CLIP_PREROLL_TIME );
	DmeTime_t childMediaDuration = pOwnerClip->ToChildMediaDuration( pOwnerClip->GetDuration() );
	pChannelsClip->SetDuration( childMediaDuration + CLIP_PREROLL_TIME + CLIP_POSTROLL_TIME );
	return pChannelsClip;
}

CDmeChannelsClip *FindChannelsClip( CDmeDag *pDag )
{
	if ( !pDag )
		return NULL;

	CDmeChannel *pChannel = FindAncestorReferencingElement< CDmeChannel >( pDag );
	if ( !pChannel )
	{
		pChannel = FindAncestorReferencingElement< CDmeChannel >( pDag->GetTransform() );
	}
	if ( !pChannel )
	{
		if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pDag ) )
		{
			int nBones = pGameModel->NumBones();
			for ( int i = 0; i < nBones; ++i )
			{
				pChannel = FindAncestorReferencingElement< CDmeChannel >( pGameModel->GetBone( i ) );
				if ( pChannel )
					break;
			}
		}
	}
	if ( !pChannel )
		return NULL;

	return FindAncestorReferencingElement< CDmeChannelsClip >( pChannel );
}

CDmeChannelsClip *FindChannelsClip( CDmeAnimationSet *pAnimSet )
{
	if ( !pAnimSet )
		return NULL;

	CDmaElementArray< CDmElement > &controls = pAnimSet->GetControls();
	int nControls = controls.Count();
	for ( int i = 0; i < nControls; ++i )
	{
		CDmElement *pControl = controls[ i ];
		if ( !pControl )
			continue;

		CDmeChannel *channels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
		GetChannelsForControl( pControl, channels );

		for ( int j = 0; j < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++j )
		{
			CDmeChannel *pChannel = channels[ j ];
			if ( !pChannel )
				continue;

			if ( CDmeChannelsClip *pChannelsClip = FindAncestorReferencingElement< CDmeChannelsClip >( pChannel ) )
				return pChannelsClip;
		}
	}

	return NULL;
}

CDmeDag *GetAnimSetTargetDag( CDmeAnimationSet *pAnimSet )
{
	if ( CDmeCamera *pCamera = pAnimSet->GetValueElement< CDmeCamera >( "camera" ) )
		return pCamera;

	if ( CDmeLight *pLight = pAnimSet->GetValueElement< CDmeLight >( "light" ) )
		return pLight;

	if ( CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" ) )
		return pGameModel;

	if ( CDmeDag *pParticleSystem = pAnimSet->GetValueElement< CDmeDag >( "particle system" ) )
//	if ( CDmeGameParticleSystem *pParticleSystem = pAnimSet->GetValueElement< CDmeGameParticleSystem >( "particle system" ) )
		return pParticleSystem;

	return NULL;
}


//-----------------------------------------------------------------------------
// Creates a constant valued log
//-----------------------------------------------------------------------------
template < class T >
CDmeChannel *CreateConstantValuedLog( CDmeChannelsClip *channelsClip, const char *pName, CDmElement *pToElement, const char *pToAttr, const T &value )
{
	CDmeChannel *pChannel = CreateElement< CDmeChannel >( pName, channelsClip->GetFileId() );
	pChannel->SetMode( CM_PLAY );
	pChannel->CreateLog( CDmAttributeInfo< T >::AttributeType() );
	pChannel->SetOutput( pToElement, pToAttr );

	((CDmeTypedLog< T > *)pChannel->GetLog())->InsertKey( DmeTime_t( 0 ), value );

	channelsClip->m_Channels.AddToTail( pChannel );

	return pChannel;
}


//-----------------------------------------------------------------------------
// Find the channel of the specified type targeting the specified transform and
// belonging to the specified channels clip
//-----------------------------------------------------------------------------
CDmeChannel *FindChannelTargetingTransform( CDmeChannelsClip *pChannelsClip, CDmeTransform *pTransform, ControlType_t controlType )
{
	// Determine if the transform control of the bone currently has a position and orientation channel attached
	CUtlVector< CDmeChannel * > channelsList( 0, 8 );
	CUtlVector< CDmeDag * > dagList( 0, 8 );

	// Try to find the the dag which is the owner of the transform
	CDmeDag *pOwnerDag = NULL;
	FindAncestorsReferencingElement( pTransform, dagList );
	int nNumDags = dagList.Count();
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		if ( dagList[ iDag ]->GetTransform() == pTransform )
		{
			pOwnerDag = dagList[ iDag ];
			break;
		}
	}

	// If the owner dag was found use it to get the transform channels as it will include 
	// channels which are indirectly connected to the transform through a constraint. If the
	// owner dag was not found just search for the channels directly targeting the transform.
	if ( pOwnerDag )
	{
		pOwnerDag->FindTransformChannels( channelsList );
	}
	else
	{
		FindAncestorsReferencingElement( pTransform, channelsList );
	}


	// Iterate through the channels targeting the transform and determine if the the position 
	// and orientation are already directly targeted by a channel or are indirectly targeted
	// by a channel through a constraint.
	int nNumChannels = channelsList.Count();
	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		CDmeChannel *pChannel = channelsList[ iChannel ];
		if ( pChannel == NULL )
			continue;

		// Determine if the channel belongs to the specified channels clip
		CUtlVector< CDmeChannelsClip * > channelClips;
		FindAncestorsReferencingElement( pChannel, channelClips );
		bool bFoundChannelsClip = false;
		int nNumClips = channelClips.Count();
		for ( int iClip = 0; iClip < nNumClips; ++iClip )
		{
			if ( channelClips[ iClip ] == pChannelsClip  )
			{
				bFoundChannelsClip = true;
				break;
			}
		}

		if ( bFoundChannelsClip == false )
			continue;


		CDmElement *pToElement = pChannel->GetToElement();
		CDmeConstraintSlave *pConstraintSlave = CastElement< CDmeConstraintSlave >( pToElement );

		if ( pToElement == pTransform )
		{
			if ( ( ( controlType == CONTROL_TYPE_POSITION ) && ( pChannel->GetToAttribute() == pTransform->GetPositionAttribute() ) ) ||
			     ( ( controlType == CONTROL_TYPE_ORIENTATION ) && ( pChannel->GetToAttribute() == pTransform->GetOrientationAttribute() ) ) )
			{
				return pChannel;
			}
		}
		else if ( pConstraintSlave )
		{
			// The constraint slave must be targeting this transform
			if ( pConstraintSlave->GetTransform() != pTransform )
				continue;

			if ( ( ( controlType == CONTROL_TYPE_POSITION ) && ( pChannel->GetToAttribute() == pConstraintSlave->GetBasePositionAttribute() ) ) ||
				 ( ( controlType == CONTROL_TYPE_ORIENTATION ) && ( pChannel->GetToAttribute() == pConstraintSlave->GetBaseOrientationAttribute() ) ) )
			{
				return pChannel;
			}
		}	
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Create channels for transform data
//-----------------------------------------------------------------------------
void CreateTransformChannels( CDmeTransform *pTransform, const char *pBaseName, CDmeChannelsClip *pChannelsClip )
{
	char name[ 256 ];

	CDmeChannel *pPositionChannel = FindChannelTargetingTransform( pChannelsClip, pTransform, CONTROL_TYPE_POSITION );
	CDmeChannel *pOrientationChannel = FindChannelTargetingTransform( pChannelsClip, pTransform, CONTROL_TYPE_ORIENTATION );

	// create, connect and cache bonePos channel
	if ( pPositionChannel == NULL )
	{
		Q_snprintf( name, sizeof( name ), "%s_p", pBaseName );
		CDmeChannel *pPosChannel = CreateElement< CDmeChannel >( name, pChannelsClip->GetFileId() );
		pPosChannel->SetMode( CM_PLAY );
		pPosChannel->CreateLog( AT_VECTOR3 );
		pPosChannel->SetOutput( pTransform, "position" );
		pChannelsClip->m_Channels.AddToTail( pPosChannel );
	}

	// create, connect and cache boneRot channel
	if ( pOrientationChannel == NULL )
	{
		Q_snprintf( name, sizeof( name ), "%s_o", pBaseName );
		CDmeChannel *pRotChannel = CreateElement< CDmeChannel >( name, pChannelsClip->GetFileId() );
		pRotChannel->SetMode( CM_PLAY );
		pRotChannel->CreateLog( AT_QUATERNION );
		pRotChannel->SetOutput( pTransform, "orientation" );
		pChannelsClip->m_Channels.AddToTail( pRotChannel );
	}
}

void CreateAnimationLogs( CDmeChannelsClip *channelsClip, CDmeGameModel *pModel, const CStudioHdr &hdr, int sequence, float flStartTime, float flDuration, float flTimeStep /*= 0.015f*/ )
{
	Assert( pModel );

	if ( sequence >= hdr.GetNumSeq() )
	{
		sequence = 0;
	}

	int numbones = hdr.numbones();

	// make room for bones
	CUtlVector< CDmeDag* > dags;
	CUtlVector< CDmeChannel * > poschannels;
	CUtlVector< CDmeChannel * > rotchannels;

	dags.EnsureCapacity( numbones );
	poschannels.EnsureCapacity( numbones );
	rotchannels.EnsureCapacity( numbones );

	Vector pos[ MAXSTUDIOBONES ];
	QuaternionAligned q[ MAXSTUDIOBONES ];

	float poseparameter[ MAXSTUDIOPOSEPARAM ];
	Studio_CalcDefaultPoseParameters( &hdr, poseparameter, MAXSTUDIOPOSEPARAM );

	float flSequenceDuration = Studio_Duration( &hdr, sequence, poseparameter );
	mstudioseqdesc_t &seqdesc = ((CStudioHdr &)hdr).pSeqdesc( sequence );

	bool created = false;

	for ( float t = flStartTime; t <= flStartTime + flDuration; t += flTimeStep )
	{
		int bi;

		if ( t > flStartTime + flDuration )
			t = flStartTime + flDuration;

		float flCycle = t / flSequenceDuration;

		if ( seqdesc.flags & STUDIO_LOOPING )
		{
			flCycle = flCycle - (int)flCycle;
			if (flCycle < 0) flCycle += 1;
		}
		else
		{
			flCycle = MAX( 0.0, MIN( flCycle, 0.9999 ) );
		}

		if ( !created )
		{
			created = true;

			// create, connect and cache each bone's pos and rot channels
			for ( bi = 0; bi < numbones; ++bi )
			{
				int nCount = channelsClip->m_Channels.Count();

				CDmeTransform *pTransform = pModel->GetBone( bi );
				CreateTransformChannels( pTransform, hdr.pBone( bi )->pszName(), channelsClip );

				CDmeChannel *pPosChannel = channelsClip->m_Channels[ nCount ];
				CDmeChannel *pRotChannel = channelsClip->m_Channels[ nCount+1 ];
				poschannels.AddToTail( pPosChannel );
				rotchannels.AddToTail( pRotChannel );
			}
		}

		// Set up skeleton
		IBoneSetup boneSetup( &hdr, BONE_USED_BY_ANYTHING, poseparameter );
		boneSetup.InitPose( pos, q );
		boneSetup.AccumulatePose( pos, q, sequence, flCycle, 1.0f, t, NULL );

		// Copy bones into recording logs
		for ( bi = 0 ; bi < numbones; ++bi )
		{
			((CDmeVector3Log *)poschannels[ bi ]->GetLog())->InsertKey( DmeTime_t( t ), pos[ bi ] );
			((CDmeQuaternionLog *)rotchannels[ bi ]->GetLog())->InsertKey( DmeTime_t( t ), q[ bi ] );
		}
	}
}


//-----------------------------------------------------------------------------
// Compute the position and orientation of the bones associated with the 
// provided list of controls.
//-----------------------------------------------------------------------------
void ComputePoseFromControls( Vector *pPositions, Quaternion *pOrientations, const DmeClipStack_t *pPosClipStacks, const DmeClipStack_t *pRotClipStacks, DmeTime_t time, const CUtlLinkedList< LogPreview_t* > &controls, const CUtlVector< int > &controlToBoneMap )
{
	for ( int iControl = controls.Head(); iControl != controls.InvalidIndex(); iControl = controls.Next( iControl ) )
	{		
		LogPreview_t *pLogPreview = controls[ iControl ];
		if ( pLogPreview == NULL )
			continue;

		CDmeTransformControl *pTranformControl = CastElement< CDmeTransformControl >( pLogPreview->m_hControl.Get() );
		if ( pTranformControl == NULL )
			continue;

		int nBoneIndex = controlToBoneMap[ iControl ];
		if ( nBoneIndex == -1 )
			continue;

		CDmeChannel *pPosChannel = pTranformControl->GetPositionChannel();
		if ( pPosChannel )
		{
			DmeTime_t localTime = pPosClipStacks[ nBoneIndex ].ToChildMediaTime( time );
			CDmeTypedLog< Vector > *pPosLog = CastElement< CDmeTypedLog< Vector > >( pPosChannel->GetLog() );
			if ( pPosLog )
			{
				pPositions[ nBoneIndex ] = pPosLog->GetValue( localTime );
			}
		}

		CDmeChannel *pRotChannel = pTranformControl->GetOrientationChannel();
		if ( pRotChannel )
		{
			DmeTime_t localTime = pRotClipStacks[ nBoneIndex ].ToChildMediaTime( time );
			CDmeTypedLog< Quaternion > *pRotLog = CastElement< CDmeTypedLog< Quaternion > >( pRotChannel->GetLog() );
			if ( pRotLog )
			{
				pOrientations[ nBoneIndex ] = pRotLog->GetValue( localTime );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Import the animation from the specified sequence for the selected
// channels at the specified time.
//-----------------------------------------------------------------------------
void ImportAnimationLogs( CUtlVector< KeyValues* > &importData, DmeTime_t &duration, DmeTime_t headTime, DmeFramerate_t frameRate, CDmeFilmClip *pMovie, CDmeFilmClip *pShot, CUtlLinkedList< LogPreview_t* > &controls, CDmeGameModel *pModel, int sequence, const CUtlVector< float > *pOverridePoseParameters, const CUtlVector< MDLSquenceLayer_t > *pLayers, bool bRootMotion )
{
	if ( ( pMovie == NULL ) || ( pShot == NULL ) || ( pModel == NULL ) )
		return;

	// Don't do anything if the specified sequence is invalid
	const CStudioHdr &hdr = pModel->GetStudioHdr();
	int nNumSequences = hdr.GetNumSeq();
	if ( ( sequence < 0 ) || ( sequence >= nNumSequences ) )
		return;

	// If there are no selected controls there is no need to continue
	int nNumControls = controls.Count();
	if ( nNumControls <= 0 )
		return;

	CDisableUndoScopeGuard disableUndoSG;

	// Construct a mapping of controls to bone indices and set of clip stacks for each bone.
	const int nMaxBones = MAXSTUDIOBONES + 1;
	DmeClipStack_t posClipStacks[ nMaxBones ];
	DmeClipStack_t rotClipStacks[ nMaxBones ];
	CDmeTypedLogLayer< Vector >  *pPosLayers[ nMaxBones ];
	CDmeTypedLogLayer< Quaternion > *pRotLayers[ nMaxBones ];
	V_memset( pPosLayers, 0, sizeof( pPosLayers ) );
	V_memset( pRotLayers, 0, sizeof( pRotLayers ) );

	int nNumBones = hdr.numbones();
	Assert( ( nNumBones + 1 ) < nMaxBones );

	CUtlVector< int > controlToBoneMap;
	controlToBoneMap.SetCount( controls.MaxElementIndex() );

	CDmeTransform *pRootTransform = pModel->GetTransform();
	int nRootBoneIndex = -1;

	for ( int iControl = controls.Head(); iControl != controls.InvalidIndex(); iControl = controls.Next( iControl ) )
	{
		controlToBoneMap[ iControl ] = -1;

		LogPreview_t *plp = controls[ iControl ];
		CDmeTransformControl *pTranformControl = CastElement< CDmeTransformControl >( plp->m_hControl.Get() );
		if ( pTranformControl == NULL )
			continue;

		CDmeTransform *pTransform = pTranformControl->GetTransform();
		if ( pTransform == NULL )
			continue;

		int nBoneIndex = pModel->FindBone( pTransform );
		if ( pTransform == pRootTransform ) 
		{
			if ( nBoneIndex < 0 ) 
			{
				nBoneIndex = nNumBones;
			}
			nRootBoneIndex = nBoneIndex;
		}
		

		if ( ( nBoneIndex >= 0 ) && ( nBoneIndex <= nNumBones ) )
		{
			CDmeChannelsClip *pChannelsClip = plp->m_hOwner;
		
			if ( pChannelsClip )
			{				
				CDmeChannel *pPosChannel = plp->m_hChannels[ LOG_PREVIEW_POSITION ];
				if ( pPosChannel )
				{
					controlToBoneMap[ iControl ] = nBoneIndex;
					pPosLayers[ nBoneIndex ] = CastElement< CDmeTypedLogLayer< Vector > >( pPosChannel->GetLog()->AddNewLayer() );
					pChannelsClip->BuildClipStack( &posClipStacks[ nBoneIndex ], pMovie, pShot );
				}

				CDmeChannel *pRotChannel = plp->m_hChannels[ LOG_PREVIEW_ORIENTATION ];
				if ( pRotChannel )
				{
					controlToBoneMap[ iControl ] = nBoneIndex;				
					pRotLayers[ nBoneIndex ] = CastElement< CDmeTypedLogLayer< Quaternion > >( pRotChannel->GetLog()->AddNewLayer() );
					pChannelsClip->BuildClipStack( &rotClipStacks[ nBoneIndex ], pMovie, pShot );				
				}
			}
		}
	}


	// Construct a set of pose parameters and set them to the default values and then copy 
	// the provided override values. Note that the defaults are set even if the override
	// parameters are specified since the override parameters could be only a partial set.
	float poseParameters[ MAXSTUDIOPOSEPARAM ];
	Studio_CalcDefaultPoseParameters( &hdr, poseParameters, MAXSTUDIOPOSEPARAM );

	if ( pOverridePoseParameters )
	{
		int nNumParams = MIN( pOverridePoseParameters->Count(), MAXSTUDIOPOSEPARAM );
		for ( int iParam = 0; iParam < nNumParams; ++iParam )
		{
			poseParameters[ iParam ] = pOverridePoseParameters->Element( iParam );
		}
	}


	// Get the sequence duration and frame rate which will be use to
	// determine the times at which the sequence is computed and sampled.
	float flSequenceDuration = Studio_Duration( &hdr, sequence, poseParameters );
	DmeTime_t sequenceDuration =  DmeTime_t( flSequenceDuration );

	DmeTime_t shotStartTime = pMovie->FromChildMediaTime( pShot->GetStartTime(), false );
	DmeTime_t shotEndTime = pMovie->FromChildMediaTime( pShot->GetEndTime(), false );

	// Compute the start time needed to make the sequence cycle from the 
	// beginning of the shot with two extra cycles before the shot.
	DmeTime_t startTime = headTime;
	while ( startTime >= shotStartTime )
	{
		startTime -= sequenceDuration;
	}
	startTime -= ( sequenceDuration * 2.0f );


	// Compute the end time needed to make the sequence cycle to the 
	// end of the shot with two extra cycles after the shot.
	DmeTime_t endTime = startTime + sequenceDuration;
	while ( endTime <= shotEndTime )
	{
		endTime += sequenceDuration;
	}
	endTime += ( sequenceDuration * 2.0f );
	endTime = endTime.TimeAtCurrentFrame( frameRate );

	duration = endTime - startTime;

	// Iterate through each time step and compute the bone positions for
	// the sequence and then add samples to the corresponding log layers.
	Vector pos[ nMaxBones ];
	QuaternionAligned q[ nMaxBones ];


	// If root motion is being recorded compute the initial position and orientation of the root.
	// This is needed because the motion is calculated as delta values for each time step.
	Vector headRootPosition = vec3_origin;
	Quaternion headRootOrientation = quat_identity;
	Vector rootPosition = vec3_origin;
	Quaternion rootOrientation = quat_identity;

	if ( bRootMotion && ( nRootBoneIndex >= 0) )
	{
		CDmeTypedLogLayer< Vector > *pRootPosLayer = pPosLayers[ nRootBoneIndex ];
		if ( pRootPosLayer )
		{
			DmeTime_t sampleTime = posClipStacks[ nNumBones ].ToChildMediaTime( headTime, false );
			CDmeTypedLog< Vector > *pLog = pRootPosLayer->GetTypedOwnerLog();
			headRootPosition = pLog->GetValue( sampleTime );
		}
		CDmeTypedLogLayer< Quaternion > *pRootRotLayer = pRotLayers[ nRootBoneIndex ];
		if ( pRootRotLayer )
		{
			DmeTime_t sampleTime = rotClipStacks[ nRootBoneIndex ].ToChildMediaTime( headTime, false );
			CDmeTypedLog< Quaternion > *pLog = pRootRotLayer->GetTypedOwnerLog();
			headRootOrientation = pLog->GetValue( sampleTime );
		}
	}

	static const int maxLayers = 8;	

	float flPrevCycle = 0.0f;
	float flLayerPrevCycle[ maxLayers ] = { 0.0f };
	DmeTime_t currentTime = startTime;

	while ( currentTime <= endTime )
	{
		// Compute the sequence cycle parameter
		float flCycle = ( currentTime - startTime ) / sequenceDuration;
		float flTime = ( currentTime - startTime ).GetSeconds();
		flCycle -= ( int )( flCycle );

		// Compute the position and orientation of the bones at the
		// specified time using the specified sequence and pose parameters.
		IBoneSetup boneSetup( &hdr, BONE_USED_BY_ANYTHING, poseParameters );
		boneSetup.InitPose( pos, q );
		ComputePoseFromControls( pos, q, posClipStacks, rotClipStacks, currentTime, controls, controlToBoneMap );
		boneSetup.AccumulatePose( pos, q, sequence, flCycle, 1.0f, flTime, NULL );

		int nNumLayers = 0;
		float flLayerCycle[ maxLayers ];
		if ( pLayers )
		{
			nNumLayers = MIN( pLayers->Count(), maxLayers );
					
			for ( int iLayer = 0; iLayer < nNumLayers; ++iLayer )
			{
				const MDLSquenceLayer_t &layer = pLayers->Element( iLayer );
				
				// Skip the layer if the sequence is not valid.
				if ( ( layer.m_nSequenceIndex < 0 ) || ( layer.m_nSequenceIndex >= nNumSequences ) )
					continue;

				// Compute the cycle parameter for the sequence assigned to the layer. This may be 
				// different than the cycle of the base layer if this layer is of a different length.
				float flLayerDuration = Studio_Duration( &hdr, layer.m_nSequenceIndex, poseParameters );
				flLayerCycle[ iLayer ] = ( currentTime - startTime ) / DmeTime_t( flLayerDuration );
				flLayerCycle[ iLayer ] -= ( int )( flLayerCycle[ iLayer ] );

				// Apply the weighted result of the sequence layer to the current result
				boneSetup.AccumulatePose( pos, q, layer.m_nSequenceIndex, flLayerCycle[ iLayer ], layer.m_flWeight, flTime, NULL );
			}
		}


		// Copy the bone position and orientation data into the new 
		// log layers for the channels associated with each bone.
		for ( int iBone = 0 ; iBone < nNumBones; ++iBone )
		{
			if ( pPosLayers[ iBone ] )
			{
				DmeTime_t sampleTime = posClipStacks[ iBone ].ToChildMediaTime( currentTime, false );
				pPosLayers[ iBone ]->InsertKey( sampleTime, pos[ iBone ] );
			}
			
			if ( pRotLayers[ iBone ] )
			{
				DmeTime_t sampleTime = rotClipStacks[ iBone ].ToChildMediaTime( currentTime, false );
				pRotLayers[ iBone ]->InsertKey( sampleTime, q[ iBone ] );
			}
		}

		if ( ( bRootMotion ) && ( nRootBoneIndex >= 0 ) )
		{
			Vector deltaMovement = vec3_origin;
			Quaternion deltaRotation = quat_identity;
			QAngle deltaAngle = vec3_angle;

			// If the previous cycle value for the layer is more than 0.5f less 
			// than the current value assume a the current value has looped.
			if ( ( flCycle - flPrevCycle ) < -0.5f )
			{
				flPrevCycle = flPrevCycle - 1.0;
			}		

			Studio_SeqMovement( &hdr, sequence, flPrevCycle, flCycle, poseParameters, deltaMovement, deltaAngle );
			deltaRotation = Quaternion( deltaAngle );

			flPrevCycle = flCycle;
			
			for ( int iLayer = 0; iLayer < nNumLayers; ++iLayer )
			{
				const MDLSquenceLayer_t &layer = pLayers->Element( iLayer );

				// Skip the layer if the sequence is not valid.
				if ( ( layer.m_nSequenceIndex < 0 ) || ( layer.m_nSequenceIndex >= nNumSequences ) )
					continue;

				if ( ( flLayerCycle[ iLayer ] - flLayerPrevCycle[ iLayer ] ) < -0.5f )
				{
					flLayerPrevCycle[ iLayer ] = flLayerPrevCycle[ iLayer ] - 1.0;
				}				

				Vector layerDeltaMovement = vec3_origin;
				QAngle layerDeltaAngle = vec3_angle;

				if ( Studio_SeqMovement( &hdr, layer.m_nSequenceIndex, flLayerPrevCycle[ iLayer ], flLayerCycle[ iLayer ], poseParameters, layerDeltaMovement, layerDeltaAngle ) )
				{
					deltaMovement = VectorLerp( deltaMovement, layerDeltaMovement, layer.m_flWeight );
					Quaternion layerDeltaRotation = Quaternion( layerDeltaAngle );
					QuaternionSlerp( deltaRotation, layerDeltaRotation, layer.m_flWeight, deltaRotation );
				}

				flLayerPrevCycle[ iLayer ] = flLayerCycle[ iLayer ];
			}
			
			matrix3x4_t localToWorld;
			QuaternionMatrix( rootOrientation, localToWorld );

			CDmeTypedLogLayer< Vector > *pRootPosLayer = pPosLayers[ nRootBoneIndex ];
			if ( pRootPosLayer )
			{
				Vector worldMovement;
				VectorTransform( deltaMovement, localToWorld, worldMovement );
				DmeTime_t sampleTime = posClipStacks[ nRootBoneIndex ].ToChildMediaTime( currentTime, false );
				rootPosition += worldMovement;
				pRootPosLayer->InsertKey( sampleTime, rootPosition );
			}

			CDmeTypedLogLayer< Quaternion > *pRootRotLayer = pRotLayers[ nRootBoneIndex ];
			if ( pRootRotLayer )
			{
				DmeTime_t sampleTime = rotClipStacks[ nRootBoneIndex].ToChildMediaTime( currentTime, false );
				QuaternionMult( deltaRotation, rootOrientation, rootOrientation );
				pRootRotLayer->InsertKey( sampleTime, rootOrientation );
			}
		}

		

		// Go to the time of the next frame unless the end has been reached.
		if ( currentTime >= endTime )
			break;

		currentTime = currentTime.TimeAtNextFrame( frameRate );
		if ( currentTime > endTime )
		{
			currentTime = endTime;
		}
	}

	// Update the root log so that it has not changed at the head
	if ( bRootMotion && ( nRootBoneIndex >= 0 ) )
	{					
		CDmeTypedLogLayer< Vector > *pRootPosLayer = pPosLayers[ nRootBoneIndex ];
		if ( pRootPosLayer )
		{
			DmeTime_t localHeadTime = posClipStacks[ nNumBones ].ToChildMediaTime( headTime, false );
			Vector newPosition = pRootPosLayer->GetValue( localHeadTime );
			Vector delta = headRootPosition - newPosition;

			if ( delta.Length() > 0.001f )
			{				
				int nNumSamples = pRootPosLayer->GetKeyCount();
				for ( int iSample = 0; iSample < nNumSamples; ++iSample )
				{
					Vector samplePosition = pRootPosLayer->GetKeyValue( iSample );
					samplePosition = samplePosition + delta;
					pRootPosLayer->SetKeyValue( iSample, samplePosition );
				}
			}
		}

		CDmeTypedLogLayer< Quaternion > *pRootRotLayer = pRotLayers[ nRootBoneIndex ];
		if ( pRootRotLayer )
		{
			DmeTime_t localHeadTime = rotClipStacks[ nRootBoneIndex ].ToChildMediaTime( headTime, false );
			CDmeTypedLog< Quaternion > *pLog = pRootRotLayer->GetTypedOwnerLog();
			headRootOrientation = pLog->GetValue( localHeadTime );

			Quaternion newOrientation = pRootRotLayer->GetValue( localHeadTime );
			if ( QuaternionAngleDiff( newOrientation, headRootOrientation ) > 0.1f )
			{			
				Quaternion deltaRotation;
				Quaternion invNewOrientation;
				QuaternionInvert( newOrientation, invNewOrientation );
				QuaternionMult( invNewOrientation, headRootOrientation, deltaRotation );
						
				int nNumSamples = pRootRotLayer->GetKeyCount();
				for ( int iSample = 0; iSample < nNumSamples; ++iSample )
				{
					Quaternion sampleOrientation = pRootRotLayer->GetKeyValue( iSample );
					QuaternionMult( deltaRotation, sampleOrientation, sampleOrientation );
					pRootRotLayer->SetKeyValue( iSample, sampleOrientation );
				}
			}
		}
	}


	// Copy the sample data for each selected control into a key values list
	importData.EnsureCapacity( importData.Count() + ( nNumControls * 2 ) );

	for ( int iControl = controls.Head(); iControl != controls.InvalidIndex(); iControl = controls.Next( iControl ) )
	{
		LogPreview_t *pSelectedControl = controls[ iControl ];

		CDmeTransformControl *pTranformControl = CastElement< CDmeTransformControl >( pSelectedControl->m_hControl.Get() );
		if ( pTranformControl == NULL )
			continue;

		int nBoneIndex = -1;
		bool bRootControl = ( pTranformControl->GetTransform() == pRootTransform );

		if ( !bRootControl )
		{
			nBoneIndex = controlToBoneMap[ iControl ];
			if ( nBoneIndex < 0 )
				continue;
		}

		
		for ( int iChannel = 0; iChannel < LOG_PREVIEW_TRANSFORM_CHANNEL_COUNT; ++iChannel )
		{
			CDmeChannel *pChannel = pSelectedControl->m_hChannels[ iChannel];
			if ( pChannel == NULL )
				continue;

			CDmeLog *pLog = pChannel->GetLog();
			if ( pLog == NULL )
				continue;

			CDmeLogLayer *pLogLayer = NULL;
			DmeClipStack_t *pClipstack = NULL;
			if ( iChannel == LOG_PREVIEW_POSITION ) 
			{
				if ( nBoneIndex >= 0 )
				{
					pLogLayer = pPosLayers[ nBoneIndex ];
					pClipstack = &posClipStacks[ nBoneIndex ];
				}
				else if ( bRootControl && ( nRootBoneIndex >= 0 ) )
				{
					pLogLayer = pPosLayers[ nRootBoneIndex ];
					pClipstack = &posClipStacks[ nRootBoneIndex ];
				}
			}
			else if ( iChannel == LOG_PREVIEW_ORIENTATION )
			{
				if ( nBoneIndex >= 0 )
				{
					pLogLayer = pRotLayers[ nBoneIndex ];
					pClipstack = &rotClipStacks[ nBoneIndex ];
				}
				else if ( bRootControl && ( nRootBoneIndex >= 0 ) )
				{
					pLogLayer = pRotLayers[ nRootBoneIndex ];
					pClipstack = &rotClipStacks[ nRootBoneIndex ];
				}
			}

			if ( pLogLayer == NULL )
				continue;

			Assert( pLogLayer->GetOwnerLog() == pLog );
			if ( pLogLayer->GetOwnerLog() != pLog )
				continue;

			DmeTime_t localStartTime = pClipstack->ToChildMediaTime( startTime, false );
			DmeTime_t localEndTime   = pClipstack->ToChildMediaTime( startTime + duration, false );


			LayerSelectionData_t *pLayerData = new LayerSelectionData_t;
			
			pLayerData->m_hOwner = pSelectedControl->m_hOwner;
			pLayerData->m_hShot = pShot;
			pLayerData->m_hLog = pLog;
			pLayerData->m_hChannel = pChannel;
			pLayerData->m_DataType = pLogLayer->GetDataType();
			pLayerData->m_nTimes[ 0 ] = DmeTime_t( 0 );
			pLayerData->m_nTimes[ 1 ] = localStartTime;
			pLayerData->m_nTimes[ 2 ] = localEndTime;
			pLayerData->m_nTimes[ 3 ] = localEndTime;

			// Add a strong reference to the log layer containing the sample data
			LayerSelectionData_t::DataLayer_t dataLayer( 0.0f, pLogLayer );
			pLayerData->m_vecData.AddToTail( dataLayer );

			// Disconnect layer from log
			pLog->RemoveLayerFromTail();

			KeyValues *pControlData = new KeyValues( "ControlLayers" );
			pControlData->SetPtr( "LayerData", reinterpret_cast< void * >( pLayerData ) );
			importData.AddToTail( pControlData );
		}
	}
}

void DestroyLayerData( CUtlVector< KeyValues* > &layerData )
{
	int c = layerData.Count();
	for ( int i = 0; i < c; ++i )
	{
		KeyValues *kv = layerData[ i ];
		Assert( kv );
		if ( !kv )
			continue;

		LayerSelectionData_t *data = reinterpret_cast< LayerSelectionData_t * >( kv->GetPtr( "LayerData" ) );
		if ( !data )
			continue;

		data->Release();
		delete data;
	}


}


void RetimeLogData( CDmeChannelsClip *pSrcChannelsClip, CDmeChannelsClip *pDstChannelsClip, CDmeLog *pLog )
{
	float srcScale = pSrcChannelsClip->GetTimeScale();
	float dstScale = pDstChannelsClip->GetTimeScale();
	DmeTime_t srcStart = pSrcChannelsClip->GetStartTime();
	DmeTime_t dstStart = pDstChannelsClip->GetStartTime();
	DmeTime_t srcOffset = pSrcChannelsClip->GetTimeOffset();
	DmeTime_t dstOffset = pDstChannelsClip->GetTimeOffset();
	srcOffset -= srcStart;
	dstOffset -= dstStart;
	if ( srcScale != dstScale || srcOffset != dstOffset )
	{
		// for speed, I pulled out the math converting out of one timeframe into another:
		// t = (t/f0-o0+s0 -s1+o1)*f1
		//	 = t * f1/f0 + f1 * (o1-o0-s1+s0)
		float scale = dstScale / srcScale;
		DmeTime_t offset = dstScale * ( dstOffset - srcOffset );
		int nKeys = pLog->GetKeyCount();
		for ( int i = 0; i < nKeys; ++i )
		{
			DmeTime_t keyTime = pLog->GetKeyTime( i );
			keyTime = keyTime * scale + offset;
			pLog->SetKeyTime( i, keyTime );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Once bones have been setup and flex channels moved, the only things left should be:
//  a channel logging the model's "visibility" state
//  a channel logging the model's "sequence"
//  a channel loggint the model's "viewtarget" position
//-----------------------------------------------------------------------------
void TransferRemainingChannels( CDmeFilmClip *shot, CDmeChannelsClip *destClip, CDmeChannelsClip *srcClip )
{
	if ( srcClip == destClip )
		return;

	int channelsCount = srcClip->m_Channels.Count();
	for ( int i = 0; i < channelsCount; ++i )
	{
		// Remove channel from channels clip
		CDmeChannel *channel = srcClip->m_Channels[ i ];
		Assert( channel );
		if ( !channel )
			continue;

		Msg( "Transferring '%s'\n", channel->GetName() );

		destClip->m_Channels.AddToTail( channel );
		channel->SetMode( CM_PLAY );

		// Transfer the logs over to the
		CDmeLog *log = channel->GetLog();
		if ( log )
		{
			RetimeLogData( srcClip, destClip, log );
		}
	}

	srcClip->m_Channels.RemoveAll();

	// Now find the track which contains the srcClip and remove the srcClip from the track
	for ( DmAttributeReferenceIterator_t it = g_pDataModel->FirstAttributeReferencingElement( srcClip->GetHandle() );
		it != DMATTRIBUTE_REFERENCE_ITERATOR_INVALID;
		it = g_pDataModel->NextAttributeReferencingElement( it ) )
	{
		CDmAttribute *attr = g_pDataModel->GetAttribute( it );
		Assert( attr );
		CDmElement *element = attr->GetOwner();
		Assert( element );
		if ( !element )
			continue;

		CDmeTrack *t = CastElement< CDmeTrack >( element );
		if ( !t )
			continue;

		t->RemoveClip( srcClip );
		g_pDataModel->DestroyElement( srcClip->GetHandle() );
		break;
	}
}





void AttachChannelToTranformControl( const char *pName, ControlType_t controlType, CDmeChannel *pAttachChannel, CDmeTransformControl *pTransformControl, CDmeTransform *pTransform, 
									CDmeChannelsClip *pSrcChannelsClip, CDmeChannelsClip *pDstChannelsClip, bool bUseExistingLogData )
{
	// If a channel was not provided, create it.
	if ( !pAttachChannel )
	{
		char szName[ 512 ];
		Q_snprintf( szName, sizeof( szName ), "%s_%s", pName, ( controlType == CONTROL_TYPE_POSITION ) ? "p" : "o" );
		pAttachChannel = CreateElement< CDmeChannel >( szName, pDstChannelsClip->GetFileId() );

		if ( controlType == CONTROL_TYPE_POSITION )
		{
			pAttachChannel->SetOutput( pTransform->GetPositionAttribute() );
		}
		else
		{
			pAttachChannel->SetOutput( pTransform->GetOrientationAttribute() );
		}
	}

	if ( !pAttachChannel )
		return;


	// Remove the channel from the source channels clip
	if ( pSrcChannelsClip && ( pSrcChannelsClip != pDstChannelsClip ) )
	{
		int idx = pSrcChannelsClip->m_Channels.Find( pAttachChannel->GetHandle() );
		if ( idx != pSrcChannelsClip->m_Channels.InvalidIndex() )
		{
			pSrcChannelsClip->m_Channels.Remove( idx );
		}
	}

	// Add the channel to the destination channels clip 
	if ( pDstChannelsClip->m_Channels.Find( pAttachChannel ) == pDstChannelsClip->m_Channels.InvalidIndex() )
	{
		pDstChannelsClip->m_Channels.AddToTail( pAttachChannel );
	}

	// Attach the channel to the transform control
	if ( controlType == CONTROL_TYPE_POSITION )
	{
		pTransformControl->SetPosition( pTransform->GetPosition() );
		pTransformControl->SetPositionChannel( pAttachChannel );
		pAttachChannel->SetInput( pTransformControl->GetPositionAttr() );
	}
	else 
	{
		pTransformControl->SetOrientation( pTransform->GetOrientation() );
		pTransformControl->SetOrientationChannel( pAttachChannel );
		pAttachChannel->SetInput( pTransformControl->GetOrientationAttr() );
	}
	
	pAttachChannel->SetMode( CM_PLAY );

	CDmeLog *pLog = pAttachChannel->GetLog();

	// If using the original log data, update the times to account for the new channels clip
	if ( bUseExistingLogData && pLog && pSrcChannelsClip )
	{
		CDmeTimeFrame *pSrcTimeFrame = pSrcChannelsClip->GetTimeFrame();
		CDmeTimeFrame *pDstTimeFrame = pDstChannelsClip->GetTimeFrame();

		DmeTime_t srcStart  = pSrcTimeFrame->GetStartTime();
		DmeTime_t srcOffset = pSrcTimeFrame->GetTimeOffset();
		float     srcScale  = pSrcTimeFrame->GetTimeScale();
		DmeTime_t dstStart  = pDstTimeFrame->GetStartTime();
		DmeTime_t dstOffset = pDstTimeFrame->GetTimeOffset();
		float     dstScale  = pDstTimeFrame->GetTimeScale();

		if  ( ( srcStart != dstStart  ) || ( srcOffset != dstOffset ) || ( srcScale != dstScale ) )
		{
			DmeTime_t timeOffset = dstOffset - srcOffset + srcStart - dstStart;
			
			int nNumKeys = pLog->GetKeyCount();
			for ( int i = 0; i < nNumKeys; ++i )
			{
				DmeTime_t originalTime = pLog->GetKeyTime( i );
				DmeTime_t newKeyTime = ( ( originalTime / srcScale ) + timeOffset ) * dstScale;
				pLog->SetKeyTime( i, newKeyTime );
			}
		}
		return;
	}

	// If not using the original samples, clear the log and add a
	// single sample at the current value of the transform.
	if ( pLog )
	{
		pLog->ClearKeys();
	}
	else
	{
		pLog = pAttachChannel->CreateLog( g_ChannelTypes[ controlType ] );
	}

	if ( controlType == CONTROL_TYPE_POSITION )
	{
		((CDmeTypedLog< Vector > *)pLog)->SetKey( DMETIME_ZERO, pTransform->GetPosition() );
	}
	else
	{
		((CDmeTypedLog< Quaternion > *)pLog)->SetKey( DMETIME_ZERO, pTransform->GetOrientation() );
	}
}


CDmeTransformControl *CreateTransformControlAndChannels( const char *pName, CDmeTransform *pTransform, CDmeChannelsClip *pSrcChannelsClip, CDmeChannelsClip *pDstChannelsClip, CDmeAnimationSet *pAnimationSet, bool bUseExistingLogDag )
{
	if ( ( pName == NULL ) || ( pTransform == NULL ) || ( pDstChannelsClip == NULL ) || ( pAnimationSet == NULL ) )
		return NULL;
	
	// See if channels targeting the transform already exist in the source channels clip
	CDmeChannel *pPosChannel = NULL;
	CDmeChannel *pRotChannel = NULL;
	if ( pSrcChannelsClip )
	{
		pPosChannel = FindChannelTargetingTransform( pSrcChannelsClip, pTransform, CONTROL_TYPE_POSITION );
		pRotChannel = FindChannelTargetingTransform( pSrcChannelsClip, pTransform, CONTROL_TYPE_ORIENTATION );
	}

	// If the channels already existed see if they were attached to a transform control. 
	// If they were both attached to the same transform control, that control may be used.
	CDmeTransformControl *pPosControl = ( pPosChannel != NULL ) ? CastElement< CDmeTransformControl >( pPosChannel->GetFromElement() ) : NULL;
	CDmeTransformControl *pRotControl = ( pRotChannel != NULL ) ? CastElement< CDmeTransformControl >( pRotChannel->GetFromElement() ) : NULL;
	CDmeTransformControl *pTransformControl = ( pPosControl == pRotControl ) ? pPosControl : NULL;

	// The transform control must belong to the correct animation set
	if ( pTransformControl )
	{
		CDmeAnimationSet *pParentAnimSet = FindAncestorReferencingElement< CDmeAnimationSet >( pTransformControl );
		if ( pParentAnimSet != pAnimationSet )
		{
			pTransformControl = NULL;
		}
	}
	
	// If there is already a channel targeting this attribute and there is an existing control associated 
	// with the channel then everything is setup already, there is nothing that needs to be done.
	if ( pTransformControl && ( pSrcChannelsClip == pDstChannelsClip ) )
		return pTransformControl;

	// Create the transform control and add it to the animation set
	if ( pTransformControl == NULL )
	{
		pTransformControl = CastElement< CDmeTransformControl >( pAnimationSet->CreateNewControl( pName, true ) );
		Assert( pTransformControl );
	}

	if ( pTransformControl )
	{
		// Create the channels if they do not exist and attach the channels to the transform control.
		AttachChannelToTranformControl( pName, CONTROL_TYPE_POSITION, pPosChannel, pTransformControl, pTransform, pSrcChannelsClip, pDstChannelsClip, bUseExistingLogDag );
		AttachChannelToTranformControl( pName, CONTROL_TYPE_ORIENTATION, pRotChannel, pTransformControl, pTransform, pSrcChannelsClip, pDstChannelsClip, bUseExistingLogDag );

		// If a new transform control was created, remove the old ones
		if ( pPosControl && ( pPosControl != pTransformControl ) )
		{
			pAnimationSet->RemoveControl( pPosControl );
		}
		if ( pRotControl && ( pRotControl != pTransformControl ) )
		{
			pAnimationSet->RemoveControl( pRotControl );
		}
	}

	return pTransformControl;
}


void SetupBoneTransform( CDmeChannelsClip *pSrcChannelsClip, CDmeChannelsClip *pDstChannelsClip, CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, const CStudioHdr &hdr, int bonenum, bool bUseExistingLogData )
{
	CDmeTransform *pBoneTxForm = pGameModel->GetBone( bonenum );
	mstudiobone_t *bone = hdr.pBone( bonenum );
	const char *boneName = bone->pszName();

	// Don't create controls for procedurally controlled bones
	if ( pGameModel->ShouldEvaluateProceduralBones() == true )
	{
		if ( hdr.boneFlags( bonenum ) & BONE_ALWAYS_PROCEDURAL )
			return;
	}

	// Create the transform control for the transform. If channels already exist that are targeting the 
	// transform, use them otherwise create new channels and attach them to the new transform control.
	CreateTransformControlAndChannels( boneName, pBoneTxForm, pSrcChannelsClip, pDstChannelsClip, pAnimationSet, bUseExistingLogData );

	// Set the transform to its default position
	Vector pos[ MAXSTUDIOBONES ];
	QuaternionAligned q[ MAXSTUDIOBONES ];
	float poseparameter[ MAXSTUDIOPOSEPARAM ];
	Studio_CalcDefaultPoseParameters( &hdr, poseparameter, MAXSTUDIOPOSEPARAM );

	IBoneSetup boneSetup( &hdr, BONE_USED_BY_ANYTHING, poseparameter );
	boneSetup.InitPose( pos, q );
	boneSetup.AccumulatePose( pos, q, 0, 0.0f, 1.0f, 0.0f, NULL );

	pBoneTxForm->SetPosition( pos[ bonenum ] );
	pBoneTxForm->SetOrientation( q[ bonenum ] );
}


struct GroupControlOrdering_t
{
	CUtlString groupName;
	CUtlString parentName;
	CUtlVector< CUtlString > controlList;
	Color groupColor;
	Color controlColor;
	bool bVisible;
	bool bSelectable;
	bool bSnappable;

};


void ProcessGroupMapping( KeyValues *pGroupKeyValues, const char *pParentName, CUtlDict< CUtlString, int > &defaultGroupMapping, CUtlVector< GroupControlOrdering_t >& defaultGroupOrdering, const Color &defaultGroupColor, const Color &defaultControlColor )
{
	const char *pGroupName = pGroupKeyValues->GetName();	
	if ( !pGroupName )
	{
		Warning( "%s is malformed\n", ANIMATION_SET_DEFAULT_GROUP_MAPPING_FILE );
		return;
	}

	int i = defaultGroupOrdering.AddToTail();
	GroupControlOrdering_t &newGroup = defaultGroupOrdering[i];
	newGroup.groupName = pGroupName;
	newGroup.parentName = pParentName;
	newGroup.groupColor = pGroupKeyValues->GetColor( "groupColor", defaultGroupColor );
	newGroup.controlColor = pGroupKeyValues->GetColor( "controlColor", defaultControlColor );
	newGroup.bVisible = pGroupKeyValues->GetBool( "visible", true );
	newGroup.bSelectable = pGroupKeyValues->GetBool( "selectable", true );
	newGroup.bSnappable = pGroupKeyValues->GetBool( "snap", true );
	
	for ( KeyValues *pGroupElement = pGroupKeyValues->GetFirstValue(); pGroupElement; pGroupElement = pGroupElement->GetNextValue() )
	{
		const char *pName = pGroupElement->GetName();

		if ( V_stricmp( pName, "control" ) == 0 )
		{
			CUtlString controlName = pGroupElement->GetString();
			defaultGroupMapping.Insert( controlName, pGroupName );
			defaultGroupOrdering[i].controlList.AddToTail( controlName );
		}
	}
	
	for ( KeyValues *pSubGroup = pGroupKeyValues->GetFirstTrueSubKey(); pSubGroup; pSubGroup = pSubGroup->GetNextTrueSubKey() )
	{
		ProcessGroupMapping( pSubGroup, pGroupName, defaultGroupMapping, defaultGroupOrdering, defaultGroupColor, defaultControlColor );
	}
}


static void LoadDefaultGroupMappings( CUtlDict< CUtlString, int > &defaultGroupMapping, CUtlVector< GroupControlOrdering_t >& defaultGroupOrdering, const Color &defaultGroupColor, const Color &defaultControlColor )
{
	defaultGroupMapping.RemoveAll();
	defaultGroupOrdering.RemoveAll();

	KeyValues *pGroupFile = new KeyValues( "groupFile" );
	if ( !pGroupFile )
		return;

	if ( !pGroupFile->LoadFromFile( g_pFullFileSystem, ANIMATION_SET_DEFAULT_GROUP_MAPPING_FILE, "GAME" ) )
	{
		pGroupFile->deleteThis();
		return;
	}

	// Fill in defaults
	for ( KeyValues *sub = pGroupFile->GetFirstTrueSubKey(); sub; sub = sub->GetNextTrueSubKey() )
	{
		ProcessGroupMapping( sub, "", defaultGroupMapping, defaultGroupOrdering, defaultGroupColor, defaultControlColor );
	}

	pGroupFile->deleteThis();
}


//-----------------------------------------------------------------------------
// Find or add the control group for the specified transform control element
//-----------------------------------------------------------------------------
CDmeControlGroup *FindOrAddGroupForTransformControl( CDmElement *pControl, CDmeAnimationSet *pAnimationSet, const Color &groupColor, const CUtlDict< CUtlString, int > &defaultGroupMapping )
{
	const char *pControlName = pControl->GetName();

	const char *pGroupName = "Root";
	int idx = defaultGroupMapping.Find( pControlName );
	if ( idx != defaultGroupMapping.InvalidIndex() )
	{
		pGroupName = defaultGroupMapping[ idx ];
	}

	if ( !Q_stricmp( pGroupName, "IGNORE" ) )
		return NULL;

	CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, pGroupName );
	if ( pGroup )
	{
		pGroup->SetGroupColor( groupColor, false );
	}
	
	return pGroup;
}

bool AddConstraintControlToGroup( CDmElement *pControl, CDmeAnimationSet *pAnimationSet, const Color &groupColor, const CUtlDict< CUtlString, int > &defaultGroupMapping )
{
	if ( pControl->HasAttribute( "channel" ) == false )
		return false;

	CDmeChannel *pChannel = pControl->GetValueElement< CDmeChannel >( "channel" );
	if ( pChannel == NULL )
		return false;

	CDmeConstraintTarget *pTarget = CastElement< CDmeConstraintTarget >( pChannel->GetToElement() );
	CDmeRigBaseConstraintOperator *pConstraint = FindAncestorReferencingElement< CDmeRigBaseConstraintOperator >( pTarget );
	if ( pConstraint == NULL )
		return false;

	const CDmeDag *pSlaveDag = pConstraint->GetSlave();
	if ( pSlaveDag )
	{
		CDmeTransformControl *pTransformControl = pSlaveDag->FindTransformControl();
		if ( pTransformControl )
		{			
			CDmeControlGroup *pTransformControlGroup = FindOrAddGroupForTransformControl( pTransformControl, pAnimationSet, groupColor, defaultGroupMapping );
			if ( pTransformControlGroup )
			{
				pTransformControlGroup->AddControl( pControl );
				return true;
			}
		}
	}

	return false;
}


//-----------------------------------------------------------------------------
// Build group mappings
//-----------------------------------------------------------------------------
void BuildGroupMappings( CDmeAnimationSet *pAnimationSet )
{
	const Color defaultGroupColor( Color( 0, 128, 255, 255 ) );
	const Color defaultControlColor( Color( 200, 200, 200, 255 ) );
	const char unknownGroupName[] = "Unknown";
	const char ignoreGroupName[] = "IGNORE";


	// Maps flex controls to first level "groups" by flex controller name
	CUtlDict< CUtlString, int > defaultGroupMapping;
	CUtlVector< GroupControlOrdering_t > defaultGroupOrdering;

	LoadDefaultGroupMappings( defaultGroupMapping, defaultGroupOrdering, defaultGroupColor, defaultControlColor );

	// Create the default groups in order
	int nNumGroups = defaultGroupOrdering.Count();
	for ( int iGroup = 0; iGroup < nNumGroups; ++iGroup )
	{
		GroupControlOrdering_t &groupControlOrdering = defaultGroupOrdering[ iGroup ];

		CDmeControlGroup *pParent = NULL;
		if ( !groupControlOrdering.parentName.IsEmpty() )
		{
			pParent = pAnimationSet->FindOrAddControlGroup( NULL, groupControlOrdering.parentName );
		}

		CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( pParent, groupControlOrdering.groupName );
		if ( pGroup == NULL )
			continue;

		pGroup->SetVisible( groupControlOrdering.bVisible );
		pGroup->SetSnappable( groupControlOrdering.bSnappable );
		pGroup->SetSelectable( groupControlOrdering.bSelectable );
		pGroup->SetGroupColor( groupControlOrdering.groupColor, false );
		pGroup->SetControlColor( groupControlOrdering.controlColor, false );
	}

	// Add the unknown group for any controls that are not in the mapping
	CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, unknownGroupName );
	if ( pGroup )
	{
		pGroup->SetGroupColor( defaultGroupColor, false );
	}

	// Populate the groups with the controls
	CDmaElementArray<> &controls = pAnimationSet->GetControls();
	int nCount = controls.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmElement *pControl = controls[ i ];

		// If the control is for a constraint weight, put it in the control group with the slave of the constraint
		if ( AddConstraintControlToGroup( pControl, pAnimationSet, defaultGroupColor, defaultGroupMapping ) )
			continue;

		const char *pGroupName = unknownGroupName;
		const char *pControlName = pControl->GetName();
		int idx = defaultGroupMapping.Find( pControlName );
		if ( idx != defaultGroupMapping.InvalidIndex() )
		{
			pGroupName = defaultGroupMapping[ idx ];
		}

		if ( !V_stricmp( pGroupName, ignoreGroupName ) )
			continue;

		CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, pGroupName );
		if ( pGroup )
		{
			pGroup->AddControl( pControl );
		}
		
	}

	// Re-order the controls in each group to match the order of the list
	for ( int iGroup = 0; iGroup < nNumGroups; ++iGroup )
	{
		GroupControlOrdering_t &groupControlOrdering = defaultGroupOrdering[ iGroup ];
		CDmeControlGroup *pGroup = pAnimationSet->FindControlGroup( groupControlOrdering.groupName );
		if ( pGroup == NULL )
			continue;

		int nNumControls = groupControlOrdering.controlList.Count();
		for ( int iControl = 0; iControl < nNumControls; ++iControl )
		{
			CUtlString &controlName = groupControlOrdering.controlList[ iControl ];
			CDmElement *pControl = pGroup->FindControlByName( controlName, false );
			if ( pControl )
			{
				// This will result in putting the control at the end of the control list.
				pGroup->AddControl( pControl );
			}
		}
	}
	

	// Allow any active rigs to re-hide control groups 
	CUtlVector< CDmeRig* > rigList;
	CollectRigsOnAnimationSet( pAnimationSet, rigList );
	int nNumRigs = rigList.Count();
	for ( int iRig = 0; iRig < nNumRigs; ++iRig )
	{
		CDmeRig *pRig = rigList[ iRig ];
		if ( pRig )
		{
			pRig->HideHiddenControlGroups( pAnimationSet );
		}
	}

	// Destroy any empty control groups in the tree, but do 
	// not destroy the the root group even if it is empty.
	CDmeControlGroup *pRootGroup = pAnimationSet->GetRootControlGroup();
	pRootGroup->DestroyEmptyChildren();

}


void AddIllumPositionAttribute( CDmeGameModel *pGameModel )
{
	studiohdr_t *pHdr = pGameModel->GetStudioHdr();
	if ( !pHdr )
		return;

	if ( pHdr->IllumPositionAttachmentIndex() > 0 )
		return; // don't add attr if model already has illumposition attachment

	CDmAttribute *pAttr = pGameModel->AddAttributeElement< CDmeDag >( "illumPositionDag" );
	Assert( pAttr );
	if ( !pAttr )
		return;

	Assert( pGameModel->GetChildCount() > 0 );
	pAttr->SetValue( pGameModel->GetChild( 0 ) );
}

void LoadPresetGroups( CDmeAnimationSet *pAnimationSet, const char *pModelName, CDmrElementArray< CDmePresetGroupInfo > &presetGroupInfos )
{
	char filenameBase[ MAX_PATH ];
	CDmePresetGroupInfo::FilenameBaseForModelName( pModelName, filenameBase, sizeof( filenameBase ) );

	if ( !presetGroupInfos.IsValid() )
	{
		CDmePresetGroupInfo::LoadPresetGroups( filenameBase, pAnimationSet->GetPresetGroups() );
		return;
	}

	CDmePresetGroupInfo *pPresetGroupInfo = CDmePresetGroupInfo::FindOrCreatePresetGroupInfo( filenameBase, presetGroupInfos );
	if ( !pPresetGroupInfo )
		return;

	// add CDmePresetGroups to CDmeAnimationSet
	int nPresetGroups = pPresetGroupInfo->GetPresetGroupCount();
	for ( int i = 0; i < nPresetGroups; ++i )
	{
		CDmePresetGroup *pPresetGroup = pPresetGroupInfo->GetPresetGroup( i );
		if ( !pPresetGroup )
			continue;

		pAnimationSet->AddPresetGroup( pPresetGroup );
	}
}

//-----------------------------------------------------------------------------
// Creates an animation set
//-----------------------------------------------------------------------------
CDmeAnimationSet *CreateAnimationSet( CDmeFilmClip *pMovie, CDmeFilmClip *pShot, CDmeGameModel *pGameModel,
									 const char *pAnimationSetName, bool bAttachToGameRecording, CDmElement *pSharedPresetGroupSettings )
{
	CDmeAnimationSet *pAnimationSet = CreateElement< CDmeAnimationSet >( pAnimationSetName, pShot->GetFileId() );
	Assert( pAnimationSet );

	studiohdr_t *pStudioHdr = pGameModel->GetStudioHdr();
	CStudioHdr hdr( pStudioHdr, g_pMDLCache );

	// Associate this animation set with a specific game model
	// FIXME: Should the game model refer back to this set?
	pAnimationSet->SetValue( "gameModel", pGameModel );

	CDmeChannelsClip* pChannelsClip = CreateChannelsClip( pAnimationSet, pShot );

	// Does everything associated with building facial controls on a model
	CFlexControlBuilder builder;
	builder.CreateAnimationSetControls( pMovie, pAnimationSet, pGameModel, pShot, pChannelsClip, bAttachToGameRecording );

	// Create animation data if there wasn't any already in the model
	if ( !bAttachToGameRecording )
	{
		CreateConstantValuedLog( pChannelsClip, "skin", pGameModel, "skin", (int)0 );
		CreateConstantValuedLog( pChannelsClip, "body", pGameModel, "body", (int)0 );
		CreateConstantValuedLog( pChannelsClip, "sequence", pGameModel, "sequence", (int)0 );

		CreateAnimationLogs( pChannelsClip, pGameModel, hdr, 0, 0.0f, 1.0f, 0.05f );
	}

	// FIXME - this has to happen here so that it finds pChannelsClip created above
	// otherwise, SetupRootTransform and SetupBoneTransform will create duplicate channels
	// this should be fixed when we merge this code with the code in tools/ifm/CreateSFMAnimation.cpp
	CDmeChannelsClip *srcChannelsClip = FindChannelsClip( pGameModel );

	// First the root transform
	CreateTransformControlAndChannels( "rootTransform", pGameModel->GetTransform(), srcChannelsClip, pChannelsClip, pAnimationSet, bAttachToGameRecording );

	// Now add the bone transforms as well
	int nBones = pGameModel->NumBones();
	int numbones = hdr.numbones();
	if ( nBones != numbones )
	{
		numbones = MIN( nBones, numbones );
		Warning( "Creating an animationset for a model whose bone count has changed! You should reattach to the model.\n" );
	}
	for ( int b = 0; b < numbones; ++b )
	{
		SetupBoneTransform( srcChannelsClip, pChannelsClip, pAnimationSet, pGameModel, hdr, b, bAttachToGameRecording );
	}

	// Now copy all remaining logs, and re-time them, over to the animation set channels clip...
	if ( srcChannelsClip )
	{
		TransferRemainingChannels( pShot, pChannelsClip, srcChannelsClip );
	}

	// load the model-specific presets
	CDmrElementArray< CDmePresetGroupInfo > presetGroupInfos( pSharedPresetGroupSettings ? pSharedPresetGroupSettings->GetAttribute( "presetGroupInfos" ) : NULL );
	LoadPresetGroups( pAnimationSet, pGameModel->GetModelName(), presetGroupInfos );

	// Builds the preset groups displayed in the upper left of the animation set panel
	BuildGroupMappings( pAnimationSet );

	AddIllumPositionAttribute( pGameModel );

	if ( pGameModel->FindAttachment( "eyes" ) > 0 )
	{
		AddLocalViewTargetControl( pShot, pAnimationSet, pGameModel, pChannelsClip );
		AddEyeConvergenceControl( pAnimationSet, pGameModel, pChannelsClip );
		AddViewTargetControl( pShot, pAnimationSet, pGameModel, pChannelsClip );
	}

	pAnimationSet->UpdateTransformDefaults();

	return pAnimationSet;
}


//-----------------------------------------------------------------------------
// Load a game model from the specified file
//-----------------------------------------------------------------------------
CDmeGameModel *CreateGameModel( CDmeFilmClip *pShot, const char *pRelativeName )
{
	char pGameModelName[ 256 ];
	Q_snprintf( pGameModelName, sizeof( pGameModelName ), "%s_GameModel", pRelativeName );

	CDmeGameModel *pGameModel = CreateElement< CDmeGameModel >( pGameModelName, pShot->GetFileId() );
	if ( pGameModel == NULL	)
		return NULL;
	
	pGameModel->SetValue( "modelName", pRelativeName );
	
	studiohdr_t *pHdr = pGameModel->GetStudioHdr();

	if ( pHdr )
	{
		// create, connect and cache each bone's pos and rot channels
		pGameModel->AddBones( pHdr, 0, pHdr->numbones );	

		// Update the name of the game model to be just the base name of the mdl
		char pBaseName[ 256 ];
		Q_FileBase( pHdr->name, pBaseName, sizeof( pBaseName ) );
		Q_snprintf( pGameModelName, sizeof( pGameModelName ), "%s_GameModel", pBaseName );
		pGameModel->SetName( pGameModelName );
	}

	return pGameModel;
}


//-----------------------------------------------------------------------------
// Finds a channel in the animation set to overwrite with import data
//-----------------------------------------------------------------------------
CDmeChannel* FindImportChannel( CDmeChannel *pChannel, CDmeChannelsClip *pChannelsClip )
{
	CDmElement *pTargetElement = pChannel->GetToElement();
	if ( !pTargetElement )
		return NULL;

	CDmAttribute *pTargetAttribute = pChannel->GetToAttribute();
	if ( !pTargetAttribute )
		return NULL;

	const char *pTarget = pTargetAttribute->GetName();
	const char *pTargetName = pTargetElement->GetName();

	CDmeLog *pTargetLog = pChannel->GetLog();

	int nCount = pChannelsClip->m_Channels.Count();
	for ( int j = 0; j < nCount; ++j )
	{
		CDmeChannel *pImportChannel = pChannelsClip->m_Channels[j];
		if ( !pImportChannel )
			continue;

		CDmeLog *pImportLog = pImportChannel->GetLog();
		if ( !pImportLog )
			continue;

		if ( pTargetLog && ( pImportLog->GetType() != pTargetLog->GetType() ) )
			continue;

		if ( !pImportChannel->GetToAttribute() )
			continue;

		const char *pImportTarget = pImportChannel->GetToAttribute()->GetName();

		// Attribute to write into has to match exactly
		if ( Q_stricmp( pTarget, pImportTarget ) )
			continue;

		CDmElement *pImportTargetElement = pImportChannel->GetToElement();
		const char *pImportName = pImportTargetElement->GetName();

		// Element name has to match exactly or be of the form *(channel name)*
		if ( !Q_stricmp( pTargetName, pImportName ) )
			return pImportChannel;

		// the following code (prefix matching and paren extraction) is all for matching old channels
		// someday we should nuke this code (possibly while rev'ing the file formats to be extra safe)

		// try without the L4D "ValveBiped." prefix (this is mainly for "viewTarget" )
		if ( const char *pNameAfterPrefix = StringAfterPrefix( pImportName, "ValveBiped." ) )
		{
			if ( !V_stricmp( pNameAfterPrefix, pTargetName ) )
				return pImportChannel;
		}

		char pTemp[512];
		const char *pParen = strrchr( pTargetName, '(' );
		if ( !pParen )
			continue;
		Q_strncpy( pTemp, pParen+1, sizeof(pTemp) );
		char *pParen2 = strchr( pTemp, ')' );
		if ( !pParen2 )
			continue;
		*pParen2 = 0;
		if ( !Q_stricmp( pImportName, pTemp ) )
			return pImportChannel;
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Transforms an imported channel, if necessary
//-----------------------------------------------------------------------------
void TransformBoneChannel( CDmeChannel *pChannel, bool bImport )
{
	CDmElement *pTarget = pChannel->GetToElement();
	const static CUtlSymbolLarge symBones = g_pDataModel->GetSymbol( "bones" );
	CDmeGameModel *pGameModel = FindReferringElement<CDmeGameModel>( pTarget, symBones );
	if ( !pGameModel )
	{
		CDmeDag *pDag = FindReferringElement<CDmeDag>( pTarget, "transform" );
		if ( pDag )
		{
			pGameModel = FindReferringElement<CDmeGameModel>( pDag, "children" );
		}
	}
	if ( !pGameModel )
		return;

	int nBoneIndex = pGameModel->FindBone( CastElement< CDmeTransform >( pTarget ) );

	if ( bImport )
	{
		// If we've got logs that have been imported, we need to compute our bounds.
		pGameModel->SetComputeBounds( true );
	}

	DmAttributeType_t logType = pChannel->GetLog()->GetDataType();
	int nLayerCount = pChannel->GetLog()->GetNumLayers();

	bool bHasPreTransform = false;
	bool bHasPostTransform = false;

	matrix3x4_t preTransform, postTransform;
	if ( nBoneIndex >= 0 && pGameModel->GetSrcBoneTransforms( &preTransform, &postTransform, nBoneIndex ) )
	{
		bHasPreTransform = true;
		bHasPostTransform = true;
	}

	if ( nBoneIndex < 0 || pGameModel->IsRootTransform( nBoneIndex ) )
	{
		// NOTE: Root transforms require a pre-multiply of log data

		// Deal with the 'up axis' rotation
		matrix3x4_t rootTransform;
		RadianEuler angles( M_PI / 2.0f, 0.0f, M_PI / 2.0f );
		if ( bHasPreTransform )
		{
			AngleMatrix( angles, rootTransform );
			ConcatTransforms( rootTransform, preTransform, preTransform );
		}
		else
		{
			AngleMatrix( angles, preTransform );
		}
		bHasPreTransform = true;
	}

	if ( !bHasPreTransform && !bHasPostTransform )
		return;

	if ( !bImport )
	{
		if ( bHasPreTransform )
		{
			MatrixInvert( preTransform, preTransform );
		}
		if ( bHasPostTransform )
		{
			MatrixInvert( postTransform, postTransform );
		}
	}

	for ( int i = 0; i < nLayerCount; ++i )
	{
		if ( logType == AT_VECTOR3 )
		{
			CDmeVector3LogLayer *pPositionLog = CastElement< CDmeVector3LogLayer >( pChannel->GetLog()->GetLayer( i ) );
			if ( bHasPreTransform )
			{
				RotatePositionLog( pPositionLog, preTransform );
			}

			// At the moment, we don't support anything but post-rotation. (which doesn't affect the translation log)
			// Post-translation would be tricky because we'd need to read the quat logs
			// to figure out how to translate in local space.
			if ( bHasPostTransform )
			{
				Assert( fabs( postTransform[0][3] ) < 1e-3 && fabs( postTransform[1][3] ) < 1e-3 && fabs( postTransform[2][3] ) < 1e-3 );
			}
		}
		else
		{
			CDmeQuaternionLogLayer *pOrientationLog = CastElement< CDmeQuaternionLogLayer >( pChannel->GetLog()->GetLayer( i ) );
			if ( bHasPreTransform )
			{
				RotateOrientationLog( pOrientationLog, preTransform, true );
			}
			if ( bHasPostTransform )
			{
				RotateOrientationLog( pOrientationLog, postTransform, false );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Expands channels clip time to encompass log
//-----------------------------------------------------------------------------
void FixupChannelsClipTime( CDmeChannelsClip *pChannelsClip, CDmeLog *pLog )
{
	if ( pLog->IsEmpty() )
		return;

	// Expand the channels clip to include the entire channel
	DmeTime_t st = pLog->GetBeginTime();
	DmeTime_t et = pLog->GetEndTime();
	st = pChannelsClip->FromChildMediaTime( st, false );
	et = pChannelsClip->FromChildMediaTime( et, false );
	if ( et < pChannelsClip->GetEndTime() )
	{
		et = pChannelsClip->GetEndTime();
	}
	if ( st < pChannelsClip->GetStartTime() )
	{
		DmeTime_t tDelta = pChannelsClip->GetStartTime() - st;
		DmeTime_t tOffset = pChannelsClip->GetTimeOffset();
		pChannelsClip->SetStartTime( st );
		pChannelsClip->SetTimeOffset( tOffset - tDelta );
		pChannelsClip->SetDuration( pChannelsClip->GetDuration() + tDelta );
	}
	else
	{
		st = pChannelsClip->GetStartTime();
	}
	DmeTime_t duration = et - st;
	if ( duration > pChannelsClip->GetDuration() )
	{
		pChannelsClip->SetDuration( duration );
	}
}

//-----------------------------------------------------------------------------
// Expands channels clip time to encompass log
//-----------------------------------------------------------------------------
void FixupChannelsClipTime( CDmeChannel *pChannel, CDmeLog *pLog )
{
	CUtlVector< CDmeChannelsClip* > clips;
	FindAncestorsReferencingElement( pChannel, clips );
	int nCount = clips.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		FixupChannelsClipTime( clips[i], pLog );
	}
}

bool ImportChannel( CDmeChannel *pChannel, CDmeChannelsClip *pChannelsClip )
{
	if ( !pChannel )
		return false;

	CDmeChannel *pImportChannel = FindImportChannel( pChannel, pChannelsClip );
	if ( !pImportChannel )
		return false;

	// Switch the log over
	CDmeLog *pImportLog = pImportChannel->GetLog();
	pChannel->SetLog( pImportLog );
	pImportChannel->SetLog( NULL );
	pImportLog->SetFileId( pChannel->GetFileId(), TD_DEEP );

	TransformBoneChannel( pChannel, true );

	// Expand the channels clip to include the entire channel
	FixupChannelsClipTime( pChannel, pChannel->GetLog() );

	return true;
}

void GetChannelsForControl( const CDmElement *control, CDmeChannel *channels[LOG_PREVIEW_MAX_CHANNEL_COUNT] )
{
	const CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( control );

	if ( pTransformControl )
	{
		CDmeChannel *ch1 = pTransformControl->GetPositionChannel();
		CDmeChannel *ch2 = pTransformControl->GetOrientationChannel();

		channels[ LOG_PREVIEW_POSITION ] = ch1;
		channels[ LOG_PREVIEW_ORIENTATION ] = ch2;
		for ( int i = LOG_PREVIEW_TRANSFORM_CHANNEL_COUNT; i < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++i )
		{
			channels[i] = NULL;
		}
		return;
	}

	if ( IsStereoControl( control ) )
	{
		channels[ LOG_PREVIEW_VALUE ] = NULL;
		channels[ LOG_PREVIEW_VALUE_LEFT  ] = control->GetValueElement< CDmeChannel >( "leftvaluechannel" );
		channels[ LOG_PREVIEW_VALUE_RIGHT ] = control->GetValueElement< CDmeChannel >( "rightvaluechannel" );
	}
	else
	{
		channels[ LOG_PREVIEW_VALUE ] = control->GetValueElement< CDmeChannel >( "channel" );
		channels[ LOG_PREVIEW_VALUE_LEFT  ] = NULL;
		channels[ LOG_PREVIEW_VALUE_RIGHT ] = NULL;
	}

	for ( int i = LOG_PREVIEW_FLEX_CHANNEL_COUNT; i < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++i )
	{
		channels[i] = NULL;
	}
}

void GetChannelsForControl( const CDmElement *pControl, CUtlVector< CDmeChannel* > &channels )
{
	if ( !pControl )
		return;

	CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
	GetChannelsForControl( pControl, ctrlChannels );
	for ( int j = 0; j < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++j )
	{
		if ( !ctrlChannels[ j ] )
			continue;

		channels.AddToTail( ctrlChannels[ j ] );
	}
}

void GetControlChannelsForAnimSet( CDmeAnimationSet *pAnimSet, CUtlVector< CDmeChannel* > &channels )
{
	CDmaElementArray< CDmElement > &controls = pAnimSet->GetControls();
	int nControls = controls.Count();
	for ( int i = 0; i < nControls; ++i )
	{
		GetChannelsForControl( controls[ i ], channels );
	}
}

void ImportAnimation( CDmeChannelsClip *pImportedChannelsClip, CDmeAnimationSet *pAnimSet, int *pNumMatchingChannels, int *pNumMissingChannels, int *pNumSkippedChannels )
{
	*pNumMatchingChannels = 0;
	*pNumMissingChannels = 0;

	const CDmaElementArray< CDmElement > &controls = pAnimSet->GetControls();
	int nControls = controls.Count();
	for ( int ci = 0; ci < nControls; ++ci )
	{
		CDmElement *ctrl = controls[ ci ];
		if ( !ctrl )
			continue;

		CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
		GetChannelsForControl( ctrl, ctrlChannels );

		for ( int i = 0; i < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++i )
		{
			CDmeChannel *pChannel = ctrlChannels[ i ];
			if ( !pChannel )
				continue;

			bool bSuccess = ImportChannel( pChannel, pImportedChannelsClip );
			++( bSuccess ? *pNumMatchingChannels : *pNumMissingChannels );
		}
	}

	*pNumSkippedChannels = pImportedChannelsClip->m_Channels.Count() - *pNumMatchingChannels;
}


CDmeAnimationSet *CreateEmptyAnimationSet( CDmeFilmClip *pClip, const char *pSetName, CDmeChannelsClip **ppChannelsClip /*= NULL*/, CDmeControlGroup **ppControlGroup /*= NULL*/)
{
	CDmeAnimationSet *pAnimationSet = CreateElement< CDmeAnimationSet >( pSetName, pClip->GetFileId() );
	Assert( pAnimationSet );

	CDmeChannelsClip* pChannelsClip = CreateChannelsClip( pAnimationSet, pClip );
	if ( ppChannelsClip )
	{
		*ppChannelsClip = pChannelsClip;
	}

	CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, "all" );
	if ( ppControlGroup )
	{
		*ppControlGroup = pGroup;
	}

	return pAnimationSet;
}


CDmeAnimationSet *CreateAnimationSetForDag( CDmeFilmClip *pClip, const char *pSetName, CDmeDag *pDag )
{
	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeControlGroup *pGroup = NULL;
	CDmeAnimationSet *pAnimationSet = CreateEmptyAnimationSet( pClip, pSetName, &pChannelsClip, &pGroup );
	
	AddTransformControlsToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pDag->GetTransform(), "transform" );

	return pAnimationSet;
}


struct FloatControlParams_t
{
	char *pAttrName;
	float flMinValue;
	float flMaxValue;
	float flDefaultValue;
};

FloatControlParams_t g_cameraControlParams[] = 
{
	{ "fieldOfView",	10.0f,	  120.0f,	  30.0f },
	{ "focalDistance",	 1.0f,	  200.0f,	  72.0f },
	{ "aperture",		 0.0f,	   10.0f,	   0.2f },
	{ "toneMapScale",	 0.001f,   10.0f,	   0.28f },
	{ "bloomScale",		 0.0f,	   10.0f,	   0.28f },
	{ "SSAOBias",		 0.0f,	    0.01f,	   0.0005f },
	{ "SSAOStrength",	 0.0f,	   25.0f,	   1.0f },
	{ "SSAORadius",		 0.0f,	   25.0f,	  15.0f },
};

CDmeAnimationSet *CreateAnimationSet( CDmeFilmClip *pClip, const char *pSetName, CDmeCamera *pCamera )
{
	if ( !pClip || !pCamera )
		return NULL;

	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeControlGroup *pGroup = NULL;
	CDmeAnimationSet *pAnimationSet = CreateEmptyAnimationSet( pClip, pSetName, &pChannelsClip, &pGroup );

	// Associate this animation set with a specific camera
	pAnimationSet->SetValue( "camera", pCamera );

	int nFloatControls = ARRAYSIZE( g_cameraControlParams );
	for ( int i = 0; i < nFloatControls; ++i )
	{
		const FloatControlParams_t &fcp = g_cameraControlParams[ i ];
		AddFloatControlToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pCamera->GetAttribute( fcp.pAttrName ), fcp.flMinValue, fcp.flMaxValue, fcp.flDefaultValue );
	}

	AddTransformControlsToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pCamera->GetTransform(), "transform" );

	return pAnimationSet;
}


FloatControlParams_t g_lightControlParams[] = 
{
	{ "intensity",					 0.0f,	  10.0f,	  1.0f },
	{ "ambientIntensity",			 0.0f,	   1.0f,	  0.25f },
	{ "horizontalFOV",				10.0f,	 120.0f,	 45.0f },
	{ "verticalFOV",				10.0f,	 120.0f,	 45.0f },
	{ "radius",						 0.0f,	  10.0f,	  0.0f },
	{ "shadowFilterSize",			 0.0f,	  10.0f,	  3.0f },
	{ "shadowAtten",				 0.0f,	   1.0f,	  1.0f },
	{ "minDistance",				 0.0f,	 300.0f,	 10.0f },
	{ "maxDistance",				60.0f,	1200.0f,	600.0f },
	{ "constantAttenuation",		 0.0f,	1000.0f,	  1.0f },
	{ "linearAttenuation",			 0.0f,	1000.0f,	  0.0f },
	{ "quadraticAttenuation",		 0.0f,	1000.0f,	  0.0f },
	{ "shadowDepthBias",			 0.0f,	   0.001f,	  0.00008f },
	{ "shadowSlopeScaleDepthBias",	 0.0f,	  10.0f,	  2.0f },
	{ "farZAtten",					 0.0f,	1200.0f,	750.0f },
	{ "nearEdge",					 0.0f,	   5.0f,	  2.0f },
	{ "farEdge",					 0.0f,	 200.0f,	100.0f },
	{ "cutOn",						 0.0f,	 200.0f,	 10.0f },
	{ "cutOff",						 0.0f,	1200.0f,	650.0f },
	{ "volumetricIntensity",		 0.0f,	  10.0f,	  1.0f },
	{ "noiseStrength",				 0.0f,	   1.0f,	  0.8f },
	{ "width",						 0.0f,	  10.0f,	  0.3f },
	{ "edgeWidth",					 0.0f,	  10.0f,	  0.05f },
	{ "height",						 0.0f,	  10.0f,	  0.3f },
	{ "edgeHeight",					 0.0f,	  10.0f,	  0.05f },
};


CDmeAnimationSet *CreateAnimationSet( CDmeFilmClip *pClip, const char *pSetName, CDmeProjectedLight *pLight )
{
	if ( !pClip || !pLight )
		return NULL;

	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeControlGroup *pGroup = NULL;
	CDmeAnimationSet *pAnimationSet = CreateEmptyAnimationSet( pClip, pSetName, &pChannelsClip, &pGroup );

	// Associate this animation set with a specific camera
	pAnimationSet->SetValue( "light", pLight );

	int nLightControls = ARRAYSIZE( g_lightControlParams );
	for ( int i = 0; i < nLightControls; ++i )
	{
		const FloatControlParams_t &fcp = g_lightControlParams[ i ];
		AddFloatControlToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pLight->GetAttribute( fcp.pAttrName ), fcp.flMinValue, fcp.flMaxValue, fcp.flDefaultValue );
	}

	AddColorControlToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pLight->GetAttribute( "color" ) );

	AddTransformControlsToAnimationSet( pClip, pAnimationSet, pChannelsClip, pGroup, pLight->GetTransform(), "transform" );

	return pAnimationSet;
}


CDmeChannel *MoveOrCreateChannel( CDmeFilmClip *pFilmClip, CDmeChannelsClip *pDstChannelsClip, CDmElement *pControl, CDmAttribute *pInputAttr, CDmAttribute *pOutputAttr, const char *pChannelName )
{
	Assert( pInputAttr );
	Assert( pOutputAttr );

	CDmeChannelsClip *pSrcChannelsClip = NULL;
	CDmeChannel *pChannel = FindChannelTargetingElement( pFilmClip, pOutputAttr->GetOwner(), pOutputAttr->GetName(), &pSrcChannelsClip );
	if ( pChannel )
	{
		int idx = pSrcChannelsClip->m_Channels.Find( pChannel->GetHandle() );
		if ( idx != pSrcChannelsClip->m_Channels.InvalidIndex() )
		{
			pSrcChannelsClip->m_Channels.Remove( idx );

			if ( pSrcChannelsClip->m_Channels.Count() == 0 )
			{
				CDmeTrack *pTrack = GetParentTrack( pSrcChannelsClip );
				if ( pTrack )
				{
					pTrack->RemoveClip( pSrcChannelsClip );
					if ( pTrack->GetClipCount() == 0 )
					{
						CDmeTrackGroup *pTrackGroup = GetParentTrackGroup( pTrack );
						if ( pTrackGroup )
						{
							pTrackGroup->RemoveTrack( pTrack );
							if ( pTrackGroup->GetTrackCount() == 0 )
							{
								CDmeFilmClip *pClip = GetParentClip( pTrackGroup );
								if ( pClip )
								{
									pClip->RemoveTrackGroup( pTrackGroup );
								}
							}
						}
					}
				}
			}
		}
		pChannel->SetName( pChannelName );
	}
	else
	{
		pChannel = CreateElement< CDmeChannel >( pChannelName, pDstChannelsClip->GetFileId() );
	}
	pDstChannelsClip->m_Channels.AddToTail( pChannel );

	pChannel->SetInput( pInputAttr );
	pChannel->SetOutput( pOutputAttr );

	CDmeLog *pLog = pChannel->GetLog();
	if ( !pLog )
	{
		pLog = pChannel->CreateLog( pOutputAttr->GetType() );
	}
	if ( pSrcChannelsClip )
	{
		RetimeLogData( pSrcChannelsClip, pDstChannelsClip, pLog );
	}

	return pChannel;
}

void AddFloatControlToAnimationSet( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet, CDmeChannelsClip *pDstChannelsClip, CDmeControlGroup *pControlGroup, CDmAttribute *pSrcAttr, float flMin /*=0.0f*/, float flMax /*=1.0f*/, float flDefault /*=-FLT_MAX*/ )
{
	if ( pControlGroup )
	{
		CDmElement *pControl = pAnimSet->FindOrAddControl( pSrcAttr->GetName(), false );
		pControlGroup->AddControl( pControl );
	}

	if ( pSrcAttr->GetType() != AT_FLOAT )
		return;

	// create control
	const char *pAttrName = pSrcAttr->GetName();
	CDmElement *pControl = pAnimSet->FindOrAddControl( pAttrName, false );
	if ( !pControl )
		return;

	CDmAttribute *pControlValueAttr = pControl->AddAttribute( "value", AT_FLOAT );
	if ( !pControlValueAttr )
		return;

	// re-use old channel or create new one if none exists
	CDmElement *pTarget = pSrcAttr->GetOwner();
	CDmeChannel *pValueChannel = MoveOrCreateChannel( pFilmClip, pDstChannelsClip, pControl, pControlValueAttr, pSrcAttr, pAttrName );
	pValueChannel->SetMode( CM_PLAY );
	pControl->SetValue( "channel", pValueChannel );

	float flValue = pSrcAttr->GetValue< float >();

	if ( flMin > flValue )
	{
		flMin = flValue;
	}
	if ( flMax < flValue )
	{
		flMax = flValue;
	}

	if ( flMin != 0.0f || flMax != 1.0f )
	{
		flValue   = ( flValue   - flMin ) / ( flMax - flMin );
		flDefault = ( flDefault - flMin ) / ( flMax - flMin );

		// create rescale operator (slider 0..1 -> flMin..flMax)
		char exprname[ 256 ];
		V_snprintf( exprname, sizeof( exprname ), "%s_rescale", pAttrName );
		CDmeExpressionOperator *pExprOp = CreateElement< CDmeExpressionOperator >( exprname, pAnimSet->GetFileId() );
		pAnimSet->AddOperator( pExprOp );

		pExprOp->SetValue( "expr", "lerp(value, lo, hi)" );
		pExprOp->SetValue( "value", 0.0f );
		pExprOp->SetValue( "lo", flMin );
		pExprOp->SetValue( "hi", flMax );

		pValueChannel->SetOutput( pExprOp, "value" );

		float flScale = 1.0f / ( flMax - flMin );
		float flBias = -flMin * flScale;
		RemapFloatLogValues( pValueChannel, flBias, flScale );

		// create and setup scaled channel
		char channame[ 256 ];
		V_snprintf( channame, sizeof( channame ), "scaled_%s_channel", pAttrName );
		pDstChannelsClip->CreatePassThruConnection( channame, pExprOp, "result", pTarget, pAttrName );
	}

	pControl->SetValue( "value", flValue );
	pControl->SetValue( "defaultValue", clamp( flDefault, 0.0f, 1.0f ) );
}


void AddTransformControlsToAnimationSet( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet, CDmeChannelsClip *pDstChannelsClip, CDmeControlGroup *pControlGroup, CDmeTransform *pTransform, const char *pControlName )
{
	// Create a new transform control
	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pAnimSet->FindOrAddControl( pControlName, true ) );
	Assert( pTransformControl );
	if ( !pTransformControl )
		return;

	CDmAttribute *pInputAttr[ 2 ];	
	CDmAttribute *pOutputAttr[ 2 ];	
	pInputAttr[ 0 ] = pTransformControl->GetPositionAttr();
	pInputAttr[ 1 ] = pTransformControl->GetOrientationAttr();
	pOutputAttr[ 0 ] = pTransform->GetPositionAttribute();
	pOutputAttr[ 1 ] = pTransform->GetOrientationAttribute();
		
	for ( int i = 0 ; i < 2; ++i )
	{
		// re-use old channels or create new ones if none exist
		char channelName[ 256 ];
		V_snprintf( channelName, sizeof( channelName ), "%s_%s", pControlName, g_pSuffix[ i ] );
		CDmeChannel *pChannel = MoveOrCreateChannel( pFilmClip, pDstChannelsClip, pTransformControl, pInputAttr[ i ], pOutputAttr[ i ], channelName );
		pChannel->SetMode( CM_PLAY );
		if ( i == 0 )
		{
			pTransformControl->SetPositionChannel( pChannel );
			CDmeVector3Log *pPosLog = CastElement< CDmeVector3Log >( pChannel->GetLog() );
			if ( pPosLog && pPosLog->GetKeyCount() == 0 )
			{
				pPosLog->SetDefaultValue( pTransform->GetPosition() );
			}
		}
		else
		{
			pTransformControl->SetOrientationChannel( pChannel );
			CDmeQuaternionLog *pRotLog = CastElement< CDmeQuaternionLog >( pChannel->GetLog() );
			if ( pRotLog && pRotLog->GetKeyCount() == 0 )
			{
				pRotLog->SetDefaultValue( pTransform->GetOrientation() );
			}
		}
	}

	pTransformControl->SetPosition( pTransform->GetPosition() );
	pTransformControl->SetOrientation( pTransform->GetOrientation() );

	if ( pControlGroup )
	{
		pControlGroup->AddControl( pTransformControl );
	}
}


CDmElement *FindOrAddFloatControl( CDmeAnimationSet *pAnimSet, CDmeChannelsClip *pDstChannelsClip, CDmeControlGroup *pControlGroup, CDmAttribute *pSrcAttr, float flValue, float flDefaultValue, const char *pControlName, CDmAttribute *pDstAttr )
{
	CDmElement *pControl = pAnimSet->FindOrAddControl( pControlName, false );
	if ( !pControl )
		return NULL;

	if ( pControlGroup )
	{
		pControlGroup->AddControl( pControl );
	}

	pControl->SetValue( "value", flValue );
	pControl->SetValue( "defaultValue", flDefaultValue );

	// create control -> packop channel
	CDmeChannel *pValueChannel = CreateElement< CDmeChannel >( "pack_color_channel", pDstChannelsClip->GetFileId() );
	pValueChannel->SetInput( pControl, "value" );
	pValueChannel->SetOutput( pDstAttr );
	pValueChannel->SetMode( CM_PLAY );
	pDstChannelsClip->m_Channels.AddToTail( pValueChannel );
	pControl->SetValue( "channel", pValueChannel );

	return pControl;
}

void AddColorControlToAnimationSet( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet, CDmeChannelsClip *pDstChannelsClip, CDmeControlGroup *pControlGroup, CDmAttribute *pSrcAttr )
{
	if ( pSrcAttr->GetType() != AT_COLOR )
		return;

	const char *pAttrName = pSrcAttr->GetName();

	// create pack color operator (r/g/b/a slider 0..1 -> color 0..255)
	char opname[ 256 ];
	V_snprintf( opname, sizeof( opname ), "%s_pack", pAttrName );
	CDmePackColorOperator *pPackOp = CreateElement< CDmePackColorOperator >( opname, pAnimSet->GetFileId() );
	pAnimSet->AddOperator( pPackOp );

	// create and setup packed (color) channel
	char channame[ 256 ];
	CDmElement *pTarget = pSrcAttr->GetOwner();
	V_snprintf( channame, sizeof( channame ), "%s_%s_channel", pTarget->GetName(), pAttrName );
	pDstChannelsClip->CreatePassThruConnection( channame, pPackOp, "color", pTarget, pAttrName );

	// create controls
	Color color = pSrcAttr->GetValue< Color >();
	char controlname[ 256 ];
	V_snprintf( controlname, sizeof( controlname ), "%s_red", pAttrName );
	FindOrAddFloatControl( pAnimSet, pDstChannelsClip, pControlGroup, pSrcAttr, color.r() / 255.0f, 1.0f, controlname, pPackOp->GetAttribute( "red" ) );
	V_snprintf( controlname, sizeof( controlname ), "%s_green", pAttrName );
	FindOrAddFloatControl( pAnimSet, pDstChannelsClip, pControlGroup, pSrcAttr, color.g() / 255.0f, 1.0f, controlname, pPackOp->GetAttribute( "green" ) );
	V_snprintf( controlname, sizeof( controlname ), "%s_blue", pAttrName );
	FindOrAddFloatControl( pAnimSet, pDstChannelsClip, pControlGroup, pSrcAttr, color.b() / 255.0f, 1.0f, controlname, pPackOp->GetAttribute( "blue" ) );
	V_snprintf( controlname, sizeof( controlname ), "%s_alpha", pAttrName );
	FindOrAddFloatControl( pAnimSet, pDstChannelsClip, pControlGroup, pSrcAttr, color.a() / 255.0f, 1.0f, controlname, pPackOp->GetAttribute( "alpha" ) );
}

void AddLocalViewTargetControl( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet, CDmeGameModel *pGameModel, CDmeChannelsClip *pChannelsClip )
{
	CDmeControlGroup *pControlGroup = pAnimSet->FindOrAddControlGroup( NULL, EYES_CONTROL_GROUP );
	CDmAttribute *pAttr = pGameModel->AddAttribute( "localViewTargetFactor", AT_FLOAT );
	AddFloatControlToAnimationSet( pFilmClip, pAnimSet, pChannelsClip, pControlGroup, pAttr );
}

void AddEyeConvergenceControl( CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, CDmeChannelsClip *pChannelsClip )
{
	const char *pControlName = "eyes_convergence";
	if ( !pAnimationSet->FindControl( "eyes_updown" ) && !pAnimationSet->FindControl( "eyes_rightleft" ) )
		return;

	pGameModel->AddAttribute( "eyes_convergence", AT_FLOAT );

	CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, EYES_CONTROL_GROUP );
	if ( pGroup )
	{
		CDmElement *pControl = pAnimationSet->FindOrAddControl( pControlName, false );
		pGroup->AddControl( pControl );
	}

	// control -> value channel -> scaleop -> passthru channel -> gamemodel

	const float flMinValue = -45.0f;
	const float flMaxValue = 45.0f;
	const float flDefaultValue = ( 0.0f - flMinValue ) / ( flMaxValue - flMinValue );

	// create control
	CDmElement *pControl = pAnimationSet->FindOrAddControl( pControlName, false );
	if ( !pControl )
		return;

	pControl->SetValue( "value", flDefaultValue );
	pControl->SetValue( "defaultValue", flDefaultValue );

	// create rescale operator (slider 0..1 -> flMinValue..flMaxValue)
	CDmeExpressionOperator *pExprOp = CreateElement< CDmeExpressionOperator >( "eye_convergence_rescale", pAnimationSet->GetFileId() );
	pExprOp->SetValue( "expr", "lerp(value, lo, hi)" );
	pExprOp->SetValue( "value", 0.0f );
	pExprOp->SetValue( "lo", flMinValue );
	pExprOp->SetValue( "hi", flMaxValue );
	pAnimationSet->AddOperator( pExprOp );

	// create control -> scaleop channel
	CDmeChannel *pValueChannel = CreateElement< CDmeChannel >( "eye_convergence_channel", pChannelsClip->GetFileId() );
	pValueChannel->SetInput( pControl, "value" );
	pValueChannel->SetOutput( pExprOp, "value" );
	pValueChannel->SetMode( CM_PLAY );
	pChannelsClip->m_Channels.AddToTail( pValueChannel );
	pControl->SetValue( "channel", pValueChannel );

	// create scaleop -> packvectorop channel
	pChannelsClip->CreatePassThruConnection( "scaled_eye_convergence_channel", pExprOp, "result", pGameModel, "eyes_convergence" );
}

void AddViewTargetControl( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimationSet, CDmeGameModel *pGameModel, CDmeChannelsClip *pChannelsClip )
{
	const char *pControlName = "viewTarget";
	if ( !pAnimationSet->FindControl( "eyes_updown" ) && !pAnimationSet->FindControl( "eyes_rightleft" ) )
		return;

	CDmeControlGroup *pGroup = pAnimationSet->FindOrAddControlGroup( NULL, EYES_CONTROL_GROUP );

	bool bViewTargetInvalid = false;
	CDmAttribute *pViewTargetAttr = pGameModel->AddAttributeElement< CDmeDag >( "viewTargetDag" );
	CDmeDag *pViewTargetDag = pViewTargetAttr->GetValueElement< CDmeDag >();
	if ( !pViewTargetDag )
	{
		pViewTargetDag = CreateElement< CDmeDag >( "viewTarget", pGameModel->GetFileId() );
		pViewTargetAttr->SetValue( pViewTargetDag );
		bViewTargetInvalid = true;
	}

	if ( pGameModel->FindChild( pViewTargetDag ) < 0 )
	{
		pGameModel->AddChild( pViewTargetDag );
	}

	CDmeTransform *pTransform = pViewTargetDag->GetTransform();
	if ( !pTransform )
	{
		pTransform = CreateElement< CDmeTransform >( "viewTarget", pGameModel->GetFileId() );
		pViewTargetDag->SetValue( "transform", pTransform );
		bViewTargetInvalid = true;
	}
	else
	{
		pTransform->SetName( "viewTarget" );
	}

	if ( bViewTargetInvalid )
	{
		// TODO - calculate a viewtarget 32" in front of "eyes" attachment of gamemodel
		pTransform->SetPosition( Vector( 32.0f, 0.0f, 64.0f ) );
	}

	AddTransformControlsToAnimationSet( pFilmClip, pAnimationSet, pChannelsClip, pGroup, pTransform, pControlName );
}










