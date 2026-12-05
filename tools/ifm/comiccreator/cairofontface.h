//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef CAIROFONTFACE_H
#define CAIROFONTFACE_H

#ifdef _WIN32
#pragma once
#endif

#define LIBCAIRO_EXPORTS
#include <cairo.h>
#include <cairo-win32.h>

class CCairoFontFace 
{

public:
	
	static cairo_font_face_t *GetFontFace( char *pFontName, bool isBold = false, bool isItalic = false); 
	static void DestroyAllFontFaces();

private:
	static void MakeCairoFontName( char *pFontName, bool isBold, bool isItalic, char *pCairoFontName );

	static cairo_font_face_t *CreateFontFaceWithName( char *pCairoName, char *pFontName, bool isBold, bool isItalic );
	static cairo_font_face_t *GetFontFaceWithName( char *pCairoName );
	static bool DestroyFontFaceWithName( char *pCairoName );

};

#endif // CAIROFONTFACE_H
