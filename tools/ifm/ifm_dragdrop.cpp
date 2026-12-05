//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "ifm_dragdrop.h"


bool IFM_IsDroppingAnyMultiTrackClips( CDmeTrackGroup *pTrackGroup, CUtlVector< KeyValues * >& msglist )
{
	if ( pTrackGroup->IsFilmTrackGroup() )
		return false;

	int count = msglist.Count();
	for ( int i = 0; i < count; ++i )
	{
		CDmeClip *pItem = IFM_GetDropClip( msglist[i], pTrackGroup, NULL );
		if ( pItem )
			return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Are we dropping clips of the appropriate type?
//-----------------------------------------------------------------------------
bool IFM_IsDroppingHeterogenousClips( CDmeTrackGroup *pTrackGroup, CUtlVector< KeyValues * >& msglist )
{
	if ( pTrackGroup->IsFilmTrackGroup() )
		return false;

	DmeClipType_t clipType = DMECLIP_UNKNOWN;

	int i;
	int count = msglist.Count();
	for ( i = 0; i < count; ++i )
	{
		CDmeClip *pItem = IFM_GetDropClip( msglist[i], pTrackGroup, NULL );
		if ( !pItem )
			continue;

		if ( clipType == DMECLIP_UNKNOWN )
		{
			clipType = pItem->GetClipType();
		}
		else
		{
			if ( clipType != pItem->GetClipType() )
				return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------
// Are we dropping clips of the appropriate type?
//-----------------------------------------------------------------------------
bool IFM_IsDroppingClips( CDmeTrackGroup *pTrackGroup, CDmeTrack *pTrack, CUtlVector< CDmeClip * >& clips, CUtlVector< KeyValues * >& msglist )
{
	if ( !pTrack && pTrackGroup->IsFilmTrackGroup() )
		return false;

	CUtlRBTree< CDmeClip *, int > sorted( 0, 0, IFM_ClipStartLessFunc );

	int count = msglist.Count();
	for ( int i = 0; i < count; ++i )
	{
		CDmeClip *pItem = IFM_GetDropClip( msglist[i], pTrackGroup, pTrack );
		if ( pItem )
		{
			sorted.Insert( pItem );
		}
	}

	for ( int i = sorted.FirstInorder(); i != sorted.InvalidIndex(); i = sorted.NextInorder( i ) )
	{
		clips.AddToTail( sorted[ i ] );
	}

	return clips.Count() > 0;
}


//-----------------------------------------------------------------------------
// Are we dropping a single clip of the appropriate type?
//-----------------------------------------------------------------------------
CDmeClip *IFM_IsDroppingClip( CDmeTrackGroup *pTrackGroup, CDmeTrack *pTrack, CUtlVector< KeyValues * >& msglist )
{
	if ( !pTrack && pTrackGroup->IsFilmTrackGroup() )
		return NULL;

	CDmeClip *pDroppedClip = NULL;

	int count = msglist.Count();
	for ( int i = 0; i < count; ++i )
	{
		CDmeClip *pItem = IFM_GetDropClip( msglist[i], pTrackGroup, pTrack );
		if ( !pItem )
			continue;

		// In this case, we've found more than 1 clip we'd drop, 
		if ( pDroppedClip )
			return NULL;

		pDroppedClip = pItem;
	}

	return pDroppedClip;
}

