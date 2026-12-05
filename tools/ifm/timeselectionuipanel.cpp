//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#include "cbase.h"
#include "timeselectionuipanel.h"
#include "movieobjects/dmelog.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmetimeselection.h"
#include "vgui_controls/keybindingmap.h"
#include "matsys_controls/colorpickerpanel.h"
#include "vgui/iinput.h"
#include "vgui/ilocalize.h"
#include "vgui/isurface.h"
#include "moviedoc.h"
#include "timeselectionops.h"
#include "clipeditorbasepage.h"
#include "AnimationSetEditor.h"
#include "clipeditortimelinepage.h"
#include "movieobjects/dmeusersettings.h"
#include "tier1/tokenset.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
//#define VISUALIZE_SELECTION_REGION 0
ConVar ifm_ts_handle_size( "ifm_ts_handle_size", "15", 0, "Min size of the time selection handles." );

//static ConVar ifm_timeselection_wheel_sensitivity( "ifm_timeselection_wheel_sensitivity", "1.0f", FCVAR_ARCHIVE, "Time selection Shift-Mouse wheel sensitivity." );
//#define SFM_TIMESELECTION_WHEEL_SENSITIVITY ifm_timeselection_wheel_sensitivity.GetFloat()	
#define SFM_TIMESELECTION_WHEEL_SENSITIVITY 0.8f	


//-----------------------------------------------------------------------------
// This thing's sole purpose in life is to get the bookmark feature working..
// Man, this is sucky. There's got to be a better way.
//-----------------------------------------------------------------------------
class CTSDragPanel : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CTSDragPanel, CMouseDraggablePanel );

public:
	CTSDragPanel( Panel *parent, const char *name ) : BaseClass( parent, name ) {}
	virtual ~CTSDragPanel() {}

	virtual vgui::HCursor GetCursor()
	{
		CTimeSelectionUIPanel *pTimeSelectionPanel = dynamic_cast< CTimeSelectionUIPanel* >( m_hChain.Get() );
		if ( pTimeSelectionPanel && pTimeSelectionPanel->IsMouseOverBookmark() )
			return vgui::dc_arrow;

		return BaseClass::GetCursor();
	}

	virtual void OnMousePressed( vgui::MouseCode code )
	{
		GetParent()->RequestFocus();

		CTimeSelectionUIPanel *pTimeSelectionPanel = dynamic_cast< CTimeSelectionUIPanel* >( m_hChain.Get() );
		if ( pTimeSelectionPanel && pTimeSelectionPanel->IsMouseOverBookmark() )
		{
			if ( m_hChain.Get() )
			{
				m_hChain->OnMousePressed( code );
				return;
			}
		}

		BaseClass::OnMousePressed( code );
	}
};


//-----------------------------------------------------------------------------
// Table providing a mapping of wave operation types to time operation types 
// and keys.
//-----------------------------------------------------------------------------
static WaveOpInfo_t g_WaveOpTable[] =
{
	{ WAVEOPEXPAND( WAVE_OP_PREVIEW_BOOKMARKS ),	OPTYPE_NONE,			TIME_OP_CLASS_INVALID,	KEY_B,			false },
	{ WAVEOPEXPAND( WAVE_OP_SCRUB_TIME ),			OPTYPE_NONE,			TIME_OP_CLASS_INVALID,	KEY_K,			false },
	{ WAVEOPEXPAND( WAVE_OP_SCRUB_BOOKMARKS ),		OPTYPE_NONE,			TIME_OP_CLASS_INVALID,	KEY_BACKSLASH,	false },
	{ WAVEOPEXPAND( WAVE_OP_MODIFY_FALLOFF_IN ),	OPTYPE_LEFTFALLOFF,		TIME_OP_CLASS_MODIFY,	KEY_A,			false },
	{ WAVEOPEXPAND( WAVE_OP_MODIFY_FALLOFF_OUT ),	OPTYPE_RIGHTFALLOFF,	TIME_OP_CLASS_MODIFY,	KEY_D,			false },
	{ WAVEOPEXPAND( WAVE_OP_MODIFY_HOLD_IN ),		OPTYPE_LEFTHOLD,		TIME_OP_CLASS_MODIFY,	KEY_Q,			false },
	{ WAVEOPEXPAND( WAVE_OP_MODIFY_HOLD_OUT ),		OPTYPE_RIGHTHOLD,		TIME_OP_CLASS_MODIFY,	KEY_E,			false },
	{ WAVEOPEXPAND( WAVE_OP_MODIFY_PEAK_MOVE ),		OPTYPE_HOLD_MAINTAIN,	TIME_OP_CLASS_MODIFY,	KEY_S,			false },
	{ WAVEOPEXPAND( WAVE_OP_RETIME_FALLOFF_IN ),	OPTYPE_LEFTFALLOFF,		TIME_OP_CLASS_MOVE,		KEY_A,			true  },
	{ WAVEOPEXPAND( WAVE_OP_RETIME_FALLOFF_OUT ),	OPTYPE_RIGHTFALLOFF,	TIME_OP_CLASS_MOVE,		KEY_D,			true  },
	{ WAVEOPEXPAND( WAVE_OP_RETIME_HOLD_IN ),		OPTYPE_LEFTHOLD,		TIME_OP_CLASS_MOVE,		KEY_Q,			true  },
	{ WAVEOPEXPAND( WAVE_OP_RETIME_HOLD_OUT ),		OPTYPE_RIGHTHOLD,		TIME_OP_CLASS_MOVE,		KEY_E,			true  },
	{ WAVEOPEXPAND( WAVE_OP_RETIME_PEAK_MOVE ),		OPTYPE_HOLD_MAINTAIN,	TIME_OP_CLASS_MOVE,		KEY_S,			true  }
};


//-----------------------------------------------------------------------------
// Purpose: Get the name for the specified wave mode.	
//-----------------------------------------------------------------------------
char const *CTimeSelectionWaveOpTable::GetWaveOperationName( WaveOp_t opType )
{
	int nEntries = ARRAYSIZE( g_WaveOpTable );
	for ( int i = 0; i < nEntries; ++i )
	{
		if ( g_WaveOpTable[ i ].m_WaveOperationType == opType )
		{
			return g_WaveOpTable[ i ].m_pOperationName;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Determine if any of the wave keys are currently pressed
//-----------------------------------------------------------------------------
bool CTimeSelectionWaveOpTable::IsWaveKeyDown()
{
	return ( GetWaveOperationForKeys() != WAVE_OP_NONE );
}


//-----------------------------------------------------------------------------
// Purpose: Get the wave mode for the current key combination
//-----------------------------------------------------------------------------
WaveOp_t CTimeSelectionWaveOpTable::GetWaveOperationForKeys()
{
	bool bAltDown = input()->IsKeyDown( KEY_RALT ) || input()->IsKeyDown( KEY_LALT );

	int nEntries = ARRAYSIZE( g_WaveOpTable );
	for ( int i = 0; i < nEntries; ++i )
	{
		const WaveOpInfo_t &info = g_WaveOpTable[ i ];

		if ( info.m_KeyCode == KEY_NONE )
			continue;

		if ( input()->IsKeyDown( info.m_KeyCode ) )
		{
			if ( info.m_bAltRequired == bAltDown )
				return info.m_WaveOperationType;
		}
	}

	return WAVE_OP_NONE;
}


static const tokenset_t<WaveOp_t> g_WaveOpTokens[] = 
{
	{ "None", WAVE_OP_NONE },
	{ "Preview", WAVE_OP_PREVIEW },
	{ "Preview Bookmarks", WAVE_OP_PREVIEW_BOOKMARKS },
	{ "Scrub Time", WAVE_OP_SCRUB_TIME },
	{ "Scrub Bookmarks", WAVE_OP_SCRUB_BOOKMARKS },
	{ "Drag TS", WAVE_OP_MODIFY_FALLOFF_IN },
	{ "Drag TS", WAVE_OP_MODIFY_FALLOFF_OUT },
	{ "Drag TS", WAVE_OP_MODIFY_HOLD_IN },
	{ "Drag TS", WAVE_OP_MODIFY_HOLD_OUT },
	{ "Drag TS", WAVE_OP_MODIFY_PEAK_MOVE },
	{ "Move Time", WAVE_OP_RETIME_FALLOFF_IN },
	{ "Move Time", WAVE_OP_RETIME_FALLOFF_OUT },
	{ "Move Time", WAVE_OP_RETIME_HOLD_IN },
	{ "Move Time", WAVE_OP_RETIME_HOLD_OUT },
	{ "Move Time", WAVE_OP_RETIME_PEAK_MOVE },
	{ NULL, (WaveOp_t)-1 },
};

//-----------------------------------------------------------------------------
// Constructor, destructor
//-----------------------------------------------------------------------------
CTimeSelectionUIPanel::CTimeSelectionUIPanel( vgui::Panel *pParent, const char *pName, CAnimSetTimelineOverlayPanel *pPage ) :
	BaseClass( pParent, pName ),
	m_pPage( pPage ),
	m_nFilter( FILTER_SMOOTH ),
	m_nCurrentWaveOp( WAVE_OP_NONE )
{
	Assert( m_pPage );

	SetKeyBoardInputEnabled( false );
	SetBlockDragChaining( true );
	SetPaintBorderEnabled( false );
	SetPaintBackgroundEnabled( true );
	SetCursor( vgui::dc_sizewe );

	m_bInPreviewMode = false;
	m_pDragOpNewTimeSelection = new CTimeSelectionOperation( "Time Selection", pPage );

	m_hRegionCursor = surface()->CreateCursorFromFile( "resource/ifm_ts_region.cur" );
	m_hDoubleLineCursor = surface()->CreateCursorFromFile( "resource/ifm_ts_doubleline.cur" );
	vgui::HCursor hLineCursor = surface()->CreateCursorFromFile( "resource/ifm_ts_line.cur" );
	vgui::HCursor hFullRegionCursor = surface()->CreateCursorFromFile( "resource/ifm_ts_full_region.cur" );

	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		m_pDragOp		 [i] = new CModifyTimeSelectionOperation( "Drag TS", pPage, (TimeOpType_t)i, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpTimeMove[i] = new CTimeMoveOperation			( "Move Time",		pPage, (TimeOpType_t)i, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpSnap	 [i] = new CModifyTimeSelectionOperation( "Scale TS", pPage, (TimeOpType_t)i, TIME_OP_SCALE_YES, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pDragOpMoveSnap[i] = new CTimeMoveOperation			( "Scale/Move Time",		pPage, (TimeOpType_t)i, TIME_OP_SCALE_YES, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pResizeDragOpPanel[i] = new CTSDragPanel( this, "Resize" );
		m_pResizeDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOp[i],					MOUSE_LEFT,	0,				hLineCursor );
		m_pResizeDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpTimeMove[i],			MOUSE_LEFT,	MODIFIER_ALT,	hLineCursor );
		m_pResizeDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpSnap[i],				MOUSE_LEFT,	MODIFIER_CONTROL,					hLineCursor );
		m_pResizeDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpMoveSnap[i],			MOUSE_LEFT,	MODIFIER_CONTROL | MODIFIER_ALT,	hLineCursor );
		m_pResizeDragOpPanel[i]->ChainUnhandledMousePressed( this );

#ifdef VISUALIZE_SELECTION_REGION
		m_pResizeDragOpPanel[i]->SetPaintBackgroundEnabled( true );
#endif
	}

	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		m_pDragOpMaintainFalloff[i] = new CModifyTimeSelectionOperation	( "Maintain TS",		pPage, (TimeOpType_t)( i + OPTYPE_FIRST_MAINTAIN ), TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pDragOpMaintainMove	[i] = new CTimeMoveOperation			( "Maintain Move",		pPage, (TimeOpType_t)( i + OPTYPE_FIRST_MAINTAIN ), TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		m_pMaintainDragOpPanel[i] = new CTSDragPanel( this, "MaintainTime" );
		m_pMaintainDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpMaintainFalloff[i],	MOUSE_LEFT,	0,				m_hRegionCursor );
		m_pMaintainDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpMaintainMove[i],		MOUSE_LEFT,	MODIFIER_ALT,	m_hRegionCursor );
		m_pMaintainDragOpPanel[i]->ChainUnhandledMousePressed( this );

#ifdef VISUALIZE_SELECTION_REGION
		m_pMaintainDragOpPanel[i]->SetPaintBackgroundEnabled( true );
#endif
	}

	for ( int i = 0; i < 2; ++i )
	{
		m_pDragOpMaintainAllFalloff[i] = new CModifyTimeSelectionOperation( "Alter",	pPage, OPTYPE_ENTIRE_SELECTION, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pDragOpMaintainAllMove   [i] = new CTimeMoveOperation			  ( "Move",		pPage, OPTYPE_ENTIRE_SELECTION, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_YES );
		m_pMaintainAllDragOpPanel[i] = new CTSDragPanel( this, "MaintainTime" );
		m_pMaintainAllDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpMaintainAllFalloff[i],	MOUSE_LEFT,	0,				hFullRegionCursor );
		m_pMaintainAllDragOpPanel[i]->GetDragMgr().AddOperation( m_pDragOpMaintainAllMove[i],		MOUSE_LEFT,	MODIFIER_ALT,	hFullRegionCursor );
		m_pMaintainAllDragOpPanel[i]->ChainUnhandledMousePressed( this );

#ifdef VISUALIZE_SELECTION_REGION
		m_pMaintainAllDragOpPanel[i]->SetPaintBackgroundEnabled( true );
#endif
	}

	GetDragMgr().AddOperation( m_pDragOpNewTimeSelection, MOUSE_LEFT, MODIFIER_SHIFT, vgui::dc_sizewe );

	// Initialize the mouse wave over operations and store the index of each 
	// operation in the drag manager so that operation can be started explicitly.
	Q_memset( m_pWaveOperations, 0, sizeof(m_pWaveOperations) );
	Q_memset( m_WaveOpIndices, 0xff, sizeof(m_WaveOpIndices) );
	int nTableEntries = ARRAYSIZE( g_WaveOpTable );
	for ( int i = 0; i < nTableEntries; ++i )
	{
		WaveOpInfo_t &waveOpInfo = g_WaveOpTable[i];
		WaveOp_t waveOp = waveOpInfo.m_WaveOperationType;
		m_pWaveOperations[waveOp] = CBaseTimeSelectionOperation::AllocateOperation( g_WaveOpTokens->GetNameByToken( waveOp ), pPage, waveOpInfo.m_TimeOperationClass, waveOpInfo.m_TimeOperationType, TIME_OP_SCALE_NO, TIME_OP_CONSTRAIN_HOLD_NO );
		// Wave operations don't edge snap
		if ( m_pWaveOperations[waveOp] )
		{
			m_pWaveOperations[waveOp]->SetSnapToInfiniteEdge( TIME_OP_SNAP_TO_INFINITE_EDGE_NO );
			m_WaveOpIndices[waveOp] = GetDragMgr().AddOperation( m_pWaveOperations[waveOp], BUTTON_CODE_INVALID, 0, hLineCursor );		
		}
	}

}

CTimeSelectionUIPanel::~CTimeSelectionUIPanel()
{
	GetDragMgr().RemoveAllOperations();
	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		delete m_pDragOp[i];
		delete m_pDragOpTimeMove[i];
		delete m_pDragOpSnap[i];
		delete m_pDragOpMoveSnap[i];
	}
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		delete m_pDragOpMaintainFalloff[i];
		delete m_pDragOpMaintainMove[i];
	}
	for ( int i = 0; i < 2; ++i )
	{
		delete m_pDragOpMaintainAllFalloff[i];
		delete m_pDragOpMaintainAllMove[i];
	}
	for ( int i = 0; i < WAVE_OP_COUNT; ++i )
	{
		delete m_pWaveOperations[i];
	}

	delete m_pDragOpNewTimeSelection;
}


//-----------------------------------------------------------------------------
// Compute the initial layout for the dragger panels
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::ComputeDraggerLayout( DraggerLayout_t *pLayout )
{
	CMovieDoc *pDoc = m_pPage->GetDocument();

	DmeTime_t t[DRAG_OP_RESIZE_COUNT];
	CDmeTimeSelection *pTimeSelection = m_pPage->GetTimeSelection();
	if ( pTimeSelection )
	{
		pTimeSelection->GetTimeSelectionTimes( pDoc->GetTime(), t );
	}

	int x, y;
	GetPos( x, y );

	COMPILE_TIME_ASSERT( DRAG_OP_MAINTAIN_COUNT == DRAG_OP_RESIZE_COUNT - 1 );
	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		// Set the location of the resize drag panels
		pLayout->m_nPixel[i] = m_pPage->GetPixelForTime( t[i] ) - x;
		if ( i == 0 )
			continue;

		// Compute the widths of the maintain panels, and determine where the uncollapse controls go
		pLayout->m_nMaintainMin[i-1] = pLayout->m_nPixel[i-1];
		pLayout->m_nMaintainMax[i-1] = pLayout->m_nPixel[i] - 1;
	}
}


//-----------------------------------------------------------------------------
// Pushes a splitter to the left
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::PushSplitterLeft( DraggerLayout_t *pLayout, int nSplitter, int nClamp, int nMinHandleSize )
{
	int nHalfMinHandleSize = nMinHandleSize / 2;

	pLayout->m_nSplitterMax[nSplitter] = pLayout->m_nPixel[nSplitter] - nHalfMinHandleSize + nMinHandleSize;
	if ( pLayout->m_nSplitterMax[nSplitter] >= nClamp )
	{
		pLayout->m_nSplitterMax[nSplitter] = nClamp - 1;
	}
	pLayout->m_nMaintainMin[nSplitter] = pLayout->m_nSplitterMax[nSplitter] + 1;
	pLayout->m_nSplitterMin[nSplitter] = pLayout->m_nSplitterMax[nSplitter] - nMinHandleSize;

	if ( nSplitter != 0 )
	{
		pLayout->m_nMaintainMax[ nSplitter-1 ] = pLayout->m_nSplitterMin[nSplitter] - 1;
	}
}


//-----------------------------------------------------------------------------
// Pushes a splitter to the right
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::PushSplitterRight( DraggerLayout_t *pLayout, int nSplitter, int nClamp, int nMinHandleSize )
{
	int nHalfMinHandleSize = nMinHandleSize - ( nMinHandleSize / 2 );

	pLayout->m_nSplitterMin[nSplitter] = pLayout->m_nPixel[nSplitter] - nHalfMinHandleSize;
	if ( pLayout->m_nSplitterMin[nSplitter] <= nClamp )
	{
		pLayout->m_nSplitterMin[nSplitter] = nClamp + 1;
	}
	pLayout->m_nMaintainMax[nSplitter-1] = pLayout->m_nSplitterMin[nSplitter] - 1;
	pLayout->m_nSplitterMax[nSplitter] = pLayout->m_nSplitterMin[nSplitter] + nMinHandleSize;

	if ( nSplitter != DRAG_OP_RESIZE_COUNT-1 )
	{
		pLayout->m_nMaintainMin[ nSplitter ] = pLayout->m_nSplitterMax[nSplitter] + 1;
	}
}


//-----------------------------------------------------------------------------
// Pushes a splitter to the left or right depending..
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::PushSplitter( DraggerLayout_t *pLayout, int nSplitter, int nMinHandleSize, int *pFreeSpace )
{
	int nLeftHandleSize = nMinHandleSize / 2;
	int nRightHandleSize = nMinHandleSize - nLeftHandleSize;

	if ( !pLayout->m_bVisible[nSplitter] )
	{
		pLayout->m_nSplitterMin[nSplitter] = pLayout->m_nSplitterMax[nSplitter] = pLayout->m_nPixel[nSplitter];
		return;
	}

	int nInitialPos0 = pLayout->m_nMaintainMax[nSplitter-1];
	int nInitialPos1 = pLayout->m_nMaintainMin[nSplitter];

	if ( pFreeSpace[nSplitter-1] > pFreeSpace[nSplitter] )
	{
		int nSpace = min( pFreeSpace[nSplitter], nRightHandleSize );
		PushSplitterLeft( pLayout, nSplitter, pLayout->m_nMaintainMin[nSplitter] + nSpace, nMinHandleSize );
	}
	else
	{
		int nSpace = min( pFreeSpace[nSplitter-1], nLeftHandleSize );
		PushSplitterRight( pLayout, nSplitter, pLayout->m_nMaintainMax[nSplitter-1] - nSpace, nMinHandleSize );
	}

	pFreeSpace[nSplitter-1] -= abs( pLayout->m_nMaintainMax[nSplitter-1] - nInitialPos0 );
	pFreeSpace[nSplitter] -= abs( nInitialPos1 - pLayout->m_nMaintainMin[nSplitter] );
	// This used to assert, but instead we'll just clamp
	if ( pFreeSpace[nSplitter-1] < 0 )
	{
		pFreeSpace[ nSplitter - 1 ] = 0;
	}
	if ( pFreeSpace[nSplitter] < 0 )
	{
		pFreeSpace[ nSplitter ] = 0;
	}
}


//-----------------------------------------------------------------------------
// Checks for control visibility
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::FixupControlLayout( CDmeTimeSelection *pTimeSelection, DraggerLayout_t *pLayout, int nMinHandleSize )
{
	// Call the 4 splitters 0 (preview left), 1 (mid left), 2 (mid right), 3 (preview right)
	// Call the 3 regions A (0->1), B (1->2), C(2->3)

	// Make min handle size odd
	nMinHandleSize |= 0x1;

	int nHalfMinHandleSize = nMinHandleSize / 2;
	int nRightHandleSize = nMinHandleSize - nHalfMinHandleSize;

	int nFreeSpace[DRAG_OP_MAINTAIN_COUNT];
	int nOverlapLeft[DRAG_OP_MAINTAIN_COUNT];
	int nOverlapRight[DRAG_OP_MAINTAIN_COUNT];

	// Determine how much free space we have in every maintain region
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		nFreeSpace[i] = ( pLayout->m_nMaintainMax[i] - pLayout->m_nMaintainMin[i] - nMinHandleSize );
		nOverlapLeft[i] = nOverlapRight[i] = 0;
		if ( nFreeSpace[i] < 0 )
		{
			// Bloat the regions to be at least the minimum size.
			// NOTE: It may be counterintuitive to do this here, before we've collapsed
			// regions, but we have to do it here in order to maintain identical region
			// selection during collapse. Let's say 0&1 and < h and 2&3 are < h
			// and 1 is h+1 away from 2. If we move 0&1 1 pixel closer to 2,
			// they would all turn into 1 big control to control 0&1&2&3. But what
			// are the bounds of that control? They could either start at 0 and end at 3,
			// or they could start at to the left of 0 and to the right of 3 such that
			// they are at the same relative pixel locations prior to 0&1&2&3 being created.
			// The 2nd method is what I'm choosing to avoid a popping of selection region.
			int nMid = ( pLayout->m_nMaintainMin[i] + pLayout->m_nMaintainMax[i] ) / 2;
			pLayout->m_nMaintainMin[i] = nMid - nHalfMinHandleSize;	
			pLayout->m_nMaintainMax[i] = pLayout->m_nMaintainMin[i] + nMinHandleSize;
			nOverlapLeft[i] =  -nFreeSpace[i] / 2;
			nOverlapRight[i] = -nFreeSpace[i] - nOverlapLeft[i];
		}
	}

	// Determine visibility of maintain regions.
	// NOTE: This is pretty tricky, the main rule is that B is always visible, 
	// and that all regions will grow into neighboring regions if there is enough free space.
	// If not, the regions will be grouped together and B will win.
	pLayout->m_bMaintainVisible[1] = true;
	pLayout->m_bMaintainVisible[0] =
		!( ( nFreeSpace[1] < 0 && nFreeSpace[0] < nOverlapLeft[1] ) ||						// If there's no room for B to grow into A's region
		   ( nFreeSpace[0] < 0 && nFreeSpace[1] < nOverlapRight[0] + nOverlapLeft[2] ) );	// If there's no room for A (and C) to grow into B's region
	pLayout->m_bMaintainVisible[2] =
		!( ( nFreeSpace[1] < 0 && nFreeSpace[2] < nOverlapRight[1] ) ||						// If there's no room for B to grow into C's region
		   ( nFreeSpace[2] < 0 && nFreeSpace[1] < nOverlapRight[0] + nOverlapLeft[2] ) );	// If there's no room for C (and A) to grow into B's region

	// Fixup overlaps
	if ( pLayout->m_bMaintainVisible[0] )
	{
		pLayout->m_nMaintainMax[0] -= nOverlapLeft[1];
		nFreeSpace[0] -= nOverlapLeft[1];
		pLayout->m_nMaintainMin[1] += nOverlapRight[0];
		nFreeSpace[1] -= nOverlapRight[0];
	}
	if ( pLayout->m_bMaintainVisible[2] )
	{
		pLayout->m_nMaintainMax[1] -= nOverlapLeft[2];
		nFreeSpace[1] -= nOverlapLeft[2];
		pLayout->m_nMaintainMin[2] += nOverlapRight[1];
		nFreeSpace[2] -= nOverlapRight[1];
	}

	// Clamp free space to zero
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		if ( nFreeSpace[i] < 0 )
		{
			nFreeSpace[i] = 0;
		}
	}

	// Splitters 0 and 3 are always visible and they get the first whack at eating
	// empty space in regions A and C
	pLayout->m_bVisible[0] = true;
	pLayout->m_bVisible[3] = true;

	int nSpace = min( nFreeSpace[0], nRightHandleSize );
	PushSplitterLeft( pLayout, 0, pLayout->m_nMaintainMin[0] + nSpace, nMinHandleSize );
	nFreeSpace[0] -= nSpace;

	nSpace = min( nFreeSpace[2], nHalfMinHandleSize );
	PushSplitterRight( pLayout, 3, pLayout->m_nMaintainMax[2] - nSpace, nMinHandleSize );
	nFreeSpace[2] -= nSpace;

	// Splitters 1 and 2 are much trickier because they both compete for free space in region B
	pLayout->m_bVisible[1] = false;
	pLayout->m_bVisible[2] = false;
	pLayout->m_nSplitterMin[1] = pLayout->m_nSplitterMax[1] = pLayout->m_nPixel[1];
	pLayout->m_nSplitterMin[2] = pLayout->m_nSplitterMax[2] = pLayout->m_nPixel[2];

	if ( pLayout->m_bMaintainVisible[0] && pLayout->m_bMaintainVisible[2] )
	{
		// If regions A and C are both visible, then splitters 1 and 2 are both visible only if
		// the free space in all regions sum to >= 2 * h
		pLayout->m_bVisible[1] = nFreeSpace[0] + nFreeSpace[1] >= nMinHandleSize;
		pLayout->m_bVisible[2] = nFreeSpace[2] + nFreeSpace[1] >= nMinHandleSize;

		if ( pLayout->m_bVisible[1] && pLayout->m_bVisible[2] )
		{
			int nClampedSpace0 = clamp( nFreeSpace[0], 0, nMinHandleSize );
			int nClampedSpace1 = clamp( nFreeSpace[1], 0, 2*nMinHandleSize );
			int nClampedSpace2 = clamp( nFreeSpace[2], 0, nMinHandleSize );
			bool bVisible = nClampedSpace0 + nClampedSpace1 + nClampedSpace2 >= 2 * nMinHandleSize;
			pLayout->m_bVisible[1] = pLayout->m_bVisible[2] = bVisible;
		}
	}
	else if ( pLayout->m_bMaintainVisible[0] )
	{
		pLayout->m_bVisible[1] = nFreeSpace[0] + nFreeSpace[1] >= nMinHandleSize;
	}
	else if ( pLayout->m_bMaintainVisible[2] )
	{
		pLayout->m_bVisible[2] = nFreeSpace[2] + nFreeSpace[1] >= nMinHandleSize;
	}

	if ( pLayout->m_bVisible[1] && pLayout->m_bVisible[2] )
	{
		// Always try to push out symmetrically from the center.
		int nLeftFree = nFreeSpace[1] / 2;
		int nRightFree = nFreeSpace[1] - nLeftFree;
		nLeftFree = clamp( nLeftFree, 0, nRightHandleSize );
		nRightFree = clamp( nRightFree, 0, nHalfMinHandleSize );
		if ( nFreeSpace[0] >= nMinHandleSize - nLeftFree &&
			 nFreeSpace[2] >= nMinHandleSize - nRightFree )
		{
			PushSplitterLeft( pLayout, 1, pLayout->m_nMaintainMin[1] + nLeftFree, nMinHandleSize );
			PushSplitterRight( pLayout, 2, pLayout->m_nMaintainMax[1] - nRightFree, nMinHandleSize );
		}
		else
		{
			if ( nFreeSpace[0] < nMinHandleSize - nLeftFree )
			{
				PushSplitter( pLayout, 1, nMinHandleSize, nFreeSpace );
				PushSplitter( pLayout, 2, nMinHandleSize, nFreeSpace );
			}
			else
			{
				PushSplitter( pLayout, 2, nMinHandleSize, nFreeSpace );
				PushSplitter( pLayout, 1, nMinHandleSize, nFreeSpace );
			}
		}
	}
	else if ( pLayout->m_bVisible[1] )
	{
		PushSplitter( pLayout, 1, nMinHandleSize, nFreeSpace );
	}
	else if ( pLayout->m_bVisible[2] )
	{
		PushSplitter( pLayout, 2, nMinHandleSize, nFreeSpace );
	}

	// Collapse regions 
	if ( !pLayout->m_bMaintainVisible[0] )
	{
		pLayout->m_nMaintainMin[1] = pLayout->m_nMaintainMin[0];
	}

	if ( !pLayout->m_bMaintainVisible[2] )
	{
		pLayout->m_nMaintainMax[1] = pLayout->m_nMaintainMax[2];
	}

	// When infinite selection shown, hide everything off the infinite edge
	if ( pTimeSelection )
	{
		if (pTimeSelection->IsInfinite( 0 ) )
		{
			pLayout->m_bVisible[0] = false;
			pLayout->m_bVisible[1] = false;
			pLayout->m_bMaintainVisible[ 0 ] = true;
		}
		if ( pTimeSelection->IsInfinite( 1 ) )
		{
			pLayout->m_bVisible[2] = false;
			pLayout->m_bVisible[3] = false;
			pLayout->m_bMaintainVisible[ 1 ] = true;
		}
	}
}

// Helper to set bounds, but if panel would be fully invisible, hides it instead
void CTimeSelectionUIPanel::PositionOperationPanel( Panel *pOpPanel, int x, int y, int w, int h )
{
	int fullw, fullh;
	GetSize( fullw, fullh );

	// If none of the pixels be vizible, can haz hides it
	if ( x + w < 0 || 
		 x > fullw ||
		 y + h < 0 ||
		 y > fullh )
	{
		pOpPanel->SetVisible( false );
		return;
	}

	pOpPanel->SetBounds( x, y, w, h );
}


//-----------------------------------------------------------------------------
// Lays out the dragger controls on the panel
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	CMovieDoc *pDoc = m_pPage->GetDocument();
	CDmeTimeSelection *pTimeSelection = m_pPage->GetTimeSelection();

	bool bVisible = ( pTimeSelection != NULL ) && ( pDoc != NULL );
	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		m_pResizeDragOpPanel[i]->SetVisible( bVisible );
#ifdef VISUALIZE_SELECTION_REGION
		m_pResizeDragOpPanel[i]->SetBgColor( Color( 255, 0, 0, 64 ) );
#endif
	}
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		m_pMaintainDragOpPanel[i]->SetVisible( bVisible );
#ifdef VISUALIZE_SELECTION_REGION
		m_pMaintainDragOpPanel[i]->SetBgColor( Color( 0, i & 1 ? 0 : 255, i & 0x2 ? 0 : 255, 64 ) );
#endif
	}

	for ( int i = 0; i < 2; ++i )
	{
		m_pMaintainAllDragOpPanel[i]->SetVisible( bVisible );
#ifdef VISUALIZE_SELECTION_REGION
		m_pMaintainAllDragOpPanel[i]->SetBgColor( Color( 255, 255, 0, 64 ) );
#endif
	}

	if ( !pTimeSelection || !pDoc )
		return;

	// Get min handle size
	int nMinHandleSize = ifm_ts_handle_size.GetInt();

	DraggerLayout_t layout;
	ComputeDraggerLayout( &layout );
	FixupControlLayout( pTimeSelection, &layout, nMinHandleSize );

	int w, h;
	GetSize( w, h );

	int nBookmarkAreaHeight = TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER;
	int nMainAreaHeight = h - 2 * nBookmarkAreaHeight;

	// Position resize panels
	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		m_pResizeDragOpPanel[i]->SetVisible( layout.m_bVisible[i] );
		PositionOperationPanel( m_pResizeDragOpPanel[i], layout.m_nSplitterMin[i], nBookmarkAreaHeight, layout.m_nSplitterMax[i] - layout.m_nSplitterMin[i] + 1, nMainAreaHeight );
	}

	// Position maintain panels
	int p[4];
	m_pPage->GetPixelsForTimes( pDoc->GetTime(), p );

	bool bAnyMaintainVisible = false;
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		bAnyMaintainVisible = bAnyMaintainVisible || layout.m_bMaintainVisible[i];
		m_pMaintainDragOpPanel[i]->SetVisible( layout.m_bMaintainVisible[i] );
		PositionOperationPanel( m_pMaintainDragOpPanel[i], layout.m_nMaintainMin[i], nBookmarkAreaHeight, layout.m_nMaintainMax[i] - layout.m_nMaintainMin[i] + 1, nMainAreaHeight );
		vgui::HCursor cursor = ( p[i] == p[i+1] ) ? m_hDoubleLineCursor : m_hRegionCursor;
		m_pMaintainDragOpPanel[i]->GetDragMgr().SetOperationCursor( MOUSE_LEFT, 0, cursor );
		m_pMaintainDragOpPanel[i]->GetDragMgr().SetOperationCursor( MOUSE_LEFT, MODIFIER_ALT, cursor );
	}

	for ( int i = 0; i < 2; ++i )
	{
		int y = i == 0 ? 0 : nBookmarkAreaHeight + nMainAreaHeight;
		m_pMaintainAllDragOpPanel[i]->SetVisible( bAnyMaintainVisible );
		PositionOperationPanel( m_pMaintainAllDragOpPanel[i], layout.m_nMaintainMin[ 0 ], y, layout.m_nMaintainMax[ DRAG_OP_MAINTAIN_COUNT - 1 ] - layout.m_nMaintainMin[ 0 ] + 1, nBookmarkAreaHeight );
	}
}


vgui::HCursor CTimeSelectionUIPanel::GetCursor()
{
	if ( IsMouseInBookmarkArea() )
		return vgui::dc_arrow;

	return BaseClass::GetCursor();
}


int CTimeSelectionUIPanel::GetFilter() const
{
	return m_nFilter;
}


void CTimeSelectionUIPanel::HandleMouseWheel( int delta )
{
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( !doc )
		return;

	int mx, my;
	input()->GetCursorPos( mx, my );
	m_pPage->ScreenToLocal( mx, my );

	int side = 0;
	// see which side of the center line we are on
	if ( mx > m_pPage->GetPixelForTime( doc->GetTime() ) )
	{
		side = 1;
	}

	CDmeTimeSelection *ts = m_pPage->GetTimeSelection();
	if ( !ts )
		return;

	DmeTime_t curtime = doc->GetTime();
	DmeTime_t t[ TS_TIME_COUNT ];
	doc->GetBoundedTimeSelectionTimes( curtime, ts, t );

	DmeTime_t leftFalloff = t[ TS_LEFT_HOLD ] - t[ TS_LEFT_FALLOFF ];
	DmeTime_t rightFalloff = t[ TS_RIGHT_FALLOFF ] - t[ TS_RIGHT_HOLD ];

	DmeTime_t minStep = max( DmeTime_t( 3.0f / m_pPage->GetPixelsPerSecond() ), doc->GetFrameRate().GetTimePerFrame() );

	// Bias the amount to scale by the size of the time selection
	DmeTime_t dt = leftFalloff + rightFalloff;
	DmeTime_t tpp = dt * ( SFM_TIMESELECTION_WHEEL_SENSITIVITY / 10.0f );
	if ( tpp < minStep )
	{
		tpp = minStep;
	}

	DmeTime_t tDelta( delta * tpp );
	if ( tDelta == DMETIME_ZERO )
	{
		tDelta.SetTenthsOfMS( ( delta < 0 ) ? -1 : 1 );
	}

	// If either side infinite, doesn't matter what "side" we are own, grow the bigger (non-zero) falloff amount...
	if ( ts->IsEitherInfinite() )
	{
		leftFalloff = MAX( leftFalloff, rightFalloff );
		rightFalloff = leftFalloff;
	}

	if ( side == 0 )
	{
		leftFalloff += tDelta;
		leftFalloff = max( leftFalloff, DMETIME_ZERO );
		rightFalloff = leftFalloff;
	}
	else
	{
		rightFalloff += tDelta;
		rightFalloff = max( rightFalloff, DMETIME_ZERO );
		leftFalloff = rightFalloff;
	}

	CDisableNotifyScopeGuard notify;
	CAppUndoScopeGuard sg( 0, "Mousewheel Time Selection", UNDO_CHAIN_MOUSEWHEEL_SCALE_TIMESELECTION );
	// Note that we reclamp to infinite as needed
	DmeTime_t tLeft  = ts->IsInfinite( 0 ) ? DMETIME_MINTIME : doc->SnapTimeToFrame( t[ TS_LEFT_HOLD ] - leftFalloff );
	DmeTime_t tRight = ts->IsInfinite( 1 ) ? DMETIME_MAXTIME : doc->SnapTimeToFrame( t[ TS_RIGHT_HOLD ] + rightFalloff );
	ts->SetAbsFalloff( curtime, 0, tLeft );
	ts->SetAbsFalloff( curtime, 1, tRight );
	m_pPage->UpdateModificationTimeSelection();
	sg.Release();

	m_pPage->UpdateTimeSelection();
	// g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CTimeSelectionUIPanel::HandleMouseWheel\n" );
}

const char *CTimeSelectionUIPanel::NameForFilter( int filter )
{
	switch ( filter )
	{
	default:
		break;
	case FILTER_SMOOTH:
		return "Smooth";
	case FILTER_JITTER:
		return "Jitter";
	}
	return "???";
}


//-----------------------------------------------------------------------------
// Preview mode
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::ActivateDragOps( bool bEnable )
{
	for ( int i = 0; i < DRAG_OP_RESIZE_COUNT; ++i )
	{
		m_pResizeDragOpPanel[i]->SetVisible( bEnable );
	}
	for ( int i = 0; i < DRAG_OP_MAINTAIN_COUNT; ++i )
	{
		m_pMaintainDragOpPanel[i]->SetVisible( bEnable );
	}
	for ( int i = 0; i < 2; ++i )
	{
		m_pMaintainAllDragOpPanel[i]->SetVisible( bEnable );
	}
}


void CTimeSelectionUIPanel::OnMouseDragStarted()
{
}

void CTimeSelectionUIPanel::OnMouseDragFinished()
{
}

void CTimeSelectionUIPanel::OnMouseDragContinued()
{
}

void CTimeSelectionUIPanel::RequestFocus( int direction /*= 0*/ )
{
	m_pPage->RequestFocus( direction );
}

void CTimeSelectionUIPanel::OpenContextMenu()
{
	// Make sure no undo entries are added, HasSnapshot
	// will potentially create the snapshot array.
	CDisableUndoScopeGuard disableUndoSg; 

	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	m_hContextMenu = new Menu( this, "ActionMenu" );


	int id;

	AddMenuItem( m_hContextMenu, "#IFM_TS_Smooth", new KeyValues( "OnSmooth" ), "ts_smooth" );
	AddMenuItem( m_hContextMenu, "#IFM_TS_Jitter", new KeyValues( "OnJitter" ), "ts_jitter" );

	Menu *sub = new Menu( m_hContextMenu, "#IFM_TS_FilterType" );
	for ( int i = 0; i < NUM_FILTERS; ++i )
	{
		char sz[ 32 ];
		Q_snprintf( sz, sizeof( sz ), "#IFM_Filter%s", NameForFilter( i ) );
		int id =  sub->AddCheckableMenuItem( sz, new KeyValues( "OnSetFilter", "filter", i ), this );
		sub->SetMenuItemChecked( id, ( i == m_nFilter ) ? true : false );
	}

	m_hContextMenu->AddCascadingMenuItem( "#IFM_TS_FilterType", this, sub );
	m_hContextMenu->AddSeparator();

	m_hContextMenu->AddMenuItem( "#IFM_TS_BackgroundColor", new KeyValues( "OnBackgroundColor" ), this );
	m_hContextMenu->AddSeparator();

	AddMenuItem( m_hContextMenu, "#IFM_TS_Cut", new KeyValues( "OnCut" ), "ts_cut" );
	AddMenuItem( m_hContextMenu, "#IFM_TS_Copy", new KeyValues( "OnCopy" ), "ts_copy" );
	id = AddMenuItem( m_hContextMenu, "#IFM_TS_Paste", new KeyValues( "OnPaste" ), "ts_paste" );
	m_hContextMenu->SetItemEnabled( id, ClipboardHasCurveData() );
	id = AddMenuItem( m_hContextMenu, "#IFM_TS_PasteReverse", new KeyValues( "OnPasteReverse" ), "ts_pastereverse" );
	m_hContextMenu->SetItemEnabled( id, ClipboardHasCurveData() );

	m_hContextMenu->AddSeparator();
	AddMenuItem( m_hContextMenu, "#IFM_Snapshot", new KeyValues( "OnSnapshot" ), NULL );

	m_hContextMenu->AddSeparator();
	AddMenuItem( m_hContextMenu, "#IFM_TS_Simplify", new KeyValues( "OnResimplify" ), NULL );
	AddMenuItem( m_hContextMenu, "#IFM_TS_Center", new KeyValues( "OnCenter" ), "ts_center" );

	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get() );
}

int CTimeSelectionUIPanel::AddMenuItem( Menu *pContextMenu, const char *pszItemText, KeyValues *pMessage, const char *pszKeybindingName )
{
	int itemid = pContextMenu->AddMenuItem( pszItemText, pMessage, m_pPage );
	if ( !pszKeybindingName )
		return itemid;

	CUtlVector< BoundKey_t * > list;
	LookupBoundKeys( pszKeybindingName, list );
	if ( list.Count() <= 0 )
		return itemid;

	BoundKey_t *kb = list[ 0 ];
	Assert( kb );

	// Found it, now convert to binding string
	// First do modifiers
	wchar_t sz[ 256 ];
	wcsncpy( sz, Panel::KeyCodeModifiersToDisplayString( (KeyCode)kb->keycode, kb->modifiers ), 256 );
	sz[ 255 ] = L'\0';

	char ansi[ 512 ];
	g_pVGuiLocalize->ConvertUnicodeToANSI( sz, ansi, sizeof( ansi ) );
	pContextMenu->SetCurrentKeyBinding( itemid, ansi );
	return itemid;
}

bool CTimeSelectionUIPanel::ClipboardHasCurveData()
{
	if ( !g_pDataModel->HasClipboardData() )
		return false;

	CUtlVector< KeyValues * > list;
	g_pDataModel->GetClipboardData( list );
	int c = list.Count();
	if ( c == 0 )
	{
		return false;
	}

	for ( int i = 0; i < c; ++i )
	{
		KeyValues *kv = list[ i ];
		Assert( kv );
		if ( !Q_stricmp( kv->GetName(), "ControlLayers" ) )
		{
			return true;
		}
	}
	return false;
}

void CTimeSelectionUIPanel::OnSetFilter( int filter )
{
	m_nFilter = filter;
	Msg( "Filter set to %s\n", NameForFilter( m_nFilter ) );
}


//-----------------------------------------------------------------------------
// Called from an item in the action menu
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::OnBackgroundColor( )
{
	Color c = CDmeUserSettings::GetSettingsValue< Color >( "uiSettings\\animationSetOverlayBackground", Color( 0, 0, 0, 192 ) );

	CColorPickerFrame *pColorPicker = new CColorPickerFrame( this, "Choose Background Color" );
	pColorPicker->AddActionSignalTarget( this );
	pColorPicker->DoModal( c );
}


//-----------------------------------------------------------------------------
// Called from CColorPickerFrame above
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::OnColorPickerPicked( KeyValues *params )
{
	Color c = params->GetColor( "color" );
	CDmeUserSettings::SetSettingsValue( "uiSettings\\animationSetOverlayBackground", c );
}


bool CTimeSelectionUIPanel::IsMouseInBookmarkArea()
{
	int x, y;
	input()->GetCursorPos( x, y );
	ScreenToLocal( x, y );

	return input()->IsKeyDown( PLACE_BOOKMARK_KEY ) || y < TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER;
}

bool CTimeSelectionUIPanel::IsMouseOverBookmark()
{
	if ( input()->IsKeyDown( PLACE_BOOKMARK_KEY ) )
		return true;

	int x, y;
	input()->GetCursorPos( x, y );
	ScreenToLocal( x, y );

#ifdef _DEBUG
	int px = x, py = y;
	LocalToScreen( px, py );
	m_pPage->GetPage()->ScreenToLocal( px, py );
	Assert( x == px && y == py );
#endif

	if ( y >= TIMELINE_TICK_TRACK_HEIGHT + TIMELINE_BORDER )
		return false;

	return m_pPage->GetPage()->GetBookmarkAtPixel( x ) != NULL;
}


void CTimeSelectionUIPanel::OnMouseDoublePressed( vgui::MouseCode code )
{
	if ( IsMouseInBookmarkArea() )
	{
		m_pPage->GetPage()->OnMouseDoublePressed( code );
		return;
	}

	BaseClass::OnMouseDoublePressed( code );
}

void CTimeSelectionUIPanel::OnMousePressed( vgui::MouseCode code )
{
	// pass mouse events in the bookmark area to the timeline page and don't try to handle them ourself
	if ( IsMouseInBookmarkArea() )
	{
		m_pPage->GetPage()->OnMousePressed( code );
		return;
	}

	BaseClass::OnMousePressed( code );
	RequestFocus();

	if ( code == MOUSE_RIGHT )
	{
		// Show context menu
		OpenContextMenu();
		return;
	}

	m_pPage->GetPage()->OnMousePressed( code );
}

//-----------------------------------------------------------------------------
// Cursor movement handler
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::OnCursorMoved( int x, int y )
{
	if ( IsMouseInBookmarkArea() )
	{
		LocalToScreen( x, y );
		m_pPage->GetPage()->ScreenToLocal( x, y );
		m_pPage->GetPage()->OnCursorMoved( x, y );
		return;
	}

	BaseClass::OnCursorMoved( x, y );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : code - 
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::OnMouseReleased( vgui::MouseCode code )
{
	if ( IsMouseInBookmarkArea() )
	{
		m_pPage->GetPage()->OnMouseReleased( code );
		return;
	}

	BaseClass::OnMouseReleased( code );
}


void CTimeSelectionUIPanel::OnThink()
{
	BaseClass::OnThink();

	CMovieDoc *pDoc = m_pPage->GetDocument();
	if ( !pDoc )
		return;

	// Update the preview mode, and enable or disable the drag operations 
	// based on the preview state if the preview state has changed.
	if ( m_pPage && m_pPage->GetPage() )
	{
		bool inPreview = m_pPage->GetPage()->InPreviewMode();
		if ( inPreview != m_bInPreviewMode )
		{
			m_bInPreviewMode = inPreview;
			ActivateDragOps( !m_bInPreviewMode );
		}

		if ( inPreview == true )
			return;
	}

	CDmeTimeSelection *ts = m_pPage->GetTimeSelection();
	Assert( ts );
	if ( !ts )
		return;

	HandleMouseWave();
}


//-----------------------------------------------------------------------------
// Purpose: Handle the processing of mouse waving input
//-----------------------------------------------------------------------------
void CTimeSelectionUIPanel::HandleMouseWave()
{	
	int x, y;
	input()->GetCursorPos( x, y );
	bool bIsWithinWindow = IsWithin( x, y );

	WaveOp_t newWaveOp = CTimeSelectionWaveOpTable::GetWaveOperationForKeys();

	if ( bIsWithinWindow && ( newWaveOp != WAVE_OP_NONE ) )
	{
		if ( ( m_nCurrentWaveOp == WAVE_OP_NONE ) && ( !GetDragMgr().IsDragging() ) )
		{			
			m_nCurrentWaveOp = newWaveOp;
			int operationIndex = m_WaveOpIndices[ m_nCurrentWaveOp ];
			if ( operationIndex >= 0 )
			{
				GetDragMgr().StartOperation( this, operationIndex, MOUSE_LEFT );
			}
		}
	}
	else if ( m_nCurrentWaveOp != WAVE_OP_NONE )
	{
		GetDragMgr().FinishOperation( MOUSE_LEFT );
		m_nCurrentWaveOp = WAVE_OP_NONE;
	}
}


void CTimeSelectionUIPanel::OnCurve( int curve, bool bForceBilateral )
{
	CUndoScopeGuard undoSg( "Change falloff type" );

	int itype = curve;
	switch ( curve )
	{
	default:
		return;
	case 1:
		itype = INTERPOLATE_LINEAR_INTERP;
		break;
	case 2:
		itype = INTERPOLATE_EASE_IN;
		break;
	case 3:
		itype = INTERPOLATE_EASE_OUT;
		break;
	case 4:
		itype = INTERPOLATE_EASE_INOUT;
		break;
	}

	int sides = 0x3;

	int mx, my;
	input()->GetCursorPos( mx, my );
	m_pPage->ScreenToLocal( mx, my );

	// Fixme, should this be in localtime?
	DmeTime_t t = m_pPage->GetDocument()->GetTime();

	int p[ 4 ];
	m_pPage->GetPixelsForTimes( t, p );

	if ( mx <= p[ 1 ] - 16 )
	{
		sides = 0x1;
	}
	else if ( mx >= p[ 2 ] + 16 )
	{
		sides = 0x2;
	}

	// Force both sides?
	if ( bForceBilateral )
	{
		sides = 0x3;
	}

	char sz[ 256 ];
	sz[ 0 ] = 0;

	CAppUndoScopeGuard guard( 0, "Change Falloff Type" );
	for ( int side = 0 ; side <= 1; ++side )
	{
		if ( !((side + 1) & sides ) )
			continue;
		if ( side == 0 )
		{
			Q_strncpy( sz, "left", sizeof( sz ) );
		}
		else
		{
			if ( sz[ 0 ] )
			{
				Q_strncat( sz, " + right", sizeof( sz ), COPY_ALL_CHARACTERS );
			}
			else
			{
				Q_strncpy( sz, "right", sizeof( sz ) );
			}
		}

		m_pPage->GetTimeSelection()->SetFalloffInterpolatorType( side, itype );
	}
	guard.Release();

	DevMsg( "Falloff type '%s', %s side(s)\n", Interpolator_NameForInterpolator( itype, true ), sz );

	m_pPage->UpdateTimeSelection();
	m_pPage->UpdateModificationTimeSelection();
}


void CTimeSelectionUIPanel::StartTimeMoveOperation()
{
	CMouseDraggablePanel *mdp = dynamic_cast< CMouseDraggablePanel * >( m_pMaintainDragOpPanel[ OPTYPE_HOLD_MAINTAIN - OPTYPE_FIRST_MAINTAIN ] );
	if ( mdp )
	{
		// Note, force this to bypass the "over bookmark" check in CTSDragPanel and call the baseclass function since
		//  the way we get into here is to alt-click a bookmark to start time shifting it
		CForceModifiersScope guard( MODIFIER_ALT );
		mdp->CMouseDraggablePanel::OnMousePressed( MOUSE_LEFT );
	}
}