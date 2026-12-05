//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =====
//
// Purpose:
//
//=============================================================================


// Valve includes
#include "bone_setup.h"
#include "datacache/imdlcache.h"
#include "tier3/mdlutils.h"


// Local includes
#include "mdlutils_extend.h"


// Swig includes
#include "swig_runtime.h"


// Last include
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Returns the sequence index of the named sequence in the specified
// studiohdr_t.  Returns -1 if not found.
//-----------------------------------------------------------------------------
int Studio_FindSequenceIndex( studiohdr_t *pStudioHdr, const char *pszSequenceName )
{
	if ( !pStudioHdr )
		return -1;

	for ( int i = 0; i < pStudioHdr->GetNumSeq(); ++i )
	{
		if ( !( pStudioHdr->pSeqdesc( i ).flags & STUDIO_HIDDEN ) )
		{
			const char *pszTmpSequenceName = pStudioHdr->pSeqdesc(i).pszLabel();
			if ( pszSequenceName && !Q_stricmp( pszSequenceName, pszTmpSequenceName ) )
				return i;
		}
	}

	return -1;
}


//-----------------------------------------------------------------------------
// Returns the sequence index of the named sequence in the specified
// studiohdr_t.  Returns -1 if not found.
//-----------------------------------------------------------------------------
int Studio_FindSequenceIndex( MDLHandle_t hMdl, const char *pszSequenceName )
{
	return Studio_FindSequenceIndex( g_pMDLCache->GetStudioHdr( hMdl ), pszSequenceName );
}



//-----------------------------------------------------------------------------
// Returns the number of frames in the specified sequence in the specified
// studiohdr_t. 0 can be returned.
//-----------------------------------------------------------------------------
int Studio_CalcSequenceFrameCount( studiohdr_t *pStudioHdr, int nSequenceIndex )
{
	if ( !pStudioHdr || nSequenceIndex < 0 )
		return 0;

	CStudioHdr cStudioHdr( pStudioHdr, g_pMDLCache );

	float flPoseParameter[MAXSTUDIOPOSEPARAM];
	Studio_CalcDefaultPoseParameters( &cStudioHdr, flPoseParameter, MAXSTUDIOPOSEPARAM );

	int nFrameCount = Studio_MaxFrame( &cStudioHdr, nSequenceIndex, flPoseParameter );
	if ( nFrameCount < 0 )
		return 0;

	return nFrameCount;
}


//-----------------------------------------------------------------------------
// Returns the number of frames in the specified sequence in the specified
// studiohdr_t. 0 can be returned.
//-----------------------------------------------------------------------------
int Studio_CalcSequenceFrameCount( MDLHandle_t hMdl, int nSequenceIndex )
{
	return Studio_CalcSequenceFrameCount( g_pMDLCache->GetStudioHdr( hMdl ), nSequenceIndex );
}


//-----------------------------------------------------------------------------
// Returns the number of frames in the specified sequence in the specified
// studiohdr_t. 0 can be returned.
//-----------------------------------------------------------------------------
int Studio_CalcSequenceFPS( studiohdr_t *pStudioHdr, int nSequenceIndex )
{
	if ( !pStudioHdr || nSequenceIndex < 0 )
		return 0;

	CStudioHdr cStudioHdr( pStudioHdr, g_pMDLCache );

	float flPoseParameter[MAXSTUDIOPOSEPARAM];
	Studio_CalcDefaultPoseParameters( &cStudioHdr, flPoseParameter, MAXSTUDIOPOSEPARAM );

	return Studio_FPS( &cStudioHdr, nSequenceIndex, flPoseParameter );
}


//-----------------------------------------------------------------------------
// Returns the number of frames in the specified sequence in the specified
// studiohdr_t. 0 can be returned.
//-----------------------------------------------------------------------------
int Studio_CalcSequenceFPS( MDLHandle_t hMdl, int nSequenceIndex )
{
	return Studio_CalcSequenceFrameCount( g_pMDLCache->GetStudioHdr( hMdl ), nSequenceIndex );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Studio_GetSequenceBonesAtFrame( MDLHandle_t hMdl, int nSequenceIndex, int nFrame )
{
	studiohdr_t *pStudioHdr = g_pMDLCache->GetStudioHdr( hMdl );
	if ( !pStudioHdr )
	{
		PyErr_Format( PyExc_RuntimeError, "Invalid MDLHandle_t passed\n" );
		return NULL;
	}

	const int nFrameCount = Studio_CalcSequenceFrameCount( pStudioHdr, nSequenceIndex );
	if ( nFrameCount <= 0 )
	{
		PyErr_Format( PyExc_RuntimeError, "No Frames In Sequence: \"%d\" In MDL: \"%s\"\n", nSequenceIndex, pStudioHdr->pszName() );
		return NULL;
	}

	nFrame = clamp( nFrame, 0, nFrameCount - 1 );

	const float flFPS = Studio_CalcSequenceFPS( pStudioHdr, nSequenceIndex );

	const float flTime = nFrame * 1.0f / flFPS;

	const int nBoneCount = pStudioHdr->numbones;
	if ( nBoneCount <= 0 )
	{
		PyErr_Format( PyExc_RuntimeError, "No Bones In MDL: \"%s\"\n", pStudioHdr->pszName() );
		return NULL;
	}

	swig_type_info *pSwigMatrixType = SWIG_TypeQuery( "_p_matrix3x4_t" );
	if ( !pSwigMatrixType )
	{
		PyErr_Format( PyExc_RuntimeError, "Can't compute swig_type_info for matrix3x4\n" );
		return NULL;
	}

	PyObject *pyList = PyList_New( nBoneCount );
	if ( !pyList )
	{
		PyErr_Format( PyExc_RuntimeError, "Can't Create Python List\n" );
		return NULL;
	}

	CMDL cMdl;
	cMdl.SetMDL( hMdl );

	CUtlVector< matrix3x4_t > matrices;
	matrices.SetCount( nBoneCount );

	matrix3x4_t mIdentity;
	SetIdentityMatrix( mIdentity );
	for ( int i = 0; i < matrices.Count(); ++i )
	{
		matrices[i] = mIdentity;
	}

	cMdl.m_nSequence = nSequenceIndex;
	cMdl.m_flTime = flTime;
	cMdl.SetUpBones( mIdentity, nBoneCount, matrices.Base() );

	for ( int i = 0; i < nBoneCount; ++i )
	{
		matrix3x4_t *pMatrix = new matrix3x4_t();
		*pMatrix = matrices[i];
		PyList_SetItem( pyList, i, SWIG_NewPointerObj( static_cast< void * >( pMatrix ), pSwigMatrixType, SWIG_POINTER_OWN ) );
	}

	return pyList;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Studio_GetSequenceBonesAtFrame( MDLHandle_t hMdl, const char *pszSequenceName, int nFrame )
{
	studiohdr_t *pStudioHdr = g_pMDLCache->GetStudioHdr( hMdl );
	if ( !pStudioHdr )
	{
		PyErr_Format( PyExc_RuntimeError, "Invalid MDLHandle_t passed\n" );
		return NULL;
	}

	const int nSequenceIndex = Studio_FindSequenceIndex( pStudioHdr, pszSequenceName );
	if ( nSequenceIndex < 0 )
	{
		PyErr_Format( PyExc_RuntimeError, "Cannot Find Sequence: \"%s\" In MDL: \"%s\"\n", pszSequenceName, pStudioHdr->pszName() );
		return NULL;
	}

	return Studio_GetSequenceBonesAtFrame( hMdl, nSequenceIndex, nFrame );

}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Studio_GetSequenceList( MDLHandle_t hMdl )
{
	studiohdr_t *pStudioHdr = g_pMDLCache->GetStudioHdr( hMdl );

	if ( !pStudioHdr )
	{
		PyErr_Format( PyExc_RuntimeError, "Invalid MDLHandle_t passed\n" );
		return NULL;
	}

	PyObject *pyList = PyList_New( 0 );
	if ( !pyList )
	{
		PyErr_Format( PyExc_RuntimeError, "Can't Create Python List\n" );
		return NULL;
	}

	for ( int i = 0; i < pStudioHdr->GetNumSeq(); ++i )
	{
		if ( !( pStudioHdr->pSeqdesc( i ).flags & STUDIO_HIDDEN ) )
		{
			const char *pszSequenceName = pStudioHdr->pSeqdesc( i ).pszLabel();
			if ( pszSequenceName && *pszSequenceName )
			{
				PyObject *pyString = PyString_FromString( pszSequenceName );
				if ( !pyString )
					continue;

				PyList_Append( pyList, pyString );
			}
		}
	}

	return pyList;
}