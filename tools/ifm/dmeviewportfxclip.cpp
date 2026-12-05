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
#include "dmeviewportfxclip.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "moviemaker.h"
#include "materialsystem/imesh.h"
#include "materialsystem/imaterial.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// CDmeClip - common base class for filmclips, soundclips, and channelclips
//-----------------------------------------------------------------------------
IMPLEMENT_FX_CLIP_ELEMENT_FACTORY( DmeViewportFXClip, CDmeViewportFXClip, "Viewport Effect" );

void CDmeViewportFXClip::OnConstruction()
{
	m_flScaleX.Init( this, "scalex" );
	m_flScaleY.Init( this, "scaley" );
	m_flOffsetX.Init( this, "offsetx" );
	m_flOffsetY.Init( this, "offsety" );

	// Default viewport settings
	m_flScaleX  = m_flScaleY  = 1.0f;
	m_flOffsetX = m_flOffsetY = 0.0f;

	// Set up the viewport material
	KeyValues *pVMTKeyValues = new KeyValues( "accumbuff4sample" );
	pVMTKeyValues->SetString( "$INPUT", "Effects/FilmScan256" ); // dummy
	pVMTKeyValues->SetString( "$WEIGHTS",  "[1.0 0.0 0.0 0.0]" );
	pVMTKeyValues->SetString( "$TEXTURE0", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE1", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE2", "Effects/FilmScan256" ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE3", "Effects/FilmScan256" ); // Dummy

	KeyValues *pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_viewport", true );

	m_ViewportMaterial.Init( "accumbuff4sample", pVMTKeyValues );
	m_ViewportMaterial->Refresh();
}

void CDmeViewportFXClip::OnDestruction()
{
	m_ViewportMaterial.Shutdown();
}

//-----------------------------------------------------------------------------
// Resolve
//-----------------------------------------------------------------------------
void CDmeViewportFXClip::Resolve()
{
}

// Helper for texture coordinate tweaks done in DrawResolvingQuad
float CDmeViewportFXClip::ScaleBiasX( float flInput )
{
	float flScale = m_flScaleX;	// Don't divide by zero
	if ( flScale == 0.0f )
		flScale = 0.001f;

	// Scale and bias about 0.5f (useful for images in 0.1 range)
	return ( ( ( ( (flInput - 0.5f) * 2.0f) / flScale ) + m_flOffsetX )* 0.5f ) + 0.5f;
}

// Helper for texture coordinate tweaks done in DrawResolvingQuad
float CDmeViewportFXClip::ScaleBiasY( float flInput )
{
	float flScale = m_flScaleY;	// Don't divide by zero
	if ( flScale == 0.0f )
		flScale = 0.001f;

	// Scale and bias about 0.5f (useful for images in 0.1 range)
	return ( ( ( ( (flInput - 0.5f) * 2.0f) / flScale ) + m_flOffsetY )* 0.5f ) + 0.5f;
}

//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CDmeViewportFXClip::DrawResolvingQuad( int nWidth, int nHeight )
{
	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon = 0.5f / ((float) nWidth);
	float fHeightEpsilon = 0.5f / ((float) nHeight);

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, ScaleBiasX(0.0f + fWidthEpsilon), ScaleBiasY(0.0f + fHeightEpsilon));
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, ScaleBiasX(0.0f + fWidthEpsilon), ScaleBiasY(1.0f + fHeightEpsilon));
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5 );		// Lower right
	meshBuilder.TexCoord2f( 0, ScaleBiasX(1.0f + fWidthEpsilon), ScaleBiasY(1.0f + fHeightEpsilon));
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5 );		// Upper right
	meshBuilder.TexCoord2f( 0, ScaleBiasX(1.0f + fWidthEpsilon), ScaleBiasY(0.0f + fHeightEpsilon));
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.End();
	pMesh->Draw();
}

//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CDmeViewportFXClip::DrawOneToOneResolvingQuad( int nWidth, int nHeight )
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
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 1.0f + fHeightEpsilon);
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
void CDmeViewportFXClip::ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] )
{
	if ( !m_ViewportMaterial )
		return;

	int nWidth, nHeight;
	g_pMovieMaker->GetPreviewSize( &nWidth, &nHeight );

	CMatRenderContextPtr pRenderContext( materials );

	// First pass into temp surface, applying scale and bias
	pRenderContext->Bind( m_ViewportMaterial, pTextures[0] );
	pRenderContext->PushRenderTargetAndViewport( pTextures[1], 0, 0, nWidth, nHeight );		// Render to temp surface
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Second pass into result surface with 1:1 mapping from temp surface
	pRenderContext->Bind( m_ViewportMaterial, pTextures[1] );
	pRenderContext->PushRenderTargetAndViewport( pTextures[0], 0, 0, nWidth, nHeight );		// Render to result surface
	DrawOneToOneResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();
}

