//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicpage.h"
#include "dmecomicbook.h"
#include "dmecomiclayer.h"
#include "dmecomicpanel.h"
#include "dmecomicballoon.h"
#include "dmecomicpath.h"
#include "cairocontext.h"
#include "comicbookcontroller.h" 
#include "dmecomicsettings.h"
#include "comicbooklogging.h"
#include "movieobjects/dmeclip.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include "comicrendertask.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicPage, CDmeComicPage );


//-----------------------------------------------------------------------------

void CDmeComicPage::OnConstruction()
{
	m_nPageWidthInPixel.InitAndSet( this, "pageWidthInPixel", 1920 );
	m_nPageHeightInPixel.InitAndSet( this, "pageHeightInPixel", 1080 );

	m_Layers.Init( this, "layers" );
	m_PanelLayer.Init( this, "panelLayer" );
	m_BalloonLayer.Init( this, "balloonLayer" );

}


void CDmeComicPage::OnDestruction()
{

}

void CDmeComicPage::MakePageWidthAndHeightReadOnly()
{
	m_nPageWidthInPixel.GetAttribute()->AddFlag( FATTRIB_READONLY );
	m_nPageHeightInPixel.GetAttribute()->AddFlag( FATTRIB_READONLY );
}

//-----------------------------------------------------------------------------

CDmeComicBook *CDmeComicPage::GetBook()
{
	return FindReferringElement< CDmeComicBook >( this, "pages" );
}

int CDmeComicPage::GetPageNumber()
{
	CDmeComicBook *book = GetBook();
	int pageNumber = book ? book->GetPages().Find( this ) : -1;
	return pageNumber + 1;
}

bool CDmeComicPage::IsFirstPage()
{
	CDmeComicBook *book = GetBook();
	return book ? book->GetPages()[0] == this : false;
}

bool CDmeComicPage::IsLastPage()
{
	CDmeComicBook *book = GetBook();
	return book ? book->GetPages()[book->GetPages().Count() - 1] == this : false;
}

bool CDmeComicPage::IsSelected()
{
	CDmeComicBook *book = GetBook();
	return book ? book->GetSelectedPage() == this : false;
}

CDmaElementArray< CDmeComicLayer > &CDmeComicPage::GetLayers()
{
	return m_Layers;
}

CDmeComicLayer *CDmeComicPage::GetBackgroundLayer()
{
	return m_Layers[0];
}

CDmeComicLayer *CDmeComicPage::GetPanelLayer()
{
	return m_PanelLayer;
}

void CDmeComicPage::SetPanelLayer( CDmeComicLayer *newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Panel Layer", 0 );
	m_PanelLayer.Set( newValue );
}

CDmeComicLayer *CDmeComicPage::GetBalloonLayer()
{
	return m_BalloonLayer;
}

void CDmeComicPage::SetBalloonLayer( CDmeComicLayer *newValue )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Balloon Layer", 0 );
	m_BalloonLayer.Set( newValue );
}

void CDmeComicPage::AddLayer( CDmeComicLayer *layer, int nInsertBeforeLayer )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add Layer", 0 );
	if( nInsertBeforeLayer >= 0 && m_Layers.Count() <= nInsertBeforeLayer ) 
	{
		m_Layers.InsertBefore( nInsertBeforeLayer, layer );
	} 
	else 
	{
		m_Layers.AddToTail( layer );
	}
}

bool CDmeComicPage::RemoveLayer( CDmeComicLayer *layer )
{
	int index = m_Layers.Find( layer );
	if(index >= 0) 
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove Layer", 0 );
		m_Layers.Remove( index );
		return true;
	} 
	else 
	{
		return false;
	}
}

//-----------------------------------------------------------------------------

int CDmeComicPage::GetPageWidthInPixel()
{
	return m_nPageWidthInPixel.Get();
}

int CDmeComicPage::GetPageHeightInPixel()
{
	return m_nPageHeightInPixel.Get();
}

float CDmeComicPage::GetPageSizeRatio()
{
	return (float)GetPageWidthInPixel() / (float)GetPageHeightInPixel();
}

//-----------------------------------------------------------------------------

#define PLACEMENT_DISTANCE 50.0
#define PLACEMENT_MAXIMUM_TRIES 30

Vector2D CDmeComicPage::GetPositionSuggestionForWH( float width, float height )
{
	float pageWidth = GetPageWidthInPixel();
	float pageHeight = GetPageHeightInPixel();
	Vector2D returnVector2D = Vector2D( min(pageWidth, (pageWidth - width) * 0.5) , min(pageHeight, (pageHeight - height) * 0.5) );
	
	CDmeComicMetaObject *hitObject = NULL;
	int tryCounter = 0;
	bool positionIsNotOK = true;
	while(positionIsNotOK) 
	{
		hitObject = GetFirstObjectUnderXY( returnVector2D.x, returnVector2D.y, 1.0, NULL, true, true );
		if( hitObject && 
			abs( hitObject->GetBoundingBox()->GetX() - returnVector2D.x ) < PLACEMENT_DISTANCE * 0.3 && 
			abs( hitObject->GetBoundingBox()->GetY() - returnVector2D.y ) < PLACEMENT_DISTANCE * 0.3 ) 
		{
			tryCounter++;
			returnVector2D.x += PLACEMENT_DISTANCE;
			returnVector2D.y += PLACEMENT_DISTANCE;
			if( (returnVector2D.x > pageWidth - width) || (returnVector2D.y > pageHeight - height) ) 
			{
				returnVector2D.x = PLACEMENT_DISTANCE;
				returnVector2D.y = PLACEMENT_DISTANCE;
			}
		} 
		else if( hitObject == NULL && tryCounter >= PLACEMENT_MAXIMUM_TRIES ) 
		{
			returnVector2D = Vector2D( min(pageWidth, (pageWidth - width) * 0.5) , min(pageHeight, (pageHeight - height) * 0.5) );
			positionIsNotOK = false;
		} 
		else 
		{
			positionIsNotOK = false;
		}
	}

	return returnVector2D;
}

CDmeComicMetaObject *CDmeComicPage::GetFirstObjectUnderXYOnLayer( float x, float y, 
																 float proximity, 
																 CUtlVector< CDmeComicMetaObject *> *selectedObjects,
																 CDmeComicLayer *layer )
{
	CDmeComicMetaObject *returnObject = NULL;
	if( layer )
	{
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = layer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		float boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH;

		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicMetaObject *currentObject =  currentLayerObjects[k];
			currentObject->GetBoundingBox()->GetXYWH( &boundingBoxX, &boundingBoxY, &boundingBoxW, &boundingBoxH);

			if( x >= boundingBoxX - proximity && 
				x <= (boundingBoxX + boundingBoxW + proximity) &&
				y >= boundingBoxY - proximity && 
				y <= (boundingBoxY + boundingBoxH + proximity)) 
			{
				returnObject = currentObject;
				break;
			}
		}
	}

	return returnObject;
}

CDmeComicMetaObject *CDmeComicPage::GetFirstObjectUnderXY( float x, float y, 
														   float proximity, 
														   CUtlVector< CDmeComicMetaObject *> *selectedObjects,
														   bool searchPanelLayer,
														   bool searchBalloonLayer)
{
	CDmeComicMetaObject *returnObject = searchBalloonLayer ? GetFirstObjectUnderXYOnLayer( x, y, proximity, selectedObjects, GetBalloonLayer() ) : NULL;
	if( returnObject == NULL && searchPanelLayer )
	{
		returnObject = GetFirstObjectUnderXYOnLayer( x, y, proximity, selectedObjects, GetPanelLayer() );
	}
	return returnObject;
}

//-----------------------------------------------------------------------------

void CDmeComicPage::PutObjectsIntoLayoutMap( CDmaElementArray< CDmeComicMetaObject > &currentArray, CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > &layoutMap)
{
	for(int i = 0; i < currentArray.Count(); i++ )
	{
		CDmeComicMetaObject *currentObject = currentArray.Element( i );
		int currentObjectX = (int)currentObject->GetBoundingBox()->GetX();
		int currentObjectY = (int)currentObject->GetBoundingBox()->GetY();
		int index = layoutMap.Find( currentObjectY );
		if( !layoutMap.IsValidIndex( index ) )
		{
			layoutMap.Insert( currentObjectY, new CUtlMap< int, CDmeComicMetaObject * >( DefLessFunc( int ) ));
			index = layoutMap.Find( currentObjectY );		
		}
		layoutMap[ index ]->Insert( currentObjectX, currentObject );	
	}
}

CDmeComicMetaObject *CDmeComicPage::GetObjectLeft( 
	CDmeComicMetaObject *pivotObject, 
	bool searchPanelLayer,
	bool searchBalloonLayer,
	Cycle_t cycleMode )
{
	CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > layoutYMap( DefLessFunc( int ));
	CDmeComicMetaObject *returnObject = NULL;
	if( searchPanelLayer )
	{
		PutObjectsIntoLayoutMap( GetPanelLayer()->GetObjects(), layoutYMap );
	}
	if( searchBalloonLayer )
	{
		PutObjectsIntoLayoutMap( GetBalloonLayer()->GetObjects(), layoutYMap );
	}

	for ( int i = layoutYMap.FirstInorder() ; i != layoutYMap.InvalidIndex(); i = layoutYMap.NextInorder( i ) )
	{
		CUtlMap< int, CDmeComicMetaObject *> *layoutXMap = layoutYMap[ i ];
		for ( int k = layoutXMap->FirstInorder() ; k != layoutXMap->InvalidIndex(); k = layoutXMap->NextInorder( k ) )
		{
			CDmeComicMetaObject *currentObject = layoutXMap->Element( k );
			if( currentObject == pivotObject )
			{
				int returnIndex = layoutXMap->PrevInorder( k );
				if( returnIndex != layoutXMap->InvalidIndex() )
				{
					returnObject = layoutXMap->Element( returnIndex );
				}
				else
				{
					int returnRow = layoutYMap.PrevInorder( i );
					if( returnRow != layoutYMap.InvalidIndex() )
					{
						layoutXMap = layoutYMap[ returnRow ];
						returnObject = layoutXMap->Element( layoutXMap->LastInorder() );
					}
					else if( cycleMode == Cycle )
					{
						layoutXMap = layoutYMap[ layoutYMap.LastInorder() ];
						returnObject = layoutXMap->Element( layoutXMap->LastInorder() );
					}
				}
				break;
			}
		}
	}

	return returnObject;
}

CDmeComicMetaObject *CDmeComicPage::GetObjectRight( 
	CDmeComicMetaObject *pivotObject, 
	bool searchPanelLayer,
	bool searchBalloonLayer,
	Cycle_t cycleMode)
{
	CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > layoutYMap( DefLessFunc( int ));
	CDmeComicMetaObject *returnObject = NULL;
	if( searchPanelLayer )
	{
		PutObjectsIntoLayoutMap( GetPanelLayer()->GetObjects(), layoutYMap );
	}
	if( searchBalloonLayer )
	{
		PutObjectsIntoLayoutMap( GetBalloonLayer()->GetObjects(), layoutYMap );
	}

	if( pivotObject == NULL )
	{
		// find last object
		int lastIndex = layoutYMap.LastInorder();
		if( lastIndex != layoutYMap.InvalidIndex() )
		{
			CUtlMap< int, CDmeComicMetaObject *> *layoutXMap = layoutYMap[ lastIndex ];
			int lastObjectIndex = layoutXMap->LastInorder();
			if( lastObjectIndex != layoutXMap->InvalidIndex() )
			{
				returnObject = layoutXMap->Element( lastObjectIndex );
			}
		}
	}
	else
	{
		for ( int i = layoutYMap.FirstInorder() ; i != layoutYMap.InvalidIndex(); i = layoutYMap.NextInorder( i ) )
		{
			CUtlMap< int, CDmeComicMetaObject *> *layoutXMap = layoutYMap[ i ];
			for ( int k = layoutXMap->FirstInorder() ; k != layoutXMap->InvalidIndex(); k = layoutXMap->NextInorder( k ) )
			{
				CDmeComicMetaObject *currentObject = layoutXMap->Element( k );
				if( currentObject == pivotObject )
				{
					int returnIndex = layoutXMap->NextInorder( k );
					if( returnIndex != layoutXMap->InvalidIndex() )
					{
						returnObject = layoutXMap->Element( returnIndex );
					}
					else
					{
						int returnRow = layoutYMap.NextInorder( i );
						if( returnRow != layoutYMap.InvalidIndex() )
						{
							layoutXMap = layoutYMap[ returnRow ];
							returnObject = layoutXMap->Element( layoutXMap->FirstInorder() );
						}
						else if( cycleMode == Cycle )
						{
							layoutXMap = layoutYMap[ layoutYMap.FirstInorder() ];
							returnObject = layoutXMap->Element( layoutXMap->FirstInorder() );
						}
					}
					break;
				}
			}
		}
	}
	
	return returnObject;
}

CDmeComicMetaObject *CDmeComicPage::FindNearestObjectInRow( CDmeComicMetaObject *pivotObject, CUtlMap< int, CDmeComicMetaObject *> *layoutXMap)
{
	CDmeComicMetaObject *returnObject = NULL;
	int pivotX = (int)pivotObject->GetBoundingBox()->GetX();

	for ( int k = layoutXMap->FirstInorder() ; k != layoutXMap->InvalidIndex(); k = layoutXMap->NextInorder( k ) )
	{
		CDmeComicMetaObject *currentObject = layoutXMap->Element( k );
		if( returnObject == NULL )
		{
			returnObject = currentObject;
		}
		else
		{
			if( fabs(currentObject->GetBoundingBox()->GetX() - pivotX) < fabs(returnObject->GetBoundingBox()->GetX() - pivotX))
			{
				returnObject = currentObject;
			}
		}
	}
	return returnObject;
}

CDmeComicMetaObject *CDmeComicPage::GetObjectUp( 
	CDmeComicMetaObject *pivotObject, 
	bool searchPanelLayer,
	bool searchBalloonLayer,
	Cycle_t cycleMode )
{
	CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > layoutYMap( DefLessFunc( int ));
	CDmeComicMetaObject *returnObject = NULL;
	if( searchPanelLayer )
	{
		PutObjectsIntoLayoutMap( GetPanelLayer()->GetObjects(), layoutYMap );
	}
	if( searchBalloonLayer )
	{
		PutObjectsIntoLayoutMap( GetBalloonLayer()->GetObjects(), layoutYMap );
	}

	for ( int i = layoutYMap.FirstInorder() ; i != layoutYMap.InvalidIndex(); i = layoutYMap.NextInorder( i ) )
	{
		CUtlMap< int, CDmeComicMetaObject *> *layoutXMap = layoutYMap[ i ];
		for ( int k = layoutXMap->FirstInorder() ; k != layoutXMap->InvalidIndex(); k = layoutXMap->NextInorder( k ) )
		{
			CDmeComicMetaObject *currentObject = layoutXMap->Element( k );
			if( currentObject == pivotObject )
			{
				int returnRow = layoutYMap.PrevInorder( i );
				if( returnRow != layoutYMap.InvalidIndex() )
				{
					layoutXMap = layoutYMap[ returnRow ];
					returnObject = FindNearestObjectInRow( pivotObject, layoutXMap );
				}
				else if( cycleMode == Cycle )
				{
					layoutXMap = layoutYMap[ layoutYMap.LastInorder() ];
					returnObject = FindNearestObjectInRow( pivotObject, layoutXMap );
				}
				break;
			}
		}
	}
	return returnObject;
}

CDmeComicMetaObject *CDmeComicPage::GetObjectDown( 
	CDmeComicMetaObject *pivotObject, 
	bool searchPanelLayer,
	bool searchBalloonLayer,
	Cycle_t cycleMode )
{
	CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > layoutYMap( DefLessFunc( int ));
	CDmeComicMetaObject *returnObject = NULL;
	if( searchPanelLayer )
	{
		PutObjectsIntoLayoutMap( GetPanelLayer()->GetObjects(), layoutYMap );
	}
	if( searchBalloonLayer )
	{
		PutObjectsIntoLayoutMap( GetBalloonLayer()->GetObjects(), layoutYMap );
	}

	for ( int i = layoutYMap.FirstInorder() ; i != layoutYMap.InvalidIndex(); i = layoutYMap.NextInorder( i ) )
	{
		CUtlMap< int, CDmeComicMetaObject *> *layoutXMap = layoutYMap[ i ];
		for ( int k = layoutXMap->FirstInorder() ; k != layoutXMap->InvalidIndex(); k = layoutXMap->NextInorder( k ) )
		{
			CDmeComicMetaObject *currentObject = layoutXMap->Element( k );
			if( currentObject == pivotObject )
			{
				int returnRow = layoutYMap.NextInorder( i );
				if( returnRow != layoutYMap.InvalidIndex() )
				{
					layoutXMap = layoutYMap[ returnRow ];
					returnObject = FindNearestObjectInRow( pivotObject, layoutXMap );
				}
				else if( cycleMode == Cycle )
				{
					layoutXMap = layoutYMap[ layoutYMap.FirstInorder() ];
					returnObject = FindNearestObjectInRow( pivotObject, layoutXMap );
				}
				break;
			}
		}
	}
	return returnObject;
}


//-----------------------------------------------------------------------------

void CDmeComicPage::SetDirty( bool newValue )
{
	m_bIsDirty = newValue;
}

bool CDmeComicPage::IsDirty()
{
	return m_bIsDirty;
}

//------------------------------------------------------------------------------

void CDmeComicPage::PaintToCairoContext( CCairoContext *context, 
										float scaleFactor, 
										bool drawToScreen,
										bool isDragging )
{
	context->Save();

	// need to draw a white background first otherwise the colors are not right on export
	context->SetColor( 255, 255, 255, 255 );
	context->Paint();

	int layersCount = m_Layers.Count();
	for ( int i = 0; i < layersCount; ++i ) 
	{
		CDmeComicLayer *currentLayer = m_Layers[i];
		currentLayer->PaintToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		for ( int k=0; k < objectsCount; ++k ) 
		{
			CDmeComicMetaObject *currentObject =  currentLayerObjects[k];
			currentObject->PaintToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		}
	}
	context->Restore();
}

void CDmeComicPage::PaintSelectionToCairoContext( CCairoContext *context, 
												 float scaleFactor, 
												 bool drawToScreen, 
												 bool isDragging,
												 CUtlVector< CDmeComicMetaObject *> *selectedObjects )
{
	context->Save();

	int selectedObjectsCount = selectedObjects->Count();
	for(int i=0; i < selectedObjectsCount; i++ )
	{
		selectedObjects->Element(i)->PaintSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
	}
	context->Restore();
}

//-----------------------------------------------------------------------------

bool CDmeComicPage::PageHasNoObjects()
{
	return (AllMetaObjectsCount() == 0);
}

int CDmeComicPage::AllMetaObjectsCount()
{
	int returnValue = 0;
	CDmaElementArray< CDmeComicLayer > &layers = GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		returnValue += currentLayerObjects.Count();
	}
	return returnValue;
}

void CDmeComicPage::RemoveShotsFromAllPanels( )
{
	CDmaElementArray< CDmeComicLayer > &layers = GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicPanel *currentPanel =  CastElement< CDmeComicPanel >(currentLayerObjects[k]);
			if( currentPanel ) 
			{
				currentPanel->RemoveShotFromPanel( );	
			}
		}
	}
}

CDmeComicPanel *CDmeComicPage::GetPanelForTimeOnPage( DmeTime_t someTime)
{
	CDmaElementArray< CDmeComicLayer > &layers = GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicPanel *currentPanel =  CastElement< CDmeComicPanel >(currentLayerObjects[k]);
			if( currentPanel && currentPanel->GetGlobalShotTime() == someTime ) 
			{
				return currentPanel;
			}
		}
	}
	return NULL;
}

void CDmeComicPage::FindPanelsForShotAndGlobalTime( CDmeFilmClip *shot , DmeTime_t *globalShotTime, CUtlVector< CDmeComicPanel *>& panels )
{
	CDmaElementArray< CDmeComicLayer > &layers = GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicPanel *currentPanel =  CastElement< CDmeComicPanel >(currentLayerObjects[k]);
			if( currentPanel ) 
			{
				
				if( currentPanel->GetShot() == shot )
				{
					if(globalShotTime == NULL)
					{
						panels.AddToTail( currentPanel );
					}
					else
					{
						if( currentPanel->IsPanelAtGlobalShotTime( *globalShotTime ) ) 
						{
							panels.AddToTail( currentPanel );
						}
					}
				}
			}
		}
	}
}

//------------------------------------------------------------------------------

void CDmeComicPage::EnsureShotsOfPageAreInDocument( )
{
	CDmaElementArray< CDmeComicLayer > &layers = GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();

		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicPanel *currentObject = CastElement< CDmeComicPanel >( currentLayerObjects[k] );
			if( currentObject ) 
			{
				CDmeFilmClip *currentShot = currentObject->GetShot();
				if( currentShot && !CComicSFMHelper::IsShotInDocument( currentShot ) )
				{
					CComicSFMHelper::AddShotToDocument( currentShot );
				}
			}
		}
	}
}

//------------------------------------------------------------------------------

void CDmeComicPage::ExportLowResPNG( const char *filename )
{
	DebugLog( "" );

	int pageWidth = GetPageWidthInPixel();
	int pageHeight = GetPageHeightInPixel();
	CCairoContext *exportCairoContext = new CCairoContext( RENDER_TO_PIXEL_SURFACE, pageWidth, pageHeight );
	PaintToCairoContext( exportCairoContext, 1.0, false, false );
	CCairoContext::WriteSurfaceToPNG( exportCairoContext->GetCairoSurface(), filename );
	delete exportCairoContext, exportCairoContext = NULL;
}

//-----------------------------------------------------------------------------

void CDmeComicPage::CollectAllPointsOfPageIntoVector( CUtlVector< CDmeComicPoint *> &vector,
													  bool searchPanelLayer,
													  bool searchBalloonLayer,
													  bool onlyTailPoints )
{
	if( searchPanelLayer )
	{
		CDmeComicLayer *currentLayer = GetPanelLayer();
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		for( int i=0; i<currentLayerObjects.Count(); i++ )
		{
			currentLayerObjects[i]->CollectPointsIntoVector( vector, onlyTailPoints );
		}
	}	
	if( searchBalloonLayer )
	{
		CDmeComicLayer *currentLayer = GetBalloonLayer();
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		for( int i=0; i<currentLayerObjects.Count(); i++ )
		{
			currentLayerObjects[i]->CollectPointsIntoVector( vector, onlyTailPoints );
		}
	}	
}