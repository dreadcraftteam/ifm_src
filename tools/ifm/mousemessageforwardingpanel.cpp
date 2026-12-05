#include "cbase.h"
#include "MouseMessageForwardingPanel.h"
#include "KeyValues.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

CInsetMouseMessageForwardingPanel::CInsetMouseMessageForwardingPanel( vgui::Panel *parent, const char *name, int leftInset, int rightInset ) :
	BaseClass( parent, name ),
	m_bAutoSized( true )
{
	m_nInsets[ 0 ] = leftInset;
	m_nInsets[ 1 ] = rightInset;

	// Don't draw anything
	SetPaintEnabled(false);
	SetPaintBackgroundEnabled(false);
	SetPaintBorderEnabled(false);
	// Don't steal the kb
	SetKeyBoardInputEnabled( false );
}

void CInsetMouseMessageForwardingPanel::SetInsets( int left, int right )
{
	m_nInsets[ 0 ] = left;
	m_nInsets[ 1 ] = right;
	InvalidateLayout();
}

void CInsetMouseMessageForwardingPanel::SetAutoSized( bool state )
{
	m_bAutoSized = state;
}

void CInsetMouseMessageForwardingPanel::PerformLayout()
{
	if ( !GetParent() )
	{
		return;
	}

	if ( !m_bAutoSized )
		return;

	int w, h;
	GetParent()->GetSize( w, h );
	SetBounds( m_nInsets[ 0 ], 0, w - m_nInsets[ 0 ] - m_nInsets[ 1 ], h );
}

void CInsetMouseMessageForwardingPanel::OnMouseWheeled( int delta )
{
	CallParentFunction( new KeyValues("MouseWheeled", "delta", delta) );
}

void CInsetMouseMessageForwardingPanel::OnMousePressed( MouseCode code )
{
	CallParentFunction( new KeyValues("MousePressed", "code", code) );
}

void CInsetMouseMessageForwardingPanel::OnMouseReleased( vgui::MouseCode code )
{
	CallParentFunction( new KeyValues("MouseReleased", "code", code) );
}

void CInsetMouseMessageForwardingPanel::OnMouseDoublePressed( MouseCode code )
{
	CallParentFunction( new KeyValues("MouseDoublePressed", "code", code) );
}

void CInsetMouseMessageForwardingPanel::OnCursorEntered()
{
	CallParentFunction( new KeyValues("CursorEntered") );
}

void CInsetMouseMessageForwardingPanel::OnCursorExited()
{
	CallParentFunction( new KeyValues("CursorExited") );
}

HCursor CInsetMouseMessageForwardingPanel::GetCursor()
{
	if ( GetParent() )
	{
		return GetParent()->GetCursor();
	}
	return BaseClass::GetCursor();
}


CMouseMessageForwardingPanel::CMouseMessageForwardingPanel( Panel *parent, const char *name ) : 
	BaseClass( parent, name, 0, 0 )
{
}


