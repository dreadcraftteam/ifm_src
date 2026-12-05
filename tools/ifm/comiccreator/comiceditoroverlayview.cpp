//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comiceditoroverlayview.h"
#include "comicbooklogging.h"
#include "comiceditorpage.h"
#include "comicpageview.h"
#include <tier1/KeyValues.h>
#include "vgui/ISurface.h"
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

CComicEditorOverlayView::CComicEditorOverlayView( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName),
m_PageFont(INVALID_FONT)
{
	SetAllowKeyBindingChainToParent( false );
	
	SetDragEnabled( false );
	SetDropEnabled( false );

}

CComicEditorOverlayView::~CComicEditorOverlayView()
{

}


void CComicEditorOverlayView::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_PageFont = pScheme->GetFont( "DmePropertyVeryLarge", IsProportional() );

	SetPageInfo( 0, 0 );
	SetZoomInfo( 0 );
}

//-----------------------------------------------------------------------------

void CComicEditorOverlayView::SetPageInfo( int selectedPageNumber, int totalPageCount )
{
	if( selectedPageNumber > 0 && totalPageCount > 0 )
	{
		_snwprintf( m_pPageString, sizeof(m_pPageString), L"%d / %d", selectedPageNumber, totalPageCount );
		DebugLog( "%d/%d %S", selectedPageNumber, totalPageCount, m_pPageString );
	}
	else
	{
		_snwprintf( m_pPageString, sizeof(m_pPageString), L"" );
	}
	if( m_PageFont != INVALID_FONT )
	{
		vgui::surface()->GetTextSize( m_PageFont, m_pPageString, m_nPageStringTextWidth, m_nPageStringTextHeight);

	}
}

void CComicEditorOverlayView::SetZoomInfo( int zoomFactor )
{
	if( zoomFactor > 0 )
	{
		_snwprintf( m_pZoomString, sizeof(m_pZoomString), L"%d %%", zoomFactor);
	}
	else
	{
		_snwprintf( m_pZoomString, sizeof(m_pZoomString), L"" );
	}
	if( m_PageFont != INVALID_FONT )
	{
		vgui::surface()->GetTextSize( m_PageFont, m_pZoomString, m_nZoomStringTextWidth, m_nZoomStringTextHeight);
	}
}


//-----------------------------------------------------------------------------

void CComicEditorOverlayView::Paint()
{
	BaseClass::Paint();

	int viewWidth, viewHeight;
	GetSize( viewWidth, viewHeight );
	vgui::surface()->DrawSetColor(Color (100, 100, 100, 100));
	vgui::surface()->DrawFilledRect( 0, 0, viewWidth, viewHeight );

	vgui::surface()->DrawSetTextColor( Color (39, 39, 39, 255) );
	if( m_PageFont != INVALID_FONT )
	{
		vgui::surface()->DrawSetTextFont( m_PageFont );
	}
	int textPosX = viewWidth - m_nPageStringTextWidth - 20;
	int textPosY = 0.5 * (viewHeight - m_nPageStringTextHeight);
	vgui::surface()->DrawSetTextPos( textPosX, textPosY );
	vgui::surface()->DrawPrintText( m_pPageString, V_wcslen( m_pPageString ) );
	textPosX = viewWidth - m_nPageStringTextWidth - 20 - m_nZoomStringTextWidth - 20;
	vgui::surface()->DrawSetTextPos( textPosX, textPosY );
	vgui::surface()->DrawPrintText( m_pZoomString, V_wcslen( m_pZoomString ) );}

//-----------------------------------------------------------------------------

void CComicEditorOverlayView::OnMousePressed( vgui::MouseCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMousePressed( code );
}

void CComicEditorOverlayView::OnMouseDoublePressed( vgui::MouseCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMouseDoublePressed( code );
}

void CComicEditorOverlayView::OnMouseTriplePressed( vgui::MouseCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMouseTriplePressed( code );
}

void CComicEditorOverlayView::OnMouseReleased( vgui::MouseCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMouseReleased( code );
}

void CComicEditorOverlayView::OnMouseCaptureLost()
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMouseCaptureLost( );
}

void CComicEditorOverlayView::OnMouseWheeled( int delta )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnMouseWheeled( delta );
}

void CComicEditorOverlayView::OnKeyCodeTyped( vgui::KeyCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnKeyCodeTyped( code );
}

void CComicEditorOverlayView::OnKeyTyped( wchar_t unichar )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnKeyTyped( unichar );
}

void CComicEditorOverlayView::OnKeyCodePressed ( vgui::KeyCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnKeyCodePressed( code );
}

void CComicEditorOverlayView::OnKeyCodeReleased( vgui::KeyCode code )
{
	((CComicEditorPage *)GetParent())->GetPageView()->OnKeyCodeReleased( code );
}


//-----------------------------------------------------------------------------

bool CComicEditorOverlayView::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	return false;
}

void CComicEditorOverlayView::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	DebugLog( "OnPanelDropped" );
}