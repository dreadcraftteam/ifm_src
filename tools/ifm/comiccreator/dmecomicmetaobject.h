//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICMETAOBJECT_H
#define DMECOMICMETAOBJECT_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"

#include "dmecomicpoint.h"
#include "comicbooklogging.h"

#include "vgui/KeyCode.h"

class CDmeComicPage;
class CDmeComicLayer;
class CCairoContext;
class CDmeComicPath;
class CDmeComicTextBox;
class CDmeComicTail;
class CDmeComicBoundingBox;

class CDmeComicMetaObject : public CDmElement
{
	DEFINE_ELEMENT( CDmeComicMetaObject, CDmElement );

public:
	virtual	void OnAttributeChanged( CDmAttribute *pAttribute );
	virtual void UseOnAttributeChangedNotification( bool newValue, bool notifyOnTrue = false );
	
	// transient
	virtual bool GetIsSelected();
	virtual void SetIsSelected( bool newValue );
	virtual bool GetIsInSingleEditMode();
	virtual void SetIsInSingleEditMode( bool newValue );
	virtual void SetSelectedPath( CDmeComicPath *newValue );
	virtual CDmeComicPath *GetSelectedPath();

	virtual CDmeComicPage *GetPage();
	virtual CDmeComicLayer *GetLayer();

	virtual CDmeComicPath* GetPath();
	// virtual void SetPath( CDmeComicPath *newValue );
	virtual CDmeComicPoint *GetPointUnderXYInPath( CDmeComicPath *path, float scaledX, float scaledY, float scaleFactor, ComicCurvePointType_t *selectedCurvePoint);
	virtual CDmeComicPoint *GetPointUnderXY( float scaledX, float scaledY, float scaleFactor, ComicCurvePointType_t *selectedCurvePoint, CDmeComicPath **selectedPath );

	virtual CDmaColor GetBackgroundColor();
	virtual void SetBackgroundColor( Color newValue );
	virtual bool GetUseBackground();
	virtual void SetUseBackground( bool newValue );
	virtual CDmaColor GetForegroundColor();
	virtual void SetForegroundColor( Color newValue );
	virtual CDmaColor GetFrameColor();
	virtual void SetFrameColor( Color newValue );
	virtual float GetFrameWidth();
	virtual void SetFrameWidth( float newValue );
	virtual bool GetUseFrame();
	virtual void SetUseFrame( bool newValue );
		
	virtual void SetFontFaceName( const char *name );
	virtual const char *GetFontFaceName();
	virtual void SetFontSize( float fontSize );
	virtual void SetFontDelta( float fontDelta );
	virtual float GetFontSize( );

	virtual void CollectPointsIntoVector( CUtlVector< CDmeComicPoint *> &vector, bool onlyTailPoints = false );

	virtual void SetShouldUpdateForBoundingBox( bool shouldUpdate, bool forceUpdate = false );
	virtual void BoundingBoxHasChanged( CDmeComicBoundingBox *changedBoundingBox );
	virtual void UpdateBoundingBoxFromChildren();
	virtual CDmeComicBoundingBox *GetBoundingBox();

	virtual CDmeComicTextBox *GetTextBox();
	virtual void SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex );
	
	virtual CDmaElementArray< CDmeComicTail > *GetTailArray();

	virtual void MoveBoundingBoxTo( float moveX, float moveY , bool isTailFixed = false );
	virtual void MoveBoundingBoxBy( float moveX, float moveY , bool isTailFixed = false, bool forceUpdate = true );
	virtual void MoveSelectedPointBy( float moveX, float moveY, bool isControlDown = false, bool shouldStoreUndo = false );

	virtual void ResizeTextBoxByDeltaPercentageOnCenter( float delta, bool forceUpdate  );
	virtual void ResizeBoundingBoxByDeltaPercentageOnCenter( float delta );
	virtual void ResizeBoundingBoxByDeltaPercentageXYOnOrigin( float deltaX, float deltaY, float originX, float originY,
		bool isShiftDown = false, bool isControlDown = false, bool isAltDown = false,bool forceUpdate = true  );
	virtual void BoundingBoxWasResized( float deltaX1, float deltaY1, float deltaX2, float deltaY2,  bool isShiftDown, bool isControlDown, bool isAltDown );
	
	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );
	virtual void PaintSelectionToCairoContext( CCairoContext *context, float scaleFactor, bool drawToScreen = true, bool isDragging = false );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );

	virtual bool ProcessKeyCodeTyped( vgui::KeyCode code );
	virtual bool ProcessKeyTyped( wchar_t unichar );
	virtual bool ProcessMouseWheeled( int delta, bool isInSingleEditMode );
	virtual bool ProcessMouseMoved( float moveX, float moveY, bool isModifierDown );

	void SetTemplateBaseID( const char *pID );
	const char *GetTemplateBaseID( );

	virtual void StoreUndoValues();

	virtual bool HasParentObject();
	virtual CDmeComicMetaObject *GetParentObject();

protected:

	CDmaElement< CDmeComicPath > m_Path;
	
	CDmaColor m_BackgroundColor;
	CDmaVar < bool > m_UseBackground;
	CDmaColor m_ForegroundColor;
	CDmaColor m_FrameColor;
	CDmaVar < float > m_FrameWidth;
	CDmaVar < bool > m_UseFrame;
	CDmaString m_TemplateBaseID;
	CDmaElement< CDmeComicBoundingBox > m_BoundingBox;

	// transient
	bool m_bOnAttributeChanged;
	bool m_bIsSelected;
	bool m_bIsInSingleEditMode;
	CDmeComicPath *m_SelectedPath;

	
private:

};


#endif // DMECOMICMETAOBJECT_H