//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICPAGEVIEW_H
#define COMICPAGEVIEW_H

#ifdef _WIN32
#pragma once
#endif

#define LIBCAIRO_EXPORTS
#include <cairo-win32.h>

#include "cairoview.h"
#include "dmecomicpoint.h"
#include "comicmodes.h"
#include "comicbookcontroller.h"
#include "CameraHelper.h"
#include "comicviewportarea.h"
#include "comicalignment.h"
#include "comicbookdefines.h"

class CDmeComicPage;
class CDmeComicBalloon;
class CDmeComicPanel;
class CMovieDoc;
class CDmeComicMetaObject;
class CDmeFilmClip;
class CDmeComicSelectionBox;
// class CComicViewPortArea;
class CDmeCamera;
class C3DCameraTool;
class CDmeComicTextBox;
class CComicSelectContentForPanelDialog;

enum AlignMode_t 
{
	AlignMode_LeftEdges, 
	AlignMode_RightEdges,
	AlignMode_TopEdges,
	AlignMode_BottomEdges,
	AlignMode_VerticalCenters,
	AlignMode_HorizontalCenters
};

class CComicPageView : public CCairoView
{
	DECLARE_CLASS_SIMPLE( CComicPageView, CCairoView );

public:

	CComicPageView( vgui::Panel *parent, const char *panelName );
	CComicPageView( vgui::Panel *parent, const char *panelName, int backendTextureWidth, int backendTextureHeight ); 

	~CComicPageView();

	virtual CDmeComicPage *GetPage();
	virtual CCairoContext *GetCairoContext();
	virtual void SetViewPortArea( CComicViewPortArea *pViewPortArea );

	virtual void OnThink();
	virtual void OnTick();
	virtual void OnSetFocus();

	virtual void HandleMousePressed( vgui::MouseCode code, bool mousePressedInView, int cursorX, int cursorY);
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMouseTriplePressed( vgui::MouseCode code );
	virtual void OnCursorEntered();
	virtual void OnCursorExited();
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseCaptureLost();
	virtual void OnMouseWheeled( int delta );
	virtual void OnOpenContextMenu();
	virtual void OnOpenNewElementMenu();

	virtual void OnKeyCodeTyped( vgui::KeyCode code );
	virtual void OnKeyTyped( wchar_t unichar );
	virtual void OnKeyCodePressed ( vgui::KeyCode code );
	virtual void OnKeyCodeReleased( vgui::KeyCode code );

	
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );
	
	virtual void ResetLastDrawnComicPage();

	virtual void CanSelectPanelsAndBalloons( bool *canSelectPanels, bool *canSelectBalloons );
	virtual void UpdateSelectionAccordingToLayoutModes();
	virtual void HandleSelectionOfObject( CDmeComicMetaObject *anObject, bool respectModifiers, bool isRightMouseClick = false );
	virtual void DeselectAllSelectedObjects( bool withRedraw = false,bool messageSelectionHasChanged = true  );

	virtual void SetSelectedObject( CDmeComicMetaObject *object );
	virtual void SetSelectedObjects( CUtlVector< CDmeComicMetaObject *> &listOfObjects );
	
	virtual void OrderObjectsBasedOnLayer( CUtlVector< CDmeComicMetaObject * >& selectedObjects, CUtlVector< CDmeComicMetaObject * >& orderedList );
	virtual CUtlVector< CDmeComicMetaObject *> *GetSelectedObjects();

	virtual bool HasSelectedObjects();
	virtual bool IsEmptySelection();
	virtual bool IsSingleSelection();
	virtual bool IsMultipleSelection();
	virtual void SelectionHasChanged( bool needsRedraw = false );
	virtual void RemoveObjectsWithoutLayerFromSelection();

	virtual bool IsInSingleEditSelectionMode();
	virtual void ResetSingleEditSelection();
	virtual void SetSingleEditSelectedObject( CDmeComicMetaObject* newValue );
	virtual CDmeComicMetaObject *GetSingleEditSelectedObject();
	virtual bool HasSelectedPoint();
	virtual CDmeComicPoint *GetSelectedPoint();
	virtual ComicCurvePointType_t GetSelectedPointCurveType();

	// Necessary to make the CameraHelper work ...
	virtual vgui::HCursor GetCursor();
	virtual bool ShouldUseCameraHelper();
	virtual void ClearOrtho() { m_ViewPortArea->ClearOrthoCamera(); }
	virtual CViewPortArea *GetArea() { return m_ViewPortArea; }
	virtual bool IsOrtho() { return m_ViewPortArea->IsOrtho(); }
	virtual CDmeCamera *GetWorkCamera() { return m_ViewPortArea->GetWorkCamera(); }
	virtual void SetOrthoCamera() { m_ViewPortArea->SetOrthoCamera(); }

	// XXX extremly dirty Shortcut for sfm_ortho_zoomfactor
	virtual float GetOrthoZoomFactor() { return 1.0; }
	// XXX extremely dirty Shortcut for lasso
	virtual	bool IsLassoSelecting() { return false; }

	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );
	virtual bool IsPaintToTextureNecessary( int currentWidth, int currentHeight );
	virtual void Paint();
	virtual float GetScaleFactor( );
	virtual float GetScaledKnobWidth();

	virtual void ViewToPageXY( int x, int y, float *pageX, float *pageY ) ;

	// experimental
	CDmeComicPoint *GetPointForScaledXY( float scaledX, float scaledY, float knobWidth, 
		bool searchPanelLayer, bool searchBalloonLayer, bool onlyTailPoints );


protected:
	virtual void CommonInit();

	virtual void HandlePotentialStillOpenContextMenu();
	virtual void ResetContextMenu();
	virtual void UpdateContextMenuWithMode( ComicEditorMode_t currentMode );
	virtual void UpdateSingleEditContextMenuWithMode( ComicEditorMode_t currentMode );
	virtual void UpdateContextMenuWhenNoContentYet();

	virtual void BeginDragging( int x, int y );
	virtual void FinalizeDragging();

	virtual void HandleTextCursorMovedByViewXY( int x, int y, bool needsRedraw );
	virtual void HandleCursorMovedByViewXYNormalSelection( int x, int y, bool needsRedraw, DragMode_t localDragMode = DragMode_Unspecified );
	virtual void HandleCursorMovedByViewXYSingleEditSelection( int x, int y, bool needsRedraw );
	virtual void HandleCursorMovedByViewXYMoveSinglePoint( int x, int y, bool needsRedraw );
	virtual void HandleCursorMovedDuringDraggingToViewXY( int x, int y );
	
	virtual void HandleDropColorOnPageView( Color droppedColor, CDmeComicMetaObject *hitObject);
	virtual void HandleDropFilmClipOnPageView( CDmeFilmClip *droppedFilmClip, CDmeComicMetaObject *hitObject, float x, float y );
	virtual void HandleDropComicBalloonOnPageView( CDmeComicBalloon *droppedObject,	CDmeComicMetaObject *hitObject,	float x, float y ); 
	virtual void HandleDropComicPanelOnPageView( CDmeComicPanel *droppedObject,	CDmeComicMetaObject *hitObject, float x, float y ); 

	virtual void HandleDropKeyValuesListOnPageView( CUtlVector< KeyValues * >& keyValuesList, 
		CDmeComicMetaObject *hitObject, float scaledX = UNKNOWN_COORDINATE, float scaledY = UNKNOWN_COORDINATE, bool needsToCopyBeforePasting = true);

	// Actions
	MESSAGE_FUNC( OnCreateComic, "CreateComic" );

	MESSAGE_FUNC( OnEscape, "Escape" );
	MESSAGE_FUNC( OnEnter, "Enter" );

	MESSAGE_FUNC( OnDelete, "Delete" );
	MESSAGE_FUNC( OnSelectAll, "OnSelectAll" );

	MESSAGE_FUNC( OnCut, "Cut" );
	MESSAGE_FUNC( OnCopy, "Copy" );
	virtual void OnPasteAt( float scaledX = UNKNOWN_COORDINATE, float scaledY = UNKNOWN_COORDINATE);
	MESSAGE_FUNC( OnPaste, "Paste" );

	MESSAGE_FUNC( OnBringToFront, "BringToFront" );
	MESSAGE_FUNC( OnSendToBack, "SendToBack" );

	MESSAGE_FUNC( OnAlignLeftEdges, "AlignLeftEdges" );
	MESSAGE_FUNC( OnAlignRightEdges, "AlignRightEdges" );
	MESSAGE_FUNC( OnAlignTopEdges, "AlignTopEdges" );
	MESSAGE_FUNC( OnAlignBottomEdges, "AlignBottomEdges" );
	MESSAGE_FUNC( OnAlignVerticalCenters, "AlignVerticalCenters" );
	MESSAGE_FUNC( OnAlignHorizontalCenters, "AlignHorizontalCenters" );
	MESSAGE_FUNC( OnMakeCenteredRow, "MakeCenteredRow" );
	MESSAGE_FUNC( OnMakeCenteredColumn, "MakeCenteredColumn" );
	MESSAGE_FUNC( OnMakeSameWidth, "MakeSameWidth" );
	MESSAGE_FUNC( OnMakeSameHeight, "MakeSameHeight" );
	MESSAGE_FUNC( OnMakeSameSize, "MakeSameSize" );

	MESSAGE_FUNC_PARAMS( OnFileSelected, "FileSelected", params );
	MESSAGE_FUNC( OnExportLowResPNG, "ExportLowResPNG" );
	MESSAGE_FUNC( OnShowPropertiesInMovieMaker, "ShowPropertiesInMovieMaker" );
	MESSAGE_FUNC( OnShowComicSettingsInMovieMaker, "ShowComicSettingsInMovieMaker" );
	MESSAGE_FUNC( OnToggleOverlayVisibility, "ToggleOverlayVisibility" );
	MESSAGE_FUNC_INT( OnToggleOverlayVisibilityRespectMode, "ToggleOverlayVisibilityRespectMode", respectMode );
	
	MESSAGE_FUNC( OnRefreshContentsOfPanel, "RefreshContentsOfPanel" );
	MESSAGE_FUNC( OnGotoTimeInShot, "GotoTimeInShot" );
	MESSAGE_FUNC( OnResetFOVValueOfPanel, "ResetFOVValueOfPanel" );

	MESSAGE_FUNC_PARAMS( OnBalloonShape, "BalloonShape", params );

	MESSAGE_FUNC( OnEnterSingleEditMode, "EnterSingleEditMode" );
	MESSAGE_FUNC( OnSingleEditRemovePoint, "SingleEditRemovePoint" );
	MESSAGE_FUNC( OnSingleEditAddLine, "SingleEditAddLine" );
	MESSAGE_FUNC( OnSingleEditAddCurve, "SingleEditAddCurve" );
	MESSAGE_FUNC( OnSingleEditChangeToLine, "SingleEditChangeToLine" );
	MESSAGE_FUNC( OnSingleEditChangeToCurve, "SingleEditChangeToCurve" );
	MESSAGE_FUNC( OnSingleEditExitSingleEditMode, "SingleEditExitSingleEditMode" );
	MESSAGE_FUNC( OnSingleEditMakeTailPoint, "SingleEditMakeTailPoint" );
	MESSAGE_FUNC( OnSingleEditRemoveTailPoint, "SingleEditRemoveTailPoint" );

	MESSAGE_FUNC( OnSingleEditExperimentalExport, "SingleEditExperimentalExport" );
	MESSAGE_FUNC( OnSingleEditExperimentalImport, "SingleEditExperimentalImport" );

	MESSAGE_FUNC( OnAddNewPanel, "AddNewPanel" );
	MESSAGE_FUNC( OnAddNewBalloon, "AddNewBalloon" );
	MESSAGE_FUNC( OnAddNewElement, "AddNewElement" );
	MESSAGE_FUNC( OnBreakIntoDebugger, "BreakIntoDebugger" );

	MESSAGE_FUNC( OnGoFirstPage, "GoFirstPage" );
	MESSAGE_FUNC( OnGoLastPage, "GoLastPage" );
	MESSAGE_FUNC( OnGoPreviousPage, "GoPreviousPage" );
	MESSAGE_FUNC( OnGoNextPage, "GoNextPage" );
	MESSAGE_FUNC( OnGoSelectedPage, "GoSelectedPage" );
	MESSAGE_FUNC( OnGoVisiblePagesForward, "GoVisiblePagesForward" );
	MESSAGE_FUNC( OnGoVisiblePagesBackward, "GoVisiblePagesBackward" );
	MESSAGE_FUNC( OnAddPageAfterSelectedPage, "AddPageAfterSelectedPage" );

	MESSAGE_FUNC( OnNudgeLeft, "NudgeLeft" );
	MESSAGE_FUNC( OnNudgeRight, "NudgeRight" );
	MESSAGE_FUNC( OnNudgeUp, "NudgeUp" );
	MESSAGE_FUNC( OnNudgeDown, "NudgeDown" );

	MESSAGE_FUNC( OnSelectLeft, "SelectLeft" );
	MESSAGE_FUNC( OnSelectRight, "SelectRight" );
	MESSAGE_FUNC( OnSelectUp, "SelectUp" );
	MESSAGE_FUNC( OnSelectDown, "SelectDown" );
	MESSAGE_FUNC( OnSelectLineUp, "SelectLineUp" );
	MESSAGE_FUNC( OnSelectLineDown, "SelectLineDown" );
	MESSAGE_FUNC( OnMoveLineBeginningUp, "MoveLineBeginningUp" );
	MESSAGE_FUNC( OnMoveLineBeginningDown, "MoveLineBeginningDown" );
	MESSAGE_FUNC( OnSelectLineBeginningUp, "SelectLineBeginningUp" );
	MESSAGE_FUNC( OnSelectLineBeginningDown, "SelectLineBeginningDown" );

	MESSAGE_FUNC( OnSplitPanel, "SplitPanel" );
	MESSAGE_FUNC_INT_INT( OnSplitPanelMByN, "SplitPanelMByN", columns, rows);

	MESSAGE_FUNC( OnMoveWordLeft, "MoveWordLeft" );
	MESSAGE_FUNC( OnMoveWordRight, "MoveWordRight" );
	MESSAGE_FUNC( OnSelectCharacterLeft, "SelectCharacterLeft" );
	MESSAGE_FUNC( OnSelectCharacterRight, "SelectCharacterRight" );
	MESSAGE_FUNC( OnSelectWordLeft, "SelectWordLeft" );
	MESSAGE_FUNC( OnSelectWordRight, "SelectWordRight" );
	MESSAGE_FUNC( OnSelectAllWordsBefore, "SelectAllWordsBefore" );
	MESSAGE_FUNC( OnSelectAllWordsAfter, "SelectAllWordsAfter" );

	MESSAGE_FUNC( OnTab, "Tab" );
	MESSAGE_FUNC( OnShiftEnter, "ShiftEnter" );
	MESSAGE_FUNC( OnControlEnter, "ControlEnter" );

	MESSAGE_FUNC( OnToggleSelectedTextBold, "ToggleSelectedTextBold" );
	MESSAGE_FUNC( OnToggleSelectedTextItalic, "ToggleSelectedTextItalic" );
	MESSAGE_FUNC_FLOAT( OnFontSize, "FontSize", size);
	MESSAGE_FUNC_FLOAT( OnFontDelta, "FontDelta", delta);
	MESSAGE_FUNC_CHARPTR( OnFontFaceName, "FontFaceName", name);
	MESSAGE_FUNC( OnToggleUseBackground, "ToggleUseBackground" );
	MESSAGE_FUNC( OnSetBackgroundColor, "SetBackgroundColor" );
	MESSAGE_FUNC( OnToggleUseFrame, "ToggleUseFrame" );
	MESSAGE_FUNC_FLOAT( OnFrameDelta, "FrameDelta", delta);
	MESSAGE_FUNC_FLOAT( OnFrameSize, "FrameSize", size);
	MESSAGE_FUNC( OnSetFrameColor, "SetFrameColor" );
	MESSAGE_FUNC( OnSetForegroundColor, "SetForegroundColor" );
	
	MESSAGE_FUNC_INT( OnVerticalAlignment, "VerticalAlignment", alignment);
	MESSAGE_FUNC_INT( OnHorizontalAlignment, "HorizontalAlignment", alignment);

	MESSAGE_FUNC( OnGrowSelection, "GrowSelection" );
	MESSAGE_FUNC( OnShrinkSelection, "ShrinkSelection" );

	MESSAGE_FUNC( OnSelectContentForPanel, "SelectContentForPanel" );
	MESSAGE_FUNC_PARAMS( OnAddPanelWithSelectedContent, "AddPanelWithSelectedContent", params  );

	virtual void CursorPositionAndScaledXY( int *cursorX, int *cursorY, float *scaledX, float *scaledY );

	virtual bool IsMouseEventRelatedToStartingMouseEvent( vgui::MouseCode code );
	virtual void HandleMousePressedWithNormalSelection( vgui::MouseCode code, bool mousePressedInView, int cursorX, int cursorY, float scaledX, float scaledY );
	virtual void HandleMousePressedInSingleEditSelectionMode( vgui::MouseCode code, bool mousePressedInView, int cursorX, int cursorY, float scaledX, float scaledY );

	CUtlVector< CDmeComicMetaObject *> m_SelectedObjects;
	CDmeComicMetaObject *m_SingleEditSelectedObject;

private:
	// Arrow moving is implemented by OnKeyTyped
	KEYBINDING_FUNC_NODECLARE( cc_esc, KEY_ESCAPE, 0, OnEscape, "", 0 );

	KEYBINDING_FUNC( undo, KEY_Z, vgui::MODIFIER_CONTROL, OnUndo, "#undo_help", 0 );
	KEYBINDING_FUNC( redo, KEY_Z, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnRedo, "#redo_help", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_enter, KEY_ENTER, 0, OnEnter, "", 0);
	KEYBINDING_FUNC_NODECLARE( cc_shiftenter, KEY_ENTER, vgui::MODIFIER_SHIFT, OnShiftEnter, "", 0);
	KEYBINDING_FUNC_NODECLARE( cc_controlenter, KEY_ENTER, vgui::MODIFIER_CONTROL, OnControlEnter, "", 0);
	
	KEYBINDING_FUNC_NODECLARE( cc_tab, KEY_TAB, 0, OnTab, "", 0);
	KEYBINDING_FUNC_NODECLARE( cc_delete, KEY_DELETE, 0 , OnDelete, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_cut, KEY_X, vgui::MODIFIER_CONTROL, OnCut, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_copy,	KEY_C, vgui::MODIFIER_CONTROL, OnCopy, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_paste,	KEY_V, vgui::MODIFIER_CONTROL, OnPaste,	"", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectall, KEY_A, vgui::MODIFIER_CONTROL, OnSelectAll, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_gototimeinshot, KEY_G, vgui::MODIFIER_CONTROL, OnGotoTimeInShot, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_addnewpanel, KEY_P, vgui::MODIFIER_CONTROL, OnAddNewPanel, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_splitpanel_horizontal, KEY_B, 0, OnSplitPanel, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_addnewballoon, KEY_B, vgui::MODIFIER_CONTROL, OnAddNewBalloon, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_splitpanel_vertical, KEY_B, vgui::MODIFIER_SHIFT, OnSplitPanel, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_toggleselectedtextitalic, KEY_I, vgui::MODIFIER_CONTROL, OnToggleSelectedTextItalic, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_entersingleselectmode, KEY_E, 0, OnEnterSingleEditMode, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_toggleeditoroverlayvisibility, KEY_H, 0, OnToggleOverlayVisibility, "", 0 );
	KEYBINDING_ADDBINDING( cc_toggleeditoroverlayvisibility, KEY_H, vgui::MODIFIER_CONTROL);

	KEYBINDING_FUNC_NODECLARE( cc_addnewelement, KEY_INSERT, 0, OnAddNewElement, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_addnewpage, KEY_INSERT, vgui::MODIFIER_CONTROL, OnAddPageAfterSelectedPage, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_space, KEY_SPACE, 0, OnGoNextPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_backspace, KEY_BACKSPACE, 0, OnGoPreviousPage, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_pageup, KEY_PAGEUP, 0, OnGoVisiblePagesBackward, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_pagedown, KEY_PAGEDOWN, 0, OnGoVisiblePagesForward, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_selectup, KEY_UP, 0, OnSelectUp, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_movelinebeginningup, KEY_UP, vgui::MODIFIER_CONTROL, OnMoveLineBeginningUp, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectlineup, KEY_UP, vgui::MODIFIER_SHIFT, OnSelectLineUp, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectlinebeginningup, KEY_UP, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnSelectLineBeginningUp, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_nudgeup, KEY_UP, vgui::MODIFIER_ALT, OnNudgeUp, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_selectdown, KEY_DOWN, 0, OnSelectDown, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_movelinebeginningdown, KEY_DOWN, vgui::MODIFIER_CONTROL, OnMoveLineBeginningDown, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectlinedown, KEY_DOWN, vgui::MODIFIER_SHIFT, OnSelectLineDown, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectlinebeginningdown, KEY_DOWN, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnSelectLineBeginningDown, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_nudgedown, KEY_DOWN, vgui::MODIFIER_ALT, OnNudgeDown, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_selectleft, KEY_LEFT, 0, OnSelectLeft, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_movewordleft, KEY_LEFT, vgui::MODIFIER_CONTROL, OnMoveWordLeft, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectcharacterleft, KEY_LEFT, vgui::MODIFIER_SHIFT, OnSelectCharacterLeft, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectwordleft, KEY_LEFT, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnSelectWordLeft, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_nudgeleft, KEY_LEFT, vgui::MODIFIER_ALT, OnNudgeLeft, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_selectright, KEY_RIGHT, 0, OnSelectRight, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_movewordright, KEY_RIGHT, vgui::MODIFIER_CONTROL, OnMoveWordRight, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectcharacterright, KEY_RIGHT, vgui::MODIFIER_SHIFT, OnSelectCharacterRight, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectwordright, KEY_RIGHT, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnSelectWordRight, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_nudgeright, KEY_RIGHT, vgui::MODIFIER_ALT, OnNudgeRight, "", 0 );

	KEYBINDING_FUNC_NODECLARE( cc_home, KEY_HOME, 0, OnGoFirstPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectallwordsbefore, KEY_HOME, vgui::MODIFIER_CONTROL, OnSelectAllWordsBefore, "", 0 );
	KEYBINDING_ADDBINDING( cc_selectallwordsbefore, KEY_HOME, vgui::MODIFIER_SHIFT );

	KEYBINDING_FUNC_NODECLARE( cc_end, KEY_END, 0, OnGoLastPage, "", 0 );
	KEYBINDING_FUNC_NODECLARE( cc_selectallwordsafter, KEY_END, vgui::MODIFIER_CONTROL , OnSelectAllWordsAfter, "", 0 );
	KEYBINDING_ADDBINDING( cc_selectallwordsafter, KEY_END, vgui::MODIFIER_SHIFT );

	KEYBINDING_FUNC_NODECLARE( cc_growselection, KEY_EQUAL, vgui::MODIFIER_CONTROL , OnGrowSelection, "", 0 );
	KEYBINDING_ADDBINDING( cc_growselection, KEY_PAD_PLUS, vgui::MODIFIER_CONTROL);
	KEYBINDING_FUNC_NODECLARE( cc_shrinkselection, KEY_MINUS, vgui::MODIFIER_CONTROL , OnShrinkSelection, "", 0 );
	KEYBINDING_ADDBINDING( cc_shrinkselection, KEY_PAD_MINUS, vgui::MODIFIER_CONTROL);
	
	int GetPixelDistanceForNudging();

	vgui::Menu *CreateFontFaceMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateFontSizeMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateFrameSizeMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateVerticalMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateHorizontalMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateFormatMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode );
	vgui::Menu *CreateEditMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode );
	vgui::Menu *CreateArrangeMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateExportMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreatePanelMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode );
	vgui::Menu *CreateBalloonMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode );
	vgui::Menu *CreateBalloonShapeMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreateSplitMenu( vgui::Menu *parentMenu );
	vgui::Menu *CreatePageMenu( vgui::Menu *parentMenu );

	MESSAGE_FUNC_PARAMS( OnColorPickerPicked, "ColorPickerPicked", params );
	MESSAGE_FUNC_PARAMS( OnColorPickerCancel, "ColorPickerCancel", params );
	MESSAGE_FUNC_PARAMS( OnColorPickerPreview, "ColorPickerPreview", params );

	// Actions
	void AlignSelectedObjectsWithMode( AlignMode_t mode );
	void MakeSelectedObjectsWithSame( bool width, bool height );
	bool PotentiallyMoveFromTextBox( 
		CDmeComicTextBox *objectTextBox,
		TextDirection_t textDirection,
		Cycle_t cycleMode = Cycle );

	// Variables
	CDmeComicPage *m_LastDrawnComicPage;

	bool m_bIsDragging;
	bool m_bIsFirstMoveAfterDragging;
	bool m_bAltWasDownOnDraggingStart;
	bool m_bControlWasDownOnDraggingStart;
	bool m_bShiftWasDownOnDraggingStart;
	bool m_bIsPhotoshopDragging;
	bool m_bDraggingWantsRedraw;
	long m_flLastDraggingRedrawMilliseconds;
	int m_nFirstDraggingX;
	int m_nFirstDraggingY;
	int m_nLastDraggingX;
	int m_nLastDraggingY;
	DragMode_t m_DragMode;

	CDmeComicPoint *m_DragPoint;
	float m_flDragPointStartX;
	float m_flDragPointStartY;
	CDmeComicMetaObject *m_DragPointObject;

	// XXX SLA Use Counted Handle
	// CDmeCountedHandle< CDmeComicSelectionBox > m_hSelectionBox;
	CDmeComicSelectionBox *m_SelectionBox;

	vgui::DHANDLE< vgui::Menu >	m_hContextMenu;

	char m_LastExportLowResPNGFilename[MAX_PATH];

	float m_flLastMousePressedX;
	float m_flLastMousePressedY;
	vgui::MouseCode m_nLastMouseCode;
	bool m_bHandlingMousePressed;

	CComicViewPortArea *m_ViewPortArea;
	CameraHelper< CComicPageView > m_CameraHelper;
	bool m_bIsUsingCameraHelper;

	vgui::DHANDLE< CComicSelectContentForPanelDialog > m_SelectContentForPanelDialog;
};

#endif // COMICPAGEVIEW_H
