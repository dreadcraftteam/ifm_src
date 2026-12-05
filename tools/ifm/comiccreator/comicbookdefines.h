//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICBOOKDEFINES_H
#define COMICBOOKDEFINES_H

#define SQRT2 1.414213562
#define COS45 0.7071067812

//=============================================================================

#define UNIMPORTANT_PANELNAME "Unimportant"
#define UNIMPORTANT_ID "UnimportantID"

//=============================================================================

#define COMICEDITORPAGE_MENUID "comiceditorpage"
#define COMICEDITORPAGE_MENUTEXT "#CC_EditorPage_Title"
#define COMICPAGETRANSPORTPAGE_MENUID "comicpagetransportpage"
#define COMICPAGETRANSPORTPAGE_MENUTEXT "#CC_PageTransportPage_Title"
#define COMICTEMPLATESPAGE_MENUID "comictemplatespage"
#define COMICTEMPLATESPAGE_MENUTEXT "#CC_TemplatePage_Title"

// ===========================================================================

#define COMICPAGEVIEW_BACKEND_WIDTH		1920
#define COMICPAGEVIEW_BACKEND_HEIGHT	1920

#define UNKNOWN_COORDINATE -1.0

#define UNICODE_PASTEBOARD_LENGTH 32000

//==============================================================================

enum RespectMode_t
{
	DontRespectMode = 0,
	RespectMode = 1
};

enum RespectRatio_t
{
	DontRespectRatio = 0,
	RespectRatio = 1
};

enum ForceUpdate_t
{
	NoUpdate = 0,
	ForceUpdate = 1
};

enum TailFixed_t
{
	TailNotFixed = 0,
	TailMoving = 0,
	TailFixed = 1
};

enum AllPoints_t
{
	AllPoints = 0,
	OnlyTailPoints = 1
};

//==============================================================================

// CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "XXX", 0 );

#define CC_UNDO_NOTIFY NOTIFY_SETDIRTYFLAG | NOTIFY_CHANGE_ATTRIBUTE_VALUE

enum ComicCreatorUndo_t
{
	UndoChainMouseWheelFrameWidth = 13001,
	UndoChainMouseWheelResizeTextbox, 
	UndoChainMouseWheelFontSize,
	UndoChainMouseWheelBoundingBox,
	UndoChainKeyCodeTyping,
	UndoChainMouseResizeBoundingBox,
	UndoChainMouseMoveBoundingBox,
	UndoChainMouseMoveCamera,
	UndoChainMouseTextSelection,
	UndoChainMouseMovePoint,

};

//=============================================================================

#define SELECTION_LINE_WIDTH 3.0
#define SELECTION_KNOB_WIDTH 10.0
#define TEXTBOX_LINE_WIDTH 1.5
#define COMICPOINT_RADIUS 4.0 

#endif // COMICBOOKDEFINES_H