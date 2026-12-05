//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef IPREVIEWCHANGEDLISTENER_H
#define IPREVIEWCHANGEDLISTENER_H
#ifdef _WIN32
#pragma once
#endif

// Note, if the time selection itself changes, we don't need to recompute since we cache all of the log samples, not just the visible set
enum EPreviewChangeType
{
	PCL_NONE = 0,
	// This occurs when samples are added/deleted/edited by the manipulator
	PCL_RESAMPLE_LOGS	  = (1<<0),
	// This occurs when a new transform is selected, all pivots are reset to a relative offset of zero
	PCL_RESET_PIVOTS	  = (1<<1),
	// This occurs when time advances, the manipulator is placed at the correct world space position based
	//  on sampling the logs and adding in the local pivot offset
	PCL_UPDATE_PIVOTS	  = (1<<2),

	// This flag can be used to modify the PCL_RESAMPLE_LOGS, telling it only to re-sample the current time selection
	PCL_FLAG_TIME_SELECTION = (1<<16),
};
DEFINE_ENUM_BITWISE_OPERATORS( EPreviewChangeType );

// Derive from this to add yourself to the list of items receiving a callback when the active transform selection gets changed
class IPreviewChangedListener
{
public:
	virtual void OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason ) = 0;
};

#endif // IPREVIEWCHANGEDLISTENER_H
