//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "DmePuppetCollide.h"
#include "DmePuppet.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "engine/ivmodelinfo.h"
#include "movieobjects/dmedag.h"
#include "model_types.h"
#include "moviemaker.h"
#include "moviedoc.h"
#include "vphysics_interface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern IVModelInfoClient *modelinfoclient;


//-----------------------------------------------------------------------------
// KD tree query callbacks
//-----------------------------------------------------------------------------
class CDirtySpatialPartitionList : public IPartitionQueryCallback
{
public:
	CDirtySpatialPartitionList();
	virtual ~CDirtySpatialPartitionList();

	// Members of IPartitionQueryCallback
	virtual void OnPreQuery_V1() { Assert(0); }
	virtual void OnPreQuery( SpatialPartitionListMask_t listMask );
	virtual void OnPostQuery( SpatialPartitionListMask_t listMask );

	bool Init();
	void Shutdown();
	void Reset();
	void MarkDirty();

private:
	CUtlVector< CBaseHandle > m_DirtyCollideables;
	bool m_bIsDirty;
};


//-----------------------------------------------------------------------------
// Singleton instance
//-----------------------------------------------------------------------------
static CDirtySpatialPartitionList s_DirtyKDTree;


//-----------------------------------------------------------------------------
// Main entry hooks
//-----------------------------------------------------------------------------
bool PuppetCollision_Init()
{
	return s_DirtyKDTree.Init();
}

void PuppetCollision_Reset()
{
	s_DirtyKDTree.Reset();
}

void PuppetCollision_Shutdown()
{
	s_DirtyKDTree.Shutdown();
}

void PuppetCollision_MarkDirty()
{
	s_DirtyKDTree.MarkDirty();
}


//-----------------------------------------------------------------------------
// Purpose: Constructor.
//-----------------------------------------------------------------------------
CDirtySpatialPartitionList::CDirtySpatialPartitionList()
{
}

//-----------------------------------------------------------------------------
// Purpose: Deconstructor.
//-----------------------------------------------------------------------------
CDirtySpatialPartitionList::~CDirtySpatialPartitionList()
{
	m_DirtyCollideables.Purge();
}

//-----------------------------------------------------------------------------
// Initialization, shutdown
//-----------------------------------------------------------------------------
bool CDirtySpatialPartitionList::Init()
{
	enginetools->InstallPartitionQueryCallback( this );
	return true;
}

void CDirtySpatialPartitionList::Shutdown()
{
	enginetools->RemovePartitionQueryCallback( this );
}


//-----------------------------------------------------------------------------
// Members of IGameSystem
//-----------------------------------------------------------------------------
void CDirtySpatialPartitionList::Reset()
{
	m_DirtyCollideables.RemoveAll();
}

void CDirtySpatialPartitionList::MarkDirty()
{
	m_bIsDirty = true;
}

//-----------------------------------------------------------------------------
// Makes sure all entries in the KD tree are in the correct position
//-----------------------------------------------------------------------------
void CDirtySpatialPartitionList::OnPreQuery( SpatialPartitionListMask_t listMask )
{
	if ( !m_bIsDirty )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	int nCount = pDoc->GetPuppetCount();
	if ( nCount == 0 )
		return;
	 
	CDmePuppet **ppPuppets = (CDmePuppet**)_alloca( nCount * sizeof( CDmePuppet* ) );
	int nRealCount = pDoc->GetPuppets( ppPuppets, nCount );
	Assert( nCount == nRealCount );
	for ( int i = 0; i < nRealCount; ++i )
	{
		if ( !ppPuppets[i] )
			continue;

		static_cast< CDmePuppetCollide* >( ppPuppets[i]->GetCollideable() )->UpdatePartition();
	}
}

//-----------------------------------------------------------------------------
// Makes sure all entries in the KD tree are in the correct position
//-----------------------------------------------------------------------------
void CDirtySpatialPartitionList::OnPostQuery( SpatialPartitionListMask_t listMask )
{
	if ( m_bIsDirty && g_pMovieMaker->GetDocument() )
	{
		m_bIsDirty = false;
	}
}



//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CDmePuppetCollide::CDmePuppetCollide( CDmePuppet *pPuppet )
{
	m_pPuppet = pPuppet;
	m_Partition = PARTITION_INVALID_HANDLE;
	m_nModelIndex = -1;
	m_nSurroundBoundsType = USE_NONE;
	m_bIsAttachedToEngine = false;
	m_nSolidType = SOLID_NONE;
	m_nSolidFlags = 0;
	m_nHitboxSet = 0;
}

CDmePuppetCollide::~CDmePuppetCollide()
{
	DestroyPartitionHandle();
}

	    
//-----------------------------------------------------------------------------
// Spatial partition
//-----------------------------------------------------------------------------
void CDmePuppetCollide::CreatePartitionHandle()
{
	// Put the entity into the spatial partition.
	Assert( m_Partition == PARTITION_INVALID_HANDLE );

	m_Partition = enginetools->CreatePartitionHandle( GetEntityHandle(),
		PARTITION_CLIENT_SOLID_EDICTS, vec3_origin, vec3_origin );
	PuppetCollision_MarkDirty();
}

void CDmePuppetCollide::DestroyPartitionHandle()
{
	if ( m_Partition != PARTITION_INVALID_HANDLE )
	{
		enginetools->DestroyPartitionHandle( m_Partition );
		m_Partition = PARTITION_INVALID_HANDLE;
	}
}


//-----------------------------------------------------------------------------
// Attach to engine
//-----------------------------------------------------------------------------
void CDmePuppetCollide::AttachToEngine( bool bAttach )
{
	if ( bAttach )
	{
		if ( m_Partition == PARTITION_INVALID_HANDLE && ( m_nModelIndex >= 0 ) )
		{
			CreatePartitionHandle();
		}
	}
	else
	{
		if ( m_Partition != PARTITION_INVALID_HANDLE )
		{
			DestroyPartitionHandle();
		}
	}
	m_bIsAttachedToEngine = bAttach;
}


//-----------------------------------------------------------------------------
// Call when the model changes
//-----------------------------------------------------------------------------
void CDmePuppetCollide::SetModel( const char *pModelName, const model_t* pModel, CStudioHdr *pHdr )
{
	m_nModelIndex =	( pModelName && pModel ) ? modelinfoclient->GetModelIndex( pModelName ) : -1;
	if ( m_nModelIndex < 0 || modelinfoclient->GetModelType( pModel ) != mod_studio )
	{
		DestroyPartitionHandle();
		return;
	}

	if ( m_bIsAttachedToEngine )
	{
		CreatePartitionHandle();
	}

	/*
	if ( modelinfoclient->GetVCollide( pModel ) != NULL )
	{
		m_nSurroundBoundsType = USE_VPHYSICS;
		m_nSolidType = SOLID_VPHYSICS;
		m_nSolidFlags &= ~FSOLID_NOT_SOLID;
		if ( pModel->numhitboxsets > 0 )
		{
			m_nSolidFlags |= FSOLID_CUSTOMRAYTEST;
		}
	} else
	*/

	if ( pHdr->numhitboxsets() > 0 )
	{
		m_nSurroundBoundsType = USE_HITBOXES;
		m_nSolidType = SOLID_BBOX;
		m_nSolidFlags |= FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST;
		m_nSolidFlags &= ~FSOLID_NOT_SOLID;
	}
	else
	{
		m_nSurroundBoundsType = USE_NONE;
		m_nSolidType = SOLID_NONE;
		m_nSolidFlags |= FSOLID_NOT_SOLID;
		m_nSolidFlags &= ~( FSOLID_CUSTOMRAYTEST | FSOLID_CUSTOMBOXTEST );
	}
}


//-----------------------------------------------------------------------------
// Updates the spatial partition
//-----------------------------------------------------------------------------
void CDmePuppetCollide::UpdatePartition()
{
	if ( m_Partition == PARTITION_INVALID_HANDLE )
		return;

	if ( ( m_nSolidType == SOLID_NONE ) || ( m_nSolidFlags & FSOLID_NOT_SOLID ) )
		return;

	Vector vecSurroundMins, vecSurroundMaxs;
	WorldSpaceSurroundingBounds( &vecSurroundMins, &vecSurroundMaxs );

	enginetools->ElementMoved( m_Partition, vecSurroundMins, vecSurroundMaxs );
}


//-----------------------------------------------------------------------------
// Query interface methods
//-----------------------------------------------------------------------------
IHandleEntity *CDmePuppetCollide::GetEntityHandle()
{
	return m_pPuppet;
}

IClientUnknown* CDmePuppetCollide::GetIClientUnknown()
{
	return m_pPuppet;
}

const Vector& CDmePuppetCollide::OBBMins( ) const
{
	static Vector vecMins, vecMaxs;
	m_pPuppet->GetRenderBoundsWorldspace( vecMins, vecMaxs );
	return vecMins;
}

const Vector& CDmePuppetCollide::OBBMaxs( ) const
{
	static Vector vecMins, vecMaxs;
	m_pPuppet->GetRenderBoundsWorldspace( vecMins, vecMaxs );
	return vecMaxs;
}

void CDmePuppetCollide::WorldSpaceTriggerBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs ) const
{
	m_pPuppet->GetRenderBoundsWorldspace( *pVecWorldMins, *pVecWorldMaxs );
}

bool CDmePuppetCollide::TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	// NOTE: The fact that this is getting called at all is a hack
	// designed to make the puppets not collide except for raycasts where hitboxes
	// are tested for (used for DoF focus picking)
	if ( ray.m_IsRay && ( fContentsMask & CONTENTS_HITBOX ) )
		return TestHitboxes( ray, fContentsMask, tr );
	return false;
}

bool CDmePuppetCollide::TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	CStudioHdr *pStudioHdr = m_pPuppet->GetModelPtr();
	if ( !pStudioHdr )
		return false;

	mstudiohitboxset_t *set = pStudioHdr->pHitboxSet( m_nHitboxSet );
	if ( !set || !set->numhitboxes )
		return false;

	// Use vcollide for box traces.
	if ( !ray.m_IsRay )
		return false;

	// This *has* to be true for the existing code to function correctly.
	Assert( ray.m_StartOffset == vec3_origin );

	// FIXME: need to use a bone cache or call setup bones
	matrix3x4_t *hitboxbones[MAXSTUDIOBONES];
	for ( int i = 0; i < pStudioHdr->numbones(); ++i )
	{
		hitboxbones[i] = const_cast<matrix3x4_t*>( &m_pPuppet->GetBone( i ) );
	}

	float flScale = 1.0f; // FIXME: If the base entity is scaled, this will be incorrect! -- jdw
	if ( TraceToStudio( physprops, ray, pStudioHdr, set, hitboxbones, fContentsMask, m_pPuppet->GetRenderOrigin(), flScale, tr ) )
	{
		mstudiobbox_t *pbox = set->pHitbox( tr.hitbox );
		mstudiobone_t *pBone = pStudioHdr->pBone(pbox->bone);
		tr.surface.name = "**studio**";
		tr.surface.flags = SURF_HITBOX;
		tr.surface.surfaceProps = physprops->GetSurfaceIndex( pBone->pszSurfaceProp() );
	}

	return true;
}

int CDmePuppetCollide::GetCollisionModelIndex()
{
	return m_nModelIndex;
}

const model_t* CDmePuppetCollide::GetCollisionModel()
{
	return m_pPuppet->GetModel();
}

const Vector& CDmePuppetCollide::GetCollisionOrigin() const
{
	return m_pPuppet->GetRenderOrigin();
}

const QAngle& CDmePuppetCollide::GetCollisionAngles() const
{
	return vec3_angle;
}

const matrix3x4_t& CDmePuppetCollide::CollisionToWorldTransform() const
{
	static matrix3x4_t mat;
	SetIdentityMatrix( mat );
	MatrixSetColumn( GetCollisionOrigin(), 3, mat );
	return mat;
}

SolidType_t CDmePuppetCollide::GetSolid() const
{
	return m_nSolidType;
}

int CDmePuppetCollide::GetSolidFlags() const
{
	return m_nSolidFlags;
}

int CDmePuppetCollide::GetCollisionGroup() const
{
	return COLLISION_GROUP_NONE;
}

void CDmePuppetCollide::WorldSpaceSurroundingBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs )
{
	m_pPuppet->GetRenderBoundsWorldspace( *pVecWorldMins, *pVecWorldMaxs );
}

#if 0
//-----------------------------------------------------------------------------
// Expand trigger bounds..
//-----------------------------------------------------------------------------
void CDmePuppetCollide::ComputeVPhysicsSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs )
{
	bool bSetBounds = false;
	IPhysicsObject *pPhysicsObject = GetOuter()->VPhysicsGetObject();
	if ( pPhysicsObject )
	{
		if ( pPhysicsObject->GetCollide() )
		{
			physcollision->CollideGetAABB( pVecWorldMins, pVecWorldMaxs, 
				pPhysicsObject->GetCollide(), GetCollisionOrigin(), GetCollisionAngles() );
			bSetBounds = true;
		}
		else if ( pPhysicsObject->GetSphereRadius( ) )
		{
			float flRadius = pPhysicsObject->GetSphereRadius( );
			Vector vecExtents( flRadius, flRadius, flRadius );
			VectorSubtract( GetCollisionOrigin(), vecExtents, *pVecWorldMins );
			VectorAdd( GetCollisionOrigin(), vecExtents, *pVecWorldMaxs );
			bSetBounds = true;
		}
	}

	if ( !bSetBounds )
	{
		*pVecWorldMins = GetCollisionOrigin();
		*pVecWorldMaxs = *pVecWorldMins;
	}
	
}


//-----------------------------------------------------------------------------
// Expand trigger bounds..
//-----------------------------------------------------------------------------
bool CDmePuppetCollide::ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs )
{
	CBaseAnimating *pAnim = GetOuter()->GetBaseAnimating();
	if (pAnim)
	{
		return pAnim->ComputeHitboxSurroundingBox( pVecWorldMins, pVecWorldMaxs );
	}

	return false;
}


//-----------------------------------------------------------------------------
// Computes the surrounding collision bounds based on whatever algorithm we want...
//-----------------------------------------------------------------------------
void CDmePuppetCollide::ComputeSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs )
{
	switch( m_nSurroundBoundsType )
	{
	case USE_VPHYSICS:
		ComputeVPhysicsSurroundingBox( pVecWorldMins, pVecWorldMaxs );
		break;

	case USE_HITBOXES:
		ComputeHitboxSurroundingBox( pVecWorldMins, pVecWorldMaxs );
		break;

	//	case USE_ROTATION_EXPANDED_BOUNDS:
	//		ComputeRotationExpandedBounds( pVecWorldMins, pVecWorldMaxs );
	//		break;

	default:
		break;
	}
}

#endif
