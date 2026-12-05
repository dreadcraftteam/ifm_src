//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef DMEVIEWPORTFXCLIP_H
#define DMEVIEWPORTFXCLIP_H
#ifdef _WIN32
#pragma once
#endif

#include "movieobjects/dmeclip.h"
#include "materialsystem/materialsystemutil.h"


//-----------------------------------------------------------------------------
// Viewport effect clip
//-----------------------------------------------------------------------------
class CDmeViewportFXClip : public CDmeFXClip
{
	DEFINE_ELEMENT( CDmeViewportFXClip, CDmeFXClip );

public:
	// All effects must be able to apply their effect
	virtual void ApplyEffect( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect, ITexture *pTextures[MAX_FX_INPUT_TEXTURES] );

	// Resolves changes
	virtual void Resolve();

private:
	CDmaVar<float>	m_flScaleX;
	CDmaVar<float>	m_flScaleY;
	CDmaVar<float>	m_flOffsetX;
	CDmaVar<float>	m_flOffsetY;
	CMaterialReference		m_ViewportMaterial;

	float ScaleBiasX( float flInput );
	float ScaleBiasY( float flInput );

	void DrawResolvingQuad( int nWidth, int nHeight );
	void DrawOneToOneResolvingQuad( int nWidth, int nHeight );
};

#endif // DMEVIEWPORTFXCLIP_H
