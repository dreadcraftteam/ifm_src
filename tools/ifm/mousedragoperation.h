//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef MOUSEDRAGOPERATION_H
#define MOUSEDRAGOPERATION_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/Panel.h"

//-----------------------------------------------------------------------------
// Purpose: Base class for mouse drag operation, derived classes must implement
//  continue drag method
//-----------------------------------------------------------------------------
class CMouseDragOperation
{
public:
	CMouseDragOperation();

	struct Params_t
	{
		int								startx;
		int								currentx;
		int								starty;
		int								currenty;
	};

	// Must be implemented by derived classes
	virtual void ContinueDrag( Params_t& params ) = 0;
	// Convenient description of operation
	virtual char const *GetName() = 0;
	virtual char const *GetUndoDesc() = 0;

	// Called proceeding startDrag to perform any actions before the drag be begins that should not be included in the drag's undo
	virtual void PreDrag();

	// Given startx and y, can set X and Y Clamps as needed
	// Return true to capture mouse, false to abort tool operation
	virtual bool StartDrag( int startx, int starty );
	virtual void FinishDrag();
	// This gets called if you "switch" operators by holding down different modifiers, allows currently active one to clean up anything it has changed in the UI state
	virtual void AbortDrag();

	void SetXClamp( int minx, int maxx );
	void SetYClamp( int miny, int maxy );
	void SetXClampMin( int minx );
	void SetYClampMin( int miny );
	void SetXClampMax( int maxx );
	void SetYClampMax( int maxy );

	virtual int		ClampX( int x );
	virtual int		ClampY( int y );

	void	SetEnabled( bool state );
	bool	IsEnabled() const;

	virtual void OnMouseDown( vgui::MouseCode code ) {}

	// Override if you don't want to handle screen space mouse coords
	virtual void ConvertMousePos( int& mx, int& my ) {}

	// If your override and return true, then even if the mouse doesn't actually move the code will call OnContinueDrag during OnThink for you
	virtual bool DragWithStationaryMouse() { return false; }

	virtual void GetActivityDesc( char *pBuf, size_t nSize );

protected:

	bool		IsModifierDown( int modifier ) const;

	int				m_nClampX[2];
	int				m_nClampY[2];
	bool			m_bEnabled : 1;
private:

	void			ClearClamps();
};

class CMouseDragOperationsMgr
{
public:

	CMouseDragOperationsMgr();
	~CMouseDragOperationsMgr();

    int	AddOperation
			( 
				CMouseDragOperation *operation, 
				vgui::MouseCode mousecode, 
				int modifiers, 
				vgui::HCursor cursor 
			);
	void	RemoveAllOperations();

	bool	IsDragging() const;
	CMouseDragOperation *GetDragOperation();

	// Called during mouse down
	bool	StartOperation( vgui::Panel *capture, vgui::MouseCode code );
	bool	StartOperation( vgui::Panel *capture, int opIndex, vgui::MouseCode code );
	void	ContinueOperation( bool bMouseMoved );
	void	FinishOperation( vgui::MouseCode code );
	void	AbortOperation();

	int		GetModifiers();

	void	SetDefaultCursor( vgui::HCursor cursor );
	void	SetOperationCursor( vgui::MouseCode mousecode, int modifiers, vgui::HCursor cursor );
	vgui::HCursor	FindBestCursorForModifierKeys();

	void	SetEnabled( bool state );
	void	TraceUndoOps( bool state );

	int		FindIndex( const CMouseDragOperation *pOp ) const;
	void	ForceRecheckOps();

	void	SetStatusBarHint( bool bIsCursorOver );

	class TimeLineOp
	{
	public:
		TimeLineOp() :
		  operation( 0 ),
			  modifiers( 0 )
		  {
		  }

		  CMouseDragOperation *operation;
		  int					modifiers;
		  vgui::MouseCode		mousecode;
		  vgui::HCursor		cursor;
	};

	TimeLineOp *FindBestOperationForModifierKeys();

protected:

	virtual int				FindOperation( vgui::MouseCode mousecode, int modifiers );

	void					SetCurrentOperation( int op );

	bool					m_bEnabled : 1;
	bool					m_bTraceUndoOps : 1;
	bool					m_bDragging : 1;
	bool					m_bCaptureWasDragEnabled : 1;
	bool					m_bWasBlockingDragChaining : 1;
	bool					m_bForceRecheckOps : 1;
	vgui::Panel				*m_pCapturePanel;
	int						m_nCurrent;
	// Which mouse button was pressed at start of operation
	vgui::MouseCode			m_InitialMouseCode;
	int						m_nPreviousModifiers;
	vgui::HCursor			m_hPreviousCursor;
	vgui::HCursor			m_hDragCursor;
	int						m_nStartPos[ 2 ];
	vgui::HCursor			m_hDefaultCursor;

	CUtlVector< TimeLineOp >	m_List;
};

class CMouseDraggablePanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CMouseDraggablePanel, vgui::Panel );
public:

	CMouseDraggablePanel( Panel *parent, const char *name );
	~CMouseDraggablePanel();

	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void OnMouseCaptureLost();
	virtual void OnMouseWheeled( int delta );
	virtual void OnThink();

	// Overridden to prevent drag drop when doing mouse operations...
	virtual bool	CanStartDragging( int startx, int starty, int mx, int my );

	// Chains unhandled mouse pressed to other draggable panels
	void	ChainUnhandledMousePressed( CMouseDraggablePanel* pChain );

	virtual vgui::HCursor GetCursor();

	// Override this to get called back after drag is completed...
	MESSAGE_FUNC( OnMouseDragFinished, "MouseDragFinished" );
	MESSAGE_FUNC( OnMouseDragStarted, "MouseDragStarted" );
	MESSAGE_FUNC( OnMouseDragContinued, "MouseDragContinued" );

	CMouseDragOperationsMgr&	GetDragMgr();

	CMouseDragOperation *FindBestOperationForModifierKeys();

protected:
	vgui::DHANDLE< CMouseDraggablePanel > m_hChain;

private:
	CMouseDragOperationsMgr		m_DragMgr;
};

class CForceModifiersScope
{
public:
	explicit CForceModifiersScope( int nModifiers );
	~CForceModifiersScope();
};

#endif // MOUSEDRAGOPERATION_H
