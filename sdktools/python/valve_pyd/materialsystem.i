//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
//=============================================================================


#ifndef MATERIALSYSTEM_I
#define MATERIALSYSTEM_I


%include "../swig_common/swig_common.i"
%valve_module( materialsystem, "materialsystem" )

%import( package="vs", module="appframework" ) "appframework.i"
%import( package="vs", module="tier1" ) "tier1.i"

%{
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/ishader.h"
#include "materialsystem/itexture.h"
%}

//-----------------------------------------------------------------------------
// imaterialsystem
//-----------------------------------------------------------------------------

%rename(_from_) from;
%warnfilter(504) UberlightState_t;

%ignore CBaseAutoPtr< IMatRenderContext >::operator IMatRenderContext *;
%ignore CBaseAutoPtr< IMatRenderContext >::operator const IMatRenderContext *;
%ignore CBaseAutoPtr< IMatRenderContext >::operator void *;
%ignore CBaseAutoPtr< IMatRenderContext >::operator const void *;
%ignore CBaseAutoPtr< IMatRenderContext >::operator &() const;
%template( CBaseAutoPtr_IMatRenderContext ) CBaseAutoPtr< IMatRenderContext >;

%rename( __nonzero__ ) CRefPtr< IMatRenderContext >::operator bool;
%template( CRefPtr_IMatRenderContext ) CRefPtr< IMatRenderContext >;

%ignore CMatRenderData::operator[];
%ignore IMaterialSystem::GetShaders;

%extend IMaterialSystem
{
public:
	PyObject *GetShader( int nIndex )
	{
		const int nShaderCount = $self->ShaderCount();
		if ( nIndex < 0 || nIndex >= nShaderCount )
		{
			PyErr_Format( PyExc_IndexError, "Shader Index %d Out Of Range, Valid Range [0,%d]", nIndex, nShaderCount );
			return NULL;
		}
		
		IShader *pShader;
		if ( $self->GetShaders( nIndex, 1, &pShader ) != 1 )
		{
			PyErr_Format( PyExc_RuntimeError, "Couldn't Retrieve Shader %d", nIndex );
			return NULL;
		}
		
		return SWIG_NewPointerObj( SWIG_as_voidptr( pShader ), SWIGTYPE_p_IShader, 0 );
	}
	
	PyObject *GetShader( const char *pszShaderName )
	{
		int nShaderCount = $self->ShaderCount();
		IShader **ppShaders = reinterpret_cast< IShader ** >( alloca( nShaderCount * sizeof( IShader * ) ) );
		nShaderCount = $self->GetShaders( 0, nShaderCount, ppShaders );

		for ( int i = 0; i < nShaderCount; ++i )
		{
			IShader *pShader = ppShaders[ i ];
			if ( !pShader )
				continue;
				
			if ( !Q_stricmp( pszShaderName, pShader->GetName() ) )
				return SWIG_NewPointerObj( SWIG_as_voidptr( pShader ), SWIGTYPE_p_IShader, 0 );
		}
		
		Py_RETURN_NONE;
	}
}

%include "materialsystem/imaterialsystem.h"
	
	
//-----------------------------------------------------------------------------
// imaterialvar
//-----------------------------------------------------------------------------

%ignore IMaterialVar::operator ITexture *;

// These are all declared static in IMaterialVar are cause linker problems
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey, VMatrix const& matrix );
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey, char const* pVal );
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey, float* pVal, int numcomps );
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey, float val );
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey, int val );
%ignore IMaterialVar::Create( IMaterial* pMaterial, char const* pKey );
%ignore IMaterialVar::Destroy( IMaterialVar* pVar );
%ignore IMaterialVar::GetSymbol( char const* pName );
%ignore IMaterialVar::FindSymbol( char const* pName );
%ignore IMaterialVar::SymbolMatches( char const* pName, MaterialVarSym_t symbol );
%ignore IMaterialVar::DeleteUnreferencedTextures( bool enable );
%ignore	EnableThreadedMaterialVarAccess( bool bEnable, IMaterialVar **ppParams, int nVarCount );

%include "materialsystem/imaterialvar.h"


//-----------------------------------------------------------------------------
// ishader
//-----------------------------------------------------------------------------
%immutable ShaderParamInfo_t::m_pName;
%immutable ShaderParamInfo_t::m_pHelp;
%immutable ShaderParamInfo_t::m_pDefaultValue;

%include "materialsystem/ishader.h"


//-----------------------------------------------------------------------------
// itexture
//-----------------------------------------------------------------------------

%include "materialsystem/itexture.h"


//-----------------------------------------------------------------------------
// texture_group_names
//-----------------------------------------------------------------------------

%include "texture_group_names.h"


//-----------------------------------------------------------------------------
// imaterial
//
// Do last because of macro hackiness
//-----------------------------------------------------------------------------

%ignore IMaterial::GetShaderParams;

%extend IMaterial
{
	PyObject *GetParams()
	{
		const int nShaderParamCount = $self->ShaderParamCount();
		IMaterialVar **ppShaderParams = $self->GetShaderParams();
		
		PyObject *pPyShaderParams = PyList_New( 0 );
		if ( !pPyShaderParams )
			Py_RETURN_NONE;

		if ( nShaderParamCount <= 0 )
			return pPyShaderParams;

		for ( int i = 0; i < nShaderParamCount; ++i )
		{
			PyList_Append( pPyShaderParams, SWIG_NewPointerObj( SWIG_as_voidptr( ppShaderParams[i] ), SWIGTYPE_p_IMaterialVar, 0 ) );
		}

		return pPyShaderParams;
	}
	
	//
	// NOTE: This is a hack!
	//
	// If the shader doesn't have a graphics device, we're thwarted at every turn to actually
	// read shader parameters... curses!
	//
	// But IMaterial::GetPreviewImageProperties() has a call to precache stuff... haha!
	//
	void Precache()
	{
		int nW;
		int nH;
		ImageFormat imageFormat;
		bool bIsTranslucent;
		
		$self->GetPreviewImageProperties( &nW, &nH, &imageFormat, &bIsTranslucent );
	}
};

%include "materialsystem/imaterial.h"


#endif // MATERIALSYSTEM_I
