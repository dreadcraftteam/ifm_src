//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICUNDOELEMENTS_H
#define COMICUNDOELEMENTS_H

#ifdef _WIN32
#pragma once
#endif


#include "datamodel/idatamodel.h"
#include "utlmap.h"
#include "comicmodes.h"
#include "dmecomicpanel.h"

class CComicPageView;
class CDmeComicMetaObject;
class CDmeComicTextBox;
class CDmeComicTextChar;

//=============================================================================

class CUndoMoveBoundingBox : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoMoveBoundingBox( CComicPageView *pageView, CUtlVector< CDmeComicMetaObject *> &selectedObjects, 
		int oldCursorX, int oldCursorY, int newCursorX, int newCursorY, bool isTailFixed ); 
	~CUndoMoveBoundingBox();

	virtual void Undo();
	virtual void Redo();

private:
	void MoveSelectedObjects( bool isRedo );

	int m_nOldCursorX;
	int m_nOldCursorY;
	int m_nNewCursorX;
	int m_nNewCursorY;
	bool m_bIsTailFixed;
	CUtlVector< CDmeComicMetaObject *> m_SelectedObjects;
	CComicPageView *m_pPageView;
};

//=============================================================================

class CUndoResizeData
{
public:
	CUndoResizeData()
	{
	};

	CUndoResizeData( CDmeComicPanel *pPanel) 
	{
		pPanel->GetDataForUndoResizeBoundingBox(
			&m_flUndoFieldOfView,
			&m_flRedoFieldOfView,
			&m_flUndoZoomFactor,
			&m_flRedoZoomFactor,
			&m_flUndoCenterX,
			&m_flRedoCenterX,
			&m_flUndoCenterY,
			&m_flRedoCenterY
			);
	};



	float m_flUndoFieldOfView;
	float m_flRedoFieldOfView;
	float m_flUndoZoomFactor;
	float m_flRedoZoomFactor;
	float m_flUndoCenterX;
	float m_flRedoCenterX;
	float m_flUndoCenterY;
	float m_flRedoCenterY;

private:

};

class CUndoResizeBoundingBox : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoResizeBoundingBox(  CComicPageView *pageView, 
		CUtlVector< CDmeComicMetaObject *> &selectedObjects, 
		float originX, float originY,
		float widthPercentage, float heightPercentage,
		bool m_bShiftWasDownOnDraggingStart,
		bool m_bControlWasDownOnDraggingStart,
		bool m_bAltWasDownOnDraggingStart );
	~CUndoResizeBoundingBox();

	  virtual void Undo();
	  virtual void Redo();

private:
	void ResizeSelectedObjects( bool isRedo );

	float m_flOriginX;
	float m_flOriginY;
	float m_flWidthPercentage;
	float m_flHeightPercentage;
	bool m_bAltWasDownOnDrasggingStart;
	bool m_bControlWasDownOnDraggingStart;
	bool m_bShiftWasDownOnDraggingStart;

	CUtlVector< CDmeComicMetaObject *> m_SelectedObjects;
	CComicPageView *m_pPageView;

	CUtlMap < CDmeComicPanel *, CUndoResizeData > m_PanelResizeLookup;
};

//=============================================================================

class CUndoPathOutlineManipulation : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoPathOutlineManipulation( CDmeComicMetaObject *object );
	~CUndoPathOutlineManipulation();

	virtual void Undo();
	virtual void Redo();

private:
	CDmeComicMetaObject *m_pObject;

	CUtlVector< CDmeComicPoint *> m_UndoOutlinePoints;
	CUtlVector< CDmeComicPoint *> m_RedoOutlinePoints;

	bool m_bHasTextboxPoints;
	CUtlVector< CDmeComicPoint *> m_UndoTextboxPoints;
	CUtlVector< CDmeComicPoint *> m_RedoTextboxPoints;

};

//=============================================================================

class CUndoMoveSinglePoint : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoMoveSinglePoint( CDmeComicPoint *point, float startX, float startY );
	~CUndoMoveSinglePoint();

	virtual void Undo();
	virtual void Redo();

private:
	CDmeComicPoint *m_pPoint;
	
	float m_flUndoX;
	float m_flUndoY;
	float m_flRedoX;
	float m_flRedoY;

};

//=============================================================================

class CUndoInsertWCHARFromTyping : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoInsertWCHARFromTyping( CDmeComicTextBox *pTextBox, int nInsertionIndex, CDmeComicTextChar *pTextChar );
	~CUndoInsertWCHARFromTyping();

	virtual void Undo();
	virtual void Redo();

private:
	CDmeComicTextBox *m_pTextBox;
	int m_nInsertionIndex;
	CDmeComicTextChar *m_pTextChar;
};


//=============================================================================

/*
class CUndoObjectSelection : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoObjectSelection( CComicPageView *pageView, 
		CUtlVector< CDmeComicMetaObject *> &oldSelectedObjects,
		CUtlVector< CDmeComicMetaObject *> &newSelectedObjects
		);

	virtual void Undo();
	virtual void Redo();

private:
	CUtlVector< CDmeComicMetaObject *> m_OldSelectedObjects;
	CUtlVector< CDmeComicMetaObject *> m_NewSelectedObjects;
	CComicPageView *m_pPageView;
};

*/

//=============================================================================

/*
class CUndoTextSelection : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoTextSelection( CDmeComicTextBox *textbox, 
		int oldSelectionStart, int oldSelectionEnd, int newSelectionStart, int newSelectionEnd );

	virtual void Undo();
	virtual void Redo();

private:
	CDmeComicTextBox *m_pTextBox;
	int m_nOldSelectionStart;
	int m_nOldSelectionEnd;
	int m_nNewSelectionStart;
	int m_nNewSelectionEnd;
};
*/

#endif // COMICUNDOELEMENTS_H