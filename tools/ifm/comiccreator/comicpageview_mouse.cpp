//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "dmecomicpage.h"
#include "dmecomicmetaobject.h"
#include "dmecomicballoon.h"
#include "dmecomicpanel.h"
#include "dmecomicpath.h"
#include "comicbookcontroller.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "comicmodes.h"
#include "dmecomicselectionbox.h"
#include "comicmodelfactory.h"
#include "comicundoelements.h"
#include "comicsfmhelper.h"
#include "3dcameratool.h"
#include <vgui_controls/Menu.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicPageView::CursorPositionAndScaledXY( int *cursorX, int *cursorY, float *scaledX, float *scaledY )
{
	CComicVGUIHelper::GetCursorPosition( cursorX, cursorY );
	ScreenToLocal( *cursorX, *cursorY );
	ViewToPageXY( *cursorX, *cursorY, scaledX, scaledY );
}

//-----------------------------------------------------------------------------

CDmeComicPoint *CComicPageView::GetPointForScaledXY( float scaledX, float scaledY, float knobWidth, 
													 bool searchPanelLayer, bool searchBalloonLayer, 
													 bool onlyTailPoints )
{
	CDmeComicPoint *returnPoint = NULL;
	CUtlVector< CDmeComicPoint *>allPoints;
	GetPage()->CollectAllPointsOfPageIntoVector( allPoints, searchPanelLayer, searchBalloonLayer, onlyTailPoints );

	for( int i=0; i<allPoints.Count(); i++ )
	{
		if( allPoints[ i ]->IsScaledXYNearXY( scaledX, scaledY, knobWidth ) )
		{
			returnPoint = allPoints[ i ];
			break;
		}
	}
	return returnPoint;
}

void CComicPageView::HandleMousePressedWithNormalSelection( vgui::MouseCode code, 
														    bool mousePressedInView,
															int cursorX, int cursorY, 
															float scaledX, float scaledY )
{
	bool isShiftDown = CComicVGUIHelper::IsShiftKeyDown();

	float knobWidth = GetScaledKnobWidth();
	
	CDmeComicPoint *dragPoint = GetPointForScaledXY( scaledX, scaledY, knobWidth, true, true, AllPoints );
	bool interestingDragPoint = dragPoint ? (dragPoint->GetTag() != NormalPoint) : false;
	DebugLog( "Tag %d", dragPoint ? dragPoint->GetTag() : -1 );

	DragMode_t currentDragMode = m_SelectionBox->GetDragModeForScaledXY( scaledX, scaledY, knobWidth );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( code == MOUSE_LEFT || code == MOUSE_RIGHT ) 
	{
		if( currentMode == COMIC_LAYOUT_MODE &&
			mousePressedInView &&
			!interestingDragPoint &&
			( currentDragMode == DragMode_Move_LowerLeft || currentDragMode == DragMode_Move_LowerRight ||
			  currentDragMode == DragMode_Move_UpperLeft || currentDragMode == DragMode_Move_UpperRight )) 
		{
			m_DragMode = currentDragMode;
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Resizing bounding box", UndoChainMouseResizeBoundingBox );
			SelectionHasChanged( false );
			if( code == MOUSE_LEFT && currentMode == COMIC_LAYOUT_MODE ) 
			{
				BeginDragging( cursorX, cursorY );
			}
		} 
		else 
		{
			bool canSelectPanels = true;
			bool canSelectBalloons = true;
		
			if( currentMode == COMIC_LAYOUT_MODE )
			{
				canSelectPanels = controller->CanSelectPanelsInLayoutMode();
				canSelectBalloons = controller->CanSelectBalloonsInLayoutMode();
			}

			CDmeComicMetaObject *hitObject = dragPoint ? dragPoint->GetParentObject() : NULL;
			if( !hitObject )
			{
				hitObject = GetPage()->GetFirstObjectUnderXY( scaledX, scaledY, 0.0, 
					GetSelectedObjects(), 
					canSelectPanels, canSelectBalloons);
			}

			if( hitObject ) 
			{
				bool objectWasSelectedBefore = hitObject->GetIsSelected();
				
				HandleSelectionOfObject( hitObject, true, code == MOUSE_RIGHT );

				CDmeComicBalloon *balloonHitObject = CastElement< CDmeComicBalloon >( hitObject );
				CDmeComicPanel *panelHitObject = CastElement< CDmeComicPanel >( hitObject );

				if( currentMode == COMIC_CONTENT_MODE && balloonHitObject )
				{
					controller->EnterMode( COMIC_LAYOUT_MODE);
				}
				else if( currentMode == COMIC_TEXT_MODE && panelHitObject )
				{
					controller->EnterMode( COMIC_LAYOUT_MODE );
				}

				if( mousePressedInView && code == MOUSE_LEFT && currentMode == COMIC_LAYOUT_MODE ) 
				{
					if( dragPoint )
					{
						m_DragPoint = dragPoint;
						m_DragMode = DragMode_MoveSinglePoint;
						m_flDragPointStartX = scaledX;
						m_flDragPointStartY = scaledY;
						m_DragPointObject = dragPoint->GetParentPath()->GetParentObject();
					}
					else
					{
						m_DragMode = m_SelectionBox->GetDragModeForScaledXY( scaledX, scaledY, knobWidth);
					}
					BeginDragging( cursorX, cursorY );
				} 
				else if( mousePressedInView && code == MOUSE_LEFT && currentMode == COMIC_CONTENT_MODE && m_SelectedObjects.Count() == 1 )
				{
					m_bIsUsingCameraHelper = true;
					m_CameraHelper.OnMousePressed( code );
				}
				else if( mousePressedInView && code == MOUSE_RIGHT ) 
				{
					m_DragMode = DragMode_None;
					OnOpenContextMenu( );
				}
				else if( balloonHitObject && currentMode == COMIC_TEXT_MODE )
				{
					// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change text selection", UndoChainMouseTextSelection );
					
					balloonHitObject->ProcessMousePressed( code, scaledX, scaledY, isShiftDown );
					balloonHitObject->SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex);
					if( !objectWasSelectedBefore )
					{
						balloonHitObject->SetCurrentTextStyleAccordingToTextCursorIndex();
					}
					m_DragMode = DragMode_TextCursor;
					BeginDragging( cursorX, cursorY );
				}
			} 
			else 
			{
				DeselectAllSelectedObjects( false ); 
				m_DragMode = DragMode_None;
				if( code == MOUSE_LEFT )
				{
					if( CComicVGUIHelper::IsOnlyShiftKeyDown() 
						&& ( currentMode == COMIC_LAYOUT_MODE || currentMode == COMIC_TEXT_MODE ) )
					{
						// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add new balloon", 0 );
						controller->ActionAddNewBalloon( scaledX, scaledY);
					}
					else if( currentMode == COMIC_CONTENT_MODE )
					{
						controller->EnterMode( COMIC_LAYOUT_MODE );
					}
					else if ( currentMode == COMIC_TEXT_MODE )
					{
						
						controller->EnterMode( COMIC_LAYOUT_MODE );
					}
				}
				else if( code == MOUSE_RIGHT ) 
				{
					OnOpenContextMenu( );
				}
				
			}
		}
	}
}

void CComicPageView::HandleMousePressedInSingleEditSelectionMode( vgui::MouseCode code, 
																  bool mousePressedInView, 
																  int cursorX, 
																  int cursorY, 
																  float scaledX, 
																  float scaledY 
																  )
{
	if( mousePressedInView )
	{
		if( m_SingleEditSelectedObject )
		{
			if( code == MOUSE_LEFT || code == MOUSE_RIGHT )
			{
				ComicCurvePointType_t selectedCurvePointType;
				CDmeComicPath *selectedPath;
				CDmeComicPoint *selectedPoint = m_SingleEditSelectedObject->GetPointUnderXY( scaledX, scaledY , GetScaleFactor(), &selectedCurvePointType, &selectedPath ); 

				if( selectedPoint )
				{
					{
						if( m_SingleEditSelectedObject->GetSelectedPath() && 
							( selectedPath != m_SingleEditSelectedObject->GetSelectedPath() ))
						{
							m_SingleEditSelectedObject->GetSelectedPath()->SetSelectedPoint( NULL );

						}
						m_SingleEditSelectedObject->SetSelectedPath( selectedPath );
						selectedPath->SetSelectedPoint( selectedPoint , selectedCurvePointType );

						if( code == MOUSE_LEFT )
						{
							// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Move point", UndoChainMouseMovePoint );
							BeginDragging( cursorX, cursorY );
						} 
						else if( code == MOUSE_RIGHT )
						{
							OnOpenContextMenu( );
						}
					}
				}
				else
				{
					// m_SingleEditSelectedObject->GetPath()->SetSelectedPoint( NULL );
					if( code == MOUSE_LEFT ) 
					{
						// BeginDragging( cursorX, cursorY );
					}
					else if( code == MOUSE_RIGHT )
					{
						OnOpenContextMenu( );
					}
				}
			}
			else
			{
				if( m_SingleEditSelectedObject->GetSelectedPath() )
				{
					m_SingleEditSelectedObject->GetSelectedPath()->SetSelectedPoint( NULL );
					m_SingleEditSelectedObject->SetSelectedPath( NULL );
				}
			}
		} 
		else 
		{
			ResetSingleEditSelection( );
		}
		m_DragMode = DragMode_None;
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::HandleMousePressed( vgui::MouseCode code, bool mousePressedInView, int cursorX, int cursorY)
{
	float scaledX, scaledY;
	ViewToPageXY( cursorX, cursorY, &scaledX, &scaledY );
	RequestFocus( );
	m_flLastMousePressedX = scaledX;
	m_flLastMousePressedY = scaledY;
	m_nLastMouseCode = code;

	if( IsInSingleEditSelectionMode() ) 
	{
		HandleMousePressedInSingleEditSelectionMode( code, mousePressedInView, cursorX, cursorY, scaledX, scaledY );
	} 
	else 
	{
		HandleMousePressedWithNormalSelection( code, mousePressedInView, cursorX, cursorY, scaledX, scaledY );
	}
	SetNeedsRedraw( true );
}

bool CComicPageView::IsMouseEventRelatedToStartingMouseEvent( vgui::MouseCode code )
{
	return m_bHandlingMousePressed && ( code == m_nLastMouseCode );
}

void CComicPageView::OnMousePressed( vgui::MouseCode code )
{
	// DebugLog( "%d", code );

	if( m_bHandlingMousePressed )
		return;

	BaseClass::OnMousePressed( code );
	// DebugLog( "%d", code );

	HandlePotentialStillOpenContextMenu( );

	if( !GetPage( ) )
	{
		if( code == MOUSE_RIGHT )
		{
			OnOpenContextMenu();
		}
		return;
	}

	CDisableUndoScopeGuard disabledGuard;
	m_bAltWasDownOnDraggingStart = CComicVGUIHelper::IsAltKeyDown();
	m_bControlWasDownOnDraggingStart = CComicVGUIHelper::IsControlKeyDown();
	m_bShiftWasDownOnDraggingStart = CComicVGUIHelper::IsShiftKeyDown();
	m_bIsPhotoshopDragging = false;

	int  mouseX, mouseY;
	CComicVGUIHelper::GetCursorPosition( &mouseX, &mouseY );
	ScreenToLocal( mouseX, mouseY );

	m_bHandlingMousePressed = true;
	HandleMousePressed( code, true, mouseX, mouseY );
}

//-----------------------------------------------------------------------------

void CComicPageView::OnMouseDoublePressed( vgui::MouseCode code )
{
	// DebugLog( "" );

	if( m_bIsUsingCameraHelper )
	{
		m_CameraHelper.OnKillFocus();
		m_bIsUsingCameraHelper = false;
	}

	BaseClass::OnMouseDoublePressed( code );

	if( !GetPage( ) )
	{
		return;
	}

	int x,y;
	float scaledX, scaledY;
	CursorPositionAndScaledXY( &x, &y, &scaledX, &scaledY );
	RequestFocus( );

	CDisableUndoScopeGuard disabledGuard;

	if( code == MOUSE_LEFT ) 
	{
		CComicBookController *controller = CComicBookController::SharedController();
		ComicEditorMode_t currentMode = controller->GetMode();

		CDmeComicMetaObject *hitObject = GetPage()->GetFirstObjectUnderXY( scaledX, scaledY, 0.0, 
			GetSelectedObjects(), 
			true, true);

		ComicEditorMode_t newMode = currentMode;
		if( hitObject )
		{
			SetSelectedObject( hitObject );
			if( hitObject->IsA< CDmeComicPanel >() )
			{
				newMode = ( currentMode == COMIC_CONTENT_MODE ) ? COMIC_VIEWPORT_SUBMODE : COMIC_CONTENT_MODE;
			}
			else if( hitObject->IsA< CDmeComicBalloon >() )
			{
				newMode = COMIC_TEXT_MODE;
			}
		}
		else
		{
			DeselectAllSelectedObjects( false );
			newMode = COMIC_LAYOUT_MODE;
		}

		if( currentMode != newMode)
		{
			controller->EnterMode( newMode);
		}
		if( hitObject && hitObject->IsA< CDmeComicBalloon >() )
		{
			CDmeComicBalloon *balloonHitObject = CastElement< CDmeComicBalloon >( hitObject );
			if( balloonHitObject )
			{
				balloonHitObject->ProcessMouseDoublePressed( code, scaledX, scaledY, false);
			}
		}
		SetNeedsRedraw( true );
	}

}

void CComicPageView::OnMouseTriplePressed( vgui::MouseCode code )
{
	if( !IsMouseEventRelatedToStartingMouseEvent( code ))
		return;
	
	BaseClass::OnMouseTriplePressed( code );
	// DebugLog( "%d", code );

	int x,y;
	float scaledX, scaledY;
	CursorPositionAndScaledXY( &x, &y, &scaledX, &scaledY );
	RequestFocus( );

	CDisableUndoScopeGuard disabledGuard;

	CDmeComicMetaObject *hitObject = GetPage()->GetFirstObjectUnderXY( scaledX, scaledY, 0.0, 
		GetSelectedObjects(), 
		true, true);

	if( hitObject->IsA< CDmeComicBalloon >() )
	{
		CDmeComicBalloon *balloonHitObject = CastElement< CDmeComicBalloon >( hitObject );
		if( balloonHitObject )
		{
			balloonHitObject->ProcessMouseTriplePressed( code, scaledX, scaledY, false);
		}
	}
	
}

void CComicPageView::OnCursorEntered( )
{
	BaseClass::OnCursorEntered( );
	// DebugLog("");
}

void CComicPageView::OnCursorExited( )
{
	BaseClass::OnCursorExited();
	// DebugLog("");
}

//-----------------------------------------------------------------------------

void CComicPageView::HandleTextCursorMovedByViewXY( int deltaX, int deltaY, bool needsRedraw )
{
	if( IsSingleSelection() )
	{
		// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Text selection", UndoChainMouseTextSelection );
		CDmeComicBalloon *balloonHitObject = CastElement< CDmeComicBalloon >( m_SelectedObjects[ 0 ] );
		if( balloonHitObject )
		{	
			int x,y;
			float scaledX, scaledY;
			CursorPositionAndScaledXY( &x, &y, &scaledX, &scaledY );

			int textCursorIndex = balloonHitObject->GetTextCursorIndex();
			int startSelectionIndex = balloonHitObject->GetStartSelectionIndex();
			int endSelectionIndex = balloonHitObject->GetEndSelectionIndex();
			int currentSelectionIndex = balloonHitObject->GetIndexForPosition( scaledX, scaledY );

			if( (currentSelectionIndex != NoSelectionIndex) &&
				(currentSelectionIndex != textCursorIndex) &&
				( currentSelectionIndex != startSelectionIndex ||
				  currentSelectionIndex != endSelectionIndex ) )
			{
				if( currentSelectionIndex < textCursorIndex )
				{
					balloonHitObject->SetTextSelectionIndexes( currentSelectionIndex , textCursorIndex, false );
				}
				else if( currentSelectionIndex >= textCursorIndex )
				{
					balloonHitObject->SetTextSelectionIndexes( textCursorIndex, currentSelectionIndex, false );
				}
			}
		}
	}

	if( needsRedraw )
	{
		SetNeedsRedraw( true );
	}
}

void CComicPageView::HandleCursorMovedByViewXYNormalSelection( int x, int y, bool needsRedraw, DragMode_t localDragMode )
{
	if( x == 0 && y == 0 )
	{
		return; // no movement happened
	}
	else if( m_SelectedObjects.Count() == 0 )
	{
		DebugLog(" ATTENTION: selected objects got deleted while moving ");
		return; 
	}
	else
	{
		CDmeComicMetaObject *currentObject = NULL;
		DragMode_t realDragMode = ( localDragMode == DragMode_Unspecified ) ? m_DragMode : localDragMode;
		float scaledDeltaX, scaledDeltaY;
		ViewToPageXY( x, y , &scaledDeltaX, &scaledDeltaY );

		// DebugLog( "%d/%d Delta: %f/%f Mode: %d", x, y, scaledDeltaX, scaledDeltaY, m_DragMode );
		if( realDragMode == DragMode_Move )
		{
			bool didProcess = false;
			currentObject = m_SelectedObjects.Head();
			if( IsSingleSelection() && !IsInSingleEditSelectionMode() )
			{
				didProcess = currentObject->ProcessMouseMoved( scaledDeltaX, scaledDeltaY, m_bAltWasDownOnDraggingStart );
				if( didProcess && !needsRedraw )
				{
					SetNeedsRedraw( true );
				}
			}
			if( !didProcess )
			{
				if( m_bIsFirstMoveAfterDragging 
					&& m_bControlWasDownOnDraggingStart 
					&& m_bShiftWasDownOnDraggingStart
					&& !m_bAltWasDownOnDraggingStart )
				{
					DebugLog( "Handle Photoshop Action ");
					// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Copy and paste object", 0 );
					m_bIsPhotoshopDragging = true;
					OnCopy();
					OnPasteAt( UNKNOWN_COORDINATE, UNKNOWN_COORDINATE);
					m_bIsFirstMoveAfterDragging = false;
				}
				else
				{
					// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Move bounding box", UndoChainMouseMoveBoundingBox );
				}

				bool isTailFixed = m_bAltWasDownOnDraggingStart ? TailFixed : TailMoving;

				for(int i=0; i < m_SelectedObjects.Count(); i++)
				{
					currentObject = m_SelectedObjects[i];
					currentObject->UseOnAttributeChangedNotification( false );
					currentObject->MoveBoundingBoxBy( scaledDeltaX, scaledDeltaY, isTailFixed, ForceUpdate );
					currentObject->UseOnAttributeChangedNotification( true );
				}
			}
		}
		else 
		{
			if( m_bIsFirstMoveAfterDragging )
			{
				for(int i=0; i < m_SelectedObjects.Count(); i++)
				{
					m_SelectedObjects[i]->StoreUndoValues();
				}
			}

			float originX = 0.0;
			float originY = 0.0;
			float currentWidthPercentage = 0.0;
			float currentHeightPercentage = 0.0;
			m_SelectionBox->CalculateDragOriginAndPercentage( realDragMode, scaledDeltaX, scaledDeltaY, &originX, &originY, &currentWidthPercentage, &currentHeightPercentage );
			
			// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Resize bounding box", UndoChainMouseResizeBoundingBox );
			for(int i=0; i < m_SelectedObjects.Count(); i++)
			{
				currentObject = m_SelectedObjects[i];
				currentObject->UseOnAttributeChangedNotification( false );
				currentObject->ResizeBoundingBoxByDeltaPercentageXYOnOrigin(
					currentWidthPercentage, currentHeightPercentage, 
					originX, originY,
					m_bShiftWasDownOnDraggingStart, 
					m_bControlWasDownOnDraggingStart, 
					CComicVGUIHelper::IsAltKeyDown() // must be live for FOV
					);
				currentObject->UseOnAttributeChangedNotification( true );
			}	
			
		}

		m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), false );
		if ( needsRedraw )
		{
			SetNeedsRedraw( needsRedraw );
		}
	}

	if( m_bIsFirstMoveAfterDragging )
	{
		m_bAltWasDownOnDraggingStart = CComicVGUIHelper::IsAltKeyDown();
		m_bControlWasDownOnDraggingStart = CComicVGUIHelper::IsControlKeyDown();
		m_bShiftWasDownOnDraggingStart = CComicVGUIHelper::IsShiftKeyDown();
	}
	m_bIsFirstMoveAfterDragging = false;
}

void CComicPageView::HandleCursorMovedByViewXYSingleEditSelection( int x, int y, bool needsRedraw )
{
	if( x == 0 && y == 0 )
	{
		return; // no movement happened
	}
	else
	{
		float scaledDeltaX, scaledDeltaY;
		ViewToPageXY( x, y , &scaledDeltaX, &scaledDeltaY );

		if( m_SingleEditSelectedObject )
		{
			m_SingleEditSelectedObject->MoveSelectedPointBy( scaledDeltaX, scaledDeltaY, m_bControlWasDownOnDraggingStart, m_bIsFirstMoveAfterDragging  );	
		}
	}
	if ( needsRedraw )
	{
		SetNeedsRedraw( needsRedraw );
	}

	m_bIsFirstMoveAfterDragging = false;
}

void CComicPageView::HandleCursorMovedByViewXYMoveSinglePoint( int x, int y, bool needsRedraw )
{
	CDisableUndoScopeGuard disabledGuard;

	if( x == 0 && y == 0 )
	{
		return; // no movement happened
	}
	else
	{
		float scaledDeltaX, scaledDeltaY;
		ViewToPageXY( x, y , &scaledDeltaX, &scaledDeltaY );

		int dragPointTag = m_DragPoint->GetTag();
		if( m_DragPoint && dragPointTag == TailPoint )
		{
			m_DragPointObject->GetPath()->MovePointBy( m_DragPoint, 
				CurvePoint_Normal, 
				scaledDeltaX, scaledDeltaY, false);
		}
		else if( m_DragPoint && dragPointTag == TailCenterControlLeftPoint )
		{
			CDmeComicTail *tail = CastElement< CDmeComicTail >( m_DragPointObject);
			if( tail )
			{
				tail->AddDeltaToCenterLeftDistance( x );
				tail->SetShouldConstructPath( true );
			}
		}
		else if( m_DragPoint && dragPointTag == TailCenterControlRightPoint )
		{
			CDmeComicTail *tail = CastElement< CDmeComicTail >( m_DragPointObject);
			if( tail )
			{
				tail->AddDeltaToCenterRightDistance( x );
				tail->SetShouldConstructPath( true );
			}
		}
	}
	if ( needsRedraw )
	{
		SetNeedsRedraw( needsRedraw );
	}

	m_bIsFirstMoveAfterDragging = false;
}

void CComicPageView::HandleCursorMovedDuringDraggingToViewXY( int x, int y )
{
	if( IsInSingleEditSelectionMode() ) 
	{
		HandleCursorMovedByViewXYSingleEditSelection( x - m_nLastDraggingX, y - m_nLastDraggingY, false );
	}
	else if( m_DragMode == DragMode_TextCursor )
	{
		HandleTextCursorMovedByViewXY( x - m_nLastDraggingX, y - m_nLastDraggingY, false );
	}
	else if( m_DragMode == DragMode_MoveSinglePoint )
	{
		HandleCursorMovedByViewXYMoveSinglePoint( x - m_nLastDraggingX, y - m_nLastDraggingY, false );
	}
	else
	{
		HandleCursorMovedByViewXYNormalSelection( x - m_nLastDraggingX, y - m_nLastDraggingY, false );
	}
	m_nLastDraggingX = x;
	m_nLastDraggingY = y;
}

void CComicPageView::OnCursorMoved( int x, int y )
{
	// x and y are in local coordinates !!!
	BaseClass::OnCursorMoved( x, y );
	// DebugLog( "%d/%d", x, y );	
	if( m_bIsDragging ) {
		CDisableUndoScopeGuard disabledGuard;
		HandleCursorMovedDuringDraggingToViewXY( x, y );

		m_bDraggingWantsRedraw = true;
	}
}

void CComicPageView::BeginDragging( int x, int y )
{
	m_nFirstDraggingX = x;
	m_nFirstDraggingY = y;
	m_nLastDraggingX = x;
	m_nLastDraggingY = y;
	m_bIsDragging = true;
	m_bIsFirstMoveAfterDragging = true;
	m_bDraggingWantsRedraw = false;
	m_flLastDraggingRedrawMilliseconds = CComicVGUIHelper::GetCurrentMilliseconds(); 
	CComicVGUIHelper::AddTickSignal( GetVPanel(), 0 );
	CComicVGUIHelper::SetMouseCapture( GetVPanel() );
}

void CComicPageView::FinalizeDragging( )
{
	if( m_bIsDragging ) 
	{
		m_bIsDragging = false;
		
		if( m_SingleEditSelectedObject ) 
		{
			if( m_SingleEditSelectedObject->GetSelectedPath() )
			{
				m_SingleEditSelectedObject->GetSelectedPath()->SetSelectedPointCurveType(  CurvePoint_Normal );
			}
			m_bDraggingWantsRedraw = true;
		}
		if(m_bDraggingWantsRedraw) 
		{
			m_bDraggingWantsRedraw = false;
			m_flLastDraggingRedrawMilliseconds = 0;
		}
		SetNeedsRedraw( true );

		CComicVGUIHelper::RemoveTickSignal( GetVPanel() );
		CComicVGUIHelper::SetMouseCapture( NULL );
	
		// Under some circumstances the undo is not enabled anymore
		if( !CComicSFMHelper::GetDataModelFromMovieMaker()->IsUndoEnabled() )
		{
			// WantedLog( "UNDO is NOT enabled anymore ");
		}

		CEnableUndoScopeGuard enableUndoScopeGuard;

		if( !m_bIsFirstMoveAfterDragging )
		{
			if( IsInSingleEditSelectionMode() && m_SingleEditSelectedObject )
			{
				CUndoScopeGuard guard( "Edit Path" );
				CUndoPathOutlineManipulation *pUndo = new CUndoPathOutlineManipulation(
					m_SingleEditSelectedObject
					);
				CComicSFMHelper::AddUndoElement( pUndo );
				CComicSFMHelper::MainDocumentHasChanged( "Edit Path", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_ATTRIBUTE_VALUE );
			}
			else if( m_DragMode == DragMode_Move )
			{	
				CUndoScopeGuard guard( "Move Bounding Box" );
				CUndoMoveBoundingBox *pUndo = new CUndoMoveBoundingBox( this, 
					m_SelectedObjects, 
					m_nFirstDraggingX, m_nFirstDraggingY, m_nLastDraggingX, m_nLastDraggingY, m_bAltWasDownOnDraggingStart );
				CComicSFMHelper::AddUndoElement( pUndo );
				CComicSFMHelper::MainDocumentHasChanged( "Move Bounding Box", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_ATTRIBUTE_VALUE );
			}
			else if( m_DragMode == DragMode_MoveSinglePoint )
			{
				CUndoScopeGuard guard( "Move Single Point" );
				CUndoMoveSinglePoint *pUndo = new CUndoMoveSinglePoint( 
					m_DragPoint, 
					m_flDragPointStartX, m_flDragPointStartY );
				CComicSFMHelper::AddUndoElement( pUndo );
				CComicSFMHelper::MainDocumentHasChanged( "Move Single Point", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_ATTRIBUTE_VALUE );
			}
			else if( m_DragMode == DragMode_Move_UpperLeft ||
				m_DragMode == DragMode_Move_UpperRight ||
				m_DragMode == DragMode_Move_LowerRight ||
				m_DragMode == DragMode_Move_LowerLeft )
			{
				float originX = 0.0;
				float originY = 0.0;
				float currentWidthPercentage = 0.0;
				float currentHeightPercentage = 0.0;
				int deltaX = m_nFirstDraggingX - m_nLastDraggingX;
				int deltaY = m_nFirstDraggingY - m_nLastDraggingY;
				float scaledDeltaX, scaledDeltaY;
				ViewToPageXY( deltaX, deltaY , &scaledDeltaX, &scaledDeltaY );
				m_SelectionBox->CalculateDragOriginAndPercentage( m_DragMode, 
					scaledDeltaX, scaledDeltaY,					 
					&originX, &originY, &currentWidthPercentage, &currentHeightPercentage );
				CUndoScopeGuard guard( "Resize Bounding Box" );
				CUndoResizeBoundingBox *pUndo = new CUndoResizeBoundingBox( this,
					m_SelectedObjects, 
					originX, originY, currentWidthPercentage, currentHeightPercentage,
					m_bShiftWasDownOnDraggingStart,
					m_bControlWasDownOnDraggingStart,
					m_bAltWasDownOnDraggingStart
					);
				CComicSFMHelper::AddUndoElement( pUndo );
				CComicSFMHelper::MainDocumentHasChanged( "Resize Bounding Box", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_ATTRIBUTE_VALUE );
			}
		}
		
		if( m_DragPoint)
		{
			m_DragPoint->GetParentObject()->GetBoundingBox()->Update();
		}

		m_bAltWasDownOnDraggingStart = false;
		m_bControlWasDownOnDraggingStart = false;
		m_bShiftWasDownOnDraggingStart = false;
		m_bIsPhotoshopDragging = false;

		m_bIsFirstMoveAfterDragging = false;
		m_DragMode = DragMode_None;
		m_DragPoint = NULL;
		m_DragPointObject = NULL;
		m_SelectionBox->ResetResizingWidthAndHeight();
		
	}
}

void CComicPageView::OnMouseReleased( vgui::MouseCode code )
{
	if( !IsMouseEventRelatedToStartingMouseEvent( code ))
		return;
	
	// DebugLog( "%d", code );

	CDisableUndoScopeGuard disabledGuard;

	if( m_bIsUsingCameraHelper )
	{
		m_CameraHelper.OnMouseReleased( code);
		m_bIsUsingCameraHelper = false;
		// XXX to ensure, that the moving of the camera ends
		m_CameraHelper.OnKillFocus();
	}
	else
	{
		BaseClass::OnMouseReleased( code );

		if( m_bIsDragging ) 
		{
			FinalizeDragging();
		}
	}
	m_bHandlingMousePressed = false;
	m_nLastMouseCode = BUTTON_CODE_NONE;
	
}

void CComicPageView::OnMouseCaptureLost()
{
	if( m_bHandlingMousePressed )
		return;

	BaseClass::OnMouseCaptureLost( );
	
	// DebugLog( "" );

	if( m_bIsDragging ) 
	{
		FinalizeDragging( );
	}
	m_nLastMouseCode = BUTTON_CODE_NONE;
}

void CComicPageView::OnMouseWheeled( int delta )
{
	if( m_bHandlingMousePressed )
		return;

	// DebugLog( "" );

	if( m_bIsUsingCameraHelper )
	{
		m_CameraHelper.OnMouseWheeled( delta );
	}
	else
	{
		BaseClass::OnMouseWheeled( delta );

		if( IsSingleSelection() )
		{
			CDmeComicMetaObject *firstSelectedObject = m_SelectedObjects.Head();
			bool didProcess = firstSelectedObject->ProcessMouseWheeled( delta , IsInSingleEditSelectionMode() );
			if( didProcess )
			{
				SetNeedsRedraw( true );
			}
		}
	}
}
