//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "cairocontext.h"
#include "cairofontface.h"
#include "comicbooklogging.h"
#include "dmecomicpath.h"
#include "dmecomicpoint.h"
#include "dmecomicsettings.h"
#include "cairopangolayout.h"
#include <vgui/ISurface.h>
#include "datamodel/dmattributevar.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

CCairoContext::CCairoContext( CairoContextRenderType_t renderType, int width, int height )
{	
	m_RenderBufferRGBA = NULL;
	m_nLastRenderedWidth = 0;
	m_nLastRenderedHeight = 0;

	m_RenderType = renderType;
	m_nWidth = width;
	m_nHeight = height;

	m_bIsRendering = false;
	
	if( m_RenderType == RENDER_TO_PIXEL_SURFACE ) 
	{
		m_CairoSurface = cairo_image_surface_create ( CAIRO_FORMAT_ARGB32, width, height );	

	} 
	else if( m_RenderType == RENDER_TO_PIXEL_ALPHA_8 ) 
	{
		m_CairoSurface = cairo_image_surface_create ( CAIRO_FORMAT_A8, width, height );
	}
	else if( m_RenderType == RENDER_TO_PIXEL_RGB24)
	{
		m_CairoSurface = cairo_image_surface_create ( CAIRO_FORMAT_RGB24, width, height );
	}
		
	if(m_CairoSurface) 
	{
		SetCairoContext( cairo_create ( GetCairoSurface() ));
	}
}

CCairoContext::CCairoContext( char *filenameOfPNG )
{
	m_RenderBufferRGBA = NULL;
	m_nLastRenderedWidth = 0;
	m_nLastRenderedHeight = 0;
	m_RenderType = RENDER_TO_PIXEL_SURFACE;

	char pImageFileName[MAX_PATH];
	V_snprintf( pImageFileName, sizeof(pImageFileName), "%s", filenameOfPNG );
	m_CairoSurface = CCairoContext::CreateImageSurfaceFromPNGFile(pImageFileName);

	if( m_CairoSurface )
	{
		m_nWidth = GetImageSurfaceWidth( m_CairoSurface );
		m_nHeight = GetImageSurfaceHeight( m_CairoSurface );

		SetCairoContext( cairo_create ( GetCairoSurface() ));
	}
	m_bIsRendering = false;
	m_CairoContext = NULL;
}

CCairoContext::~CCairoContext()
{
	// SLA: there was a problem with cairo_destroy at some time, so therefore 
	// the heapchk calls. 
	g_pMemAlloc->heapchk();
	while( m_PangoLayouts.Count() > 0 )
	{
		m_PangoLayouts.Element(0)->SetCairoContext( NULL );
	}
	m_PangoLayouts.PurgeAndDeleteElements();

	g_pMemAlloc->heapchk();
	cairo_surface_destroy ( GetCairoSurface() ), m_CairoSurface = NULL;

	g_pMemAlloc->heapchk();
	cairo_destroy ( GetCairoContext( )), m_CairoContext = NULL;

	g_pMemAlloc->heapchk();
	if( m_RenderBufferRGBA )
	{
		delete[ ] m_RenderBufferRGBA, m_RenderBufferRGBA = NULL;
	}
	g_pMemAlloc->heapchk();
}

//-----------------------------------------------------------------------------

void CCairoContext::AddCairoPangoLayout( CCairoPangoLayout *cairoPangoLayout )
{
	m_PangoLayouts.FindAndRemove( cairoPangoLayout ); // to ensure, that its only there once
	m_PangoLayouts.AddToTail( cairoPangoLayout );
}

void CCairoContext::RemoveCairoPangoLayout( CCairoPangoLayout *cairoPangoLayout )
{
	m_PangoLayouts.FindAndRemove( cairoPangoLayout );
}

// -----------------------------------------------------------------------------

bool CCairoContext::HasCairoSurface()
{
	return m_CairoSurface != NULL;
}

cairo_surface_t *CCairoContext::GetCairoSurface()
{
	return m_CairoSurface;
}

cairo_t *CCairoContext::GetCairoContext()
{
	return m_CairoContext;
}

void CCairoContext::SetCairoContext( cairo_t *cairoContext )
{
	m_CairoContext = cairoContext;
}


CairoContextRenderType_t CCairoContext::RenderType()
{
	return m_RenderType;
}

int CCairoContext::GetWidth()
{
	return m_nWidth;
}

int CCairoContext::GetHeight()
{
	return m_nHeight;
}

//-----------------------------------------------------------------------------

void CCairoContext::SetOperator( cairo_operator_t aOperator ) 
{
	cairo_set_operator ( m_CairoContext, aOperator );
}

void CCairoContext::SetFillRule( cairo_fill_rule_t fillrule )
{
	cairo_set_fill_rule( m_CairoContext, fillrule );
}

//------------------------------------------------------------------------------

void CCairoContext::SetColor( Color aColor )
{
	SetColor( aColor.r(), aColor.g(), aColor.b(), aColor.a( ));
}

void CCairoContext::SetColor( int r, int g, int b )
{
	SetColor( r, g, b, 255 );
}

void CCairoContext::SetColor( int r, int g, int b, int a )
{
	cairo_set_source_rgba ( m_CairoContext, 
		r / 255.0,
		g / 255.0,
		b / 255.0,
		a / 255.0 );
}

void CCairoContext::SetLineWidth( float aLineWidth )
{
	cairo_set_line_width( m_CairoContext, aLineWidth );
}

void CCairoContext::SetFontFaceWithName( char *fontFaceName, bool isBold, bool isItalic )
{
	cairo_font_face_t *currentFontFace = CCairoFontFace::GetFontFace( fontFaceName, isBold, isItalic );
	if( currentFontFace ) 
	{
		cairo_set_font_face( m_CairoContext, currentFontFace );
	} 
	else 
	{
		// cairo_select_font_face ( cr, "serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD );
		DebugLog( "ERROR: Font %s not found", fontFaceName );
	}
}

void CCairoContext::SetFontSize( float fontSize )
{
	cairo_set_font_size ( m_CairoContext, fontSize );
}

void CCairoContext::SetDash( const double *dashes, int num_dashes, float offset )
{
	cairo_set_dash ( m_CairoContext, dashes, num_dashes, offset );
}

void CCairoContext::ResetDash()
{
	cairo_set_dash( m_CairoContext, NULL, 0, 0 );
}

//-----------------------------------------------------------------------------

void CCairoContext::GetTextExtent( char *someText, float *width, float *height )
{
	cairo_text_extents_t extents;
	cairo_text_extents( m_CairoContext, someText, &extents );
	*width = extents.width;
	*height = extents.height;
}


//-----------------------------------------------------------------------------

void CCairoContext::ClearRectangle( float x, float y, float w, float h )
{
	Save();
	Rectangle( x, y, w, h );
	SetOperator( CAIRO_OPERATOR_CLEAR );
	Paint();
	Restore();
}


void CCairoContext::ClipToRectangle( float x, float y, float w, float h )
{
	cairo_rectangle( m_CairoContext, x, y, w, h );
	cairo_clip( m_CairoContext );
}

void CCairoContext::Clip()
{
	cairo_clip( m_CairoContext );
}

void CCairoContext::ResetClip()
{
	cairo_reset_clip( m_CairoContext );
}

//-----------------------------------------------------------------------------

cairo_surface_t *CCairoContext::CreateImageSurface( cairo_format_t format, int width, int height )
{
	return cairo_image_surface_create( format, width, height );
}

cairo_surface_t *CCairoContext::CreateImageSurfaceFromPNGFile( char *pFilename )
{
	return cairo_image_surface_create_from_png( pFilename );
}

int CCairoContext::GetImageSurfaceWidth( cairo_surface_t *surface )
{
	return cairo_image_surface_get_width( surface );
}

int CCairoContext::GetImageSurfaceHeight( cairo_surface_t *surface )
{
	return cairo_image_surface_get_height( surface );
}

int CCairoContext::GetImageWidthOfSurface()
{
	return GetImageSurfaceWidth( GetCairoSurface() );
}

int CCairoContext::GetImageHeightOfSurface()
{
	return GetImageSurfaceHeight( GetCairoSurface() );
}

unsigned char *CCairoContext::GetImageSurfaceData( cairo_surface_t *surface )
{
	return cairo_image_surface_get_data( surface );
}

unsigned char *CCairoContext::GetRawSurfaceData()
{
	return GetImageSurfaceData( m_CairoSurface );
}

void CCairoContext::WriteSurfaceToPNG( cairo_surface_t *surface, const char *aFilename)
{
	cairo_surface_write_to_png ( surface, aFilename );
}

void CCairoContext::SurfaceDestroy( cairo_surface_t *surface )
{
	cairo_surface_destroy( surface );
}

void CCairoContext::SurfaceMarkDirty( cairo_surface_t *surface )
{
	cairo_surface_mark_dirty( surface );
}

//-----------------------------------------------------------------------------

void CCairoContext::SetSourceSurface( cairo_surface_t *surface, float originX, float originY )
{
	cairo_set_source_surface( m_CairoContext, surface, originX, originY );
}

void CCairoContext::MaskWithSurface( cairo_surface_t *surface, float x, float y )
{
	cairo_mask_surface( m_CairoContext, surface , 0.0, 0.0 );
}

void CCairoContext::MaskWithPattern( cairo_pattern_t *pattern )
{
	cairo_mask( m_CairoContext, pattern );
}

void CCairoContext::SetPatternExtend( cairo_extend_t extend ) 
{
	cairo_pattern_set_extend( cairo_get_source( m_CairoContext ), extend );
}

//-----------------------------------------------------------------------------

cairo_pattern_t *CCairoContext::CreatePatternForSurface( cairo_surface_t *surface )
{
	return cairo_pattern_create_for_surface( surface );
}

void CCairoContext::PatternDestroy( cairo_pattern_t *pattern )
{
	cairo_pattern_destroy( pattern );
}

void CCairoContext::SetExtendForPattern( cairo_extend_t patternExtend, cairo_pattern_t *pattern )
{
	cairo_pattern_set_extend( pattern, patternExtend );
}

void CCairoContext::MatrixInitScale( cairo_matrix_t *matrix, float scaleX, float scaleY )
{
	cairo_matrix_init_scale( matrix, scaleX, scaleY );
}

void CCairoContext::SetMatrixForPattern( cairo_matrix_t *matrix, cairo_pattern_t *pattern )
{
	cairo_pattern_set_matrix( pattern, matrix );
}

void CCairoContext::SetPatternAsSource( cairo_pattern_t *pattern )
{
	cairo_set_source( m_CairoContext, pattern );
}


//-----------------------------------------------------------------------------

void CCairoContext::Translate( float x, float y )
{
	cairo_translate( m_CairoContext, x, y );
}

void CCairoContext::Scale( float x, float y )
{
	cairo_scale( m_CairoContext, x, y );
}

void CCairoContext::Rotate( float angle )
{
	cairo_rotate( m_CairoContext, angle );
}

//-----------------------------------------------------------------------------

void CCairoContext::NewPath( )
{
	cairo_new_path( m_CairoContext );
}

void CCairoContext::ClosePath( )
{
	cairo_close_path( m_CairoContext );
}

void CCairoContext::MoveTo( float x, float y )
{
	cairo_move_to ( m_CairoContext, x, y );
}

void CCairoContext::LineTo( float x, float y )
{
	cairo_line_to( m_CairoContext, x, y );
}

void CCairoContext::LineFromTo( float x1, float y1, float x2, float y2, float lineWidth , Color *color )
{
	SetLineWidth( lineWidth );
	if( color )
	{
		SetColor( *color );
	} 
	NewPath();
	MoveTo ( x1, y1);
	LineTo( x2, y2);
	Stroke();
}


void CCairoContext::CurveTo( float cx1, float cy1, float cx2, float cy2, float x, float y )
{
	cairo_curve_to( m_CairoContext, cx1, cy1, cx2, cy2, x, y );
}

void CCairoContext::Rectangle( float x, float y, float w, float h )
{
	// cairo_new_path( m_CairoContext );
	cairo_rectangle( m_CairoContext, x, y, w, h );
}

void CCairoContext::Arc( float x, float y, float radius, float angle1, float angle2 )
{
	cairo_arc ( m_CairoContext, x, y, radius, angle1, angle2 );
}

void CCairoContext::RectangleWithInset( float x, float y, float w, float h, float inset )
{
	cairo_rectangle( m_CairoContext, 
		x + inset, 
		y + inset, 
		w - (inset * 2.0), 
		h - (inset * 2.0) );
}

void CCairoContext::SquareAroundXY( float x, float y, float size )
{
	cairo_rectangle( m_CairoContext, 
		x - size * 0.5, 
		y - size * 0.5, 
		size, size );
}

void CCairoContext::RoundedRectangle( float x, float y, float w, float h, float r )
{
	//  A****BQ
	// H      C
	// *      *
	// G      D
	//  F****E
	cairo_new_path( m_CairoContext );
	cairo_move_to( m_CairoContext, x+r, y );                     // Move to A
	cairo_line_to( m_CairoContext, x+w-r,y );                    // Straight line to B
	cairo_curve_to( m_CairoContext, x+w,y,x+w,y,x+w,y+r );       // Curve to C, Control points are both at Q
	cairo_line_to( m_CairoContext, x+w,y+h-r );                  // Move to D
	cairo_curve_to( m_CairoContext, x+w,y+h,x+w,y+h,x+w-r,y+h ); // Curve to E
	cairo_line_to( m_CairoContext, x+r,y+h );                    // Line to F
	cairo_curve_to( m_CairoContext, x,y+h,x,y+h,x,y+h-r );       // Curve to G
	cairo_line_to( m_CairoContext,x,y+r );                       // Line to H
	cairo_curve_to( m_CairoContext, x,y,x,y,x+r,y );             // Curve to A
}

void CCairoContext::PillRectangle( float x, float y, float w, float h, float pillWidth )
{
	// arcsegment calculations
	float arcRadius = ((4 * pillWidth * pillWidth) + h * h) / ( 8 * pillWidth);
	cairo_new_path( m_CairoContext );
	cairo_move_to( m_CairoContext, x+pillWidth, y );
	cairo_line_to( m_CairoContext, x + w - pillWidth, y );
	cairo_move_to( m_CairoContext, x + w - pillWidth, y );
	cairo_arc( m_CairoContext, x + w - arcRadius, y + ( h * 0.5), arcRadius, M_PI * -0.5 , M_PI * 0.5 );
	cairo_line_to( m_CairoContext, x + w - pillWidth , y + h );
	cairo_line_to( m_CairoContext, x+pillWidth, y + h );
	cairo_arc( m_CairoContext, x + arcRadius, y + ( h * 0.5), arcRadius, M_PI * 0.5, M_PI * 3.0 / 2.0 );
	cairo_line_to( m_CairoContext, x+pillWidth, y );

}

void CCairoContext::ArcAtPoint( float x, float y, float radius, float lineWidth, Color *fillColor, Color *strokeColor )
{
	if( fillColor || strokeColor )
	{
		NewPath( );
		SetLineWidth( lineWidth );
		Arc( x, y, radius , 0, 2 * M_PI );
		if( fillColor )
		{
			SetColor( *fillColor );
			FillPreserve();
		}
		if( strokeColor )
		{
			SetColor( *strokeColor );
			Stroke();
		}
	}
}

void CCairoContext::SquareAtPoint( float x, float y, float sideLength, float lineWidth, Color *fillColor, Color *strokeColor )
{
	if( fillColor || strokeColor )
	{
		NewPath( );
		SetLineWidth( lineWidth );
		Rectangle( x - ( sideLength * 0.5), y - (sideLength * 0.5), sideLength, sideLength );
		if( fillColor )
		{
			SetColor( *fillColor );
			FillPreserve();
		}
		if( strokeColor )
		{
			SetColor( *strokeColor );
			Stroke();
		}
	}
}

void CCairoContext::CenterMarkerAtXY( float x, float y, float size )
{
	float halfSize = size * 0.5;

	NewPath();
	MoveTo( x - halfSize, y - halfSize );
	LineTo( x + halfSize, y + halfSize );
	MoveTo( x + halfSize, y - halfSize );
	LineTo( x - halfSize, y + halfSize );
}

//------------------------------------------------------------------------------

void CCairoContext::Path( CDmeComicPath *path )
{
	NewPath( );

	int pointsCount = path->GetPoints().Count();
	if( pointsCount > 0 ) 
	{
		for( int i=0; i < pointsCount; i++ ) 
		{
			CDmeComicPoint *currentPoint = path->GetPoints()[i];
			int currentType = currentPoint->GetType();
			if( currentType == MOVE_TO ) 
			{
				cairo_move_to( m_CairoContext, currentPoint->GetX(), currentPoint->GetY() );
			} 
			else if( currentType == LINE_TO ) 
			{
				cairo_line_to( m_CairoContext, currentPoint->GetX(), currentPoint->GetY() );
			} 
			else if( currentType == CURVE_TO ) 
			{
				if( i == 0 )
				{
					// specialty of cairo: if no current point, that it implies a move_to(x1, y1)
					// but we need something different:
					CDmeComicPoint *lastPoint = path->GetLastPoint();
					if( lastPoint )
					{
						cairo_move_to( m_CairoContext, lastPoint->GetX(), lastPoint->GetY() );
					}
				}
				cairo_curve_to( m_CairoContext, 
					currentPoint->GetX1(), currentPoint->GetY1(), 
					currentPoint->GetX2(), currentPoint->GetY2(),
					currentPoint->GetX3(), currentPoint->GetY3() );
			} 
		}
		if( path->GetClosePath() )
		{
			cairo_close_path( m_CairoContext );
		}
	}
}

//-----------------------------------------------------------------------------

void CCairoContext::ShowText( char *someText )
{
	cairo_show_text ( m_CairoContext, someText );
}

void CCairoContext::ShowText( char *someText, float x, float y, char *fontName, float fontSize, 
							  bool isBold, bool isItalic )
{
	SetFontFaceWithName( fontName );
	SetFontSize( fontSize );
	MoveTo( x, y );
	ShowText( someText );
}

//-----------------------------------------------------------------------------

void CCairoContext::Save()
{
	cairo_save( m_CairoContext );
}

void CCairoContext::Restore()
{
	cairo_restore( m_CairoContext );
}

void CCairoContext::Stroke()
{
	cairo_stroke( m_CairoContext );
}

void CCairoContext::StrokePreserve()
{
	cairo_stroke_preserve( m_CairoContext );
}

void CCairoContext::Fill()
{
	cairo_fill( m_CairoContext );
}

void CCairoContext::FillPreserve()
{
	cairo_fill_preserve( m_CairoContext );
}

void CCairoContext::Paint()
{
	cairo_paint( m_CairoContext );
}

void CCairoContext::PaintWithAlpha( int alpha)
{
	PaintWithAlpha( (float)alpha / 255 );
}

void CCairoContext::PaintWithAlpha( float alpha)
{
	cairo_paint_with_alpha( m_CairoContext, alpha );
}

void CCairoContext::StrokeExtents( float *x1, float *y1, float *x2, float *y2 )
{
	double xx1, yy1, xx2, yy2;
	cairo_stroke_extents ( m_CairoContext, &xx1, &yy1, &xx2, &yy2 );
	*x1 = xx1;
	*y1 = yy1;
	*x2 = xx2;
	*y2 = yy2;
}

void CCairoContext::FillExtents( float *x1, float *y1, float *x2, float *y2 )
{
	double xx1, yy1, xx2, yy2;
	cairo_fill_extents ( m_CairoContext, &xx1, &yy1, &xx2, &yy2 );
	*x1 = xx1;
	*y1 = yy1;
	*x2 = xx2;
	*y2 = yy2;
}

//-----------------------------------------------------------------------------

void CCairoContext::PushGroup()
{
	cairo_push_group( m_CairoContext );
}

void CCairoContext::PushGroupWithColor()
{
	cairo_push_group_with_content( m_CairoContext, CAIRO_CONTENT_COLOR );
}

void CCairoContext::PushGroupWithAlpha()
{
	cairo_push_group_with_content( m_CairoContext, CAIRO_CONTENT_ALPHA );
}

void CCairoContext::PushGroupWithColorAlpha()
{
	cairo_push_group_with_content( m_CairoContext, CAIRO_CONTENT_COLOR_ALPHA );
}

void CCairoContext::PopGroupToSource()
{
	cairo_pop_group_to_source( m_CairoContext );
}

cairo_pattern_t *CCairoContext::PopGroup()
{
	return cairo_pop_group( m_CairoContext );
}

//------------------------------------------------------------------------------

void CCairoContext::PaintSurfaceOfContext( CCairoContext *sourceContext,  
  										   float sourceX, float sourceY, 
										   float sourceWidth, float sourceHeight, 
										   float destinationX, float destinationY,
										   float destinationWidth, float destinationHeight
										   )
{
	// DebugLog( "Source %.3f/%.3f %.3f/%.3f", sourceX, sourceY, sourceWidth, sourceHeight );
	// DebugLog( "Destin %.3f/%.3f %.3f/%.3f", destinationX, destinationY, destinationWidth, destinationHeight );
	Save();
	NewPath();
	Translate( destinationX, destinationY );
	Rectangle( 0, 0, destinationWidth, destinationHeight );
	Scale( destinationWidth / sourceWidth, destinationHeight / sourceHeight );
	SetSourceSurface( sourceContext->GetCairoSurface(), -sourceX, -sourceY );
	Fill();
	Restore();
}

//-----------------------------------------------------------------------------
// draw the outline
void CCairoContext::DrawOutlineForPath( CDmeComicPath *path, float lineWidth, Color *color )
{
	this->SetColor( *color );
	this->SetLineWidth( lineWidth );
	this->Path( path );
	this->Stroke();
}

void CCairoContext::DrawControlPointsForPath( CDmeComicPath *path, float lineWidth, float radius, Color *color, Color *selectedPointColor, Color *tailColor )
{
	Color whiteColor =  Color( 255, 255, 255, 255 );
	Color *controlPointFillColor;

	int pointsCount = path->GetPoints().Count();
	if( pointsCount > 0 ) 
	{
		for( int i=0; i < pointsCount; i++ ) 
		{
			CDmeComicPoint *currentPoint = path->GetPoints()[i];
			int currentType = currentPoint->GetType();
			bool isSelectedPoint = ( currentPoint == path->GetSelectedPoint() );
			Color *fillColor =  isSelectedPoint ? selectedPointColor : &whiteColor;

			if( currentPoint->GetIsTailPoint() )
			{
				this->ArcAtPoint( currentPoint->GetX(), currentPoint->GetY(), radius * 2, lineWidth, NULL, tailColor);	
			}

			if( currentType == MOVE_TO )
			{
				this->SquareAtPoint( currentPoint->GetX(), currentPoint->GetY(), radius * 2.0, lineWidth, fillColor, color);
			}
			else if( currentType == LINE_TO ) 
			{
				this->ArcAtPoint( currentPoint->GetX(), currentPoint->GetY(), radius , lineWidth, fillColor, color);
			} 
			else if( currentType == CURVE_TO ) 
			{
				if( isSelectedPoint ) 
				{
					ComicCurvePointType_t selectedCurvePointType = path->GetSelectedCurvePointType();
					CDmeComicPoint *previousPoint = path->GetPointBeforePoint( currentPoint );

					this->LineFromTo(currentPoint->GetX1(), currentPoint->GetY1(), previousPoint->GetX3(), previousPoint->GetY3(), lineWidth, fillColor);
					this->ArcAtPoint( previousPoint->GetX3(), previousPoint->GetY3(), radius, lineWidth, fillColor, color);

					controlPointFillColor = (selectedCurvePointType == CurvePoint_1) ? fillColor : &whiteColor;
					this->ArcAtPoint( currentPoint->GetX1(), currentPoint->GetY1(), radius, lineWidth, controlPointFillColor, fillColor);

					this->LineFromTo(currentPoint->GetX2(), currentPoint->GetY2(), currentPoint->GetX3(), currentPoint->GetY3(), lineWidth, fillColor);
					controlPointFillColor = (selectedCurvePointType == CurvePoint_2) ? fillColor : &whiteColor;
					this->ArcAtPoint( currentPoint->GetX2(), currentPoint->GetY2(), radius, lineWidth, controlPointFillColor, fillColor);
				}
				this->ArcAtPoint( currentPoint->GetX3(), currentPoint->GetY3(), radius, lineWidth, fillColor, color);	
			} 
		}
	}
}

//-----------------------------------------------------------------------------

bool CCairoContext::RenderToVGUISurfaceUsingTextureID( vgui::ISurface *aSurface, 
													   int aTextureID, 
													   int contextAreaX, 
													   int contextAreaY,
													   int contextAreaWidth,
													   int contextAreaHeight)
{
	if( m_bIsRendering ) 
	{
		DebugLog( "Tried to render, while rendering" );
		return false;
	} 
	
	if( RenderType() == RENDER_TO_PIXEL_SURFACE ) 
	{
		m_bIsRendering = true;
		int contextWidth = GetWidth();
		int	contextHeight = GetHeight();

		int surfaceStride = cairo_image_surface_get_stride( GetCairoSurface() );

		if( m_nLastRenderedWidth != contextWidth || m_nLastRenderedHeight != contextHeight )
		{
			if( m_RenderBufferRGBA )
			{
				delete [ ] m_RenderBufferRGBA, m_RenderBufferRGBA = NULL;
			}
			m_RenderBufferRGBA = new unsigned char[contextWidth * contextHeight * 4];
			
			int currentRGBA = 0;
			int currentIndex;
			for( int y=0; y < contextHeight; y++ )
			{
				for( int x=0; x < contextWidth; x++ )
				{
					currentIndex = x * 4 + y  * surfaceStride;
					m_RenderBufferRGBA[currentRGBA++] = 255;
					m_RenderBufferRGBA[currentRGBA++] = 255;
					m_RenderBufferRGBA[currentRGBA++] = 0;
					m_RenderBufferRGBA[currentRGBA++] = 255;
				}
				currentRGBA = y * contextWidth * 4;
			}
			m_nLastRenderedWidth = contextWidth;
			m_nLastRenderedHeight = contextHeight;
		}

		unsigned char *bufferARGB = cairo_image_surface_get_data( GetCairoSurface() );
		
		int currentRGBA = 0;
		int currentIndex = 0;

		// always draw in the upper left
		for( int y=0; y < contextAreaHeight; y++ )
		{
			for( int x=0; x < contextAreaWidth; x++ )
			{
				currentIndex = (contextAreaX + x) * 4 + (y + contextAreaY) * surfaceStride;
				m_RenderBufferRGBA[currentRGBA++] = bufferARGB[currentIndex+2];
				m_RenderBufferRGBA[currentRGBA++] = bufferARGB[currentIndex+1];
				m_RenderBufferRGBA[currentRGBA++] = bufferARGB[currentIndex];
				m_RenderBufferRGBA[currentRGBA++] = bufferARGB[currentIndex+3];
			}
			currentRGBA = y * contextWidth * 4;
		}
			
		// drawing using vgui::surface()->DrawSetTextureRGBAEx does not help, because it is 
		// 'ignoring' the pixelformat in our case;
		aSurface->DrawSetTextureRGBA( aTextureID, m_RenderBufferRGBA, contextWidth, contextHeight);
		m_bIsRendering = false;
		return true;
	}

	return false;
}