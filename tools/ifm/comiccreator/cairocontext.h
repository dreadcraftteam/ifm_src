//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef CAIROCONTEXT_H
#define CAIROCONTEXT_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"
#include "vgui/ISurface.h"


#define LIBCAIRO_EXPORTS
#include <cairo.h>
#include <cairo-win32.h>

enum CairoContextRenderType_t
{
	RENDER_TO_PIXEL_SURFACE = 1,
	RENDER_TO_PIXEL_RGB24 = 2, 
	RENDER_TO_PIXEL_ALPHA_8 = 3
};

class CDmeComicPath;
class CCairoPangoLayout;

class CCairoContext 
{

public:

	CCairoContext( CairoContextRenderType_t renderType, int width, int height );
	CCairoContext( char *filenameOfPNG );
	~CCairoContext();

	bool HasCairoSurface();
	cairo_surface_t *GetCairoSurface();
	cairo_t *GetCairoContext();
	CairoContextRenderType_t RenderType();
	int GetWidth();
	int GetHeight();

	void SetOperator( cairo_operator_t aOperator );
	void SetFillRule( cairo_fill_rule_t fillrule );
	
	void SetColor( Color aColor );
	void SetColor( int r, int g, int b );
	void SetColor( int r, int g, int b, int a );
	void SetLineWidth( float aLineWidth );
	void SetFontFaceWithName( char *fontFaceName, bool isBold = false, bool isItalic = false );
	void SetFontSize( float fontSize );
	void SetDash( const double *dashes, int num_dashes, float offset );
	void ResetDash();

	void GetTextExtent( char *someText, float *width, float *height );

	void ClearRectangle( float x, float y, float w, float h );
	void ClipToRectangle( float x, float y, float w, float h );
	void Clip();
	void ResetClip();

	static cairo_surface_t *CreateImageSurface( cairo_format_t format, int width, int height );
	static cairo_surface_t *CreateImageSurfaceFromPNGFile( char *pFilename );

	static int GetImageSurfaceWidth( cairo_surface_t *surface );
	static int GetImageSurfaceHeight( cairo_surface_t *surface );
	int GetImageWidthOfSurface();
	int GetImageHeightOfSurface();	
	
	static unsigned char *GetImageSurfaceData( cairo_surface_t *surface );
	unsigned char *GetRawSurfaceData();

	static void WriteSurfaceToPNG( cairo_surface_t *surface, const char *aFilename);
	static void SurfaceDestroy( cairo_surface_t *surface );
	static void SurfaceMarkDirty( cairo_surface_t *surface );

	void SetSourceSurface( cairo_surface_t *surface, float originX, float originY );
	void MaskWithSurface( cairo_surface_t *surface, float x, float y );
	void MaskWithPattern( cairo_pattern_t *pattern );

	static cairo_pattern_t *CreatePatternForSurface( cairo_surface_t *surface );
	static void PatternDestroy( cairo_pattern_t *pattern );
	static void SetExtendForPattern( cairo_extend_t patternExtend, cairo_pattern_t *pattern );
	void SetPatternExtend( cairo_extend_t extend );
	static void MatrixInitScale( cairo_matrix_t *matrix, float scaleX, float scaleY );
	static void SetMatrixForPattern( cairo_matrix_t *matrix, cairo_pattern_t *pattern );
	void SetPatternAsSource( cairo_pattern_t *pattern ); 

	void Translate( float x, float y );
	void Scale( float x, float y );
	void Rotate( float angle );

	void NewPath( );
	void ClosePath( );
	void MoveTo( float x, float y );
	void LineTo( float x, float y );
	void CurveTo( float cx1, float cy1, float cx2, float cx3, float x, float y );

	void Rectangle( float x, float y, float w, float h );
	void Arc( float x, float y, float radius, float angle1, float angle2 );

	void RectangleWithInset( float x, float y, float w, float h, float inset);
	void SquareAroundXY( float x, float y, float size );
	void RoundedRectangle( float x, float y, float w, float h, float r );
	void PillRectangle( float x, float y, float w, float h, float pillWidth );
	
	void ArcAtPoint( float x, float y, float radius, float lineWidth, Color *fillColor, Color *strokeColor );
	void SquareAtPoint( float x, float y, float sideLength, float lineWidth, Color *fillColor, Color *strokeColor );
	void CenterMarkerAtXY( float x, float y, float size );

	void LineFromTo( float x1, float y1, float x2, float y2, float lineWidth = 2.0, Color *color = NULL );

	void Path( CDmeComicPath *path );

	void ShowText( char *someText );
	void ShowText( char *someText, float x, float y, char *fontName, float fontSize, bool isBold = false, bool isItalic = false);
	
	void Save();
	void Restore();
	void Stroke();
	void StrokePreserve();
	void Fill();
	void FillPreserve();
	void Paint();
	void PaintWithAlpha( int alpha );
	void PaintWithAlpha( float alpha );

	void StrokeExtents( float *x1, float *y1, float *x2, float *y2 );
	void FillExtents( float *x1, float *y1, float *x2, float *y2 );

	void PushGroup();
	void PushGroupWithColor();
	void PushGroupWithAlpha();
	void PushGroupWithColorAlpha();
	void PopGroupToSource();
	cairo_pattern_t *PopGroup();

	void PaintSurfaceOfContext( CCairoContext *sourceContext, 
		float sourceX, float sourceY , 
		float sourceWidth , float sourceHeight , 
		float destinationX , float destinationY , 
		float destinationWidth , float destinationHeight );
	
	void DrawOutlineForPath( CDmeComicPath *path, float lineWidth, Color *color );
	void DrawControlPointsForPath( CDmeComicPath *path, float lineWidth, float radius, Color *color, Color *selectedPointColor, Color *tailColor );

	bool RenderToVGUISurfaceUsingTextureID( vgui::ISurface *pSurface, 
		int pTextureID,
		int contextAreaX, 
		int contextAreaY,
		int contextAreaWidth,
		int contextAreaHeight);

	// internal usage
	void AddCairoPangoLayout( CCairoPangoLayout *cairoPangoLayout );
	void RemoveCairoPangoLayout( CCairoPangoLayout *cairoPangoLayout );

private:
	void SetCairoContext( cairo_t *cairoContext );

	vgui::Panel *m_Panel;
	cairo_surface_t *m_CairoSurface;
	cairo_t *m_CairoContext;
	CairoContextRenderType_t m_RenderType;
	int m_nWidth;
	int m_nHeight;
	
	bool m_bIsRendering;
	CUtlVector <CCairoPangoLayout *> m_PangoLayouts;
	
	unsigned char *m_RenderBufferRGBA;
	int m_nLastRenderedWidth;
	int m_nLastRenderedHeight;
};

#endif // CAIROCONTEXT_H
