//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =====
//
// Purpose:
//
//=============================================================================


#ifndef MDLUTILS_EXTEND_H
#define MDLUTILS_EXTEND_H


// Python includes
#include <Python.h>


// Valve includes
#include "datacache/imdlcache.h"


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int Studio_FindSequenceIndex( studiohdr_t *pStudioHdr, const char *pszSequenceName );
int Studio_FindSequenceIndex( MDLHandle_t hMdl, const char *pszSequenceName );
int Studio_CalcSequenceFrameCount( studiohdr_t *pStudioHdr, int nSequenceIndex );
int Studio_CalcSequenceFrameCount( MDLHandle_t hMdl, int nSequenceIndex );
int Studio_CalcSequenceFPS( studiohdr_t *pStudioHdr, int nSequenceIndex );
int Studio_CalcSequenceFPS( MDLHandle_t hMdl, int nSequenceIndex );
PyObject *Studio_GetSequenceBonesAtFrame( MDLHandle_t hMdl, const char *pszSequenceName, int nFrame );
PyObject *Studio_GetSequenceBonesAtFrame( MDLHandle_t hMdl, int nSequenceIndex, int nFrame );
PyObject *Studio_GetSequenceList( MDLHandle_t hMdl );


#endif // MDLUTILS_EXTEND_H