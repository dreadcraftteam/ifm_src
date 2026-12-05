//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "cairocontext.h"
#include "dmecomicpage.h"
#include "dmecomicmetaobject.h"
#include "comicbookcontroller.h"
#include "dmecomicsettings.h"
#include "comicbooklogging.h"
#include "dmecomicselectionbox.h"
#include "comicrendertask.h"
#include "comicvguihelper.h"
#include "comicbookdefines.h"
#include "tier2/fileutils.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicPageView::ResetLastDrawnComicPage()
{
	m_LastDrawnComicPage = NULL;
}

void RenderNoPageSelected( CCairoContext *pContext, int nWidth, int nHeight )
{
	char localizedString[100];
	CComicVGUIHelper::Localize( "#CC_EditorPage_NoPageSelected", 100, localizedString );
	
	pContext->SetColor( 100, 100, 100 );
	pContext->NewPath();
	pContext->Rectangle( 0, 0, nWidth, nHeight );
	pContext->Fill();

	pContext->SetFontFaceWithName( "Verdana", false, false );
	pContext->SetFontSize( 18.0 );
	float textWidth, textHeight;
	pContext->GetTextExtent( localizedString, &textWidth, &textHeight );
	pContext->SetColor( 39, 39, 39 );
	pContext->MoveTo( ceilf(nWidth - textWidth) * 0.5, 90.0 );
	pContext->ShowText( localizedString );
}

bool CComicPageView::IsPaintToTextureNecessary( int currentWidth, int currentHeight )
{
	CDmeComicPage *currentPage = GetPage();
	bool isPaintToTextureNecessary = CCairoView::IsPaintToTextureNecessary( currentWidth, currentHeight );
	
	if( !isPaintToTextureNecessary && currentPage ) 
	{
		isPaintToTextureNecessary = 
			isPaintToTextureNecessary || 
			currentPage->IsDirty() ||
			(currentPage != m_LastDrawnComicPage);
	} 
	else if( !isPaintToTextureNecessary && currentPage == NULL && m_LastDrawnComicPage != NULL ) 
	{
		isPaintToTextureNecessary = true;
	}
	return isPaintToTextureNecessary;
}

void CComicPageView::PaintToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging )
{
	CDmeComicPage *currentPage = GetPage();
	CComicBookController *controller = CComicBookController::SharedController();	
	
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );

	context->Save();
	
	if( currentPage != m_LastDrawnComicPage ) 
	{
		// if one of the objects is not from this page: Deselect everything
		for( int i = 0; i < m_SelectedObjects.Count(); i++ )
		{
			if( m_SelectedObjects[i]->GetPage() != currentPage )
			{
				DeselectAllSelectedObjects();
				break;
			}
		}

		if( currentPage )
		{
			CComicRenderTask::RequestRenderingOfPanelsForPage( currentPage );
		}
	}
	if( currentPage ) 
	{
		context->Save();

		float scaleFactor = GetScaleFactor( );
		context->Scale( scaleFactor, scaleFactor );

		currentPage->PaintToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		
		if( !isDragging ) 
		{
			controller->UpdatePageTransportPageWithContext( currentPage, context, scaleFactor);
		}

		if( IsInSingleEditSelectionMode() ) 
		{
			m_SingleEditSelectedObject->PaintSingleEditSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		} 
		else if( HasSelectedObjects() ) 
		{
			RemoveObjectsWithoutLayerFromSelection();
			currentPage->PaintSelectionToCairoContext( context, scaleFactor, true, isDragging, GetSelectedObjects() );

			m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), false );
			m_SelectionBox->PaintToCairoContext( context, scaleFactor, drawToScreen, isDragging );
			
		}
		context->Restore();

		m_LastDrawnComicPage = currentPage;
		currentPage->SetDirty( false );
	} 
	else 
	{
		RenderNoPageSelected( context, viewWidth, viewHeight + 1);
		ResetLastDrawnComicPage();
	}
	context->Restore();
}

void CComicPageView::Paint()
{
	// BaseClass::Paint();
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );

	if( IsPaintToTextureNecessary( viewWidth, viewHeight ) ) 
	{
		m_CairoContext->SetOperator( CAIRO_OPERATOR_OVER );
		PaintToCairoContext( m_CairoContext, 1.0, true, m_bIsDragging );
		m_CairoContext->RenderToVGUISurfaceUsingTextureID( vgui::surface(), m_nTextureID , 0, 0, viewWidth, viewHeight );
	}
	// Always draw complete texture, otherwise scaling happens
	// there is no possibility to draw a subarea of a texture
	vgui::surface()->DrawSetTexture( m_nTextureID );
	vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
	vgui::surface()->DrawTexturedRect( 1, 1, COMICPAGEVIEW_BACKEND_WIDTH, COMICPAGEVIEW_BACKEND_HEIGHT);

	m_bNeedsRedraw = false;
	m_nLastDrawnWidth = viewWidth;
	m_nLastDrawnHeight = viewHeight;
}



//=============================================================================

/*
// non scaled drawing
if( true )
{
static CCairoContext *buttonCairoContext;
if( !buttonCairoContext ) 
{
char pImageDir[ MAX_PATH ];
GetModSubdirectory( "..\\hl2\\resource", pImageDir, sizeof(pImageDir) );
Q_RemoveDotSlashes( pImageDir );
char pImageFileName[MAX_PATH];
Q_snprintf( pImageFileName, sizeof(pImageFileName), "%s\\icon_comiceditor_balloon_mode_active.png", pImageDir );
buttonCairoContext = new CCairoContext( pImageFileName );
}

context->SetColor( 217, 217, 217, 192 );
context->RoundedRectangle( 20, currentHeight - 60, 80, 40, 15);
context->Fill();

context->Save();
context->Scale( 0.5, 0.5 );
context->SetSourceSurface( buttonCairoContext->GetCairoSurface(), 24 * 2, (currentHeight - 56) * 2 );
context->Paint();
context->SetSourceSurface( buttonCairoContext->GetCairoSurface(), 24 * 2 + 64 + 16, (currentHeight - 56) * 2 );
context->Paint();
context->Restore();

float x = 0.5 * (currentWidth - 120);
context->RoundedRectangle( 0.5 * (currentWidth - 120), currentHeight - 60, 128, 40, 15 );
context->Fill();

x += 8;
context->Save();
context->Scale( 0.5, 0.5 );
context->SetSourceSurface( buttonCairoContext->GetCairoSurface(), x * 2, (currentHeight - 56) * 2 );
context->Paint();
context->SetSourceSurface( buttonCairoContext->GetCairoSurface(), x * 2 + 64 + 16, (currentHeight - 56) * 2 );
context->Paint();
context->SetSourceSurface( buttonCairoContext->GetCairoSurface(), x * 2 + 64 + 16 + 64 + 16, (currentHeight - 56) * 2 );
context->Paint();
context->Restore();

}
*/