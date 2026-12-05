//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "sfm_renderutils.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMesh.h"
#include "vgui_controls/Panel.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "vgui/ISurface.h"

using namespace vgui;

CPushPopScissorRect::CPushPopScissorRect( vgui::Panel *pPanel )
{
	int w, h;
	pPanel->GetSize( w, h );
	StoreAndSetScissorRect( pPanel, 0, 0, w, h );
}


CPushPopScissorRect::CPushPopScissorRect( vgui::Panel *pPanel, int x, int y, int width, int height )
{
	StoreAndSetScissorRect( pPanel, x, y, width, height );
}


void CPushPopScissorRect::StoreAndSetScissorRect( vgui::Panel *pPanel, int x, int y, int w, int h )
{
	pPanel->LocalToScreen( x, y );

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PushScissorRect( x, y, x + w, y + h );
}

CPushPopScissorRect::~CPushPopScissorRect()
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->PopScissorRect();
}


void DrawRing( CMaterialReference& white, int screenSpaceCenterX, int screenSpaceCenterY, int innerRadius, int outerRadius, int segments, const Color& innerColor, const Color& outerColor )
{
	DrawRingPart( white, screenSpaceCenterX, screenSpaceCenterY, innerRadius, outerRadius, 0.0f, 360.0f, segments, innerColor, outerColor );
}

void DrawRingPart( CMaterialReference& white, int screenSpaceCenterX, int screenSpaceCenterY, int innerRadius, int outerRadius, float flStartDeg, float flEndDeg, int segments, const Color& innerColor, const Color& outerColor )
{
	float zpos = surface()->GetZPos();

	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, white );
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLE_STRIP, 2 * segments );

	float flStartRad = DEG2RAD( flStartDeg );
	float flAngDelta = DEG2RAD( flEndDeg - flStartDeg );
	float invDelta = flAngDelta / (float)segments;
	for ( int i = 0; i <= segments; ++i )
	{
		float flRadians = flStartRad + (float)i * invDelta;
		float sa, ca;
		SinCos( flRadians, &sa, &ca );

		float x0 = screenSpaceCenterX + ( innerRadius * ca );
		float y0 = screenSpaceCenterY + ( innerRadius * sa );
		meshBuilder.Color4ubv( ( uchar* )&innerColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.Position3f( x0, y0, zpos );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

		float x1 = screenSpaceCenterX + ( outerRadius * ca );
		float y1 = screenSpaceCenterY + ( outerRadius * sa );
		meshBuilder.Color4ubv( ( uchar* )&outerColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.Position3f( x1, y1, zpos );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
	}

	meshBuilder.End();
	pMesh->Draw();
}

void DrawRingHandle( CMaterialReference& white, int screenSpaceCenterX, int screenSpaceCenterY, float innerRadius, float outerRadius, float handleOffset, float flStartDeg, float flEndDeg, int segments, const Color& innerColor, const Color& outerColor )
{
	float zpos = surface()->GetZPos();

	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, white );
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLE_STRIP, 2 * segments );

	float flStartRad = DEG2RAD( flStartDeg );
	float flAngDelta = DEG2RAD( flEndDeg - flStartDeg );

	float oneOverSegments = 1.0f / (float)segments;
	float invDelta = flAngDelta * oneOverSegments;
	for ( int i = 0; i < segments; ++i )
	{
		float flRadians = flStartRad + (float)i * invDelta;
		float sa, ca;
		SinCos( flRadians, &sa, &ca );

		float x0 = screenSpaceCenterX + ( innerRadius * ca );
		float y0 = screenSpaceCenterY + ( innerRadius * sa );
		meshBuilder.Color4ubv( ( uchar* )&innerColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.Position3f( x0, y0, zpos );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();

		float flHandleRadians = (float)i * oneOverSegments * M_PI;
		float hsa = sin( flHandleRadians );
		float addpixel = (float)handleOffset * hsa;

		float x1 = screenSpaceCenterX + ( ( outerRadius + addpixel ) * ca );
		float y1 = screenSpaceCenterY + ( ( outerRadius + addpixel ) * sa );
		meshBuilder.Color4ubv( ( uchar* )&outerColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.Position3f( x1, y1, zpos );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
	}

	meshBuilder.End();
	pMesh->Draw();
}