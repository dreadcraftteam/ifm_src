//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICPATH_H
#define DMECOMICPATH_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"

#include "dmecomicpoint.h"

class CDmeComicBoundingBox;
class CDmeComicMetaObject;

class CDmeComicPath: public CDmElement
{
	DEFINE_ELEMENT( CDmeComicPath, CDmElement );

public:
	// virtual void OnAttributeChanged( CDmAttribute *pAttribute );
	// virtual void OnAttributeArrayElementAdded( CDmAttribute *pAttribute, int nFirstElem, int nLastElem );
	// virtual void OnAttributeArrayElementRemoved( CDmAttribute *pAttribute, int nFirstElem, int nLastElem );
	virtual void OnElementUnserialized();

	virtual CDmeComicMetaObject *GetParentObject();

	virtual CDmaElementArray< CDmeComicPoint > &GetPoints();
	virtual int GetPointsCount();
	virtual CDmeComicPoint *GetFirstPoint();
	virtual CDmeComicPoint *GetLastPoint();
	virtual CDmeComicPoint *GetNthPoint( int n );


	virtual void SetSelectedPoint( CDmeComicPoint *newValue, ComicCurvePointType_t newCurvePointType = CurvePoint_Normal);
	virtual CDmeComicPoint *GetSelectedPoint( );
	void CDmeComicPath::SetSelectedPointCurveType( ComicCurvePointType_t newCurvePointType );
	virtual ComicCurvePointType_t GetSelectedCurvePointType( );

	virtual void ResetPath( );
	
	virtual CDmeComicPoint *MoveTo( float x, float y );
	virtual CDmeComicPoint *LineTo( float x, float y );
	virtual CDmeComicPoint *CurveTo( float x1, float y1, float x2, float y2, float x3, float y3 );

	virtual void SetClosePath(bool newValue );
	virtual bool GetClosePath();

	virtual void CreateRectangle( float x1, float y1, float x2, float y2, bool forceUpdate );
	virtual void SetRectangle( float x1, float y1, float x2, float y2, bool forceUpdate );
	virtual bool IsRectangle();

	virtual bool CanRemovePoint( CDmeComicPoint *point );
	virtual void RemovePoint( CDmeComicPoint *point, ComicCurvePointType_t pointType );

	CDmeComicPoint *CDmeComicPath::FindNearestPoint( CDmeComicPoint *point );
	CDmeComicPoint *CDmeComicPath::FindNearestPoint( float x, float y);

	CDmeComicPoint *CDmeComicPath::GetPointBeforePoint( CDmeComicPoint *aPoint );
	CDmeComicPoint *CDmeComicPath::GetPointAfterPoint( CDmeComicPoint *aPoint );

	virtual void InsertPointAt( CDmeComicPoint *newPoint, float x, float y, CDmeComicPoint *selectedPoint = NULL, bool shouldInsertBetweenNearest = true );
	virtual void InsertLineToAt( float x, float y, CDmeComicPoint *selectedPoint = NULL, bool shouldInsertBetweenNearest = true );
	virtual void InsertCurveToAt( float x, float y , CDmeComicPoint *selectedPoint = NULL, bool shouldInsertBetweenNearest = true );

	virtual void ChangePointToType( CDmeComicPoint *aPoint, ComicPointType_t newPointType );
	virtual void ChangePointToTailPoint( CDmeComicPoint *aPoint, bool isTailPoint );

	// BOUNDING BOX
	CDmeComicBoundingBox *GetBoundingBox();
	void CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints = false );

	CDmeComicPoint *GetUpperLeftPoint();
	CDmeComicPoint *GetLowerRightPoint();
	float GetWidth();
	float GetHeight();
	CDmeComicPoint *GetOriginPoint();

	CDmeComicPoint *GetCenterPoint();
	CDmeComicPoint *GetTailPoint();

	virtual void MovePathBy( float moveX, float moveY, bool isTailFixed, bool forceUpdate );
	virtual void MovePointBy( CDmeComicPoint *aPoint, ComicCurvePointType_t aPointType, float deltaX, float deltaY, bool controlIsDown );

	virtual void ResizePathByDeltaPercentageXYOnOrigin( float deltaX, float deltaY, float originX, float originY, bool forceUpdate );
	
	virtual void StoreUndoValues();
	virtual void CopyPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector );
	virtual void CopyUndoPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector );
	virtual void ReplacePathWithPointsFromVector( CUtlVector< CDmeComicPoint *> &vector );
	
protected:

private:
	CDmaElementArray< CDmeComicPoint > m_ComicPoints;
	CDmaVar < bool > m_bClosePath;
	CDmaVar < bool > m_bIsRectangle;
	CDmaElement <CDmeComicBoundingBox > m_BoundingBox;

	// transient
	CDmeComicPoint *m_SelectedComicPoint;
	ComicCurvePointType_t m_SelectedComicCurvePointType;

	CUtlVector< CDmeComicPoint *> m_UndoComicPoints;
};


#endif // DMECOMICPATH_H