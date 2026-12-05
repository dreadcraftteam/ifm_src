//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICVGUIHELPER_H
#define COMICVGUIHELPER_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include "vgui/KeyCode.h"

class CComicVGUIHelper 
{

public:
	static bool IsKeyCodeModifierKey( vgui::KeyCode code );

	static bool IsNoModifierKeyDown();

	static bool IsShiftKeyDown();
	static bool IsControlKeyDown();
	static bool IsAltKeyDown();

	static bool IsOnlyShiftKeyDown();
	static bool IsOnlyControlKeyDown();
	static bool IsOnlyAltKeyDown();

	static void GetCursorPosition( int *x, int *y );
	static void SetMouseCapture( vgui::VPANEL panel );

	static long GetCurrentMilliseconds();
	static void AddTickSignal( vgui::VPANEL panel, int intervalMilliseconds );
	static void RemoveTickSignal( vgui::VPANEL panel );

	static void GetScreenSize( int *width, int *height );

	static bool ConvertWCHARToUTF8( wchar_t unichar, char *pUTF8, int utf8Size );
	static bool IsUTF8MultiByte( char *pUTF8 );
	static int UTF8MultiByteLength( char *pUTF8 );
	static int GetPositionOfCRLFCRLFInUnicode( const wchar_t *pSource );

	// Dialogs
	static void DisplayModalMessageBox( char *pTitle, char *pMessage );

	// Localization
	static void Localize( char *source, int bufferSize, char *destination );
	static void LocalizeWCHAR( wchar_t *source, int bufferSize, wchar_t *destination );

	// KeyValues
	static void DescribeKeyValues( KeyValues *kv );
	static void DescribeMessageList( CUtlVector< KeyValues * >& keyValuesList );
};


#endif // COMICVGUIHELPER_H