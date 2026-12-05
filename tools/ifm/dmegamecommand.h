//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a triggered engine command
//
//=============================================================================

#ifndef DMEGAMECOMMAND_H
#define DMEGAMECOMMAND_H
#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"


//-----------------------------------------------------------------------------
// A class representing a triggered engine command
//-----------------------------------------------------------------------------
class CDmeGameCommand : public CDmElement
{
	DEFINE_ELEMENT( CDmeGameCommand, CDmElement );

public:
	// Called whem attributes change
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );

	CDmaString	m_Command;

protected:
	CDmaVar< bool > m_bActive;
};


#endif // DMEGAMECOMMAND_H
