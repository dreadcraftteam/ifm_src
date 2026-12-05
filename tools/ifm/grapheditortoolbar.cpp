//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Declaration of CGraphEditorToolbar, a vgui panel which provides an interface
// to the graph editor.
//
//=============================================================================
#include "cbase.h"
#include "grapheditortoolbar.h"
#include "vgui/isurface.h"
#include "vgui_controls/ToggleButton.h"
#include "vgui_controls/Tooltip.h"
#include "KeyValues.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"



//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CGraphEditorToolbar::CGraphEditorToolbar( vgui::Panel *pParent, const char *pPanelName )
: vgui::EditablePanel( pParent, pPanelName )
, m_nWidth( 32 )
{

	SetPaintBackgroundEnabled( true );
	
}


//-----------------------------------------------------------------------------
// Apply the settings from the provided scheme file
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetBgColor( GetSchemeColor("Frame.BgColor", pScheme) );

	int nButtons = m_ButtonSet.Count();
	for ( int iButton = 0; iButton < nButtons; ++iButton )
	{
		ButtonEntry_t &buttonEntry = m_ButtonSet[ iButton ];

		if ( buttonEntry.m_pButton )
		{
			buttonEntry.m_pButton->ClearImages();
			buttonEntry.m_pButton->AddImage( buttonEntry.m_pImage, 0 );
		}
	}

}


//-----------------------------------------------------------------------------
// Update the layout of the tool bar, re-positioning the buttons based on the 
// dimensions of the tool bar
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	GetSize( w, h );

	const int nSize = 28;
	const int nSpacing = 3;

	m_nWidth = 0;
	
	int yPos[ MAX_COLUMNS ];
	for ( int i = 0; i < MAX_COLUMNS; ++i )
	{
		yPos[ i ] = nSpacing;
	}

	int nNumButtons = m_ButtonSet.Count();
	for ( int i = 0; i < nNumButtons; ++i )
	{
		int nColumn = m_ButtonSet[ i ].m_nColumn;
		int xPos = 2 + nSpacing + ( nSize + nSpacing ) * nColumn;
		int &yPosCol = yPos[ nColumn ];

		m_nWidth = MAX( m_nWidth, xPos + nSize );

		m_ButtonSet[ i ].m_pButton->SetBounds( xPos, yPosCol, nSize, nSize );
		yPosCol += ( nSize + nSpacing );
	}
}


//-----------------------------------------------------------------------------
// Draw the toolbar
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::Paint()
{

}


//-----------------------------------------------------------------------------
// Get the desired width of the toolbar if the height is restricted to the 
// specified amount.
//-----------------------------------------------------------------------------
int CGraphEditorToolbar::GetDesiredWidth( int /*height*/ )
{
	return m_nWidth;
}


//-----------------------------------------------------------------------------
// Add a button to the toolbar
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::AddButton( const char *name, const char *image, int nIdentifier, int nGroup, int nColumn, bool bToggle, FnGraphToolbarButtonPress pfnCallback, void *pData, const char *pToolTipText )
{
	if ( ( name == NULL ) || ( image == NULL ) )
		return;

	int nIndex = m_ButtonSet.AddToTail();
	if ( nIndex == m_ButtonSet.InvalidIndex() )
		return;

	ButtonEntry_t &buttonEntry = m_ButtonSet[ nIndex ];
	buttonEntry.m_Name = name;
	buttonEntry.m_nIdentifier = nIdentifier;
	buttonEntry.m_nGroup = nGroup;
	buttonEntry.m_nColumn = MIN( nColumn, ( MAX_COLUMNS - 1 ) );
	buttonEntry.m_bToggle = bToggle;
	buttonEntry.m_pfnCallback = pfnCallback;
	buttonEntry.m_pCallbackData = pData;
	buttonEntry.m_pButton = NULL;
	buttonEntry.m_pImage = NULL;


	// Get the image associated with the button. The image is not assigned to the button 
	// until ApplySchemeSettings() is called because the button image is reset when 
	// ApplySchemeSettings() is called and would have to be updated there anyway.
	if ( *image != 0 )
	{
		buttonEntry.m_pImage = vgui::scheme()->GetImage( image, false );
	}


	// Create an initialize the button. If toggle was specified create 
	// the button as a ToggleButton instead of a standard button.
	vgui::Button *pButton = NULL;

	if ( bToggle )
	{
		pButton = new vgui::ToggleButton( this, name, "" );
	}
	else
	{
		pButton = new vgui::Button( this, name, "" );
		pButton->SetCommand( new KeyValues( "ButtonPressed", "buttonIndex", nIndex ) );
	}

	pButton->SetContentAlignment( vgui::Label::a_center );
	pButton->AddActionSignalTarget( this );
	pButton->SetVisible( true );
	pButton->SetKeyBoardInputEnabled( false );	

	buttonEntry.m_pButton = pButton;


	// Set the tool tip text for the button if a tool tip string was provided
	if ( pToolTipText )
	{
		buttonEntry.m_ToolTipText = pToolTipText;

		if ( pButton )
		{		
			vgui::BaseTooltip *pTooltip = pButton->GetTooltip();
			if ( pTooltip )
			{
				pTooltip->SetText( buttonEntry.m_ToolTipText.String() );
				pTooltip->SetTooltipFormatToSingleLine();
			}
		}
	}

}


//-----------------------------------------------------------------------------
// Set the pressed state of the specified button on the toolbar
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::SetButtonPressed( int nButtonId, bool bPressed ) const
{
	int nNumButtons = m_ButtonSet.Count();
	for ( int iButton = 0; iButton < nNumButtons; ++iButton )
	{
		const ButtonEntry_t &buttonEntry = m_ButtonSet[ iButton ];
		if ( buttonEntry.m_nIdentifier == nButtonId )
		{
			buttonEntry.m_pButton->ForceDepressed( bPressed );
			buttonEntry.m_pButton->SetSelected( bPressed );
			
			if ( bPressed && buttonEntry.m_bToggle )
			{
				ToggleButtonInGroup( buttonEntry.m_pButton, buttonEntry.m_nGroup);
			}
		
			break;
		}
	}
}


//-----------------------------------------------------------------------------
// Select the specified button in the group and de-select all the others.
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::ToggleButtonInGroup( vgui::Panel *pButton, int nGroup ) const
{
	if ( nGroup < 0 )
		return;

	int nNumButtons = m_ButtonSet.Count();
	for ( int iButton = 0; iButton < nNumButtons; ++iButton )
	{
		const ButtonEntry_t &buttonEntry = m_ButtonSet[ iButton ];
		if ( buttonEntry.m_pButton && buttonEntry.m_bToggle && buttonEntry.m_nGroup == nGroup )
		{
			if ( buttonEntry.m_pButton != pButton )
			{
				buttonEntry.m_pButton->ForceDepressed( false );
				buttonEntry.m_pButton->SetSelected( false );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Handle messages relaying button toggle events, processes the event 
// parameters, 
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::OnButtonToggled( KeyValues *params )
{
	Panel *pPanel = reinterpret_cast< Panel * >( params->GetPtr( "panel" ) );
	
	if ( pPanel )
	{
		int nNumButtons = m_ButtonSet.Count();
		for ( int iButton = 0; iButton < nNumButtons; ++iButton )
		{
			ButtonEntry_t &buttonEntry = m_ButtonSet[ iButton ];
			if ( buttonEntry.m_pButton == pPanel )
			{				
				ToggleButtonInGroup( buttonEntry.m_pButton, buttonEntry.m_nGroup );
				if ( buttonEntry.m_pfnCallback )
				{	
					bool bPressed = buttonEntry.m_pButton->IsDepressed();
					buttonEntry.m_pfnCallback( buttonEntry.m_nIdentifier, bPressed, buttonEntry.m_pCallbackData );
				}
				break;
			}
		}		
	}
	
}


//-----------------------------------------------------------------------------
// Handle a button press event, calling the function specified in the as the
// callback in the button entry. The buttonIndex parameter is the index of the
// button entry in the m_ButtonSet array.
//-----------------------------------------------------------------------------
void CGraphEditorToolbar::OnButtonPressed( int buttonIndex )
{
	Assert( buttonIndex < m_ButtonSet.Count() );
	if ( buttonIndex >= m_ButtonSet.Count() )
		return;

	ButtonEntry_t &buttonEntry = m_ButtonSet[ buttonIndex ];
	buttonEntry.m_pfnCallback( buttonEntry.m_nIdentifier, true, buttonEntry.m_pCallbackData );
}

