//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicmodelfactory.h"
#include "comicbookcontroller.h"
#include "dmecomicbook.h"
#include "dmecomicpage.h"
#include "dmecomiclayer.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "dmecomicboundingbox.h"
#include "dmecomicpath.h"
#include "dmecomicpoint.h"
#include "dmecomicsettings.h"
#include "dmecomicselectionbox.h"
#include "dmecomictextbox.h"
#include "dmecomictextchar.h"
#include "dmecomictextstyle.h"
#include "dmecomictail.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "comictemplatecontroller.h"
#include "movieobjects/dmeusersettings.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

CDmeComicSettings *CComicModelFactory::CreateNewComicSettings( DmFileId_t nFileID, CDmElement *pRootElement )
{
	CDmeComicSettings *pSettings = CreateElement< CDmeComicSettings >( "comicSettings", nFileID );
	
	pRootElement->SetValue( "comicSettings", pSettings );

	return pSettings;
}

CDmeComicBook *CComicModelFactory::CreateNewComicBook(
	char *aTitle, 
	int nPageWidthInPixel, 
	int nPageHeightInPixel
	)
{
	CDmeComicBook *pNewComicBook = NULL;
	CDmElement *pRoot = CComicSFMHelper::GetRootObjectFromMovieMaker();
	
	pNewComicBook = CreateElement< CDmeComicBook >( "#CC_ComicBookName", pRoot->GetFileId() );
	pNewComicBook->SetValue( "title", aTitle );
	pRoot->SetValue( "activeComicBook", pNewComicBook );

	CDmeComicPage *newPage = CComicModelFactory::CreateNewComicPage( pNewComicBook, 
		NULL, 
		true, 	
		nPageWidthInPixel, 
		nPageHeightInPixel );
	pNewComicBook->SetSelectedPage( newPage );

	return pNewComicBook;
}

CDmeComicPage *CComicModelFactory::CreateNewComicPage( CDmeComicBook *aBook, 
													  CDmeComicPage *anchorPage, 
													  bool insertAfter,
													  int nPageWidthInPixel, 
													  int nPageHeightInPixel)
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicPage *pNewPage = NULL;

	pNewPage = CreateElement< CDmeComicPage >( "#CC_ComicPageName", aBook->GetFileId() );
	pNewPage->SetValue( "pageWidthInPixel", nPageWidthInPixel );
	pNewPage->SetValue( "pageHeightInPixel", nPageHeightInPixel );

	pNewPage->MakePageWidthAndHeightReadOnly();

	aBook->AddPage( pNewPage, anchorPage, insertAfter );

	CDmeComicLayer *pBackgroundLayer = CComicModelFactory::CreateNewComicLayer( pNewPage, "#CC_LayerBackground", 0, 0 );
	pBackgroundLayer;
	CDmeComicLayer *pFirstLayer = CComicModelFactory::CreateNewComicLayer( pNewPage, "#CC_LayerName", 1, -1 );
	pNewPage->SetPanelLayer( pFirstLayer );	
	CDmeComicLayer *pBalloonLayer = CComicModelFactory::CreateNewComicLayer( pNewPage, "#CC_LayerBalloon", 0, -1 );
	pNewPage->SetBalloonLayer( pBalloonLayer );

	controller->UpdatePagePreviewDatabaseWithPageAndContext( pNewPage, NULL, 1.0, true );

	return pNewPage;
}

CDmeComicLayer *CComicModelFactory::CreateNewComicLayer( CDmeComicPage *aPage, 
														char *unlocalizedLayerName,
														int layerNumber,
														int nInsertBeforeLayer )
{
	CDmeComicLayer *pNewLayer = NULL;

	int layersCount = aPage->GetLayers().Count();
	char layerName[255];

	if(layerNumber == 0) 
	{
		V_snprintf( layerName, 255, unlocalizedLayerName );
	} 
	else 
	{
		char localizedString[100];
		CComicVGUIHelper::Localize( unlocalizedLayerName, 100, localizedString );
		V_snprintf( layerName, 255, "%s%d", localizedString, layerNumber );
	}
	pNewLayer = CreateElement< CDmeComicLayer >( layerName,  aPage->GetFileId() );

	if( layersCount !=0 ) 
	{
		pNewLayer->UseOnAttributeChangedNotification( false );
		pNewLayer->SetBackgroundColor( Color(255, 255, 255, 0) );
		pNewLayer->UseOnAttributeChangedNotification( true );
	}

	aPage->AddLayer( pNewLayer, nInsertBeforeLayer );

	return pNewLayer;
}

//------------------------------------------------------------------------------

void CComicModelFactory::CalculatePanelWidthAndHeight( CDmeComicPage *aPage, float *width, float *height )
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();

	float panelSizeFactor = pSettings->GetDefaultPanelSizeFactor();
	float nLayoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
	float nLayoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );
	float nLayoffRatio = nLayoffWidth / nLayoffHeight;

	*width = min( nLayoffWidth, nLayoffWidth * panelSizeFactor );
	*height = min( nLayoffHeight, nLayoffHeight * panelSizeFactor );

	int pageWidth = aPage->GetPageWidthInPixel();
	int pageHeight = aPage->GetPageHeightInPixel();

	if( *width > pageWidth )
	{
		*width = pageWidth - 20;
		*height = *width / nLayoffRatio;
	}
	if( *height > pageHeight )
	{
		*height = pageHeight - 20;
		*width = *height * nLayoffRatio;
	}
}

void CComicModelFactory::SetPanelDefaultCenterAndZoom( CDmeComicPanel *newPanel, float fov )
{
	float boundingBoxW = newPanel->GetBoundingBox()->GetW();
	float boundingBoxH = newPanel->GetBoundingBox()->GetH();
	newPanel->SetCenterXY( boundingBoxW * 0.5 , boundingBoxH * 0.5  );

	float nLayoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
	float nLayoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );
	float fovFactor = tan( fov * M_PI / 360.0 );
	float potentialZoomFactorW = boundingBoxW / nLayoffWidth / fovFactor;
	float potentialZoomFactorH = boundingBoxH / nLayoffHeight / fovFactor;
	newPanel->SetZoomFactor( max( potentialZoomFactorW, potentialZoomFactorH ) );
}

CDmeComicPanel *CComicModelFactory::CreateNewComicPanel( CDmeComicPage *aPage, float x, float y, float fov, bool ensureNoOverlapping )
{
	CDmeComicPanel *newPanel = NULL;
	CDmeComicLayer *panelLayer = aPage->GetPanelLayer();
	int layersCount = aPage->GetLayers().Count();

	if( !panelLayer && layersCount > 1 ) 
	{
		panelLayer = aPage->GetLayers()[layersCount - 1];
		aPage->SetPanelLayer( panelLayer );
	}
	CComicBookController *controller = CComicBookController::SharedController();

	if( panelLayer && controller ) 
	{
		CDmeComicSettings *pSettings = controller->GetComicSettings();

		char panelName[255];
		int objectCount = panelLayer->GetObjects().Count();
		V_snprintf( panelName, 255, "#%d", objectCount + 1 );

		newPanel = CreateElement< CDmeComicPanel >( panelName,  aPage->GetFileId() );

		newPanel->UseOnAttributeChangedNotification( false );
		// this could/should also be done by the template controller
		newPanel->SetBackgroundColor( pSettings->GetDefaultPanelBackgroundColor() );
		newPanel->SetUseBackground( pSettings->GetDefaultPanelUseBackground() );
		newPanel->SetFrameColor( pSettings->GetDefaultPanelFrameColor() );
		newPanel->SetFrameWidth( pSettings->GetDefaultPanelFrameWidth() );
		newPanel->SetUseFrame( pSettings->GetDefaultPanelUseFrame() );
		newPanel->SetForegroundColor( pSettings->GetDefaultPanelForegroundColor() );

		float panelX = x;
		float panelY = y;
		float panelWidth, panelHeight;
		CalculatePanelWidthAndHeight( aPage, &panelWidth, &panelHeight );
		bool couldPlacePanel = CalculatePositionForObject< CDmeComicPanel >( aPage, panelLayer, panelWidth, panelHeight, &panelX, &panelY );

		if(x != UNKNOWN_COORDINATE && y != UNKNOWN_COORDINATE && !ensureNoOverlapping) 
		{
			panelX = x;
			panelY = y;
			couldPlacePanel = true;
		}

		if( couldPlacePanel )
		{
			newPanel->GetPath()->CreateRectangle( panelX, panelY, panelX + panelWidth, panelY + panelHeight, ForceUpdate );
			panelLayer->AddObject( newPanel );
		}
		else
		{
			CDmeComicPage *newPage = controller->ActionAddNewPage( aPage->GetPageWidthInPixel(), aPage->GetPageHeightInPixel(), false );
			panelLayer = newPage->GetPanelLayer();
			panelX = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\panelBorderX", 30.f );
			panelY = CDmeUserSettings::GetSettingsValue( "ComicCreator\\autoPositioning\\panelBorderY", 30.f );;
			newPanel->GetPath()->CreateRectangle( panelX, panelY, panelX + panelWidth, panelY + panelHeight, ForceUpdate );
			panelLayer->AddObject( newPanel );
		}

		SetPanelDefaultCenterAndZoom( newPanel, fov );
		newPanel->UseOnAttributeChangedNotification( true );

		aPage->SetDirty( true );
	}
	return newPanel;
}

CDmeComicBalloon *CComicModelFactory::CreateNewComicBalloon( CDmeComicPage *aPage, float x, float y, bool originIsCentered )
{
	CDmeComicBalloon *newBalloon = NULL;
	CDmeComicLayer *balloonLayer = aPage->GetBalloonLayer();

	if( balloonLayer == NULL ) 
	{
		balloonLayer = CComicModelFactory::CreateNewComicLayer( aPage, "#CC_LayerBalloon", 0, -1 );
		aPage->SetBalloonLayer( balloonLayer );	
	}

	CComicBookController *controller = CComicBookController::SharedController();
	if(balloonLayer && controller ) 
	{
		char panelName[255];
		int objectCount = balloonLayer->GetObjects().Count();
		V_snprintf( panelName, 255, "#%d", objectCount + 1 );

		float objectX = x;
		float objectY = y;
		float objectW, objectH;
		CalculatePanelWidthAndHeight( aPage, &objectW, &objectH );
		bool couldPlaceBalloon = CalculatePositionForObject< CDmeComicBalloon >( aPage, balloonLayer, objectW, objectH, &objectX, &objectY );

		if(x != UNKNOWN_COORDINATE && y != UNKNOWN_COORDINATE) 
		{
			objectX = x;
			objectY = y;
			if( originIsCentered )
			{
				objectX -= (objectW * 0.5);
				objectY -= (objectH * 0.5);
			}
			couldPlaceBalloon = true;
		}
		if( couldPlaceBalloon )
		{
			const char *lastBalloonTemplateID = CDmeComicSettings::LastBalloonTemplateID();

			newBalloon = CComicTemplateController::SharedTemplates()->CreateNewBalloonWithTemplateID(
				lastBalloonTemplateID , aPage->GetFileId(), 
				objectX, objectY, objectW, objectH, RespectRatio, originIsCentered );
			if( newBalloon == NULL )
			{
				newBalloon = CComicTemplateController::SharedTemplates()->CreateNewBalloonWithTemplateID(
					NULL, aPage->GetFileId(), 
					objectX, objectY, objectW, objectH, RespectRatio, originIsCentered );
			}
			balloonLayer->AddObject( newBalloon );
			aPage->SetDirty( true );
		}
		else
		{
			CDmeComicPage *newPage = CComicBookController::SharedController()->ActionAddNewPage( aPage->GetPageWidthInPixel(), aPage->GetPageHeightInPixel(), true );
			bool newPageHasBalloons = newPage->GetBalloonLayer()->GetObjects().Count() > 0;
			newBalloon = newPageHasBalloons ? CastElement< CDmeComicBalloon >(newPage->GetBalloonLayer()->GetObjects()[0]) : NULL;
		}
	}
	return newBalloon;
}

CDmeComicTail *CComicModelFactory::CreateNewTail( DmFileId_t fileID
											)
{
	CDmeComicTail *returnValue = CreateElement< CDmeComicTail>( "Tail", fileID );
	return returnValue;
}


//-----------------------------------------------------------------------------

CDmeComicBoundingBox *CComicModelFactory::CreateBoundingBox( DmFileId_t fileID )
{
	
	CDmeComicBoundingBox *returnValue = CreateElement< CDmeComicBoundingBox >( "ComicBoundingBox", fileID );
	return returnValue;
}

CDmeComicPath *CComicModelFactory::CreatePath( DmFileId_t fileID )
{
	CDmeComicPath *returnPath = CreateElement< CDmeComicPath >( "ComicPath", fileID );
	return returnPath;
}


CDmeComicPoint *CComicModelFactory::CreateMoveTo( DmFileId_t fileID, float x, float y ) 
{
	CDmeComicPoint *returnPoint = CreateElement< CDmeComicPoint >( "ComicPoint", fileID );

	returnPoint->SetXY(x, y);
	returnPoint->SetType( MOVE_TO );

	return returnPoint;
}

CDmeComicPoint *CComicModelFactory::CreateLineTo( DmFileId_t fileID, float x, float y ) 
{
	CDmeComicPoint *returnPoint = CreateElement< CDmeComicPoint >( "ComicPoint", fileID );

	returnPoint->SetXY(x, y);
	returnPoint->SetType( LINE_TO );

	return returnPoint;
}

CDmeComicPoint *CComicModelFactory::CreateCurveTo( DmFileId_t fileID, float x1, float y1, float x2, float y2, float x3, float y3 )
{
	CDmeComicPoint *returnPoint = CreateElement< CDmeComicPoint >( "ComicPoint", fileID );

	returnPoint->SetXYXYXY( x1, y1, x2, y2, x3, y3 );
	returnPoint->SetType( CURVE_TO );

	return returnPoint;
}

//-----------------------------------------------------------------------------

CDmeComicSelectionBox *CComicModelFactory::CreateSelectionBox( DmFileId_t fileID, 
														  float upperLeftX, float upperLeftY,
														  float upperRightX, float upperRightY,
														  float lowerRightX, float lowerRightY,
														  float lowerLeftX, float lowerLeftY)
{
	CDmeComicSelectionBox *returnBox = CreateElement< CDmeComicSelectionBox >( "ComicSelectionBox", fileID );
	returnBox->SetRectangle( upperLeftX, upperLeftY, lowerRightX, lowerRightY);
	return returnBox;
}

CDmeComicTextBox *CComicModelFactory::CreateTextBox( DmFileId_t fileID )
{
	CDmeComicTextBox *returnBox = CreateElement< CDmeComicTextBox >( "ComicTextBox", fileID );
	returnBox->ResetText( );
	return returnBox;
}

CDmeComicTextChar *CComicModelFactory::CreateTextChar(DmFileId_t fileID,
													wchar_t someWCHAR,
													CDmeComicTextStyle *charStyle)
{
	
	
	CDmeComicTextChar *returnTextChar = CreateElement< CDmeComicTextChar >( "", fileID);
	CDmeComicTextStyle *style = charStyle != NULL ? charStyle : CDmeComicTextStyle::Current();

	returnTextChar->SetWCHAR( someWCHAR );
	returnTextChar->SetStyle( style );
	return returnTextChar;
}

CDmeComicTextStyle *CComicModelFactory::CreateTextStyle( DmFileId_t fileID,
 														 const char *fontFaceName, 
														 float fontSize, 
														 Color color, 
														 bool isBold, 
														 bool isItalic )
{
	CDmeComicTextStyle *returnValue = CreateElement< CDmeComicTextStyle >( "TextStyle", fileID );
	returnValue->SetFontFaceSizeColorBoldItalic( fontFaceName, fontSize, color, isBold, isItalic );
	return returnValue;
}
