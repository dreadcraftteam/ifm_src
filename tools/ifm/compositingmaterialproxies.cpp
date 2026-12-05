//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Material proxies for compositing in the IFM
//
// $NoKeywords: $
//=====================================================================================//
#include "cbase.h"
#include "tier1/keyvalues.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"
#include "CompositingMaterialProxies.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//---------------------------------------------------------------
// Material proxy for accumulation buffer compositing
//---------------------------------------------------------------

CAccumBuffProxy::CAccumBuffProxy()
{
	m_pTexture0			= NULL;
	m_pTexture1			= NULL;
	m_pAccumBuffWeights	= NULL;
}

CAccumBuffProxy::~CAccumBuffProxy()
{
}

bool CAccumBuffProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	// Grab the Material variables for the accumulation shader
	m_pTexture0 = pMaterial->FindVar( "$TEXTURE0", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTexture1 = pMaterial->FindVar( "$TEXTURE1", &foundVar, false );
	if( !foundVar )
		return false;

	m_pAccumBuffWeights = pMaterial->FindVar( "$WEIGHTS", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CAccumBuffProxy::OnBind( void *pC_BaseEntity )
{
	AccumParams_t *pAccumParams = (AccumParams_t *) pC_BaseEntity;

	if( !m_pTexture0 || !m_pTexture1 || !m_pAccumBuffWeights )
	{
		return;
	}

	m_pTexture0->SetTextureValue( pAccumParams->m_pTexture0 ); 
	m_pTexture1->SetTextureValue( pAccumParams->m_pTexture1 ); 

	// If we're just using this material to do a clear to black...
	if ( pAccumParams->m_bClear )
	{
		m_pAccumBuffWeights->SetVecValue( 0.0f, 0.0f, 0.0f, 0.0f );
	}
	else
	{
		m_pAccumBuffWeights->SetVecValue( pAccumParams->m_fSampleWeight, 1.0f - pAccumParams->m_fSampleWeight, 0.0f, 0.0f );
	}
}

IMaterial *CAccumBuffProxy::GetMaterial()
{
	return m_pAccumBuffWeights ? m_pAccumBuffWeights->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CAccumBuffProxy, IMaterialProxy, "accumbuff4sample" IMATERIAL_PROXY_INTERFACE_VERSION );



//---------------------------------------------------------------
// DownSample
//---------------------------------------------------------------

CDownSampleProxy::CDownSampleProxy()
{
	m_pInputTexture = NULL;
}

CDownSampleProxy::~CDownSampleProxy()
{
}

bool CDownSampleProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pInputTexture = pMaterial->FindVar( "$BASETEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CDownSampleProxy::OnBind( void *pC_BaseEntity )
{
	DownSampleParams_t *pDownSampleParams = (DownSampleParams_t *) pC_BaseEntity;

	if( !m_pInputTexture )
	{
		return;
	}

	m_pInputTexture->SetTextureValue( pDownSampleParams->m_pInputTexture ); 
}

IMaterial *CDownSampleProxy::GetMaterial()
{
	return m_pInputTexture ? m_pInputTexture->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CDownSampleProxy, IMaterialProxy, "sfm_downsample_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );





//---------------------------------------------------------------------------------------
// Material proxies for shaping function which is run prior to separable Gaussian passes
//---------------------------------------------------------------------------------------

CShapeProxy::CShapeProxy()
{
	m_pInputTexture = NULL;
}

CShapeProxy::~CShapeProxy()
{
}

bool CShapeProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pInputTexture = pMaterial->FindVar( "$BASETEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CShapeProxy::OnBind( void *pC_BaseEntity )
{
	ShapeParams_t *pGaussParams = (ShapeParams_t *) pC_BaseEntity;

	if( !m_pInputTexture )
	{
		return;
	}

	m_pInputTexture->SetTextureValue( pGaussParams->m_pInputTexture ); 
}

IMaterial *CShapeProxy::GetMaterial()
{
	return m_pInputTexture ? m_pInputTexture->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CShapeProxy, IMaterialProxy, "sfm_shape_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );





//---------------------------------------------------------------
// Material proxies for separable gaussian
//---------------------------------------------------------------

CSeparableGaussianXProxy::CSeparableGaussianXProxy()
{
	m_pInputTexture = NULL;
	m_pBloomWidth = NULL;
}

CSeparableGaussianXProxy::~CSeparableGaussianXProxy()
{
}

bool CSeparableGaussianXProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pInputTexture = pMaterial->FindVar( "$BASETEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBloomWidth = pMaterial->FindVar( "$BLOOMWIDTH", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CSeparableGaussianXProxy::OnBind( void *pC_BaseEntity )
{
	GaussParams_t *pGaussParams = (GaussParams_t *) pC_BaseEntity;

	if( !m_pInputTexture || !m_pBloomWidth )
	{
		return;
	}

	m_pInputTexture->SetTextureValue( pGaussParams->m_pInputTexture ); 
	m_pBloomWidth->SetFloatValue( pGaussParams->m_flBloomWidth ); 
}

IMaterial *CSeparableGaussianXProxy::GetMaterial()
{
	return m_pInputTexture ? m_pInputTexture->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CSeparableGaussianXProxy, IMaterialProxy, "sfm_blurfilterx_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );



CSeparableGaussianYProxy::CSeparableGaussianYProxy()
{
	m_pInputTexture = NULL;
	m_pBloomWidth = NULL;
}

CSeparableGaussianYProxy::~CSeparableGaussianYProxy()
{
}

bool CSeparableGaussianYProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pInputTexture = pMaterial->FindVar( "$BASETEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBloomWidth = pMaterial->FindVar( "$BLOOMWIDTH", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CSeparableGaussianYProxy::OnBind( void *pC_BaseEntity )
{
	GaussParams_t *pGaussParams = (GaussParams_t *) pC_BaseEntity;

	if( !m_pInputTexture || !m_pBloomWidth )
	{
		return;
	}

	m_pInputTexture->SetTextureValue( pGaussParams->m_pInputTexture ); 
	m_pBloomWidth->SetFloatValue( pGaussParams->m_flBloomWidth ); 
}

IMaterial *CSeparableGaussianYProxy::GetMaterial()
{
	return m_pInputTexture ? m_pInputTexture->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CSeparableGaussianYProxy, IMaterialProxy, "sfm_blurfiltery_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );



CIntegerCombineMaterialProxy::CIntegerCombineMaterialProxy()
{
	m_pOriginalImage = NULL;
	m_pBlurredImage = NULL;
	m_pBloomAmount = NULL;
	m_pIsFloat = NULL;
}

CIntegerCombineMaterialProxy::~CIntegerCombineMaterialProxy()
{
}

bool CIntegerCombineMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pOriginalImage = pMaterial->FindVar( "$ORIGINALTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBlurredImage = pMaterial->FindVar( "$BLURREDTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBloomAmount = pMaterial->FindVar( "$BLOOMAMOUNT", &foundVar, false );
	if( !foundVar )
		return false;

	m_pIsFloat = pMaterial->FindVar( "$ISFLOAT", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CIntegerCombineMaterialProxy::OnBind( void *pC_BaseEntity )
{
	CombineParams_t *pCombineParams = (CombineParams_t *) pC_BaseEntity;

	if( !m_pOriginalImage || !m_pBlurredImage || !m_pBloomAmount || !m_pIsFloat )
	{
		return;
	}

	m_pOriginalImage->SetTextureValue( pCombineParams->m_pOriginalImage ); 
	m_pBlurredImage->SetTextureValue( pCombineParams->m_pBlurredImage ); 
	m_pBloomAmount->SetVecValue( pCombineParams->m_flBloomAmount, 0.0f, 0.0f, 0.0f );
	m_pIsFloat->SetIntValue( pCombineParams->m_bIsFloat ? 1 : 0 );
}

IMaterial *CIntegerCombineMaterialProxy::GetMaterial()
{
	return m_pOriginalImage ? m_pOriginalImage->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CIntegerCombineMaterialProxy, IMaterialProxy, "sfm_integercombine_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );


//---------------------------------------------------------------
// Material proxy for screen space ambient occlusion
//---------------------------------------------------------------

CAmbientOcclusionMaterialProxy::CAmbientOcclusionMaterialProxy()
{
	m_pFrontNDBuffer = NULL;
	m_pJitterSeed = NULL;
	m_pEyePosZnear = NULL;
	m_pEyeDirection = NULL;
	m_pFarZ = NULL;
	m_pBias = NULL;
	m_pStrength = NULL;
	m_pRadius = NULL;
	m_pViewProj = NULL;
	m_pAOMode = NULL;
}

CAmbientOcclusionMaterialProxy::~CAmbientOcclusionMaterialProxy()
{
}

bool CAmbientOcclusionMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pFrontNDBuffer = pMaterial->FindVar( "$FRONTNDTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pJitterSeed = pMaterial->FindVar( "$JITTERSEED", &foundVar, false );
	if( !foundVar )
		return false;

	m_pEyePosZnear = pMaterial->FindVar( "$EYEPOSZNEAR", &foundVar, false );
	if( !foundVar )
		return false;

	m_pEyeDirection = pMaterial->FindVar( "$EYEDIR", &foundVar, false );
	if( !foundVar )
		return false;

	m_pFarZ = pMaterial->FindVar( "$FARZ", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBias = pMaterial->FindVar( "$BIAS", &foundVar, false );
	if( !foundVar )
		return false;

	m_pStrength = pMaterial->FindVar( "$STRENGTH", &foundVar, false );
	if( !foundVar )
		return false;

	m_pRadius = pMaterial->FindVar( "$RADIUS", &foundVar, false );
	if( !foundVar )
		return false;

	m_pViewProj = pMaterial->FindVar( "$VIEWPROJ", &foundVar, false );
	if( !foundVar )
		return false;

	m_pAOMode = pMaterial->FindVar( "$AOMODE", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CAmbientOcclusionMaterialProxy::OnBind( void *pC_BaseEntity )
{
	AmbientOcclusionParams_t *pAOParams = (AmbientOcclusionParams_t *) pC_BaseEntity;

	if( !m_pFrontNDBuffer || !m_pJitterSeed || !m_pEyePosZnear || !m_pEyeDirection || !m_pFarZ || !m_pBias || !m_pStrength || !m_pRadius || !m_pViewProj || !m_pAOMode )
	{
		return;
	}

	m_pFrontNDBuffer->SetTextureValue( pAOParams->m_pFrontNDBuffer ); 
	m_pJitterSeed->SetFloatValue( pAOParams->m_fJitterSeed ); 
	m_pEyePosZnear->SetVecValue( pAOParams->m_vEyePosZnear.Base(), 4 );
	m_pEyeDirection->SetVecValue( pAOParams->m_vEyeDirection.Base(), 4 );
	m_pFarZ->SetFloatValue( pAOParams->m_flFarZ );
	m_pBias->SetFloatValue( pAOParams->m_flBias );
	m_pStrength->SetFloatValue( pAOParams->m_flStrength );
	m_pRadius->SetFloatValue( pAOParams->m_flRadius );
	m_pViewProj->SetMatrixValue( pAOParams->m_matViewProj );
	m_pAOMode->SetIntValue( pAOParams->m_AOMode );
}

IMaterial *CAmbientOcclusionMaterialProxy::GetMaterial()
{
	return m_pFrontNDBuffer ? m_pFrontNDBuffer->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CAmbientOcclusionMaterialProxy, IMaterialProxy, "sfm_ambientocclusion_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );


//---------------------------------------------------------------
// Material proxy for screen space ambient occlusion blur
//---------------------------------------------------------------

CAOBlurMaterialProxy::CAOBlurMaterialProxy()
{
	m_pFrontNDBuffer = NULL;
	m_pTempBuffer = NULL;
	m_pJitterSeed = NULL;
}

CAOBlurMaterialProxy::~CAOBlurMaterialProxy()
{
}

bool CAOBlurMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pFrontNDBuffer = pMaterial->FindVar( "$FRONTNDTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTempBuffer = pMaterial->FindVar( "$AOTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pJitterSeed = pMaterial->FindVar( "$JITTERSEED", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CAOBlurMaterialProxy::OnBind( void *pC_BaseEntity )
{
	AOBlurParams_t *pAOBlurParams = (AOBlurParams_t *) pC_BaseEntity;

	if( !m_pFrontNDBuffer || !m_pTempBuffer || ! m_pJitterSeed)
	{
		return;
	}

	m_pFrontNDBuffer->SetTextureValue( pAOBlurParams->m_pFrontNDBuffer );
	m_pTempBuffer->SetTextureValue( pAOBlurParams->m_pTempBuffer );
	m_pJitterSeed->SetFloatValue( pAOBlurParams->m_fJitterSeed ); 

}

IMaterial *CAOBlurMaterialProxy::GetMaterial()
{
	return m_pFrontNDBuffer ? m_pFrontNDBuffer->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CAOBlurMaterialProxy, IMaterialProxy, "sfm_ao_blur_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );


//---------------------------------------------------------------
// Material proxies for two-pass film grain compositing
//---------------------------------------------------------------


// First pass

CFilmGrain1MaterialProxy::CFilmGrain1MaterialProxy()
{
	m_pInput = NULL;
	m_pFilmGrainOffset = NULL;
	m_pHSLNoiseScale = NULL;
}

CFilmGrain1MaterialProxy::~CFilmGrain1MaterialProxy()
{
}

bool CFilmGrain1MaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	// Texture
	m_pInput = pMaterial->FindVar( "$INPUT", &foundVar, false );
	if( !foundVar )
		return false;

	// Shader parameters
	m_pFilmGrainOffset = pMaterial->FindVar( "$SCALEBIAS", &foundVar, false );
	if( !foundVar )
		return false;

	m_pHSLNoiseScale = pMaterial->FindVar( "$HSLNOISESCALE", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CFilmGrain1MaterialProxy::OnBind( void *pC_BaseEntity )
{
	GrainParams_t *pGrainParams = (GrainParams_t *) pC_BaseEntity;

	if( !m_pInput || !m_pFilmGrainOffset || !m_pHSLNoiseScale )
	{
		return;
	}

	m_pInput->SetTextureValue( pGrainParams->m_pInputTexture );

	// Set the shader parameters
	m_pFilmGrainOffset->SetVecValue( pGrainParams->m_flScaleU, pGrainParams->m_flScaleV, pGrainParams->m_flBiasU, pGrainParams->m_flBiasV );
	m_pHSLNoiseScale->SetVecValue( pGrainParams->m_flHueNoiseScale, pGrainParams->m_flSaturationNoiseScale, pGrainParams->m_flLightnessNoiseScale, 1.0f );
}

IMaterial *CFilmGrain1MaterialProxy::GetMaterial()
{
	return m_pInput ? m_pInput->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CFilmGrain1MaterialProxy, IMaterialProxy, "hsl_filmgrain_pass1" IMATERIAL_PROXY_INTERFACE_VERSION );


// Second pass

CFilmGrain2MaterialProxy::CFilmGrain2MaterialProxy()
{
	m_pInput = NULL;
}

CFilmGrain2MaterialProxy::~CFilmGrain2MaterialProxy()
{
}

bool CFilmGrain2MaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	m_pInput = pMaterial->FindVar( "$INPUT", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CFilmGrain2MaterialProxy::OnBind( void *pC_BaseEntity )
{
	ITexture *pInputTexture = (ITexture *) pC_BaseEntity;

	if( !m_pInput )
	{
		return;
	}

	// Set the surfaces
	m_pInput->SetTextureValue( pInputTexture );
}

IMaterial *CFilmGrain2MaterialProxy::GetMaterial()
{
	return m_pInput ? m_pInput->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CFilmGrain2MaterialProxy, IMaterialProxy, "hsl_filmgrain_pass2" IMATERIAL_PROXY_INTERFACE_VERSION );


//---------------------------------------------------------------------------------------------
// Material proxy for viewport effect
// Useful for pans, zooms, film transfer wobble etc
//---------------------------------------------------------------------------------------------

CViewportMaterialProxy::CViewportMaterialProxy()
{
	m_pTexture0			= NULL;
	m_pTexture1			= NULL;
	m_pAccumBuffWeights = NULL;
}

CViewportMaterialProxy::~CViewportMaterialProxy()
{
}

bool CViewportMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	// Grab the Material variables for the accumulation shader
	m_pTexture0 = pMaterial->FindVar( "$TEXTURE0", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTexture1 = pMaterial->FindVar( "$TEXTURE1", &foundVar, false );
	if( !foundVar )
		return false;

	m_pAccumBuffWeights = pMaterial->FindVar( "$WEIGHTS", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CViewportMaterialProxy::OnBind( void *pC_BaseEntity )
{
	ITexture *pInputTexture = (ITexture *) pC_BaseEntity;

	if( !m_pTexture0 || !m_pTexture1 )
	{
		return;
	}

	m_pTexture0->SetTextureValue( pInputTexture ); // Bind Texture 0 to both
	m_pTexture1->SetTextureValue( pInputTexture ); //
	m_pAccumBuffWeights->SetVecValue( 1.0, 0.0f, 0.0f, 0.0f );	// Just use sample from 0th map since we're doing a straight copy, not accumulation
}

IMaterial *CViewportMaterialProxy::GetMaterial()
{
	return m_pAccumBuffWeights ? m_pAccumBuffWeights->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CViewportMaterialProxy, IMaterialProxy, "sfm_viewport" IMATERIAL_PROXY_INTERFACE_VERSION );



//---------------------------------------------------------------------------------------------
// Material proxy for Blts
//---------------------------------------------------------------------------------------------

CBltMaterialProxy::CBltMaterialProxy()
{
	m_pTexture0			= NULL;
	m_pTexture1			= NULL;
	m_pAccumBuffWeights = NULL;
}

CBltMaterialProxy::~CBltMaterialProxy()
{
}

bool CBltMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	// Grab the Material variables for the accumulation shader
	m_pTexture0 = pMaterial->FindVar( "$TEXTURE0", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTexture1 = pMaterial->FindVar( "$TEXTURE1", &foundVar, false );
	if( !foundVar )
		return false;

	m_pAccumBuffWeights = pMaterial->FindVar( "$WEIGHTS", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CBltMaterialProxy::OnBind( void *pC_BaseEntity )
{
	ITexture *pInputTexture = (ITexture *) pC_BaseEntity;

	if( !m_pTexture0 || !m_pTexture1 )
	{
		return;
	}

	m_pTexture0->SetTextureValue( pInputTexture ); // Bind Texture 0 to both
	m_pTexture1->SetTextureValue( pInputTexture ); //
	m_pAccumBuffWeights->SetVecValue( 1.0, 0.0f, 0.0f, 0.0f );	// Just use sample from 0th map since we're doing a straight copy, not accumulation
}

IMaterial *CBltMaterialProxy::GetMaterial()
{
	return m_pAccumBuffWeights ? m_pAccumBuffWeights->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CBltMaterialProxy, IMaterialProxy, "sfm_blt" IMATERIAL_PROXY_INTERFACE_VERSION );


//---------------------------------------------------------------------------------------------
// Material proxy for Engine Post
//---------------------------------------------------------------------------------------------

CEnginePostMaterialProxy::CEnginePostMaterialProxy()
{
	m_pInputTexture = NULL;
	m_pBlurredTexture = NULL;
	m_pBloomEnable = NULL;
	m_pBloomAmount = NULL;
	m_pVignetteEnable = NULL;
	m_pNoiseEnable = NULL;
	m_pNoiseScale = NULL;
	m_pLocalContrastEnable = NULL;
	m_pLocalContrastScale = NULL;
	m_pLocalContrastMidToneMask = NULL;
	m_pLocalContrastVignetteStart = NULL;
	m_pLocalContrastVignetteEnd = NULL;
	m_pLocalContrastEdgeScale = NULL;
	m_pBlurredVignetteEnable = NULL;
	m_pBlurredVignetteScale = NULL;
	m_pToolsColorCorrectionEnable = NULL;
	m_pToolMode = NULL;
	m_pUVOffsetScale = NULL;
	m_pWeightDefault = NULL;
	m_pWeight0 = NULL;
	m_pWeight1 = NULL;
	m_pWeight2 = NULL;
	m_pWeight3 = NULL;
	m_pNumLookups = NULL;
	m_pTime = NULL;
	m_pTVGamma = NULL;
	m_pDesaturateEnable = NULL;
	m_pDesaturation = NULL;
}

CEnginePostMaterialProxy::~CEnginePostMaterialProxy()
{
}

bool CEnginePostMaterialProxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	bool foundVar;

	// Grab the Material variables for the engine post
	m_pInputTexture = pMaterial->FindVar( "$FBTEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBlurredTexture = pMaterial->FindVar( "$BASETEXTURE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBloomEnable = pMaterial->FindVar( "$BLOOMENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBloomAmount = pMaterial->FindVar( "$BLOOMAMOUNT", &foundVar, false );
	if( !foundVar )
		return false;

	m_pVignetteEnable = pMaterial->FindVar( "$VIGNETTEENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pNoiseEnable = pMaterial->FindVar( "$NOISEENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pNoiseScale = pMaterial->FindVar( "$NOISESCALE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastEnable = pMaterial->FindVar( "$LOCALCONTRASTENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastScale = pMaterial->FindVar( "$LOCALCONTRASTSCALE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastMidToneMask = pMaterial->FindVar( "$LOCALCONTRASTMIDTONEMASK", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastVignetteStart = pMaterial->FindVar( "$LOCALCONTRASTVIGNETTESTART", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastVignetteEnd = pMaterial->FindVar( "$LOCALCONTRASTVIGNETTEEND", &foundVar, false );
	if( !foundVar )
		return false;

	m_pLocalContrastEdgeScale = pMaterial->FindVar( "$LOCALCONTRASTEDGESCALE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBlurredVignetteEnable = pMaterial->FindVar( "$BLURREDVIGNETTEENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pBlurredVignetteScale = pMaterial->FindVar( "$BLURREDVIGNETTESCALE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pToolMode = pMaterial->FindVar( "$TOOLMODE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pToolsColorCorrectionEnable = pMaterial->FindVar( "$TOOLCOLORCORRECTION", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTVGamma = pMaterial->FindVar( "$TV_GAMMA", &foundVar, false );
	if( !foundVar )
		return false;

	m_pDesaturateEnable = pMaterial->FindVar( "$DESATURATEENABLE", &foundVar, false );
	if( !foundVar )
		return false;

	m_pDesaturation = pMaterial->FindVar( "$DESATURATION", &foundVar, false );
	if( !foundVar )
		return false;

	m_pUVOffsetScale = pMaterial->FindVar( "$AAINTERNAL2", &foundVar, false );
	if( !foundVar )
		return false;

	m_pWeightDefault = pMaterial->FindVar( "$WEIGHT_DEFAULT", &foundVar, false );
	if( !foundVar )
		return false;

	m_pWeight0 = pMaterial->FindVar( "$WEIGHT0", &foundVar, false );
	if( !foundVar )
		return false;

	m_pWeight1 = pMaterial->FindVar( "$WEIGHT1", &foundVar, false );
	if( !foundVar )
		return false;

	m_pWeight2 = pMaterial->FindVar( "$WEIGHT2", &foundVar, false );
	if( !foundVar )
		return false;

	m_pWeight3 = pMaterial->FindVar( "$WEIGHT3", &foundVar, false );
	if( !foundVar )
		return false;

	m_pNumLookups = pMaterial->FindVar( "$NUM_LOOKUPS", &foundVar, false );
	if( !foundVar )
		return false;

	m_pTime = pMaterial->FindVar( "$TOOLTIME", &foundVar, false );
	if( !foundVar )
		return false;

	return true;
}

void CEnginePostMaterialProxy::OnBind( void *pC_BaseEntity )
{
	EnginePostParams_t *pParams = (EnginePostParams_t *) pC_BaseEntity;

	if ( !m_pInputTexture || !m_pBlurredTexture || !m_pBloomEnable || !m_pBloomAmount || !m_pVignetteEnable ||
		 !m_pNoiseEnable || !m_pNoiseScale || !m_pLocalContrastEnable || !m_pLocalContrastScale || !m_pLocalContrastMidToneMask ||
		 !m_pLocalContrastVignetteStart || !m_pLocalContrastVignetteEnd || !m_pLocalContrastEdgeScale || 
		 !m_pBlurredVignetteEnable || !m_pBlurredVignetteScale || !m_pToolsColorCorrectionEnable || ! m_pUVOffsetScale || !m_pToolMode ||
		 !m_pWeightDefault || !m_pWeight0 || !m_pWeight1 || !m_pWeight2 || !m_pWeight3 || !m_pNumLookups || !m_pTime || !m_pTVGamma || !m_pDesaturateEnable || !m_pDesaturation )
	{
		return;
	}

	m_pInputTexture->SetTextureValue( pParams->m_pInputTexture );
	m_pBlurredTexture->SetTextureValue( pParams->m_pBlurredTexture );

	float fVal = pParams->m_bBloomEnable ? 1.0f : 0.0f;
	m_pBloomEnable->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flBloomAmount;
	m_pBloomAmount->SetVecValue( &fVal, 1 );

	fVal = pParams->m_bVignetteEnable ? 1.0f : 0.0f;
	m_pVignetteEnable->SetVecValue( &fVal, 1 );

	fVal = pParams->m_bNoiseEnable ? 1.0f : 0.0f;
	m_pNoiseEnable->SetVecValue( &fVal, 1 );

	m_pNoiseScale->SetFloatValue( pParams->m_flNoiseScale );

	fVal = pParams->m_bLocalContrastEnable ? 1.0f : 0.0f;
	m_pLocalContrastEnable->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flLocalContrastScale;
	m_pLocalContrastScale->SetVecValue( &fVal, 1  );

	fVal = pParams->m_flLocalContrastMidToneMask;
	m_pLocalContrastMidToneMask->SetVecValue( &fVal, 1  );

	fVal = pParams->m_flLocalContrastVignetteStart;
	m_pLocalContrastVignetteStart->SetVecValue( &fVal, 1   );

	fVal = pParams->m_flLocalContrastVignetteEnd;
	m_pLocalContrastVignetteEnd->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flLocalContrastEdgeScale;
	m_pLocalContrastEdgeScale->SetVecValue( &fVal, 1 );

	fVal = pParams->m_bBlurredVignetteEnable ? 1.0f : 0.0f;
	m_pBlurredVignetteEnable->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flBlurredVignetteScale;
	m_pBlurredVignetteScale->SetVecValue( &fVal, 1 );

	// Hard-code this one off so that we go down the tools-controlled color correction path
	m_pToolsColorCorrectionEnable->SetFloatValue( 1.0f );
	m_pToolMode->SetFloatValue( 1.0f );

	// Hard-code this one off so that we go down the tools-controlled color correction path
	float vScaleOffset[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
	m_pUVOffsetScale->SetVecValue( vScaleOffset, 4 );

	fVal = pParams->m_flWeightDefault;
	m_pWeightDefault->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flWeight0;
	m_pWeight0->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flWeight1;
	m_pWeight1->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flWeight2;
	m_pWeight2->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flWeight3;
	m_pWeight3->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flNumLookups;
	m_pNumLookups->SetVecValue( &fVal, 1 );

	fVal = pParams->m_flTime;
	m_pTime->SetVecValue( &fVal, 1 );

	fVal = pParams->m_bTVGamma ? 1.0f : 0.0f;
	m_pTVGamma->SetVecValue( &fVal, 1 );

	fVal = pParams->m_bDesaturateEnable ? 1.0f : 0.0f;
	m_pDesaturateEnable->SetVecValue( &fVal, 1 );

	m_pDesaturation->SetFloatValue( pParams->m_flDesaturation );
}

IMaterial *CEnginePostMaterialProxy::GetMaterial()
{
	return m_pBloomAmount ? m_pBloomAmount->GetOwningMaterial() : NULL;
}

EXPOSE_INTERFACE( CEnginePostMaterialProxy, IMaterialProxy, "Engine_Post_dx9" IMATERIAL_PROXY_INTERFACE_VERSION );







