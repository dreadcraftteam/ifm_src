//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef SFM_RENDERUTILS_H
#define SFM_RENDERUTILS_H
#ifdef _WIN32
#pragma once
#endif

namespace vgui
{
	class Panel;
}

class CMaterialReference;


class CPushPopScissorRect
{
public:
	CPushPopScissorRect( vgui::Panel *pPanel );
	CPushPopScissorRect( vgui::Panel *pPanel, int x, int y, int width, int height );
	~CPushPopScissorRect();

private:

	void StoreAndSetScissorRect( vgui::Panel *pPanel, int x, int y, int width, int height );

	int m_nRestoreLeft, m_nRestoreTop, m_nRestoreRight, m_nRestoreBottom;
	bool m_bRestoreEnable;
};


// Draws a hollow ring with segments segments, with the inner verts colored with innerColor and the outer verts with outerColor, using clipPanel as the viewport to clip the polygons against.
void DrawRing( 
	CMaterialReference& white, 
	int screenSpaceCenterX, int screenSpaceCenterY, 
	int innerRadius, int outerRadius, 
	int segments, const Color& innerColor, const Color& outerColor );
void DrawRingHandle( 
	CMaterialReference& white, 
	int screenSpaceCenterX, int screenSpaceCenterY, 
	float innerRadius, float outerRadius, float handleOffset, 
	float flStartDeg, float flEndDeg, 
	int segments, const Color& innerColor, const Color& outerColor );
void DrawRingPart( 
	CMaterialReference& white, 
	int screenSpaceCenterX, int screenSpaceCenterY, 
	int innerRadius, int outerRadius, 
	float flStartDeg, float flEndDeg, 
	int segments, const Color& innerColor, const Color& outerColor );

#endif // SFM_RENDERUTILS_H
