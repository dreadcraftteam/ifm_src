//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef CAIROPANGOLAYOUT_H
#define CAIROPANGOLAYOUT_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"
#include "vgui/ISurface.h"


#define LIBCAIRO_EXPORTS
#include <cairo.h>
#include <cairo-win32.h>
#include <math.h>
#include <pango/pangocairo.h>

class CCairoContext;
class CDmeComicTextBox;

class CCairoPangoLayout 
{

public:

	CCairoPangoLayout( CCairoContext *cairoContext );
	~CCairoPangoLayout();

	virtual void SetCairoContext( CCairoContext *cairoContext );
	virtual CCairoContext *GetCairoContext();

	virtual PangoLayout *GetPangoLayout();
	
	virtual void SetDefaultFontFaceNameAndSize( const char *fontFaceName, float fontSize );
	virtual void SetMarkupText( char *markupText );
	
	virtual void SetPixelWidth( float pixelWidth );
	
	virtual const char* GetDefaultFontFaceName();
	virtual float GetDefaultFontSize();

	virtual void SetDisplayEllipsizedMarker( bool displayEllipsizedMarker);

	virtual void SetAlignment( int alignment );
	virtual void SetWrapMode( int wrapMode );

	virtual void GetPangoIndicesOfLine( int line, int *start, int *length );
	
	virtual int GetTotalLineCount( );
	virtual int GetLineOfPangoIndex( int index );

	virtual int GetPangoIndexForLineRelativeToIndex( int index, bool isAbove);
	virtual void GetPangoIndexForPixelXY( CDmeComicTextBox *textBox, 
		float pixelX, 
		float pixelY,
		int *index,
		int *trailing,
		bool *isInside);
	
	virtual void UpdateLayout( CDmeComicTextBox *textBox );

	virtual void GetLayoutOrigin( CDmeComicTextBox *textBox, float *x, float *y );

	virtual void PaintLayout( CDmeComicTextBox *textbox );
	virtual void PaintTextCursorAtPangoIndex( CDmeComicTextBox *textbox, Color *color, float scaleFactor, int pangoIndex );
	virtual void PaintPangoSelection( CDmeComicTextBox *textbox, Color *color , int startIndex, int endIndex );


private:
	virtual void SetEllipsizeAtEnd( bool shouldEllipsizeAtEnd );

	CCairoContext *m_CairoContext;
	
	PangoLayout *m_PangoLayout;
	PangoFontDescription *m_PangoFontDescription;
	
	CUtlString m_DefaultFontFaceName;
	float m_flDefaultFontSize;

	char *m_UTF8MarkupText;

	bool m_bDisplayEllipsizedMarker;

	int m_VisibleLineCount;
};

#endif // CAIROPANGOLAYOUT_H
