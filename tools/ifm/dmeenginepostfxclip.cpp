//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: SFM version of Engine Post effects
//
//=============================================================================

#include "cbase.h"
#include "tier1/keyvalues.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"
#include "materialsystem/icolorcorrection.h"
#include "CompositingMaterialProxies.h"
#include "dmeenginepostfxclip.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "moviemaker.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterial.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// CDmeClip - common base class for filmclips, soundclips, and channelclips
//-----------------------------------------------------------------------------
IMPLEMENT_FX_CLIP_ELEMENT_FACTORY( DmeEnginePostFXClip, CDmeEnginePostFXClip, "Engine Post Effect" );

void CDmeEnginePostFXClip::OnConstruction()
{
	m_bBloomEnable.Init( this, "bloom" );
	m_flBloomAmount.Init( this, "bloomAmount" );
	m_bVignetteEnable.Init( this, "vignette" );
	m_bNoiseEnable.Init( this, "noise" );
	m_flNoiseScale.Init( this, "noiseScale" );
	m_bLocalContrastEnable.Init( this, "localContrast" );
	m_flLocalContrastScale.Init( this, "localContrastScale" );
	m_flLocalContrastMidToneMask.Init( this, "localContrastMidToneMask" );
	m_flLocalContrastVignetteStart.Init( this, "localContrastVignetteStart" );
	m_flLocalContrastVignetteEnd.Init( this, "localContrastVignetteEnd" );
	m_flLocalContrastEdgeScale.Init( this, "localContrastEdgeScale" );
	m_bBlurredVignetteEnable.Init( this, "blurredVignette" );
	m_flBlurredVignetteScale.Init( this, "blurredVignetteScale" );
	m_CCOperatorName.InitAndSet( this, "colorCorrectionTexture", "filename", FATTRIB_HAS_CALLBACK );
	m_flCCWeight.Init( this, "colorCorrectionWeight" );
	m_bTVGamma.Init( this, "TVGamma" );
	m_bDesaturateEnable.Init( this, "Desaturation Enable" );
	m_flDesaturation.Init( this, "Desaturation" );

	m_CCHandle = (ColorCorrectionHandle_t)0;

	m_flWeightDefault = 0.0f;
	m_flWeight0 = 0.0f;
	m_flWeight1 = 0.0f;
	m_flWeight2 = 0.0f;
	m_flWeight3 = 0.0f;
	m_flNumLookups = 0.0f;
	m_flTime = 0.0f;
	m_bTVGamma = false;
	m_bDesaturateEnable = false;
	m_flDesaturation = 0.0f;

	m_bBloomEnable = false;
	m_flBloomAmount = 0.0f;
	m_bVignetteEnable = true;
	m_bNoiseEnable = true;
	m_flNoiseScale = 1.0f;
	m_bLocalContrastEnable = true;
	m_flLocalContrastScale = 0.5f;
	m_flLocalContrastMidToneMask = 0.0f;
	m_flLocalContrastVignetteStart = 0.7f;
	m_flLocalContrastVignetteEnd = 1.0f;
	m_flLocalContrastEdgeScale = 0.0f;
	m_bBlurredVignetteEnable = false;
	m_flBlurredVignetteScale = 0.0f;
	m_flCCWeight = 1.0f;

	KeyValues *pVMTKeyValues = new KeyValues( "Engine_Post_dx9" );

	pVMTKeyValues->SetString( "$BASETEXTURE", "dev/noise_post" );	// will be blurred input texture
	pVMTKeyValues->SetString( "$FBTEXTURE", "dev/noise_post" );		// will be input texture
	pVMTKeyValues->SetString( "$BLOOMENABLE", "1" );
	pVMTKeyValues->SetString( "$BLOOMAMOUNT", "1.0" );

	pVMTKeyValues->SetString( "$VIGNETTEENABLE", "0" );

	pVMTKeyValues->SetString( "$NOISEENABLE", "0" );
	pVMTKeyValues->SetString( "$NOISESCALE", "1.0" );
	pVMTKeyValues->SetString( "$NOISETEXTURE", "dev/noise_post" );

	pVMTKeyValues->SetString( "$LOCALCONTRASTENABLE", "0" );
	pVMTKeyValues->SetString( "$LOCALCONTRASTSCALE", "1.0" );
	pVMTKeyValues->SetString( "$LOCALCONTRASTVIGNETTESTART", "0.7" );
	pVMTKeyValues->SetString( "$LOCALCONTRASTVIGNETTEEND", "1.0" );
	pVMTKeyValues->SetString( "$LOCALCONTRASTEDGESCALE", "0.0" );

	pVMTKeyValues->SetString( "$BLURREDVIGNETTEENABLE", "0" );
	pVMTKeyValues->SetString( "$BLURREDVIGNETTESCALE", "0.0" );

	pVMTKeyValues->SetString( "$WEIGHT_DEFAULT", "1.0" );
	pVMTKeyValues->SetString( "$WEIGHT0", "1.0" );
	pVMTKeyValues->SetString( "$WEIGHT1", "0.0" );
	pVMTKeyValues->SetString( "$WEIGHT2", "0.0" );
	pVMTKeyValues->SetString( "$WEIGHT3", "0.0" );
	pVMTKeyValues->SetString( "$NUM_LOOKUPS", "1.0" );

	pVMTKeyValues->SetString( "$TOOLCOLORCORRECTION", "1" );
	pVMTKeyValues->SetString( "$TOOLMODE", "1" );  // This forces tool mode
	pVMTKeyValues->SetString( "$TV_GAMMA", "0" );

	pVMTKeyValues->SetString( "$DESATURATEENABLE", "0" );
	pVMTKeyValues->SetString( "$DESATURATION", "0" );


	KeyValues *pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "Engine_Post_dx9", true );

	m_EnginePostMaterial.Init( "Engine_Post_dx9", pVMTKeyValues );
	m_EnginePostMaterial->Refresh();

	// Set up the Blt material
	pVMTKeyValues = new KeyValues( "accumbuff4sample" );
	pVMTKeyValues->SetString( "$INPUT", "Effects/FilmScan256" ); // dummy
	pVMTKeyValues->SetString( "$WEIGHTS",  "[1.0 0.0 0.0 0.0]" );
	pVMTKeyValues->SetString( "$TEXTURE0", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE1", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE2", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE3", "Effects/FilmScan256" ); // Dummy

	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_viewport", true );

	m_BltMaterial.Init( "accumbuff4sample", pVMTKeyValues );
	m_BltMaterial->Refresh();
}

void CDmeEnginePostFXClip::OnDestruction()
{
	m_EnginePostMaterial.Shutdown();
	m_BltMaterial.Shutdown();
}

//-----------------------------------------------------------------------------
// Resolve
//-----------------------------------------------------------------------------
void CDmeEnginePostFXClip::Resolve()
{
	if( m_CCOperatorName.IsDirty() )
	{
		if( m_CCHandle )
		{
			colorcorrection->RemoveLookup( m_CCHandle );
		}

		char lookup_name[256];
		sprintf( lookup_name, "%s%p", GetName(), this );

		m_CCHandle = colorcorrection->AddLookup( lookup_name );
		colorcorrection->LockLookup( m_CCHandle );
		colorcorrection->LoadLookup( m_CCHandle, m_CCOperatorName.Get() );
		colorcorrection->UnlockLookup( m_CCHandle );
	}
}


//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CDmeEnginePostFXClip::DrawResolvingQuad( int nWidth, int nHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon = 0.5f / ((float) nWidth);
	float fHeightEpsilon = 0.5f / ((float) nHeight);

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 0.0f + fHeightEpsilon);
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 1.0f + fHeightEpsilon );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5 );		// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 1.0f + fHeightEpsilon);
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5 );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 0.0f + fHeightEpsilon);
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
// All effects must be able to apply their effect
//-----------------------------------------------------------------------------
void CDmeEnginePostFXClip::ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] )
{
	if ( !m_EnginePostMaterial || !m_BltMaterial || !m_CCHandle )
		return;

	int nWidth, nHeight;
	g_pMovieMaker->GetLayoffSize( &nWidth, &nHeight );

	colorcorrection->ResetLookupWeights();
	colorcorrection->SetLookupWeight( m_CCHandle, m_flCCWeight.Get() );
	colorcorrection->SetLookupWeight( (ColorCorrectionHandle_t)-1, 1.0f - m_flCCWeight.Get() );

	m_flWeightDefault = colorcorrection->GetLookupWeight(-1);
	m_flWeight0 = colorcorrection->GetLookupWeight(0);
	m_flWeight1 = colorcorrection->GetLookupWeight(1);
	m_flWeight2 = colorcorrection->GetLookupWeight(2);
	m_flWeight3 = colorcorrection->GetLookupWeight(3);
	m_flNumLookups = colorcorrection->GetNumLookups();

	m_flTime = time.GetSeconds();

	EnginePostParams_t params = { pTextures[0], pTextures[2], m_bBloomEnable, m_flBloomAmount,
								  m_bVignetteEnable, m_bNoiseEnable, m_flNoiseScale, m_bLocalContrastEnable,
								  m_flLocalContrastScale, m_flLocalContrastMidToneMask, m_flLocalContrastVignetteStart, m_flLocalContrastVignetteEnd,
								  m_flLocalContrastEdgeScale, m_bBlurredVignetteEnable, m_flBlurredVignetteScale,
								  m_flWeightDefault, m_flWeight0, m_flWeight1, m_flWeight2, m_flWeight3, m_flNumLookups, m_flTime, m_bTVGamma, m_bDesaturateEnable, m_flDesaturation };

	colorcorrection->ResetLookupWeights();

	CMatRenderContextPtr pRenderContext( materials );

	// First pass into temp surface, applying engine post effect
	pRenderContext->Bind( m_EnginePostMaterial, &params );
	pRenderContext->PushRenderTargetAndViewport( pTextures[1], 0, 0, nWidth, nHeight );		// Render to temp surface
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Blt into result surface
	pRenderContext->Bind( m_BltMaterial, pTextures[1] );
	pRenderContext->PushRenderTargetAndViewport( pTextures[0], 0, 0, nWidth, nHeight );		// Render to result surface
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();
}



