//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a game temp ent
//
//=============================================================================
#include "cbase.h"
#include "dmegametempent.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier1/keyvalues.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/itoolentity.h"
#include "moviedoc.h"
#include "movieobjects/dmedag.h"
#include "dmepuppet.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeGameTempEnt, CDmeGameTempEnt );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeGameTempEnt::OnConstruction()
{
	m_bInSceneGraph = false;
	m_bActive.InitAndSet( this, "active", false, FATTRIB_HAS_CALLBACK );
	m_Visible.GetAttribute()->AddFlag( FATTRIB_HAS_CALLBACK );
}

void CDmeGameTempEnt::OnDestruction()
{
}

const char *g_pPositionalValueNames[] = 
{
	"origin", "start", "forcepos",
};
const char *g_pDirectionalValueNames[] = 
{
	"direction", "size", "vel", "normal", "force",
};
const char *g_pAngularValueNames[] = 
{
	"angles",
};

bool MatchesVectorPrefix( const char *pStr, const char *pPrefix )
{
	const char *pSuffix = StringAfterPrefix( pStr, pPrefix );
	if ( !pSuffix )
		return false;

	if ( !pSuffix[0] || pSuffix[1] )
		return false;

	char c = tolower( pSuffix[0] );
	return c == 'x' || c == 'y' || c == 'z';
}

int FindMatchingVectorPrefix( const char *pStr, const char **pPrefixArray, int nPrefixArrayLen )
{
	for ( int i = 0; i < nPrefixArrayLen; ++i )
	{
		if ( MatchesVectorPrefix( pStr, pPrefixArray[ i ] ) )
			return i;
	}
	return -1;
}

void UpdateVectorPrefixMasks( const char *pStr, int &nPosMask, int &nDirMask, int &nAngMask )
{
	int nPos = FindMatchingVectorPrefix( pStr, g_pPositionalValueNames, ARRAYSIZE( g_pPositionalValueNames ) );
	if ( nPos >= 0 )
	{
		nPosMask |= ( 1 << nPos );
		return;
	}

	int nDir = FindMatchingVectorPrefix( pStr, g_pDirectionalValueNames, ARRAYSIZE( g_pDirectionalValueNames ) );
	if ( nDir >= 0 )
	{
		nDirMask |= ( 1 << nDir );
		return;
	}

	int nAng = FindMatchingVectorPrefix( pStr, g_pAngularValueNames, ARRAYSIZE( g_pAngularValueNames ) );
	if ( nAng >= 0 )
	{
		nAngMask |= ( 1 << nAng );
		return;
	}
}

#define CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz ) \
	V_strncpy( strx, pPrefix, sizeof( strx ) ); \
	V_strncat( strx, "x",     sizeof( strx ) ); \
	V_strncpy( stry, pPrefix, sizeof( stry ) ); \
	V_strncat( stry, "y",     sizeof( stry ) ); \
	V_strncpy( strz, pPrefix, sizeof( strz ) ); \
	V_strncat( strz, "z",     sizeof( strz ) )

//-----------------------------------------------------------------------------
// Convert to, from key values 
//-----------------------------------------------------------------------------
void CDmeGameTempEnt::LoadFromKeyValues( KeyValues *pKeyValues )
{
	int nPositionalMask = 0;
	int nDirectionalMask = 0;
	int nAngularMask = 0;

	KeyValues *pValue;
	for ( pValue = pKeyValues->GetFirstValue(); pValue; pValue = pValue->GetNextValue() )
	{
		const char *pName = pValue->GetName();
		if ( !Q_stricmp( pName, "time" ) || !Q_stricmp( pName, "name" ) || !Q_stricmp( pName, "delay" ) )
			continue;

		switch( pValue->GetDataType() )
		{
		case KeyValues::TYPE_STRING:
			SetValue( pName, pValue->GetString() );
			break;
		case KeyValues::TYPE_INT:
			SetValue( pName, pValue->GetInt() );
			break;
		case KeyValues::TYPE_FLOAT:
			SetValue( pName, pValue->GetFloat() );
			UpdateVectorPrefixMasks( pName, nPositionalMask, nDirectionalMask, nAngularMask );
			break;
		case KeyValues::TYPE_COLOR:
			SetValue( pName, pValue->GetColor() );
			break;
		case KeyValues::TYPE_PTR:
			{
				// Convert the ent index into a game model handle
				int nEntIndex = (int)pValue->GetPtr();
				if ( nEntIndex > 0 )
				{
					SetValue( pName, g_pMovieMaker->GetDocument()->FindGameModel( nEntIndex, false ) );
				}
			}
			break;
		}
	}

	if ( !nPositionalMask && !nDirectionalMask && !nAngularMask )
		return;

	matrix3x4_t matrix;
	GetAbsTransform( matrix );

	for ( int i = 0; i < ARRAYSIZE( g_pPositionalValueNames ); ++i )
	{
		if ( ( nPositionalMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pPositionalValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		Vector worldPos( pKeyValues->GetFloat( strx ), pKeyValues->GetFloat( stry ), pKeyValues->GetFloat( strz ) );
		Vector localPos;
		VectorITransform( worldPos, matrix, localPos );

		SetValue( strx, localPos.x );
		SetValue( stry, localPos.y );
		SetValue( strz, localPos.z );
	}

	for ( int i = 0; i < ARRAYSIZE( g_pDirectionalValueNames ); ++i )
	{
		if ( ( nDirectionalMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pDirectionalValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		Vector worldDir( pKeyValues->GetFloat( strx ), pKeyValues->GetFloat( stry ), pKeyValues->GetFloat( strz ) );
		Vector localDir;
		VectorIRotate( worldDir, matrix, localDir );

		SetValue( strx, localDir.x );
		SetValue( stry, localDir.y );
		SetValue( strz, localDir.z );
	}

	for ( int i = 0; i < ARRAYSIZE( g_pAngularValueNames ); ++i )
	{
		if ( ( nAngularMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pAngularValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		QAngle worldAng( pKeyValues->GetFloat( strx ), pKeyValues->GetFloat( stry ), pKeyValues->GetFloat( strz ) );
		QAngle localAng = TransformAnglesToLocalSpace( worldAng, matrix );

		SetValue( strx, localAng.x );
		SetValue( stry, localAng.y );
		SetValue( strz, localAng.z );
	}
}

bool CDmeGameTempEnt::StoreToKeyValues( KeyValues *pKeyValues )
{
	int nPositionalMask = 0;
	int nDirectionalMask = 0;
	int nAngularMask = 0;

	CDmAttribute *pAttribute;
	for ( pAttribute = FirstAttribute(); pAttribute; pAttribute = pAttribute->NextAttribute() )
	{
		if ( pAttribute->IsStandard() || pAttribute->IsFlagSet( FATTRIB_EXTERNAL ) )
 			continue;

		const char *pName = pAttribute->GetName();
		switch ( pAttribute->GetType() )
		{
		case AT_STRING:
			pKeyValues->SetString( pName, pAttribute->GetValueString() );
			break;
		case AT_FLOAT:
			pKeyValues->SetFloat( pName, pAttribute->GetValue<float>( ) );
			UpdateVectorPrefixMasks( pName, nPositionalMask, nDirectionalMask, nAngularMask );
			break;
		case AT_INT:
			pKeyValues->SetInt( pName, pAttribute->GetValue<int>( ) );
			break;
		case AT_COLOR:
			pKeyValues->SetColor( pName, pAttribute->GetValue<Color>( ) );
			break;
		case AT_ELEMENT:
			{
				CDmeDag *pDag = pAttribute->GetValueElement< CDmeDag >( );
				CDmePuppet *pPuppet = g_pMovieMaker->GetDocument()->FindPuppetFromGameModel( pDag );
				if ( !pPuppet )
					return false;
				pKeyValues->SetPtr( pName, (void*)pPuppet->GetRefEHandle().ToInt() );
			}
			break;
		}																    
	}

	if ( !nPositionalMask && !nDirectionalMask && !nAngularMask )
		return true;

	matrix3x4_t matrix;
	GetAbsTransform( matrix );

	for ( int i = 0; i < ARRAYSIZE( g_pPositionalValueNames ); ++i )
	{
		if ( ( nPositionalMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pPositionalValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		Vector localPos( GetValue< float >( strx ), GetValue< float >( stry ), GetValue< float >( strz ) );
		Vector worldPos;
		VectorTransform( localPos, matrix, worldPos );

		pKeyValues->SetFloat( strx, worldPos.x );
		pKeyValues->SetFloat( stry, worldPos.y );
		pKeyValues->SetFloat( strz, worldPos.z );
	}

	for ( int i = 0; i < ARRAYSIZE( g_pDirectionalValueNames ); ++i )
	{
		if ( ( nDirectionalMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pDirectionalValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		Vector localDir( GetValue< float >( strx ), GetValue< float >( stry ), GetValue< float >( strz ) );
		Vector worldDir;
		VectorRotate( localDir, matrix, worldDir );

		pKeyValues->SetFloat( strx, worldDir.x );
		pKeyValues->SetFloat( stry, worldDir.y );
		pKeyValues->SetFloat( strz, worldDir.z );
	}

	for ( int i = 0; i < ARRAYSIZE( g_pAngularValueNames ); ++i )
	{
		if ( ( nAngularMask & ( 1 << i ) ) == 0 )
			continue;

		const char *pPrefix = g_pAngularValueNames[ i ];
		char strx[ 32 ], stry[ 32 ], strz[ 32 ];
		CREATE_XYZ_STRINGS( pPrefix, strx, stry, strz );

		QAngle localAng( GetValue< float >( strx ), GetValue< float >( stry ), GetValue< float >( strz ) );
		QAngle worldAng = TransformAnglesToWorldSpace( localAng, matrix );

		pKeyValues->SetFloat( strx, worldAng.x );
		pKeyValues->SetFloat( stry, worldAng.y );
		pKeyValues->SetFloat( strz, worldAng.z );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Recursively render the Dag hierarchy
//-----------------------------------------------------------------------------
void CDmeGameTempEnt::MarkInSceneGraph( bool bInSceneGraph )
{
	m_bInSceneGraph = bInSceneGraph;
}


//-----------------------------------------------------------------------------
// Triggers the temp ent
//-----------------------------------------------------------------------------
void CDmeGameTempEnt::TriggerTempEnt()
{
	KeyValues *pKeyValues = new KeyValues( "TempEntity" );
	if ( StoreToKeyValues( pKeyValues ) )
	{
		CSuppressRecordingScopeGuard guard( g_pMovieMaker->GetDocument() );
		clienttools->TriggerTempEntity( pKeyValues );
	}
	pKeyValues->deleteThis();
}


//-----------------------------------------------------------------------------
// Called whem attributes change
//-----------------------------------------------------------------------------
void CDmeGameTempEnt::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	if ( ( pAttribute == m_Visible.GetAttribute() ) ||
		 ( pAttribute == m_bActive.GetAttribute() ) )
	{
		if ( m_bInSceneGraph && IsVisible() && ( m_bActive.Get() || g_pMovieMaker->GetDocument()->ShouldTriggerTempEntsOnDeactivate() ) )
		{
			TriggerTempEnt();
		}
		return;
	}
}
