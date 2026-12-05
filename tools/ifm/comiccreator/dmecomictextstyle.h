//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTEXTSTYLE_H
#define COMICTEXTSTYLE_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"

class CDmeComicTextStyle : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicTextStyle, CDmElement );

public:
	static CDmeComicTextStyle *Current();
	static void SetCurrent( CDmeComicTextStyle *newStyle);
	static void UpdateCurrentWithDefaultSettings();

	static CDmeComicTextStyle *CDmeComicTextStyle::Find( 
		bool createIfNotFound,
		const char *fontFaceName, 
		float fontSize, 
		Color color, 
		bool isBold, 
		bool isItalic );

	CDmeComicTextStyle *FindSameWithFontFaceName( bool createIfNotFound, const char *fontFaceName );
	CDmeComicTextStyle *FindSameWithFontSize( bool createIfNotFound, float fontSize );
	CDmeComicTextStyle *FindSameWithColor( bool createIfNotFound, Color fontColor );
	CDmeComicTextStyle *FindSameWithBold( bool createIfNotFound, bool isBold);
	CDmeComicTextStyle *FindSameWithItalic( bool createIfNotFound, bool isItalic);

	void SetFontFaceSizeColorBoldItalic( const char *fontFaceName, float fontSize, Color color, bool isBold, bool isItalic );

	const char *GetFontFaceName();
	float GetFontSize();
	Color GetColor();
	bool IsBold();
	bool IsItalic();

	void UpdateMarkupText();
	const char *GetSpanArguments();

private:
	bool CDmeComicTextStyle::Equals( 
		const char *fontFaceName, 
		float fontSize, 
		Color color, 
		bool isBold, 
		bool isItalic);


	CDmaString m_FontFaceName;
	CDmaVar< float > m_FontSize;
	CDmaColor m_ForegroundColor;	
	CDmaVar< bool > m_bIsBold;
	CDmaVar< bool > m_bIsItalic;

	// transient
	CUtlString m_MarkupString;
};

#endif // COMICTEXTSTYLE_H