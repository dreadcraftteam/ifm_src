//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a game temp ent
//
//=============================================================================

#ifndef DMEGAMETEMPENT_H
#define DMEGAMETEMPENT_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmedag.h"


//-----------------------------------------------------------------------------
// A class representing a game temp ent
//-----------------------------------------------------------------------------
class CDmeGameTempEnt : public CDmeDag
{
	DEFINE_ELEMENT( CDmeGameTempEnt, CDmeDag );

public:
	// Called whem attributes change
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );

	// Recursively render the Dag hierarchy
	void MarkInSceneGraph( bool bInSceneGraph );

	// Convert to, from key values
	void LoadFromKeyValues( KeyValues *pKeyValues );
	bool StoreToKeyValues( KeyValues *pKeyValues );

	// Triggers the temp ent
	void TriggerTempEnt();

protected:
	CDmaVar< bool > m_bActive;
	bool m_bInSceneGraph;
};


#endif // DMEGAMETEMPENT_H
