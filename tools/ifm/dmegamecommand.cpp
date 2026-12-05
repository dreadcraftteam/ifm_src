//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Dme version of a triggered engine command
//
//=============================================================================

#include "cbase.h"
#include "dmegamecommand.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "datamodel/dmattributevar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Expose this class to the scene database 
//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeGameCommand, CDmeGameCommand );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeGameCommand::OnConstruction()
{
	m_bActive.InitAndSet( this, "active", false, FATTRIB_HAS_CALLBACK );
	m_Command.Init( this, "command" );
}

void CDmeGameCommand::OnDestruction()
{
}


//-----------------------------------------------------------------------------
// Called whem attributes change
//-----------------------------------------------------------------------------
void CDmeGameCommand::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	if ( pAttribute == m_bActive.GetAttribute() )
	{
		if ( m_bActive.Get() )
		{
			enginetools->Command( m_Command.Get() );
			enginetools->Execute();
		}
	}
}
