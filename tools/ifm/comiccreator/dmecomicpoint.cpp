//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicpoint.h"
#include "dmecomicpath.h"
#include "dmecomicmetaobject.h"
#include "comicbooklogging.h"
#include "datamodel/dmattributevar.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeComicPoint, CDmeComicPoint);


//-----------------------------------------------------------------------------

void CDmeComicPoint::OnConstruction( )
{
	m_x1.Init( this, "x1", FATTRIB_HAS_CALLBACK );
	m_y1.Init( this, "y1", FATTRIB_HAS_CALLBACK );
	m_x2.Init( this, "x2", FATTRIB_HAS_CALLBACK );
	m_y2.Init( this, "y2", FATTRIB_HAS_CALLBACK );
	m_x3.Init( this, "x3", FATTRIB_HAS_CALLBACK );
	m_y3.Init( this, "y3", FATTRIB_HAS_CALLBACK );
	m_PointType.Init( this, "type", FATTRIB_HAS_CALLBACK );
	m_nPointTag.Init( this, "tag" );
	
	m_bIsTailPoint.Init( this, "isTailPoint" );
	m_bIsCenterPoint.Init( this, "isCenterPoint" );

	m_x1.Set( 0.0 );
	m_y1.Set( 0.0 );
	m_x2.Set( 0.0 );
	m_y2.Set( 0.0 );
	m_x3.Set( 0.0 );
	m_y3.Set( 0.0 );
	m_PointType.Set( MOVE_TO );
	m_nPointTag.Set( NormalPoint );

	m_bIsTailPoint.Set( false );
	m_bIsCenterPoint.Set( false );

}


void CDmeComicPoint::OnDestruction( )
{

}

void CDmeComicPoint::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	InvokeOnAttributeChangedOnReferrers( GetHandle(), pAttribute );
}

//-----------------------------------------------------------------------------

CDmeComicPath *CDmeComicPoint::GetParentPath()
{
	return FindReferringElement< CDmeComicPath >( this, "comicPoints" );
}

//------------------------------------------------------------------------------

void CDmeComicPoint::SetType( int aType )
{
	m_PointType = aType;
}

int CDmeComicPoint::GetType()
{
	return m_PointType;
}

void CDmeComicPoint::SetTag( int newTag )
{
	m_nPointTag = newTag;
}

int CDmeComicPoint::GetTag()
{
	return m_nPointTag;
}

void CDmeComicPoint::SetIsTailPoint( bool newValue )
{
	m_bIsTailPoint = newValue;
	if( newValue )
	{
		SetTag( TailPoint );
	}
	else
	{
		SetTag( NormalPoint );
	}
}

bool CDmeComicPoint::GetIsTailPoint( )
{
	return m_bIsTailPoint || (m_nPointTag == TailPoint);
}

void CDmeComicPoint::SetIsCenterPoint( bool newValue )
{
	m_bIsCenterPoint = newValue;
	if( newValue )
	{
		SetTag( CenterPoint );
	}
	else
	{
		SetTag( NormalPoint );
	}
}

bool CDmeComicPoint::GetIsCenterPoint( )
{
	return m_bIsCenterPoint || (m_nPointTag == CenterPoint);
}

//-----------------------------------------------------------------------------

bool CDmeComicPoint::IsMoveTo()
{
	return m_PointType == MOVE_TO;
}

bool CDmeComicPoint::IsLineTo()
{
	return m_PointType == LINE_TO;
}

bool CDmeComicPoint::IsCurveTo()
{
	return m_PointType == CURVE_TO;
}

//-----------------------------------------------------------------------------

float CDmeComicPoint::GetX1()
{
	return m_x1;
}

float CDmeComicPoint::GetY1()
{
	return m_y1;
}

void CDmeComicPoint::SetX1Y1( float x, float y )
{
	m_x1 = x;
	m_y1 = y;
}

float CDmeComicPoint::GetX2()
{
	return m_x2;
}

float CDmeComicPoint::GetY2()
{
	return m_y2;
}

void CDmeComicPoint::SetX2Y2( float x, float y )
{
	m_x2 = x;
	m_y2 = y;
}

float CDmeComicPoint::GetX3( )
{
	return m_x3;
}

float CDmeComicPoint::GetY3( )
{
	return m_y3;
}

void CDmeComicPoint::SetX3Y3( float x, float y )
{
	m_x3 = x;
	m_y3 = y;
}

//------------------------------------------------------------------------------

void CDmeComicPoint::SetXYXYXY( float x1, float y1, float x2, float y2, float x3, float y3 )
{
	SetX1Y1( x1, y1 );
	SetX2Y2( x2, y2 );
	SetX3Y3( x3, y3 );
}

void CDmeComicPoint::SetXY( float x, float y )
{
	SetX3Y3( x, y );
}

float CDmeComicPoint::GetX( )
{
	return GetX3( );
}

float CDmeComicPoint::GetY( )
{
	return GetY3( );
}


//------------------------------------------------------------------------------

void CDmeComicPoint::MoveBy( float moveX, float moveY )
{
	switch ( m_PointType )
	{
		case MOVE_TO:
		case LINE_TO:
			SetXY( GetX() + moveX, GetY() + moveY);
			break;	
		case CURVE_TO:
			SetX1Y1( GetX1() + moveX, GetY1() + moveY);
			SetX2Y2( GetX2() + moveX, GetY2() + moveY);
			SetX3Y3( GetX3() + moveX, GetY3() + moveY);
			break;
		default:
			;
	}
}

void CDmeComicPoint::ResizeBy( float deltaX, float deltaY, float originX, float originY )
{
	switch ( m_PointType )
	{
	case MOVE_TO:
	case LINE_TO:
		SetXY( (GetX() - originX) * deltaX + originX, (GetY() - originY) * deltaY + originY);
		break;	
	case CURVE_TO:
		SetX1Y1( (GetX1() - originX) * deltaX + originX, (GetY1() - originY) * deltaY + originY);
		SetX2Y2( (GetX2() - originX) * deltaX + originX, (GetY2() - originY) * deltaY + originY);
		SetX3Y3( (GetX3() - originX) * deltaX + originX, (GetY3() - originY) * deltaY + originY);
		break;
	default:
		;	
	}
}

//-----------------------------------------------------------------------------

float CDmeComicPoint::GetSquareDistanceTo(float x, float y)
{
	return ( (GetX() - x) * (GetX() - x) ) + (GetY() - y) * (GetY() - y);
}

float CDmeComicPoint::GetSquareDistanceTo(CDmeComicPoint *otherPoint)
{
	return GetSquareDistanceTo( otherPoint->GetX(), otherPoint->GetY() );
}


int CDmeComicPoint::GetQuadrantForCenter( float x, float y )
{
	if( x - this->GetX() < 0 )
	{
		if( y - this->GetY() < 0 )
		{
			return 3;
		}
		else
		{
			return 2;
		}
	}
	else
	{
		if( y - this->GetY() < 0 )
		{
			return 4;
		}
		else
		{
			return 1;
		}
	}
}

//------------------------------------------------------------------------------

bool CDmeComicPoint::IsScaledXYNearXY( float scaledX, float scaledY, float knobWidth )
{
	return ((abs(GetX() - scaledX) < knobWidth * 0.5) && 
		(abs(GetY() - scaledY) < knobWidth * 0.5));	
}

//-----------------------------------------------------------------------------

CDmeComicMetaObject *CDmeComicPoint::GetParentObject()
{
	CDmeComicMetaObject *parentObject = NULL;
	CDmeComicPath *parentPath = GetParentPath();
	if( parentPath )
	{
		parentObject = parentPath->GetParentObject();
		if( parentObject && parentObject->HasParentObject() )
		{
			parentObject = parentObject->GetParentObject();
		}
	}
	return parentObject;
}

