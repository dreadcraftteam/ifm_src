//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "cairofontface.h"
#include "comicbooklogging.h"
#include "UtlDict.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

// -----------------------------------------------------------------------------

static CUtlDict< cairo_font_face_t *, int> s_FontFaces;

#define NORMALINDICATOR "NORMAL"
#define BOLDINDICATOR "BOLD"
#define ITALICINDICATOR "ITALIC"


void CCairoFontFace::MakeCairoFontName( char *pFontName, bool isBold, bool isItalic, char *pCairoFontName )
{
	char pCairoFontIndicator[7];
	if( isBold )
	{
		V_snprintf( pCairoFontIndicator, 7, "%s", BOLDINDICATOR );
	}
	else if( isItalic )
	{
		V_snprintf( pCairoFontIndicator, 7, "%s", ITALICINDICATOR );
	}
	else
	{
		V_snprintf( pCairoFontIndicator, 7, "%s", NORMALINDICATOR );
	}
	V_snprintf( pCairoFontName, 255, "%s_%s", pFontName, pCairoFontIndicator  );
}

cairo_font_face_t *CCairoFontFace::GetFontFace( char *pFontName, bool isBold , bool isItalic )
{
	char pCairoFontName[255];
	MakeCairoFontName( pFontName, isBold, isItalic, pCairoFontName);

	cairo_font_face_t *returnFontFace = GetFontFaceWithName( pCairoFontName );
	if( returnFontFace == NULL )
	{
		returnFontFace = CreateFontFaceWithName( pCairoFontName, pFontName, isBold, isItalic );
	}

	return returnFontFace;
}

void CCairoFontFace::DestroyAllFontFaces()
{
	cairo_font_face_t *currentFontFace = NULL;

	while( s_FontFaces.Count() > 0 ) 
	{
		currentFontFace = s_FontFaces[ 0 ];
		cairo_font_face_destroy( currentFontFace ), currentFontFace = NULL;
		s_FontFaces.RemoveAt( 0 );
	}
}

//=============================================================================

cairo_font_face_t *CCairoFontFace::CreateFontFaceWithName( char *pCairoFontName, 
														   char *pFontName, 
														   bool isBold, 
														   bool isItalic)
{
	cairo_font_face_t *currentFontFace = CCairoFontFace::GetFontFaceWithName( pCairoFontName );

	if( currentFontFace == NULL ) 
	{
		DebugLog( "Create FontFace '%s'", pCairoFontName );
		int fontHeightInLogicalUnits = 0;
		int fontWidthInLogicalUnits = 0;
		int fontEscapement = 0;
		int fontOrientation = 0;
		int fontWeight = isBold ? FW_BOLD : FW_NORMAL;
		DWORD fontIsUnderline = false;
		DWORD fontIsStrikeOut = false;
		DWORD fontCharSet = DEFAULT_CHARSET;
		DWORD fontOutPrecision = OUT_OUTLINE_PRECIS;
		DWORD fontClipPrecision = CLIP_DEFAULT_PRECIS;
		DWORD outputQuality = ANTIALIASED_QUALITY;
		DWORD fontPitchAndQuality = DEFAULT_PITCH|FF_DONTCARE;
		WCHAR fontNameAsLPCWSTR[255]; 
		V_strtowcs( pFontName, 255, fontNameAsLPCWSTR, 255 );

		HFONT currentHFONT = CreateFontW(
			fontHeightInLogicalUnits, fontWidthInLogicalUnits, fontEscapement, fontOrientation, 
			fontWeight, isItalic, fontIsUnderline, fontIsStrikeOut,
			fontCharSet, fontOutPrecision, fontClipPrecision, 
			outputQuality, fontPitchAndQuality, fontNameAsLPCWSTR ); 

		currentFontFace = cairo_win32_font_face_create_for_hfont( currentHFONT );
		s_FontFaces.Insert( pCairoFontName, currentFontFace );
		DeleteObject( currentHFONT );
	}
	return currentFontFace;
}

cairo_font_face_t *CCairoFontFace::GetFontFaceWithName( char *pCairoFontName )
{
	cairo_font_face_t *currentFontFace = NULL;
	int lookup = s_FontFaces.Find( pCairoFontName );
	if ( lookup != s_FontFaces.InvalidIndex() ) 
	{
		currentFontFace = s_FontFaces[ lookup ];
	}
	return currentFontFace;
}


bool CCairoFontFace::DestroyFontFaceWithName( char *pCairoFontName )
{
	bool returnValue = false;
	cairo_font_face_t *currentFontFace = NULL;
	int lookup = s_FontFaces.Find( pCairoFontName );
	if ( lookup != s_FontFaces.InvalidIndex() ) 
	{
		cairo_font_face_destroy( currentFontFace ), currentFontFace = NULL;
		s_FontFaces.RemoveAt( lookup );
		returnValue = true;
	}
	return returnValue;
}

