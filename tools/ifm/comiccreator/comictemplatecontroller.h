//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTEMPLATECONTROLLER_H
#define COMICTEMPLATECONTROLLER_H
#ifdef _WIN32
#pragma once
#endif

#include "dmecomicballoon.h"


class CComicTemplateController
{
public:
	static CComicTemplateController *SharedTemplates();
	~CComicTemplateController();

	CUtlVector< CDmeComicBalloon *> &GetBalloonTemplates();
	const char *GetCurrentBalloonTemplateID();
	void SetCurrentBalloonTemplateID( const char *pNewTemplateID );
	const char *GetNextBalloonTemplateID ( const char *pCurrentTemplateID );
	void ReshapeBalloonAccordingToTemplateID( CDmeComicBalloon *pBalloon, const char *pTemplateID );
	CDmeComicBalloon *FindBalloonWithTemplateID( const char *pTemplateID );

	CDmeComicBalloon *CreateNewBalloonWithTemplateID( const char *pTemplateID, 
		DmFileId_t fileId, 
		float x,
		float y,
		float width, 
		float height,
		bool respectRatio = false, 
		bool originIsCentered = false );

private:
	CComicTemplateController();

	void PrepareBalloonTemplates();
	void SetValuesFromDefaultsInBalloon(CDmeComicBalloon *pBalloon );
	
	void SetStandardRoundPathInBalloon( CDmeComicBalloon *pBalloon );
	void SetStandardEdgiePathInBalloon( CDmeComicBalloon *pBalloon );
	void SetStandardCaptionPathInBalloon( CDmeComicBalloon *pBalloon );
	void SetStandardRoundedPathInBalloon( CDmeComicBalloon *pBalloon );

	CUtlVector< CDmeComicBalloon *> m_BalloonTemplates;
	CUtlString m_CurrentTemplateID;

};

#endif // COMICTEMPLATECONTROLLER_H
