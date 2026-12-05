//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICBOUNDINGBOX_H
#define DMECOMICBOUNDINGBOX_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"

class CDmeComicPath;
class CDmeComicMetaObject;

class CDmeComicBoundingBox : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicBoundingBox, CDmElement );
public:

	CDmeComicMetaObject *GetParentObject();
	CDmeComicPath *GetParentPath();

	void SetXYXYFromBoundingBox( CDmeComicBoundingBox *otherBoundingBox );
	void SetXYXY( float minimumX, float minimumY, float maximumX, float maximumY );

	void AddDelta( float deltaX, float deltaY );
	void ResizeByDeltaPercentage( float deltaX, float deltaY, float originX, float originY );

	void GetXYXY( float *minimumX, float *minimumY, float *maximumX, float *maximumY );
	void GetXYWH( float *x, float *y, float *w, float *h );
	
	float GetX();
	float GetY();
	float GetW();
	float GetH();
	float GetX2();
	float GetY2();
	float GetCenterX();
	float GetCenterY();

	void SetNeedsUpdateByDrawing( bool newValue );
	bool NeedsUpdateByDrawing();
	void SetShouldUpdate( bool newValue, bool forceUpdate = false );
	bool ShouldUpdate();

	void Update();

private:
	
	CDmaVar < float > m_flMinimumX;
	CDmaVar < float > m_flMinimumY;
	CDmaVar < float > m_flMaximumX;
	CDmaVar < float > m_flMaximumY;

	bool m_bNeedsUpdateOfBoundingBoxByDrawing;
	bool m_bIsUpdating;
	bool m_bShouldUpdate;
};

#endif // DMECOMICBOUNDINGBOX_H