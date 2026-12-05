//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICTAIL_H
#define DMECOMICTAIL_H

#ifdef _WIN32
#pragma once
#endif

#include "dmecomicmetaobject.h"


class CDmeComicTail : public CDmeComicMetaObject
{
	DEFINE_ELEMENT( CDmeComicTail, CDmeComicMetaObject );

public:
	virtual CDmeComicMetaObject *GetParentObject();
	virtual bool HasParentObject();

	virtual CDmeComicPath* GetPath();
	virtual void ConstructPath( float centerX, float centerY, float tailX, float tailY );
	virtual void SetShouldConstructPath( bool newValue );

	virtual void AddDeltaToCenterLeftDistance( float delta );
	virtual void AddDeltaToCenterRightDistance( float delta );

	void PaintFrameToCairoContext( CCairoContext *context , 
		float frameWidth,
		Color frameColor,
		bool drawToScreen, 
		bool isDragging );
	void PaintBackgroundToCairoContext( CCairoContext *context,
		Color backgroundColor,
		bool drawToScreen, 
		bool isDragging );



	virtual void PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );

	virtual void CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints = false );

	virtual CDmeComicPoint *GetCenterPoint();
	virtual CDmeComicPoint *GetTailPoint();
	virtual CDmeComicPoint *GetTailCenterControlLeftPoint();
	virtual CDmeComicPoint *GetTailCenterControlRightPoint();


protected:
	
private:
	CDmaVar < float > m_flCenterLeftDistance;
	CDmaVar < float > m_flCenterRightDistance;

	float m_flLastCenterX;
	float m_flLastCenterY;
	float m_flLastTailX;
	float m_flLastTailY;
	bool m_bShouldConstructPath;
};


#endif // DMECOMICTAIL_H