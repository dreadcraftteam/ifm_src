//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpagetransportpageimage.h"
#include "comicbooklogging.h"
#include "comicbookcontroller.h"
#include "cairocontext.h"
#include "dmecomicsettings.h"
#include "dmecomicpage.h"
#include "dmecomicbook.h"
#include "comicpageview.h"
#include "comiceditorpage.h"
#include "comicvguihelper.h"
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

void CComicPageTransportPageImage::CommonInit()
{
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
	SetDragEnabled( false );
	SetDropEnabled( true );

	m_NoImageDashes[0] = 5.0;
	m_NoImageDashes[1] = 5.0;
	m_NoImageDashes[2] = 5.0;
	m_NoImageDashes[3] = 5.0;
	m_NoImageDashOffset = 3.0;

	m_Page = NULL;
}

CComicPageTransportPageImage::CComicPageTransportPageImage( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName )
{	
	CommonInit();
}

CComicPageTransportPageImage::CComicPageTransportPageImage( vgui::Panel *parent, const char *panelName, int backendTextureWidth, int backendTextureHeight ) :
BaseClass( parent, panelName, backendTextureWidth, backendTextureHeight)
{
	CommonInit();
	SetSize( backendTextureWidth, backendTextureHeight );
}

CComicPageTransportPageImage::~CComicPageTransportPageImage()
{

}


//-----------------------------------------------------------------------------

void CComicPageTransportPageImage::ApplySchemeSettings( vgui::IScheme *pScheme ) 
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_PillBackgroundColor = pScheme->GetColor( "ComicCreator.PillBackgroundColor", Color(0, 0, 0, 255) );
	m_PillTextColor = pScheme->GetColor( "ComicCreator.PillTextColor", Color(0, 0, 0, 255) );
	m_NoImageDashColor = pScheme->GetColor( "ComicCreator.NoImageDashesColor", Color(170, 170, 170, 255) );
	m_NoImageBackgroundColor = pScheme->GetColor( "ComicCreator.NoImageBackgroundColor", Color( 100, 100, 100, 255 ) );
	
	Repaint();
}

//-----------------------------------------------------------------------------

CDmeComicPage *CComicPageTransportPageImage::GetPage()
{
	return m_Page;
}

#define PageBorder 6
#define PageFontSize 18.0

int CComicPageTransportPageImage::GetCompleteBorderWidth()
{
	return PageBorder + PageBorder;
}

int CComicPageTransportPageImage::GetCompleteBorderHeight()
{
	return PageBorder + PageBorder + PageFontSize + PageBorder + PageBorder;
}

void CComicPageTransportPageImage::SetPage( CDmeComicPage *newValue, float previewFactor )
{
	m_Page = newValue;
	m_flPreviewFactor = previewFactor;
}

//-----------------------------------------------------------------------------
// DRAWING



void CComicPageTransportPageImage::GetPagePreviewDimensions( CDmeComicPage *page, float factor, float *x, float *y, float *w, float *h)
{
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );

	float pageWidth;
	float pageHeight;

	if( page )
	{
		pageWidth = (float)page->GetPageWidthInPixel();
		pageHeight = (float)page->GetPageHeightInPixel();
	}
	else
	{
		CDmeComicSettings *pSettings = CComicBookController::SharedController()->GetComicSettings();
		pageWidth =	pSettings->GetDefaultPageWidthInPixel(); 
		pageHeight = pSettings->GetDefaultPageHeightInPixel();
	}

	float previewWidth = pageWidth * factor;
	float previewHeight = pageHeight * factor;

	
	*w = previewWidth; 
	*h = previewHeight;
	*x = (viewWidth - previewWidth) * 0.5;
	*y = PageBorder;

}



void CComicPageTransportPageImage::PaintPageNumberToContext( CCairoContext *context, int pageNumber, bool isSelected, 
															float pageX, float pageY, float pageW, float pageH )
{
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );

	Color pillBackgroundColor = isSelected ? CDmeComicSettings::SelectionColor( ) : m_PillBackgroundColor;

	char numberString[4];
	if( pageNumber > 0 ) 
	{
		V_snprintf( numberString, 4, "%d", pageNumber );
	} 
	else 
	{
		V_snprintf( numberString, 4, " ");
	}

	context->Save();
	context->SetFontFaceWithName( "Verdana", false, false );
	context->SetFontSize( PageFontSize );
	float textWidth, textHeight;
	context->GetTextExtent( numberString, &textWidth, &textHeight );
	// to ensure certain minimum widths
	int numberWidth = V_strlen( numberString );
	if( numberWidth == 1 && textWidth < 10.0 ) 
	{
		textWidth = 10.0;
	} 
	else if ( numberWidth == 2 && textWidth < 20.0 ) 
	{
		textWidth = 20.0;
	} 
	else if ( numberWidth == 3 && textWidth < 30.0 ) 
	{
		textWidth = 30.0;
	}
	textHeight = max( textHeight, 13.0 );
	context->SetColor( pillBackgroundColor );
	context->SetLineWidth(1.0);

	float pillWidth = 10.0;
	float textInset = 3.0;
	float textAscent = 3.0;
	float textRectangleWidth = pillWidth +  textInset + textWidth + textInset + pillWidth;
	float textRectangleHeight = textAscent + textHeight + textAscent;

	float numberX = pageX + (pageW - textWidth) * 0.5;
	float numberY = ceilf( viewHeight - textAscent + 1.0 - PageBorder - PageFontSize); // pageY + pageH + PageBorder + PageBorder; //  
	
	float textRectangleX = pageX + (pageW - textRectangleWidth) * 0.5 ;
	float textRectangleY = numberY;
	context->PillRectangle( textRectangleX, textRectangleY, textRectangleWidth, textRectangleHeight, pillWidth );
	context->Fill();

	context->SetColor( m_PillTextColor );
	context->MoveTo( numberX - 1.0, numberY + textHeight + textAscent);
	context->ShowText( numberString );
	
	context->Restore();
}

void CComicPageTransportPageImage::PaintPlaceholderToContext( CCairoContext *context )
{
	float pageX, pageY, pageW, pageH;
	GetPagePreviewDimensions( NULL, TransportPageImageMaximumScale, &pageX, &pageY, &pageW, &pageH );
	context->Save();
	context->Rectangle( pageX, pageY, pageW, pageH );
	context->Clip();
	context->SetColor( m_NoImageBackgroundColor  );
	context->NewPath();
	context->Rectangle( pageX, pageY, pageW, pageH );
	context->Fill();
	context->SetDash( m_NoImageDashes, 4, m_NoImageDashOffset );
	context->SetColor( m_NoImageDashColor );
	float lineWidth = 3.0;
	context->SetLineWidth( lineWidth);
	context->NewPath();
	context->Rectangle( pageX + 0.5 * lineWidth , pageY + 0.5 * lineWidth , pageW - lineWidth, pageH - lineWidth );
	context->Stroke();
	context->ResetDash();

	context->Restore();
}

void CComicPageTransportPageImage::PaintToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen )
{
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );

	context->ClearRectangle( 0.0, 0.0, viewWidth, viewHeight );

	if( m_Page != NULL ) 
	{
		CComicBookController *controller = CComicBookController::SharedController();
		CCairoContext *pagePreviewContext = controller->GetPreviewContextForPage( m_Page );
		
		float pageX, pageY, pageW, pageH;
		GetPagePreviewDimensions( m_Page, TransportPageImageMaximumScale, &pageX, &pageY, &pageW, &pageH );

		if( !pagePreviewContext )
		{
			context->Save();
			context->NewPath();
			context->Rectangle( pageX, pageY, pageW, pageH );
			context->SetColor( 255, 124, 106, 200 );
			context->Fill();
			context->Restore();
		}
		else
		{
			context->Save();
			context->SetSourceSurface( pagePreviewContext->GetCairoSurface(), pageX, pageY);
			context->Paint();
			context->Restore();
		}

		int pageNumber = m_Page->GetPageNumber();
		if( pageNumber > 0 )
		{
			PaintPageNumberToContext( context, pageNumber, m_Page->IsSelected(), pageX, pageY, pageW, pageH );
		}

		context->Save();
		context->NewPath();
		context->SetColor( m_Page->IsSelected() ? CDmeComicSettings::SelectionColor() : m_NoImageDashColor );
		float lineWidth = 3.0;
		context->SetLineWidth( lineWidth );
		context->Rectangle( pageX - lineWidth * 0.5, pageY - lineWidth * 0.5, pageW + lineWidth, pageH + lineWidth);
		context->Stroke();
		context->Restore();
	} 
	else 
	{
		PaintPlaceholderToContext( context );
	}

}

void CComicPageTransportPageImage::Paint()
{
	BaseClass::Paint();
}

//-----------------------------------------------------------------------------

void CComicPageTransportPageImage::OnMousePressed( vgui::MouseCode code )
{
	BaseClass::OnMousePressed(code);

	bool pageWasSelectedWhenPressed = m_Page ? m_Page->IsSelected() : false;
	CComicBookController *controller = CComicBookController::SharedController();
	if( m_Page && !pageWasSelectedWhenPressed ) 
	{
		controller->ActionSelectPage( m_Page );
		Repaint();
	}
	if( /* pageWasSelectedWhenPressed && */ m_Page && code == MOUSE_LEFT )
	{
		// emulate click on editor
		int  mouseX, mouseY;
		CComicVGUIHelper::GetCursorPosition( &mouseX, &mouseY );
		ScreenToLocal( mouseX, mouseY );

		float pageX, pageY, pageW, pageH;
		float pagePreviewScaleFactor = TransportPageImageMaximumScale;
		GetPagePreviewDimensions( m_Page, pagePreviewScaleFactor, &pageX, &pageY, &pageW, &pageH );

		if( mouseX >= pageX && mouseX <= pageX + pageW && mouseY >= pageY && mouseY <= pageY + pageH )
		{
			controller->EnterMode( COMIC_LAYOUT_MODE );
			CComicPageView *pageView = controller->GetEditorPage()->GetPageView();
			int pageViewWidth, pageViewHeight;
			pageView->GetSize( pageViewWidth, pageViewHeight );
			int viewWidth, viewHeight;
			this->GetSize( viewWidth, viewHeight );
			pageView->HandleMousePressed( code, false, (mouseX - pageX) * pageViewWidth / pageW, (mouseY - pageY) * pageViewHeight / pageH);

		}
	}
	else if( code == MOUSE_RIGHT )
	{
		PostMessage( GetParent()->GetVPanel(), new KeyValues( "OpenContextMenu") );
	}
}

//=============================================================================
//=============================================================================

/*
// clear everything outside the inside page context
context->Save();
context->SetFillRule( CAIRO_FILL_RULE_EVEN_ODD );
context->Rectangle( 0.0, 0.0, viewWidth, viewHeight );
context->Rectangle( pageX, pageY, pageW, pageH );
context->Clip();
context->SetOperator( CAIRO_OPERATOR_CLEAR );
context->Paint();
context->SetOperator( CAIRO_OPERATOR_OVER );
context->Restore();

*/