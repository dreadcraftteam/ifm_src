//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a game particle system
//
//=============================================================================

#ifndef DMEGAMEPARTICLESYSTEM_H
#define DMEGAMEPARTICLESYSTEM_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmedag.h"
#include "particles/particles.h"
#include "toolutils/dmerenderable.h"
#include "datamodel/dmehandle.h"
#include "movieobjects/dmelog.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CParticleCollection;
class CDmeParticleSystemDefinition;
class CDmeGameModel;


//-----------------------------------------------------------------------------
// A class representing a game temp ent
//-----------------------------------------------------------------------------
class CDmeGameParticleSystem : public CDmeRenderable< CDmeDag >
{
	DEFINE_ELEMENT( CDmeGameParticleSystem, CDmeRenderable< CDmeDag > );

public:
	// Methods of IClientRenderable
	virtual const Vector &GetRenderOrigin();
	virtual const QAngle &GetRenderAngles() { return vec3_angle; }
	virtual int DrawModel( int flags, const RenderableInstance_t &instance );
	virtual void GetRenderBounds( Vector& mins, Vector& maxs );
	virtual RenderableTranslucencyType_t ComputeTranslucencyType();
	virtual bool ShouldRenderInFastReflections() { return true; }

	// Maximum back-simulation time
	static void StartSimulation( int nParticleSystemCount, bool bIsScrubbing, bool s_bIsManipulating );
	static void EndSimulation();

protected:
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );

public:
	// Called whem attributes change
	virtual void Resolve();

	// Sets the particle system type
	void SetParticleSystemType( const char *pName );

	// Simulate particles
	void Simulate();

	// Set start, end time
	DmeTime_t GetStartTime() const;
	DmeTime_t GetEmissionStopTime() const;
	DmeTime_t GetEndTime() const;

	void SetStartTime( DmeTime_t startTime );
	void SetEmissionStopTime( DmeTime_t stopTime );
	void SetEndTime( DmeTime_t endTime );

	// Gets the transform associated with a particular control point
	CDmeTransform *FindOrAddControlPoint( int nControlPoint );

	void SetControlPointObject( int nControlPoint, CDmeGameModel *pGameModel );

	// Get a list of the operators which the system depends on, incuding all dependencies of all control points
	void FindAllRelevantOperatorsForSystem( CUtlVector< CDmeOperator * > &operatorList );

	// Mark the system as having been manipulated
	void SetManipulated();

	// Creates a new instance of the particle system
	bool CreateInstance();

	// Marks the particle system invalid (we are no longer simulating it)
	void MarkInvalid();

private:

	struct ControlPointState_t
	{
		matrix3x4_t m_ParentToWorld;
		CDmeVector3Log *m_pPositionLog;
		CDmeQuaternionLog *m_pOrientationLog;
	};

	bool HasInstance() const;

	void CreateParticleCollection();
	void CleanupParticleCollection();

	// Sets control point positions + orientations
	void SetControlPoints( );

	// Simulate particles one tick
	bool SimulateStep( const ControlPointState_t *pControlPointStates,  DmeTime_t step );

	// Computes information about the control points
	void ComputeControlPointState( ControlPointState_t *pControlPointStates );

	// Updates the control point state for the current time
	void UpdateControlPoints( const ControlPointState_t *pControlPointStates, float flTime );

	// Ensures # of control points
	void EnsureControlPointCount( int nCount, bool bObjectControlPoint = false );

	// Compute dag to world transform
	void ComputeDagToWorld( matrix3x4_t &mat );

	// NOTE: Both can't be set simultaneously  m_ParticleSystemType + m_hParticleSystemDefinition
	CDmaString m_ParticleSystemType;
	CDmaElement< CDmeParticleSystemDefinition > m_hParticleSystemDefinition;

	CDmaElementArray< CDmeTransform > m_ControlPoints;
	CDmaElementArray< CDmeGameModel > m_ControlModels;
	CDmaTime m_simulationTime;
	CDmaTime m_startTime;
	CDmaTime m_emissionStopTime;
	CDmaTime m_endTime;
	CDmaVar< int > m_nRandomSeed;

	CParticleCollection *m_pParticleCollection;
	DmeTime_t m_lastSimulationTime;
	bool m_bIsDirty;
	bool m_bIsFullRecomputationRequired;
	bool m_bControlPointChanged;
	bool m_bHasBeenManipulated;

	static DmeTime_t s_maxBackSimulationTime;
	static DmeTime_t s_simulationTimeStep;
	static float s_flSimulationTimeUsed;
	static bool s_bSimulationTimeStepChanged;
	static bool s_bInSimulation;
	static bool s_bIsScrubbing;
	static bool s_bIsManipulating;
};


#endif // DMEGAMEPARTICLESYSTEM_H
