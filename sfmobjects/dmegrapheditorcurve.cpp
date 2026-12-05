//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Implementation of CDmeGraphEditorState, a data model element which stores 
// the active state data for the graph editor. 
//
//=============================================================================

#include "sfmobjects/dmegrapheditorcurve.h"
#include "sfmobjects/dmegrapheditorstate.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "mathlib/beziercurve.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Expose the classes to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeCurveKey, CDmeCurveKey );
IMPLEMENT_ELEMENT_FACTORY( DmeGraphEditorCurve, CDmeGraphEditorCurve );



//-----------------------------------------------------------------------------
// Initialize the graph editor state, constructing and initializing 
// sub-elements.
//-----------------------------------------------------------------------------
void CDmeCurveKey::OnConstruction()
{
	m_Component = 0;
	m_KeyDirtyFlags = KEY_CLEAN;
	m_Selected.InitAndSet( this, "selected", false );
	m_InSelected.InitAndSet( this, "inSelected", false );
	m_OutSelected.InitAndSet( this, "outSelected", false );
	m_InMode.InitAndSet( this, "inMode", TANGENT_MODE_DEFAULT );
	m_OutMode.InitAndSet( this, "outMode", TANGENT_MODE_DEFAULT );
	m_Weighted.InitAndSet( this, "weighted", true );
	m_Unified.InitAndSet( this, "unified", true );
	m_Time.InitAndSet( this, "time", DMETIME_ZERO );
	m_Value.InitAndSet( this, "value", 0 );
	m_InTime.InitAndSet( this, "inTime", DMETIME_ZERO  );
	m_InDelta.InitAndSet( this, "inDelta", 0  );
	m_OutTime.InitAndSet( this, "outTime", DMETIME_ZERO  );
	m_OutDelta.InitAndSet( this, "outDelta", 0 );

	m_bOldValuesValid = false;
	m_OldInMode = TANGENT_MODE_DEFAULT;
	m_OldOutMode = TANGENT_MODE_DEFAULT;
	m_OldTime = DMETIME_INVALID;
	m_OldValue = 0;
	m_OldInTime = DMETIME_INVALID;
	m_OldInDelta = 0;
	m_OldOutTime = DMETIME_INVALID;
	m_OldOutDelta = 0;
}


//-----------------------------------------------------------------------------
// Perform shutdown cleanup operations
//-----------------------------------------------------------------------------
void CDmeCurveKey::OnDestruction()
{

}


//-----------------------------------------------------------------------------
// Initialize the key with the specified time and value
//-----------------------------------------------------------------------------
void CDmeCurveKey::Initialize( DmeTime_t time, float flValue, int nComponent )
{
	m_Time = time;
	m_Value = flValue;
	m_Component = nComponent;
	m_InDelta = 0;
	m_InTime = DMETIME_ZERO;
	m_OutDelta = 0;
	m_OutTime = DMETIME_ZERO;
}


//-----------------------------------------------------------------------------
// Clear the selection state of the key and its tangents
//-----------------------------------------------------------------------------
void CDmeCurveKey::ClearSelection()
{
	m_Selected = false;
	m_InSelected = false;
	m_OutSelected = false;
}


//-----------------------------------------------------------------------------
// Get a pointer to the curve to which the key belongs
//-----------------------------------------------------------------------------
CDmeGraphEditorCurve *CDmeCurveKey::GetCurve() const
{
	CDmeCurveKey *pKey = const_cast< CDmeCurveKey * >( this );
	CDmeGraphEditorCurve *pCurve = FindAncestorReferencingElement< CDmeGraphEditorCurve >( pKey );
	return pCurve;
}


//-----------------------------------------------------------------------------
// Return the ascending sort value for the two keys based on their times and 
// components
//-----------------------------------------------------------------------------
int CDmeCurveKey::SortFunc( CDmeCurveKey * const *pKeyA, CDmeCurveKey * const *pKeyB )
{
	int compA = (*pKeyA)->GetComponent();
	int compB = (*pKeyB)->GetComponent();

	if ( compA < compB )
		return -1;

	if ( compA > compB )
		return 1;
	
	int timeA = (*pKeyA)->GetTime().GetTenthsOfMS();
	int timeB = (*pKeyB)->GetTime().GetTenthsOfMS();
	return ( timeA < timeB ) ? -1 : ( ( timeA > timeB ) ? 1 : 0 );
}


//-----------------------------------------------------------------------------
// Set the key tangents to be flat
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsFlat( const CDmeCurveKey *pPrevKey, const CDmeCurveKey *pNextKey, bool bSetIn, bool bSetOut )
{
	if ( pPrevKey && bSetIn )
	{
		m_InTime = ( m_Time - pPrevKey->m_Time ) * ONE_THIRD;
		m_InDelta = 0.0f;
		SetInMode( TANGENT_MODE_DEFAULT );
		SetKeyInDirty();

		// If there is no key following this one make the out tangent match the in tangent.
		if ( pNextKey == NULL )
		{
			m_OutTime = m_InTime;
			m_OutDelta = -m_InDelta;
		}
	}

	if ( pNextKey && bSetOut )
	{
		m_OutTime = ( pNextKey->m_Time - m_Time ) * ONE_THIRD;
		m_OutDelta = 0.0f;
		SetOutMode( TANGENT_MODE_DEFAULT );
		SetKeyOutDirty();

		// If there is no key proceeding this one make the in tangent match the out tangent.
		if ( pPrevKey == NULL )
		{
			m_InTime = m_OutTime;
			m_InDelta = -m_OutDelta;
		}
	}
		
	// Mark the key as being unified
	if ( bSetIn && bSetOut )
	{
		m_Unified = true;
	}
}


//-----------------------------------------------------------------------------
// Set the key tangents to be linear 
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsLinear( const CDmeCurveKey *pPrevKey, const CDmeCurveKey *pNextKey, bool bSetIn, bool bSetOut )
{
	if ( pPrevKey && bSetIn )
	{
		m_InTime = ( m_Time - pPrevKey->m_Time ) * ONE_THIRD;
		float flDelta = ( m_Value - pPrevKey->m_Value ) * ONE_THIRD;
		m_InDelta = -flDelta;
		SetInMode( TANGENT_MODE_LINEAR );
		SetKeyInDirty();

		// If there is no key following this one make the out tangent match the in tangent.
		if ( pNextKey == NULL )
		{
			m_OutTime = m_InTime;
			m_OutDelta = -m_InDelta;
		}
	}

	if ( pNextKey && bSetOut )
	{
		m_OutTime = ( pNextKey->m_Time - m_Time ) * ONE_THIRD;
		float flDelta = ( pNextKey->m_Value - m_Value ) * ONE_THIRD;
		m_OutDelta = flDelta;
		SetOutMode( TANGENT_MODE_LINEAR );
		SetKeyOutDirty();

		// If there is no key proceeding this one make the in tangent match the out tangent.
		if ( pPrevKey == NULL )
		{
			m_InTime = m_OutTime;
			m_InDelta = -m_OutDelta;
		}
	}
}


//-----------------------------------------------------------------------------
// Set the key tangents using a spline method
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsSpline( const CDmeCurveKey *pPrevKey, const CDmeCurveKey *pNextKey, bool bSetIn, bool bSetOut )
{
	const float flTolerance = 0.00001f;

	// Spine requires both the previous and next, if either is missing revert to linear
	if ( ( pPrevKey == NULL ) || ( pNextKey == NULL ) )
	{
		SetTangentsLinear( pPrevKey, pNextKey, bSetIn, bSetOut );
		return;
	}

	DmeTime_t timeRange = pNextKey->m_Time - pPrevKey->m_Time;
	DmeTime_t minTime = pPrevKey->m_Time;
	
	float flMinValue   = MIN( MIN( pPrevKey->m_Value, m_Value ), pNextKey->m_Value );
	float flMaxValue   = MAX( MAX( pPrevKey->m_Value, m_Value ), pNextKey->m_Value );
	float flValueRange = flMaxValue - flMinValue;

	// If the values of all of the keys are very similar just use linear
	if ( flValueRange < flTolerance )
	{
		SetTangentsLinear( pPrevKey, pNextKey, bSetIn, bSetOut );
		return;
	}


	Vector2D vA = Vector2D( ( pPrevKey->m_Time - minTime ) / timeRange, ( pPrevKey->m_Value - flMinValue ) / flValueRange	);
	Vector2D vC = Vector2D( ( pNextKey->m_Time - minTime ) / timeRange, ( pNextKey->m_Value - flMinValue ) / flValueRange	);

	Vector2D vTangent;
	vTangent = vC - vA;
	vTangent.NormalizeInPlace();


	if ( vTangent.x >= flTolerance )
	{	
		if ( bSetIn )
		{
			m_InTime  = ( m_Time - pPrevKey->m_Time ) * ONE_THIRD;
			float inDelta = vTangent.y * ( ( m_InTime / timeRange ) / vTangent.x );
			m_InDelta = -( inDelta * flValueRange );
			SetKeyInDirty();
			SetInMode( TANGENT_MODE_SPLINE );
		}

		if ( bSetOut )
		{
			m_OutTime  = ( pNextKey->m_Time - m_Time ) * ONE_THIRD;
			float outDelta = vTangent.y * ( ( m_OutTime / timeRange ) / vTangent.x );
			m_OutDelta = ( outDelta * flValueRange );
			SetKeyOutDirty();
			SetOutMode( TANGENT_MODE_SPLINE );
		}
	}
	else
	{
		if ( bSetIn )
		{
			m_InDelta = -flValueRange * 0.5f;
			m_InTime = DMETIME_MINDELTA;
			SetKeyInDirty();
			SetInMode( TANGENT_MODE_SPLINE );
		}

		if ( bSetOut )
		{
			m_OutDelta = flValueRange * 0.5f;
			m_OutTime = DMETIME_MINDELTA;
			SetKeyOutDirty();
			SetOutMode( TANGENT_MODE_SPLINE );
		}
	}

	// Mark the key as being unified
	if ( bSetIn && bSetOut )
	{
		m_Unified = true;
	}
}


//-----------------------------------------------------------------------------
// Make both of the tangents of the key lie one the same line. If both tangents
// are selected or the respect selection flag is not set simply average the 
// vector of both tangents. If only one tangent is selected then modify the 
// direction of the selected tangent to match the direction of the tangent 
// which is not selected.
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsUnified( float flUnitsPerSecond, bool bSetIn, bool bSetOut )
{
	Vector2D vIn = Vector2D( m_InTime->GetSeconds(), -m_InDelta / flUnitsPerSecond );
	Vector2D vOut = Vector2D( m_OutTime->GetSeconds(), m_OutDelta / flUnitsPerSecond );

	if ( bSetIn && bSetOut )
	{		
		Vector2D vAverage = vIn + vOut;
		vAverage.NormalizeInPlace();

		Vector2D vNewIn = vAverage * vIn.Length();
		Vector2D vNewOut = vAverage * vOut.Length();

		m_InTime = DmeTime_t( vNewIn.x );
		m_InDelta = -vNewIn.y * flUnitsPerSecond;
		m_OutTime = DmeTime_t( vNewOut.x );
		m_OutDelta = vNewOut.y * flUnitsPerSecond;
		SetKeyOutDirty();
		SetKeyInDirty();
	}
	else if ( bSetIn )
	{	
		Vector2D vOutDir = vOut;
		vOutDir.NormalizeInPlace();
		
		Vector2D vNewIn = vOutDir * vIn.Length();
		m_InTime = DmeTime_t( vNewIn.x );
		m_InDelta = -vNewIn.y * flUnitsPerSecond;
		SetKeyInDirty();
	}
	else if ( bSetOut )
	{
		Vector2D vInDir = vIn;
		vInDir.NormalizeInPlace();
	
		Vector2D vNewOut = vInDir * vOut.Length();
		m_OutTime = DmeTime_t( vNewOut.x );
		m_OutDelta = vNewOut.y * flUnitsPerSecond;
		SetKeyOutDirty();
	}
		
	// Mark the key as being unified
	m_Unified = true;
}


//-----------------------------------------------------------------------------
// Make both of the tangents of the key be the same length, but do not modify
// the direction of the tangents. If both tangents are selected or selection is 
// ignored both tangents will be set to the average length, if only one tangent
// is selected it will be set to the length of the tangent which is not selected.
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsIsometric( float flUnitsPerSecond, bool bSetIn, bool bSetOut )
{
	Vector2D vIn = Vector2D( m_InTime->GetSeconds(), -m_InDelta / flUnitsPerSecond );
	Vector2D vOut = Vector2D( m_OutTime->GetSeconds(), m_OutDelta / flUnitsPerSecond );
	Vector2D vInDir = vIn;
	Vector2D vOutDir = vOut;
	vInDir.NormalizeInPlace();
	vOutDir.NormalizeInPlace();

	if ( bSetIn && bSetOut )
	{		
		float flAverageLength = ( vIn.Length() + vOut.Length() ) * 0.5f;

		Vector2D vNewIn = vInDir * flAverageLength;
		Vector2D vNewOut = vOutDir * flAverageLength;

		m_InTime = DmeTime_t( vNewIn.x );
		m_InDelta = -vNewIn.y * flUnitsPerSecond;
		m_OutTime = DmeTime_t( vNewOut.x );
		m_OutDelta = vNewOut.y * flUnitsPerSecond;

		SetKeyOutDirty();
		SetKeyInDirty();
	}
	else if ( bSetIn )
	{	
		float flSlope = m_InDelta / m_InTime->GetSeconds();
		m_InTime = m_OutTime;
		m_InDelta = m_InTime->GetSeconds() * flSlope;
		SetKeyInDirty();
	}
	else if ( bSetOut )
	{
		float flSlope = m_OutDelta / m_OutTime->GetSeconds();
		m_OutTime = m_InTime;
		m_OutDelta = m_OutTime->GetSeconds() * flSlope;
		SetKeyOutDirty();
	}
}


//-----------------------------------------------------------------------------
// Set the key tangents as being broken (not unified)
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetTangentsBroken()
{
	m_Unified = false;
}


//-----------------------------------------------------------------------------
// Set the key as being in stepped mode
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetStepped( bool bStepped )
{
	if ( ( bStepped ) && ( m_OutMode != TANGENT_MODE_STEPPED ) )
	{
		m_OutMode = TANGENT_MODE_STEPPED;
		SetKeyOutDirty();
	}
	else if ( m_OutMode == TANGENT_MODE_STEPPED )
	{
		m_OutMode = TANGENT_MODE_STEPPED;
		SetKeyOutDirty();
	}
}


//-----------------------------------------------------------------------------
// Enable or disable weighted tangents
//-----------------------------------------------------------------------------
void CDmeCurveKey::SetWeighted( bool bWeighted, const CDmeCurveKey *pPrevKey, const CDmeCurveKey *pNextKey )
{
	// If switching from weighted to unweighted, convert the tangents
	// a valid unweighted form that maintains the same slope.
	if ( ( m_Weighted == true ) && ( bWeighted == false ) )
	{
		ConformUnweighted( pPrevKey, pNextKey );
	}
	m_Weighted = bWeighted;
	SetKeyInDirty();
	SetKeyOutDirty();
}


//-----------------------------------------------------------------------------
// Make the specified key match the unweighted form
//-----------------------------------------------------------------------------
void CDmeCurveKey::ConformUnweighted( const CDmeCurveKey *pPrevKey, const CDmeCurveKey *pNextKey )
{
	if ( pPrevKey )
	{
		DmeTime_t segmentTime = m_Time - pPrevKey->GetTime();
		float flSlope = m_InDelta / m_InTime->GetSeconds();
		m_InTime = segmentTime * ONE_THIRD;
		m_InDelta = m_InTime->GetSeconds() * flSlope;

		if ( pNextKey == NULL )
		{
			m_OutTime = m_InTime;
			m_OutDelta = -m_InDelta;
		}
	}

	if ( pNextKey )
	{
		DmeTime_t segmentTime = pNextKey->GetTime() - m_Time;
		float flSlope = m_OutDelta / m_OutTime->GetSeconds();
		m_OutTime = segmentTime * ONE_THIRD;
		m_OutDelta = m_OutTime->GetSeconds() * flSlope;

		if ( pPrevKey == NULL  )
		{
			m_InTime = m_OutTime;
			m_InDelta = -m_OutDelta;
		}
	}
}


//-----------------------------------------------------------------------------
// Save all of the current values of the key internally.
//-----------------------------------------------------------------------------
void CDmeCurveKey::StoreCurrentValues()
{	
	m_OldInMode = m_InMode;
	m_OldOutMode = m_OutMode;
	m_OldTime = m_Time;		
	m_OldValue = m_Value;	
	m_OldInTime = m_InTime;	
	m_OldInDelta = m_InDelta;	
	m_OldOutTime = m_OutTime;	
	m_OldOutDelta = m_OutDelta;	
	m_bOldValuesValid = true;
}


//-----------------------------------------------------------------------------
// Initialize the graph editor state, constructing and initializing 
// sub-elements.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::OnConstruction()
{
	m_Channel.Init( this, "channel" );
	m_EditLog.Init( this, "editLog" );
	m_KeyList[ 0 ].Init( this, "keyList_0" );
	m_KeyList[ 1 ].Init( this, "keyList_1" );
	m_KeyList[ 2 ].Init( this, "keyList_2" );
	m_KeyList[ 3 ].Init( this, "keyList_3" );
	m_ComponentSelection.Init( this, "componentSelection" );

	m_logCRC = 0;
	m_pEditLayer = NULL;
}


//-----------------------------------------------------------------------------
// Perform shutdown cleanup operations
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::OnDestruction()
{

}


//-----------------------------------------------------------------------------
// Set the channel and components assigned to the curve and initialize the 
// curve data
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::Initialize( CDmeChannel *pChannel, DmeFramerate_t framerate, bool bFrameSnap, const DmeClipStack_t &clipstack )
{	
	Assert( m_pEditLayer == NULL );

	m_Channel = pChannel;
	m_pEditLayer = NULL;

	// Construct the edit log which contains the data which will be operated on on by the graph editor.
	InitializeEditLog( framerate, clipstack );

	// Construct the curve keys from the log bookmark positions.
	BuildKeysFromLog( framerate, bFrameSnap, clipstack );
}


//-----------------------------------------------------------------------------
// Make sure all results of curve editing are applied to the log
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::Finalize()
{
	if ( m_EditLog.GetElement() != NULL )
	{
		// The edit layer should have been removed by FlattenEditLayer after a
		// manipulation was performed, if this assert is hit an operation was 
		// probably done without a following call to FlattenEditLayer. 
		if ( m_pEditLayer != NULL )
		{
			Assert( m_pEditLayer == NULL );
			FlattenEditLog();
		}
	}
	
	// Compute the current CRC of the log, this is used to determine if any 
	// changes are made to the log outside of the graph editor that require 
	// the graph editor to update the curve based on the new log data.
	m_logCRC = ComputeLogCRC();
}


//-----------------------------------------------------------------------------
// Determine if the CRC of the log is the same as the last time finalize was 
// called on the curve
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::VerifyLogCRC() const
{
	CRC32_t currentCRC = ComputeLogCRC();
	return ( m_logCRC == currentCRC );
}


//-----------------------------------------------------------------------------
// Create a key at the specified time, with the specified value and insert the
// key at the correct location in 
//-----------------------------------------------------------------------------
CDmeCurveKey *CDmeGraphEditorCurve::CreateKey( DmeTime_t time, float flValue, int nComponent, bool bRecomputeNeighbors )
{
	Assert( nComponent < MAX_COMPONENTS );
	if ( nComponent >= MAX_COMPONENTS )
		return NULL;

	CDmeCurveKey *pKey = CreateElement< CDmeCurveKey >( "key", GetFileId() );
	if ( pKey )
	{
		pKey->Initialize( time, flValue, nComponent );
		CDmaElementArray< CDmeCurveKey > &keyArray = m_KeyList[ nComponent ];

		// In order to maintain the time ordering of the key list the correct location 
		// must be found to insert the new key. The list is searched backward in order
		// to optimize the case where the keys are added in ascending order.
		int nKeys = keyArray.Count();
		int nInsertKey = nKeys;

		while ( nInsertKey > 0 )
		{
			const CDmeCurveKey *pTestKey = keyArray[ nInsertKey - 1 ];
			if ( pTestKey == NULL )
				continue;

			if ( time > pTestKey->GetTime() )
				break;

			--nInsertKey;
		}
		
		int nNewKeyIndex = keyArray.InvalidIndex();
		if ( nInsertKey < nKeys )
		{
			if ( pKey->GetTime() == keyArray[ nInsertKey ]->GetTime() )
			{
				nNewKeyIndex = nInsertKey;
			}
			else
			{
				nNewKeyIndex = keyArray.InsertBefore( nInsertKey, pKey );
			}
		}
		else
		{
			nNewKeyIndex = keyArray.AddToTail( pKey );
		}

#ifdef _DEBUG
		// Test to make sure the order is correct
		for ( int i = 1; i < keyArray.Count(); ++i )
		{
			Assert( keyArray[ i ]->GetTime() > keyArray[ i - 1 ]->GetTime() );
		}
#endif

		// Invalidate the tangents of the neighboring keys
		if ( bRecomputeNeighbors )
		{		
			if ( nNewKeyIndex > 0 )
			{
				CDmeCurveKey *pPrevKey = keyArray[ nNewKeyIndex - 1 ];
				pPrevKey->SetOutTime( DMETIME_ZERO );
				pPrevKey->SetOutDelta( 0 );
			}

			if ( nNewKeyIndex < ( keyArray.Count() - 1 ) )
			{
				CDmeCurveKey *pNextKey = keyArray[ nNewKeyIndex + 1 ];
				pNextKey->SetInTime( DMETIME_ZERO );
				pNextKey->SetInDelta( 0 );
			}
		}

		// The new key is not selected, so the curve
		// component can no longer be considered selected.
		SetComponentSelection( static_cast< LogComponents_t >( 1 << nComponent ), SELECT_REMOVE );
	}

	return pKey;
}


//-----------------------------------------------------------------------------
// Remove the specified key from the curve
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::RemoveKey( int nKeyIndex, int nComponent )
{
	CDmaElementArray< CDmeCurveKey > &keyArray = m_KeyList[ nComponent ];

	// Invalidate the tangents of the neighboring keys
	if ( nKeyIndex > 0 )
	{
		CDmeCurveKey *pPrevKey = keyArray[ nKeyIndex - 1 ];
		pPrevKey->SetOutTime( DMETIME_ZERO );
		pPrevKey->SetOutDelta( 0 );
	}

	if ( nKeyIndex < ( keyArray.Count() - 1 ) )
	{
		CDmeCurveKey *pNextKey = keyArray[ nKeyIndex + 1 ];
		pNextKey->SetInTime( DMETIME_ZERO );
		pNextKey->SetInDelta( 0 );
	}

	// Remove the key from the list
	keyArray.Remove( nKeyIndex );

}


//-----------------------------------------------------------------------------
// Initialize the tangents of the specified key based on the log sample data 
// if they have not already been computed.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ComputeTangentsForKey( CDmeCurveKey *pKey, bool bAllowStepped ) const
{
	if ( pKey == NULL )
		return;

	// Don't do anything if both of the key's tangents have been initialized
	if ( pKey->IsInTangentValid() && pKey->IsOutTangentValid() )
		return;

	// Find the neighbors of the key.
	CDmeCurveKey *pPrevKey = NULL;
	CDmeCurveKey *pNextKey = NULL;
	FindKeyNeighbors( pKey, pPrevKey, pNextKey );

	// Compute the tangents for the segment from the proceeding key to this key as well as the 
	// tangents from this key to the next key. Note this will modify not only both tangents of this 
	// key, but the out tangent of the proceeding key and the in tangent of the following key.
	if ( pPrevKey )
	{		
		if ( ( pPrevKey->IsOutTangentValid() == false ) || ( pKey->IsInTangentValid() == false ) )
		{
			ComputeKeyTangentsForSegment( pPrevKey, pKey, bAllowStepped );
		}
	}

	if ( pNextKey )
	{
		if ( ( pKey->IsOutTangentValid() == false ) || ( pNextKey->IsInTangentValid() == false ) )
		{
			ComputeKeyTangentsForSegment( pKey, pNextKey, bAllowStepped );
		}
	}

	// If the key is on an end set the tangent handle which could 
	// not be calculated based on the one that was calculated.
	if ( ( pPrevKey != NULL ) && ( pNextKey == NULL ) )
	{
		pKey->SetOutDelta( -pKey->GetInDelta() );
		pKey->SetOutTime( pKey->GetInTime() );
	}
	else if ( ( pNextKey != NULL ) && ( pPrevKey == NULL ) )
	{
		pKey->SetInDelta( -pKey->GetOutDelta() );
		pKey->SetInTime( pKey->GetOutTime() );
	}
}


//-----------------------------------------------------------------------------
// Compute the tangents for the curve segment between the two keys.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ComputeKeyTangentsForSegment( CDmeCurveKey *pStartKey, CDmeCurveKey *pEndKey, bool bAllowStepped ) const
{
	VPROF_BUDGET( "CDmeGraphEditorCurve::ComputeKeyTangentsForSegment", "SFM" );

	CDisableUndoScopeGuard disableUndoSG;

	if ( ( pStartKey == NULL ) || ( pEndKey == NULL ) )
		return;

	// The keys must be specified in increasing time order
	if ( pStartKey->GetTime() >= pEndKey->GetTime() )
	{
		Assert( pStartKey->GetTime() < pEndKey->GetTime() );
		return;
	}

	// The keys must be on the same component of the curve
	if ( pStartKey->GetComponent() != pEndKey->GetComponent() )
	{
		Assert( pStartKey->GetComponent() == pEndKey->GetComponent() );
		return;
	}

	int nComponent = pStartKey->GetComponent();

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return;

	CDmeLogLayer *pLogLayer = pLog->GetLayer( pLog->GetTopmostLayer() );
	if ( pLogLayer == NULL )
		return;

	DmeTime_t startTime = pStartKey->GetTime();
	DmeTime_t endTime = pEndKey->GetTime();
	int nSampleCount = pLogLayer->GetKeyCount();
	int nFirstSample = -1;
	int nEndSample = -1;

	// Find the range of the samples that are between the curve keys
	for ( int iSample = 0; iSample < nSampleCount; ++iSample )
	{
		DmeTime_t sampleTime = pLogLayer->GetKeyTime( iSample );
	
		if ( sampleTime >= endTime )
		{
			if ( nFirstSample >= 0 )
			{
				nEndSample = iSample;
			}
			break;
		}
	
		if ( ( nFirstSample == -1 ) && ( sampleTime > startTime ) )
		{
			nFirstSample = iSample;
		}
	}
	
	// Construct a list of the sample points on the log between the time of the start key and the 
	// end key. The time values are converted to floating point and are relative to the time of 
	// the start key to preserve precision.
	int nNumSegmentSamples = MAX( 0, nEndSample - nFirstSample );
	CUtlVector< Vector2D > samplePoints( 0, nNumSegmentSamples + 2 );

	// Add the sample for the start key.
	float flKeyValue = pLog->GetComponent( startTime, nComponent );
	Vector2D samplePoint;
	samplePoint.x = 0;
	samplePoint.y = flKeyValue;
	samplePoints.AddToTail( samplePoint );


	// Check the samples to determine if the key should be stepped. A key will be 
	// set as stepped when all samples between it and the next key are of the same 
	// value and there is sample value immediately proceeding the next key. 
	const float flStepTolerance = 0.001f;
	bool bIsStepped = false;
	if ( bAllowStepped && ( nEndSample > 0 ) )
	{		
		// Even though a stepped key will place a sample at endTime - 1, we allow up 
		// 10 so that a re-timing operation won't break the detection.
		DmeTime_t lastSampleTime = pLogLayer->GetKeyTime( nEndSample - 1 );
		if ( lastSampleTime >= ( endTime - DmeTime_t( 10 ) ) )
		{
			float flLastSampleValue = pLog->GetComponent( lastSampleTime, nComponent );
			float flEndSampleValue = pLog->GetComponent( endTime, nComponent );
			if ( fabs( flEndSampleValue - flLastSampleValue ) > flStepTolerance )
			{
				bIsStepped = true;
			}
		}
	}


	// Add the samples between the times of the start and end key.
	for ( int iSample = nFirstSample; iSample < nEndSample; ++iSample )
	{
		DmeTime_t sampleTime = pLogLayer->GetKeyTime( iSample );
		
		samplePoint.x = ( sampleTime - startTime ).GetTenthsOfMS();
		samplePoint.y = pLog->GetComponent( sampleTime, nComponent );

		if ( fabs( samplePoint.y - flKeyValue ) > flStepTolerance )
		{
			bIsStepped = false;
		}

		samplePoints.AddToTail( samplePoint );
	}

	// Add the sample for the end key
	samplePoint.x = ( endTime - startTime ).GetTenthsOfMS();
	samplePoint.y = pLog->GetComponent( endTime, nComponent );
	samplePoints.AddToTail( samplePoint );


	if ( bIsStepped )
	{
		DmeTime_t tangentTime = ( endTime - startTime ) / 3.0f;
		pStartKey->SetStepped( true );
		pStartKey->SetOutDelta( 0.0f );
		pStartKey->SetOutTime( tangentTime );
		pEndKey->SetInDelta( 0.0f );
		pEndKey->SetInTime( tangentTime );
		return;
	}


	int nNumSamplePoints = samplePoints.Count();

	// Find the min and max value of the sample points
	float flMinValue = samplePoints[ 0 ].y;
	float flMaxValue = samplePoints[ 0 ].y;

	for ( int iPoint = 1; iPoint < nNumSamplePoints; ++iPoint )
	{
		float flValue = samplePoints[ iPoint ].y;
		flMinValue = MIN( flMinValue, flValue );
		flMaxValue = MAX( flMaxValue, flValue );
	}

	if ( ( flMaxValue - flMinValue ) < 1.0f )
	{
		float flMidValue = ( flMaxValue + flMinValue ) * 0.5f;
		flMaxValue = flMidValue + 0.5f;
		flMinValue = flMidValue - 0.5f;
	}

	// Rescale the samples so that they are in 0 to 1 range
	float flTimeRange = (endTime - startTime ).GetTenthsOfMS();
	float flValueRange = flMaxValue - flMinValue;
	for ( int iPoint = 0; iPoint < nNumSamplePoints; ++iPoint )
	{
		Vector2D &point = samplePoints[ iPoint ];
		point.x = point.x / flTimeRange;
		point.y = ( point.y - flMinValue ) / flValueRange;
	}

	
	// Construct a cubic Bezier curve that is the best fit to the sample values, the control points
	// of this curve will be used define the position of the tangent handles for the provided keys.
	CUtlVector< float > pointParams;
	CCubicBezierCurve< Vector2D > curveSegment;
	pointParams.SetSize( nNumSamplePoints );
	curveSegment.FitToPoints( samplePoints.Base(), pointParams.Base(), nNumSamplePoints, 50, 0.001f );

	// Update the out tangent value and time for the starting key
	Vector2D startOutPoint = curveSegment.ControlPoint( 1 );


	float flStartOutDelta = ( ( startOutPoint.y * flValueRange ) + flMinValue ) - pStartKey->GetValue();
	DmeTime_t startOutTime = DmeTime_t( ( int )( startOutPoint.x * flTimeRange ) );
	startOutTime = MAX( startOutTime, DMETIME_MINDELTA );
	pStartKey->SetOutDelta( flStartOutDelta );
	pStartKey->SetOutTime( startOutTime );

	// Update the in tangent value and time for the ending key. Note that the times of the control 
	// points are relative to the start key time, so the in time delta must be converted to be 
	// relative to the time of the end key. Because the times for the tangents are stored as 
	// absolute deltas, this means that conversion done by simply calculating the x distance of the
	// 3rd control point from the end key.
	Vector2D endInPoint = curveSegment.ControlPoint( 2 );
	float flEndInDelta = ( ( endInPoint.y * flValueRange ) + flMinValue ) - pEndKey->GetValue();
	DmeTime_t endInTime = ( ( pEndKey->GetTime() - pStartKey->GetTime() ) - DmeTime_t( ( int )( endInPoint.x * flTimeRange ) ) );
	endInTime = MAX( endInTime, DMETIME_MINDELTA );
	pEndKey->SetInDelta( flEndInDelta );
	pEndKey->SetInTime( endInTime );
}


//-----------------------------------------------------------------------------
// Build the keys from the log bookmarks
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::BuildKeysFromLog( DmeFramerate_t framerate, bool bFrameSnap, const DmeClipStack_t &clipStack )
{
	VPROF_BUDGET( "CDmeGraphEditorCurve::BuildKeysFromLog", "SFM" );

	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;
	
	CDmeLog *pLog = pChannel->GetLog();
	CDmeLog *pEditLog = m_EditLog;
	if ( ( pLog == NULL ) || ( pEditLog == NULL ) )
		return;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	// Construct the clipstack from global time to local time
	DmeClipStack_t localClipStack;
	localClipStack = clipStack;
	localClipStack.AddClipToTail( pChannelsClip );

	// Create a key for each bookmark on each visible component of the log.
	int nComponents = pLog->GetNumBookmarkComponents();

	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{	
		// Remove all of the keys from from the current key list
		m_KeyList[ iComp ].RemoveAll();

		int nBookmarks = pLog->GetNumBookmarks( iComp );
		m_KeyList[ iComp ].EnsureCapacity( nBookmarks );		

		for ( int iBookmark = 0; iBookmark < nBookmarks; ++iBookmark )
		{
			DmeTime_t time = pLog->GetBookmarkTime( iBookmark, iComp );
			float flValue = pEditLog->GetComponent( time, iComp );

			if ( bFrameSnap )
			{
				DmeTime_t globalTime = localClipStack.FromChildMediaTime( time, false );
				DmeTime_t snappedGlobalTime = globalTime.TimeAtCurrentFrame( framerate, ROUND_NEAREST );
				DmeTime_t newTime = localClipStack.ToChildMediaTime( snappedGlobalTime, false );
				if ( newTime != time )
				{
					pLog->RemoveBookmark( time, iComp );
					pLog->AddBookmark( newTime, iComp );
					time = newTime;
				}
			}

			CreateKey( time, flValue, iComp, true );
		}	
	}
}


//-----------------------------------------------------------------------------
// Update the log bookmarks to match the keys 
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::UpdateLogBookmarks() const
{	
	VPROF_BUDGET( "CDmeGraphEditorCurve::UpdateLogBookmarks", "SFM" );

	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;

	CDmeLog *pLog = pChannel->GetLog();
	if ( pLog == NULL )
		return;

	int nComponents = pLog->GetNumBookmarkComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{		
		if ( IsComponentVisible( iComp ) == false )
			continue;
		
		int nNumKeys = m_KeyList[ iComp ].Count();

		// Determine if the there is any change in the bookmarks
		int nNumBookmarks = pLog->GetNumBookmarks( iComp );
		if ( nNumBookmarks == nNumKeys )
		{
			bool bBookmarksDiffer = false;
			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				const CDmeCurveKey *pKey = m_KeyList[ iComp ][ iKey ];
				if ( ( pKey == NULL ) || ( pKey->GetTime() != pLog->GetBookmarkTime( iKey, iComp ) ) )
				{
					bBookmarksDiffer = true;
					break;
				}
			}
			
			// If there is no change skip updating the times
			if ( !bBookmarksDiffer )
				continue;
		}
		

		// Construct a list of the new times
		CUtlVector< DmeTime_t > bookmarkTimes( 0, nNumKeys );
		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			const CDmeCurveKey *pKey = m_KeyList[ iComp ][ iKey ];
			if ( pKey )
			{
				bookmarkTimes.AddToTail( pKey->GetTime() );
			}
		}

		// Update the bookmark times on the log
		pLog->SetAllBookmarks( iComp, bookmarkTimes );
	}
}


//-----------------------------------------------------------------------------
// Set the tangents for the key to be the specified type
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SetKeyTangents( CDmeCurveKey *pKey, TangentOperation_t tangentType, bool bRespectSelection, float flUnitsPerSecond ) const
{
	CDmeCurveKey *pPreviousKey = NULL;
	CDmeCurveKey *pNextKey = NULL;

	int nKeyIndex = FindKeyNeighbors( pKey, pPreviousKey, pNextKey );

	// Do nothing if key was not found, it may not belong to this curve.
	if ( nKeyIndex < 0 )
		return;

	pKey->StoreCurrentValues();

	bool bSetIn = ( pKey->InMultiSelected() || !bRespectSelection );
	bool bSetOut = ( pKey->OutMultiSelected() || !bRespectSelection );

	switch ( tangentType )
	{
		case TANGENTS_FLAT:
			pKey->SetTangentsFlat( pPreviousKey, pNextKey, bSetIn, bSetOut );
			break;
		case TANGENTS_LINEAR:
			pKey->SetTangentsLinear( pPreviousKey, pNextKey, bSetIn, bSetOut );
			break;
		case TANGENTS_SPLINE:
			pKey->SetTangentsSpline( pPreviousKey, pNextKey, bSetIn, bSetOut );
			break;
		case TANGENTS_UNIFIED:
			pKey->SetTangentsUnified( flUnitsPerSecond, bSetIn, bSetOut );
			break;
		case TANGENTS_ISOMETRIC:
			pKey->SetTangentsIsometric( flUnitsPerSecond, bSetIn, bSetOut );
			break;
		case TANGENTS_STEP:
			pKey->SetStepped( true );
			break;
		case TANGENTS_WEIGHTED:
			pKey->SetWeighted( true, pPreviousKey, pNextKey );
			break;
		case TANGENTS_UNWEIGHTED:
			pKey->SetWeighted( false, pPreviousKey, pNextKey );
			break;
		default:
			break;
	}
}


//-----------------------------------------------------------------------------
// Add keys to the curve at the specified time for the specified components or
// for the currently active currently active components if -1 is specified for
// the nComponentFlags parameter.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::AddKeysAtTime( DmeTime_t time, LogComponents_t nComponentFlags, bool bComputeTangents, AddKeyMode_t addMode, bool bVisibleOnly )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return;

	int nComponents = pLog->GetNumBookmarkComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{
		bool bAddToComponent = ( ( nComponentFlags & ( 1 << iComp ) ) != 0 );
		if ( bVisibleOnly && bAddToComponent )
		{
			bAddToComponent = IsComponentVisible( iComp );
		}

		if ( bAddToComponent )
		{
			int nKeyIndex = FindKeyAtLocalTime( localTime, iComp );
			CDmeCurveKey *pCurveKey = NULL;

			if ( nKeyIndex < 0 )
			{
				float flValue = pLog->GetComponent( localTime, iComp );
				pCurveKey = CreateKey( localTime, flValue, iComp, true  );
				
				if ( ( pCurveKey != NULL ) && ( addMode == ADD_KEYS_STEPPED ) )
				{
					pCurveKey->SetStepped( true );
				}
			}
			else
			{
				pCurveKey = GetKey( nKeyIndex, iComp );
			}

			if ( ( pCurveKey != NULL ) && ( bComputeTangents ) )
			{
				ComputeTangentsForKey( pCurveKey, addMode != ADD_KEYS_INTERPOLATE );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Remove all of the keys from the visible components at the specified time.
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::RemoveKeysAtTime( DmeTime_t time )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return false;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	bool bHadKeyAtTime = false;

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return false;

	int nComponents = pLog->GetNumBookmarkComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{
		if ( IsComponentVisible( iComp ) )
		{
			int nKeyIndex = FindKeyAtLocalTime( localTime, iComp );
			if ( nKeyIndex >= 0)
			{
				RemoveKey( nKeyIndex, iComp );
				bHadKeyAtTime = true;
			}
		}
	}

	return bHadKeyAtTime;
}


//-----------------------------------------------------------------------------
// Add a key to the curve at the specified time on the specified component
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::AddKeyAtTime( DmeTime_t time, int nComponent, bool bRecomputeNeigbors )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return;

	int nNumComponents = pLog->GetNumBookmarkComponents();
	if ( nComponent < nNumComponents )
	{
		if ( FindKeyAtLocalTime( localTime, nComponent ) < 0 )
		{
			float flValue = pLog->GetComponent( localTime, nComponent );
			CreateKey( localTime, flValue, nComponent, bRecomputeNeigbors );
		}
	}
}



//-----------------------------------------------------------------------------
// Set the value of the key at the specified time or create a new key at the 
// time with the specified value
//-----------------------------------------------------------------------------
CDmeCurveKey *CDmeGraphEditorCurve::SetKeyAtTime( DmeTime_t time, int nComponent, float flValue )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return NULL;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	CDmeCurveKey *pKey = NULL;

	// See if there is already a key at the specified time
	int nKeyIndex = FindKeyAtLocalTime( localTime, nComponent );
	if ( nKeyIndex >= 0 )
	{
		pKey = GetKey( nKeyIndex, nComponent );
		pKey->StoreCurrentValues();
	}

	if ( pKey == NULL )
	{
		pKey = CreateKey( localTime, flValue, nComponent, false );
	}

	// Set the key value and mark it as dirty so that both the proceeding 
	// curve segment and the following curve segment are updated.
	if ( pKey != NULL )
	{	
		pKey->SetValue( flValue );
		pKey->SetKeyInDirty();
		pKey->SetKeyOutDirty();
	}

	return pKey;
}


//-----------------------------------------------------------------------------
// Set the position value of the key at the specified time or create a new key 
// at the time with the specified value
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SetKeyAtTime( DmeTime_t time, LogComponents_t nComponentFlags, const Vector &position )
{
	if ( nComponentFlags & LOG_COMPONENTS_X )
	{
		SetKeyAtTime( time, 0, position.x );
	}
	if ( nComponentFlags & LOG_COMPONENTS_Y )
	{
		SetKeyAtTime( time, 1, position.y );
	}
	if ( nComponentFlags & LOG_COMPONENTS_Z )
	{
		SetKeyAtTime( time, 2, position.z );
	}
}


//-----------------------------------------------------------------------------
// Set the position value of the key at the specified time or create a new key 
// at the time with the specified value
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SetKeyAtTime( DmeTime_t time, LogComponents_t nComponentFlags, const Quaternion &orientation )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return;

	DmAttributeType_t dataType = pEditLog->GetDataType();
	if ( dataType != AT_VECTOR3 )
		return;
	
	CDmeTypedLog< Vector > *pEulerLog = CastElement< CDmeTypedLog< Vector > >( pEditLog );
	if ( pEulerLog == NULL )
		return;


	// Get the old rotation value at the specified time from the edit log.
	Vector degRotation = pEulerLog->GetValue( localTime );

	// The log stores the rotations as degrees, convert them to radians for 
	// use a base value in the conversion process. This base value is use 
	// to allow rotations of multiple revolutions in the final result.
	Vector absRotation;
	absRotation.x = DEG2RAD( degRotation.x );
	absRotation.y = DEG2RAD( degRotation.y );
	absRotation.z = DEG2RAD( degRotation.z );

	// Compute the rotation value which is just the relative rotation within the 
	// -2PI to 2PI range. This is used by the conversion process to compute delta values.
	static const float twoPI = M_PI_F * 2.0f;
	Vector rotation;
	rotation.x = absRotation.x - ( floor( absRotation.x / twoPI ) * twoPI );
	rotation.y = absRotation.y - ( floor( absRotation.y / twoPI ) * twoPI );
	rotation.z = absRotation.z - ( floor( absRotation.z / twoPI ) * twoPI );

	// Convert the provided quaternion orientation to a euler rotation 
	QuaternionToEuler( orientation, rotation, absRotation );

	Vector euler;
	euler.x = RAD2DEG( absRotation.x );
	euler.y = RAD2DEG( absRotation.y );
	euler.z = RAD2DEG( absRotation.z );

	SetKeyAtTime( time, 0, euler.x );
	SetKeyAtTime( time, 1, euler.y );
	SetKeyAtTime( time, 2, euler.z );
}


//-----------------------------------------------------------------------------
// Set the position value of the key at the specified time or create a new key 
// at the time with the specified value
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SetKeyAtTime( DmeTime_t time, LogComponents_t nComponentFlags, const CDmAttribute *pAttr )
{
	if ( pAttr == NULL )	
		return;

	DmAttributeType_t attributeType = pAttr->GetType();
		
	switch( attributeType )
	{
		case AT_FLOAT:
			SetKeyAtTime( time, 0, pAttr->GetValue< float >() );
			break;
		case AT_VECTOR3:
			SetKeyAtTime( time, nComponentFlags, pAttr->GetValue< Vector >() );
			break;
		case AT_QUATERNION:
			SetKeyAtTime( time, nComponentFlags, pAttr->GetValue< Quaternion >() );
			break;
		default:
			break;
	}
}


//-----------------------------------------------------------------------------
// Remove a key from the specified component of the curve at the specified time
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::RemoveKeyAtTime( DmeTime_t time, int nComponent )
{
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return false;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( time, false );

	bool bHadKeyAtTime = false;

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return false;

	int nNumComponents = pLog->GetNumBookmarkComponents();
	if ( nComponent < nNumComponents )
	{
		int nKeyIndex = FindKeyAtLocalTime( localTime, nComponent );
		if ( nKeyIndex >= 0)
		{
			RemoveKey( nKeyIndex, nComponent );
			bHadKeyAtTime = true;
		}
	}

	return bHadKeyAtTime;
}


//-----------------------------------------------------------------------------
// Find the keys within the specified time range
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::FindKeysInTimeRange( CUtlVector< CDmeCurveKey * > &keyList, DmeTime_t startTime, DmeTime_t endTime, int nComponent )
{	
	VPROF_BUDGET( "CDmeGraphEditorCurve::FindKeysInTimeRange", "SFM" );

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	int nNumComponents = pLog->GetNumBookmarkComponents();
	if ( nComponent < nNumComponents )
	{
		DmeTime_t localStartTime = ( startTime == DMETIME_MINTIME ) ? DMETIME_MINTIME : pChannelsClip->ToChildMediaTime( startTime, false );
		DmeTime_t localEndTime = ( endTime == DMETIME_MAXTIME ) ? DMETIME_MAXTIME : pChannelsClip->ToChildMediaTime( endTime, false );
		
		CDmaElementArray< CDmeCurveKey > &keyArray = m_KeyList[ nComponent ];
		int nNumKeys = keyArray.Count();

		keyList.EnsureCapacity( keyList.Count() + nNumKeys );

		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			CDmeCurveKey *pKey = keyArray[ iKey ];
			DmeTime_t keyTime = pKey->GetTime();
			if ( keyTime < localStartTime )
				continue;

			if ( keyTime > localEndTime )
				break;

			keyList.AddToTail( pKey );
		}
	}
}


//-----------------------------------------------------------------------------
// Offset the specified keys by the specified about of time
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::OffsetKeyTimes( const CUtlVector< CDmeCurveKey * > &keyList, DmeTime_t timeDelta )
{
	// Store the current key ordering before changes are made so that in offset 
	// mode the old curve can be used to compute the initial sample offsets.
	StoreCurrentKeyList();

	if ( timeDelta == DMETIME_ZERO )
		return;

	int nNumKeys = keyList.Count();

	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{	
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;

		DmeTime_t currentTime = pKey->GetTime();
		DmeTime_t targetTime = currentTime + timeDelta;
		pKey->SetTime( targetTime );

		// Set the neighboring keys dirty so that if the key is move beyond either 
		// neighbor the segment between the two neighbors will be updated correctly.
		CDmeCurveKey *pPrevKey = NULL;
		CDmeCurveKey *pNextKey = NULL;
		FindKeyNeighbors( pKey, pPrevKey, pNextKey );
		if ( pPrevKey )
		{
			pPrevKey->SetKeyOutDirty();
		}
		if ( pNextKey ) 
		{
			pNextKey->SetKeyInDirty();
		}

		// Set both int and out of the key dirty as curve segment to either
		// side of the key will need to be updated due to the value change.
		pKey->SetKeyInDirty();
		pKey->SetKeyOutDirty();
	}

	// Since the times of the keys may have changed such that they are
	// no longer in order, re-sort the keys so that they are in order.
	FixupKeyList( keyList );

}


//-----------------------------------------------------------------------------
// Utility to compute the result of applying a move to an unweighted key. For
// an unweighted key we want the movement to be applied to the display position
// instead of the the actual end point of the tangent.
//-----------------------------------------------------------------------------
void ApplyMoveUnweighted( DmeTime_t &newTime, float &flNewValue, DmeTime_t timeDelta, float flValueDelta, 
						  DmeTime_t &currentTime, float flCurrentValue, float flTimeScale, float flValueScale )
{
	// Convert the vector into pixels, and then compute the display vector 
	// as a vector of a constant length in the direction of the original vector.
	Vector2D vDir( currentTime.GetTenthsOfMS() / flTimeScale, flCurrentValue / flValueScale );
	vDir.NormalizeInPlace();
	Vector2D vDisplay = vDir * CDmeCurveKey::GetUnweightedDisplayLength();

	// Now convert the display vector back to values and apply the offsets
	newTime = DmeTime_t( int( vDisplay.x * flTimeScale ) ) + timeDelta;
	flNewValue = ( vDisplay.y * flValueScale ) + flValueDelta;
}


//-----------------------------------------------------------------------------
// Move the specified key by the specified amount
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::MoveKeys( const CUtlVector< CDmeCurveKey * > &keyList, DmeTime_t timeDelta, float flValueDelta, 
									 const DmeClipStack_t &localTimeClipStack, DmeFramerate_t framerate, float flValueScale, 
									 float timeScale, DmeTime_t cursorTime, bool bFrameSnap, bool bUnifiedTangents )
{
	// Store the current key ordering before changes are made so that in offset 
	// mode the old curve can be used to compute the initial sample offsets.
	StoreCurrentKeyList();

	int nNumKeys = keyList.Count();

	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{	
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;
		
		CDmeCurveKey *pPrevKey = NULL;
		CDmeCurveKey *pNextKey = NULL;
		FindKeyNeighbors( pKey, pPrevKey, pNextKey );

		bool bInSelected = pKey->InTangentSelected();
		bool bOutSelected = pKey->OutTangentSelected();

		// The key will only be moved if neither tangent is selected
		if ( ( !bInSelected ) && ( !bOutSelected ) )
		{
			// Calculate and set the new value of the key
			float flCurrentValue = pKey->GetValue();
			float flNewValue = flCurrentValue + flValueDelta;
			pKey->SetValue( flNewValue );

			if ( timeDelta != DMETIME_ZERO )
			{
				DmeTime_t currentTime = pKey->GetTime();
				DmeTime_t targetTime = currentTime + timeDelta;
			
				if ( bFrameSnap )
				{
					CDmeChannelsClip *pChannelsClip = GetChannelsClip();

					DmeTime_t shotTime = pChannelsClip->FromChildMediaTime( targetTime, false );
					DmeTime_t globalTime = localTimeClipStack.FromChildMediaTime( shotTime, false );
					DmeTime_t snapGlobalTime = globalTime.TimeAtCurrentFrame( framerate, ROUND_NEAREST );
					targetTime = localTimeClipStack.ToChildMediaTime( snapGlobalTime, false );
					targetTime = pChannelsClip->ToChildMediaTime( targetTime, false );
				}	
				
				pKey->SetTime( targetTime );

				// Set the neighboring keys dirty so that if the key is move beyond either 
				// neighbor the segment between the two neighbors will be updated correctly.
				if ( pPrevKey )
				{
					if ( !pPrevKey->IsSelected() && ( targetTime <= pPrevKey->GetTime() ) )
					{
						pPrevKey->SetKeyOutDirty();
					}
				}

				if ( pNextKey ) 
				{
					if ( !pNextKey->IsSelected() && ( targetTime >= pNextKey->GetTime() ) )
					{
						pNextKey->SetKeyInDirty();
					}
				}
			}

			// Set both in and out of the key dirty as curve segment to either
			// side of the key will need to be updated due to the value change.
			pKey->SetKeyInDirty();
			pKey->SetKeyOutDirty();
		}

		float flCurrentInDelta = pKey->GetInDelta();
		float flCurrentOutDelta = pKey->GetOutDelta();
		DmeTime_t currentInTime = pKey->GetInTime();
		DmeTime_t currentOutTime = pKey->GetOutTime();
		Vector2D vOriginalIn( -( currentInTime.GetTenthsOfMS() / timeScale ), flCurrentInDelta / flValueScale );
		Vector2D vOriginalOut( ( currentOutTime.GetTenthsOfMS() / timeScale ), flCurrentOutDelta / flValueScale );


		// If the manipulation is unified, mark the key as not being unified, but if the 
		// manipulation is unified look at the key to determine if it should actually move
		// both handles, if the key is not unified then only one handle will be edited.
		if ( bInSelected || bOutSelected )
		{
			if ( bUnifiedTangents )
			{
				bUnifiedTangents = pKey->IsKeyUnified();
			}
			else
			{
				pKey->SetTangentsBroken();
			}
		}


		if ( bInSelected )
		{	
			// If both tangents are selected and unified use the cursor position relative 
			// to the key in order to determine which side should move with the cursor.
			if ( bOutSelected && bUnifiedTangents && ( cursorTime > pKey->GetTime() ) )
			{
				flValueDelta = -flValueDelta;
				timeDelta = -timeDelta;
			}
			
			float flNewInDelta = flCurrentInDelta + flValueDelta;
			DmeTime_t newInTime = currentInTime - timeDelta;

			if ( !pKey->IsKeyWeighted() )
			{	
				ApplyMoveUnweighted( newInTime, flNewInDelta, timeDelta, flValueDelta, -currentInTime, flCurrentInDelta, timeScale, flValueScale );
				newInTime = -newInTime;
			}

			newInTime = ( newInTime < DMETIME_MINDELTA ) ? DMETIME_MINDELTA: newInTime;

			if ( bUnifiedTangents )
			{					
				Vector2D vNewIn( -( newInTime.GetTenthsOfMS() / timeScale ), flNewInDelta / flValueScale );
				Vector2D vInDir = vNewIn;
				vInDir.NormalizeInPlace();

				float flOutLength = vOriginalOut.Length() * ( vNewIn.Length() / vOriginalIn.Length() );
				Vector2D vNewOut = -vInDir * flOutLength;
	
				DmeTime_t newOutTime( (int)( timeScale * vNewOut.x ) );
				newOutTime = ( newOutTime < DMETIME_MINDELTA ) ? DMETIME_MINDELTA : newOutTime;
				float flNewOutDelta = flValueScale * vNewOut.y;

				pKey->SetOutDelta( flNewOutDelta );
				pKey->SetOutTime( newOutTime );
				pKey->SetOutMode( TANGENT_MODE_DEFAULT );
				pKey->SetKeyOutDirty();
			}

			pKey->SetInDelta( flNewInDelta );
			pKey->SetInTime( newInTime );
			pKey->SetInMode( TANGENT_MODE_DEFAULT );
			pKey->SetKeyInDirty();
		}

		if ( bOutSelected && ( !bUnifiedTangents || !bInSelected ) )
		{
			float flNewOutDelta = flCurrentOutDelta + flValueDelta;
			DmeTime_t newOutTime = currentOutTime + timeDelta;

			if ( !pKey->IsKeyWeighted() )
			{	
				ApplyMoveUnweighted( newOutTime, flNewOutDelta, timeDelta, flValueDelta, currentOutTime, flCurrentOutDelta, timeScale, flValueScale );
			}
			
			newOutTime = ( newOutTime < DMETIME_MINDELTA ) ? DMETIME_MINDELTA : newOutTime;

			if ( bUnifiedTangents )
			{
				Vector2D vNewOut( newOutTime.GetTenthsOfMS() / timeScale, flNewOutDelta / flValueScale );
				Vector2D vOutDir = vNewOut;
				vOutDir.NormalizeInPlace();

				float flInLength = vOriginalIn.Length() * ( vNewOut.Length() / vOriginalOut.Length() );
				Vector2D vNewIn = -vOutDir * flInLength;
				
				DmeTime_t newInTime( (int)( timeScale * -vNewIn.x ) );
				newInTime = ( newInTime < DMETIME_MINDELTA ) ? DMETIME_MINDELTA : newInTime;
				float flNewInDelta = flValueScale * vNewIn.y;

				pKey->SetInDelta( flNewInDelta );
				pKey->SetInTime( newInTime );
				pKey->SetInMode( TANGENT_MODE_DEFAULT );
				pKey->SetKeyInDirty();
			}

			pKey->SetOutDelta( flNewOutDelta );
			pKey->SetOutTime( newOutTime );
			pKey->SetOutMode( TANGENT_MODE_DEFAULT );
			pKey->SetKeyOutDirty();
		}
		
		// If the key is unweighted make sure it still matches
		// the correct unweighted form after the manipulation.
		if ( !pKey->IsKeyWeighted() )
		{
			pKey->ConformUnweighted( pPrevKey, pNextKey );
		}
	}

	// Since the times of the keys may have changed such that they are
	// no longer in order, re-sort the keys so that they are in order.
	if ( timeDelta != DMETIME_ZERO )
	{
		FixupKeyList( keyList );
	}

	// Fixup the tangent handles according to their mode.
	UpdateTangentHandles();

}

//-----------------------------------------------------------------------------
// Scale the specified keys about the specified 
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ScaleKeys( const CUtlVector< CDmeCurveKey * > &keyList, float flTimeScaleFactor, float flValueScaleFactor,			
									 DmeTime_t originTime, float flOriginValue, const DmeClipStack_t &localTimeClipStack, DmeFramerate_t framerate )
{
	// Store the current key ordering before changes are made so that in offset 
	// mode the old curve can be used to compute the initial sample offsets.
	StoreCurrentKeyList();

	int nNumKeys = keyList.Count();

	// Don't bother doing anything if both of the scale 
	// factors are 1.0 since there would be no change.
	if ( ( flValueScaleFactor == 1.0f ) && ( flTimeScaleFactor == 1.0f ) )
		return;

	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{	
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;

		if ( flValueScaleFactor != 1.0f )
		{			
			float flKeyValue = pKey->GetValue();
			float flKeyNewValue = flOriginValue + ( ( flKeyValue - flOriginValue ) * flValueScaleFactor );

			pKey->SetValue( flKeyNewValue );
			pKey->SetInDelta( pKey->GetInDelta() * flValueScaleFactor );
			pKey->SetOutDelta( pKey->GetOutDelta() * flValueScaleFactor );
		}
		
		if ( flTimeScaleFactor != 1.0f )
		{	
			DmeTime_t keyTime = pKey->GetTime();
			DmeTime_t newKeyTime = originTime + ( ( keyTime - originTime ) * flTimeScaleFactor );
			DmeTime_t newInDelta  = newKeyTime - ( originTime + ( ( keyTime - originTime - pKey->GetInTime() ) * flTimeScaleFactor ) );
			DmeTime_t newOutDelta = ( originTime + ( ( keyTime - originTime + pKey->GetOutTime() ) * flTimeScaleFactor ) ) - newKeyTime;

			pKey->SetTime( newKeyTime );


			// The time deltas must remain positive, so if the scale 
			// factor is negative the in and out are actually swapped.
			if ( flTimeScaleFactor < 0.0f )
			{
				DmeTime_t tempInDelta = newInDelta;
				newInDelta = -newOutDelta;
				newOutDelta = -tempInDelta;
				float tempDelta = pKey->GetInDelta();
				pKey->SetInDelta( pKey->GetOutDelta() );
				pKey->SetOutDelta( tempDelta );
			}
		
			newInDelta = ( newInDelta < DMETIME_MINDELTA ) ? DMETIME_MINDELTA : newInDelta;
			newOutDelta = ( newOutDelta < DMETIME_MINDELTA ) ? DMETIME_MINDELTA : newOutDelta;
			pKey->SetInTime( newInDelta );
			pKey->SetOutTime( newOutDelta );


			// Set the neighboring keys dirty so that if the key is move beyond either 
			// neighbor the segment between the two neighbors will be updated correctly.
			CDmeCurveKey *pPrevKey = NULL;
			CDmeCurveKey *pNextKey = NULL;
			FindKeyNeighbors( pKey, pPrevKey, pNextKey );
			if ( pPrevKey )
			{
				if ( !pPrevKey->IsSelected() && ( newKeyTime < pPrevKey->GetTime() ) )
				{
					pPrevKey->SetKeyOutDirty();
				}
			}
			if ( pNextKey ) 
			{
				if ( !pNextKey->IsSelected() && ( newKeyTime > pNextKey->GetTime() ) )
				{
					pNextKey->SetKeyInDirty();
				}
			}
		}

		// Set both in and out of the key dirty as curve segment to either
		// side of the key will need to be updated due to the value change.
		pKey->SetKeyInDirty();
		pKey->SetKeyOutDirty();
	}

	// Since the times of the keys may have changed such that they are
	// no longer in order, re-sort the keys so that they are in order.
	if ( flTimeScaleFactor != 1.0f )
	{
		FixupKeyList( keyList );
	}

	// Fixup the tangent handles according to their mode.
	UpdateTangentHandles();
}


//-----------------------------------------------------------------------------
// Blend the specified keys toward the provided value using the specified blend
// factor
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::BlendKeys( const CUtlVector< CDmeCurveKey * > &keyList, Vector4D targetValue, DmAttributeType_t targetValueType, float flBlendFactor )
{

	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;

	const CDmeLog *pLog = pChannel->GetLog();
	if ( pLog == NULL )
		return;

	// If the target value is provided as a quaternion convert it 
	if ( targetValueType == AT_QUATERNION )
	{
		Quaternion orient( targetValue.x, targetValue.y, targetValue.z, targetValue.w );
		Vector rotation = vec3_origin;
		Vector absRotation = vec3_origin;
		QuaternionToEuler( orient, rotation, absRotation );
		targetValue = Vector4D(  RAD2DEG( rotation.x ),  RAD2DEG( rotation.y ), RAD2DEG( rotation.z ), 0 );
	}

	// Clamp the blend factor to the 0.0 to 1.0 range
	flBlendFactor = MAX( MIN( flBlendFactor, 1.0f ), 0.0f );
	float flSrcBlendFactor = ( 1.0f - flBlendFactor );

	// Iterate over the specified set of keys and blend value of each key toward the target value by the 
	// specified amount. Note that the tangents of the key are adjusted as well such when the blend factor 
	// is 1.0 the key will not only have a value equal to the target value but will have flat tangents. This 
	// is desirable so that if a series of keys are blended to a target value they will actually form a flat line.
	int nNumKeys = keyList.Count();
	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{	
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;

		// Save the current value of the key for any operation 
		// which want to perform delta calculations.
		pKey->StoreCurrentValues();

		// Get the component of the target value corresponding to the component of the key, this allows all different 
		// types of curves to be handled here since they are all split into floating point component curves anyway.
		int nComponent = pKey->GetComponent();
		float flTargetValue = targetValue[ nComponent ];
		float flValue = pKey->GetValue();

		// Interpolate the get value and tangent delta, note that the tangent values are relative so 
		// we are interpolating with 0 and can therefore just leave out the target value term.
		float flNewValue = ( flValue * flSrcBlendFactor ) + ( flTargetValue * flBlendFactor );
		float flNewInDelta = ( pKey->GetInDelta() * flSrcBlendFactor );
		float flNewOutDelta = ( pKey->GetOutDelta() * flSrcBlendFactor );
		pKey->SetValue( flNewValue );
		pKey->SetInDelta( flNewInDelta );
		pKey->SetOutDelta( flNewOutDelta );
	
		// Set both in and out of the key dirty as curve segment to either
		// side of the key will need to be updated due to the value change.
		pKey->SetKeyInDirty();
		pKey->SetKeyOutDirty();
	}
}


//-----------------------------------------------------------------------------
// Blend the specified keys toward the value at the specified time using the 
// specified blend factor
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::BlendKeys( const CUtlVector< CDmeCurveKey * > &keyList, DmeTime_t targetValueTime, float flBlendFactor )
{
	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	Vector4D targetValue( 0, 0, 0, 0 );
	DmeTime_t localTargetTime = pChannelsClip->ToChildMediaTime( targetValueTime, false );

	DmAttributeType_t logType = pEditLog->GetDataType();
	if ( logType == AT_VECTOR3 )
	{
		CDmeTypedLog< Vector > *pVectorLog = CastElement< CDmeTypedLog< Vector > >( pEditLog );
		if ( pVectorLog )
		{
			Vector vecValue = pVectorLog->GetValue( localTargetTime );
			targetValue = Vector4D( vecValue.x, vecValue.y, vecValue.z, 0 );
		}
	}
	else if ( logType == AT_FLOAT )
	{
		CDmeTypedLog< float > *pFloatLog = CastElement< CDmeTypedLog< float > >( pEditLog );
		if ( pFloatLog )
		{
			float flValue = pFloatLog->GetValue( localTargetTime );
			targetValue.x = flValue;
		}
	}
	else
	{
		Assert( !"Log type not supported for curve editing" );
	}

	BlendKeys( keyList, targetValue, logType, flBlendFactor );
}


//-----------------------------------------------------------------------------
// Delete the specified keys from the curve
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::DeleteKeys( const CUtlVector< CDmeCurveKey * > &keyList )
{	
	// Store the current key ordering before changes are made so that in offset 
	// mode the old curve can be used to compute the initial sample offsets.
	StoreCurrentKeyList();

	int nNumKeys = keyList.Count();

	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{	
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;

		CDmeCurveKey *pNextKey = NULL;
		CDmeCurveKey *pPrevKey = NULL;
		int nKeyIndex = FindKeyNeighbors( pKey, pPrevKey, pNextKey );

		if ( nKeyIndex >= 0 )
		{
			m_KeyList[ pKey->GetComponent() ].Remove( nKeyIndex );
			if ( pPrevKey )
			{
				pPrevKey->SetKeyOutDirty();
			}
			if ( pNextKey ) 
			{
				pNextKey->SetKeyInDirty();
			}
		}
	}	
}


//-----------------------------------------------------------------------------
// Update the tangent handles of keys based on the current mode
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::UpdateTangentHandles()
{
	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;

	const CDmeLog *pLog = pChannel->GetLog();

	int nComponents = pLog->GetNumBookmarkComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{
		CDmaElementArray< CDmeCurveKey > &keyList = m_KeyList[ iComp ];

		int nKeys = keyList.Count();
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = keyList[ iKey ];			
			CDmeCurveKey *pPrevKey = ( iKey > 0 ) ? keyList[ iKey - 1 ] : NULL;
			CDmeCurveKey *pNextKey = ( ( iKey + 1 ) < nKeys ) ? keyList[ iKey + 1 ] : NULL;

			bool bSetIn = pKey->IsDirty() || ( pPrevKey && pPrevKey->IsDirty() );
			bool bSetOut = pKey->IsDirty() || ( pNextKey && pNextKey->IsDirty() );
			if ( !bSetIn && !bSetOut )
				continue;

			KeyTangentMode_t inMode = pKey->GetInMode();
			KeyTangentMode_t outMode = pKey->GetOutMode();

			bool bSplineIn = bSetIn && ( inMode == TANGENT_MODE_SPLINE );
			bool bSplineOut = bSetOut && ( outMode == TANGENT_MODE_SPLINE );
			if ( bSplineIn || bSplineOut )
			{
				pKey->SetTangentsSpline( pPrevKey, pNextKey, bSplineIn, bSplineOut );
			}

			bool bLinearIn = bSetIn && ( inMode == TANGENT_MODE_LINEAR );
			bool bLinearOut = bSetOut && ( outMode == TANGENT_MODE_LINEAR );
			if ( bLinearIn || bLinearOut )
			{
				pKey->SetTangentsLinear( pPrevKey, pNextKey, bLinearIn, bLinearOut );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Update the key list so that all keys are valid and in order. 
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::FixupKeyList( const CUtlVector< CDmeCurveKey * > &editKeyList )
{	
	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;

	const CDmeLog *pLog = pChannel->GetLog();

	int nComponents = pLog->GetNumBookmarkComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{
		CDmaElementArray< CDmeCurveKey > &keyList = m_KeyList[ iComp ];

		int nKeys = keyList.Count();
		CUtlVector< CDmeCurveKey * > sortedList;
		sortedList.SetCount( nKeys );

		// Copy the keys into the temporary sorted list
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			sortedList[ iKey ] = keyList[ iKey ];
		}

		// Sort the keys by time
		sortedList.Sort( CDmeCurveKey::SortFunc );
		
		// Make sure the neighbors of all of the keys being edited are fully initialized.
		// This is required when a key being edited is moved past another key, thus 
		// gaining new neighbors which may not have been initialized yet.
		int nNumEditKeys = editKeyList.Count();

		for ( int iEditKey = 0; iEditKey < nNumEditKeys; ++iEditKey )
		{
			CDmeCurveKey *pEditKey = editKeyList[ iEditKey ];
			if ( pEditKey->GetComponent() != iComp )
				continue;
		
			CDmeCurveKey *pPrevKey = NULL;
			CDmeCurveKey *pNextKey = NULL;

			// Find the key in the sorted list and find its neighbors
			for ( int iSortedKey = 0; iSortedKey < nKeys; ++iSortedKey )
			{
				CDmeCurveKey *pSortedKey = sortedList[ iSortedKey ];
				if ( pSortedKey == pEditKey )
				{
					pPrevKey = ( iSortedKey > 0 ) ? sortedList[ iSortedKey - 1 ] : NULL;
					pNextKey = ( ( iSortedKey + 1 ) < nKeys ) ? sortedList[ iSortedKey + 1 ] : NULL;
					break;
				}
			}

			if ( pPrevKey )
			{
				if ( pPrevKey->IsOutTangentValid() == false )
				{
					CDmeCurveKey *pPrevPrev = NULL;
					CDmeCurveKey *pPrevNext = NULL;
					FindKeyNeighbors( pPrevKey, pPrevPrev, pPrevNext );
					if ( pPrevNext )
					{
						ComputeKeyTangentsForSegment( pPrevKey, pPrevNext, true );						
					}
					else if ( pPrevPrev->IsInTangentValid() )
					{
						// If the key has no next key ( at the end of the curve ),
						// just make the out tangent align with the in tangent.
						pPrevKey->SetOutTime( pPrevKey->GetInTime() );
						pPrevKey->SetOutDelta( -pPrevKey->GetInDelta() );
					}

				}
			}

			if ( pNextKey )
			{
				if ( pNextKey->IsInTangentValid() == false )
				{
					CDmeCurveKey *pNextPrev = NULL;
					CDmeCurveKey *pNextNext = NULL;
					FindKeyNeighbors( pNextKey, pNextPrev, pNextNext );
					if ( pNextPrev )
					{
						ComputeKeyTangentsForSegment( pNextPrev, pNextKey, true );
					}
					else if ( pNextKey->IsOutTangentValid() )
					{
						// If the key has no previous key ( at the start of the curve ),
						// just make the in tangent align with the out tangent.
						pNextKey->SetInTime( pNextKey->GetOutTime() );
						pNextKey->SetInDelta( -pNextKey->GetOutDelta() );
					}
				}
			}
		}


		// Update the stored array of keys
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = sortedList[ iKey ];

			if ( iKey > 0 )
			{
				CDmeCurveKey *pPrevKey = sortedList[ iKey - 1 ];
				if ( pKey->GetTime() == pPrevKey->GetTime() )
				{
					pKey->SetTime( pPrevKey->GetTime() + DMETIME_MINDELTA );
				}
			}
			keyList.Set( iKey, pKey );
		}		

		// Make sure any unweighted keys conform the the proper form
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = keyList[ iKey ];			
			CDmeCurveKey *pPrevKey = ( iKey > 0 ) ? keyList[ iKey - 1 ] : NULL;
			CDmeCurveKey *pNextKey = ( ( iKey + 1 ) < nKeys ) ? keyList[ iKey + 1 ] : NULL;

			if ( !pKey->IsKeyWeighted() )
			{
				pKey->ConformUnweighted( pPrevKey, pNextKey );
			}
		}
	}


}


//-----------------------------------------------------------------------------
// Make sure all of the keys are in order, but make no other changes to the keys
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SortKeyList()
{	
	CDmeChannel *pChannel = m_Channel.GetElement();
	if ( pChannel == NULL )
		return;

	const CDmeLog *pLog = pChannel->GetLog();
	int nComponents = pLog->GetNumBookmarkComponents();

	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{
		CDmaElementArray< CDmeCurveKey > &keyList = m_KeyList[ iComp ];

		int nKeys = keyList.Count();
		CUtlVector< CDmeCurveKey * > sortedList;
		sortedList.SetCount( nKeys );

		// Copy the keys into the temporary sorted list
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			sortedList[ iKey ] = keyList[ iKey ];
		}

		// Sort the keys by time
		sortedList.Sort( CDmeCurveKey::SortFunc );

		// Update the stored array of keys
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = sortedList[ iKey ];
			keyList.Set( iKey, pKey );
		}	
	}

}


//-----------------------------------------------------------------------------
// Make a copy of the current key list so that it may be used to compare the 
// key ordering after changes have been made
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::StoreCurrentKeyList()
{
	for ( int iComp = 0; iComp < MAX_COMPONENTS; ++iComp )
	{		
		CDmaElementArray< CDmeCurveKey > &compKeyList = m_KeyList[ iComp ];
		CUtlVector< CDmeCurveKey * > &compOldKeyList = m_OldKeyList[ iComp ];
		int nNumKeys = compKeyList.Count();
		compOldKeyList.SetCount( nNumKeys );
		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			CDmeCurveKey *pKey = compKeyList[ iKey ];
			pKey->StoreCurrentValues();
			compOldKeyList[ iKey ] = pKey;
		}
	}
}


//-----------------------------------------------------------------------------
// Clear the copy of the stored key list
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ClearCachedKeyList()
{
	for ( int iComp = 0; iComp < MAX_COMPONENTS; ++iComp )
	{
		m_OldKeyList[ iComp ].RemoveAll();
	}
}

//-----------------------------------------------------------------------------
// Update the edit layer for changes to the specified keys
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::UpdateEditLayer( DmeFramerate_t framerate, const DmeClipStack_t &graphClipstack, bool bEditLayerUndoable, bool bOffsetMode )
{
	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return;

	DmAttributeType_t dataType = pEditLog->GetDataType();

	switch ( dataType )
	{
		case AT_VECTOR3:
			UpdateEditLayer( CastElement< CDmeTypedLog< Vector > >( pEditLog ), framerate, graphClipstack, bEditLayerUndoable, bOffsetMode );
			break;
		case AT_FLOAT:
			UpdateEditLayer( CastElement< CDmeTypedLog< float > >( pEditLog ), framerate, graphClipstack, bEditLayerUndoable, bOffsetMode );
			break;
		default:
			Assert( !"Log type not supported for curve editing" );
			break;
	}
	
	UpdateBaseLog( true );
	ClearCachedKeyList();
}


//-----------------------------------------------------------------------------
// Update the edit layer for changes to the specified keys
//-----------------------------------------------------------------------------
template < typename T >
void CDmeGraphEditorCurve::UpdateEditLayer( CDmeTypedLog< T > *pEditLog, DmeFramerate_t framerate, const DmeClipStack_t &graphClipstack, bool bEditLayerUndoable, bool bOffsetMode )
{
	VPROF_BUDGET( "CDmeGraphEditorCurve::UpdateEditLayer", "SFM" );

	bool bUndoEnabled = g_pDataModel->IsUndoEnabled();
	CDisableUndoScopeGuard disableUndoSG;

	if ( pEditLog->GetNumLayers() < 1 )
		return;
	
	CDmeTypedLogLayer< T > *pBaseLayer = pEditLog->GetLayer( 0 );
	if ( pBaseLayer == NULL )
		return;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;

	// Create the edit layer if has not been created
	if ( m_pEditLayer == NULL )
	{
		Assert( pEditLog->GetNumLayers() == 1 );
		m_pEditLayer = pEditLog->AddNewLayer();
		m_pEditLayer->CopyLayer( pBaseLayer );
	}

	DmeFramerate_t sampleRate = framerate;
	sampleRate *= 2;

	DmeClipStack_t localClipStack;
	localClipStack = graphClipstack;
	localClipStack.AddClipToTail( pChannelsClip );
	

	// Assume that if the edit layer existed before it will have about the same number of keys,
	// but if it did not exist before make sure we pre-allocate at least some reasonable amount.
	int nNumSamplesGuess = MAX( 256, m_pEditLayer->GetKeyCount() );

	CDmeTypedLogLayer< T > *pTypedEditLayer = CastElement< CDmeTypedLogLayer< T > >( m_pEditLayer );
	if ( pTypedEditLayer == NULL )
		return;


	// Initialize and pre-allocate the array of sample times and values to be used by each component
	CUtlVector< DmeTime_t > layerSampleTimes( 0, nNumSamplesGuess );
	CUtlVector< T > layerSampleValues( 0, nNumSamplesGuess );

	int nNumComponents = GetNumComponents();

	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{	
		const CDmaElementArray< CDmeCurveKey > &componentKeys = m_KeyList[ iComp ];
		int nNumComponentKeys = componentKeys.Count();
		if ( nNumComponentKeys == 0)
			continue;

		// Determine the current and previous start and end times of the curve		
		DmeTime_t currentStartTime  = DMETIME_MAXTIME;
		DmeTime_t currentEndTime    = DMETIME_MINTIME;
		DmeTime_t previousStartTime = DMETIME_MAXTIME;
		DmeTime_t previousEndTime   = DMETIME_MINTIME;
		
		for ( int iKey = 0; iKey < nNumComponentKeys; ++iKey )
		{
			CDmeCurveKey *pEditKey = componentKeys[ iKey ];
			DmeTime_t currentTime = pEditKey->GetTime();
			DmeTime_t previousTime = pEditKey->GetPreviousTime();	
			currentStartTime  = MIN( currentTime, currentStartTime );
			currentEndTime    = MAX( currentTime, currentEndTime );
			previousStartTime = MIN( previousTime, previousStartTime );
			previousEndTime   = MAX( previousTime, previousEndTime );
		}

		CDmeCurveKey *pFirstKey = componentKeys[ 0 ];
		CDmeCurveKey *pLastKey = componentKeys[ nNumComponentKeys - 1 ];

		// If the old list of keys is available, use it to compute the previous 
		// start and end times as well as the old values of the ends of the curve.
		const CUtlVector< CDmeCurveKey * > &componentOldKeys = m_OldKeyList[ iComp ];
		int nNumOldKeys = componentOldKeys.Count();
		if ( nNumOldKeys > 0 )
		{
			CDmeCurveKey *pOldFirstKey = componentOldKeys[ 0 ];
			CDmeCurveKey *pOldEndKey = componentOldKeys[ nNumOldKeys - 1 ];
			
			previousStartTime = pOldFirstKey->GetPreviousTime();
			previousEndTime = pOldEndKey->GetPreviousTime();
		}

		// Compute the offset between the log and the first key value, this offset 
		// will be applied to the log values proceeding the first curve segment.
		T preCurveValue = pTypedEditLayer->GetValue( previousStartTime );		
		float preCurveOffset = pFirstKey->GetValue() - GetComponent( preCurveValue, iComp );	

		// Compute the offset between the log and the last key value, this offset 
		// will be applied to log values following the last curve segment.		
		T postCurveValue = pTypedEditLayer->GetValue( previousEndTime );
		float postCurveOffset = pLastKey->GetValue() - GetComponent( postCurveValue, iComp );


		// Clear the sample data arrays so that they contain only data from this component
		layerSampleTimes.RemoveAll();
		layerSampleValues.RemoveAll();

		int nLayerKeyIndex = 0;
		int nNumLayerKeys = m_pEditLayer->GetKeyCount();


		// Add the sample values from the layer proceeding the first curve segment, applying the offset 
		// of the first key so that the samples proceeding the curve are offset with the first key.
		float firstKeyValue = pFirstKey->GetValue();

		if ( nNumLayerKeys == 0 )
		{	
			T newValue; 
			CDmAttributeInfo< T >::SetDefaultValue( newValue );
			if ( pEditLog->HasDefaultValue() )
			{
				newValue = pEditLog->GetDefaultValue();
			}
			SetComponent( newValue, firstKeyValue, iComp );
			layerSampleValues.AddToTail( newValue );
			layerSampleTimes.AddToTail( pFirstKey->GetTime() );
		}
		else
		{
			// Determine if the start of the curve has been offset in time, if it has re-sample the layer before
			// the curve applying both the value and time offset to the samples. If the time of the start of the
			// curve has not changed copy the existing layer samples applying only the value offset.
			DmeTime_t startOffsetTime = currentStartTime - previousStartTime;

			if ( startOffsetTime != DMETIME_ZERO )
			{	
				DmeFramerate_t resampleRate = framerate;
				resampleRate *= 4;

				DmeTime_t firstLayerKeyTime = pTypedEditLayer->GetKeyTime( 0 );
				DmeTime_t sampleRangeStart = MIN( firstLayerKeyTime, firstLayerKeyTime + startOffsetTime );
				DmeTime_t sampleRangeEnd = currentStartTime;
				DmeTime_t globalStart = localClipStack.FromChildMediaTime( sampleRangeStart, false );
				DmeTime_t globalEnd = localClipStack.FromChildMediaTime( sampleRangeEnd, false );
				DmeTime_t globalSampleTime = globalStart;

				while ( globalSampleTime <= globalEnd )
				{
					DmeTime_t sampleTime =  localClipStack.ToChildMediaTime( globalSampleTime, false );
					globalSampleTime = globalSampleTime.TimeAtNextFrame( resampleRate );

					// Its possible for the global time to advance but for the local sample time to stay the same 
					// due to scaling and rounding issues, so if the sample time has not changed, just skip it.
					if ( ( layerSampleTimes.Count() > 0 ) && ( sampleTime <= layerSampleTimes.Tail() ) )
						continue;

					DmeTime_t sourceTime = sampleTime - startOffsetTime;
					
					T srcKeyValue = pTypedEditLayer->GetValue( sourceTime );
					T dstKeyValue = pTypedEditLayer->GetValue( sampleTime );

					float offsetValue = GetComponent( srcKeyValue, iComp ) + preCurveOffset;
					SetComponent( dstKeyValue, offsetValue, iComp );

					layerSampleTimes.AddToTail( sampleTime );
					layerSampleValues.AddToTail( dstKeyValue );	
				}

				// Increment the layer key index so that it is at the start of the curve region
				while ( nLayerKeyIndex < nNumLayerKeys )
				{
					DmeTime_t layerKeyTime = pTypedEditLayer->GetKeyTime( nLayerKeyIndex );
					if ( layerKeyTime > currentStartTime )
						break;
					++nLayerKeyIndex;
				}
			}
			else
			{
				// Copy all of the samples proceeding the curve, applying the 
				// offset value of the first key of the curve to each sample.
				while ( nLayerKeyIndex < nNumLayerKeys )
				{
					DmeTime_t layerKeyTime = pTypedEditLayer->GetKeyTime( nLayerKeyIndex );
					if ( layerKeyTime > currentStartTime )
						break;
					
					T layerKeyValue = pTypedEditLayer->GetKeyValue( nLayerKeyIndex );

					float offsetValue = GetComponent( layerKeyValue, iComp ) + preCurveOffset;
					SetComponent( layerKeyValue, offsetValue, iComp );

					layerSampleTimes.AddToTail( layerKeyTime );
					layerSampleValues.AddToTail( layerKeyValue );
					++nLayerKeyIndex;
				}
			}
		}


		// Generate the samples for the currently selected curve segments. This will also copy any samples before 
		// each segment that are within the range of the curve but are not within the range of a selected segment.
		for ( int iKey = 0; iKey < nNumComponentKeys; ++iKey )
		{	
			CDmeCurveKey *pEditKey = componentKeys[ iKey ];
			if ( pEditKey->IsKeyDirty() == false )
				continue;
				
			// If the key is not the first key and the last edit key processed was not the 
			// proceeding key, generate the curve between the edit key and the proceeding key.
			if ( ( iKey > 0 ) && pEditKey->IsKeyInDirty() )
			{	
				CDmeCurveKey *pProceedingKey = componentKeys[ iKey - 1 ];
				GenerateCurveSamples( pProceedingKey, pEditKey, layerSampleTimes, layerSampleValues, iComp, pTypedEditLayer, nLayerKeyIndex, sampleRate, localClipStack, bOffsetMode );
				pProceedingKey->SetKeyOutClean();
			}

			// If the key is not last key generate the curve
			// between the edit key and the following key.
			if ( iKey < ( nNumComponentKeys - 1 ) )
			{
				if ( pEditKey->IsKeyOutDirty() )
				{
					CDmeCurveKey *pNextKey = componentKeys[ iKey + 1 ];
					GenerateCurveSamples( pEditKey, pNextKey, layerSampleTimes, layerSampleValues, iComp, pTypedEditLayer, nLayerKeyIndex, sampleRate, localClipStack, bOffsetMode );
					pNextKey->SetKeyInClean();
				}
			}

			pEditKey->SetKeyClean();
		}

		// Invalidate the previous values for all keys on the component. Note this is explicitly done after 
		// all keys are processed because the processing of one key may rely on the old values of other keys.
		for ( int iKey = 0; iKey < nNumComponentKeys; ++iKey )
		{	
			CDmeCurveKey *pKey = componentKeys[ iKey ];
			if ( pKey )
			{
				pKey->ClearPreviousValues();
			}
		}


		// Determine if the end key has moved in time. If it has not then samples can simply be copied and offset if 
		// they are past the range of the curve. However, if the time of the last curve key has moved any samples 
		// beyond the end will need to be re-timed, this means that re-sampling will need to occur to ensure all 
		// sample times stay on the sample rate intervals and samples are not accumulated with each operation.
		DmeTime_t endOffsetTime = currentEndTime - previousEndTime;
		
		if ( endOffsetTime != DMETIME_ZERO )
		{		
			DmeFramerate_t resampleRate = framerate;
			resampleRate *= 4;

			// Copy the sample from the end last selected segment of the
			// curve up to the end of the curve without modification.
			while ( nLayerKeyIndex < nNumLayerKeys )
			{
				DmeTime_t layerKeyTime = pTypedEditLayer->GetKeyTime( nLayerKeyIndex );
				T layerKeyValue = pTypedEditLayer->GetKeyValue( nLayerKeyIndex );
				if ( layerKeyTime > currentEndTime )
					break;

				layerSampleTimes.AddToTail( layerKeyTime );
				layerSampleValues.AddToTail( layerKeyValue );
				++nLayerKeyIndex;
			}

			// Resample the layer following the end of the curve applying both 
			// the value and time offset of the last curve key to the sample values
			DmeTime_t lastLayerKeyTime = pTypedEditLayer->GetKeyTime( nNumLayerKeys - 1 );
			DmeTime_t sampleRangeStart = currentEndTime;
			DmeTime_t sampleRangeEnd = MAX( lastLayerKeyTime + endOffsetTime, lastLayerKeyTime );
			DmeTime_t globalStart = localClipStack.FromChildMediaTime( sampleRangeStart, false );
			DmeTime_t globalEnd = localClipStack.FromChildMediaTime( sampleRangeEnd, false );
			DmeTime_t globalSampleTime = globalStart.TimeAtNextFrame( resampleRate );
				
			while ( globalSampleTime <= globalEnd )
			{
				DmeTime_t sampleTime = localClipStack.ToChildMediaTime( globalSampleTime, false );
				globalSampleTime = globalSampleTime.TimeAtNextFrame( resampleRate );

				// Its possible for the global time to advance but for the local sample time to stay the same 
				// due to scaling and rounding issues, so if the sample time has not changed, just skip it.
				if ( ( layerSampleTimes.Count() > 0 ) && ( sampleTime <= layerSampleTimes.Tail() ) )
					continue;

				DmeTime_t sourceTime = sampleTime - endOffsetTime;

				T srcKeyValue = pTypedEditLayer->GetValue( sourceTime );
				T dstKeyValue = pTypedEditLayer->GetValue( sampleTime );

				float offsetValue = GetComponent( srcKeyValue, iComp ) + postCurveOffset;
				SetComponent( dstKeyValue, offsetValue, iComp );

				layerSampleTimes.AddToTail( sampleTime );
				layerSampleValues.AddToTail( dstKeyValue );
			}
		}
		else
		{		
			// Copy all of the remaining keys, both those within the
			// range of the curve and those past the end of the curve.
			while ( nLayerKeyIndex < nNumLayerKeys )
			{
				DmeTime_t layerKeyTime = pTypedEditLayer->GetKeyTime( nLayerKeyIndex );
				T layerKeyValue = pTypedEditLayer->GetKeyValue( nLayerKeyIndex );

				// If the sample is past the end of the curve apply the value offset of the
				// last curve key to it, otherwise just copy the value without modification.
				if ( layerKeyTime >= previousEndTime )
				{
					float offsetValue = GetComponent( layerKeyValue, iComp ) + postCurveOffset;
					SetComponent( layerKeyValue, offsetValue, iComp );
				}

				layerSampleTimes.AddToTail( layerKeyTime );
				layerSampleValues.AddToTail( layerKeyValue );
				++nLayerKeyIndex;
			}
		}

	
		// Verify that the samples are all in order.
		Assert( layerSampleTimes.Count() == layerSampleValues.Count() );
		for ( int iSample = 1; iSample < layerSampleTimes.Count(); ++iSample )
		{
			Assert( layerSampleTimes[ iSample - 1 ] < layerSampleTimes[ iSample ] );
		}

		// Update the log layer with the new samples
		if ( bUndoEnabled && bEditLayerUndoable )
		{
			CEnableUndoScopeGuard enableUndoSg;
			pTypedEditLayer->SetAllKeys( layerSampleTimes, layerSampleValues );
		}
		else
		{
			pTypedEditLayer->SetAllKeys( layerSampleTimes, layerSampleValues );
		}
		
	} // For iComp


}

//-----------------------------------------------------------------------------
// Compute the value and time of the specified number of points on the Bezier 
// curve defined by the provided set of control points.
//-----------------------------------------------------------------------------
void ComputeSamplePointsAndTimesForCurve( Vector2D controlPoints[ 4 ], bool bStepped, DmeTime_t baseTime, DmeTime_t endTime, DmeFramerate_t sampleRate, const DmeClipStack_t &clipstack, CUtlVector< Vector2D > &points, CUtlVector< DmeTime_t > &times )
{
	Assert( baseTime < endTime );
	Assert( points.Count() == times.Count() );
	if ( points.Count() != times.Count() )
		return;

	if ( bStepped )
	{
		DmeTime_t stepKeyTime = endTime - DMETIME_MINDELTA;
		float flStepKeyParam = ( stepKeyTime - baseTime ) / ( endTime - baseTime );

		//float flValue = pKey->GetValue();
		points.AddToTail( controlPoints[ 0 ] );
		points.AddToTail( Vector2D( flStepKeyParam, controlPoints[ 0 ].y ) );
		points.AddToTail( controlPoints[ 3 ] );
		times.AddToTail( baseTime );
		times.AddToTail( stepKeyTime );
		times.AddToTail( endTime );
		return;
	}


	// Determine how many samples should be generated for the curve based on the time value between 
	// the keys. Note, this will not guarantee equal distributions of the samples over the time 
	// range, however the points are used for interpolation of regularly spaced samples in the 
	// GenerateSampleValues() function, so the actual samples stored in the log are evenly spaced.
	const DmeTime_t resampleInterval = sampleRate.GetTimePerFrame();
	DmeTime_t globalDuration = clipstack.FromChildMediaDuration( endTime );
	int nNumPoints = MAX( 16, ( globalDuration.GetTenthsOfMS() / resampleInterval.GetTenthsOfMS() ) + 2 );

	// Compute the points on the bezier curve defined by the provided control points
	CCubicBezierCurve< Vector2D > curveSegment( controlPoints );
	CUtlVector< Vector2D > curvePoints;
	curvePoints.SetSize( nNumPoints );
	curveSegment.ComputePoints( curvePoints.Base(), nNumPoints );

	// Convert the floating point time values back into DmeTime_t
	points.EnsureCapacity( points.Count() + nNumPoints + 1 );
	times.EnsureCapacity( times.Count() + nNumPoints + 1 );

	DmeTime_t previousTime = baseTime;
	DmeTime_t maxTime = endTime - DMETIME_MINDELTA;

	for ( int iPoint = 0; iPoint < nNumPoints; ++iPoint )
	{
		const Vector2D &point = curvePoints[ iPoint ];
		DmeTime_t sampleTime = baseTime + DmeTime_t( MAX( point.x, 0.0f ) );

		if ( sampleTime < previousTime )
		{
			sampleTime = previousTime;
		}

		sampleTime = MIN( sampleTime, maxTime );
		previousTime = sampleTime;

		points.AddToTail( point );
		times.AddToTail( sampleTime );
	
		if ( sampleTime >= maxTime )
			break;
	}

	// Add the final point
	points.AddToTail( controlPoints[ 3 ] );
	times.AddToTail( endTime );

	Assert( points.Count() == times.Count() );
}


//-----------------------------------------------------------------------------
// Generate samples for the curve between two keys and write them into the edit
// layer
//-----------------------------------------------------------------------------
template< typename T >
void CDmeGraphEditorCurve::GenerateCurveSamples( const CDmeCurveKey *pKeyA, const CDmeCurveKey *pKeyB, CUtlVector< DmeTime_t > &sampleTimes, CUtlVector< T > &sampleValues, int nComponent, const CDmeTypedLogLayer< T > *pBaseLayer, int &nLayerKeyIndex, DmeFramerate_t sampleRate, const DmeClipStack_t &clipstack, bool bOffsetMode ) const
{
	Assert( sampleValues.Count() == sampleTimes.Count() );

	if ( ( pKeyA == NULL ) || ( pKeyB == NULL ) )
		return;


	if ( pKeyB->GetTime() <= pKeyA->GetTime() )
		return;

	DmeTime_t baseTime = pKeyA->GetTime();

	// Copy the layer samples proceeding the curve segment 
	int nNumLayerKeys = pBaseLayer->GetKeyCount();
	DmeTime_t layerKeyTime = DMETIME_MINTIME;
	while ( nLayerKeyIndex < nNumLayerKeys )
	{
		layerKeyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );
		if ( layerKeyTime >= baseTime )
			break;

		T layerKeyValue = pBaseLayer->GetKeyValue( nLayerKeyIndex );
		Assert( layerKeyTime < baseTime );
		sampleTimes.AddToTail( layerKeyTime );
		sampleValues.AddToTail( layerKeyValue );
		++nLayerKeyIndex;
	}

	// Allow this curve to overwrite the last sample. This will
	// happen for one curve immediately following another.
	if ( sampleTimes.Count() > 0 )
	{
		Assert( sampleTimes.Tail() <= baseTime );		
		if ( sampleTimes.Tail() == baseTime )
		{
			sampleTimes.RemoveMultipleFromTail( 1 );
			sampleValues.RemoveMultipleFromTail( 1 );
		}
	}


	
	// Calculate the control points of curve segment between the keys. Calculate all time values 
	// relative to the time of the first key in order to reduce precision issues with high time values.
	DmeTime_t endTime = pKeyB->GetTime() - baseTime;

	Vector2D controlPoints[ 4 ];
	controlPoints[ 0 ].x = 0;
	controlPoints[ 0 ].y = pKeyA->GetValue();
	controlPoints[ 1 ].x = pKeyA->GetOutTime().GetSeconds();
	controlPoints[ 1 ].y = pKeyA->GetValue() + pKeyA->GetOutDelta();
	controlPoints[ 2 ].x = ( endTime - pKeyB->GetInTime() ).GetSeconds();
	controlPoints[ 2 ].y = pKeyB->GetValue() + pKeyB->GetInDelta();
	controlPoints[ 3 ].x = endTime.GetSeconds();
	controlPoints[ 3 ].y = pKeyB->GetValue();



	CUtlVector< Vector2D > points;
	CUtlVector< DmeTime_t > pointTimes;
	ComputeSamplePointsAndTimesForCurve( controlPoints, pKeyA->IsKeyStepped(), pKeyA->GetTime(), pKeyB->GetTime(), sampleRate, clipstack, points, pointTimes );
	Assert( pointTimes.Count() == points.Count() );

	if ( bOffsetMode )
	{	
		CUtlVector< Vector2D > prevPoints;
		CUtlVector< DmeTime_t > prevPointTimes;

		bool bRescaleTime = false;
		CDmeCurveKey *pPrevKey = NULL;
		CDmeCurveKey *pNextKey = NULL;
		bool bHasOldNeighbors = FindOldKeyNeighbors( pKeyA, pPrevKey, pNextKey );

		if ( ( bHasOldNeighbors == false ) || ( pNextKey == pKeyB ) )
		{			
			Vector2D prevControlPoints[ 4 ];
			DmeTime_t prevEndTime = pKeyB->GetPreviousTime() - pKeyA->GetPreviousTime();
			prevControlPoints[ 0 ].x = 0;
			prevControlPoints[ 0 ].y = pKeyA->GetPreviousValue();
			prevControlPoints[ 1 ].x = pKeyA->GetPreviousOutTime().GetSeconds();
			prevControlPoints[ 1 ].y = pKeyA->GetPreviousValue() + pKeyA->GetPreviousOutDelta();
			prevControlPoints[ 2 ].x = ( prevEndTime - pKeyB->GetPreviousInTime() ).GetSeconds();
			prevControlPoints[ 2 ].y = pKeyB->GetPreviousValue() + pKeyB->GetPreviousInDelta();
			prevControlPoints[ 3 ].x = prevEndTime.GetSeconds();
			prevControlPoints[ 3 ].y = pKeyB->GetPreviousValue();
			
			ComputeSamplePointsAndTimesForCurve( prevControlPoints, pKeyA->GetPreviousStepped(), pKeyA->GetPreviousTime(), pKeyB->GetPreviousTime(), sampleRate, clipstack, prevPoints, prevPointTimes );

			// In this case we want the samples to be stretched if the time of the keys changed.
			bRescaleTime = true;
		}
		else
		{	
			// Find the key that was previously the start of the curve segment spanning the 
			// time range including the start time of the current segment being evaluated.
			const CDmeCurveKey *pCurrKey = FindOldSegmentForTime( pKeyA->GetTime(), pKeyA->GetComponent() );

			if ( pCurrKey == NULL )
			{
				// If the key was moved past the range of the old curve pCurrKey will be NULL, in this case we just want standard non-offset behavior.
				GenerateSampleValues( points, pointTimes, sampleTimes, sampleValues, nComponent, pBaseLayer, nLayerKeyIndex, sampleRate, clipstack );
			}
			else
			{		
				Assert( pCurrKey->GetPreviousTime() <= pKeyA->GetTime() );

				// Generate the samples for all of the curve segments the previously had a time 
				// frame overlapping the the current time frame of the curve being evaluated.
				while ( pCurrKey )
				{
					FindOldKeyNeighbors( pCurrKey, pPrevKey, pNextKey );

					if ( pNextKey == NULL )
						break;
					
					DmeTime_t segDuration = pNextKey->GetPreviousTime() - pCurrKey->GetPreviousTime();

					Vector2D segControlPoints[ 4 ];
					segControlPoints[ 0 ].x = 0;
					segControlPoints[ 0 ].y = pCurrKey->GetPreviousValue();
					segControlPoints[ 1 ].x = pCurrKey->GetPreviousOutTime().GetSeconds();
					segControlPoints[ 1 ].y = pCurrKey->GetPreviousValue() + pCurrKey->GetPreviousOutDelta();
					segControlPoints[ 2 ].x = ( segDuration - pNextKey->GetPreviousInTime() ).GetSeconds();
					segControlPoints[ 2 ].y = pNextKey->GetPreviousValue() + pNextKey->GetPreviousInDelta();
					segControlPoints[ 3 ].x = segDuration.GetSeconds();
					segControlPoints[ 3 ].y = pNextKey->GetPreviousValue();
					
					ComputeSamplePointsAndTimesForCurve( segControlPoints, pCurrKey->GetPreviousStepped(), pCurrKey->GetPreviousTime(), pNextKey->GetPreviousTime(), sampleRate, clipstack, prevPoints, prevPointTimes );

					// Done when the previous end time of segment just added to the curve samples has a time
					// greater than or equal to the current end time of the segment being evaluated.
					if ( pNextKey->GetPreviousTime() >= pKeyB->GetTime() )
						break;

					pCurrKey = pNextKey;
				}
			}
		}		

		Assert( prevPointTimes.Count() <= prevPoints.Count() );
		GenerateOffsetSampleValues( points, pointTimes, prevPoints, prevPointTimes, sampleTimes, sampleValues, nComponent, pBaseLayer, nLayerKeyIndex, sampleRate, clipstack, bRescaleTime );
	}
	else
	{
		// Generate sample values for each point and assign the y value to the specified component  
		GenerateSampleValues( points, pointTimes, sampleTimes, sampleValues, nComponent, pBaseLayer, nLayerKeyIndex, sampleRate, clipstack );
	}	

	Assert( ( sampleTimes.Count() > 0 ) ? ( sampleTimes.Tail() == pKeyB->GetTime() ) : 1 );
	Assert( sampleValues.Count() == sampleTimes.Count() );

	// Skip the layer keys within the time range of the curve
	DmeTime_t finalTime = pKeyB->GetTime();
	while ( nLayerKeyIndex < nNumLayerKeys )
	{
		layerKeyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );
		if ( layerKeyTime > finalTime )
			break;
		++nLayerKeyIndex;
	}

	if ( nLayerKeyIndex < nNumLayerKeys )
	{
		Assert( pBaseLayer->GetKeyTime( nLayerKeyIndex ) > finalTime );
		if ( nLayerKeyIndex > 0 )
		{
			Assert( pBaseLayer->GetKeyTime( nLayerKeyIndex - 1 ) <= finalTime );
		}
	}
}


void SetComponent( float &dst, float src, int )
{
	dst = src;
}


void SetComponent( Vector &dst, float src, int nComponent )
{
	dst[ nComponent ] = src;
}


//-----------------------------------------------------------------------------
// Generate sample values for the specified component using the provided sample
// points.
//-----------------------------------------------------------------------------
template < typename T >
void CDmeGraphEditorCurve::GenerateSampleValues( const CUtlVector< Vector2D > &points, const CUtlVector< DmeTime_t > &pointTimes, CUtlVector< DmeTime_t > &sampleTimes, CUtlVector< T > &sampleValues, int nComponent, const CDmeTypedLogLayer< T > *pBaseLayer, int &nLayerKeyIndex, DmeFramerate_t sampleRate, const DmeClipStack_t &clipstack ) const
{	
	Assert( points.Count() >= pointTimes.Count() );
	
	int nNumLayerKeys = pBaseLayer->GetKeyCount();
	int nNumPoints = pointTimes.Count();
	if ( nNumPoints <= 0 )
		return;
	
	// Add the sample for the initial point
	DmeTime_t startTime = pointTimes[ 0 ];
	DmeTime_t endTime = pointTimes[ nNumPoints - 1 ];
	T startValue = pBaseLayer->GetValue( startTime );
	SetComponent( startValue, points[ 0 ].y, nComponent );
	sampleTimes.AddToTail( startTime );
	sampleValues.AddToTail( startValue );
	
	// Compute the time of the first sample location
	DmeTime_t globalStartTime = clipstack.FromChildMediaTime( startTime, false );
	DmeTime_t globalEndTime = clipstack.FromChildMediaTime( endTime, false );
	DmeTime_t globalSampleTime = globalStartTime.TimeAtNextFrame( sampleRate );

	
	// Add an extra sample between the start point and the first sample point
	DmeTime_t halfSampleInterval = sampleRate.GetTimePerFrame() / 2;
	if ( ( globalSampleTime - globalStartTime ) > halfSampleInterval )
	{
		globalSampleTime = globalSampleTime - halfSampleInterval;
	}
	else
	{
		globalSampleTime = globalSampleTime.TimeAtNextFrame( sampleRate ) - halfSampleInterval;
	}

	DmeTime_t sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );
	
	// Skip all keys before the start time.
	DmeTime_t keyTime = DMETIME_MAXTIME;
	while ( nLayerKeyIndex < nNumLayerKeys )
	{
		keyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );
		if ( keyTime > startTime )
			break;
		++nLayerKeyIndex;
	}


	DmeTime_t prevTime = startTime;
	float prevValue = GetComponent( startValue, nComponent );
	Assert( keyTime >= prevTime );

	// Determine if the input point data has a step value immediately proceeding the end time.
	bool bHasStepPoint = false;
	DmeTime_t penultimateTime = ( endTime - DMETIME_MINDELTA );
	if ( nNumPoints >= 2 )
	{
		bHasStepPoint = ( penultimateTime == pointTimes[ nNumPoints - 2 ] );
	}

	for ( int iPoint = 1; iPoint < nNumPoints; ++iPoint )
	{
		Assert( sampleTime >= prevTime );

		DmeTime_t pointTime = pointTimes[ iPoint ];
		float pointValue = points[ iPoint ].y;
		
		for (;;)
		{
			// Add samples for all of the keys between the last sample time and the current sample 
			// time or the next point. Note that the sample time may actually be beyond the point 
			// time. This ensures keys are added that are between the last sample time and the end time.
			while ( nLayerKeyIndex < nNumLayerKeys )
			{
				keyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );	
				if ( ( keyTime > sampleTime ) || ( keyTime > pointTime ) )
					break;

				// If the point data has a step value, don't pass the time of the step value.
				if ( ( bHasStepPoint ) && ( keyTime >= penultimateTime ) )
					break;
		
				float t = GetFractionOfTimeBetween( keyTime, prevTime, pointTime );
				T keyValue = pBaseLayer->GetKeyValue( nLayerKeyIndex );
				float flValue = ( prevValue * ( 1.0f - t ) ) + ( pointValue * t );
				SetComponent( keyValue, flValue, nComponent );
				sampleTimes.AddToTail( keyTime );
				sampleValues.AddToTail( keyValue );
					
				++nLayerKeyIndex;
			}

			// If the sample time has passed the point time move on to the next point.
			if ( sampleTime > pointTime )
				break;

			// If the point data has a step value, don't pass the time of the step value.
			if ( ( bHasStepPoint ) && ( sampleTime >= penultimateTime ) )
				break;

			// Add the sample time if there was not already a key added at that time
			if ( sampleTime > sampleTimes.Tail() )
			{
				float t = GetFractionOfTimeBetween( sampleTime, prevTime, pointTime );
				T sampleValue = pBaseLayer->GetValue( sampleTime );
				float flValue = ( prevValue * ( 1.0f - t ) ) + ( pointValue * t );
				SetComponent( sampleValue, flValue, nComponent );
				sampleTimes.AddToTail( sampleTime );
				sampleValues.AddToTail( sampleValue );
			}

			globalSampleTime = globalSampleTime.TimeAtNextFrame( sampleRate );
			sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );

			// If the sample times have reached the end of the time range, try to 
			// insert an extra sample half the normal sample time from the end,
			// this helps better approximate curves with nearly vertical tangents.
			if ( globalSampleTime > globalEndTime )
			{ 
				DmeTime_t globalHalfSampleTime = globalEndTime - halfSampleInterval;
				DmeTime_t halfSampleTime = clipstack.ToChildMediaTime( globalHalfSampleTime, false );
				if ( halfSampleTime > sampleTimes.Tail() )
				{
					globalSampleTime = globalHalfSampleTime;
					sampleTime = halfSampleTime;
				}
			}
		}

		prevTime = pointTime;
		prevValue = pointValue;
	}


	DmeTime_t lastSampleTime = sampleTimes.Tail();

	// Add a sample immediately before the end of the segment, this is needed for 
	// the step curve case so that the jump occurs within the minimum time step.
	if ( bHasStepPoint )
	{
		if ( ( lastSampleTime < penultimateTime ) && ( penultimateTime == pointTimes[ nNumPoints - 2 ] ) )
		{
			T pointValue = pBaseLayer->GetValue( penultimateTime );
			SetComponent( pointValue, points[ nNumPoints - 2 ].y, nComponent );
			sampleTimes.AddToTail( penultimateTime );
			sampleValues.AddToTail( pointValue );
		}
	}

	// Add the sample for the final point
	Assert( lastSampleTime <= endTime );
	if ( lastSampleTime < endTime )
	{
		T pointValue = pBaseLayer->GetValue( endTime );
		SetComponent( pointValue, points[ nNumPoints - 1 ].y, nComponent );
		sampleTimes.AddToTail( endTime );
		sampleValues.AddToTail( pointValue );
	}
	
}


//-----------------------------------------------------------------------------
// Re-scale the provided list of times from one time frame to another. The 
// sample times are expected to lie within the existing time frame, but the
// time frame may extend beyond the bounds of the sample times. 
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::RescaleTimes( DmeTime_t prevStart, DmeTime_t prevEnd, DmeTime_t newStart, DmeTime_t newEnd, const CUtlVector< DmeTime_t > &oldTimes, CUtlVector< DmeTime_t > &newTimes )
{	
	// If the times are the same just copy the array
	if ( ( prevStart == newStart ) && ( prevEnd == newEnd ) )
	{
		newTimes = oldTimes;
		return;
	}

	// Resize the output array to match the input array
	int nNumTimes = oldTimes.Count();
	newTimes.SetCount( nNumTimes );

	// Compute the duration of the old and new time frames
	DmeTime_t prevDuration = prevEnd - prevStart;
	DmeTime_t newDuration = newEnd - newStart;

	// Re-compute the time of each sample in the new time frame by calculating the 0 to 1 parameter of the time 
	// sample in the original time frame and then computing the time of that parameter in the new time frame.
	for ( int iTime = 0; iTime < nNumTimes; ++iTime )
	{
		DmeTime_t oldTime = oldTimes[ iTime ];
		float flParam = ( oldTime - prevStart ) / prevDuration;
		newTimes[ iTime ] = newStart + ( flParam * newDuration );
	}
}



//-----------------------------------------------------------------------------
// Interleave a set of times with times occurring at a regular global interval 
// between the provided start and end time. If any of the existing times are
// the same as the global sample times the time will still only be added to the
// output once.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::InterleaveGlobalSampleTimes( DmeTime_t startTime, DmeTime_t endTime, const CUtlVector< DmeTime_t > &existingSampleTimes, CUtlVector< DmeTime_t > &sampleTimes, DmeFramerate_t sampleRate, const DmeClipStack_t &clipstack )
{
	// Add the sample for the initial point
	if ( sampleTimes.Count() > 0 )
	{
		Assert( sampleTimes.Tail() < startTime );
	}
	sampleTimes.AddToTail( startTime );
	
	// Compute the time of the first sample location
	DmeTime_t globalStartTime = clipstack.FromChildMediaTime( startTime, false );
	DmeTime_t globalEndTime = clipstack.FromChildMediaTime( endTime, false );
	DmeTime_t globalSampleTime = globalStartTime.TimeAtNextFrame( sampleRate );
	
	// Add an extra sample between the start point and the first sample point
	DmeTime_t halfSampleInterval = sampleRate.GetTimePerFrame() / 2;
	if ( ( globalSampleTime - globalStartTime ) > halfSampleInterval )
	{
		globalSampleTime = globalSampleTime - halfSampleInterval;
	}
	else
	{
		globalSampleTime = globalSampleTime.TimeAtNextFrame( sampleRate ) - halfSampleInterval;
	}

	DmeTime_t sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );
	
	int nExistingSampleIndex = 0;
	int nNumExistingSamples = existingSampleTimes.Count();

	for (;;)
	{
		// Add times to the sample time list for all of the existing sample times between the last previous 
		while ( nExistingSampleIndex < nNumExistingSamples )
		{
			DmeTime_t existingTime = existingSampleTimes[ nExistingSampleIndex ];

			// Done if the existing time is greater than the current sample time.
			if ( ( existingTime > sampleTime ) || ( existingTime >= endTime ) )
				break;
			
			++nExistingSampleIndex;

			// Skip any times in the existing sample time list that are before the start time.
			if ( existingTime <= startTime )
				continue;

			if ( existingTime > sampleTimes.Tail() )
			{
				sampleTimes.AddToTail( existingTime );
			}
		}


		if ( sampleTime >= endTime )
			break;
	
		// Add the sample time if there was not already a key added at that time
		if ( sampleTime > sampleTimes.Tail() )
		{
			sampleTimes.AddToTail( sampleTime );
		}

		globalSampleTime = globalSampleTime.TimeAtNextFrame( sampleRate );
		sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );

		// If the sample times have reached the end of the time range, try to 
		// insert an extra sample half the normal sample time from the end,
		// this helps better approximate curves with nearly vertical tangents.
		if ( globalSampleTime > globalEndTime )
		{ 
			DmeTime_t globalHalfSampleTime = globalEndTime - halfSampleInterval;
			DmeTime_t halfSampleTime = clipstack.ToChildMediaTime( globalHalfSampleTime, false );
			if ( halfSampleTime > sampleTimes.Tail() )
			{
				globalSampleTime = globalHalfSampleTime;
				sampleTime = halfSampleTime;
			}
		}
	}

	// Add a sample immediately before the end of the segment, this is needed for 
	// the step curve case so that the jump occurs within the minimum time step.
	DmeTime_t penultimateTime = ( endTime - DMETIME_MINDELTA );
	if ( penultimateTime > sampleTimes.Tail() )
	{
		sampleTimes.AddToTail( penultimateTime );
	}

	// Add the sample time for the final point
	if ( endTime > sampleTimes.Tail() )
	{
		sampleTimes.AddToTail( endTime );
	}
}


//-----------------------------------------------------------------------------
// Generate sample values for the specified component using the provided 
// previous curve points and the new curve points.
//-----------------------------------------------------------------------------
template < typename T >
void CDmeGraphEditorCurve::GenerateOffsetSampleValues( const CUtlVector< Vector2D > &points, const CUtlVector< DmeTime_t > &pointTimes, const CUtlVector< Vector2D > &prevPoints, 
	const CUtlVector< DmeTime_t > &prevPointTimes, CUtlVector< DmeTime_t > &sampleTimes, CUtlVector< T > &sampleValues, int nComponent, 
	const CDmeTypedLogLayer< T > *pBaseLayer, int nLayerKeyIndex, DmeFramerate_t sampleRate, const DmeClipStack_t &clipstack, bool bRescaleTime ) const
{
	int nNumLayerKeys = pBaseLayer->GetKeyCount();
	int nNumCurrPoints = pointTimes.Count();
	int nNumPrevPoints = prevPointTimes.Count();
	if ( ( nNumCurrPoints < 2 ) || ( nNumPrevPoints < 2 ) )
		return;
	
	DmeTime_t startTime = pointTimes[ 0 ];
	DmeTime_t endTime = pointTimes[ nNumCurrPoints - 1 ];


	// If time rescaling it to be performed use the old start end times of the keys. 
	// If time rescaling is not to be performed use only the current start and end time.
	DmeTime_t prevStartTime = startTime;
	DmeTime_t prevEndTime = endTime;
	if ( bRescaleTime )
	{
		prevStartTime = prevPointTimes[ 0 ];
		prevEndTime = prevPointTimes[ nNumPrevPoints - 1 ];
	}


	// Skip all keys before the start time.
	DmeTime_t keyTime = DMETIME_MAXTIME;
	while ( nLayerKeyIndex < nNumLayerKeys )
	{
		keyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );
		if ( keyTime > prevStartTime )
			break;
		++nLayerKeyIndex;
	}

	// Build a list of the times where there were log samples within the 
	// original time frame, including the original start and end time.
	CUtlVector< DmeTime_t > originalSampleTimes;
	originalSampleTimes.AddToTail( prevStartTime );
	
	while ( nLayerKeyIndex < nNumLayerKeys )
	{
		keyTime = pBaseLayer->GetKeyTime( nLayerKeyIndex );	
		if ( keyTime > prevEndTime )
			break;

		originalSampleTimes.AddToTail( keyTime );					
		++nLayerKeyIndex;
	}

	if ( prevEndTime > originalSampleTimes.Tail() )
	{
		originalSampleTimes.AddToTail( prevEndTime );
	}

	
	int nStartSample = sampleTimes.Count();


	// Re-scale the time frame of the the original sample times 
	// so that all time values are now in the new time frame.
	CUtlVector< DmeTime_t > rescaledSampleTimes;
	RescaleTimes( prevStartTime, prevEndTime, startTime, endTime, originalSampleTimes, rescaledSampleTimes );

	// Compute the duration of the old and new time frames
	DmeTime_t prevDuration = prevEndTime - prevStartTime;
	DmeTime_t newDuration = endTime - startTime;

	// Interleave the existing sample times with sample times generated
	// from the re-sample interval and add them to the sample time list
	InterleaveGlobalSampleTimes( startTime, endTime, rescaledSampleTimes, sampleTimes, sampleRate, clipstack );
	
	// Compute the new values for all of the sample times
	int nNumSamples = sampleTimes.Count();

	int nPointIndexCurr = 1;
	int nPointIndexPrev = 1;

	for ( int iSample = nStartSample; iSample < nNumSamples; ++iSample )
	{
		DmeTime_t sampleTime = sampleTimes[ iSample ];
		Assert( ( iSample == 0 ) || ( sampleTime > sampleTimes[ iSample - 1] ) );
		
		// Find the corresponding sample time on the original curve
		float flSampleParam = ( sampleTime - startTime ) / newDuration;
		DmeTime_t prevSampleTime = prevStartTime + ( flSampleParam * prevDuration );

		// Find the index of the point on each curve that is immediately after the current sample point
		while ( ( pointTimes[ nPointIndexCurr ] < sampleTime ) && ( nPointIndexCurr < ( nNumCurrPoints - 1 ) ) )
		{
			++nPointIndexCurr;
		}
		while ( ( prevPointTimes[ nPointIndexPrev ] < prevSampleTime ) && ( nPointIndexPrev < ( nNumPrevPoints - 1 ) ) )
		{
			++nPointIndexPrev;
		}
		
		// Compute the previous and current curve value at the sample time
		float flPrevParam = GetFractionOfTimeBetween( prevSampleTime, prevPointTimes[ nPointIndexPrev - 1 ], prevPointTimes[ nPointIndexPrev ], true );
		float flPrevValue = Lerp( flPrevParam, prevPoints[ nPointIndexPrev - 1 ].y, prevPoints[ nPointIndexPrev ].y );
		
		float flCurrParam = GetFractionOfTimeBetween( sampleTime, pointTimes[ nPointIndexCurr - 1 ], pointTimes[ nPointIndexCurr ], true );
		float flCurrValue = Lerp( flCurrParam, points[ nPointIndexCurr - 1 ].y, points[ nPointIndexCurr ].y );

		// Compute the value using the log in order to get the offset from the curve
		T prevSampleValue = pBaseLayer->GetValue( prevSampleTime );
		float flSampleValue = GetComponent( prevSampleValue, nComponent );
		float flOffset = flSampleValue - flPrevValue;

		// Compute the new value using the offset from the old curve and applying it to the new curve
		float flNewValue = flCurrValue + flOffset;

		T sampleValue = pBaseLayer->GetValue( sampleTime );
		SetComponent( sampleValue, flNewValue, nComponent );
		sampleValues.AddToTail( sampleValue );
	}

	Assert( sampleTimes.Count() == sampleValues.Count() );

}


//-----------------------------------------------------------------------------
// Flatten the layers of the edit log, overwriting the base log layer with the 
// active edit layer
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::FlattenEditLog()
{
	VPROF_BUDGET( "CDmeGraphEditorCurve::FlattenEditLog", "SFM" );

	if ( m_pEditLayer != NULL )
	{
		CDmeLog *pLog = m_EditLog;
		if ( pLog )
		{
			// There should only be 2 layers, the base layer and the edit 
			// layer, if there are any others there still active it is a bug.
			Assert( pLog->GetNumLayers() == 2 );

			// Clean up the edit layer, this does not need to be undoable since 
			// the edit layer will be destroyed immediately, only the copy to 
			// the base layer should be undoable.
			{
				CDisableUndoScopeGuard disableUndoSG;
				m_pEditLayer->RemoveRedundantKeys( 0.001f, false );
			}

			CDmeLogLayer *pBaseLayer = pLog->GetLayer( 0 );
			pBaseLayer->CopyLayer( m_pEditLayer );

			// Don't undo removing the layer, undo 
			// should not re-create the edit layer.
			{
				CDisableUndoScopeGuard disableUndoSG;
				pLog->RemoveLayerFromTail();
			}

			Assert( pLog->GetNumLayers() == 1 );
		}
		m_pEditLayer = NULL;

		UpdateBaseLog( false );
	}
	
	UpdateLogBookmarks();
}


//-----------------------------------------------------------------------------
// Update the base log from the edit log. 
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::UpdateBaseLog( bool bUseEditLayer )
{
	CDmeLog *pBaseLog = m_Channel->GetLog();
	if ( pBaseLog == NULL )
		return;

	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return;		

	if ( pBaseLog == pEditLog )
		return;

	DmAttributeType_t attributeType = pBaseLog->GetDataType();
	if ( attributeType == AT_QUATERNION )
	{
		int nLayers = pBaseLog->GetNumLayers();
		Assert( ( nLayers == 1 ) || ( nLayers == 2 ) );

		if ( bUseEditLayer )
		{
			if ( nLayers == 1 )
			{
				// If there is not an edit layer on the base log, add it.
				CDisableUndoScopeGuard disableUndoSG;
				pBaseLog->AddNewLayer();
			}
		}
		else if ( nLayers == 2 )
		{
			// If there is currently an edit layer on the base log, remove it.
			CDisableUndoScopeGuard disableUndoSG;
			pBaseLog->RemoveLayerFromTail();
		}

		CDmeQuaternionLogLayer *pQuatLayer = CastElement< CDmeQuaternionLogLayer >( pBaseLog->GetLayer( pBaseLog->GetTopmostLayer() ) );
		CDmeVector3LogLayer *pEulerLayer = CastElement< CDmeVector3LogLayer >( pEditLog->GetLayer( pEditLog->GetTopmostLayer() ) );

		if ( bUseEditLayer )
		{
			CDisableUndoScopeGuard disableUndoSG;
			ConvertLogEulerToQuaternion( pEulerLayer, pQuatLayer );
		}
		else
		{
			ConvertLogEulerToQuaternion( pEulerLayer, pQuatLayer );
		}
	}
}

//-----------------------------------------------------------------------------
// Get the range of values within the specified time range
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::GetValueRangeForTime( DmeTime_t minTime, DmeTime_t maxTime, float &flMinValue, float &flMaxValue ) const
{
	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return false;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return false;
	
	DmeTime_t localMinTime = pChannelsClip->ToChildMediaTime( minTime, false );
	DmeTime_t localMaxTime = pChannelsClip->ToChildMediaTime( maxTime, false );

	DmAttributeType_t dataType = pEditLog->GetDataType();

	bool bValid = false;

	switch ( dataType )
	{
		case AT_VECTOR3:
			bValid = GetValueRangeForTime( CastElement< CDmeTypedLog< Vector > >( pEditLog ), localMinTime, localMaxTime, flMinValue, flMaxValue );
			if ( bValid )
			{
				const float flMinRange = 1.0f;
				if ( ( flMaxValue - flMinValue ) < flMinRange )
				{
					float center = ( flMaxValue + flMinValue ) * 0.5f;
					flMaxValue = center + ( flMinRange * 0.5f );
					flMinValue = center - ( flMinRange * 0.5f );
				}
			}
			break;
		case AT_FLOAT:
			bValid = GetValueRangeForTime( CastElement< CDmeTypedLog< float > >( pEditLog ), localMinTime, localMaxTime, flMinValue, flMaxValue );
			if ( bValid )
			{
				flMinValue = MIN( flMinValue, 0.0f );
				flMaxValue = MAX( flMaxValue, 1.0f );
			}
			break;
		default:
			Assert( !"Log type not supported for curve editing" );
			break;
	}

	return bValid;
}


//-----------------------------------------------------------------------------
// Get the range of values within the specified time range for the specified log 
//-----------------------------------------------------------------------------
template < typename T >
bool CDmeGraphEditorCurve::GetValueRangeForTime( CDmeTypedLog< T > *pEditLog, DmeTime_t minTime, DmeTime_t maxTime, float &flMinValue, float &flMaxValue ) const
{
	CDmeTypedLogLayer< T > *pBaseLayer = pEditLog->GetLayer( 0 );
	if ( pBaseLayer == NULL )
		return false;

	int nNumKeys = pBaseLayer->GetKeyCount();

	int nFirstKey = -1;
	int nLastKey = -1;

	// Find the range of keys that lie within the specified time range
	int nKeyIndex = 0;
	while ( nKeyIndex < nNumKeys )
	{
		DmeTime_t keyTime = pBaseLayer->GetKeyTime( nKeyIndex );
		if ( keyTime > minTime )
		{
			if ( keyTime < maxTime )
			{
				nFirstKey = nKeyIndex;
			}
			break;
		}
		++nKeyIndex;
	}

	if ( nFirstKey >= 0 )
	{
		nKeyIndex = nFirstKey;
		while ( nKeyIndex < nNumKeys )
		{
			DmeTime_t keyTime = pBaseLayer->GetKeyTime( nKeyIndex );
			if ( keyTime > maxTime )
				break;
			nLastKey = nKeyIndex;
			++nKeyIndex;
		}

		Assert( nLastKey < nNumKeys );
		Assert( nLastKey >= nFirstKey );
	}

	flMinValue = FLT_MAX;
	flMaxValue = -FLT_MAX;
	bool bValid = false;

	// Walk through the active components and update the min and max values using the values at
	// the start and end time plus the values of all of the keys within the time range.
	int nNumComponents = GetNumComponents();
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		if ( IsComponentVisible( iComp ) )
		{
			float flValue = pEditLog->GetComponent( minTime, iComp );
			flMinValue = MIN( flValue, flMinValue );
			flMaxValue = MAX( flValue, flMaxValue );
			
			flValue = pEditLog->GetComponent( maxTime, iComp );
			flMinValue = MIN( flValue, flMinValue );
			flMaxValue = MAX( flValue, flMaxValue );

			if ( ( nFirstKey >= 0 ) && ( nLastKey >= nFirstKey ) )
			{		
				for ( int iKey = nFirstKey ; iKey <= nLastKey; ++iKey )
				{
					flValue = GetComponent( pEditLog->GetKeyValue( iKey ), iComp );
					flMinValue = MIN( flValue, flMinValue );
					flMaxValue = MAX( flValue, flMaxValue );
				}
			}
			bValid = true;
		}
	}

	return bValid;
}




//-----------------------------------------------------------------------------
// Find the key on the specified component at the specified time
//-----------------------------------------------------------------------------
int CDmeGraphEditorCurve::FindKeyAtLocalTime( DmeTime_t localTime, int nComponent ) const
{
	Assert( nComponent < MAX_COMPONENTS );
	if ( nComponent >= MAX_COMPONENTS )
		return -1;

	int nKeys = m_KeyList[ nComponent ].Count();
	for ( int iKey = 0; iKey < nKeys; ++iKey )
	{
		const CDmeCurveKey *pKey = m_KeyList[ nComponent ][ iKey ];
		Assert( pKey );
		if ( pKey == NULL )
			continue;

		if ( ( pKey->GetTime() == localTime ) && ( pKey->GetComponent() == nComponent ) )
		{
			return iKey;
		}
	}

	return -1;
}



//-----------------------------------------------------------------------------
// Get the shot relative time of the specified key
//-----------------------------------------------------------------------------
DmeTime_t CDmeGraphEditorCurve::GetKeyShotTime( int nKeyIndex, int nComponent ) const
{
	Assert( nComponent < MAX_COMPONENTS );
	if ( nComponent >= MAX_COMPONENTS )
		return DMETIME_INVALID;

	if ( nKeyIndex > m_KeyList[ nComponent ].Count() )
		return DMETIME_INVALID;

	CDmeCurveKey *pKey = m_KeyList[ nComponent][ nKeyIndex ];
	if ( pKey == NULL )
		return DMETIME_INVALID;

	return GetKeyShotTime( pKey );
}


//-----------------------------------------------------------------------------
// Get the shot relative time of the specified key
//-----------------------------------------------------------------------------
DmeTime_t CDmeGraphEditorCurve::GetKeyShotTime( CDmeCurveKey *pKey ) const
{
	DmeTime_t keyTime = DMETIME_INVALID;
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();

	if ( pChannelsClip )
	{
		DmeTime_t keyChannelTime = pKey->GetTime();
		keyTime = pChannelsClip->FromChildMediaTime( keyChannelTime, false );
	}
	
	return keyTime;
}


//-----------------------------------------------------------------------------
// Get the shot relative time of the key and its tangents
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::GetKeyShotTimes( CDmeCurveKey *pKey, DmeTime_t &keyTime, DmeTime_t &inTime, DmeTime_t &outTime ) const
{	
	keyTime = DMETIME_INVALID;
	inTime  = DMETIME_INVALID;
	outTime = DMETIME_INVALID;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();

	if ( pChannelsClip )
	{
		DmeTime_t keyChannelTime = pKey->GetTime();
		keyTime = pChannelsClip->FromChildMediaTime( keyChannelTime, false );
		inTime  = pChannelsClip->FromChildMediaTime( keyChannelTime - pKey->GetInTime(), false );
		outTime = pChannelsClip->FromChildMediaTime( keyChannelTime + pKey->GetOutTime(), false );
	}
}


//-----------------------------------------------------------------------------
// Find the index of the specified key. 
//-----------------------------------------------------------------------------
int CDmeGraphEditorCurve::FindKeyIndex( const CDmeCurveKey *pKey ) const
{
	if ( pKey == NULL )
		return -1;

	const CDmaElementArray< CDmeCurveKey > &keyArray = m_KeyList[ pKey->GetComponent() ];
	
	int nNumKeys = keyArray.Count();
	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{
		if ( keyArray[ iKey ] == pKey )
			return iKey;
	}

	return -1;
}


//-----------------------------------------------------------------------------
// Find the neighboring keys of the specified key
//-----------------------------------------------------------------------------
int CDmeGraphEditorCurve::FindKeyNeighbors( const CDmeCurveKey *pKey, CDmeCurveKey *&pPreviousKey, CDmeCurveKey *&pNextKey ) const
{
	// Always set the return values to null.
	pPreviousKey = NULL;
	pNextKey = NULL;

	if ( pKey == NULL )
		return -1;

	int nComponent = pKey->GetComponent();
	if ( nComponent >= MAX_COMPONENTS )
		return -1;

	// Find the index of the key in the key array. The only reason this should fail is 
	// if the key specified does not actually belong to the curve.
	int index = FindKeyIndex( pKey );
	Assert( index >= 0 );
	if ( index < 0 )
		return -1;

	FindKeyNeighbors( index, nComponent, pPreviousKey, pNextKey );

	return index;
}


//-----------------------------------------------------------------------------
// Find the neighboring keys of the key with the specified index
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::FindKeyNeighbors( int nKeyIndex, int nComponent, CDmeCurveKey *&pPreviousKey, CDmeCurveKey *&pNextKey  ) const
{
	// Given the index of the key in the array, finding its neighbors is trivial since the 
	// array is in order by time, they are just the previous and next elements in the array.
	const CDmaElementArray< CDmeCurveKey > &keyArray = m_KeyList[ nComponent ];
	if ( nKeyIndex > 0 )
	{
		pPreviousKey = keyArray[ nKeyIndex - 1 ];
	}
	if ( ( nKeyIndex + 1 ) < keyArray.Count() ) 
	{
		pNextKey = keyArray[ nKeyIndex + 1 ];
	}
}


//-----------------------------------------------------------------------------
// Find the previous neighbors of the key using the stored key ordering list
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::FindOldKeyNeighbors( const CDmeCurveKey *pKey, CDmeCurveKey *&pPreviousKey, CDmeCurveKey *&pNextKey ) const
{
	// Always set the return values to null.
	pPreviousKey = NULL;
	pNextKey = NULL;

	if ( pKey == NULL )
		return false;

	int nComponent = pKey->GetComponent();
	if ( nComponent >= MAX_COMPONENTS )
		return false;

	// Find the index of the key in the key array. The only reason this will fail if the old key 
	// array has not been populated or if the key specified does not actually belong to the curve.
	const CUtlVector< CDmeCurveKey * > &keyArray = m_OldKeyList[ nComponent ];
	
	int nKeyIndex = -1;
	int nNumKeys = keyArray.Count();
	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{
		if ( keyArray[ iKey ] == pKey )
		{
			nKeyIndex = iKey;
			break;
		}
	}

	if ( nKeyIndex < 0 )
		return false;

	// Given the index of the key in the array, finding its neighbors is trivial since the 
	// array is in order by time, they are just the previous and next elements in the array.
	if ( nKeyIndex > 0 )
	{
		pPreviousKey = keyArray[ nKeyIndex - 1 ];
	}
	if ( ( nKeyIndex + 1 ) < keyArray.Count() )
	{
		pNextKey = keyArray[ nKeyIndex + 1 ];
	}

	return true;
}


//-----------------------------------------------------------------------------
// Find the key which was previously at the first key of the curve segment 
// containing the specified time.
//-----------------------------------------------------------------------------
const CDmeCurveKey *CDmeGraphEditorCurve::FindOldSegmentForTime( DmeTime_t time, int nComponent ) const
{
	if ( nComponent >= MAX_COMPONENTS )
		return NULL;

	const CUtlVector< CDmeCurveKey * > &keyArray = m_OldKeyList[ nComponent ];
	int nKeys = keyArray.Count();
	if ( nKeys <= 0 )
		return NULL;

	if ( time < keyArray[ 0 ]->GetPreviousTime() )
		return NULL;

	const CDmeCurveKey *pPrevKey = NULL;
	for ( int iKey = 0; iKey < nKeys; ++iKey )
	{
		const CDmeCurveKey *pKey = keyArray[ iKey ];
		Assert( pKey );
		Assert( pKey->m_bOldValuesValid );
		DmeTime_t oldKeyTime = pKey->GetPreviousTime();
		if ( oldKeyTime > time )
			return pPrevKey;
		
		pPrevKey = pKey;
	
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Build the clip stack for channel used by the the curve
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::BuildClipStack( DmeClipStack_t *pClipStack, CDmeClip *pRoot, CDmeClip *pShot ) const
{
	if ( ( pRoot == NULL ) || ( pShot == NULL ) )
		return false;

	if ( m_Channel.GetElement() == NULL	)
		return false;

	return m_Channel->BuildClipStack( pClipStack, pRoot, pShot );
}


//-----------------------------------------------------------------------------
// Get the channels clip to which the channel of the curve belongs
//-----------------------------------------------------------------------------
CDmeChannelsClip *CDmeGraphEditorCurve::GetChannelsClip() const
{
	CDmeChannelsClip *pChannelsClip = FindAncestorReferencingElement< CDmeChannelsClip >( m_Channel );
	return pChannelsClip;
}


//-----------------------------------------------------------------------------
// Mark all components as not being visible
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ClearComponents()
{
	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return;

	DmAttributeType_t attributeType = pLog->GetDataType();
	if ( ( attributeType == AT_VECTOR3 ) || ( attributeType == AT_QUATERNION ) )
	{		
		SetValue< bool >( "xVisible", false );
		SetValue< bool >( "yVisible", false );
		SetValue< bool >( "zVisible", false );
	}
}


//-----------------------------------------------------------------------------
// Add the specified components to the current set of components
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::UpdateComponents( LogComponents_t nComponentFlags )
{
	CDmeLog *pBaseLog = m_Channel->GetLog();
	if ( pBaseLog == NULL )
		return;
		
	DmAttributeType_t attributeType = pBaseLog->GetDataType();
	if ( ( attributeType == AT_VECTOR3 ) || ( attributeType == AT_QUATERNION ) )
	{
		if ( nComponentFlags & LOG_COMPONENTS_X )
		{
			SetValue< bool >( "xVisible", true );
		}
		if ( nComponentFlags & LOG_COMPONENTS_Y )
		{
			SetValue< bool >( "yVisible", true );
		}
		if ( nComponentFlags & LOG_COMPONENTS_Z )
		{
			SetValue< bool >( "zVisible", true );
		}
	}

}


//-----------------------------------------------------------------------------
// Get the flag specifying which components of the log are to be displayed.
//-----------------------------------------------------------------------------
LogComponents_t CDmeGraphEditorCurve::GetComponentFlags() const
{
	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return LOG_COMPONENTS_NONE;

	LogComponents_t nComponentFlags = LOG_COMPONENTS_NONE;

	if ( pLog->GetDataType() == AT_VECTOR3 )
	{
		nComponentFlags	|= IsVisibleX() ? LOG_COMPONENTS_X : LOG_COMPONENTS_NONE;
		nComponentFlags |= IsVisibleY() ? LOG_COMPONENTS_Y : LOG_COMPONENTS_NONE;
		nComponentFlags |= IsVisibleZ() ? LOG_COMPONENTS_Z : LOG_COMPONENTS_NONE;
	}

	return nComponentFlags;
}


//-----------------------------------------------------------------------------
// Get the number of components in the curve
//-----------------------------------------------------------------------------
int CDmeGraphEditorCurve::GetNumComponents() const
{
	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return 0;
	
	return pLog->GetNumBookmarkComponents();
}


//-----------------------------------------------------------------------------
// Determine if the component specified by index is visible
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::IsComponentVisible( int componentIndex ) const
{
	CDmeChannel *pChannel = m_Channel;
	if ( pChannel == NULL )
		return false;

	CDmeLog *pLog = m_EditLog;
	if ( pLog == NULL )
		return false;

	DmAttributeType_t attributeType = pLog->GetDataType();
	if ( attributeType == AT_VECTOR3 )
	{
		switch ( componentIndex )
		{
		case 0:
			return IsVisibleX();
			break;
		case 1:
			return IsVisibleY();
			break;
		case 2:
			return IsVisibleZ();
			break;
		}
	}
	else if ( componentIndex == 0 )
	{
		return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Determine if the specified component is selected 
//-----------------------------------------------------------------------------
bool CDmeGraphEditorCurve::IsComponentSelected( int nComponentIndex ) const
{
	return ( ( m_ComponentSelection & ( 1 << nComponentIndex ) ) != 0 );
}


//-----------------------------------------------------------------------------
// Set the selected state of the component
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::SetComponentSelection( LogComponents_t nComponentFlags, SelectionMode_t selectionMode )
{	
	int nSelectionFlags = m_ComponentSelection;

	switch ( selectionMode )
	{
		case SELECT_ADD:   
		case SELECT_SET:
			nSelectionFlags |= nComponentFlags;
			break;
		case SELECT_REMOVE: 
			nSelectionFlags &= ~nComponentFlags; 
			break;
		case SELECT_TOGGLE: 
			nSelectionFlags ^= nComponentFlags; 
			break;
		default:
			break;
	}

	m_ComponentSelection = nSelectionFlags;
}


//-----------------------------------------------------------------------------
// Clear the component selection of the curve
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::ClearComponentSelection()
{
	m_ComponentSelection = 0;
}


//-----------------------------------------------------------------------------
// Get all of the keys for the components specified by the provided flags
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::GetKeysForComponents( CUtlVector< CDmeCurveKey * > &keyList, LogComponents_t nComponentFlags ) const
{
	if ( nComponentFlags == LOG_COMPONENTS_NONE )
		return;

	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return;

	int nNumComponents = pEditLog->GetNumBookmarkComponents();

	// Compute the number of keys on the components specified by the component flags 
	// and then pre-allocate the required space in the array of keys to be returned.
	int nNumTotalKeys = 0;
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		if ( ( ( 1 << iComp ) & nComponentFlags ) != 0 )
		{
			nNumTotalKeys = GetNumKeys( iComp );
		}
	}
	keyList.EnsureCapacity( keyList.Count() + nNumTotalKeys );
	
	// Add all of the keys on the specified components to the list of keys.
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		if ( ( ( 1 << iComp ) & nComponentFlags ) != 0 )
		{
			int nNumCompKeys = GetNumKeys( iComp );
			for ( int iKey = 0; iKey < nNumCompKeys; ++iKey )
			{
				keyList.AddToTail( m_KeyList[ iComp ][ iKey ] );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Get the value of the specified component of the edit log at the specified 
// time
//-----------------------------------------------------------------------------
float CDmeGraphEditorCurve::GetEditValue( DmeTime_t shotTime, int nComponentIndex ) const
{

	CDmeLog *pEditLog = m_EditLog;
	if ( pEditLog == NULL )
		return 0;

	int nNumComponents = pEditLog->GetNumBookmarkComponents();
	if ( ( nComponentIndex < 0 ) || ( nComponentIndex >= nNumComponents ) )
		return 0;

	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return 0;

	DmeTime_t localTime = pChannelsClip->ToChildMediaTime( shotTime, false );
	float flValue = pEditLog->GetComponent( localTime, nComponentIndex );
	
	return flValue;
}


//-----------------------------------------------------------------------------
// Initialize the edit log, for quaternion logs this creates a new vector log 
// and performs to conversion to Euler angles, for all other log types it 
// simply sets the edit log to be the original log.
//-----------------------------------------------------------------------------
void CDmeGraphEditorCurve::InitializeEditLog( DmeFramerate_t framerate, const DmeClipStack_t &clipstack )
{
	CDmeChannel *pChannel = m_Channel;
	if ( pChannel == NULL )
		return;

	CDmeLog *pLog = pChannel->GetLog();
	if ( pLog == NULL )
		return;
	
	CDmeChannelsClip *pChannelsClip = GetChannelsClip();
	if ( pChannelsClip == NULL )
		return;
	
	// If the log is empty, add a sample at the current value and time this is the simplest way to 
	// make sure the graph editor displays and writes the correct values when handed an empty log.
	if ( pLog->IsEmpty() )
	{
		pLog->SetKey( pChannel->GetCurrentTime(), pChannel->GetFromAttribute(), pChannel->GetFromArrayIndex() );
	}

	DmAttributeType_t attributeType = pLog->GetDataType();
	if ( attributeType == AT_QUATERNION )
	{
		// The quaternion edit log is temporary, so changes to it are not undo-able.
		CDisableUndoScopeGuard disableUndoSG;

		CDmeQuaternionLog *pQuaternionLog = CastElement< CDmeQuaternionLog >( pLog );
		if ( pQuaternionLog )
		{		
			CDmeVector3Log *pEulerLog = CreateElement< CDmeVector3Log >( "vector3_euler_log", GetFileId() );
			if ( pEulerLog )
			{	
				m_EditLog = pEulerLog;
				const CDmeQuaternionLogLayer *pSrcLayer = pQuaternionLog->GetLayer( pQuaternionLog->GetTopmostLayer() );
				CDmeVector3LogLayer *pDstLayer = pEulerLog->GetLayer( pEulerLog->GetTopmostLayer() );

				DmeClipStack_t localClipStack;
				localClipStack = clipstack;
				localClipStack.AddClipToTail( pChannelsClip );

				ConvertLogQuaterionToEuler( pSrcLayer, pDstLayer, framerate, localClipStack );
			}
		}
	}
	else
	{
		m_EditLog = pLog;
	}
}


//-----------------------------------------------------------------------------
// Compute the crc of the log associated with channel
//-----------------------------------------------------------------------------
CRC32_t CDmeGraphEditorCurve::ComputeLogCRC() const
{
	CDmeLog *pLog = m_Channel->GetLog();
	if ( pLog == NULL )
		return 0;

	// Write all of the log data into a temporary buffer
	CUtlBuffer logData;
	g_pDataModel->Serialize( logData, "binary", "dmx", pLog->GetHandle() );
	
	// Now compute the CRC of all of the data in the buffer
	CRC32_t resultCRC = CRC32_ProcessSingleBuffer( logData.Base(), logData.TellMaxPut() );
	return resultCRC;
}


//-----------------------------------------------------------------------------
// Construct a log of Quaternion values by converting the provided log of Euler
// values.
//-----------------------------------------------------------------------------
bool ConvertLogEulerToQuaternion( const CDmeVector3LogLayer *pSrcLayer, CDmeQuaternionLogLayer *pDstLayer )
{
	if ( ( pSrcLayer == NULL ) || ( pDstLayer == NULL ) )
		return false;

	CUtlVector< DmeTime_t > times;
	CUtlVector< Quaternion > quaternionValues;
	
	int nKeys = pSrcLayer->GetKeyCount();
	times.SetSize( nKeys );
	quaternionValues.SetSize( nKeys );

	Vector radianEuler;

	for ( int iKey = 0; iKey < nKeys; ++iKey )
	{
		times[ iKey ] = pSrcLayer->GetKeyTime( iKey );

		const Vector &eulerValue = pSrcLayer->GetKeyValue( iKey );
		radianEuler.x = DEG2RAD( eulerValue.x );
		radianEuler.y = DEG2RAD( eulerValue.y );
		radianEuler.z = DEG2RAD( eulerValue.z );

		Quaternion &quatValue = quaternionValues[ iKey ];
		EulerToQuaternion( radianEuler, quatValue );		
	}

	pDstLayer->SetAllKeys( times, quaternionValues );

	return true;
}


//-----------------------------------------------------------------------------
// Construct a log of Euler rotation values by converting the provided log of
// quaternion values. Note that sampling is performed because a linear 
// interpolation of euler angles is not equivalent to a linear interpolation of
// quaternion values, so a rotation which may be represented by a single pair
// of quaternion values may need many euler samples. 
//-----------------------------------------------------------------------------
bool ConvertLogQuaterionToEuler( const CDmeQuaternionLogLayer *pSrcLayer, CDmeVector3LogLayer *pDstLayer, DmeFramerate_t framerate, const DmeClipStack_t &clipstack  )
{
	if ( ( pSrcLayer == NULL) || ( pDstLayer == NULL ) )
		return false;

	CUtlVector< DmeTime_t > sampleTimes;

	int nSrcKeys = pSrcLayer->GetKeyCount();
	if ( nSrcKeys > 0 )
	{
		// Sample the source layer at twice the frame rate interval
		DmeFramerate_t sampleRate = framerate;
		sampleRate *= 2;

		// Compute the approximate number of times that will be sampled based on the sampling frequency 
		// and the time range of the source log and the pre-allocate the sample times vector.
		DmeTime_t startTime = pSrcLayer->GetKeyTime( 0 );
		DmeTime_t endTime = pSrcLayer->GetKeyTime( nSrcKeys - 1 );

		// Compute the time of the first sample location
		DmeTime_t globalStartTime = clipstack.FromChildMediaTime( startTime, false );
		DmeTime_t globalEndTime = clipstack.FromChildMediaTime( endTime, false );
		DmeTime_t globalSampleTime = globalStartTime;
		
		int nNumKeys = pSrcLayer->GetKeyCount();
		int nApproxNumSamples = ( ( globalEndTime - globalStartTime ) / sampleRate.GetTimePerFrame() ) + 2 + nNumKeys;
		sampleTimes.EnsureCapacity( nApproxNumSamples );

		// Build a list of all of the times at which the source layer is to be sampled
		if ( nSrcKeys > 1 )
		{
			int nKeyIndex = 1;
			DmeTime_t keyTime = pSrcLayer->GetKeyTime( nKeyIndex );
			DmeTime_t sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );

			while ( globalSampleTime < globalEndTime )
			{
				sampleTimes.AddToTail( sampleTime );
				DmeTime_t lastSampleTime = sampleTime;
				
				globalSampleTime = globalSampleTime.TimeAtNextFrame( sampleRate );
				sampleTime = clipstack.ToChildMediaTime( globalSampleTime, false );		
				
				while ( ( nKeyIndex < nNumKeys ) && ( keyTime < sampleTime ) && ( keyTime < endTime ) )
				{
					if ( keyTime > lastSampleTime )
					{
						sampleTimes.AddToTail( keyTime );
					}
					keyTime = pSrcLayer->GetKeyTime( ++nKeyIndex );
				}
				Assert( endTime > sampleTimes.Tail() );
			}
		}
		sampleTimes.AddToTail( endTime );
	}
	else
	{
		sampleTimes.AddToTail( DMETIME_ZERO );
	}
		

	// Iterate through all of the samples times, get the quaternion value, convert 
	// to euler angles and add the euler values to the Euler angle log.
	Vector rotation = Vector( 0, 0, 0 );
	Vector absRotation = Vector( 0, 0, 0 );
	CUtlVector< Vector > eulerAngles;
	CUtlVector< Quaternion > filteredQuats;
	
	int nNumSamples = sampleTimes.Count();
	eulerAngles.SetSize( nNumSamples );

	Quaternion quatValue = quat_identity;
	for ( int iSample = 0; iSample < nNumSamples; ++iSample )
	{
		DmeTime_t sampleTime = sampleTimes[ iSample ];
	
		quatValue = pSrcLayer->GetValue( sampleTime );
		QuaternionToEuler( quatValue, rotation, absRotation );
		Vector &euler = eulerAngles[ iSample ];
		euler.x = RAD2DEG( absRotation.x );
		euler.y = RAD2DEG( absRotation.y );
		euler.z = RAD2DEG( absRotation.z );
	}

	pDstLayer->SetAllKeys( sampleTimes, eulerAngles );

	// Because a re-sampling was done to ensure the quaternion interpolation 
	// is properly represented we have have added a large number of samples 
	// that were not actually needed among those that were. Perform the 
	// general purpose cleanup to remove the unnecessary samples.
	pDstLayer->RemoveRedundantKeys( true );

	return true;	
}


//-----------------------------------------------------------------------------
// Compute the deltas between two Euler rotation values
//-----------------------------------------------------------------------------
void ComputeRotationDelta( Vector &deltaRot, const Vector &rotation, const Vector &prevRotation )
{
	static const float twoPI = M_PI_F * 2.0f;

	deltaRot.x = rotation.x - prevRotation.x;
	deltaRot.x = ( deltaRot.x >  M_PI_F ) ? deltaRot.x - twoPI : deltaRot.x;
	deltaRot.x = ( deltaRot.x < -M_PI_F ) ? deltaRot.x + twoPI : deltaRot.x;

	deltaRot.y = rotation.y - prevRotation.y;
	deltaRot.y = ( deltaRot.y >  M_PI_F ) ? deltaRot.y - twoPI : deltaRot.y;
	deltaRot.y = ( deltaRot.y < -M_PI_F ) ? deltaRot.y + twoPI : deltaRot.y;

	deltaRot.z = rotation.z - prevRotation.z;
	deltaRot.z = ( deltaRot.z >  M_PI_F ) ? deltaRot.z - twoPI : deltaRot.z;
	deltaRot.z = ( deltaRot.z < -M_PI_F ) ? deltaRot.z + twoPI : deltaRot.z;
}


static const float syRange = 0.9999f;

//-----------------------------------------------------------------------------
// Convert the provided euler angle to a quaternion, using x,y,z rotation 
// order. This is a specialized function designed for use when the quaternion
// will be converted back to a euler angle, as it favors making the quaternion
// easy to convert back to euler over accuracy.
//-----------------------------------------------------------------------------
void EulerToQuaternion( const Vector &euler, Quaternion &quat )
{
	static const float yRange = asin( syRange );
	static const float yDelta = ( M_PI * 0.5 ) - yRange;	

	float dsy, dcy;
	SinCos( euler.y, &dsy, &dcy );
	RadianEuler vAngle( euler.x, euler.y, euler.z );

	// If the y is to close to +- 90 it will cause issues with the 
	// quaternion to euler conversion, bump it off 90 very small amount.
	if ( ( dsy > syRange ) || ( dsy < -syRange ) )
	{		
		if ( ( dsy >= 0 ) && ( dcy >= 0 ) || ( ( dsy < 0 ) && ( dcy < 0 ) ) )
		{
			vAngle.y = vAngle.y - yDelta;
		}
		else
		{
			vAngle.y = vAngle.y + yDelta;
		}
	
	#ifdef _DEBUG
		dsy = sin( vAngle.y );
		Assert( dsy <= syRange );
		Assert( dsy >= -syRange );
	#endif
	}

	AngleQuaternion( vAngle, quat );		
}


//-----------------------------------------------------------------------------
// Convert the specified quaternion orientation to an Euler rotation, using 
// the previous Euler rotation value to resolve gimbal issues.
//-----------------------------------------------------------------------------
void QuaternionToEuler( const Quaternion &q, Vector &rotation, Vector &absRotation )
{
	// Construct the matrix values from the quaternion. This code comes 
	// directly from QuaternionMatrix(), but does not calculate m20 as 
	// it is not required for the rotation calculations.
	float m00 = 1.0 - 2.0 * q.y * q.y - 2.0 * q.z * q.z;
	float m01 = 2.0 * q.x * q.y + 2.0 * q.w * q.z;
	float m02 = 2.0 * q.x * q.z - 2.0 * q.w * q.y;

	float m10 = 2.0 * q.x * q.y - 2.0 * q.w * q.z;
	float m11 = 1.0 - 2.0 * q.x * q.x - 2.0 * q.z * q.z;
	float m12 = 2.0 * q.y * q.z + 2.0 * q.w * q.x;

	//float m20 = 2.0 * q.x * q.z + 2.0 * q.w * q.y;
	//float m21 = 2.0 * q.y * q.z - 2.0 * q.w * q.x;
	float m22 = 1.0 - 2.0 * q.x * q.x - 2.0 * q.y * q.y;


	// Now that we have the matrix values compute the Euler angles by decomposing the rotation matrix:
	//
	// Let Sx = sin( x ), Cx = cos( x ), Sy = sin( y ) Cy = cos( y ), Sz = sin( z ), Cz = cos( z )
	//
	// Then the rotation matrices for each axis are:
	// Rx = |  1    0    0  |      Ry = |  Cy   0  -Sy  |      Rz = |  Cz  Sz   0  |
	//      |  0   Cx   Sx  |           |   0   1    0  |           | -Sz  Cz   0  |
	//      |  0  -Sx   Cx  |           |  Sy   0   Cy  |           |   0   0   1  |
	//
	// Rxy = |  Cy      0   -Sy  |
	//       |  SxSy   Cx  SxCy  |
	//       |  CxSy  -Sx  CxCy  |
	//
	// Rxyz = |  CyCz            CySz            -Sy  |
	//        |  SxSyCz - CxSz   SxSySz + CxCz  SxCy  |
	//        |  CxSyCz + SxSz   CxSySz - SxCz  CxCy  |
	//
	// Given the above rotation matrix we can find the rotations
	// about each axis based on the matrix element values:
	// m02 = -Sy
	// y = asin( -m02 )
	//
	// SxCy / CxCy = Sx/Cx = tan( x )
	// m12 = SxCy
	// m22 = CxCy
	// x = atan2( m12, m22 )
	//
	// CySz / CySz = Sz/Cz = tan( z )
	// m01 = CySz
	// m00 = CyCz 
	// z = atan2( m01, m00 )
	// 
	// Note however there are two catches:
	// 1. the range of asin() is [ -PI/2, PI/2 ], so we will not get half the range of rotation for y.
	// 2. If y = PI or -PI, cos( y ) = 0, invalidating the equations for x and z.
	// 
	// To handle the first case we must determine if the rotation of y is actually greater than PI or 
	// less than -PI, to do this we could look at cos( y ), but all cos( y ) terms are dependent on
	// other unknowns. Instead we compute the final results for both cases and then choose the one
	// which minimizes the delta from the previous rotation.
	//
	// To handle the second case we simply look at m02 ( -sin( y ) ), if it is 1 or very close to 1
	// we know that y is rotated at a right angle meaning x and z have the same affect, so either 
	// can be arbitrarily set to 0. Again both options are calculated and the one that produces 
	// the smallest delta is used.

	Vector rotA;
	Vector rotB;

	if ( ( m02 > syRange ) || ( m02 < -syRange ) )
	{
		m02 = clamp( m02, -1.0, 1.0 );	

		float sy = -m02;
		float sx, cx, sz, cz;

		// First solve for x using the previous z rotation
		SinCos( rotation.z, &sz, &cz );

		if ( fabs( sz ) < 0.00001f )
		{	
			sx = m10 / ( sy * cz );
			cx = m11 / ( cz );
		}
		else
		{
			sx = ( m11 + ( m10 * cz ) / sz ) / ( sy * sz + ( sy * cz * cz ) / sz );
			cx = ( ( sx * sy * cz ) - m10 ) / sz;
		}

		rotA.x = atan2( sx, cx );
		rotA.y = asin( sy );
		rotA.z = rotation.z;
		
				
		// Now solve for z using the previous x rotation
		SinCos( rotation.x, &sx, &cx );

		if ( fabs( cx ) < 0.00001f )
		{
			cz = m10 / ( sx * sy );
			sz = m11 / ( sx * sy );
		}
		else
		{
			cz = ( m11 + m10 * ( sx * sy / cx ) ) / ( ( sx * sx * sy * sy ) / cx + cx );
			sz = ( sx * sy * cz - m10 ) / cx;
		}

		rotB.x = rotation.x;
		rotB.y = rotA.y;
		rotB.z = atan2( sz, cz );

		/*
		RadianEuler vAngleA( rotA.x, rotA.y, rotA.z );
		RadianEuler vAngleB( rotB.x, rotB.y, rotB.z );
		
		Quaternion quatA, quatB;
		AngleQuaternion( vAngleA, quatA );		
		AngleQuaternion( vAngleB, quatB );		

		float flAngleDiffA = QuaternionAngleDiff( q, quatA );
		float flAngleDiffB = QuaternionAngleDiff( q, quatB );
		Assert( flAngleDiffA < 2.0f );
		Assert( flAngleDiffB < 2.0f );
		*/
	}
	else
	{
		rotA.y = asin( -m02 );
		rotA.x = atan2( m12, m22 );
		rotA.z = atan2( m01, m00 );

		rotB.y = M_PI_F - rotA.y;
		rotB.x = rotA.x + ( ( rotA.x > 0 ) ? -M_PI_F : M_PI_F ); // atan2( -m12, -m22 );
		rotB.z = rotA.z + ( ( rotA.z > 0 ) ? -M_PI_F : M_PI_F ); // atan2( -m01, -m00 );
	}

	Vector deltaA;
	Vector deltaB;
	ComputeRotationDelta( deltaA, rotA, rotation );
	ComputeRotationDelta( deltaB, rotB, rotation );

	float diffA = ( deltaA.x * deltaA.x ) + ( deltaA.y * deltaA.y ) + ( deltaA.z * deltaA.z );
	float diffB = ( deltaB.x * deltaB.x ) + ( deltaB.y * deltaB.y ) + ( deltaB.z * deltaB.z );

	rotation = ( diffA <= diffB ) ? rotA : rotB;
	Vector deltaRot = ( diffA <= diffB ) ? deltaA : deltaB ;

	absRotation += deltaRot;
}

