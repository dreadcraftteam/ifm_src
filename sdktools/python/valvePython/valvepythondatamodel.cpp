//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose: Valve Python Library
//
//=============================================================================



// Valve includes
#include "appframework/tier3app.h"
#include "ValvePython/ValvePython.h"
#include "datamodel/idatamodel.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Should be called from the init method of all Valve python modules to
// connect the DLL pointers up
//-----------------------------------------------------------------------------
bool ValvePythonInit( CreateInterfaceFn pInFactory /* = NULL */ )
{
	CreateInterfaceFn pFactory = pInFactory ? pInFactory : ValvePythonAppFactory();

	if ( pFactory )
	{
		MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f, false, false, false, false );

		ConnectTier1Libraries( &pFactory, 1 );
		ConnectTier2Libraries( &pFactory, 1 );
		ConnectTier3Libraries( &pFactory, 1 );

		if ( !ConnectDataModel( pFactory ) )
		{
			Warning( "ValvePython: ConnectDataModel Failed\n" );
			return false;
		}

		if ( InitDataModel( ) != INIT_OK )
		{
			Warning( "ValvePython: InitDataModel Failed\n" );
			return false;
		}

		if ( !g_pFullFileSystem || !g_pDataModel )
		{
			Warning( "ValvePython: Missing Required Valve DLL Interface!\n" );
			return false;
		}
	}
	else
	{
		Warning( "ValvePython: No AppFactory For Initialization\n" );
		return false;
	}

	return true;
}
