//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a game temp ent
//
//=============================================================================
#include "cbase.h"
#include "dmegameparticlesystem.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier1/keyvalues.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/itoolentity.h"
#include "moviedoc.h"
#include "movieobjects/dmedag.h"
#include "movieobjects/dmeparticlesystemdefinition.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmegamemodel.h"

#include "debugoverlay_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
DmeTime_t CDmeGameParticleSystem::s_maxBackSimulationTime = DmeTime_t( 3.0f );
DmeTime_t CDmeGameParticleSystem::s_simulationTimeStep    = DmeTime_t( 0.015f );
float CDmeGameParticleSystem::s_flSimulationTimeUsed = 0.0f;
bool CDmeGameParticleSystem::s_bSimulationTimeStepChanged = false;
bool CDmeGameParticleSystem::s_bInSimulation = false;
bool CDmeGameParticleSystem::s_bIsScrubbing  = false;
bool CDmeGameParticleSystem::s_bIsManipulating = false;

// from DmePuppet.cpp - this should be moved to a common sfm_utils.cpp or something
void DrawWireframeBox( const Vector &mins, const Vector &maxs );

//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeGameParticleSystem, CDmeGameParticleSystem );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::OnConstruction()
{
	m_bIsDirty = false;
	m_bIsFullRecomputationRequired = false;
	m_bControlPointChanged = false;
	m_bHasBeenManipulated = false;
	m_pParticleCollection = NULL;
	m_lastSimulationTime = DMETIME_ZERO;

	m_simulationTime.Init( this, "simulationTime" );
	m_ParticleSystemType.Init( this, "particleSystemType" );
	m_hParticleSystemDefinition.Init( this, "particleSystemDefinition" );
	m_startTime.Init( this, "startTime" );
	m_emissionStopTime.InitAndSet( this, "emissionStopTime", DMETIME_MAXTIME );
	m_endTime.Init( this, "endTime" );
	m_nRandomSeed.InitAndSet( this, "randomSeed", (int)this );
	m_ControlPoints.Init( this, "controlPoints" );
	m_ControlModels.Init( this, "controlModels" );
}

void CDmeGameParticleSystem::OnDestruction()
{
	CleanupParticleCollection();
}


//-----------------------------------------------------------------------------
// Create, cleanup particle collection
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::CreateParticleCollection()
{
	VPROF_BUDGET( "CDmeGameParticleSystem::CreateParticleCollection", VPROF_BUDGETGROUP_TOOLS );

	Assert( !m_pParticleCollection );
	if ( !HasInstance() )
	{
		m_pParticleCollection = g_pParticleSystemMgr->CreateParticleCollection( m_ParticleSystemType, 0.0f, m_nRandomSeed );
	}
	else
	{
		m_pParticleCollection = g_pParticleSystemMgr->CreateParticleCollection( m_hParticleSystemDefinition->GetId(), 0.0f, m_nRandomSeed );
	}
	Assert( m_pParticleCollection );
}

void CDmeGameParticleSystem::CleanupParticleCollection()
{
	if ( m_pParticleCollection )
	{
		delete m_pParticleCollection;
		m_pParticleCollection = NULL;
	}
}


//-----------------------------------------------------------------------------
// Sets the particle system type
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::SetParticleSystemType( const char *pName )
{
	m_ParticleSystemType = pName;
}


//-----------------------------------------------------------------------------
// ComputeTranslucencyType
//-----------------------------------------------------------------------------
RenderableTranslucencyType_t CDmeGameParticleSystem::ComputeTranslucencyType()
{
	// NOTE: Always return not two pass because at the moment,
	// we don't have a good place to hook where to setup and render the particle render cache
	// and it's unclear we want to use the render cache in the client
	//	return m_pParticleCollection ? m_pParticleCollection->IsTwoPass() : false;
	// It's unclear how accurate the preceding comment is, given the change from IsTranslucent()/IsTwoPass() to ComputeTranslucencyType() - JoeD

	return m_pParticleCollection && m_pParticleCollection->IsTranslucent() ? RENDERABLE_IS_TRANSLUCENT : RENDERABLE_IS_OPAQUE;
}


//-----------------------------------------------------------------------------
// Ensures # of control points
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::EnsureControlPointCount( int nCount, bool bObjectControlPoint /*=false*/ )
{
	while ( m_ControlPoints.Count() < nCount )
	{
		m_ControlPoints.AddToTail( NULL );
	}
	if ( bObjectControlPoint )
	{
		while ( m_ControlModels.Count() < nCount )
		{
			m_ControlModels.AddToTail( NULL );
		}
	}
}


//-----------------------------------------------------------------------------
// Set start, end time
//-----------------------------------------------------------------------------
DmeTime_t CDmeGameParticleSystem::GetStartTime() const
{
	return m_startTime;
}

DmeTime_t CDmeGameParticleSystem::GetEmissionStopTime() const
{
	return m_emissionStopTime;
}

DmeTime_t CDmeGameParticleSystem::GetEndTime() const
{
	return m_endTime;
}

void CDmeGameParticleSystem::SetStartTime( DmeTime_t startTime )
{
	m_startTime = startTime;
}

void CDmeGameParticleSystem::SetEmissionStopTime( DmeTime_t stopTime )
{
	m_emissionStopTime = stopTime;
}

void CDmeGameParticleSystem::SetEndTime( DmeTime_t endTime )
{
	m_endTime = endTime;
}


//-----------------------------------------------------------------------------
// Gets the transform associated with a particular control point
//-----------------------------------------------------------------------------
CDmeTransform *CDmeGameParticleSystem::FindOrAddControlPoint( int nControlPoint )
{
	EnsureControlPointCount( nControlPoint + 1 );
	CDmeTransform *pChild = m_ControlPoints.Get( nControlPoint );
	if ( !pChild )
	{
		char pBuf[128];
		Q_snprintf( pBuf, sizeof(pBuf), "controlPoint%d", nControlPoint );
		CDmeDag *pChildDag = CreateElement< CDmeDag >( pBuf, GetFileId() );
		AddChild( pChildDag );
		pChild = pChildDag->GetTransform();
		pChild->SetName( pBuf );

		m_ControlPoints.Set( nControlPoint, pChild );
	}
	return pChild;
}

//-----------------------------------------------------------------------------
// Sets the gamemodel associated with a particular control point
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::SetControlPointObject( int nControlPoint, CDmeGameModel *pGameModel )
{
	EnsureControlPointCount( nControlPoint + 1, true );
	m_ControlModels.Set( nControlPoint, pGameModel );
}




//-----------------------------------------------------------------------------
// Get a list of the operators which the system depends on, including all 
// dependencies of all control points
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::FindAllRelevantOperatorsForSystem( CUtlVector< CDmeOperator * > &operatorList )
{
	FindRelevantOperators( operatorList );
	int nNumControlPoints = m_ControlPoints.Count();
	for ( int iControlPoint = 0; iControlPoint < nNumControlPoints; ++iControlPoint )
	{
		if ( m_ControlPoints[ iControlPoint ] )
		{
			CDmeDag *pDag = m_ControlPoints[ iControlPoint ]->GetDag();
			pDag->FindRelevantOperators( operatorList );
		}
	}
}


//-----------------------------------------------------------------------------
// Mark the system as having been manipulated
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::SetManipulated()
{
	m_bHasBeenManipulated = true;
}


//-----------------------------------------------------------------------------
// Sets control point positions + orientations
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::SetControlPoints()
{
	matrix3x4_t dagToWorld;
	GetAbsTransform( dagToWorld );

	Vector vecPos, vecForward, vecRight, vecUp;
	int nCount = m_ControlPoints.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		matrix3x4_t controlPointToDag, controlPointToWorld;
		if ( CDmeTransform *pControlPoint = m_ControlPoints[i] )
		{
			pControlPoint->GetTransform( controlPointToDag );
		}
		else
		{
			SetIdentityMatrix( controlPointToDag );
		}
		if ( !m_pParticleCollection->IsNonPositionalControlPoint( i ) )
		{
			ConcatTransforms( dagToWorld, controlPointToDag, controlPointToWorld );
		}

		MatrixGetColumn( controlPointToWorld, 3, vecPos );
		MatrixVectors( controlPointToWorld, &vecForward, &vecRight, &vecUp );

		m_pParticleCollection->SetControlPoint( i, vecPos );
		m_pParticleCollection->SetControlPointOrientation( i, vecForward, vecRight, vecUp );
		m_pParticleCollection->SetControlPointObject( i, i < m_ControlModels.Count() ? m_ControlModels[ i ] : NULL );
	}
}

					  
//-----------------------------------------------------------------------------
// Does it have an instance?
//-----------------------------------------------------------------------------
bool CDmeGameParticleSystem::HasInstance() const
{
	return ( m_hParticleSystemDefinition.GetElement() != NULL );
}


//-----------------------------------------------------------------------------
// Creates a new instance of the particle system
//-----------------------------------------------------------------------------
bool CDmeGameParticleSystem::CreateInstance()
{
	if ( !HasInstance() )
	{
		// NOTE: This must cause these particles to prevent name-based lookup
		// to prevent collision with the original versions
		CUtlBuffer buf;
		if ( !g_pParticleSystemMgr->WriteParticleConfigFile( m_ParticleSystemType, buf, true ) )
			return false;

		// TODO - g_pParticleSystemMgr should really tell us this, although we'd also like a version of Unserialize that figured it all out on its own
		const char *pFileFormat = "pcf";
		const char *pFileEncoding = g_pDataModel->GetDefaultEncoding( pFileFormat );
		DmElementHandle_t hRoot;
		if ( !g_pDataModel->Unserialize( buf, pFileEncoding, pFileFormat, NULL, "conversion", CR_FORCE_COPY, hRoot ) )
			return false;

		m_hParticleSystemDefinition = GetElement<CDmeParticleSystemDefinition>( hRoot );
		if ( !m_hParticleSystemDefinition.GetElement() )
			return false;

		m_hParticleSystemDefinition->SetFileId( GetFileId(), TD_ALL );
		m_ParticleSystemType = NULL;
	}
	else
	{
		m_hParticleSystemDefinition = m_hParticleSystemDefinition->Copy( TD_ALL );
		m_hParticleSystemDefinition->MarkNewInstance();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Called when attributes change 
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::OnAttributeChanged( CDmAttribute *pAttribute )
{
	VPROF_BUDGET( "CDmeGameParticleSystem::OnAttributeChanged", VPROF_BUDGETGROUP_TOOLS );

	bool bIsDrawnInEngineOrVisibilityAttribute = pAttribute == GetDrawnInEngineAttribute() || pAttribute == GetVisibilityAttribute();
	if ( bIsDrawnInEngineOrVisibilityAttribute )
	{
		if ( !m_pParticleCollection && IsVisible() && m_bWantsToBeDrawnInEngine )
		{
			// CDmeRenderable::OnAttributeChanged w/ drawninengine or visible attributes queries ComputeTranslucencyType(), which requires the particle collection
			CreateParticleCollection();

			// force re-creation of particle collection, updating of control points, etc. since we're not doing it all here
			m_bIsFullRecomputationRequired = true;
		}
	}

	BaseClass::OnAttributeChanged( pAttribute );

	if ( !bIsDrawnInEngineOrVisibilityAttribute )
	{
		int nControlPoints = m_ControlPoints.Count();
		for ( int iControlPoint = 0; iControlPoint < nControlPoints; ++iControlPoint )
		{
			CDmeTransform *pTransform = m_ControlPoints[ iControlPoint ];
			if ( pAttribute->GetOwner() ==  pTransform )
			{
				m_bControlPointChanged = true;
				break;
			}
		}

	}
}


//-----------------------------------------------------------------------------
// Called when attributes change 
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::Resolve()
{
	VPROF_BUDGET( "CDmeGameParticleSystem::Resolve", VPROF_BUDGETGROUP_TOOLS );

	BaseClass::Resolve();

	if ( m_simulationTime.IsDirty() )
	{
		m_bIsDirty = true;
	}

	// If we've changed the drawn in engine attribute or the visibility
	// attribute, that means we've stopped simulating. We need to start from stratch
	// next time it's drawn in engine or made visible
	bool bCleanup = GetDrawnInEngineAttribute()->IsFlagSet( FATTRIB_DIRTY ) || ( GetVisibilityAttribute() && GetVisibilityAttribute()->IsFlagSet( FATTRIB_DIRTY ) );
	bCleanup = bCleanup || m_nRandomSeed.IsDirty() || m_ParticleSystemType.IsDirty() || m_hParticleSystemDefinition.IsDirty();
	if ( bCleanup )
	{
		CleanupParticleCollection();
		m_bIsDirty = true;
	}

	if ( m_pParticleCollection )
	{
		SetControlPoints();
	}
}


//-----------------------------------------------------------------------------
// Render bounds + origin
//-----------------------------------------------------------------------------
const Vector &CDmeGameParticleSystem::GetRenderOrigin( void )
{
	if ( !m_pParticleCollection )
		return vec3_origin;

	Vector mins, maxs;
	m_pParticleCollection->GetBounds( &mins, &maxs );
	if ( mins.x > maxs.x || mins.y > maxs.y || mins.z > maxs.z )
	{
		matrix3x4_t mat;
		GetAbsTransform( mat );
		MatrixPosition( mat, m_vecRenderOrigin );
		return m_vecRenderOrigin;
	}

	VectorAdd( mins, maxs, m_vecRenderOrigin );
	m_vecRenderOrigin *= 0.5f;
	return m_vecRenderOrigin;
}

void CDmeGameParticleSystem::GetRenderBounds( Vector& mins, Vector& maxs )
{
	if ( !m_pParticleCollection )
	{
		mins = maxs = vec3_origin;
		return;
	}

	m_pParticleCollection->GetBounds( &mins, &maxs );
	if ( mins.x > maxs.x || mins.y > maxs.y || mins.z > maxs.z )
	{
		mins = maxs = vec3_origin;
		return;
	}

	const Vector &vecCenter = GetRenderOrigin();
	mins -= vecCenter;
	maxs -= vecCenter;
}


//-----------------------------------------------------------------------------
// Maximum back-simulation time
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::StartSimulation( int nCount, bool bIsScrubbing, bool bIsManipulating )
{
	Assert( !s_bInSimulation );
	s_bInSimulation = true;
	s_flSimulationTimeUsed = 0.0f;
	s_bIsScrubbing = bIsScrubbing;
	s_bIsManipulating = bIsManipulating;
	if ( !bIsScrubbing )
	{
		s_maxBackSimulationTime = DMETIME_MAXTIME;	// FIXME: Should we resimulate everything? Or get a metric from the particle system?
		s_simulationTimeStep.SetSeconds( 0.015f );	// 66 Hz
		s_bSimulationTimeStepChanged = false;
	}
	else
	{
		if ( nCount > 8 )
		{
			float flLog = log10( nCount / 8.0f );
			float flFactor = powf( 2, 1.0f + flLog );
			s_maxBackSimulationTime.SetSeconds( 3.0f / flFactor );
			s_simulationTimeStep.SetSeconds( 0.015f * flFactor );
			s_bSimulationTimeStepChanged = true;
		}
		else
		{
			s_maxBackSimulationTime.SetSeconds( 3.0f );
			s_simulationTimeStep.SetSeconds( 0.015f );
			s_bSimulationTimeStepChanged = false;
		}
	}
}

void CDmeGameParticleSystem::EndSimulation( )
{ 
	Assert( s_bInSimulation );
	s_bInSimulation = false;
	s_bIsManipulating = false;
}


//-----------------------------------------------------------------------------
// Computes the control point state, this is essentially just caching off 
// computations for the control points that will be used in update control
// points, but don't need to be re-computed for every time the the system 
// is evaluated.
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::ComputeControlPointState( ControlPointState_t *pControlPointStates )
{	
	int nNumControlPoints = m_ControlPoints.Count();
	memset( pControlPointStates, 0, int( nNumControlPoints ) * sizeof( ControlPointState_t ) );
		
	for ( int iControlPoint = 0; iControlPoint < nNumControlPoints; ++iControlPoint )
	{
		CDmeTransform *pTransform = m_ControlPoints[ iControlPoint ];
		if ( !pTransform )
			continue;
		
		ControlPointState_t &controlPointState = pControlPointStates[ iControlPoint ];

		// Look for channels targeting our control points
		DmAttributeReferenceIterator_t i = g_pDataModel->FirstAttributeReferencingElement( pTransform->GetHandle() );
		for ( ; i != DMATTRIBUTE_REFERENCE_ITERATOR_INVALID; i = g_pDataModel->NextAttributeReferencingElement( i ) )
		{
			CDmAttribute *pAttribute = g_pDataModel->GetAttribute( i );
			CDmeChannel *pChannel = CastElement< CDmeChannel >( pAttribute->GetOwner() );
			if ( !pChannel || pChannel->GetToElement() != pTransform || pChannel->GetMode() != CM_PLAY )
				continue;

			CDmAttribute *pToAttribute = pChannel->GetToAttribute();
			if ( pToAttribute == pTransform->GetPositionAttribute() )
			{
				Assert( !controlPointState.m_pPositionLog );
				controlPointState.m_pPositionLog = CastElement< CDmeVector3Log>( pChannel->GetLog() );
			}
			else if ( pToAttribute == pTransform->GetOrientationAttribute() )
			{
				Assert( !controlPointState.m_pOrientationLog );
				controlPointState.m_pOrientationLog = CastElement< CDmeQuaternionLog>( pChannel->GetLog() );
			}
		}

		// Compute the world matrix of the parent of the control point dag.
		// NOTE: This is saved in the control point state and is not re-computed at each
		// time for performance reasons, even though to be fully correct it should be.
		CDmeDag *pDag = pTransform->GetDag();
		if ( pDag )
		{
			pDag->GetParentWorldMatrix( controlPointState.m_ParentToWorld );
		}
	}
}


//-----------------------------------------------------------------------------
// Updates the control point state for the current time
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::UpdateControlPoints( const ControlPointState_t *pControlPointStates, float flTime )
{
	int nNumControlPoints = m_ControlPoints.Count();
	DmeTime_t sampleTime = DmeTime_t( flTime );

	Vector vecPosition;
	Quaternion qOrientation;
	matrix3x4_t cpToDag, cpToWorld;
	Vector vecPos, vecForward, vecRight, vecUp;
	for ( int i = 0; i < nNumControlPoints; ++i )
	{
		CDmeTransform *pTransform = m_ControlPoints[ i ];
		if ( pTransform == NULL )
			continue;

		const ControlPointState_t &controlPointState = pControlPointStates[ i ];

		if ( controlPointState.m_pPositionLog )
		{
			vecPosition = controlPointState.m_pPositionLog->GetValue( sampleTime );
		}
		else
		{
			vecPosition = pTransform->GetPosition();
		}

		if ( controlPointState.m_pOrientationLog )
		{
			qOrientation = controlPointState.m_pOrientationLog->GetValue( sampleTime );
		}
		else
		{
			qOrientation = pTransform->GetOrientation();
		}

		QuaternionMatrix( qOrientation, vecPosition, cpToDag );

		if ( m_pParticleCollection->IsNonPositionalControlPoint( i ) )
		{
			MatrixGetColumn( cpToDag, 3, vecPos );
			MatrixVectors( cpToDag, &vecForward, &vecRight, &vecUp );
		}
		else
		{
			ConcatTransforms( controlPointState.m_ParentToWorld, cpToDag, cpToWorld );
			MatrixGetColumn( cpToWorld, 3, vecPos );
			MatrixVectors( cpToWorld, &vecForward, &vecRight, &vecUp );
		}

		m_pParticleCollection->SetControlPoint( i, vecPos );
		m_pParticleCollection->SetControlPointOrientation( i, vecForward, vecRight, vecUp );
		m_pParticleCollection->SetControlPointObject( i, i < m_ControlModels.Count() ? m_ControlModels[ i ] : NULL );
	}
}


//-----------------------------------------------------------------------------
// Simulate particles one tick
//-----------------------------------------------------------------------------
bool CDmeGameParticleSystem::SimulateStep( const ControlPointState_t *pControlPointStates, DmeTime_t step )
{
	DmeTime_t nextSimulationTime = m_lastSimulationTime + step;

	bool bLastStep = nextSimulationTime >= m_simulationTime;
	if ( bLastStep )
	{
		nextSimulationTime = m_simulationTime;
		step = m_simulationTime - m_lastSimulationTime;
	}

	if ( m_lastSimulationTime < m_emissionStopTime && nextSimulationTime >= m_emissionStopTime )
	{
		DmeTime_t dt = abs( m_emissionStopTime - m_lastSimulationTime );
		UpdateControlPoints( pControlPointStates, m_emissionStopTime.GetSeconds() );
		m_pParticleCollection->Simulate( dt.GetSeconds() );
		m_pParticleCollection->StopEmission();
		step -= dt;

		// Precision
		if ( step <= DMETIME_MINDELTA )
		{
			m_lastSimulationTime = m_emissionStopTime;
			return m_lastSimulationTime == m_simulationTime;
		}

		nextSimulationTime = m_emissionStopTime;
	}

	UpdateControlPoints( pControlPointStates, nextSimulationTime.GetSeconds() );
	m_pParticleCollection->Simulate( step.GetSeconds() );
	if ( !bLastStep )
	{
		m_lastSimulationTime += step;
		return false;
	}

	m_lastSimulationTime = m_simulationTime;
	return true;
}


//-----------------------------------------------------------------------------
// Simulate particles
//-----------------------------------------------------------------------------
void CDmeGameParticleSystem::Simulate()
{
	Assert( s_bInSimulation );

	if ( !IsDrawingInEngine() || !IsVisible() )
		return;

	if ( s_bIsScrubbing )
	{
		if ( s_flSimulationTimeUsed > 0.1f )
			return; // already used too much simulation time
	}

	if ( m_pParticleCollection && !m_pParticleCollection->IsValid() )
	{
		CleanupParticleCollection();
		m_bIsDirty = true;
	}

	if ( !s_bIsScrubbing && ( m_bIsFullRecomputationRequired || ( !s_bIsManipulating && m_bHasBeenManipulated ) ) )
	{
		CleanupParticleCollection();
		m_bIsDirty = true;
		m_bIsFullRecomputationRequired = false;
		m_bHasBeenManipulated = false;
	}
	
	bool bControlPointChanged = false;
	if ( !s_bIsScrubbing && !s_bIsManipulating && m_bControlPointChanged )
	{
		bControlPointChanged = true;
		m_bIsDirty = true;
		m_bControlPointChanged = false;
	}

	if ( !m_bIsDirty )
		return;

	m_bIsDirty = false;
	if ( m_simulationTime.Get() < m_startTime.Get() || m_simulationTime.Get() > m_endTime.Get() )
	{
		CleanupParticleCollection();
		clienttools->MarkClientRenderableDirty( this );
		return;
	}

	if ( !m_pParticleCollection )
	{
		m_lastSimulationTime = m_startTime;
	}

	// Deal with forward or backward jumps in time... resimulate
	bool bNotStartingAtStartTime = false;

	if ( m_simulationTime < m_lastSimulationTime ||
		( int64 )m_simulationTime.GetTenthsOfMS() >= ( int64 )m_lastSimulationTime.GetTenthsOfMS() + ( int64 )s_maxBackSimulationTime.GetTenthsOfMS() )
	{
		CleanupParticleCollection();
		m_lastSimulationTime = m_simulationTime - s_maxBackSimulationTime;
		if ( m_lastSimulationTime < m_startTime )
		{
			m_lastSimulationTime = m_startTime;
		}
		else
		{
			bNotStartingAtStartTime = true;
		}
	}

	bool bCreatedCollection = false;
	if ( !m_pParticleCollection )
	{
		CreateParticleCollection();
		if ( !m_pParticleCollection )
			return;
		clienttools->MarkClientRenderableDirty( this );
		bCreatedCollection = true;
	}

	if ( s_bIsScrubbing )
	{
		// Full computation is required if we use a different timestep here
		if ( s_bSimulationTimeStepChanged )
		{
			m_bIsFullRecomputationRequired = true;
		}
	}

	Vector vecOldMins, vecOldMaxs;
	m_pParticleCollection->GetBounds( &vecOldMins, &vecOldMaxs );

	int nNumControlPoints = m_ControlPoints.Count();
	ControlPointState_t *pControlPointStates = (ControlPointState_t*)_alloca( nNumControlPoints * sizeof(ControlPointState_t) );
	ComputeControlPointState( pControlPointStates );

	if ( bCreatedCollection )
	{
		if ( bNotStartingAtStartTime )
		{
			UpdateControlPoints( pControlPointStates, m_lastSimulationTime.GetSeconds() );
			m_pParticleCollection->SkipToTime( ( m_lastSimulationTime - m_startTime ).GetSeconds() );
			if ( m_lastSimulationTime >= m_emissionStopTime )
			{
				m_pParticleCollection->StopEmission();
			}
		}
		else
		{
			UpdateControlPoints( pControlPointStates, m_startTime.GetSeconds() );
			m_pParticleCollection->Simulate( 0.0f );
		}
	}

	// Simulate particle systems at 66Hz
	bool bDone = false;
	while ( !bDone )
	{
		float flMeasureTime = 0.0f;
		if ( s_bIsScrubbing )
		{
			flMeasureTime = Plat_FloatTime();
		}

		bDone = SimulateStep( pControlPointStates, s_simulationTimeStep );

		// Scale so scrubbing is real-time
		if ( s_bIsScrubbing )
		{
			flMeasureTime = Plat_FloatTime() - flMeasureTime;

			float flOldSimTimeUsed = s_flSimulationTimeUsed;
			s_flSimulationTimeUsed += flMeasureTime;

			if ( s_flSimulationTimeUsed > 0.1f )
				break; // already used too much simulation time

			float flOldTime = floor( flOldSimTimeUsed       / 100.0f ); // how many 100ths of a second
			float flNewTime = floor( s_flSimulationTimeUsed / 100.0f ); // how many 100ths of a second
			if ( flNewTime > flOldTime )
			{
				s_maxBackSimulationTime /= 2.0f;
				s_simulationTimeStep *= 4.0f;
				s_bSimulationTimeStepChanged = true;
			}
		}
	}

	Vector vecNewMins, vecNewMaxs;
	m_pParticleCollection->GetBounds( &vecNewMins, &vecNewMaxs );
	if ( ( vecOldMins != vecNewMins ) || ( vecNewMins != vecNewMaxs ) ) 
	{
		clienttools->MarkClientRenderableDirty( this );
	}
}

static ConVar sfm_draw_particlesystem_bbox( "sfm_draw_particlesystem_bbox", "0", 0 );

//-----------------------------------------------------------------------------
// Called to render the model
//-----------------------------------------------------------------------------
int CDmeGameParticleSystem::DrawModel( int flags, const RenderableInstance_t &instance )
{
	// Draws the particle system
	if ( !IsVisible() || !IsDrawingInEngine() || !m_pParticleCollection || (m_ControlPoints.Count() == 0) )
		return 0;

	if ( sfm_draw_particlesystem_bbox.GetBool() )
	{
		Vector mins, maxs;
		GetRenderBoundsWorldspace( mins, maxs );
		DrawWireframeBox( mins, maxs );
	}

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
	m_pParticleCollection->Render( 0, pRenderContext, Vector4D( 1, 1, 1, 1 ), false );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();
	return 1;
}
