//====== Copyright © 1996-2007, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "sfmobjects/dmeprojectedlight.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "materialsystem/materialsystemutil.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
//
// A spot light
//
//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeProjectedLight, CDmeProjectedLight );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDmeProjectedLight::OnConstruction()
{
	//m_bIsDrawingInEngine = false;
	m_flMinDistance		.InitAndSet( this, "minDistance",			10.0f );
	m_flHorizontalFOV	.InitAndSet( this, "horizontalFOV",			45.0f );
	m_flVerticalFOV		.InitAndSet( this, "verticalFOV",			45.0f );
	m_flAmbientIntensity.InitAndSet( this, "ambientIntensity",		0.25f );
	m_Texture			.InitAndSet( this, "texture",				"effects/white_border", FATTRIB_HAS_CALLBACK );
	m_flRadius			.InitAndSet( this, "radius",				0.0f );
	m_bCastsShadows		.InitAndSet( this, "castsShadows",			true );
	m_flShadowDepthBias	.InitAndSet( this, "shadowDepthBias",		0.00008f );
	m_flShadowSlopeScaleDepthBias.InitAndSet( this, "shadowSlopeScaleDepthBias",	2.0f );
	m_flShadowFilterSize.InitAndSet( this, "shadowFilterSize",		3.0f );
	m_flShadowAtten		.InitAndSet( this, "shadowAtten",			1.0f );
	m_bDrawShadowFrustum.InitAndSet( this, "drawShadowFrustum",		false );
	m_flShadowJitterSeed.InitAndSet( this, "jitterSeed",			1.0f, FATTRIB_HIDDEN );
	m_AnimationTime		.InitAndSet( this, "animationTime",			DMETIME_ZERO );
	m_flFrameRate.InitAndSet( this, "frameRate",					24.0f );
	m_flFarZAtten.InitAndSet( this, "farZAtten",					750.0f );
	m_flAmbientOcclusion.InitAndSet( this, "ambientOcclusion",		1.0f );

	// Uberlight parameters
	m_bUberlight.InitAndSet( this, "uberlight",						false );
	m_flNearEdge.InitAndSet( this, "nearEdge",						2.0f );
	m_flFarEdge.InitAndSet( this, "farEdge",					  100.0f );
	m_flCutOn.InitAndSet( this, "cutOn",						   10.0f );
	m_flCutOff.InitAndSet( this, "cutOff",						  650.0f );
//	m_flShearX.InitAndSet( this, "shearX",							0.0f );
//	m_flShearY.InitAndSet( this, "shearY",							0.0f );
	m_flWidth.InitAndSet( this, "width",						    0.3f );
	m_flWedge.InitAndSet( this, "edgeWidth",						0.05f );
	m_flHeight.InitAndSet( this, "height",						    0.3f );
	m_flHedge.InitAndSet( this, "edgeHeight",						0.05f );
	m_flRoundness.InitAndSet( this, "roundness",					0.8f );
	
	m_bVolumetric.InitAndSet( this, "volumetric",				   false );
	m_flVolumetricIntensity.InitAndSet( this, "volumetricIntensity", 1.0f );

	m_flNoiseStrength.InitAndSet( this, "noiseStrength",			0.8f );
	m_flFlashlightTime.InitAndSet( this, "flashlightTime",			0.0f, FATTRIB_HIDDEN );
	m_nNumPlanes.InitAndSet( this, "numPlanes",						128,  FATTRIB_HIDDEN );
	m_flPlaneOffset.InitAndSet( this, "planeOffset",				0.0f, FATTRIB_HIDDEN );
	m_vPositionJitter.InitAndSet( this, "positionJitter",			Vector2D(0,0), FATTRIB_HIDDEN );

}

void CDmeProjectedLight::OnDestruction()
{

}


void CDmeProjectedLight::SetFOV( float flHorizontalFOV, float flVerticalFOV )
{
	m_flHorizontalFOV = flHorizontalFOV;
	m_flVerticalFOV = flVerticalFOV;
}


void CDmeProjectedLight::GetFlashlightState( FlashlightState_t &state, CTextureReference &texture ) const
{
	matrix3x4_t m;
	GetAbsTransform( m );
	MatrixAngles( m, state.m_quatOrientation, state.m_vecLightOrigin );

	Vector2D vJitter = m_vPositionJitter.Get();

	// If we have a non-trivial jitter, let's perturb the light position
	if ( vJitter != Vector2D(0,0) )
	{
		QAngle angles;
		QuaternionAngles( state.m_quatOrientation, angles );	// Convert to angles
		Vector vDir, vRight, vUp;
		AngleVectors( angles, &vDir, &vRight, &vUp );			// Convert to basis

		state.m_vecLightOrigin += vJitter.x * vRight * m_flRadius;
		state.m_vecLightOrigin += vJitter.y * vUp * m_flRadius;
	}

	state.m_fConstantAtten = m_flAttenuation0.Get();
	state.m_fLinearAtten = m_flAttenuation1.Get();
	state.m_fQuadraticAtten = m_flAttenuation2.Get();
	state.m_FarZAtten = m_flFarZAtten.Get();
	state.m_flAmbientOcclusion = m_flAmbientOcclusion.Get();

	state.m_Color[0] = m_Color.Get().r() * m_flIntensity / 255.0f;
	state.m_Color[1] = m_Color.Get().g() * m_flIntensity / 255.0f;
	state.m_Color[2] = m_Color.Get().b() * m_flIntensity / 255.0f;
	state.m_Color[3] = m_flAmbientIntensity.Get();

	state.m_NearZ = m_flMinDistance.Get();
	state.m_FarZ = m_flMaxDistance.Get();

	state.m_fHorizontalFOVDegrees = state.m_fVerticalFOVDegrees = MAX( m_flHorizontalFOV.Get(), m_flVerticalFOV.Get() );

	state.m_pSpotlightTexture = texture;
	ITexture* pTexture = (ITexture*)texture;
	int numFrames = pTexture->GetNumAnimationFrames();
	state.m_nSpotlightTextureFrame = ( int )( m_flFrameRate.Get() * m_AnimationTime.GetSeconds() ) % numFrames;

	state.m_flShadowDepthBias = m_flShadowDepthBias.Get();
	state.m_flShadowSlopeScaleDepthBias = m_flShadowSlopeScaleDepthBias.Get();
	state.m_flShadowFilterSize = m_flShadowFilterSize.Get();
	state.m_flShadowJitterSeed = m_flShadowJitterSeed.Get();
	state.m_flShadowAtten = m_flShadowAtten.Get();

	// Uberlight state
	state.m_bUberlight = m_bUberlight.Get();
	state.m_uberlightState.m_fNearEdge = m_flNearEdge.Get();
	state.m_uberlightState.m_fFarEdge = m_flFarEdge.Get();
	state.m_uberlightState.m_fCutOn = m_flCutOn.Get();
	state.m_uberlightState.m_fCutOff = m_flCutOff.Get();
	state.m_uberlightState.m_fShearx = 0.0f;//m_flShearX.Get();
	state.m_uberlightState.m_fSheary = 0.0f;//m_flShearY.Get();
	state.m_uberlightState.m_fWidth = m_flWidth.Get();
	state.m_uberlightState.m_fWedge = m_flWedge.Get();
	state.m_uberlightState.m_fHeight = m_flHeight.Get();
	state.m_uberlightState.m_fHedge = m_flHedge.Get();
	state.m_uberlightState.m_fRoundness = m_flRoundness.Get();

	state.m_bDrawShadowFrustum = m_bDrawShadowFrustum.Get();
	state.m_bEnableShadows = m_bCastsShadows.Get();

	state.m_bVolumetric = m_bVolumetric.Get();
	state.m_flNoiseStrength = m_flNoiseStrength.Get();
	state.m_flFlashlightTime = m_flFlashlightTime.Get();
	state.m_nNumPlanes = m_nNumPlanes.Get();
	state.m_flPlaneOffset = m_flPlaneOffset.Get();

	state.m_flVolumetricIntensity = m_flVolumetricIntensity.Get();
}

