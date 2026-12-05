//======= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
//===============================================================================

#include "cbase.h"
#include "MovieLayoff.h"
#include "SetProgressiveRefinementDialog.h"

#include "vgui_controls/Button.h"
#include "vgui_controls/FileOpenDialog.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/RadioButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui/IVgui.h"
#include "MovieDoc.h"
#include "moviemaker.h"
#include "KeyValues.h"
#include "movieobjects/dmeclip.h"
#include "toolutils/enginetools_int.h"
#include "materialsystem/imaterialsystem.h"
#include "tier2/fileutils.h"
#include "tier1/fmtstr.h"

#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "videocachectrl.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


struct ResolutionDescription_t
{
	char *pName;
	int nWidth;
	int nHeight;
};
ResolutionDescription_t g_resolutions[] =
{
	{ "custom",	   0,    0 },
	{ "NSTC",	 640,  480 },
	{ "PAL",	 768,  576 },
	{ "360p",	 640,  360 },
	{ "480p",	 720,  480 },
	{ "720p",	1280,  720 },
	{ "1080p",	1920, 1080 },
	{ "1556",	2048, 1556 },
};

//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CMovieLayoff::CMovieLayoff( vgui::Panel *parent, const char *panelName, CMovieDoc *pDoc ) :
	BaseClass( parent, panelName ),
	m_pDoc( pDoc )
{
	Assert( m_pDoc );
				 
	SetTitle( "#BxMovieLayoff", true );

	SetPaintEnabled(true);
	SetPaintBackgroundEnabled(true);
	SetVisible( true );
	SetSizeable( false );
	SetCloseButtonVisible( false );
	SetSmallCaption( true );

	m_pCacheVid = new Button( this, "CacheVid", "CacheVid", this, "CacheVid" );
	m_pRecord = new Button( this, "Layoff", "Layoff", this, "layoff" );
	m_pCancel = new Button( this, "Cancel", "Cancel", this, "cancel" );

	m_pChooseFile = new Button( this, "ChooseFileName", "Choose File", this, "OnChooseFile" );

	m_pProgressiveRefinementSettings = new Button( this, "ProgressiveRefinementSettings", "Render Settings", this, "OnProgressiveRefinementSettings" );

	m_pAVI = new CheckButton( this, "AVI", "Output .avi file" );
	m_pTGA = new CheckButton( this, "TGA", "Output .tga files" );
	m_pPFM = new CheckButton( this, "PFM", "Output .pfm files" );
	m_pWav = new CheckButton( this, "WAV", "Output .wav file" );
	m_pStereoscopic = new CheckButton( this, "Stereoscopic", "Stereoscopic" );
	m_pClearDecals = new CheckButton( this, "ClearDecals", "Clear Decals" );
	m_pShutterspeedOverride = new CheckButton( this, "ShutterspeedOverride", "Override Shutter Speed:" ); // TODO - move this to progressive refinement dialog - jd

	m_pRenderOnlySelectedClips = new CheckButton( this, "RenderOnlySelectedClips", "Render Only Selected Clips" );

	m_pStereoSingleFile = new RadioButton( this, "StereoSingleFile", "StereoSingleFile" );
	m_pStereoTwoFiles = new RadioButton( this, "StereoTwoFiles", "StereoTwoFiles" );

	// Draw checkboxes
	m_pDrawPlayers = new CheckButton( this, "DrawPlayers", "Draw Players" );
	m_pDrawNPCs = new CheckButton( this, "DrawNPCs", "Draw NPCs" );
	m_pDrawOtherEntities = new CheckButton( this, "DrawOtherEntities", "Draw Other Entities" );
	m_pDrawRopes = new CheckButton( this, "DrawRopes", "Draw Ropes" );
	m_pDrawBeams = new CheckButton( this, "DrawBeams", "Draw Beams" );
	m_pDrawGameParticleSystems = new CheckButton( this, "DrawGameParticleSystems", "Draw Particle Systems" );
	m_pDrawWorldBrushes = new CheckButton( this, "DrawWorldBrushes", "Draw World Brush Models" );
	m_pDrawWorldProps = new CheckButton( this, "DrawWorldProps", "Draw World Static Props" );

	m_pDrawPuppets = new CheckButton( this, "DrawPuppets", "Draw Puppets" );
	m_pDrawEffects = new CheckButton( this, "DrawEffects", "Draw Effects" );
	m_pDrawParticleSystems = new CheckButton( this, "DrawParticleSystems", "Draw Particle Systems" );
	m_pDrawLights = new CheckButton( this, "DrawLights", "Draw Lights" );

	m_pFileName = new TextEntry( this, "FileName" );

	m_pStartFrame = new TextEntry( this, "StartFrame" );
	m_pStartFrame->SetAllowNumericInputOnly( true );

	m_pEndFrame = new TextEntry( this, "EndFrame" );
	m_pEndFrame->SetAllowNumericInputOnly( true );

	m_pOutputFramerate = new TextEntry( this, "Framerate" );
	m_pOutputFramerate->SetText( "" );
	m_pOutputFramerate->SetAllowNumericInputOnly( true );

	m_pFrame = new ComboBox( this, "FrameSelect", 2, false );
	m_pFrame->AddItem( "seconds", NULL );
	m_pFrame->AddItem( "frames", NULL );
	m_pFrame->ActivateItemByRow( 0 );
	m_pFrame->AddActionSignalTarget( this );

	m_pStartLabel = new Label( this, "StartLabel", "Start Time" );
	m_pEndLabel = new Label( this, "EndLabel", "End Time" );

	m_pShutterspeed = new TextEntry( this, "Shutterspeed" ); // TODO - move this to progressive refinement dialog - jd
	m_pShutterspeed->SetText( "" );
	m_pShutterspeed->SetAllowNumericInputOnly( true );

	m_pOutputWidth = new TextEntry( this, "OutputWidth" );
	m_pOutputWidth->SetText( "" );
	m_pOutputWidth->SetAllowNumericInputOnly( true );

	m_pOutputHeight = new TextEntry( this, "OutputHeight" );
	m_pOutputHeight->SetText( "" );
	m_pOutputHeight->SetAllowNumericInputOnly( true );

	int nRenderWidth, nRenderHeight;
	g_pMovieMaker->GetLayoffSize( &nRenderWidth, &nRenderHeight );
	m_pSizeType = new ComboBox( this, "SizeType", ARRAYSIZE( g_resolutions ), false );
	for ( int i = 0; i < ARRAYSIZE( g_resolutions ); ++i )
	{
		ResolutionDescription_t &rd = g_resolutions[ i ];
		int nItemID = m_pSizeType->AddItem( rd.pName, NULL );
		Assert( nItemID == i );
		if ( nRenderHeight < rd.nHeight || nRenderWidth < rd.nWidth )
		{
			m_pSizeType->SetItemEnabled( nItemID, false );
		}
	}
	m_pSizeType->ActivateItem( 5 ); // 720p
	m_pSizeType->AddActionSignalTarget( this );

	LoadControlSettings( "resource/BxMovieRecord.res" );

	UpdateDefaults();

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	g_pMovieMaker->AddDocumentChangedListener( this );
	
	// Enable video caching only if available
	m_pCacheVid->SetEnabled( g_pVideoCacheCtrl != NULL );

	DoModal();
}

void CMovieLayoff::UpdateDefaults()
{
	char buf[512];

	const char *pMovieFilename = m_pDoc->GetSessionMovieFilename();
	if ( pMovieFilename != NULL && *pMovieFilename != '\0' )
	{
		Q_StripExtension( pMovieFilename, buf, sizeof(buf) );
		m_pFileName->SetText( buf );
	}
	else if ( m_pDoc->GetFileName() != NULL && Q_IsAbsolutePath( m_pDoc->GetFileName() ) )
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

	VideoFileType_t videoTarget = m_pDoc->GetSessionMovieVideoTarget();
	m_pAVI->SetSelected( videoTarget == VIDEO_FILE_TYPE_AVI );
	m_pTGA->SetSelected( videoTarget == VIDEO_FILE_TYPE_TGA );
	m_pPFM->SetSelected( videoTarget == VIDEO_FILE_TYPE_PFM );

	AudioFileType_t audioTarget = m_pDoc->GetSessionMovieAudioTarget();
	m_pWav->SetSelected( audioTarget == AUDIO_FILE_TYPE_WAV );

	m_pStereoscopic->SetSelected( m_pDoc->GetSessionMovieStereoscopic() );

	// Only enable if we're doing stereo layoff
	m_pStereoSingleFile->SetEnabled( m_pStereoscopic->IsSelected() );
	m_pStereoTwoFiles  ->SetEnabled( m_pStereoscopic->IsSelected() );

	// Default to two file stream
	m_pStereoSingleFile->SetSelected(  m_pDoc->GetSessionMovieStereoSingleFile() );
	m_pStereoTwoFiles  ->SetSelected( !m_pDoc->GetSessionMovieStereoSingleFile() );

	m_pClearDecals->SetSelected( m_pDoc->GetSessionMovieClearDecals() );

	m_pShutterspeedOverride->SetSelected( m_pDoc->SessionOverrideShutterSpeed() ); // TODO - move this to progressive refinement dialog - jd

	m_bSpecifyTime = true;
	m_pFrame->ActivateItemByRow( 0 );

	// If there are selected clips then use the clip selection to determine the start and end time, otherwise 
	// use the previously selected times or the sequence start and end if no times have been selected previously.
	CUtlVector< CDmeFilmClip * > selectedClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedClips );

	int numSelectedClips = selectedClips.Count();

	if ( numSelectedClips > 0 )
	{
		m_bSelectedClips = true;

		// Get the start time from the first clip. The selection array is sorted by time, 
		// so the first clip in the array is also the first clip with respect to time.
		m_StartTime = selectedClips[0]->GetStartTime();

		// Get the end time from the last clip, but subtract 2/10th msec 
		// to make sure we don't get the first frame of the next clip.
		m_EndTime = selectedClips[numSelectedClips - 1]->GetEndTime() - DmeTime_t(2);
	}
	else
	{
		m_bSelectedClips = false;
		m_StartTime = m_pDoc->GetCurrentMovie()->GetStartTime();
		m_EndTime = m_pDoc->GetCurrentMovie()->GetEndTime();
	}

	m_pRenderOnlySelectedClips->SetSelected( m_bSelectedClips );
	m_pRenderOnlySelectedClips->SetEnabled( m_bSelectedClips );

	if ( m_StartTime == DMETIME_INVALID )
	{
		m_StartTime.SetSeconds( m_pDoc->GetCurrentMovie()->GetStartTime().GetSeconds() );
	}
	if ( m_EndTime == DMETIME_INVALID )
	{
		m_EndTime.SetSeconds( m_pDoc->GetCurrentMovie()->GetEndTime().GetSeconds() );
	}

	UpdateTimeUIElements( m_bSpecifyTime, m_StartTime, m_EndTime );

	// Clamp to size of offscreen buffers allocated by movie maker
	int nMaxWidth, nMaxHeight;
	g_pMovieMaker->GetPreviewSize( &nMaxWidth, &nMaxHeight );
	int nWidth  = max( min( m_pDoc->GetSessionMovieWidth(),  nMaxWidth  ), 0);
	int nHeight = max( min( m_pDoc->GetSessionMovieHeight(), nMaxHeight ), 0);

	Q_snprintf( buf, sizeof( buf ), "%d", nWidth );
	m_pOutputWidth->SetText( buf );
	Q_snprintf( buf, sizeof( buf ), "%d", nHeight );
	m_pOutputHeight->SetText( buf );

	bool bSetSizeType = false;
	for ( int i = 1; i < ARRAYSIZE( g_resolutions ); ++i ) // skip custom
	{
		ResolutionDescription_t &rd = g_resolutions[ i ];
		if ( nWidth == rd.nWidth && nHeight == rd.nHeight )
		{
			m_pSizeType->ActivateItem( i );
			bSetSizeType = true;
			break;
		}
	}
	if ( !bSetSizeType )
	{
		m_pSizeType->ActivateItem( 0 ); // custom
	}

	// Pick fps from previous run of dialog if there was one, otherwise the document framerate
	DmeFramerate_t framerate = m_pDoc->GetFrameRate();
	Q_snprintf( buf, sizeof(buf), "%.2f", framerate.GetFramesPerSecond() );
	m_pOutputFramerate->SetText( buf );

	DmeTime_t shutterSpeed = m_pDoc->GetShutterSpeed();
	Q_snprintf( buf, sizeof(buf), "%.6f", shutterSpeed.GetSeconds() );
	m_pShutterspeed->SetText( buf ); // TODO - move this to progressive refinement dialog - jd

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
}


//-----------------------------------------------------------------------------
// Document changed
//-----------------------------------------------------------------------------
void CMovieLayoff::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}


//-----------------------------------------------------------------------------
// Called when the combo box changes
//-----------------------------------------------------------------------------
void CMovieLayoff::OnTextChanged( KeyValues *data )
{
	Panel *pPanel = (Panel *)data->GetPtr( "panel", NULL );
	if ( pPanel == m_pFrame )
	{
		OnTimeComboChanged( data );
		return;
	}
	if ( pPanel == m_pSizeType )
	{
		OnSizeComboChanged( data );
		return;
	}
	if (( pPanel == m_pOutputWidth ) || ( pPanel == m_pOutputHeight ))
	{
		m_pSizeType->ActivateItemByRow( 0 );
		return;
	}
}



void CMovieLayoff::UpdateTimeUIElements( bool bSpecifyTime, DmeTime_t startTime, DmeTime_t endTime )
{
	DmeFramerate_t framerate = m_pDoc->GetFrameRate();
	char temp[512];
	m_pOutputFramerate->GetText( temp, sizeof(temp) );
	float flFrameRate = atof( temp );
	if ( flFrameRate > 0.0f )
	{
		framerate.SetFramerate( flFrameRate );
	}

	if ( bSpecifyTime )
	{
		m_pStartLabel->SetText( "Start Time" );
		m_pEndLabel->SetText( "End Time" );

		startTime.Clamp( DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );
		Q_snprintf( temp, sizeof(temp), "%.3f", startTime.GetSeconds() );
		m_pStartFrame->SetText( temp );

		endTime.Clamp( DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );
		Q_snprintf( temp, sizeof(temp), "%.3f", endTime.GetSeconds() );
		m_pEndFrame->SetText( temp );
	}
	else
	{
		m_pStartLabel->SetText( "Start Frame" );
		m_pEndLabel->SetText( "End Frame" );

		int nStartFrame = startTime.CurrentFrame( framerate );
		Q_snprintf( temp, sizeof(temp), "%d", nStartFrame );
		m_pStartFrame->SetText( temp );

		int nEndFrame = endTime.CurrentFrame( framerate );
		Q_snprintf( temp, sizeof(temp), "%d", nEndFrame );
		m_pEndFrame->SetText( temp );
	}
}

//-----------------------------------------------------------------------------
// Called when the time combo box changes
//-----------------------------------------------------------------------------
void CMovieLayoff::OnTimeComboChanged( KeyValues *data )
{
	const char *text = data->GetString( "text", "" );
	bool bSpecifyTime = !Q_stricmp( text, "seconds" ); 
	if ( m_bSpecifyTime == bSpecifyTime )
		return;

	m_bSpecifyTime = bSpecifyTime;

	UpdateTimeUIElements( m_bSpecifyTime, m_StartTime, m_EndTime );
}


//-----------------------------------------------------------------------------
// Called when the size combo box changes
//-----------------------------------------------------------------------------
void CMovieLayoff::OnSizeComboChanged( KeyValues *data )
{
	int nActiveItem = m_pSizeType->GetActiveItem();
	if ( nActiveItem == 0 )
		return;

	m_pOutputWidth ->SetText( CFmtStr( "%d", g_resolutions[ nActiveItem ].nWidth ) );
	m_pOutputHeight->SetText( CFmtStr( "%d", g_resolutions[ nActiveItem ].nHeight ) );
}


//-----------------------------------------------------------------------------
// Used to update enable state on the record button
//-----------------------------------------------------------------------------
void CMovieLayoff::OnTick()
{
	BaseClass::OnTick();

	if ( !m_pDoc )
		return;

	char sz[ 256 ];
	m_pFileName->GetText( sz, sizeof(sz) );

	bool bOutputSelected = ( sz[0] != 0 ) && ( m_pAVI->IsSelected() || m_pTGA->IsSelected() || m_pWav->IsSelected() || m_pPFM->IsSelected() );
	m_pRecord->SetEnabled( bOutputSelected );

	m_pStartFrame->SetEnabled( !m_pRenderOnlySelectedClips->IsSelected() );
	m_pEndFrame  ->SetEnabled( !m_pRenderOnlySelectedClips->IsSelected() );
	m_pFrame     ->SetEnabled( !m_pRenderOnlySelectedClips->IsSelected() );

	// Only allow text entry for shutterspeed if override is checked
	m_pShutterspeed->SetEnabled ( m_pShutterspeedOverride->IsSelected() ); // TODO - move this to progressive refinement dialog - jd
	m_pShutterspeed->SetEditable( m_pShutterspeedOverride->IsSelected() ); // TODO - move this to progressive refinement dialog - jd

	// Only enable if we're doing stereo layoff
	m_pStereoSingleFile->SetEnabled( m_pStereoscopic->IsSelected() );
	m_pStereoTwoFiles->SetEnabled( m_pStereoscopic->IsSelected() );

//	m_pStereoSingleFile->SetSelected( false );
//	m_pStereoTwoFiles->SetSelected( true );

}


//-----------------------------------------------------------------------------
// Brings up a picker for the selected file
//-----------------------------------------------------------------------------
void CMovieLayoff::OnChooseFile()
{		  
	// Compute starting directory
	char pStartingDir[ MAX_PATH ];
	m_pFileName->GetText( pStartingDir, sizeof(pStartingDir) );
	Q_StripFilename( pStartingDir );

	FileOpenDialog *pFileOpenDialog = new FileOpenDialog( this, "Choose Output File", false );
	pFileOpenDialog->AddFilter( "*.avi;*.tga;*.pfm;*.wav", "Layoff Files (*.avi;*.tga,*.pfm,*.wav)", true );
	pFileOpenDialog->AddFilter( "*.*", "All Files (*.*)", false );
	pFileOpenDialog->SetStartDirectory( pStartingDir );
	pFileOpenDialog->AddActionSignalTarget( this );
	pFileOpenDialog->DoModal( true );
}



//-----------------------------------------------------------------------------
// Brings up a picker for the selected file
//-----------------------------------------------------------------------------
void CMovieLayoff::OnProgressiveRefinementSettings()
{
	CSetProgressiveRefinementDialog *pProgressiveRefinementDialog = new CSetProgressiveRefinementDialog( this, "ProgressiveRefinementSettings", m_pDoc );
	pProgressiveRefinementDialog->AddActionSignalTarget( this );
	pProgressiveRefinementDialog->SetDeleteSelfOnClose( true );
	pProgressiveRefinementDialog->DoModal();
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
void CMovieLayoff::OnFileSelected( const char *pFullPath )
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
// Starts layoff
//-----------------------------------------------------------------------------
void CMovieLayoff::OnCommand( const char *cmd )
{
	bool bDoLayoff = !Q_stricmp( cmd, "layoff" );
	bool bDoApply  = !Q_stricmp( cmd, "Apply" );
	bool bDoCacheVid = !Q_stricmp( cmd, "CacheVid" );

	if ( bDoLayoff || bDoApply || bDoCacheVid )
	{
		// Need to invoke a layoff, of a "special" sort
		if ( bDoCacheVid ) bDoLayoff = true;
		
		if ( m_pDoc )
		{
			char sz[ 256 ];

			LayoffInfo_t info;

			m_pOutputFramerate->GetText( sz, sizeof( sz ) );
			float flFrameRate = atof( sz );
			if ( flFrameRate > 0.0f )
			{
				m_pDoc->SetSessionFramerate( flFrameRate );
			}

			// Shutterspeed override
			m_pDoc->SetSessionOverrideShutterSpeed( m_pShutterspeedOverride->IsSelected() ); // TODO - move this to progressive refinement dialog - jd
			m_pShutterspeed->GetText( sz, sizeof(sz) );
			m_pDoc->SetSessionOverrideShutterSpeedValue( DmeTime_t( atof( sz ) ) );

			info.m_bRenderOnlySelectedClips = m_pRenderOnlySelectedClips->IsSelected();

			if ( bDoCacheVid )		// MGP - Video Cache override
			{
				CUtlVector< CDmeFilmClip* > selected;
				m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
				CDmeFilmClip *pFirstClip = selected[ 0 ];
				info.m_startTime = m_pDoc->GetCurrentMovie()->FromChildMediaTime( pFirstClip->GetStartTime() );
				info.m_endTime   = m_pDoc->GetCurrentMovie()->FromChildMediaTime( pFirstClip->GetEndTime() );
			}
			else if ( m_pRenderOnlySelectedClips->IsEnabled() && m_pRenderOnlySelectedClips->IsSelected() )
			{
				CUtlVector< CDmeFilmClip* > selected;
				m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
				CDmeFilmClip *pFirstClip = selected[ 0 ];
				CDmeFilmClip *pLastClip = selected[ selected.Count() - 1 ];
				info.m_startTime = m_pDoc->GetCurrentMovie()->FromChildMediaTime( pFirstClip->GetStartTime() );
				info.m_endTime   = m_pDoc->GetCurrentMovie()->FromChildMediaTime( pLastClip->GetEndTime() );
			}
			else if ( m_bSpecifyTime )
			{
				m_pStartFrame->GetText( sz, sizeof(sz) );
				info.m_startTime.SetSeconds( atof( sz ) );

				m_pEndFrame->GetText( sz, sizeof(sz) );
				info.m_endTime.SetSeconds( atof( sz ) );
			}
			else
			{
				DmeFramerate_t framerate = m_pDoc->GetFrameRate();

				m_pStartFrame->GetText( sz, sizeof(sz) );
				info.m_startTime = DmeTime_t( atoi( sz ), framerate );

				m_pEndFrame->GetText( sz, sizeof(sz) );
				info.m_endTime = DmeTime_t( atoi( sz ), framerate );
			}

			info.m_startTime = clamp( info.m_startTime, DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );
			info.m_endTime   = clamp( info.m_endTime,   DmeTime_t( 0 ), m_pDoc->GetCurrentMovie()->GetDuration() );

			m_pDoc->SetSessionMovieStereoscopic( m_pStereoscopic->IsSelected() );
			m_pDoc->SetSessionMovieStereoSingleFile( m_pStereoSingleFile->IsSelected() );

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

			m_pDoc->SetSessionMovieClearDecals( m_pClearDecals->IsSelected() );

			info.m_bPoster = false;

			// Clamp to some reasonable size (this means no 1080p for now...)

			m_pOutputWidth->GetText( sz, sizeof( sz ) );
			int nWidth = atoi( sz );
			m_pOutputHeight->GetText( sz, sizeof( sz ) );
			int nHeight = atoi( sz );

			int nMaxWidth, nMaxHeight;
			g_pMovieMaker->GetPreviewSize( &nMaxWidth, &nMaxHeight );

			m_pDoc->SetSessionMovieWidth ( max( min( nWidth , nMaxWidth  ), 320 ) );
			m_pDoc->SetSessionMovieHeight( max( min( nHeight, nMaxHeight ), 240 ) );

			// Save dialog settings
			VideoFileType_t videoFileType =
				bDoCacheVid ? VIDEO_FILE_TYPE_H264 :				// MGP mod to override...
				m_pTGA->IsSelected() ? VIDEO_FILE_TYPE_TGA :			
				m_pPFM->IsSelected() ? VIDEO_FILE_TYPE_PFM :
				m_pAVI->IsSelected() ? VIDEO_FILE_TYPE_AVI :
				VIDEO_FILE_TYPE_NONE;
			m_pDoc->SetSessionMovieVideoTarget( videoFileType );

			AudioFileType_t audioFileType =
				m_pWav->IsSelected() ? AUDIO_FILE_TYPE_WAV :
				m_pAVI->IsSelected() ? AUDIO_FILE_TYPE_AVI :
				AUDIO_FILE_TYPE_NONE;
			m_pDoc->SetSessionMovieAudioTarget( audioFileType );

			m_pFileName->GetText( sz, sizeof( sz ) );
			m_pDoc->SetSessionMovieFilename( sz );

			// Ensure that this directory exists
			char pPathName[MAX_PATH];
			V_ExtractFilePath( sz, pPathName, sizeof( pPathName ) );
			g_pFileSystem->CreateDirHierarchy( pPathName );


			// Fill out video encode params
			
			if ( bDoCacheVid )
			{
				CVideoEncodeSessionParams	encodeParms;
				encodeParms.SetCodec( cVC_H264VideoCodec );
				encodeParms.SetQualty( cVQ_MaxQuality );
				encodeParms.SetFormat( cVFF_R8G8B8_24Bit );
				encodeParms.m_VideoFPSRate = m_pDoc->GetFrameRate().GetFramesPerSecond();
				encodeParms.m_VideoDurationInFrames = -1;
				encodeParms.m_VideoFrameImageWidth = m_pDoc->GetSessionMovieWidth();
				encodeParms.m_VideoFrameImageHeight = m_pDoc->GetSessionMovieHeight();
				encodeParms.m_VideoFrameImageSize = encodeParms.m_VideoFrameImageWidth * encodeParms.m_VideoFrameImageHeight * 3;
				encodeParms.m_nCurrentFrameNo = 0;
				m_pDoc->SetVideoCacheSessionParams( &encodeParms );
			
				ServerVideoHandle_t theHandle = INVALID_VIDEO_HANDLE;
				if ( g_pVideoCacheCtrl->CmdBeginEncodingSession( "D:\\testlayoffMovie-tues1.mov", (int) this, &theHandle, &encodeParms ) )
				{
					m_pDoc->SetVideoCacheSessionHandle( theHandle );
					m_pDoc->SetVideoCacheSessionState( true );
				}
			
			}

			if ( bDoLayoff )
			{
				m_pDoc->LayoffMovie( info );
			}
		}

		if ( bDoLayoff )
		{
			CloseModal();
		}
	}
	else if ( !Q_stricmp( cmd, "cancel" ) )
	{
		CloseModal();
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


CMovieLayoffProgress::CMovieLayoffProgress( vgui::Panel *parent, char const *panelName, CMovieDoc *pDoc ) :
	BaseClass( parent, panelName ),
	m_pDoc( pDoc )
{
	Assert( m_pDoc );

	SetTitle( "#BxMovieLayoffProgress", true );

	SetPaintEnabled( true );
	SetPaintBackgroundEnabled( true );
	SetVisible( true );
	SetSizeable( false );
	SetCloseButtonVisible( false );
	SetSmallCaption( true );

	m_pPercentCompleteLabel	= new Label( this, "PercentCompleteLabel", "Percent Complete:" );
	m_pTimeRemainingLabel	= new Label( this, "TimeRemainingLabel", "Time Remaining:" );

	LoadControlSettings( "resource/BxMovieRecordProgress.res" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	g_pMovieMaker->AddDocumentChangedListener( this );

	DoModal();
}

void CMovieLayoffProgress::OnCommand( char const *cmd )
{
	Assert( !V_stricmp( cmd, "Cancel" ) );

	m_pDoc->EndLayoff();
}

void CMovieLayoffProgress::DoModal()
{
	m_startTime = enginetools->GetRealTime();
	SetProgressFraction( 0.0f );
	BaseClass::DoModal();
}

void CMovieLayoffProgress::SetProgressFraction( float fraction )
{
	float timeRemaining = 0.0f;
	if ( fraction > 0.0f )
	{
		float elapsedTime = enginetools->GetRealTime() - m_startTime;
		timeRemaining = elapsedTime * ( 1.0f - fraction ) / fraction;
	}

	char text[ 256 ];
	const char *pTimeUnits = "seconds";
	if ( timeRemaining > 60.0f )
	{
		timeRemaining /= 60;
		pTimeUnits = "minutes";
		if ( timeRemaining > 60.0f )
		{
			timeRemaining /= 60;
			pTimeUnits = "hours";
		}
	}

	// Make sure time doesn't go negative
	timeRemaining = max( 0.0f, timeRemaining );

	float flPct = min( 100.0f, 100.0f * fraction );

	// The time estimate is pretty noisy at the start...let's just show it after a little while
	if ( flPct > 0.007f ) 
	{
		V_snprintf( text, sizeof( text ), timeRemaining < 10.0f ? "Time Remaining: %2.1f %s" : "Time Remaining: %3.0f %s", timeRemaining, pTimeUnits );
		m_pTimeRemainingLabel->SetText( text );
	}

	V_snprintf( text, sizeof( text ), "Percent Complete: %3d%%", (int) flPct );
	m_pPercentCompleteLabel->SetText( text );
}

//-----------------------------------------------------------------------------
// Document changed
//-----------------------------------------------------------------------------
void CMovieLayoffProgress::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}
