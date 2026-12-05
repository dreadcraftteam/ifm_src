//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "dmecomicpath.h"
#include "dmecomiclayer.h"
#include "dmecomicpage.h"
#include "dmecomicselectionbox.h"
#include "comicbookcontroller.h"
#include "comicbooklogging.h"
#include "dmecomicsettings.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicPageView::CanSelectPanelsAndBalloons( bool *canSelectPanels, bool *canSelectBalloons )
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	*canSelectPanels = false;
	*canSelectBalloons = false;
	if( currentMode == COMIC_LAYOUT_MODE )
	{
		*canSelectPanels = controller->CanSelectPanelsInLayoutMode();
		*canSelectBalloons = controller->CanSelectBalloonsInLayoutMode();
	}
	else if( currentMode == COMIC_CONTENT_MODE)
	{
		*canSelectPanels = true;
	} 
	else if( currentMode == COMIC_TEXT_MODE )
	{
		*canSelectBalloons = true;
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::SelectionHasChanged( bool needsRedraw )
{
	CComicBookController *controller = CComicBookController::SharedController();
	if( controller->IsDuringPagesCreation() )
	{
		return;
	}

	if( HasSelectedObjects() ) 
	{
		// objectOfInterest == last selected object, could also be the first
		CDmeComicMetaObject *objectOfInterest = m_SelectedObjects.Tail(); 
		if( CDmeComicSettings::ShouldSelectObjectInNerdEditorOnSelect() ) 
		{
			controller->ActionOpenElementInMovieMaker(objectOfInterest, false);
		}
		if( objectOfInterest->IsA< CDmeComicPanel >() ) 
		{
			CDmeComicPanel *panelOfInterest = CastElement< CDmeComicPanel >( objectOfInterest );
			CDmeFilmClip *shotOfInterest = panelOfInterest->GetShot();
			if( shotOfInterest )
			{
				CComicSFMHelper::SelectShotInMovieMaker( shotOfInterest );
				DmeTime_t globalTime = panelOfInterest->GetGlobalShotTime();
				CComicSFMHelper::JumpToGlobalTimeInMovieMaker( globalTime, needsRedraw );
			}			
		}
	}
	else
	{
		if( CDmeComicSettings::ShouldSelectObjectInNerdEditorOnSelect() ) 
		{
			CDmeComicPage *currentPage = GetPage();
			if( currentPage )
			{
				controller->ActionOpenElementInMovieMaker( currentPage, false );
			}
			else
			{
				controller->ActionOpenElementInMovieMaker( CComicSFMHelper::GetRootObjectFromMovieMaker(), false );
			}
		}
	}

	m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), true );
	if( needsRedraw ) 
	{
		SetNeedsRedraw( true );
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::UpdateSelectionAccordingToLayoutModes()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CUtlVector< CDmeComicMetaObject *>newSelection;
	bool canSelectPanels = controller->CanSelectPanelsInLayoutMode();
	bool canSelectBalloons = controller->CanSelectBalloonsInLayoutMode();

	CDmeComicMetaObject *currentObject = NULL;
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		currentObject = m_SelectedObjects[i];
		if( canSelectPanels && currentObject->IsA< CDmeComicPanel >() )
		{
			newSelection.AddToTail( currentObject );
		}
		if( canSelectBalloons && currentObject->IsA< CDmeComicBalloon >() )
		{
			newSelection.AddToTail( currentObject );
		}
	}
	SetSelectedObjects( newSelection );
}

//-----------------------------------------------------------------------------

void CComicPageView::HandleSelectionOfObject( CDmeComicMetaObject *anObject, 
											  bool respectModifiers, 
											  bool isRightMouseClick ) 
{
	if( anObject == NULL ) 
	{
		DeselectAllSelectedObjects();	
	} 
	else 
	{
		bool isOnlyShiftDown = respectModifiers ? CComicVGUIHelper::IsOnlyShiftKeyDown() : false;
		bool isShiftDown = respectModifiers ? CComicVGUIHelper::IsShiftKeyDown() : false;
		bool isAltDown = respectModifiers ? CComicVGUIHelper::IsAltKeyDown() : false;
		bool isControlDown = respectModifiers ? CComicVGUIHelper::IsControlKeyDown() : false;

		bool objectWasSelected = m_SelectedObjects.HasElement(anObject);
		bool shouldSelectObject = false;

		// multiple selection only in layout mode
		// control should always toggle the selection
		// shift in LayoutMode always extends the selection
		// order is important below
		if( isShiftDown && isControlDown && !isAltDown ) // Photoshop Creation
		{
			shouldSelectObject = true;
		}
		else if( isControlDown && CComicBookController::Mode() == COMIC_LAYOUT_MODE )
		{
			shouldSelectObject = !objectWasSelected;
		}
		else if( isOnlyShiftDown && CComicBookController::Mode() == COMIC_LAYOUT_MODE )
		{
			shouldSelectObject = true;
		}
		
		else
		{
			DeselectAllSelectedObjects();
			if( isControlDown )
			{
				shouldSelectObject = !objectWasSelected;
			}
			else
			{
				shouldSelectObject = true;
				objectWasSelected = false; // to ensure that it gets added
			}
		}

		if( shouldSelectObject && !objectWasSelected )
		{
			anObject->SetIsSelected( true );
			m_SelectedObjects.AddToTail( anObject );
		}
		else if( !shouldSelectObject && objectWasSelected )
		{
			anObject->SetIsSelected( false );
			m_SelectedObjects.FindAndRemove( anObject );
		}

	}

	SelectionHasChanged( false );
}

//-----------------------------------------------------------------------------

void CComicPageView::DeselectAllSelectedObjects( bool withRedraw, bool messageSelectionHasChanged )
{
	bool hasDocument = (CComicSFMHelper::GetMainDocumentFromMovieMaker() != NULL);

	if( hasDocument ) 
	{
		if( m_SingleEditSelectedObject ) 
		{
			m_SingleEditSelectedObject->SetIsInSingleEditMode( false );
		}
		for( int i=0; i < m_SelectedObjects.Count(); i++ ) 
		{
			m_SelectedObjects[i]->SetIsSelected( false );
		}
	}
	m_SelectedObjects.RemoveAll();
	m_SingleEditSelectedObject = NULL;

	if( messageSelectionHasChanged )
	{
		SelectionHasChanged( withRedraw );
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::SetSelectedObject( CDmeComicMetaObject *object )
{
	CUtlVector<CDmeComicMetaObject *>selectedObjects;
	if( object )
	{
		selectedObjects.AddToTail( object );
	}
	SetSelectedObjects( selectedObjects );
}

void CComicPageView::SetSelectedObjects( CUtlVector< CDmeComicMetaObject *> &listOfObjects )
{
	DeselectAllSelectedObjects( false, false );
	int listOfObjectsCount = listOfObjects.Count();
	for( int i=0; i<listOfObjectsCount; i++ )
	{
		listOfObjects[i]->SetIsSelected( true );
		m_SelectedObjects.AddToTail( listOfObjects[i] );
	}
	SelectionHasChanged( true );
}

//=============================================================================

void CComicPageView::OrderObjectsBasedOnLayer( CUtlVector< CDmeComicMetaObject * >& selectedObjects, CUtlVector< CDmeComicMetaObject * >& orderedList )
{
	CUtlVector< CDmeComicMetaObject *>orderedPanels;
	CUtlVector< CDmeComicMetaObject *>orderedBalloons;
	CUtlVector< CDmeComicMetaObject *> *currentList;

	CDmeComicMetaObject *currentObject = NULL;
	for( int i = 0; i < m_SelectedObjects.Count(); i++ )
	{
		currentObject = m_SelectedObjects[i];
		currentList = currentObject->IsA< CDmeComicPanel >() ? &orderedPanels : &orderedBalloons;

		int insertIndex = currentList->Count();
		int indexInLayer = currentObject->GetLayer()->FindObject( currentObject );
			
		for(int k = 0; k < currentList->Count(); k++ )
		{
			CDmeComicMetaObject *currentListObject = currentList->Element( k );
			if( currentListObject->GetLayer()->FindObject(currentListObject) >= indexInLayer )
			{
				insertIndex = k;
				break;
			}
		}
		if( insertIndex == orderedList.Count() )
		{
			currentList->AddToTail( currentObject );
		}
		else
		{
			currentList->InsertBefore( insertIndex, currentObject );
		}
	}
	
	orderedList.RemoveAll();
	orderedList.AddVectorToTail( orderedPanels );
	orderedList.AddVectorToTail( orderedBalloons );
}

CUtlVector< CDmeComicMetaObject *> *CComicPageView::GetSelectedObjects()
{
	return &m_SelectedObjects;
}

bool CComicPageView::HasSelectedObjects()
{
	return m_SelectedObjects.Count() > 0;
}

bool CComicPageView::IsEmptySelection()
{
	return (m_SelectedObjects.Count() == 0);
}

bool CComicPageView::IsSingleSelection()
{
	return (m_SelectedObjects.Count() == 1);
}

bool CComicPageView::IsMultipleSelection()
{
	return (m_SelectedObjects.Count() > 1);
}

//-----------------------------------------------------------------------------

void CComicPageView::RemoveObjectsWithoutLayerFromSelection()
{
	// check whether all m_SelectedObjects are valid
	CUtlVector< CDmeComicMetaObject *> objectsToDelete;
	for( int i = 0; i < m_SelectedObjects.Count(); i++ )
	{
		if( m_SelectedObjects[i]->GetLayer() == NULL )
		{
			objectsToDelete.AddToTail( m_SelectedObjects[ i ] );
		}
	}
	for( int i=0; i< objectsToDelete.Count(); i++ )
	{
		m_SelectedObjects.FindAndRemove( objectsToDelete[ i ] );
	}
}

//-----------------------------------------------------------------------------

bool CComicPageView::IsInSingleEditSelectionMode()
{
	return m_SingleEditSelectedObject != NULL;
}

void CComicPageView::ResetSingleEditSelection()
{
	if( m_SingleEditSelectedObject )
	{
		if( m_SingleEditSelectedObject->GetSelectedPath() )
		{
			m_SingleEditSelectedObject->GetSelectedPath()->SetSelectedPoint( NULL );
			m_SingleEditSelectedObject->SetSelectedPath( NULL );
		}

		m_SingleEditSelectedObject->SetIsInSingleEditMode( false );
	}
	m_SingleEditSelectedObject = NULL;
}

void CComicPageView::SetSingleEditSelectedObject( CDmeComicMetaObject* newValue )
{
	if( m_SingleEditSelectedObject ) 
	{
		m_SingleEditSelectedObject->SetIsInSingleEditMode( false );
	} 
	m_SingleEditSelectedObject = newValue;
	if( m_SingleEditSelectedObject )
	{
		m_SingleEditSelectedObject->SetIsInSingleEditMode( true );
	}
}

CDmeComicMetaObject *CComicPageView::GetSingleEditSelectedObject()
{
	return m_SingleEditSelectedObject;
}

bool CComicPageView::HasSelectedPoint()
{
	if ( m_SingleEditSelectedObject && m_SingleEditSelectedObject->GetSelectedPath() )
	{
		return m_SingleEditSelectedObject->GetSelectedPath()->GetSelectedPoint() != NULL;
	}
	else 
	{
		return false;
	}
}

CDmeComicPoint *CComicPageView::GetSelectedPoint()
{
	if ( m_SingleEditSelectedObject && m_SingleEditSelectedObject->GetSelectedPath() )
	{
		return m_SingleEditSelectedObject->GetSelectedPath()->GetSelectedPoint();
	}
	else 
	{
		return false;
	}
}

ComicCurvePointType_t CComicPageView::GetSelectedPointCurveType()
{
	if ( m_SingleEditSelectedObject && m_SingleEditSelectedObject->GetSelectedPath())
	{
		return m_SingleEditSelectedObject->GetSelectedPath()->GetSelectedCurvePointType();
	}
	else 
	{
		return CurvePoint_Unknown;
	}
}


