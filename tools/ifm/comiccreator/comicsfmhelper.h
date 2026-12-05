//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICSFMHELPER_H
#define COMICSFMHELPER_H

#ifdef _WIN32
#pragma once
#endif

#ifdef CCTESTBED
#include "cctestbedenvironment.h"
#else
#include "MovieMaker.h"
#include "MovieDoc.h"
#endif

#include <vgui/vgui.h>
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "tier1/KeyValues.h"
#include "datamodel/dmelement.h"
#include "dme_controls/dmecontrols_utils.h"

class CDmeFilmClip;
class CDmeComicBalloon;
class CDmeComicPanel;
class CDmeComicPage;

class CComicSFMHelper 
{

public:
	static CDmAttribute *GetAttributeFromKeyValues( KeyValues *keyValues, DmAttributeType_t attributeType );

	template< class T >
	static T *GetAttributeAs( KeyValues *keyValues)
	{
		T *myReturnValue = NULL;
		CDmAttribute *myAttribute = GetAttributeFromKeyValues( keyValues, AT_ELEMENT );
		if( myAttribute )
		{
			myReturnValue = myAttribute->GetValueElement<T>( );
		}
		return myReturnValue;
	}

	template< class T >
	static bool KeyTypeIs( KeyValues *keyValues )
	{
		T *element = GetElementKeyValue< T >( keyValues, "dmeelement" );
		return element != NULL;
	}

	template< class T >
	static bool IsKeyValues( KeyValues *keyValues )
	{
		return KeyTypeIs< T >( keyValues ) || (GetAttributeAs< T >( keyValues ) != NULL);
	}

	template< class T >
	static bool GetFromKeyValues( KeyValues *keyValues, T *&destinationObject)
	{
		T *returnObject = GetElementKeyValue< T >( keyValues, "dmeelement" );
		if( returnObject != NULL)
		{
			destinationObject = returnObject;
		}
		else
		{
			returnObject = GetAttributeAs< T >( keyValues );
			if( returnObject )
			{
				destinationObject = returnObject;
			}
		}
		return returnObject != NULL;
	}

	static bool IsKeyValuesColor( KeyValues *dropObject );
	static bool GetColorFromKeyValues( KeyValues *dropObject, Color *dropColor );
	

	// MovieMaker related
	static CIFMTool *GetMainToolFromMovieMaker();
	static CMovieDoc *GetMainDocumentFromMovieMaker();
	static CDmElement *GetRootObjectFromMovieMaker();
	static IDataModel *GetDataModelFromMovieMaker();
	
	static void MainDocumentHasChanged( const char *pReason, int nNotifySource, int nNotifyFlags );

	static int GetLayoffWidthFromMovieMaker();
	static int GetLayoffHeightFromMovieMaker();

	static void BladeAtTimeInMovieMaker( DmeTime_t someTime );

	// MovieMaker properties
	static void ShowElementInMovieMaker( CDmElement *element, bool bringToFront );
	static void CreateHardTimeSelectionForComicPanelInMovieMaker( CDmeComicPanel *comicPanel, float timeDelta );
	static void SelectAllTimeInMovieMaker( );

	// Shot and MovieMaker
	static void EnsureShotsOfPageAreInDocument( CDmeComicPage *pPage );
	static CDmeFilmClip *GetCurrentShotFromMovieMaker();
	static DmeTime_t GetCurrentTimeFromMovieMaker(); 
	static void JumpToGlobalTimeInMovieMaker( DmeTime_t aGlobalTime, bool needsRedraw );

	// Shot and selection
	static void SelectShotInMovieMaker( CDmeFilmClip *aShot );

	// Shot and Document
	static bool IsShotInDocument( CDmeFilmClip *filmClip );
	static void AddShotToDocument( CDmeFilmClip *filmClip );
	
	static CDmeFilmClip *CComicSFMHelper::DuplicateShotAndAddToDocument( CDmeFilmClip *pOriginClip, 
		DmeTime_t originClipTime, 
		DmeTime_t duration,
		bool resetShutterSpeed,
		bool jumpAndSelectToNewShot = true
		);

	static void RemoveShotFromDocument( CDmeFilmClip *aShot );

	// Shot properties
	static void SetShutterSpeedForShot( float flValue, CDmeFilmClip *pShot );
	static void SetFieldOfViewForShot( float newValue, CDmeFilmClip *aShot );
	static float GetFieldOfViewForShot( CDmeFilmClip *aShot );

	// Time related
	static DmeTime_t GetGlobalTimeForShotTime( DmeTime_t localShotTime, CDmeFilmClip *aShot );
	static DmeTime_t GetLocalTimeForShotWithGlobalTime(CDmeFilmClip *aShot, DmeTime_t globalShotTime);

	// Context Menu
	static void PlaceContextMenuInMovieMaker( vgui::Panel *pParent, vgui::Menu *pContextMenu, vgui::Panel *pRelativeTo );

	// Undo Elements
	static void AddUndoElement( IUndoElement *pElement );

};


#endif // COMICSFMHELPER_H