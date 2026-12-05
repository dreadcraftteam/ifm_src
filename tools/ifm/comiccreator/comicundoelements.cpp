//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicundoelements.h"
#include "comicbooklogging.h"
#include "comicpageview.h"
#include "dmecomictextbox.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpanel.h"
#include "dmecomicpath.h"
#include "dmecomictextchar.h"
#include "dmecomictail.h"
#include "dmecomicboundingbox.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//=============================================================================

CUndoMoveBoundingBox::CUndoMoveBoundingBox( CComicPageView *pageView, CUtlVector< CDmeComicMetaObject *> &selectedObjects, 
					 int oldCursorX, int oldCursorY, int newCursorX, int newCursorY, bool isTailFixed ) :
	BaseClass( "Move Bounding Box" ),
	m_pPageView( pageView ), 
	m_nOldCursorX( oldCursorX ),
	m_nOldCursorY( oldCursorY ),
	m_nNewCursorX( newCursorX ),
	m_nNewCursorY( newCursorY ), 
	m_bIsTailFixed( isTailFixed )
{
	for( int i=0; i<selectedObjects.Count(); i++ )
	{
		m_SelectedObjects.AddToTail( selectedObjects[ i ] );
	}
	m_bEndOfStream = true;
}

CUndoMoveBoundingBox::~CUndoMoveBoundingBox()
{
	DebugLog( "" );
}

void CUndoMoveBoundingBox::MoveSelectedObjects( bool isRedo )
{
	CDmeComicMetaObject *currentObject = NULL;
	int deltaX = m_nOldCursorX - m_nNewCursorX;
	int deltaY = m_nOldCursorY - m_nNewCursorY;
	if( isRedo ) 
	{
		deltaX = -1 * deltaX;
		deltaY = -1 * deltaY;
	}

	float scaledDeltaX, scaledDeltaY;
	m_pPageView->ViewToPageXY( deltaX, deltaY , &scaledDeltaX, &scaledDeltaY );



	for(int i=0; i < m_SelectedObjects.Count(); i++)
	{
		currentObject = m_SelectedObjects[i];
		currentObject->UseOnAttributeChangedNotification( false );
		currentObject->MoveBoundingBoxBy( scaledDeltaX, scaledDeltaY, m_bIsTailFixed, ForceUpdate );
		currentObject->UseOnAttributeChangedNotification( true );
	}
}

void CUndoMoveBoundingBox::Undo()
{
	MoveSelectedObjects( false );
}

void CUndoMoveBoundingBox::Redo()
{
	MoveSelectedObjects( true );
}

//=============================================================================



CUndoResizeBoundingBox::CUndoResizeBoundingBox( CComicPageView *pageView, 
											   CUtlVector< CDmeComicMetaObject *> &selectedObjects, 
											   float originX, float originY,
											   float widthPercentage, float heightPercentage,
											   bool shiftWasDownOnDraggingStart,
											   bool controlWasDownOnDraggingStart,
											   bool altWasDownOnDraggingStart ) :
	BaseClass( "Resize Bounding Box" ),
	m_PanelResizeLookup( DefLessFunc( CDmeComicPanel * ) ),
	m_pPageView( pageView ), 
	m_flOriginX( originX ),
	m_flOriginY( originY ),
	m_flWidthPercentage( widthPercentage ),
	m_flHeightPercentage( heightPercentage ),
	m_bShiftWasDownOnDraggingStart( shiftWasDownOnDraggingStart ),
	m_bControlWasDownOnDraggingStart( controlWasDownOnDraggingStart),
	m_bAltWasDownOnDrasggingStart( altWasDownOnDraggingStart )	
{
	for( int i=0; i<selectedObjects.Count(); i++ )
	{
		CDmeComicMetaObject *currentObject = selectedObjects[ i ];
		CDmeComicPanel *currentPanel = CastElement< CDmeComicPanel >( currentObject );
		m_SelectedObjects.AddToTail( currentObject );
		if( currentPanel )
		{
			CUndoResizeData resizeData( currentPanel );
			m_PanelResizeLookup.Insert( currentPanel, resizeData );
		}
	}
	m_bEndOfStream = true;
}

CUndoResizeBoundingBox::~CUndoResizeBoundingBox()
{
	DebugLog( "" );
}

void CUndoResizeBoundingBox::ResizeSelectedObjects( bool isRedo )
{
	CDmeComicMetaObject *currentObject = NULL;

	float widthPercentage = isRedo ? 1.0 / m_flWidthPercentage : m_flWidthPercentage;
	float heightPercentage = isRedo ? 1.0 / m_flHeightPercentage : m_flHeightPercentage;

	for(int i=0; i < m_SelectedObjects.Count(); i++)
	{
		currentObject = m_SelectedObjects[i];
		currentObject->UseOnAttributeChangedNotification( false );
		currentObject->ResizeBoundingBoxByDeltaPercentageXYOnOrigin(
			widthPercentage, heightPercentage, 
			m_flOriginX, m_flOriginY,
			m_bShiftWasDownOnDraggingStart, 
			m_bControlWasDownOnDraggingStart, 
			m_bShiftWasDownOnDraggingStart
			);
		CDmeComicPanel *currentPanel = CastElement< CDmeComicPanel >( currentObject );
		int index = currentPanel ? m_PanelResizeLookup.Find( currentPanel ) : m_PanelResizeLookup.InvalidIndex();
		if( index != m_PanelResizeLookup.InvalidIndex() )
		{
			CUndoResizeData resizeData = m_PanelResizeLookup.Element( index );
			if( isRedo )
			{
				currentPanel->SetFieldOfViewOfShot( resizeData.m_flRedoFieldOfView );
				currentPanel->SetZoomFactor( resizeData.m_flRedoZoomFactor );
				currentPanel->SetCenterXY( resizeData.m_flRedoCenterX, resizeData.m_flRedoCenterY );
			}
			else
			{
				currentPanel->SetFieldOfViewOfShot( resizeData.m_flUndoFieldOfView );
				currentPanel->SetZoomFactor( resizeData.m_flUndoZoomFactor );
				currentPanel->SetCenterXY( resizeData.m_flUndoCenterX, resizeData.m_flUndoCenterY );
			}
		}
		currentObject->UseOnAttributeChangedNotification( true );
	}	
}

void CUndoResizeBoundingBox::Undo()
{
	ResizeSelectedObjects( false );
}

void CUndoResizeBoundingBox::Redo()
{
	ResizeSelectedObjects( true );
}


//=============================================================================

CUndoPathOutlineManipulation::CUndoPathOutlineManipulation( CDmeComicMetaObject *object ) :
	BaseClass( "Edit Path" ),
	m_pObject( object )
{
	CDisableUndoScopeGuard disabledGuard;
	CDmeComicPath *outlinePath = object->GetPath();
	outlinePath->CopyPointsIntoVector( m_RedoOutlinePoints );
	outlinePath->CopyUndoPointsIntoVector( m_UndoOutlinePoints );

	if( object->GetTextBox() )
	{
		m_bHasTextboxPoints = true;
		CDmeComicPath *textPath = object->GetTextBox()->GetPath();
		if( textPath )
		{
			textPath->CopyPointsIntoVector( m_RedoTextboxPoints );
			textPath->CopyUndoPointsIntoVector( m_UndoTextboxPoints );
		}
	}
	else
	{
		m_bHasTextboxPoints = false;
	}
}


CUndoPathOutlineManipulation::~CUndoPathOutlineManipulation()
{
	DebugLog( "" );
}


void CUndoPathOutlineManipulation::Undo()
{
	CDmeComicPath *outlinePath = m_pObject->GetPath();
	outlinePath->ReplacePathWithPointsFromVector( m_UndoOutlinePoints );
	if( m_bHasTextboxPoints && m_pObject->GetTextBox() )
	{
		CDmeComicPath *textboxPath =  m_pObject->GetTextBox()->GetPath();
		textboxPath->ReplacePathWithPointsFromVector( m_UndoTextboxPoints );
		m_pObject->GetTextBox()->FixPointsFromUndoPathHack();
	}
}

void CUndoPathOutlineManipulation::Redo()
{
	CDmeComicPath *outlinePath = m_pObject->GetPath();
	outlinePath->ReplacePathWithPointsFromVector( m_RedoOutlinePoints );
	if( m_bHasTextboxPoints && m_pObject->GetTextBox() )
	{
		CDmeComicPath *textboxPath =  m_pObject->GetTextBox()->GetPath();
		textboxPath->ReplacePathWithPointsFromVector( m_RedoTextboxPoints );
		m_pObject->GetTextBox()->FixPointsFromUndoPathHack();
	}
}

//=============================================================================


CUndoMoveSinglePoint::CUndoMoveSinglePoint( CDmeComicPoint *point, float startX, float startY ) :
	BaseClass( "Move Single Point" ),
	m_pPoint( point ),
	m_flUndoX( startX ),
	m_flUndoY( startY )
{
	m_flRedoX = point->GetX();
	m_flRedoY = point->GetY();
}

CUndoMoveSinglePoint::~CUndoMoveSinglePoint()
{
	DebugLog( "" );
}

void CUndoMoveSinglePoint::Undo()
{
	DebugLog( "" );
	CDmeComicTail *pointTail = CastElement< CDmeComicTail >( m_pPoint->GetParentPath()->GetParentObject());
	if( pointTail )
	{
		CDmeComicPoint *centerPoint = m_pPoint->GetParentPath()->GetCenterPoint();
		if( centerPoint )
		{
			pointTail->ConstructPath( centerPoint->GetX(), centerPoint->GetY(),
				m_flUndoX, m_flUndoY );
			pointTail->GetParentObject()->GetBoundingBox()->Update();
		}
	}
}

void CUndoMoveSinglePoint::Redo()
{
	DebugLog( "" );
	CDmeComicTail *pointTail = CastElement< CDmeComicTail >( m_pPoint->GetParentPath()->GetParentObject());
	if( pointTail )
	{
		CDmeComicPoint *centerPoint = m_pPoint->GetParentPath()->GetCenterPoint();
		if( centerPoint )
		{
			pointTail->ConstructPath( centerPoint->GetX(), centerPoint->GetY(),
				m_flRedoX, m_flRedoY );
			pointTail->GetParentObject()->GetBoundingBox()->Update();

		}
	}
}


//=============================================================================

CUndoInsertWCHARFromTyping::CUndoInsertWCHARFromTyping( CDmeComicTextBox *pTextBox, 
													   int nInsertionIndex, 
													   CDmeComicTextChar *pTextChar ) :
	BaseClass( "Insert character" ),
	m_pTextBox( pTextBox ),
	m_nInsertionIndex( nInsertionIndex ),
	m_pTextChar( pTextChar )
{
}

CUndoInsertWCHARFromTyping::~CUndoInsertWCHARFromTyping()
{
	DebugLog( "" );
}


void CUndoInsertWCHARFromTyping::Undo()
{
	DebugLog( "" );
	m_pTextBox->RemoveTextCharFromUndo( m_pTextChar );
	m_pTextChar = m_pTextChar->Copy( TD_DEEP );
}

void CUndoInsertWCHARFromTyping::Redo()
{
	DebugLog( "" );
	m_pTextBox->InsertTextCharFromRedo( m_pTextChar, m_nInsertionIndex );
}



//=============================================================================

/*
CUndoObjectSelection::CUndoObjectSelection( CComicPageView *pageView, 
					 CUtlVector< CDmeComicMetaObject *> &oldSelectedObjects,
					 CUtlVector< CDmeComicMetaObject *> &newSelectedObjects
					 ) :
	BaseClass( "Select objects" ),
	m_pPageView( pageView )
{
	for( int i=0; i<oldSelectedObjects.Count(); i++ )
	{
		m_OldSelectedObjects.AddToTail( oldSelectedObjects[ i ] );
	}
	for( int i=0; i<newSelectedObjects.Count(); i++ )
	{
		m_NewSelectedObjects.AddToTail( newSelectedObjects[ i ] );
	}

	m_bEndOfStream = true;
}

void CUndoObjectSelection::Undo()
{
	DebugLog(" UNDO ");
}

void CUndoObjectSelection::Redo()
{
	DebugLog(" REDO ");
}
*/

//=============================================================================

/*
CUndoTextSelection::CUndoTextSelection( CDmeComicTextBox *textbox, 
		int oldSelectionStart, int oldSelectionEnd, int newSelectionStart, int newSelectionEnd ) :
	BaseClass( "Select Text" ),
	m_pTextBox( textbox ), 
	m_nOldSelectionStart( oldSelectionStart ),
	m_nOldSelectionEnd( oldSelectionEnd ),
	m_nNewSelectionStart( newSelectionStart ),
	m_nNewSelectionEnd( newSelectionEnd )
{
		m_bEndOfStream = true;
}

void CUndoTextSelection::Undo()
{
	DebugLog(" UNDO ");
}

void CUndoTextSelection::Redo()
{
	DebugLog(" REDO ");
}
 
*/