//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "tier1/keyvalues.h"
#include "dmecolorcorrectionfxclip.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/icolorcorrection.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imesh.h"
#include "materialsystem/materialsystemutil.h"
#include "moviemaker.h"
#include "toolutils/enginetools_int.h"
#include "tier2/tier2.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// CDmeColorCorrectionFXClip - deals with color correction
//-----------------------------------------------------------------------------
IMPLEMENT_FX_CLIP_ELEMENT_FACTORY( DmeColorCorrectionFXClip, CDmeColorCorrectionFXClip, "Color Correction Effect" );

void CDmeColorCorrectionFXClip::OnConstruction()
{
	KeyValues *pVMTKeyValues = new KeyValues( "colorcorrection" );
	pVMTKeyValues->SetString( "$BaseTextureSampler", "Effects/FilmScan256" ); // dummy

	m_ColorCorrectionMaterial.Init( "colorcorrection", pVMTKeyValues );
	m_ColorCorrectionMaterial->Refresh();

	m_sLookupName.Init( this, "filename" );
	m_flWeight.Init( this, "weight" );

	m_flWeight = 1.0f;

	m_CCHandle = (ColorCorrectionHandle_t)0;
}

void CDmeColorCorrectionFXClip::OnDestruction()
{
	m_ColorCorrectionMaterial.Shutdown( );
}


void CDmeColorCorrectionFXClip::Resolve( )
{
	if( m_sLookupName.IsDirty() )
	{
		if( m_CCHandle )
		{
			colorcorrection->RemoveLookup( m_CCHandle );
		}

		char lookup_name[256];
		sprintf( lookup_name, "%s%p", GetName(), this );

		m_CCHandle = colorcorrection->AddLookup( lookup_name );
		colorcorrection->LockLookup( m_CCHandle );
		colorcorrection->LoadLookup( m_CCHandle, m_sLookupName.Get() );
		colorcorrection->UnlockLookup( m_CCHandle );
	}
}


//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CDmeColorCorrectionFXClip::DrawResolvingQuad( int nWidth, int nHeight )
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
void CDmeColorCorrectionFXClip::ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] )
{
	if( !m_CCHandle )
		return;

	colorcorrection->ResetLookupWeights();
	colorcorrection->SetLookupWeight( m_CCHandle, m_flWeight.Get() );
	colorcorrection->SetLookupWeight( (ColorCorrectionHandle_t)-1, 1.0f - m_flWeight.Get() );

	int paramCount = m_ColorCorrectionMaterial->ShaderParamCount();
	IMaterialVar **pParams = m_ColorCorrectionMaterial->GetShaderParams();
	for( int i=0;i<paramCount;i++ )
	{
		IMaterialVar *pVar = pParams[i];
		
		if( !Q_stricmp( pVar->GetName(), "$weight_default" ) )
		{
			pVar->SetFloatValue( colorcorrection->GetLookupWeight(-1) );
		}
		else if( !Q_stricmp( pVar->GetName(), "$weight0" ) )
		{
			pVar->SetFloatValue( colorcorrection->GetLookupWeight(0) );
		}
		else if( !Q_stricmp( pVar->GetName(), "$weight1" ) )
		{
			pVar->SetFloatValue( colorcorrection->GetLookupWeight(1) );
		}
		else if( !Q_stricmp( pVar->GetName(), "$weight2" ) )
		{
			pVar->SetFloatValue( colorcorrection->GetLookupWeight(2) );
		}
		else if( !Q_stricmp( pVar->GetName(), "$weight3" ) )
		{
			pVar->SetFloatValue( colorcorrection->GetLookupWeight(3) );
		}
		else if( !Q_stricmp( pVar->GetName(), "$num_lookups" ) )
		{
			pVar->SetIntValue( colorcorrection->GetNumLookups() );
		}										 
		else if( !Q_stricmp( pVar->GetName(), "$input_texture" ) )
		{
			pVar->SetTextureValue( pTextures[0] );
		}
		else if( !Q_stricmp( pVar->GetName(), "$use_fb_texture" ) )
		{
			pVar->SetIntValue( 0 );
		}
	}

	colorcorrection->ResetLookupWeights();
    
	int nWidth, nHeight;
	g_pMovieMaker->GetLayoffSize( &nWidth, &nHeight );

	//
	// This renders to and from the same texture simultaneously!!!!!
	//

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( m_ColorCorrectionMaterial );
	pRenderContext->PushRenderTargetAndViewport( pTextures[0], 0, 0, nWidth, nHeight );
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport( );
}

