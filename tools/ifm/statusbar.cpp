//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "StatusBar.h"
#include "toolutils/ConsolePage.h"
#include "vgui_controls/Label.h"
#include "movieobjects/dmeclip.h"
#include "moviemaker.h"
#include "tier1/KeyValues.h"
#include "MovieDoc.h"
#include "vgui/IVGui.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "StatusBarColorPicker.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/MenuButton.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

struct FPSMenuItem_t
{
	float		m_flFPS;
	char const *m_pText;
	int			m_nMenuItemId;
};

static FPSMenuItem_t g_FPSMenuItems[] =
{
	{  24 / 1.001f, "23.976 fps" },
	{  30 / 1.001f, "29.97 fps" },
	{  60 / 1.001f, "59.94 fps" },
	{ 0.0f, "" },
	{  3.0f, "3 fps" },
	{  6.0f, "6 fps" },
	{  12.0f, "12 fps" },
	{  24.0f, "24 fps" },
	{  72.0f, "72 fps" },
	{ 0.0f, "" },
	{  15.0f, "15 fps" },
	{  30.0f, "30 fps" },
	{  60.0f, "60 fps" },
};

class CFPSMenu : public MenuButton
{
	DECLARE_CLASS_SIMPLE( CFPSMenu, MenuButton );
public:

	CFPSMenu(Panel *parent, const char *panelName, const char *text)
		: BaseClass( parent, panelName, text ), m_pDoc( NULL ), m_nSyncId( -1 )
	{
		g_pMovieMaker->AddDocumentChangedListener( this );

		SetOpenDirection( Menu::UP );

		m_pMenu = new vgui::Menu( this, "fps" );
		m_nSyncId = m_pMenu->AddCheckableMenuItem( "sync", "#FPS_SyncToRenderFrameRate", new KeyValues( "OnToggleSyncFrameRate" ), this );
		m_pMenu->AddSeparator();

		for ( int i = 0; i < ARRAYSIZE( g_FPSMenuItems ); ++i )
		{
			FPSMenuItem_t &item = g_FPSMenuItems[ i ];
			if ( item.m_flFPS != 0.0f )
			{
				KeyValues *pKeyValues = new KeyValues( "OnSetFrameRate" );
				pKeyValues->SetFloat( "framerate", item.m_flFPS );
				item.m_nMenuItemId = m_pMenu->AddCheckableMenuItem( item.m_pText, item.m_pText, pKeyValues, this );
			}
			else
			{
				m_pMenu->AddSeparator();
				item.m_nMenuItemId = -1;
			}
		}

		m_pMenu->SetContentAlignment( Label::a_center );
		SetMenu( m_pMenu );
	}

	virtual void OnShowMenu(Menu *menu)
	{
		BaseClass::OnShowMenu( menu );

		if ( !m_pDoc )
			return;

		bool bIsSynced = m_pDoc->GetSessionSettingEngineSyncedToFixedFPS();

		m_pMenu->SetMenuItemChecked( m_nSyncId, bIsSynced );

		
		DmeFramerate_t framerate = m_pDoc->GetFrameRate();
		float fps = framerate.GetFramesPerSecond();
		
		for ( int i = 0; i < ARRAYSIZE( g_FPSMenuItems ); ++i )
		{
			const FPSMenuItem_t &item = g_FPSMenuItems[ i ];

			if ( item.m_nMenuItemId >= 0 )
			{
				bool check = ( fps == item.m_flFPS );
				m_pMenu->SetMenuItemChecked( item.m_nMenuItemId, check );
			}
		}
		
	}

protected:

	MESSAGE_FUNC( OnToggleSyncFrameRate, "OnToggleSyncFrameRate" )
	{
		if ( !m_pDoc )
			return;
		bool bSynced = m_pDoc->GetSessionSettingEngineSyncedToFixedFPS();
		m_pDoc->SetSessionSettingEngineSyncedToFixedFPS( !bSynced );
	}

	MESSAGE_FUNC_FLOAT( OnSetFrameRate, "OnSetFrameRate", framerate )
	{
		if ( !m_pDoc )
			return;
		m_pDoc->SetSessionFramerate( framerate );
	}

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data )
	{
		m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	}

private:

	CMovieDoc *m_pDoc;

	vgui::Menu *m_pMenu;
	int			m_nSyncId;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CStatusBar::CStatusBar( vgui::Panel *parent, char const *panelName ) 
	: BaseClass( parent, panelName ),
	m_flLastFPSSnapShot( -1.0f ),
	m_bFrameSnapping( false ),
	m_bSnapping( false ),
	m_flLastSnapReasonChangeTime( -1.0f ),
	m_nTransientHintFrame( -1 ),
	m_eTransientHintPriority( TH_PRIORITY_UNKNOWN )
{
	SetVisible( true );
	m_pConsole = new CConsolePage( this, true );
	m_pLabel = new Label( this, "Console", "#BxConsole" );
	m_pInfo = new Label( this, "Info", "" );
	m_pTransientHint = new Label( this, "TransientHint", "" );
	m_pTransientHint->SetVisible( false );
	m_pMemory = new Label( this, "Memory", "" );
	m_pFPS = new CFPSMenu( this, "FPS", "" );
	m_pProgressiveRefinement = new Label( this, "ProgRefine", "" );
	m_pGameTime = new Label( this, "GameTime", "" );
	m_pFrameSnapping = new Button( this, "FrameSnap", "[ Frame Snap Off ]" );
	m_pSnapping = new Button( this, "Snap", "[ Snap Off ]" );
	m_pLastSnapReason = new Label( this, "SnapReason", "" );

	m_pColorBar = new CStatusBarColorPicker( this );

	MakePopup( false );

	g_pMovieMaker->AddDocumentChangedListener( this );

	m_pFrameSnapping->SetCommand( new KeyValues( "ToggleFrameSnapping" ) );
	m_pFrameSnapping->AddActionSignalTarget( this );

	m_pSnapping->SetCommand( new KeyValues( "ToggleSnapping" ) );
	m_pSnapping->AddActionSignalTarget( this );

	UpdateMemoryUsage( 9.999 );
	m_szLastSnapReason[ 0 ] = 0;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CStatusBar::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
	}
	m_pColorBar->SetColors();
}

void CStatusBar::OnDataChanged()
{
	m_pColorBar->SetColors();
}

//-----------------------------------------------------------------------------
// Purpose: Forces console to take up full area except right edge
// Input  :  - 
//-----------------------------------------------------------------------------
void CStatusBar::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	GetSize( w, h );

	int oldw = w;

	w *= 0.40f;

	int x = 8;

	int cw, ch;
	m_pLabel->GetContentSize( cw, ch );
	m_pLabel->SetBounds( x, 4, cw, h - 8 );

	x += cw + 4;

	int consoleWide = w - x - 8;

	m_pConsole->SetBounds( x, 2, consoleWide, h - 4 );

	x += consoleWide + 4;

	int infoW = 100;

	int colorW = m_pColorBar->ComputeRequiredWidth();

	int rightx = oldw - colorW - 10;

	m_pColorBar->SetBounds( rightx, 2, colorW, h - 4 );
	rightx -= infoW;

	rightx -= 20;


	m_pProgressiveRefinement->SetBounds( rightx, 2, infoW, h - 8 );
	rightx -= infoW * 1.5f;
	m_pFPS->SetBounds( rightx, 2, 1.5f * infoW - 2 - 10, h - 6 );
	rightx -= infoW;
	m_pGameTime->SetBounds( rightx, 2, infoW - 2, h - 8 );
	rightx -= infoW;
	m_pMemory->SetBounds( rightx, 2, infoW - 2, h - 8 );
	rightx -= 2 * infoW;
	m_pLastSnapReason->SetBounds( rightx, 2, 2 * infoW - 2, h - 8 );
	rightx -= infoW;
	m_pSnapping->SetBounds( rightx, 4, infoW - 2 - 10, h - 8 );
	rightx -= infoW;
	m_pFrameSnapping->SetBounds( rightx, 4, infoW - 2, h - 8 );

	m_pFrameSnapping->SetKeyBoardInputEnabled( false );
	m_pSnapping->SetKeyBoardInputEnabled( false );

	// These share same bounds
	m_pInfo->SetBounds( x + 2, 2, rightx - x - 4, h - 8 );
	m_pTransientHint->SetBounds( x + 2, 2, rightx - x - 4, h - 8 );
}

void CStatusBar::UpdateMemoryUsage( float mbUsed )
{
	char mem[ 256 ];
	Q_snprintf( mem, sizeof( mem ), "[mem: %.2f Mb]", mbUsed );
	m_pMemory->SetText( mem );
}

//-----------------------------------------------------------------------------
// Purpose: Message map
//-----------------------------------------------------------------------------
void CStatusBar::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	// get the borders we need
	SetBorder(pScheme->GetBorder("ButtonBorder"));

	// get the background color
	SetBgColor(pScheme->GetColor( "StatusBar.BgColor", GetBgColor() ));

	m_pLabel->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pInfo->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pTransientHint->SetFont( pScheme->GetFont( "DefaultVerySmall" ) ); 
	m_pMemory->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pSnapping->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pFrameSnapping->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	
	m_pFPS->SetTextImageIndex( 1 );
	m_pFPS->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pFPS->SetPaintBorderEnabled( false );
	IImage *arrowImage = vgui::scheme()->GetImage( "tools/ifm/icon_properties_linkarrow" , false);
	m_pFPS->SetImageAtIndex( 0, arrowImage , 0 );

	m_pProgressiveRefinement->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pGameTime->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pLastSnapReason->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
}

void CStatusBar::ClearTransientHint()
{
	// Hide transient hint
	m_pTransientHint->SetVisible( false );
	m_eTransientHintPriority = TH_PRIORITY_UNKNOWN;
	m_nTransientHintFrame = -1;
}

void CStatusBar::ShowHint( char const *txt )
{
	if ( txt && *txt )
	{
		ClearTransientHint();	
	}
	m_pInfo->SetText( txt );
}

// Gets cleared after one frame, the ShowHint text, though, overrides this
void CStatusBar::ShowTransientHint( TransientHintPriority_t priority, char const *pText )
{
	char checkbuf[ 2 ];
	m_pInfo->GetText( checkbuf, sizeof( checkbuf ) );
	if ( checkbuf[ 0 ] != 0 )
		return;

	if ( priority >= m_eTransientHintPriority )
	{
		m_eTransientHintPriority = priority;
		m_pTransientHint->SetVisible( true );
		m_pTransientHint->SetText( pText );

		// We need to force the textimage to recompute it's size since we are changing the text on the label
		m_pTransientHint->InvalidateLayout( true );
	}

	int nCurFrame = enginetools	->HostFrameCount();
	m_nTransientHintFrame = nCurFrame;
}


static float GetMemoryUsage();

void CStatusBar::OnThink()
{
	BaseClass::OnThink();

	if ( m_nTransientHintFrame != -1 )
	{
		if ( enginetools->HostFrameCount() != m_nTransientHintFrame )
		{
			ClearTransientHint();
		}
	}
	float curtime = enginetools->GetRealTime();

	char gt[ 32 ];
	Q_snprintf( gt, sizeof( gt ), "[game: %.3f]", enginetools->ServerTime() );
	m_pGameTime->SetText( gt );

	if ( m_pDoc )
	{
		if ( m_bFrameSnapping != m_pDoc->IsUsingFrameSnapping() )
		{
			m_bFrameSnapping = m_pDoc->IsUsingFrameSnapping();
			m_pFrameSnapping->SetText( m_bFrameSnapping ? "[Frame Snap: on]" : "[Frame Snap: off]" );
		}

		bool changed = m_bSnapping != m_pDoc->IsUsingSnapping();
		m_bSnapping = m_pDoc->IsUsingSnapping();
		if ( changed )
		{
			m_pSnapping->SetText( m_bSnapping ? "[Snap: on]" : "[Snap: off]" );
		}

		if ( Q_strcmp( m_pDoc->GetLastSnapReason(), m_szLastSnapReason ) )
		{
			m_flLastSnapReasonChangeTime = curtime;
			Q_strncpy( m_szLastSnapReason, m_pDoc->GetLastSnapReason(), sizeof( m_szLastSnapReason ) );
			m_pLastSnapReason->SetText( m_szLastSnapReason );
		}

		if ( m_flLastSnapReasonChangeTime != -1.0f &&
			curtime - m_flLastSnapReasonChangeTime > 5.0f )
		{ 
			m_flLastSnapReasonChangeTime = -1.0f;
			m_pLastSnapReason->SetText( "" );
		}
	}
	float elapsed = curtime - m_flLastFPSSnapShot;
	if ( elapsed < 0.4f )
		return;

	m_flLastFPSSnapShot = curtime;

	float ft = enginetools->GetRealFrameTime();
	if ( ( ft <= 0.0f ) || ( m_pDoc == NULL ) )
	{
		m_pFPS->SetText( "[fps: ??]" );
	}
	else
	{
		char fps[ 32 ];

		float nDocFps = 0;
		bool bSync = false;
		if ( m_pDoc )
		{
			nDocFps = m_pDoc->GetFrameRate().GetFramesPerSecond();
			bSync = m_pDoc->IsEngineSyncedToFixedFPS();
		}

		Q_snprintf( fps, sizeof( fps ), "[fps:  %.1f/%.2f%s]", 1.0f / ft, nDocFps, bSync ? " sync" : "" );
		m_pFPS->SetText( fps );
	}

	int nTotalSamples  = m_pDoc ? m_pDoc->GetTotalSamples()  : -1;
	int nCurrentSample = m_pDoc ? m_pDoc->GetCurrentSample() : -1;
	if ( ( nTotalSamples == -1 ) || ( nCurrentSample == -1 ) )
	{
		m_pProgressiveRefinement->SetText( "[not rendering]" );
	}
	else
	{
		char samples[ 64 ];
		Q_snprintf( samples, sizeof( samples ), "[sample %d of %d]", clamp(nCurrentSample+1, 0, nTotalSamples), nTotalSamples );
		m_pProgressiveRefinement->SetText( samples );
	}

	UpdateMemoryUsage( GetMemoryUsage() );
}


void CStatusBar::OnToggleFrameSnapping()
{
	m_pDoc->SetUsingFrameSnapping( !m_pDoc->IsUsingFrameSnapping() );
}


void CStatusBar::OnToggleSnapping()
{
	m_pDoc->SetUsingSnapping( !m_pDoc->IsUsingSnapping() );
}


#include <windows.h>
#include <psapi.h>
static float GetMemoryUsage()
{
	PROCESS_MEMORY_COUNTERS counters;
	counters.cb = sizeof( counters );

	if ( GetProcessMemoryInfo( GetCurrentProcess(), &counters, sizeof( counters ) ) )
	{
		return (float)counters.WorkingSetSize / ( 1024.0f * 1024.0f );
	}

	return 0;
}

