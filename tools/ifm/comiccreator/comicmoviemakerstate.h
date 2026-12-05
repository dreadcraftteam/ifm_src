//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICMOVIEMAKERSTATE_H
#define COMICMOVIEMAKERSTATE_H
#ifdef _WIN32
#pragma once
#endif

#include "dme_controls/RecordingState.h"

class CComicMovieMakerState
{
public:
	~CComicMovieMakerState();

	static void SaveAndSetupMovieMakerForComic();
	static void Restore();

private:
	CComicMovieMakerState();

	static CComicMovieMakerState *SharedComicMovieMakerState();
	
	RecordingState_t m_RecordStateToRestore;
	bool m_bShowTransformLabelsToRestore;
	bool m_bShowTransformLocatorsToRestore;
	bool m_bShowTransformPathToRestore;
	bool m_bShowPathBumpersToRestore;
	bool m_bShowBookmarksToRestore;
	bool m_bEnableModificationLayerToRestore;
};

#endif // COMICMOVIEMAKERSTATE_H
