//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "cairoview.h"
#include "cairocontext.h"
#include "comicbooklogging.h"
#include "vgui/ISurface.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

#define TEXTURE_IS_NOT_CREATED_ID 0

CCairoView::CCairoView( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName )
{	
	Init(0, 0);
	m_bTextureIsCreatedWithScreenSize = false;
	m_bNeedsRedraw = true;
}

CCairoView::CCairoView( vgui::Panel *parent, const char *panelName, 
					   int backendTextureWidth, int backendTextureHeight ) :
BaseClass( parent, panelName ) 
{	
	Init( backendTextureWidth, backendTextureHeight );
	m_bTextureIsCreatedWithScreenSize = false;
	m_bNeedsRedraw = true;
}

CCairoView::CCairoView( vgui::Panel *parent, const char *panelName, bool useScreenSizedTextureBackend ) :
	BaseClass( parent, panelName ) 
{	
	int screenWidth;
	int screenHeight;
	vgui::surface()->GetScreenSize( screenWidth, screenHeight );
	Init( screenWidth, screenHeight );
	m_bTextureIsCreatedWithScreenSize = true;
	m_bNeedsRedraw = true;
}


CCairoView::~CCairoView()
{
	if( m_CairoContext ) 
	{
		delete m_CairoContext, m_CairoContext = NULL;
	}
}

void CCairoView::Init( int textureWidth, int textureHeight )
{
	m_CairoContext = NULL;
	m_nContextWidth = 0;
	m_nContextHeight = 0;
	m_bNeedsRedraw = false;
	m_nTextureID = TEXTURE_IS_NOT_CREATED_ID;
	m_nTextureWidth = textureWidth;
	m_nTextureHeight = textureHeight;
	m_nLastDrawnWidth = 0;
	m_nLastDrawnHeight = 0;
	SetDragEnabled( false );
	SetDropEnabled( true );
}

//-----------------------------------------------------------------------------

void CCairoView::ApplySchemeSettings( vgui::IScheme *pScheme ) 
{
	BaseClass::ApplySchemeSettings( pScheme );
	// SetBgColor(Color (255, 255, 255, 255));
}

//-----------------------------------------------------------------------------
// SETTERS/GETTERS

void CCairoView::SetNeedsRedraw( bool needsRedraw )
{
	m_bNeedsRedraw = needsRedraw;
}

bool CCairoView::GetNeedsRedraw()
{
	return m_bNeedsRedraw;
}

void CCairoView::SetCairoContext( CCairoContext *newContext )
{
	m_CairoContext = newContext;
}

CCairoContext *CCairoView::GetCairoContext()
{
	return m_CairoContext;
}

int CCairoView::GetTextureID()
{
	return m_nTextureID;
}

//-----------------------------------------------------------------------------
// CALLBACKS

void CCairoView::OnSizeChanged( int newWidth, int newHeight )
{
	this->SetNeedsRedraw( true );
}

//-----------------------------------------------------------------------------
// DRAWING

void CCairoView::PaintToCairoContext( CCairoContext *context, float scaleFactor , bool drawToScreen )
{

}

void CCairoView::PaintToTexture(int drawWidth, int drawHeight)
{
	// CairoContext needs to be exact size
	if( (m_CairoContext == NULL) || 
		(drawWidth != m_nContextWidth) ||
		(drawHeight != m_nContextHeight) 
		) 
	{
		if(m_CairoContext) 
		{
			delete m_CairoContext, m_CairoContext = NULL;
		}
		SetCairoContext( new CCairoContext( RENDER_TO_PIXEL_SURFACE, drawWidth, drawHeight));
		m_nContextWidth = drawWidth;
		m_nContextHeight = drawHeight;
	}

	m_CairoContext->SetOperator( CAIRO_OPERATOR_OVER );
	PaintToCairoContext( m_CairoContext, 1.0, true );
	m_CairoContext->RenderToVGUISurfaceUsingTextureID( vgui::surface(), m_nTextureID, 0, 0, m_nContextWidth, m_nContextHeight );
}

void CCairoView::AdjustTextureIfNecessary( int drawWidth, int drawHeight )
{
	if( m_nTextureID == TEXTURE_IS_NOT_CREATED_ID && m_nTextureWidth > 0 && m_nTextureHeight > 0 ) 
	{
		m_nTextureID = vgui::surface()->CreateNewTextureID( true );

		if( m_nTextureWidth > 0 && m_nTextureHeight > 0 ) 
		{
			// ensure the size of the texture
			vgui::surface()->DrawTexturedRect( 1, 1, m_nTextureWidth, m_nTextureHeight );
		}
		DebugLog( "Create texture %d for proposed size %d/%d Current texture size: %d/%d", 
			m_nTextureID, drawWidth, drawHeight, m_nTextureWidth, m_nTextureHeight );
	}

	if( drawWidth != m_nTextureWidth || drawHeight != m_nTextureHeight )
	{		
		int oldTextureID = m_nTextureID;
		int oldTextureWidth = m_nTextureWidth;
		int oldTextureHeight = m_nTextureHeight;
		if( oldTextureID != TEXTURE_IS_NOT_CREATED_ID )
		{
			vgui::surface()->DestroyTextureID( oldTextureID );
		}
		m_nTextureID = vgui::surface()->CreateNewTextureID( true );
		m_nTextureWidth = drawWidth;
		m_nTextureHeight = drawHeight;
		if( oldTextureID == TEXTURE_IS_NOT_CREATED_ID )
		{
			DebugLog( "Create texture %d for proposed size %d/%d Current texture size: %d/%d", 
				m_nTextureID, drawWidth, drawHeight, m_nTextureWidth, m_nTextureHeight );
		}
		else
		{
			WantedLog( "Need to get rid of texture %d (%d/%d). New is: %d (%d/%d)", 
				oldTextureID, oldTextureWidth, oldTextureHeight, m_nTextureID, m_nTextureWidth, m_nTextureHeight );
		}
		// ensure the size of the texture
		vgui::surface()->DrawTexturedRect( 1, 1, m_nTextureWidth, m_nTextureHeight );
	}

}

void CCairoView::PaintFromTexture( int drawX, int drawY, int drawWidth, int drawHeight )
{
	vgui::surface()->DrawSetTexture( m_nTextureID );
	vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
	// at the moment we only can draw the complete texture !!!
	vgui::surface()->DrawTexturedRect( 1, 1, m_nTextureWidth, m_nTextureHeight );
}

void CCairoView::Repaint()
{
	SetNeedsRedraw( true );
	BaseClass::Repaint();
}

void CCairoView::PaintBackground()
{
	; // BaseClass::PaintBackground();
}

bool CCairoView::IsPaintToTextureNecessary( int currentWidth, int currentHeight )
{
	return ( m_bNeedsRedraw ||
		(currentWidth != m_nLastDrawnWidth) ||
		(currentHeight != m_nLastDrawnHeight) ||
		(m_nTextureID == TEXTURE_IS_NOT_CREATED_ID) );
}

void CCairoView::Paint()
{
	// BaseClass::Paint();
	int viewWidth, viewHeight;
	this->GetSize( viewWidth, viewHeight );
	
	if( IsPaintToTextureNecessary( viewWidth, viewHeight ) ) 
	{
		AdjustTextureIfNecessary( viewWidth, viewHeight );
		PaintToTexture( viewWidth, viewHeight );
	} 

	PaintFromTexture( 0, 0, viewWidth, viewHeight );

	m_bNeedsRedraw = false;
	m_nLastDrawnWidth = viewWidth;
	m_nLastDrawnHeight = viewHeight;
}

//-----------------------------------------------------------------------------
// DRAG & DROP

void CCairoView::SetDragOperationsEnabled( bool state )
{
	// GetDragMgr().SetEnabled( state  );
}

bool CCairoView::IsBeingDragged()
{
	// if ( GetDragMgr().IsDragging() )
	//	return true;

	return false; // BaseClass::IsBeingDragged();
}

void CCairoView::OnMouseDragFinished()
{
	BaseClass::OnMouseDragFinished();
}

void CCairoView::OnStartDragging()
{
	BaseClass::OnStartDragging();
}

void CCairoView::OnCreateDragData( KeyValues *msg )
{
}

void CCairoView::OnDragFailed( CUtlVector< KeyValues * >& msglist )
{

}

bool CCairoView::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	return false;
}

void CCairoView::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	
}