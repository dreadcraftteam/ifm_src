//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "MouseDragOperation.h"
#include "datamodel/idatamodel.h"
#include "vgui/IInput.h"
#include "vgui/KeyCode.h"
#include "vgui/MouseCode.h"
#include "vgui_controls/controls.h"
#include "vgui_controls/Panel.h"
#include "vgui/Cursor.h"
#include "tier1/KeyValues.h"
#include "moviemaker.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

// Uncomment to show operations info during dragging
// #define SPEW_DRAG

static int g_nForcedModifiers = 0;

CForceModifiersScope::CForceModifiersScope( int nModifiers )
{
	g_nForcedModifiers = nModifiers;
}

CForceModifiersScope::~CForceModifiersScope()
{
	g_nForcedModifiers = 0;
}

int GetModifiers()
{
	int modifiers = 0;
	if ( g_nForcedModifiers != 0 )
	{
		modifiers = g_nForcedModifiers;
	}
	else
	{
		bool shift = (input()->IsKeyDown(KEY_LSHIFT) || input()->IsKeyDown(KEY_RSHIFT));
		bool ctrl = (input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL));
		bool alt = (input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT));
		
		if ( shift )
		{
			modifiers |= MODIFIER_SHIFT;
		}
		if ( ctrl )
		{
			modifiers |= MODIFIER_CONTROL;
		}
		if ( alt )
		{
			modifiers |= MODIFIER_ALT;
		}
	}

	return modifiers;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
CMouseDragOperation::CMouseDragOperation()
{
	m_bEnabled = true;
	ClearClamps();
}


//-----------------------------------------------------------------------------
// Purpose: Called proceeding startDrag to perform any actions before the drag
// be begins that should not be included in the drag's undo
//-----------------------------------------------------------------------------
void CMouseDragOperation::PreDrag()
{	
	// Nothing is done by default.
}

//-----------------------------------------------------------------------------
// Purpose: Given startx and y, can set X and Y Clamps as needed
// Input  : startx - 
//			starty - 
// Output : Return true to capture mouse, false to abort tool operation
//-----------------------------------------------------------------------------
bool CMouseDragOperation::StartDrag( int startx, int starty )
{
	// No clamps by default
	ClearClamps();
	return true;
}

void CMouseDragOperation::FinishDrag()
{
	// Nothing by default
	ClearClamps();
}

void CMouseDragOperation::AbortDrag()
{
	// Nothing by default
	ClearClamps();
}

void CMouseDragOperation::SetEnabled( bool state )
{
	m_bEnabled = state;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CMouseDragOperation::IsEnabled() const
{
	return m_bEnabled;
}

void CMouseDragOperation::SetXClamp( int minx, int maxx )
{
	Assert( maxx >= minx );
	SetXClampMin( minx );
	SetXClampMax( maxx );
}

void CMouseDragOperation::SetYClamp( int miny, int maxy )
{
	Assert( maxy >= miny );

	SetYClampMin( miny );
	SetYClampMax( maxy );
}

void CMouseDragOperation::SetXClampMin( int minx )
{
	m_nClampX[ 0 ] = minx;
}

void CMouseDragOperation::SetYClampMin( int miny )
{
	m_nClampY[ 0 ] = miny;
}

void CMouseDragOperation::SetXClampMax( int maxx )
{
	m_nClampX[ 1 ] = maxx;
}

void CMouseDragOperation::SetYClampMax( int maxy )
{
	m_nClampY[ 1 ] = maxy;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : x - 
// Output : int
//-----------------------------------------------------------------------------
int CMouseDragOperation::ClampX( int x )
{
	if ( m_nClampX[ 0 ] != -1 )
	{
		x = MAX( x, m_nClampX[ 0 ] );
	}
	if ( m_nClampX[ 1 ] != -1 )
	{
		x = MIN( x, m_nClampX[ 1 ] );
	}
	return x;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : y - 
// Output : int
//-----------------------------------------------------------------------------
int CMouseDragOperation::ClampY( int y )
{
	if ( m_nClampY[ 0 ] != -1 )
	{
		y = MAX( y, m_nClampY[ 0 ] );
	}
	if ( m_nClampY[ 1 ] != -1 )
	{
		y = MIN( y, m_nClampY[ 1 ] );
	}
	return y;
}

//-----------------------------------------------------------------------------
// Purpose: Private method to clear out clamps
// Input  :  - 
//-----------------------------------------------------------------------------
void CMouseDragOperation::ClearClamps()
{
	m_nClampX[ 0 ] = m_nClampX[ 1 ] = -1; // inactive
	m_nClampY[ 0 ] = m_nClampY[ 1 ] = -1; // inactive
}

bool CMouseDragOperation::IsModifierDown( int modifier ) const
{
	Assert( modifier != 0 );
	int current_modifiers = ::GetModifiers();
	if ( modifier & current_modifiers )
		return true;
	return false;
}

void CMouseDragOperation::GetActivityDesc( char *pBuf, size_t nSize )
{
	Q_strncpy( pBuf, GetUndoDesc(), nSize );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
CMouseDragOperationsMgr::CMouseDragOperationsMgr() :
	m_bEnabled( true ),
	m_bTraceUndoOps( false ),
	m_bDragging( false ),
	m_nCurrent( -1 ),
	m_InitialMouseCode( (MouseCode)0 ),
	m_nPreviousModifiers( 0 ),
	m_hPreviousCursor( vgui::dc_arrow ),
	m_hDragCursor( vgui::dc_arrow ),
	m_pCapturePanel( 0 ),
	m_bCaptureWasDragEnabled( false ),
	m_bWasBlockingDragChaining( false ),
	m_bForceRecheckOps( false ),
	m_hDefaultCursor( vgui::dc_arrow )  // assume arrow
{
	m_nStartPos[ 0 ] = m_nStartPos[ 1 ] = -1;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
CMouseDragOperationsMgr::~CMouseDragOperationsMgr()
{
	m_List.RemoveAll();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : state - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::TraceUndoOps( bool state )
{
	m_bTraceUndoOps = state;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : state - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::SetEnabled( bool state )
{
	m_bEnabled = state;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *operation - 
//			mousecode - 
//			modifiers - 
//-----------------------------------------------------------------------------
int CMouseDragOperationsMgr::AddOperation( CMouseDragOperation *operation, MouseCode mousecode, int modifiers, HCursor cursor )
{
	if ( operation == NULL )
		return -1;

	// Make sure it's not in the list already!!!
	int c = m_List.Count();
	for ( int i = 0 ; i < c; ++i )
	{
		TimeLineOp& op = m_List[ i ];
		if ( op.operation == operation )
		{
			Warning( "Operation '%s' already in operator list!!!\n", operation->GetName() );
			return i;
		}
	}

	TimeLineOp newOp;
	newOp.operation = operation;
	newOp.modifiers = modifiers;
	newOp.mousecode = mousecode;
	newOp.cursor    = cursor;
	return m_List.AddToTail( newOp );
}

void CMouseDragOperationsMgr::RemoveAllOperations()
{
	m_List.RemoveAll();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CMouseDragOperationsMgr::IsDragging() const
{
	return m_bDragging;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : CMouseDragOperation
//-----------------------------------------------------------------------------
CMouseDragOperation *CMouseDragOperationsMgr::GetDragOperation()
{
	if ( !IsDragging() )
		return NULL;

	if ( m_nCurrent == -1 )
		return NULL;

	return m_List[ m_nCurrent ].operation;
}

//-----------------------------------------------------------------------------
// Purpose: Called during mouse down
// Input  : code - 
//			modifiers - 
//			mx - 
//			my - 
//-----------------------------------------------------------------------------
bool CMouseDragOperationsMgr::StartOperation( Panel *capture, MouseCode code )
{
	// Already doing something?
	if ( m_bDragging )
	{
		CMouseDragOperation *operation = GetDragOperation();
		if ( operation )
		{
			operation->OnMouseDown( code );
		}
		return true;
	}

	// Not doing anything new right now...
	if ( !m_bEnabled )
		return false;


	int modifiers = GetModifiers();

	int op = FindOperation( code, modifiers );
	if ( op == -1 )
	{
		// Nothing mapped to this key and modifier combo
		return false;
	}

#if defined( SPEW_DRAG )
	CMouseDragOperation *operation = m_List[ op ].operation;
	Warning( "Matched %s with mouse code %i modifiers %i at %i %i\n",
		operation->GetName(), (int)code, modifiers, mx, my );
#endif

	return StartOperation( capture, op, code );
}



//-----------------------------------------------------------------------------
// Purpose: Start the specified operation.
//-----------------------------------------------------------------------------
bool CMouseDragOperationsMgr::StartOperation( vgui::Panel *capture, int opIndex, vgui::MouseCode code )
{
	CMouseDragOperation *operation = m_List[ opIndex ].operation;

	if ( operation == NULL )
		return false;

	int mx, my;
	input()->GetCursorPos( mx, my );
	int modifiers = GetModifiers();

	operation->ConvertMousePos( mx, my );

	m_InitialMouseCode = code;
	m_nPreviousModifiers = modifiers;
	m_nStartPos[ 0 ] = mx;
	m_nStartPos[ 1 ] = my;
	m_pCapturePanel = capture;
	m_bCaptureWasDragEnabled = capture->IsDragEnabled();
	m_bWasBlockingDragChaining = capture->IsBlockingDragChaining();
	// Temporarily disable drag/drop in this panel and in general!!!
	m_pCapturePanel->SetDragEnabled( false );
	m_pCapturePanel->SetBlockDragChaining( true );
	input()->SetMouseCaptureEx( m_pCapturePanel->GetVPanel(), code );
	SetCurrentOperation( opIndex );
	m_pCapturePanel->PostMessage( m_pCapturePanel->GetVPanel(), new KeyValues( "MouseDragStarted" ) );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : code - 
//			modifiers - 
//			mx - 
//			my - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::ContinueOperation( bool bMouseMoved )
{
	if ( !m_bDragging )
		return;

	bool isEscapeKeyDown = input()->IsKeyDown( KEY_ESCAPE );
	if ( isEscapeKeyDown )
	{
		AbortOperation();
		return;
	}

	int mx, my;
	input()->GetCursorPos( mx, my );
	int modifiers = GetModifiers();

	// Not sure if this should be handled...
	// if ( code != m_InitialMouseCode ) { }

	if ( modifiers != m_nPreviousModifiers || m_bForceRecheckOps )
	{
		m_bForceRecheckOps = false;
		bMouseMoved = true; // force ContinueDrag even if the operation didn't change to catch different behaviors within ops
		m_nPreviousModifiers = modifiers;

		int newOp = FindOperation( m_InitialMouseCode, modifiers );
		if ( newOp != -1 &&
			newOp != m_nCurrent )
		{
			SetCurrentOperation( newOp );
		}
	}

	if ( m_nCurrent != -1 )
	{
		CMouseDragOperation *operation = m_List[ m_nCurrent ].operation;

		if ( !bMouseMoved && !operation->DragWithStationaryMouse() )
			return;

		CMouseDragOperation::Params_t params;

		// Apply any clamping

		operation->ConvertMousePos( mx, my );

		params.currentx = operation->ClampX( mx );
		params.currenty = operation->ClampY( my );
		params.startx	= m_nStartPos[ 0 ];
		params.starty	= m_nStartPos[ 1 ];

#if defined( SPEW_DRAG )
		Warning( "Continue drag %s with modifiers %i at %i %i (clamp %i %i)\n",
			operation->GetName(), modifiers, mx, my, params.currentx, params.currenty );
#endif
		CDisableNotifyScopeGuard notify;
		// Go back to original values
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( true );
		}
		g_pDataModel->AbortUndoableOperation();
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( false );
		}

		// And start tracking new changes
		char desc[ 128 ];
		Q_snprintf( desc, sizeof( desc ), "Drag '%s'", operation->GetUndoDesc() );

		// Start a new context
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( true );
		}
		g_pDataModel->StartUndo( desc, desc );
		operation->ContinueDrag( params );

		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( false );
		}
		m_pCapturePanel->PostMessage( m_pCapturePanel->GetVPanel(), new KeyValues( "MouseDragContinued" ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : code - 
//			modifiers - 
//			mx - 
//			my - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::FinishOperation( MouseCode code )
{
	if ( !m_bDragging )
		return;

	// Must release the "capturing" mouse, too
	if ( code != (MouseCode)-1 )
	{
		if ( m_InitialMouseCode != code )
			return;
	}

#if defined( SPEW_DRAG )
	if ( m_nCurrent != -1 )
	{
		CMouseDragOperation *operation = m_List[ m_nCurrent ].operation;

		Warning( "Finish drag %s\n", operation->GetName() );
	}
#endif

	SetCurrentOperation( -1 );
	m_bDragging = false;
	
	m_pCapturePanel->PostMessage( m_pCapturePanel->GetVPanel(), new KeyValues( "MouseDragFinished" ) );
	m_pCapturePanel->SetDragEnabled( m_bCaptureWasDragEnabled );
	m_pCapturePanel->SetBlockDragChaining( m_bWasBlockingDragChaining );

	m_pCapturePanel = 0;
	input()->SetMouseCapture( 0 );
	// Reinstate drag/drop settings
	m_bCaptureWasDragEnabled = false;
	m_bWasBlockingDragChaining = false;
}

void CMouseDragOperationsMgr::AbortOperation()
{
	if ( !m_bDragging )
		return;

#if defined( SPEW_DRAG )
	if ( m_nCurrent != -1 )
	{
		CMouseDragOperation *operation = m_List[ m_nCurrent ].operation;

		Warning( "Abort drag %s\n", operation->GetName() );
	}
#endif

	if ( m_nCurrent != -1 )
	{
		if ( m_nCurrent < m_List.Count() )
		{
			m_List[ m_nCurrent ].operation->AbortDrag();
		}
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( true );
		}
		g_pDataModel->AbortUndoableOperation();
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( false );
		}
		m_pCapturePanel->SetCursor( m_hPreviousCursor );
		m_hDragCursor = vgui::dc_arrow;
	}
	m_nCurrent = -1;

	m_bDragging = false;
	
	m_pCapturePanel->PostMessage( m_pCapturePanel->GetVPanel(), new KeyValues( "MouseDragFinished" ) );
	m_pCapturePanel->SetDragEnabled( m_bCaptureWasDragEnabled );
	m_pCapturePanel->SetBlockDragChaining( m_bWasBlockingDragChaining );

	m_pCapturePanel = 0;
	input()->SetMouseCapture( 0 );
	// Reinstate drag/drop settings
	m_bCaptureWasDragEnabled = false;
	m_bWasBlockingDragChaining = false;
}

struct BestOperatorMatch_t
{
	int					score;
	int					opIndex;

	static bool			MouseDragMatchLessFunc( const BestOperatorMatch_t& lhs, const BestOperatorMatch_t& rhs )
	{
		return lhs.score < rhs.score;
	}
};

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : mousecode - 
//			modifiers - 
// Output : int
//-----------------------------------------------------------------------------
int CMouseDragOperationsMgr::FindOperation( MouseCode mousecode, int modifiers )
{
	CUtlRBTree< BestOperatorMatch_t, int >	sorted( 0, 0, BestOperatorMatch_t::MouseDragMatchLessFunc );

	int c = m_List.Count();
	for ( int i = 0; i < c; ++i )
	{
		TimeLineOp& op = m_List[ i ];

		if ( !op.operation->IsEnabled() )
			continue;

		if ( op.mousecode == mousecode && 
			 ( ( op.modifiers == modifiers ) || !op.modifiers ) )			// An operation that requires no modifiers is a fallback if we don't get an exact match
		{
			BestOperatorMatch_t entry;
			entry.score = op.modifiers;
			entry.opIndex = i;
			sorted.Insert( entry );
		}
	}

	if ( sorted.Count() > 0 )
	{
		return sorted[ sorted.LastInorder() ].opIndex;
	}

	return -1;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : op - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::SetCurrentOperation( int op )
{
	if ( m_nCurrent != -1 )
	{
		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( true );
		}
		// If we're changing operations, wipe out the last change we made
		if ( op != -1 )
		{
			m_List[ m_nCurrent ].operation->AbortDrag();
			g_pDataModel->AbortUndoableOperation();
		}
		else
		{
			m_List[ m_nCurrent ].operation->FinishDrag();
			g_pDataModel->FinishUndo();
		}

		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( false );
		}
		m_pCapturePanel->SetCursor( m_hPreviousCursor );
		m_hDragCursor = vgui::dc_arrow;
	}

	m_nCurrent = op;
	if ( m_nCurrent != -1 )
	{
		CMouseDragOperation *operation = m_List[ m_nCurrent ].operation;

		// Do anything that needs to be done before the drag starts 
		// and should not be included in the undo of the drag.
		operation->PreDrag();

		char desc[ 128 ];
		Q_snprintf( desc, sizeof( desc ), "Drag '%s'", operation->GetUndoDesc() );

		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( true );
		}
		g_pDataModel->StartUndo( desc, desc );

		m_bDragging = m_List[ m_nCurrent ].operation->StartDrag( m_nStartPos[ 0 ], m_nStartPos[ 1 ] );

		if ( m_bTraceUndoOps )
		{
			g_pDataModel->TraceUndo( false );
		}

		//m_bDragging = true;
		if ( m_bDragging )
		{
			m_hPreviousCursor = m_pCapturePanel->GetCursor();

			m_hDragCursor = m_List[ m_nCurrent ].cursor;
			m_pCapturePanel->SetCursor( m_hDragCursor );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : int
//-----------------------------------------------------------------------------
int CMouseDragOperationsMgr::GetModifiers()
{
	return ::GetModifiers();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : cursor - 
//-----------------------------------------------------------------------------
void CMouseDragOperationsMgr::SetDefaultCursor( HCursor cursor )
{
	m_hDefaultCursor = cursor;
}


void CMouseDragOperationsMgr::SetOperationCursor( vgui::MouseCode mousecode, int modifiers, vgui::HCursor cursor )
{
	int nOperation = FindOperation( mousecode, modifiers );
	if ( nOperation >= 0 )
	{
		m_List[nOperation].cursor = cursor;
		if ( m_nCurrent == nOperation )
		{
			m_hDragCursor = cursor;
			m_pCapturePanel->SetCursor( cursor );
		}
	}
}

CMouseDragOperationsMgr::TimeLineOp *CMouseDragOperationsMgr::FindBestOperationForModifierKeys()
{
	int opIndex = FindOperation( MOUSE_LEFT, GetModifiers() );
	if ( opIndex == -1 )
	{
		return NULL;
	}
	return &m_List[ opIndex ];
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : vgui::HCursor
//-----------------------------------------------------------------------------
vgui::HCursor CMouseDragOperationsMgr::FindBestCursorForModifierKeys()
{
	if ( IsDragging() )
	{
		return m_hDragCursor;
	}

	if ( !m_bEnabled )
	{
		return m_hDefaultCursor;
	}

	TimeLineOp *pOperation = FindBestOperationForModifierKeys();
	if ( !pOperation )
	{
		return m_hDefaultCursor;
	}

	return pOperation->cursor;
}

int CMouseDragOperationsMgr::FindIndex( const CMouseDragOperation *pOp ) const
{
	for ( int i = 0; i < m_List.Count(); ++i )
	{
		if ( m_List[ i ].operation == pOp )
			return i;
	}
	return -1;
}

void CMouseDragOperationsMgr::ForceRecheckOps()
{
	m_bForceRecheckOps = true;
}

#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"

void CMouseDragOperationsMgr::SetStatusBarHint( bool bIsCursorOver )
{
	CMouseDragOperation *pOp = GetDragOperation();
	if ( pOp )
	{
		char hint[ 128 ];
		pOp->GetActivityDesc( hint, sizeof( hint ) );
		g_pMovieMaker->ShowTransientHintInStatusBar( TH_PRIORITY_HIGH, hint );
		// Msg( "%d drag %p %s\n", enginetools->HostTick(), this, hint );
		return;
	}

	if ( !m_bEnabled )
	{
		return;
	}

	if ( bIsCursorOver )
	{
		int opIndex = FindOperation( MOUSE_LEFT, GetModifiers() );
		if ( opIndex == -1 )
		{
			return;
		}

		char hint[ 128 ];
		m_List[ opIndex ].operation->GetActivityDesc( hint, sizeof( hint ) );
		g_pMovieMaker->ShowTransientHintInStatusBar( TH_PRIORITY_LOW, hint );
		//Msg( "%d hover %p %s\n", enginetools->HostTick(), this, hint );
	}
}

//-----------------------------------------------------------------------------
// Purpose: A simple base class to call all of the necessary panel methods to ensure
//  that the drag manager does the right thing
// Input  : parent - 
//			name - 
// Output :		:
//-----------------------------------------------------------------------------
CMouseDraggablePanel::CMouseDraggablePanel( Panel *parent, char const *name )
: BaseClass( parent, name )
{
}

CMouseDraggablePanel::~CMouseDraggablePanel()
{
	if ( m_DragMgr.IsDragging() )
	{
		m_DragMgr.AbortOperation();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : CMouseDragOperationsMgr&
//-----------------------------------------------------------------------------
CMouseDragOperationsMgr& CMouseDraggablePanel::GetDragMgr()
{
	return m_DragMgr;
}

void CMouseDraggablePanel::OnMouseDragFinished()
{
}

void CMouseDraggablePanel::OnMouseDragStarted()
{
}

void CMouseDraggablePanel::OnMouseDragContinued()
{
}

// Chains unhandled mouse pressed to other draggable panels
void CMouseDraggablePanel::ChainUnhandledMousePressed( CMouseDraggablePanel* pChain )
{
	m_hChain = pChain;
}

void CMouseDraggablePanel::OnMousePressed( vgui::MouseCode code )
{
	// Chain if the press isn't swallowed
	if ( !m_DragMgr.StartOperation( this, code ) )
	{
		if ( m_hChain.Get() )
		{
			m_hChain->OnMousePressed( code );
		}
	}
}

void CMouseDraggablePanel::OnThink()
{
	BaseClass::OnThink();
	// Cursor might not move, but modifiers can still change...
	m_DragMgr.ContinueOperation( false );
	m_DragMgr.SetStatusBarHint( IsCursorOver() );
}

void CMouseDraggablePanel::OnCursorMoved( int x, int y )
{
	BaseClass::OnCursorMoved( x, y );
	m_DragMgr.ContinueOperation( true );
}

void CMouseDraggablePanel::OnMouseCaptureLost()
{
	BaseClass::OnMouseCaptureLost();
	m_DragMgr.FinishOperation( (MouseCode)-1 );
}

void CMouseDraggablePanel::OnMouseReleased( vgui::MouseCode code )
{
	BaseClass::OnMouseReleased( code );
	m_DragMgr.FinishOperation( code );
}

void CMouseDraggablePanel::OnMouseWheeled( int delta )
{
	CallParentFunction( new KeyValues("MouseWheeled", "delta", delta) );
}

// Can override to require custom behavior to start the drag state
bool CMouseDraggablePanel::CanStartDragging( int startx, int starty, int mx, int my )
{
	if ( m_DragMgr.IsDragging() )
		return false;

	return BaseClass::CanStartDragging( startx, starty, mx, my );
}

vgui::HCursor CMouseDraggablePanel::GetCursor()
{
	return m_DragMgr.FindBestCursorForModifierKeys();
}

CMouseDragOperation *CMouseDraggablePanel::FindBestOperationForModifierKeys()
{
	CMouseDragOperationsMgr::TimeLineOp *pOp = m_DragMgr.FindBestOperationForModifierKeys();
	if ( !pOp )
		return NULL;
	return pOp->operation;
}

