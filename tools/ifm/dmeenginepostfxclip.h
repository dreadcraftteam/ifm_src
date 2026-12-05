//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: SFM version of Engine Post effects
//
//=============================================================================

#ifndef DMEENGINEPOSTFXCLIP_H
#define DMEENGINEPOSTFXCLIP_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmeclip.h"
#include "materialsystem/materialsystemutil.h"

//-----------------------------------------------------------------------------
// An effect clip
//-----------------------------------------------------------------------------
class CDmeEnginePostFXClip : public CDmeFXClip
{
	DEFINE_ELEMENT( CDmeEnginePostFXClip, CDmeFXClip );

public:
	// All effects must be able to apply their effect
	virtual void ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] );

	// Resolves changes
	virtual void Resolve();

private:
	CDmaVar<bool>			m_bBloomEnable;
	CDmaVar<float>			m_flBloomAmount;
	CDmaVar<bool>			m_bVignetteEnable;
	CDmaVar<bool>			m_bNoiseEnable;
	CDmaVar<float>			m_flNoiseScale;
	CDmaVar<bool>			m_bLocalContrastEnable;
	CDmaVar<float>			m_flLocalContrastScale;
	CDmaVar<float>			m_flLocalContrastMidToneMask;
	CDmaVar<float>			m_flLocalContrastVignetteStart;
	CDmaVar<float>			m_flLocalContrastVignetteEnd;
	CDmaVar<float>			m_flLocalContrastEdgeScale;
	CDmaVar<bool>			m_bBlurredVignetteEnable;
	CDmaVar<float>			m_flBlurredVignetteScale;
	CDmaString				m_CCOperatorName;
	ColorCorrectionHandle_t m_CCHandle;
	CDmaVar<float>			m_flCCWeight;
	CDmaVar<bool>			m_bTVGamma;
	CDmaVar<bool>			m_bDesaturateEnable;
	CDmaVar<float>			m_flDesaturation;

	float					m_flWeightDefault;
	float					m_flWeight0;
	float					m_flWeight1;
	float					m_flWeight2;
	float					m_flWeight3;
	float					m_flNumLookups;
	float					m_flTime;

	CMaterialReference		m_EnginePostMaterial;
	CMaterialReference		m_BltMaterial;

	void DrawResolvingQuad( int nWidth, int nHeight );
};

#endif // DMEENGINEPOSTFXCLIP_H
