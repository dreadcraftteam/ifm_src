//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICBALLON_H
#define DMECOMICBALLON_H

#ifdef _WIN32
#pragma once
#endif

#include "dmecomicmetaobject.h"
#include "dmecomictextbox.h"
#include "dmecomictail.h"

class CCairoContext;

class CDmeComicBalloon : public CDmeComicMetaObject
{
	DEFINE_ELEMENT( CDmeComicBalloon, CDmeComicMetaObject );

public:
	virtual CDmeComicTextBox *GetTextBox();
	virtual bool IsEmpty();

	virtual void SetForegroundColor( Color newValue );
	
	virtual CDmeComicPoint *GetPointUnderXY( float scaledX, float scaledY, float scaleFactor, ComicCurvePointType_t *selectedCurvePoint, CDmeComicPath **selectedPath );
	virtual void MoveSelectedPointBy( float moveX, float moveY, bool isControlDown, bool shouldStoreUndo = false );

	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );
	virtual void PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging = false );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging = false );

	virtual bool ProcessKeyCodeTyped( vgui::KeyCode code );
	virtual bool ProcessKeyTyped( wchar_t unichar );
	virtual bool ProcessMouseWheeled( int delta, bool isInSingleEditMode );

	virtual bool ProcessMousePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown );
	virtual bool ProcessMouseDoublePressed( vgui::MouseCode code,float scaledX, float scaledY, bool isShiftDown );
	virtual bool ProcessMouseTriplePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown );

	virtual int GetTextCursorIndex( );
	virtual int GetIndexForPosition( float scaledX, float scaledY );
	virtual void SetCurrentTextStyleAccordingToTextCursorIndex();
	virtual void SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex, bool ensureTextCursorAtBeginOrEnd = true );
	virtual int GetStartSelectionIndex();
	virtual int GetEndSelectionIndex();

	virtual void SetFontFaceName( const char *name );
	virtual const char *GetFontFaceName();
	virtual void SetFontSize( float fontSize );
	virtual void SetFontDelta( float fontDelta );
	virtual float GetFontSize( );
	
	virtual void SetVerticalAlignment( int alignment );
	virtual int GetVerticalAlignment( );
	virtual void SetHorizontalAlignment( int alignment );
	virtual int GetHorizontalAlignment( );

	virtual void CycleThroughBalloonTemplates();

	void ReplacePointsOfBodyPathWithPath( CDmeComicPath *path );

	virtual CDmaElementArray< CDmeComicTail> *GetTailArray();
	virtual void AddComicTail( CDmeComicTail *aTail );
	virtual bool RemoveComicTail( CDmeComicTail *aTail );
	virtual void RemoveAllComicTails();

protected:
	CDmaElement< CDmeComicTextBox > m_TextBox;
	CDmaElementArray< CDmeComicTail > m_TailArray;

private:



};


#endif // DMECOMICBALLON_H