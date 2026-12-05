//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CCOMPOSITING_MATERIAL_PROXIES_H
#define CCOMPOSITING_MATERIAL_PROXIES_H

#ifdef _WIN32
#pragma once
#endif

//---------------------------------------------------------------------------------------------
// Accumulation material proxy for ping-pong accumulation buffer
//---------------------------------------------------------------------------------------------

struct AccumParams_t
{
	ITexture	*m_pTexture0;
	ITexture	*m_pTexture1;
	float		 m_fSampleWeight;
	bool		 m_bClear;
};

class CAccumBuffProxy : public IMaterialProxy
{
public:
	CAccumBuffProxy();
	virtual ~CAccumBuffProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pTexture0;
	IMaterialVar *m_pTexture1;
	IMaterialVar *m_pAccumBuffWeights;
};


//---------------------------------------------------------------------------------------------
// Downsizing material for simple downsizing of one surface to another (presumably smaller one)
//---------------------------------------------------------------------------------------------

struct DownSampleParams_t
{
	ITexture	*m_pInputTexture;
};

class CDownSampleProxy : public IMaterialProxy
{
public:
	CDownSampleProxy();
	virtual ~CDownSampleProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pInputTexture;
};



//---------------------------------------------------------------------------------------------
// Material proxies for shaping function which is run prior to separable Gaussian passes
//---------------------------------------------------------------------------------------------

struct ShapeParams_t
{
	ITexture	*m_pInputTexture;
};

class CShapeProxy : public IMaterialProxy
{
public:
	CShapeProxy();
	virtual ~CShapeProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pInputTexture;
};



//---------------------------------------------------------------------------------------------
// Material proxy for separable Gaussian
//---------------------------------------------------------------------------------------------

struct GaussParams_t
{
	ITexture	*m_pInputTexture;
	float		 m_flBloomWidth;
};

class CSeparableGaussianXProxy : public IMaterialProxy
{
public:
	CSeparableGaussianXProxy();
	virtual ~CSeparableGaussianXProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pInputTexture;
	IMaterialVar *m_pBloomWidth;
};

class CSeparableGaussianYProxy : public IMaterialProxy
{
public:
	CSeparableGaussianYProxy();
	virtual ~CSeparableGaussianYProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pInputTexture;
	IMaterialVar *m_pBloomWidth;
};

//---------------------------------------------------------------------------------------------
// Material proxy for final HSL grain
//---------------------------------------------------------------------------------------------

struct GrainParams_t
{
	ITexture	*m_pInputTexture;	// Input image
	float		 m_flScaleU;
	float		 m_flScaleV;
	float		 m_flBiasU;
	float		 m_flBiasV;
	float		 m_flHueNoiseScale;
	float		 m_flSaturationNoiseScale;
	float		 m_flLightnessNoiseScale;
};

class CFilmGrain1MaterialProxy : public IMaterialProxy
{
public:
	CFilmGrain1MaterialProxy();
	virtual ~CFilmGrain1MaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pInput;

	// Shader parameters
	IMaterialVar *m_pFilmGrainOffset;
	IMaterialVar *m_pHSLNoiseScale;
};


class CFilmGrain2MaterialProxy : public IMaterialProxy
{
public:
	CFilmGrain2MaterialProxy();
	virtual ~CFilmGrain2MaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pInput;
};



//---------------------------------------------------------------------------------------------
// Material proxy for image downsampling
//---------------------------------------------------------------------------------------------

struct DownsampleParams_t
{
	ITexture	*m_pInputTexture;	// Input image
};

class CDownsampleMaterialProxy : public IMaterialProxy
{
public:
	CDownsampleMaterialProxy();
	virtual ~CDownsampleMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pInput;
};

//---------------------------------------------------------------------------------------------
// Material proxy for blurring
//---------------------------------------------------------------------------------------------

struct BlurParams_t
{
	ITexture	*m_pInputTexture;	// Input image
};

class CBlurMaterialProxy : public IMaterialProxy
{
public:
	CBlurMaterialProxy();
	virtual ~CBlurMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pInput;
};


//---------------------------------------------------------------------------------------------
// Material proxy for final HDR combine pass
//---------------------------------------------------------------------------------------------

struct CombineParams_t
{
	ITexture	*m_pOriginalImage;
	ITexture	*m_pBlurredImage;
	float		 m_flBloomAmount;
	bool		 m_bIsFloat;
};

class CIntegerCombineMaterialProxy : public IMaterialProxy
{
public:
	CIntegerCombineMaterialProxy();
	virtual ~CIntegerCombineMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pOriginalImage;
	IMaterialVar *m_pBlurredImage;
	IMaterialVar *m_pBloomAmount;
	IMaterialVar *m_pIsFloat;
};


//---------------------------------------------------------------
// Material proxy for screen space ambient occlusion
//---------------------------------------------------------------

struct AmbientOcclusionParams_t
{
	ITexture	*m_pFrontNDBuffer;
	float		 m_fJitterSeed;
	Vector4D	 m_vEyePosZnear;
	Vector4D	 m_vEyeDirection;
	float		 m_flFarZ;
	float		 m_flBias;
	float		 m_flStrength;
	float		 m_flRadius;
	VMatrix		 m_matViewProj;
	int			 m_AOMode;
};

class CAmbientOcclusionMaterialProxy : public IMaterialProxy
{
public:
	CAmbientOcclusionMaterialProxy();
	virtual ~CAmbientOcclusionMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pFrontNDBuffer;
	IMaterialVar *m_pJitterSeed;
	IMaterialVar *m_pEyePosZnear;
	IMaterialVar *m_pEyeDirection;
	IMaterialVar *m_pFarZ;
	IMaterialVar *m_pBias;
	IMaterialVar *m_pStrength;
	IMaterialVar *m_pRadius;
	IMaterialVar *m_pViewProj;
	IMaterialVar *m_pAOMode;
};

//---------------------------------------------------------------
// Material proxy for screen space ambient occlusion blur
//---------------------------------------------------------------

struct AOBlurParams_t
{
	ITexture	*m_pFrontNDBuffer;
	ITexture	*m_pTempBuffer;
	float		 m_fJitterSeed;
};

class CAOBlurMaterialProxy : public IMaterialProxy
{
public:
	CAOBlurMaterialProxy();
	virtual ~CAOBlurMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar *m_pFrontNDBuffer;
	IMaterialVar *m_pTempBuffer;
	IMaterialVar *m_pJitterSeed;
};


//---------------------------------------------------------------------------------------------
// Material proxy for viewport effect
// Useful for pans, zooms, film transfer wobble etc
//---------------------------------------------------------------------------------------------

class CViewportMaterialProxy : public IMaterialProxy
{
public:
	CViewportMaterialProxy();
	virtual ~CViewportMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pTexture0;
	IMaterialVar *m_pTexture1; // dummy
	IMaterialVar *m_pAccumBuffWeights;
};


//---------------------------------------------------------------------------------------------
// Material proxy for Blt effect
//---------------------------------------------------------------------------------------------

class CBltMaterialProxy : public IMaterialProxy
{
public:
	CBltMaterialProxy();
	virtual ~CBltMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	// Surfaces
	IMaterialVar *m_pTexture0;
	IMaterialVar *m_pTexture1; // dummy
	IMaterialVar *m_pAccumBuffWeights;
};


//---------------------------------------------------------------
// Engine post material proxy 
//---------------------------------------------------------------

struct EnginePostParams_t
{
	ITexture	*m_pInputTexture;
	ITexture	*m_pBlurredTexture;
	bool		 m_bBloomEnable;
	float		 m_flBloomAmount;
	bool		 m_bVignetteEnable;
	bool		 m_bNoiseEnable;
	float		 m_flNoiseScale;
	bool		 m_bLocalContrastEnable;
	float		 m_flLocalContrastScale;
	float		 m_flLocalContrastMidToneMask;
	float		 m_flLocalContrastVignetteStart;
	float		 m_flLocalContrastVignetteEnd;
	float		 m_flLocalContrastEdgeScale;
	bool		 m_bBlurredVignetteEnable;
	float		 m_flBlurredVignetteScale;
	float		 m_flWeightDefault;
	float		 m_flWeight0;
	float		 m_flWeight1;
	float		 m_flWeight2;
	float		 m_flWeight3;
	float		 m_flNumLookups;
	float		 m_flTime;
	bool		 m_bTVGamma;
	bool		 m_bDesaturateEnable;
	float		 m_flDesaturation;
};

class CEnginePostMaterialProxy : public IMaterialProxy
{
public:
	CEnginePostMaterialProxy();
	virtual ~CEnginePostMaterialProxy();
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );
	virtual void Release( void ) { delete this; }
	virtual IMaterial *GetMaterial();

private:
	IMaterialVar	*m_pInputTexture;
	IMaterialVar	*m_pBlurredTexture;
	IMaterialVar	*m_pBloomEnable;
	IMaterialVar	*m_pBloomAmount;
	IMaterialVar	*m_pVignetteEnable;
	IMaterialVar	*m_pNoiseEnable;
	IMaterialVar	*m_pNoiseScale;
	IMaterialVar	*m_pLocalContrastEnable;
	IMaterialVar	*m_pLocalContrastScale;
	IMaterialVar	*m_pLocalContrastMidToneMask;
	IMaterialVar	*m_pLocalContrastVignetteStart;
	IMaterialVar	*m_pLocalContrastVignetteEnd;
	IMaterialVar	*m_pLocalContrastEdgeScale;
	IMaterialVar	*m_pBlurredVignetteEnable;
	IMaterialVar	*m_pBlurredVignetteScale;
	IMaterialVar	*m_pToolsColorCorrectionEnable;
	IMaterialVar	*m_pToolMode;
	IMaterialVar	*m_pUVOffsetScale;
	IMaterialVar	*m_pWeightDefault;
	IMaterialVar	*m_pWeight0;
	IMaterialVar	*m_pWeight1;
	IMaterialVar	*m_pWeight2;
	IMaterialVar	*m_pWeight3;
	IMaterialVar	*m_pNumLookups;
	IMaterialVar	*m_pTime;
	IMaterialVar	*m_pTVGamma;
	IMaterialVar	*m_pDesaturateEnable;
	IMaterialVar	*m_pDesaturation;
};


#endif // CCOMPOSITING_MATERIAL_PROXIES_H

