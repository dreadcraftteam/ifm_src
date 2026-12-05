//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicpath.h"
#include "dmecomicpoint.h"
#include "dmecomicmetaobject.h"
#include "comicbooklogging.h"
#include "comicmodelfactory.h"
#include "dmecomicboundingbox.h"
#include "datamodel/dmattributevar.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeComicPath, CDmeComicPath);

//-----------------------------------------------------------------------------

void CDmeComicPath::OnConstruction()
{
	m_ComicPoints.Init( this, "comicPoints", FATTRIB_HAS_CALLBACK );
	m_bClosePath.Init( this, "closePath" );
	m_bIsRectangle.Init( this, "isRectangle" );

	m_bClosePath.Set( false );
	m_bIsRectangle.Set( false );

	m_BoundingBox.Init( this, "boundingBox" );
	m_BoundingBox.Set( CComicModelFactory::CreateBoundingBox( this->GetFileId() ) );
}


void CDmeComicPath::OnDestruction()
{
}

//-----------------------------------------------------------------------------

void CDmeComicPath::OnElementUnserialized()
{
	BaseClass::OnElementUnserialized();
	bool shouldUpdate = m_BoundingBox->ShouldUpdate();
	if( shouldUpdate )
	{
		DebugLog( "XXX %d 0x%p", shouldUpdate, m_BoundingBox );
		m_BoundingBox->Update( );
	}
}

/*
void CDmeComicPath::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );
	bool shouldUpdate = m_BoundingBox->ShouldUpdate();
	if( shouldUpdate )
	{
		DebugLog( "XXX %d 0x%p", shouldUpdate, m_BoundingBox );
		m_BoundingBox->Update( );
	}
}

void CDmeComicPath::OnAttributeArrayElementAdded( CDmAttribute *pAttribute, int nFirstElem, int nLastElem )
{
	BaseClass::OnAttributeArrayElementAdded( pAttribute, nFirstElem, nLastElem );
	bool shouldUpdate = m_BoundingBox->ShouldUpdate();
	if( shouldUpdate )
	{
		DebugLog( "XXX %d 0x%p", shouldUpdate, m_BoundingBox );

		m_BoundingBox->Update( );
	}
}

void CDmeComicPath::OnAttributeArrayElementRemoved( CDmAttribute *pAttribute, int nFirstElem, int nLastElem )
{
	BaseClass::OnAttributeArrayElementRemoved( pAttribute, nFirstElem, nLastElem );
	bool shouldUpdate = m_BoundingBox->ShouldUpdate();
	if( shouldUpdate )
	{
		DebugLog( "XXX %d 0x%p", shouldUpdate, m_BoundingBox );

		m_BoundingBox->Update( );
	}
}
*/

//------------------------------------------------------------------------------


CDmeComicMetaObject *CDmeComicPath::GetParentObject()
{
	return FindReferringElement< CDmeComicMetaObject >( this, "path" );
}

//-----------------------------------------------------------------------------

CDmaElementArray< CDmeComicPoint > &CDmeComicPath::GetPoints()
{
	return m_ComicPoints;
}

int CDmeComicPath::GetPointsCount()
{
	return m_ComicPoints.Count();
}

CDmeComicPoint *CDmeComicPath::GetFirstPoint()
{
	return ( m_ComicPoints.Count() > 0 ) ? m_ComicPoints[0] : NULL;
}

CDmeComicPoint *CDmeComicPath::GetLastPoint()
{
	int pointsCount = GetPointsCount();
	return pointsCount > 0 ? m_ComicPoints[ pointsCount - 1 ] : NULL;
}

CDmeComicPoint *CDmeComicPath::GetNthPoint( int n )
{
	return ( n >= 0 && n < GetPointsCount() ) ? m_ComicPoints[ n ] : NULL;
}

//-----------------------------------------------------------------------------

CDmeComicBoundingBox *CDmeComicPath::GetBoundingBox()
{
	return m_BoundingBox;
}

//-----------------------------------------------------------------------------

void CDmeComicPath::SetSelectedPoint( CDmeComicPoint *newValue, ComicCurvePointType_t newCurvePointType)
{
	m_SelectedComicPoint = newValue;
	m_SelectedComicCurvePointType = newCurvePointType;
}

CDmeComicPoint *CDmeComicPath::GetSelectedPoint()
{
	return m_SelectedComicPoint;
}

void CDmeComicPath::SetSelectedPointCurveType( ComicCurvePointType_t newCurvePointType )
{
	m_SelectedComicCurvePointType = newCurvePointType;
}

ComicCurvePointType_t CDmeComicPath::GetSelectedCurvePointType( )
{
	return m_SelectedComicCurvePointType;
}

//-----------------------------------------------------------------------------

void CDmeComicPath::ResetPath( )
{
	m_ComicPoints.RemoveAll();
}

CDmeComicPoint * CDmeComicPath::MoveTo( float x, float y )
{
	CDmeComicPoint *newPoint = CComicModelFactory::CreateMoveTo( this->GetFileId(), x, y);
	m_ComicPoints.AddToTail( newPoint );
	return newPoint;
}

CDmeComicPoint * CDmeComicPath::LineTo( float x, float y )
{
	CDmeComicPoint *newPoint = CComicModelFactory::CreateLineTo( this->GetFileId(), x, y);
	m_ComicPoints.AddToTail( newPoint );
	return newPoint;
}

CDmeComicPoint * CDmeComicPath::CurveTo( float x1, float y1, float x2, float y2, float x3, float y3 )
{
	CDmeComicPoint *newPoint = CComicModelFactory::CreateCurveTo( this->GetFileId(), x1, y1, x2, y2, x3, y3 );
	m_ComicPoints.AddToTail( newPoint );
	return newPoint;
}

void CDmeComicPath::SetClosePath(bool newValue )
{
	m_bClosePath = newValue;
}

bool CDmeComicPath::GetClosePath()
{
	return m_bClosePath;
}

//-----------------------------------------------------------------------------

void CDmeComicPath::CreateRectangle( float x1, float y1, float x2, float y2, bool forceUpdate )
{
	m_BoundingBox->SetShouldUpdate( false );
	ResetPath( );
	// Assumption from now on: Certain points are on certain positions
	float upperLeftX = x1 < x2 ? x1 : x2;
	float upperLeftY = y1 < y2 ? y1 : y2;
	float lowerRightX = x1 >= x2 ? x1 : x2;
	float lowerRightY = y1 >= y2 ? y1 : y2;

	LineTo( upperLeftX, upperLeftY ); // 0 upper left point
	LineTo( lowerRightX, upperLeftY ); // 1
	LineTo( lowerRightX, lowerRightY ); // 2 lower right point
	LineTo( upperLeftX, lowerRightY ); // 3
	SetClosePath( true );
	m_bIsRectangle = true;
	m_BoundingBox->SetShouldUpdate( true, forceUpdate );
}

void CDmeComicPath::SetRectangle( float x1, float y1, float x2, float y2, bool forceUpdate )
{
	if( m_bIsRectangle )
	{
		float upperLeftX = x1 < x2 ? x1 : x2;
		float upperLeftY = y1 < y2 ? y1 : y2;
		float lowerRightX = x1 >= x2 ? x1 : x2;
		float lowerRightY = y1 >= y2 ? y1 : y2;
		m_ComicPoints[ 0 ]->SetXY( upperLeftX, upperLeftY );   // 0 upper left point
		m_ComicPoints[ 1 ]->SetXY( lowerRightX, upperLeftY );  // 1
		m_ComicPoints[ 2 ]->SetXY( lowerRightX, lowerRightY ); // 2 lower right point
		m_ComicPoints[ 3 ]->SetXY( upperLeftX, lowerRightY );  // 3
		if( forceUpdate )
		{
			m_BoundingBox->Update();
		}
	}
	else
	{
		CreateRectangle( x1, y1, x2, y2, forceUpdate );
	}
}

bool CDmeComicPath::IsRectangle()
{
	return m_bIsRectangle;
}

float CDmeComicPath::GetWidth()
{
	float returnValue = 0.0;
	if( m_bIsRectangle )
	{
		CDmeComicPoint *upperLeft = GetUpperLeftPoint();
		CDmeComicPoint *lowerRight = GetLowerRightPoint();
		returnValue = lowerRight->GetX() - upperLeft->GetX();
	}
	else
	{
		int pointsCount = m_ComicPoints.Count();
		if( pointsCount >= 1)
		{
			float min = m_ComicPoints[0]->GetX();	
			float max = min;
			for ( int i=1; i < pointsCount; i++ )
			{
				float current = m_ComicPoints[i]->GetX();
				if( min > current )
				{
					min = current;
				}
				if( max < current )
				{
					max = current;
				}
			}
			returnValue = max - min;
		}
	}
	return returnValue;
}

float CDmeComicPath::GetHeight()
{
	float returnValue = 0.0;
	if( m_bIsRectangle )
	{
		CDmeComicPoint *upperLeft = GetUpperLeftPoint();
		CDmeComicPoint *lowerRight = GetLowerRightPoint();
		returnValue = lowerRight->GetY() - upperLeft->GetY();
	}
	else
	{
		int pointsCount = m_ComicPoints.Count();
		if( pointsCount >= 1)
		{
			float min = m_ComicPoints[0]->GetY();	
			float max = min;
			for ( int i=1; i < pointsCount; i++ )
			{
				float current = m_ComicPoints[i]->GetY();
				if( min > current )
				{
					min = current;
				}
				if( max < current )
				{
					max = current;
				}
			}
			returnValue = max - min;
		}
	}
	return returnValue;
}

//-----------------------------------------------------------------------------

bool CDmeComicPath::CanRemovePoint(CDmeComicPoint *point)
{
	return ( point && 
		( m_ComicPoints.Count() >= 4 ) && 
		( !m_bIsRectangle ) &&
		( point->IsMoveTo() || point->IsLineTo() || point->IsCurveTo()) );
}

void CDmeComicPath::RemovePoint( CDmeComicPoint *point, ComicCurvePointType_t pointType )
{
	int index = m_ComicPoints.Find( point );
	if( index >= 0 && CanRemovePoint( point ) )
	{
		if( point->IsMoveTo() )
		{
			m_ComicPoints.Remove( index );
			if( m_ComicPoints.Count() >= index ) 
			{
				m_ComicPoints[ index ]->SetType( MOVE_TO );
			}
		}	
		else if( point->IsLineTo() || point->IsCurveTo() )
		{
			 m_ComicPoints.Remove( index );
		}
	}
}

CDmeComicPoint *CDmeComicPath::FindNearestPoint( float x, float y)
{
	CDmeComicPoint *returnPoint = m_ComicPoints[0];
	float returnSquareDistance = returnPoint->GetSquareDistanceTo( x, y);

	for( int i=1; i < m_ComicPoints.Count(); i++ )
	{
		CDmeComicPoint *currentPoint = m_ComicPoints[i];
		float currentSquareDistance = currentPoint->GetSquareDistanceTo( x, y );
		if( currentSquareDistance <= returnSquareDistance )
		{
			returnSquareDistance = currentSquareDistance;
			returnPoint = currentPoint;
		}
	}

	return returnPoint;	
}

CDmeComicPoint *CDmeComicPath::FindNearestPoint( CDmeComicPoint *point )
{
	if( m_ComicPoints.Count() == 0 || point == NULL)
		return NULL;
	return FindNearestPoint( point->GetX(), point->GetY() );
}

CDmeComicPoint *CDmeComicPath::GetPointBeforePoint( CDmeComicPoint *aPoint )
{
	CDmeComicPoint *returnPoint = NULL;
	int currentIndex = m_ComicPoints.Find( aPoint );
	if( currentIndex >= 0 )
	{
		int startIndex = currentIndex;
		currentIndex = currentIndex - 1;
		int comicPointsCount = m_ComicPoints.Count();

		while( currentIndex != startIndex )
		{
			currentIndex = (currentIndex < 0) ? comicPointsCount - 1 : currentIndex;
			returnPoint = m_ComicPoints[ currentIndex ];
			if( returnPoint->IsLineTo() || returnPoint->IsCurveTo() || returnPoint->IsMoveTo() )
			{
				break;	
			}
			currentIndex = currentIndex - 1;
		}
		returnPoint = ( currentIndex != startIndex ) ? returnPoint : NULL;
	}
	return returnPoint;
}

CDmeComicPoint *CDmeComicPath::GetPointAfterPoint( CDmeComicPoint *aPoint )
{
	CDmeComicPoint *returnPoint = NULL;
	int currentIndex = m_ComicPoints.Find( aPoint );
	if( currentIndex >= 0 )
	{
		int startIndex = currentIndex;
		currentIndex = currentIndex + 1;
		int comicPointsCount = m_ComicPoints.Count();

		while( currentIndex != startIndex )
		{
			currentIndex = (currentIndex >= comicPointsCount) ? 0 :  currentIndex;
			returnPoint = m_ComicPoints[ currentIndex ];
			if( returnPoint->IsLineTo() || returnPoint->IsCurveTo() || returnPoint->IsMoveTo() )
			{
				break;	
			}
			currentIndex = currentIndex + 1;
		}
		returnPoint = ( currentIndex != startIndex ) ? returnPoint : NULL;
	}
	return returnPoint;
}

void CDmeComicPath::InsertPointAt( CDmeComicPoint *newPoint, float x, float y, CDmeComicPoint *selectedPoint, bool shouldInsertBetweenNearest )
{
	CDmeComicPoint *startPoint = (selectedPoint == NULL) ? FindNearestPoint(newPoint) : selectedPoint;

	if( startPoint && !m_bIsRectangle )
	{
		CDmeComicPoint *beforePoint = GetPointBeforePoint( startPoint );
		CDmeComicPoint *afterPoint = GetPointAfterPoint( startPoint );
		if( afterPoint && beforePoint )
		{
			CDmeComicPoint *insertPoint = NULL;

			float squareDistanceBeforePoint = newPoint->GetSquareDistanceTo( beforePoint );
			float squareDistanceAfterPoint = newPoint->GetSquareDistanceTo( afterPoint );
			bool beforePointIsNearer = ( squareDistanceBeforePoint < squareDistanceAfterPoint );

			if( shouldInsertBetweenNearest )
			{
				insertPoint = beforePointIsNearer ? startPoint : afterPoint;
			}
			else 
			{
				insertPoint = beforePointIsNearer ? afterPoint : startPoint;
			}
			

			if( insertPoint->IsMoveTo() ) 
			{
				DebugLog( " InsertPoint is moveto !!! ");
				// newPoint should be inserted at the end
				m_ComicPoints.AddToTail( newPoint );
			} 
			else
			{
				int insertPointIndex = m_ComicPoints.Find( insertPoint ); 
				m_ComicPoints.InsertBefore( insertPointIndex, newPoint );
			}
		}
	}
}

void CDmeComicPath::InsertLineToAt( float x, float y, CDmeComicPoint *selectedPoint, bool shouldInsertBetweenNearest )
{
	if( !m_bIsRectangle )
	{
		CDmeComicPoint *newPoint = CComicModelFactory::CreateLineTo(this->GetFileId(), x, y);
		InsertPointAt( newPoint, x, y, selectedPoint, shouldInsertBetweenNearest );
	}
}

void CDmeComicPath::InsertCurveToAt( float x, float y , CDmeComicPoint *selectedPoint, bool shouldInsertBetweenNearest )
{
	if( !m_bIsRectangle )
	{
		CDmeComicPoint *newPoint = CComicModelFactory::CreateCurveTo(this->GetFileId(), x, y, x, y, x, y);
		InsertPointAt( newPoint, x, y, selectedPoint, shouldInsertBetweenNearest );
		// SLA: refine curve !!!
		CDmeComicPoint *previousPoint = GetPointBeforePoint( newPoint );
		if( previousPoint ) 
		{
			newPoint->SetX1Y1( previousPoint->GetX() , newPoint->GetY3() );
		}
	}
}

void CDmeComicPath::ChangePointToType( CDmeComicPoint *aPoint, ComicPointType_t newPointType )
{
	if( !m_bIsRectangle )
	{
		if( newPointType == LINE_TO )
		{
			aPoint->SetType( newPointType );
		}
		else if ( newPointType == CURVE_TO ) 
		{
			float x = aPoint->GetX();
			float y = aPoint->GetY();
			aPoint->SetType( newPointType );

			aPoint->SetX2Y2( x, y );
			aPoint->SetX3Y3( x, y );

			CDmeComicPoint *previousPoint = GetPointBeforePoint( aPoint );
			aPoint->SetX1Y1( previousPoint ? previousPoint->GetX() : x, y );
		}
	}
}

void CDmeComicPath::ChangePointToTailPoint( CDmeComicPoint *aPoint, bool isTailPoint )
{
	if( !m_bIsRectangle )
	{
		aPoint->SetIsTailPoint( isTailPoint );
	}
}

//-----------------------------------------------------------------------------

void CDmeComicPath::MovePathBy( float moveX, float moveY, bool isTailFixed, bool forceUpdate )
{
	// DebugLog("%f %f", moveX, moveY);
	m_BoundingBox->SetShouldUpdate( false );

	int pointsCount = m_ComicPoints.Count();
	for ( int i=0; i < pointsCount; ++i ) 
	{
		if( isTailFixed == true && m_ComicPoints[i]->GetIsTailPoint() )
		{
			continue;
		}
		m_ComicPoints[i]->MoveBy( moveX, moveY );
	}
	
	m_BoundingBox->SetShouldUpdate( true, forceUpdate );
}

void CDmeComicPath::ResizePathByDeltaPercentageXYOnOrigin( float deltaX, float deltaY, float originX, float originY, bool forceUpdate  )
{
	m_BoundingBox->SetShouldUpdate( false );

	int pointsCount = m_ComicPoints.Count();
	for ( int i=0; i < pointsCount; ++i ) 
	{
		m_ComicPoints[i]->ResizeBy( deltaX, deltaY, originX, originY );
	}

	m_BoundingBox->SetShouldUpdate( true, forceUpdate );
}

//-----------------------------------------------------------------------------

CDmeComicPoint *CDmeComicPath::GetUpperLeftPoint()
{
	CDmeComicPoint *returnPoint = NULL;
	if( m_bIsRectangle )
	{
		return m_ComicPoints[ 0 ];
	} 
	else
	{
		int pointsCount = m_ComicPoints.Count();
		if( pointsCount >= 1)
		{
			returnPoint = m_ComicPoints[0];	
			for ( int i=1; i < pointsCount; i++ )
			{
				if( m_ComicPoints[i]->GetX() < returnPoint->GetX() 
					&& m_ComicPoints[i]->GetY() < returnPoint->GetY() )
				{
					returnPoint = m_ComicPoints[i];
				}
			}
		}
	}
	return returnPoint;
}

CDmeComicPoint *CDmeComicPath::GetLowerRightPoint()
{
	CDmeComicPoint *returnPoint = NULL;
	if( m_bIsRectangle )
	{
		return m_ComicPoints[ 2 ];
	} 
	else
	{
		int pointsCount = m_ComicPoints.Count();

		if( pointsCount >= 1)
		{
			returnPoint = m_ComicPoints[0];	
			for ( int i=1; i < pointsCount; i++ )
			{
				if( m_ComicPoints[i]->GetX() > returnPoint->GetX() 
					&& m_ComicPoints[i]->GetY() > returnPoint->GetY() )
				{
					returnPoint = m_ComicPoints[i];
				}
			}
		}
	}
	return returnPoint;
}

CDmeComicPoint *CDmeComicPath::GetOriginPoint()
{
	if( m_bIsRectangle )
	{
		return m_ComicPoints[0];
	}
	else
	{
		return GetUpperLeftPoint();
	}
}

//-----------------------------------------------------------------------------

void CDmeComicPath::MovePointBy( CDmeComicPoint *aPoint, ComicCurvePointType_t aPointType, float deltaX, float deltaY, bool controlIsDown )
{
	int currentType = aPoint->GetType();

	if( currentType == MOVE_TO || currentType == LINE_TO )
	{
		if( IsRectangle() ) // must move constrained ...
		{
			CDmeComicPoint *moveXPoint = NULL;
			CDmeComicPoint *moveYPoint = NULL;

			if( aPoint == GetUpperLeftPoint() || aPoint == GetLowerRightPoint() )
			{
				moveXPoint = GetPointBeforePoint( aPoint );
				moveYPoint = GetPointAfterPoint( aPoint );
			}
			else 
			{
				moveXPoint = GetPointAfterPoint( aPoint );
				moveYPoint = GetPointBeforePoint( aPoint );
			}
			
			aPoint->SetXY( aPoint->GetX() + deltaX, aPoint->GetY() + deltaY );
			
			if( moveXPoint && moveYPoint )
			{
				moveXPoint->SetXY( moveXPoint->GetX() + deltaX, moveXPoint->GetY() );
				moveYPoint->SetXY( moveYPoint->GetX(), moveYPoint->GetY() + deltaY);
			}
		}
		else
		{
			aPoint->SetXY( aPoint->GetX() + deltaX, aPoint->GetY() + deltaY );
		}
	} 
	else if( currentType == CURVE_TO )
	{
		if( controlIsDown ) 
		{
			aPoint->SetX3Y3( aPoint->GetX3() + deltaX, aPoint->GetY3() + deltaY );
		}
		else if( aPointType == CurvePoint_3  || 
			aPointType == CurvePoint_Normal )
		{
			aPoint->SetX3Y3( aPoint->GetX3() + deltaX, aPoint->GetY3() + deltaY );
			aPoint->SetX2Y2( aPoint->GetX2() + deltaX, aPoint->GetY2() + deltaY );
			aPoint->SetX1Y1( aPoint->GetX1() + deltaX, aPoint->GetY1() + deltaY );
		}
		else if( aPointType == CurvePoint_2 )
		{
			aPoint->SetX2Y2( aPoint->GetX2() + deltaX, aPoint->GetY2() + deltaY );
		}
		else if( aPointType == CurvePoint_1 )
		{
			aPoint->SetX1Y1( aPoint->GetX1() + deltaX, aPoint->GetY1() + deltaY );
		}
	}
}

//-----------------------------------------------------------------------------

void CDmeComicPath::StoreUndoValues()
{
	CopyPointsIntoVector( m_UndoComicPoints ); 
}

void CDmeComicPath::CopyPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector )
{
	vector.RemoveAll();
	for( int i=0; i < m_ComicPoints.Count(); i++ )
	{
		CDmeComicPoint *currentPoint = m_ComicPoints[i];
		vector.AddToTail( currentPoint->Copy( TD_DEEP ) );
	}
}

void CDmeComicPath::CopyUndoPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector )
{
	vector.RemoveAll();
	for( int i=0; i < m_UndoComicPoints.Count(); i++ )
	{
		vector.AddToTail( m_UndoComicPoints[ i ] ); // XXX should that be a deep copy?
	}
}

void CDmeComicPath::ReplacePathWithPointsFromVector( CUtlVector< CDmeComicPoint *> &vector )
{
	m_ComicPoints.RemoveAll();
	for( int i=0; i<vector.Count(); i++ )
	{
		m_ComicPoints.AddToTail( vector[i] ); // XXX or must I copy a deep copy?
	}
	m_BoundingBox->Update( );
}

void CDmeComicPath::CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints )
{
	int count = m_ComicPoints.Count();
	if( onlyTailPoints )
	{
		for( int i=0; i<count; i++ )
		{
			if( m_ComicPoints[i]->GetIsTailPoint() )
			{
				vector.AddToTail( m_ComicPoints[i] );
			}
		}
	}
	else
	{
		for( int i=0; i<count; i++ )
		{
			vector.AddToTail( m_ComicPoints[i] );
		}
	}
}

//-----------------------------------------------------------------------------

CDmeComicPoint *CDmeComicPath::GetCenterPoint()
{
	int count = m_ComicPoints.Count();
	for( int i=0; i<count; i++ )
	{
		if( m_ComicPoints[i]->GetIsCenterPoint() )
		{
			return m_ComicPoints[i];
		}
	}
	return NULL;
}

CDmeComicPoint *CDmeComicPath::GetTailPoint()
{
	int count = m_ComicPoints.Count();
	for( int i=0; i<count; i++ )
	{
		if( m_ComicPoints[i]->GetIsTailPoint() )
		{
			return m_ComicPoints[i];
		}
	}
	return NULL;
}

