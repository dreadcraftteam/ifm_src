//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#include "cbase.h"
#include "ifm_inoutthumb.h"
#include "ifm_mouseoperations.h"
#include "vgui/Cursor.h"
#include "vgui/ISurface.h"
#include "moviemaker.h"
#include "tier1/KeyValues.h"
#include "movieobjects/dmeclip.h"
#include "ClipEditorTimelinePage.h"

using namespace vgui;

// If end time of one clip trail start time of next clip by this much, don't consider clips "joined"
#define MAX_CLIP_INOUT_EPSILON	DmeTime_t( 0.1f )

CInOutThumb::CInOutThumb( Panel *parent, IUpdateClip *update, CClipEditorTimelinePage *page, const char *name, bool leftEdge, CDmeTrackGroup *pTrackGroup ) : 
	BaseClass( parent, name ),
	m_pPage( page ),
	m_pUpdate( update ),
	m_pInOutDrag_Roll_Stick( new CInOutOperation( CInOutOperation::ROLL_STICK, "In/Out Roll Stick", page, update, this ) ),
	m_pInOutDrag_Roll_Roll( new CInOutOperation( CInOutOperation::ROLL_ROLL, "In/Out Roll Roll", page, update, this ) ),
	m_pInOutDrag_Stick_Stick( new CInOutOperation( CInOutOperation::STICK_STICK, "In/Out Stick Stick", page, update, this ) ),
	m_pInOutDrag_Stick_Roll( new CInOutOperation( CInOutOperation::STICK_ROLL, "In/Out Stick Roll", page, update, this ) ),
	m_pInOutDrag_Scale_Scale( new CInOutOperation( CInOutOperation::SCALE_SCALE, "In/Out Scale Scale", page, update, this ) ),
	m_pPrevClip( 0 ),
	m_pNextClip( 0 ),
	m_bLeft( leftEdge ),
	m_pSibling( 0 ),
	m_hTrackGroup( pTrackGroup ),
	m_pDoc( 0 )
{
	SetCursor( vgui::dc_sizewe );

	SetKeyBoardInputEnabled( false );

	// Don't initiate a drag if mouse is on top of grow thumb
	SetBlockDragChaining( true );
	SetPaintEnabled( false );
	SetPaintBorderEnabled( false );
	SetPaintBackgroundEnabled( false );

	SetCursor( surface()->CreateCursorFromFile( "resource/ifm_inout.cur" ) );

	// Add operations
	GetDragMgr().AddOperation( m_pInOutDrag_Roll_Roll,		MOUSE_LEFT, 0,									surface()->CreateCursorFromFile( "resource/ifm_inout_rr.cur" ) );
	GetDragMgr().AddOperation( m_pInOutDrag_Roll_Stick,		MOUSE_LEFT, MODIFIER_ALT,						surface()->CreateCursorFromFile( "resource/ifm_inout_rs.cur" ) );
	GetDragMgr().AddOperation( m_pInOutDrag_Stick_Roll,		MOUSE_LEFT, MODIFIER_CONTROL,					surface()->CreateCursorFromFile( "resource/ifm_inout_sr.cur" ) );
	GetDragMgr().AddOperation( m_pInOutDrag_Stick_Stick,	MOUSE_LEFT, MODIFIER_CONTROL | MODIFIER_ALT,	surface()->CreateCursorFromFile( "resource/ifm_inout_ss.cur" ) );
	GetDragMgr().AddOperation( m_pInOutDrag_Scale_Scale,	MOUSE_LEFT, MODIFIER_CONTROL | MODIFIER_ALT | MODIFIER_SHIFT,	surface()->CreateCursorFromFile( "resource/ifm_inout_scale.cur" ) );

	g_pMovieMaker->AddDocumentChangedListener( this );
}

CInOutThumb::~CInOutThumb()
{
	GetDragMgr().RemoveAllOperations();
	delete m_pInOutDrag_Roll_Roll;
	delete m_pInOutDrag_Roll_Stick;
	delete m_pInOutDrag_Stick_Roll;
	delete m_pInOutDrag_Stick_Stick;
	delete m_pInOutDrag_Scale_Scale;
}

void CInOutThumb::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

void CInOutThumb::OnMouseDragStarted()
{
	CallParentFunction( new KeyValues( "MouseDragStarted" ) );
	if ( m_pSibling )
	{
		m_pSibling->CallParentFunction( new KeyValues( "MouseDragStarted" ) );
	}
}

void CInOutThumb::OnMouseDragFinished()
{
	CAppNotifyScopeGuard datachanged( "CInOutThumb::OnMouseDragFinished", 
		NOTIFY_CHANGE_ATTRIBUTE_VALUE | NOTIFY_SETDIRTYFLAG );

	CallParentFunction( new KeyValues( "MouseDragFinished" ) );
	if ( m_pSibling )
	{
		m_pSibling->CallParentFunction( new KeyValues( "MouseDragFinished" ) );
	}
}

void CInOutThumb::OnMouseDragContinued()
{
	CDisableNotifyScopeGuard datachanged;
	CallParentFunction( new KeyValues( "MouseDragContinued" ) );
}

CDmeClip *CInOutThumb::GetPrevClip()
{
	return m_pPrevClip;
}

CDmeClip *CInOutThumb::GetNextClip()
{
	return m_pNextClip;
}

void CInOutThumb::SetPrevClip( CDmeClip *clip )
{
	m_pPrevClip = clip;

	m_pInOutDrag_Roll_Stick->SetPrevClip( clip );
	m_pInOutDrag_Roll_Roll->SetPrevClip( clip );
	m_pInOutDrag_Stick_Stick->SetPrevClip( clip );
	m_pInOutDrag_Stick_Roll->SetPrevClip( clip );
	m_pInOutDrag_Scale_Scale->SetPrevClip( clip );
}

void CInOutThumb::SetNextClip( CDmeClip *clip )
{
	m_pNextClip = clip;

	m_pInOutDrag_Roll_Stick->SetNextClip( clip );
	m_pInOutDrag_Roll_Roll->SetNextClip( clip );
	m_pInOutDrag_Stick_Stick->SetNextClip( clip );
	m_pInOutDrag_Stick_Roll->SetNextClip( clip );
	m_pInOutDrag_Scale_Scale->SetNextClip( clip );
}

void CInOutThumb::SetSibling( CInOutThumb *sibling )
{
	m_pSibling = sibling;
}

CInOutThumb *CInOutThumb::GetSibling()
{
	return m_pSibling;
}

HCursor CInOutThumb::GetCursor()
{
	if ( !IsClickable() )
		return vgui::dc_arrow;

	return BaseClass::GetCursor();
}

bool CInOutThumb::IsClickable()
{
	if ( !m_pSibling )
		return false;

	if ( !m_pNextClip || !m_pPrevClip )
		return false;

	DmeTime_t dt = m_pNextClip->GetStartTime() - m_pPrevClip->GetEndTime();
	if ( abs( dt ) >= MAX_CLIP_INOUT_EPSILON )
	{
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : code - 
//-----------------------------------------------------------------------------
void CInOutThumb::OnMousePressed( vgui::MouseCode code )
{
	// Clicking this thumb pauses playback
	if ( m_pDoc )
	{
		m_pDoc->Pause();
	}

	if ( !IsClickable() )
		return;

	BaseClass::OnMousePressed( code );
}