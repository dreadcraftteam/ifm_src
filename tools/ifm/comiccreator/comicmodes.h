//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICMODES_H
#define COMICMODES_H

enum DragMode_t
{
	DragMode_Unspecified = -1,
	DragMode_None = 0,
	DragMode_Move = 1,
	DragMode_Move_UpperLeft,
	DragMode_Move_UpperRight,
	DragMode_Move_LowerLeft,
	DragMode_Move_LowerRight,
	DragMode_Move_Tail,
	DragMode_TextCursor,
	DragMode_MoveSinglePoint
};

enum ComicEditorMode_t
{
	COMIC_LAYOUT_MODE = 0,
	COMIC_TEXT_MODE,
	COMIC_CONTENT_MODE,
	COMIC_MODES_COUNT,
	COMIC_VIEWPORT_SUBMODE
};

enum ComicEditorLayoutTypes_t
{
	COMIC_PANEL_LAYOUTTYPE,
	COMIC_BALLOON_LAYOUTTYPE,
	COMIC_LAYOUTTYPES_COUNT
};

enum ComicTransportLayoutTypes_t
{
	TRANSPORT_LAYOUT_HORIZONTAL,
	TRANSPORT_LAYOUT_VERTICAL
};

#endif // COMICMODES_H
