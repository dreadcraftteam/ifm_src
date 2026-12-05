//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMSETPRESETFADERPANEL_H
#define ANIMSETPRESETFADERPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/UtlString.h"
#include "dme_controls/BaseAnimSetPresetFaderPanel.h"

class CMovieDoc;
class CAnimationSetControl;

class CAnimSetPresetFaderPanel : public CBaseAnimSetPresetFaderPanel
{
public:
	DECLARE_CLASS_SIMPLE( CAnimSetPresetFaderPanel, CBaseAnimSetPresetFaderPanel );
public:
	CAnimSetPresetFaderPanel( vgui::Panel *parent, char const *className, CBaseAnimationSetEditor *editor );

	CAnimationSetControl *GetController();

	virtual void DispatchCurve( int nCurveType );
private:

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	CMovieDoc								*m_pDoc;
};

#endif // ANIMSETPRESETFADERPANEL_H
