//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =====
//
//
//
//=============================================================================


#ifndef DATAMODEL_EXTEND_H
#define DATAMODEL_EXTEND_H


#if defined( _WIN32 )
#pragma once
#endif


// Valve includes
#include "datamodel/dmelement.h"


// Python includes
#include <Python.h>


// Serializes the specified DmElement and all elements it references
// to a python string and returns that string
// Works like dm.SaveToFile
PyObject *SaveToString( const char *pszFormat, CDmElement *pDmRoot );


// Unserializes a python string into a DmElement and returns the
// root element
// Works like dm.RestoreFromFile
CDmElement *RestoreFromString( PyObject *pyString, const char *pszPath, DmConflictResolution_t nConflictResolution = CR_DELETE_NEW );


#endif // DATAMODEL_EXTEND_H
