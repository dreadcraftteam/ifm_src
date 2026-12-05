//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "dmecomictextstyle.h"
#include "comicbooklogging.h"
#include "dmecomicsettings.h"
#include "comicbookcontroller.h"
#include "comicmodelfactory.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicTextStyle, CDmeComicTextStyle );

//-----------------------------------------------------------------------------

void CDmeComicTextStyle::OnConstruction()
{
	m_FontFaceName.Init( this, "fontFaceName" );
	m_FontSize.Init( this, "fontSize" );
	m_ForegroundColor.Init( this, "foregroundColor" );
	m_bIsBold.Init( this, "isBold" );
	m_bIsItalic.Init( this, "isItalic" );

	SetFontFaceSizeColorBoldItalic( "Comic Sans MS", 30.0, Color(0, 0, 0, 255), false, false );
}

void CDmeComicTextStyle::OnDestruction()
{
}

//-----------------------------------------------------------------------------

bool CDmeComicTextStyle::Equals( 
								const char *fontFaceName, 
								float fontSize, 
								Color color, 
								bool isBold, 
								bool isItalic)
{
	int r, g, b, a;
	GetColor().GetColor( r, g, b, a );
	int er, eg, eb, ea;
	color.GetColor( er, eg, eb, ea );
	bool colorIsEqual = ((r == er) && (g == eg) && (r == er) && (a == ea));
	bool fontFaceNameIsEqual = !V_strcmp( fontFaceName, GetFontFaceName() );

	return
		fontFaceNameIsEqual 
		&& (fontSize == GetFontSize())
		&& colorIsEqual
		&& (isBold == IsBold())
		&& (isItalic == IsItalic());
}

CDmeComicTextStyle *CDmeComicTextStyle::Find( 
	bool createIfNotFound,
	const char *fontFaceName, 
	float fontSize, 
	Color color, 
	bool isBold, 
	bool isItalic )
{
	CDmeComicTextStyle *returnTextStyle = NULL;
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	// CDmaElementArray <CDmeComicTextStyle > styleArray = pSettings->GetStyleArray();

	for( int i = 0; i < pSettings->GetStyleArray().Count(); i++ )
	{
		if( pSettings->GetStyleArray()[i]->Equals( fontFaceName, fontSize, color, isBold, isItalic ) )
		{
			returnTextStyle = pSettings->GetStyleArray()[i];
			break;
		}
	}
	if( createIfNotFound && !returnTextStyle )
	{
		returnTextStyle = CComicModelFactory::CreateTextStyle( pSettings->GetFileId(), 
			fontFaceName, fontSize, color, isBold, isItalic );


		pSettings->GetStyleArray().AddToTail( returnTextStyle );
	}
	return returnTextStyle;
}

CDmeComicTextStyle *CDmeComicTextStyle::FindSameWithFontFaceName( bool createIfNotFound, const char *fontFaceName)
{
	return CDmeComicTextStyle::Find( createIfNotFound,
		fontFaceName,
		GetFontSize(),
		GetColor(),
		IsBold(),
		IsItalic());
}


CDmeComicTextStyle *CDmeComicTextStyle::FindSameWithFontSize( bool createIfNotFound, float fontSize )
{
	return CDmeComicTextStyle::Find( createIfNotFound,
		GetFontFaceName(),
		fontSize,
		GetColor(),
		IsBold(),
		IsItalic());
}

CDmeComicTextStyle *CDmeComicTextStyle::FindSameWithColor( bool createIfNotFound, Color fontColor)
{
	return CDmeComicTextStyle::Find( createIfNotFound,
		GetFontFaceName(),
		GetFontSize(),
		fontColor,
		IsBold(),
		IsItalic());
}

CDmeComicTextStyle *CDmeComicTextStyle::FindSameWithBold( bool createIfNotFound, bool isBold)
{
	return CDmeComicTextStyle::Find( createIfNotFound,
		GetFontFaceName(),
		GetFontSize(),
		GetColor(),
		isBold,
		IsItalic());
}

CDmeComicTextStyle *CDmeComicTextStyle::FindSameWithItalic( bool createIfNotFound, bool isItalic)
{
	return CDmeComicTextStyle::Find( createIfNotFound,
		GetFontFaceName(),
		GetFontSize(),
		GetColor(),
		IsBold(),
		isItalic);
}

//-----------------------------------------------------------------------------

void CDmeComicTextStyle::SetCurrent( CDmeComicTextStyle *newStyle)
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	pSettings->SetCurrentTextStyle( newStyle );
}

CDmeComicTextStyle *CDmeComicTextStyle::Current()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	CDmeComicTextStyle *returnTextStyle = pSettings? pSettings->GetCurrentTextStyle() : NULL;

	if( !returnTextStyle && pSettings )
	{
		returnTextStyle = Find( 
			true,
			pSettings->GetDefaultBalloonFontFaceName(), 
			pSettings->GetDefaultBalloonFontSize(), 
			pSettings->GetDefaultBalloonForegroundColor(),
			pSettings->GetDefaultBalloonFontIsBold(),
			pSettings->GetDefaultBalloonFontIsItalic()
			);
	}

	return returnTextStyle;
}

void CDmeComicTextStyle::UpdateCurrentWithDefaultSettings()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	
	CDmeComicTextStyle *defaultTextStyle = Find( 
		true,
		pSettings->GetDefaultBalloonFontFaceName(), 
		pSettings->GetDefaultBalloonFontSize(), 
		pSettings->GetDefaultBalloonForegroundColor(),
		pSettings->GetDefaultBalloonFontIsBold(),
		pSettings->GetDefaultBalloonFontIsItalic()
		);
	if( defaultTextStyle )
	{
		SetCurrent( defaultTextStyle );
	}
}

//-----------------------------------------------------------------------------

void CDmeComicTextStyle::SetFontFaceSizeColorBoldItalic( 
	const char *fontFaceName, 
	float fontSize, 
	Color color,
	bool isBold,
	bool isItalic )
{
	m_FontFaceName.Set( fontFaceName );
	m_FontSize.Set( fontSize );
	int r, g, b, a;
	color.GetColor( r, g, b, a );
	m_ForegroundColor.Set( Color( r, g, b, a ) );
	m_bIsBold.Set( isBold );
	m_bIsItalic.Set( isItalic );
	UpdateMarkupText();
}

//-----------------------------------------------------------------------------

const char *CDmeComicTextStyle::GetFontFaceName()
{
	return m_FontFaceName.Get();
}

float CDmeComicTextStyle::GetFontSize()
{
	return m_FontSize.Get();
}

Color CDmeComicTextStyle::GetColor()
{
	return m_ForegroundColor.Get();
}

bool CDmeComicTextStyle::IsBold()
{
	return m_bIsBold.Get();
}

bool CDmeComicTextStyle::IsItalic()
{
	return m_bIsItalic.Get();
}

//-----------------------------------------------------------------------------

void CDmeComicTextStyle::UpdateMarkupText()
{
	m_MarkupString.Format("face='%s' size='%d' color='#%02X%02X%02X'",
		m_FontFaceName.Get(),
		(int)(m_FontSize.Get() * 1024),
		m_ForegroundColor.r(),
		m_ForegroundColor.g(),
		m_ForegroundColor.b()
		);
	// DebugLog( "Markup: %s", m_MarkupString.Get());
}

const char *CDmeComicTextStyle::GetSpanArguments()
{
	return m_MarkupString.Get();
}

