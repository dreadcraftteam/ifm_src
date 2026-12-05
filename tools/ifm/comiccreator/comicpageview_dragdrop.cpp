//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "dmecomicpage.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "comicbookcontroller.h"
#include "comicmodelfactory.h"
#include "dmecomiclayer.h"
#include "comicsfmhelper.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "datamodel/dmelement.h"
#include "dme_controls/dmecontrols_utils.h"
#include "tier1/KeyValues.h"

#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//------------------------------------------------------------------------------

void CComicPageView::HandleDropColorOnPageView( Color droppedColor, CDmeComicMetaObject *hitObject) 
{
	if( hitObject ) 
	{
		if( CComicVGUIHelper::IsAltKeyDown() ) 
		{
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set foreground color", 0 );
			hitObject->SetForegroundColor( droppedColor );
		} else if( CComicVGUIHelper::IsControlKeyDown() ) 
		{
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set frame color", 0 );
			hitObject->SetFrameColor( droppedColor );
			if( !hitObject->GetUseFrame() ) 
			{
				hitObject->SetUseFrame( true );
			}
		} 
		else 
		{
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set background color", 0 );
			hitObject->SetBackgroundColor( droppedColor );
			if( !hitObject->GetUseBackground() ) 
			{
				hitObject->SetUseBackground( true );
			}
		}
	} 
	else 
	{
		CDmeComicPage *currentPage = GetPage();
		CDmeComicLayer *backgroundLayer = currentPage ? currentPage->GetBackgroundLayer() : NULL;
		if( backgroundLayer ) 
		{
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set background color", 0 );
			backgroundLayer->SetBackgroundColor( droppedColor );
			backgroundLayer->SetUseBackground( true );
		}
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::HandleDropFilmClipOnPageView( CDmeFilmClip *droppedFilmClip, 
												 CDmeComicMetaObject *hitObject, 
												 float x, float y ) 
{
	CDmeComicPage *currentPage = GetPage();
	if(currentPage == NULL || droppedFilmClip == NULL ) 
	{
		return;
	}
	
	DmeTime_t droppedFilmClipTime = CComicSFMHelper::GetCurrentTimeFromMovieMaker();
	DmeTime_t startTime = droppedFilmClip->GetStartTime();
	DmeTime_t endTime = droppedFilmClip->GetEndTime();
	if( droppedFilmClipTime < startTime || droppedFilmClipTime > endTime )
	{
		droppedFilmClipTime = startTime;
	}

	CDmeComicPanel *currentPanel = NULL;

	if( hitObject && hitObject->IsA< CDmeComicPanel >() )
	{
		// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Assign shot to panel", 0 );
		currentPanel = CastElement< CDmeComicPanel >( hitObject );
	}
	else
	{
		// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Create new panel", 0 );
		float fov = CComicSFMHelper::GetFieldOfViewForShot( droppedFilmClip );
		currentPanel = CComicModelFactory::CreateNewComicPanel( currentPage, x, y, fov );
	}

	if ( currentPanel )
	{
		CComicBookController *controller = CComicBookController::SharedController();
		droppedFilmClip->SetFileId( controller->GetActiveFileId(), TD_ALL, TD_DEEP );
		currentPanel->AssignCopyOfShot( droppedFilmClip, droppedFilmClipTime, true, true );
		currentPage->SetDirty( true );
		HandleSelectionOfObject( currentPanel, false, false );
		RequestFocus();
	}
}

void CComicPageView::HandleDropComicBalloonOnPageView( CDmeComicBalloon *droppedObject,
													  CDmeComicMetaObject *hitObject, 
													  float x, float y ) 
{
	DebugLog( "" );

	// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Drop balloon", 0 );
	
	if( x != UNKNOWN_COORDINATE && y != UNKNOWN_COORDINATE )
	{
		droppedObject->MoveBoundingBoxTo( x, y );
	}
	CDmeComicPage *currentPage = GetPage();
	CDmeComicLayer *balloonLayer = currentPage->GetBalloonLayer();

	CComicBookController *controller = CComicBookController::SharedController();
	droppedObject->SetFileId( controller->GetActiveFileId(), TD_ALL, TD_DEEP );

	balloonLayer->AddObject( droppedObject );
	currentPage->SetDirty( true );
}

void CComicPageView::HandleDropComicPanelOnPageView( CDmeComicPanel *droppedObject,
													  CDmeComicMetaObject *hitObject, 
													  float x, float y ) 
{
	DebugLog( "" );

	// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Drop panel", 0 );
	if( x != UNKNOWN_COORDINATE && y != UNKNOWN_COORDINATE )
	{
		droppedObject->MoveBoundingBoxTo( x, y );
	}

	CDmeComicPage *currentPage = GetPage();
	CDmeComicLayer *panelLayer = currentPage->GetPanelLayer();
	CComicBookController *controller = CComicBookController::SharedController();
	
	droppedObject->SetFileId( controller->GetActiveFileId(), TD_ALL, TD_DEEP );

	CDmeFilmClip *droppedShot = droppedObject->GetShot();
	if( droppedShot )
	{
		CComicSFMHelper::AddShotToDocument( droppedShot );
	}

	droppedObject->ShotHasChanged();
	panelLayer->AddObject( droppedObject );
	currentPage->SetDirty( true );
}

//=============================================================================

bool CComicPageView::IsDroppable( CUtlVector< KeyValues * >& keyValuesList )
{
	CDmeComicPage *currentPage = GetPage();
	if(currentPage == NULL) 
	{
		return false;
	}

	bool returnValue = true; 
	int keyValuesListCount = keyValuesList.Count();
	if(keyValuesListCount == 1) 
	{
		KeyValues *currentKeyValues = keyValuesList[0];
		returnValue = CComicSFMHelper::IsKeyValuesColor( currentKeyValues ) 
			|| CComicSFMHelper::IsKeyValues< CDmeFilmClip >( currentKeyValues )
			|| CComicSFMHelper::IsKeyValues< CDmeComicBalloon >( currentKeyValues )
			|| CComicSFMHelper::IsKeyValues< CDmeComicPanel >( currentKeyValues );
	} 
	else if(keyValuesListCount > 1)
	{
		for( int i = 1; i < keyValuesListCount; i++ )
		{
			KeyValues *currentKeyValues = keyValuesList[i];
			if(	! (CComicSFMHelper::IsKeyValues< CDmeComicBalloon >( currentKeyValues )
				|| CComicSFMHelper::IsKeyValues< CDmeComicPanel >( currentKeyValues ))) 
			{
				returnValue = false;
				break;
			}
		}
	}
	return returnValue;
}


void CComicPageView::HandleDropKeyValuesListOnPageView( CUtlVector< KeyValues * >& keyValuesList,
													   CDmeComicMetaObject *hitObject,
													   float scaledX, 
													   float scaledY,
													   bool needsToCopyBeforePasting )
{
	CUtlVector< CDmeComicMetaObject *>elementsToSelect;
	
	for( int i=0; i<keyValuesList.Count(); i++)
	{
		KeyValues *currentKeyValues = keyValuesList[i];
		if( i == 0 && CComicSFMHelper::IsKeyValuesColor( currentKeyValues ) ) 
		{
			Color droppedColor;
			CComicSFMHelper::GetColorFromKeyValues( currentKeyValues, &droppedColor );
			HandleDropColorOnPageView( droppedColor, hitObject);
			break;
		} 
		else if( i==0 && CComicSFMHelper::IsKeyValues< CDmeFilmClip >( currentKeyValues ) )
		{
			CDmeFilmClip *droppedElement = NULL;
			bool success = CComicSFMHelper::GetFromKeyValues< CDmeFilmClip >( currentKeyValues, droppedElement );
			if( success )
			{
				HandleDropFilmClipOnPageView( droppedElement, hitObject, scaledX, scaledY );
				break;
			}
		}
		else if( CComicSFMHelper::IsKeyValues< CDmeComicBalloon >( currentKeyValues ) )
		{
			CDmeComicBalloon *droppedElement = NULL;
			bool success = CComicSFMHelper::GetFromKeyValues< CDmeComicBalloon >( currentKeyValues, droppedElement );
			if( success )
			{
				if( needsToCopyBeforePasting )
				{
					droppedElement = droppedElement->Copy( TD_DEEP );
				}
				elementsToSelect.AddToTail( droppedElement );
				HandleDropComicBalloonOnPageView( droppedElement, hitObject, scaledX, scaledY );
			}
		}
		else if( CComicSFMHelper::IsKeyValues< CDmeComicPanel >( currentKeyValues ) )
		{
			CDmeComicPanel *droppedElement = NULL;
			bool success = CComicSFMHelper::GetFromKeyValues< CDmeComicPanel>( currentKeyValues, droppedElement );
			if( success )
			{
				if( needsToCopyBeforePasting )
				{
					droppedElement = droppedElement->Copy( TD_DEEP );
				}
				elementsToSelect.AddToTail( droppedElement );
				HandleDropComicPanelOnPageView( droppedElement, hitObject, scaledX, scaledY );
			}
		}
	}
	if( elementsToSelect.Count() > 0 )
	{
		 SetSelectedObjects( elementsToSelect );
		 SelectionHasChanged( false );
	}
}

void CComicPageView::OnPanelDropped( CUtlVector< KeyValues * >& keyValuesList )
{
	DebugLog( "OnPanelDropped" );
	CDmeComicPage *currentPage = GetPage();
	if(currentPage == NULL) 
	{
		return;
	}

	int x, y;
	float scaledX, scaledY;
	CComicVGUIHelper::GetCursorPosition( &x, &y );
	ScreenToLocal( x,y );
	ViewToPageXY( x, y, &scaledX, &scaledY );
	bool canSelectPanels = false;
	bool canSelectBalloons = false;
	CanSelectPanelsAndBalloons( &canSelectPanels, &canSelectBalloons );
	CDmeComicMetaObject *hitObject = currentPage->GetFirstObjectUnderXY( scaledX, scaledY, 0.0, NULL, 
		canSelectPanels, canSelectBalloons);
	
	HandleDropKeyValuesListOnPageView( keyValuesList, hitObject, scaledX, scaledY, true );
	
}