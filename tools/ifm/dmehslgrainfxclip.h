//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef DMEHSLGRAINFXCLIP_H
#define DMEHSLGRAINFXCLIP_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmeclip.h"
#include "materialsystem/materialsystemutil.h"

//-----------------------------------------------------------------------------
// An effect clip
//-----------------------------------------------------------------------------
class CDmeHSLGrainFXClip : public CDmeFXClip
{
	DEFINE_ELEMENT( CDmeHSLGrainFXClip, CDmeFXClip );

public:
	// All effects must be able to apply their effect
	virtual void ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] );

	// Resolves changes
	virtual void Resolve();

private:
	CDmaVar<float>	m_flHueNoiseScale;
	CDmaVar<float>	m_flSaturationNoiseScale;
	CDmaVar<float>	m_flLightnessNoiseScale;
	CMaterialReference		m_HSLGrainMaterial1;
	CMaterialReference		m_HSLGrainMaterial2;

	void DrawResolvingQuad( int nWidth, int nHeight );
};

#endif // DMEHSLGRAINFXCLIP_H
