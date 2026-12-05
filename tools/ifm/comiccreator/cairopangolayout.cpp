//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "cairopangolayout.h"
#include "cairocontext.h"
#include "dmecomictextbox.h"
#include "dmecomicpath.h"
#include "comicbooklogging.h"
#include "comicalignment.h"
#include "comicvguihelper.h"
#include <glib.h>
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//=============================================================================
/*
Pango thoughts:
- fontmap == pango_cairo_font_map_get_default ?
- for a list of font faces look at: pango_font_map_list_families
- for text possibilities see: http://library.gnome.org/devel/pango/unstable/PangoMarkupFormat.html
*/
//=============================================================================

CCairoPangoLayout::CCairoPangoLayout( CCairoContext *cairoContext )
{	
	m_DefaultFontFaceName.Set( "UnknownFont" );
	m_flDefaultFontSize = 0.0;

	m_CairoContext = NULL;
	m_PangoLayout = NULL;
	m_PangoFontDescription = NULL;
	m_UTF8MarkupText = NULL;
	m_bDisplayEllipsizedMarker = false;

	SetCairoContext( cairoContext );
	SetEllipsizeAtEnd( false );
	SetAlignment( Left_HorizontalAlignment );
}

CCairoPangoLayout::~CCairoPangoLayout()
{
	DebugLog( "" );
	SetCairoContext( NULL );
	SetMarkupText( NULL );
}

// -----------------------------------------------------------------------------

void CCairoPangoLayout::SetCairoContext( CCairoContext *cairoContext )
{
	if(cairoContext == NULL || cairoContext != m_CairoContext)
	{
		if( m_PangoLayout )
		{
			pango_layout_set_font_description( m_PangoLayout, NULL );
			g_object_unref( m_PangoLayout), m_PangoLayout = NULL;
		}
		if( m_PangoFontDescription )
		{
			pango_font_description_free( m_PangoFontDescription ) , m_PangoFontDescription = NULL;
		}
		if( m_CairoContext )
		{
			m_CairoContext->RemoveCairoPangoLayout( this );
		}
		m_CairoContext = cairoContext;
		if( m_CairoContext != NULL )
		{
			m_PangoLayout = pango_cairo_create_layout( m_CairoContext->GetCairoContext() );
			m_CairoContext->AddCairoPangoLayout( this );
		}
	}
}

CCairoContext *CCairoPangoLayout::GetCairoContext()
{
	return m_CairoContext;
}

PangoLayout *CCairoPangoLayout::GetPangoLayout()
{
	return m_PangoLayout;
}

void CCairoPangoLayout::SetMarkupText( char *markupTextInUTF8 )
{
	if( m_PangoLayout )
	{
		pango_layout_set_markup( m_PangoLayout, markupTextInUTF8, -1 );
	}
}

const char *CCairoPangoLayout::GetDefaultFontFaceName()
{
	return m_DefaultFontFaceName.Get();
}

float CCairoPangoLayout::GetDefaultFontSize()
{
	return m_flDefaultFontSize;
}

void CCairoPangoLayout::SetDefaultFontFaceNameAndSize( const char *fontFaceName, float fontSize )
{
	if( m_PangoLayout 
		&& (m_DefaultFontFaceName != fontFaceName || fabs(m_flDefaultFontSize - fontSize) > 0.1 ))
	{
		if( m_PangoFontDescription != NULL)
		{
			pango_layout_set_font_description( m_PangoLayout, NULL );
			pango_font_description_free( m_PangoFontDescription );
		}
		m_PangoFontDescription = pango_font_description_new();
		pango_font_description_set_family( m_PangoFontDescription, fontFaceName );
		pango_font_description_set_size( m_PangoFontDescription, fontSize * 1024);
		pango_layout_set_font_description( m_PangoLayout, m_PangoFontDescription);
		
		m_DefaultFontFaceName.Set( fontFaceName );
		m_flDefaultFontSize = fontSize;

	}
}

void CCairoPangoLayout::SetPixelWidth( float pixelWidth )
{
	if( m_PangoLayout )
	{
		int layoutWidth = pango_units_from_double( pixelWidth );
		pango_layout_set_width( m_PangoLayout, layoutWidth );
	}
}

void CCairoPangoLayout::SetDisplayEllipsizedMarker( bool displayEllipsizedMarker)
{
	m_bDisplayEllipsizedMarker = displayEllipsizedMarker;
}


void CCairoPangoLayout::SetEllipsizeAtEnd( bool shouldEllipsizeAtEnd )
{
	if( m_PangoLayout )
	{
		if( shouldEllipsizeAtEnd )
		{
			pango_layout_set_ellipsize( m_PangoLayout, PANGO_ELLIPSIZE_END );
		} 
		else
		{
			pango_layout_set_ellipsize( m_PangoLayout, PANGO_ELLIPSIZE_NONE );
		}
	}
}

void CCairoPangoLayout::SetAlignment( int alignment )
{
	if( m_PangoLayout )
	{
		if( alignment == Justified_HorizontalAlignment )
		{
			pango_layout_set_justify( m_PangoLayout, true );
		} 
		else
		{
			pango_layout_set_justify( m_PangoLayout, false );
			if( alignment == Left_HorizontalAlignment )
			{
				pango_layout_set_alignment( m_PangoLayout, PANGO_ALIGN_LEFT );
			}
			else if( alignment == Center_HorizontalAlignment )
			{
				pango_layout_set_alignment( m_PangoLayout, PANGO_ALIGN_CENTER );
			}
			else if( alignment == Right_HorizontalAlignment )
			{
				pango_layout_set_alignment( m_PangoLayout, PANGO_ALIGN_RIGHT );
			}
		}
	}
}

void CCairoPangoLayout::SetWrapMode( int wrapMode )
{
	if( m_PangoLayout )
	{
		if( wrapMode == WrapMode_Word )
		{
			pango_layout_set_wrap( m_PangoLayout, PANGO_WRAP_WORD );
		}
		else if( wrapMode == WrapMode_Char )
		{
			pango_layout_set_wrap( m_PangoLayout, PANGO_WRAP_CHAR );
		}
		else if( wrapMode == WrapMode_WordChar )
		{
			pango_layout_set_wrap( m_PangoLayout, PANGO_WRAP_WORD_CHAR );
		}
	}
}

//-----------------------------------------------------------------------------

void CCairoPangoLayout::GetPangoIndicesOfLine( int line, int *start, int *length )
{
	PangoLayoutLine *pangoLayoutLine = pango_layout_get_line_readonly( m_PangoLayout, line );
	*start = pangoLayoutLine->start_index;
	*length = pangoLayoutLine->length;
}

//-----------------------------------------------------------------------------

int CCairoPangoLayout::GetTotalLineCount( )
{
	return pango_layout_get_line_count( m_PangoLayout );
}

int CCairoPangoLayout::GetLineOfPangoIndex( int index )
{
	int line, localPangoX;

	pango_layout_index_to_line_x( m_PangoLayout, index, 0, &line, &localPangoX );

	return line;
}

int CCairoPangoLayout::GetPangoIndexForLineRelativeToIndex( int index, bool isAbove)
{
	PangoRectangle strongCursorRectangle;
	PangoRectangle newGraphemRectangle;
	const char *pangoText = pango_layout_get_text( m_PangoLayout );
	int textCharLength = V_strlen( pangoText );

	pango_layout_get_cursor_pos( m_PangoLayout, index, &strongCursorRectangle, NULL); 
	int lineX = strongCursorRectangle.x;
	int delta = isAbove ? -1 : strongCursorRectangle.height + 1; // is 1 enough ?
	int lineY = strongCursorRectangle.y + delta; 
	int newIndex, newTrailing;
	pango_layout_xy_to_index( m_PangoLayout, lineX, lineY, &newIndex, &newTrailing );
	
	pango_layout_index_to_pos( m_PangoLayout, newIndex, &newGraphemRectangle);
	
	if( strongCursorRectangle.x > newGraphemRectangle.x + (newGraphemRectangle.width / 2))
	{ 
		if( newIndex + 1 < textCharLength )
		{
			int newIndexLine, newIndexLinePlusOne, localPangoX;
			pango_layout_index_to_line_x( m_PangoLayout, newIndex, 0, &newIndexLine, &localPangoX);
			pango_layout_index_to_line_x( m_PangoLayout, newIndex + 1, 0, &newIndexLinePlusOne, &localPangoX);
			if( newIndexLine == newIndexLinePlusOne )
			{
				newIndex = newIndex + 1;
			}
		}
	}
	return newIndex;
}


void CCairoPangoLayout::GetPangoIndexForPixelXY( CDmeComicTextBox *textBox, 
	 										     float pixelX, 
												 float pixelY,
												 int *index,
												 int *trailing,
												 bool *isInside)
{
	float originX, originY;
	GetLayoutOrigin( textBox, &originX, &originY );
	float realPixelX = pixelX - originX;
	float realPixelY = pixelY - originY;

	int isInsideText = pango_layout_xy_to_index( 
		m_PangoLayout, 
		pango_units_from_double( realPixelX ), 
		pango_units_from_double( realPixelY ), 
		index, 
		trailing);
	*isInside = (isInsideText != 0);
}

//-----------------------------------------------------------------------------

void CCairoPangoLayout::UpdateLayout( CDmeComicTextBox *textBox )
{
	float textBoxWidth = textBox->GetPath()->GetWidth();

	pango_layout_set_width( m_PangoLayout, pango_units_from_double( textBoxWidth ) );
	SetWrapMode( WrapMode_WordChar );
	SetAlignment( textBox->GetHorizontalAlignment() );

	pango_cairo_update_layout( m_CairoContext->GetCairoContext(), m_PangoLayout );
}

//-----------------------------------------------------------------------------

void CCairoPangoLayout::GetLayoutOrigin( CDmeComicTextBox *textBox, float *x, float *y )
{
	CDmeComicPoint *originPoint = textBox->GetPath()->GetOriginPoint();

	*x = originPoint->GetX();

	int verticalAlignment = textBox->GetVerticalAlignment();
	float textBoxHeight = textBox->GetPath()->GetHeight();

	if( verticalAlignment == Middle_VerticalAlignment )
	{
		PangoRectangle logicalRect;
		pango_layout_get_pixel_extents ( m_PangoLayout, NULL, &logicalRect );	
		*y = originPoint->GetY() + textBoxHeight * 0.5 - (float)logicalRect.height * 0.5;
	}
	else if( verticalAlignment == Bottom_VerticalAlignment )
	{
		PangoRectangle logicalRect;
		pango_layout_get_pixel_extents ( m_PangoLayout, NULL, &logicalRect );	
		*y = originPoint->GetY() + textBoxHeight - (float)logicalRect.height;
	}
	else
	{
		*y = originPoint->GetY();
	}
}

void CCairoPangoLayout::PaintLayout( CDmeComicTextBox *textbox )
{
	int maxlineCount = GetTotalLineCount() ;

	// draw always line by line instead of whole layout via pango_cairo_show_layout
	// and clipping
	float originX, originY;
	GetLayoutOrigin( textbox, &originX, &originY );
	PangoLayoutLine *pangoLayoutLine = NULL;	
	int counter = 0;
	float currentBaseline;
	PangoRectangle currentLineRect;

	PangoLayoutIter *iter = pango_layout_get_iter( m_PangoLayout );
	do 
	{
		if( counter >= maxlineCount )
		{
			break;
		} 
		else
		{
			pangoLayoutLine = pango_layout_iter_get_line_readonly( iter );
			currentBaseline = pango_units_to_double( pango_layout_iter_get_baseline( iter ) );
			pango_layout_iter_get_line_extents( iter, NULL, &currentLineRect );
			m_CairoContext->MoveTo ( 
				originX + pango_units_to_double( currentLineRect.x ), 
				originY + currentBaseline );
			pango_cairo_show_layout_line( m_CairoContext->GetCairoContext(), pangoLayoutLine );

		}
		counter++;
	} 
	while( pango_layout_iter_next_line( iter ) );
	pango_layout_iter_free( iter ), iter = NULL;	
}

//-----------------------------------------------------------------------------



void CCairoPangoLayout::PaintPangoSelection( CDmeComicTextBox *textbox, Color *color , int startIndex, int endIndex )
{
	if( startIndex == NoSelectionIndex && endIndex == NoSelectionIndex )
	{
		return;
	}

	float originX, originY;
	GetLayoutOrigin( textbox, &originX, &originY );

	m_CairoContext->SetLineWidth( 1.0 );
	int red, green, blue, alpha;
	color->GetColor( red, green, blue, alpha );

	m_CairoContext->SetColor( red, green, blue );

	const char *currentText = pango_layout_get_text( m_PangoLayout );
	int currentTextLen = V_strlen( currentText );
	PangoRectangle graphemRectangle;

	if( startIndex >= 0 && startIndex < currentTextLen && endIndex >= startIndex && endIndex < currentTextLen + 1)
	{
		m_CairoContext->PushGroup();


		for( int i = startIndex; i < endIndex; i++ )
		{
			
			pango_layout_index_to_pos( m_PangoLayout, i, &graphemRectangle);
			m_CairoContext->NewPath();
			m_CairoContext->Rectangle( 
				originX + pango_units_to_double( graphemRectangle.x),
				originY + pango_units_to_double( graphemRectangle.y), 
				pango_units_to_double( graphemRectangle.width) + 0.1,
				pango_units_to_double( graphemRectangle.height ) + 0.1
				);
			m_CairoContext->StrokePreserve();
			m_CairoContext->Fill();
		}
		m_CairoContext->PopGroupToSource();
		m_CairoContext->PaintWithAlpha( alpha );
	}
}

void CCairoPangoLayout::PaintTextCursorAtPangoIndex( CDmeComicTextBox *textbox, Color *color, float scaleFactor, int cursorIndex )
{
	float originX, originY;
	GetLayoutOrigin( textbox, &originX, &originY );

	m_CairoContext->SetLineWidth( 1.0 / scaleFactor );
	m_CairoContext->SetColor( *color );

	PangoRectangle strongCursorRectangle;
	pango_layout_get_cursor_pos( m_PangoLayout, cursorIndex, &strongCursorRectangle, NULL );

	float x = ceil( originX + pango_units_to_double( strongCursorRectangle.x) );
	float y1 = ceil( originY + pango_units_to_double( strongCursorRectangle.y) );
	float y2 = ceil( y1 + pango_units_to_double( strongCursorRectangle.height));

	m_CairoContext->NewPath();
	m_CairoContext->MoveTo( x, y1 );
	m_CairoContext->LineTo( x, y2 );
	m_CairoContext->Stroke();

}

//=============================================================================

