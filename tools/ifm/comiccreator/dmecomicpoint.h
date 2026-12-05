//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICPOINT_H
#define DMECOMICPOINT_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"

enum ComicPointType_t
{
	MOVE_TO = 10,
	LINE_TO = 20,
	CURVE_TO = 30
};

enum ComicPointTag_t
{
	NormalPoint = 0,
	CenterPoint = 1,
	TailPoint = 2,
	TailCenterControlLeftPoint = 3,
	TailCenterControlRightPoint = 4,
	TailTailControlLeftPoint = 5,
	TailTailControlRightPoint = 6,
	TailBendControlPoint = 7,
	UnimportantPoint = 255
};

enum ComicCurvePointType_t
{
	CurvePoint_Unknown = -1,
	CurvePoint_Normal = 0,
	CurvePoint_1 = 1,
	CurvePoint_2 = 2,
	CurvePoint_3 = 3
};

	
class CDmeComicPath;
class CDmeComicMetaObject;

class CDmeComicPoint: public CDmElement 
{
	DEFINE_ELEMENT( CDmeComicPoint, CDmElement );

public:
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );

	virtual CDmeComicPath *GetParentPath();

	virtual void SetType( int aType );
	virtual int GetType();
	
	virtual void SetTag( int newTag );
	virtual int GetTag( );

	virtual void SetIsTailPoint( bool newValue );
	virtual bool GetIsTailPoint( );
	virtual void SetIsCenterPoint( bool newValue );
	virtual bool GetIsCenterPoint( );

	virtual bool IsMoveTo();
	virtual bool IsLineTo();
	virtual bool IsCurveTo();

	virtual void SetX1Y1( float x, float y );
	virtual float GetX1();
	virtual float GetY1();

	virtual void SetX2Y2( float x, float y );
	virtual float GetX2();
	virtual float GetY2();

	virtual void SetX3Y3( float x, float y );
	virtual float GetX3();
	virtual float GetY3();

	virtual void SetXYXYXY( float x1, float y1, float x2, float y2, float x3, float y3 );

	virtual void SetXY( float x, float y );
	virtual float GetX();
	virtual float GetY();

	virtual void MoveBy( float moveX, float moveY );
	virtual void ResizeBy( float deltaX, float deltaY, float originX, float originY );

	virtual float GetSquareDistanceTo( CDmeComicPoint *otherPoint );
	virtual float GetSquareDistanceTo( float x, float y );

	virtual int GetQuadrantForCenter( float x, float y );

	virtual bool IsScaledXYNearXY( float scaledX, float scaledY, float knobWidth );

	virtual CDmeComicMetaObject *GetParentObject();

protected:
	CDmaVar < float > m_x1;
	CDmaVar < float > m_y1;
	CDmaVar < float > m_x2;
	CDmaVar < float > m_y2;
	CDmaVar < float > m_x3;
	CDmaVar < float > m_y3;

	CDmaVar < int > m_PointType;
	CDmaVar < int > m_nPointTag;
	
	// XXX Obsolete
	CDmaVar < bool > m_bIsTailPoint;
	CDmaVar < bool > m_bIsCenterPoint;

private:


};


#endif // DMECOMICPOINT_H
