//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ANIMSETCONTROLGROUPPANEL_H
#define ANIMSETCONTROLGROUPPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "dme_controls/BaseAnimSetControlGroupPanel.h"

class CMovieDoc;

class CAnimSetControlGroupPanel : public CBaseAnimSetControlGroupPanel
{
public:
	CAnimSetControlGroupPanel( vgui::Panel *parent, char const *className, CBaseAnimationSetEditor *editor );

	DECLARE_CLASS_SIMPLE( CAnimSetControlGroupPanel, CBaseAnimSetControlGroupPanel );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_PARAMS( OnDataChanged, "DataChanged", params );

private:

	CMovieDoc								*m_pDoc;

};

#endif // ANIMSETCONTROLGROUPPANEL_H
