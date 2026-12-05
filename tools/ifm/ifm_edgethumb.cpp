//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "ifm_edgethumb.h"
#include "vgui_controls/Panel.h"
#include "ClipEditorTimelinePage.h"
#include "vgui/Cursor.h"
#include "rollstickhelper.h"
#include "ifm_mouseoperations.h"
#include "vgui/ISurface.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"

using namespace vgui;

CBaseEdgeThumb::CBaseEdgeThumb( Panel *parent, CClipEditorTimelinePage *page, IUpdateClip *update, const char *name, CDmeTrackGroup *pTrackGroup )
	: BaseClass( parent, name ),
	m_pPage( page ),
	m_pUpdate( update ),
	m_hClip( 0 ),
	m_hTrackGroup( pTrackGroup ),
	m_nBgTextureId1( -1 ),
	m_nBgTextureId2( -1 ),
	m_nBgTextureId3( -1 ),
	m_nBgTextureId4( -1 )
{
	SetKeyBoardInputEnabled( false );

	// Don't initiate a drag if mouse is on top of grow thumb
	SetBlockDragChaining( true );
	SetPaintEnabled( false );
	SetPaintBorderEnabled( false );
	SetPaintBackgroundEnabled( false );

	SetCursor( vgui::dc_sizeall );
}

void CBaseEdgeThumb::OnMousePressed( vgui::MouseCode code )
{
	// Clicking this thumb pauses playback
	CMovieDoc *doc = m_pPage->GetDocument();
	if ( doc )
	{
		doc->Pause();
	}

	BaseClass::OnMousePressed( code );
}

void CBaseEdgeThumb::SetClip( CDmeClip *clip )
{
	m_hClip = clip;
}

CDmeClip *CBaseEdgeThumb::GetClip( void )
{
	return m_hClip;
}

void CBaseEdgeThumb::OnMouseDragStarted()
{
	CallParentFunction( new KeyValues( "MouseDragStarted" ) );
}

void CBaseEdgeThumb::OnMouseDragFinished()
{
	CallParentFunction( new KeyValues( "MouseDragFinished" ) );
}

void CBaseEdgeThumb::OnMouseDragContinued()
{
	CallParentFunction( new KeyValues( "MouseDragContinued" ) );
}

void CBaseEdgeThumb::DrawSequenceThumb( int xpos, int ypos, int w, int h, bool leftSide, int cornerTextureId[4], const Color& fillColor, bool drawTicks )
{
	int cornerWide, cornerTall;
	surface()->DrawGetTextureSize( cornerTextureId[0], cornerWide, cornerTall );

	// 1 == tl, 2 = tr, 3 = br, 4 = bl
	int topTexture = leftSide ? cornerTextureId[0] : cornerTextureId[1];
	int bottomTexture = leftSide ? cornerTextureId[3] : cornerTextureId[2];

	int x = xpos + ( leftSide ? 0 : w - cornerWide );
	int extraPixels = w - cornerWide;

	surface()->DrawSetColor( fillColor );	

	surface()->DrawSetTexture(topTexture);
	surface()->DrawTexturedRect(x, ypos, x + cornerWide, ypos + cornerTall);

	surface()->DrawSetTexture(bottomTexture);
	surface()->DrawTexturedRect(x, ypos + h - cornerTall, x + cornerWide, ypos + h);

	surface()->DrawFilledRect( xpos, ypos + cornerTall, xpos + w, ypos + h - cornerTall );
	if ( extraPixels > 0 )
	{
		int x = xpos + ( leftSide ? cornerWide : 0 );

		surface()->DrawFilledRect( x, ypos + 0, x + extraPixels, ypos + cornerTall );
		surface()->DrawFilledRect( x, ypos + h - cornerTall, x + extraPixels, ypos + h );
	}

	if ( !drawTicks )
		return;

	surface()->DrawSetColor( Color( 100, 100, 125, 255 ) );

	int midx = xpos + w / 2;

	int y1 = ypos + h * 0.2;
	int y2 = ypos + h - y1;

	for ( x = midx - 1; x <= midx + 1; x += 2 )
	{
		surface()->DrawFilledRect( x, y1, x+1, y2 );
	}
}

CInThumb::CInThumb( Panel *parent, CClipEditorTimelinePage *page, IUpdateClip *update, const char *name, CDmeTrackGroup *pTrackGroup ) :
	BaseClass( parent, page, update, name, pTrackGroup ),
	m_pInDrag_Roll( new CEdgeOperation( CEdgeOperation::IN_ROLL, "Roll In", page, update, pTrackGroup ) ),
	m_pInDrag_Stick( new CEdgeOperation( CEdgeOperation::IN_STICK, "Stick In", page, update, pTrackGroup ) ),
	m_pInDrag_Scale( new CEdgeOperation( CEdgeOperation::IN_SCALE, "Scale In", page, update, pTrackGroup ) ),
	m_pInDrag_CreateGap( new CEdgeOperation( CEdgeOperation::IN_CREATE_GAP, "Create Gap In", page, update, pTrackGroup ) )
{
	SetCursor( surface()->CreateCursorFromFile( "resource/ifm_dragin_roll.cur" ) );

	GetDragMgr().AddOperation( m_pInDrag_Roll,		MOUSE_LEFT,	0,					surface()->CreateCursorFromFile( "resource/ifm_dragin_roll.cur" ) );
	GetDragMgr().AddOperation( m_pInDrag_Stick,		MOUSE_LEFT,	MODIFIER_ALT,		surface()->CreateCursorFromFile( "resource/ifm_dragin.cur" ) );
	GetDragMgr().AddOperation( m_pInDrag_CreateGap,	MOUSE_LEFT,	MODIFIER_CONTROL,	surface()->CreateCursorFromFile( "resource/ifm_dragin_creategap.cur" ) );
	GetDragMgr().AddOperation( m_pInDrag_Scale,		MOUSE_LEFT,	MODIFIER_CONTROL | MODIFIER_ALT | MODIFIER_SHIFT,	surface()->CreateCursorFromFile( "resource/ifm_dragin_scale.cur" ) );
}

CInThumb::~CInThumb()
{
	GetDragMgr().RemoveAllOperations();
	delete m_pInDrag_Roll;
	delete m_pInDrag_Stick;
	delete m_pInDrag_Scale;
	delete m_pInDrag_CreateGap;
}

void CInThumb::SetClip( CDmeClip *clip )
{
	BaseClass::SetClip( clip );
	m_pInDrag_Roll->SetClip( clip );
	m_pInDrag_Stick->SetClip( clip );
	m_pInDrag_Scale->SetClip( clip );
	m_pInDrag_CreateGap->SetClip( clip );
}

COutThumb::COutThumb( Panel *parent, CClipEditorTimelinePage *page, IUpdateClip *update, const char *name, CDmeTrackGroup *pTrackGroup ) :
	BaseClass( parent, page, update, name, pTrackGroup ),
	m_pOutDrag_Roll( new CEdgeOperation( CEdgeOperation::OUT_ROLL, "Roll Out", page, update, pTrackGroup ) ),
	m_pOutDrag_Stick( new CEdgeOperation( CEdgeOperation::OUT_STICK, "Stick Out", page, update, pTrackGroup ) ),
	m_pOutDrag_Scale( new CEdgeOperation( CEdgeOperation::OUT_SCALE, "Scale Out", page, update, pTrackGroup ) ),
	m_pOutDrag_CreateGap( new CEdgeOperation( CEdgeOperation::OUT_CREATE_GAP, "Create Gap Out", page, update, pTrackGroup ) )
{
	SetCursor( surface()->CreateCursorFromFile( "resource/ifm_dragout_roll.cur" ) );

	GetDragMgr().AddOperation( m_pOutDrag_Roll,			MOUSE_LEFT,	0,					surface()->CreateCursorFromFile( "resource/ifm_dragout_roll.cur" ) );
	GetDragMgr().AddOperation( m_pOutDrag_Stick,		MOUSE_LEFT,	MODIFIER_ALT,		surface()->CreateCursorFromFile( "resource/ifm_dragout.cur" ) );
	GetDragMgr().AddOperation( m_pOutDrag_CreateGap,	MOUSE_LEFT,	MODIFIER_CONTROL,	surface()->CreateCursorFromFile( "resource/ifm_dragout_creategap.cur" ) );
	GetDragMgr().AddOperation( m_pOutDrag_Scale,		MOUSE_LEFT,	MODIFIER_CONTROL | MODIFIER_ALT | MODIFIER_SHIFT,	surface()->CreateCursorFromFile( "resource/ifm_dragout_scale.cur" ) );
}

COutThumb::~COutThumb()
{
	GetDragMgr().RemoveAllOperations();
	delete m_pOutDrag_Roll;
	delete m_pOutDrag_Stick;
	delete m_pOutDrag_Scale;
	delete m_pOutDrag_CreateGap;
}

void COutThumb::SetClip( CDmeClip *clip )
{
	BaseClass::SetClip( clip );
	m_pOutDrag_Roll->SetClip( clip );
	m_pOutDrag_Stick->SetClip( clip );
	m_pOutDrag_Scale->SetClip( clip );
	m_pOutDrag_CreateGap->SetClip( clip );
}

CSequenceInThumb::CSequenceInThumb( vgui::Panel *parent, CClipEditorTimelinePage *page, IUpdateClip *update, const char *name, CDmeTrackGroup *pTrackGroup, DmeClipType_t bgColorType )
	: BaseClass( parent, page, update, name, pTrackGroup ),
	m_bgType( bgColorType )
{
	SetPaintBackgroundEnabled( true );
}

void CSequenceInThumb::PaintBackground()
{
	int w, h;
	GetSize( w, h );
	int textures[ 4 ];
	textures[ 0 ] = m_nBgTextureId1;
	textures[ 1 ] = m_nBgTextureId2;
	textures[ 2 ] = m_nBgTextureId3;
	textures[ 3 ] = m_nBgTextureId4;

	DrawSequenceThumb( 0, 0, w, h, true, textures, GetBgColor(), true );
}

void CSequenceInThumb::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	switch ( m_bgType )
	{
	default:
	case DMECLIP_FILM:
		SetBgColor( pScheme->GetColor( "FilmStrip.FilmBgColor", Color( 75, 75, 220, 128 ) ) );
		break;
	case DMECLIP_SOUND:
		SetBgColor( pScheme->GetColor( "FilmStrip.AudioBgColor", Color( 75, 220, 75, 128 ) ) );
		break;
	case DMECLIP_FX:
		SetBgColor( pScheme->GetColor( "FilmStrip.FXBgColor", Color( 220, 75, 75, 128 ) ) );
		break;
	case DMECLIP_CHANNEL:
		SetBgColor( pScheme->GetColor( "FilmStrip.ChannelsBgColor", Color( 220, 220, 75, 128 ) ) );
		break;
	case DMECLIP_UNKNOWN:
		SetBgColor( pScheme->GetColor( "FilmStrip.UnknownBgColor", Color( 32, 32, 32, 32 ) ) );
		break;
	};
}

CSequenceOutThumb::CSequenceOutThumb( vgui::Panel *parent, CClipEditorTimelinePage *page, IUpdateClip *update, const char *name, CDmeTrackGroup *pTrackGroup, DmeClipType_t bgColorType )
	: BaseClass( parent, page, update, name, pTrackGroup ),
	m_bgType( bgColorType )
{
	SetPaintBackgroundEnabled( true );
}

void CSequenceOutThumb::PaintBackground()
{
	int w, h;
	GetSize( w, h );
	int textures[ 4 ];
	textures[ 0 ] = m_nBgTextureId1;
	textures[ 1 ] = m_nBgTextureId2;
	textures[ 2 ] = m_nBgTextureId3;
	textures[ 3 ] = m_nBgTextureId4;

	DrawSequenceThumb( 0, 0, w, h, false, textures, GetBgColor(), true );
}

void CSequenceOutThumb::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	switch ( m_bgType )
	{
	default:
	case DMECLIP_FILM:
		SetBgColor( pScheme->GetColor( "FilmStrip.FilmBgColor", Color( 75, 75, 220, 128 ) ) );
		break;
	case DMECLIP_SOUND:
		SetBgColor( pScheme->GetColor( "FilmStrip.AudioBgColor", Color( 75, 220, 75, 128 ) ) );
		break;
	case DMECLIP_FX:
		SetBgColor( pScheme->GetColor( "FilmStrip.FXBgColor", Color( 220, 75, 75, 128 ) ) );
		break;
	case DMECLIP_CHANNEL:
		SetBgColor( pScheme->GetColor( "FilmStrip.ChannelsBgColor", Color( 220, 220, 75, 128 ) ) );
		break;
	case DMECLIP_UNKNOWN:
		SetBgColor( pScheme->GetColor( "FilmStrip.UnknownBgColor", Color( 32, 32, 32, 32 ) ) );
		break;
	};
}

