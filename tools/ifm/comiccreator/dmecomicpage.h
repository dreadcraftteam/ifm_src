//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICPAGE_H
#define DMECOMICPAGE_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"
#include "comicmodes.h"
#include "comicalignment.h"
#include "dmecomicboundingbox.h"

class CDmeComicLayer;
class CDmeComicBook;
class CDmeComicPanel;
class CDmeComicBalloon;
class CDmeFilmClip;
class CDmeComicMetaObject;
class CCairoContext;
class CDmeComicPoint;

class CDmeComicPage : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicPage, CDmElement );

public:

	virtual CDmeComicBook *GetBook(); 
	virtual int GetPageNumber();
	virtual bool IsFirstPage();
	virtual bool IsLastPage();
	virtual bool IsSelected();

	virtual int GetPageWidthInPixel();
	virtual int GetPageHeightInPixel();
	virtual float GetPageSizeRatio();

	virtual CDmaElementArray< CDmeComicLayer > &GetLayers();
	virtual CDmeComicLayer *GetBackgroundLayer();
	virtual CDmeComicLayer *GetPanelLayer();
	virtual void SetPanelLayer( CDmeComicLayer *newValue );
	virtual CDmeComicLayer *GetBalloonLayer();
	virtual void CDmeComicPage::SetBalloonLayer( CDmeComicLayer *newValue );

	virtual void AddLayer( CDmeComicLayer *layer, int nInsertBeforLayer = -1 );
	virtual bool RemoveLayer( CDmeComicLayer *layer );

	virtual void SetDirty( bool newValue );
	virtual bool IsDirty();

	virtual CDmeComicMetaObject *GetFirstObjectUnderXYOnLayer( 
		float x, 
		float y, 
		float proximity, 
		CUtlVector< CDmeComicMetaObject *> *selectedObjects,
		CDmeComicLayer *layer );

	virtual CDmeComicMetaObject *GetFirstObjectUnderXY( 
		float x, 
		float y, 
		float proximity = 0.0,
		CUtlVector< CDmeComicMetaObject *> *selectedObjects = NULL,
		bool searchPanelLayer = true,
		bool searchBalloonLayer = true
		);

	virtual CDmeComicMetaObject *GetObjectLeft( 
		CDmeComicMetaObject *pivotObject, 
		bool searchPanelLayer = true,
		bool searchBalloonLayer = true,
		Cycle_t cycleMode = Cycle);
	virtual CDmeComicMetaObject *GetObjectRight( 
		CDmeComicMetaObject *pivotObject, 
		bool searchPanelLayer = true,
		bool searchBalloonLayer = true,
		Cycle_t cycleMode = Cycle);
	virtual CDmeComicMetaObject *GetObjectUp( 
		CDmeComicMetaObject *pivotObject, 
		bool searchPanelLayer = true,
		bool searchBalloonLayer = true,
		Cycle_t cycleMode = Cycle);
	virtual CDmeComicMetaObject *GetObjectDown( 
		CDmeComicMetaObject *pivotObject, 
		bool searchPanelLayer = true,
		bool searchBalloonLayer = true,
		Cycle_t cycleMode = Cycle);

	virtual void RemoveShotsFromAllPanels( );
	virtual bool PageHasNoObjects();
	virtual int AllMetaObjectsCount();
	virtual CDmeComicPanel *GetPanelForTimeOnPage( DmeTime_t someTime);

	virtual void FindPanelsForShotAndGlobalTime( CDmeFilmClip *shot , DmeTime_t *globalShotTime, CUtlVector< CDmeComicPanel *>& panels );
	virtual Vector2D GetPositionSuggestionForWH( float width, float height );

	void PaintToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging );
	void PaintSelectionToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen, bool isDragging, CUtlVector< CDmeComicMetaObject *> *selectedObjects );

	void EnsureShotsOfPageAreInDocument( );

	void ExportLowResPNG( const char *filename );

	void MakePageWidthAndHeightReadOnly();

	template< class T >
	void CollectSelectedObjectsIntoVector( CDmeComicLayer *objectLayer, CUtlVector< T *> &aVector )
	{
		int objectCount = objectLayer->GetObjects().Count();
		for( int i=0; i<objectCount; i++ )
		{
			T *currentObject = CastElement< T >( objectLayer->GetObjects()[i]);
			if( currentObject && currentObject->GetIsSelected() )
			{
				aVector.AddToTail( currentObject);
			}
		}
	};


	template< class T >
	bool AreaIntersectsWithAnyObject( CDmeComicLayer *objectLayer, float x1, float y1, float x2, float y2 )
	{
		bool isIntersection = false;

		int objectCount = objectLayer->GetObjects().Count();
		float xDelta = 0.0, yDelta = 0.0;
		for( int i=0; i<objectCount; i++ )
		{
			T *current = CastElement< T >( objectLayer->GetObjects()[i]);
			if( current )
			{
				CDmeComicBoundingBox *currentBoundingBox = current->GetBoundingBox();
				xDelta = max( 0.0, max( currentBoundingBox->GetX() - x2, x1 - currentBoundingBox->GetX2() ));
				yDelta = max( 0.0, max( currentBoundingBox->GetY() - y2, y1 - currentBoundingBox->GetY2() ));
				if( xDelta == 0.0 && yDelta == 0.0 )
				{
					isIntersection = true;
					break;
				}
			}
		}
		return isIntersection;
	};


	void CollectAllPointsOfPageIntoVector( CUtlVector< CDmeComicPoint *> &vector,
		bool searchPanelLayer,
		bool searchBalloonLayer,
		bool onlyTailPoints );

protected:

private:
	void PutObjectsIntoLayoutMap( CDmaElementArray< CDmeComicMetaObject > &currentArray, CUtlMap< int , CUtlMap < int, CDmeComicMetaObject * > * > &layoutMap);
	CDmeComicMetaObject *FindNearestObjectInRow( CDmeComicMetaObject *pivotObject, CUtlMap< int, CDmeComicMetaObject *> *layoutXMap);

	CDmaVar < int > m_nPageWidthInPixel;
	CDmaVar < int > m_nPageHeightInPixel;
	CDmaElementArray< CDmeComicLayer >	m_Layers;
	CDmaElement< CDmeComicLayer > m_PanelLayer;
	CDmaElement< CDmeComicLayer > m_BalloonLayer;
	
	// transient
	bool m_bIsDirty;
};


#endif // DMECOMICPAGE_H