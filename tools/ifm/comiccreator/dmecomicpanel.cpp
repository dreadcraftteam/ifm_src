//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicpanel.h"
#include "dmecomicpath.h"
#include "dmecomiclayer.h"
#include "dmecomicpage.h"
#include "comicbookcontroller.h"
#include "comiceditorpage.h" // SLA: breaking MVC 
#include "comicpageview.h"   // SLA: breaking MVC
#include "dmecomicboundingbox.h"
#include "dmecomicsettings.h"
#include "comicbooklogging.h"
#include "cairocontext.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "comicrendertask.h"
#include "cairorendercontext.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "datamodel/dmehandle.h"
#include "tier2/fileutils.h"

#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeComicPanel, CDmeComicPanel );

//-----------------------------------------------------------------------------

void CDmeComicPanel::OnConstruction()
{
	m_Shot.Init( this, "shot", FATTRIB_HAS_CALLBACK );
	m_LocalShotTime.Init( this, "shotTime" );

	m_flFieldOfView.Init( this, "fieldOfView" );
	m_flZoomFactor.Init( this, "zoomFactor" );
	m_flCenterX.Init( this, "centerX" );
	m_flCenterY.Init( this, "centerY" );
	
	m_flFieldOfView.Set( 90.0f );
	m_flZoomFactor.Set( 1.0f );
	m_flCenterX.Set( 0.0f );
	m_flCenterY.Set( 0.0f );

	m_bShotHasChanged = true;
	m_bPathHasChanged = true;

}


void CDmeComicPanel::OnDestruction()
{
}

void CDmeComicPanel::OnElementUnserialized()
{
	BaseClass::OnElementUnserialized();
	DebugLog( "" );
}

void CDmeComicPanel::Resolve()
{
	BaseClass::Resolve();
	if( m_bShotHasChanged )
	{
		ShotHasChanged();
	}
	if( m_bPathHasChanged )
	{
		PathHasChanged();
	}	
}

void CDmeComicPanel::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	if( pAttribute == m_Shot.GetAttribute() )
	{
		m_bShotHasChanged = true;
	}
	if ( pAttribute == m_Path.GetAttribute() )
	{
		m_bPathHasChanged = true;
	}
}

//-----------------------------------------------------------------------------

void CDmeComicPanel::PathHasChanged()
{
	GetPath()->GetBoundingBox()->Update( );
	m_bPathHasChanged = false;
}

void CDmeComicPanel::ShotHasChanged()
{
	DebugLog( "" );
	// Maybe MUST request rendering of panel
	m_bShotHasChanged = false;
}

void CDmeComicPanel::RenderingHasChanged()
{
	DebugLog( "" );
	CDmeComicLayer *panelLayer = this->GetLayer();
	if( panelLayer )
	{
		CDmeComicPage *panelPage = panelLayer->GetPage();
		if( panelPage )
		{
			panelPage->SetDirty( true );
		}
	}
}

//-----------------------------------------------------------------------------

// CDmeComicLayer *CDmeComicPanel::GetLayer()
// {
//	return FindReferringElement< CDmeComicLayer >( this, "objects" );
// }

CDmeComicPage *CDmeComicPanel::GetPage()
{
	CDmeComicLayer *layer = GetLayer();
	if( layer )
	{
		return layer->GetPage();
	}
	else
	{
		return NULL;
	}
}


//-----------------------------------------------------------------------------

CDmeFilmClip *CDmeComicPanel::GetShot()
{
	return m_Shot;
}

void CDmeComicPanel::SetShot( CDmeFilmClip *pNewValue )
{
	m_Shot = pNewValue;
}

DmeTime_t CDmeComicPanel::GetLocalShotTime()
{
	return m_LocalShotTime;
}

void CDmeComicPanel::SetLocalShotTime( DmeTime_t newValue )
{
	m_LocalShotTime = newValue;
}

bool CDmeComicPanel::IsPanelAtGlobalShotTime( DmeTime_t aGlobalTime )
{
	return aGlobalTime == GetGlobalShotTime();
}

DmeTime_t CDmeComicPanel::GetGlobalShotTime()
{
	return CComicSFMHelper::GetGlobalTimeForShotTime( m_LocalShotTime, m_Shot );
}

void CDmeComicPanel::SetGlobalShotTime( DmeTime_t newValue )
{
	SetLocalShotTime(CComicSFMHelper::GetLocalTimeForShotWithGlobalTime( m_Shot, newValue ));
}


void CDmeComicPanel::AssignCopyOfShot( CDmeFilmClip *aShot, DmeTime_t globalTimeInShot, bool shouldRender, bool jumpAndSelectToNewShot )
{
	// Always make a copy on assigning
	CComicBookController *controller = CComicBookController::SharedController();
	if( controller )
	{
		CDmeFilmClip *currentShot = aShot;

		if( aShot )
		{
			currentShot = CComicSFMHelper::DuplicateShotAndAddToDocument( currentShot, globalTimeInShot, DmeTime_t(1.0), true, jumpAndSelectToNewShot );
		}
		SetShot( currentShot );
		SetLocalShotTime( DmeTime_t( 0 ) );
			
		if( shouldRender )
		{
			CComicRenderTask::RequestRenderingOfPanelInMovieMaker( this );
		}
	}
}

void CDmeComicPanel::RemoveShotFromPanel( )
{
	CDmeFilmClip *currentShot = GetShot();
	if( currentShot )
	{
		CComicRenderTask::RemovePanelFromRendering( this );
		CComicSFMHelper::RemoveShotFromDocument( currentShot );
	}
	SetShot( NULL );
	SetLocalShotTime( DmeTime_t( 0 ) );

}


//-----------------------------------------------------------------------------

void CDmeComicPanel::SetCenterXY( float newX, float newY )
{
	m_flCenterX = newX;
	m_flCenterY = newY;
}

void CDmeComicPanel::SetZoomFactor( float newFactor )
{
	m_flZoomFactor = newFactor;
}

//-----------------------------------------------------------------------------


void CDmeComicPanel::SetFieldOfViewOfShot( float newValue, bool shouldRender )
{
	CDmeFilmClip *myShot = GetShot();
	if( myShot )
	{
		CComicSFMHelper::SetFieldOfViewForShot( newValue, myShot );
		if( shouldRender )
		{
			CComicRenderTask::RequestRenderingOfPanelInMovieMaker( this );;
		}
	}
}

float CDmeComicPanel::GetFieldOfViewOfShot()
{
	return CComicSFMHelper::GetFieldOfViewForShot( GetShot() );
}

float CDmeComicPanel::GetZoomFactor()
{
	return m_flZoomFactor.Get();
}

float CDmeComicPanel::GetFieldOfViewFactor()
{
	return tan( m_flFieldOfView.Get() * M_PI / 360.0 );
}

void CDmeComicPanel::GetPanelCutout( float *x, float *y, float *w, float *h )
{
	float zoomFactor = GetZoomFactor();
	float fovFactor = GetFieldOfViewFactor();

	float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker();
	float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker();

	*x = (0.5 * layoffWidth * fovFactor * zoomFactor - m_flCenterX) / zoomFactor;
	*y = (0.5 * layoffHeight * fovFactor * zoomFactor - m_flCenterY) / zoomFactor;
	*w = GetBoundingBox()->GetW() / zoomFactor;
	*h = GetBoundingBox()->GetH() / zoomFactor;
}

//-----------------------------------------------------------------------------

CCairoContext *CDmeComicPanel::GetUnknownShotBorderCairoContext()
{
	// SLA: Improve Image storage
	// SLA: Also improve when file is not available...
	static CCairoContext *unknownShotBorderCairoContext;
	if( !unknownShotBorderCairoContext ) 
	{
		char pImageDir[ MAX_PATH ];
		GetModSubdirectory( "..\\hl2\\resource", pImageDir, sizeof(pImageDir) );
		V_RemoveDotSlashes( pImageDir );
		char pImageFileName[MAX_PATH];
		V_snprintf( pImageFileName, sizeof(pImageFileName), "%s\\cc_unknown_shot_border.png", pImageDir );
		unknownShotBorderCairoContext = new CCairoContext( pImageFileName );
	}
	return unknownShotBorderCairoContext;
}

CCairoContext *CDmeComicPanel::GetUnknownRenderBorderCairoContext()
{
	// SLA: Improve Image storage
	// SLA: Also improve when file is not available...
	static CCairoContext *unknownRenderBorderCairoContext;
	if( !unknownRenderBorderCairoContext ) 
	{
		char pImageDir[ MAX_PATH ];
		GetModSubdirectory( "..\\hl2\\resource", pImageDir, sizeof(pImageDir) );
		V_RemoveDotSlashes( pImageDir );
		char pImageFileName[MAX_PATH];
		V_snprintf( pImageFileName, sizeof(pImageFileName), "%s\\cc_unknown_render_border.png", pImageDir );
		unknownRenderBorderCairoContext = new CCairoContext( pImageFileName );
	}
	return unknownRenderBorderCairoContext;
}

//------------------------------------------------------------------------------

void CDmeComicPanel::PaintUnknownBorder( CCairoContext *context , float scaleFactor, float frameInset, bool shotIsMissing ) 
{
	float boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH;
	m_BoundingBox->GetXYWH( &boundingBoxX, &boundingBoxY, &boundingBoxW, &boundingBoxH );

	CCairoContext *borderContext= shotIsMissing ? GetUnknownShotBorderCairoContext() : GetUnknownRenderBorderCairoContext();

	float borderWidth = 10.0 / scaleFactor;

	context->SetColor( Color(255.0, 255.0, 255.0, 128.0) );
	context->NewPath();
	context->Rectangle( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH );
	context->Fill();

	// SLA: Make it, that the pattern 'stays' put
	cairo_pattern_t *pattern = CCairoContext::CreatePatternForSurface( borderContext->GetCairoSurface() );
	cairo_matrix_t matrix;
	CCairoContext::SetExtendForPattern( CAIRO_EXTEND_REPEAT, pattern );

	CCairoContext::MatrixInitScale( &matrix, scaleFactor, scaleFactor );
	CCairoContext::SetMatrixForPattern( &matrix, pattern );
	context->SetPatternAsSource ( pattern );

	context->SetLineWidth( borderWidth );
	context->RectangleWithInset( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH, frameInset + (borderWidth * 0.5) );
	context->Stroke();

	CCairoContext::PatternDestroy( pattern ), pattern = NULL;
}

void CDmeComicPanel::PaintToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	float boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH;
	m_BoundingBox->GetXYWH( &boundingBoxX, &boundingBoxY, &boundingBoxW, &boundingBoxH );
	float fovFactor = GetFieldOfViewFactor();
	
	float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
	float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );

	if( boundingBoxW > 0.0 && boundingBoxH > 0.0 ) 
	{
		context->Save();

		CCairoRenderContext *renderContext = CComicRenderTask::GetRenderContextForPanel( this );
		float frameInset = (m_UseFrame && m_FrameColor.a() > 0) ? m_FrameWidth : 0.0;

		context->ClipToRectangle( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH );
		
		if( m_UseBackground && m_BackgroundColor.a() > 0 ) 
		{
			context->SetColor( m_BackgroundColor );
			context->NewPath();
			context->Rectangle( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH );
			context->Fill();
		}	

		if( GetShot()) 
		{
			float realZoomFactor = m_flZoomFactor.Get() * fovFactor;

			context->Save();
			context->Translate( 
				boundingBoxX + m_flCenterX - 0.5 * (layoffWidth * realZoomFactor), 
				boundingBoxY + m_flCenterY - 0.5 * (layoffHeight * realZoomFactor));
			context->NewPath();
			context->Rectangle( 
				0.0, 
				0.0, 
				layoffWidth * realZoomFactor, 
				layoffHeight * realZoomFactor);
			context->Scale( realZoomFactor, realZoomFactor);
			if( renderContext )
			{		
				context->SetSourceSurface( renderContext->GetCairoSurface(), 0.0, 0.0 );
			}
			else
			{
				context->SetColor( 255, 124, 106, 255 );
			}
			context->Fill();
			context->Restore();
		} 
		else 
		{
			PaintUnknownBorder( context, scaleFactor, frameInset, GetShot() == NULL);
		}

		if( m_UseFrame && m_FrameColor.a() > 0 && m_FrameWidth > 0 ) 
		{
			context->SetColor( m_FrameColor );
			context->SetLineWidth( m_FrameWidth );
			context->RectangleWithInset( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH, m_FrameWidth * 0.5 );
			context->Stroke();
		}

		if( false )
		{
			context->SetColor( 255, 255, 255, 255 );
			context->Rectangle( boundingBoxX + m_FrameWidth, boundingBoxY + m_FrameWidth, 200, 35 );
			context->Fill();
			context->SetColor( 0, 0, 0, 255 );
			char pString[ 20];
			V_snprintf( pString, sizeof( pString), "%d", GetGlobalShotTime() );
			context->ShowText( pString, boundingBoxX + 25, boundingBoxY + 25, "Verdana", 20.0, false, false );
		}

		context->ResetClip();
		context->Restore();
	}
}

void CDmeComicPanel::PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	float boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH;
	m_BoundingBox->GetXYWH( &boundingBoxX, &boundingBoxY, &boundingBoxW, &boundingBoxH );

	if(drawToScreen && m_bIsSelected) 
	{
		if( false )
		{
			context->Save();
			context->Translate( boundingBoxX, boundingBoxY );
			context->SetColor( 255, 0, 0, 255 );
			context->LineFromTo( m_flCenterX - 10.0, m_flCenterY, m_flCenterX + 10.0, m_flCenterY, 2.0 );
			context->LineFromTo( m_flCenterX, m_flCenterY - 10.0, m_flCenterX, m_flCenterY + 10.0, 2.0 );
			context->Stroke();
			context->Restore();
		}

		if( !isDragging )
		{
			context->SetColor( CDmeComicSettings::SelectionColor( CComicBookController::Mode() ) );
			context->SetLineWidth( 3.0 / scaleFactor );
			context->NewPath();
			context->Rectangle( boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH );
			context->Stroke();
		}
	}
}

void CDmeComicPanel::PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	if( m_bIsInSingleEditMode ) 
	{
		float lineWidth = 2.0 / scaleFactor;
		float radius = COMICPOINT_RADIUS / scaleFactor;

		Color selectedPointColor = CDmeComicSettings::SingleEditSelectedPointColor( ); 
		Color selectionColor = CDmeComicSettings::SingleEditSelectionColor( );
		Color tailColor = CDmeComicSettings::SingleEditTailColor( );

		context->DrawOutlineForPath( GetPath(), lineWidth, &selectionColor );
		context->DrawControlPointsForPath( GetPath(), lineWidth, radius, &selectionColor, &selectedPointColor, &tailColor );

	}
}

//------------------------------------------------------------------------------

void CDmeComicPanel::ExportLowResPNG( const char *filename )
{
	DebugLog( "" );
	CCairoRenderContext *renderContext = CComicRenderTask::GetRenderContextForPanel( this );
	if( renderContext )
	{
		float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
		float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );

		CCairoContext *exportCairoContext = new CCairoContext( RENDER_TO_PIXEL_SURFACE, layoffWidth, layoffHeight );
		exportCairoContext->Scale( 1.0, 1.0);
		exportCairoContext->SetSourceSurface( renderContext->GetCairoSurface(), 0, 0 );
		exportCairoContext->Paint();
		CCairoContext::WriteSurfaceToPNG( exportCairoContext->GetCairoSurface(), filename );
		delete exportCairoContext, exportCairoContext = NULL;
	}
}

//------------------------------------------------------------------------------

void CDmeComicPanel::UpdateParametersForCropping( float deltaX1, float deltaY1, float deltaX2, float deltaY2 )
{
	m_flCenterX -= deltaX1;
	m_flCenterY -= deltaY1;

	float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
	float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );

	float aspectRatio = layoffWidth / layoffHeight;
	float zoomFactor = m_flZoomFactor.Get();

	float wantedWidth = 2 * max( m_flCenterX, (GetBoundingBox()->GetW() - m_flCenterX )) / zoomFactor;
	float neededWidth = max( layoffWidth, wantedWidth );
	float neededHeight = max( layoffHeight, 2 * max( m_flCenterY, (GetBoundingBox()->GetH() - m_flCenterY )) / zoomFactor );
	if( neededHeight * aspectRatio > neededWidth )
	{
		neededWidth = neededHeight * aspectRatio;
	}
	float newFOV = atan( neededWidth / layoffWidth ) * 360.0 / M_PI;

	if( newFOV != m_flFieldOfView.Get() )
	{
		m_flFieldOfView = newFOV;
		SetFieldOfViewOfShot( newFOV, true );
	}
}

void CDmeComicPanel::UpdateParametersForResizing( float deltaX1, float deltaY1, float deltaX2, float deltaY2 )
{
	float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
	float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );
	float fovFactor = GetFieldOfViewFactor();

	float boundingBoxX1, boundingBoxY1, boundingBoxX2, boundingBoxY2;
	m_BoundingBox->GetXYXY( &boundingBoxX1, &boundingBoxY1, &boundingBoxX2, &boundingBoxY2 );
	float oldBoundingBoxW = (boundingBoxX2 - deltaX2) - (boundingBoxX1 - deltaX1);
	float oldBoundingBoxH = (boundingBoxY2 - deltaY2) - (boundingBoxY1 - deltaY1);
	float newBoundingBoxW = m_BoundingBox->GetW();
	float newBoundingBoxH = m_BoundingBox->GetH();

	m_flCenterX = m_flCenterX / oldBoundingBoxW * newBoundingBoxW;
	m_flCenterY = m_flCenterY / oldBoundingBoxH * newBoundingBoxH;

	float wantedWidth = 2 * max( m_flCenterX, (newBoundingBoxW - m_flCenterX));
	float wantedHeight = 2 * max( m_flCenterY, (newBoundingBoxH - m_flCenterY ));

	float potentialZoomFactorW = wantedWidth / layoffWidth / fovFactor;
	float potentialZoomFactorH = wantedHeight / layoffHeight / fovFactor;

	m_flZoomFactor = max( potentialZoomFactorW, potentialZoomFactorH );
}

void CDmeComicPanel::BoundingBoxWasResized( float deltaX1, float deltaY1, float deltaX2, float deltaY2, bool isShiftDown, bool isControlDown, bool isAltDown )
{
	if( isAltDown && !isShiftDown && !isControlDown )
	{
		UpdateParametersForCropping( deltaX1, deltaY1, deltaX2, deltaY2 );
	}
	else
	{
		UpdateParametersForResizing( deltaX1, deltaY1, deltaX2, deltaY2 );
	}
}

void CDmeComicPanel::ResetFOVValue()
{
	float defaultFOVValue = 90.0;
	float boundingBoxW = GetBoundingBox()->GetW();
	float boundingBoxH = GetBoundingBox()->GetH();
	CDmeFilmClip *myShot = GetShot();

	if( myShot )
	{
		m_flFieldOfView = defaultFOVValue;	
		CComicSFMHelper::SetFieldOfViewForShot( defaultFOVValue, myShot );
	
		float layoffWidth = (float)CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
		float layoffHeight = (float)CComicSFMHelper::GetLayoffHeightFromMovieMaker( );
		//float aspectRatio = layoffWidth / layoffHeight;
		
		m_flCenterX = boundingBoxW * 0.5 ;
		m_flCenterY = boundingBoxH * 0.5 ;

		float potentialZoomFactor = boundingBoxW / layoffWidth;
		float zoomedHeight = potentialZoomFactor * layoffHeight;
		
		if( zoomedHeight < boundingBoxH )
		{
			potentialZoomFactor = boundingBoxH / layoffHeight;
		}
		m_flZoomFactor = potentialZoomFactor;
		
		DebugLog("Zoom: %.3f", m_flZoomFactor.Get() );
		CComicRenderTask::RequestRenderingOfPanelInMovieMaker( this );
	}
	else {
		m_flCenterX = 0.0;
		m_flCenterY = 0.0;
	}

}

void CDmeComicPanel::SplitPanelMByN( int columns, int rows )
{
	DebugLog( "" );
	int totalPanelCount = columns * rows;

	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	float panelSplitDistance = pSettings->GetPanelSplitDistance();

	CDmeComicLayer *panelLayer = this->GetLayer();
	CDmeComicPage *panelPage = panelLayer->GetPage();

	float originalX = m_BoundingBox->GetX();
	float originalY = m_BoundingBox->GetY();
	float originalCenterX = m_flCenterX;
	float originalCenterY = m_flCenterY;

	// original element is always at 0
	CUtlVector< CDmeComicMetaObject *>elementsToSelect;
	elementsToSelect.AddToTail( this );
	
	for( int i = 1; i < totalPanelCount; i++ )
	{
		CDmeComicPanel *copiedPanel = this->Copy( TD_DEEP );
		elementsToSelect.AddToTail( copiedPanel );

		CDmeFilmClip *droppedShot = copiedPanel->GetShot();
		if( droppedShot )
		{
			CComicSFMHelper::AddShotToDocument( droppedShot );
		}
		copiedPanel->ShotHasChanged();
		panelLayer->AddObject( copiedPanel );
		panelPage->SetDirty( true );
	}
	
	// fix the positions
	float boxWidth = (GetBoundingBox()->GetW() - (columns - 1) * 2 * panelSplitDistance) / columns;
	float boxHeight = (GetBoundingBox()->GetH() - (rows - 1) * 2 * panelSplitDistance) / rows;

	int currentElementCount = 0;
	float currentX = originalX;
	float currentY = originalY;

	for( int currentRow = 0; currentRow < rows ; currentRow++ )
	{
		for( int currentColumn = 0; currentColumn < columns; currentColumn++ )
		{
			CDmeComicPanel *currentPanel = (CDmeComicPanel *)elementsToSelect[currentElementCount];
			currentPanel->GetPath()->CreateRectangle( currentX, currentY, currentX + boxWidth, currentY + boxHeight, ForceUpdate );
			currentPanel->SetCenterXY( originalCenterX - (currentX - originalX), originalCenterY - (currentY - originalY) );

			currentX = currentX + boxWidth + panelSplitDistance + panelSplitDistance;
			currentElementCount++;
		}
		currentX = originalX;
		currentY = currentY + boxHeight + panelSplitDistance + panelSplitDistance;
	}

	CComicPageView *pageView = CComicBookController::SharedController()->GetEditorPage()->GetPageView();
	if( pageView )
	{
		pageView->SetSelectedObjects( elementsToSelect );
		pageView->SelectionHasChanged( false );
	}
	if( panelPage )
	{
		CComicRenderTask::RequestRenderingOfPanelsForPage( panelPage );
	}
}

void CDmeComicPanel::SplitPanel( float x, float y, bool isVertical )
{
	DebugLog( "" );

	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	float panelSplitDistance = pSettings->GetPanelSplitDistance();

	float boundingX1 = m_BoundingBox->GetX();
	float boundingY1 = m_BoundingBox->GetY();
	float boundingX2 = m_BoundingBox->GetX2();
	float boundingY2 = m_BoundingBox->GetY2();

	CUtlVector< CDmeComicMetaObject *>elementsToSelect;
	elementsToSelect.AddToTail( this );

	CDmeComicLayer *panelLayer = this->GetLayer();
	CDmeComicPage *panelPage = panelLayer->GetPage();
	CDmeComicPanel *copiedPanel = this->Copy( TD_DEEP );
	elementsToSelect.AddToTail( copiedPanel );

	CDmeFilmClip *droppedShot = copiedPanel->GetShot();
	if( droppedShot )
	{
		CComicSFMHelper::AddShotToDocument( droppedShot );
	}

	copiedPanel->ShotHasChanged();
	panelLayer->AddObject( copiedPanel );
	panelPage->SetDirty( true );


	if( isVertical )
	{
		bool isInside = x >= boundingX1 && x <= boundingX2;
		float splitPoint = isInside? x - panelSplitDistance : m_BoundingBox->GetCenterX() - panelSplitDistance;

		copiedPanel->GetPath()->CreateRectangle( boundingX1, boundingY1, splitPoint, boundingY2, ForceUpdate );
		this->GetPath()->CreateRectangle( splitPoint + 2 * panelSplitDistance, boundingY1, boundingX2, boundingY2, ForceUpdate );
		m_flCenterX = m_flCenterX - (splitPoint + 2 * panelSplitDistance - boundingX1);
	}
	else
	{
		bool isInside = y >= boundingY1 && y <= boundingY2;
		float splitPoint = isInside ? y - panelSplitDistance : m_BoundingBox->GetCenterY() - panelSplitDistance;

		copiedPanel->GetPath()->CreateRectangle( boundingX1, boundingY1, boundingX2, splitPoint, ForceUpdate );
		this->GetPath()->CreateRectangle( boundingX1, splitPoint + 2 * panelSplitDistance, boundingX2, boundingY2, ForceUpdate );
		m_flCenterY =  m_flCenterY - (splitPoint + 2 * panelSplitDistance - boundingY1);
	}

	CComicPageView *pageView = CComicBookController::SharedController()->GetEditorPage()->GetPageView();
	if( pageView )
	{
		pageView->SetSelectedObjects( elementsToSelect );
		pageView->SelectionHasChanged( false );
	}
	if( panelPage )
	{
		CComicRenderTask::RequestRenderingOfPanelsForPage( panelPage );
	}
}


//------------------------------------------------------------------------------

bool CDmeComicPanel::ProcessMouseWheeled( int delta, bool isInSingleEditMode )
{
	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( CComicVGUIHelper::IsOnlyAltKeyDown() && !isInSingleEditMode )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Frame Width", UndoChainMouseWheelFrameWidth );
			SetFrameWidth( max( 0.0, GetFrameWidth() - (float)delta ));
			return true;
		}
		else if( CComicVGUIHelper::IsNoModifierKeyDown() || CComicVGUIHelper::IsOnlyControlKeyDown() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Bounding Box", UndoChainMouseWheelBoundingBox );
			ResizeBoundingBoxByDeltaPercentageOnCenter( (100 - delta) / 100.0 );
			return true;
		}
	}
	return false;
}

bool CDmeComicPanel::ProcessMouseMoved( float moveX, float moveY, bool isModifierDown )
{
	return false;
}

//-----------------------------------------------------------------------------

void CDmeComicPanel::GetDataForUndoResizeBoundingBox( 
	float *oldFieldOfView, float *newFieldOfView,
	float *oldZoomFactor, float *newZoomFactor,
	float *oldCenterX, float *newCenterX,
	float *oldCenterY, float *newCenterY)
{
	*oldFieldOfView = m_flUndoFieldOfView;
	*newFieldOfView = m_flFieldOfView;
	*oldZoomFactor = m_flUndoZoomFactor;
	*newZoomFactor = m_flZoomFactor;
	*oldCenterX = m_flUndoCenterX;
	*newCenterX = m_flCenterX;
	*oldCenterY = m_flUndoCenterY;
	*newCenterY = m_flCenterY;
}

void CDmeComicPanel::StoreUndoValues()
{
	DebugLog( "" );
	m_flUndoFieldOfView = m_flFieldOfView;
	m_flUndoZoomFactor = m_flZoomFactor;
	m_flUndoCenterX = m_flCenterX;
	m_flUndoCenterY = m_flCenterY;
}