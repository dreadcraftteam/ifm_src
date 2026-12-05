//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "sfmobjects/sfmrigbuildcontext.h"

#include "sfmobjects/sfmrigutils.h"

#include "movieobjects/dmechannel.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetimeselection.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmerigconstraintoperators.h"
#include "movieobjects/dmetimeframe.h"
#include "tier3/tier3.h"
#include "bone_setup.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "tier1/fmtstr.h"
#include "tier1/UtlBuffer.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CRigBuildContext::~CRigBuildContext()
{
	delete m_pStudioHdr;
}


//-----------------------------------------------------------------------------
// Purpose: Determine if the rig context is currently in a valid state
//-----------------------------------------------------------------------------
bool CRigBuildContext::IsValid()
{
	if ( !m_bValid )
		return false;
	if ( !m_hAnimationSet ||
		!m_hShot ||
		!m_hGameModel ||
		!m_hRigSceneRoot )
		return false;
	if ( !m_pStudioHdr )
		return false;
	return true;
}


//-----------------------------------------------------------------------------
// Create channels for transform data
//-----------------------------------------------------------------------------
void CRigBuildContext::CreateTransformChannels( CDmeDag *pDag, const char* baseName, CDmeChannelsClip *pChannelsClip )
{
	CDmeTransform *pTransform = pDag->GetTransform();
	Assert( pTransform );
	char name[ 256 ];

	// create, connect and cache bonePos channel
	Q_snprintf( name, sizeof( name ), "%s_%s", baseName, g_pSuffix[ 0 ] );
	CDmeChannel *pPosChannel = CreateElement< CDmeChannel >( name, pChannelsClip->GetFileId() );
	pPosChannel->SetMode( CM_PLAY );
	pPosChannel->SetOutput( pTransform, "position" );
	pPosChannel->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );
	pChannelsClip->m_Channels.AddToTail( pPosChannel );

	// Create the position log and set the initial value.
	CDmeTypedLog< Vector > *pPositionLog = pPosChannel->CreateLog< Vector >();
	if ( pPositionLog )
	{
		pPositionLog->SetKey( DMETIME_ZERO, pTransform->GetPosition() );
	}


	CDmElement *control = CreateRigAnimationSetControl( m_hAnimationSet, pDag, pPosChannel, 0 );
	AddControlToAnimationSetRig( m_hAnimationSet, "main", "RigRoot", control->GetName() );

	// create, connect and cache boneRot channel
	Q_snprintf( name, sizeof( name ), "%s_%s", baseName, g_pSuffix[ 1 ] );
	CDmeChannel *pRotChannel = CreateElement< CDmeChannel >( name, pChannelsClip->GetFileId() );
	pRotChannel->SetMode( CM_PLAY );
	pRotChannel->SetOutput( pTransform, "orientation" );
	pRotChannel->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );
	pChannelsClip->m_Channels.AddToTail( pRotChannel );

	// Create the orientation log and set the initial value.
	CDmeTypedLog< Quaternion > *pOrientationLog = pRotChannel->CreateLog< Quaternion >();
	if ( pOrientationLog )
	{
		pOrientationLog->SetKey( DMETIME_ZERO, pTransform->GetOrientation() );
	}

	control = CreateRigAnimationSetControl( m_hAnimationSet, pDag, pRotChannel, 1 );
	AddControlToAnimationSetRig( m_hAnimationSet, "main", "RigRoot", control->GetName() );

}

void CRigBuildContext::CreateWeightChannels( CDmeRigBaseConstraintOperator *pConstraint, int nCount, CDmeDag *const pRigHandles[] )
{
	if ( !pConstraint )
		return;

	CDmElement *pGroup = m_hAnimationSet->FindOrAddSelectionGroup( NULL, "Rig" );
	CDmElement *pMainGroup = m_hAnimationSet->FindOrAddSelectionGroup( pGroup, "main" );
	CDmElement *pConstraintWeightsGroup = m_hAnimationSet->FindOrAddSelectionGroup( pMainGroup, "ConstraintWeights" );
	CDmElement *pControlConstraintGroup = m_hAnimationSet->FindOrAddSelectionGroup( pConstraintWeightsGroup, pConstraint->GetName() );
	const CDmaElementArray< CDmeConstraintTarget > &targetList = pConstraint->GetTargets();

	for ( int i = 0; i < targetList.Count(); ++i )
	{
		CDmeConstraintTarget *target = targetList[ i ];
		if ( !target )
			continue;

		CDmeDag *pHandle = target->GetDag();
		if ( !pHandle )
			continue;

		// Only create channels for the new for new handles!!!
		int j = 0;
		for ( ; j < nCount; ++j )
		{
			if ( pRigHandles[ j ] == pHandle )
				break;
		}

		if ( j >= nCount )
			continue;

		// create, connect and cache bonePos channel
		char name[ 256 ];
		Q_snprintf( name, sizeof( name ), "rig_%s - %s targetWeight", pConstraint->GetName(), pHandle->GetName() );
		CDmeChannel *pWeightChannel = CreateElement< CDmeChannel >( name, m_hDstChannelsClip->GetFileId() );
		pWeightChannel->SetMode( CM_PLAY );
		pWeightChannel->CreateLog( AT_FLOAT );
		// Add a single key at the correct value
		pWeightChannel->SetOutput( target->GetWeightAttribute() );
		pWeightChannel->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );
		m_hDstChannelsClip->m_Channels.AddToTail( pWeightChannel );

		((CDmeFloatLog *)pWeightChannel->GetLog())->InsertKey( DMETIME_ZERO, target->GetWeight() );

		// The handle needs to show up in the animation set
		CDmElement *control = CreateElement< CDmeTransformControl >( CFmtStr( "rig_%s - weight", pHandle->GetName() ), m_hAnimationSet->GetFileId() );
		Assert( control );
		control->SetValue< bool >( "transform", false );
		control->SetValue( "baseName", name );
		control->SetValue< bool >( "rig", true );

		if ( m_hAnimationSet )
		{
			m_hAnimationSet->GetControls().AddToTail( control );
		}

		control->SetValue< float >( "value", target->GetWeight() );
		control->SetValue( "channel", pWeightChannel );
		pWeightChannel->SetInput( control, "value" );

		m_hAnimationSet->AddControlToSelectionGroup( pControlConstraintGroup, control->GetName() );
	}
}

void CRigBuildContext::AttachInit()
{
	Assert( m_bValid );

	CDmeDag *root = FindSceneRoot();
	if ( root )
	{
		m_bValid = false;
		Msg( "Can't attach rig to animation set, one is already attached (%s)!!!\n", root->GetName() );
		return;
	}

	matrix3x4_t abs;
	m_hGameModel->GetAbsTransform( abs );
	// Now put the CDmeGameModel from the animation set into the reference pose
	Vector pos[ MAXSTUDIOBONES ];
	QuaternionAligned q[ MAXSTUDIOBONES ];

	GetReferencePose( *m_pStudioHdr, abs, 0, pos, q, m_ReferencePoseBoneToWorld );
	// GetCurrentPose( *m_pStudioHdr, m_hGameModel, abs, pos, q, m_ReferencePoseBoneToWorld );

	m_hRigSceneRoot = CreateElement< CDmeDag >( CFmtStr( "Rig%d", m_nRigNumber++ ) , m_hAnimationSet->GetFileId()  );
	m_hRigSceneRoot->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );
	m_hRigSceneRoot->GetTransform()->SetTransform( abs ); 
	m_hShot->GetScene()->AddChild( m_hRigSceneRoot );

	// Creates pos/rot channels for the root node
	CreateTransformChannels( m_hRigSceneRoot, m_hRigSceneRoot.Get()->GetName(), m_hDstChannelsClip );

	// Bind the rig root to the model root so that any animation on the root of the model is represented in the rig root.
	m_hRigSceneRoot->BindTransformToDmeDag( m_hGameModel.Get(), m_timeSelection, m_hMovie.Get(), vec3_origin );
}

void CRigBuildContext::DetachInit()
{
	m_hRigSceneRoot = FindSceneRoot();
	if ( !m_hRigSceneRoot )
	{
		m_bValid = false;
		Msg( "Can't detach rig from animation set, unable to locate rig scene root node\n" );
		return;
	}

	m_DetachChannels.RemoveAll();

	// Now find all of the rig handle elements
	int c = m_hDstChannelsClip->m_Channels.Count();
	for ( int i = 0 ; i < c; ++i )
	{
		CDmeChannel *ch = CastElement< CDmeChannel >( m_hDstChannelsClip->m_Channels[ i ] );
		if ( !ch )
			continue;
		if ( ch->GetValueElement< CDmeAnimationSet >( "animationset" ) != m_hAnimationSet )
			continue;

		m_DetachChannels.AddToTail( ch );
	}

	// Now find all of the constraints
	CDmaElementArray< CDmeOperator > &ops = m_hShot->GetOperators();
	c = ops.Count();
	for ( int i = 0; i < c; ++i )
	{
		CDmeRigBaseConstraintOperator *op = CastElement< CDmeRigBaseConstraintOperator >( ops[ i ] );
		if ( !op || !op->HasAttribute( "animationset" ) )
			continue;
		if ( m_hAnimationSet->GetHandle() != op->GetValue< DmElementHandle_t >( "animationset" ) )
			continue;
		m_Constraints.AddToTail( CDmeHandle< CDmeRigBaseConstraintOperator >( op ) );
	}

	c = m_hRigSceneRoot->GetChildCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeRigHandle *child = CastElement< CDmeRigHandle >( m_hRigSceneRoot->GetChild( i ) );
		if ( !child )
			continue;

		InsertSubHandles_R( child );
	}
}



//------------------------------------------------------------------------------
// Purpose: Find the channels that are targeting the transform of the specified 
// dag node.
//------------------------------------------------------------------------------
void CRigBuildContext::FindChannelsForDag( CDmeDag* pDagNode, CUtlRBTree< CDmeOperator * > &operators  )
{
	if ( pDagNode == NULL )
		return;

	// Get the transform used by the dag node
	CDmeTransform *pTransform = pDagNode->GetTransform();
	if ( pTransform == NULL )
		return;

	// Find all of the channels which reference the transform
	CUtlVector< CDmeChannel * > list;
	FindAncestorsReferencingElement< CDmeChannel >( pTransform, list );

	// Add each of the channels to the provided operators list
	int nChannels = list.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = list[ i ];
		CDmeOperator *pOperator = CastElement< CDmeOperator >( pChannel );
		if ( pOperator )
		{
			operators.Insert( pOperator );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Find the channels that are targeting the specified bone and then
// recursively find the channels targeting its children.
//-----------------------------------------------------------------------------
void CRigBuildContext::FindBoneChannels_R( CDmeDag *pBone, CUtlRBTree< CDmeOperator * > &operators )
{
	// Find all of the channels targeting the bone.
	FindChannelsForDag( pBone, operators );

	// Find all of the channels targeting the children of the bone or any of their descendants.
	for ( int i = 0; i < pBone->GetChildCount(); ++i )
	{
		FindBoneChannels_R( pBone->GetChild( i ), operators );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Find the channels that are targeting the specified bone or any of 
// its descendants.
//-----------------------------------------------------------------------------
void CRigBuildContext::FindBoneChannels( CUtlRBTree< CDmeOperator * > &operators )
{
	FindChannelsForDag( m_hGameModel, operators );

	for ( int i = 0; i < m_hGameModel->GetChildCount(); ++i )
	{
		FindBoneChannels_R( m_hGameModel->GetChild( i ), operators );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Find all of the channels that are targeting any of the rig handles
// used by the rig.
//-----------------------------------------------------------------------------
void CRigBuildContext::FindRigHandleChannels( CUtlRBTree< CDmeOperator * > &operators )
{
	FindChannelsForDag( m_hRigSceneRoot, operators );

	int handleCount = m_RigHandles.Count();

	for ( int iHandle = 0; iHandle < handleCount; ++iHandle )
	{
		FindChannelsForDag( m_RigHandles[ iHandle ], operators );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Find all of the operators associated with the rig that are needed 
// for the detach operation, this includes the constraint operators as well as
// the channels operating on the rig handles.
//-----------------------------------------------------------------------------
void CRigBuildContext::DetachGatherAllOperators( CUtlRBTree< CDmeOperator * > &operators )
{
	CUtlVector< DmElementHandle_t > ops;
	m_hShot->CollectOperators( ops );

	for ( int i = 0; i < ops.Count(); ++i )
	{
		CDmeOperator *pOp = GetElement< CDmeOperator >( ops[ i ] );
		if ( pOp )
		{
			operators.Insert( pOp );
		}
	}

	for ( int i = 0; i < m_Constraints.Count(); ++i )
	{
		if ( operators.Find( m_Constraints[ i ] ) == operators.InvalidIndex() )
		{
			operators.Insert( m_Constraints[ i ] );
		}
	}

	// Find any channels that are targeting the rig handles
	FindRigHandleChannels( operators );
}


bool OperatorLessFunc( CDmeOperator * const &lhs, CDmeOperator * const &rhs )
{
	return lhs->GetSortKey() < rhs->GetSortKey();
}

// Then we drive time from the first to last needed sample (assumes logs are all aligned)
// We put the rig channels into playback and then operate on the necessary items
// Finally, we delete all of the Rig handles, Rig constraint operators, etc, and then transfer the pure bone channels into
//  the channels clip
void CRigBuildContext::PerformDetach()
{
	CUtlRBTree< CDmeOperator * > currentChannels( 0, 0, &OperatorLessFunc );
	DetachGatherAllOperators( currentChannels );

	CUtlVector< CDmeChannel * > onlyChannels;
	for ( int i = currentChannels.FirstInorder(); i != currentChannels.InvalidIndex(); i = currentChannels.NextInorder( i ) )
	{
		CDmeChannel *ch = CastElement< CDmeChannel >( currentChannels[ i ] );
		if ( ch )
		{
			onlyChannels.AddToTail( ch );
			Msg( "Channel %s\n", currentChannels[ i ]->GetName() );
			SpewChannel( ch );
		}
	}

	// Now run the rig through the timestamps in the related logs
	CUtlRBTree< DmeTime_t > logtimes( 0, 0, DefLessFunc( DmeTime_t ) );
	for ( int i = 0; i < (int)currentChannels.Count(); ++i )
	{
		CDmeChannel *ch = CastElement< CDmeChannel >( currentChannels[ i ] );
		if ( ch )
		{
			CDmeLog *log = ch->GetLog();
			if ( log )
			{
				int keyCount = log->GetKeyCount();
				for ( int j = 0 ; j < keyCount; ++j )
				{
					DmeTime_t keyTime = log->GetKeyTime( j );
					if ( keyTime != DMETIME_MINTIME && 
						keyTime != DMETIME_MAXTIME )
					{
						if ( logtimes.Find( keyTime ) == logtimes.InvalidIndex() )
						{
							logtimes.Insert( keyTime );
						}
					}
				}
			}
		}
	}

	studiohdr_t *hdr = m_hGameModel->GetStudioHdr();
	CStudioHdr studioHdr( hdr );

	CUtlVector< CDmeChannel * > boneChannels;
	// Create a set of pure bone channels and bones for the dmegamemodel
	DetachCreateBoneChannels( studioHdr, boneChannels );

	int count = logtimes.Count();
	int visited = 0;
	// Now Operate() all of the relevant channels and Record() the bone channels
	for ( int i = logtimes.FirstInorder(); i != logtimes.InvalidIndex(); i = logtimes.NextInorder( i ) )
	{
		++visited;

		if ( visited > 10 )
			break;


		if ( !(visited % 50 ) )
		{
			float f = 100.0f * ( float )visited / (float)( count - 1 );
			Msg( "%d/%d %.2f %%\n",
				visited,
				count, f );
		}

		DmeTime_t t = logtimes[ i ];

		for ( int j = 0; j < onlyChannels.Count(); ++j )
		{
			CDmeChannel *ch = onlyChannels[ j ];
			ch->SetMode( CM_PLAY );
			ch->SetCurrentTime( t );
		}

		for ( int j = currentChannels.FirstInorder(); j != currentChannels.InvalidIndex(); j = currentChannels.NextInorder( j ) )
		{
			CDmeOperator *pOperator = currentChannels[ j ];
			pOperator->Operate();
		}

		for ( int j = currentChannels.FirstInorder(); j != currentChannels.InvalidIndex(); j = currentChannels.NextInorder( j ) )
		{
			CDmeOperator *pOperator = currentChannels[ j ];
			pOperator->Operate();
		}

		for ( int j = 0; j < boneChannels.Count(); ++j )
		{
			CDmeChannel *ch = boneChannels[ j ];

			CDmAttribute *pFromAttr = ch->GetFromAttribute();
			CDmAttribute *pToAttr = ch->GetToAttribute();

			ch->SetCurrentTime( t );

			// Now grab existing bone transform

			pFromAttr->SetValue( pToAttr );

			ch->Record();
		}
	}

	SpewChannel( boneChannels[ 0 ] );
	SpewChannel( boneChannels[ 1 ] );
	SpewChannel( boneChannels[ 2 ] );
	SpewChannel( boneChannels[ 3 ] );

	// Remove constraint operators
	for ( int i = 0; i < m_Constraints.Count(); ++i )
	{
		m_hShot->RemoveOperator( m_Constraints[ i ] );
		DestroyElement( m_Constraints[ i ] );
	}

	m_Constraints.RemoveAll();

	// Destroy rig handles
	for ( int i = m_RigHandles.First(); i != m_RigHandles.InvalidIndex(); i = m_RigHandles.Next( i ) )
	{
		m_hShot->RemoveOperator( m_RigHandles[ i ]->m_Operator );
		DestroyElement( m_RigHandles[ i ] );
	}
	m_RigHandles.RemoveAll();

	for ( int i = 0; i < m_DetachChannels.Count(); ++i )
	{
		CDmeChannel *ch = m_DetachChannels[ i ];
		// Remove these from the channels clip 
		m_hDstChannelsClip->RemoveChannel( ch );
	}

	// Same for onlychannels
	for ( int i = 0; i < onlyChannels.Count(); ++i )
	{
		CDmeChannel *ch = onlyChannels[ i ];
		// Remove these from the channels clip 
		m_hDstChannelsClip->RemoveChannel( ch );
	}

	Assert( m_hRigSceneRoot.Get() != NULL );
	// Remove the scene root
	CDmeDag *scene = m_hShot->GetScene();
	int childCount = scene->GetChildCount();
	for ( int i = childCount - 1; i >= 0; --i )
	{
		CDmeDag *child = scene->GetChild( i );
		if ( !child->HasAttribute( "animationset", AT_ELEMENT ) )
			continue;
		if ( child->GetValueElement< CDmeAnimationSet >( "animationset" ) != m_hAnimationSet )
			continue;

		scene->RemoveChild( i );
		DestroyElement( child );
	}


	Assert( m_hRigSceneRoot.Get() == NULL );

	// Remove rig controls
	CDmaElementArray< CDmElement > &controls = m_hAnimationSet->GetControls();
	for ( int i = controls.Count() - 1; i >= 0; --i )
	{
		if ( controls[ i ]->GetValue< bool >( "rig" ) )
		{
			CDmElement *pControl = controls[ i ];
			controls.Remove( i );
			DestroyElement( pControl );
		}
	}

	// Remove the group stuff
	CDmaElementArray< CDmElement > &groups = m_hAnimationSet->GetSelectionGroups();
	for ( int i = groups.Count() - 1; i >= 0; --i )
	{
		if ( !Q_stricmp( groups[ i ]->GetName(), "Rig" ) )
		{
			CDmElement *pGroup = groups[ i ];
			groups.Remove( i );
			DestroyElement( pGroup );
		}
	}

	DetachAddBoneChannelsToChannelsClip( boneChannels );

	BuildGroupMappings( m_hAnimationSet, false );
}

void CRigBuildContext::FinishAttach()
{
	//CreatePointConstraint( *this, "pointConstraint_root", false, m_hGameModel, m_hRigSceneRoot, 1.0f );
	//CreateOrientConstraint( *this, "orientConstraint_root", false, m_hGameModel, m_hRigSceneRoot, 1.0f );

	// Remove all of the old bone controls and channels
	CUtlRBTree< CDmeOperator * > list( 0, 0, &OperatorLessFunc );
	FindBoneChannels( list );

	CDmaElementArray< CDmElement > &controls = m_hAnimationSet->GetControls();

	for ( int i = list.FirstInorder(); i != list.InvalidIndex(); i = list.NextInorder( i ) )
	{
		int c = controls.Count();

		CDmeChannel *ch = CastElement< CDmeChannel >( list[ i ] );
		if ( ch )
		{
			Msg( "checking %s\n", ch->GetName() );

			if ( ch->GetValue< bool >( "rig" ) )
				continue;

			CDmElement *from = ch->GetFromElement();
			if ( !from )
				continue;
			if ( !from->GetValue< bool >( "transform" ) )
				continue;

			for ( int j = c - 1 ; j >= 0; --j )
			{
				if ( controls[ j ] == from )
				{
					Msg( "Removing control %s\n", from->GetName() );
					controls.Remove( j );
				}
			}

			m_hDstChannelsClip->RemoveChannel( ch );

			CDmElement *pParent = m_hAnimationSet->FindSelectionGroupForControl( from->GetName() );
			if ( pParent )
			{
				Msg( "Discarding %s\n", pParent->GetName() );
				m_hAnimationSet->RemoveControlFromSelectionGroups( pParent->GetName() );
			}
		}
	}
}

void CRigBuildContext::InsertSubHandles_R( CDmeRigHandle *pRoot )
{
	if ( !pRoot )
		return;
	m_RigHandles.Insert( pRoot->GetName(), CDmeHandle< CDmeRigHandle >( pRoot ) );

	for ( int i = 0; i < pRoot->GetChildCount(); ++i )
	{
		InsertSubHandles_R( CastElement< CDmeRigHandle >( pRoot->GetChild( i ) ) );
	}
}

CDmeDag *CRigBuildContext::FindSceneRoot()
{
	CDmeDag *scene = m_hShot->GetScene();
	int childCount = scene->GetChildCount();
	for ( int i = 0; i < childCount; ++i )
	{
		CDmeDag *child = scene->GetChild( i );
		if ( !child->HasAttribute( "animationset", AT_ELEMENT ) )
			continue;
		if ( child->GetValueElement< CDmeAnimationSet >( "animationset" ) != m_hAnimationSet )
			continue;

		return child;
	}

	return NULL;
}

CRigBuildContext::CRigBuildContext( eRigBuildContextType type, CDmeAnimationSet *pAnimSet, CDmeFilmClip *pShot, CDmeClip *pMovie )
: m_bValid( false )
, m_nRigNumber( 1 )
, m_hAnimationSet( pAnimSet )
, m_hShot( pShot )		
, m_hMovie( pMovie )
, m_pStudioHdr( NULL )
{
	// Make sure all of the required inputs were provided.
	if ( !pAnimSet || !pShot  || !pMovie )
		return;

	// Make sure there is an associated CDmeGameModel
	m_hGameModel = m_hAnimationSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( !m_hGameModel )
	{
		Warning( "CRigBuildContext:  Could not find game model associated with animation set %s!\n", m_hAnimationSet->GetName() );
		return;
	}

	// Create the interface for accessing the mdl data.
	m_pStudioHdr = new CStudioHdr( m_hGameModel->GetStudioHdr(), g_pMDLCache );
	if ( m_pStudioHdr == NULL )
		return;

	m_timeSelection.m_nTimes[ 0 ] = pShot->GetTimeFrame()->GetStartTime();
	m_timeSelection.m_nTimes[ 1 ] = m_timeSelection.m_nTimes[ 0 ];
	m_timeSelection.m_nTimes[ 2 ] = m_timeSelection.m_nTimes[ 0 ] + pShot->GetTimeFrame()->GetDuration();
	m_timeSelection.m_nTimes[ 3 ] = m_timeSelection.m_nTimes[ 2 ];


	// Set the flag indicating that the build 
	// context has been properly initialized.
	m_bValid = true;

	CreateChannelsClip();

	if ( type == CRigBuildContext::RBC_ATTACH )
	{
		AttachInit();
	}
	else
	{
		DetachInit();
	}
}

void CRigBuildContext::SetRigName( char const *pchRigName )
{
	if ( !m_bValid )
		return;

	m_hRigSceneRoot->SetName( pchRigName );
}

Vector CRigBuildContext::GetBonePosition( char const *pchBoneName ) const
{
	Vector v( 0, 0, 0 );
	if ( !m_bValid )
		return v;

	int idx = FindBoneIndex( m_pStudioHdr, pchBoneName );
	if ( idx < 0 )
		return v;

	const matrix3x4_t &absTxForm = m_ReferencePoseBoneToWorld[ idx ];
	MatrixPosition( absTxForm, v );
	return v;
}


//-----------------------------------------------------------------------------
// Purpose: Find the bone with the specified name within the current model.
//-----------------------------------------------------------------------------
CDmeDag *CRigBuildContext::FindBone( const char *pchBoneName ) const
{	
	int index = FindBoneIndex( m_pStudioHdr, pchBoneName );
	if ( index < 0 )
		return NULL;

	CDmeTransform *pBoneTransform = m_hGameModel.Get()->GetBone( index );
	if ( pBoneTransform == NULL )
		return NULL;

	return pBoneTransform->GetDag();
}


CDmeRigHandle *CRigBuildContext::FindRigHandle( char const *pchHandleName )
{
	if ( !m_bValid )
		return NULL;

	int idx = m_RigHandles.Find( pchHandleName );
	if ( idx == m_RigHandles.InvalidIndex() )
		return NULL;
	return m_RigHandles[ idx ];
}

CDmeChannelsClip * CRigBuildContext::CreateChannelsClip()
{
	if ( !m_bValid )
		return NULL;

	m_hDstChannelsClip = ::CreateChannelsClip( m_hAnimationSet, m_hShot );
	return m_hDstChannelsClip;
}

struct CRigHandleChannels_t
{
	CRigHandleChannels_t() : m_pHandle( 0 )
	{
		m_Channels[ 0 ] = m_Channels[ 1 ] = NULL;
	}
	CDmeRigHandle  *m_pHandle;
	CDmeChannel    *m_Channels[ 2 ];
};

CDmeRigHandle *CRigBuildContext::CreateRigHandle( char const *pchHandleName, char const *pchRigSubGroup, const Vector &p, const Quaternion &q  )
{
	if ( !m_bValid )
		return NULL;

	Assert( !FindRigHandle( pchHandleName ) );

	CDmeRigHandle *pHandle = CreateElement< CDmeRigHandle >( pchHandleName, m_hAnimationSet->GetFileId() );

	Assert( m_hRigSceneRoot );
	// Add it to scene for shot
	//m_hRigSceneRoot->AddChild( pHandle );

	m_RigHandles.Insert( pchHandleName, CDmeHandle< CDmeRigHandle >( pHandle ) );

	pHandle->SetAbsPosition( p );
	pHandle->SetAbsOrientation( q );

	pHandle->OnAttachToDmeDag( m_hRigSceneRoot );

	CRigHandleChannels_t info;
	info.m_pHandle = pHandle;

	CreateRigHandleChannels( info.m_Channels, m_hDstChannelsClip, pHandle );

	for ( int i = 0; i < 2; ++i )
	{
		if ( info.m_Channels[ i ] )
		{
			CDmElement *control = CreateRigAnimationSetControl( m_hAnimationSet, pHandle, info.m_Channels[ i ] , i );
			AddControlToAnimationSetRig( m_hAnimationSet, pchRigSubGroup, pchHandleName, control->GetName() );
		}
	}

	m_hShot->AddOperator( pHandle->m_Operator );

	return pHandle;
}

void CRigBuildContext::Describe( int flags )
{
	if ( flags & DESC_SKELETON )
		DescribeSkeleton();
	if ( flags & DESC_RIG )
		DescribeRig();
	if ( flags & DESC_CONSTRAINTS )
		DescribeConstraints();
}

void CRigBuildContext::DescribeOperatorsForDag( int depth, CDmeDag *pDag )
{
	CUtlVector< CDmeRigBaseConstraintOperator * > ops;
	DmAttributeReferenceIterator_t i = g_pDataModel->FirstAttributeReferencingElement( pDag->GetHandle() );
	while ( i != DMATTRIBUTE_REFERENCE_ITERATOR_INVALID )
	{
		CDmAttribute *pAttribute = g_pDataModel->GetAttribute( i );
		CDmElement *pDmeParent = pAttribute->GetOwner();
		if ( pDmeParent )
		{
			CDmeRigBaseConstraintOperator *pOperator = CastElement< CDmeRigBaseConstraintOperator >( pDmeParent );
			if ( pOperator && ops.Find( pOperator ) == ops.InvalidIndex() )
			{
				ops.AddToTail( pOperator );
			}
		}
		i = g_pDataModel->NextAttributeReferencingElement( i );
	}

	if ( !ops.Count() )
	{
		return;
	}

	for ( int i = 0; i < ops.Count(); ++i )
	{
		for ( int tab = 0; tab < depth; ++tab )
		{
			Msg( "\t" );
		}

		Msg( "%d:  %s '%s'\n", i, ops[ i ]->GetTypeString(), ops[ i ]->GetName() );
	}
}

void CRigBuildContext::DescribeSkeleton_R( int depth, CDmeDag *bone )
{
	for ( int tab = 0; tab < depth; ++tab )
	{
		Msg( "\t" );
	}

	Msg( "%s\n", bone->GetName() );
	DescribeOperatorsForDag( depth + 1, bone );

	for ( int i = 0; i < bone->GetChildCount(); ++i )
	{
		DescribeSkeleton_R( depth+1, bone->GetChild( i ) );
	}

}
void CRigBuildContext::DescribeSkeleton()
{
	Msg( "Skeleton:\n" );
	if ( !m_bValid )
		return;
	int depth = 1;
	for ( int i = 0; i < m_hGameModel->GetChildCount(); ++i )
	{
		DescribeSkeleton_R( depth, m_hGameModel->GetChild( i ) );
	}
}

void CRigBuildContext::DescribeRig()
{
	Msg( "Rig:\n" );
	if ( !m_bValid )
		return;
	for ( int i = m_RigHandles.First(); i != m_RigHandles.InvalidIndex(); i = m_RigHandles.Next( i ) )
	{
		Msg( "\t%s\n", m_RigHandles.GetElementName( i ) );
		DescribeOperatorsForDag( 1, m_RigHandles[ i ] );
	}
}

void CRigBuildContext::DescribeConstraints()
{
	Msg( "Constraints:\n" );
	if ( !m_bValid )
		return;
	for ( int i = 0; i < m_Constraints.Count(); ++i )
	{
		Msg( "\t%s '%s'\n", m_Constraints[ i ]->GetTypeString(), m_Constraints[ i ]->GetName() );
	}
}


CDmeChannel *CRigBuildContext::DisconnectBoneChannel( CDmeDag *pBone, char const *pchTargetAttribute )
{
	// Now find existing channel targeting position channel and re-target it to the rig handle(s)
	CDmeChannelsClip *pSrcChannelsClip = NULL;
	CDmeChannel *pChannel = FindChannelTargetingElement( m_hShot, pBone->GetTransform(), pchTargetAttribute, &pSrcChannelsClip );
	if ( pChannel )
	{
		int slot = pSrcChannelsClip->m_Channels.Find( pChannel );
		if ( slot != pSrcChannelsClip->m_Channels.InvalidIndex() )
		{
			pSrcChannelsClip->m_Channels.Remove( slot );
		}
	}

	return pChannel;
}




void CRigBuildContext::DisconnectBoneChannel( CUtlVector< CDmeChannel * > &list, int boneIndex, CDmeDag *pBone, EConstraintType eType )
{
	for ( int attrib = 0; attrib < 2 ; ++attrib )
	{
		char const *pchAttributeName = g_pChannelNames[ attrib ];

		bool bDisconnect = false;

		switch ( eType )
		{
		default:
			break;
		case CT_POINT:
			if ( attrib == 0 )
			{
				bDisconnect = true;
			}
			break;
		case CT_ORIENT:
		case CT_AIM:
			if ( attrib == 1 )
			{
				bDisconnect = true;
			}
			break;
		case CT_IK:
			// The start joint of an ik chain doesn't have it's position channel modified...
			if ( boneIndex == 0 && attrib == 0 )
				break;

			bDisconnect = true;
			break;
		case CT_PARENT:
			bDisconnect = true;
			break;
		case CT_POLEVECTOR:
			bDisconnect = false;
			break;
		}

		if ( !bDisconnect )
			continue;

		CDmeChannel *ch = DisconnectBoneChannel( pBone, pchAttributeName );
		if ( ch )
		{
			list.AddToTail( ch );
		}
	}
}


void CRigBuildContext::AttachHandleToBone( CDmeRigHandle *pRigHandle, CDmeDag *pBone ) const
{
	pRigHandle->BindTransformToDmeDag( pBone, m_timeSelection, m_hMovie.Get(), vec3_origin );
}

void CRigBuildContext::CreateRigHandleChannels( CDmeChannel *list[ 2 ], CDmeChannelsClip *pChannelsClip, CDmeRigHandle *pHandle )
{
	for ( int i = 0; i < 2 ; ++i )
	{
		CDmeChannel *pHandleChannel = CreateElement< CDmeChannel >( CFmtStr( "rig_%s - %s_channel", pHandle->GetName(), g_pSuffix[ i ] ), pChannelsClip->GetFileId() );
		pChannelsClip->m_Channels.AddToTail( pHandleChannel );

		pHandleChannel->SetOutput( pHandle->GetTransform(), g_pChannelNames[ i ] );
		pHandleChannel->CreateLog( g_ChannelTypes[ i ] );
		pHandleChannel->SetMode( CM_PLAY );
		pHandleChannel->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );

		list[ i ] = pHandleChannel;

		// HACK HACK for now this creates a single key in the log at the handle's position so that it doesn't go into passthrough mode
		DmeTime_t t = DMETIME_ZERO;
		switch ( g_ChannelTypes[ i ] )
		{
		default:
			Assert( 0 );
			break;
		case AT_VECTOR3:
			{
				Vector pos = pHandle->GetTransform()->GetPosition();
				((CDmeVector3Log *)pHandleChannel->GetLog())->InsertKey( t, pos );
			}
			break;
		case AT_QUATERNION:
			{
				Quaternion q = pHandle->GetTransform()->GetOrientation();
				((CDmeQuaternionLog *)pHandleChannel->GetLog())->InsertKey( t, q );
			}
			break;
		}
	}
}

CDmElement *CRigBuildContext::CreateRigAnimationSetControl( CDmeAnimationSet *pAnimSet, CDmeDag *pDag, CDmeChannel *pDagChannel, int controlType )
{
	// The handle needs to show up in the animation set
	CDmElement *control = CreateElement< CDmeTransformControl >( CFmtStr( "rig_%s - %s", pDag->GetName(), g_pSuffix[ controlType ] ), pAnimSet->GetFileId() );
	Assert( control );
	control->SetValue< bool >( "transform", true );
	control->SetValue< bool >( g_pControlType[ controlType ], true );
	control->SetValue< bool >( g_pControlType[ 1 - controlType ], false );
	control->SetValue( "baseName", pDag->GetName() );
	control->SetValue< bool >( "rig", true );

	if ( pAnimSet )
	{
		pAnimSet->GetControls().AddToTail( control );
	}

	control->SetValue( g_pChannelNames[ controlType ], pDagChannel );
	control->AddAttribute( g_pValueNames[ controlType ], g_ChannelTypes[ controlType ] );

	pDagChannel->SetInput( control, g_pValueNames[ controlType ] );

	return control;
}

void CRigBuildContext::AddControlToAnimationSetRig( CDmeAnimationSet *pAnimSet, char const *pchGroupName, char const *pchControlGroupName, char const *pchControlName )
{
	CDmElement *pGroup = pAnimSet->FindOrAddSelectionGroup( NULL, "Rig" );
	CDmElement *pControlGroup = pAnimSet->FindOrAddSelectionGroup( pGroup, pchGroupName );
	CDmElement *pControlSubGroup = pAnimSet->FindOrAddSelectionGroup( pControlGroup, pchControlGroupName );
	pAnimSet->AddControlToSelectionGroup( pControlSubGroup, pchControlName );
}


CDmeRigBaseConstraintOperator *CRigBuildContext::InstanceConstraint( EConstraintType eType, char const *pchName, const DmFileId_t &fileId )
{
	CDmeRigBaseConstraintOperator *pOperator = NULL;

	switch ( eType )
	{
	default:
		return NULL;
	case CT_POINT:
		{
			// Now create the operator
			pOperator = CreateElement<CDmeRigPointConstraintOperator>( pchName, fileId );
		}
		break;
	case CT_ORIENT:
		{
			pOperator = CreateElement<CDmeRigOrientConstraintOperator>( pchName, fileId );
		}
		break;
	case CT_AIM:
		{
			pOperator = CreateElement<CDmeRigAimConstraintOperator>( pchName, fileId );
		}
		break;
	case CT_IK:
		{
			pOperator = CreateElement<CDmeRigIKConstraintOperator>( pchName, fileId );
		}
		break;
	case CT_PARENT:
		{
			pOperator = CreateElement<CDmeRigParentConstraintOperator>( pchName, fileId );
		}
		break;
	case CT_POLEVECTOR:
		{
			pOperator = CreateElement<CDmeRigPoleVectorConstraintOperator>( pchName, fileId );
		}
		break;
	}

	if ( pOperator )
	{
		pOperator->SetValue< DmElementHandle_t >( "animationset", m_hAnimationSet->GetHandle() );

		m_Constraints.AddToTail( CDmeHandle< CDmeRigBaseConstraintOperator >( pOperator ) );
	}
	return pOperator;
}

CDmeRigBaseConstraintOperator *CRigBuildContext::FindOrAddConstraintTypeForObject( bool *pbUpdatingHandles, EConstraintType eType, char const *pchObjectName, char const *pchConstraintName, const DmFileId_t &fileId )
{
	Assert( pbUpdatingHandles );
	*pbUpdatingHandles = false;

	for ( int i = 0; i < m_Constraints.Count(); ++i )
	{
		CDmeRigBaseConstraintOperator *pOperator = m_Constraints[ i ];
		if ( !pOperator || 
			pOperator->GetConstraintType() != eType ||
			!pOperator->IsSlaveObject( pchObjectName ) )
			continue;

		// Can't add handles to an IK constraint
		Assert( eType != CT_IK );

		*pbUpdatingHandles = true;
		return pOperator;
	}

	return InstanceConstraint( eType, pchConstraintName, fileId );
}


// Creates a new set of bone channels for the "detached" bone
void CRigBuildContext::DetachCreateBoneChannels( CStudioHdr &hdr, CUtlVector< CDmeChannel * > &boneChannels )
{
	Assert( m_bValid );
	Assert( m_hGameModel );

	CDmeChannelsClip *temp = CreateElement< CDmeChannelsClip >( "detachhelper", m_hGameModel->GetFileId() );

	if ( hdr.IsValid() )
	{
		CreateTransformChannels( m_hGameModel, "root", temp );
		::SetupRootTransform( m_hShot, temp, temp, m_hAnimationSet, m_hGameModel, true );

		int nCurrentBoneCount = hdr.numbones();

		for ( int i = 0; i < nCurrentBoneCount; ++i )
		{
			const char *name = hdr.pBone( i )->pszName();
			CDmeTransform *pTransform = m_hGameModel->GetBone( i );

			CreateTransformChannels( pTransform->GetDag(), name, temp );

			// Add the control to the controls group
			::SetupBoneTransform( m_hShot, temp, temp, m_hAnimationSet, m_hGameModel, 
				hdr.GetRenderHdr(), i, name, pTransform, false );
		}

		for ( int i = 0; i < temp->m_Channels.Count(); ++i )
		{
			CDmeChannel *ch = temp->m_Channels[ i ];
			Msg( "Added %s\n", ch->GetName() );
			boneChannels.AddToTail( ch );
		}
	}

	DestroyElement( temp );
}

void CRigBuildContext::DetachAddBoneChannelsToChannelsClip( CUtlVector< CDmeChannel * > &boneChannels )
{
	for ( int i = 0 ; i < boneChannels.Count(); ++i )
	{
		m_hDstChannelsClip->m_Channels.AddToTail( boneChannels[ i ] );
	}
}