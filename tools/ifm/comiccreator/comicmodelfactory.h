//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICMODELFACTORY_H
#define COMICMODELFACTORY_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/idatamodel.h"
#include "comicbookdefines.h"

class CMovieDoc;
class CDmeComicPage;
class CDmeComicBook;
class CDmeComicLayer;
class CDmeComicSettings;
class CDmeComicPanel;
class CDmeComicBalloon;
class CDmeComicBoundingBox;
class CDmeComicPoint;
class CDmeComicPath;
class CDmeComicSelectionBox;
class CDmeComicTextBox;
class CDmeComicTextLine;
class CDmeComicMetaObject;
class CDmeComicTextChar;
class CDmeComicTextStyle;
class CDmeComicTail;

class CComicModelFactory
{
public:
	static CDmeComicSettings *CreateNewComicSettings( DmFileId_t nFileID, CDmElement *pRootElement );
	static CDmeComicBook *CreateNewComicBook( char *aTitle, int nPageWidthInPixel, int nPageHeightInPixel );
	static CDmeComicPage *CreateNewComicPage( CDmeComicBook *aBook, CDmeComicPage *anchorPage, bool insertAfter, int nPageWidthInPixel, int nPageHeightInPixel);
	static CDmeComicLayer *CreateNewComicLayer(
		CDmeComicPage *aPage, 
		char *unlocalizedLayerName,
		int layerNumber,
		int nInsertBeforeLayer);

	static void CalculatePanelWidthAndHeight( CDmeComicPage *aPage, float *width, float *height );
	static void SetPanelDefaultCenterAndZoom( CDmeComicPanel *newPanel, float fov );
	
	static CDmeComicPanel *CreateNewComicPanel( CDmeComicPage *aPage, 
		float x = UNKNOWN_COORDINATE, 
		float y = UNKNOWN_COORDINATE, 
		float fov = 90.0,
		bool ensureNoOverlapping = false );
	static CDmeComicBalloon *CreateNewComicBalloon( CDmeComicPage *aPage, 
		float x = UNKNOWN_COORDINATE, 
		float y = UNKNOWN_COORDINATE, 
		bool originIsCentered = true );
	static CDmeComicTail *CreateNewTail( DmFileId_t fileID);

	static CDmeComicBoundingBox *CreateBoundingBox( DmFileId_t fileID );

	static CDmeComicPath *CreatePath( DmFileId_t fileID );
	static CDmeComicPoint *CreateMoveTo( DmFileId_t fileID, float x, float y );
	static CDmeComicPoint *CreateLineTo( DmFileId_t fileID, float x, float y );
	static CDmeComicPoint *CreateCurveTo( DmFileId_t fileID, float x1, float y1, float x2, float y2, float x3, float y3 );

	static CDmeComicSelectionBox *CreateSelectionBox( DmFileId_t fileID = DMFILEID_INVALID, 
		float upperLeftX = 0.0, float upperLeftY = 0.0,
		float upperRightX = 0.0, float upperRightY = 0.0,
		float lowerRightX = 0.0, float lowerRightY = 0.0,
		float lowerLeftX = 0.0, float lowerLeftY = 0.0);

	static CDmeComicTextBox *CreateTextBox( DmFileId_t fileID = DMFILEID_INVALID );
	static CDmeComicTextChar *CreateTextChar(DmFileId_t fileID = DMFILEID_INVALID,
		wchar_t someWCHAR = NULL, // this was L'' which makes the compiler angry but apparently is roughly equivalent to NULL, so 
		CDmeComicTextStyle *charStyle = NULL);

	static CDmeComicTextStyle *CreateTextStyle( DmFileId_t fileID,
		const char *fontFaceName, 
		float fontSize, 
		Color color, 
		bool isBold, 
		bool isItalic );

	template< class T >
	static bool CalculatePositionForObject( CDmeComicPage *aPage, 
		CDmeComicLayer *aLayer,
		float objectWidth,
		float objectHeight,
		float *positionX,
		float *positionY )
	{
		bool couldPlaceObjectOnPage = false;

		int pageWidth = aPage->GetPageWidthInPixel();
		int pageHeight = aPage->GetPageHeightInPixel();
		// XXX use approbiate border later
		float borderX = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderX", 30.f );
		float borderY = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderY", 30.f );
		CUtlVector< T *> selectedObjects;
		aPage->CollectSelectedObjectsIntoVector< T >( aLayer, selectedObjects );

		int selectedObjectsCount = selectedObjects.Count();
		T *pivotObject = (selectedObjectsCount == 1) ? 
			pivotObject = selectedObjects[0] : CastElement< T >( aPage->GetObjectRight( NULL, false, true, Cycle ));

		float currentX = borderX;
		float currentY = borderY;
		if( *positionX != UNKNOWN_COORDINATE && *positionY != UNKNOWN_COORDINATE )
		{
			currentX = *positionX;
			currentY = *positionY;
		}
		bool isFirstNewLine = false;

		if( pivotObject )
		{
			currentX = pivotObject->GetBoundingBox()->GetX2() + borderX;
			currentY = pivotObject->GetBoundingBox()->GetY();
			isFirstNewLine = true;
		}

		while( true )
		{
			if( (currentX + objectWidth + borderX) > pageWidth ) 
			{
				currentX = borderX;
				currentY = isFirstNewLine ? pivotObject->GetBoundingBox()->GetY2() + borderY : currentY + borderY;
				isFirstNewLine = false;
			}
			if( currentY + objectHeight > pageHeight )
			{
				break;
			}
			if( aPage->AreaIntersectsWithAnyObject< T >( aLayer, currentX, currentY, currentX + objectWidth, currentY + objectHeight ) )
			{
				currentX += borderX;	
			}
			else
			{
				couldPlaceObjectOnPage = true;
				break;
			}
		}

		if( couldPlaceObjectOnPage )
		{
			*positionX = currentX;
			*positionY = currentY;
		}
		else
		{
			*positionX = borderX;
			*positionY = borderY;
		}

		return couldPlaceObjectOnPage;
	}


};

#endif // COMICMODELFACTORY_H
