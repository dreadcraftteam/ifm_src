//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef DMEPUPPETCOLLIDE_H
#define DMEPUPPETCOLLIDE_H

#ifdef _WIN32
#pragma once
#endif

#include "engine/icollideable.h"
#include "ispatialpartition.h"

class CDmePuppet;
class Vector;
class CStudioHdr;


//-----------------------------------------------------------------------------
//
// DmePuppet starts here
//
//-----------------------------------------------------------------------------
class CDmePuppetCollide : public ICollideable
{
public:
	CDmePuppetCollide( CDmePuppet *pPuppet );
	~CDmePuppetCollide();

	// Inherited from ICollideable
	virtual IHandleEntity	*GetEntityHandle();
	virtual const Vector&	OBBMins( ) const;
	virtual const Vector&	OBBMaxs( ) const;
	virtual void			WorldSpaceTriggerBounds( Vector *pVecWorldMins, Vector *pVecWorldMaxs ) const;
	virtual bool			TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	virtual bool			TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );
	virtual int				GetCollisionModelIndex();
	virtual const model_t*	GetCollisionModel();
	virtual const Vector&	GetCollisionOrigin() const;
	virtual const QAngle&	GetCollisionAngles() const;
	virtual const matrix3x4_t&	CollisionToWorldTransform() const;
	virtual SolidType_t		GetSolid() const;
	virtual int				GetSolidFlags() const;
	virtual IClientUnknown*	GetIClientUnknown();
	virtual int				GetCollisionGroup() const;
	virtual void			WorldSpaceSurroundingBounds( Vector *pVecMins, Vector *pVecMaxs );
	virtual uint			GetRequiredTriggerFlags() const { return 0; }
	virtual const matrix3x4_t	*GetRootParentToWorldTransform() const { return NULL; }
	virtual IPhysicsObject	*GetVPhysicsObject() const { return NULL; }

	// Other methods
	void AttachToEngine( bool bAttach );

	// Call when the model changes
	void SetModel( const char *pModelName, const model_t *pModel, CStudioHdr *pHdr );

	// Updates the spatial partition
	void UpdatePartition();

private:
	enum SurroundBoundsType_t
	{
		USE_NONE = 0,
		USE_HITBOXES,
		USE_VPHYSICS,
	};

	// Spatial partition
	void CreatePartitionHandle();
	void DestroyPartitionHandle();

	// Surrounding bounds
	void ComputeVPhysicsSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	bool ComputeHitboxSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );
	void ComputeSurroundingBox( Vector *pVecWorldMins, Vector *pVecWorldMaxs );

	CDmePuppet *m_pPuppet;
	SpatialPartitionHandle_t m_Partition;
	int m_nModelIndex;
	SurroundBoundsType_t m_nSurroundBoundsType;
	int m_nSolidFlags;
	SolidType_t m_nSolidType;
	int m_nHitboxSet;
	bool m_bIsAttachedToEngine;
};


//-----------------------------------------------------------------------------
// Main entry hooks
//-----------------------------------------------------------------------------
bool PuppetCollision_Init();
void PuppetCollision_Reset();
void PuppetCollision_MarkDirty();
void PuppetCollision_Shutdown();


#endif // DMEPUPPETCOLLIDE_H
