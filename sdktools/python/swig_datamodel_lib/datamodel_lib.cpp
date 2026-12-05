//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


// Python includes
#include <Python.h>


// Valve includes
#include "python/valvePython/valvePython.h"
#include "python/datamodel_lib.h"


// Last include file
#include "memdbgon.h"


// TODO: Figure out a way to be able to remove these from here
// There are here to make sure the PYTHON_SUBMODULE() static's
// are included

REFERENCE_PYTHON_SUBMODULE( datamodel, full );
REFERENCE_PYTHON_SUBMODULE( movieobjects, full );
REFERENCE_PYTHON_SUBMODULE( mdlobjects, full );
REFERENCE_PYTHON_SUBMODULE( materialobjects, full );
REFERENCE_PYTHON_SUBMODULE( dmxedit, full );
REFERENCE_PYTHON_SUBMODULE( dmeutils, full );
REFERENCE_PYTHON_SUBMODULE( matsyswin, full );


//-----------------------------------------------------------------------------
//
// This is the entry point for the binary valve module, valve_pyd
//
//-----------------------------------------------------------------------------
void InitPyDataModelLib( bool bValvePythonInit )
{
	if ( bValvePythonInit )
	{
		// Connect up Valve DLLs
		ValvePythonInit();
	}

	// Initialize this module
	PyObject *pModule = Py_InitModule( "datamodel_pyd", NULL );
	if( !pModule )
	{
		Error( "datamodel_pyd Python Initialization Failed\n" );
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


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool EmbedPyDataModel()
{
	PyObject *pPyMainModule = PyImport_AddModule( "__main__" );	// Borrowed Reference
	if ( !pPyMainModule )
		return false;

	PyObject *pPyMainDict = PyModule_GetDict( pPyMainModule );	// Borrowed Reference
	if ( !pPyMainDict )
		return false;

	// Tell the "vs" package to not initialize the datamodel_pyd stuff
	// Tell the Valve module not to import datamodel_pyd
	PyDict_SetItemString( pPyMainDict, "gLoadDataModel", Py_False );

	// Import the "vs" module normally but because of above global, datamodel_pyd isn't loaded
	PyObject *pPyVsPackage = PyImport_ImportModule( "vs" );	// New reference
	if ( !pPyVsPackage )
		return false;

	PyModule_AddObject( pPyMainModule, "vs", pPyVsPackage );	// Steals reference

	// Now initialize the datamodel_pyd stuff internally
	InitPyDataModelLib( false );

	return true;
}
