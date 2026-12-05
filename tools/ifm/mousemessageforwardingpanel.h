//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef BXMOUSEMESSAGEFORWARDINGPANEL_H
#define BXMOUSEMESSAGEFORWARDINGPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"

//-----------------------------------------------------------------------------
// Purpose: Invisible panel that forwards up mouse movement
//-----------------------------------------------------------------------------
class CInsetMouseMessageForwardingPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CInsetMouseMessageForwardingPanel, vgui::Panel );
public:
	CInsetMouseMessageForwardingPanel( vgui::Panel *parent, const char *name, int leftInset, int rightInset );

	void		SetAutoSized( bool state );

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMouseWheeled( int delta );
	virtual void PerformLayout();

	virtual void OnCursorEntered();
	virtual void OnCursorExited();

	void		SetInsets( int left, int right );

	virtual vgui::HCursor GetCursor();

private:
	int		m_nInsets[ 2 ];
	bool	m_bAutoSized;
};

//-----------------------------------------------------------------------------
// Purpose: Invisible panel that forwards up mouse movement
//-----------------------------------------------------------------------------
class CMouseMessageForwardingPanel : public CInsetMouseMessageForwardingPanel
{
	DECLARE_CLASS_SIMPLE( CMouseMessageForwardingPanel, CInsetMouseMessageForwardingPanel );
public:
	CMouseMessageForwardingPanel( vgui::Panel *parent, const char *name );
};

#endif // BXMOUSEMESSAGEFORWARDINGPANEL_H