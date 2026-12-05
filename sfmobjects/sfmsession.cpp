//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// A class representing session state for the SFM
//
//=============================================================================

#include "sfmobjects/sfmsession.h"
#include "sfmobjects/dmegrapheditorstate.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetimeselection.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "studio.h"


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CSFMSession::CSFMSession()
{
	m_hRoot = NULL;
}


//-----------------------------------------------------------------------------
// Sets the root
//-----------------------------------------------------------------------------
void CSFMSession::SetRoot( CDmElement *pRoot )
{
	m_hRoot = pRoot;
}


//-----------------------------------------------------------------------------
// Creates a new (empty) session
//-----------------------------------------------------------------------------
void CSFMSession::Init()
{
	m_hRoot = NULL;

	// a movie currently consists of: (this is all just temporary until clips take over more completely)
	// a generic "root" node
	//		movie - a clip node whose subclips are the movie sequence
	//		cameras - an array of cameras used throughout the movie
	//		clips - an array of clips used throughout the movie
	CDmElement *pRoot = CreateElement< CDmElement >( "session", DMFILEID_INVALID );
	Assert( pRoot );
	if ( !pRoot )
		return;
	m_hRoot = pRoot;

	// FIXME!
	pRoot->SetValue( "editorType", "ifm" );

	CDmeFilmClip *pFilmClip = CreateElement<CDmeFilmClip>( "sequence", pRoot->GetFileId() );
	Assert( pFilmClip != NULL );
	pFilmClip->SetDuration( DmeTime_t( 60.0f ) );
	pFilmClip->CreateBookmarkSet();

	CDmeTrack *pTrack = pFilmClip->FindOrCreateFilmTrack();
	CDmeFilmClip *pShot = CreateElement<CDmeFilmClip>( "shot", pRoot->GetFileId() );
	pTrack->AddClip( pShot );
	pShot->SetDuration( DmeTime_t( 60.0f ) );
	pShot->CreateBookmarkSet();

	pRoot->SetValue( "activeClip", pFilmClip );

	pRoot->AddAttributeElementArray< CDmElement >( "miscBin" );
	pRoot->AddAttributeElementArray< CDmeCamera >( "cameraBin" );
	pRoot->AddAttributeElementArray< CDmeClip >( "clipBin" );

	CDmrElementArray<> clipBin( pRoot, "clipBin" );
	clipBin.AddToTail( pFilmClip );

	CreateSessionSettings();
}


//-----------------------------------------------------------------------------
// Shuts down the session
//-----------------------------------------------------------------------------
void CSFMSession::Shutdown()
{
	if ( m_hRoot.Get() )
	{
		if ( m_hRoot->GetFileId() != DMFILEID_INVALID )
		{
			g_pDataModel->RemoveFileId( m_hRoot->GetFileId() );
			m_hRoot = NULL;
		}
	}
}


//-----------------------------------------------------------------------------
// Creates session settings
//-----------------------------------------------------------------------------
void CSFMSession::CreateSessionSettings()
{
	if ( !m_hRoot.Get() )
		return;

	CDmElement *pSettings = m_hRoot->GetValueElement< CDmElement >( "settings" );
	if ( !pSettings )
	{
		pSettings = CreateElement< CDmElement >( "sessionSettings", m_hRoot->GetFileId() );
		m_hRoot->SetValue( "settings", pSettings );
	}

	Assert( pSettings );

	CDmeTimeSelection *ts = NULL;
	if ( !pSettings->HasAttribute( "timeSelection" ) )
	{
		ts = CreateElement< CDmeTimeSelection >( "timeSelection", m_hRoot->GetFileId() );
		pSettings->SetValue( "timeSelection", ts );
	}

	CDmeGraphEditorState *pGraphEditorState = NULL;
	if ( !pSettings->HasAttribute( "graphEditorState" ) )
	{
		pGraphEditorState = CreateElement< CDmeGraphEditorState >( "graphEditorState", m_hRoot->GetFileId() );
		pSettings->SetValue( "graphEditorState", pGraphEditorState );
	}



	if ( !pSettings->HasAttribute( "proceduralPresets" ) )
	{
		CDmeProceduralPresetSettings *ps = CreateElement< CDmeProceduralPresetSettings >( "proceduralPresets", m_hRoot->GetFileId() );
		pSettings->SetValue( "proceduralPresets", ps );
	}

	CreateRenderSettings( pSettings );
	CreatePosterSettings( pSettings );
	CreateMovieSettings( pSettings );
	CreateSharedPresetGroupSettings( pSettings );

	// uisettings are moved to MovieMaker.cpp
}

//-----------------------------------------------------------------------------
// Creates session render settings
//-----------------------------------------------------------------------------
void CSFMSession::CreateRenderSettings( CDmElement *pSettings )
{
	pSettings->AddAttribute( "renderSettings", AT_ELEMENT );

	CDmElement *pRenderSettings = pSettings->GetValueElement< CDmElement >( "renderSettings" );
	if ( !pRenderSettings )
	{
		pRenderSettings = CreateElement< CDmElement >( "renderSettings", pSettings->GetFileId() );
		pSettings->SetValue( "renderSettings", pRenderSettings );
	}
	Assert( pRenderSettings );

	pRenderSettings->InitValue( "frameRate", 24.0f );				// Default framerate
	pRenderSettings->InitValue( "lightAverage", 0 );				// Don't light average by default
	pRenderSettings->InitValue( "modelLod", 0 );					// Don't do model LOD by default
	pRenderSettings->InitValue( "engineCameraEffects", false );		// Use engine camera effects (motion blur and depth of field)
	pRenderSettings->InitValue( "ambientOcclusionMode", 0 );		// Perform ambient occlusion and/or outlining
	pRenderSettings->InitValue( "showAmbientOcclusion", 0 );		// Show just AO/outlining (vs combined with normal scene rendering)
	pRenderSettings->InitValue( "drawGameRenderablesMask", 0xd8 );	// RENDER_GAME_ROPES | RENDER_GAME_BEAMS | RENDER_GAME_WORLD_BRUSHES | RENDER_GAME_WORLD_PROPS
	pRenderSettings->InitValue( "drawToolRenderablesMask", 0x0f );	// RENDER_TOOL_PUPPETS | RENDER_TOOL_EFFECTS | RENDER_TOOL_PARTICLE_SYSTEMS | RENDER_TOOL_LIGHTS
	pRenderSettings->InitValue( "toneMapScale", 1.0f );

	CreateProgressiveRefinementSettings( pRenderSettings );
}


//-----------------------------------------------------------------------------
// Creates session progressive refinement settings
//-----------------------------------------------------------------------------
void CSFMSession::CreateProgressiveRefinementSettings( CDmElement *pRenderSettings )
{
	// Do we already have Progressive refinement settings?
	CDmElement *pRefinementSettings = pRenderSettings->GetValueElement< CDmElement >( "ProgressiveRefinement" );
	if ( !pRefinementSettings )
	{
		pRefinementSettings = CreateElement< CDmElement >( "ProgressiveRefinementSettings", pRenderSettings->GetFileId() );
		pRenderSettings->SetValue( "ProgressiveRefinement", pRefinementSettings );
	}

	// Set up defaults for progressive refinement settings...
	pRefinementSettings->InitValue( "on", true );
	pRefinementSettings->InitValue( "useDepthOfField", true );
	pRefinementSettings->InitValue( "overrideDepthOfFieldQuality", false );
	pRefinementSettings->InitValue( "overrideDepthOfFieldQualityValue", 1 );
	pRefinementSettings->InitValue( "useMotionBlur", true );
	pRefinementSettings->InitValue( "overrideMotionBlurQuality", false );
	pRefinementSettings->InitValue( "overrideMotionBlurQualityValue", 1 );
	pRefinementSettings->InitValue( "useAntialiasing", false );
	pRefinementSettings->InitValue( "overrideShutterSpeed", false );
	pRefinementSettings->InitValue( "overrideShutterSpeedValue", 1.0f / 48.0f );
}


//--------------------------------------------------------------------------------------
// Creates session poster settings and sets some defaults if they weren't already there
//--------------------------------------------------------------------------------------
void CSFMSession::CreatePosterSettings( CDmElement *pRenderSettings )
{
	CDmElement *pPosterSettings = pRenderSettings->GetValueElement< CDmElement >( "posterSettings" );
	if ( !pPosterSettings )
	{
		pPosterSettings = CreateElement< CDmElement >( "posterSettings", pRenderSettings->GetFileId() );
		pRenderSettings->SetValue( "posterSettings", pPosterSettings );
	}

	pPosterSettings->InitValue( "width", 1920 );
	pPosterSettings->InitValue( "height", 1080 );
	pPosterSettings->InitValue( "DPI", 300 );
	pPosterSettings->InitValue( "constrainAspect", true );
	pPosterSettings->InitValue( "heightInPixels", true );
	pPosterSettings->InitValue( "widthInPixels", true );
}

//-------------------------------------------------------------------------------------
// Creates session movie settings and sets some defaults if they weren't already there
//-------------------------------------------------------------------------------------
void CSFMSession::CreateMovieSettings( CDmElement *pRenderSettings )
{
	CDmElement *pMovieSettings = pRenderSettings->GetValueElement< CDmElement >( "movieSettings" );
	if ( !pMovieSettings )
	{
		pMovieSettings = CreateElement< CDmElement >( "movieSettings", pRenderSettings->GetFileId() );
		pRenderSettings->SetValue( "movieSettings", pMovieSettings );
	}

	pMovieSettings->InitValue( "videoTarget", 2 ); // TGA
	pMovieSettings->InitValue( "audioTarget", 2 ); // WAV
	pMovieSettings->InitValue( "stereoscopic", false );
	pMovieSettings->InitValue( "stereoSingleFile", false );
	pMovieSettings->InitValue( "clearDecals", false );
	pMovieSettings->InitValue( "width", 1280 );
	pMovieSettings->InitValue( "height", 720 );
	pMovieSettings->InitValue( "filename", "" );
}

//-------------------------------------------------------------------------------------
// Creates shared preset group settings
//-------------------------------------------------------------------------------------
void CSFMSession::CreateSharedPresetGroupSettings( CDmElement *pRenderSettings )
{
	CDmElement *pPresetGroupSettings = pRenderSettings->GetValueElement< CDmElement >( "sharedPresetGroupSettings" );
	if ( !pPresetGroupSettings )
	{
		pPresetGroupSettings = CreateElement< CDmElement >( "sharedPresetGroupSettings", pRenderSettings->GetFileId() );
		pRenderSettings->SetValue( "sharedPresetGroupSettings", pPresetGroupSettings );
	}

	pPresetGroupSettings->AddAttributeElementArray< CDmePresetGroupInfo >( "presetGroupInfos" );
}


//-----------------------------------------------------------------------------
// Creates a camera
//-----------------------------------------------------------------------------
CDmeCamera *CSFMSession::CreateCamera( const DmeCameraParams_t& params )
{
	CDmeCamera *pCamera = CreateElement< CDmeCamera >( params.name, m_hRoot->GetFileId() );

	// Set parameters
	matrix3x4_t txform;
	AngleMatrix( params.angles, params.origin, txform );

	CDmeTransform *pTransform = pCamera->GetTransform();
	if ( pTransform )
	{
		pTransform->SetTransform( txform );
	}

	pCamera->SetFOVx( params.fov );
	return pCamera;
}


//-----------------------------------------------------------------------------
// Creates a game model
//-----------------------------------------------------------------------------
CDmeGameModel *CSFMSession::CreateEditorGameModel( studiohdr_t *hdr, const Vector &vecOrigin, Quaternion &qOrientation )
{
	char pBaseName[ 256 ];
	Q_FileBase( hdr->name, pBaseName, sizeof( pBaseName ) );

	char pGameModelName[ 256 ];
	Q_snprintf( pGameModelName, sizeof( pGameModelName ), "%s_GameModel", pBaseName );
	CDmeGameModel *pGameModel = CreateElement< CDmeGameModel >( pGameModelName, m_hRoot->GetFileId() );

	char pRelativeModelsFileName[MAX_PATH];
	Q_ComposeFileName( "models", hdr->name, pRelativeModelsFileName, sizeof(pRelativeModelsFileName) );
	pGameModel->SetValue( "modelName", pRelativeModelsFileName );

	CDmeTransform *pTransform = pGameModel->GetTransform();
	if ( pTransform )
	{
		pTransform->SetPosition( vecOrigin );
		pTransform->SetOrientation( qOrientation );
	}

	// create, connect and cache each bone's pos and rot channels
	pGameModel->AddBones( hdr, 0, hdr->numbones );
	return pGameModel;
}
  

