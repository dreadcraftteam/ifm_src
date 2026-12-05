//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "dmecomictextchar.h"
#include "comicbooklogging.h"
#include "dmecomicsettings.h"
#include "comicvguihelper.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicTextChar, CDmeComicTextChar );

//-----------------------------------------------------------------------------

void CDmeComicTextChar::OnConstruction()
{
	m_WCHAR.Init( this, "wchar");
	m_UTF8Char.Init( this, "char" );
	m_bIsMultiByte.Init( this, "isMultibyte" );
	m_Style.Init( this, "style", FATTRIB_NEVERCOPY );
}

void CDmeComicTextChar::OnDestruction()
{

}

//-----------------------------------------------------------------------------

void CDmeComicTextChar::SetWCHAR( wchar_t unichar )
{
	m_WCHAR.Set( (wint_t)unichar );
	char utf8NullTerminated[7];
	m_bIsMultiByte = CComicVGUIHelper::ConvertWCHARToUTF8( unichar, utf8NullTerminated, sizeof(utf8NullTerminated) );
	m_UTF8Char.Set( utf8NullTerminated );
}

wchar_t CDmeComicTextChar::GetWCHAR()
{
	return (wchar_t)m_WCHAR.Get();
}

const char *CDmeComicTextChar::GetUTF8Char( )
{
	return m_UTF8Char.Get( );
}

int CDmeComicTextChar::GetCharLength( )
{
	return m_UTF8Char.Length();
}

bool CDmeComicTextChar::IsMultiByte()
{
	return m_bIsMultiByte.Get();
}

//-----------------------------------------------------------------------------


void CDmeComicTextChar::SetStyle( CDmeComicTextStyle *pStyle )
{
	m_Style.Set( pStyle );
}

CDmeComicTextStyle *CDmeComicTextChar::GetStyle()
{
	return m_Style;
}

//-----------------------------------------------------------------------------

void CDmeComicTextChar::SetFontFaceName( const char *fontFaceName )
{
	CDmeComicTextStyle *newTextStyle = GetStyle()->FindSameWithFontFaceName( true, fontFaceName);
	SetStyle( newTextStyle );
}

const char *CDmeComicTextChar::GetFontFaceName()
{
	return GetStyle()->GetFontFaceName();
}

void CDmeComicTextChar::SetFontSize( float fontSize )
{
	CDmeComicTextStyle *newTextStyle = GetStyle()->FindSameWithFontSize( true, fontSize );
	SetStyle( newTextStyle );
}

float CDmeComicTextChar::GetFontSize()
{
	return GetStyle()->GetFontSize();
}

void CDmeComicTextChar::SetColor( Color color )
{
	CDmeComicTextStyle *newTextStyle = GetStyle()->FindSameWithColor( true, color);
	SetStyle( newTextStyle );
}

Color CDmeComicTextChar::GetColor()
{
	return GetStyle()->GetColor();
}


void CDmeComicTextChar::SetBold( bool isBold )
{
	CDmeComicTextStyle *newTextStyle = GetStyle()->FindSameWithBold( true, isBold);
	SetStyle( newTextStyle );
}

bool CDmeComicTextChar::IsBold()
{
	return GetStyle()->IsBold();
}

void CDmeComicTextChar::SetItalic( bool isItalic)
{
	CDmeComicTextStyle *newTextStyle = GetStyle()->FindSameWithItalic( true, isItalic);
	SetStyle( newTextStyle );
}

bool CDmeComicTextChar::IsItalic()
{
	return GetStyle()->IsItalic();
}

//-----------------------------------------------------------------------------

bool CDmeComicTextChar::IsWhitespace()
{
	// DebugLog("%s", m_UTF8Char.Get() );
	return (iswspace( (wint_t)m_WCHAR ) != 0);
}

bool CDmeComicTextChar::IsPunctuation()
{
	// DebugLog("%s", m_UTF8Char.Get() );
	return (iswpunct( (wint_t)m_WCHAR ) != 0);
}

bool CDmeComicTextChar::IsAlphaNumeric()
{
	// DebugLog("%s", m_UTF8Char.Get() );
	return (iswalnum( (wint_t)m_WCHAR ) != 0);
}
