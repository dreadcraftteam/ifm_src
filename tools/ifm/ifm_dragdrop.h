//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef IFM_DRAGDROP_H
#define IFM_DRAGDROP_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/KeyValues.h"
#include "movieobjects/dmetrackgroup.h"
#include "moviedoc.h"
#include "dme_controls/dmecontrols_utils.h"


//-----------------------------------------------------------------------------
// Information about dropped attributes
//-----------------------------------------------------------------------------
struct DroppedAttribute_t
{
	CDmElement *m_pOwner;
	CUtlString m_AttributeName;
	int m_nArrayIndex;
};


//-----------------------------------------------------------------------------
// Is this clip appropriate for dropping?
//-----------------------------------------------------------------------------
inline CDmeClip* IFM_GetDropClip( KeyValues *pKeyValue, CDmeTrackGroup *pTrackGroup, CDmeTrack *pTrack )
{
	CDmeClip *pItem = GetElementKeyValue< CDmeClip >( pKeyValue, "dmeelement" );
	if ( !pItem )
		return NULL;

	// Suppress invalid clip types
	if ( pTrack )
	{
		if ( pItem->GetClipType() != pTrack->GetClipType() )
			return NULL;
	}
	else
	{
		if ( !pTrackGroup->IsSubClipTypeAllowed( pItem->GetClipType() ) )
			return NULL;
	}

	// Never allow dropping a clip onto itself!!!
	return ( pItem != pTrackGroup->GetOwnerClip() ) ? pItem : NULL;
}


//-----------------------------------------------------------------------------
// Are we dropping clips of the appropriate type?
//-----------------------------------------------------------------------------
bool IFM_IsDroppingAnyMultiTrackClips( CDmeTrackGroup *pTrackGroup, CUtlVector< KeyValues * >& msglist );

//-----------------------------------------------------------------------------
// Are we dropping clips of the appropriate type?
//-----------------------------------------------------------------------------
bool IFM_IsDroppingHeterogenousClips( CDmeTrackGroup *pTrackGroup, CUtlVector< KeyValues * >& msglist );


//-----------------------------------------------------------------------------
// Are we dropping clips of the appropriate type?
//-----------------------------------------------------------------------------
bool IFM_IsDroppingClips( CDmeTrackGroup *pTrackGroup, CDmeTrack *pTrack, CUtlVector< CDmeClip * >& clips, CUtlVector< KeyValues * >& msglist );


//-----------------------------------------------------------------------------
// Are we dropping a single clip of the appropriate type?
//-----------------------------------------------------------------------------
CDmeClip *IFM_IsDroppingClip( CDmeTrackGroup *pTrackGroup, CDmeTrack *pTrack, CUtlVector< KeyValues * >& msglist );


//-----------------------------------------------------------------------------
// Are we dropping elements?
//-----------------------------------------------------------------------------
template< class T >
bool IFM_IsDroppingElements( CUtlVector< T * >& elements, CUtlVector< KeyValues * >& msglist )
{
	int i;
	int count = msglist.Count();
	for ( i = 0; i < count; ++i )
	{
		KeyValues *data = msglist[ i ];

		T *pItem = GetElementKeyValue< T >( data, "dmeelement" );
		if ( !pItem )
			continue;

		elements.AddToTail( pItem );
	}

	return ( elements.Count() > 0 ) ? true : false;
}

template< class T >
T *IFM_IsDroppingElement( CUtlVector< KeyValues * >& msglist )
{
	CUtlVector< T * > list;
	if ( !IFM_IsDroppingElements( list, msglist ) )
		return NULL;

	if ( list.Count() != 1 )
		return NULL;

	return list[ 0 ];
}


//-----------------------------------------------------------------------------
// Are we dropping attributes?
//-----------------------------------------------------------------------------
inline int IFM_GetDroppedAttributeCount( CUtlVector< KeyValues * >& msglist )
{
	int i;
	int nCount = msglist.Count();
	int nAttrCount = 0;
	for ( i = 0; i < nCount; ++i )
	{
		KeyValues *pData = msglist[ i ];

		CDmElement *pOwner = GetElement< CDmElement >( (DmElementHandle_t)pData->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) );
		if ( !pOwner )
			continue;

		const char *pAttributeName = pData->GetString( "attributeName", NULL );
		if ( !pAttributeName )
			continue;

		++nAttrCount;
	}

	return nAttrCount;
}

inline bool IFM_IsDroppingAttributes( CUtlVector< KeyValues * >& msglist )
{
	return IFM_GetDroppedAttributeCount( msglist ) > 0; 
}

inline bool IFM_IsDroppingAttribute( CUtlVector< KeyValues * >& msglist )
{
	return IFM_GetDroppedAttributeCount( msglist ) == 1; 
}

inline bool IFM_GetDroppedAttributes( CUtlVector< KeyValues * >& msglist, CUtlVector< DroppedAttribute_t >& attributes )
{
	int i;
	int nCount = msglist.Count();
	for ( i = 0; i < nCount; ++i )
	{
		KeyValues *pData = msglist[ i ];

		CDmElement *pOwner = GetElement< CDmElement >( (DmElementHandle_t)pData->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) );
		if ( !pOwner )
			continue;

		const char *pAttributeName = pData->GetString( "attributeName", NULL );
		if ( !pAttributeName )
			continue;

		int i = attributes.AddToTail( );
		attributes[i].m_pOwner = pOwner;
		attributes[i].m_AttributeName = pAttributeName;
		attributes[i].m_nArrayIndex = pData->GetInt( "arrayIndex", -1 );
	}
	return ( attributes.Count() > 0 );
}

#endif // IFM_DRAGDROP_H
