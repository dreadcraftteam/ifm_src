//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a game temp ent
//
//=============================================================================
#include "cbase.h"
#include "dmeparticlesystem.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier1/keyvalues.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/itoolentity.h"
#include "moviedoc.h"
#include "movieobjects/dmedag.h"
#include "dmepuppet.h"
#include "vstdlib/random.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "engine/IClientLeafSystem.h"
#include "vstdlib/random.h"
#include "color.h"
#include "dlight.h"
#include "toolframework/ienginetool.h"
#include "tier2/tier2.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

	
//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeParticleInitializer, CDmeParticleInitializer );

void CDmeParticleInitializer::OnConstruction()
{
}

void CDmeParticleInitializer::OnDestruction()
{
}


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeParticleUpdater, CDmeParticleUpdater );

void CDmeParticleUpdater::OnConstruction()
{
}

void CDmeParticleUpdater::OnDestruction()
{
}


//-----------------------------------------------------------------------------
//
// Initializers
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Position at an attachment point
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmePositionEntityInitializer, CDmePositionEntityInitializer );

void CDmePositionEntityInitializer::OnConstruction()
{
	m_hGameModel.Init( this, "gameModel" );
	m_nAttachmentIndex.Init( this, "attachmentIndex" );
	m_flRandomDist.Init( this, "randomDist" );
}

void CDmePositionEntityInitializer::OnDestruction()
{
}

void CDmePositionEntityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_nAttachmentIndex = pKeyValues->GetInt( "attachmentIndex", 0 );
	m_hGameModel = (CDmeDag*)pKeyValues->GetPtr( "entindex" );
	m_flRandomDist = pKeyValues->GetFloat( "randomDist", 0 );
}

void CDmePositionEntityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	// FIXME: This doesn't currently deal with interpolation of the position of the puppet
	// as it interpolates through the emission time of this particle
	
	CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( m_hGameModel.GetElement() );
	if ( pPuppet )
	{
		// Will set to GetAbsOrigin, GetAbsAngles if attachment is not found
		QAngle vecEmitAngles;
		pPuppet->GetAttachment( m_nAttachmentIndex, pParticle->m_vecInitialPosition, vecEmitAngles );
	}
	else
	{
		pParticle->m_vecInitialPosition.Init();
	}

	if ( m_flRandomDist != 0.0f )
	{
		Vector vecOffset;
		vecOffset.Random( -m_flRandomDist, m_flRandomDist );
		pParticle->m_vecInitialPosition += vecOffset;
	}

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Emit in a line from an attachment point on an entity
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeLinearAttachedPositionInitializer, CDmeLinearAttachedPositionInitializer );

void CDmeLinearAttachedPositionInitializer::OnConstruction()
{
	m_hGameModel.Init( this, "gameModel" );
	m_nAttachmentIndex.Init( this, "attachmentIndex" );
	m_linearOffset.Init( this, "linearOffset" );
}

void CDmeLinearAttachedPositionInitializer::OnDestruction()
{
}

void CDmeLinearAttachedPositionInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_nAttachmentIndex = pKeyValues->GetInt( "attachmentIndex", 0 );
	m_hGameModel = (CDmeDag*)pKeyValues->GetPtr( "entindex" );
	Vector offset;
	offset.x = pKeyValues->GetFloat( "linearOffsetX", 0.0f );
	offset.y = pKeyValues->GetFloat( "linearOffsetY", 0.0f );
	offset.z = pKeyValues->GetFloat( "linearOffsetZ", 0.0f );
	m_linearOffset = offset;
}

void CDmeLinearAttachedPositionInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	// FIXME: This doesn't currently deal with interpolation of the position of the puppet
	// as it interpolates through the emission time of this particle

	CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( m_hGameModel.GetElement() );
	if ( pPuppet )
	{
		// Will set to GetAbsOrigin, GetAbsAngles if attachment is not found
		Vector vecEmitOrigin;
		QAngle vecEmitAngles;
		pPuppet->GetAttachment( m_nAttachmentIndex, vecEmitOrigin, vecEmitAngles );

		VMatrix mat;
		mat.SetupMatrixOrgAngles( vecEmitOrigin, vecEmitAngles );
		Vector3DMultiplyPosition( mat, pParticle->m_nParticleIndex * m_linearOffset, pParticle->m_vecInitialPosition );
	}
	else
	{
		pParticle->m_vecInitialPosition = pParticle->m_nParticleIndex * m_linearOffset;
	}

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Emit between an initial point and an entity.
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmePositionPointToEntityInitializer, CDmePositionPointToEntityInitializer );

void CDmePositionPointToEntityInitializer::OnConstruction()
{
	m_vecStart.Init( this, "vecStart" );
	m_hGameModel.Init( this, "gameModel" );
	m_nAttachmentIndex.Init( this, "attachmentIndex" );
	m_flRandomDist.Init( this, "randomDist" );
}

void CDmePositionPointToEntityInitializer::OnDestruction()
{
}

void CDmePositionPointToEntityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecStart;
	vecStart.x = pKeyValues->GetFloat( "startx" );
	vecStart.y = pKeyValues->GetFloat( "starty" );
	vecStart.z = pKeyValues->GetFloat( "startz" );
	m_vecStart.Set( vecStart );

	m_nAttachmentIndex = pKeyValues->GetInt( "attachmentIndex", 0 );
	m_hGameModel = (CDmeDag*)pKeyValues->GetPtr( "entindex" );
	m_flRandomDist = pKeyValues->GetFloat( "randomDist", 0 );
}

void CDmePositionPointToEntityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	float flTotalTime = info.m_flCurrentTime - info.m_pEmitter->EmissionStartTime();
	if ( flTotalTime == 0.0f )
	{
		pParticle->m_vecInitialPosition = m_vecStart;
	}
	else
	{
		Vector vecPuppetPosition;
		CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( m_hGameModel.GetElement() );
		if ( pPuppet )
		{
			// Will set to GetAbsOrigin, GetAbsAngles if attachment is not found
			QAngle vecEmitAngles;
			pPuppet->GetAttachment( m_nAttachmentIndex, vecPuppetPosition, vecEmitAngles );
		}
		else
		{
			vecPuppetPosition.Init();
		}

		float t = ( pParticle->m_flStartTime - info.m_pEmitter->EmissionStartTime() ) / flTotalTime;
		VectorLerp( m_vecStart, vecPuppetPosition, t, pParticle->m_vecInitialPosition );
	}

	if ( m_flRandomDist != 0.0f )
	{
		Vector vecOffset;
		vecOffset.Random( -m_flRandomDist, m_flRandomDist );
		pParticle->m_vecInitialPosition += vecOffset;
	}

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Position between two attachment points
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomAttachmentPositionEntityInitializer, CDmeRandomAttachmentPositionEntityInitializer );

void CDmeRandomAttachmentPositionEntityInitializer::OnConstruction()
{
	m_hGameModel.Init( this, "gameModel" );
	m_nAttachmentIndex0.Init( this, "attachmentIndex0" );
	m_nAttachmentIndex1.Init( this, "attachmentIndex1" );
}

void CDmeRandomAttachmentPositionEntityInitializer::OnDestruction()
{
}

void CDmeRandomAttachmentPositionEntityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_nAttachmentIndex0 = pKeyValues->GetInt( "attachmentIndex0", 0 );
	m_nAttachmentIndex1 = pKeyValues->GetInt( "attachmentIndex1", 0 );
	m_hGameModel = (CDmeDag*)pKeyValues->GetPtr( "entindex" );
}

void CDmeRandomAttachmentPositionEntityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	// FIXME: This doesn't currently deal with interpolation of the position of the puppet
	// as it interpolates through the emission time of this particle
	
	CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( m_hGameModel.GetElement() );
	if ( pPuppet )
	{
		// Will set to GetAbsOrigin, GetAbsAngles if attachment is not found
		Vector pos0, pos1;
		QAngle vecEmitAngles;
		pPuppet->GetAttachment( m_nAttachmentIndex0, pos0, vecEmitAngles );
		pPuppet->GetAttachment( m_nAttachmentIndex1, pos1, vecEmitAngles );

		pParticle->m_vecInitialPosition = pos0 + RandomFloat() * ( pos1 - pos0 );
	}
	else
	{
		pParticle->m_vecInitialPosition.Init();
	}

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Position inside voxel points
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeVoxelPositionInitializer, CDmeVoxelPositionInitializer );

void CDmeVoxelPositionInitializer::OnConstruction()
{
	m_vecCenter.Init( this, "center" );
	m_nParticlesPerDimension.Init( this, "particlesPerDimension" );
	m_flParticleSpacing.Init( this, "particleSpacing" );
}

void CDmeVoxelPositionInitializer::OnDestruction()
{
}

void CDmeVoxelPositionInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecCenter;
	vecCenter.x = pKeyValues->GetFloat( "centerx" );
	vecCenter.y = pKeyValues->GetFloat( "centery" );
	vecCenter.z = pKeyValues->GetFloat( "centerz" );
	m_vecCenter.Set( vecCenter );

	m_nParticlesPerDimension = pKeyValues->GetInt( "particlesPerDimension", 1 );
	m_flParticleSpacing = pKeyValues->GetFloat( "particleSpacing", 0 );
}

void CDmeVoxelPositionInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	// NOTE: Ordering here matches c_particle_smokegrenade
	int x = pParticle->m_nParticleIndex / ( m_nParticlesPerDimension * m_nParticlesPerDimension );
	int y = ( pParticle->m_nParticleIndex - x * ( m_nParticlesPerDimension * m_nParticlesPerDimension ) ) / m_nParticlesPerDimension;
	int z = pParticle->m_nParticleIndex - x * ( m_nParticlesPerDimension * m_nParticlesPerDimension ) - y * m_nParticlesPerDimension;

	x = x % m_nParticlesPerDimension;
	y = y % m_nParticlesPerDimension;

	float invNumPerDim = 1.0f / (m_nParticlesPerDimension-1);
	pParticle->m_vecInitialPosition[0] = m_vecCenter.Get().x + ((float)x * invNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;
	pParticle->m_vecInitialPosition[1] = m_vecCenter.Get().y + ((float)y * invNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;
	pParticle->m_vecInitialPosition[2] = m_vecCenter.Get().z + ((float)z * invNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Position on an ellipse
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeEllipseInitializer, CDmeEllipseInitializer );

void CDmeEllipseInitializer::OnConstruction()
{
	m_vecCenter.Init( this, "center" );
	m_angles.Init( this, "angles" );
	m_flWidth.Init( this, "width" );
	m_flHeight.Init( this, "height" );
	m_flSpacing.Init( this, "spacing" );
}

void CDmeEllipseInitializer::OnDestruction()
{
}

void CDmeEllipseInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecCenter;
	vecCenter.x = pKeyValues->GetFloat( "centerx" );
	vecCenter.y = pKeyValues->GetFloat( "centery" );
	vecCenter.z = pKeyValues->GetFloat( "centerz" );
	m_vecCenter.Set( vecCenter );

	QAngle angles;
	angles.x = pKeyValues->GetFloat( "anglesx" );
	angles.y = pKeyValues->GetFloat( "anglesy" );
	angles.z = pKeyValues->GetFloat( "anglesz" );
	m_angles.Set( angles );

	m_flWidth = pKeyValues->GetInt( "width", 1 );
	m_flHeight = pKeyValues->GetFloat( "height", 0 );
	m_flSpacing = pKeyValues->GetFloat( "spacing", 0 );
}

void CDmeEllipseInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	Vector vForward, vRight, vUp;
	AngleVectors( m_angles, &vForward, &vRight, &vUp );

	float fCirclePos = pParticle->m_nParticleIndex * m_flSpacing;
	float fUpBlend = cosf( fCirclePos );
	float fRightBlend = sinf( fCirclePos );

	pParticle->m_vecInitialPosition = m_vecCenter;
	VectorMA( pParticle->m_vecInitialPosition, fUpBlend * m_flHeight * 0.5f, vUp, pParticle->m_vecInitialPosition );
	VectorMA( pParticle->m_vecInitialPosition, fRightBlend * m_flWidth * 0.5f, vRight, pParticle->m_vecInitialPosition );

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Emit at a moving point
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmePositionMovingInitializer, CDmePositionMovingInitializer );

void CDmePositionMovingInitializer::OnConstruction()
{
	m_vecStart.Init( this, "start" );
	m_vecVelocity.Init( this, "velocity" );
	m_flRandomDist.Init( this, "randomDist" );
}

void CDmePositionMovingInitializer::OnDestruction()
{
}

void CDmePositionMovingInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecStart;
	vecStart.x = pKeyValues->GetFloat( "startx" );
	vecStart.y = pKeyValues->GetFloat( "starty" );
	vecStart.z = pKeyValues->GetFloat( "startz" );
	m_vecStart.Set( vecStart );

	Vector vecVelocity;
	vecVelocity.x = pKeyValues->GetFloat( "velocityx" );
	vecVelocity.y = pKeyValues->GetFloat( "velocityy" );
	vecVelocity.z = pKeyValues->GetFloat( "velocityz" );
	m_vecVelocity.Set( vecVelocity );

	m_flRandomDist = pKeyValues->GetFloat( "randomDist" );
}

void CDmePositionMovingInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	float dt = pParticle->m_flStartTime - info.m_pEmitter->EmissionStartTime();
	VectorMA( m_vecStart, dt, m_vecVelocity, pParticle->m_vecInitialPosition );
	if ( m_flRandomDist != 0.0f )
	{
		Vector vecOffset;
		vecOffset.Random( -m_flRandomDist, m_flRandomDist );
		pParticle->m_vecInitialPosition += vecOffset;
	}

	pParticle->m_vecPosition = pParticle->m_vecInitialPosition;
}


//-----------------------------------------------------------------------------
// Hacky crap for the smoke grenade
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeSmokeGrenadeUpdater, CDmeSmokeGrenadeUpdater );

void CDmeSmokeGrenadeUpdater::OnConstruction()
{
	m_vecCenter.Init( this, "center" );
	m_nParticlesPerDimension.Init( this, "particlesPerDimension" );
	m_flParticleSpacing.Init( this, "particleSpacing" );
	m_flRadiusExpandTime.Init( this, "radiusExpandTime" );
	m_flCutoffFraction.Init( this, "cutoffFraction" );
}

void CDmeSmokeGrenadeUpdater::OnDestruction()
{
}

void CDmeSmokeGrenadeUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecCenter;
	vecCenter.x = pKeyValues->GetFloat( "centerx" );
	vecCenter.y = pKeyValues->GetFloat( "centery" );
	vecCenter.z = pKeyValues->GetFloat( "centerz" );
	m_vecCenter.Set( vecCenter );

	m_nParticlesPerDimension = pKeyValues->GetInt( "particlesPerDimension", 1 );
	m_flParticleSpacing = pKeyValues->GetFloat( "particleSpacing", 0 );
	m_flRadiusExpandTime = pKeyValues->GetFloat( "radiusExpandTime", 0 );
	m_flCutoffFraction = pKeyValues->GetFloat( "cutoffFraction", 1.0f );
}

void CDmeSmokeGrenadeUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	// FIXME: Note that this isn't the most efficient implementation of doing this
	CDmeSpriteEmitter *pEmitter = assert_cast<CDmeSpriteEmitter*>( info.m_pEmitter );
	float flDt = info.m_flCurrentTime - pEmitter->EmissionStartTime();
	if ( flDt > m_flRadiusExpandTime )
	{
		 flDt = m_flRadiusExpandTime;
	}

	float flRadius = (m_flParticleSpacing*2) * (float)sin( flDt * M_PI * 0.5 / m_flRadiusExpandTime );
	float flInvNumPerDim = 1.0f / (m_nParticlesPerDimension-1);
 	float flOORadius = ( flRadius != 0.0f ) ? 1.0f / flRadius : 1.0f;
	float flOOCutoff = ( m_flCutoffFraction != 0.0f ) ? 1.0f / m_flCutoffFraction : 1.0f;

	// NOTE: Ordering here matches c_particle_smokegrenade
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		int x = pParticle->m_nParticleIndex / ( m_nParticlesPerDimension * m_nParticlesPerDimension );
		int y = ( pParticle->m_nParticleIndex - x * ( m_nParticlesPerDimension * m_nParticlesPerDimension ) ) / m_nParticlesPerDimension;
		int z = pParticle->m_nParticleIndex - x * ( m_nParticlesPerDimension * m_nParticlesPerDimension ) - y * m_nParticlesPerDimension;

		x = x % m_nParticlesPerDimension;
		y = y % m_nParticlesPerDimension;

		Vector vecDelta;
		vecDelta[0] = ((float)x * flInvNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;
		vecDelta[1] = ((float)y * flInvNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;
		vecDelta[2] = ((float)z * flInvNumPerDim) * m_flParticleSpacing * 2 - m_flParticleSpacing;
				  
		float flDistance = vecDelta.Length();
		if ( ( flDistance < flRadius ) && ( flDistance > flRadius * 0.5f ) )
		{
			vecDelta *= (flRadius * 0.5f) / flDistance;
		}

		VectorAdd( m_vecCenter.Get(), vecDelta, pParticle->m_vecPosition );
	    
		float flAlpha;
 		if ( flDistance >= flRadius )
		{
			flAlpha = 0.0f;
		}				 
		else
		{
			flAlpha = 1.0f - flDistance * flOORadius;
		
			// This changes the ramp to be very solid in the core, then taper off.
			if ( flAlpha > m_flCutoffFraction )
			{
				flAlpha = 1.0f;
			}
			else
			{
				// at cutoff it's 1, at 0, it's 0
				flAlpha = flAlpha * flOOCutoff;
			}
		}

		pParticle->m_Color[3] = (unsigned char)( (float)pParticle->m_Color[3] * flAlpha + 0.5f );
	}
}


//-----------------------------------------------------------------------------
// Kills particles that start in solid
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeSolidKillInitializer, CDmeSolidKillInitializer );

void CDmeSolidKillInitializer::OnConstruction()
{
}

void CDmeSolidKillInitializer::OnDestruction()
{
}

void CDmeSolidKillInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	int contents = enginetools->GetPointContents( pParticle->m_vecPosition );
	if ( contents & CONTENTS_SOLID )
	{
		pParticle->m_nFlags |= PARTICLE_DEAD;
	}
}


//-----------------------------------------------------------------------------
// Random lifetime
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomLifetimeInitializer, CDmeRandomLifetimeInitializer );

void CDmeRandomLifetimeInitializer::OnConstruction()
{
	m_flMinLifeTime.Init( this, "minLifetime" );
	m_flMaxLifeTime.Init( this, "maxLifetime" );
}

void CDmeRandomLifetimeInitializer::OnDestruction()
{
}

void CDmeRandomLifetimeInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinLifeTime = pKeyValues->GetFloat( "minLifetime", 1 );
	m_flMaxLifeTime = pKeyValues->GetFloat( "maxLifetime", 1 );
}

void CDmeRandomLifetimeInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_flLifeTime = RandomFloat( m_flMinLifeTime, m_flMaxLifeTime );
}


//-----------------------------------------------------------------------------
// Initializers
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeAttachmentVelocityInitializer, CDmeAttachmentVelocityInitializer );

void CDmeAttachmentVelocityInitializer::OnConstruction()
{
	m_hGameModel.Init( this, "gameModel" );
	m_nAttachmentIndex.Init( this, "attachmentIndex" );
	m_vecFixedVelocity.Init( this, "fixedVelocity" );
	m_flMinAttachmentSpeed.Init( this, "minAttachmentSpeed" );
	m_flMaxAttachmentSpeed.Init( this, "maxAttachmentSpeed" );
	m_flMinRandomSpeed.Init( this, "minRandomSpeed" );
	m_flMaxRandomSpeed.Init( this, "maxRandomSpeed" );
}

void CDmeAttachmentVelocityInitializer::OnDestruction()
{
}

void CDmeAttachmentVelocityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_nAttachmentIndex = pKeyValues->GetInt( "attachmentIndex", 0 );
	m_hGameModel = (CDmeDag*)pKeyValues->GetPtr( "entindex" );
	m_flMinAttachmentSpeed = pKeyValues->GetFloat( "minAttachmentSpeed", 0 );
	m_flMaxAttachmentSpeed = pKeyValues->GetFloat( "maxAttachmentSpeed", 0 );
	m_flMinRandomSpeed = pKeyValues->GetFloat( "minRandomSpeed", 0 );
	m_flMaxRandomSpeed = pKeyValues->GetFloat( "maxRandomSpeed", 0 );

	Vector vecFixedVelocity;
	vecFixedVelocity.x = pKeyValues->GetFloat( "fixedVelX", 0 );
	vecFixedVelocity.y = pKeyValues->GetFloat( "fixedVelY", 0 );
	vecFixedVelocity.z = pKeyValues->GetFloat( "fixedVelZ", 0 );
	m_vecFixedVelocity = vecFixedVelocity;
}

void CDmeAttachmentVelocityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	// Will set to GetAbsOrigin, GetAbsAngles if attachment is not found
	pParticle->m_vecVelocity = m_vecFixedVelocity;
	if ( ( m_flMinAttachmentSpeed != 0.0f ) && ( m_flMaxAttachmentSpeed != 0.0f ) )
	{
		CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( m_hGameModel );
		if ( pPuppet )
		{
			Vector vecPosition;
			QAngle vecEmitAngles;
			pPuppet->GetAttachment( m_nAttachmentIndex,vecPosition, vecEmitAngles );

			Vector dir;
			AngleVectors( vecEmitAngles, &dir );
			float flSpeed = RandomFloat( m_flMinAttachmentSpeed, m_flMaxAttachmentSpeed );
			VectorMA( pParticle->m_vecVelocity, flSpeed, dir, pParticle->m_vecVelocity );
		}
	}

	if ( ( m_flMinRandomSpeed != 0.0f ) || ( m_flMaxRandomSpeed != 0.0f ) )
	{
		Vector vecRandomVel;
		vecRandomVel.Random( -1.0f, 1.0f );
		vecRandomVel *= RandomFloat( m_flMinRandomSpeed, m_flMaxRandomSpeed );
		pParticle->m_vecVelocity +=	vecRandomVel;
	}
}


//-----------------------------------------------------------------------------
// constant velocity initializer
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeConstantVelocityInitializer, CDmeConstantVelocityInitializer );

void CDmeConstantVelocityInitializer::OnConstruction()
{
	m_vecVelocity.Init( this, "velocity" );
}

void CDmeConstantVelocityInitializer::OnDestruction()
{
}

void CDmeConstantVelocityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecVelocity;
	vecVelocity.x = pKeyValues->GetFloat( "velocityX", 0 );
	vecVelocity.y = pKeyValues->GetFloat( "velocityY", 0 );
	vecVelocity.z = pKeyValues->GetFloat( "velocityZ", 0 );
	m_vecVelocity = vecVelocity;
}

void CDmeConstantVelocityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_vecVelocity = m_vecVelocity;
}



//-----------------------------------------------------------------------------
// constant velocity initializer
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeDecayVelocityInitializer, CDmeDecayVelocityInitializer );

void CDmeDecayVelocityInitializer::OnConstruction()
{
	m_vecVelocity.Init( this, "velocity" );
	m_velDecayTo.Init( this, "decayto" );
	m_velDecayTime.Init( this, "decaytime" );
}

void CDmeDecayVelocityInitializer::OnDestruction()
{
}

void CDmeDecayVelocityInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	Vector vecVelocity;
	vecVelocity.x = pKeyValues->GetFloat( "velocityX", 0 );
	vecVelocity.y = pKeyValues->GetFloat( "velocityY", 0 );
	vecVelocity.z = pKeyValues->GetFloat( "velocityZ", 0 );
	m_vecVelocity = vecVelocity;
	m_velDecayTo = pKeyValues->GetFloat( "decayto", 0 );
	m_velDecayTime = pKeyValues->GetFloat( "decaytime", 0 );
}

void CDmeDecayVelocityInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_vecVelocity = m_vecVelocity;
	pParticle->m_velDecayTo = m_velDecayTo;
	pParticle->m_velDecayTime = m_velDecayTime;
}



//-----------------------------------------------------------------------------
// Deal with position
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmePositionVelocityUpdater, CDmePositionVelocityUpdater );

void CDmePositionVelocityUpdater::OnConstruction()
{
}

void CDmePositionVelocityUpdater::OnDestruction()
{
}

void CDmePositionVelocityUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float flDt = info.m_flCurrentTime - pParticle->m_flStartTime;
		VectorMA( pParticle->m_vecInitialPosition, flDt, pParticle->m_vecVelocity, pParticle->m_vecPosition ); 
	}
}


//-----------------------------------------------------------------------------
// Deal with position
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmePositionVelocityDecayUpdater, CDmePositionVelocityDecayUpdater );

void CDmePositionVelocityDecayUpdater::OnConstruction()
{
}

void CDmePositionVelocityDecayUpdater::OnDestruction()
{
}

void CDmePositionVelocityDecayUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float flDt = info.m_flCurrentTime - pParticle->m_flStartTime;

		// do the integral for the velocity
		float flDist = ExponentialDecayIntegral( pParticle->m_velDecayTo, pParticle->m_velDecayTime, flDt );
		VectorMA( pParticle->m_vecInitialPosition, flDist, pParticle->m_vecVelocity, pParticle->m_vecPosition ); 
	}
}


//-----------------------------------------------------------------------------
// Deal with roll
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomRollInitializer, CDmeRandomRollInitializer );

void CDmeRandomRollInitializer::OnConstruction()
{
	m_flMinRoll.Init( this, "minRoll" );
	m_flMaxRoll.Init( this, "maxRoll" );
}

void CDmeRandomRollInitializer::OnDestruction()
{
}

void CDmeRandomRollInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinRoll = pKeyValues->GetFloat( "minRoll", 0 );
	m_flMaxRoll = pKeyValues->GetFloat( "maxRoll", 0 );
}

void CDmeRandomRollInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_flRoll = RandomFloat( m_flMinRoll, m_flMaxRoll );
}


IMPLEMENT_ELEMENT_FACTORY( DmeRandomRollSpeedInitializer, CDmeRandomRollSpeedInitializer );

void CDmeRandomRollSpeedInitializer::OnConstruction()
{
	m_flMinRollSpeed.Init( this, "minRollSpeed" );
	m_flMaxRollSpeed.Init( this, "maxRollSpeed" );
}

void CDmeRandomRollSpeedInitializer::OnDestruction()
{
}

void CDmeRandomRollSpeedInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinRollSpeed = pKeyValues->GetFloat( "minRollSpeed", 0 );
	m_flMaxRollSpeed = pKeyValues->GetFloat( "maxRollSpeed", 0 );
}

void CDmeRandomRollSpeedInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_flRollSpeed = pParticle->m_flInitialRollSpeed = RandomFloat( m_flMinRollSpeed, m_flMaxRollSpeed );
}


IMPLEMENT_ELEMENT_FACTORY( DmeSplitRandomRollSpeedInitializer, CDmeSplitRandomRollSpeedInitializer );

void CDmeSplitRandomRollSpeedInitializer::OnConstruction()
{
	m_flMinRollSpeed.Init( this, "minRollSpeed" );
	m_flMaxRollSpeed.Init( this, "maxRollSpeed" );
}

void CDmeSplitRandomRollSpeedInitializer::OnDestruction()
{
}

void CDmeSplitRandomRollSpeedInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinRollSpeed = pKeyValues->GetFloat( "minRollSpeed", 0 );
	m_flMaxRollSpeed = pKeyValues->GetFloat( "maxRollSpeed", 0 );
}

void CDmeSplitRandomRollSpeedInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	pParticle->m_flRollSpeed = pParticle->m_flInitialRollSpeed = ( RandomInt( 0, 1 ) == 0 ? -1 : 1 ) * RandomFloat( m_flMinRollSpeed, m_flMaxRollSpeed );
}


IMPLEMENT_ELEMENT_FACTORY( DmeRollUpdater, CDmeRollUpdater );

void CDmeRollUpdater::OnConstruction()
{
}

void CDmeRollUpdater::OnDestruction()
{
}

void CDmeRollUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float flStartTime = ( info.m_flLastTime < pParticle->m_flStartTime ) ? pParticle->m_flStartTime : info.m_flLastTime;
		float flDt = info.m_flCurrentTime - flStartTime;
		pParticle->m_flRoll += flDt * pParticle->m_flRollSpeed;
		Assert( fabs(pParticle->m_flRoll) <= 1e6 );
	}
}


IMPLEMENT_ELEMENT_FACTORY( DmeRollSpeedAttenuateUpdater, CDmeRollSpeedAttenuateUpdater );

void CDmeRollSpeedAttenuateUpdater::OnConstruction()
{
	m_flAttenuation.Init( this, "attenuation" ); 
	m_flAttenuationTime.Init( this, "attenuationTime" ); 
	m_flMinRollSpeed.Init( this, "minRollSpeed" ); 
}

void CDmeRollSpeedAttenuateUpdater::OnDestruction()
{
}

void CDmeRollSpeedAttenuateUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flAttenuation = pKeyValues->GetFloat( "attenuation", 1.0f );
	m_flAttenuationTime = pKeyValues->GetFloat( "attenuationTme", 1.0f );
	m_flMinRollSpeed = pKeyValues->GetFloat( "minRollSpeed", 0.0f );
}

void CDmeRollSpeedAttenuateUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{			   
		float flDt = info.m_flCurrentTime - pParticle->m_flStartTime;
		if ( flDt < 0.0f )
		{
			flDt = 0.0f;
		}
		float flPower = ( m_flAttenuationTime != 0.0f ) ? flDt / m_flAttenuationTime : 1.0f;
		pParticle->m_flRollSpeed = pParticle->m_flInitialRollSpeed * pow( m_flAttenuation, flPower );
		Assert( fabs(pParticle->m_flRollSpeed) < 1e6 );
		if ( fabs( pParticle->m_flRollSpeed ) < m_flMinRollSpeed )
		{
			pParticle->m_flRollSpeed = ( pParticle->m_flRollSpeed > 0.0f ) ? m_flMinRollSpeed : -m_flMinRollSpeed;
		}
	}
}


//-----------------------------------------------------------------------------
// Deal with color
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomInterpolatedColorInitializer, CDmeRandomInterpolatedColorInitializer );

void CDmeRandomInterpolatedColorInitializer::OnConstruction()
{
	m_Color1.Init( this, "color1" );
	m_Color2.Init( this, "color2" );
}

void CDmeRandomInterpolatedColorInitializer::OnDestruction()
{
}

void CDmeRandomInterpolatedColorInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_Color1.Set( pKeyValues->GetColor( "color1" ) );
	m_Color2.Set( pKeyValues->GetColor( "color2" ) );
}

void CDmeRandomInterpolatedColorInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	float flValue = RandomFloat( 0.0f, 1.0f );
	pParticle->m_Color[0] = (unsigned char)( m_Color1[0] * ( 1.0f - flValue ) + m_Color2[0] * flValue + 0.5f );
	pParticle->m_Color[1] = (unsigned char)( m_Color1[1] * ( 1.0f - flValue ) + m_Color2[1] * flValue + 0.5f );
	pParticle->m_Color[2] = (unsigned char)( m_Color1[2] * ( 1.0f - flValue ) + m_Color2[2] * flValue + 0.5f );
	pParticle->m_InitialColor = pParticle->m_Color; 
	pParticle->m_FinalColor = pParticle->m_Color; 
}


IMPLEMENT_ELEMENT_FACTORY( DmeRandomValueColorInitializer, CDmeRandomValueColorInitializer );

void CDmeRandomValueColorInitializer::OnConstruction()
{
	m_InitialColor.Init( this, "startColor" );
	m_flMinInitialValueDelta.Init( this, "minStartValueDelta" );
	m_flMaxInitialValueDelta.Init( this, "maxStartValueDelta" );
	m_FinalColor.Init( this, "endColor" );
	m_flMinFinalValueDelta.Init( this, "minEndValueDelta" );
	m_flMaxFinalValueDelta.Init( this, "maxEndValueDelta" );
}

void CDmeRandomValueColorInitializer::OnDestruction()
{
}

void CDmeRandomValueColorInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_InitialColor.Set( pKeyValues->GetColor( "startColor" ) );
	m_flMinInitialValueDelta = pKeyValues->GetFloat( "minStartValueDelta", 0 );
	m_flMaxInitialValueDelta = pKeyValues->GetFloat( "maxStartValueDelta", 0 );
	m_FinalColor.Set( pKeyValues->GetColor( "endColor" ) );
	m_flMinFinalValueDelta = pKeyValues->GetFloat( "minEndValueDelta", 0 );
	m_flMaxFinalValueDelta = pKeyValues->GetFloat( "maxEndValueDelta", 0 );
}

void CDmeRandomValueColorInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	Vector initialColor( m_InitialColor.r(), m_InitialColor.g(), m_InitialColor.b() );
	Vector offsetColor = initialColor;
	unsigned char nMaxVal = max( m_InitialColor[0], m_InitialColor[1] );
	if ( nMaxVal < m_InitialColor[2] )
	{
		nMaxVal = m_InitialColor[2];
	}
	offsetColor /= (float)nMaxVal;

	offsetColor *= 255.0f * RandomFloat( m_flMinInitialValueDelta, m_flMaxInitialValueDelta );
	offsetColor += initialColor;

	Vector finalColor( m_FinalColor.r(), m_FinalColor.g(), m_FinalColor.b() );
	Vector finalOffsetColor = finalColor;
	if ( m_flMinFinalValueDelta != 0.0f || m_flMaxFinalValueDelta != 0.0f )
	{
		nMaxVal = max( m_FinalColor[0], m_FinalColor[1] );
		if ( nMaxVal < m_FinalColor[2] )
		{
			nMaxVal = m_FinalColor[2];
		}
		finalOffsetColor /= (float)nMaxVal;

		finalOffsetColor *= 255.0f * RandomFloat( m_flMinFinalValueDelta, m_flMaxFinalValueDelta );
		finalOffsetColor += finalColor;
	}
	pParticle->m_Color[0] = clamp( offsetColor[0], 0, 255 );
	pParticle->m_Color[1] = clamp( offsetColor[1], 0, 255 );
	pParticle->m_Color[2] = clamp( offsetColor[2], 0, 255 );
	pParticle->m_InitialColor = pParticle->m_Color; 
	pParticle->m_FinalColor[0] = clamp( finalOffsetColor[0], 0, 255 );
	pParticle->m_FinalColor[1] = clamp( finalOffsetColor[1], 0, 255 );
	pParticle->m_FinalColor[2] = clamp( finalOffsetColor[2], 0, 255 );
}


IMPLEMENT_ELEMENT_FACTORY( DmeColorUpdater, CDmeColorUpdater );

void CDmeColorUpdater::OnConstruction()
{
}

void CDmeColorUpdater::OnDestruction()
{
}

void CDmeColorUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
		pParticle->m_Color[0] = Lerp( t, pParticle->m_InitialColor[0], pParticle->m_FinalColor[0] );
		pParticle->m_Color[1] = Lerp( t, pParticle->m_InitialColor[1], pParticle->m_FinalColor[1] );
		pParticle->m_Color[2] = Lerp( t, pParticle->m_InitialColor[2], pParticle->m_FinalColor[2] );
	}
}


IMPLEMENT_ELEMENT_FACTORY( DmeColorDynamicLightUpdater, CDmeColorDynamicLightUpdater );

void CDmeColorDynamicLightUpdater::OnConstruction()
{
}

void CDmeColorDynamicLightUpdater::OnDestruction()
{
}

void CDmeColorDynamicLightUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Vector vMins, vMaxs;
	info.m_pParticleSystem->GetWorldSpaceBounds( vMins, vMaxs );

	// Create list of dynamic lights
	dlight_t *lights[MAX_DLIGHTS];
	ActiveLight_t pActiveLights[MAX_DLIGHTS];
	int nLights = enginetools->GetActiveDLights( lights );
	int nActiveLights = 0;
	for ( int i=0; i < nLights; i++ )
	{
		dlight_t *pIn = lights[i];
		if ( pIn->origin.x + pIn->radius <= vMins.x || 
			 pIn->origin.y + pIn->radius <= vMins.y || 
			 pIn->origin.z + pIn->radius <= vMins.z || 
			 pIn->origin.x - pIn->radius >= vMaxs.x || 
			 pIn->origin.y - pIn->radius >= vMaxs.y || 
			 pIn->origin.z - pIn->radius >= vMaxs.z )
		{
			continue;
		}

		ActiveLight_t *pOut = &pActiveLights[nActiveLights];
		if ( (pIn->color.r != 0 || pIn->color.g != 0 || pIn->color.b != 0) && pIn->color.exponent != 0 )
		{
			ColorRGBExp32ToVector( pIn->color, pOut->m_vColor );
			pOut->m_vColor /= 255.0f;
			pOut->m_vOrigin = pIn->origin;
			pOut->m_flRadius = pIn->radius;
			++nActiveLights;
		}
	}

	if ( nActiveLights == 0 )
		return;

	// Apply the dynamic lights to each particle
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		Vector color( pParticle->m_Color[0], pParticle->m_Color[1], pParticle->m_Color[2] );
		color /= 255.0f;
		for ( int i=0; i < nActiveLights; i++ )
		{
			ActiveLight_t *pLight = &pActiveLights[i];

			float flDistSqr = (pParticle->m_vecPosition - pLight->m_vOrigin).LengthSqr();
			float flLightRadiusSqr = (pLight->m_flRadius + pParticle->m_flSize) * (pLight->m_flRadius + pParticle->m_flSize);
			if ( flDistSqr < flLightRadiusSqr )
			{
				color += pLight->m_vColor * (1 - flDistSqr / flLightRadiusSqr) * 0.1f;
			}
		}
	
		// Rescale the color..
		float flMax = max( color.x, max( color.y, color.z ) );
		if ( flMax > 1 )
		{
			color /= flMax;
		}

		pParticle->m_Color[0] = (unsigned char)( color.x *  255.9f );
		pParticle->m_Color[1] = (unsigned char)( color.y *  255.9f );
		pParticle->m_Color[2] = (unsigned char)( color.z *  255.9f );
	}
}


IMPLEMENT_ELEMENT_FACTORY( DmeRandomAlphaInitializer, CDmeRandomAlphaInitializer );

void CDmeRandomAlphaInitializer::OnConstruction()
{
	m_nMinStartAlpha.Init( this, "minStartAlpha" );
	m_nMaxStartAlpha.Init( this, "maxStartAlpha" );
	m_nMinEndAlpha.Init( this, "minEndAlpha" );
	m_nMaxEndAlpha.Init( this, "maxEndAlpha" );
}

void CDmeRandomAlphaInitializer::OnDestruction()
{
}

void CDmeRandomAlphaInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_nMinStartAlpha = pKeyValues->GetInt( "minStartAlpha", 255 );
	m_nMaxStartAlpha = pKeyValues->GetInt( "maxStartAlpha", 255 );
	m_nMinEndAlpha = pKeyValues->GetInt( "minEndAlpha", 255 );
	m_nMaxEndAlpha = pKeyValues->GetInt( "maxEndAlpha", 255 );
}

void CDmeRandomAlphaInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	unsigned char a = RandomInt( m_nMinStartAlpha, m_nMaxStartAlpha );
	pParticle->m_nInitialAlpha = a;
	pParticle->m_Color[3] = a;
	pParticle->m_nFinalAlpha = RandomInt( m_nMinEndAlpha, m_nMaxEndAlpha );
}


IMPLEMENT_ELEMENT_FACTORY( DmeAlphaLinearUpdater, CDmeAlphaLinearUpdater );

void CDmeAlphaLinearUpdater::OnConstruction()
{
	m_flFadeDuration.Init( this, "duration" );
}

void CDmeAlphaLinearUpdater::OnDestruction()
{
}

void CDmeAlphaLinearUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flFadeDuration = pKeyValues->GetFloat( "duration", 0.0f );
}

void CDmeAlphaLinearUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	if ( m_flFadeDuration <= 0.0f )
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
			pParticle->m_Color[3] = Lerp( t, pParticle->m_nInitialAlpha, pParticle->m_nFinalAlpha );
		}
	}
	else
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		float flOODuration = 1.0f / m_flFadeDuration;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float flFadeStartTime = pParticle->m_flStartTime + pParticle->m_flLifeTime - m_flFadeDuration;
			float t = ( info.m_flCurrentTime - flFadeStartTime ) * flOODuration;
			t = clamp( t, 0.0f, 1.0f );
			pParticle->m_Color[3] = Lerp( t, pParticle->m_nInitialAlpha, pParticle->m_nFinalAlpha );
		}
	}
}


IMPLEMENT_ELEMENT_FACTORY( DmeAlphaCosineUpdater, CDmeAlphaCosineUpdater );

void CDmeAlphaCosineUpdater::OnConstruction()
{
	m_flFadeDuration.Init( this, "duration" );
}

void CDmeAlphaCosineUpdater::OnDestruction()
{
}

void CDmeAlphaCosineUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flFadeDuration = pKeyValues->GetFloat( "duration", 0.0f );
}

void CDmeAlphaCosineUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	if ( m_flFadeDuration <= 0.0f )
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
			pParticle->m_Color[3] = Lerp( t, pParticle->m_nInitialAlpha, pParticle->m_nFinalAlpha );
		}
	}
	else
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		float flOODuration = 1.0f / m_flFadeDuration;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float flFadeStartTime = pParticle->m_flStartTime + pParticle->m_flLifeTime - m_flFadeDuration;
			if ( info.m_flCurrentTime < flFadeStartTime )
			{
				pParticle->m_Color[3] = pParticle->m_nInitialAlpha;
			}
			else if ( info.m_flCurrentTime >= flFadeStartTime + m_flFadeDuration )
			{
				pParticle->m_Color[3] = pParticle->m_nFinalAlpha;
			}
			else
			{
				float t = ( info.m_flCurrentTime - flFadeStartTime ) * flOODuration;
				t = cos(t * 3.14159f) * 0.5f + 0.5f;
				pParticle->m_Color[3] = Lerp( t, pParticle->m_nFinalAlpha, pParticle->m_nInitialAlpha );
			}
		}
	}
}


IMPLEMENT_ELEMENT_FACTORY( DmeAlphaSineUpdater, CDmeAlphaSineUpdater );

void CDmeAlphaSineUpdater::OnConstruction()
{
	m_flFadeDuration.Init( this, "duration" );
}

void CDmeAlphaSineUpdater::OnDestruction()
{
}

void CDmeAlphaSineUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flFadeDuration = pKeyValues->GetFloat( "duration", 0.0f );
}

void CDmeAlphaSineUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	if ( m_flFadeDuration <= 0.0f )
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
			t = sin( t * 3.14159f );
			pParticle->m_Color[3] = Lerp( t, pParticle->m_nInitialAlpha, pParticle->m_nFinalAlpha );
		}
	}
	else
	{
		Particle_t *pParticle = info.m_pFirstParticle;
		float flOODuration = 1.0f / m_flFadeDuration;
		for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
		{
			float flFadeStartTime = pParticle->m_flStartTime + pParticle->m_flLifeTime - m_flFadeDuration;
			if (( info.m_flCurrentTime < flFadeStartTime ) || ( info.m_flCurrentTime >= flFadeStartTime + m_flFadeDuration ))
			{
				pParticle->m_Color[3] = pParticle->m_nInitialAlpha;
			}
			else
			{
				float t = ( info.m_flCurrentTime - flFadeStartTime ) * flOODuration;
				t = sin( t * 3.14159f );
				pParticle->m_Color[3] = Lerp( t, pParticle->m_nInitialAlpha, pParticle->m_nFinalAlpha );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Alpha ramp that just fades on and off over the life of the particle
//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeAlphaSineRampUpdater, CDmeAlphaSineRampUpdater );

void CDmeAlphaSineRampUpdater::OnConstruction()
{
}

void CDmeAlphaSineRampUpdater::OnDestruction()
{
}

void CDmeAlphaSineRampUpdater::LoadFromKeyValues( KeyValues *pKeyValues )
{
}

void CDmeAlphaSineRampUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
		t = sin( t * 3.14159f );
		pParticle->m_Color[3] = t * pParticle->m_nInitialAlpha;
	}
}


//-----------------------------------------------------------------------------
// Deal with size
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomSizeInitializer, CDmeRandomSizeInitializer );

void CDmeRandomSizeInitializer::OnConstruction()
{
	m_flMinStartSize.Init( this, "minStartSize" );
	m_flMaxStartSize.Init( this, "maxStartSize" );
	m_flMinEndSize.Init( this, "minEndSize" );
	m_flMaxEndSize.Init( this, "maxEndSize" );
}

void CDmeRandomSizeInitializer::OnDestruction()
{
}

void CDmeRandomSizeInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinStartSize = pKeyValues->GetInt( "minStartSize", 255 );
	m_flMaxStartSize = pKeyValues->GetInt( "maxStartSize", 255 );
	m_flMinEndSize = pKeyValues->GetInt( "minEndSize", 255 );
	m_flMaxEndSize = pKeyValues->GetInt( "maxEndSize", 255 );
}

void CDmeRandomSizeInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	float flSize = RandomFloat( m_flMinStartSize, m_flMaxStartSize );
	pParticle->m_flInitialSize = flSize;
	pParticle->m_flSize = flSize;
	pParticle->m_flFinalSize = RandomFloat( m_flMinEndSize, m_flMaxEndSize );
}

IMPLEMENT_ELEMENT_FACTORY( DmeMuzzleFlashSizeInitializer, CDmeMuzzleFlashSizeInitializer );

void CDmeMuzzleFlashSizeInitializer::OnConstruction()
{
	m_flMinRandomFactor.Init( this, "minRandomFactor" );
	m_flMaxRandomFactor.Init( this, "maxRandomFactor" );
	m_flIndexedBase .Init( this, "indexedBase" );
	m_flIndexedDelta.Init( this, "indexedDelta" );
}

void CDmeMuzzleFlashSizeInitializer::OnDestruction()
{
}

void CDmeMuzzleFlashSizeInitializer::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flMinRandomFactor = pKeyValues->GetFloat( "minRandomFactor", 0.0f );
	m_flMaxRandomFactor = pKeyValues->GetFloat( "maxRandomFactor", 1.0f );
	m_flIndexedBase  = pKeyValues->GetFloat( "indexedBase",  0.0f );
	m_flIndexedDelta = pKeyValues->GetFloat( "indexedDelta", 1.0f );
}

void CDmeMuzzleFlashSizeInitializer::InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle )
{
	float flSize = RandomFloat( m_flMinRandomFactor, m_flMaxRandomFactor );
	flSize *= m_flIndexedBase + m_flIndexedDelta * pParticle->m_nParticleIndex;
	pParticle->m_flInitialSize = flSize;
	pParticle->m_flSize = flSize;
	pParticle->m_flFinalSize = flSize;
}


IMPLEMENT_ELEMENT_FACTORY( DmeSizeUpdater, CDmeSizeUpdater );

void CDmeSizeUpdater::OnConstruction()
{
}

void CDmeSizeUpdater::OnDestruction()
{
}

void CDmeSizeUpdater::UpdateParticles( ParticleUpdateInfo_t &info )
{
	Particle_t *pParticle = info.m_pFirstParticle;
	for ( ; pParticle <= info.m_pLastParticle; ++pParticle )
	{
		float t = (pParticle->m_flLifeTime != 0.0f) ? ( info.m_flCurrentTime - pParticle->m_flStartTime ) / pParticle->m_flLifeTime : 1.0f;
		pParticle->m_flSize = Lerp( t, pParticle->m_flInitialSize, pParticle->m_flFinalSize );
	}
}


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeEmitter, CDmeEmitter );

void CDmeEmitter::OnConstruction()
{
	m_flEmissionStartTime.Init( this, "startTime" );
	m_flEmissionDuration.Init( this, "duration" );
	m_nEmissionCount.Init( this, "count" );

	m_flNextEmissionTime = FLT_MAX;
	m_flLastEmissionTime = -FLT_MAX;
	m_flMaxParticleLifeTime = FLT_MAX;
	m_flEmissionDt = 0.0f;
}

void CDmeEmitter::OnDestruction()
{
}


//-----------------------------------------------------------------------------
// Load from KeyValues
//-----------------------------------------------------------------------------
void CDmeEmitter::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_flEmissionStartTime = pKeyValues->GetFloat( "startTime", 0.0f );
	m_flEmissionDuration = pKeyValues->GetFloat( "duration", 0.0f );
	m_nEmissionCount = pKeyValues->GetInt( "count", 0 );
}


//-----------------------------------------------------------------------------
// resolve
//-----------------------------------------------------------------------------
void CDmeEmitter::Resolve()
{
	if ( m_flEmissionDuration.IsDirty() || m_nEmissionCount.IsDirty() )
	{
		if ( m_nEmissionCount != 0 )
		{
			if ( m_flEmissionDuration >= 0.0f )
			{
				m_flEmissionDt = m_flEmissionDuration / (float)m_nEmissionCount;
			}
			else
			{
				// Duration < 0 means continuous emission, count contains particles per second
				m_flEmissionDt = 1.0f / (float)m_nEmissionCount;
			}
		}
		else
		{
			m_flEmissionDt = 0.0f;
		}
	}

	if ( m_flEmissionStartTime.IsDirty() )
	{
		UpdateEmitterStateAtTime( m_flLastEmissionTime );
	}
}


//-----------------------------------------------------------------------------
// Updates internal emitter state given a particular time
//-----------------------------------------------------------------------------
void CDmeEmitter::UpdateEmitterStateAtTime( float flCurrentTime )
{
	if ( flCurrentTime < m_flEmissionStartTime )
	{
		m_nCountEmitted = 0;
		m_flNextEmissionTime = m_flEmissionStartTime;
		return;
	}

	if ( ( m_flEmissionDuration >= 0.0f ) && ( flCurrentTime > m_flEmissionStartTime + m_flEmissionDuration ) )
	{
		m_nCountEmitted = m_nEmissionCount;
		m_flNextEmissionTime = FLT_MAX;
	}
	else
	{
		if ( m_flEmissionDt != 0.0f )
		{
			m_nCountEmitted = (int)( ( flCurrentTime - m_flEmissionStartTime ) / m_flEmissionDt );
			m_flNextEmissionTime = m_flEmissionStartTime + ( m_nCountEmitted + 1 ) * m_flEmissionDt;
		}
		else
		{
			m_nCountEmitted = m_nEmissionCount;
			m_flNextEmissionTime = FLT_MAX;
		}
	}
}


//-----------------------------------------------------------------------------
// Simulate particles
//-----------------------------------------------------------------------------
void CDmeEmitter::EmitParticles( CDmeParticleSystem* pParticleSystem, float flCurrentTime )
{
	// FIXME: Hack for time (since we could be scrubbing), only necessary for non-continuous emitting emitters
	float flFinalEmissionTime = flCurrentTime;
	if ( flCurrentTime < m_flLastEmissionTime )
	{
		if ( m_flMaxParticleLifeTime != FLT_MAX )
		{
			UpdateEmitterStateAtTime( flCurrentTime - m_flMaxParticleLifeTime );

			// NOTE: If scrubbing backwards is too expensive,
			// eliminate the next two lines and uncomment the lines afterwards
			flFinalEmissionTime = flCurrentTime;
			RemoveAllParticles();

//			flFinalEmissionTime = m_flLastEmissionTime - m_flMaxParticleLifeTime;
//			if ( flCurrentTime < flFinalEmissionTime )
//			{
//				flFinalEmissionTime = flCurrentTime;
//			}
		}
		else
		{
			UpdateEmitterStateAtTime( flCurrentTime );
		}
	}
	m_flLastEmissionTime = flCurrentTime;
	
	// Emit new particles
	ParticleInitializeInfo_t info;
	info.m_pParticleSystem = pParticleSystem;
	info.m_pEmitter = this;
	info.m_flCurrentTime = flCurrentTime;

	while ( m_flNextEmissionTime <= flCurrentTime )
	{
		// Don't emit a particle if it's not going to be visible
		if ( ( m_flNextEmissionTime <= flFinalEmissionTime ) &&
			( ( m_flMaxParticleLifeTime == FLT_MAX ) || ( flCurrentTime - m_flNextEmissionTime <= m_flMaxParticleLifeTime ) ) )
		{
			RandomSeed( m_nCountEmitted ); // reseed the randomizer to make simulation repeatable (important for scubbing backwards!)
			EmitParticle( info, m_nCountEmitted, m_flNextEmissionTime );
		}

		++m_nCountEmitted;
 		if ( ( m_flEmissionDuration >= 0.0f ) && ( m_nCountEmitted >= m_nEmissionCount ) )
		{
			Assert( m_nCountEmitted == m_nEmissionCount );
			m_flNextEmissionTime = FLT_MAX;
			break;
		}

		m_flNextEmissionTime += m_flEmissionDt;
	}
}


//-----------------------------------------------------------------------------
// Set up lighting conditions
//-----------------------------------------------------------------------------
void CDmeEmitter::SetUpLighting( const Vector &vecCenter )
{
	// Set up lighting conditions
	MaterialLightingState_t state;
	state.m_vecLightingOrigin = vecCenter;
	state.m_nLocalLightCount = enginetools->GetLightingConditions( vecCenter, 
		state.m_vecAmbientCube, MATERIAL_MAX_LIGHT_COUNT, state.m_pLocalLightDesc );

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetLightingState( state );
}


//-----------------------------------------------------------------------------
// Randomly selects from other emitters
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeRandomEmitter, CDmeRandomEmitter );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::OnConstruction()
{
	m_Emitters.Init( this, "emitters" );
	m_Amounts.Init( this, "amounts" );
}

void CDmeRandomEmitter::OnDestruction()
{
}



//-----------------------------------------------------------------------------
// Load from KeyValues
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::LoadFromKeyValues( KeyValues *pKeyValues )
{
	BaseClass::LoadFromKeyValues( pKeyValues );

	KeyValues *pSubKey;
	for ( pSubKey = pKeyValues->GetFirstTrueSubKey(); pSubKey; pSubKey = pSubKey->GetNextTrueSubKey() )
	{
		float flAmount = pSubKey->GetFloat( "randomamount", 0.0f );
		if ( flAmount == 0.0f )
			continue;

		// Create an emitter
		KeyValues *pEmitterKeys = pSubKey->GetFirstTrueSubKey();
		if ( !pEmitterKeys )
			continue;

		CDmeEmitter *pEmitter = GetElement<CDmeEmitter>( g_pDataModel->CreateElement( pEmitterKeys->GetName(), "emitter", GetFileId() ) );
		if ( !pEmitter )
		{
			Warning( "CDmeRandomEmitter::LoadFromKeyValues: Unknown emitter type %s\n", pEmitterKeys->GetName() );
			continue;
		}
		pEmitter->LoadFromKeyValues( pEmitterKeys );
		m_Emitters.AddToTail( pEmitter );
		m_Amounts.AddToTail( flAmount );
	}
}


//-----------------------------------------------------------------------------
// resolve
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::Resolve()
{
	BaseClass::Resolve();

	if ( m_Amounts.IsDirty() )
	{
		m_flTotalAmount = 0.0f;
		int nCount = m_Amounts.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_flTotalAmount += m_Amounts[i];
		}
	}

	if ( m_Emitters.IsDirty() )
	{
		m_flMaxParticleLifeTime = 0;

		int nCount = m_Emitters.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			// Force a recomputation of the emitters particle lifetime
			m_Emitters[i]->Resolve();
			m_flMaxParticleLifeTime = max( m_flMaxParticleLifeTime, m_Emitters[i]->MaxParticleLifetime() );
		}
	}
}

	
//-----------------------------------------------------------------------------
// Emit a particle
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::EmitParticle( ParticleInitializeInfo_t &info, int nParticleIndex, float flStartTime )
{
	int nCount = m_Amounts.Count();
	if ( nCount == 0 )
		return;

	float flRandom = RandomFloat( 0.0f, m_flTotalAmount );
	for ( int i = 0; i < nCount; ++i )
	{
		if ( flRandom <= m_Amounts[i] )
		{
			m_Emitters[i]->EmitParticle( info, nParticleIndex, flStartTime );
			return;
		}
		flRandom -= m_Amounts[i];
	}

	// If it falls through here it's because of precision problems
	m_Emitters[nCount-1]->EmitParticle( info, nParticleIndex, flStartTime );
}


//-----------------------------------------------------------------------------
// Remove all particles
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::RemoveAllParticles()
{
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->RemoveAllParticles();
	}
}


//-----------------------------------------------------------------------------
// Simulate particles
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::Simulate( CDmeParticleSystem *pParticleSystem, float flCurrentTime )
{
	EmitParticles( pParticleSystem, flCurrentTime );

	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->UpdateParticles( pParticleSystem, flCurrentTime );
	}
}


//-----------------------------------------------------------------------------
// Draw particles
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::Draw( float flCurrentTime, const Vector &vecCenter )
{
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->Draw( flCurrentTime, vecCenter );
	}
}


//-----------------------------------------------------------------------------
// Compute particle bounds
//-----------------------------------------------------------------------------
void CDmeRandomEmitter::ComputeBounds( Vector *pVecMin, Vector *pVecMax )
{
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->ComputeBounds( pVecMin, pVecMax );
	}
}


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeSpriteEmitter, CDmeSpriteEmitter );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::OnConstruction()
{
	m_MaterialName.Init( this, "materialname" );
	m_Initializers.Init( this, "initializers" );
	m_Updaters.Init( this, "updaters" );
	m_vecTexCoordMin.Init();
	m_vecTexCoordMax.Init( 1.0f, 1.0f );
	m_vecTexFrameOffset.Init();
	m_pMaterial = NULL;
	m_flFrameRate = 0.0f;
	m_nFrameCount = m_nFrameCountX = m_nFrameCountY = 1;
	m_flLastSimTime = -FLT_MAX;
}

void CDmeSpriteEmitter::OnDestruction()
{
}



//-----------------------------------------------------------------------------
// Set up animated texture data
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::LoadAnimatedMaterialState( IMaterial *pMaterial, float flWidth, float flHeight )
{
	m_nFrameCount = 1;
	IMaterialVar *pFrameCount = pMaterial->FindVar( "$framecount", NULL, false );
	if ( pFrameCount )
	{
		m_nFrameCount = pFrameCount->GetIntValue();
		if ( m_nFrameCount <= 1 )
		{
			m_nFrameCount = 1;
		}
	}

	if ( m_nFrameCount == 1 )
		goto noAnimation;

	IMaterialVar *pFrameRate = pMaterial->FindVar( "$framerate", NULL );
	IMaterialVar *pFrameWidth = pMaterial->FindVar( "$framewidth", NULL );
	IMaterialVar *pFrameHeight = pMaterial->FindVar( "$frameheight", NULL );
	if ( !pFrameRate || !pFrameWidth || !pFrameHeight )
		goto noAnimation;

	m_flFrameRate = pFrameRate->GetFloatValue();
	int nFrameWidth = pFrameWidth->GetIntValue();
	int nFrameHeight = pFrameHeight->GetIntValue();
	m_nFrameCountX = flWidth / nFrameWidth;
	m_nFrameCountY = flHeight / nFrameHeight;
	if ( m_nFrameCountX * m_nFrameCountY < m_nFrameCount )
	{
		Error( "Bogus animated particle frame information in material \"%s\"\n"
			"The frames are too large and can't fit a total of %d frames in the texture\n",
			pMaterial->GetName(), m_nFrameCount );
		goto noAnimation;
	}

	return;

noAnimation:
	m_nFrameCount = 1;
	m_flFrameRate = 0.0f;
	m_nFrameCountX = m_nFrameCountY = 1;
	m_vecTexFrameOffset.Init( 0.0f, 0.0f );
}

	
//-----------------------------------------------------------------------------
// Set up material data
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::LoadMaterialState( IMaterial *pMaterial )
{
	if ( !pMaterial )
	{
		m_vecTexCoordMin.Init( 0.0f, 0.0f );
		m_vecTexCoordMax.Init( 1.0f, 1.0f );
		m_nFrameCount = 1;
		m_flFrameRate = 0.0f;
		m_nFrameCountX = m_nFrameCountY = 1;
		m_vecTexFrameOffset.Init( 0.0f, 0.0f );
		return;
	}

	float flTextureWidth, flTextureHeight;
	float flOffsetX, flOffsetY;

	IMaterial *pPageMaterial = pMaterial->GetMaterialPage();
	if ( pMaterial->InMaterialPage() && pPageMaterial )
	{
		float flOffset[2], flScale[2];
		pMaterial->GetMaterialOffset( flOffset );
		pMaterial->GetMaterialScale( flScale );
		
		flOffsetX = flOffset[0] * pPageMaterial->GetMappingWidth();
		flTextureWidth = flScale[0] * pPageMaterial->GetMappingWidth();
		
		flOffsetY = flOffset[1] * pPageMaterial->GetMappingHeight();
		flTextureHeight = flScale[1] * pPageMaterial->GetMappingHeight();
	}
	else
	{
		pPageMaterial = pMaterial; // For texcoord scaling.
		flTextureWidth = pMaterial->GetMappingWidth();
		flTextureHeight = pMaterial->GetMappingHeight();
		flOffsetX = flOffsetY = 0.0f;
	}

	LoadAnimatedMaterialState( pMaterial, flTextureWidth, flTextureHeight );

	float flFrameWidth = flTextureWidth / m_nFrameCountX;
	float flFrameHeight = flTextureHeight / m_nFrameCountY;

	m_vecTexCoordMin.x = ( flOffsetX + 0.5f ) / pPageMaterial->GetMappingWidth();
	m_vecTexCoordMin.y = ( flOffsetY + 0.5f ) / pPageMaterial->GetMappingHeight();
	m_vecTexCoordMax.x = ( flOffsetX + flFrameWidth - 0.5f) / pPageMaterial->GetMappingWidth();
	m_vecTexCoordMax.y = ( flOffsetY + flFrameHeight - 0.5f) / pPageMaterial->GetMappingHeight();
	m_vecTexFrameOffset.x = flFrameWidth / pPageMaterial->GetMappingWidth();
	m_vecTexFrameOffset.y = flFrameHeight / pPageMaterial->GetMappingHeight();
}


//-----------------------------------------------------------------------------
// Load from KeyValues
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::LoadFromKeyValues( KeyValues *pKeyValues )
{
	BaseClass::LoadFromKeyValues( pKeyValues );

	m_MaterialName = pKeyValues->GetString( "material", "debug/debugempty" );

	// Deal with initializers, updaters
	KeyValues *pInitializers = pKeyValues->FindKey( "initializers" );
	if ( pInitializers )
	{
		for ( KeyValues *pInitializer = pInitializers->GetFirstTrueSubKey();
				pInitializer; pInitializer = pInitializer->GetNextTrueSubKey() )
		{
			const char *pInitializerName = pInitializer->GetName();
			CDmeParticleInitializer *pInit = GetElement<CDmeParticleInitializer>( g_pDataModel->CreateElement( pInitializerName, pInitializerName, GetFileId() ) );
			if ( !pInit )
			{
				Warning( "Unknown initializer type %s\n", pInitializerName );
				continue;
			}

			pInit->LoadFromKeyValues( pInitializer );
			m_Initializers.AddToTail( pInit );
		}
	}

	KeyValues *pUpdaters = pKeyValues->FindKey( "updaters" );
	if ( pUpdaters )
	{
		for ( KeyValues *pUpdater = pUpdaters->GetFirstTrueSubKey();
				pUpdater; pUpdater = pUpdater->GetNextTrueSubKey() )
		{
			const char *pUpdaterName = pUpdater->GetName();
			CDmeParticleUpdater *pUp = GetElement<CDmeParticleUpdater>( g_pDataModel->CreateElement( pUpdaterName, pUpdaterName, GetFileId() ) );
			if ( !pUp )
			{
				Warning( "Unknown updater type %s\n", pUpdaterName );
				continue;
			}

			pUp->LoadFromKeyValues( pUpdater );
			m_Updaters.AddToTail( pUp );
		}
	}
}

		
//-----------------------------------------------------------------------------
// resolve
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::Resolve()
{
	BaseClass::Resolve();

	if ( m_MaterialName.IsDirty() )
	{
		m_pMaterial = materials->FindMaterial( m_MaterialName.Get(), NULL, false );
		LoadMaterialState( m_pMaterial );
	}

	// FIXME: This needs to trigger also if someone modifies the 
	// initializer to change the particle lifetime using the nerd view
	if ( m_Initializers.IsDirty() )
	{
		m_flMaxParticleLifeTime = FLT_MAX;

		// By default, all particles have infinite lifetime unless an initializer clamps it
		int nCount = m_Initializers.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_flMaxParticleLifeTime = min( m_flMaxParticleLifeTime, m_Initializers[i]->MaxParticleLifetime() );
		}
	}
}


//-----------------------------------------------------------------------------
// Compute particle bounds
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::ComputeBounds( Vector *pVecMin, Vector *pVecMax )
{
	Vector vecParticleMin, vecParticleMax;
	int nCount = m_Particles.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		float flSize = m_Particles[i].m_flSize;
		Vector vecSize( flSize, flSize, flSize );

		VectorAdd( m_Particles[i].m_vecPosition, vecSize, vecParticleMax );
		VectorSubtract( m_Particles[i].m_vecPosition, vecSize, vecParticleMin );
		VectorMin( vecParticleMin, *pVecMin, *pVecMin );
		VectorMax( vecParticleMax, *pVecMax, *pVecMax );
	}
}


//-----------------------------------------------------------------------------
// Emit a particle
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::EmitParticle( ParticleInitializeInfo_t &info, int nParticleIndex, float flStartTime )
{
	int i = m_Particles.AddToTail();
	Particle_t *pParticle = &m_Particles[i];
	pParticle->m_flStartTime = flStartTime;

	pParticle->m_vecPosition.Init();
	pParticle->m_vecVelocity.Init();
	pParticle->m_nFlags = 0;
	pParticle->m_nParticleIndex = nParticleIndex;

	pParticle->m_flSize = 10.0f;	// FIXME
	pParticle->m_flRoll = 0.0f;
	pParticle->m_Color.SetColor( 255, 255, 255, 255 );
	pParticle->m_flLifeTime = 10.0f;

	// Invoke initializers
	int nCount = m_Initializers.Count();
	for ( i = 0; i < nCount; ++i )
	{
		m_Initializers[i]->InitializeParticle( info, pParticle );
	}
}


//-----------------------------------------------------------------------------
// Remove all particles
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::RemoveAllParticles()
{
	m_Particles.RemoveAll();
}


//-----------------------------------------------------------------------------
// Update particles
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::UpdateParticles( CDmeParticleSystem *pParticleSystem, float flCurrentTime )
{
	// Update existing particles
	int nCount = m_Particles.Count();
	if ( nCount == 0 )
	{
		m_flLastSimTime = flCurrentTime;
		return;
	}

	Particle_t *pFirstParticle = &m_Particles[0];
	Particle_t *pLastParticle = &m_Particles[nCount-1];
	 
	// Deal with lifetime
	for ( Particle_t *pParticle = pFirstParticle; pParticle <= pLastParticle; ++pParticle )
	{
		if ( (pParticle->m_flStartTime > flCurrentTime) || (pParticle->m_flStartTime + pParticle->m_flLifeTime < flCurrentTime) )
		{
			pParticle->m_nFlags |= PARTICLE_DEAD;
		}
	}

	// Generic updaters
	ParticleUpdateInfo_t info;
	info.m_pParticleSystem = pParticleSystem;
	info.m_pEmitter = this;
	info.m_flLastTime = m_flLastSimTime;
	info.m_flCurrentTime = flCurrentTime;
	info.m_pFirstParticle = pFirstParticle;
	info.m_pLastParticle = pLastParticle;

	int nUpdaterCount = m_Updaters.Count();
	for ( int i = 0; i < nUpdaterCount; ++i )
	{
		m_Updaters[i]->UpdateParticles( info );
	}

	// Retirement
	int nCountRemoved = 0;
	for ( Particle_t *pParticle = pFirstParticle; pParticle <= pLastParticle; ++pParticle )
	{
		// Deal with lifetime
		if ( pParticle->m_nFlags & PARTICLE_DEAD )
		{
			memcpy( pParticle, pLastParticle, sizeof(Particle_t) );
			--pLastParticle; --pParticle;
			++nCountRemoved;
			continue;
		}
	}

	if ( nCountRemoved > 0 )
	{
		m_Particles.RemoveMultiple( nCount - nCountRemoved, nCountRemoved );
	}

	m_flLastSimTime = flCurrentTime;
}


//-----------------------------------------------------------------------------
// Simulate particles
//-----------------------------------------------------------------------------
void CDmeSpriteEmitter::Simulate( CDmeParticleSystem *pParticleSystem, float flCurrentTime )
{
	// Emit particles
	EmitParticles( pParticleSystem, flCurrentTime );

	// Update particles
	UpdateParticles( pParticleSystem, flCurrentTime );
}


//-----------------------------------------------------------------------------
// Transform position by matrix
//-----------------------------------------------------------------------------
inline void TransformParticle( const VMatrix &vMat, const Vector &vIn, Vector &vOut )
{
	//vOut = vMat.VMul4x3(vIn);
	vOut.x = vMat.m[0][0]*vIn.x + vMat.m[0][1]*vIn.y + vMat.m[0][2]*vIn.z + vMat.m[0][3];
	vOut.y = vMat.m[1][0]*vIn.x + vMat.m[1][1]*vIn.y + vMat.m[1][2]*vIn.z + vMat.m[1][3];
	vOut.z = vMat.m[2][0]*vIn.x + vMat.m[2][1]*vIn.y + vMat.m[2][2]*vIn.z + vMat.m[2][3];
}


//-----------------------------------------------------------------------------
// Draw particles
//-----------------------------------------------------------------------------
struct ParticleInfo_t
{
	int m_nIndex;
	float m_flDistSqr;
};

int ParticleSortFunc(const void *p1, const void *p2 )
{
	const ParticleInfo_t *pInfo1 = (const ParticleInfo_t *)p1;
	const ParticleInfo_t *pInfo2 = (const ParticleInfo_t *)p2;
	return  pInfo2->m_flDistSqr - pInfo1->m_flDistSqr;
}

void CDmeSpriteEmitter::Draw( float flCurrentTime, const Vector &vecCenter )
{
	int nCount = m_Particles.Count();

	CMatRenderContextPtr pRenderContext( materials );

	// Sort all particles
	VMatrix viewMatrix;
	pRenderContext->GetMatrix( MATERIAL_VIEW, &viewMatrix );

	// Compute camera position
	// FIXME: This should be in the material system!!!!
	VMatrix cameraToWorld;
	MatrixInverseTR( viewMatrix, cameraToWorld );
	Vector vecCameraPosition, vecCameraRight, vecCameraUp, vecNormal;
	MatrixGetColumn( cameraToWorld, 3, &vecCameraPosition );
	MatrixGetColumn( cameraToWorld, 2, &vecNormal );
	MatrixGetColumn( cameraToWorld, 1, &vecCameraUp );
	MatrixGetColumn( cameraToWorld, 0, &vecCameraRight );

	// FIXME: Speed this up!
	ParticleInfo_t *pInfo = (ParticleInfo_t*)_alloca( nCount * sizeof(ParticleInfo_t) );
	int nFinalCount = 0;
	for ( int i = 0; i < nCount; ++i )
	{
		if ( m_Particles[i].m_Color[3] != 0 )
		{
			pInfo[nFinalCount].m_nIndex = i;
			pInfo[nFinalCount].m_flDistSqr = vecCameraPosition.DistToSqr( m_Particles[i].m_vecPosition );
			++nFinalCount;
		}
	} 
	if ( nFinalCount == 0 )
		return;
	 
	qsort( pInfo, nFinalCount, sizeof(ParticleInfo_t), ParticleSortFunc );

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	SetUpLighting( vecCenter );

	pRenderContext->Bind( m_pMaterial );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, nFinalCount * 4, nFinalCount * 6 );

	int nIndex = 0;
	Vector vecViewPos;
	for ( int i = 0; i < nFinalCount; ++i )
	{
		Particle_t *pParticle = &m_Particles[pInfo[i].m_nIndex];
		 
		float ca, sa;
		SinCos( pParticle->m_flRoll, &sa, &ca );
		Vector vecRollRight, vecRollUp;
		vecRollRight = vecCameraRight * ca + vecCameraUp * sa;
		vecRollUp = vecCameraRight * -sa + vecCameraUp * ca;

		float pTangentS[4] = { vecRollRight.x, vecRollRight.y, vecRollRight.z, -1.0f };
		 
		vecRollRight *= pParticle->m_flSize;
		vecRollUp *= pParticle->m_flSize;

		float flFrame = 0;
		Vector2D vecFrame1Min, vecFrame1Max, vecFrame2Min, vecFrame2Max;
		vecFrame1Min = vecFrame2Min = m_vecTexCoordMin;
		vecFrame1Max = vecFrame2Max = m_vecTexCoordMax;
		if ( m_nFrameCount > 1 )
		{
			flFrame = ( flCurrentTime - pParticle->m_flStartTime ) * m_flFrameRate;
			int nFrame1 = (int)flFrame;
			flFrame -= nFrame1;
			int nFrame2 = nFrame1 + 1;
			nFrame1 = nFrame1 % m_nFrameCount;
			nFrame2 = nFrame2 % m_nFrameCount;
			int nY1 = nFrame1 / m_nFrameCountX;
			int nY2 = nFrame2 / m_nFrameCountX;
			int nX1 = nFrame1 - nY1 * m_nFrameCountX;
			int nX2 = nFrame2 - nY2 * m_nFrameCountX;
			Vector2D vec1Offset( nX1 * m_vecTexFrameOffset.x, nY1 * m_vecTexFrameOffset.y );  
			Vector2D vec2Offset( nX2 * m_vecTexFrameOffset.x, nY2 * m_vecTexFrameOffset.y );
			vecFrame1Min += vec1Offset;
			vecFrame1Max += vec1Offset;
			vecFrame2Min += vec2Offset;
			vecFrame2Max += vec2Offset;
		}

		Vector vecPosition;
		VectorSubtract( pParticle->m_vecPosition, vecRollUp, vecPosition );
		vecPosition -= vecRollRight;
		vecRollRight *= 2.0f;
		vecRollUp *= 2.0f;

		meshBuilder.Position3fv( vecPosition.Base() );
		meshBuilder.Normal3fv( vecNormal.Base() );
		meshBuilder.Color4ub( pParticle->m_Color[0], pParticle->m_Color[1], pParticle->m_Color[2], pParticle->m_Color[3] );
		meshBuilder.TexCoord2f( 0, vecFrame1Min.x, vecFrame1Max.y );
		meshBuilder.TexCoord3f( 1, vecFrame2Min.x, vecFrame2Max.y, flFrame );
		meshBuilder.UserData( pTangentS );
 		meshBuilder.AdvanceVertexF<VTX_HAVEALL, 2>();

		vecPosition += vecRollUp;
		meshBuilder.Position3fv( vecPosition.Base() );
		meshBuilder.Normal3fv( vecNormal.Base() );
		meshBuilder.Color4ub( pParticle->m_Color[0], pParticle->m_Color[1], pParticle->m_Color[2], pParticle->m_Color[3] );
		meshBuilder.TexCoord2f( 0, vecFrame1Min.x, vecFrame1Min.y );
		meshBuilder.TexCoord3f( 1, vecFrame2Min.x, vecFrame2Min.y, flFrame );
 		meshBuilder.UserData( pTangentS );
		meshBuilder.AdvanceVertexF<VTX_HAVEALL, 2>();

		vecPosition += vecRollRight;
		meshBuilder.Position3fv( vecPosition.Base() );
		meshBuilder.Normal3fv( vecNormal.Base() );
		meshBuilder.Color4ub( pParticle->m_Color[0], pParticle->m_Color[1], pParticle->m_Color[2], pParticle->m_Color[3] );
		meshBuilder.TexCoord2f( 0, vecFrame1Max.x, vecFrame1Min.y );
		meshBuilder.TexCoord3f( 1, vecFrame2Max.x, vecFrame2Min.y, flFrame );
 		meshBuilder.UserData( pTangentS );
		meshBuilder.AdvanceVertexF<VTX_HAVEALL, 2>();

		vecPosition -= vecRollUp;
		meshBuilder.Position3fv( vecPosition.Base() );
		meshBuilder.Normal3fv( vecNormal.Base() );
		meshBuilder.Color4ub( pParticle->m_Color[0], pParticle->m_Color[1], pParticle->m_Color[2], pParticle->m_Color[3] );
		meshBuilder.TexCoord2f( 0, vecFrame1Max.x, vecFrame1Max.y );
		meshBuilder.TexCoord3f( 1, vecFrame2Max.x, vecFrame2Max.y, flFrame );
		meshBuilder.UserData( pTangentS );
 		meshBuilder.AdvanceVertexF<VTX_HAVEALL, 2>();
		   
		meshBuilder.FastIndex( nIndex );
		meshBuilder.FastIndex( nIndex + 1 );
		meshBuilder.FastIndex( nIndex + 2 );

		meshBuilder.FastIndex( nIndex );
		meshBuilder.FastIndex( nIndex + 2 );
		meshBuilder.FastIndex( nIndex + 3 );
		nIndex += 4;
	}

	meshBuilder.End();
	pMesh->Draw();

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();
}

	
//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeParticleSystem, CDmeParticleSystem );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeParticleSystem::OnConstruction()
{
	m_Emitters.Init( this, "emitters" );
	m_vecMinBounds.Init( this, "minBounds" );
	m_vecMaxBounds.Init( this, "maxBounds" );
	m_bAutoComputeBounds.InitAndSet( this, "autoComputeBounds", true );
	m_flSimulationTime.Init( this, "simulationTime" );

	m_flSimulationTime.GetAttribute()->AddFlag( FATTRIB_HAS_CALLBACK );
	m_Visible.GetAttribute()->AddFlag( FATTRIB_HAS_CALLBACK );

	m_bIsDirty = true;
	m_vecMinRenderBounds = vec3_origin;
	m_vecMaxRenderBounds = vec3_origin;
}

void CDmeParticleSystem::OnDestruction()
{
}


//-----------------------------------------------------------------------------
// Inherited from CDmElement
//-----------------------------------------------------------------------------
void CDmeParticleSystem::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	// Deals with user-made changes to the attributes
	if ( pAttribute == m_vecMinBounds.GetAttribute() )
	{
		m_vecMinRenderBounds = m_vecMinBounds;
		return;
	}

	if ( pAttribute == m_vecMaxBounds.GetAttribute() )
	{
		m_vecMaxRenderBounds = m_vecMaxBounds;
		return;
	}


	if ( pAttribute == m_flSimulationTime.GetAttribute() )
	{
		m_bIsDirty = true;
		return;
	}
}


//-----------------------------------------------------------------------------
// Emitter iteration
//-----------------------------------------------------------------------------
int CDmeParticleSystem::EmitterCount() const
{
	return m_Emitters.Count();
}

CDmeEmitter *CDmeParticleSystem::GetEmitter( int i )
{
	return m_Emitters[i];
}


//-----------------------------------------------------------------------------
// Add emitter
//-----------------------------------------------------------------------------
void CDmeParticleSystem::AddEmitter( CDmeEmitter *pEmitter )
{
	m_Emitters.AddToTail( pEmitter );
	m_bIsDirty = true;
}


//-----------------------------------------------------------------------------
// Convert from key values 
//-----------------------------------------------------------------------------
void CDmeParticleSystem::LoadFromKeyValues( KeyValues *pKeyValues )
{
	m_bIsDirty = true;

	KeyValues *pEmitterKeys;
	for ( pEmitterKeys = pKeyValues->GetFirstTrueSubKey(); pEmitterKeys; pEmitterKeys = pEmitterKeys->GetNextTrueSubKey() )
	{
		// Create an emitter
		CDmeEmitter *pEmitter = GetElement<CDmeEmitter>( g_pDataModel->CreateElement( pEmitterKeys->GetName(), "emitter", GetFileId() ) );
		if ( !pEmitter )
		{
			Warning( "CDmeParticleSystem::LoadFromKeyValues: Unknown emitter type %s\n", pEmitterKeys->GetName() );
			continue;
		}
		pEmitter->LoadFromKeyValues( pEmitterKeys );
		m_Emitters.AddToTail( pEmitter );
	}
}


//-----------------------------------------------------------------------------
// Returns the max particle lifetime
//-----------------------------------------------------------------------------
float CDmeParticleSystem::MaxParticleLifetime() const
{
	float flLifetime = 0.0f;
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		flLifetime = max( flLifetime, m_Emitters[i]->MaxParticleLifetime() );
	}
	return flLifetime;
}

//-----------------------------------------------------------------------------
// Compute particle bounds
//-----------------------------------------------------------------------------
void CDmeParticleSystem::ComputeBounds( )
{
	Vector vecMins( FLT_MAX, FLT_MAX, FLT_MAX );
	Vector vecMaxs( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	Vector vecNoParticleMin = vecMins;

	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->ComputeBounds( &vecMins, &vecMaxs );
	}

	if ( vecMins == vecNoParticleMin )
	{
		vecMins.Init();
		vecMaxs.Init();
	}

	if ( ( vecMins != m_vecMinRenderBounds ) || ( vecMaxs != m_vecMaxRenderBounds ) ) 
	{
		m_vecMinRenderBounds = vecMins;
		m_vecMaxRenderBounds = vecMaxs;
		clienttools->MarkClientRenderableDirty( this );
	}
}


//-----------------------------------------------------------------------------
// Update bounds attributes
//-----------------------------------------------------------------------------
void CDmeParticleSystem::ApplyEditModeChanges()
{
	m_vecMinBounds = m_vecMinRenderBounds;
	m_vecMaxBounds = m_vecMaxRenderBounds;
}

	
//-----------------------------------------------------------------------------
// Simulate particles
//-----------------------------------------------------------------------------
void CDmeParticleSystem::Simulate( )
{
	if ( !IsDrawingInEngine() || !m_bIsDirty )
		return;

	m_bIsDirty = false;

	// Simulate all emitters
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->Simulate( this, m_flSimulationTime );
	}

	if ( m_bAutoComputeBounds )
	{
		ComputeBounds();
	}
}


//-----------------------------------------------------------------------------
// Sort origin
//-----------------------------------------------------------------------------
const Vector &CDmeParticleSystem::GetRenderOrigin( void )
{
	static Vector vecCenter;
	Vector vecMins, vecMaxs;
	VectorAdd( m_vecMinRenderBounds, m_vecMaxRenderBounds, vecCenter );
	vecCenter *= 0.5f;
	return vecCenter;
}

const QAngle &CDmeParticleSystem::GetRenderAngles( void )
{
	return vec3_angle;
}

void CDmeParticleSystem::GetRenderBounds( Vector& mins, Vector& maxs )
{
	Vector vecOrigin = GetRenderOrigin();
	VectorSubtract( m_vecMinRenderBounds, vecOrigin, mins );
	VectorSubtract( m_vecMaxRenderBounds, vecOrigin, maxs );
}

	
//-----------------------------------------------------------------------------
// Returns world-space bounds
//-----------------------------------------------------------------------------
void CDmeParticleSystem::GetWorldSpaceBounds( Vector &mins, Vector &maxs )
{
	mins = m_vecMinRenderBounds;
	maxs = m_vecMaxRenderBounds;
}

	
//-----------------------------------------------------------------------------
// Draw particles
//-----------------------------------------------------------------------------
int CDmeParticleSystem::DrawModel( int flags, const RenderableInstance_t &instance )
{
	Vector vecOrigin = GetRenderOrigin();

	// Render all emitters
	int nCount = m_Emitters.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Emitters[i]->Draw( m_flSimulationTime, vecOrigin );
	}
	return 1;
}
