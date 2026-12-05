// Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "dmetransformpath.h"
#include "toolutils/enginetools_int.h"
#include "moviemaker.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmetransformcontrol.h"
#include "MovieDoc.h"
#include "toolframework/ienginetool.h"
#include "vgui/ISurface.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "viewportarea.h"
#include "AnimationSetEditor.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmebookmark.h"
#include "sfm_renderutils.h"
#include "dmegameparticlesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
bool ScreenTransform( const Vector& point, Vector& screen );

void Path_t::GetAbsMatrix( const Vector &vecLocal, matrix3x4_t &transformMat, const matrix3x4_t *pParentDag )
{
	matrix3x4_t relativeOffset;
	SetIdentityMatrix( relativeOffset );
	PositionMatrix( vecLocal, relativeOffset );

	if ( pParentDag )
	{
		matrix3x4_t temp1;
		ConcatTransforms( *pParentDag, m_LocalToParent, temp1 );
		ConcatTransforms( temp1, relativeOffset, transformMat );
	}
	else
	{
		ConcatTransforms( m_Matrix, relativeOffset, transformMat );
	}
}


void Path_t::GetAbsOrigin( const Vector &vecLocal, Vector &pos, const matrix3x4_t *pParentDag )
{
	matrix3x4_t final;
	GetAbsMatrix( vecLocal, final, pParentDag );

	MatrixPosition( final, pos );
}


TransformPathContext_t::TransformPathContext_t() :
	m_rbHelper( 0, 0, LookupHelper_t::LessFunc )
{
	m_matModelTransform.Invalidate();
}

void TransformPathContext_t::Init( CDmeFilmClip *pShot, CDmElement *pControl, CDmeDag *pParentDag )
{
	m_hShot = pShot;
	m_hTargetDag = NULL;
	m_hControl = pControl;
	m_hParentDag = pParentDag;

	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( m_hControl );
	if ( pTransformControl )
	{
		m_hTargetDag = pTransformControl->GetDag();
	}
}

void TransformPathContext_t::SetParentDag( CDmeDag *pParentDag )
{
	m_hParentDag = pParentDag;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDmeTransformPath::CDmeTransformPath( CViewPortArea *pArea ) :
	m_pArea( pArea ),
	m_tPulseResetTime( DMETIME_ZERO ),
	m_pWhite( NULL ),
	m_bActive( false )
{
	m_vecLocal.Init();
	m_vecWorld.Init();

	COMPILE_TIME_ASSERT( NUM_STYLES == 2 );
	COMPILE_TIME_ASSERT( NUM_COLORS == 9 );

	m_pWhite.Init( "vgui/white", TEXTURE_GROUP_OTHER, false );
	if ( !m_pWhite )
	{
		Warning("Unable to load material vgui/white!\n");
	}
}

CDmeTransformPath::~CDmeTransformPath()
{
	if ( m_pWhite )
	{
		m_pWhite.Shutdown();
	}
}

const TransformPathContext_t &CDmeTransformPath::GetContext() const
{
	return m_Context;
}

void CDmeTransformPath::CopyFrom( const CDmeTransformPath &src )
{
	m_Context = src.GetContext();
	m_vecLocal = src.m_vecLocal;
	m_vecWorld = src.m_vecWorld;
}

const Vector &CDmeTransformPath::GetAbsOrigin() const
{
	return m_vecWorld;
}

void CDmeTransformPath::SetAbsOrigin( DmeTime_t t, const Vector &pos, bool resampleLogs )
{
	m_vecWorld = pos;

	// Convert back into local offset space
	matrix3x4_t boneToWorld;
	bool bOk = GetBoneToWorldAtTime( boneToWorld, t );
	if ( bOk )
	{
		matrix3x4_t worldToBone;
		MatrixInvert( boneToWorld, worldToBone );

		matrix3x4_t worldSpace;
		AngleMatrix( QAngle( 0, 0, 0 ), pos, worldSpace );

		matrix3x4_t boneSpace;
		ConcatTransforms( worldToBone, worldSpace, boneSpace );
		Quaternion q;
		Vector out;
		MatrixAngles( boneSpace, q, m_vecLocal );
	}	

	if ( resampleLogs )
	{
		OnPreviewChanged( PCL_RESAMPLE_LOGS );
	}
}

const Vector &CDmeTransformPath::GetLocalOrigin() const
{
	return m_vecLocal;
}

void CDmeTransformPath::SetLocalOrigin( const Vector &pos )
{
	m_vecLocal = pos;
	// Note, this doesn't rebuilt the abs position!
}

void CDmeTransformPath::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	m_Colors[ COLOR_BEFORE ][ COLOR_FACE ]			= pScheme->GetColor( "SFM.TxFormPathTSBeforeFace", Color( 50, 50, 50, 255 ) );
	m_Colors[ COLOR_LEFT_FALLOFF ][ COLOR_FACE ]	= pScheme->GetColor( "SFM.TxFormPathTSLeftFalloffFace", Color( 140, 140, 140, 255 ) );
	m_Colors[ COLOR_HOLD ][ COLOR_FACE ]			= pScheme->GetColor( "SFM.TxFormPathTSHoldFace", Color( 4, 162, 0, 255 ) );
	m_Colors[ COLOR_RIGHT_FALLOFF ][ COLOR_FACE ]	= pScheme->GetColor( "SFM.TxFormPathTSRightFalloffFace", Color( 140, 140, 140, 255 ) );
	m_Colors[ COLOR_HEAD ][ COLOR_FACE ]			= pScheme->GetColor( "SFM.TxFormPathTSHeadFace", Color( 80, 130, 235, 255 ) );
	m_Colors[ COLOR_AFTER ][ COLOR_FACE ]			= pScheme->GetColor( "SFM.TxFormPathTSAfterFace", Color( 50, 50, 50, 255 ) );
	m_Colors[ COLOR_POINTOFINTEREST ][ COLOR_FACE ]	= pScheme->GetColor( "SFM.TxFormPathTSPointOfInterestFace", Color( 4, 162, 0, 255 ) );
	m_Colors[ COLOR_LEFT_FALLOFF_BUMPER ][ COLOR_FACE ]	= pScheme->GetColor( "SFM.TxFormPathTSLeftFalloffBumperFace", Color( 0, 0, 0, 255 ) );
	m_Colors[ COLOR_RIGHT_FALLOFF_BUMPER ][ COLOR_FACE ]	= pScheme->GetColor( "SFM.TxFormPathTSRightFalloffBumperFace", Color( 255, 255, 0, 255 ) );

	m_Colors[ COLOR_BEFORE ][ COLOR_BORDER ]		= pScheme->GetColor( "SFM.TxFormPathTSBeforeBorder", Color( 100, 100, 100, 255 ) );
	m_Colors[ COLOR_LEFT_FALLOFF ][ COLOR_BORDER ]	= pScheme->GetColor( "SFM.TxFormPathTSLeftFalloffBorder", Color( 255, 255, 255, 255 ) );
	m_Colors[ COLOR_HOLD ][ COLOR_BORDER ]			= pScheme->GetColor( "SFM.TxFormPathTSHoldBorder", Color( 18, 255, 0, 255 ) );
	m_Colors[ COLOR_RIGHT_FALLOFF ][ COLOR_BORDER ]	= pScheme->GetColor( "SFM.TxFormPathTSRightFalloffBorder", Color( 255, 255, 255, 255 ) );
	m_Colors[ COLOR_AFTER ][ COLOR_BORDER ]			= pScheme->GetColor( "SFM.TxFormPathTSAfterBorder", Color( 100, 100, 100, 255 ) );
	m_Colors[ COLOR_HEAD ][ COLOR_BORDER ]			= pScheme->GetColor( "SFM.TxFormPathTSHeadBorder", Color( 100, 150, 255, 255 ) );
	m_Colors[ COLOR_POINTOFINTEREST ][ COLOR_BORDER ]	= pScheme->GetColor( "SFM.TxFormPathTSPointOfInterestBorder", Color( 18, 255, 0, 255 ) );
	m_Colors[ COLOR_LEFT_FALLOFF_BUMPER ][ COLOR_BORDER ]	= pScheme->GetColor( "SFM.TxFormPathTSLeftFalloffBumperBorder", Color( 255, 255, 0, 255 ) );
	m_Colors[ COLOR_RIGHT_FALLOFF_BUMPER ][ COLOR_BORDER ]	= pScheme->GetColor( "SFM.TxFormPathTSRightFalloffBumperBorder", Color( 0, 0, 0, 255 ) );

	m_clrConnectorLine = pScheme->GetColor( "SFM.TxFormPathTSConnectorLineColor", Color( 125, 125, 125, 127 ) );
	m_clrSelectionBox = pScheme->GetColor( "SFM.TxFormPathTSSelectionBox", Color( 255, 255, 0, 192 ) );
	m_clrSelectionBoxBorder = pScheme->GetColor( "SFM.TxFormPathTSSelectionBoxBorder", Color( 0, 0, 0, 192 ) );
}

CDmElement *CDmeTransformPath::GetControl()
{
	return m_Context.m_hControl;
}

void CDmeTransformPath::Init( CDmeFilmClip *pShot, CDmElement *pControl, bool bClearLocalOffset, CDmeDag *pParentDag, bool buildHierarchy )
{
	ApplySchemeSettings( scheme()->GetIScheme( m_pArea->GetScheme() ) );

	if ( bClearLocalOffset )
	{
		m_vecLocal.Init();
	}

	m_Context.Init( pShot, pControl, pParentDag );

	if ( buildHierarchy )
	{
		RebuildHierarchy( m_Context );
	}

	SetActive( true );
}

void CDmeTransformPath::SetActive( bool bState )
{
	m_bActive = bState;
}

bool CDmeTransformPath::IsActive() const
{
	return m_bActive;
}

void CDmeTransformPath::OnPreviewChanged( EPreviewChangeType eChangeType )
{
	VPROF_BUDGET( "CDmeTransformPath::OnPreviewChanged", "SFM" );

	if ( eChangeType & PCL_RESAMPLE_LOGS )
	{
		ResampleLogs( m_Context, ( eChangeType & PCL_FLAG_TIME_SELECTION ) != PCL_NONE );
	}
}

void CDmeTransformPath::OnRebuildHierarchy()
{
	VPROF_BUDGET( "CDmeTransformPath::OnRebuildHierarchy", "SFM" );

	RebuildHierarchy( m_Context );
}

void CDmeTransformPath::BuildLogLookupTimes( CDmeClip *pClip, DmeTime_t time, CUtlVector< CDmeHandle< CDmeChannel > > &vecChannels, LookupHelperTree_t& helper )
{
	ChannelLookup_t    channels( 0, 0, DefLessFunc( const CDmeChannel * ) );
	for ( int i = 0; i < vecChannels.Count(); ++i )
	{
		CDmeChannel *pChannel = vecChannels[ i ].Get();
		if ( pChannel && 
			channels.Find( pChannel ) == channels.InvalidIndex() )
		{
			channels.Insert( pChannel );
		}
	}
	BuildLogLookupTimes_R( pClip, time, channels, helper );
}

void CDmeTransformPath::BuildLogLookupTimes_R( CDmeClip *pClip, DmeTime_t time, ChannelLookup_t &channelLookup, LookupHelperTree_t &helper )
{
	VPROF_BUDGET( "CDmeTransformPath::BuildLogLookupTimes_R", "SFM" );

	if ( !pClip )
		return;

	bool bClampTime = false;

	DmeTime_t localTime = pClip->ToChildMediaTime( time, bClampTime );

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
			DmeTime_t curr  = pChannelsClip->ToChildMediaTime( localTime, false );
			DmeTime_t start = pChannelsClip->GetStartInChildMediaTime();
			DmeTime_t end   = pChannelsClip->GetEndInChildMediaTime();

			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int k = 0; k < nChannels; ++k )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ k ];
				if ( !pChannel )
					continue;

				// See if it's in the list we care about
				int nChannelIndex = channelLookup.Find( pChannel );
				if ( nChannelIndex == channelLookup.InvalidIndex() )
					continue;

				// Add to active list
				LookupHelper_t entry;
				entry.timeOffset = curr;
				entry.start = start;
				entry.end = end;
				entry.channel = pChannel;
				entry.m_TimeState = pChannel->GetTimeState();

				helper.Insert( entry );
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}

	// Now do it recursively
	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( pFilmTrack )
	{
		CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
		BuildLogLookupTimes_R( pSubClip, localTime, channelLookup, helper );
	}

	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );

		CUtlVector< CDmeClip * > subClips;
		pTrackGroup->FindClipsAtTime( DMECLIP_UNKNOWN, localTime, DMESKIP_NONE, subClips );
		int nCount = subClips.Count();
		for ( int j = 0; j < nCount; ++j )
		{
			BuildLogLookupTimes_R( subClips[j], localTime, channelLookup, helper );
		}
	}
}

void CDmeTransformPath::RestoreChannelTimeAndOperateFromLogs( LookupHelperTree_t& helper, CUtlVector< CDmeHandle< CDmeChannel > > &vecChannels, CUtlVector< CDmeHandle< CDmeOperator > > &vecOperators  )
{
	VPROF_BUDGET( "CDmeTransformPath::RestoreChannelTimeAndOperateFromLogs", "SFM" );

	CDisableUndoScopeGuard sg;

	for ( int i = helper.FirstInorder(); i != helper.InvalidIndex(); i = helper.NextInorder( i ) )
	{
		LookupHelper_t& entry = helper[ i ];
		if ( !entry.channel )
			continue;
		entry.channel->SetTimeState( entry.m_TimeState );
	}

	// Play all of the driving channels at the previous time
	for ( int i = 0; i < vecChannels.Count(); ++i )
	{
		CDmeChannel *pChannel = vecChannels[ i ];

		if ( pChannel )
		{
			if ( pChannel->GetMode() == CM_RECORD )
			{
				vecChannels[ i ]->Play();
			}
			else
			{
				vecChannels[ i ]->Operate();
			}
		}
	}

	// Run the additional operators
	for ( int i = 0; i < vecOperators.Count(); ++i )
	{
		CDmeOperator *pOperator = vecOperators[ i ];
		
		if ( pOperator )
		{
			pOperator->Operate();
		}
	}

}

void CDmeTransformPath::SetChannelTimeAndPlayBackFromLogs( DmeTime_t dt, LookupHelperTree_t& helper, CUtlVector< CDmeHandle< CDmeChannel > >& vecChannels, CUtlVector< CDmeHandle< CDmeOperator > > &vecOperators )
{
	CDisableUndoScopeGuard sg;

	VPROF_BUDGET( "CDmeTransformPath::SetChannelTimeAndPlayBackFromLogs", "SFM" );

	// The old code would set the time for all channels in the helper, but that doesn't seem necessary, so
	// instead, we just set the times by searching for each of the CDmeChannels in vecChannels, and overriding it there as needed

	// Play all of the driving channels at this time...
	for ( int i = 0; i < vecChannels.Count(); ++i )
	{
		CDmeChannel *pChannel = vecChannels[ i ];
		if ( !pChannel )
			continue;

		LookupHelper_t search;
		search.channel = pChannel;
		int idx = helper.Find( search );
		if ( idx != helper.InvalidIndex() )
		{
			LookupHelper_t &entry = helper[ idx ];
			pChannel->SetCurrentTime( entry.timeOffset + dt, entry.start, entry.end );
		}
		/*
		else
		{
			// It appears that when we create a rig, we can orphan the "rootPos" channel (e.g., models\player\hwm\medic_rootRot channel)
			//  and not actually be able to tweak the timing information for it.  Can't tell if this is a big issue or not.
			DevMsg( 1, "Warning:  Couldn't find channel '%s' in lookup helper list\n", pChannel->GetName() );
		}
		*/
		pChannel->Play();
	}

	// Run the additional operators
	for ( int i = 0; i < vecOperators.Count(); ++i )
	{
		if ( vecOperators[ i ] )
		{
			vecOperators[ i ]->Operate();
		}
	}
}


void CDmeTransformPath::ResampleLogs( TransformPathContext_t &context, bool bTimeSelection )
{
	VPROF_BUDGET( "CDmeTransformPath::ResampleLogs", "SFM" );

	m_tPulseResetTime = DmeTime_t( enginetools->HostTime() );

	if ( !context.m_hLog || !context.m_hRoot )
	{
		m_WorldPos.RemoveAll();
		return;
	}

	if ( !bTimeSelection )
	{
		m_WorldPos.RemoveAll();
	}
		
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	CDmeTransform *pTransform = context.m_hRoot->GetTransform();
	CDmeLogLayer *layer = context.m_hLog->GetLayer( 0 );

	Assert( layer );
	Assert( pTransform );

	if ( !pDoc || !pTransform || !layer )
		return;

	CDmeTimeSelection *pTS = g_pMovieMaker->GetTimeSelection();
	if ( pTS && pTS->IsFullyInfinite() &&
		m_pArea->IsTransformBeingManipulated() )
	{
		m_WorldPos.RemoveAll();
		return;
	}

	bool bUseKeyTimes = m_pArea->IsUsingKeyTimes();
	float flPathFPS = m_pArea->GetPathFramesPerSecond();

	// Cache off the transform we're interested in
	pTransform->GetTransform( context.m_matModelTransform );

	// Construct the clip stack that will be used to convert between global time and the local time of the log.
	DmeClipStack_t clipStack;
	m_Context.m_hLogChannel->BuildClipStack( &clipStack, pDoc->GetCurrentMovie(), m_Context.m_hShot );


	// Msg( "loop over %d keys, %d channels\n", keyCount, m_hChannelList.Count() );

	CUtlRBTree< DmeTransformRefreshInfo, int > rbKeyTimes( 0, 0, DmeTransformRefreshInfo::Less );

	DmeFramerate_t framerate( flPathFPS );

	DmeTime_t dt = framerate.GetTimePerFrame();
	Assert( dt.GetTenthsOfMS() > 0 );

	DmeLog_TimeSelection_t	params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	
	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	DmeTime_t tShotStart = pMovie->FromChildMediaTime( m_Context.m_hShot->GetStartTime() );
	DmeTime_t tShotEnd   = pMovie->FromChildMediaTime( m_Context.m_hShot->GetEndTime() );
	
	DmeTime_t tTimeSelectionStart = MAX( params.m_nTimes[ TS_LEFT_FALLOFF ].TimeAtCurrentFrame( framerate ), tShotStart );
	DmeTime_t tTimeSelectionEnd = MIN( params.m_nTimes[ TS_RIGHT_FALLOFF ].TimeAtCurrentFrame( framerate ), tShotEnd );

	
	DmeTime_t tLogTimeSelectionStart = clipStack.ToChildMediaTime( tTimeSelectionStart, false );
	DmeTime_t tLogTimeSelectionEnd = clipStack.ToChildMediaTime( tTimeSelectionEnd, false );



	DmeTime_t firstKey = DMETIME_ZERO;

	// Now walk all of the keys in the log by timestamp
	int c = layer->GetKeyCount();
	if ( bTimeSelection )
	{
		// First, remove overlapping keys from m_WorldPos
		int nFirstDelete = -1;
		int nLastDelete = -1;
		
		for ( int k = 0; k < m_WorldPos.Count(); ++k )
		{
			Path_t &p = m_WorldPos[ k ];
			if ( p.globaltime < tTimeSelectionStart )
				continue;
			if ( p.globaltime > tTimeSelectionEnd )
				break;

			if ( nFirstDelete == -1 )
			{
				nFirstDelete = k;
			}
			nLastDelete = k;
		}

		if ( nFirstDelete != -1 && nLastDelete != -1 )
		{
			m_WorldPos.RemoveMultiple( nFirstDelete, nLastDelete - nFirstDelete + 1 );
		}

		for ( int k = 0; k < c; ++k )
		{
			DmeTime_t keyTime = layer->GetKeyTime( k );
			if ( keyTime < tLogTimeSelectionStart )
				continue;
			if ( keyTime > tLogTimeSelectionEnd )
				break;

			DmeTransformRefreshInfo info;
			info.m_tKeyTime = keyTime;
			info.m_nFlags = bUseKeyTimes ? DMETRANSFORMPATH_FLAG_DRAWBOX : 0;
			rbKeyTimes.Insert( info );
		}
	}
	else
	{		
		DmeTime_t tLogShotStart = clipStack.ToChildMediaTime( tShotStart, false );
		DmeTime_t tLogShotEnd = clipStack.ToChildMediaTime( tShotEnd, false );

		for ( int k = 0; k < c; ++k )
		{
			DmeTime_t keyTime = layer->GetKeyTime( k );

			if ( keyTime < tLogShotStart )
				continue;
			if ( keyTime > tLogShotEnd )
				break;

			DmeTransformRefreshInfo info;
			info.m_tKeyTime = keyTime;
			info.m_nFlags = bUseKeyTimes ? DMETRANSFORMPATH_FLAG_DRAWBOX : 0;
			rbKeyTimes.Insert( info );
		}
	}

	if ( !bUseKeyTimes )
	{
		// We walk the entire shot, do we add some padding at start/end?
		DmeTime_t tStart = context.m_hShot->GetTimeFrame()->GetStartTime();
		DmeTime_t tEnd = tStart + context.m_hShot->GetTimeFrame()->GetDuration();

		// Clamp to framerate
		tStart = tStart.TimeAtCurrentFrame( framerate );
		tEnd = tEnd.TimeAtCurrentFrame( framerate );

		// Don't do infinite points though...
		if ( params.m_nTimes[ TS_LEFT_FALLOFF ] == DMETIME_MINTIME )
		{
			tTimeSelectionStart = tStart;
		}
		if ( params.m_nTimes[ TS_RIGHT_FALLOFF ] == DMETIME_MAXTIME )
		{
			tTimeSelectionEnd = tEnd;
		}

		if ( tTimeSelectionStart < DMETIME_MINTIME + DmeTime_t( 1000.0f ) ||
			 tTimeSelectionEnd > DMETIME_MAXTIME - DmeTime_t( 1000.0f ) )
		{
			Warning( "CDmeTransformPath::ResampleLogs:  Infinite time selection bug!\n" );
			Assert( 0 );
			tTimeSelectionStart = tStart;
			tTimeSelectionEnd = tEnd;
		}

		// Make sure we can bound the entire time selection, too
		tStart = MIN( tTimeSelectionStart, tStart );
		tEnd = MAX( tTimeSelectionEnd, tEnd );

		if ( bTimeSelection )
		{
			tStart = tTimeSelectionStart;
			tEnd = tTimeSelectionEnd;
		}

		int count = 0;
		for ( DmeTime_t t = tStart; t <= tEnd; t += dt )
		{
			if ( ++count > 20000 )
			{
				Assert( 0 );
				Msg( "Suspicious sample count %d -> %d\n",
					tStart.GetTenthsOfMS(), tEnd.GetTenthsOfMS() );
				break;
			}

			DmeTransformRefreshInfo info;
			info.m_tKeyTime = clipStack.ToChildMediaTime( t.TimeAtCurrentFrame( framerate ), false );
			info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBOX;
			rbKeyTimes.Insert( info );
		}
	}

	if ( bTimeSelection )
	{
		// We want to keep most of m_WorldPos unchanged
		CUtlVector< Path_t > added;
		AddSamplesWorldPos( context, added, rbKeyTimes, clipStack );

		if ( added.Count() > 0 )
		{
			DmeTime_t firstAdded = added[ 0 ].globaltime;

			// Determine the index of the sample to insert the added samples after. If the list
			// is empty or the samples should be inserted at the beginning the index will be -1.
			int insertPosition = -1;
			if ( m_WorldPos.Count() == 1 )
			{
				Path_t &p = m_WorldPos[ 0 ];
				if ( firstAdded > p.globaltime )
				{
					insertPosition = 0;
				}
			}
			else 
			{
				for ( int k = 0; k < m_WorldPos.Count() - 1 ; ++k )
				{
					Path_t &p = m_WorldPos[ k ];
					Path_t &n = m_WorldPos[ k + 1 ];
					if ( firstAdded > p.globaltime &&
						 firstAdded < n.globaltime )
					{
						insertPosition = k;
						break;
					}
				}
			}

			// Now insert them into m_WorldPos at the specified position
			m_WorldPos.InsertMultipleAfter( insertPosition, added.Count() );
			for ( int j = 0; j < added.Count(); ++j )
			{
				m_WorldPos[ insertPosition + 1 + j ] = added[ j ];
			}
		}
	}
	else
	{
		AddSamplesWorldPos( context, m_WorldPos, rbKeyTimes, clipStack );
	}
}

// Public method
bool CDmeTransformPath::GetBoneToWorldAtTime( matrix3x4_t &boneToWorld, DmeTime_t t )
{
	matrix3x4_t boneMatrix;
	return GetBoneToWorldAtTime( m_Context, boneToWorld, boneMatrix, t );
}

bool CDmeTransformPath::GetBoneToWorldAtTime( matrix3x4_t &boneToWorld, matrix3x4_t &boneMatrix, DmeTime_t t )
{
	return GetBoneToWorldAtTime( m_Context, boneToWorld, boneMatrix, t );
}

bool CDmeTransformPath::GetBoneToWorldAtTime( TransformPathContext_t &context, matrix3x4_t &boneToWorld, matrix3x4_t &boneMatrix, DmeTime_t t )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return false;
	if ( !context.m_hTargetDag )
		return false;
	if ( !context.m_hLogChannel )
		return false;

	CDisableUndoScopeGuard guard;

	LookupHelperTree_t helper( 0, 0, LookupHelper_t::LessFunc );

	CDmeTransformPath::BuildLogLookupTimes( context.m_hShot, t, context.m_hChannelList, helper );
	CDmeTransformPath::SetChannelTimeAndPlayBackFromLogs( DMETIME_ZERO, helper, context.m_hChannelList, context.m_hOperatorList );

	context.m_hTargetDag->GetAbsTransform( boneToWorld );
	context.m_hTargetDag->GetTransform()->GetTransform( boneMatrix );

	RestoreChannelTimeAndOperateFromLogs( helper, context.m_hChannelList, context.m_hOperatorList );

	return true;
}


void CDmeTransformPath::AddSamplesWorldPos( TransformPathContext_t &context, CUtlVector< Path_t > &list, CUtlRBTree< DmeTransformRefreshInfo, int >& rbKeyTimes, DmeClipStack_t &clipStack )
{
	if ( !context.m_hTargetDag )
		return;

	if ( rbKeyTimes.Count() == 0 )
		return;

	VPROF_BUDGET( "CDmeTransformPath::AddSamplesWorldPos", "SFM" );

	CDisableUndoScopeGuard guard;

	DmeTime_t localFirstKeyTime = DMETIME_ZERO;
	{
		const DmeTransformRefreshInfo &first = rbKeyTimes[ rbKeyTimes.FirstInorder() ];

		localFirstKeyTime = first.m_tKeyTime;
		DmeTime_t globalFirstKeyTime = clipStack.FromChildMediaTime( localFirstKeyTime, false );
		context.m_rbHelper.RemoveAll();
		CDmeTransformPath::BuildLogLookupTimes( context.m_hShot, globalFirstKeyTime, context.m_hChannelList, context.m_rbHelper );
	}

	Vector org;
	QAngle ang;
	Vector fwd;
	Path_t path;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	DmeTime_t tShotStart = pMovie->FromChildMediaTime( m_Context.m_hShot->GetStartTime() );
	DmeTime_t tShotEnd   = pMovie->FromChildMediaTime( m_Context.m_hShot->GetEndTime() );

	for ( int k = rbKeyTimes.FirstInorder(); k != rbKeyTimes.InvalidIndex(); k = rbKeyTimes.NextInorder( k ) )
	{
		const DmeTransformRefreshInfo &info = rbKeyTimes[ k ];

		DmeTime_t localKeyTime = info.m_tKeyTime;
		DmeTime_t globalKeyTime = clipStack.FromChildMediaTime( localKeyTime, false );

		{
			CDmeTransformPath::SetChannelTimeAndPlayBackFromLogs( ( localKeyTime - localFirstKeyTime ), context.m_rbHelper, context.m_hChannelList, context.m_hOperatorList );
		}

		matrix3x4_t posToWorld;
		context.m_hTargetDag->GetAbsTransform( path.m_Matrix );
		path.m_bParentValid = false;

		if ( context.m_hParentDag )
		{
			VPROF_BUDGET( "CDmeTransformPath::AddSamplesWorldPos_ParentDag", "SFM" );

			context.m_hParentDag->GetAbsTransform( path.m_ParentToWorld );

			path.m_bParentValid = true;
			MatrixInvert( path.m_ParentToWorld, path.m_WorldToParent );
			ConcatTransforms( path.m_WorldToParent, path.m_Matrix, path.m_LocalToParent );
		}

		if ( ( globalKeyTime >= tShotStart ) && ( globalKeyTime <= tShotEnd ) )
		{			
			path.globaltime = globalKeyTime;
			path.m_nFlags = info.m_nFlags;
			path.pulseTime = 0.0f;

			list.AddToTail( path );
		}
	}

	RestoreChannelTimeAndOperateFromLogs( context.m_rbHelper, context.m_hChannelList, context.m_hOperatorList );
}

template < class T >
static void RemoveDuplicateHandles( CUtlVector< CDmeHandle< T > > &list )
{
	CUtlRBTree< CDmeHandle< T > > tree( 0, 0, DefLessFunc( CDmeHandle< T > ) );
	CUtlVector< CDmeHandle< T > > newList;
	for ( int i = 0; i < list.Count(); ++i )
	{
		CDmeHandle< T > h;
		h = list[ i ];
		if ( tree.Find( h ) == tree.InvalidIndex() )
		{
			tree.Insert( h );
			newList.AddToTail( h );
		}
	}
	list.Swap( newList );
}

void CDmeTransformPath::RebuildHierarchy( TransformPathContext_t &context )
{
	VPROF_BUDGET( "CDmeTransformPath::RebuildHierarchy", "SFM" );

	m_WorldPos.RemoveAll();
	context.m_hChannelList.Purge();
	context.m_hOperatorList.Purge();

	if ( !context.m_hTargetDag.Get() )
		return;

	CUtlVector< CDmeChannel* > temp;
	context.m_hTargetDag->FindTransformChannels( temp );
	int nCount = temp.Count();
	if ( !nCount )
		return;

	ConvertPtrToHandleVector< CDmeChannel >( temp, context.m_hChannelList );
	context.m_hLogChannel = context.m_hChannelList[ LOG_PREVIEW_POSITION ];
	context.m_hLog = context.m_hChannelList[ LOG_PREVIEW_POSITION ] ? context.m_hChannelList[ LOG_PREVIEW_POSITION ]->GetLog() : NULL;
	if ( !context.m_hLog.Get() )
		return;

	CUtlVector< CDmeChannel * > channelList;
	CUtlVector< CDmeOperator * > operatorList;
	context.m_hTargetDag->FindRelevantOperators( channelList, operatorList );
	
	// Find the "root" dag that we care about, which is a CDmeGameModel or CDmeGameParticleSystem at this point...
	context.m_hRoot = context.m_hTargetDag->FindParentDagOfType< CDmeGameModel >();

	if ( !context.m_hRoot.Get() )
	{
		context.m_hRoot = context.m_hTargetDag->FindParentDagOfType< CDmeGameParticleSystem >();
	}

	if ( !context.m_hRoot.Get() )
	{
		context.m_hRoot = context.m_hTargetDag->FindParentDagOfType< CDmeCamera >();
	}

	if ( !context.m_hRoot.Get() )
	{
		context.m_hRoot = context.m_hTargetDag->FindRoot();
	}

	if ( !context.m_hRoot.Get() )
	{
		return;
	}

	if ( context.m_hParentDag )
	{
		context.m_hParentDag->FindRelevantOperators( channelList, operatorList );
	}

	ConvertPtrToHandleVector< CDmeChannel >( channelList, context.m_hChannelList );
	ConvertPtrToHandleVector< CDmeOperator >( operatorList, context.m_hOperatorList );

	RemoveDuplicateHandles( context.m_hChannelList );
	RemoveDuplicateHandles( context.m_hOperatorList );

	ResampleLogs( context, false );
}

static void DrawBookmark( int x, int y )
{
	Color color( 128, 196, 255, 128 );

	int w = 7;
	int h = 13;
	float dx = w * 0.5f;
	float dy = h * 0.5f;

	surface()->DrawSetColor( color );
	surface()->DrawSetTexture( -1 );	// Bind the white material

	Vertex_t verts[5];
	verts[0].Init( Vector2D( x + dx, y + h ) );
	verts[1].Init( Vector2D( x + dx, y + dy ) );
	verts[2].Init( Vector2D( x, y ) );
	verts[3].Init( Vector2D( x - dx, y + dy ) );
	verts[4].Init( Vector2D( x - dx, y + h ) );
	surface()->DrawTexturedPolygon( 5, verts );
}

void CDmeTransformPath::DrawSampleList( CMovieDoc *pDoc, CViewPortArea *pPanel, CUtlVector< Path_t >& list, DmeLog_TimeSelection_t &params, bool bDrawLines, bool bDrawSelection )
{
	VPROF_BUDGET( "CDmeTransformPath::DrawSampleList", "SFM" );

	Assert( pDoc );

	bool bUseKeyTimes = m_pArea->IsUsingKeyTimes();
	float flPathFPS = m_pArea->GetPathFramesPerSecond();

	int engx, engy, engw, engh;
	pPanel->GetEngineBounds( engx, engy, engw, engh );

	float flDim = 2.0f;
	float flMaxBorder = 4.0f;

	int c = list.Count();
	if ( c <= 0 )
		return;

	Color clr;
	Color clrBorder;

	DmeTime_t now( enginetools->HostTime() );
	DmeTime_t timeSincePulseReset = now - m_tPulseResetTime;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	DmeTime_t tShotStart = pMovie->FromChildMediaTime( m_Context.m_hShot->GetStartTime() );
	DmeTime_t tShotEnd   = pMovie->FromChildMediaTime( m_Context.m_hShot->GetEndTime() );

	DmeTime_t firstTime = tShotStart;
	DmeTime_t lastTime = tShotEnd;
	
	Assert( list[ 0 ].globaltime >= tShotStart );
	Assert( list[ list.Count() - 1 ].globaltime <= tShotEnd );

	if ( m_pArea->GetTransformPathDuration() == TPD_TIME_SELECTION )
	{
		firstTime = MAX( tShotStart, ( params.m_nTimes[ TS_LEFT_FALLOFF  ] == DMETIME_MINTIME ) ? list[ 0                ].globaltime : params.m_nTimes[ TS_LEFT_FALLOFF ] );
		lastTime  = MIN( tShotEnd,   ( params.m_nTimes[ TS_RIGHT_FALLOFF ] == DMETIME_MAXTIME ) ? list[ list.Count() - 1 ].globaltime : params.m_nTimes[ TS_RIGHT_FALLOFF ] );
	}


	DmeTime_t fullInterval = lastTime - firstTime;

	DmeTime_t oneFrame( 1.0f / flPathFPS );
	Vector screen;

	DmeFramerate_t framerate( flPathFPS );

	bool bUsePulse = m_pArea->IsPlotPointShowingPulse();
	if ( m_pArea->IsTransformBeingManipulated() || pDoc->IsPreviewing() )
	{
		bUsePulse = false;
	}

	// The reference frame is the bone to world matrix of the reference frame dag at the current time!

	// Compute the local to world transform matrix of the parent at the current time.
	matrix3x4_t currentParentToWorld;
	matrix3x4_t *pParentToWorld = NULL;
	if ( m_pArea->IsPlotPointRelativeToWorkCamera() && m_Context.m_hParentDag )
	{
		m_Context.m_hParentDag->GetAbsTransform( currentParentToWorld );
		pParentToWorld = &currentParentToWorld;
	}

	for ( int i = 0; i < c; ++i )
	{
		Path_t& path = list[ i ];

		DmeTime_t gtime = path.globaltime;

		if ( gtime < firstTime || gtime > lastTime )
			continue;

		ComputeFaceColor( path, gtime, params, path.m_nFlags, clr, clrBorder, flMaxBorder );

		bool bDrawBox = ( path.m_nFlags & DMETRANSFORMPATH_FLAG_DRAWBOX ) != DMETRANSFORMPATH_FLAG_NONE;
		bool bDrawBumper = ( path.m_nFlags & DMETRANSFORMPATH_FLAG_DRAWBUMPER ) != DMETRANSFORMPATH_FLAG_NONE;
		bool bDrawBookmark = ( path.m_nFlags & DMETRANSFORMPATH_FLAG_DRAWBOOKMARK ) != DMETRANSFORMPATH_FLAG_NONE;

		if ( bDrawBox && !bUseKeyTimes )
		{
			gtime = gtime.TimeAtCurrentFrame( framerate );
		}

		DmeTime_t dt = gtime - firstTime;

		float pulseTime = fmod( timeSincePulseReset.GetSeconds(), MAX( fullInterval.GetSeconds(), 0.0001f ) );
		DmeTime_t headOfPulse = firstTime + DmeTime_t( pulseTime );
		DmeTime_t tailOfPulse = headOfPulse - DmeTime_t( .4f );

		float fSize = flDim;
		float fBorder = 1.0f;

		if ( bUsePulse &&
			( gtime >= tailOfPulse && gtime <= headOfPulse ) )
		{
			float scale = 1.0f;
			if ( headOfPulse - gtime > oneFrame )
			{
				scale = GetFractionOfTimeBetween( gtime, tailOfPulse, headOfPulse - oneFrame, true );
			}

			fBorder += ( flMaxBorder - 1.0f ) * scale;
		}

		Vector pos;
		path.GetAbsOrigin( m_vecLocal, pos, pParentToWorld );

		if ( !ScreenTransform( pos, screen ) )
		{
			float x =  0.5f * screen[0] + 0.5f;
			float y = -0.5f * screen[1] + 0.5f;

			int centerx, centery;
			centerx = engx + (int)( x * engw + 0.5f );
			centery = engy + (int)( y * engh + 0.5f );

			int screenx, screeny;
			screenx = centerx;
			screeny = centery;

			bool bInBounds = 
				( centerx >= engx ) && 
				( centerx < ( engx + engw ) ) && 
				( centery >= engy ) && 
				( centery < ( engy + engh ) );

			if ( bInBounds )
			{
				pPanel->LocalToScreen( screenx, screeny );

				if ( bDrawBox )
				{
					DrawRing( m_pWhite, screenx, screeny, 0, (int)fSize, 12, clr, clr );
					DrawRing( m_pWhite, screenx, screeny, (int)fSize, (int)( fSize + fBorder ), 12, clrBorder, clrBorder );
				}
				else if ( bDrawBumper )
				{
					int halfSize = (int)flDim;

					surface()->DrawSetColor( clr );
					surface()->DrawFilledRect( centerx - halfSize, centery - halfSize, centerx + halfSize, centery + halfSize );
					++halfSize;
					surface()->DrawSetColor( clrBorder );
					surface()->DrawOutlinedRect( centerx - halfSize, centery - halfSize, centerx + halfSize, centery + halfSize );
				}
				else if ( bDrawBookmark )
				{
					DrawBookmark( centerx, centery );
				}
			}

			if ( bDrawLines && i != c -1 )
			{
				Path_t& next = list[ i + 1 ];

				// If the next point is going to get culled, don't draw a line to it
				if ( next.globaltime < firstTime || next.globaltime > lastTime )
					continue;

				Vector npos;
				next.GetAbsOrigin( m_vecLocal, npos, pParentToWorld );
				if ( !ScreenTransform( npos, screen ) )
				{
					x =  0.5f * screen[0] + 0.5f;
					y = -0.5f * screen[1] + 0.5f;

					int nextx, nexty;
					nextx = engx + (int)( x * engw + 0.5f );
					nexty = engy + (int)( y * engh + 0.5f );

					bool bNextInBounds = 
						( nextx >= engx ) && 
						( nextx < ( engx + engw ) ) && 
						( nexty >= engy ) && 
						( nexty < ( engy + engh ) );
					
					// Don't draw the line if both ends are out of bounds
					if ( bInBounds || bNextInBounds )
					{					
						// If the line has zero length, don't bother
						if ( centerx != nextx ||
							 centery != nexty )
						{
							float flIntensity = ( m_pArea->GetTransformPathDuration() == TPD_TIME_SELECTION ) ? params.GetAmountForTime( path.globaltime ) : 1.0f;
							Color lc = m_clrConnectorLine;
							lc[ 3 ] *= flIntensity;
							surface()->DrawSetColor( lc );
							surface()->DrawLine( centerx, centery, nextx, nexty );
						}
					}
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Draw
//-----------------------------------------------------------------------------
void CDmeTransformPath::DoPaint( CDmeDag *pParent )
{
	VPROF_BUDGET( "CDmeTransformPath::DoPaint", "SFM" );

	if ( !m_bActive )
		return;

	if ( pParent != m_Context.m_hParentDag )
	{
		m_Context.SetParentDag( pParent );
		RebuildHierarchy( m_Context );
	}

	// Only show this if we are in recording mode...
	RecordingState_t rs = g_pMovieMaker->GetRecordingState();
	if ( ( rs != AS_RECORD ) && ( rs != AS_CURVEEDIT ) )
		return;

//	bool bBeingDragged = g_pMovieMaker->IsTransformBeingDragged();
//	if ( bBeingDragged )
//		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	if ( !m_Context.m_hLogChannel.Get() )
		return;

	bool bTransformBeingManipulated = m_pArea->IsTransformBeingManipulated();

	DmeTime_t curtime = g_pMovieMaker->GetDocument()->GetTime();
	DmeTime_t logTime = m_Context.m_hLogChannel->GetCurrentTime();

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	DmeTime_t tShotStart = pMovie->FromChildMediaTime( m_Context.m_hShot->GetStartTime() );
	DmeTime_t tShotEnd   = pMovie->FromChildMediaTime( m_Context.m_hShot->GetEndTime() );

	DmeFramerate_t framerate( m_pArea->GetPathFramesPerSecond() );

	// Construct the clip stack that will be used to convert between global time and the local time of the log.
	DmeClipStack_t clipStack;
	m_Context.m_hLogChannel->BuildClipStack( &clipStack, pDoc->GetCurrentMovie(), m_Context.m_hShot );

	DmeLog_TimeSelection_t	params;
	CDmeTimeSelection *pTS = g_pMovieMaker->GetTimeSelection();
	g_pMovieMaker->GetActiveTimeSelectionParams( params );
	bool bFullyInfinite = pTS ? pTS->IsFullyInfinite() : false;


	DrawSampleList( pDoc, m_pArea, m_WorldPos, params, true, true );

	// Build a temp list for the "head" and for the "point of interest, if needed"

	CUtlRBTree< DmeTransformRefreshInfo, int >	rbKeyTimes( 0, 0, DmeTransformRefreshInfo::Less );

	DmeTransformRefreshInfo info;

	if ( !bTransformBeingManipulated || bFullyInfinite )
	{												
		info.m_tKeyTime = clipStack.ToChildMediaTime( curtime.TimeAtCurrentFrame( framerate ), false );
		info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBOX | DMETRANSFORMPATH_FLAG_CURTIME;
		rbKeyTimes.Insert( info );

		if ( m_pArea->ShowPathBumpers() || bFullyInfinite )
		{
			DmeTime_t t = params.m_nTimes[ TS_LEFT_FALLOFF ];
			info.m_tKeyTime = clipStack.ToChildMediaTime( t, false );
			info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBUMPER | DMETRANSFORMPATH_FLAG_LEFT_FALLOFFEDGE;
			rbKeyTimes.Insert( info );

			t = params.m_nTimes[ TS_RIGHT_FALLOFF ];
			info.m_tKeyTime = clipStack.ToChildMediaTime( t, false ); 
			info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBUMPER | DMETRANSFORMPATH_FLAG_RIGHT_FALLOFFEDGE;
			rbKeyTimes.Insert( info );

			t = params.m_nTimes[ TS_LEFT_HOLD ];
			info.m_tKeyTime = clipStack.ToChildMediaTime( t, false );
			info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBUMPER | DMETRANSFORMPATH_FLAG_HOLDEDGE;
			rbKeyTimes.Insert( info );

			if ( params.m_nTimes[ TS_LEFT_HOLD ] != params.m_nTimes[ TS_RIGHT_HOLD ] )
			{
				t = params.m_nTimes[ TS_RIGHT_HOLD ];
				info.m_tKeyTime = clipStack.ToChildMediaTime( t, false );
				info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBUMPER | DMETRANSFORMPATH_FLAG_HOLDEDGE;
				rbKeyTimes.Insert( info );
			}
		}
		else if ( params.m_nTimes[ TS_LEFT_HOLD ] == params.m_nTimes[ TS_RIGHT_HOLD ] )
		{
			DmeTime_t tHold = params.m_nTimes[ TS_LEFT_HOLD ];
			info.m_tKeyTime = clipStack.ToChildMediaTime( tHold, false );
			info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBOX | DMETRANSFORMPATH_FLAG_HOLDEDGE;
			rbKeyTimes.Insert( info );
		}

		if ( m_pArea->ShowBookmarks() || bFullyInfinite )
		{
			CDmeFilmClip *pSubClip = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
			if ( pSubClip )
			{
				CDmeBookmarkSet *pBookmarkSet = pSubClip->GetActiveBookmarkSet();
				if ( pBookmarkSet )
				{
					CDmaElementArray< CDmeBookmark > &vecBookmarks = pBookmarkSet->GetBookmarks();
					for ( int b = 0; b < vecBookmarks.Count(); ++b )
					{
						CDmeBookmark *pBm = vecBookmarks[ b ];
						DmeTime_t t = pBm->GetTime();					
						DmeTime_t globalTime = pSubClip->FromChildMediaTime( t, false );						
						info.m_tKeyTime = clipStack.ToChildMediaTime( globalTime, false );
						info.m_nFlags = DMETRANSFORMPATH_FLAG_DRAWBOOKMARK;
						rbKeyTimes.Insert( info );
					}
				}
			}
		}
	}

	// Draw the list of special sample positions, if any.
	CUtlVector< Path_t > list;
	
	if ( rbKeyTimes.Count() > 0 )
	{
		DmeClipStack_t clipStack;
		m_Context.m_hLogChannel->BuildClipStack( &clipStack, pDoc->GetCurrentMovie(), m_Context.m_hShot );
		AddSamplesWorldPos( m_Context, list, rbKeyTimes, clipStack );
	}

	if ( list.Count() > 0 )
	{
		bool bDrawLines = bTransformBeingManipulated && bFullyInfinite;

		DrawSampleList( pDoc, m_pArea, list, params, bDrawLines, false );
	}
}

void CDmeTransformPath::ComputeFaceColor( Path_t &path, DmeTime_t t, const DmeLog_TimeSelection_t &params, int nFlags, Color &clr, Color &clrBorder, float &flMaxBorder ) const
{
	// NOTE: See TimeSelectionTimes_t for return values, 0 means before, 1= left fallof, 2=hold, 3=right falloff, 4=after
	int region = params.ComputeRegionForTime( t );

	flMaxBorder = 4.0f;

	float flIntensity = ( m_pArea->GetTransformPathDuration() == TPD_TIME_SELECTION ) ? params.GetAmountForTime( t ) : 1.0f;

	clr = m_Colors[ region ][ COLOR_FACE ];
	clrBorder = m_Colors[ region ][ COLOR_BORDER ];
	
	clr[ 3 ] *= flIntensity;
	clrBorder[ 3 ] *= flIntensity;

	if ( nFlags & DMETRANSFORMPATH_FLAG_CURTIME )
	{
		clr = m_Colors[ COLOR_HEAD ][ COLOR_FACE ];
		clrBorder = m_Colors[ COLOR_HEAD ][ COLOR_BORDER ];
		flMaxBorder = 6.0f;
	}
	if ( nFlags & DMETRANSFORMPATH_FLAG_HOLDEDGE )
	{
		clr = m_Colors[ COLOR_POINTOFINTEREST ][ COLOR_FACE ];
		clrBorder = m_Colors[ COLOR_POINTOFINTEREST ][ COLOR_BORDER ];
	}
	if ( nFlags & DMETRANSFORMPATH_FLAG_LEFT_FALLOFFEDGE )
	{
		clr = m_Colors[ COLOR_LEFT_FALLOFF_BUMPER ][ COLOR_FACE ];
		clrBorder = m_Colors[ COLOR_LEFT_FALLOFF_BUMPER ][ COLOR_BORDER ];
		flIntensity = 1.0f;
	}
	if ( nFlags & DMETRANSFORMPATH_FLAG_RIGHT_FALLOFFEDGE )
	{
		clr = m_Colors[ COLOR_RIGHT_FALLOFF_BUMPER ][ COLOR_FACE ];
		clrBorder = m_Colors[ COLOR_RIGHT_FALLOFF_BUMPER ][ COLOR_BORDER ];
		flIntensity = 1.0f;
	}
	if ( nFlags & DMETRANSFORMPATH_FLAG_DRAWBOOKMARK )
	{
		flIntensity	 = 1.0f;
	}
}

void CDmeTransformPath::UpdateWorldPoint( DmeTime_t t )
{
	// Given local offset, update the world space position
	matrix3x4_t offset;
	SetIdentityMatrix( offset );
	PositionMatrix( m_vecLocal, offset );

	// Measured this call 1000x, avg call was 1.04 msecs
	matrix3x4_t boneToWorld;
	bool bOk = GetBoneToWorldAtTime( boneToWorld, t );
	if ( bOk )
	{
		matrix3x4_t pivot;
		ConcatTransforms( boneToWorld, offset, pivot );
		MatrixGetColumn( pivot, 3, m_vecWorld );
	}
}
