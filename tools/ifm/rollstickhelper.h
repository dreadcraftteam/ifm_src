//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =====//
//
// Purpose: 
//
//===========================================================================//

#ifndef ROLLSTICKHELPER_H
#define ROLLSTICKHELPER_H
#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmehandle.h"
#include "MovieDoc.h"

class CDmeClip;
class CClipEditorBasePage;
class CClipEditorTimelinePage;


//-----------------------------------------------------------------------------
// rounding-related enums
//-----------------------------------------------------------------------------

inline int RoundFloatToInt( float f, RoundStyle_t s )
{
	return ( int )( s == ROUND_UP ? ceil( f ) : floor( s == ROUND_DOWN ? f : f + 0.5f ) );
}


class IUpdateClip
{
public:
	virtual CClipEditorBasePage *GetBasePage() = 0;

	virtual void UpdateClip( CDmeClip *clip, bool forceLayout = true ) = 0;
	virtual void ShiftAllClipsAfter( CDmeClip *clip, DmeTime_t dt ) = 0;

	// Returns the center in screen pixels
	virtual int GetVerticalCenter() = 0;

	virtual void ForceLayout() = 0;
};

class CRollStickHelper
{
public:
	CRollStickHelper( CClipEditorTimelinePage *page, IUpdateClip *update );

	void		RollEndTime   ( CDmeClip *pClip, DmeTime_t dt );
	void		RollStartTime ( CDmeClip *pClip, DmeTime_t dt );
	void		StickStartTime( CDmeClip *pClip, DmeTime_t dt );
	void		StickEndTime  ( CDmeClip *pClip, DmeTime_t dt );
	void		ScaleStartTime( CDmeClip *pClip, DmeTime_t dt );
	void		ScaleEndTime  ( CDmeClip *pClip, DmeTime_t dt );
	void		ShiftClip	  ( CDmeClip *pClip, DmeTime_t dt );

	void		ClampDeltaTimeToClips( CDmeClip *pPrev, CDmeClip *pNext, DmeTime_t &dt );

	DmeTime_t	GetLocalTimeDeltaForPixelDelta( int dx );
	int			GetScreenSpacePixelForLocalTime( DmeTime_t localTime, RoundStyle_t roundStyle = ROUND_NEAREST );
	DmeTime_t	GetLocalTimeForScreenSpacePixel( int mx );

	CClipEditorTimelinePage		*m_pPage;
	IUpdateClip					*m_pUpdate;
};

#endif // ROLLSTICKHELPER_H
