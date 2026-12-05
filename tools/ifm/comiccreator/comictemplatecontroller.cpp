//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comictemplatecontroller.h"
#include "comicbookdefines.h"
#include "dmecomicballoon.h"
#include "dmecomictail.h"
#include "dmecomicsettings.h"
#include "comicmodelfactory.h"
#include "comicbookcontroller.h"
#include "dmecomicpath.h"
#include "dmecomicboundingbox.h"
#include "comicbooklogging.h"
#include "comicsfmhelper.h"
#include "datamodel/dmelement.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "dme_controls/dmecontrols_utils.h"
#include "vgui/ISystem.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

CComicTemplateController *CComicTemplateController::SharedTemplates()
{
	static CComicTemplateController *s_SharedTemplateController;
	if( !s_SharedTemplateController )
	{
		s_SharedTemplateController = new CComicTemplateController();
	}
	return s_SharedTemplateController;
}


CComicTemplateController::CComicTemplateController( )
{
	PrepareBalloonTemplates();
}

CComicTemplateController::~CComicTemplateController()
{
	DebugLog(" Destructor ");
}

//-----------------------------------------------------------------------------


void CComicTemplateController::PrepareBalloonTemplates()
{
	// can be loaded/saved to file later, but these could be the build in ones...
	
	// this is all temporary
	CDmeComicBalloon *newBalloon = CreateElement< CDmeComicBalloon >( "Round",  DMFILEID_INVALID );
	SetValuesFromDefaultsInBalloon( newBalloon );
	SetStandardRoundPathInBalloon( newBalloon ); 
	m_BalloonTemplates.AddToTail( newBalloon );

	newBalloon = CreateElement< CDmeComicBalloon >( "Edgie",  DMFILEID_INVALID );
	SetValuesFromDefaultsInBalloon( newBalloon );
	SetStandardEdgiePathInBalloon( newBalloon ); 
	m_BalloonTemplates.AddToTail( newBalloon );

	newBalloon = CreateElement< CDmeComicBalloon >( "Caption",  DMFILEID_INVALID );
	SetValuesFromDefaultsInBalloon( newBalloon );
	SetStandardCaptionPathInBalloon( newBalloon ); 
	m_BalloonTemplates.AddToTail( newBalloon );

	newBalloon = CreateElement< CDmeComicBalloon >( "Rounded",  DMFILEID_INVALID );
	SetValuesFromDefaultsInBalloon( newBalloon );
	SetStandardRoundedPathInBalloon( newBalloon ); 
	m_BalloonTemplates.AddToTail( newBalloon );

	SetCurrentBalloonTemplateID( "Round" );
}

void CComicTemplateController::SetValuesFromDefaultsInBalloon(CDmeComicBalloon *pBalloon )
{
	CDmeComicSettings *pSettings = CComicBookController::SharedController()->GetComicSettings();

	pBalloon->SetBackgroundColor( pSettings->GetDefaultBalloonBackgroundColor() );
	pBalloon->SetUseBackground( pSettings->GetDefaultBalloonUseBackground() );
	pBalloon->SetFrameColor( pSettings->GetDefaultBalloonFrameColor() );
	pBalloon->SetFrameWidth( pSettings->GetDefaultBalloonFrameWidth() );
	pBalloon->SetUseFrame( pSettings->GetDefaultBalloonUseFrame() );
	pBalloon->SetForegroundColor( pSettings->GetDefaultBalloonForegroundColor() );
}

//-----------------------------------------------------------------------------

void CComicTemplateController::SetStandardRoundPathInBalloon( CDmeComicBalloon *pBalloon )
{
	float x0 = 0.0;
	float x1 = 160.0;
	float y0 = 0.0;
	float y1 = 90.0;
	float tipDistance = 20.0;
	// float tipOpeningWidth = 14.0;
	// float tipDelta = -25.0;
	float textBoxBorder = 5.0;

	float roundCenterX = x0 + ((x1 - x0) * 0.5);
	float roundCenterY = y0 + ((y1 - y0 - tipDistance) * 0.5) ;

	CDmeComicPath *balloonPath = pBalloon->GetPath();
	CDmeComicPath *textboxPath = pBalloon->GetTextBox()->GetPath();

	pBalloon->SetShouldUpdateForBoundingBox( false );

	balloonPath->ResetPath( );

	balloonPath->CurveTo( x0, y1 - tipDistance, x0, roundCenterY, x0, roundCenterY );
	balloonPath->CurveTo( x0, y0, roundCenterX, y0, roundCenterX, y0 );
	balloonPath->CurveTo( x1, y0, x1, roundCenterY, x1, roundCenterY );
	balloonPath->CurveTo( x1, y1 - tipDistance, roundCenterX, y1 - tipDistance, roundCenterX , y1 - tipDistance );
	balloonPath->SetClosePath( true );
	
	// Maximum textbox is equivalent to biggest rectangle in ellipse
	float a = ((x1 - x0) * 0.5) / SQRT2;
	float b = ((y1 - y0 - tipDistance) * 0.5) / SQRT2;
	textboxPath->SetRectangle( roundCenterX - a + textBoxBorder, roundCenterY - b + textBoxBorder, roundCenterX + a - textBoxBorder, roundCenterY + b - textBoxBorder, NoUpdate );
	
	CDmeComicTail *tail = CComicModelFactory::CreateNewTail( pBalloon->GetFileId() );
	tail->ConstructPath( roundCenterX, roundCenterY, roundCenterX, y1 );
	pBalloon->AddComicTail( tail );

	pBalloon->SetShouldUpdateForBoundingBox( true, ForceUpdate );
}



void CComicTemplateController::SetStandardEdgiePathInBalloon( CDmeComicBalloon *pBalloon )
{
	float x0 = 0.0;
	float x1 = 160.0;
	float y0 = 0.0;
	float y1 = 90.0;
	float tipDistance = 20.0;
	// float tipOpeningWidth = 14.0;
	// float tipDelta = -25.0;
	float textBoxBorder = 5.0;

	float centerX = x0 + ((x1 - x0) * 0.5);
	float centerY = y0 + ((y1 - y0 - tipDistance) * 0.5) ;

	CDmeComicPath *balloonPath = pBalloon->GetPath();	
	CDmeComicPath *textboxPath = pBalloon->GetTextBox()->GetPath();

	pBalloon->SetShouldUpdateForBoundingBox( false );

	balloonPath->ResetPath( );
	balloonPath->LineTo( x0, y0 );
	balloonPath->LineTo( x1, y0 );
	balloonPath->LineTo( x1, y1 - tipDistance );
	balloonPath->LineTo( x0, y1 - tipDistance );
	balloonPath->SetClosePath( true );

	textboxPath->SetRectangle( x0 + textBoxBorder, y0 + textBoxBorder, x1 - textBoxBorder, y1 - textBoxBorder - tipDistance, NoUpdate );

	CDmeComicTail *tail = CComicModelFactory::CreateNewTail( pBalloon->GetFileId() );
	tail->ConstructPath( centerX, centerY, centerX, y1 );
	pBalloon->AddComicTail( tail );

	pBalloon->SetShouldUpdateForBoundingBox( true, ForceUpdate );
}

void CComicTemplateController::SetStandardCaptionPathInBalloon( CDmeComicBalloon *pBalloon )
{
	float x0 = 0.0;
	float x1 = 160.0;
	float y0 = 0.0;
	float y1 = 30.0;
	float textBoxBorder = 5.0;

	pBalloon->SetBackgroundColor( Color( 229, 150, 75, 255) );

	CDmeComicPath *balloonPath = pBalloon->GetPath();
	CDmeComicPath *textboxPath = pBalloon->GetTextBox()->GetPath();

	pBalloon->SetShouldUpdateForBoundingBox( false );

	balloonPath->ResetPath( );
	balloonPath->LineTo( x0, y0);
	balloonPath->LineTo( x1, y0);
	balloonPath->LineTo( x1, y1);
	balloonPath->LineTo( x0, y1);
	balloonPath->SetClosePath( true );

	textboxPath->SetRectangle( x0 + textBoxBorder, y0 + textBoxBorder, x1 - textBoxBorder, y1 - textBoxBorder, NoUpdate );

	pBalloon->SetShouldUpdateForBoundingBox( true, ForceUpdate );
}

void CComicTemplateController::SetStandardRoundedPathInBalloon( CDmeComicBalloon *pBalloon )
{
	float x0 = 0.0;
	float x1 = 160.0;
	float y0 = 0.0;
	float y1 = 90.0;
	float tipDistance = 20.0;
	// float tipOpeningWidth = 14.0;
	// float tipDelta = -25.0;
	float textBoxBorder = 5.0;
	float radius = 25.0;

	float centerX = x0 + ((x1 - x0) * 0.5);
	float centerY = y0 + ((y1 - y0 - tipDistance) * 0.5) ;

	CDmeComicPath *balloonPath = pBalloon->GetPath();
	CDmeComicPath *textboxPath = pBalloon->GetTextBox()->GetPath();

	pBalloon->SetShouldUpdateForBoundingBox( false );

	balloonPath->ResetPath( );
	balloonPath->LineTo( x0, y0 + radius );
	balloonPath->CurveTo( x0 , y0, x0 + radius , y0, x0 + radius, y0 );
	balloonPath->LineTo( x1 - radius, y0 );
	balloonPath->CurveTo( x1, y0, x1, y0 + radius, x1, y0 + radius );
	balloonPath->LineTo( x1, y1 - tipDistance - radius );
	balloonPath->CurveTo( x1, y1 - tipDistance, x1 - radius, y1 - tipDistance, x1 - radius, y1 - tipDistance );
	balloonPath->LineTo( x0 + radius, y1 - tipDistance );
	balloonPath->CurveTo( x0, y1 - tipDistance, x0, y1 - tipDistance - radius, x0, y1 - tipDistance - radius );
	balloonPath->SetClosePath( true );

	float textBorder = radius - (radius * COS45 ) + textBoxBorder;
	textboxPath->SetRectangle( x0 + textBorder, y0 + textBorder, x1 - textBorder, y1 - textBorder - tipDistance, NoUpdate );
	
	CDmeComicTail *tail = CComicModelFactory::CreateNewTail( pBalloon->GetFileId() );
	tail->ConstructPath( centerX, centerY, centerX, y1 );
	pBalloon->AddComicTail( tail );

	pBalloon->SetShouldUpdateForBoundingBox( true, ForceUpdate );
}

//-----------------------------------------------------------------------------

CUtlVector< CDmeComicBalloon *> &CComicTemplateController::GetBalloonTemplates()
{
	return m_BalloonTemplates;
}

CDmeComicBalloon *CComicTemplateController::FindBalloonWithTemplateID( const char *pTemplateID )
{
	const char *pTemplateIDToUse = pTemplateID != NULL ? pTemplateID : GetCurrentBalloonTemplateID();
	CDmeComicBalloon *returnValue = NULL;
	for( int i=0; i < m_BalloonTemplates.Count(); i++ )
	{
		if( V_strcmp( pTemplateIDToUse, m_BalloonTemplates[i]->GetName() ) == 0 )
		{
			returnValue = m_BalloonTemplates[i];
			break;
		}
	}

	return returnValue;
}

const char *CComicTemplateController::GetCurrentBalloonTemplateID()
{
	return m_CurrentTemplateID.Get();
}

void CComicTemplateController::SetCurrentBalloonTemplateID( const char *pNewTemplateID )
{
	m_CurrentTemplateID.Set( pNewTemplateID );
}


const char *CComicTemplateController::GetNextBalloonTemplateID ( const char *currentTemplateID )
{
	const char *returnValue = m_BalloonTemplates.Count() > 0 ? m_BalloonTemplates[0]->GetName() : NULL;

	int balloonTemplatesCount = m_BalloonTemplates.Count();

	for( int i=0; i < balloonTemplatesCount; i++ )
	{
		if( V_strcmp( currentTemplateID, m_BalloonTemplates[i]->GetName() ) == 0 )
		{
			if( i < balloonTemplatesCount - 1 )
			{
				returnValue = m_BalloonTemplates[ i+1 ]->GetName(); 
				break;
			}
		}
	}
	return returnValue;
}


void CComicTemplateController::ReshapeBalloonAccordingToTemplateID( CDmeComicBalloon *pBalloon, const char *templateID )
{
	CDmeComicBalloon *templateBalloon = FindBalloonWithTemplateID( templateID );
	if( templateBalloon )
	{
		pBalloon->SetTemplateBaseID( templateBalloon->GetName() );
		pBalloon->SetBackgroundColor( templateBalloon->GetBackgroundColor() );
		pBalloon->SetUseBackground( templateBalloon->GetUseBackground() );
		pBalloon->SetFrameColor( templateBalloon->GetFrameColor() );
		pBalloon->SetFrameWidth( templateBalloon->GetFrameWidth() );
		pBalloon->SetUseFrame( templateBalloon->GetUseFrame() );
		pBalloon->SetForegroundColor( templateBalloon->GetForegroundColor() );

		CDmeComicPath *balloonPath = pBalloon->GetPath();
		CDmeComicPath *textboxPath = pBalloon->GetTextBox()->GetPath();

		pBalloon->SetShouldUpdateForBoundingBox( false );

		float balloonX, balloonY, balloonW, balloonH;
		balloonPath->GetBoundingBox()->GetXYWH( &balloonX, &balloonY, &balloonW, &balloonH );
		float templateBalloonW = templateBalloon->GetPath()->GetBoundingBox()->GetW();
		float templateBalloonH = templateBalloon->GetPath()->GetBoundingBox()->GetH();
		
		float templateBalloonRatio = templateBalloonW / templateBalloonH;
		float newBalloonH = balloonW / templateBalloonRatio;
		
		CDmeComicPath *copiedBalloonPath = templateBalloon->GetPath()->Copy( TD_DEEP );
		copiedBalloonPath->SetFileId( pBalloon->GetFileId(), TD_ALL );
		pBalloon->ReplacePointsOfBodyPathWithPath( copiedBalloonPath );

		textboxPath->SetRectangle(
			templateBalloon->GetTextBox()->GetPath()->GetUpperLeftPoint()->GetX(),
			templateBalloon->GetTextBox()->GetPath()->GetUpperLeftPoint()->GetY(),
			templateBalloon->GetTextBox()->GetPath()->GetLowerRightPoint()->GetX(),
			templateBalloon->GetTextBox()->GetPath()->GetLowerRightPoint()->GetY(), NoUpdate );

		// XXX have to respect existing tails later on, or there characterisika
		pBalloon->RemoveAllComicTails();

		CDmaElementArray< CDmeComicTail > *tailArray = templateBalloon->GetTailArray();
		int tailArrayCount = tailArray ? tailArray->Count() : 0; 
		if( tailArrayCount > 0 )
		{
			for( int i=0; i<tailArrayCount; i++ )
			{
				CDmeComicTail *currentTail = templateBalloon->GetTailArray()->Element(i);
				CDmeComicTail *newTail = currentTail->Copy( TD_DEEP );
				newTail->SetFileId( pBalloon->GetFileId(), TD_ALL );
				pBalloon->AddComicTail( newTail );
			}
		}

		
		pBalloon->MoveBoundingBoxBy( balloonX, balloonY, false, NoUpdate );
		pBalloon->ResizeBoundingBoxByDeltaPercentageXYOnOrigin(
			balloonW / templateBalloonW,
			newBalloonH / templateBalloonH,
			balloonX, balloonY,
			false, false, false, NoUpdate );
		
		pBalloon->SetShouldUpdateForBoundingBox( true, ForceUpdate );
	}
}

CDmeComicBalloon *CComicTemplateController::CreateNewBalloonWithTemplateID( const char *templateID, 
																		    DmFileId_t fileId, 
																			float x,
																			float y,
																			float width, 
																			float height, 
																			bool respectRatio,
																			bool originIsCentered)
{
	CDmeComicBalloon *templateBalloon = FindBalloonWithTemplateID( templateID );
	CDmeComicBalloon *returnValue = NULL;
	if( templateBalloon )
	{
		templateBalloon->SetShouldUpdateForBoundingBox( false );
		returnValue = templateBalloon->Copy( TD_DEEP ); 
		templateBalloon->SetShouldUpdateForBoundingBox( true );

		returnValue->SetFileId( fileId, TD_ALL );
		returnValue->SetTemplateBaseID( templateBalloon->GetName() );
		// must fix style ?
		// move and resize
		float templateW = templateBalloon->GetBoundingBox()->GetW();
		float templateH = templateBalloon->GetBoundingBox()->GetH();

		float templateBalloonRatio = templateW / templateH;
		float newBalloonH = respectRatio ? width / templateBalloonRatio : height;
		float newBalloonY = y; 
		if( originIsCentered && respectRatio ) // could also always do it, because deltaH is 0
		{
			float deltaH = newBalloonH - height;
			newBalloonY = y - (deltaH * 0.5 );
		}
		// template balloon is at 0/0
		returnValue->MoveBoundingBoxBy( x, newBalloonY, TailNotFixed, NoUpdate);

		returnValue->ResizeBoundingBoxByDeltaPercentageXYOnOrigin(
			width / templateW,
			newBalloonH / templateH,
			x, newBalloonY,
			false, false, false, NoUpdate );
		returnValue->SetShouldUpdateForBoundingBox( true, ForceUpdate );
	}
	return returnValue;
}
