//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "dmecomicselectionbox.h"
#include "comicbookcontroller.h"
#include "cairocontext.h"
#include "dmecomicpoint.h"
#include "dmecomicpath.h"
#include "dmecomicsettings.h"
#include "dmecomicmetaobject.h"
#include "comicmodelfactory.h"
#include "dmecomicboundingbox.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicSelectionBox, CDmeComicSelectionBox );

//-----------------------------------------------------------------------------

void CDmeComicSelectionBox::OnConstruction()
{
	m_UpperLeftPoint.Init( this, "upperLeftPoint" );
	m_UpperRightPoint.Init( this, "upperRightPoint" );
	m_LowerRightPoint.Init( this, "lowerRightPoint" );
	m_LowerLeftPoint.Init( this, "lowerLeftPoint" );


	m_Path.Init( this, "path" );
	m_Path.Set( CComicModelFactory::CreatePath( this->GetFileId() ) );
	m_Path->CreateRectangle( 0.0, 0.0, 0.0, 0.0, NoUpdate );

	m_UpperLeftPoint.Set( m_Path->GetNthPoint( 0 ) );
	m_UpperRightPoint.Set( m_Path->GetNthPoint( 1 ) );
	m_LowerRightPoint.Set( m_Path->GetNthPoint( 2 ) );
	m_LowerLeftPoint.Set( m_Path->GetNthPoint( 3 ) );

}

void CDmeComicSelectionBox::OnDestruction()
{
}

//-----------------------------------------------------------------------------

CDmeComicPath *CDmeComicSelectionBox::GetPath()
{
	return m_Path.GetElement();
}

//-----------------------------------------------------------------------------


void CDmeComicSelectionBox::SetRectangle( float x0, float y0, float x1, float y1)
{
	m_Path->GetBoundingBox()->SetShouldUpdate( false );
	m_UpperLeftPoint->SetXY( x0, y0 );
	m_UpperRightPoint->SetXY( x1, y0 );
	m_LowerRightPoint->SetXY( x1, y1 );
	m_LowerLeftPoint->SetXY( x0, y1 );
	m_Path->GetBoundingBox()->SetShouldUpdate( true, NoUpdate );
	// m_Path->GetBoundingBox()->Update();
}


//-----------------------------------------------------------------------------

bool CDmeComicSelectionBox::IsScaledXYInsideBox( float scaledX, float scaledY )
{
	return ( scaledX >= m_UpperLeftPoint->GetX() && 
		scaledX <= m_UpperRightPoint->GetX() &&
		scaledY >= m_UpperLeftPoint->GetY() && 
		scaledY <= m_LowerLeftPoint->GetY());
}



DragMode_t CDmeComicSelectionBox::GetDragModeForScaledXY( float scaledX, float scaledY, float knobWidth )
{
	DragMode_t returnDragMode = DragMode_None;
	if( m_UpperLeftPoint->IsScaledXYNearXY( scaledX, scaledY, knobWidth) ) 
	{
		returnDragMode = DragMode_Move_UpperLeft;
	} 
	else if( m_UpperRightPoint->IsScaledXYNearXY( scaledX, scaledY, knobWidth) ) 
	{
		returnDragMode = DragMode_Move_UpperRight;
	} 
	else if( m_LowerRightPoint->IsScaledXYNearXY( scaledX, scaledY, knobWidth) )
	{
		returnDragMode = DragMode_Move_LowerRight;
	} 
	else if( m_LowerLeftPoint->IsScaledXYNearXY( scaledX, scaledY, knobWidth) )
	{
		returnDragMode = DragMode_Move_LowerLeft;
	}
	else if( IsScaledXYInsideBox( scaledX, scaledY ) ) 
	{
		returnDragMode = DragMode_Move;
	} 
	return returnDragMode;
}

void CDmeComicSelectionBox::CalculateDragOriginAndPercentage( DragMode_t dragMode, 
															float scaledDeltaX, float scaledDeltaY, 
															float *originX, float *originY, 
															float *widthPercentage, float *heightPercentage )
{
	if( dragMode == DragMode_Move_LowerRight )
	{
		m_flCurrentResizingWidth += scaledDeltaX;
		m_flCurrentResizingHeight += scaledDeltaY;
		*originX = m_UpperLeftPoint->GetX();
		*originY = m_UpperLeftPoint->GetY();
	}
	else if( dragMode == DragMode_Move_UpperRight )
	{
		m_flCurrentResizingWidth += scaledDeltaX;
		m_flCurrentResizingHeight -= scaledDeltaY;
		*originX = m_LowerLeftPoint->GetX();
		*originY = m_LowerLeftPoint->GetY();
	}
	else if ( dragMode == DragMode_Move_LowerLeft )
	{
		m_flCurrentResizingWidth -= scaledDeltaX;
		m_flCurrentResizingHeight += scaledDeltaY;
		*originX = m_UpperRightPoint->GetX();
		*originY = m_UpperRightPoint->GetY();
	}
	else if( dragMode == DragMode_Move_UpperLeft )
	{
		m_flCurrentResizingWidth -= scaledDeltaX;
		m_flCurrentResizingHeight -= scaledDeltaY;
		*originX = m_LowerRightPoint->GetX();
		*originY = m_LowerRightPoint->GetY();
	} 

	*widthPercentage = m_flCurrentResizingWidth / m_flLastResizingWidth;
	*heightPercentage = m_flCurrentResizingHeight / m_flLastResizingHeight;

	m_flLastResizingWidth = m_flCurrentResizingWidth;
	m_flLastResizingHeight = m_flCurrentResizingHeight;
}

void CDmeComicSelectionBox::ResetResizingWidthAndHeight( )
{
	m_flStartResizingWidth = 0.0;
	m_flLastResizingWidth = 0.0;
	m_flCurrentResizingWidth = 0.0;
	m_flStartResizingHeight = 0.0;
	m_flCurrentResizingHeight = 0.0;
	m_flLastResizingHeight = 0.0;
}

//-----------------------------------------------------------------------------

void CDmeComicSelectionBox::MoveSelectedPointBy( float moveX, float moveY, bool isControlDown, bool shouldStoreUndo )
{
	if( shouldStoreUndo )
	{
		m_Path->StoreUndoValues();
	}

	CDmeComicPoint *selectedPoint = GetPath()->GetSelectedPoint();
	CDmeComicPoint *moveXPoint = NULL;
	CDmeComicPoint *moveYPoint = NULL;
	if( selectedPoint == m_UpperLeftPoint.GetElement() )
	{
		moveXPoint = m_LowerLeftPoint;
		moveYPoint = m_UpperRightPoint;
	}
	else if( selectedPoint == m_UpperRightPoint.GetElement() )
	{
		moveXPoint = m_LowerRightPoint;
		moveYPoint = m_UpperLeftPoint;
	}
	else if( selectedPoint == m_LowerRightPoint.GetElement() )
	{
		moveXPoint = m_UpperRightPoint;
		moveYPoint = m_LowerLeftPoint;
	}
	else if( selectedPoint == m_LowerLeftPoint.GetElement() )
	{
		moveXPoint = m_UpperLeftPoint;
		moveYPoint = m_LowerRightPoint;
	}
	else
	{
		selectedPoint = NULL;
	}
	if( selectedPoint )
	{
		selectedPoint->SetXY( selectedPoint->GetX() + moveX, selectedPoint->GetY() + moveY);
		moveXPoint->SetXY( moveXPoint->GetX() + moveX, moveXPoint->GetY() );
		moveYPoint->SetXY( moveYPoint->GetX(), moveYPoint->GetY() + moveY);
	}
}

//-----------------------------------------------------------------------------

void CDmeComicSelectionBox::CalculateSelectionBox( CUtlVector< CDmeComicMetaObject *> *selectedObjects, 
											   bool resetSelectionWidthsAndHeights )
{
	int selectedObjectsCount = selectedObjects->Count();


	float minimumX = 0.0;
	float minimumY = 0.0;
	float maximumX = 0.0;
	float maximumY = 0.0;

	if( selectedObjectsCount > 0 ) 
	{
		CDmeComicMetaObject *currentObject = selectedObjects->Element(0);
		CDmeComicBoundingBox *currentBoundingBox = currentObject->GetBoundingBox();
		currentBoundingBox->GetXYXY( &minimumX, &minimumY, &maximumX, &maximumY );

		for( int i=1; i < selectedObjectsCount; i++ ) 
		{
			currentObject = selectedObjects->Element(i);
			currentBoundingBox = currentObject->GetBoundingBox();		
			if( currentBoundingBox->GetX() < minimumX ) 
			{
				minimumX = currentBoundingBox->GetX();
			}
			if( currentBoundingBox->GetY() < minimumY ) 
			{
				minimumY = currentBoundingBox->GetY();
			}
			if( currentBoundingBox->GetX2() > maximumX ) 
			{
				maximumX = currentBoundingBox->GetX2();
			}
			if( currentBoundingBox->GetY2() > maximumY ) 
			{
				maximumY = currentBoundingBox->GetY2();
			}
		}
	}

	SetRectangle( minimumX, minimumY, maximumX, maximumY );

	if( resetSelectionWidthsAndHeights ) 
	{
		m_flStartResizingWidth = maximumX - minimumX;
		m_flCurrentResizingWidth = m_flStartResizingWidth;
		m_flLastResizingWidth = m_flStartResizingWidth;
		m_flStartResizingHeight = maximumY - minimumY;
		m_flCurrentResizingHeight = m_flStartResizingHeight;
		m_flLastResizingHeight = m_flStartResizingHeight;
	}
}

//-----------------------------------------------------------------------------

void CDmeComicSelectionBox::PaintSingleEditSelectionToCairoContext( CCairoContext *context , 
																   float scaleFactor, 
																   bool drawToScreen,
																   bool isDragging )
{
}

void CDmeComicSelectionBox::PaintSelectionToCairoContext( CCairoContext *context , 
														 float scaleFactor, 
														 bool drawToScreen,
														 bool isDragging )
{
}

void CDmeComicSelectionBox::PaintToCairoContext( CCairoContext *context , 
												float scaleFactor, 
												bool drawToScreen,
												bool isDragging )
{
	if( drawToScreen && !isDragging )
	{
		float lineWidth = SELECTION_LINE_WIDTH / scaleFactor;
		float knobWidth = SELECTION_KNOB_WIDTH / scaleFactor;

		ComicEditorMode_t mode = CComicBookController::Mode();
		context->Save();

		context->SetColor( CDmeComicSettings::SelectionColor( mode ));

		context->SetLineWidth( lineWidth );
		context->Path( m_Path );
		context->Stroke();

		if( mode == COMIC_LAYOUT_MODE )
		{
			context->SetLineWidth( 1.0 );
			context->SquareAroundXY( m_UpperLeftPoint->GetX(), m_UpperLeftPoint->GetY(), knobWidth );
			context->Fill();
			context->SquareAroundXY( m_UpperRightPoint->GetX(), m_UpperRightPoint->GetY(), knobWidth );
			context->Fill();
			context->SquareAroundXY( m_LowerRightPoint->GetX(), m_LowerRightPoint->GetY(), knobWidth );
			context->Fill();
			context->SquareAroundXY( m_LowerLeftPoint->GetX(), m_LowerLeftPoint->GetY(), knobWidth );
			context->Fill();
		}
		context->Restore();
	}
}
