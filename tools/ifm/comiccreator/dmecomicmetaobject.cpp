//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpanel.h"
#include "dmecomiclayer.h"
#include "dmecomicpage.h"
#include "dmecomicpath.h"
#include "dmecomicpoint.h"
#include "dmecomictail.h"
#include "cairocontext.h"
#include "comicbooklogging.h"
#include "comicmodelfactory.h"
#include "dmecomictextbox.h"
#include "dmecomicboundingbox.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicMetaObject, CDmeComicMetaObject );

//-----------------------------------------------------------------------------

void CDmeComicMetaObject::OnConstruction()
{
	m_bOnAttributeChanged = false;
	m_bIsSelected = false;
	m_bIsInSingleEditMode = false;
	m_SelectedPath = NULL;

	// XXX should use InitAndCreate
	m_Path.Init( this, "path", FATTRIB_HAS_CALLBACK );
	m_Path.Set( CComicModelFactory::CreatePath( this->GetFileId() ) );

	m_BackgroundColor.Init( this, "backgroundColor", FATTRIB_HAS_CALLBACK );
	m_UseBackground.Init( this, "useBackground", FATTRIB_HAS_CALLBACK );
	m_ForegroundColor.Init( this, "foregroundColor", FATTRIB_HAS_CALLBACK );
	m_FrameColor.Init( this, "frameColor", FATTRIB_HAS_CALLBACK );
	m_FrameWidth.Init( this, "frameWidth", FATTRIB_HAS_CALLBACK );
	m_UseFrame.Init( this, "useFrame", FATTRIB_HAS_CALLBACK );

	m_BackgroundColor.Set( Color(255, 255, 255, 255) );
	m_UseBackground.Set( true );
	m_ForegroundColor.Set( Color(0, 0, 0, 255) );
	m_FrameColor.Set( Color(0, 0, 0, 255) );
	m_FrameWidth.Set( 2.0 );
	m_UseFrame.Set( true );

	m_TemplateBaseID.Init( this, "templateID",  FATTRIB_HIDDEN);
	m_TemplateBaseID.Set( "" );

	m_bOnAttributeChanged = true;

	m_BoundingBox.Init( this, "boundingBox" );
	m_BoundingBox.Set( CComicModelFactory::CreateBoundingBox( this->GetFileId() ));
}


void CDmeComicMetaObject::OnDestruction()
{
}

void CDmeComicMetaObject::OnAttributeChanged( CDmAttribute *pAttribute )
{
	if(m_bOnAttributeChanged) 
	{
		BaseClass::OnAttributeChanged( pAttribute );

		CDmeComicPage *myPage = GetPage();
		if(myPage) 
		{
			myPage->SetDirty(true);
		}
	}
}

void CDmeComicMetaObject::UseOnAttributeChangedNotification( bool newValue, bool notifyOnTrue )
{
	m_bOnAttributeChanged = newValue;
	if(notifyOnTrue && m_bOnAttributeChanged) 
	{
		OnAttributeChanged(NULL);
	}
}

//-----------------------------------------------------------------------------

void CDmeComicMetaObject::SetTemplateBaseID( const char *pID )
{
	m_TemplateBaseID.Set( pID );
}

const char *CDmeComicMetaObject::GetTemplateBaseID( )
{
	return m_TemplateBaseID.Get();
}

//-----------------------------------------------------------------------------

bool CDmeComicMetaObject::GetIsSelected()
{
	return m_bIsSelected;
}

void CDmeComicMetaObject::SetIsSelected( bool newValue )
{
	m_bIsSelected = newValue;
	if( m_bIsSelected == false )
	{
		SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	}	
}

bool CDmeComicMetaObject::GetIsInSingleEditMode()
{
	return m_bIsInSingleEditMode;
}

void CDmeComicMetaObject::SetIsInSingleEditMode( bool newValue )
{
	m_bIsInSingleEditMode = newValue;
	if( GetSelectedPath() )
	{
		GetSelectedPath()->SetSelectedPoint( NULL );
		SetSelectedPath( NULL );
	}
}

void CDmeComicMetaObject::SetSelectedPath( CDmeComicPath *newValue )
{
	m_SelectedPath = newValue;
}

CDmeComicPath *CDmeComicMetaObject::GetSelectedPath()
{
	return m_SelectedPath;
}


//-----------------------------------------------------------------------------

CDmeComicPage *CDmeComicMetaObject::GetPage()
{
	CDmeComicPage *returnValue = NULL;
	CDmeComicLayer *myLayer = GetLayer();

	if(myLayer) 
	{
		returnValue = myLayer->GetPage();
	}
	return returnValue;
}

CDmeComicLayer *CDmeComicMetaObject::GetLayer()
{
	return FindReferringElement< CDmeComicLayer >( this, "objects" );
}

CDmeComicTextBox *CDmeComicMetaObject::GetTextBox()
{
	return NULL;
}

CDmaElementArray< CDmeComicTail> *CDmeComicMetaObject::GetTailArray()
{
	return NULL;
}

//-----------------------------------------------------------------------------

CDmeComicPath *CDmeComicMetaObject::GetPath()
{
	return m_Path.GetElement();
}

CDmeComicPoint *CDmeComicMetaObject::GetPointUnderXYInPath( CDmeComicPath *path,
														    float scaledX, 
														    float scaledY, 
														    float scaleFactor, 
														    ComicCurvePointType_t *selectedCurvePoint)
{
	CDmeComicPoint *returnPoint = NULL;
	*selectedCurvePoint = CurvePoint_Unknown;

	int pointsCount = path->GetPoints().Count();
	float sqRadius = pow( COMICPOINT_RADIUS / scaleFactor, 2);

	if( pointsCount > 0 ) 
	{
		for( int i= pointsCount - 1; i >= 0; i-- ) 
		{
			CDmeComicPoint *currentPoint = path->GetPoints()[ i ];
			int currentType = currentPoint->GetType();
			if( currentType == MOVE_TO  || currentType == LINE_TO) 
			{
				if( pow(scaledX - currentPoint->GetX(), 2 ) + pow( scaledY - currentPoint->GetY() ,2 ) <= sqRadius )
				{
					returnPoint = currentPoint;
					*selectedCurvePoint = CurvePoint_Normal;
					break;
				}
			} 
			else if( currentType == CURVE_TO ) 
			{
				if( pow(scaledX - currentPoint->GetX3(), 2 ) + pow( scaledY - currentPoint->GetY3() ,2 ) <= sqRadius )
				{
					returnPoint = currentPoint;
					*selectedCurvePoint = CurvePoint_3;
					break;
				}
				if( pow(scaledX - currentPoint->GetX2(), 2 ) + pow( scaledY - currentPoint->GetY2() ,2 ) <= sqRadius )
				{
					returnPoint = currentPoint;
					*selectedCurvePoint = CurvePoint_2;
					break;
				}
				if( pow(scaledX - currentPoint->GetX1(), 2 ) + pow( scaledY - currentPoint->GetY1() ,2 ) <= sqRadius )
				{
					returnPoint = currentPoint;
					*selectedCurvePoint = CurvePoint_1;
					break;
				}
			}
		}
	}
	return returnPoint;
}

CDmeComicPoint *CDmeComicMetaObject::GetPointUnderXY( float scaledX, 
													  float scaledY, 
													  float scaleFactor, 
													  ComicCurvePointType_t *selectedCurvePoint, 
													  CDmeComicPath **selectedPath )
{
	CDmeComicPoint *returnPoint = GetPointUnderXYInPath( GetPath(), scaledX, scaledY, scaleFactor, selectedCurvePoint );
	if( returnPoint )
	{
		*selectedPath = GetPath();
	}
	return returnPoint;
}

void CDmeComicMetaObject::MoveSelectedPointBy( float moveX, float moveY, bool isControlDown, bool shouldStoreUndo )
{
	if( shouldStoreUndo )
	{
		GetPath()->StoreUndoValues();
		if( GetTextBox() )
		{
			GetTextBox()->GetPath()->StoreUndoValues();
		}
	}

	CDmeComicPoint *currentPoint = GetSelectedPath()->GetSelectedPoint( );
	ComicCurvePointType_t currentCurvePointType = GetSelectedPath()->GetSelectedCurvePointType( );

	if( currentPoint )
	{	
		GetSelectedPath()->MovePointBy( currentPoint, currentCurvePointType, moveX, moveY, isControlDown );
	}
}

//-----------------------------------------------------------------------------

CDmaColor CDmeComicMetaObject::GetBackgroundColor()
{
	return m_BackgroundColor;
}

void CDmeComicMetaObject::SetBackgroundColor( Color newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Background Color", 0 );
	m_BackgroundColor.Set( newValue );
}

bool CDmeComicMetaObject::GetUseBackground()
{
	return m_UseBackground;
}

void CDmeComicMetaObject::SetUseBackground( bool newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Use Background", 0 );
	m_UseBackground = newValue;
}

CDmaColor CDmeComicMetaObject::GetForegroundColor()
{
	return m_ForegroundColor;
}

void CDmeComicMetaObject::SetForegroundColor( Color newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Foreground Color", 0 );
	m_ForegroundColor.Set( newValue );
}

CDmaColor CDmeComicMetaObject::GetFrameColor()
{
	return m_FrameColor;
}

void CDmeComicMetaObject::SetFrameColor( Color newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Frame Color", 0 );
	m_FrameColor.Set( newValue );
}

float CDmeComicMetaObject::GetFrameWidth()
{
	return m_FrameWidth;
}

void CDmeComicMetaObject::SetFrameWidth( float newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Frame Width", 0 );
	m_FrameWidth = newValue;
}

bool CDmeComicMetaObject::GetUseFrame()
{
	return m_UseFrame;
}

void CDmeComicMetaObject::SetUseFrame( bool newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Use Frame", 0 );
	m_UseFrame = newValue;
}

//-----------------------------------------------------------------------------

void CDmeComicMetaObject::SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex )
{
}

void CDmeComicMetaObject::SetFontFaceName( const char *name )
{
}

const char *CDmeComicMetaObject::GetFontFaceName()
{
	return NULL;
}

void CDmeComicMetaObject::SetFontSize( float fontSize )
{
}

void CDmeComicMetaObject::SetFontDelta( float fontDelta )
{
}

float CDmeComicMetaObject::GetFontSize( )
{
	return 0.0;
}

//-----------------------------------------------------------------------------

CDmeComicBoundingBox *CDmeComicMetaObject::GetBoundingBox()
{
	return m_BoundingBox;
}

void CDmeComicMetaObject::CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints )
{
	GetPath()->CollectPointsIntoVector( vector, onlyTailPoints ); 
	CDmeComicTextBox *textBox = GetTextBox();
	if( textBox )
	{
		textBox->GetPath()->CollectPointsIntoVector( vector, onlyTailPoints ); 
	}
	CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
	int tailCount = tailArray ? tailArray->Count() : 0;
	for( int i=0; i<tailCount; i++ )
	{
		tailArray->Element(i)->CollectPointsIntoVector( vector, onlyTailPoints ); 
	}
}

void CDmeComicMetaObject::SetShouldUpdateForBoundingBox( bool shouldUpdate, bool forceUpdate )
{
	m_BoundingBox->SetShouldUpdate( shouldUpdate, NoUpdate );
	CDmeComicTextBox *textBox = GetTextBox();
	if( textBox )
	{
		textBox->GetBoundingBox()->SetShouldUpdate( shouldUpdate, NoUpdate );
	}
	CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
	int tailCount = tailArray ? tailArray->Count() : 0;
	for( int i=0; i<tailCount; i++ )
	{
		tailArray->Element(i)->GetBoundingBox()->SetShouldUpdate( shouldUpdate, NoUpdate );
	}
	if( shouldUpdate && forceUpdate )
	{
		m_BoundingBox->Update();
	}
}

void CDmeComicMetaObject::UpdateBoundingBoxFromChildren()
{
	// DebugLog( "0x%p", m_BoundingBox );
	m_BoundingBox->SetShouldUpdate( false );
	CUtlVector< CDmeComicPoint *>allPoints;

	GetPath()->GetBoundingBox()->Update();
	CDmeComicTextBox *textBox = GetTextBox();
	bool hasTextBox = ( textBox != NULL );
	if( textBox )
	{
		textBox->GetBoundingBox()->Update();
	}
	CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
	int tailCount = tailArray ? tailArray->Count() : 0;
	bool hasTails = ( tailCount > 0 );
	for( int i=0; i<tailCount; i++ )
	{
		tailArray->Element(i)->GetBoundingBox()->Update();
	}

	float minimumX, minimumY, maximumX, maximumY;
	CollectPointsIntoVector( allPoints, false );
	int pointsCount = allPoints.Count();

	if( (hasTextBox || hasTails) && pointsCount > 0 )
	{
		// DebugLog("Points %d", allPoints.Count() );

		CDmeComicPoint *currentPoint = allPoints[ 0 ];
		minimumX = currentPoint->GetX();
		minimumY = currentPoint->GetY();
		maximumX = currentPoint->GetX();
		maximumY = currentPoint->GetY();

		for( int i=1; i<pointsCount; i++ )
		{
			currentPoint = allPoints[ i ];

			if( currentPoint->GetX() < minimumX ) {
				minimumX = currentPoint->GetX();
			}
			if( currentPoint->GetY() < minimumY ) {
				minimumY = currentPoint->GetY();
			}
			if( currentPoint->GetX() > maximumX ) {
				maximumX = currentPoint->GetX();
			}
			if( currentPoint->GetY() > maximumY ) {
				maximumY = currentPoint->GetY();
			}
		}
	}
	else
	{
		GetPath()->GetBoundingBox()->GetXYXY( &minimumX, &minimumY, &maximumX, &maximumY );
	}
	m_BoundingBox->SetXYXY( minimumX, minimumY, maximumX, maximumY );
	m_BoundingBox->SetShouldUpdate( true, NoUpdate );
}


void CDmeComicMetaObject::BoundingBoxHasChanged( CDmeComicBoundingBox *changedBoundingBox )
{
	// DebugLog( "XXX 0x%p 0x%p", m_BoundingBox, changedBoundingBox );
	// DebugLog( "BB is from path %d", changedBoundingBox == GetPath()->GetBoundingBox() );
 	if( changedBoundingBox == GetPath()->GetBoundingBox() )
	{
		float x1, y1, x2, y2;
		changedBoundingBox->GetXYXY( &x1, &y1, &x2, &y2 );
		m_BoundingBox->SetXYXY( x1, y1, x2, y2 );
	}
	else
	{
		m_BoundingBox->Update( );
	}
}

//-----------------------------------------------------------------------------

void CDmeComicMetaObject::MoveBoundingBoxTo( float moveX, float moveY , bool isTailFixed)
{
	float boundingBoxX = m_BoundingBox->GetX();
	float boundingBoxY = m_BoundingBox->GetY();

	MoveBoundingBoxBy( moveX - boundingBoxX, moveY - boundingBoxY, isTailFixed, ForceUpdate );
}

void CDmeComicMetaObject::MoveBoundingBoxBy( float moveX, float moveY, bool isTailFixed, bool forceUpdate )
{
	GetPath()->MovePathBy( moveX, moveY, isTailFixed, NoUpdate );
	CDmeComicTextBox *textBox = GetTextBox();
	if( textBox )
	{
		textBox->GetPath()->MovePathBy( moveX, moveY, isTailFixed, NoUpdate );
	}
	CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
	int tailCount = tailArray ? tailArray->Count() : 0;
	for( int i=0; i<tailCount; i++ )
	{
		tailArray->Element(i)->GetPath()->MovePathBy( moveX, moveY, isTailFixed, NoUpdate );
	}
	if( forceUpdate )
	{
		m_BoundingBox->Update();
	}
}

//-----------------------------------------------------------------------------
void CDmeComicMetaObject::ResizeTextBoxByDeltaPercentageOnCenter( float delta, bool forceUpdate )
{
	CDmeComicTextBox *textBox = GetTextBox();
	if( textBox )
	{
		CDmeComicPath *textBoxPath = textBox->GetPath();

		float oldBoundingX, oldBoundingY, oldBoundingW, oldBoundingH;
		textBoxPath->GetBoundingBox()->GetXYWH( &oldBoundingX, &oldBoundingY, &oldBoundingW, &oldBoundingH);
		textBoxPath->ResizePathByDeltaPercentageXYOnOrigin( delta, delta, oldBoundingX, oldBoundingY, forceUpdate );

		float moveDeltaX = 0.5 * (oldBoundingW - textBoxPath->GetBoundingBox()->GetW());
		float moveDeltaY = 0.5 * (oldBoundingH - textBoxPath->GetBoundingBox()->GetH());

		textBoxPath->MovePathBy( moveDeltaX, moveDeltaY, true, forceUpdate );
	}
	if( forceUpdate )
	{
		m_BoundingBox->Update();
	}
}

void CDmeComicMetaObject::ResizeBoundingBoxByDeltaPercentageOnCenter( float delta )
{
	float oldBoundingX1, oldBoundingY1, oldBoundingX2, oldBoundingY2;
	GetPath()->GetBoundingBox()->GetXYXY( &oldBoundingX1, &oldBoundingY1, &oldBoundingX2, &oldBoundingY2 );
	float oldBoundingW = oldBoundingX2 - oldBoundingX1;
	float oldBoundingH = oldBoundingY2 - oldBoundingY1;

	ResizeBoundingBoxByDeltaPercentageXYOnOrigin( delta, delta, oldBoundingX1, oldBoundingY1, false, false, false, NoUpdate );
	m_BoundingBox->Update();

	float moveDeltaX = 0.5 * (oldBoundingW - GetPath()->GetBoundingBox()->GetW());
	float moveDeltaY = 0.5 * (oldBoundingH - GetPath()->GetBoundingBox()->GetH());

	MoveBoundingBoxBy( moveDeltaX, moveDeltaY, TailMoving, NoUpdate );
	m_BoundingBox->Update();

	float newBoundingX1, newBoundingY1, newBoundingX2, newBoundingY2;
	GetPath()->GetBoundingBox()->GetXYXY( &newBoundingX1, &newBoundingY1, &newBoundingX2, &newBoundingY2 );

	BoundingBoxWasResized( newBoundingX1 - oldBoundingX1, newBoundingY1 - oldBoundingY1, 
		newBoundingX2 - oldBoundingX2, newBoundingY2 - oldBoundingY2, 
		false, false, false ); 

}

void CDmeComicMetaObject::ResizeBoundingBoxByDeltaPercentageXYOnOrigin( float deltaX, float deltaY, float originX, float originY, 
 																	    bool isShiftDown, bool isControlDown, bool isAltDown,
																		bool forceUpdate )
{
	float oldBoundingX1, oldBoundingY1, oldBoundingX2, oldBoundingY2;
	GetPath()->GetBoundingBox()->GetXYXY( &oldBoundingX1, &oldBoundingY1, &oldBoundingX2, &oldBoundingY2 );

	GetPath()->ResizePathByDeltaPercentageXYOnOrigin( deltaX, deltaY, originX, originY, NoUpdate );
	CDmeComicTextBox *textBox = GetTextBox();
	if( textBox )
	{
		textBox->GetPath()->ResizePathByDeltaPercentageXYOnOrigin( deltaX, deltaY, originX, originY, NoUpdate);
	}
	
	CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
	int tailCount = tailArray ? tailArray->Count() : 0;
	for( int i=0; i<tailCount; i++ )
	{
		tailArray->Element(i)->GetPath()->ResizePathByDeltaPercentageXYOnOrigin( deltaX, deltaY, originX, originY, NoUpdate );
	}

	if( forceUpdate )
	{
		m_BoundingBox->Update();
	
		float newBoundingX1, newBoundingY1, newBoundingX2, newBoundingY2;
		GetPath()->GetBoundingBox()->GetXYXY( &newBoundingX1, &newBoundingY1, &newBoundingX2, &newBoundingY2 );

		BoundingBoxWasResized( newBoundingX1 - oldBoundingX1, newBoundingY1 - oldBoundingY1, 
			newBoundingX2 - oldBoundingX2, newBoundingY2 - oldBoundingY2, 
			isShiftDown, isControlDown, isAltDown); 
	}
}

void CDmeComicMetaObject::BoundingBoxWasResized( float deltaX1, float deltaY1, float deltaX2, float deltaY2, bool isShiftDown, bool isControlDown, bool isAltDown )
{
}



//------------------------------------------------------------------------------

void CDmeComicMetaObject::PaintToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging )
{
}

void CDmeComicMetaObject::PaintSelectionToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging )
{
}

void CDmeComicMetaObject::PaintSingleEditSelectionToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging )
{
}

//-----------------------------------------------------------------------------

bool CDmeComicMetaObject::ProcessKeyCodeTyped( vgui::KeyCode code )
{
	return false;
}


bool CDmeComicMetaObject::ProcessKeyTyped( wchar_t unichar )
{
	return false;
}

bool CDmeComicMetaObject::ProcessMouseWheeled( int delta, bool isInSingleEditMode )
{
	return false;
}

bool CDmeComicMetaObject::ProcessMouseMoved( float moveX, float moveY, bool isModifierDown )
{
	return false;
}

//-----------------------------------------------------------------------------

void CDmeComicMetaObject::StoreUndoValues()
{
}
//-----------------------------------------------------------------------------

bool CDmeComicMetaObject::HasParentObject()
{
	return false;
}

CDmeComicMetaObject *CDmeComicMetaObject::GetParentObject()
{
	return NULL;
}
