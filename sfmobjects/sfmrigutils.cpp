//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "sfmobjects/sfmrigutils.h"
#include "sfmobjects/sfmanimsetscriptcontext.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmerig.h"
#include "bone_setup.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


void SpewChannel( CDmeChannel *ch )
{
	DmAttributeType_t at = AT_VECTOR3;

	CDmeLog *pLog = ch->GetLog();
	if ( pLog )
	{
		switch ( pLog->GetDataType() )
		{
		default:
			return;
		case AT_VECTOR3:
			break;
		case AT_QUATERNION:
			at = AT_QUATERNION;
			break;
		}
	}

	for ( int i = 0; i < pLog->GetKeyCount(); ++i )
	{
		DmeTime_t t = pLog->GetKeyTime( i );

		switch ( at )
		{
		default:
			break;
		case AT_VECTOR3:
			{
				CDmeVector3Log *log = static_cast< CDmeVector3Log * >( pLog );
				Vector v = log->GetKeyValue( i );
				Msg( "%s:  %f = (%f %f %f)\n",
					ch->GetName(),
					t.GetSeconds(),
					VectorExpand( v ) );
			}
			break;
		case AT_QUATERNION:
			{
				CDmeQuaternionLog *log = static_cast< CDmeQuaternionLog * >( pLog );
				Quaternion q = log->GetKeyValue( i );
				QAngle ang;
				QuaternionAngles( q, ang );

				Msg( "%s:  %f = (%f %f %f)\n",
					ch->GetName(),
					t.GetSeconds(),
					VectorExpand( ang ) );
			}
			break;
		}
	}
}


int FindBoneIndex( CStudioHdr const* pStudioHdr, const char* pName )
{
	mstudiobone_t const* pBones = pStudioHdr->pBone( 0 );
	for (int i = 0; i < pStudioHdr->numbones(); i++)
	{
		if ( !strcmpi( pName, pBones[i].pszName() ) )
			return i;
	}
	return -1;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create a rig handle with the specified name with the specified position and orientation
//-------------------------------------------------------------------------------------------------
CDmeRigHandle *CSFMRigUtils::CreateRigHandle( char const *pchHandleName, const Vector &position, const Quaternion &orientation, CDmeFilmClip *pShot )
{
	// A shot must be provided.
	if ( pShot == NULL )
		return NULL;
	
	// Create the handle
	CDmeRigHandle *pHandle = CreateElement< CDmeRigHandle >( pchHandleName, pShot->GetFileId() );
	
	if ( pHandle )
	{
		// Add the handle to the scene
		if ( pShot->GetScene() )
		{
			pShot->GetScene()->AddChild( pHandle );
		}

		// Position the handle
		pHandle->SetAbsPosition( position );
		pHandle->SetAbsOrientation( orientation );	
	}

	return pHandle;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Destroy the specified rig handle and remove it from the animation set.
//-------------------------------------------------------------------------------------------------
void CSFMRigUtils::DestroyRigHandle( CDmeRigHandle *pRigHandle, CDmeFilmClip *pShot, CSFMAnimSetScriptContext *pAnimSetContext )
{	
	// Remove the rig handle from the animation set
	if ( pAnimSetContext )
	{
		pAnimSetContext->RemoveRigHandle( pRigHandle );
	}

	// Remove the rig handle from its parent or from the scene
	if ( pRigHandle->GetParent() )
	{
		pRigHandle->GetParent()->RemoveChild( pRigHandle );
	}
	else
	{
		pShot->GetScene()->RemoveChild( pRigHandle );
	}

	// Destroy the rig handle
	DestroyElement( pRigHandle );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Generate logs of all dag nodes controlled by the rig and then destroy all elements of
// the rig.
//-------------------------------------------------------------------------------------------------
void CSFMRigUtils::DetachRig( CDmeRig *pRig, CDmeFilmClip *pShot )
{
	if ( !pRig || !pShot )
		return;

	// Get a list of all of the animation sets influenced by the rig
	CUtlVector< CDmeAnimationSet* > rigAnimSetList;
	pRig->GetAnimationSets( rigAnimSetList );

	// Get a list of all of the dag nodes a that are influenced by the rig
	CUtlVector< CDmeDag* > influencedDagList;
	pRig->FindInfluencedDags( influencedDagList );

	// Generate the the logs for all of the influenced dag nodes by 
	// evaluating all elements of the scene which affect each node.
	int nDagNodes = influencedDagList.Count();
	for ( int iDag = 0; iDag < nDagNodes; ++iDag )
	{
		CDmeDag *pDagNode = influencedDagList[ iDag ];
		if ( pDagNode )
		{
			CDmAnimUtils::GenerateLogSamples( pDagNode, pDagNode->GetParent(), true, true, NULL );
		}
	}

	// Now remove all of the rig's elements from the shot, this includes re-building 
	// connections which may be been removed when the rig was created. 
	pRig->RemoveElementsFromShot( pShot );


	// Remove the rig from the scene
	CDmeDag *pScene = pShot->GetScene();
	if ( pScene != NULL )
	{
		pScene->RemoveChild( pRig );
	}


	// Test to make sure there are remaining references to the rig.
	CUtlVector< CDmElement* > references;
	FindAncestorsReferencingElement( pRig, references );
	Assert( references.Count() == 0 );
}


//-------------------------------------------------------------------------------------------------
// Detach all rigs and constraints from the animation set
//-------------------------------------------------------------------------------------------------
void CSFMRigUtils::DetachAllRigs( CDmeAnimationSet *pAnimSet )
{
	CDmeFilmClip *pShot = FindReferringElement< CDmeFilmClip >( pAnimSet, "animationSets" );
	if ( pShot == NULL )
		return;

	// Find and remove all of the rigs on the animation set
	CUtlVector< CDmeRig* > rigList;
	CollectRigsOnAnimationSet( pAnimSet, rigList );

	int nRigs = rigList.Count();
	for ( int i = 0; i < nRigs; ++i )
	{
		CDmeRig *pRig = rigList[ i ];
		if ( pRig )
		{
			DetachRig( pRig, pShot );
		}
	}

	// Base and remove any remaining constraints on the animation set
	CUtlVector< CDmeDag * > dagList;
	pAnimSet->CollectDagNodes( dagList );

	int nNumDags = dagList.Count();
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeDag *pDag = dagList[ iDag ];				
		if ( CDmAnimUtils::DagHasConstraints( pDag ) )
		{
			CDmAnimUtils::GenerateLogSamples( pDag, pDag->GetParent(), true, true );
		}
	}

	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeDag *pDag = dagList[ iDag ];
		if ( CDmAnimUtils::DagHasConstraints( pDag ) )
		{
			CDmeRigBaseConstraintOperator::RemoveConstraintsFromDag( pDag );
		}
	}
	
	// Remove any remaining rig handles and controls
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeRigHandle *pRigHandle = CastElement< CDmeRigHandle >( dagList[ iDag ] );
		if ( pRigHandle == NULL )
			continue;
	
		// Remove the control for the rig handle
		CDmeTransformControl *pTransformControl = pRigHandle->FindTransformControl();
		if ( pTransformControl )
		{
			pAnimSet->RemoveControl( pTransformControl );
		}

		// Remove the dag from its parent
		CDmeDag *pParent = pRigHandle->GetParent();
		if ( pParent )
		{
			pParent->RemoveChild( pRigHandle );
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Determine if the specified animation set has any rig components (rig handles, constraints, 
// display sets)
//-------------------------------------------------------------------------------------------------
bool CSFMRigUtils::HasRigComponents( CDmeAnimationSet *pAnimSet )
{
	if ( pAnimSet == NULL )
		return false;

	// Check for associated rigs
	CUtlVector< CDmeRig* > rigList;
	CollectRigsOnAnimationSet( pAnimSet, rigList );
	if ( rigList.Count() > 0 )
		return true;
	
	// Check for constraints of rig handles
	CUtlVector< CDmeDag * > dagList;
	pAnimSet->CollectDagNodes( dagList );

	int nNumDags = dagList.Count();
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeDag *pDag = dagList[ iDag ];
		if ( CDmAnimUtils::DagHasConstraints( pDag ) )
			return true;

		if ( pDag->IsA( CDmeRigHandle::GetStaticTypeSymbol() ) )
			return true;
	}

	return false;
}

