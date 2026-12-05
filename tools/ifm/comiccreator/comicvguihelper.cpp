//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookcontroller.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include <vgui/VGUI.h>
#include <vgui_controls/controls.h>
#include "vgui_controls/MessageBox.h"
#include <vgui/IInput.h>
#include <vgui/ISystem.h>
#include <vgui/IVGui.h>
#include <vgui/ISurface.h>
#include "vgui/ilocalize.h"
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!
#include "vstdlib/vstrtools.h"

//-----------------------------------------------------------------------------

bool CComicVGUIHelper::IsKeyCodeModifierKey( vgui::KeyCode code )
{
	return ( code == KEY_RCONTROL || code == KEY_LCONTROL 
		|| code == KEY_RSHIFT || code == KEY_LSHIFT
		|| code == KEY_RALT || code == KEY_LALT);
}

bool CComicVGUIHelper::IsNoModifierKeyDown()
{
	return !IsControlKeyDown() && !IsShiftKeyDown() && !IsAltKeyDown();
}

bool CComicVGUIHelper::IsShiftKeyDown()
{
	return vgui::input()->IsKeyDown( KEY_RSHIFT ) || vgui::input()->IsKeyDown( KEY_LSHIFT );
}

bool CComicVGUIHelper::IsControlKeyDown()
{
	return vgui::input()->IsKeyDown( KEY_RCONTROL ) || vgui::input()->IsKeyDown( KEY_LCONTROL );
}

bool CComicVGUIHelper::IsAltKeyDown()
{
	return vgui::input()->IsKeyDown( KEY_RALT) || vgui::input()->IsKeyDown( KEY_LALT);
}

bool CComicVGUIHelper::IsOnlyShiftKeyDown()
{
	return !IsControlKeyDown() && IsShiftKeyDown() && !IsAltKeyDown();
}

bool CComicVGUIHelper::IsOnlyControlKeyDown()
{
	return IsControlKeyDown() && !IsShiftKeyDown() && !IsAltKeyDown();
}

bool CComicVGUIHelper::IsOnlyAltKeyDown()
{
	return !IsControlKeyDown() && !IsShiftKeyDown() && IsAltKeyDown();
}

//-----------------------------------------------------------------------------

void CComicVGUIHelper::GetCursorPosition( int *x, int *y )
{
	vgui::input()->GetCursorPos( *x, *y );
}

void CComicVGUIHelper::SetMouseCapture( vgui::VPANEL panel )
{
	vgui::input()->SetMouseCapture( panel );
}

//-----------------------------------------------------------------------------

long CComicVGUIHelper::GetCurrentMilliseconds()
{
	return vgui::system()->GetTimeMillis();
}

void CComicVGUIHelper::AddTickSignal( vgui::VPANEL panel, int intervalMilliseconds )
{
	vgui::ivgui()->AddTickSignal( panel, intervalMilliseconds );
}

void CComicVGUIHelper::RemoveTickSignal( vgui::VPANEL panel )
{
	vgui::ivgui()->RemoveTickSignal( panel );
}

//-----------------------------------------------------------------------------

void CComicVGUIHelper::GetScreenSize( int *width, int *height )
{
	vgui::surface()->GetScreenSize( *width, *height );
}

//-----------------------------------------------------------------------------

bool CComicVGUIHelper::ConvertWCHARToUTF8(wchar_t unichar, char *pUTF8, int utf8Size)
{
	wchar_t unicodeNullTerminated[2];
	unicodeNullTerminated[0] = unichar;
	unicodeNullTerminated[1] = 0;

	V_UnicodeToUTF8( unicodeNullTerminated, pUTF8, utf8Size );

	return IsUTF8MultiByte( pUTF8 );
}

bool CComicVGUIHelper::IsUTF8MultiByte(char *pUTF8)
{
	// SLA: test might be too primitive
	return (*pUTF8 & 0xFFFF0000) != 0;
}

int CComicVGUIHelper::UTF8MultiByteLength( char *pUTF8 )
{
	// SLA: test might be too primitive
	return IsUTF8MultiByte( pUTF8 ) ? 2 : 1;
}

int CComicVGUIHelper::GetPositionOfCRLFCRLFInUnicode( const wchar_t *pSource )
{
	int returnValue = -1;
	int pSourceLength = V_wcslen( pSource );
	for( int i=0; i < pSourceLength - 4; i++ )
	{
		if( pSource[ i ] == '\r'
			&& pSource[ i+1 ] == '\n'
			&& pSource[ i+2 ] == '\r'
			&& pSource[ i+3 ] == '\n' )
		{
			returnValue = i;
			break;
		}
	}
	return returnValue;
}

//------------------------------------------------------------------------------

void CComicVGUIHelper::DisplayModalMessageBox( char *pTitle, char *pMessage )
{
	CComicBookController *controller = CComicBookController::SharedController();
	if( controller )
	{
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( pTitle, pMessage, 
			CComicSFMHelper::GetMainToolFromMovieMaker()->GetRootPanel() );
		pMessageBox->SetSmallCaption( false );
		pMessageBox->DoModal();
	}
}

//------------------------------------------------------------------------------

void CComicVGUIHelper::LocalizeWCHAR( wchar_t *source, int bufferSize, wchar_t *destination )
{
	char sourceString[1024];
	V_snprintf( sourceString, 1024, "%S", source );
	char destinationString[1024];
	Localize( sourceString, bufferSize, destinationString );
	g_pVGuiLocalize->ConvertANSIToUnicode( destinationString, destination, bufferSize );
}

void CComicVGUIHelper::Localize( char *source, int bufferSize, char *destination )
{
	wchar_t *localizedWchar= g_pVGuiLocalize->Find( source );
	if( localizedWchar ) 
	{
		V_snprintf( destination, bufferSize, "%S", localizedWchar );
	} 
	else 
	{
		V_snprintf( destination, bufferSize, "%s", source );
	}
}

//-----------------------------------------------------------------------------

void CComicVGUIHelper::DescribeKeyValues( KeyValues *kv )
{
#ifdef _DEBUG
	for ( KeyValues *sub = kv->GetFirstSubKey(); sub; sub = sub->GetNextKey() )
	{
		const char *keyName = sub->GetName();
		keyName;
		switch ( sub->GetDataType() )
		{
		case KeyValues::TYPE_NONE:
			DebugLog( "%s of TYPE_NONE", keyName );
			break;
		case KeyValues::TYPE_STRING:
			DebugLog( "%s = '%s' (TYPE_STRING)", keyName, sub->GetString() );
			break;
		case KeyValues::TYPE_INT:
			DebugLog( "%s = %d (TYPE_INT)", keyName, sub->GetInt() );
			break;
		case KeyValues::TYPE_FLOAT:
			DebugLog( "%s = %f (TYPE_FLOAT)", keyName, sub->GetFloat() );
			break;
		case KeyValues::TYPE_PTR:
			DebugLog( "%s = %p (TYPE_POINTER)", keyName, sub->GetPtr() );
			break;
		case KeyValues::TYPE_WSTRING:
			DebugLog( "%s = %S (TYPE_WSTRING", keyName, sub->GetWString() );
			break;
		case KeyValues::TYPE_COLOR:
			{
				Color clr;
				clr = sub->GetColor();
				DebugLog( "%s = (%d %d %d %d) (TYPE_COLOR)", keyName, clr.r(), clr.g(), clr.b(), clr.a() );
			}
			break;
		default:
			DebugLog( "%s (unknown type %d for describing)", keyName, sub->GetDataType() );
			break;

		}
	}
	DebugLog( " === ");
#endif
}

void CComicVGUIHelper::DescribeMessageList( CUtlVector< KeyValues * >& keyValuesList )
{
#ifdef _DEBUG
	int keyValuesListCount = keyValuesList.Count();
	DebugLog(" === %d items in msglist", keyValuesListCount);
	for ( int i = 0; i < keyValuesListCount; ++i )
	{
		DescribeKeyValues( keyValuesList[ i ] );
	}
#endif
}