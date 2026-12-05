//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef CLIPSCRUBBER_H
#define CLIPSCRUBBER_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Slider.h"
#include "tier1/timeutils.h"

class CMovieDoc;

class CClipScrubber : public vgui::Slider
{
	DECLARE_CLASS_SIMPLE( CClipScrubber, vgui::Slider );

public:
	CClipScrubber(Panel *parent, const char *panelName );

	MESSAGE_FUNC_INT( OnSliderMoved, "SliderMoved", position );

	virtual void OnTick();

	MESSAGE_FUNC( OnDataChanged, "DataChanged" );
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	void OnMousePressed(vgui::MouseCode code);
	void OnMouseReleased(vgui::MouseCode code);

	void			SetNonlinear( bool state );
	bool			IsNonlinear() const;

	virtual void Paint();

	virtual void GetTrackRect( int &x, int &y, int &w, int &h );

private:

	DmeTime_t		GetTimeForPosition( int pos );
	int				GetPositionForTime( DmeTime_t t );

	CMovieDoc		*m_pDoc;

	bool			m_bDragging;
	bool			m_bNonLinear;
	int				m_nPixelsPerClip;
};


//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
CClipScrubber *MovieMaker_GetScrubber();


#endif // CLIPSCRUBBER_H
