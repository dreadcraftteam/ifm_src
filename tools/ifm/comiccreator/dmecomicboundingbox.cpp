//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "dmecomicboundingbox.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpath.h"
#include "datamodel/dmattributevar.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeComicBoundingBox, CDmeComicBoundingBox );

void CDmeComicBoundingBox::OnConstruction()
{
	m_bIsUpdating = false;

	m_flMinimumX.InitAndSet( this, "minimumX", 0.0 );
	m_flMinimumY.InitAndSet( this, "minimumY", 0.0 );
	m_flMaximumX.InitAndSet( this, "maximumX", 0.0 );
	m_flMaximumY.InitAndSet( this, "maximumY", 0.0 );
	
	m_bNeedsUpdateOfBoundingBoxByDrawing = true;
	m_bShouldUpdate = true;
}


void CDmeComicBoundingBox::OnDestruction()
{

}
//-----------------------------------------------------------------------------

CDmeComicMetaObject *CDmeComicBoundingBox::GetParentObject()
{
	return FindReferringElement< CDmeComicMetaObject >( this, "boundingBox" );
}

CDmeComicPath *CDmeComicBoundingBox::GetParentPath()
{
	return FindReferringElement< CDmeComicPath >( this, "boundingBox" );
}



//-----------------------------------------------------------------------------

void CDmeComicBoundingBox::SetXYXYFromBoundingBox( CDmeComicBoundingBox *otherBoundingBox )
{
	DebugLog("XXX %.3f (This: 0x%p Other: 0x%p)", otherBoundingBox->m_flMinimumX, this, otherBoundingBox );
	m_flMinimumX = otherBoundingBox->m_flMinimumX;
	m_flMinimumY = otherBoundingBox->m_flMinimumY;
	m_flMaximumX = otherBoundingBox->m_flMaximumX;
	m_flMaximumY = otherBoundingBox->m_flMaximumY;
}

void CDmeComicBoundingBox::SetXYXY( float minimumX, float minimumY, float maximumX, float maximumY )
{
	if( minimumX == maximumX && minimumX != 0.0)
	{
		DebugLog("minimumX and maximumX is equal %.3f", minimumX);
	}
	float oldMinimumX = m_flMinimumX;
	float oldMinimumY = m_flMinimumY;
	float oldMaximumX = m_flMaximumX;
	float oldMaximumY = m_flMaximumY;

	float realMinimumX = minimumX < maximumX ? minimumX : maximumX;
	float realMaximumX = maximumX >= minimumX ? maximumX : minimumX;
	float realMinimumY = minimumY < maximumY ? minimumY : maximumY;
	float realMaximumY = maximumY >= minimumY ? maximumY : minimumY;

	if( (oldMinimumX != realMinimumX) 
		|| (oldMinimumY != realMinimumY)
		|| (oldMaximumX != realMaximumX)
		|| (oldMaximumY != realMaximumY) )
	{
		m_flMinimumX.Set( realMinimumX ); 
		m_flMinimumY.Set( realMinimumY );
		m_flMaximumX.Set( realMaximumX );
		m_flMaximumY.Set( realMaximumY );

		CDmeComicPath *parentPath = GetParentPath();
		if( parentPath )
		{
			CDmeComicMetaObject *parentObject = parentPath->GetParentObject();
			if( parentObject )
			{
				if( parentObject->GetBoundingBox()->ShouldUpdate() )
				{
					parentObject->BoundingBoxHasChanged( this );
				}
			}
			else
			{
				DebugLog( "No parent for 0x%p. This should never happen", this );
			}
		}
	}
 
	m_bNeedsUpdateOfBoundingBoxByDrawing = false;
}

void CDmeComicBoundingBox::AddDelta( float deltaX, float deltaY )
{
	DebugLog( "%.3f %.3f", deltaX, deltaY );
	SetXYXY( m_flMinimumX + deltaX, m_flMinimumY + deltaY, m_flMaximumX + deltaX, m_flMaximumY + deltaY );
}

void CDmeComicBoundingBox::ResizeByDeltaPercentage( float deltaX, float deltaY, float originX, float originY )
{
	DebugLog( "%.3f %.3f %.3f %.3f", deltaX, deltaY, originX, originY );
	SetXYXY( (m_flMinimumX - originX) * deltaX + originX, 
		(m_flMinimumY - originY) * deltaY + originY, 
		(m_flMaximumX - originX) * deltaX + originX,
		(m_flMaximumY - originY) * deltaY + originY );
}

void CDmeComicBoundingBox::GetXYXY( float *minimumX, float *minimumY, float *maximumX, float *maximumY )
{
	*minimumX = m_flMinimumX;
	*minimumY = m_flMinimumY;
	*maximumX = m_flMaximumX;
	*maximumY = m_flMaximumY;
}

void CDmeComicBoundingBox::GetXYWH( float *x, float *y, float *w, float *h )
{
	*x = m_flMinimumX;
	*y = m_flMinimumY;
	*w = ( m_flMaximumX - m_flMinimumX );
	*h = ( m_flMaximumY - m_flMinimumY );
}


float CDmeComicBoundingBox::GetX()
{
	return m_flMinimumX;
}

float CDmeComicBoundingBox::GetY()
{
	return m_flMinimumY;
}

float CDmeComicBoundingBox::GetW()
{
	return m_flMaximumX - m_flMinimumX;
}

float CDmeComicBoundingBox::GetH()
{
	return m_flMaximumY - m_flMinimumY;
}

float CDmeComicBoundingBox::GetX2()
{
	return m_flMaximumX;
}

float CDmeComicBoundingBox::GetY2()
{
	return m_flMaximumY;
}

float CDmeComicBoundingBox::GetCenterX()
{
	return m_flMinimumX + ( m_flMaximumX - m_flMinimumX ) * 0.5;  
}

float CDmeComicBoundingBox::GetCenterY()
{
	return m_flMinimumY + ( m_flMaximumY - m_flMinimumY ) * 0.5;  
}

//-----------------------------------------------------------------------------

void CDmeComicBoundingBox::SetNeedsUpdateByDrawing( bool newValue )
{
	m_bNeedsUpdateOfBoundingBoxByDrawing = newValue;
}

bool CDmeComicBoundingBox::NeedsUpdateByDrawing()
{
	return m_bNeedsUpdateOfBoundingBoxByDrawing;
}

void CDmeComicBoundingBox::SetShouldUpdate( bool newValue, bool forceUpdate )
{
	m_bShouldUpdate = newValue;
	if( forceUpdate && m_bShouldUpdate )
	{
		Update();
	}
}

bool CDmeComicBoundingBox::ShouldUpdate()
{
	return m_bShouldUpdate;
}

//-----------------------------------------------------------------------------

void CDmeComicBoundingBox::Update()
{
	CDisableUndoScopeGuard disabledGuard;

	// DebugLog( "Update 0x%p", this );
	if( m_bIsUpdating && m_bShouldUpdate )
	{
		DebugLog( "update during update 0x%p", this );
	}
	else if( m_bShouldUpdate )
	{
		m_bIsUpdating = true;

		m_bNeedsUpdateOfBoundingBoxByDrawing = true;
		CDmeComicPath *parentPath = GetParentPath();
		int pointsCount = parentPath ? parentPath->GetPointsCount() : 0;

		if( parentPath )
		{
			if( pointsCount <= 0 )
			{
				SetXYXY( 0.0, 0.0, 0.0, 0.0 );
			}
			else 
			{
				CDmeComicPoint *currentPoint = parentPath->GetFirstPoint();

				float minimumX = currentPoint->GetX();
				float minimumY = currentPoint->GetY();
				float maximumX = currentPoint->GetX();
				float maximumY = currentPoint->GetY();

				for ( int i=1; i < pointsCount; ++i ) 
				{
					currentPoint = parentPath->GetNthPoint( i );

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
				SetXYXY( minimumX, minimumY, maximumX, maximumY );
			}	
		}
		else
		{
			CDmeComicMetaObject *parentObject = this->GetParentObject();
			if( parentObject )
			{
				parentObject->UpdateBoundingBoxFromChildren();
			}
			else
			{
				DebugLog( "BoundingBox 0x%p belongs to nobody", this );
			}
		}
		m_bIsUpdating = false;
	}
}

