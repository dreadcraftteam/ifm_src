//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "comicvguihelper.h"
#include "dmecomicmetaobject.h"
#include "dmecomicballoon.h"
#include "comicbooklogging.h"
#include "3dcameratool.h"
#include "tier1/KeyValues.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------



void CComicPageView::OnKeyCodePressed ( vgui::KeyCode code )
{
	BaseClass::OnKeyCodePressed( code );
	if( CComicVGUIHelper::IsKeyCodeModifierKey( code ) )
	{
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnKeyCodeReleased( vgui::KeyCode code )
{
	BaseClass::OnKeyCodeReleased( code );
	if( CComicVGUIHelper::IsKeyCodeModifierKey( code ) )
	{
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnKeyCodeTyped( vgui::KeyCode code )
{
	if( m_bIsUsingCameraHelper )
	{
		if( code == KEY_ESCAPE )
		{
			m_CameraHelper.OnKillFocus();
			m_bIsUsingCameraHelper = false;
		}
		else
		{
			m_CameraHelper.OnKeyCodeTyped( code );
		}
	}
	else
	{
		bool keyCodeTypedWasHandled = false;

		if( IsSingleSelection() )
		{
			keyCodeTypedWasHandled = m_SelectedObjects.Head()->ProcessKeyCodeTyped( code );
			if( keyCodeTypedWasHandled )
			{
				SetNeedsRedraw( true );
				return;
			}
		}
		
		BaseClass::OnKeyCodeTyped(code);
	}
}


void CComicPageView::OnKeyTyped( wchar_t unichar )
{
	bool keyTypedWasHandled = false;

	if( IsSingleSelection() )
	{
		keyTypedWasHandled = m_SelectedObjects.Head()->ProcessKeyTyped( unichar );
		if( keyTypedWasHandled )
		{
			SetNeedsRedraw( true );
		}
	}
	if( !keyTypedWasHandled )
	{
		BaseClass::OnKeyTyped( unichar );		
	}
}
