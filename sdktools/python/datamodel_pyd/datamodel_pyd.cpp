//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


// Python includes
#include <Python.h>


// Valve includes
#include "python/datamodel_lib.h"


// Last include file
#include "memdbgon.h"


//-----------------------------------------------------------------------------
//
// This is the entry point for the binary valve module, datamodel_pyd
//
//-----------------------------------------------------------------------------
PyMODINIT_FUNC
initdatamodel_pyd()
{
	InitPyDataModelLib( true );
}