//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "tier1/keyvalues.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"
#include "CompositingMaterialProxies.h"
#include "dmehslgrainfxclip.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "moviemaker.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterial.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// CDmeClip - common base class for filmclips, soundclips, and channelclips
//-----------------------------------------------------------------------------
IMPLEMENT_FX_CLIP_ELEMENT_FACTORY( DmeHSLGrainFXClip, CDmeHSLGrainFXClip, "HSL Grain Effect" );

void CDmeHSLGrainFXClip::OnConstruction()
{
	m_flHueNoiseScale.Init( this, "hue" );
	m_flSaturationNoiseScale.Init( this, "saturation" );
	m_flLightnessNoiseScale.Init( this, "lightness" );

	// Default noise settings
	m_flHueNoiseScale = 0.0f;
	m_flSaturationNoiseScale = 0.0f;
	m_flLightnessNoiseScale = 0.075f;


	// Set up the first pass film grain material
	KeyValues *pVMTKeyValues = new KeyValues( "hsl_filmgrain_pass1" );
	pVMTKeyValues->SetString( "$INPUT", "Effects/FilmScan256" ); // dummy
	pVMTKeyValues->SetString( "$GRAIN", "Effects/FilmScan256" );
	pVMTKeyValues->SetString( "$SCALEBIAS", "[0.0 0.0 0.0 0.0]" );
	pVMTKeyValues->SetString( "$HSLNOISESCALE", "[0.0 0.0 0.0 0.0]" );

	KeyValues *pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "hsl_filmgrain_pass1", true );

	m_HSLGrainMaterial1.Init( "hsl_filmgrain_pass1", pVMTKeyValues );
	m_HSLGrainMaterial1->Refresh();

	// Set up the second pass film grain material
	pVMTKeyValues = new KeyValues( "hsl_filmgrain_pass2" );
	pVMTKeyValues->SetString( "$INPUT", "Effects/FilmScan256" ); // dummy

	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "hsl_filmgrain_pass2", true );

	m_HSLGrainMaterial2.Init( "hsl_filmgrain_pass2", pVMTKeyValues );
	m_HSLGrainMaterial2->Refresh();
}

void CDmeHSLGrainFXClip::OnDestruction()
{
	m_HSLGrainMaterial1.Shutdown();
	m_HSLGrainMaterial2.Shutdown();
}

//-----------------------------------------------------------------------------
// Resolve
//-----------------------------------------------------------------------------
void CDmeHSLGrainFXClip::Resolve()
{
}


//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CDmeHSLGrainFXClip::DrawResolvingQuad( int nWidth, int nHeight )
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
void CDmeHSLGrainFXClip::ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] )
{
	if ( !m_HSLGrainMaterial1 || !m_HSLGrainMaterial2 )
		return;


	int nWidth, nHeight;
	g_pMovieMaker->GetPreviewSize( &nWidth, &nHeight );

	// Hash time to offset for the grain texture
	float flBiasU  = 0.1f + fmod (time.GetSeconds() * 10.0f, 0.712f);
	float flBiasV  = 0.3f + fmod (time.GetSeconds() * 3.0f, 0.849f);
	float flScaleU = nWidth / 256.0f;
	float flScaleV = nHeight / 256.0f;

	GrainParams_t params = {pTextures[0], flScaleU, flScaleV, flBiasU, flBiasV,
							m_flHueNoiseScale, m_flSaturationNoiseScale, m_flLightnessNoiseScale };

	CMatRenderContextPtr pRenderContext( materials );

	// First pass into temp surface
	pRenderContext->Bind( m_HSLGrainMaterial1, &params );
	pRenderContext->PushRenderTargetAndViewport( pTextures[1], 0, 0, nWidth, nHeight );		// Render to temp surface
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Second pass into layoff result
	pRenderContext->Bind( m_HSLGrainMaterial2, pTextures[1] );								// Temp surface is input
	pRenderContext->PushRenderTargetAndViewport( pTextures[0], 0, 0, nWidth, nHeight );		// Render to result surface
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();
}

