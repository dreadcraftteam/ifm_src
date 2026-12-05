//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comictogglebutton.h"
#include "comicbooklogging.h"
#include <vgui/ISurface.h>
#include "vgui_controls/ImageList.h"
#include <KeyValues.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

#define NormalImageIndex 1
#define SelectedImageIndex 2

CComicToggleButton::CComicToggleButton( Panel *parent, const char *panelName, const char *text ) :
BaseClass( parent, panelName, text), 
m_Images( false ),
m_nClusterID( 0 ),
m_nTag( 0 ),
m_bEnsureExactlyOneIsSelected( false ),
m_bEnsureAtLeastOneIsSelected( false )
{	
}

CComicToggleButton::~CComicToggleButton()
{

}

//-----------------------------------------------------------------------------

void CComicToggleButton::ApplySchemeSettings(IScheme *pScheme) 
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	if( IsSelected() )
	{
		SetImage( m_Images.GetImage( SelectedImageIndex ), 0 );
	} 
	else
	{
		SetImage( m_Images.GetImage( NormalImageIndex ), 0 );
	}
	SetButtonBorderEnabled( false );
	DrawFocusBox( false );

	SetDefaultBorder( pScheme->GetBorder( "ButtonBorder" ) );
	SetDepressedBorder( pScheme->GetBorder( "ButtonBorder" ) );
	SetKeyFocusBorder( pScheme->GetBorder( "ButtonBorder" ) );
}

//-----------------------------------------------------------------------------

int CComicToggleButton::SelectedButtonsInClusterCount()
{
	int returnCounter = 0;
	Panel *parent = GetParent();
	if ( parent )
	{
		int nChildCount = parent->GetChildCount();
		for ( int i = 0; i < nChildCount; ++i )
		{
			CComicToggleButton *sibling = dynamic_cast< CComicToggleButton * >( parent->GetChild( i ) );
			if( sibling && sibling != this && sibling->GetClusterID() == this->GetClusterID() && sibling->IsSelected() )
			{
				returnCounter++;
			}
		}
	}
	return returnCounter;
}

void CComicToggleButton::DoClick()
{
	if( m_bEnsureExactlyOneIsSelected )
	{
		SetSelected( true );	
	}
	if( m_bEnsureAtLeastOneIsSelected )
	{
		if( SelectedButtonsInClusterCount() > 0 )
		{
			SetSelected( !IsSelected() );
		} 
		else
		{
			SetSelected( true );
		}
	}

	ForceDepressed( IsSelected() );

	FireActionSignal();

	// post a button toggled message
	KeyValues *msg = new KeyValues( "ButtonToggled" );
	msg->SetBool( "state" , IsSelected());
	msg->SetInt( "tag" , m_nTag );
	msg->SetInt( "clusterID", m_nClusterID );
	PostActionSignal(msg);

	Repaint();
}

void CComicToggleButton::SetSelected( bool state )
{
	BaseClass::SetSelected( state );

	if( state )
	{
		SetImage( m_Images.GetImage( SelectedImageIndex ), 0 );

		Panel *parent = GetParent();
		if ( m_bEnsureExactlyOneIsSelected && parent )
		{
			int nChildCount = parent->GetChildCount();
			for ( int i = 0; i < nChildCount; ++i )
			{
				CComicToggleButton *sibling = dynamic_cast< CComicToggleButton * >( parent->GetChild( i ) );
				if( sibling 
					&& sibling != this 
					&& sibling->GetClusterID() == this->GetClusterID() 
					&& sibling->IsSelected() )
				{
					sibling->SetSelected( false );
					sibling->ForceDepressed( false );
					sibling->Repaint();
				}
			}
		}
	}
	else
	{
		SetImage( m_Images.GetImage( NormalImageIndex ), 0 );
	}
}

//-----------------------------------------------------------------------------

void CComicToggleButton::SetImageNames( const char *normalName, const char *selectedName )
{
	m_Images.SetImageAtIndex( NormalImageIndex, vgui::scheme()->GetImage( normalName , false) );
	m_Images.SetImageAtIndex( SelectedImageIndex, vgui::scheme()->GetImage( selectedName , false) );
}

void CComicToggleButton::SetClusterID( int newValue )
{
	m_nClusterID = newValue;
}

int CComicToggleButton::GetClusterID( )
{
	return m_nClusterID;
}

void CComicToggleButton::SetTag( int newValue )
{
	m_nTag = newValue;
}

int CComicToggleButton::GetTag( )
{
	return m_nTag;
}

void CComicToggleButton::SetEnsureExactlyOneIsSelected( bool newValue )
{
	m_bEnsureExactlyOneIsSelected = newValue;
}

void CComicToggleButton::SetEnsureAtLeastOneIsSelected( bool newValue )
{
	m_bEnsureAtLeastOneIsSelected = newValue;
}

