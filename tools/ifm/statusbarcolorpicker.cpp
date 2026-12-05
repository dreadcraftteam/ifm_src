//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "StatusBarColorPicker.h"
#include "vgui/IScheme.h"
#include "tier1/KeyValues.h"
#include "matsys_controls/colorpickerpanel.h"
#include "moviemaker.h"
#include "moviedoc.h"
#include "movieobjects/dmeusersettings.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

class CStatusBarColorPanel : public Panel
{
	DECLARE_CLASS_SIMPLE( CStatusBarColorPanel, Panel );
public:
	CStatusBarColorPanel( Panel *parent, const Color& clr, int nIndex );

	virtual void ApplySchemeSettings( IScheme *scheme );

	virtual void OnMouseDoublePressed( MouseCode code );
	virtual void OnCreateDragData( KeyValues *msg );

private:
	MESSAGE_FUNC_PARAMS( OnColorPickerPicked, "ColorPickerPicked", params );

	Color	m_Color;
	int		m_nIndex;
};

CStatusBarColorPanel::CStatusBarColorPanel( Panel *parent, const Color& clr, int nIndex ) :
	BaseClass( parent, "StatusBarColorPanel" )
{
	m_Color = clr;
	m_nIndex = nIndex;
	SetPaintBackgroundEnabled( true );
	SetDragEnabled( true );
}

void CStatusBarColorPanel::OnCreateDragData( KeyValues *msg )
{
	msg->SetColor( "color", m_Color );
}

void CStatusBarColorPanel::ApplySchemeSettings( IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );
	SetFgColor( m_Color );
	SetBgColor( m_Color );
}

void CStatusBarColorPanel::OnMouseDoublePressed( MouseCode code )
{
    CColorPickerFrame *pColorPicker = new CColorPickerFrame( this, "Choose Color" );
	pColorPicker->AddActionSignalTarget( this );
	pColorPicker->DoModal( m_Color, new KeyValues( "StatusBarColor" ) );
}

void CStatusBarColorPanel::OnColorPickerPicked( KeyValues *params )
{
	KeyValues *pContext = params->FindKey( "StatusBarColor" );
	Assert( pContext );
	if ( !pContext )
		return;

	m_Color = params->GetColor( "color" );
	if ( m_Color[ 3 ] == 0 )
	{
		m_Color[ 3 ] = 255;
	}

	char colorKeyString[256];
	V_snprintf( colorKeyString, sizeof( colorKeyString ), "uiSettings\\standardColors\\color%d", m_nIndex );
	CDmeUserSettings::SetSettingsValue( colorKeyString, m_Color );

	InvalidateLayout( false, true );
}

CStatusBarColorPicker::CStatusBarColorPicker( Panel *parent ) : BaseClass( parent, "StatusBarColorPicker" )
{
	SetColors();
}

void CStatusBarColorPicker::SetColors( )
{
	int nCount = m_Colors.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		delete m_Colors[i];
	}
	m_Colors.RemoveAll();


	CDmeUserSettings *colorSettings = CDmeUserSettings::SharedUserSettings()->GetUserSettingsForRegistryPath("uiSettings\\standardColors\\colors");
	if( colorSettings )
	{
		for ( CDmAttribute *pAttr = colorSettings->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
		{
			int colorCounter = 0;
			if( pAttr->IsA< Color >() )
			{
				Color currentColor = pAttr->GetValue< Color >();
				CStatusBarColorPanel *clr = new CStatusBarColorPanel( this, currentColor, colorCounter++ );
				m_Colors.AddToTail( clr );
			}
		}
	}

	InvalidateLayout();
	GetParent()->InvalidateLayout();
}

int CStatusBarColorPicker::ComputeRequiredWidth()
{
	int w = 2;
	int c = m_Colors.Count();
	w += c * ( CStatusBarColorPicker::BoxSize );
	w += ( c - 1 ) * ( CStatusBarColorPicker::BoxGap );
	return w;
}

void CStatusBarColorPicker::PerformLayout()
{
	int w, h;
	GetSize( w, h );

	int x = 1, y = 1;
	--w;
	--h;

	int ypos = y + ( h - CStatusBarColorPicker::BoxSize ) / 2;

	int c = m_Colors.Count();
	for ( int i = c - 1; i >= 0; i-- )
	{
		CStatusBarColorPanel *clr = m_Colors[ i ];
		clr->SetBounds( x, ypos, CStatusBarColorPicker::BoxSize, CStatusBarColorPicker::BoxSize );
		x += ( CStatusBarColorPicker::BoxSize + CStatusBarColorPicker::BoxGap );
	}
}