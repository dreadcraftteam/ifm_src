//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef DMECOLORCORRECTIONFXCLIP_H
#define DMECOLORCORRECTIONFXCLIP_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmeclip.h"
#include "materialsystem/materialsystemutil.h"
#include "materialsystem/icolorcorrection.h"
#include "string_t.h"
										 
//-----------------------------------------------------------------------------
// An effect clip
//-----------------------------------------------------------------------------
class CDmeColorCorrectionFXClip : public CDmeFXClip
{
	DEFINE_ELEMENT( CDmeColorCorrectionFXClip, CDmeFXClip );

public:
	// All effects must be able to apply their effect
	virtual void ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] );

	// Resolves changes
	virtual void Resolve();

private:
	CDmaString	m_sLookupName;
	CDmaVar<float>	m_flWeight;

	CMaterialReference		m_ColorCorrectionMaterial;

	ColorCorrectionHandle_t m_CCHandle;

	void DrawResolvingQuad( int nWidth, int nHeight );
};



#endif // DMECOLORCORRECTIONFXCLIP_H
