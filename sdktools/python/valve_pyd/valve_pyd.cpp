//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


// Python includes
#include <Python.h>


// Valve includes
#include "python/valvePython/valvePython.h"


// Last include file
#include "memdbgon.h"


//-----------------------------------------------------------------------------
//
// This is the entry point for the binary valve module, valve_pyd
//
//-----------------------------------------------------------------------------
PyMODINIT_FUNC
initvalve_pyd()
{
	// Connect up Valve DLLs
	ValvePythonInitNoDataModel();

	// Initialize this module
	PyObject *pModule = Py_InitModule( "valve_pyd", NULL );
	if( !pModule )
	{
		Error( "valve_pyd Python Initialization Failed\n" );
		return;
	}

	// Initialize all the SWIG low level modules
	PyObject *pPackage = PyImport_AddModule( "vs" );
	if( !pPackage )
	{
		Error( "valve Python Initialization Failed\n" );
		return;
	}

	// Register all sub modules
	CValvePythonSubModule::FullRegister( pPackage );
}
