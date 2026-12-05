//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTEXTCHAR_H
#define COMICTEXTCHAR_H

#ifdef _WIN32
#pragma once
#endif

#define LIBCAIRO_EXPORTS
#include <cairo.h>
#include <cairo-win32.h>

#include "dmecomictextstyle.h"

class CDmeComicTextChar : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicTextChar, CDmElement );

public:
	virtual void SetWCHAR( wchar_t unichar );
	
	virtual wchar_t GetWCHAR();
	virtual const char *GetUTF8Char();
	virtual bool IsMultiByte();
	virtual int GetCharLength( );

	virtual void SetStyle( CDmeComicTextStyle *pStyle );
	virtual CDmeComicTextStyle *GetStyle();

	virtual void SetFontFaceName( const char *fontFaceName );
	virtual const char *GetFontFaceName();
	virtual void SetFontSize( float fontSize );
	virtual float GetFontSize();
	virtual void SetColor( Color color );
	virtual Color GetColor();
	virtual void SetBold( bool isBold );
	virtual bool IsBold();
	virtual void SetItalic( bool isItalic);
	virtual bool IsItalic();

	virtual bool IsWhitespace();
	virtual bool IsPunctuation();
	virtual bool IsAlphaNumeric();

private:
	CDmaVar < int > m_WCHAR;
	CDmaElement< CDmeComicTextStyle > m_Style;	

	CDmaString m_UTF8Char;
	CDmaVar <bool> m_bIsMultiByte;
};

#endif // COMICTEXTSTRING_H