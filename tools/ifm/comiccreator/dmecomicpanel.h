//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICPANEL_H
#define DMECOMICPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include "dmecomicmetaobject.h"
#include "movieobjects/dmeclip.h"

#define LIBCAIRO_EXPORTS
#include <cairo.h>
#include <cairo-win32.h>

class CCairoContext;
class CDmeFilmClip;
class CDmeComicLayer;
class CDmeComicPage;

class CDmeComicPanel : public CDmeComicMetaObject
{
	DEFINE_ELEMENT( CDmeComicPanel, CDmeComicMetaObject );

public:
	virtual void OnElementUnserialized();
	virtual void Resolve();
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );
	
	virtual void ShotHasChanged();
	virtual void PathHasChanged();
	virtual void RenderingHasChanged();

	// virtual CDmeComicLayer *GetLayer();
	virtual CDmeComicPage *GetPage();

	virtual CDmeFilmClip *GetShot();
	virtual void SetShot( CDmeFilmClip *newValue );
	
	virtual DmeTime_t GetLocalShotTime();
	virtual void SetLocalShotTime( DmeTime_t newValue );
	virtual bool IsPanelAtGlobalShotTime( DmeTime_t aGlobalTime );
	virtual DmeTime_t GetGlobalShotTime();
	virtual void SetGlobalShotTime( DmeTime_t newValue );
	virtual void AssignCopyOfShot( CDmeFilmClip *aShot, DmeTime_t globalTimeInShot, bool shouldRender = true, bool jumpAndSelectToNewShot = true );
	virtual void RemoveShotFromPanel( );

	virtual void SetCenterXY( float newX, float newY );
	virtual void SetZoomFactor( float newFactor );

	virtual float GetZoomFactor();
	virtual float GetFieldOfViewFactor();
	virtual void SetFieldOfViewOfShot( float newValue, bool shouldRender = true );
	virtual float GetFieldOfViewOfShot();

	virtual void GetPanelCutout( float *x, float *y, float *w, float *h );
  
	virtual void PaintUnknownBorder( CCairoContext *context , float scaleFactor, float frameInset, bool shotIsMissing );

	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );
	virtual void PaintSelectionToCairoContext (CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging = false );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging = false );

	virtual void ExportLowResPNG( const char *filename );

	virtual void UpdateParametersForCropping( float deltaX1, float deltaY1, float deltaX2, float deltaY2 );
	virtual void UpdateParametersForResizing( float deltaX1, float deltaY1, float deltaX2, float deltaY2 );
	virtual void BoundingBoxWasResized( float deltaX1, float deltaY1, float deltaX2, float deltaY2, bool isShiftDown, bool isControlDown, bool isAltDown );

	virtual void ResetFOVValue();

	virtual void SplitPanelMByN( int columns, int rows );
	virtual void SplitPanel( float x, float y, bool isVertical );

	virtual bool ProcessMouseWheeled( int delta, bool isInSingleEditMode );
	virtual bool ProcessMouseMoved( float moveX, float moveY, bool isModifierDown );

	virtual void StoreUndoValues();
	virtual void GetDataForUndoResizeBoundingBox( float *oldFieldOfView, float *newFieldOfView,
		float *oldZoomFactor, float *newZoomFactor,
		float *oldCenterX, float *newCenterX,
		float *oldCenterY, float *newCenterY);

protected:
	static CCairoContext *GetUnknownRenderBorderCairoContext();
	static CCairoContext *GetUnknownShotBorderCairoContext();

private:
	CDmaElement< CDmeFilmClip > m_Shot;
	CDmaTime m_LocalShotTime;
	
	CDmaVar < float > m_flFieldOfView;
	CDmaVar < float > m_flZoomFactor;

	CDmaVar < float > m_flCenterX;
	CDmaVar < float > m_flCenterY;

	// transient
	bool m_bShotHasChanged;
	bool m_bPathHasChanged;

	float m_flUndoFieldOfView;
	float m_flUndoZoomFactor;
	float m_flUndoCenterX;
	float m_flUndoCenterY;
};


#endif // DMECOMICPANEL_H