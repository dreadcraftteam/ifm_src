//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicsfmhelper.h"
#include "comicbookcontroller.h"
#include "dmecomicballoon.h"
#include "dmecomicpanel.h"
#include "dmecomicpage.h"
#include "comicbooklogging.h"
#include "tier1/KeyValues.h"
#include "datamodel/dmelement.h"
#include "dme_controls/dmecontrols_utils.h"
#include "dme_controls/RecordingState.h"
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

CDmAttribute *CComicSFMHelper::GetAttributeFromKeyValues( KeyValues *keyValues, DmAttributeType_t attributeType )
{
	CDmAttribute *returnAttribute = NULL;
	CDmElement *pElement = GetElementKeyValue< CDmElement >( keyValues, "ownerelement" );
	if( pElement == NULL )
	{
		pElement = GetElementKeyValue< CDmElement >( keyValues, "root" );
	}
	if( pElement ) 
	{
		const char *pAttributeName = keyValues->GetString( "attributeName", NULL );
		returnAttribute = pElement->GetAttribute( pAttributeName );
		if( returnAttribute && (returnAttribute ->GetType() != attributeType))
		{
			returnAttribute = NULL;
		}
	}
	return returnAttribute;
}

//------------------------------------------------------------------------------

bool ContainsDataKeyColor( KeyValues *keyValues )
{
	return keyValues->GetDataType( "color" ) == KeyValues::TYPE_COLOR;
}

bool KeyTypeIsColor( KeyValues *keyValues )
{
	return !(V_strcmp("color", keyValues->GetString( "type" )));
}

bool CComicSFMHelper::IsKeyValuesColor( KeyValues *keyValues )
{
	return ContainsDataKeyColor( keyValues ) || KeyTypeIsColor( keyValues ) || GetAttributeFromKeyValues( keyValues, AT_COLOR );
}

bool CComicSFMHelper::GetColorFromKeyValues( KeyValues *keyValues, Color *destinationObject )
{
	bool returnValue = true;
	Color returnColor; 
	if( ContainsDataKeyColor( keyValues ))
	{
		Color someColor = keyValues->GetColor( "color" );
		destinationObject->SetColor( someColor.r(), someColor.g(), someColor.b(), someColor.a() );
	}
	else if( KeyTypeIsColor( keyValues ))
	{
		CSplitString splitStrings(keyValues->GetString( "text" )," ");
		if( splitStrings.Count() == 4 )
		{
			destinationObject->SetColor( atoi( splitStrings[0]), atoi( splitStrings[1]), atoi( splitStrings[2]), atoi( splitStrings[3]) );
		}
		else
		{
			returnValue = false;
		}
	}
	else 
	{
		CDmAttribute *myAttribute = GetAttributeFromKeyValues( keyValues, AT_COLOR );
		if( myAttribute )
		{
			Color someColor = myAttribute->GetValue( *destinationObject );
			destinationObject->SetColor( someColor.r(), someColor.g(), someColor.b(), someColor.a() );
		}
		else
		{
			returnValue = false;
		}
	}
	return returnValue;
}

//=============================================================================


CIFMTool *CComicSFMHelper::GetMainToolFromMovieMaker()
{
	return g_pMovieMaker;
}

CMovieDoc *CComicSFMHelper::GetMainDocumentFromMovieMaker()
{
	CIFMTool *pTool = GetMainToolFromMovieMaker();
	return pTool ? pTool->GetDocument() : NULL; 
}

CDmElement *CComicSFMHelper::GetRootObjectFromMovieMaker()
{
	CMovieDoc *pDocument = GetMainDocumentFromMovieMaker();
	return pDocument ? pDocument->GetRootObject() : NULL;
}

IDataModel *CComicSFMHelper::GetDataModelFromMovieMaker()
{
	return g_pDataModel;
}

void CComicSFMHelper::MainDocumentHasChanged( const char *pReason, int nNotifySource, int nNotifyFlags )
{
	GetMainDocumentFromMovieMaker()->OnDataChanged( pReason, nNotifySource, nNotifyFlags );
}


//=============================================================================

int CComicSFMHelper::GetLayoffWidthFromMovieMaker()
{
	// Assumption: LayoffWidth never changes during runtime
	static int s_nLayoffWidth = 0;
	if( s_nLayoffWidth == 0 )
	{
		CIFMTool *pTool = GetMainToolFromMovieMaker();
		int width = 1280, height = 720;
		if(pTool) 
		{
			pTool->GetLayoffSize( &width, &height );
		} 
		s_nLayoffWidth = width;
	}
	return s_nLayoffWidth;
}

int CComicSFMHelper::GetLayoffHeightFromMovieMaker()
{
	// Assumption: LayoffHeight never changes during runtime
	static int s_nLayoffHeight = 0;
	if( s_nLayoffHeight == 0 )
	{
		CIFMTool *pTool = GetMainToolFromMovieMaker();
		int width = 1280, height = 720;
		if(pTool) 
		{
			pTool->GetLayoffSize( &width, &height );
		} 
		s_nLayoffHeight = height;
	}
	return s_nLayoffHeight;
}

//-----------------------------------------------------------------------------

void CComicSFMHelper::BladeAtTimeInMovieMaker( DmeTime_t someTime )
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document ) 
	{
		CDmeFilmClip *shotAtTime = CastElement< CDmeFilmClip >( document->FindFilmClipAtTime( document->GetCurrentMovie(), someTime ) );
		document->AddClipToSelection( SELECT_MOVIE, false, shotAtTime );	
		document->SplitClipsAtTime( someTime, false );
	}
}

void CComicSFMHelper::ShowElementInMovieMaker( CDmElement *element, bool bringToFront )
{
	CIFMTool *pTool = GetMainToolFromMovieMaker();
	if( pTool ) 
	{
		pTool->ShowElementInProperties( element, bringToFront );
	}
}

void CComicSFMHelper::SelectAllTimeInMovieMaker( )
{
	DebugLog("");

	CIFMTool *pTool = GetMainToolFromMovieMaker();
	if( pTool )
	{
		pTool->SelectAllTime( );
	}
}

void CComicSFMHelper::CreateHardTimeSelectionForComicPanelInMovieMaker( CDmeComicPanel *comicPanel, float timeDelta )
{
	DebugLog("");
	// create a hard time selection: (the +/- 10.0f might be better replaced with DMETIME_MINTIME/DMETIME_MAXTIME)
	CIFMTool *pTool = GetMainToolFromMovieMaker();
	if( pTool )
	{
		pTool->CreateHardTimeSelectionInAnimSetOverlay( comicPanel->GetGlobalShotTime(), timeDelta );
	}
}

//-----------------------------------------------------------------------------


CDmeFilmClip *CComicSFMHelper::GetCurrentShotFromMovieMaker()
{
	CDmeFilmClip *returnShot = NULL;
	CMovieDoc *document = GetMainDocumentFromMovieMaker();

	if( document )
	{
		returnShot = document->GetCurrentShot();
		if( returnShot == NULL )
		{	
			CComicSFMHelper::JumpToGlobalTimeInMovieMaker( DmeTime_t( 0 ), true );
			returnShot = document->GetCurrentShot();
		}
	}

	return returnShot;
}

DmeTime_t CComicSFMHelper::GetCurrentTimeFromMovieMaker() 
{	
	CMovieDoc *document = GetMainDocumentFromMovieMaker( );
	return document ? document->GetTime() : DMETIME_INVALID;
}

void CComicSFMHelper::JumpToGlobalTimeInMovieMaker( DmeTime_t aGlobalTime, bool needsRedraw )
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document ) 
	{	
		document->JumpToTime( aGlobalTime );
		if( needsRedraw ) 
		{
			document->RefreshEngineWindow();
		}
	}
}

//-----------------------------------------------------------------------------


void CComicSFMHelper::SelectShotInMovieMaker( CDmeFilmClip *aShot )
{
	DebugLog("");
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document ) 
	{
		document->AddClipToSelection( SELECT_MOVIE, false, aShot );
	}
}

//-----------------------------------------------------------------------------

bool CComicSFMHelper::IsShotInDocument( CDmeFilmClip *filmClip )
{
	// XXX THIS SHOULD GO TO MovieDoc !!!
	int foundIndex = -1;

	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document )
	{
		CDmeFilmClip *currentMovie = document->GetCurrentMovie();
		if( currentMovie )
		{
			CDmeTrack *currentMovieFilmTrack = currentMovie->GetFilmTrack();
			if( currentMovieFilmTrack )
			{
				foundIndex = currentMovieFilmTrack->FindClip( filmClip );
			}
		}
	}
	return (foundIndex >= 0);
}

void CComicSFMHelper::AddShotToDocument( CDmeFilmClip *filmClip )
{
	// XXX THIS SHOULD GO TO MovieDoc !!!
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document )
	{
		CDmeFilmClip *currentMovie = document->GetCurrentMovie();
		if( currentMovie )
		{
			CUtlVector< CDmeClip *>clipsToAdd;
			clipsToAdd.AddToTail( filmClip );
			DmeTime_t endTime = currentMovie->GetEndTime();
			filmClip->SetStartTime( endTime );
			currentMovie->SetDuration( currentMovie->GetDuration() + filmClip->GetDuration() );
			document->AddFilmClipsToMovie( currentMovie, clipsToAdd, endTime, false);
		}
	}
}

CDmeFilmClip *CComicSFMHelper::DuplicateShotAndAddToDocument( CDmeFilmClip *pOriginClip, 
													DmeTime_t globalClipTime, 
													DmeTime_t duration,
													bool resetShutterSpeed,
													bool jumpAndSelectToNewShot
													)
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	CDmeFilmClip *pNewClip = NULL;
	
	if( document )
	{
		CDmeFilmClip *currentMovie = document->GetCurrentMovie();
		CDmeTrack *pTrack = currentMovie->GetFilmTrack(); 
		DmeTime_t originClipTime = currentMovie->ToChildMediaTime( globalClipTime, false );
		DmeTime_t originStartTime = pOriginClip->GetStartTime(); 
		DmeTime_t originEndTime = pOriginClip->GetEndTime(); 

		if( !pOriginClip || !pTrack || originStartTime > originClipTime || originEndTime < originClipTime)
			return NULL;

		{
			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Duplicate Clip" );
			pNewClip = pOriginClip->Copy( TD_DEEP );

			if ( pNewClip )
			{
				// document->AssignShotName( pNewClip, pTrack );

				MakeElementNameUnique( pNewClip, pTrack->GetClips() );
				pNewClip->SetDuration( duration );
				pNewClip->SetTimeOffset( originClipTime - originStartTime + pOriginClip->GetTimeOffset() );


				if ( !pNewClip->HasAttribute( "isComicShot", AT_BOOL ) )
				{
					CDmAttribute *pAttr = pNewClip->AddAttribute( "isComicShot", AT_BOOL );
					pAttr->SetValue< bool >( true );
				}

				document->CopyCurrentCameraIntoShot( CastElement< CDmeFilmClip >( pNewClip ) );
				document->ReplaceLogsWithSingleSampleAtTime( pNewClip, pNewClip->GetStartTime() );

				if( resetShutterSpeed )
				{
					SetShutterSpeedForShot( 0.0, pNewClip );
				}
				AddShotToDocument( pNewClip );
				if( jumpAndSelectToNewShot )
				{
					JumpToGlobalTimeInMovieMaker( pNewClip->GetStartTime(), true );
					SelectShotInMovieMaker( pNewClip );
				}
			}	
		}
	}
	return pNewClip;
}

void CComicSFMHelper::RemoveShotFromDocument( CDmeFilmClip *aShot )
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document && aShot )
	{
		CDmeFilmClip *currentMovie = document->GetCurrentMovie();
		document->RemoveClipFromMovie( currentMovie, aShot, true);
		currentMovie->SetDuration( currentMovie->GetDuration() - aShot->GetDuration() );
	}
}

//-----------------------------------------------------------------------------

void CComicSFMHelper::SetShutterSpeedForShot( float flValue, CDmeFilmClip *pShot )
{
	CDmeCamera *shotCamera = pShot->GetCamera();
	if( shotCamera )
	{
		CDmAttribute *shutterSpeedAttribute = shotCamera->GetAttribute( "shutterSpeed" );
		if( shutterSpeedAttribute  )
		{
			shutterSpeedAttribute->SetValue( DmeTime_t( flValue) );
		}
	}
}


void CComicSFMHelper::SetFieldOfViewForShot( float newValue, CDmeFilmClip *aShot )
{
#ifndef CCTESTBED
	CDmeCamera *shotCamera = aShot->GetCamera();
	if( shotCamera )
	{
		shotCamera->SetFOVx( newValue );
	}
#endif
}

float CComicSFMHelper::GetFieldOfViewForShot( CDmeFilmClip *aShot )
{
	float returnValue = 90.0;
	if( aShot )
	{
#ifndef CCTESTBED
		CDmeCamera *shotCamera = aShot->GetCamera();
		if( shotCamera )
		{
			returnValue = shotCamera->GetFOVx();
		}
#endif
	}
	return returnValue;
}

//-----------------------------------------------------------------------------

DmeTime_t CComicSFMHelper::GetGlobalTimeForShotTime( DmeTime_t localShotTime, CDmeFilmClip *aShot ) 
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( document ) 
	{
		CDmeFilmClip *sequence = document->GetCurrentMovie();
		if( sequence && aShot ) 
		{
			DmeTime_t sequenceTime = aShot->FromChildMediaTime( localShotTime );
			return sequence->FromChildMediaTime( sequenceTime );
		}
	}
	return DmeTime_t(); // should return NULL or an 'invalid' time ?
}

DmeTime_t CComicSFMHelper::GetLocalTimeForShotWithGlobalTime(CDmeFilmClip *aShot, DmeTime_t globalShotTime)
{
	CMovieDoc *document = GetMainDocumentFromMovieMaker();
	if( aShot == NULL )
	{
		return globalShotTime;
	} 
	else if( document ) 
	{
		CDmeFilmClip *sequence = document->GetCurrentMovie();
		if( sequence ) 
		{
			DmeTime_t sequenceTime = sequence->ToChildMediaTime( globalShotTime );
			return aShot->ToChildMediaTime( sequenceTime );
		}
	}
	return DmeTime_t(); // should return NULL or an 'invalid' time ?
}

//-----------------------------------------------------------------------------

void CComicSFMHelper::PlaceContextMenuInMovieMaker( vgui::Panel *pParent, 
													vgui::Menu *pContextMenu,
													vgui::Panel *pRelativeTo )
{
	if( pContextMenu )
	{
		CIFMTool::PlaceContextMenu( pParent, pContextMenu, pRelativeTo );
	}
}

//-----------------------------------------------------------------------------

void CComicSFMHelper::AddUndoElement( IUndoElement *pElement )
{
	GetDataModelFromMovieMaker()->AddUndoElement( pElement );
}
