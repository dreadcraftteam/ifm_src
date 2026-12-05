//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICSELECTIONBOX_H
#define COMICSELECTIONBOX_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmehandle.h"
#include "datamodel/dmattributevar.h"
#include "comicmodes.h"


class CDmeComicPoint;
class CDmeComicPath;
class CCairoContext;
class CDmeComicMetaObject;
class CDmeComicTail;

class CDmeComicSelectionBox : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicSelectionBox, CDmElement );

public:
	virtual CDmeComicPath *GetPath();
	
	virtual void CalculateSelectionBox( 
		CUtlVector< CDmeComicMetaObject *> *selectedObjects, 
		bool resetSelectionWidthsAndHeights );

	virtual void SetRectangle( float x0, float y0, float x1, float y1);

	virtual bool IsScaledXYInsideBox( float scaledX, float scaledY );

	virtual DragMode_t GetDragModeForScaledXY( float scaledX, float scaledY, float knobWidth );

	virtual void CalculateDragOriginAndPercentage( DragMode_t dragMode, 
		float scaledDeltaX, float scaledDeltaY, 
		float *originX, float *originY, 
		float *widthPercentage, float *heightPercentage );
	virtual void ResetResizingWidthAndHeight( );

	virtual void MoveSelectedPointBy( float moveX, float moveY, bool isControlDown, bool shouldStoreUndo = false );

	virtual void PaintToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );

protected:

private:
	CDmaElement< CDmeComicPath > m_Path;

	CDmaElement< CDmeComicPoint > m_UpperLeftPoint;
	CDmaElement< CDmeComicPoint > m_UpperRightPoint;
	CDmaElement< CDmeComicPoint > m_LowerRightPoint;
	CDmaElement< CDmeComicPoint > m_LowerLeftPoint;

	// transient
	float m_flStartResizingWidth;
	float m_flCurrentResizingWidth;
	float m_flLastResizingWidth;
	float m_flStartResizingHeight;
	float m_flCurrentResizingHeight;
	float m_flLastResizingHeight;

};


#endif // COMICSELECTIONBOX_H