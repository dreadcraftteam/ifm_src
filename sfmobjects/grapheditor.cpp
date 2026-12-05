//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Implementation of the CGraphEditor class, which is used to perform direct 
// manipulation of log data as if it were a curve.
//
//=============================================================================
#include "sfmobjects/grapheditor.h"
#include "sfmobjects/dmegrapheditorstate.h"
#include "movieobjects/dmebookmark.h"
#include "dme_controls/dmecontrols_utils.h"
#include "tier1/KeyValues.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


const CGraphEditor::OperationEntry_t CGraphEditor::sm_OperationTable[] =
{
	{ CGraphEditor::OPERATION_NONE,				"None"			},
	{ CGraphEditor::OPERATION_MOVE_KEYS,		"Move Keys"		},
	{ CGraphEditor::OPERATION_SCALE_KEYS,		"Scale Keys"	},
	{ CGraphEditor::OPERATION_SET_KEYS,			"Set Keys"		},
	{ CGraphEditor::OPERATION_BLEND_KEYS,		"Blend Keys"	},
};

const CGraphEditor::OperationEntry_t CGraphEditor::sm_TangentOperationTable[] =
{
	{ TANGENTS_FLAT,			"Flat Tangents"			},
	{ TANGENTS_LINEAR,			"Linear Tangents"		},
	{ TANGENTS_SPLINE,			"Spline Tangents"		},
	{ TANGENTS_UNIFIED,			"Unified Tangents"		},
	{ TANGENTS_ISOMETRIC,		"Isometric Tangents"	},
	{ TANGENTS_STEP,			"Step Tangents"			},
	{ TANGENTS_WEIGHTED,		"Weighted Tangents"		},
	{ TANGENTS_UNWEIGHTED,		"Unweighted Tangents"	},
};



//-----------------------------------------------------------------------------
// CUndoGraphEditorModifiyKeys -- The CUndoGraphEditorModifyKeys class is an
// undo element which serves as a base class for actual graph editor operation
// undo elements. It implements the common functionality of saving the current
// state of the selected keys and the curves those keys are on. 
//-----------------------------------------------------------------------------
class CUndoGraphEditorModifyKeys : public CUndoElement
{
	typedef CUndoElement BaseClass;

	struct KeyState_t
	{
		CDmeHandle< CDmeCurveKey >	m_hKey;
		DmeTime_t					m_Time;
		float						m_Value;
		DmeTime_t					m_InTime;
		float						m_InDelta;
		KeyTangentMode_t			m_InMode;
		DmeTime_t					m_OutTime;
		float						m_OutDelta;
		KeyTangentMode_t			m_OutMode;
		bool						m_bWeighted : 1;
		bool						m_bUnified : 1;
	};

	struct CurveState_t
	{
		CDmeHandle< CDmeGraphEditorCurve >			m_hCurve;
		CDmeHandle< CDmeLogLayer, HT_STRONG >		m_hEditLayer;
		CUtlVector< KeyState_t >					m_SelectedKeys;
	};


public:

	CUndoGraphEditorModifyKeys(	const char *pUndoName, CGraphEditor *pGraphEditor )
	: BaseClass( pUndoName )
	, m_pGraphEditor( pGraphEditor )
	{
		// Save the list of the selected keys and their current state
		SaveKeyState();
	}


protected:
	
	void SaveKeyState()
	{
		CDisableUndoScopeGuard disableUndoSg;

		CDmeGraphEditorState *pState = m_pGraphEditor->GetStateElement();
		if ( pState == NULL )
			return;

		CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
		m_pGraphEditor->GetSelectedKeysByCurve( curveKeyList, true );
		
		int nNumCurves = curveKeyList.Count();
		m_CurveStateList.SetCount( nNumCurves );

		for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
		{		
			const CUtlVector < CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];
			int nNumKeys = keyList.Count();
			
			CurveState_t &curveState = m_CurveStateList[ iCurve ];
			curveState.m_hCurve = DMELEMENT_HANDLE_INVALID;

			CUtlVector< KeyState_t > &keyStateList = curveState.m_SelectedKeys;
			keyStateList.SetCount( nNumKeys );

			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				CDmeCurveKey *pKey = keyList[ iKey ];
				if ( pKey == NULL )
					continue;
				
				KeyState_t &keyState = keyStateList[ iKey ];
				keyState.m_hKey = pKey->GetHandle();
				keyState.m_Time = pKey->GetTime();
				keyState.m_Value = pKey->GetValue();
				keyState.m_InTime = pKey->GetInTime();
				keyState.m_InDelta = pKey->GetInDelta();
				keyState.m_InMode = pKey->GetInMode();
				keyState.m_OutTime = pKey->GetOutTime();
				keyState.m_OutDelta = pKey->GetOutDelta();
				keyState.m_OutMode = pKey->GetOutMode();
				keyState.m_bWeighted = pKey->IsKeyWeighted();
				keyState.m_bUnified = pKey->IsKeyUnified();

				if ( curveState.m_hCurve == DMELEMENT_HANDLE_INVALID )
				{
					curveState.m_hCurve = pKey->GetCurve();
				}
			}

			CDmeGraphEditorCurve *pCurve = curveState.m_hCurve.Get();
			if ( pCurve )
			{
				CDmeLog *pEditLog = pCurve->m_EditLog;
				if ( pEditLog && pCurve->m_pEditLayer )
				{				
					curveState.m_hEditLayer = pEditLog->AddNewLayer();
					curveState.m_hEditLayer->CopyLayer( pCurve->m_pEditLayer );
					pEditLog->RemoveLayerFromTail();
				}
			}
		}
	}

	void RestoreKeyState()
	{
		int nNumCurves = m_CurveStateList.Count();

		for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
		{				
			CurveState_t &curveState = m_CurveStateList[ iCurve ];

			CUtlVector< KeyState_t > &keyStateList = curveState.m_SelectedKeys;		
			int nNumKeys = keyStateList.Count();
	
			CUtlVector< CDmeCurveKey * > keyList( 0, nNumKeys );
			
			CDmeGraphEditorCurve *pCurve = NULL;

			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				KeyState_t &keyState = keyStateList[ iKey ];
				CDmeCurveKey *pKey = keyState.m_hKey;
				if ( pKey )
				{
					pKey->SetTime( keyState.m_Time );
					pKey->SetValue( keyState.m_Value );
					pKey->SetInTime( keyState.m_InTime );
					pKey->SetInDelta( keyState.m_InDelta );
					pKey->SetInMode( keyState.m_InMode );
					pKey->SetOutTime( keyState.m_OutTime );
					pKey->SetOutDelta( keyState.m_OutDelta );
					pKey->SetOutMode( keyState.m_OutMode );
					pKey->m_Weighted = keyState.m_bWeighted;
					pKey->m_Unified = keyState.m_bUnified;

					keyList.AddToTail( pKey );

					if ( pCurve == NULL )
					{
						pCurve = pKey->GetCurve();
					}
				}
			}

			if ( pCurve )
			{
				pCurve->SortKeyList();
				if ( pCurve->m_pEditLayer )
				{			
					if ( curveState.m_hEditLayer != DMELEMENT_HANDLE_INVALID ) 
					{
						pCurve->m_pEditLayer->CopyLayer( curveState.m_hEditLayer );
					}
					else 
					{
						Assert( pCurve->m_EditLog->GetLayer( pCurve->m_EditLog->GetTopmostLayer() ) == pCurve->m_pEditLayer );
						pCurve->m_EditLog->RemoveLayerFromTail();
						pCurve->m_pEditLayer = NULL;
					}
				}
			}
		}
	}


protected:

	CGraphEditor				*m_pGraphEditor;
	CUtlVector< CurveState_t >	m_CurveStateList;

};


//-----------------------------------------------------------------------------
// CUndoGraphEditorMoveKeys -- Undo element for the move keys operation, relies
// on the modify keys undo element to store and restore the key and curve 
// state, stores the information needed to repeat the move operation for redo.
//-----------------------------------------------------------------------------
class CUndoGraphEditorMoveKeys : public CUndoGraphEditorModifyKeys
{	

public:

	CUndoGraphEditorMoveKeys( CGraphEditor *pGraphEditor, float flValueDelta, float flValueScale, float flTimeScale, DmeTime_t timeDelta, DmeTime_t cursorTime, bool bSnapToFrames, bool bUnifiedTangents )
	: CUndoGraphEditorModifyKeys( "CUndoGraphEditorMoveKeys", pGraphEditor )
	, m_flValueDelta( flValueDelta )
	, m_flValueScale( flValueScale )
	, m_flTimeScale( flTimeScale )
	, m_TimeDelta( timeDelta )
	, m_CursorTime( cursorTime )
	, m_bSnapToFrame( bSnapToFrames	)
	, m_bUnifiedTangents( bUnifiedTangents )
	{
			
	}

	virtual void Undo()
	{
		RestoreKeyState();
	}

	virtual void Redo()
	{
		m_pGraphEditor->MoveSelectedKeys( m_TimeDelta, m_flValueDelta, m_flValueScale, m_flTimeScale, m_CursorTime, m_bSnapToFrame, m_bUnifiedTangents, false );
	}

private:

	float		m_flValueDelta;
	float		m_flValueScale;
	float		m_flTimeScale;
	DmeTime_t	m_TimeDelta;
	DmeTime_t	m_CursorTime;
	bool		m_bSnapToFrame;
	bool		m_bUnifiedTangents;
	bool		m_bEditLayerUndoable;
};


//-----------------------------------------------------------------------------
// CUndoGraphEditorScaleKeys -- Undo element for scale keys operation, relies
// on the modify keys undo element to store and restore the key and curve 
// state, stores the information needed to repeat the scale operation for redo.
//-----------------------------------------------------------------------------
class CUndoGraphEditorScaleKeys : public CUndoGraphEditorModifyKeys
{

public:

	CUndoGraphEditorScaleKeys( CGraphEditor *pGraphEditor, float flTimeScaleFctor, float flValueScaleFactor, DmeTime_t originTime, float flOriginValue )
	: CUndoGraphEditorModifyKeys( "CUndoGraphEditorScaleKeys", pGraphEditor )
	, m_flValueScale( flValueScaleFactor )
	, m_flTimeScale( flTimeScaleFctor )
	, m_flOriginValue( flOriginValue )
	, m_OriginTime( originTime )
	{
	
	}

	virtual void Undo()
	{
		RestoreKeyState();
	}

	virtual void Redo()
	{
		m_pGraphEditor->ScaleSelectedKeys( m_flTimeScale, m_flValueScale, m_OriginTime, m_flOriginValue, false );
	}

private:

	float		m_flValueScale;
	float		m_flTimeScale;
	float		m_flOriginValue;
	DmeTime_t	m_OriginTime;

};


//-----------------------------------------------------------------------------
// CUndoGraphEditorModifyTangents -- Undo element for the modify tangents 
// operation, relies on the modify keys undo element to store and restore the 
// key and curve state, stores the information needed to repeat the tangent
// modification operation for redo.
//-----------------------------------------------------------------------------
class CUndoGraphEditorModifyTangents : public CUndoGraphEditorModifyKeys 
{

public:

	CUndoGraphEditorModifyTangents( CGraphEditor *pGraphEditor, TangentOperation_t tangentOperation, float flUnitsPerSecond, bool bUpdateLog )
	: CUndoGraphEditorModifyKeys( "CUndoGraphEditorModifyTangents", pGraphEditor )
	, m_TangentOperation( tangentOperation )
	, m_flUnitsPerSecond( flUnitsPerSecond )
	, m_bUpdateLog( bUpdateLog )
	{

	}

	virtual void Undo()
	{
		RestoreKeyState();
	}

	virtual void Redo()
	{
		m_pGraphEditor->ModifyTangents( m_TangentOperation, m_flUnitsPerSecond, m_bUpdateLog );
	}


private:

	TangentOperation_t	m_TangentOperation;
	float				m_flUnitsPerSecond;
	bool				m_bUpdateLog;

};


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CGraphEditor::CGraphEditor()
: m_framerate( 30 )
, m_pState( NULL )
, m_bBuildingBookmarks( false )
, m_bStartOperation( false )
, m_bOffsetMode( false )
, m_bAddKeysStepped( false )
, m_OperationMode( OPERATION_NONE )
{
	
}


//-----------------------------------------------------------------------------
// Destructor
//-----------------------------------------------------------------------------
CGraphEditor::~CGraphEditor()
{

}


//-----------------------------------------------------------------------------
// Set the pointer to the current state element
//-----------------------------------------------------------------------------
void CGraphEditor::SetStateElement( CDmeGraphEditorState *pStateElement )
{
	m_pState = pStateElement;
}


//-----------------------------------------------------------------------------
// Set the frame rate to be used by the graph editor when performing sampling 
// operations
//-----------------------------------------------------------------------------
void CGraphEditor::SetFramerate( DmeFramerate_t framerate )
{
	m_framerate = framerate;
}


//-----------------------------------------------------------------------------
// Set the current clip stack, defining the local time frame in which the graph
// is operating
//-----------------------------------------------------------------------------
void CGraphEditor::SetClipstack( const DmeClipStack_t &clipStack )
{
	m_clipstack = clipStack;
}


//-----------------------------------------------------------------------------
// Get the pointer to the state element in use by the graph editor
//-----------------------------------------------------------------------------
CDmeGraphEditorState *CGraphEditor::GetStateElement()
{
	return m_pState;
}


//-----------------------------------------------------------------------------
// Start a new operation
//-----------------------------------------------------------------------------
void CGraphEditor::StartOperation()
{
	if ( ( m_OperationMode != OPERATION_NONE ) || ( m_bStartOperation == true ) )
	{
		Warning( "Cannot call StartOperation() while in an operation, call FinishOperation() first.\n" );
		Assert( m_OperationMode == OPERATION_NONE );
		Assert( m_bStartOperation == false );
		return;
	}

	m_bStartOperation = true;	
}


//-----------------------------------------------------------------------------
// Finish the current operation and finalize the curve modifications
//-----------------------------------------------------------------------------
void CGraphEditor::FinishOperation()
{
	// Set the start flag to false, normally this will already be set to false, 
	// but if FinishOperation() is called immediately after StartOperation()
	// without any operations occurring then m_bStartOperation will still be true.
	m_bStartOperation = false;

	if ( m_OperationMode != OPERATION_NONE )
	{			
		FinalizeChanges();
						
		// Finish the undo operation started in SetOperationMode()
		g_pDataModel->FinishUndo();
	}

	m_OperationMode = OPERATION_NONE;
}


//-----------------------------------------------------------------------------
// Cancel the current operation
//-----------------------------------------------------------------------------
void CGraphEditor::AbortOperation()
{	
	m_bStartOperation = false;

	if ( m_OperationMode != OPERATION_NONE )
	{
		g_pDataModel->AbortUndoableOperation();
	}

	m_OperationMode = OPERATION_NONE;
}


//-----------------------------------------------------------------------------
// Set the specified operation mode and perform initialization for that mode
//-----------------------------------------------------------------------------
void CGraphEditor::SetOperationMode( Operation_t mode )
{
	if ( m_OperationMode != OPERATION_NONE )
	{
		if ( mode != m_OperationMode )
		{
			Warning( "Graph editor attempted to perform %s operation wile already performing a %s operation.\n", 
				sm_OperationTable[ mode ].name, sm_OperationTable[ m_OperationMode ].name );
			Assert( mode == m_OperationMode );
			return;
		}
	}

	// Only do anything on the first call to SetOperationMode after a call to StartOperation. 
	// It is valid to call SetOperation() multiple times as long as it is with the same
	// operation mode, but it won't do anything after the first call.
	if ( m_bStartOperation == true )
	{
		Assert( m_OperationMode == OPERATION_NONE );
		Assert( g_pDataModel->IsUndoEnabled() );
		m_OperationMode = mode;
		m_bStartOperation = false;
		g_pDataModel->StartUndo( sm_OperationTable[ mode ].name, sm_OperationTable[ mode ].name );
	}
	else if ( m_OperationMode == mode )
	{
		// If this is just one step of an operation occurring over multiple frames abort the current operation 
		// and start a new one, that way there is only a single move operation on the undo stack in the end.
		CDisableNotifyScopeGuard disableNotifySg;
		g_pDataModel->AbortUndoableOperation();
		const char *operationName = sm_OperationTable[ mode ].name;
		g_pDataModel->StartUndo( operationName, operationName );
	}
}


//-----------------------------------------------------------------------------
// Move the currently selected keys by the specified amount and time
//-----------------------------------------------------------------------------
void CGraphEditor::MoveSelectedKeys( DmeTime_t timeDelta, float flValueDelta, float flValueScale, float flTimeScale, DmeTime_t cursorTime, bool bSnapToFrames, bool bUnifiedTangents, bool bEditLayerUndoable )
{	
	if ( m_pState == NULL )
		return;

	SetOperationMode( OPERATION_MOVE_KEYS );

	if ( g_pDataModel->IsUndoEnabled() )
	{
		CUndoGraphEditorMoveKeys *pUndo = new CUndoGraphEditorMoveKeys( this, flValueDelta, flValueScale, flTimeScale, timeDelta, cursorTime, bSnapToFrames, bUnifiedTangents );
		g_pDataModel->AddUndoElement( pUndo );
	}
	
	{
		CDisableUndoScopeGuard disableUndoSG;

		// Build an array of key arrays organized by 
		// the curve to which the key belongs.
		CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
		GetSelectedKeysByCurve( curveKeyList );

		// Iterate through the array of key arrays and determine the 
		// curve for each array from the first key in the array. 
		int nCurves = curveKeyList.Count();
		for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
		{
			CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];

			// Move all of the keys associated with the curve. 
			CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
			if ( pCurve )
			{	
				DmeTime_t localCursorTime = DMETIME_INVALID;
				CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
				if ( pChannelsClip )
				{
					localCursorTime = pChannelsClip->ToChildMediaTime( cursorTime, false );
				}

				pCurve->MoveKeys( keyList, timeDelta, flValueDelta, m_clipstack, m_framerate, flValueScale, flTimeScale, localCursorTime, bSnapToFrames, bUnifiedTangents );
				pCurve->UpdateEditLayer( m_framerate, m_clipstack, bEditLayerUndoable, m_bOffsetMode );
			}
		}
	}

	// Update the bookmark positions to match the new key positions.
	if ( timeDelta != DMETIME_ZERO )
	{
		BuildBookmarksFromCurves();	
	}

	// If not in the middle of an operation, finalize the changes to the logs.
	if ( m_OperationMode == OPERATION_NONE )
	{
		FinalizeChanges();
	}
}


//-----------------------------------------------------------------------------
// Scale the currently selected keys by the specified amount using the provided
// origin
//-----------------------------------------------------------------------------
void CGraphEditor::ScaleSelectedKeys( float flTimeScaleFctor, float flValueScaleFactor, DmeTime_t originTime, float flOriginValue, bool bEditLayerUndoable )
{
	if ( m_pState == NULL )		
		return;

	SetOperationMode( OPERATION_SCALE_KEYS );

	if ( g_pDataModel->IsUndoEnabled() )
	{
		CUndoGraphEditorScaleKeys *pUndo = new CUndoGraphEditorScaleKeys( this, flTimeScaleFctor, flValueScaleFactor, originTime, flOriginValue );
		g_pDataModel->AddUndoElement( pUndo );
	}


	{
		CDisableUndoScopeGuard disableUndoSG;

		// Build an array of key arrays organized by 
		// the curve to which the key belongs.
		CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
		GetSelectedKeysByCurve( curveKeyList );

		// Iterate through the array of key arrays and determine the 
		// curve for each array from the first key in the array. 
		int nCurves = curveKeyList.Count();
		for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
		{
			CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];

			// Scale all of the keys associated with the curve. 
			CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
			if ( pCurve )
			{	
				DmeTime_t localOriginTime = DMETIME_INVALID;
				CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
				if ( pChannelsClip )
				{
					localOriginTime = pChannelsClip->ToChildMediaTime( originTime, false );
				}

				pCurve->ScaleKeys( keyList, flTimeScaleFctor, flValueScaleFactor, localOriginTime, flOriginValue, m_clipstack, m_framerate );
				pCurve->UpdateEditLayer( m_framerate, m_clipstack, bEditLayerUndoable, m_bOffsetMode );
			}
		}
	}


	// Update the bookmark positions to match the new key positions.
	if ( ( flTimeScaleFctor > 1.01f ) || ( flTimeScaleFctor < 0.99f ) )
	{
		BuildBookmarksFromCurves();
	}

	// If not in the middle of an operation, finalize the changes to the logs.
	if ( m_OperationMode == OPERATION_NONE )
	{
		FinalizeChanges();
	}

}


//-----------------------------------------------------------------------------
// Finalize all of the modifications that have been made to the curves
//-----------------------------------------------------------------------------
void CGraphEditor::FinalizeChanges() const
{
	VPROF_BUDGET( "CGraphEditor::FinalizeChanges", "SFM" );

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	
	int nCurves = curveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		pCurve->FlattenEditLog();
	}
}


//-----------------------------------------------------------------------------
// Delete the currently selected keys
//-----------------------------------------------------------------------------
bool CGraphEditor::DeleteSelectedKeys()
{
	bool bChanges = false;

	if ( m_pState == NULL )
		return false;
	
	// Build an array of key arrays organized by 
	// the curve to which the key belongs.
	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	GetSelectedKeysByCurve( curveKeyList );

	int nCurves = curveKeyList.Count();

	if ( nCurves > 0 )
	{
		g_pDataModel->StartUndo( "Delete Keys", "Delete Keys" );

		for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
		{
			CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];

			// Move all of the keys associated with the curve. 
			CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
			if ( pCurve )
			{	
				pCurve->DeleteKeys( keyList );
				pCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
				bChanges = true;
			}
		}


		if ( bChanges )
		{
			// Update the bookmarks so that any bookmarks that
			// no longer correspond to a key are removed.
			BuildBookmarksFromCurves();

			FinalizeChanges();
		}
		
		// Clear the selection since we just delete all of the selected keys.
		m_pState->ClearSelection();

		g_pDataModel->FinishUndo();
	}


	return bChanges;
}


//-----------------------------------------------------------------------------
// Modify the tangents of the currently selected keys using the specified
// operation
//-----------------------------------------------------------------------------
bool CGraphEditor::ModifyTangents( TangentOperation_t operation, float flUnitsPerSecond, bool bUpdateLog )
{	
	bool bChanges = false;

	if ( m_pState == NULL )
		return false;

	// Build an array of key arrays organized by 
	// the curve to which the key belongs.
	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	GetSelectedKeysByCurve( curveKeyList );
	int nCurves = curveKeyList.Count();

	if ( nCurves > 0 )
	{
		const char *operationName = sm_TangentOperationTable[ operation ].name;
		g_pDataModel->StartUndo( operationName, operationName );

		if ( g_pDataModel->IsUndoEnabled() )
		{
			CUndoGraphEditorModifyTangents *pUndo = new CUndoGraphEditorModifyTangents( this, operation, flUnitsPerSecond, bUpdateLog );
			g_pDataModel->AddUndoElement( pUndo );
		}

		{
			CDisableUndoScopeGuard disableUndoSG;

			for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
			{
				CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];
				CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
				if ( pCurve )
				{	
					int nNumKeys = keyList.Count();
					for ( int iKey = 0; iKey < nNumKeys; ++iKey )
					{
						CDmeCurveKey *pKey = keyList[ iKey ];
						pCurve->SetKeyTangents( pKey, operation, true, flUnitsPerSecond );
					}

					if ( bUpdateLog )
					{
						pCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
						bChanges = true;
					}
				}
			}
		}

		if ( bChanges )
		{
			FinalizeChanges();
		}
		g_pDataModel->FinishUndo();
	}

	return bChanges;
}


//-----------------------------------------------------------------------------
// Remove all of the active curves from the graph editor
//-----------------------------------------------------------------------------
void CGraphEditor::RemoveAllCurves()
{
	if ( m_pState )
	{
		m_pState->RemoveAllCurves();
	}
}


//-----------------------------------------------------------------------------
// Remove all of the curves from the list of active curves ( the ones visible
// in the graph editor )
//-----------------------------------------------------------------------------
void CGraphEditor::DeactivateAllCurves()
{
	if ( m_pState )
	{
		m_pState->DeactiveateAllCurves();
	}
}


//-----------------------------------------------------------------------------
// Update the curves associated with the specified channels from their base log 
// data
//-----------------------------------------------------------------------------
void CGraphEditor::UpdateActiveCurvesFromChannels( const CUtlVector< CDmeChannel * > &channelList )
{
	if ( m_pState )
	{
		m_pState->ClearSelection();
	}

	int nNumChannels = channelList.Count();
	CUtlVector< CDmeGraphEditorCurve * > curveList( 0, nNumChannels );
	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( channelList[ iChannel ] );
		if ( pCurve )
		{			
			pCurve->InitializeEditLog( m_framerate, m_clipstack );
			pCurve->BuildKeysFromLog( m_framerate, false, m_clipstack );
		}
	}
}


//-----------------------------------------------------------------------------
// Set the active channels which are to be edited
//-----------------------------------------------------------------------------
void CGraphEditor::SetActiveChannels( CUtlVector< CDmeChannel * > &channelList, CUtlVector< LogComponents_t > &componentFlags, bool bFrameSnap )
{
	Assert( channelList.Count() == componentFlags.Count() );
	if ( channelList.Count() != componentFlags.Count() )
		return;
		
	if ( m_pState == NULL )
		return;

	CUndoScopeGuard undoSg( "Set graph editor logs" );

	// Remove any curves whose channels have been destroyed, this can 
	// happen when detaching a rig or destroying an animation set.
	m_pState->RemoveInvalidCurves();	

	// Remove all curves to from the list of active curves
	m_pState->DeactiveateAllCurves();

	// Add each of the channels to the graph editor state 
	// with the specified component selection flags.
	int nChannels = channelList.Count();
	for ( int iChannel = 0; iChannel < nChannels; ++iChannel )
	{
		CDmeGraphEditorCurve *pCurve = m_pState->AddCurve( channelList[ iChannel ], m_framerate, bFrameSnap, m_clipstack );
		if ( pCurve )
		{
			m_pState->MakeCurveActive( pCurve, componentFlags[ iChannel ] );
		}
	}

	// Update the bookmark set to match the log bookmarks 
	// on the newly selected set of channels.
	BuildBookmarksFromCurves();
}


//-----------------------------------------------------------------------------
// Set a key value for all active components of the curves associated with the 
// specified channels
//-----------------------------------------------------------------------------
void CGraphEditor::SetKeysForChannels( const CUtlVector< CDmeChannel * > &channelList, DmeTime_t globalTime, bool bFinal )
{
	int nNumChannels = channelList.Count();
	if ( nNumChannels <= 0 )
		return;

	CUtlVector< CDmeChannel * > validChannelList( 0, nNumChannels );
	CUtlVector< CDmAttribute * > attributeList( 0, nNumChannels );
	CUtlVector< LogComponents_t > componentFlagList( 0, nNumChannels );

	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		CDmeChannel *pChannel = channelList[ iChannel ];
		if ( pChannel == NULL )
			continue;

		CDmAttribute *pAttr = pChannel->GetFromAttribute();
		if ( pAttr )
		{
			attributeList.AddToTail( pAttr );
			validChannelList.AddToTail( pChannel );
			componentFlagList.AddToTail( LOG_COMPONENTS_ALL );
		}
	}

	SetKeysForChannels( attributeList, validChannelList, componentFlagList, globalTime, bFinal );
}


//-----------------------------------------------------------------------------
// Set a key value for the specified components of the curve associated with 
// the provided channel
//-----------------------------------------------------------------------------
void CGraphEditor::SetKeysForChannels( const CUtlVector< CDmAttribute * > &keyValueAttributes, const CUtlVector< CDmeChannel * > &channelList, const CUtlVector< LogComponents_t > &componentFlags, DmeTime_t globalTime, bool bFinal )
{
	// The key value attribute array and the component flags array must be the same size as the channels array
	int nNumChannels = channelList.Count();
	if ( ( keyValueAttributes.Count() != nNumChannels ) || ( componentFlags.Count() != nNumChannels ) )
	{
		Assert( keyValueAttributes.Count() == nNumChannels );
		Assert( componentFlags.Count() == nNumChannels );
		return;
	}

	if ( nNumChannels == 0 )
		return;


	// Build a list of the curves corresponding to each of the channels. Add an entry to the list for each channel 
	// even if the curve for the channel is not found so that the curve list corresponds directly to the channel list.
	CUtlVector< CDmeGraphEditorCurve * > curveList( 0, nNumChannels );
	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		CDmeChannel *pChannel = channelList[ iChannel ];
		CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( pChannel );
		curveList.AddToTail( pCurve );
	}


	// Convert the provided time to the local time of the shot on which the graph editor 
	DmeTime_t localTime = m_clipstack.ToChildMediaTime( globalTime, false );

	
	if ( m_OperationMode != OPERATION_SET_KEYS )
	{	
		CUndoScopeGuard undoAddKeys( "Add keys to curves" );

		// On the first call, make sure the all of the curves have keys at the specified time
		for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
		{
			CDmeGraphEditorCurve *pCurve = curveList[ iChannel ];
			if ( pCurve )
			{
				AddKeyMode_t keyMode = m_bAddKeysStepped ? ADD_KEYS_STEPPED : ADD_KEYS_INTERPOLATE;				
				LogComponents_t curveComponentFlags = pCurve->GetComponentFlags() & componentFlags[ iChannel ];
				pCurve->AddKeysAtTime( localTime, curveComponentFlags, true, keyMode, false );
			}
		}

		// Make sure there is a bookmark at the time of the key
		m_pState->AddBookmark( localTime );
	}


	// Start or continue the set keys operation, if the start operation 
	// flag is not set the operation mode will not be changed.
	SetOperationMode( OPERATION_SET_KEYS );

	for ( int iChannel = 0; iChannel < nNumChannels; ++iChannel )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iChannel ];
		if ( pCurve )
		{
			LogComponents_t curveComponentFlags = pCurve->GetComponentFlags() & componentFlags[ iChannel ];
			pCurve->SetKeyAtTime( localTime, curveComponentFlags, keyValueAttributes[ iChannel ] );
			pCurve->UpdateEditLayer( m_framerate, m_clipstack, !bFinal, m_bOffsetMode );

			// If not in the middle of an operation, finalize the changes to the logs.
			if ( m_OperationMode == OPERATION_NONE )
			{
				pCurve->FlattenEditLog();
			}
		}
	}
}




//-----------------------------------------------------------------------------
// Get the value of all of the components of the curve associated with the 
// specified channel at the given time
//-----------------------------------------------------------------------------
int CGraphEditor::GetValuesForChannel( CDmeChannel *pChannel, DmeTime_t time, float *pValues, int maxComponents ) const
{
	if ( m_pState == NULL )
		return -1;

	// Find the active curve associated with the specified channel, if there is not
	// a curve associated with the specified channel return -1 to indicate failure.
	CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( pChannel );
	if ( pCurve == NULL )
		return -1;

	// Convert the time from a global time to a time relative 
	// to the shot the graph editor is currently operating on.
	DmeTime_t shotTime = m_clipstack.ToChildMediaTime( time, false );

	// The number of component values that will be retrieved is the lesser of the
	// number of the components on the curve or number of spaces available in the provided array. 
	int nNumComponents = MIN( maxComponents, pCurve->GetNumComponents() );
	
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		pValues[ iComp ] = pCurve->GetEditValue( shotTime, iComp );
	}

	// Return the number of component values which were actually retrieved
	return nNumComponents;
}


//-----------------------------------------------------------------------------
// Set the value of all of the components of the curve associated with the 
// specified channel at the given time
//-----------------------------------------------------------------------------
bool CGraphEditor::SetValuesForChannel( CDmeChannel *pChannel, DmeTime_t time, const float *pValues, int nNumValues ) const
{
	if ( m_pState == NULL )
		return false;

	// Find the active curve associated with the specified channel, if there is not
	// a curve associated with the specified channel return -1 to indicate failure.
	CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( pChannel );
	if ( pCurve == NULL )
		return false;
	
	// Convert the time from a global time to a time relative 
	// to the shot the graph editor is currently operating on.
	DmeTime_t shotTime = m_clipstack.ToChildMediaTime( time, false );

	// The number of component values that will be retrieved is the lesser of the
	// number of the components on the curve or number of spaces available in the provided array. 
	int nNumComponents = MIN( nNumValues, pCurve->GetNumComponents() );
	
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		if ( pCurve->IsComponentVisible( iComp ) )
		{			
			// First add the key, then set the value of the key, if the value is set the key will 
			// be added but the tangents will be calculated the new value instead of the original value.
			AddKeyMode_t keyMode = m_bAddKeysStepped ? ADD_KEYS_STEPPED : ADD_KEYS_INTERPOLATE;				
			LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );
			pCurve->AddKeysAtTime( shotTime, nCompFlag, true, keyMode, false );
			pCurve->SetKeyAtTime( shotTime, iComp, pValues[ iComp ] );
		}
	}

	pCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
	pCurve->FlattenEditLog();

	return true;
}


//-----------------------------------------------------------------------------
// Blend the selected keys on each of the specified channels to the provided 
// value for each channel
//-----------------------------------------------------------------------------
void CGraphEditor::BlendSelectedKeysForChannels( const CUtlVector< CDmeChannel * > &channelList,  const CUtlVector< Vector4D > &valueList, float flBlendFactor, bool bFinal )
{	
	if ( m_pState == NULL )
		return;

	int nNumChannels = channelList.Count();
	if ( ( valueList.Count() != nNumChannels ) )
	{
		Assert( valueList.Count() == nNumChannels );
		return;
	}

	if ( nNumChannels <= 0 )
		return;

	// Build an array of key arrays organized by 
	// the curve to which the key belongs.
	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	GetSelectedKeysByCurve( curveKeyList );

	SetOperationMode( OPERATION_BLEND_KEYS );

	int nCurves = curveKeyList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];

		CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
		if ( pCurve == NULL )
			continue;

		CDmeChannel *pChannel = pCurve->GetChannel();

		int index = channelList.Find( pChannel );
		if ( index == channelList.InvalidIndex() )
			continue;

		CDmeLog *pLog = pChannel->GetLog();
		if ( pLog == NULL )
			continue;

		DmAttributeType_t channelDataType = pLog->GetDataType();
		
		pCurve->BlendKeys( keyList, valueList[ index ], channelDataType, flBlendFactor );
		pCurve->UpdateEditLayer( m_framerate, m_clipstack, !bFinal, m_bOffsetMode );

		// If not in the middle of an operation, finalize the changes to the logs.
		if ( m_OperationMode == OPERATION_NONE )
		{
			pCurve->FlattenEditLog();
		}
	}
}


//-----------------------------------------------------------------------------
// Blend the selected keys on the curves associated with each of the specified 
// channels to the value on the curve at the specified time.
//-----------------------------------------------------------------------------
void CGraphEditor::BlendSelectedKeysForChannels( const CUtlVector< CDmeChannel * > &channelList, DmeTime_t globalTargetTime, float flBlendFactor, bool bFinal )
{
	if ( m_pState == NULL )
		return;

	int nNumChannels = channelList.Count();
	if ( nNumChannels <= 0 )
		return;

	// Convert the provided time to the local time of the shot on which the graph editor 
	DmeTime_t localTime = m_clipstack.ToChildMediaTime( globalTargetTime, false );

	// Build an array of key arrays organized by 
	// the curve to which the key belongs.
	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	GetSelectedKeysByCurve( curveKeyList );

	SetOperationMode( OPERATION_BLEND_KEYS );

	int nCurves = curveKeyList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];

		CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
		if ( pCurve == NULL )
			continue;

		CDmeChannel *pChannel = pCurve->GetChannel();

		int index = channelList.Find( pChannel );
		if ( index == channelList.InvalidIndex() )
			continue;

		pCurve->BlendKeys( keyList, localTime, flBlendFactor );
		pCurve->UpdateEditLayer( m_framerate, m_clipstack, !bFinal, m_bOffsetMode );

		// If not in the middle of an operation, finalize the changes to the logs.
		if ( m_OperationMode == OPERATION_NONE )
		{
			pCurve->FlattenEditLog();
		}
	}

}


//-----------------------------------------------------------------------------
// Select the specified set of keys according to the provided selection mode
//-----------------------------------------------------------------------------
void CGraphEditor::SelectKeys( CUtlVector< CDmeCurveKey * > &keyList, SelectionMode_t selectionMode )
{
	if ( m_pState )
	{
		CUndoScopeGuard undoSg( "Select Keys" );
		m_pState->SelectKeys( keyList, selectionMode );
	}
}


//-----------------------------------------------------------------------------
// Select the specified keys and their tangents according to the specified 
// selection mode
//-----------------------------------------------------------------------------
void CGraphEditor::SelectKeyTangents( CUtlVector< CDmeCurveKey * > &keyList, CUtlVector< bool > &inTangents, CUtlVector< bool > &outTangents, SelectionMode_t selectionMode )
{
	if ( m_pState )
	{
		CUndoScopeGuard undoSg( "Select Tangents" );
		m_pState->SelectKeyTangents( keyList, inTangents, outTangents, selectionMode );
	}
}


//-----------------------------------------------------------------------------
// Select the specified component of the specified curve and all the keys on 
// the component
//-----------------------------------------------------------------------------
void CGraphEditor::SelectCurveComponents( const CUtlVector< CDmeGraphEditorCurve * > &curveList, const CUtlVector < LogComponents_t > &nComponentFlagsList, SelectionMode_t selectionMode )
{
	if ( m_pState )
	{
		CUndoScopeGuard undoSg( "Select curves" );
		m_pState->SelectCurveComponents( curveList, nComponentFlagsList, selectionMode );
	}
}



//-----------------------------------------------------------------------------
// Copy the currently selected keys to the clipboard. 
//-----------------------------------------------------------------------------
void CGraphEditor::CopySelectedKeys()
{		
	CUtlVector< KeyValues * > keyValueList;	
	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();

	int nCurves = curveList.Count();

	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{	
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		int nNumComponents = pCurve->GetNumComponents();

		KeyValues *pCurveEntry = NULL;

		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			KeyValues *pComponentEntry = NULL;
			int nNumKeys = pCurve->GetNumKeys( iComp );
			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				CDmeCurveKey *pCurveKey = pCurve->GetKey( iKey, iComp );
				if ( pCurveKey == NULL )
					continue;

				if ( pCurveKey->IsSelected() )
				{
					// Create the key values entry for the curve and the component if they do not yet exist, this
					// is not done until the first selected key for the component is found so that the key value
					// entry will not be created for the curve and component if there are no selected keys.

					// Create the entry for the curve, provide it with a reference to the associated channel.
					if ( pCurveEntry == NULL )
					{
						CDmeChannel *pChannel = pCurve->GetChannel();

						pCurveEntry = new KeyValues( "Curve" );
						SetElementKeyValue( pCurveEntry, "channel", pChannel );
						keyValueList.AddToTail( pCurveEntry );
					}

					// Create the entry for the component and add it as a sub-key of the curve entry
					if ( pComponentEntry == NULL )
					{
						pComponentEntry = new KeyValues( "Component", "index", iComp );
						pCurveEntry->AddSubKey( pComponentEntry );
					}

					// Convert the key time to a global time
					DmeTime_t channelTime = pCurveKey->GetTime();
					CDmeChannelsClip* pChannelsClip = pCurve->GetChannelsClip();
					DmeTime_t shotTime = pChannelsClip->FromChildMediaTime( channelTime, false );
					DmeTime_t globalTime = m_clipstack.FromChildMediaTime( shotTime, false );

					// Create the key values entry for the curve key and add it as a sub key of the component
					KeyValues *pKeyEntry = new KeyValues( "Key" ); 
					pKeyEntry->SetInt( "time", globalTime.GetTenthsOfMS() );
					pKeyEntry->SetFloat( "value", pCurveKey->GetValue() );
					pKeyEntry->SetInt( "inTime", pCurveKey->GetInTime().GetTenthsOfMS() );
					pKeyEntry->SetFloat( "inDelta", pCurveKey->GetInDelta() );
					pKeyEntry->SetInt( "outTime", pCurveKey->GetOutTime().GetTenthsOfMS() );
					pKeyEntry->SetFloat( "outDelta", pCurveKey->GetOutDelta() );
					pComponentEntry->AddSubKey( pKeyEntry );

				}

			}
		}
	}

	g_pDataModel->SetClipboardData( keyValueList );

}


//-----------------------------------------------------------------------------
// Cut the currently selected keys and store them in the clipboard
//-----------------------------------------------------------------------------
void CGraphEditor::CutSelectedKeys()
{
	// Cut is just copy then delete
	CopySelectedKeys();
	DeleteSelectedKeys();
}


//-----------------------------------------------------------------------------
// Get the name of the type of data being held by the channel, which is the 
// name of the from attribute associated with the channel.
//-----------------------------------------------------------------------------
const char *GetDataNameForChannel( CDmeChannel *pChannel )
{
	if ( pChannel == NULL )
		return NULL;
	
	CDmAttribute *pFromAttribute = pChannel->GetFromAttribute();
	if ( pFromAttribute == NULL )
		return NULL;
		
	return pFromAttribute->GetName();
}


//-----------------------------------------------------------------------------
// Paste the keys from the clipboard at the specified time. If the connect 
// option is specified all of the keys will be offset by the difference between
// the first key on the clipboard and the value of the curve at the specified
// time. If insert is specified all of the keys after the specified time will
// be shifted in time by the length of the time range of the keys on the 
// clipboard.
//-----------------------------------------------------------------------------
void CGraphEditor::PasteKeysFromClipboard( DmeTime_t pasteTime, PasteMode_t pasteMode, bool bConnect )
{
	VPROF_BUDGET( "CGraphEditor::PasteKeysFromClipboard", "SFM" );

	// There are several cases of paste behavior which depend on both the keys copied onto the 
	// clipboard and curves and components they belong to and on the currently active (selected)
	// set of curves at the time the paste operation is performed. 
	//
	// There are four primary paste modes.
	// 1. Single Component - If there is only one component of one curve in both the active curve set and 
	// clipboard data then the keys will be pasted onto the active curve regardless of the source of data 
	// on the clipboard.
	//
	// 2. Channel Match - If one or more of the source curves are in the currently active set of curves 
	// the clipboard keys will only be pasted onto the curve and component they match exactly
	//
	// 3. Name Match - If none of the original curves are in the active selection, but there are one or 
	// more curves in the in the the active selection that have a channel whose name matches the name of 
	// a channel in the original selection then the clipboard keys will only be pasted on curves whose
	// channel names match the channel name of of the key source.
	//
	// 4. Type Match - If none of the original curves are in the active selection, for each type of curve 
	// data which is only represented once in the clipboard data, keys from that curve will be pasted onto
	// all active curves of matching type. No keys will be pasted for any curve type which has keys from 
	// multiple curves in the clipboard data.
	//
	//
	// Some test cases ( not exhaustive ):
	// 1. Select only the x position component of transform a, copy keys from the x component. Paste keys.
	// Keys should be pasted on the x position component. ( Single component )
	//
	// 2. Select the position of transform a, copy keys from only the x component, select the only the y rotation 
	// component of transform a. Paste keys. Keys should be pasted onto the y rotation component. ( Single component )
	//
	// 3. Select the position of transform a, copy keys from only the x component, select only the y position 
	// component of transform b. Paste keys. Keys should be pasted onto the y component of transform b. ( Single component )
	//
	// 4. Select both the position and rotation of transform a, copy keys from multiple components of
	// both the position and rotation. Paste keys. Keys should be pasted onto their respected components
	// of the position and rotation. ( Channel match )
	//
	// 5. Select the position of transform a, copy keys from only the x component. Paste keys. Keys 
	// should paste onto the x component only, y and z although selected should not be affected. ( Channel match )
	// 
	// 6. Select the position of transform a, copy keys from multiple components, add the position of 
	// transform b to the selection. Paste keys. Keys should be pasted onto only the position of transform a ( Channel match )
	//
	// 7. Select one or more transforms on an animation set, copy the keys from multiple components. Select
	// a different animation set using the same model in the current shot or in a different shot. Paste keys.
	// The keys should paste on to the controls with the same names as the original channels. ( Name match )
	//
	// 8. Select the position of transform a, copy keys from one or more components, select the rotation 
	// of transform a. Keys should not be pasted, original curve is not selected and types do not match. ( Type match )
	//
	// 9. Select the position and rotation of transform a, copy keys from multiple components of both position
	// and rotation. Select position and rotation of transform b only. Paste keys. Position keys from transform a 
	// should be pasted onto the position of transform b, rotation keys from transform a should be pasted onto the
	// rotation of transform b. ( Type match )
	//
	// 10. Select the position and rotation of transform a, copy keys from multiple components of both position
	// and rotation. Select multiple transforms but make sure transform a is not selected. Paste keys. The 
	// position keys from transform a should be pasted on the the position curves for all of the selected 
	// transforms and the rotation keys should be pasted on to all the selected rotations. ( Type match )
	// 
	// 11. Select transform a and b, copy keys from multiple position components of both a and b, but 
	// copy keys from multiple rotation components of only transform a. Select multiple transforms excluding 
	// both transforms a and b. Paste keys. Key the rotation keys from transform a should be pasted onto 
	// the rotation curves of all selected transforms, but no position keys should be pasted as there
	// were multiple position curves in the clipboard data. ( Type match )
 

	enum PasteMatchMode_t
	{
		MODE_SINGLE_COMPONENT,
		MODE_CHANNEL_MATCHING_CURVES,
		MODE_NAME_MATCHING_CURVES,
		MODE_TYPE_MATCH,
		MODE_COUNT,
	};

	static const char MODE_UNDO_NAMES[ MODE_COUNT ][ 64 ] =
	{
		{ "Paste keys by component"		},
		{ "Paste keys by channel"		},
		{ "Paste keys by channel name"	},
		{ "Paste keys by type"			}
	};
	

	if ( m_pState == NULL )
		return;

	CUtlVector< KeyValues * > keyValueList;
	g_pDataModel->GetClipboardData( keyValueList );

	// Count the number of curves and the number of components which have keys in the clipboard data. Additionally 
	// count the number of curves of each data type and the number of curves which are in both the clipboard data 
	// and the active set. This information will be used in determining the mode in which keys are to be pasted.
	int nNumSourceCurves = 0;
	int nNumSourceComponents = 0;
	int nNumChannelMatchingCurves = 0;
	int nNumNameMatchingCurves = 0;
	DmeTime_t minTime = DMETIME_MAXTIME;
	DmeTime_t maxTime = DMETIME_MINTIME;
	CUtlDict< int, short > curveDataTypeMap;
		
	int nNumEntries = keyValueList.Count();
	for ( int iEntry = 0; iEntry < nNumEntries; ++iEntry )
	{
		KeyValues *pCurveEntry = keyValueList[ iEntry ];
		if ( V_strcmp( pCurveEntry->GetName(), "Curve" ) == 0 )
		{
			KeyValues *pComponentEntry = pCurveEntry->GetFirstTrueSubKey();
			
			// Determine if the curve the keys came from referred to the 
			// same channel as any of the currently active curves.
			CDmeChannel *pChannel = GetElementKeyValue< CDmeChannel >( pCurveEntry, "channel" );

			//CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( pChannel );
			if ( m_pState->FindActiveCurve( pChannel ) != NULL )
			{
				++nNumChannelMatchingCurves;
			}
			else if ( nNumChannelMatchingCurves == 0 )
			{
				if ( m_pState->FindActiveCurveByChannelName( pChannel->GetName() ) )
				{
					++nNumNameMatchingCurves;
				}
			}
			
			// Update the curve data type map. This is a map of the description of what type of 
			// data the curve contains to a count of how many instances of that type have been 
			// seen. The idea is that if there is only one instance of a particular type of data 
			// that data may be pasted to other curves with the same type of data.
			const char *pDataName = GetDataNameForChannel( pChannel );
			if ( pDataName )
			{
				short index = curveDataTypeMap.Find( pDataName );
				if ( index != curveDataTypeMap.InvalidIndex() )
				{
					curveDataTypeMap[ index ] += 1;
				}
				else
				{
					curveDataTypeMap.Insert( pDataName, 1 );
				}
			}
			
			// Count the number of components which have key data
			while ( pComponentEntry )
			{
				++nNumSourceComponents;
				
				KeyValues *pKeyEntry = pComponentEntry->GetFirstTrueSubKey();
				while ( pKeyEntry )
				{	
					DmeTime_t keyTime( pKeyEntry->GetInt( "time", DMETIME_MAXTIME.GetTenthsOfMS() ) );
					minTime = MIN( minTime, keyTime );
					maxTime = MAX( maxTime, keyTime );
					pKeyEntry = pKeyEntry->GetNextTrueSubKey();
				}

				pComponentEntry = pComponentEntry->GetNextTrueSubKey();
			}
			++nNumSourceCurves;
		}	
	}


	// Count the number of active (selected) components.
	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nNumActiveCurves = curveList.Count();	
	int nNumActiveComponents = 0;
	int nSingleComponentSelection = -1;
	CDmeGraphEditorCurve *pSingleComponentSelectionCurve = NULL;
	for ( int iCurve = 0; iCurve < nNumActiveCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;
		
		int nNumComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			if ( pCurve->IsComponentVisible( iComp ) )
			{
				nSingleComponentSelection = iComp;
				pSingleComponentSelectionCurve = pCurve;
				++nNumActiveComponents;
			}
		}
	}

	// Compute the offset to be applied so that the first 
	// selected key is placed at the specified paste time.
	DmeTime_t timeOffset = pasteTime - minTime;
	Assert( ( minTime + timeOffset ) == pasteTime );

	// Compute the time range spanned by the keys on the clipboard, this is the
	// amount of time existing keys will be shifted if insert mode is enabled.
	DmeTime_t timeSpan = maxTime - minTime;

	// Determine what the paste mode will be based on the number of curves 
	// and components in in clipboard data and the active selection set.
	PasteMatchMode_t pasteMatchMode = MODE_TYPE_MATCH;
	if ( ( nNumSourceComponents == 1 ) && ( nNumActiveComponents == 1 ) )
	{
		pasteMatchMode = MODE_SINGLE_COMPONENT;
	}
	else if ( nNumChannelMatchingCurves > 0 )
	{
		pasteMatchMode = MODE_CHANNEL_MATCHING_CURVES;
	}
	else if ( nNumNameMatchingCurves > 0 )
	{
		pasteMatchMode = MODE_NAME_MATCHING_CURVES;
	}

	CUndoScopeGuard undoSg( MODE_UNDO_NAMES[ pasteMatchMode ] );
	
	// Now iterate through the curves and paste the keys according the determined mode.
	for ( int iEntry = 0; iEntry < nNumEntries; ++iEntry )
	{
		KeyValues *pCurveEntry = keyValueList[ iEntry ];
		if ( V_strcmp( pCurveEntry->GetName(), "Curve" ) != 0 )
			continue;
	
		CDmeChannel *pChannel = GetElementKeyValue< CDmeChannel >( pCurveEntry, "channel" );

		if ( pasteMatchMode == MODE_SINGLE_COMPONENT )
		{
			KeyValues *pComponentEntry = pCurveEntry->GetFirstTrueSubKey();
			PasteKeysToComponent( pComponentEntry, pSingleComponentSelectionCurve, nSingleComponentSelection, timeOffset, timeSpan, pasteMode, bConnect );
			pSingleComponentSelectionCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
		}
		else if ( pasteMatchMode == MODE_CHANNEL_MATCHING_CURVES )
		{
			CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurve( pChannel );
			PasteKeysToCurve( pCurveEntry, pCurve, timeOffset, timeSpan, pasteMode, bConnect );
		}
		else if ( pasteMatchMode == MODE_NAME_MATCHING_CURVES )
		{
			CDmeGraphEditorCurve *pCurve = m_pState->FindActiveCurveByChannelName( pChannel->GetName() );
			PasteKeysToCurve( pCurveEntry, pCurve, timeOffset, timeSpan, pasteMode, bConnect );
		}
		else 
		{	
			bool bTypeSingleSource = false;
			const char *pDataName = GetDataNameForChannel( pChannel );
			short typeIndex = curveDataTypeMap.Find( pDataName );
			if ( typeIndex != curveDataTypeMap.InvalidIndex() )
			{
				bTypeSingleSource = ( curveDataTypeMap[ typeIndex ] == 1 );
			}

			if ( bTypeSingleSource )
			{				
				for ( int iCurve = 0; iCurve < nNumActiveCurves; ++iCurve )
				{
					CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
					if ( typeIndex == curveDataTypeMap.Find( GetDataNameForChannel( pCurve->GetChannel() ) ) )
					{
						PasteKeysToCurve( pCurveEntry, pCurve, timeOffset, timeSpan, pasteMode, bConnect );
					}
				}
			}
		}
		
	}
	
	FinalizeChanges();
	BuildBookmarksFromCurves();
}


//-----------------------------------------------------------------------------
// Paste the keys from the provided curve data to the corresponding components 
// of the destination curve.
//-----------------------------------------------------------------------------
void CGraphEditor::PasteKeysToCurve( KeyValues *pCurveData, CDmeGraphEditorCurve *pDstCurve, DmeTime_t timeOffset, DmeTime_t timeSpan, PasteMode_t pasteMode, bool bConnect )
{
	if ( ( pCurveData == NULL ) || ( pDstCurve == NULL ) )
		return;

	KeyValues *pComponentData = pCurveData->GetFirstTrueSubKey();

	while ( pComponentData )
	{
		int nComponentIndex = pComponentData->GetInt( "index", -1 );
		PasteKeysToComponent( pComponentData, pDstCurve, nComponentIndex, timeOffset, timeSpan, pasteMode, bConnect );
		pComponentData = pComponentData->GetNextTrueSubKey();
	}
	
	pDstCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
}


//-----------------------------------------------------------------------------
// Paste the keys from the provided component data to the corresponding 
// destination curve component. The paste mode parameter determines how existing
// keys which are within the time range of the keys to be pasted will be handled.
// Overwrite mode will delete any existing keys within the paste time range,
// Insert mode will offset the time of all keys after the paste time length of
// time covered by the keys being pasted. Merge mode will leave the existing
// keys where they are and simply add the paste keys.
//-----------------------------------------------------------------------------
void CGraphEditor::PasteKeysToComponent( KeyValues *pComponentData, CDmeGraphEditorCurve *pDstCurve, int nComponentIndex, DmeTime_t timeOffset, DmeTime_t timeSpan, PasteMode_t pasteMode, bool bConnect )
{
	VPROF_BUDGET( "CGraphEditor::PasteKeysToComponent", "SFM" );

	struct KeyData_t
	{
		CDmeCurveKey	*pKey;
		KeyValues		*pData;
	};


	if ( ( pComponentData == NULL ) || ( pDstCurve == NULL ) || ( nComponentIndex < 0 ) )
		return;

	if ( nComponentIndex >= pDstCurve->GetNumComponents() )
		return;

	KeyValues *pKeyData = pComponentData->GetFirstTrueSubKey();
	if ( pKeyData == NULL )
		return;


	// If the connect flag is specified the value of the keys will be offset
	// by a constant value which is the amount needed to make the first key 
	// lie on the curve at the specified paste time.
	float flValueOffset = 0;


	DmeTime_t firstKeyTime( pKeyData->GetInt( "time" ) );
	DmeTime_t pasteStartTime = m_clipstack.ToChildMediaTime( firstKeyTime + timeOffset, false );
	DmeTime_t pasteEndTime = m_clipstack.ToChildMediaTime( firstKeyTime + timeOffset + timeSpan, false );


	if ( bConnect )
	{	
		float flKeyValue = pKeyData->GetFloat( "value" );
		float flCurveValue = pDstCurve->GetEditValue( pasteStartTime, nComponentIndex );
		flValueOffset = flCurveValue - flKeyValue;
	}

	if ( pasteMode == PASTE_INSERT )
	{	
		// Find all of the keys after the location where the keys are to be pasted
		CUtlVector< CDmeCurveKey* > keyList;
		pDstCurve->FindKeysInTimeRange( keyList, pasteStartTime, DMETIME_MAXTIME, nComponentIndex );

		// Make sure the tangents for all of the keys have been initialized.
		for ( int iKey = 0; iKey < keyList.Count(); ++iKey )
		{
			pDstCurve->ComputeTangentsForKey( keyList[ iKey ], true );
		}

		// Move all of the keys after the paste location in time so that they will not overlap with the keys being pasted.
		pDstCurve->OffsetKeyTimes( keyList, timeSpan );
		pDstCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
	}
	else if ( pasteMode == PASTE_OVERWRITE )
	{
		// Find all of the keys after the location where the keys are to be pasted
		CUtlVector< CDmeCurveKey* > keyList;
		pDstCurve->FindKeysInTimeRange( keyList, pasteStartTime, pasteEndTime, nComponentIndex );
		
		// Remove all of the keys within the paste time range
		pDstCurve->DeleteKeys( keyList );
	}
	
	// Now iterate through all of the keys for the component, apply the time offset 
	// and value offset to the key data and create a key on the current component.
	while ( pKeyData )
	{	
		DmeTime_t globalKeyTime( pKeyData->GetInt( "time" ) );
		globalKeyTime += timeOffset;
		DmeTime_t shotKeyTime = m_clipstack.ToChildMediaTime( globalKeyTime, false );
		
		float flKeyValue = pKeyData->GetFloat( "value" );
		flKeyValue += flValueOffset;

		// Add the key on the existing curve and then set the value. The key must be
		// added first so that the delta calculation will be valid when in offset mode.
		pDstCurve->AddKeyAtTime( shotKeyTime, nComponentIndex, false );
		CDmeCurveKey *pKey = pDstCurve->SetKeyAtTime( shotKeyTime, nComponentIndex, flKeyValue );
		if ( pKey )
		{
			pKey->SetInDelta( pKeyData->GetFloat( "inDelta" ) );
			pKey->SetOutDelta( pKeyData->GetFloat( "outDelta" ) );
			pKey->SetInTime( DmeTime_t( pKeyData->GetInt( "inTime" ) ) );
			pKey->SetOutTime( DmeTime_t( pKeyData->GetInt( "outTime" ) ) );
		}
		

		pKeyData = pKeyData->GetNextTrueSubKey();
	}
}


//-----------------------------------------------------------------------------
// Compute the tangent values of any selected keys that currently have invalid 
// tangent values
//-----------------------------------------------------------------------------
void CGraphEditor::ComputeSelectedKeyTangents()
{
	if ( m_pState == NULL )
		return;

	const CDmaElementArray< CDmeCurveKey > &keyList = m_pState->GetSelectedKeys();
	int nNumKeys = keyList.Count();
	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			return;

		CDmeGraphEditorCurve *pCurve = pKey->GetCurve();
		if ( pCurve )
		{
			pCurve->ComputeTangentsForKey( pKey, true );
		}
	}
}


//-----------------------------------------------------------------------------
// Build the bookmark list from the current curve set
//-----------------------------------------------------------------------------
void CGraphEditor::BuildBookmarksFromCurves()
{
	if ( m_pState == NULL )
		return;

	// Set the building bookmarks flag so that the UpdateCurveBookmarks() 
	// is not run for each bookmark added from a curve.
	m_bBuildingBookmarks = true;

	int nCurrentBookmarkCount = m_pState->GetBookmarkSet().Count();
	CUtlVector< DmeTime_t > bookmarkTimes( 0, nCurrentBookmarkCount * 2 );

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nCurves = curveList.Count();
	
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		const CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		int nComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nComponents; ++iComp )
		{	
			if ( pCurve->IsComponentVisible( iComp ) == false )
				continue;

			int nKeys = pCurve->GetNumKeys( iComp );
			for ( int iKey = 0; iKey < nKeys; ++iKey )
			{
				DmeTime_t keyShotTime = pCurve->GetKeyShotTime( iKey, iComp );
				if ( keyShotTime == DMETIME_INVALID )
					continue;

				if ( bookmarkTimes.Find( keyShotTime ) == bookmarkTimes.InvalidIndex() )
				{
					bookmarkTimes.AddToTail( keyShotTime );
				}
			}
		}
	}

	m_pState->SetAllBookmarks( bookmarkTimes );

	m_bBuildingBookmarks = false;
}


//-----------------------------------------------------------------------------
// Add a bookmark to the current curve set if the bookmark does not already 
// exist.
//-----------------------------------------------------------------------------
void CGraphEditor::AddBookmark( CDmeBookmark *pBookmark )
{
	if ( ( pBookmark == NULL ) && ( m_pState == NULL ) )
		return;

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nCurves = curveList.Count();
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		AddKeyMode_t keyMode = m_bAddKeysStepped ? ADD_KEYS_STEPPED : ADD_KEYS_AUTO;
		pCurve->AddKeysAtTime( pBookmark->GetTime(), LOG_COMPONENTS_ALL, false, keyMode, true );
		pCurve->UpdateEditLayer( m_framerate, m_clipstack, false, m_bOffsetMode );
	}

	// Update the tangents of any selected keys that are no longer valid
	ComputeSelectedKeyTangents();

	FinalizeChanges();
}


//-----------------------------------------------------------------------------
// Remove a bookmark from the current curve set
//-----------------------------------------------------------------------------
void CGraphEditor::RemoveBookmark( CDmeBookmark *pBookmark )
{
	if ( ( pBookmark == NULL ) || ( m_pState == NULL ) )
		return;

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nCurves = curveList.Count();

	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		// Remove the bookmarks at the specified from the visible components of the curve.
		pCurve->RemoveKeysAtTime( pBookmark->GetTime() );
	}

	// Update the tangents of any selected keys that are no longer valid
	ComputeSelectedKeyTangents();
}


//-----------------------------------------------------------------------------
// Update the time of the associated bookmark proxy if it no longer matches the
// bookmark.
//-----------------------------------------------------------------------------
void CGraphEditor::UpdateBookmarkTime( const CDmeBookmark *pBookmark, DmeTime_t oldTime )
{
	if ( pBookmark != NULL )
	{
		OnBookmarkTimeChange( oldTime, pBookmark->GetTime() );
	}
}


//-----------------------------------------------------------------------------
// Get the composite set of bookmarks for all active curves
//-----------------------------------------------------------------------------
CDmaElementArray< CDmeBookmark > *CGraphEditor::GetBookmarkSet()
{
	if ( m_pState )
	{
		return &m_pState->GetBookmarkSet();
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Perform the required update when the time of a bookmark proxy changes
//-----------------------------------------------------------------------------
void CGraphEditor::OnBookmarkTimeChange( DmeTime_t oldTime, DmeTime_t newTime )
{		
	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nCurves = curveList.Count();

	
	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];

		if ( pCurve == NULL )
			continue;

		int nNumComponents = pCurve->GetNumComponents();
		
		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			if ( pCurve->RemoveKeyAtTime( oldTime, iComp ) )
			{	
				pCurve->AddKeyAtTime( newTime, iComp, true );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Get the number of selected keys
//-----------------------------------------------------------------------------
int CGraphEditor::GetNumSelectedKeys() const
{
	if ( m_pState == NULL )
		return 0;

	return m_pState->GetSelectedKeys().Count();
}


//-----------------------------------------------------------------------------
// Get the selected keys in arrays grouped by the curve to which the key 
// belongs
//-----------------------------------------------------------------------------
int CGraphEditor::GetSelectedKeysByCurve( CUtlVector< CUtlVector< CDmeCurveKey * > > &curveKeyList, bool bIncludeNeighbors ) const
{
	if ( m_pState == NULL )
		return 0;

	// Construct a map with a curve pointer as the key so that the map may be used to
	// group all keys for a particular curve that are selected and need to be modified.
	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nCurves = curveList.Count();
	CUtlMap< CDmeGraphEditorCurve*, CUtlVector< CDmeCurveKey * > * > curveEditMap( 0, nCurves, DefLessFunc( CDmeGraphEditorCurve * ) );
	curveKeyList.EnsureCapacity( nCurves );

	// Iterate through the selected keys and group them by the curve they belong to.
	const CDmaElementArray< CDmeCurveKey > &keyList = m_pState->GetSelectedKeys();		

	int nTotalKeys = 0;
	int nNumKeys = keyList.Count();
	for ( int iKey = 0; iKey < nNumKeys; ++iKey )
	{
		CDmeCurveKey *pKey = keyList[ iKey ];
		if ( pKey == NULL )
			continue;

		CDmeGraphEditorCurve *pCurve = pKey->GetCurve();
		if ( pCurve == NULL)
			continue;

		int index = curveEditMap.Find( pCurve );
		if ( index == curveEditMap.InvalidIndex() )
		{
			int arrayIndex = curveKeyList.AddToTail();
			CUtlVector< CDmeCurveKey * > *pKeyList = &curveKeyList[ arrayIndex ];
			index = curveEditMap.Insert( pCurve, pKeyList );
		}

		CUtlVector< CDmeCurveKey * > *pCurveKeyList = curveEditMap[ index ];
		pCurveKeyList->AddToTail( pKey );

		if ( bIncludeNeighbors )
		{			
			CDmeCurveKey *pPrev = NULL;
			CDmeCurveKey *pNext = NULL;
			pCurve->FindKeyNeighbors( pKey, pPrev, pNext );
			if ( pCurveKeyList->Find( pPrev ) == pCurveKeyList->InvalidIndex() )
			{
				pCurveKeyList->AddToTail( pPrev );
			}
			if ( pCurveKeyList->Find( pNext ) == pCurveKeyList->InvalidIndex() )
			{
				pCurveKeyList->AddToTail( pNext );
			}
		}
		++nTotalKeys;
	}

	return nTotalKeys;
}


//-----------------------------------------------------------------------------
// Get all of the keys on the active curves
//-----------------------------------------------------------------------------
int CGraphEditor::GetAllKeysByCurve( CUtlVector< CUtlVector< CDmeCurveKey * > > &curveKeyList ) const
{
	if ( m_pState == NULL )
		return 0;

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = m_pState->GetActiveCurveList();
	int nNumCurves = curveList.Count();
	curveKeyList.SetCount( nNumCurves );

	int nTotalKeys = 0;

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		int nNumComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			if ( pCurve->IsComponentVisible( iComp ) == false )
				continue;

			int nNumKeys = pCurve->GetNumKeys( iComp );
			curveKeyList[ iCurve ].EnsureCapacity( nNumKeys );

			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				CDmeCurveKey *pKey = pCurve->GetKey( iKey, iComp );
				if ( pKey )
				{
					curveKeyList[ iCurve ].AddToTail( pKey );
					++nTotalKeys;
				}
			}
		}
	}

	return nTotalKeys;
}


//-----------------------------------------------------------------------------
// Get all of the active curves
//-----------------------------------------------------------------------------
void CGraphEditor::GetActiveCurves( CUtlVector< CDmeGraphEditorCurve * > &curveList ) const
{	
	if ( m_pState == NULL )
		return;

	const CDmaElementArray< CDmeGraphEditorCurve > &activeCurveList = m_pState->GetActiveCurveList();
	int nNumActiveCurves = activeCurveList.Count();
	curveList.EnsureCapacity( curveList.Count() + nNumActiveCurves );
		
	for ( int iCurve = 0; iCurve < nNumActiveCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = activeCurveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		curveList.AddToTail( pCurve );
	}
}


//-----------------------------------------------------------------------------
// Get the current number of active curves
//-----------------------------------------------------------------------------
int CGraphEditor::GetNumActiveCurves() const
{
	return m_pState->GetActiveCurveList().Count();
}


//-----------------------------------------------------------------------------
// Compute the time selection for the currently selected keys
//-----------------------------------------------------------------------------
bool CGraphEditor::ComputeTimeSelction( DmeTime_t times[ 4 ] )
{
	bool bValid = false;

	times[ 0 ] = DMETIME_MAXTIME;
	times[ 1 ] = DMETIME_MAXTIME;
	times[ 2 ] = DMETIME_MINTIME;
	times[ 3 ] = DMETIME_MINTIME;

	const CDmaElementArray< CDmeGraphEditorCurve > &activeCurveList = m_pState->GetActiveCurveList();
	int nNumCurves = activeCurveList.Count();

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = activeCurveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
		if ( pChannelsClip == NULL )
			continue;

		int nNumComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			if ( pCurve->IsComponentVisible( iComp ) == false )
				continue;

			int nNumKeys = pCurve->GetNumKeys( iComp );
			for ( int iKey = 0; iKey < nNumKeys; ++iKey )
			{
				CDmeCurveKey *pKey = pCurve->GetKey( iKey, iComp );

				if ( pKey->IsSelected() )
				{
					DmeTime_t keyTime = pKey->GetTime();
					DmeTime_t prevTime = ( iKey > 0 ) ? pCurve->GetKey( iKey - 1, iComp )->GetTime() : keyTime;
					DmeTime_t nextTime = ( ( iKey + 1 ) < nNumKeys ) ? pCurve->GetKey( iKey + 1, iComp )->GetTime() : keyTime;

					// Convert the log times to shot times
					DmeTime_t shotKeyTime  = pChannelsClip->FromChildMediaTime( keyTime, false );
					DmeTime_t shotPrevTime = pChannelsClip->FromChildMediaTime( prevTime, false );
					DmeTime_t shotNextTime = pChannelsClip->FromChildMediaTime( nextTime, false );

					times[ 0 ] = MIN( shotPrevTime, times[ 0 ] );
					times[ 1 ] = MIN( shotKeyTime,  times[ 1 ] );
					times[ 2 ] = MAX( shotKeyTime,  times[ 2 ] );
					times[ 3 ] = MAX( shotNextTime, times[ 3 ] );

					bValid = true;
				}
			}
		}
	}

	// Convert the shot times to global time
	times[ 0 ] = m_clipstack.FromChildMediaTime( times[ 0 ], false );
	times[ 1 ] = m_clipstack.FromChildMediaTime( times[ 1 ], false );
	times[ 2 ] = m_clipstack.FromChildMediaTime( times[ 2 ], false );
	times[ 3 ] = m_clipstack.FromChildMediaTime( times[ 3 ], false );

	return bValid;
}


//-----------------------------------------------------------------------------
// Enable or disable offset mode
//-----------------------------------------------------------------------------
void CGraphEditor::EnableOffsetMode( bool bEnable )
{
	m_bOffsetMode = bEnable;
}


//-----------------------------------------------------------------------------
// Determine if offset mode is enabled
//-----------------------------------------------------------------------------
bool CGraphEditor::IsOffsetModeEnabled() const
{
	return m_bOffsetMode;
}


//-----------------------------------------------------------------------------
// Enable or disable adding keys in stepped mode
//-----------------------------------------------------------------------------
void CGraphEditor::SetAddKeysStepped( bool bAddKeysStepped )
{
	m_bAddKeysStepped = bAddKeysStepped;
}


//-----------------------------------------------------------------------------
// Determine if add keys in stepped mode is enabled
//-----------------------------------------------------------------------------
bool CGraphEditor::IsAddingKeysStepped() const
{	
	return m_bAddKeysStepped;
}


//-----------------------------------------------------------------------------
// Determine if the graph editor is currently performing a drag operation
//-----------------------------------------------------------------------------
bool CGraphEditor::IsDragging() const
{
	return ( m_OperationMode == OPERATION_MOVE_KEYS );
}

