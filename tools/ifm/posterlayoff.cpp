//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "PosterLayoff.h"
#include "SetProgressiveRefinementDialog.h"

#include "vgui_controls/Button.h"
#include "vgui_controls/FileOpenDialog.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui/IVgui.h"
#include "vgui/ISurface.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "MovieDoc.h"
#include "moviemaker.h"
#include "KeyValues.h"
#include "movieobjects/dmeclip.h"
#include "toolutils/enginetools_int.h"
#include "materialsystem/imaterialsystem.h"
#include "tier2/fileutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;



//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CPosterLayoff::CPosterLayoff( vgui::Panel *parent, char const *panelName, CMovieDoc *pDoc ) :
	BaseClass( parent, panelName ),
	m_pDoc( pDoc )
{
	Assert( m_pDoc );
				 
	SetTitle( "#BxPosterLayoff", true );

	SetPaintEnabled(true);
	SetPaintBackgroundEnabled(true);
	SetVisible( true );
	SetSizeable( false );
	SetCloseButtonVisible( false );
	SetSmallCaption( true );
	
	// Disable the fade so that the window is closed and deleted 
	// immediately so that the viewport is restored immediately.
	SetFadeEffectDisableOverride( true );
	
	m_pRecord = new Button( this, "Layoff", "Layoff", this, "layoff" );
	m_pCancel =  new Button( this, "Cancel", "Cancel", this, "cancel" );

	m_pDoc->StopUpdatingEngineWindow();

	char buf[512];

	m_pChooseFile = new Button( this, "ChooseFileName", "Choose File", this, "OnChooseFile" );

	m_pProgressiveRefinementSettings = new Button( this, "ProgressiveRefinementSettings", "Render Settings", this, "OnProgressiveRefinementSettings" );

	m_pFileName = new TextEntry( this, "FileName" );

	if ( m_pDoc->GetSessionPosterFilename() != NULL && V_strlen( m_pDoc->GetSessionPosterFilename() ) > 0 )
	{
		Q_StripExtension( m_pDoc->GetSessionPosterFilename(), buf, sizeof(buf) );
		m_pFileName->SetText( buf );
	}
	else if ( m_pDoc->GetFileName() != NULL && V_stricmp( m_pDoc->GetFileName(), "untitled" ) != 0 )
	{
		Q_StripExtension( m_pDoc->GetFileName(), buf, sizeof(buf) );
		m_pFileName->SetText( buf );
	}
	else
	{
		// Compute starting directory
		char pStartingDir[ MAX_PATH ];
		GetModSubdirectory( "elements/sessions", pStartingDir, sizeof(pStartingDir) );

		char pAbsDir[ MAX_PATH ];
		Q_MakeAbsolutePath( pAbsDir, sizeof(pAbsDir), "untitled", pStartingDir );
		m_pFileName->SetText( pAbsDir );
	}
	m_pFileName->GotoEndOfLine();

	m_pFrame = new TextEntry( this, "Frame" );
	float flTime = m_pDoc->GetTime().GetSeconds();
	char temp[512];
	Q_snprintf( temp, sizeof(temp), "%.3f", flTime );
	m_pFrame->SetText( temp );
	m_pFrame->SetAllowNumericInputOnly( true );

	m_pFrameType = new ComboBox( this, "FrameType", 2, false );
	m_pFrameType->AddItem( "seconds", NULL );
	m_pFrameType->AddItem( "frames", NULL );
	m_pFrameType->ActivateItemByRow( 0 );
	m_pFrameType->AddActionSignalTarget( this );
	m_bSpecifyTime = true;

	m_pWidthType = new ComboBox( this, "WidthType", 2, false );
	m_pWidthType->AddItem( "pixels", NULL );
	m_pWidthType->AddItem( "inches", NULL );
	m_pWidthType->ActivateItemByRow( 0 );
	m_pWidthType->AddActionSignalTarget( this );
	m_bWidthInPixels = m_pDoc->GetSessionPosterWidthInPixels();

	m_pHeightType = new ComboBox( this, "HeightType", 2, false );
	m_pHeightType->AddItem( "pixels", NULL );
	m_pHeightType->AddItem( "inches", NULL );
	m_pHeightType->ActivateItemByRow( 0 );
	m_pHeightType->AddActionSignalTarget( this );
	m_bHeightInPixels = m_pDoc->GetSessionPosterHeightInPixels();

	m_pFrameLabel = new Label( this, "FrameLabel", "Time" );

	int nDocWidth = m_pDoc->GetSessionPosterWidth();
	m_nWidth = nDocWidth > 1 ? nDocWidth : 1920;

	int nDocHeight = m_pDoc->GetSessionPosterHeight();
	m_nHeight = nDocHeight > 1 ? nDocHeight : 1080;

	int nDocDPI = m_pDoc->GetSessionPosterDPI();
	int nDPI = nDocDPI > 1 ? nDocDPI : 300;

	m_bConstrainAspectRatio = m_pDoc->GetSessionPosterConstrainAspect();

	m_flAspectRatio = (float)m_nHeight / (float)m_nWidth;

	Q_snprintf( buf, sizeof( buf ), "%d", m_nWidth );
	m_pOutputWidth = new TextEntry( this, "OutputWidth" );
	m_pOutputWidth->SetText( buf );
	m_pOutputWidth->SetAllowNumericInputOnly( true );

	Q_snprintf( buf, sizeof( buf ), "%d", m_nHeight );
	m_pOutputHeight = new TextEntry( this, "OutputHeight" );
	m_pOutputHeight->SetText( buf );
	m_pOutputHeight->SetAllowNumericInputOnly( true );

	Q_snprintf( buf, sizeof( buf ), "%d", nDPI );
	m_pOutputDPI = new TextEntry( this, "OutputDPI" );
	m_pOutputDPI->SetText( buf );
	m_pOutputDPI->SetAllowNumericInputOnly( true );

	m_pClearDecals = new CheckButton( this, "ClearDecals", "Clear Decals" );

	// Draw checkboxes
	m_pDrawPlayers = new CheckButton( this, "DrawPlayers", "Draw Players" );
	m_pDrawNPCs = new CheckButton( this, "DrawNPCs", "Draw NPCs" );
	m_pDrawOtherEntities = new CheckButton( this, "DrawOtherEntities", "Draw Other Entities" );
	m_pDrawRopes = new CheckButton( this, "DrawRopes", "Draw Ropes" );
	m_pDrawBeams = new CheckButton( this, "DrawBeams", "Draw Beams" );
	m_pDrawGameParticleSystems = new CheckButton( this, "DrawGameParticleSystems", "Draw Particle Systems" );
	m_pDrawWorldBrushes = new CheckButton( this, "DrawWorldBrushes", "Draw World Brush Models" );
	m_pDrawWorldProps = new CheckButton( this, "DrawWorldBrushes", "Draw World Static Props" );

	m_pDrawPuppets = new CheckButton( this, "DrawPuppets", "Draw Puppets" );
	m_pDrawEffects = new CheckButton( this, "DrawEffects", "Draw Effects" );
	m_pDrawParticleSystems = new CheckButton( this, "DrawParticleSystems", "Draw Particle Systems" );
	m_pDrawLights = new CheckButton( this, "DrawLights", "Draw Lights" );

	m_pConstrainAspectRatio = new CheckButton( this, "ConstrainAspectRatio", "Constrain Aspect Ratio" );

	LoadControlSettings( "resource/BxPosterLayoff.res" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	m_nPosterOutputTexture = vgui::surface()->CreateNewTextureID();

	g_pMovieMaker->AddDocumentChangedListener( this );

	SetDeleteSelfOnClose( true );
	DoModal();
}


//-----------------------------------------------------------------------------
// Shows the dialog in a modal fashion
//-----------------------------------------------------------------------------
void CPosterLayoff::DoModal()
{
	m_pDrawPlayers				->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_PLAYERS ) );
	m_pDrawNPCs					->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_NPCS ) );
	m_pDrawOtherEntities		->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_OTHER_ENTITIES ) );
	m_pDrawRopes				->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_ROPES ) );
	m_pDrawBeams				->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_BEAMS ) );
	m_pDrawGameParticleSystems	->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_PARTICLE_SYSTEMS ) );
	m_pDrawWorldBrushes			->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_WORLD_BRUSHES ) );
	m_pDrawWorldProps			->SetSelected( m_pDoc->IsDrawingGameRenderableInTool( RENDER_GAME_WORLD_PROPS ) );

	m_pDrawPuppets			->SetSelected( m_pDoc->IsDrawingRecordedRenderableInTool( RENDER_TOOL_PUPPETS ) );
	m_pDrawEffects			->SetSelected( m_pDoc->IsDrawingRecordedRenderableInTool( RENDER_TOOL_EFFECTS ) );
	m_pDrawParticleSystems	->SetSelected( m_pDoc->IsDrawingRecordedRenderableInTool( RENDER_TOOL_PARTICLE_SYSTEMS ) );
	m_pDrawLights			->SetSelected( m_pDoc->IsDrawingRecordedRenderableInTool( RENDER_TOOL_LIGHTS ) );

	m_pConstrainAspectRatio->SetSelected( m_bConstrainAspectRatio );

	BaseClass::DoModal();
}


//-----------------------------------------------------------------------------
// Document changed
//-----------------------------------------------------------------------------
void CPosterLayoff::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}


void CPosterLayoff::OnConstrainAspectChanged()
{
	// Rising edge of constraint checkbox, recompute aspect
	if ( m_pConstrainAspectRatio->IsSelected() && !m_bConstrainAspectRatio )
	{
		m_flAspectRatio = (float)GetHeightInPixels() / (float)GetWidthInPixels();
	}

	m_bConstrainAspectRatio = m_pConstrainAspectRatio->IsSelected();
}


void CPosterLayoff::OnCheckButtonChecked( KeyValues *kv )
{
	OnButtonToggled( kv );
}


//-----------------------------------------------------------------------------
// Deals with all check buttons
//-----------------------------------------------------------------------------
void CPosterLayoff::OnButtonToggled( KeyValues *kv )
{
	Panel *pPanel = (Panel*)kv->GetPtr( "panel", NULL );

	if ( pPanel == m_pConstrainAspectRatio )
	{
		OnConstrainAspectChanged();
		return;
	}
}

//-----------------------------------------------------------------------------
// Called when the combo box changes
//-----------------------------------------------------------------------------
void CPosterLayoff::OnTextChanged( KeyValues *data )
{
	Panel *pPanel = (Panel *)data->GetPtr( "panel", NULL );
	if ( pPanel == m_pFrameType )
	{
		OnTimeComboChanged( data );
		return;
	}
	if ( pPanel == m_pWidthType )
	{
		OnSizeComboChanged( data, m_pOutputWidth, m_bWidthInPixels );
		return;
	}
	if ( pPanel == m_pHeightType )
	{
		OnSizeComboChanged( data, m_pOutputHeight, m_bHeightInPixels );
		return;
	}

	if ( pPanel == m_pFrame )
	{
		Repaint();
		return;
	}

	// If time or dimensions change, we need to trigger a repaint to update the thumbnail
	if ( m_pOutputWidth || m_pOutputHeight )
	{
		static bool bFirstTimeThrough = true;

		if ( m_bConstrainAspectRatio )								// Aspect constrained
		{
			if ( m_nWidth != GetWidthInPixels() )					// Width is changing
			{
				SetHeightInPixels( (int)( m_flAspectRatio * (float)GetWidthInPixels() ) );
			}
			else if ( m_nHeight != GetHeightInPixels() )			// Height is changing
			{
				SetWidthInPixels( (int)( (float)GetHeightInPixels() / m_flAspectRatio ) );
			}

			m_nWidth = GetWidthInPixels();
			m_nHeight = GetHeightInPixels();
		}
		else // unconstrained
		{
			m_nWidth = GetWidthInPixels();
			m_nHeight = GetHeightInPixels();
			m_flAspectRatio = (float)m_nHeight / (float)m_nWidth;
		}

		Repaint();
		return;
	}
}

#define THUMBNAIL_REGION_ORIGIN_X	229
#define THUMBNAIL_REGION_ORIGIN_Y	99
#define THUMBNAIL_REGION_HEIGHT		111
#define THUMBNAIL_REGION_WIDTH		207
#define THUMBNAIL_REGION_ASPECT		( (float)THUMBNAIL_REGION_HEIGHT / (float)THUMBNAIL_REGION_WIDTH )


//-----------------------------------------------------------------------------
// Routine to refresh the poster thumbnail which shows up in the dialog itself
// Called when poster dimensions or frame/time text change
//-----------------------------------------------------------------------------
void CPosterLayoff::Paint()
{
	char sz[ 256 ];

	// Grab the time from the dialog
	DmeTime_t time;
	if ( m_bSpecifyTime )
	{
		m_pFrame->GetText( sz, sizeof(sz) );
		time.SetSeconds( atof( sz ) );
	}
	else
	{
		m_pFrame->GetText( sz, sizeof(sz) );
		time = DmeTime_t( atoi( sz ), m_pDoc->GetFrameRate() );
	}

	// Clamp within the movie duration
	time = clamp( time, DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );

	if ( ( m_nWidth > 0 ) && ( m_nHeight > 0 ) )
	{
		int nThumbWidth, nThumbHeight, nThumbX, nThumbY;
		if ( m_flAspectRatio > THUMBNAIL_REGION_ASPECT ) // Poster is higher aspect than the region in the dialog
		{
			nThumbHeight = THUMBNAIL_REGION_HEIGHT;
			nThumbWidth  = nThumbHeight / m_flAspectRatio;
			nThumbY = THUMBNAIL_REGION_ORIGIN_Y;
			nThumbX = THUMBNAIL_REGION_ORIGIN_X + (THUMBNAIL_REGION_WIDTH - nThumbWidth ) / 2;
		}
		else // If poster is wider aspect than thumbnail region in the dialog
		{
			nThumbWidth  = THUMBNAIL_REGION_WIDTH;
			nThumbHeight = nThumbWidth * m_flAspectRatio;
			nThumbX = THUMBNAIL_REGION_ORIGIN_X; 
			nThumbY = THUMBNAIL_REGION_ORIGIN_Y + (THUMBNAIL_REGION_HEIGHT - nThumbHeight ) / 2;
		}

		// Only bother with the thumbnail if we're going to have a valid rectangle to paint
		if ( (nThumbHeight > 1) && (nThumbWidth > 1) )
		{
			// Figure out the epsilons as a function of the preview surface 
			// (where the poster thumbnail will be rendered into a subrect)
			int nPreviewWidth, nPreviewHeight;
			g_pMovieMaker->GetPreviewSize( &nPreviewWidth, &nPreviewHeight );
			float flWidthEpsilon = 0.5f / (float) nPreviewWidth;
			float flHeightEpsilon = 0.5f / (float) nPreviewHeight;

			// Get the doc to generate a thumbnail through the poster path
			m_pDoc->CompositeAndLayoffPoster( nThumbWidth, nThumbHeight, time, true );

			// Clear the thumbnail area and draw inset nThumbWidth x nThumbHeight preview at (nThumbX, nThumbY)
			g_pMatSystemSurface->DrawSetTextureMaterial( m_nPosterOutputTexture, g_pMovieMaker->GetThumbnailMaterial() );

			vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
			vgui::surface()->DrawTexturedSubRect( nThumbX, nThumbY, nThumbX + nThumbWidth, nThumbY + nThumbHeight,
												flWidthEpsilon, flHeightEpsilon,
												(nThumbWidth / (float) nPreviewWidth) - flWidthEpsilon,
												(nThumbHeight / (float) nPreviewHeight) - flHeightEpsilon );

		}
	}
}


//-----------------------------------------------------------------------------
// Returns the current DPI
//-----------------------------------------------------------------------------
int CPosterLayoff::GetDPI( )
{
	char temp[512];
	m_pOutputDPI->GetText( temp, sizeof(temp) );
	int nDPI = atoi( temp );
	if ( nDPI <= 0 )
	{
		nDPI = 300;
	}
	return nDPI;
}


//-----------------------------------------------------------------------------
// Called when the size combo box changes
//-----------------------------------------------------------------------------
void CPosterLayoff::OnSizeComboChanged( KeyValues *data, vgui::TextEntry *pTextEntry, bool &bSizeInPixels )
{
	const char *text = data->GetString( "text", "" );
	bool bNewSizeInPixels = !Q_stricmp( text, "pixels" ); 
	if ( bSizeInPixels == bNewSizeInPixels )
		return;

	bSizeInPixels = bNewSizeInPixels;

	char temp[512];
	int nDPI = GetDPI();
	if ( !bSizeInPixels )
	{
		pTextEntry->GetText( temp, sizeof(temp) );
		float flInches = (float)atol( temp ) / (float)nDPI;
		Q_snprintf( temp, sizeof(temp), "%.3f", flInches );
		pTextEntry->SetText( temp );
	}
	else
	{
		pTextEntry->GetText( temp, sizeof(temp) );
		int nPixels = (int)( atof( temp ) * nDPI + 0.5f );
		Q_snprintf( temp, sizeof(temp), "%d", nPixels );
		pTextEntry->SetText( temp );
	}
}


//-----------------------------------------------------------------------------
// Called when the time combo box changes
//-----------------------------------------------------------------------------
void CPosterLayoff::OnTimeComboChanged( KeyValues *data )
{
	const char *text = data->GetString( "text", "" );
	bool bSpecifyTime = !Q_stricmp( text, "seconds" ); 
	if ( m_bSpecifyTime == bSpecifyTime )
		return;

	m_bSpecifyTime = bSpecifyTime;
	char temp[512];

	DmeFramerate_t framerate = m_pDoc->GetFrameRate();
	if ( m_bSpecifyTime )
	{
		m_pFrameLabel->SetText( "Time" );

		m_pFrame->GetText( temp, sizeof(temp) );
		int frame = atol( temp );
		DmeTime_t time( frame, framerate );
		time = clamp( time, DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );
		Q_snprintf( temp, sizeof(temp), "%.3f", time.GetSeconds() );
		m_pFrame->SetText( temp );
	}
	else
	{
		m_pFrameLabel->SetText( "Frame" );

		m_pFrame->GetText( temp, sizeof(temp) );
		DmeTime_t time( atof( temp ) );
		int nFrame = time.CurrentFrame( framerate );
		Q_snprintf( temp, sizeof(temp), "%d", nFrame );
		m_pFrame->SetText( temp );
	}

}

	
//-----------------------------------------------------------------------------
// Used to update enable state on the record button
//-----------------------------------------------------------------------------
void CPosterLayoff::OnTick()
{
	BaseClass::OnTick();

	if ( !m_pDoc )
		return;

	char sz[ 256 ];
	m_pFileName->GetText( sz, sizeof(sz) );
	m_pRecord->SetEnabled( ( sz[0] != 0 ) );

	m_pDoc->StopUpdatingEngineWindow();

}


//-----------------------------------------------------------------------------
// Brings up a picker for the selected file
//-----------------------------------------------------------------------------
void CPosterLayoff::OnChooseFile()
{		  
	// Compute starting directory
	char pStartingDir[ MAX_PATH ];
	m_pFileName->GetText( pStartingDir, sizeof(pStartingDir) );
	Q_StripFilename( pStartingDir );

	FileOpenDialog *pFileOpenDialog = new FileOpenDialog( g_pMovieMaker->GetRootPanel(), "Choose Output File", false );
	pFileOpenDialog->AddFilter( "*.tga", "Layoff Files (*.tga)", true );
	pFileOpenDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pFileOpenDialog->SetStartDirectory( pStartingDir );
	pFileOpenDialog->AddActionSignalTarget( this );
	pFileOpenDialog->DoModal( true );
}


//-----------------------------------------------------------------------------
// Is it a number?
//-----------------------------------------------------------------------------
static inline bool IsNumber( char c )
{
	return (c >= '0') && (c <= '9');
}


//-----------------------------------------------------------------------------
// We selected a file!
//-----------------------------------------------------------------------------
void CPosterLayoff::OnFileSelected( char const *pFullPath )
{
	if ( !pFullPath || !pFullPath[ 0 ] )
		return;

	char ext[512];
	Q_ExtractFileExtension( pFullPath, ext, sizeof(ext) );

	char buf[512];
	Q_StripExtension( pFullPath, buf, sizeof(buf) );

	// if the extension is .tga, strip 4 suffix numbers
	if ( !Q_stricmp( ext, "tga" ) )
	{
		int nLen = Q_strlen( buf );
		if ( ( nLen > 4 ) && IsNumber( buf[nLen-1] ) && IsNumber( buf[nLen-2] ) && 
			 IsNumber( buf[nLen-3] ) && IsNumber( buf[nLen-4] ) )
		{
			buf[nLen-4] = 0;
		}
	}

	m_pFileName->SetText( buf );
}


//-----------------------------------------------------------------------------
// Brings up a picker for the selected file
//-----------------------------------------------------------------------------
void CPosterLayoff::OnProgressiveRefinementSettings()
{
	CSetProgressiveRefinementDialog *pProgressiveRefinementDialog = new CSetProgressiveRefinementDialog( this, "ProgressiveRefinementSettings", m_pDoc );
	pProgressiveRefinementDialog->AddActionSignalTarget( this );
	pProgressiveRefinementDialog->SetDeleteSelfOnClose( true );
	pProgressiveRefinementDialog->DoModal();
}

int CPosterLayoff::GetWidthInPixels()
{
	char sz[ 256 ];

	int nDPI = GetDPI();
	m_pOutputWidth->GetText( sz, sizeof(sz) );

	if ( m_bWidthInPixels )
		return atoi( sz );

	return (int)( atof( sz ) * nDPI + 0.5f );
}

void CPosterLayoff::SetWidthInPixels( int nPixels )
{
	char sz[ 256 ];

	int nDPI = GetDPI();
	if ( m_bWidthInPixels )
	{
		Q_snprintf( sz, sizeof(sz), "%d", nPixels );
	}
	else // inches
	{
		Q_snprintf( sz, sizeof(sz), "%.3f", (float)nPixels / (float)nDPI );
	}

	m_pOutputWidth->SetText( sz );
}

void CPosterLayoff::SetHeightInPixels( int nPixels )
{
	char sz[ 256 ];

	int nDPI = GetDPI();
	if ( m_bHeightInPixels )
	{
		Q_snprintf( sz, sizeof(sz), "%d", nPixels );
	}
	else // inches
	{
		Q_snprintf( sz, sizeof(sz), "%.3f", (float)nPixels / (float)nDPI );
	}

	m_pOutputHeight->SetText( sz );
}

int CPosterLayoff::GetHeightInPixels()
{
	char sz[ 256 ];

	int nDPI = GetDPI();
	m_pOutputHeight->GetText( sz, sizeof(sz) );

	if ( m_bHeightInPixels )
		return atoi( sz );

	return (int)( atof( sz ) * nDPI + 0.5f );
}


//-----------------------------------------------------------------------------
// Starts layoff
//-----------------------------------------------------------------------------
void CPosterLayoff::OnCommand( char const *cmd )
{
	if ( !Q_stricmp( cmd, "layoff" ) )
	{
		if ( m_pDoc )
		{
			char sz[ 256 ];

			LayoffInfo_t info;
			if ( m_bSpecifyTime )
			{
				m_pFrame->GetText( sz, sizeof(sz) );
				info.m_startTime.SetSeconds( atof( sz ) );
			}
			else
			{
				m_pFrame->GetText( sz, sizeof(sz) );
				info.m_startTime = DmeTime_t( atoi( sz ), m_pDoc->GetFrameRate() );
			}

			info.m_startTime = clamp( info.m_startTime, DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );
			info.m_endTime = info.m_startTime;

			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_PLAYERS,			m_pDrawPlayers->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_NPCS,				m_pDrawNPCs->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_OTHER_ENTITIES,	m_pDrawOtherEntities->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_ROPES,			m_pDrawRopes->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_BEAMS,			m_pDrawBeams->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_PARTICLE_SYSTEMS,	m_pDrawGameParticleSystems->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_WORLD_BRUSHES,	m_pDrawWorldBrushes->IsSelected() );
			m_pDoc->SetDrawGameRenderablesInTool( RENDER_GAME_WORLD_PROPS,		m_pDrawWorldProps->IsSelected() );

			m_pDoc->SetDrawRecordedRenderablesInTool( RENDER_TOOL_PUPPETS,			m_pDrawPuppets->IsSelected() );
			m_pDoc->SetDrawRecordedRenderablesInTool( RENDER_TOOL_EFFECTS,			m_pDrawEffects->IsSelected() );
			m_pDoc->SetDrawRecordedRenderablesInTool( RENDER_TOOL_PARTICLE_SYSTEMS,	m_pDrawParticleSystems->IsSelected() );
			m_pDoc->SetDrawRecordedRenderablesInTool( RENDER_TOOL_LIGHTS,			m_pDrawLights->IsSelected() );

			info.m_bPoster = true;

			m_pDoc->SetSessionMovieClearDecals( m_pClearDecals->IsSelected() );

			m_pDoc->SetSessionPosterWidth( m_nWidth );							//
			m_pDoc->SetSessionPosterHeight( m_nHeight );						//
			m_pDoc->SetSessionPosterDPI( GetDPI() );							//
			m_pDoc->SetSessionPosterConstrainAspect( m_bConstrainAspectRatio );	// Remember the settings for the future
			m_pDoc->SetSessionPosterHeightInPixels( m_bHeightInPixels );		//
			m_pDoc->SetSessionPosterWidthInPixels( m_bWidthInPixels );			//

			m_pFileName->GetText( sz, sizeof( sz ) );
			m_pDoc->SetSessionPosterFilename( sz );

			// Ensure that this directory exists
			char pPathName[MAX_PATH];
			V_ExtractFilePath( sz, pPathName, sizeof( pPathName ) );
			g_pFileSystem->CreateDirHierarchy( pPathName );

			m_pDoc->LayoffMovie( info );
		}
		MarkForDeletion();
		m_pDoc->StartUpdatingEngineWindow();
	}
	else if ( !Q_stricmp( cmd, "cancel" ) )
	{
		MarkForDeletion();
		m_pDoc->StartUpdatingEngineWindow();
	}
	else if ( !Q_stricmp( cmd, "ChooseFile" ) )
	{
		OnChooseFile();
	}
	else if ( !Q_stricmp( cmd, "ProgressiveRefinementSettings" ) )
	{
		OnProgressiveRefinementSettings();
	}
	else
	{
		BaseClass::OnCommand( cmd );
	}
}

void CPosterLayoff::OnClose()
{
	BaseClass::OnClose();
	m_pDoc->StartUpdatingEngineWindow();
}
