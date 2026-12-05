//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICTEXTBOX_H
#define COMICTEXTBOX_H

#ifdef _WIN32
#pragma once
#endif

#include "dmecomicmetaobject.h"
#include "vgui/mousecode.h"

class CDmeComicTextChar;
class CCairoPangoLayout;
class CDmeComicTextStyle;

#define NoSelectionIndex -1

class CDmeComicTextBox : public CDmeComicMetaObject 
{
	DEFINE_ELEMENT( CDmeComicTextBox, CDmeComicMetaObject );

public:
	virtual void OnAttributeChanged( CDmAttribute *pAttribute );
	virtual void OnElementUnserialized();

	virtual CDmeComicMetaObject *GetParentObject();
	virtual bool HasParentObject();

	virtual void SetSelectedPath( CDmeComicPath *newValue );
	virtual CDmeComicPath *GetSelectedPath();

	virtual void SetVerticalAlignment( int verticalAlignment );
	virtual int GetVerticalAlignment();
	virtual void SetHorizontalAlignment( int horizontalAlignment );
	virtual int GetHorizontalAlignment();

	virtual CCairoPangoLayout *GetCairoPangoLayout();

	virtual void ResetText( );
	virtual int GetTextLength();

	virtual void MarkupStringWithStyle( CUtlString& string, CDmeComicTextStyle *style, CUtlString& markupString );
	virtual void UpdateMarkupTextOfPangoLayout();

	CCairoContext *EnsureCairoPangoLayout( CCairoContext *context );
	void PaintPangoLayoutToCairoContext( CCairoContext *context , 
		float scaleFactor, 
		bool drawToScreen ,
		bool isDragging,
		bool drawSelected);
	void PaintBoundingBoxToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, Color *color );

	virtual void PaintToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging );
	virtual void PaintPangoTextSelection( CCairoContext *context );

	void SetTextCursorIndex( int newIndex );
	int GetTextCursorIndex( );

	virtual void InsertUnicodeString( wchar_t *pUnicodeString );
	virtual void InsertWCHARInTextFromTyping( wchar_t unichar );
	virtual bool ProcessKeyCodeTyped( vgui::KeyCode code );

	virtual bool ProcessKeyTyped( wchar_t unichar );
	
	virtual bool ProcessMousePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown );
	virtual bool ProcessMouseDoublePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown );
	virtual bool ProcessMouseTriplePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown );

	virtual int GetPangoIndexForTextIndex( int textIndex );
	virtual int GetTextIndexForPangoIndex( int pangoIndex );
	virtual int GetLineForTextIndex( int textIndex );
	virtual int GetTextIndexForLineRelativeToTextIndex( int textIndex, bool isAbove );
	virtual int GetTotalLineCount();
	virtual void GetTextIndicesOfLine( int line, int *textStart, int *textEnd );

	virtual int GetIndexForPosition( float scaledX, float scaledY );
	virtual void SetCurrentTextStyleAccordingToTextCursorIndex();
	virtual void SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex, bool ensureTextCursorAtBeginOrEnd = true );
	virtual int GetTextSelectionStartIndex();
	virtual int GetTextSelectionEndIndex();
	virtual int GetTextSelectionLength();
	virtual bool HasTextSelection();
	virtual void DeleteTextSelection();

	virtual void OnMoveCharacterLeft();
	virtual void OnMoveCharacterRight();
	virtual void OnMoveLineUp();
	virtual void OnMoveLineDown();
	virtual void OnMoveLineBeginningUp();
	virtual void OnMoveLineBeginningDown();
	virtual void OnSelectLineBeginningUp();
	virtual void OnSelectLineBeginningDown();

	virtual void OnBackspace();
	virtual void OnDelete();
	virtual void OnMoveToBegin();
	virtual void OnMoveToEnd();
	
	virtual void OnSelectCharacterLeft();
	virtual void OnSelectCharacterRight();

	virtual void FindWordBoundaryBackwardFromIndex( int index, int *wordIndex, bool *isAtStart);
	virtual void FindWordBoundaryForwardFromIndex( int index, int *wordIndex, bool *isAtEnd );

	virtual void OnMoveWordLeft();
	virtual void OnMoveWordRight();
	virtual void OnSelectWordLeft();
	virtual void OnSelectWordRight();
	virtual void OnSelectAllWordsBefore();
	virtual void OnSelectAllWordsAfter();
	virtual void OnSelectLineUp();
	virtual void OnSelectLineDown();

	virtual void OnSelectAll();
	virtual void OnToggleSelectedTextBold();
	virtual void OnToggleSelectedTextItalic();
	virtual void OnShiftEnter();

	virtual void SetFontDeltaFromStartToEnd( float delta, int startIndex, int endIndex );
	virtual void OnSetFontFaceName( const char *name );
	virtual const char *GetFontFaceName();
	virtual void OnSetFontSize( float size );
	virtual void OnSetFontDelta( float delta );
	virtual float GetFontSize();
	virtual void OnSetForegroundColor( Color color );

	virtual void OnCut();
	virtual void OnCopy();
	virtual void OnPaste();

	virtual void OnSetHorizontalAlignment( int alignment );
	virtual void OnSetVerticalAlignment( int alignment );

	virtual bool IsCursorAtBegin();
	virtual bool IsCursorAtEnd();
	virtual bool IsCursorInFirstLine();
	virtual bool IsCursorInLastLine();

	virtual void RemoveTextCharFromUndo( CDmeComicTextChar *pTextChar );
	virtual void InsertTextCharFromRedo( CDmeComicTextChar *pTextChar, int nInsertionIndex );

	virtual void FixPointsFromUndoPathHack();

private:
	void UpdatePangoLayoutWithCurrentStyle();

	CDmaVar < int > m_VerticalAlignment;
	CDmaVar < int > m_HorizontalAlignment;
	CDmaVar < int > m_WrapMode;
	CDmaVar < float > m_Indent;
	CDmaVar < float > m_Spacing;

	CDmaElementArray< CDmeComicTextChar > m_TextCharArray;

	// transient
	CCairoPangoLayout *m_CairoPangoLayout;

	int m_nTextCursorIndex;
	int m_nSelectionStartIndex;
	int m_nSelectionEndIndex;

	bool m_bIsDuringUndo;
};


#endif // COMICTEXTBOX_H