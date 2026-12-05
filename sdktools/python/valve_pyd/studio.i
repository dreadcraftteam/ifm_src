//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================


#ifndef STUDIO_I
#define STUDIO_I

%include "../swig_common/swig_common.i"

%valve_module( studio, "studio and mdlcache" )

%import "appframework.i"
%import "tier1.i"

%{
#include "studio.h"
#include "datacache/imdlcache.h"
#include "tier3/tier3.h"
%}

%ignore DECLARE_BYTESWAP_DATADESC;

%ignore MODEL_STREAM_FILE_ID;
%ignore MODEL_VERTEX_FILE_ID;
%ignore MODEL_VERTEX_FILE_THIN_ID;
%ignore MODEL_VERTEX_FILE_NULL_ID;

%ignore mstudiomodel_t::CacheVertexData(void *);
%ignore CStudioHdr::CActivityToSequenceMapping::SelectWeightedSequence(CStudioHdr *,int,int);
%ignore CStudioHdr::SelectWeightedSequenceFromModifiers( int, CUtlSymbol *, int );
%ignore virtualmodel_t::AppendTransitions(int,studiohdr_t const *);
%ignore studiohdr_t::GetSequenceActivity(int);
%ignore studiohdr_t::SetSequenceActivity(int,int);
%ignore studiohdr_t::GetEventListVersion();
%ignore studiohdr_t::SetEventListVersion( int );
%ignore studiohdr_t::iRelativeAnim(int,int) const;
%ignore studiohdr_t::iRelativeSeq(int,int) const;
%ignore studiohdr_t::pAnimDesc(int) const;
%ignore CStudioHdr::GetSequenceActivity(int);
%ignore CStudioHdr::SetSequenceActivity(int,int);
%ignore CStudioHdr::IsSequenceLooping(int);
%ignore CStudioHdr::GetSequenceCycleRate(int);
%ignore CStudioHdr::RunFlexRulesOld(float const *, float * );
%ignore CStudioHdr::iRelativeAnim(int,int) const;
%ignore CStudioHdr::pAnimDesc(int) const;

%define RESTRICT
%enddef

%{

// Not defined in studio.cpp, not sure where (or if) it's defined anywhere...
// %ignore up there doesn't seem to work
int CStudioHdr::CActivityToSequenceMapping::SelectWeightedSequence(class CStudioHdr *,int,int)
{
	Assert( 0 );
	return 0;
}

// Hook need to load vertex data
struct vertexFileHeader_t const *mstudiomodel_t::CacheVertexData( void *pModelData )
{
	return g_pMDLCache->GetVertexData( *reinterpret_cast< MDLHandle_t * >( pModelData ) );
}


%}

%typemap(in) LocalFlexController_t {
   $1 = (LocalFlexController_t)PyInt_AsLong( $input );
}

%include "studio.h"
%include "datacache/imdlcache.h"

%immutable;
extern IMDLCache *g_pMDLCache;
%mutable;

%extend mstudiobone_t
{
	int GetBoneController( int i ) { return i < 0 || i >= ARRAYSIZE( $self->bonecontroller ) ? -1 : $self->bonecontroller[ i ]; }
}

%extend mstudioseqdesc_t
{
	int GetGroupSize( int i ) { return i < 0 || i >= ARRAYSIZE( $self->groupsize ) ? -1 : $self->groupsize[ i ]; }
	int GetParamIndex( int i ) { return i < 0 || i >= ARRAYSIZE( $self->paramindex ) ? -1 : $self->paramindex[ i ]; }
	float GetParamStart( int i ) { return i < 0 || i >= ARRAYSIZE( $self->paramstart ) ? -1 : $self->paramstart[ i ]; }
	float GetParamEnd( int i ) { return i < 0 || i >= ARRAYSIZE( $self->paramend ) ? -1 : $self->paramend[ i ]; }
}

%extend studiohwdata_t
{
	studioloddata_t *GetLod( int nLodIndex )
	{
		if ( nLodIndex < 0 || nLodIndex >= $self->m_NumLODs )
			return NULL;

		return $self->m_pLODs + nLodIndex;
	}
}

%extend studioloddata_t
{
	studiomeshdata_t *GetMeshData( int i )
	{
		return $self->m_pMeshData + i;
	}

	IMaterial *GetMaterial( int i )
	{
		return $self->ppMaterials[ i ];
	}
}

%extend studiomeshdata_t
{
	studiomeshgroup_t *GetMeshGroup( int i )
	{
		if ( i < 0 || i > $self->m_NumGroup )
			return NULL;
			
		return $self->m_pMeshGroup + i;
	}
}

%pythoncode %{
	g_pMDLCache = cvar.g_pMDLCache
%}

// Perhaps should be in a separate module but to decode studiohdr need this
%include "BSPFlags.h"

#endif // STUDIO_I
