//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "comicbookdefines.h"
#include "dmecomictail.h"
#include "dmecomicboundingbox.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "dmecomicsettings.h"
#include "dmecomicpath.h"
#include "cairocontext.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicTail, CDmeComicTail);


//-----------------------------------------------------------------------------

void CDmeComicTail::OnConstruction()
{
	m_flCenterLeftDistance.Init( this, "centerLeftDistance" );
	m_flCenterLeftDistance.Set( -50.0 );

	m_flCenterRightDistance.Init( this, "centerRightDistance" );
	m_flCenterRightDistance.Set( 50.0 );

	m_flLastCenterX = 0.0;
	m_flLastCenterY = 0.0;
	m_flLastTailX = 0.0;
	m_flLastTailY = 0.0;
	m_bShouldConstructPath = false;
}


void CDmeComicTail::OnDestruction()
{
}

CDmeComicMetaObject *CDmeComicTail::GetParentObject()
{
	return FindReferringElement< CDmeComicMetaObject >( this, "tails" );
}

bool CDmeComicTail::HasParentObject()
{
	return true;
}


//------------------------------------------------------------------------------

void CDmeComicTail::AddDeltaToCenterLeftDistance( float delta )
{
	if( m_flCenterLeftDistance + delta > m_flCenterRightDistance )
	{
		m_flCenterLeftDistance = m_flCenterRightDistance;
	}
	else
	{
		m_flCenterLeftDistance = m_flCenterLeftDistance + delta;
	}
}

void CDmeComicTail::AddDeltaToCenterRightDistance( float delta )
{
	if( m_flCenterRightDistance + delta < m_flCenterLeftDistance )
	{
		m_flCenterRightDistance = m_flCenterLeftDistance;
	}
	else
	{
		m_flCenterRightDistance = m_flCenterRightDistance + delta;
	}
}

void CDmeComicTail::SetShouldConstructPath( bool newValue )
{
	m_bShouldConstructPath = newValue;
}

void CDmeComicTail::ConstructPath( float centerX, float centerY, float tailX, float tailY )
{
	float radAngle = atan2( (tailY - centerY), (tailX - centerX) );
	float leftControlX = centerX + (sin( radAngle ) * m_flCenterLeftDistance );
	float leftControlY = centerY - (cos( radAngle ) * m_flCenterLeftDistance );
	float rightControlX = centerX + (sin( radAngle ) * m_flCenterRightDistance );
	float rightControlY = centerY - (cos( radAngle ) * m_flCenterRightDistance );

	m_Path->GetBoundingBox()->SetShouldUpdate( false );

	CDmeComicPoint *currentPoint = NULL;
	if( m_Path->GetPointsCount() != 4 )
	{
		m_Path->ResetPath();
		currentPoint = m_Path->MoveTo( centerX, centerY );
		currentPoint->SetTag( CenterPoint );
		currentPoint = m_Path->LineTo( leftControlX, leftControlY );
		currentPoint->SetTag( TailCenterControlLeftPoint );
		currentPoint = m_Path->LineTo( tailX, tailY );
		currentPoint->SetTag( TailPoint );
		currentPoint = m_Path->LineTo( rightControlX, rightControlY );
		currentPoint->SetTag( TailCenterControlRightPoint );
		m_Path->SetClosePath( true );
	}
	else
	{

		GetCenterPoint()->SetXY( centerX, centerY );
		GetTailCenterControlLeftPoint()->SetXY( leftControlX, leftControlY );
		GetTailPoint()->SetXY( tailX, tailY );
		GetTailCenterControlRightPoint()->SetXY( rightControlX, rightControlY );
	}

	m_flLastCenterX = centerX;
	m_flLastCenterY = centerY;
	m_flLastTailX = tailX;
	m_flLastTailY = tailY;
	m_bShouldConstructPath = false;
}

CDmeComicPath *CDmeComicTail::GetPath()
{
	CDmeComicPoint *centerPoint = m_Path->GetCenterPoint();
	float currentCenterX = centerPoint->GetX();
	float currentCenterY = centerPoint->GetY();
	CDmeComicPoint *tailPoint = m_Path->GetTailPoint();
	float currentTailX = tailPoint->GetX();
	float currentTailY = tailPoint->GetY();

	if( m_bShouldConstructPath 
		|| m_flLastCenterX != currentCenterX || m_flLastCenterY != currentCenterY 
		|| m_flLastTailX != currentTailX || m_flLastTailY != currentTailY )
	{
		ConstructPath(currentCenterX, currentCenterY, currentTailX, currentTailY );
	}
	return m_Path;
}

void CDmeComicTail::PaintFrameToCairoContext( CCairoContext *context , 
												float frameWidth,
												Color frameColor,
												bool drawToScreen, 
												bool isDragging )
{
	CDisableUndoScopeGuard disabledGuard;

	CDmeComicPath *path = GetPath();
	context->SetColor( frameColor );
	context->SetLineWidth( frameWidth );
	context->Path( path );
	context->Stroke();
}

void CDmeComicTail::PaintBackgroundToCairoContext( CCairoContext *context,
								   Color backgroundColor,
								   bool drawToScreen, 
								   bool isDragging )
{
	CDisableUndoScopeGuard disabledGuard;

	CDmeComicPath *path = GetPath();
	context->Path( path );
	context->SetColor( 255, 255, 255, 255 );
	context->FillPreserve();
	context->SetColor( backgroundColor );
	context->Fill();
}


void CDmeComicTail::PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	CDisableUndoScopeGuard disabledGuard;
	if( !isDragging )
	{
		CDmeComicPath *path = GetPath();

		Color selectionColor = CDmeComicSettings::SelectionColor( COMIC_LAYOUT_MODE );
		float knobWidth = SELECTION_KNOB_WIDTH / scaleFactor;

		if( false )
		{
			context->SetColor( 200, 200, 200 );
			context->SetLineWidth( 1.0 );
			context->Path( path );
			context->Stroke();
		}

		for( int i = 0; i < path->GetPointsCount() ; i++ )
		{
			CDmeComicPoint *currentPoint = path->GetNthPoint( i );
			if( currentPoint && currentPoint->GetIsTailPoint() )
			{
				context->SetColor( selectionColor );
				context->SetLineWidth( 1.0 );
				context->SquareAroundXY( currentPoint->GetX(), currentPoint->GetY(), knobWidth );
				context->Fill();
			}
			else if( currentPoint && currentPoint->GetIsCenterPoint() )
			{
				context->SetColor( selectionColor );
				context->SetLineWidth( 2.0 );
				context->CenterMarkerAtXY( currentPoint->GetX(), currentPoint->GetY(), knobWidth );
				context->Stroke();
			}
			else if( currentPoint )
			{
				context->SetColor( selectionColor );
				context->SetLineWidth( 2.0 );
				context->CenterMarkerAtXY( currentPoint->GetX(), currentPoint->GetY(), knobWidth );
				context->Stroke();
			}
		}
	}
}

void CDmeComicTail::PaintSingleEditSelectionToCairoContext( CCairoContext *context, 
											float scaleFactor, 
											bool drawToScreen, 
											bool isDragging )
{
	CDisableUndoScopeGuard disabledGuard;

	float lineWidth = 2.0 / scaleFactor;
	// float radius = COMICPOINT_RADIUS / scaleFactor;

	Color selectedPointColor = CDmeComicSettings::SingleEditSelectedPointColor( ); 
	Color selectionColor = CDmeComicSettings::SingleEditSelectionColor( );
	Color tailColor = CDmeComicSettings::SingleEditTailColor( );

	context->DrawOutlineForPath( GetPath(), lineWidth, &selectionColor );

}

//-----------------------------------------------------------------------------

CDmeComicPoint *CDmeComicTail::GetCenterPoint()
{
	return m_Path->GetNthPoint( 0 );
}

CDmeComicPoint *CDmeComicTail::GetTailCenterControlLeftPoint()
{
	return m_Path->GetNthPoint( 1 );
}

CDmeComicPoint *CDmeComicTail::GetTailPoint()
{
	return m_Path->GetNthPoint( 2 );
}

CDmeComicPoint *CDmeComicTail::GetTailCenterControlRightPoint()
{
	return m_Path->GetNthPoint( 3 );
}


void CDmeComicTail::CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints )
{
	if( onlyTailPoints )
	{
		vector.AddToTail( GetTailPoint() );
	}
	else
	{
		vector.AddToTail( GetTailPoint() );
		vector.AddToTail( GetTailCenterControlLeftPoint() );
		vector.AddToTail( GetTailCenterControlRightPoint() );
		vector.AddToTail( GetCenterPoint() );
	}
}
