//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookdefines.h"
#include "comicpageview.h"
#include "dmecomicpage.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "comicbookcontroller.h"
#include "dmecomicsettings.h"
#include "dmecomiclayer.h"
#include "dmecomicbook.h"
#include "dmecomicpath.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "dmecomicmetaobject.h"
#include "dmecomicselectionbox.h"
#include "comicbookpasteboard.h"
#include "comicrendertask.h"
#include "comicmodelfactory.h"
#include "comictemplatecontroller.h"
#include "comicselectcontentforpaneldialog.h"
#include "dmecomicboundingbox.h"

#include "MovieMaker.h"
#include "MovieDoc.h"

#include "tier1/KeyValues.h"
#include "datamodel/idatamodel.h"
#include "vgui_controls/FileOpenDialog.h"
#include "matsys_controls/colorpickerpanel.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicPageView::OnCreateComic()
{
	CComicBookController::SharedController()->ActionCreateNewComic();
}

void CComicPageView::OnRefreshContentsOfPanel()
{
	if( IsSingleSelection( ) && m_SelectedObjects.Head()->IsA< CDmeComicPanel >( )) 
	{
		CDmeComicPanel *hitPanel = CastElement< CDmeComicPanel >( m_SelectedObjects.Head() );

		if( hitPanel ) 
		{
			CComicRenderTask::RequestRenderingOfPanelInMovieMaker( hitPanel );
		}
	}
}

void CComicPageView::OnGotoTimeInShot(  )
{
	if( IsSingleSelection() && m_SelectedObjects.Head()->IsA< CDmeComicPanel >( ) ) 
	{
		CDmeComicPanel *hitPanel = CastElement< CDmeComicPanel >( m_SelectedObjects.Head( ) );

		if( hitPanel ) 
		{
			CComicRenderTask::RequestRenderingOfPanelInMovieMaker( hitPanel );
		}
	}
}

void CComicPageView::OnResetFOVValueOfPanel()
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Reset FOV of panel", 0 );
	if( IsSingleSelection() && m_SelectedObjects.Head()->IsA< CDmeComicPanel >( ) ) 
	{
		CDmeComicPanel *hitPanel = CastElement< CDmeComicPanel >( m_SelectedObjects.Head( ) );

		if( hitPanel ) 
		{
			hitPanel->ResetFOVValue();
		}
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnEscape( )
{
	if( m_bHandlingMousePressed )
	{
		m_bHandlingMousePressed = false;
		OnMouseCaptureLost(); // XXX is this allowed ?
	}
	else if( IsInSingleEditSelectionMode() )
	{
		OnSingleEditExitSingleEditMode();
		SetNeedsRedraw( true );
	}
	else
	{
		CComicBookController *controller = CComicBookController::SharedController();
		ComicEditorMode_t currentMode = controller->GetMode();
		bool escapeIsNotHandled = true;
		if( currentMode == COMIC_CONTENT_MODE && m_bIsUsingCameraHelper )
		{
			m_CameraHelper.OnKillFocus();
			m_bIsUsingCameraHelper = false;
			escapeIsNotHandled = false;
		}
		
		if( escapeIsNotHandled && currentMode != COMIC_LAYOUT_MODE )
		{
			controller->EnterMode( COMIC_LAYOUT_MODE );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnEnter()
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : 0;

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		if( balloon )
		{
			controller->EnterMode( COMIC_TEXT_MODE );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicPage *currentPage = GetPage();

		if( balloon && balloon->IsEmpty() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Create new balloon on new page", 0 );
			balloon->GetLayer()->RemoveObject( balloon );
			controller->ActionAddNewPage( currentPage->GetPageWidthInPixel(), currentPage->GetPageHeightInPixel(), true);
		}
		else if( balloon )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Split balloon", 0 );
			CDmeComicTextBox *textBox = balloon->GetTextBox();
			int textCursorIndex = textBox->GetTextCursorIndex();
			int lastCharacterIndex = textBox->GetTextLength();
			bool textBoxHasSelection = textBox->HasTextSelection();
			bool createEmptyBalloon = textCursorIndex == lastCharacterIndex && !textBoxHasSelection; 
			if( !createEmptyBalloon )
			{
				if( !textBoxHasSelection )
				{
					textBox->SetTextSelectionIndexes( textCursorIndex, lastCharacterIndex );
				}
				textBox->OnCut();
			}
			CDmeComicBalloon *newBalloon = CComicModelFactory::CreateNewComicBalloon( currentPage, UNKNOWN_COORDINATE, UNKNOWN_COORDINATE, false );
			if( newBalloon && newBalloon->GetTextBox() && !createEmptyBalloon )
			{
				newBalloon->GetTextBox()->OnPaste();
			}
			SetSelectedObject( newBalloon );
		}
	}
}

void CComicPageView::OnShiftEnter()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Insert new line", 0 );
		objectTextBox->OnShiftEnter( );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnControlEnter()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_TEXT_MODE )
	{
		controller->EnterMode( COMIC_LAYOUT_MODE );
	}
}

void CComicPageView::OnTab()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_TEXT_MODE || currentMode == COMIC_LAYOUT_MODE)
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : NULL;
		if( balloon )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Cycle through balloon template", 0 );
			balloon->CycleThroughBalloonTemplates();
		}
	}
}

void CComicPageView::OnDelete( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	
	if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : NULL;
		if( balloon && balloon->GetTextBox() )
		{
			bool balloonIsEmpty = balloon->IsEmpty();
			if( balloonIsEmpty )
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove empty balloon", 0 );
				CDmeComicPage *currentPage = balloon->GetPage();
				CDmeComicMetaObject *nextObject = currentPage->GetObjectLeft( balloon, false, true, Cycle);
				if( nextObject == balloon )
				{
					nextObject = NULL;
				}
				balloon->GetLayer()->RemoveObject( balloon );

				SetSelectedObject( nextObject );
				
				if( nextObject == NULL && currentPage->PageHasNoObjects() && controller->GetActiveComicBook()->GetPageCount() > 1 )
				{
					controller->ActionDeletePage( currentPage );
					CDmeComicPage *selectedPage = controller->GetSelectedComicPage();
					if( selectedPage )
					{
						CDmeComicMetaObject *lastObject = selectedPage->GetObjectRight( NULL, false, true, Cycle ); 
						if( lastObject )
						{
							SetSelectedObject( lastObject );
						}
					}
				}
				else
				{
					SetSelectedObject( nextObject );
				}
			}
			else
			{
				balloon->GetTextBox()->OnDelete(); 
			}
			SetNeedsRedraw( true );
		}
	}
	else if( currentMode == COMIC_LAYOUT_MODE )
	{
		if( IsInSingleEditSelectionMode() )
		{
			if( GetSelectedPoint() )
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Delete point", 0 );
				OnSingleEditRemovePoint();
			}
		}
		else 
		{
			if( HasSelectedObjects( ) ) 
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove selected objects", 0 );
				for(int i=0; i < m_SelectedObjects.Count(); i++) 
				{
					CDmeComicMetaObject *currentObject = m_SelectedObjects[i];
					CDmeComicLayer *currentLayer = currentObject->GetLayer();
					currentLayer->RemoveObject( currentObject );
					
				}
				DeselectAllSelectedObjects();
				SetNeedsRedraw( true );
			}

		}
	}
}

void CComicPageView::OnSelectAll( )
{
	if( GetPage() && CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		DeselectAllSelectedObjects( false );
		CDmeComicMetaObject *currentObject = NULL;
		CComicBookController *controller = CComicBookController::SharedController();
		if( controller->CanSelectPanelsInLayoutMode() )
		{
			CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = GetPage()->GetPanelLayer()->GetObjects();
			for ( int k = currentLayerObjects.Count() - 1; k >= 0; k-- ) 
			{
				currentObject =  currentLayerObjects[k];
				currentObject->SetIsSelected( true );
				m_SelectedObjects.AddToTail( currentObject );
			}
		}
		if( controller->CanSelectBalloonsInLayoutMode())
		{
			CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = GetPage()->GetBalloonLayer()->GetObjects();
			for ( int k = currentLayerObjects.Count() - 1; k >= 0; k-- ) 
			{
				currentObject =  currentLayerObjects[k];
				currentObject->SetIsSelected( true );
				m_SelectedObjects.AddToTail( currentObject );
			}
		}
		SelectionHasChanged( true );
	}
	else if( GetPage() && CComicBookController::Mode() == COMIC_TEXT_MODE )
	{
		CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

		if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
		{
			objectTextBox->OnSelectAll( );
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::OnCut( )
{
	DebugLog("");
	ComicEditorMode_t currentMode = CComicBookController::Mode();
	if( currentMode == COMIC_LAYOUT_MODE || currentMode == COMIC_TEXT_MODE )
	{
		OnCopy();
		OnDelete();
	}
}

void CComicPageView::OnCopy( )
{
	DebugLog("");

	ComicEditorMode_t currentMode = CComicBookController::Mode();

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CUtlVector< CDmeComicMetaObject *>copiedList;
		CUtlVector< CDmeComicMetaObject *>orderedList;
		OrderObjectsBasedOnLayer( m_SelectedObjects, orderedList );
		CopyElements( orderedList, copiedList, TD_DEEP );
		if( copiedList.Count() > 0 )
		{
			CComicBookController::GeneralPasteboard()->SetObjects( copiedList );
		}
	}
	else if ( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;
		if( objectTextBox )
		{
			objectTextBox->OnCopy();
		}
	}
}

void CComicPageView::OnPasteAt( float scaledX, float scaledY )
{
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
#ifdef _DEBUG
	DebugLog("XXX Get %d elements on pasteboard", keyValuesList.Count() );
	CComicVGUIHelper::DescribeMessageList( keyValuesList );
#endif

	HandleDropKeyValuesListOnPageView( keyValuesList, NULL, scaledX, scaledY, true );
}

void CComicPageView::OnPaste( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	bool pasteWasHandled = false;
	if( COMIC_LAYOUT_MODE || COMIC_TEXT_MODE )
	{
		CUtlVector< KeyValues * > keyValuesList;
		CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
		if( CComicBookController::GeneralPasteboard()->IsUnicodeString() )
		{
			controller->ActionPasteUnicodeStringFromPasteboard( false );
			pasteWasHandled = true;
		}
	}

	if( !pasteWasHandled )
	{
		if( currentMode == COMIC_LAYOUT_MODE )
		{
			float scaledX = UNKNOWN_COORDINATE;
			float scaledY = UNKNOWN_COORDINATE;
			int mouseX, mouseY;
			int viewHeight, viewWidth;
			GetSize( viewWidth, viewHeight );
			CComicVGUIHelper::GetCursorPosition( &mouseX, &mouseY );
			ScreenToLocal( mouseX, mouseY );

			if( mouseX >=0 && mouseX <= viewWidth && mouseY>=0 && mouseY<= viewHeight )
			{
				ViewToPageXY( mouseX, mouseY, &scaledX, &scaledY );
			}
			OnPasteAt( scaledX, scaledY );
		}
		else if ( currentMode == COMIC_TEXT_MODE )
		{
			CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;
			if( objectTextBox )
			{
				objectTextBox->OnPaste();
			}
		}
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnBringToFront( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( IsSingleSelection() ) 
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Bring to front", 0 );
			CDmeComicMetaObject *selectedObject = m_SelectedObjects[ 0 ];
			CDmeComicLayer *selectedLayer = selectedObject->GetLayer();
			int selectedIndex = selectedLayer->GetObjects().Find( selectedObject );
			selectedLayer->GetObjects().Remove( selectedIndex );
			selectedLayer->GetObjects().AddToTail( selectedObject );
			SetNeedsRedraw(true);
		}
	}
}

void CComicPageView::OnSendToBack( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( IsSingleSelection() ) 
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Bring to back", 0 );
			CDmeComicMetaObject *selectedObject = m_SelectedObjects[ 0 ];
			CDmeComicLayer *selectedLayer = selectedObject->GetLayer();
			int selectedIndex = selectedLayer->GetObjects().Find( selectedObject );
			selectedLayer->GetObjects().Remove( selectedIndex );
			selectedLayer->GetObjects().InsertBefore( 0, selectedObject );
			SetNeedsRedraw(true);
		}
	}
}

//-----------------------------------------------------------------------------


void CComicPageView::AlignSelectedObjectsWithMode( AlignMode_t mode ) 
{
	if( IsMultipleSelection() ) 
	{
		float myValue = 0.0;
		CDmeComicMetaObject *currentObject = m_SelectedObjects.Head();
		CDmeComicBoundingBox *currentBoundingBox = currentObject->GetBoundingBox();
		switch( mode ) 
		{
		case AlignMode_LeftEdges: 
			myValue = currentBoundingBox->GetX(); 
			break;
		case AlignMode_RightEdges: 
			myValue = currentBoundingBox->GetX2();
			break;
		case AlignMode_TopEdges: 
			myValue = currentBoundingBox->GetY();
			break;
		case AlignMode_BottomEdges:
			myValue = currentBoundingBox->GetY2();
			break;
		case AlignMode_VerticalCenters:
			myValue = currentBoundingBox->GetCenterX();
			break;
		case AlignMode_HorizontalCenters:
			myValue = currentBoundingBox->GetCenterY();
			break;
		}
		float deltaX = 0.0;
		float deltaY = 0.0;
		for( int i=1; i < m_SelectedObjects.Count(); i++ ) 
		{
			currentObject = m_SelectedObjects[i];
			currentBoundingBox = currentObject->GetBoundingBox();
			switch( mode ) 
			{
			case AlignMode_LeftEdges:
				deltaX = myValue - currentBoundingBox->GetX();
				deltaY = 0.0;
				break;
			case AlignMode_RightEdges:
				deltaX = myValue - currentBoundingBox->GetX2();
				deltaY = 0.0;
				break;
			case AlignMode_TopEdges: 
				deltaX = 0.0;
				deltaY = myValue - currentBoundingBox->GetY();
				break;
			case AlignMode_BottomEdges:
				deltaX = 0.0;
				deltaY = myValue - currentBoundingBox->GetY2();
				break;
			case AlignMode_VerticalCenters:
				deltaX = myValue - currentBoundingBox->GetCenterX();
				deltaY = 0.0;
				break;
			case AlignMode_HorizontalCenters:
				deltaX = 0.0;
				deltaY = myValue - currentBoundingBox->GetCenterY();
				break;
			}
			bool isTailFixed = CComicVGUIHelper::IsOnlyAltKeyDown() ? TailFixed : TailMoving;
			currentObject->MoveBoundingBoxBy( deltaX, deltaY, isTailFixed, ForceUpdate );
		}
		m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(),  true );
		SetNeedsRedraw(true);
	}
}

void CComicPageView::OnAlignLeftEdges( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Create left edges", 0 );
		AlignSelectedObjectsWithMode( AlignMode_LeftEdges );
	}
}

void CComicPageView::OnAlignRightEdges( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Align right edges", 0 );
		AlignSelectedObjectsWithMode( AlignMode_RightEdges );
	}
}

void CComicPageView::OnAlignTopEdges( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Align top edges", 0 );
		AlignSelectedObjectsWithMode( AlignMode_TopEdges );
	}
}

void CComicPageView::OnAlignBottomEdges( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Align bottom edges", 0 );
		AlignSelectedObjectsWithMode( AlignMode_BottomEdges );
	}
}

void CComicPageView::OnAlignVerticalCenters( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Align vertical centers", 0 );
		AlignSelectedObjectsWithMode( AlignMode_VerticalCenters );
	}
}

void CComicPageView::OnAlignHorizontalCenters( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Align horizontal centers", 0 );
		AlignSelectedObjectsWithMode( AlignMode_HorizontalCenters );
	}
}

void CComicPageView::OnMakeCenteredRow( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( IsMultipleSelection() ) 
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Make centered row", 0 );
			CDmeComicBoundingBox *headBoundingBox = m_SelectedObjects.Head()->GetBoundingBox();
			float myCenterY = headBoundingBox->GetCenterY();
			float currentX = headBoundingBox->GetX2();

			for( int i=1; i < m_SelectedObjects.Count(); i++ ) 
			{		
				bool isTailFixed = CComicVGUIHelper::IsOnlyAltKeyDown() ? TailFixed : TailMoving;
				CDmeComicMetaObject *currentObject = m_SelectedObjects[i];
				CDmeComicBoundingBox *currentBoundingBox = currentObject->GetBoundingBox();
				currentObject->MoveBoundingBoxBy(
					currentX - currentBoundingBox->GetX(),
					myCenterY - currentBoundingBox->GetCenterY(), 
					isTailFixed, ForceUpdate );
				currentX = currentBoundingBox->GetX2();
			}
			m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), true );
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::OnMakeCenteredColumn( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( IsMultipleSelection() ) 
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Make centered column", 0 );
			CDmeComicBoundingBox *headBoundingBox = m_SelectedObjects.Head()->GetBoundingBox();
			float myCenterX = headBoundingBox->GetCenterX();
			float currentY = headBoundingBox->GetY2();
			for(int i=1; i < m_SelectedObjects.Count(); i++) 
			{		
				bool isTailFixed = CComicVGUIHelper::IsOnlyAltKeyDown() ? TailFixed : TailMoving;
				CDmeComicMetaObject *currentObject = m_SelectedObjects[i];
				CDmeComicBoundingBox *currentBoundingBox = currentObject->GetBoundingBox();
				currentObject->MoveBoundingBoxBy(
					myCenterX - currentBoundingBox->GetCenterX(), 
					currentY - currentBoundingBox->GetY(),
					isTailFixed, ForceUpdate );
				currentY = currentBoundingBox->GetY2();
			}
			m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), true );
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::MakeSelectedObjectsWithSame( bool sameWidth, bool sameHeight )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( IsMultipleSelection() ) 
		{
			CDmeComicBoundingBox *headBoundingBox = m_SelectedObjects.Head()->GetBoundingBox();
			float myWidth = headBoundingBox->GetW();
			float myHeight = headBoundingBox->GetH();
			for( int i=1; i < m_SelectedObjects.Count(); i++ ) 
			{		
				CDmeComicMetaObject *currentObject = m_SelectedObjects[i];
				CDmeComicBoundingBox *currentBoundingBox = currentObject->GetBoundingBox();
				currentObject->ResizeBoundingBoxByDeltaPercentageXYOnOrigin(
					sameWidth ? myWidth / currentBoundingBox->GetW() : 1.0,
					sameHeight ? myHeight / currentBoundingBox->GetH() : 1.0,
					currentBoundingBox->GetX(),
					currentBoundingBox->GetY(), 
					false, false, false);
			}
			m_SelectionBox->CalculateSelectionBox( GetSelectedObjects(), true );
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::OnMakeSameWidth( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Make selected objects same width", 0 );
		MakeSelectedObjectsWithSame( true, false );
	}
}

void CComicPageView::OnMakeSameHeight( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Make selected objects same height", 0 );
		MakeSelectedObjectsWithSame( false, true );
	}
}

void CComicPageView::OnMakeSameSize( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Make selected objects same size", 0 );
		MakeSelectedObjectsWithSame( true, true );
	}
}

//------------------------------------------------------------------------------
void CComicPageView::OnFileSelected( KeyValues *pParams )
{
	KeyValues *pContextKeyValues = pParams->FindKey( "OnExportLowResPNG" );
	if ( pContextKeyValues ) 
	{
		const char *pFileName = pParams->GetString( "fullpath", NULL );
		V_snprintf( m_LastExportLowResPNGFilename, sizeof( m_LastExportLowResPNGFilename ), "%s", pFileName );

		GetPage()->ExportLowResPNG(pFileName);
		return;
	}

	// BaseClass::OnFileSelected( pParams );
}

void CComicPageView::OnExportLowResPNG( )
{
	char pStartingDir[ MAX_PATH ];
	if(V_strlen(m_LastExportLowResPNGFilename) > 0) 
	{
		V_snprintf( pStartingDir, sizeof( pStartingDir ), "%s", m_LastExportLowResPNGFilename );
		V_StripFilename( pStartingDir );
	}
	vgui::FileOpenDialog *pFileOpenDialog = new vgui::FileOpenDialog( 
		this, 
		"#CC_ExportLowResPNG_Title", 
		vgui::FOD_SAVE,
		new KeyValues("OnExportLowResPNG")
		);
	pFileOpenDialog->AddFilter( "*.png", "PNG Files (*.png)", true );
	pFileOpenDialog->AddFilter( "*.*", "All Files (*.*)", false );

	pFileOpenDialog->SetStartDirectory( pStartingDir );
	pFileOpenDialog->SetDeleteSelfOnClose( true );
	pFileOpenDialog->AddActionSignalTarget( this );
	pFileOpenDialog->DoModal( true );
}

void CComicPageView::OnShowPropertiesInMovieMaker( )
{
	if( HasSelectedObjects() ) 
	{
		CComicBookController *controller = CComicBookController::SharedController();
		controller->ActionOpenElementInMovieMaker(m_SelectedObjects.Head(), true);
	}
}

void CComicPageView::OnShowComicSettingsInMovieMaker( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	controller->ActionOpenComicSettingsInMovieMaker( true);
}


void CComicPageView::OnBalloonShape( KeyValues *pParams )
{
	if( HasSelectedObjects() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Reshape balloon", 0 );
		const char *shapeName= pParams->GetString( "shape", NULL );

		int countSelection = m_SelectedObjects.Count();
		if( countSelection >= 0 && m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() )
		{
			CDmeComicBalloon *balloon = CastElement< CDmeComicBalloon >( m_SelectedObjects.Head() );
			CComicTemplateController::SharedTemplates()->ReshapeBalloonAccordingToTemplateID( balloon, shapeName );
			SetNeedsRedraw(true);
		}
	}
}


void CComicPageView::OnEnterSingleEditMode( )
{
	ComicEditorMode_t currentMode = CComicBookController::Mode();

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicMetaObject *firstSelectedObject = IsSingleSelection() ? m_SelectedObjects[0] : NULL;
		if( firstSelectedObject )
		{
			SetSingleEditSelectedObject( firstSelectedObject );
			SetNeedsRedraw( true );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : 0;
		if( balloon )
		{
			balloon->ProcessKeyCodeTyped( KEY_E );
		}
	}
}
//-----------------------------------------------------------------------------

void CComicPageView::OnSingleEditRemovePoint( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CDmeComicPoint *selectedPoint = GetSelectedPoint();
		if( selectedPoint )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove selected point", 0 );
			GetSingleEditSelectedObject()->GetPath()->RemovePoint( selectedPoint, GetSelectedPointCurveType() );
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::OnSingleEditAddLine( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add line", 0 );
		GetSingleEditSelectedObject()->GetPath()->InsertLineToAt( m_flLastMousePressedX, m_flLastMousePressedY, GetSelectedPoint(), !CComicVGUIHelper::IsControlKeyDown() );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditAddCurve( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add curve", 0 );
		GetSingleEditSelectedObject()->GetPath()->InsertCurveToAt( m_flLastMousePressedX, m_flLastMousePressedY, GetSelectedPoint(), !CComicVGUIHelper::IsControlKeyDown() );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditChangeToLine( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change point to line", 0 );
		GetSingleEditSelectedObject()->GetPath()->ChangePointToType( GetSelectedPoint(), LINE_TO );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditChangeToCurve( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change point to curve", 0 );
		GetSingleEditSelectedObject()->GetPath()->ChangePointToType(GetSelectedPoint(), CURVE_TO );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditMakeTailPoint( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add tail property to point", 0 );
		GetSingleEditSelectedObject()->GetPath()->ChangePointToTailPoint(GetSelectedPoint(), true );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditRemoveTailPoint( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove tail property of point", 0 );
		GetSingleEditSelectedObject()->GetPath()->ChangePointToTailPoint(GetSelectedPoint(), false );
		SetNeedsRedraw( true );
	}
}


void CComicPageView::OnSingleEditExitSingleEditMode( )
{
	if( IsInSingleEditSelectionMode() )
	{
		CDmeComicMetaObject *singleEditSelectedObject = m_SingleEditSelectedObject;
		ResetSingleEditSelection( );
		SetSelectedObject( singleEditSelectedObject );
		singleEditSelectedObject->GetBoundingBox()->Update();
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSingleEditExperimentalExport( )
{
	DebugLog( "" );
	if( IsInSingleEditSelectionMode() )
	{
		// g_pDataModel->SaveToFile( pFileName, NULL, "keyvalues2", VGUI_EDITOR_FILE_FORMAT, g_pVguiDoc );
		CDmeComicMetaObject *object = GetSingleEditSelectedObject();
		IDataModel *dataModel = CComicSFMHelper::GetDataModelFromMovieMaker();

		dataModel->SaveToFile("c:\\cc_bla", NULL, "keyvalues2", "cco", object);

		KeyValues *keyValues = new KeyValues( "settings", "bla", 1, "blubber", 200 );
		keyValues->SetColor( "colores", Color(10, 20, 30, 40) );
		keyValues->SetInt( "intes", 314 );

		keyValues->SaveToFile( g_pFullFileSystem, "cfg\\comiccreator.prefs", NULL );
	}
}

void CComicPageView::OnSingleEditExperimentalImport( )
{

	DebugLog( "" );
	if( IsInSingleEditSelectionMode() )
	{
		// g_pDataModel->SaveToFile( pFileName, NULL, "keyvalues2", VGUI_EDITOR_FILE_FORMAT, g_pVguiDoc );
		CDmElement *importedObject = NULL;
		DmFileId_t fileId;
		fileId = g_pDataModel->RestoreFromFile( "c:\\cc_bla", NULL, NULL, &importedObject, CR_FORCE_COPY );

		CDmeComicBalloon *newBalloon = CastElement< CDmeComicBalloon >( importedObject );
		CDmeComicPage *myPage = GetPage();
		CDmeComicLayer *balloonLayer = myPage->GetBalloonLayer();
		if( balloonLayer )
		{
			newBalloon->SetFileId( balloonLayer->GetFileId(), TD_ALL );
			newBalloon->MoveBoundingBoxBy( 100, 100 );
			balloonLayer->AddObject( newBalloon );
			myPage->SetDirty( true );
		}
	}
}

//------------------------------------------------------------------------------



void CComicPageView::OnAddNewElement( )
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	if( controller->GetMode() == COMIC_LAYOUT_MODE )
	{
		bool canSelectPanels = controller->CanSelectPanelsInLayoutMode();
		bool canSelectBalloons = controller->CanSelectBalloonsInLayoutMode();
		if( canSelectPanels && !canSelectBalloons )
		{
			OnAddNewPanel();
		}
		else if( !canSelectPanels && canSelectBalloons )
		{
			OnAddNewBalloon();
		}
		else
		{
			OnOpenNewElementMenu( );
		}
	}
}

void CComicPageView::OnAddNewPanel( )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add new panel", 0 );
		CComicBookController *controller = CComicBookController::SharedController();
		controller->ActionAddNewPanel( m_flLastMousePressedX, m_flLastMousePressedY );
	}
}

void CComicPageView::OnAddNewBalloon( )
{
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_LAYOUT_MODE )
	{	
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add new balloon", 0 );
		controller->ActionAddNewBalloon( m_flLastMousePressedX, m_flLastMousePressedY );
	}
	else if ( currentMode == COMIC_TEXT_MODE )
	{
		if( IsSingleSelection() )
		{
			CDmeComicTextBox *objectTextBox = m_SelectedObjects[0]->GetTextBox();
			if( objectTextBox )
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Toggle bold property on text selection", 0 );
				objectTextBox->OnToggleSelectedTextBold( );
				SetNeedsRedraw( true );
			}
		}
		else
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add new balloon", 0 );
			controller->ActionAddNewBalloon( m_flLastMousePressedX, m_flLastMousePressedY );
		}
	}
}

//------------------------------------------------------------------------------

int CComicPageView::GetPixelDistanceForNudging()
{
	if( CComicVGUIHelper::IsControlKeyDown() )
	{
		return 30;
	}
	else if( CComicVGUIHelper::IsShiftKeyDown() )
	{
		return 10;
	}
	else if( CComicVGUIHelper::IsAltKeyDown() )
	{
		return 1;
	}
	else
	{	
		return 0;
	}
}

void CComicPageView::OnNudgeLeft()
{
	int pixelDistance = GetPixelDistanceForNudging();
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE && pixelDistance > 0 )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Nudge left", 0 );
		HandleCursorMovedByViewXYNormalSelection( -pixelDistance, 0, true, DragMode_Move );
	}
}

void CComicPageView::OnNudgeRight()
{
	int pixelDistance = GetPixelDistanceForNudging();
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE && pixelDistance > 0 )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Nudge right", 0 );
		HandleCursorMovedByViewXYNormalSelection( pixelDistance, 0, true, DragMode_Move );
	}
}

void CComicPageView::OnNudgeUp()
{
	int pixelDistance = GetPixelDistanceForNudging();
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE && pixelDistance > 0 )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Nudge up", 0 );
		HandleCursorMovedByViewXYNormalSelection( 0, -pixelDistance, true, DragMode_Move );
	}
}

void CComicPageView::OnNudgeDown()
{
	int pixelDistance = GetPixelDistanceForNudging();
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE && pixelDistance > 0 )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Nudge down", 0 );
		HandleCursorMovedByViewXYNormalSelection( 0, pixelDistance, true, DragMode_Move ); 
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnAddPageAfterSelectedPage()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add page after selected page", 0 );
	CComicBookController::SharedController()->ActionAddNewPage( 0, 0, currentMode == COMIC_TEXT_MODE );
}

void CComicPageView::OnGoFirstPage()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

		if( objectTextBox )
		{
			if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
			{
				objectTextBox->OnMoveToBegin();
			}
			SetNeedsRedraw( true );
		}
	}
	else if( currentMode == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGotoFirstPage();
	}
}

void CComicPageView::OnGoLastPage()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	
	if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;
		if( objectTextBox  )
		{
			if( !PotentiallyMoveFromTextBox( objectTextBox , Forward ) )
			{
				objectTextBox ->OnMoveToEnd();
			}
			SetNeedsRedraw( true );
		}
	}
	else if( currentMode == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGotoLastPage();
	}
}

void CComicPageView::OnGoPreviousPage()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	
	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGotoPreviousPage();
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : NULL;
		if( balloon && balloon->GetTextBox() )
		{
			bool balloonIsEmpty = balloon->IsEmpty();
			if( balloonIsEmpty )
			{
				CDmeComicMetaObject *nextObject = GetPage()->GetObjectLeft( balloon, false, true, Cycle );
				if( nextObject == balloon )
				{
					nextObject = NULL;
				}
				balloon->GetLayer()->RemoveObject( balloon );
				SetSelectedObject( nextObject );
			}
			else
			{
				balloon->GetTextBox()->OnBackspace(); 
			}
			SetNeedsRedraw( true );
		}
	}
}

void CComicPageView::OnGoNextPage()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : 0;


	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGotoNextPage();
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		if( balloon )
		{
			balloon->ProcessKeyCodeTyped( KEY_SPACE );
		}
	}
}

void CComicPageView::OnGoSelectedPage()
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGotoSelectedPage();
	}
}

void CComicPageView::OnGoVisiblePagesForward()
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGoVisiblePagesForward();
	}
}

void CComicPageView::OnGoVisiblePagesBackward()
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CComicBookController::SharedController()->ActionGoVisiblePagesBackward();
	}
}

//-----------------------------------------------------------------------------

bool CComicPageView::PotentiallyMoveFromTextBox( 
	CDmeComicTextBox *objectTextBox, 
	TextDirection_t textDirection,
	Cycle_t cycleMode)
{
	bool returnValue = false;
	CDmeComicMetaObject *pivotObject = objectTextBox->GetParentObject();

	if( pivotObject && objectTextBox && !objectTextBox->HasTextSelection() )
	{
		if( textDirection == Forward )
		{
			if( objectTextBox->IsCursorAtEnd() )
			{
				CDmeComicMetaObject *nextObject = GetPage()->GetObjectRight( pivotObject, false, true, cycleMode);
				if( nextObject )
				{
					SetSelectedObject( nextObject );
					if( nextObject->GetTextBox() )
					{
						nextObject->GetTextBox()->OnMoveToBegin();
					}
					returnValue = true;
				}
			}
		}
		else if( textDirection == Backward )
		{
			if( objectTextBox->IsCursorAtBegin() /* && !objectTextBox->HasTextSelection() */)
			{
				CDmeComicMetaObject *nextObject = GetPage()->GetObjectLeft( pivotObject, false, true, cycleMode);
				if( nextObject )
				{
					SetSelectedObject( nextObject );
					if( nextObject->GetTextBox() )
					{
						nextObject->GetTextBox()->OnMoveToEnd();
					}
					returnValue = true;
				}
			}
		}
	}
	return returnValue;
}

void CComicPageView::OnSelectLeft()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicMetaObject *object = IsSingleSelection() ? m_SelectedObjects[0] : NULL;
	CDmeComicTextBox *objectTextBox = object ? object->GetTextBox() : NULL;
	
	if( object && currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectLeft( object, controller->CanSelectPanelsInLayoutMode(), controller->CanSelectBalloonsInLayoutMode(), Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( object && currentMode == COMIC_CONTENT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectLeft( object, true, false, Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		if( objectTextBox && !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnMoveCharacterLeft( );
		}
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnSelectRight()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicMetaObject *object = IsSingleSelection() ? m_SelectedObjects[0] : NULL;
	CDmeComicTextBox *objectTextBox = object ? object->GetTextBox() : NULL;
	
	if( object && currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectRight( object, controller->CanSelectPanelsInLayoutMode(), controller->CanSelectBalloonsInLayoutMode(), Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( object && currentMode == COMIC_CONTENT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectRight( object, true, false, Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		if( objectTextBox && !PotentiallyMoveFromTextBox( objectTextBox, Forward ))
		{
			objectTextBox->OnMoveCharacterRight( );
		}
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnSelectUp()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicMetaObject *object = IsSingleSelection() ? m_SelectedObjects[0] : NULL;
	CDmeComicTextBox *objectTextBox = object ? object->GetTextBox() : NULL;

	if( object && currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectUp( object, controller->CanSelectPanelsInLayoutMode(), controller->CanSelectBalloonsInLayoutMode(), Cycle);
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( object && currentMode == COMIC_CONTENT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectUp( object, true, false, Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		if( objectTextBox )
		{
			if( objectTextBox->IsCursorInFirstLine() )
			{
				CDmeComicMetaObject *nextObject = GetPage()->GetObjectLeft( object, false, true, Cycle );
				if( nextObject )
				{
					SetSelectedObject( nextObject );
					if( nextObject->GetTextBox() )
					{
						nextObject->GetTextBox()->OnMoveToEnd();
					}
				}
			}
			else
			{
				objectTextBox->OnMoveLineUp( );
			}
		}
	}
	SetNeedsRedraw( true );
}


void CComicPageView::OnSelectDown()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();
	CDmeComicMetaObject *object = IsSingleSelection() ? m_SelectedObjects[0] : NULL;
	CDmeComicTextBox *objectTextBox = object ? object->GetTextBox() : NULL;

	if( object && currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectDown( object, controller->CanSelectPanelsInLayoutMode(), controller->CanSelectBalloonsInLayoutMode(), Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( object && currentMode == COMIC_CONTENT_MODE )
	{
		CDmeComicMetaObject *nextObject = GetPage()->GetObjectDown( object, true, false, Cycle );
		if( nextObject )
		{
			SetSelectedObject( nextObject );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		if( objectTextBox )
		{
			if( objectTextBox->IsCursorInLastLine() )
			{
				CDmeComicMetaObject *nextObject = GetPage()->GetObjectRight( object, false, true, Cycle );
				if( nextObject )
				{
					SetSelectedObject( nextObject );
					if( nextObject->GetTextBox() )
					{
						nextObject->GetTextBox()->OnMoveToBegin();
					}
				}
			}
			else
			{
				objectTextBox->OnMoveLineDown( );
			}
		}
	}
	SetNeedsRedraw( true );
}

//----------------------------------------------------------------------------- 

void CComicPageView::OnMoveWordLeft()
{
	DebugLog( "" );
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnMoveWordLeft( );
		}

		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnMoveWordRight()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnMoveWordRight( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectCharacterLeft()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		objectTextBox->OnSelectCharacterLeft( );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectCharacterRight()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		objectTextBox->OnSelectCharacterRight( );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectWordLeft()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnSelectWordLeft( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectWordRight()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnSelectWordRight( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectAllWordsBefore()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnSelectAllWordsBefore( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectAllWordsAfter()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnSelectAllWordsAfter( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectLineUp()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnSelectLineUp( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectLineDown()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnSelectLineDown( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnMoveLineBeginningUp()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnMoveLineBeginningUp( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnMoveLineBeginningDown()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnMoveLineBeginningDown( );
		}
		SetNeedsRedraw( true );
	}

}

void CComicPageView::OnSelectLineBeginningUp()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Backward ) )
		{
			objectTextBox->OnSelectLineBeginningUp( );
		}
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnSelectLineBeginningDown()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		if( !PotentiallyMoveFromTextBox( objectTextBox, Forward ) )
		{
			objectTextBox->OnSelectLineBeginningDown( );
		}
		SetNeedsRedraw( true );
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnSplitPanelMByN( int columns, int rows)
{
	DebugLog( "%d x %d", columns, rows );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Split panel m by n", 0 );
		CDmeComicPanel *panel = IsSingleSelection() ? CastElement< CDmeComicPanel >(m_SelectedObjects[0]) : NULL;
		if( panel )
		{
			panel->SplitPanelMByN( columns, rows );
		}
	}
}

void CComicPageView::OnSplitPanel()
{
	DebugLog( "" );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		CDmeComicPanel *panel = IsSingleSelection() ? CastElement< CDmeComicPanel >(m_SelectedObjects[0]) : NULL;
		if( panel )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Split panel", 0 );
			float scaledX, scaledY;
			int  mouseX, mouseY;
			CComicVGUIHelper::GetCursorPosition( &mouseX, &mouseY );
			ScreenToLocal( mouseX, mouseY );
			ViewToPageXY( mouseX, mouseY, &scaledX, &scaledY );

			panel->SplitPanel( scaledX, scaledY, CComicVGUIHelper::IsOnlyShiftKeyDown() );
			
			SetNeedsRedraw( true );
		}
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : NULL;
		if( balloon )
		{
			balloon->ProcessKeyCodeTyped( KEY_B );
		}
	}
	
}

void CComicPageView::OnToggleSelectedTextBold()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Toggle bold property on text selection", 0 );
		objectTextBox->OnToggleSelectedTextBold( );
		SetNeedsRedraw( true );
	}
}

void CComicPageView::OnToggleSelectedTextItalic()
{
	DebugLog( "" );
	CDmeComicTextBox *objectTextBox = IsSingleSelection() ? m_SelectedObjects[0]->GetTextBox() : NULL;

	if( CComicBookController::Mode() == COMIC_TEXT_MODE && objectTextBox )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Toggle italic property on text selection", 0 );
		objectTextBox->OnToggleSelectedTextItalic( );
		SetNeedsRedraw( true );
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnColorPickerCancel( KeyValues *params )
{
	DebugLog( "" );
	// CComicVGUIHelper::DescribeKeyValues( params );
}

void CComicPageView::OnColorPickerPreview( KeyValues *params )
{
	// DebugLog( "" );
	// CComicVGUIHelper::DescribeKeyValues( params );
}

void CComicPageView::OnColorPickerPicked( KeyValues *params )
{
	DebugLog( "" );
	// CComicVGUIHelper::DescribeKeyValues( params );
	
	Color newColor = params->GetColor( "color" );
	
	if ( newColor[ 3 ] == 0 )
	{
		DebugLog( "XXX Alpha is 0");
		// newColor[ 3 ] = 255;
	}
	
	if( params->FindKey( "BackgroundColor" ) )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change background color", 0 );
		for( int i=0; i<m_SelectedObjects.Count(); i++ )
		{
			m_SelectedObjects[i]->SetBackgroundColor( newColor );
		}
	}
	else if( params->FindKey( "ForegroundColor" ) )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change foreground color", 0 );
		for( int i=0; i<m_SelectedObjects.Count(); i++ )
		{
			m_SelectedObjects[i]->SetForegroundColor( newColor );
		}
	}
	else if( params->FindKey( "FrameColor" ) )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Change frame color", 0 );
		for( int i=0; i<m_SelectedObjects.Count(); i++ )
		{
			m_SelectedObjects[i]->SetFrameColor( newColor );
		}
	}

	SetNeedsRedraw( true );
}

void CComicPageView::OnToggleUseBackground(  )
{
	DebugLog( "" );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Toggle use background", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetUseBackground( m_SelectedObjects[i]->GetUseBackground() );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnSetBackgroundColor(  )
{
	DebugLog( "" );
	CColorPickerFrame *pColorPicker = new CColorPickerFrame( this, "#CC_ChooseBackgroundColor" );
	pColorPicker->AddActionSignalTarget( this );

	Color color = m_SelectedObjects.Count() > 0 ? m_SelectedObjects[0]->GetBackgroundColor() : Color( 255, 0, 0, 255 );
	pColorPicker->DoModal( color, new KeyValues( "BackgroundColor" ));
}

void CComicPageView::OnToggleUseFrame(  )
{
	DebugLog( "" );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Toggle use frame", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetUseFrame( m_SelectedObjects[i]->GetUseFrame() );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnFrameDelta( float delta )
{
	DebugLog( "%.3f", delta );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set frame width", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetFrameWidth( m_SelectedObjects[i]->GetFrameWidth() + delta );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnFrameSize( float size)
{
	DebugLog( "%.3f", size );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set frame width", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetFrameWidth( size );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnSetFrameColor(  )
{
	DebugLog( "" );
	CColorPickerFrame *pColorPicker = new CColorPickerFrame( this, "#CC_ChooseFrameColor" );
	pColorPicker->AddActionSignalTarget( this );
	Color color = m_SelectedObjects.Count() > 0 ? m_SelectedObjects[0]->GetFrameColor() : Color( 0, 255, 0, 255 );
	pColorPicker->DoModal( color, new KeyValues( "FrameColor" ) );
}

void CComicPageView::OnSetForegroundColor(  )
{
	DebugLog( "" );
	CColorPickerFrame *pColorPicker = new CColorPickerFrame( this, "#CC_ChooseForegroundColor" );
	pColorPicker->AddActionSignalTarget( this );
	Color color = m_SelectedObjects.Count() > 0 ? m_SelectedObjects[0]->GetForegroundColor() : Color( 0, 0, 255, 255 );
	pColorPicker->DoModal( color, new KeyValues( "ForegroundColor" ) );
}

void CComicPageView::OnFontFaceName( const char *name )
{
	DebugLog( "%s", name );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set font face name", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetFontFaceName( name );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnFontDelta( float delta )
{
	DebugLog( "%.3f", delta );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set font size", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetFontDelta( delta );
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnFontSize( float size)
{
	DebugLog( "%.3f", size );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set font size", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		m_SelectedObjects[i]->SetFontSize( size );
	}
	SetNeedsRedraw( true );
}

//-----------------------------------------------------------------------------

void CComicPageView::OnHorizontalAlignment( int alignment )
{
	DebugLog( "%d", alignment);
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set horizontal alignment", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		CDmeComicBalloon *balloonObject = CastElement< CDmeComicBalloon >( m_SelectedObjects[i] );
		if( balloonObject )
		{
			balloonObject->SetHorizontalAlignment( alignment );
		}
	}
	SetNeedsRedraw( true );
}

void CComicPageView::OnVerticalAlignment( int alignment )
{
	DebugLog( "%d", alignment);
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set vertical alignment", 0 );
	for( int i=0; i<m_SelectedObjects.Count(); i++ )
	{
		CDmeComicBalloon *balloonObject = CastElement< CDmeComicBalloon >( m_SelectedObjects[i] );
		if( balloonObject )
		{
			balloonObject->SetVerticalAlignment( alignment );
		}
	}
	SetNeedsRedraw( true );
}

//-----------------------------------------------------------------------------

void CComicPageView::OnGrowSelection( )
{
	DebugLog( "" );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Grow selection", 0 );
	OnMouseWheeled( -1 );
}

void CComicPageView::OnShrinkSelection( )
{
	DebugLog( "" );
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Shrink selection", 0 );
	OnMouseWheeled( +1 );
}


//-----------------------------------------------------------------------------


void CComicPageView::OnToggleOverlayVisibility( )
{
	OnToggleOverlayVisibilityRespectMode( RespectMode );
}

void CComicPageView::OnToggleOverlayVisibilityRespectMode( int respectMode )
{
	DebugLog( "respectMode %d", respectMode );
	CComicBookController *controller = CComicBookController::SharedController();
	ComicEditorMode_t currentMode = controller->GetMode();

	if( currentMode == COMIC_LAYOUT_MODE || CComicVGUIHelper::IsOnlyControlKeyDown() || respectMode == DontRespectMode )
	{
		controller->ActionToggleEditorOverlayVisibility();
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		CDmeComicBalloon *balloon = IsSingleSelection() ? CastElement< CDmeComicBalloon >(m_SelectedObjects[0]) : NULL;
		if( balloon )
		{
			balloon->ProcessKeyCodeTyped( KEY_H );
		}
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnBreakIntoDebugger( )
{
	DebugLog( "Breakpoint has to be set here" );
}

//------------------------------------------------------------------------------

void CComicPageView::OnUndo( )
{
	DebugLog( "" );
	CComicSFMHelper::GetMainToolFromMovieMaker()->OnUndo();
}

void CComicPageView::OnRedo( )
{
	DebugLog( "" );
	CComicSFMHelper::GetMainToolFromMovieMaker()->OnRedo();

}

//------------------------------------------------------------------------------

void CComicPageView::OnSelectContentForPanel( )
{
	if ( !m_SelectContentForPanelDialog.Get() )
	{
		m_SelectContentForPanelDialog = new CComicSelectContentForPanelDialog( this, "ComicSelectContentForPanelDialog" );
		m_SelectContentForPanelDialog->AddActionSignalTarget( this );
	}
	// XXX weird things with mouse focus happens. There should be API for this
	m_nLastMouseCode = BUTTON_CODE_NONE;
	m_bHandlingMousePressed = false;

	m_SelectContentForPanelDialog->DoModal( GetPage(), m_flLastMousePressedX, m_flLastMousePressedY );

}

void CComicPageView::OnAddPanelWithSelectedContent( KeyValues *params )
{
	int selectedTMS = params->GetInt( "tms" );
	DmeTime_t selectedShotTime = DmeTime_t( selectedTMS );
	CDmeFilmClip *shot = (CDmeFilmClip *)(params->GetPtr( "shot" ));
	float panelX = params->GetFloat( "x" );
	float panelY = params->GetFloat( "y" );
	bool ensureNoOverlapping = params->GetBool( "ensureNoOverlapping" );
	CComicBookController *controller = CComicBookController::SharedController();
	controller->ActionAddNewPanel( panelX, panelY, shot, selectedShotTime, ensureNoOverlapping );
}


//------------------------------------------------------------------------------