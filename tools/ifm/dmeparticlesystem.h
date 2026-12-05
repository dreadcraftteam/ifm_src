//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a particle system
//
//=============================================================================

#ifndef DMEPARTICLESYSTEM_H
#define DMEPARTICLESYSTEM_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmedag.h"
#include "toolutils/dmerenderable.h"
#include "toolframework/itoolentity.h"

class CDmeParticleSystem;
class CDmeEmitter;

//-----------------------------------------------------------------------------
// A class representing a single particle
//-----------------------------------------------------------------------------
enum ParticleFlags_t
{
	PARTICLE_DEAD = 0x1,
};

struct Particle_t
{
	int m_nParticleIndex;
	int m_nFlags;
	Vector m_vecPosition;
	Vector m_vecInitialPosition;
	Vector m_vecVelocity;
	float m_flStartTime;
	float m_flLifeTime;
	float m_flSize;
	float m_flRoll;
	float m_flRollSpeed;
	float m_flInitialRollSpeed;
	Color m_Color;
	Color m_InitialColor;
	Color m_FinalColor;
	float m_flInitialSize;
	float m_flFinalSize;
	float m_velDecayTo;
	float m_velDecayTime;
	unsigned char m_nInitialAlpha;
	unsigned char m_nFinalAlpha;
};


//-----------------------------------------------------------------------------
// Info for initialization, updating
//-----------------------------------------------------------------------------
struct ParticleInitializeInfo_t
{
	CDmeParticleSystem *m_pParticleSystem;
	CDmeEmitter *m_pEmitter;
	float m_flCurrentTime;
};

struct ParticleUpdateInfo_t
{
	CDmeParticleSystem *m_pParticleSystem;
	CDmeEmitter *m_pEmitter;
	float m_flLastTime;
	float m_flCurrentTime;
	Particle_t *m_pFirstParticle;
	Particle_t *m_pLastParticle;
};


//-----------------------------------------------------------------------------
// A base class representing a particle initializer
//-----------------------------------------------------------------------------
abstract_class CDmeParticleInitializer : public CDmElement
{
	DEFINE_ELEMENT( CDmeParticleInitializer, CDmElement );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues ) {}
	virtual float MaxParticleLifetime() { return FLT_MAX; }
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle ) {}
};


//-----------------------------------------------------------------------------
// A base class representing a particle updater
//-----------------------------------------------------------------------------
abstract_class CDmeParticleUpdater : public CDmElement
{
	DEFINE_ELEMENT( CDmeParticleUpdater, CDmElement );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues ) {}

	virtual void UpdateParticles( ParticleUpdateInfo_t &info ) {}
};


//-----------------------------------------------------------------------------
// Emit at an attachment point on an entity
//-----------------------------------------------------------------------------
class CDmePositionEntityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmePositionEntityInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaElement< CDmeDag > m_hGameModel;

	// FIXME: This should be an attachment name
	CDmaVar< int > m_nAttachmentIndex;
	CDmaVar< float > m_flRandomDist;
};


//-----------------------------------------------------------------------------
// Emit in a line from an attachment point on an entity
//-----------------------------------------------------------------------------
class CDmeLinearAttachedPositionInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeLinearAttachedPositionInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaElement< CDmeDag > m_hGameModel;

	// FIXME: This should be an attachment name
	CDmaVar< int > m_nAttachmentIndex;
	CDmaVar< Vector > m_linearOffset;
};


//-----------------------------------------------------------------------------
// Position between two attachment points
//-----------------------------------------------------------------------------
class CDmeRandomAttachmentPositionEntityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomAttachmentPositionEntityInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaElement< CDmeDag > m_hGameModel;

	// FIXME: This should be an attachment name
	CDmaVar< int > m_nAttachmentIndex0;
	CDmaVar< int > m_nAttachmentIndex1;
};


//-----------------------------------------------------------------------------
// Emit at grid points inside a rectangular volume
//-----------------------------------------------------------------------------
class CDmeVoxelPositionInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeVoxelPositionInitializer, CDmeParticleInitializer );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaVar< Vector > m_vecCenter;
	CDmaVar< int > m_nParticlesPerDimension;
	CDmaVar< float > m_flParticleSpacing;
};


//-----------------------------------------------------------------------------
// Emit at a moving point
//-----------------------------------------------------------------------------
class CDmePositionMovingInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmePositionMovingInitializer, CDmeParticleInitializer );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaVar< Vector > m_vecStart;
	CDmaVar< Vector > m_vecVelocity;
	CDmaVar< float > m_flRandomDist;
};


//-----------------------------------------------------------------------------
// Emit between an initial point and an entity.
//-----------------------------------------------------------------------------
class CDmePositionPointToEntityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmePositionPointToEntityInitializer, CDmeParticleInitializer );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaVar< Vector > m_vecStart;
	CDmaElement< CDmeDag > m_hGameModel;

	// FIXME: This should be an attachment name
	CDmaVar< int > m_nAttachmentIndex;
	CDmaVar< float > m_flRandomDist;
};


//-----------------------------------------------------------------------------
// Emit on an ellipse
//-----------------------------------------------------------------------------
class CDmeEllipseInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeEllipseInitializer, CDmeParticleInitializer );

public:
	// Load from KeyValues
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

private:
	CDmaVar< Vector > m_vecCenter;
	CDmaVar< QAngle > m_angles;
	CDmaVar< float > m_flWidth;
	CDmaVar< float > m_flHeight;
	CDmaVar< float > m_flSpacing;
};


//-----------------------------------------------------------------------------
// Initializer that kills particles that start in solid
//-----------------------------------------------------------------------------
class CDmeSolidKillInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeSolidKillInitializer, CDmeParticleInitializer );

public:
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );
};


//-----------------------------------------------------------------------------
// Random particle lifetime 
//-----------------------------------------------------------------------------
class CDmeRandomLifetimeInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomLifetimeInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual float MaxParticleLifetime() { return m_flMaxLifeTime; }
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinLifeTime;
	CDmaVar< float > m_flMaxLifeTime;
};


//-----------------------------------------------------------------------------
// velocity as sum of entity attachment and random delta
//-----------------------------------------------------------------------------
class CDmeAttachmentVelocityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeAttachmentVelocityInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaElement< CDmeDag > m_hGameModel;

	// FIXME: This should be an attachment name
	CDmaVar< int > m_nAttachmentIndex;

	CDmaVar< Vector > m_vecFixedVelocity;
	CDmaVar< float > m_flMinAttachmentSpeed;
	CDmaVar< float > m_flMaxAttachmentSpeed;
	CDmaVar< float > m_flMinRandomSpeed;
	CDmaVar< float > m_flMaxRandomSpeed;
};



//-----------------------------------------------------------------------------
// constant velocity
//-----------------------------------------------------------------------------
class CDmeConstantVelocityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeConstantVelocityInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< Vector > m_vecVelocity;
};


//-----------------------------------------------------------------------------
// decay velocity
//-----------------------------------------------------------------------------
class CDmeDecayVelocityInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeDecayVelocityInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< Vector > m_vecVelocity;
	CDmaVar< float > m_velDecayTo;
	CDmaVar< float > m_velDecayTime;
};

//-----------------------------------------------------------------------------
// Random roll 
//-----------------------------------------------------------------------------
class CDmeRandomRollInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomRollInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinRoll;
	CDmaVar< float > m_flMaxRoll;
};

class CDmeRandomRollSpeedInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomRollSpeedInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinRollSpeed;
	CDmaVar< float > m_flMaxRollSpeed;
};

class CDmeSplitRandomRollSpeedInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeSplitRandomRollSpeedInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinRollSpeed;
	CDmaVar< float > m_flMaxRollSpeed;
};


//-----------------------------------------------------------------------------
// Random color 
//-----------------------------------------------------------------------------
class CDmeRandomInterpolatedColorInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomInterpolatedColorInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaColor m_Color1;
	CDmaColor m_Color2;
};

class CDmeRandomValueColorInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomValueColorInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaColor m_InitialColor;
	CDmaVar< float > m_flMinInitialValueDelta;
	CDmaVar< float > m_flMaxInitialValueDelta;
	CDmaColor m_FinalColor;
	CDmaVar< float > m_flMinFinalValueDelta;
	CDmaVar< float > m_flMaxFinalValueDelta;
};

class CDmeRandomAlphaInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomAlphaInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< int > m_nMinStartAlpha;
	CDmaVar< int > m_nMaxStartAlpha;
	CDmaVar< int > m_nMinEndAlpha;
	CDmaVar< int > m_nMaxEndAlpha;
};


//-----------------------------------------------------------------------------
// Random size
//-----------------------------------------------------------------------------
class CDmeRandomSizeInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeRandomSizeInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinStartSize;
	CDmaVar< float > m_flMaxStartSize;
	CDmaVar< float > m_flMinEndSize;
	CDmaVar< float > m_flMaxEndSize;
};

class CDmeMuzzleFlashSizeInitializer : public CDmeParticleInitializer
{
	DEFINE_ELEMENT( CDmeMuzzleFlashSizeInitializer, CDmeParticleInitializer );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void InitializeParticle( ParticleInitializeInfo_t &info, Particle_t *pParticle );

	CDmaVar< float > m_flMinRandomFactor;
	CDmaVar< float > m_flMaxRandomFactor;
	CDmaVar< float > m_flIndexedBase;
	CDmaVar< float > m_flIndexedDelta;
};


//-----------------------------------------------------------------------------
// Update position based on velocity 
//-----------------------------------------------------------------------------
class CDmePositionVelocityUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmePositionVelocityUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};


//-----------------------------------------------------------------------------
// Update position based on an exponentially decaying velocity 
//-----------------------------------------------------------------------------
class CDmePositionVelocityDecayUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmePositionVelocityDecayUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};

//-----------------------------------------------------------------------------
// Update roll
//-----------------------------------------------------------------------------
class CDmeRollUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeRollUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};


//-----------------------------------------------------------------------------
// Update roll speed
//-----------------------------------------------------------------------------
class CDmeRollSpeedAttenuateUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeRollSpeedAttenuateUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

	CDmaVar< float > m_flAttenuation;
	CDmaVar< float > m_flAttenuationTime;
	CDmaVar< float > m_flMinRollSpeed;
};



//-----------------------------------------------------------------------------
// Update color
//-----------------------------------------------------------------------------
class CDmeColorUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeColorUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};


class CDmeColorDynamicLightUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeColorDynamicLightUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

private:
	struct ActiveLight_t
	{
		Vector m_vOrigin;
		Vector m_vColor;
		float m_flRadius;
	};
};


//-----------------------------------------------------------------------------
// Update alpha
//-----------------------------------------------------------------------------
class CDmeAlphaLinearUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeAlphaLinearUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

private:
	CDmaVar< float > m_flFadeDuration;
};

class CDmeAlphaCosineUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeAlphaCosineUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

private:
	CDmaVar< float > m_flFadeDuration;
};

class CDmeAlphaSineUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeAlphaSineUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

private:
	CDmaVar< float > m_flFadeDuration;
};

class CDmeAlphaSineRampUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeAlphaSineRampUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};

//-----------------------------------------------------------------------------
// Update size
//-----------------------------------------------------------------------------
class CDmeSizeUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeSizeUpdater, CDmeParticleUpdater );

public:
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );
};


//-----------------------------------------------------------------------------
// Specific update for smoke grenades
//-----------------------------------------------------------------------------
class CDmeSmokeGrenadeUpdater : public CDmeParticleUpdater
{
	DEFINE_ELEMENT( CDmeSmokeGrenadeUpdater, CDmeParticleUpdater );

public:
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );
	virtual void UpdateParticles( ParticleUpdateInfo_t &info );

private:
	CDmaVar< Vector > m_vecCenter;
	CDmaVar< int > m_nParticlesPerDimension;
	CDmaVar< float > m_flParticleSpacing;
	CDmaVar< float > m_flRadiusExpandTime;
	CDmaVar< float > m_flCutoffFraction;
};


//-----------------------------------------------------------------------------
// A class representing an emitter
//-----------------------------------------------------------------------------
class CDmeEmitter : public CDmElement
{
	DEFINE_ELEMENT( CDmeEmitter, CDmElement );

public:
	// Simulate particles
	virtual void Simulate( CDmeParticleSystem *pParticleSystem, float flCurrentTime ) {}

	// Draw particles
	virtual void Draw( float flCurrentTime, const Vector &vecCenter ) {}

	// Convert from key values
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );

	// Compute particle bounds
	virtual void ComputeBounds( Vector *pVecMin, Vector *pVecMax ) {}

	// resolve
	virtual void Resolve();

	// Returns the emission start time
	float EmissionStartTime() const;

	// Returns the max particle lifetime
	float MaxParticleLifetime() const;

protected:
	// Emit all particles needed up to the current time
	void EmitParticles( CDmeParticleSystem* pParticleSystem, float flCurrentTime );

	// Updates internal emitter state given a particular time
	void UpdateEmitterStateAtTime( float flCurrentTime );

	// Emit a particle
	virtual void EmitParticle( ParticleInitializeInfo_t &info, int nParticleIndex, float flStartTime ) {}
	virtual void RemoveAllParticles() {}

	// Update particles
	virtual void UpdateParticles( CDmeParticleSystem *pParticleSystem, float flCurrentTime ) {}

	// Set up lighting conditions
	void SetUpLighting( const Vector &vecCenter );

	CDmaVar< float > m_flEmissionStartTime;
	CDmaVar< float > m_flEmissionDuration;
	CDmaVar< int > m_nEmissionCount;

	int m_nCountEmitted;
	float m_flEmissionDt;
	float m_flLastEmissionTime;
	float m_flNextEmissionTime;
	float m_flMaxParticleLifeTime;

	friend class CDmeRandomEmitter;
};

	
//-----------------------------------------------------------------------------
// Returns the emission start time
//-----------------------------------------------------------------------------
inline float CDmeEmitter::EmissionStartTime() const
{
	return m_flEmissionStartTime;
}

//-----------------------------------------------------------------------------
// Returns the max particle lifetime
//-----------------------------------------------------------------------------
inline float CDmeEmitter::MaxParticleLifetime() const
{
	return m_flMaxParticleLifeTime;
}

	
//-----------------------------------------------------------------------------
// An emitter that emits sprites
//-----------------------------------------------------------------------------
class CDmeSpriteEmitter : public CDmeEmitter
{
	DEFINE_ELEMENT( CDmeSpriteEmitter, CDmeEmitter );

public:
	// resolve
	virtual void Resolve();

	// Convert from key values
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );

	// Simulate particles
	virtual void Simulate( CDmeParticleSystem *pParticleSystem, float flCurrentTime );

	// Draw particles
	virtual void Draw( float flCurrentTime, const Vector &vecCenter );

	// Compute particle bounds
	virtual void ComputeBounds( Vector *pVecMin, Vector *pVecMax );

private:
	// Emit a particle
	virtual void EmitParticle( ParticleInitializeInfo_t &info, int nParticleIndex, float flStartTime );
	virtual void RemoveAllParticles();

	// Update particles
	virtual void UpdateParticles( CDmeParticleSystem *pParticleSystem, float flCurrentTime );

	// Set up material data
	void LoadMaterialState( IMaterial *pMaterial );

	// Set up animated texture data
	void LoadAnimatedMaterialState( IMaterial *pMaterial, float flWidth, float flHeight );

	CDmaString m_MaterialName;
	CDmaElementArray< CDmeParticleInitializer > m_Initializers;
	CDmaElementArray< CDmeParticleUpdater > m_Updaters;

	CUtlVector< Particle_t > m_Particles;
	IMaterial *m_pMaterial;
	Vector2D m_vecTexCoordMin;
	Vector2D m_vecTexCoordMax;

	// State related to animated textures
	float m_flFrameRate;
	int m_nFrameCount;
	int m_nFrameCountX;
	int m_nFrameCountY;
	Vector2D m_vecTexFrameOffset;

	float m_flLastSimTime;
};


//-----------------------------------------------------------------------------
// An emitter that randomly selects other emitters
//-----------------------------------------------------------------------------
class CDmeRandomEmitter : public CDmeEmitter
{
	DEFINE_ELEMENT( CDmeRandomEmitter, CDmeEmitter );

public:
	// Simulate particles
	virtual void Simulate( CDmeParticleSystem *pParticleSystem, float flCurrentTime );

	// Draw particles
	virtual void Draw( float flCurrentTime, const Vector &vecCenter );

	// Convert from key values
	virtual void LoadFromKeyValues( KeyValues *pKeyValues );

	// Compute particle bounds
	virtual void ComputeBounds( Vector *pVecMin, Vector *pVecMax );

	// resolve
	virtual void Resolve();

private:
	// Emit a particle
	virtual void EmitParticle( ParticleInitializeInfo_t &info, int nParticleIndex, float flStartTime );
	virtual void RemoveAllParticles();

	CDmaElementArray< CDmeEmitter > m_Emitters;
	CDmaArray< float > m_Amounts;

	float m_flTotalAmount;
};


//-----------------------------------------------------------------------------
// A class representing a game temp ent
//-----------------------------------------------------------------------------
class CDmeParticleSystem : public CDmeRenderable< CDmeDag >
{
	DEFINE_ELEMENT( CDmeParticleSystem, CDmeRenderable< CDmeDag > );

public:
	// Methods of IClientRenderable
	virtual const Vector &GetRenderOrigin( void );
	virtual const QAngle &GetRenderAngles( void );
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual void GetRenderBounds( Vector& mins, Vector& maxs );
	virtual bool IsTransparent( void )	{ return true; } 
	virtual bool ShouldRenderInFastReflections() { return true; }

	// Inherited from CDmElement
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );

	// Convert from key values
	void LoadFromKeyValues( KeyValues *pKeyValues );

	// Simulate particles
	void Simulate( );

	// Add emitter
	void AddEmitter( CDmeEmitter *pEmitter );

	// Emitter iteration
	int EmitterCount() const;
	CDmeEmitter *GetEmitter( int i );

	// Returns the max particle lifetime
	float MaxParticleLifetime() const;

	// Returns world-space bounds
	void GetWorldSpaceBounds( Vector &mins, Vector &maxs );

	// Update bounds attributes
	void ApplyEditModeChanges();

protected:
	// Compute particle bounds
	void ComputeBounds( );

	CDmaElementArray< CDmeEmitter > m_Emitters;
	CDmaVar< Vector > m_vecMinBounds;
	CDmaVar< Vector > m_vecMaxBounds;
	CDmaVar< bool > m_bAutoComputeBounds;
	CDmaVar< float > m_flSimulationTime;

	bool m_bIsDirty;

	// We have to store the render bounds twice because there's no way
	// of updating the attributes in the right phase.. attributes must
	// be updated during Edit, but autocompute wants to do it during resolve.
	Vector m_vecMinRenderBounds;
	Vector m_vecMaxRenderBounds;
};


#endif // DMEPARTICLESYSTEM_H
