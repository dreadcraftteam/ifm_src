//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Implementation of CDmeGraphEditorState, a data model element which stores 
// the active state data for the graph editor. 
//
//=============================================================================

#include "sfmobjects/dmegrapheditorstate.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier1/fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//-----------------------------------------------------------------------------
// CUndoGraphEditorSelectKeys -- Undo element for selecting keys and key 
// tangents within the graph editor. Stores the current selection state when 
// created, and restores that state on undo. Redo runs the selection again with
// a copy of the original parameters.
//-----------------------------------------------------------------------------
class CUndoGraphEditorSelectKeys : public CUndoElement
{
	typedef CUndoElement BaseClass;

	struct KeySelectionState_t
	{
		CDmeHandle< CDmeCurveKey >	m_hKey;
		bool						m_bSelected : 1;
		bool						m_bInSelected : 1;
		bool						m_bOutSelected : 1;
	};

public:

	CUndoGraphEditorSelectKeys( CDmeGraphEditorState *pState, SelectionMode_t selectionMode, const CUtlVector< CDmeCurveKey * > &keyList, const CUtlVector< bool > *pInTangents = NULL, const CUtlVector< bool > *pOutTangents = NULL )
	: BaseClass( "CUndoGraphEditorSelectKeys" )
	, m_pGraphEditorState( pState )
	, m_SelectionMode( selectionMode )
	, m_bSelectTangents( false )
	{
		// Copy the list of keys being selected for use in redo
		int nNumKeys = keyList.Count();
		m_SelectedKeys.SetCount( nNumKeys );
		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			m_SelectedKeys[ iKey ] = keyList[ iKey ];
		}

		// Copy the tangent selection information if provided.
		if ( pInTangents )
		{
			m_InTangents = *pInTangents;
		}

		if ( pOutTangents )
		{
			m_OutTangents = *pOutTangents;
		}

		if ( pInTangents || pOutTangents )
		{
			m_bSelectTangents = true;
		}
	
		// Save the current selection state for undo.
		SaveSelectedKeyState();
	}

	void SaveSelectedKeyState()
	{
		const CDmaElementArray< CDmeCurveKey > &selectedKeys = m_pGraphEditorState->GetSelectedKeys();
		int nNumKeys = selectedKeys.Count();

		m_SavedKeyState.RemoveAll();
		m_SavedKeyState.SetCount( nNumKeys );

		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			CDmeCurveKey *pKey = selectedKeys[ iKey ];
			if ( pKey )
			{
				KeySelectionState_t &keyState = m_SavedKeyState[ iKey ];
				keyState.m_hKey			= pKey->GetHandle();
				keyState.m_bSelected	= pKey->IsSelected();
				keyState.m_bInSelected	= pKey->InTangentSelected();
				keyState.m_bOutSelected = pKey->OutTangentSelected();
			}
		}
	}

	void RestoreSelectedKeyState()
	{
		m_pGraphEditorState->ClearSelection();
			
		int nNumKeys = m_SavedKeyState.Count();
		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			KeySelectionState_t &keyState = m_SavedKeyState[ iKey ];		
			m_pGraphEditorState->SelectKey( keyState.m_hKey , keyState.m_bInSelected, keyState.m_bOutSelected, SELECT_ADD );
		}		
	}                                                                                          

	virtual void Undo()
	{
		RestoreSelectedKeyState();
	}

	virtual void Redo()
	{
		CUtlVector< CDmeCurveKey * > keyList;
		int nNumKeys = m_SelectedKeys.Count();
		keyList.SetCount( nNumKeys );
		for ( int iKey = 0; iKey < nNumKeys; ++iKey )
		{
			keyList[ iKey ] = m_SelectedKeys[ iKey ];
		}

		if ( m_bSelectTangents )
		{
			m_pGraphEditorState->SelectKeyTangents( keyList, m_InTangents, m_OutTangents, m_SelectionMode );
		}
		else
		{
			m_pGraphEditorState->SelectKeys( keyList, m_SelectionMode );
		}
	}


private:

	CDmeGraphEditorState						*m_pGraphEditorState;
	SelectionMode_t								m_SelectionMode;
	bool										m_bSelectTangents;
	CUtlVector< bool >							m_InTangents;
	CUtlVector< bool >							m_OutTangents;
	CUtlVector< CDmeHandle< CDmeCurveKey > >	m_SelectedKeys;
	CUtlVector< KeySelectionState_t >			m_SavedKeyState;

};


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeGraphEditorState, CDmeGraphEditorState );


//-----------------------------------------------------------------------------
// Initialize the graph editor state, constructing and initializing 
// sub-elements.
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::OnConstruction()
{
	m_CurveList.Init( this, "curveList", FATTRIB_DONTSAVE );
	m_ActiveCurveList.Init( this, "activeCurveList", FATTRIB_DONTSAVE );
	m_SelectedKeys.Init( this, "selectedKeys", FATTRIB_DONTSAVE );
	m_BookmarkSet.Init( this, "bookmarkSet", FATTRIB_DONTSAVE );
	m_bDisplayGrid.InitAndSet( this, "displayGrid", true );
}


//-----------------------------------------------------------------------------
// Perform shutdown cleanup operations
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::OnDestruction()
{


}


//-----------------------------------------------------------------------------
// Remove all curves from the list of active curves
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::RemoveAllCurves()
{
	DeactiveateAllCurves();
	m_CurveList.RemoveAll();
}


//-----------------------------------------------------------------------------
// Add or update the specified channel for editing.
//-----------------------------------------------------------------------------
CDmeGraphEditorCurve *CDmeGraphEditorState::AddCurve( CDmeChannel *pChannel, DmeFramerate_t framerate, bool bFrameSnap, const DmeClipStack_t &clipstack )
{
	if ( pChannel == NULL )
		return NULL;

	// Check to see if the channel is already in the active
	// set, if so just update the component flags.
	CDmeGraphEditorCurve *pCurve = FindCurve( pChannel );

	if ( pCurve == NULL ) 
	{
		pCurve = CreateElement< CDmeGraphEditorCurve >( CFmtStr( "graphCurve_%s", pChannel->GetName() ), GetFileId() );
		if ( pCurve == NULL )
			return NULL;
	
		pCurve->Initialize( pChannel, framerate, bFrameSnap, clipstack );
		m_CurveList.AddToTail( pCurve );

	}
	else
	{
		if ( pCurve->VerifyLogCRC() == false )
		{			
			pCurve->Initialize( pChannel, framerate, bFrameSnap, clipstack );
		}
	}


	return pCurve;		
}


//-----------------------------------------------------------------------------
// Find the graph editor curve for the specified channel
//-----------------------------------------------------------------------------
CDmeGraphEditorCurve *CDmeGraphEditorState::FindCurve( const CDmeChannel *pChannel ) const
{
	int nCurves = m_CurveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = m_CurveList[ iCurve ];
		if ( pCurve != NULL )
		{			
			if ( pCurve->IsCurveUsingChannel( pChannel ) )
				return pCurve;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Find the graph editor curve for the specified channel within the active set.
// If the curve is not in the active set of curves but is in the complete curve
// set this function will still return NULL.
//-----------------------------------------------------------------------------
CDmeGraphEditorCurve *CDmeGraphEditorState::FindActiveCurve( const CDmeChannel *pChannel ) const
{
	int nCurves = m_ActiveCurveList.Count();

	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = m_ActiveCurveList[ iCurve ];
		if ( pCurve != NULL )
		{
			if ( pCurve->IsCurveUsingChannel( pChannel ) )
				return pCurve;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Find the graph editor curve with in the active set that is associated with a
// channel of the specified name. Note that if there are multiple channels with
// the specified name in the active set this function will return NULL, as it
// is ambiguous as to which one is would be expected.
//-----------------------------------------------------------------------------
CDmeGraphEditorCurve *CDmeGraphEditorState::FindActiveCurveByChannelName( const char *name ) const
{
	CDmeGraphEditorCurve *pMatchingCurve = NULL;

	int nCurves = m_ActiveCurveList.Count();

	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = m_ActiveCurveList[ iCurve ];
		if ( pCurve != NULL )
		{
			CDmeChannel *pChannel = pCurve->GetChannel();
			if ( V_strcmp( name, pChannel->GetName() ) == 0 )
			{
				// If no curve has been matched, set this curve as the match, but if a curve has 
				// already been matched then there are at least two matches, so return NULL,
				if ( pMatchingCurve	== NULL )
				{
					pMatchingCurve = pCurve;
				}
				else
				{
					return NULL;
				}
			}
		}
	}

	return pMatchingCurve;
}


//-----------------------------------------------------------------------------
// Clear the visible flag of all of the active curves
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::DeactiveateAllCurves()
{
	int nCurves = m_ActiveCurveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = m_ActiveCurveList[ iCurve ];
		if ( pCurve != NULL )
		{
			pCurve->Finalize();
			pCurve->ClearComponents();
		}
	}

	m_ActiveCurveList.RemoveAll();

	ClearSelection();
}


//-----------------------------------------------------------------------------
// Remove the invalid curves from the specified array
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::RemoveInvalidCurves( CDmaElementArray< CDmeGraphEditorCurve > &curveList )
{
	// Iterate through the provided array and construct 
	// a list of the curves which are valid.
	int nNumCurves = curveList.Count();
	CUtlVector< CDmeGraphEditorCurve* > validCurveList( 0, nNumCurves );

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		if ( pCurve->GetChannel() == NULL )
			continue;

		validCurveList.AddToTail( pCurve );
	}

	// If not all of curves were valid, reconstruct 
	// a new array with only the valid curves.
	int nNumValidCurves = validCurveList.Count();
	if ( nNumValidCurves != nNumCurves )
	{
		curveList.Purge();
		curveList.EnsureCapacity( nNumValidCurves );

		for ( int iCurve = 0; iCurve < nNumValidCurves; ++iCurve )
		{
			curveList.AddToTail( validCurveList[ iCurve ] );
		}
	}
}


//-----------------------------------------------------------------------------
// Remove and curves which do not remove to a valid channel
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::RemoveInvalidCurves()
{
	RemoveInvalidCurves( m_CurveList );
	RemoveInvalidCurves( m_ActiveCurveList );
}


//-----------------------------------------------------------------------------
// Add the specified curve to the list of active curves
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::MakeCurveActive( CDmeGraphEditorCurve *pCurve, LogComponents_t nComponents )
{
	if ( pCurve == NULL )
		return;

	// Update the component flags of the channel, adding any of 
	// the components specified if they were not already included.
	pCurve->UpdateComponents( nComponents );
	pCurve->ClearComponentSelection();

	// Search the list of active curves to see of the specified curve is already active
	int nCurves = m_ActiveCurveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		if ( pCurve == m_ActiveCurveList[ iCurve ] )
			return;
	}

	// Add the curve to the list of active curves if it was not found in the active list
	m_ActiveCurveList.AddToTail( pCurve );
}


//-----------------------------------------------------------------------------
// Clear the current selection
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::ClearSelection()
{
	// Clear the key selection
	int nKeys = m_SelectedKeys.Count();
	if ( nKeys != 0 )
	{
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			m_SelectedKeys[ iKey ]->ClearSelection();
		}
		m_SelectedKeys.RemoveAll();
	}

	// Clear the curve component selection
	int nCurves = m_ActiveCurveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = m_ActiveCurveList[ iCurve ];
		pCurve->ClearComponentSelection();
	}
}


//-----------------------------------------------------------------------------
// Select the specified keys according to the specified selection mode
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::SelectKeys( const CUtlVector< CDmeCurveKey * > &keyList, SelectionMode_t selectionMode )
{
	if ( g_pDataModel->IsUndoEnabled() )
	{
		CUndoGraphEditorSelectKeys *pUndo = new CUndoGraphEditorSelectKeys( this, selectionMode, keyList );
		g_pDataModel->AddUndoElement( pUndo );
	}

	CDisableUndoScopeGuard disableUndoSg;

	int nKeys = keyList.Count();

	if ( selectionMode == SELECT_SET )
	{
		ClearSelection();
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			AddKeyToSelection( keyList[ iKey ], false, false );
		}
	}
	else
	{
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			SelectKey( keyList[ iKey ], false, false, selectionMode );
		}
	}
}


//-----------------------------------------------------------------------------
// Select the specified key according to the specified selection mode
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::SelectKey( CDmeCurveKey *pKey, bool bInTangent, bool bOutTangent, SelectionMode_t selectionMode )
{
	if ( pKey == NULL )
		return;

	switch ( selectionMode )
	{	
		case SELECT_SET:
			ClearSelection();
			AddKeyToSelection( pKey, bInTangent, bOutTangent );
			break;
		case SELECT_ADD:
			AddKeyToSelection( pKey, bInTangent, bOutTangent );
			break;
		case SELECT_REMOVE:
			RemoveKeyFromSelection( pKey, bInTangent, bOutTangent );
			break;
		case SELECT_TOGGLE:
			ToggleKeySelection( pKey, bInTangent, bOutTangent );
			break;
		default:
			break;
	}
}


//-----------------------------------------------------------------------------
// Find the index of the the key in the selection set
//-----------------------------------------------------------------------------
int CDmeGraphEditorState::FindSelectedKey( const CDmeCurveKey *pKey ) const
{
	int nKeys = m_SelectedKeys.Count();
	for ( int iKey = 0; iKey < nKeys; ++iKey )
	{
		if ( m_SelectedKeys[ iKey ] == pKey )
		{
			return iKey;
		}
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Add the specified key to the selection
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::AddKeyToSelection( CDmeCurveKey *pKey, bool bInTangent, bool bOutTangent )
{
	if ( pKey->IsSelected() == false )
	{
		// If the tangents have not been set for the key compute them now.
		CDmeGraphEditorCurve *pCurve = pKey->GetCurve();
		if ( pCurve )
		{
			pCurve->ComputeTangentsForKey( pKey, true );
		}
		
		m_SelectedKeys.AddToTail( pKey );
		pKey->SetSelected( true );
	}
	pKey->SetInSelected( bInTangent );
	pKey->SetOutSelected( bOutTangent );
}


//-----------------------------------------------------------------------------
// Remove the specified key from the selection
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::RemoveKeyFromSelection( CDmeCurveKey *pKey, bool bInTangent, bool bOutTangent )
{
	if ( bInTangent )
	{
		pKey->SetInSelected( false );
	}

	if ( bOutTangent )
	{
		pKey->SetOutSelected( false );
	}

	// If either the in or out tangent is specified to be removed the 
	// key will not be de-selected if either tangent remains selected.
	if ( bInTangent || bOutTangent )
	{
		if ( pKey->InTangentSelected() || pKey->OutTangentSelected() )
			return;
	}

	
	int index = FindSelectedKey( pKey );
	if ( index >= 0 )
	{
		m_SelectedKeys.Remove( index );
		pKey->SetSelected( false );
		pKey->SetInSelected( false );
		pKey->SetOutSelected( false );

		// If a key is removed from the selection the component it 
		// belongs to should no longer be considered selected.
		CDmeGraphEditorCurve *pCurve = pKey->GetCurve();
		if ( pCurve )
		{
			LogComponents_t nComponentFlag = static_cast< LogComponents_t >( 1 << pKey->GetComponent() );
			pCurve->SetComponentSelection( nComponentFlag, SELECT_REMOVE );
		}
	}
}


//-----------------------------------------------------------------------------
// Toggle the selection of the specified key
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::ToggleKeySelection( CDmeCurveKey *pKey, bool bInTangent, bool bOutTangent )
{
	if ( pKey->IsSelected() )
	{		
		if ( bInTangent )
		{
			pKey->SetInSelected( !pKey->InTangentSelected() );
		}

		if ( bOutTangent )
		{
			pKey->SetOutSelected( !pKey->OutTangentSelected() );
		}
	
		if ( bInTangent || bOutTangent )
		{
			if ( ( pKey->InTangentSelected() == false ) && ( pKey->OutTangentSelected() == false ) )
			{
				RemoveKeyFromSelection( pKey, false, false );
			}
		}
		else
		{
			RemoveKeyFromSelection( pKey, false, false );
		}
	}
	else
	{
		AddKeyToSelection( pKey, bInTangent, bOutTangent );
	}

}


//-----------------------------------------------------------------------------
// Set the tangent selection for the specified keys
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::SelectKeyTangents( const CUtlVector< CDmeCurveKey * > &keyList, const CUtlVector< bool > &inList, 
										      const CUtlVector< bool > &outList, SelectionMode_t selectionMode )
{
	if ( g_pDataModel->IsUndoEnabled() )
	{
		CUndoGraphEditorSelectKeys *pUndo = new CUndoGraphEditorSelectKeys( this, selectionMode, keyList, &inList, &outList );
		g_pDataModel->AddUndoElement( pUndo );
	}

	CDisableUndoScopeGuard disableUndoSg;

	int nKeys = keyList.Count();

	if ( ( nKeys != inList.Count() ) || ( nKeys != outList.Count() ) )
	{
		Assert( inList.Count() == nKeys );
		Assert( outList.Count() == nKeys );
		return;
	}

	if ( selectionMode == SELECT_SET )
	{
		ClearSelection();
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			AddKeyToSelection( keyList[ iKey ], inList[ iKey ], outList[ iKey ] );
		}
	}
	else
	{
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			SelectKey( keyList[ iKey ], inList[ iKey ], outList[ iKey ], selectionMode );
		}
	}
}


//-----------------------------------------------------------------------------
// Select the specified component of the specified curve and all the keys on
// the component
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::SelectCurveComponents( const CUtlVector< CDmeGraphEditorCurve * > &curveList, const CUtlVector < LogComponents_t > &nComponentFlagsList, SelectionMode_t selectionMode )
{
	// If the selection mode is set, first remove all the curves and keys from
	// the selection and then change the selection mode to add. 
	if ( selectionMode == SELECT_SET )
	{
		ClearSelection();
		selectionMode = SELECT_ADD;
	}
	
	int nNumCurves = curveList.Count();
	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{	
		LogComponents_t nComponentFlags = nComponentFlagsList[ iCurve ];
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		pCurve->SetComponentSelection( nComponentFlags, selectionMode );

		// Iterate through the component of the curve and update
		// the key selection based on selection mode.
		int nComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nComponents; ++iComp )
		{
			LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );
			// Skip an components not specified in the flag set
			if ( ( nCompFlag & nComponentFlags ) == 0 )
				continue;

			// If the selection mode is toggle we want to toggle the whole curve, but not the keys. If the curve is 
			// selected as result of the toggle select all keys, otherwise remove all keys from the selection.
			SelectionMode_t keySelectionMode = selectionMode;
			if ( keySelectionMode == SELECT_TOGGLE )
			{
				keySelectionMode = pCurve->IsComponentSelected( iComp ) ? SELECT_ADD : SELECT_REMOVE;
			}

			CUtlVector< CDmeCurveKey * > keyList;
			pCurve->GetKeysForComponents( keyList, nCompFlag );
			SelectKeys( keyList, keySelectionMode );
		}
	}
}


//-----------------------------------------------------------------------------
// Find a bookmark with the specified time
//-----------------------------------------------------------------------------
CDmeBookmark *CDmeGraphEditorState::FindBookmark( DmeTime_t time ) const
{
	int nBookmarks = m_BookmarkSet.Count();
	for ( int iBookmark = 0; iBookmark < nBookmarks; ++iBookmark )
	{
		CDmeBookmark *pBookmark = m_BookmarkSet[ iBookmark ];
		if ( pBookmark->GetTime() == time )
		{
			return pBookmark;
		}
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Add a bookmark to the set at the specified time if one does not already 
// exist.
//-----------------------------------------------------------------------------
CDmeBookmark *CDmeGraphEditorState::AddBookmark( DmeTime_t time, bool bAddToSet )
{
	CDmeBookmark *pBookmark = FindBookmark( time );

	if ( pBookmark == NULL )
	{
		pBookmark = CreateElement< CDmeBookmark >( "bookmark", GetFileId() );
		pBookmark->SetTime( time );
		MakeElementNameUnique( pBookmark, m_BookmarkSet.Get() );
		if ( bAddToSet )
		{
			m_BookmarkSet.AddToTail( pBookmark );
		}
	}
	return pBookmark;
}


//-----------------------------------------------------------------------------
// Remove all of the current bookmarks from the bookmark set
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::ClearBookmarkSet()
{
	m_BookmarkSet.Purge();
}


//-----------------------------------------------------------------------------
// Rebuild the bookmark set from the specified list of times
//-----------------------------------------------------------------------------
void CDmeGraphEditorState::SetAllBookmarks( const CUtlVector< DmeTime_t > &times )
{
	int nNumTimes = times.Count();

	CUtlVector< DmElementHandle_t > newBookmarkList( 0, nNumTimes );
	
	for ( int iTime = 0; iTime < nNumTimes; ++iTime )
	{
		DmeTime_t time = times[ iTime ];
		CDmeBookmark *pBookmark = AddBookmark( time, false );
		if ( pBookmark )
		{
			newBookmarkList.AddToTail( pBookmark->GetHandle() );
		}
	}

	m_BookmarkSet.CopyArray( newBookmarkList.Base(), newBookmarkList.Count() );
}

