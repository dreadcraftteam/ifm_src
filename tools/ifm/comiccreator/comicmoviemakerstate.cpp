//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicmoviemakerstate.h"
#include "comicbooklogging.h"
#include "comicsfmhelper.h"
#include "dmecomicsettings.h"
#include "datamodel/dmelement.h"
#include "MovieMaker.h"
#include "MovieDoc.h"
#include "dme_controls/RecordingState.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------


CComicMovieMakerState::CComicMovieMakerState( )
{

}

CComicMovieMakerState::~CComicMovieMakerState()
{
}

CComicMovieMakerState *CComicMovieMakerState::SharedComicMovieMakerState()
{
	static CComicMovieMakerState *s_SharedComicMovieMakerState;
	if(!s_SharedComicMovieMakerState) 
	{
		s_SharedComicMovieMakerState = new CComicMovieMakerState();
	}
	return s_SharedComicMovieMakerState;
}


//-----------------------------------------------------------------------------

void CComicMovieMakerState::SaveAndSetupMovieMakerForComic()
{
	DebugLog( "" );
	CComicMovieMakerState *state = SharedComicMovieMakerState();

	CIFMTool *pTool = CComicSFMHelper::GetMainToolFromMovieMaker();
	if( pTool )
	{
		state->m_RecordStateToRestore = pTool->GetRecordModeFromAnimationSetEditor();
		pTool->GetDrawingOfPathSettingsInViewport(
			&state->m_bShowTransformLabelsToRestore, 
			&state->m_bShowTransformLocatorsToRestore, 
			&state->m_bShowTransformPathToRestore, 
			&state->m_bShowPathBumpersToRestore,
			&state->m_bShowBookmarksToRestore);
		state->m_bEnableModificationLayerToRestore = pTool->GetEnableModificationLayer();

		CComicSFMHelper::SelectAllTimeInMovieMaker();

		pTool->SetEnableModificationLayer( false );
		pTool->SetDrawingOfPathSettingsInViewport( false, false, false, false, false );
		pTool->SetRecordModeInAnimationSetEditor( AS_RECORD );
	}
}

void CComicMovieMakerState::Restore()
{
	DebugLog( "" );
	CComicMovieMakerState *state = SharedComicMovieMakerState();

	CIFMTool *pTool = CComicSFMHelper::GetMainToolFromMovieMaker();
	if( pTool )
	{
		pTool->SetRecordModeInAnimationSetEditor(state->m_RecordStateToRestore );
		pTool->SetDrawingOfPathSettingsInViewport(
			state->m_bShowTransformLabelsToRestore, 
			state->m_bShowTransformLocatorsToRestore, 
			state->m_bShowTransformPathToRestore, 
			state->m_bShowPathBumpersToRestore,
			state->m_bShowBookmarksToRestore);
		pTool->SetEnableModificationLayer( state->m_bEnableModificationLayerToRestore );
	}
}