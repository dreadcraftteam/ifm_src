//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#include "cbase.h"
#include "ClipTimeline.h"
#include "ClipEditorTimelinePage.h"
#include "FilmStripPanel.h"
#include "mousedragoperation.h"
#include "rollstickhelper.h"
#include "ifm_inoutthumb.h"
#include "ifm_edgethumb.h"
#include "ifm_mouseoperations.h"
#include "MouseMessageForwardingPanel.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmesound.h"
#include "movieobjects/dmetimeframe.h"
#include "vgui/MouseCode.h"
#include "vgui/ISurface.h"
#include "vgui/ISystem.h"
#include "vgui/IVGui.h"
#include "vgui_controls/expandbutton.h"
#include "vgui_controls/checkbutton.h"
#include "vgui_controls/splitter.h"
#include "vgui_controls/menu.h"
#include "vgui_controls/MessageBox.h"
#include "vgui_controls/textentry.h"
#include "vgui_controls/tooltip.h"
#include "dme_controls/soundpicker.h"
#include "matsys_controls/Picker.h"
#include "matsys_controls/vmtpicker.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMesh.h"
#include "iregistry.h"
#include "tier1/mempool.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "AnimationSetEditor.h"
#include "animsettimelineoverlaypanel.h"
#include "tier1/utlintervaltree.h"
#include "vgui_controls/textimage.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static const float REBUILD_NONFLOAT_LOGPREVIEW_INTERVAL = 1.0f;
static const int CLIPTIMELINE_DEFAULT_ITEM_HEIGHT = 26;
static const int CLIPTIMELINE_DEFAULT_ITEM_ROW_GAP = 4;

using namespace vgui;

const float DMECLIP_DEFAULT_SIZE = 26.0f;
const float DMEFILMCLIP_DEFAULT_SIZE = 50.0f;

static ConVar ifm_snapanimtime( "ifm_snapanimtime", "0.15", FCVAR_ARCHIVE, "How fast manipulated items snap to their new positions." );

struct WaveForm_t
{
	WaveForm_t() :
		pixel( 0 ),
		top( FLT_MAX ),
		bottom( FLT_MIN )
	{
	}

	int pixel;
	float top;
	float bottom;
};

class  CWaveFormCache
{
public:
	CWaveFormCache() :
		m_SoundName( 0 ),
		m_nWaveformWidth( 0 )
	{
	}

	void DrawWaveForm( char const *pszName, int waveStart, int waveWidth, int clipStart, int clipWidth, int parentStart, int parentWidth, int y, int h, const Color& clr, int nFadeOutPixels );

private:

	void	Rebuild();

	// Cache 'dirty' detection data (if any change, rebuild cache entry)
	FileNameHandle_t			m_SoundName;		// If this changes, the cache needs to be rebuild
	int							m_nWaveformWidth;	// this is how many pixels horizontally of data there is

	// Rendering data
	CUtlVector< WaveForm_t >	m_Lines;
};

#include "tier0/memdbgoff.h"

//-----------------------------------------------------------------------------
// Purpose: Describes the layout of a same game pic
//-----------------------------------------------------------------------------
class CTimeLinePanel : public CMouseDraggablePanel, public IUpdateClip
{
	DECLARE_FIXEDSIZE_ALLOCATOR( CTimeLinePanel );
	DECLARE_CLASS_SIMPLE( CTimeLinePanel, CMouseDraggablePanel );

public:
	CTimeLinePanel( Panel *pParent, CClipTimeline *timeline, CClipEditorTimelinePage *page, const char *pName, CDmeClip *pClip, bool bIsMultiTrack );
	~CTimeLinePanel();

	CDmeClip *GetClip();
	CDmeClip *GetNextClip();
	CDmeClip *GetPrevClip();

	virtual CClipEditorBasePage *GetBasePage();
	virtual void		UpdateClip( CDmeClip *clip, bool forceLayout = true );
	virtual void		ShiftAllClipsAfter( CDmeClip *clip, DmeTime_t dt );
	virtual int			GetVerticalCenter();
	virtual void		ForceLayout();

	CDmeClip			*GetCurrentClip();

	void				SetClipNeighbors( CDmeClip *pPrevClip, CDmeClip *pNextClip );
	void				UpdateClipLabels( const char *pName = NULL );
	void				SetPanelSelected( bool selected );

	const Color&		GetBorderColor() const;
	
	CDmeTrackGroup		*GetTrackGroup();

	bool				IsBeingDragged();
	void				SetDragOperationsEnabled( bool state );
	virtual void		OnCreateDragData( KeyValues *msg );
	virtual void		MarkForDeletion( );
	void				LayoutXPosOnly();
	bool				IsPerformingScaleOp();
	bool				IsChangingOffset();

	void				PaintExtendedMediaPreview();

	void				Init( CDmeClip *clip );

	void				SetSortKey( int nSortKey );
	int					GetSortKey() const;

	void				ComputeAndSetHeight();

protected:

	CMovieDoc			*GetDocument();

private:
	void				DrawHorizontalDashedLine( int x1, int x2, int y );
	void				DrawVerticalDashedLine( int x, int y1, int y2 );

	int					ChildMediaTimeToPixel( DmeTime_t time );
	int					LocalTimeToPixel( DmeTime_t time );

	virtual void		OnStartDragging();

	virtual void		PerformLayout();
	virtual void		PaintBackground();
	virtual void		OnMousePressed( MouseCode code );
	virtual void		OnMouseReleased( MouseCode code );
	virtual void		ApplySchemeSettings( IScheme *pScheme );
	virtual void		OnMouseDoublePressed( MouseCode code );
	virtual void		OnMouseWheeled( int delta );

	// For handling multiple selections...
	virtual void		OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables );

	virtual void		OnMouseDragFinished();

	// Can have cameras dropped onto it
	virtual void		OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool		IsDroppable( CUtlVector< KeyValues * >& msglist );

	virtual void		OnCursorEntered();

	void				NormalPaintBackground( bool fullyInsideActiveClip );
	void				PartialPaintBackground( int startx, int endx );
	bool				ShouldDrawWaveForm();
	bool				IsActiveClip();
	void				AttachClipToPanel( CDmeClip *pClip );
	void				DetachClipFromPanel( );

	void				UpdateInfoLabel();


private:
	CClipEditorTimelinePage		*m_pPage;
	CInsetMouseMessageForwardingPanel	*m_pTrapMouse;

	TextImage					*m_pClipNameTextImage;
	TextImage					*m_pClipTextTextImage;
	TextImage					*m_pOffsetTextImage;
	TextImage					*m_pDurationTextImage;
	TextImage					*m_pScaleTextImage;

	CInOutThumb					*m_pInOutThumbLeft;
	CInOutThumb					*m_pInOutThumbRight;

	CInThumb					*m_pInThumb;
	COutThumb					*m_pOutThumb;

	// things to change color when the selection changes
	Color						m_TextColor;

	// Selected
	Color						m_SelectedBorderColor;
	// Unselected
	Color						m_DefaultBorderColor;
	// Current (one of above)
	Color						m_BorderColor;

	Color						m_BgColor;
	Color						m_ActiveBgColor;

	CDmeHandle< CDmeClip >		m_hClip;
	CDmeHandle< CDmeClip >		m_hNextClip;
	CDmeHandle< CDmeClip >		m_hPrevClip;

	CEdgeOperation				*m_pClipRoll;
	CEdgeOperation				*m_pClipScale;
	CEdgeOperation				*m_pClipRollStickRoll;

	CClipTimeline				*m_pTimeLine;

	bool						m_bSelected : 1;
	bool						m_bMultiTrack : 1;
	bool						m_bDirty : 1;

	int							m_nSortKey;

	CWaveFormCache	m_Cache;
};

#include "tier0/memdbgon.h"

DEFINE_FIXEDSIZE_ALLOCATOR( CTimeLinePanel, 256, CUtlMemoryPool::GROW_SLOW );

void CTimeLinePanel::OnCursorEntered()
{
	BaseClass::OnCursorEntered();

	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	if ( input()->IsMouseDown( MOUSE_MIDDLE ) )
	{
		doc->AddClipToSelection( SELECT_MOVIE, true, GetClip() );
	}
}


CTimeLinePanel::CTimeLinePanel( Panel *parent, CClipTimeline *timeline, CClipEditorTimelinePage *page, const char *pName, CDmeClip *pClip, bool bIsMultiTrack ) : 
	BaseClass( parent, pName ),
	m_pTimeLine( timeline ),
	m_hClip( 0 ),
	m_hNextClip( 0 ),
	m_hPrevClip( 0 ),
	m_bDirty( false ),
	m_pInOutThumbLeft( 0 ),
	m_pInOutThumbRight( 0 ),
	m_pInThumb( 0 ),
	m_pOutThumb( 0 ),
	m_bSelected( false ),
	m_bMultiTrack( bIsMultiTrack )
{
	m_pPage = page;
	m_pClipNameTextImage		= new TextImage( "" );
	m_pClipTextTextImage		= new TextImage( "" );
	m_pOffsetTextImage			= new TextImage( "" );
	m_pDurationTextImage		= new TextImage( "" );
	m_pScaleTextImage			= new TextImage( "" );

	if ( !m_bMultiTrack )
	{
		m_pInOutThumbLeft = new CInOutThumb( this, this, page, "InOutThumb", true, timeline->GetTrackGroup() );
		m_pInOutThumbLeft->SetZPos( 1 );
		m_pInOutThumbRight = new CInOutThumb( this, this, page, "InOutThumb", false, timeline->GetTrackGroup() );
		m_pInOutThumbRight->SetZPos( 1 );
	}

	m_pInThumb = new CInThumb( this, page, this, "InThumb", timeline->GetTrackGroup() );
	m_pInThumb->SetZPos( 1 );

	m_pOutThumb = new COutThumb( this, page, this, "OutThumb", timeline->GetTrackGroup() );
	m_pOutThumb->SetZPos( 1 );

	CDmeTrackGroup *pTrackGroup = timeline->GetTrackGroup();
	m_pClipRoll = new CEdgeOperation( CEdgeOperation::CLIP_ROLL, "Clip Roll", page, this, pTrackGroup );

	m_pClipScale = new CEdgeOperation( CEdgeOperation::CLIP_SCALE, "Clip Scale", page, this, pTrackGroup );

	m_pClipRollStickRoll = new CEdgeOperation( CEdgeOperation::CLIP_RSR, "Clip Roll Stick Roll", page, this, pTrackGroup );

	GetDragMgr().AddOperation( m_pClipRoll,				MOUSE_LEFT, MODIFIER_SHIFT | MODIFIER_CONTROL,	surface()->CreateCursorFromFile( "resource/ifm_cliproll.cur" ) );
	GetDragMgr().AddOperation( m_pClipRollStickRoll,	MOUSE_LEFT, MODIFIER_SHIFT | MODIFIER_ALT,		surface()->CreateCursorFromFile( "resource/ifm_cliprsr.cur" ) );
	GetDragMgr().AddOperation( m_pClipScale,			MOUSE_LEFT, MODIFIER_SHIFT | MODIFIER_ALT | MODIFIER_CONTROL, surface()->CreateCursorFromFile( "resource/ifm_clipscale.cur" ) );

	m_pTrapMouse = new CInsetMouseMessageForwardingPanel
	(
		this, 
		"MouseMessageForwardingPanel", 
		0,	// left inset (will be updated later in PerformLayout() )
		0	// right inset
	); 
	m_pTrapMouse->SetAutoSized( false );
	m_pTrapMouse->SetZPos(2);

	SetDragEnabled( true );
	SetDropEnabled( true );
	SetDragSTartTolerance( 0 );
	//SetStartDragWhenMouseExitsPanel( true );

	// Associate with specific CDmeClip
	Init( pClip );
}

CTimeLinePanel::~CTimeLinePanel()
{
	DetachClipFromPanel();

	GetDragMgr().RemoveAllOperations();
	delete m_pClipRoll;
	delete m_pClipRollStickRoll;
	delete m_pClipScale;

	delete m_pClipNameTextImage;
	delete m_pClipTextTextImage;
	delete m_pOffsetTextImage;
	delete m_pDurationTextImage;
	delete m_pScaleTextImage;
}

void CTimeLinePanel::Init( CDmeClip *pClip )
{
	m_pInThumb->SetClip( pClip );
	m_pOutThumb->SetClip( pClip );
	m_pClipRoll->SetClip( pClip );
	m_pClipScale->SetClip( pClip );
	m_pClipRollStickRoll->SetClip( pClip );

	DetachClipFromPanel();
	AttachClipToPanel( pClip );
	UpdateClipLabels();

	// Test code
	m_nSortKey = -1;
}

void CTimeLinePanel::SetSortKey( int nSortKey )
{
	m_nSortKey = nSortKey;
}

int CTimeLinePanel::GetSortKey() const
{
	return m_nSortKey;
}

void CTimeLinePanel::AttachClipToPanel( CDmeClip *pClip )
{
	Assert( !m_hClip.Get() );

	m_hClip = pClip;

	CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pClip );
	if ( pSoundClip )
	{
		GetTooltip()->SetText( pSoundClip->m_Sound->m_SoundName );
		GetTooltip()->SetTooltipFormatToSingleLine();
	}

	HPanel hPanel = ivgui()->PanelToHandle( GetVPanel() );

	CDisableUndoScopeGuard sg;
	CDmAttribute *pAttribute = m_hClip->AddAttribute( "panelHandle", AT_INT );
	pAttribute->RemoveFlag( FATTRIB_READONLY );
	pAttribute->SetValue<int>( hPanel );
	pAttribute->AddFlag( FATTRIB_READONLY | FATTRIB_NEVERCOPY | FATTRIB_DONTSAVE | FATTRIB_HIDDEN );
}

void CTimeLinePanel::DetachClipFromPanel( )
{
	CDisableUndoScopeGuard sg;
	CDmAttribute *pAttribute = m_hClip.Get() ? m_hClip->GetAttribute( "panelHandle" ) : NULL;
	if ( pAttribute )
	{
#ifdef _DEBUG
		int hAttachedPanel = pAttribute->GetValue<int>();
		Assert ( ( hAttachedPanel == INVALID_PANEL ) || ( ivgui()->PanelToHandle( GetVPanel() ) == *(HPanel*)&hAttachedPanel ) );
#endif

		pAttribute->RemoveFlag( FATTRIB_READONLY );
		pAttribute->SetValue<int>( INVALID_PANEL );
		pAttribute->AddFlag( FATTRIB_READONLY | FATTRIB_NEVERCOPY | FATTRIB_DONTSAVE );
	}

	CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( m_hClip );
	if ( pSoundClip )
	{
		GetTooltip()->SetText( "" );
	}

	m_hClip = NULL;
}

void CTimeLinePanel::MarkForDeletion( )
{
	DetachClipFromPanel();
	BaseClass::MarkForDeletion();
}

void CTimeLinePanel::SetDragOperationsEnabled( bool state )
{
	GetDragMgr().SetEnabled( state  );

	m_pInThumb->GetDragMgr().SetEnabled( state );
	m_pOutThumb->GetDragMgr().SetEnabled( state );
	if ( m_pInOutThumbLeft )
	{
		 m_pInOutThumbLeft->GetDragMgr().SetEnabled( state && m_pInOutThumbLeft->IsVisible() );
	}
	if ( m_pInOutThumbRight )
	{
		m_pInOutThumbRight->GetDragMgr().SetEnabled( state && m_pInOutThumbRight->IsVisible() );
	}
}

bool CTimeLinePanel::IsBeingDragged()
{
	if ( GetDragMgr().IsDragging() )
		return true;

	if ( m_pInThumb->GetDragMgr().IsDragging() )
		return true;

	if ( m_pOutThumb->GetDragMgr().IsDragging() )
		return true;

	if ( m_pInOutThumbLeft && m_pInOutThumbLeft->IsVisible() )
	{
		if ( m_pInOutThumbLeft->GetDragMgr().IsDragging() )
			return true;
		if ( m_pInOutThumbLeft->GetSibling() && m_pInOutThumbLeft->GetSibling()->GetDragMgr().IsDragging() )
            return true;
	}

	if ( m_pInOutThumbRight && m_pInOutThumbRight->IsVisible() )
	{
		if ( m_pInOutThumbRight->GetDragMgr().IsDragging() )
			return true;
		if ( m_pInOutThumbRight->GetSibling() && m_pInOutThumbRight->GetSibling()->GetDragMgr().IsDragging() )
            return true;
	}

	if ( GetTrackGroup()->IsFilmTrackGroup() && !GetTrackGroup()->GetForceMultiTrack() )
		return false; // workaround for filmclips - otherwise as soon as we click on them, they draw their media

	return BaseClass::IsBeingDragged();
}


//-----------------------------------------------------------------------------
// Does the channels clip contain an attribute we can drop onto?
//-----------------------------------------------------------------------------
static bool ChannelsClipHasAttribute( CDmeChannelsClip *pClip, CDmElement *pOwner, const char *pAttributeName, int nArrayIndex )
{
	if ( !pClip || !pOwner || !pAttributeName )
		return false;

	if ( !pOwner->HasAttribute( pAttributeName ) )
		return false;

	CDmAttribute *pAttribute = pOwner->GetAttribute( pAttributeName );
	int nCount = pClip->m_Channels.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeChannel *pChannel = pClip->m_Channels[i];

		// We can't have a from attribute for this to work; it's gotta come from a log
		if ( pChannel->GetFromAttribute() )
			continue;

		if ( pChannel->GetToAttribute() != pAttribute )
			continue;

		if ( pChannel->GetToArrayIndex() != nArrayIndex )
			continue;

		return true;
	}
	return false;
}


//-----------------------------------------------------------------------------
// Does the channels clip contain an attribute we can drop onto?
//-----------------------------------------------------------------------------
static void ChannelsClipAddLogEntry( CDmeChannelsClip *pClip, DmeTime_t parentTime, CDmElement *pOwner, const char *pAttributeName, int nArrayIndex )
{
	if ( !pClip || !pOwner || !pAttributeName )
		return;

	if ( !pOwner->HasAttribute( pAttributeName ) )
		return;

	CDmAttribute *pAttribute = pOwner->GetAttribute( pAttributeName );
	int nCount = pClip->m_Channels.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeChannel *pChannel = pClip->m_Channels[i];

		// We can't have a from attribute for this to work; it's gotta come from a log
		if ( pChannel->GetFromAttribute() )
			continue;

		if ( pChannel->GetToAttribute() != pAttribute )
			continue;

		if ( pChannel->GetToArrayIndex() != nArrayIndex )
			continue;

		CDmeLog *pLog = pChannel->GetLog();
		if ( !pLog )
			continue;

		DmeTime_t localTime = pClip->ToChildMediaTime( parentTime, false );
		pLog->SetKey( localTime, pAttribute, nArrayIndex );
	}
}


//-----------------------------------------------------------------------------
// Dropping stuff onto the panel
//-----------------------------------------------------------------------------
bool CTimeLinePanel::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	CMovieDoc *pDoc = m_pPage->GetDocument();
	if ( !pDoc )
		return false;

	if ( ( msglist.Count() == 1 ) &&
		msglist[ 0 ]->FindKey( "color" ) && 
		GetClip() )
	{
		return true;
	}

	if ( GetTrackGroup()->IsFilmTrackGroup() )
	{
		// Can have cameras dropped onto it if it's a SUBCLIP_FILM editor
		CUtlVector< CDmeCamera * > list;
		if ( IFM_IsDroppingElements< CDmeCamera >( list, msglist ) )
			return true;
		return false;
	}

	// Can have attributes dropped onto it if it's a SUBCLIP_CHANNELS editor
	if ( GetTrackGroup()->IsSubClipTypeAllowed( DMECLIP_CHANNEL ) )
	{
		CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( GetClip() );
		if ( !pChannelsClip )
			return false;

		int nCount = msglist.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			KeyValues *pData = msglist[ i ];

			CDmElement *pOwner = GetElement< CDmElement >( (DmElementHandle_t)pData->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) );
			const char *pAttributeName = pData->GetString( "attributeName", NULL );
			int nArrayIndex = pData->GetInt( "arrayIndex", -1 );
			if ( ChannelsClipHasAttribute( pChannelsClip, pOwner, pAttributeName, nArrayIndex ) )
				return true;
		}
		return false;
	}

	return false;
}

void CTimeLinePanel::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	CMovieDoc *pDoc = m_pPage->GetDocument();
	if ( !pDoc )
		return;

	CDmeClip *pClip = GetClip();
	if ( ( msglist.Count() == 1 ) && msglist[ 0 ]->FindKey( "color" ) && pClip )
	{
		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add key" );
		pDoc->SetClipColor( msglist[ 0 ]->GetColor( "color" ), 1, &pClip );
		return;
	}

	if ( GetTrackGroup()->IsFilmTrackGroup() )
	{
		CUtlVector< CDmeCamera * > cameras;
		if ( IFM_IsDroppingElements< CDmeCamera >( cameras, msglist ) )
		{
			CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip );

			// Only use first camera
			CDmeCamera *pNewCamera = cameras[ 0 ];

			// Copy camera?
			pDoc->SetCameraOnClip( pFilmClip, pNewCamera );
		}
		return;
	}

	if ( GetTrackGroup()->IsSubClipTypeAllowed( DMECLIP_CHANNEL ) )
	{
		CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pClip );
		if ( !pChannelsClip )
			return;

		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add key" );

		int nCount = msglist.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			KeyValues *pData = msglist[ i ];

			CDmElement *pOwner = GetElement< CDmElement >( (DmElementHandle_t)pData->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) );
			const char *pAttributeName = pData->GetString( "attributeName", NULL );
			int nArrayIndex = pData->GetInt( "arrayIndex", -1 );
			ChannelsClipAddLogEntry( pChannelsClip, pDoc->GetCurrentMediaTime(), pOwner, pAttributeName, nArrayIndex );
		}
		return;
	}
}

void FormatTimeString( char* timeString, size_t maxChars, DmeTime_t time, TimeDisplayMode_t timeDisplayMode, DmeFramerate_t frameRate, bool showFraction, bool bSkipLeadingZeros );

void CTimeLinePanel::UpdateInfoLabel()
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	char text[ 256 ], timestring[ 256 ];

	float flScale = m_hClip->GetTimeScale();
	Q_snprintf( text, sizeof( text ), "scale %.2f", flScale );
	m_pScaleTextImage->SetText( text );
	Color color = m_TextColor;
	if ( flScale > 1.0f )
	{
		color = Color( 255, 128, 128, 255 );
	}
	else if ( flScale < 1.0f )
	{
		color = Color( 128, 255, 128, 255 );
	}
	m_pScaleTextImage->SetColor( color );

	DmeTime_t tOffset   = pDoc->FromCurrentMediaDuration( m_hClip->GetTimeOffset() );
	DmeTime_t tDuration = pDoc->FromCurrentMediaDuration( m_hClip->GetDuration() );

	FormatTimeString( timestring, sizeof( timestring ), tOffset, pDoc->GetTimeDisplayMode(), pDoc->GetFrameRate(), true, true );
	Q_snprintf( text, sizeof( text ), "offset %s", timestring );
	m_pOffsetTextImage->SetText( text );

	FormatTimeString( timestring, sizeof( timestring ), tDuration, pDoc->GetTimeDisplayMode(), pDoc->GetFrameRate(), true, true );
	Q_snprintf( text, sizeof( text ), "duration %s", timestring );
	m_pDurationTextImage->SetText( text );
}

void CTimeLinePanel::UpdateClip( CDmeClip *pClip, bool bForceLayout /*= true*/ )
{
	// Update the movie layout
	if ( !GetDocument() || !pClip )
		return;

	if ( m_pTimeLine )
	{
		m_pTimeLine->UpdateLatchedClip( pClip );
	}

	if ( m_hClip )
	{
		UpdateInfoLabel();
	}

	if ( bForceLayout )
	{
		ForceLayout();
	}
}

void CTimeLinePanel::OnMouseDragFinished()
{
	CTimelineNotifyScopeGuard notify( "CTimeLinePanel::OnMouseDragFinished", NOTIFY_CHANGE_ATTRIBUTE_VALUE | NOTIFY_SETDIRTYFLAG );
	BaseClass::OnMouseDragFinished();
}

CMovieDoc *CTimeLinePanel::GetDocument()
{
	return m_pPage->GetDocument();
}

CClipEditorBasePage *CTimeLinePanel::GetBasePage()
{
	return m_pPage;
}


CDmeClip *CTimeLinePanel::GetCurrentClip()
{
	CMovieDoc *pDoc = GetDocument();
	return pDoc ? pDoc->GetCurrentClip() : NULL;
}

void CTimeLinePanel::ShiftAllClipsAfter( CDmeClip *clip, DmeTime_t dt )
{
	m_pTimeLine->ShiftAllClipsAfter( clip, dt );
}

int CTimeLinePanel::GetVerticalCenter()
{
	return m_pTimeLine->GetVerticalCenter();
}

void CTimeLinePanel::ForceLayout()
{
	m_pTimeLine->ForceLayout();
}

void CTimeLinePanel::UpdateClipLabels( const char *pName )
{
	// set the title text
	if ( !pName || !pName[0] )
	{
		pName = m_hClip->GetName();
	}

	m_pClipNameTextImage->SetText( pName );

	// set the clip text ( only use up to the first cr )
	if ( !m_hClip->GetClipText() )
	{
		m_pClipTextTextImage->SetText( "" );
	}
	else
	{
		int nLen = Q_strlen( m_hClip->GetClipText() ) + 1;
		char *pClipText = (char*)_alloca( nLen );
		Q_strncpy( pClipText, m_hClip->GetClipText(), nLen );
		char *pCr = strchr( pClipText, '\n' );
		if ( pCr )
		{
			*pCr = 0;
		}
		m_pClipTextTextImage->SetText( pClipText );
	}

	UpdateInfoLabel();
}


//-----------------------------------------------------------------------------
// Returns a timeline panel associated with a DmeClip
//-----------------------------------------------------------------------------
static CTimeLinePanel *GetClipTimelinePanel( CDmeClip *pClip )
{
	CDmAttribute *pAttribute = pClip ? pClip->GetAttribute( "panelHandle" ) : NULL;
	if ( !pAttribute )
		return NULL;

	int hPanel = pAttribute->GetValue<int>();
	DHANDLE< CTimeLinePanel > hTimeLinePanel; 
	return hTimeLinePanel.Set( *(HPanel*)&hPanel );
}


//-----------------------------------------------------------------------------
// Sets neighboring clips (film tracks only)
//-----------------------------------------------------------------------------
void CTimeLinePanel::SetClipNeighbors( CDmeClip *pPrevClip, CDmeClip *pNextClip )
{
	// This doesn't make sense for multitracks
	Assert( !m_bMultiTrack );

	m_hPrevClip = pPrevClip;
	m_hNextClip = pNextClip;

	if ( m_pInOutThumbLeft )
	{
		bool bLeftVisible = ( pPrevClip != NULL );
		m_pInOutThumbLeft->SetVisible( bLeftVisible );
		m_pInOutThumbLeft->SetPrevClip( pPrevClip );
		m_pInOutThumbLeft->SetNextClip( bLeftVisible ? m_hClip.Get() : NULL );
		if ( pPrevClip )
		{
			CTimeLinePanel *pPrevPanel = GetClipTimelinePanel( pPrevClip );
			Assert( pPrevPanel );
			pPrevPanel->m_pInOutThumbRight->SetSibling( m_pInOutThumbLeft );
		}
	}

	if ( m_pInOutThumbRight )
	{
		bool bRightVisible = ( pNextClip != NULL );
		m_pInOutThumbRight->SetVisible( bRightVisible );
		m_pInOutThumbRight->SetPrevClip( bRightVisible ? m_hClip.Get() : NULL );
		m_pInOutThumbRight->SetNextClip( pNextClip );
		if ( pNextClip )
		{
			CTimeLinePanel *pNextPanel = GetClipTimelinePanel( pNextClip );
			Assert( pNextPanel );
			pNextPanel->m_pInOutThumbLeft->SetSibling( m_pInOutThumbRight );
		}
	}

	m_pClipRoll->SetNextClip( pNextClip );
	m_pClipRoll->SetPrevClip( pPrevClip );

	m_pClipRollStickRoll->SetNextClip( pNextClip );
	m_pClipRollStickRoll->SetPrevClip( pPrevClip );

	m_pClipScale->SetNextClip( pNextClip );
	m_pClipScale->SetPrevClip( pPrevClip );
}

void CTimeLinePanel::SetPanelSelected( bool selected )
{
	if ( selected == m_bSelected )
		return;

	m_bSelected = selected;
	m_BorderColor = m_bSelected ? m_SelectedBorderColor : m_DefaultBorderColor;
	m_pClipNameTextImage->SetColor( m_bSelected ? Color( 0, 5, 226, 255 ) : m_TextColor );
}

const Color& CTimeLinePanel::GetBorderColor() const
{
	return m_BorderColor;
}

void CTimeLinePanel::LayoutXPosOnly()
{
	int x, y;
	GetPos( x, y );
	x = ( x < 0 ) ? -x : 0;

	int w, h;
	GetSize( w, h );
	int nClipNameHeight = surface()->GetFontTall( m_pClipNameTextImage->GetFont() );
	int nClipTextHeight = surface()->GetFontTall( m_pClipTextTextImage->GetFont() );

	m_pClipNameTextImage->SetBounds( x+2, 0, w-4, MIN( h, nClipNameHeight ) );
	m_pClipTextTextImage->SetBounds( x+2, nClipNameHeight + 2, w-4, clamp( nClipTextHeight, 0, h - nClipNameHeight - 2 ) );
}

void GetLabelSize( vgui::TextImage *pImage, int &width, int &height )
{
	wchar_t text[ 256 ];
	pImage->GetText( text, sizeof( text ) );
	surface()->GetTextSize( pImage->GetFont(), text, width, height );
}

void FindTrackAndTrackGroupForClip( CDmeClip *pClip, CDmeTrack **ppTrack, CDmeTrackGroup **ppGroup )
{
	Assert( pClip );

	CDmeTrack *pTrack = FindAncestorReferencingElement< CDmeTrack >( pClip );
	if ( ppTrack )
	{
		*ppTrack = pTrack;
	}

	if ( pTrack )
	{
		CDmeTrackGroup *pGroup = FindAncestorReferencingElement< CDmeTrackGroup >( pTrack );
		if ( ppGroup )
		{
			*ppGroup = pGroup;
		}
	}
	else if ( ppGroup )
	{
		*ppGroup = NULL;
	}
}

// Leaving this at the default will cause the clip to search for the track and track group that it is in
static float ComputeClipDisplaySize( CDmeClip *pClip, float flTrackAndTrackGroupScale = -1.0f )
{
	float flTrackScale = 1.0f;
	if ( flTrackAndTrackGroupScale == -1.0f )
	{
		CDmeTrackGroup *pGroup = NULL;
		CDmeTrack *pTrack = NULL;
		FindTrackAndTrackGroupForClip( pClip, &pTrack, &pGroup );
		if ( pTrack )
		{
			flTrackScale *= pTrack->GetDisplayScale();
			if ( pGroup )
			{
				flTrackScale *= pGroup->GetDisplayScale();
			}
		}
	}
	else
	{
		flTrackScale = flTrackAndTrackGroupScale;
	}

	float flScale = flTrackScale * pClip->GetDisplayScale();

	int flSize = IsFilmClip( pClip ) ? DMEFILMCLIP_DEFAULT_SIZE : DMECLIP_DEFAULT_SIZE;
	return flScale * flSize;
}

void CTimeLinePanel::ComputeAndSetHeight()
{
	int w, h;
	GetSize( w, h );
	if ( !m_hClip )
	{
		SetSize( w, DMECLIP_DEFAULT_SIZE );
	}
	else
	{
	 	SetSize( w, ComputeClipDisplaySize( m_hClip ) );
	}
}

void CTimeLinePanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int x, y;
	GetPos( x, y );
	x = ( x < 0 ) ? -x : 0;

	int w, h;
	GetSize( w, h );

	int nClipNameHeight = surface()->GetFontTall( m_pClipNameTextImage->GetFont() );
	int nClipTextHeight = surface()->GetFontTall( m_pClipTextTextImage->GetFont() );
	m_pClipNameTextImage->SetBounds( x+2, 0, w-4, MIN( h, nClipNameHeight ) );
	m_pClipTextTextImage->SetBounds( x+2, nClipNameHeight + 2, w-4, clamp( nClipTextHeight, 0, h - nClipNameHeight - 2 ) );

	int nLInoutInset = 4;
	int nRInoutInset = 4;
	int nLEdgeInset = 12;
	int nREdgeInset = 12;

	int nClipWidth = w - nLInoutInset - nRInoutInset - nLEdgeInset - nREdgeInset;
	if ( nClipWidth < 32 )
	{
		// these values were all chosen st nClipWidth is monotonically increasing with w
		// and there is no discontinuity at nClipWidth = 32
		// this all ensures that at least half the pixels are for the clip
		nLEdgeInset  = 3 * ( w + 0 ) / 16;
		nREdgeInset  = 3 * ( w + 1 ) / 16;
		nLInoutInset =     ( w + 2 ) / 16;
		nRInoutInset =     ( w + 3 ) / 16;
	}

	if ( m_pInOutThumbLeft && m_pInOutThumbLeft->IsVisible() )
	{
		m_pInOutThumbLeft->SetBounds( 0, 0, nLInoutInset, h );
		m_pInOutThumbLeft->PerformLayout();
	}
	else
	{
		nLEdgeInset += nLInoutInset;
		nLInoutInset = 0;
	}

	if ( m_pInOutThumbRight && m_pInOutThumbRight->IsVisible() )
	{
		m_pInOutThumbRight->SetBounds( w - nRInoutInset, 0, nRInoutInset, h );
		m_pInOutThumbRight->PerformLayout();
	}
	else
	{
		nREdgeInset += nRInoutInset;
		nRInoutInset = 0;
	}

	nClipWidth = w - nLInoutInset - nRInoutInset - nLEdgeInset - nREdgeInset;

	if ( m_hClip )
	{
		UpdateInfoLabel();
	}

	int nScaleWidth, nOffsetWidth, nDurationWidth, nHeight;
	GetLabelSize( m_pScaleTextImage,	nScaleWidth,	nHeight );
	GetLabelSize( m_pOffsetTextImage,	nOffsetWidth,	nHeight );
	GetLabelSize( m_pDurationTextImage, nDurationWidth,	nHeight );
	int lx = 2;
	m_pScaleTextImage   ->SetBounds( lx, h - nHeight - 2, min( nScaleWidth,    w - lx - 5 ), nHeight + 2 ); lx += nScaleWidth + 5;
	m_pOffsetTextImage  ->SetBounds( lx, h - nHeight - 2, min( nOffsetWidth,   w - lx - 5 ), nHeight + 2 ); lx += nOffsetWidth + 5;
	m_pDurationTextImage->SetBounds( lx, h - nHeight - 2, min( nDurationWidth, w - lx - 5 ), nHeight + 2 );

	m_pInThumb->SetBounds( nLInoutInset, 0, nLEdgeInset, h );
	m_pInThumb->PerformLayout();
	m_pOutThumb->SetBounds( w - nRInoutInset - nREdgeInset, 0, nREdgeInset, h );
	m_pOutThumb->PerformLayout();

	m_pTrapMouse->SetBounds( nLInoutInset + nLEdgeInset, 0, nClipWidth, h );
	m_pTrapMouse->PerformLayout();
}

CInOutOperation *GetInOutOperation( CInOutThumb *pThumb )
{
	return pThumb ? static_cast< CInOutOperation* >( pThumb->GetDragMgr().GetDragOperation() ) : NULL;
}

bool IsOperationScaleScale( CInOutThumb *pThumb )
{
	CInOutOperation *pInOutOp = GetInOutOperation( pThumb );
	return pInOutOp && pInOutOp->GetOperationType() == CInOutOperation::SCALE_SCALE;
}

bool CTimeLinePanel::IsPerformingScaleOp()
{
	CEdgeOperation *pEdgeOp = static_cast< CEdgeOperation* >( GetDragMgr().GetDragOperation() );
	if ( pEdgeOp && pEdgeOp->GetOperationType() == CEdgeOperation::CLIP_SCALE )
		return true;

	pEdgeOp = static_cast< CEdgeOperation* >( m_pInThumb ? m_pInThumb->GetDragMgr().GetDragOperation() : NULL );
	if ( pEdgeOp && pEdgeOp->GetOperationType() == CEdgeOperation::IN_SCALE )
		return true;

	pEdgeOp = static_cast< CEdgeOperation* >( m_pOutThumb ? m_pOutThumb->GetDragMgr().GetDragOperation() : NULL );
	if ( pEdgeOp && pEdgeOp->GetOperationType() == CEdgeOperation::OUT_SCALE )
		return true;

	if ( m_pInOutThumbLeft && m_pInOutThumbLeft->IsVisible() )
	{
		if ( IsOperationScaleScale( m_pInOutThumbLeft ) ||
			 IsOperationScaleScale( m_pInOutThumbLeft->GetSibling() ) )
			return true;
	}

	if ( m_pInOutThumbRight && m_pInOutThumbRight->IsVisible() )
	{
		if ( IsOperationScaleScale( m_pInOutThumbRight ) ||
			 IsOperationScaleScale( m_pInOutThumbRight->GetSibling() ) )
			 return true;
	}

	return false;
}

bool CTimeLinePanel::IsChangingOffset()
{
	CEdgeOperation *pEdgeOp = static_cast< CEdgeOperation* >( GetDragMgr().GetDragOperation() );
	if ( pEdgeOp && pEdgeOp->GetOperationType() != CEdgeOperation::CLIP_RSR )
		return true;

	pEdgeOp = static_cast< CEdgeOperation* >( m_pInThumb ? m_pInThumb->GetDragMgr().GetDragOperation() : NULL );
	if ( pEdgeOp && pEdgeOp->GetOperationType() != CEdgeOperation::IN_STICK )
		return true;

	pEdgeOp = static_cast< CEdgeOperation* >( m_pOutThumb ? m_pOutThumb->GetDragMgr().GetDragOperation() : NULL );
	if ( pEdgeOp && pEdgeOp->GetOperationType() != CEdgeOperation::OUT_ROLL )
		return true;

	if ( m_pInOutThumbLeft && m_pInOutThumbLeft->IsVisible() )
	{
		if ( CInOutOperation *pInOutOp = GetInOutOperation( m_pInOutThumbLeft ) )
		{
			if ( pInOutOp->GetOperationType() == CInOutOperation::STICK_ROLL || pInOutOp->GetOperationType() == CInOutOperation::ROLL_ROLL )
				return true;
		}
		if ( CInOutOperation *pInOutOp = GetInOutOperation( m_pInOutThumbLeft->GetSibling() ) )
		{
			if ( pInOutOp->GetOperationType() == CInOutOperation::STICK_ROLL || pInOutOp->GetOperationType() == CInOutOperation::ROLL_ROLL )
				return true;
		}
	}

	if ( m_pInOutThumbRight && m_pInOutThumbRight->IsVisible() )
	{
		if ( CInOutOperation *pInOutOp = GetInOutOperation( m_pInOutThumbRight ) )
		{
			if ( pInOutOp->GetOperationType() == CInOutOperation::STICK_ROLL || pInOutOp->GetOperationType() == CInOutOperation::STICK_STICK )
				return true;
		}
		if ( CInOutOperation *pInOutOp = GetInOutOperation( m_pInOutThumbRight->GetSibling() ) )
		{
			if ( pInOutOp->GetOperationType() == CInOutOperation::STICK_ROLL || pInOutOp->GetOperationType() == CInOutOperation::STICK_STICK )
				return true;
		}
	}

	return false;
}

CDmeTrackGroup *CTimeLinePanel::GetTrackGroup()
{
	return m_pTimeLine->GetTrackGroup();
}

bool CTimeLinePanel::IsActiveClip()
{
	if ( !GetDocument() )
		return false;

	CDmeClip *pParentClip = GetCurrentClip();
	CDmeClip *pChildClip = GetClip();
#ifdef _DEBUG
	if ( !pParentClip->FindTrackForClip( pChildClip ) )
	{
		Assert( 0 );
		return false;
	}
#endif

	DmeTime_t t = GetDocument()->GetPreviewTime();
	DmeTime_t localtime = pParentClip->ToChildMediaTime( t, false );
	return localtime.IsInRange( pChildClip->GetStartTime(), pChildClip->GetEndTime() );
}

static void MungeColor( Color& clr, int add )
{
	clr[ 0 ] = clamp( clr[ 0 ] + add, 0, 255 );
	clr[ 1 ] = clamp( clr[ 1 ] + add, 0, 255 );
	clr[ 2 ] = clamp( clr[ 2 ] + add, 0, 255 );
}

void CTimeLinePanel::DrawHorizontalDashedLine( int x1, int x2, int y )
{
	float flDu = ( x2 - x1 ) / 8;

	Vertex_t v[4];
	v[0].m_Position.Init( x1, y );
	v[0].m_TexCoord.Init( 0.0f, 0.0f );

	v[1].m_Position.Init( x2, y );
	v[1].m_TexCoord.Init( flDu, 0.0f );

	v[2].m_Position.Init( x2, y+1 );
	v[2].m_TexCoord.Init( flDu, 1.0f );

	v[3].m_Position.Init( x1, y+1 );
	v[3].m_TexCoord.Init( 0.0f, 1.0f );

	surface()->DrawSetTexture( g_pMovieMaker->GetDashedTextureId() );
	surface()->DrawTexturedPolygon( 4, v );
}

void CTimeLinePanel::DrawVerticalDashedLine( int x, int y1, int y2 )
{
	float flDu = ( y2 - y1 ) / 8;

	Vertex_t v[4];
	v[0].m_Position.Init( x, y1 );
	v[0].m_TexCoord.Init( 0.0f, 0.0f );

	v[1].m_Position.Init( x+1, y1 );
	v[1].m_TexCoord.Init( 0.0f, 1.0f );

	v[2].m_Position.Init( x+1, y2 );
	v[2].m_TexCoord.Init( flDu, 1.0f );

	v[3].m_Position.Init( x, y2 );
	v[3].m_TexCoord.Init( flDu, 0.0f );

	surface()->DrawSetTexture( g_pMovieMaker->GetDashedTextureId() );
	surface()->DrawTexturedPolygon( 4, v );
}

class ISoundSampleCache
{
public:
	virtual float LookupSound( char const *pszName, CUtlVector< short > **ppList ) = 0;
};

class CSoundSampleCache : public ISoundSampleCache
{
public:
	virtual float LookupSound( char const *pszName, CUtlVector< short > **ppList )
	{
		int idx = m_Sounds.Find( pszName );
		if ( idx == m_Sounds.InvalidIndex() )
		{
			Samples_t s;
			s.m_flDuration = enginetools->GetMono16Samples( pszName, s.m_Samples );
			idx = m_Sounds.Insert( pszName, s );
		}

		Assert( idx != m_Sounds.InvalidIndex() );
		Samples_t& data = m_Sounds[ idx ];

		*ppList = &data.m_Samples;
		return data.m_flDuration;
	}

	void Flush()
	{
		m_Sounds.Purge();
	}

private:
	struct Samples_t
	{
		Samples_t() : m_flDuration( 0.0f )
		{
		}

		Samples_t( const Samples_t &src )
		{
			m_Samples = src.m_Samples;
			m_flDuration = src.m_flDuration;
		}

		CUtlVector< short > m_Samples;
		float				m_flDuration;
	};

	CUtlDict< Samples_t, int >	m_Sounds;
};

static CSoundSampleCache g_SoundSampleCache;
ISoundSampleCache *soundsamplecache = &g_SoundSampleCache;

CON_COMMAND( sfm_flushsoundsamplecache, "Flushes sfm clip preview sample cache." )
{
	g_SoundSampleCache.Flush();
}

bool CTimeLinePanel::ShouldDrawWaveForm()
{
	CDmeSoundClip *soundClip = CastElement< CDmeSoundClip >( GetClip() );
	if ( !soundClip )
		return false;

	bool selected = ( m_BorderColor != m_DefaultBorderColor );
	if ( selected )
		return true;

	// Check setting
	return soundClip->ShouldShowWave();
}

void CTimeLinePanel::NormalPaintBackground( bool fullyInsideActiveClip )
{
	int w, h;
	GetSize( w, h );

	bool selected = ( m_BorderColor != m_DefaultBorderColor );

	Color clr;
	bool bActive = IsActiveClip();
	if ( bActive )
	{
		clr = m_ActiveBgColor;
	}
	else 
	{
		clr = m_BgColor;
	}

	bool bIsMuted = false;
	if ( GetClip() )
	{
		bIsMuted = GetClip()->IsMute();

		Color clipColor = GetClip()->GetClipColor();
		if ( clipColor[ 3 ] != 0 )
		{
			clr = clipColor;
			if ( bActive )
			{
				MungeColor( clr, 31 );
			}
		}
	}

	if ( !fullyInsideActiveClip )
	{
		clr[3] = 31;
	}

	surface()->DrawSetColor( clr );
	surface()->DrawFilledRect( 1, 1, w - 1, h - 1 );

	clr = m_BorderColor;
	if ( !fullyInsideActiveClip )
	{
		clr[3] = 31;
	}

	Color brighter = clr;
	Color darker = clr;

	MungeColor( brighter, 31 );
	MungeColor( darker, -31 );

	surface()->DrawSetColor( brighter );

	// top left
	if ( !bIsMuted )
	{
		surface()->DrawFilledRect( 0, 0, w, 1 );
		surface()->DrawFilledRect( 0, 0, 1, h );
	}
	else
	{
		DrawHorizontalDashedLine( 0, w, 0 );
		DrawVerticalDashedLine( 0, 0, h );
	}

	surface()->DrawSetColor( darker );

	// Bottom right
	if ( !bIsMuted )
	{
		surface()->DrawFilledRect( 0, h-1, w, h );
		surface()->DrawFilledRect( w-1, 0, w, h );
	}
	else
	{
		DrawHorizontalDashedLine( 0, w, h-1 );
		DrawVerticalDashedLine( w-1, 0, h );
	}

	if ( selected )
	{
		surface()->DrawFilledRect( 1, 1, w-1, m_pClipNameTextImage->GetTall() );
	}

	if ( ShouldDrawWaveForm() )
	{
		// If it's an audio clip, show the .wav form data
		CDmeSoundClip *soundClip = CastElement< CDmeSoundClip >( GetClip() );
		if ( soundClip )
		{
			CDmeGameSound *pSound = CastElement< CDmeGameSound >( soundClip->m_Sound );
			if ( pSound )
			{
//				int wPixels = GetWide();
				int hPixels = GetTall() - m_pClipNameTextImage->GetTall();

				float flSoundDuration = enginetools->GetSoundDuration( pSound->m_SoundName );

				int waveStart = ChildMediaTimeToPixel( DMETIME_ZERO );
				int waveEnd   = ChildMediaTimeToPixel( DmeTime_t( flSoundDuration ) );

				int clipStart = LocalTimeToPixel( soundClip->GetStartTime() );
				int clipEnd   = LocalTimeToPixel( soundClip->GetEndTime() );

				int parentStart = 0, dummy = 0;
				m_pTimeLine->LocalToScreen( parentStart, dummy );
				ScreenToLocal( parentStart, dummy );
				int parentWidth = m_pTimeLine->GetWide();

				m_Cache.DrawWaveForm( pSound->m_SoundName, waveStart, waveEnd - waveStart, clipStart, clipEnd - clipStart,
					parentStart, parentWidth, m_pClipNameTextImage->GetTall(), hPixels, Color( 255, 255, 255, 255 ), 0 );
			}
		}
	}
}

int CTimeLinePanel::ChildMediaTimeToPixel( DmeTime_t time )
{
	time = GetClip()->FromChildMediaTime( time, false );
	return LocalTimeToPixel( time );
}

int CTimeLinePanel::LocalTimeToPixel( DmeTime_t time )
{
	time = m_pPage->GetDocument()->FromCurrentMediaTime( time, false );

	int dummy = 0, pixel = m_pPage->GetPixelForTime( time, ROUND_DOWN );

/*
	LocalToScreen( x, y );
	m_pTimeLine->GetFilmStrip()->ScreenToLocal( x, y );
*/

	m_pPage->LocalToScreen( pixel, dummy );
	ScreenToLocal( pixel, dummy );

	return pixel;
}

//-----------------------------------------------------------------------------
// Purpose: Paints the "rolling" media selection beyond the borders of this panel
// The coordinate space is converted into the filmstrip reference frame since it's that panel's PostChildPaint that invokes this call (ultimately)
//-----------------------------------------------------------------------------
void CTimeLinePanel::PaintExtendedMediaPreview()
{
	if ( !ShouldDrawWaveForm() )
		return;

// If it's an audio clip, show the .wav form data
	CDmeSoundClip *soundClip = CastElement< CDmeSoundClip >( GetClip() );
	if ( soundClip )
	{
		CDmeGameSound *pSound = CastElement< CDmeGameSound >( soundClip->m_Sound );
		if ( pSound )
		{
//			int wPixels = GetWide();
			int hPixels = GetTall() - m_pClipNameTextImage->GetTall();

			int x = 0, y = 0, w, h;
			GetSize( w, h );

			LocalToScreen( x, y );
			m_pTimeLine->GetFilmStrip()->ScreenToLocal( x, y );

			int waveStart = x + ChildMediaTimeToPixel( DMETIME_ZERO );
			int waveEnd   = x + ChildMediaTimeToPixel( DmeTime_t( enginetools->GetSoundDuration( pSound->m_SoundName ) ) );

			int clipStart = x + LocalTimeToPixel( soundClip->GetStartTime() );
			int clipEnd   = x + LocalTimeToPixel( soundClip->GetEndTime() );

			int parentStart = 0, dummy = 0;
			m_pTimeLine->LocalToScreen( parentStart, dummy );
			m_pTimeLine->GetFilmStrip()->ScreenToLocal( parentStart, dummy );
			int parentWidth = m_pTimeLine->GetWide();

			int texWide = 128; // m_pTimeLine->m_pRippleTape->GetMappingWidth();

			m_Cache.DrawWaveForm( pSound->m_SoundName, waveStart, waveEnd - waveStart, clipStart, clipEnd - clipStart,
				parentStart, parentWidth, y + m_pClipNameTextImage->GetTall(), hPixels, Color( 255, 255, 255, 255 ), texWide );
		}
	}
}


// side == -1 for left 0 for "center" and 1 for right
void CTimeLinePanel::PartialPaintBackground( int startx, int endx )
{
	int w, h;
	GetSize( w, h );
	int x, y;
	GetPos( x, y );

	startx -= x;
	endx -= x;

	bool selected = ( m_BorderColor != m_DefaultBorderColor );

	Color bgColorIn, bgColorOut;
	Color borderColorIn = m_BorderColor, borderColorOut = m_BorderColor;
	borderColorOut[3] = 31;

	bool bActive = IsActiveClip();
	if ( bActive )
	{
		bgColorIn = m_ActiveBgColor;
	}
	else 
	{
		bgColorIn = m_BgColor;
	}

	bool bIsMuted = false;
	if ( GetClip() )
	{
		bIsMuted = GetClip()->IsMute();
		Color clipColor = GetClip()->GetClipColor();
		if ( clipColor[ 3 ] != 0 )
		{
			bgColorIn = clipColor;
			if ( bActive )
			{
				MungeColor( bgColorIn, 31 );
			}
		}
	}

	bgColorOut = bgColorIn;
	bgColorOut[3] = 31;
	
	//bgColorOut = Color( 255, 0, 0, 255 );
	//borderColorOut = Color( 255, 0, 255, 255 );

	int clipTall = m_pClipNameTextImage->GetTall();

	// Left side is out?
	surface()->DrawSetColor( ( startx > 0 ) ? borderColorOut : borderColorIn );
	if ( !bIsMuted )
	{
		surface()->DrawFilledRect( 0, 0, 1, h );
	}
	else
	{
		DrawVerticalDashedLine( 0, 0, h );
	}

	// Left side
	{
		int usex = min( startx, w );

		surface()->DrawSetColor( bgColorOut );
        surface()->DrawFilledRect( 0, 1, usex, h - 1 );
		surface()->DrawSetColor( borderColorOut );
		if ( !bIsMuted )
		{
			surface()->DrawFilledRect( 0, 0, usex, 1 );
			surface()->DrawFilledRect( 0, h - 1, usex, h );
		}
		else
		{
			DrawHorizontalDashedLine( 0, usex, 0 );
			DrawHorizontalDashedLine( 0, usex, h - 1 );
		}
		if ( selected )
		{
			surface()->DrawFilledRect( 1, 1, max( usex, 1 ), clipTall );
		}
	}

	// Right side is out?
	surface()->DrawSetColor( ( endx < w )? borderColorOut : borderColorIn );
	if ( !bIsMuted )
	{
		surface()->DrawFilledRect( w - 1, 0, w, h );
	}
	else
	{
		DrawVerticalDashedLine( w - 1, 0, h );
	}

	// Right side
	{
		int usex = max( 0, endx );

		surface()->DrawSetColor( bgColorOut );
        surface()->DrawFilledRect( usex, 1, w, h - 1 );
		surface()->DrawSetColor( borderColorOut );
		if ( !bIsMuted )
		{
			surface()->DrawFilledRect( usex, 0, w, 1 );
			surface()->DrawFilledRect( usex, h - 1, w, h );
		}
		else
		{
			DrawHorizontalDashedLine( usex, w, 0 );
			DrawHorizontalDashedLine( usex, w, h - 1 );
		}
		if ( selected )
		{
			surface()->DrawFilledRect( min( usex, w - 1 ), 1, min( usex, w - 1 ), clipTall );
		}
	}

	// Draw the middle as "in"
	surface()->DrawSetColor( bgColorIn );
	surface()->DrawFilledRect( max( startx, 1 ), 1, min( endx, w - 1 ), h - 1 );
	surface()->DrawSetColor( borderColorIn );
	if ( !bIsMuted )
	{
		surface()->DrawFilledRect( max( startx, 0 ), 0, min( endx, w ), 1 );
		surface()->DrawFilledRect( max( startx, 0 ), h - 1, min( endx, w ), h );
	}
	else
	{
		DrawHorizontalDashedLine( max( startx, 0 ), min( endx, w ), 0 );
		DrawHorizontalDashedLine( max( startx, 0 ), min( endx, w ), h - 1 );
	}
	if ( selected )
	{
		surface()->DrawFilledRect( max( startx, 1 ), 1, min( endx, w - 1 ), clipTall );
	}

	if ( ShouldDrawWaveForm() )
	{
		// If it's an audio clip, show the .wav form data
		CDmeSoundClip *soundClip = CastElement< CDmeSoundClip >( GetClip() );
		if ( soundClip )
		{
			CDmeGameSound *pSound = CastElement< CDmeGameSound >( soundClip->m_Sound );
			if ( pSound )
			{
//				int wPixels = GetWide();
				int hPixels = GetTall() - m_pClipNameTextImage->GetTall();

				int waveStart = ChildMediaTimeToPixel( DMETIME_ZERO );
				int waveEnd   = ChildMediaTimeToPixel( DmeTime_t( enginetools->GetSoundDuration( pSound->m_SoundName ) ) );

				int clipStart = LocalTimeToPixel( soundClip->GetStartTime() );
				int clipEnd   = LocalTimeToPixel( soundClip->GetEndTime() );

				int parentStart = 0, dummy = 0;
				m_pTimeLine->LocalToScreen( parentStart, dummy );
				ScreenToLocal( parentStart, dummy );
				int parentWidth = m_pTimeLine->GetWide();

				m_Cache.DrawWaveForm( pSound->m_SoundName, waveStart, waveEnd - waveStart, clipStart, clipEnd - clipStart,
					parentStart, parentWidth, m_pClipNameTextImage->GetTall(), hPixels, Color( 255, 255, 255, 255 ), 0 );
			}
		}
	}
}

void CWaveFormCache::Rebuild()
{
	m_Lines.Purge();

	char fn[ 512 ];
	if ( !g_pFileSystem->String( m_SoundName, fn, sizeof( fn ) ) )
		return;

	CUtlVector< short > *samples;
	float mediaDuration = soundsamplecache->LookupSound( fn, &samples );
	int sampleCount = samples->Count();
	if ( sampleCount <= 0 )
		return;

	double timePerSample = mediaDuration / ( sampleCount - 1 );
	double timePerPixel = mediaDuration / ( m_nWaveformWidth - 1 );
	double pixelTime = 0.0;

	// Compute absoluate bounds
	short minVal = SHRT_MAX;
	short maxVal = SHRT_MIN;

	for ( int s = 0; s < sampleCount; ++s )
	{
		short val = samples->Element( s );
		if ( val > maxVal )
		{
			maxVal = val;
		}
		if ( val < minVal )
		{
			minVal = val;
		}
	}

	float fRange = (float)( maxVal - minVal );

	for ( int pi = 0; pi < m_nWaveformWidth; ++pi, pixelTime += timePerPixel )
	{
		short lo = SHRT_MAX;
		short hi = SHRT_MIN;

		int s0 = ( int )( pixelTime / timePerSample );
		int s1 = max( ( int )( ( pixelTime + timePerPixel ) / timePerSample ), s0 + 1 );
		int sn = min( sampleCount, s1 );

		if ( s0 >= sn )
			continue;

		for ( int si = s0; si < sn; ++si )
		{
			short val = samples->Element( si );
			if ( val > hi )
			{
				hi = val;
			}
			if ( val < lo )
			{
				lo = val;
			}
		}

		// These are normalized against the max sample
		WaveForm_t line;
		line.top    = fRange != 0.0f ? (float)( lo - minVal ) / fRange : 0.5f;
		line.bottom = fRange != 0.0f ? (float)( hi - minVal ) / fRange : 0.5f;
		Assert( line.top >= 0.0f && line.top <= 1.0f );
		Assert( line.bottom >= 0.0f && line.bottom <= 1.0f );

		m_Lines.AddToTail( line );
	}
}

void CWaveFormCache::DrawWaveForm( char const *pszName, int waveStart, int waveWidth, int clipStart, int clipWidth, int parentStart, int parentWidth, int y, int h, const Color& clr, int nFadeOutPixels )
{
	FileNameHandle_t handle = g_pFullFileSystem->FindOrAddFileName( pszName );
	if ( handle != m_SoundName || m_nWaveformWidth != waveWidth )
	{
		m_SoundName = handle;
		m_nWaveformWidth = waveWidth;

		Rebuild();
	}

	surface()->DrawSetColor( clr );

	int ycenter = y;
	// JDTODO - do the obvious optimization starting late / ending early if we're being clipped by parentStart or parentStart+parentWidth

	// Render
	int c = m_Lines.Count();
	for ( int i = 0; i < c; ++i )
	{
		const WaveForm_t& line = m_Lines[ i ];

		int pixel = waveStart + i;
		if ( pixel < parentStart )
			continue;

		if ( pixel >= parentStart + parentWidth )
			continue;

		if ( pixel < clipStart || pixel >= clipStart + clipWidth )
		{
			if ( !nFadeOutPixels )
				continue; // pixel outside panel, but we're drawing only those inside the panel (non-faded)

			int dist = ( pixel < clipStart ) ? ( clipStart - pixel ) : ( pixel - clipStart - clipWidth + 1 );
			if ( dist <= 0 || dist >= nFadeOutPixels )
				continue;

			float fade = ( nFadeOutPixels - dist ) / float( nFadeOutPixels );

			Color useColor = clr;
			useColor[ 3 ] = clr[ 3 ] * fade;

			surface()->DrawSetColor( useColor );
		}
		else
		{
			if ( nFadeOutPixels )
				continue; // pixel inside panel, but we're drawing only those outside the panel (faded)
		}

		int lo = ycenter + (int)( h * line.top );
		int hi = ycenter + (int)( h * line.bottom );
		surface()->DrawLine( pixel, lo, pixel + 1, hi );
	}
}

void CTimeLinePanel::PaintBackground()
{
	VPROF_BUDGET( "CTimeLinePanel::PaintBackground", "SFM" );

	BaseClass::PaintBackground();

	int firstx, lastx;
	m_pTimeLine->GetMovieBounds( firstx, lastx );

	int x, y, w, h;
	GetBounds( x, y, w, h );
	
	int endx = x + w - 1;

	// Fully inside
	if ( x >= firstx && endx <= lastx )
	{
		NormalPaintBackground( true );
	}
	else if ( x > lastx || endx < firstx ) // Fully outside
	{
		NormalPaintBackground( false );
	}
	else
	{
		// fully enclosing or overlapping
		PartialPaintBackground( firstx, lastx );
	}

	m_pClipNameTextImage->Paint();

	int nClipNameHeight = surface()->GetFontTall( m_pClipNameTextImage->GetFont() );
	int nClipTextHeight = surface()->GetFontTall( m_pClipTextTextImage->GetFont() );
	const wchar_t *pUText = m_pClipTextTextImage->GetUText(); 
	if ( !pUText || *pUText == L'\0' )
	{
		nClipTextHeight = 0;
	}

	if ( h >= ( nClipNameHeight + 2+ nClipTextHeight ) )
	{
		m_pClipTextTextImage->Paint();
	}

	int nInfoHeight = surface()->GetFontTall( m_pScaleTextImage->GetFont() );

	bool bShowInfo = !ShouldDrawWaveForm();
	if ( bShowInfo && ( h >= ( nClipNameHeight + 2 + nClipTextHeight + 2 + nInfoHeight ) ) )
	{
		m_pScaleTextImage->Paint();
		m_pOffsetTextImage->Paint();
		m_pDurationTextImage->Paint();
	}
}

void ComputeBestTimeInterval( CDmeClip *c1, CDmeClip *c2, DmeTime_t& start, DmeTime_t &end )
{
	start = min( c1->GetStartTime(), c2->GetStartTime() );
	end = max( c1->GetEndTime(), c2->GetEndTime() );
}

void CTimeLinePanel::OnMouseReleased( MouseCode code )
{
	BaseClass::OnMouseReleased( code );

	if ( code != MOUSE_LEFT )
		return;

	bool ctrldown = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );
	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	if ( !ctrldown && !shiftdown )
	{
		m_pPage->AddClipToSelection( false, GetClip() );
	}

	m_pPage->RequestFocus();
}

void CTimeLinePanel::OnMousePressed( MouseCode code )
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	CUtlVector< CDmeClip * > selected;
	doc->GetSelectedClips( SELECT_MOVIE, selected );

	bool isSelected = selected.Find( GetClip() ) != selected.InvalidIndex();

	// Clicking any thumbnail/clip pauses playback
	doc->Pause();

	bool ctrldown = input()->IsKeyDown( KEY_LCONTROL ) ||  input()->IsKeyDown( KEY_RCONTROL );
	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	bool altdown = (input()->IsKeyDown(KEY_LALT) || input()->IsKeyDown(KEY_RALT));
	
//	bool altonly = altdown && !ctrldown && !shiftdown;
	bool shiftonly = shiftdown && !ctrldown && !altdown;
	bool ctrlonly = ctrldown && !shiftdown && !altdown;
	bool nomodifiers = !ctrldown && !shiftdown && !altdown;

	int x, y;
	input()->GetCursorPos( x, y );
	m_pTimeLine->ScreenToLocal( x, y );

	bool handled = false;
	if ( code == MOUSE_LEFT )
	{
		CDisableSelectionChangedScopeGuard sgNotifySelection( doc );

		if ( ctrlonly )
		{
			handled = true;
			m_pPage->SetLastClickedClip( GetClip() );
			if ( isSelected )
			{
				m_pPage->RemoveClipFromSelection( GetClip() );
			}
			else
			{
				m_pPage->AddClipToSelection( true, GetClip() );
			}
		}
		else if ( shiftonly )
		{
			handled = true;
			if ( m_pPage->GetLastClickedClip() != NULL )
			{
				// Can't range select in multitrack areas right now, could do it by channel?
				if ( m_bMultiTrack )
				{
					CDmeClip *pLastSelected = m_pPage->GetLastClickedClip();
					int nLastTrackGroupIndex = -1;
					int nLastTrackIndex = -1;
					int nCurrTrackGroupIndex = -1;
					int nCurrTrackIndex = -1;
					if ( GetCurrentClip()->FindMultiTrackGroupForClip( GetClip(), &nCurrTrackGroupIndex, &nCurrTrackIndex ) &&
						GetCurrentClip()->FindMultiTrackGroupForClip( pLastSelected, &nLastTrackGroupIndex, &nLastTrackIndex ) )
					{
						if ( nLastTrackGroupIndex == nCurrTrackGroupIndex )
						{
							if ( nLastTrackIndex > nCurrTrackIndex )
							{
								V_swap( nLastTrackIndex, nCurrTrackIndex );
							}
						}
						if ( nLastTrackGroupIndex > nCurrTrackGroupIndex )
						{
							V_swap( nLastTrackGroupIndex, nCurrTrackGroupIndex );
							V_swap( nLastTrackIndex, nCurrTrackIndex );
						}

						DmeTime_t start = min( GetClip()->GetStartTime(), pLastSelected->GetStartTime() );
						DmeTime_t end   = max( GetClip()->GetEndTime  (), pLastSelected->GetEndTime  () );

						doc->ClearSelection( SELECT_MOVIE );

						for ( int gi = nLastTrackGroupIndex; gi <= nCurrTrackGroupIndex; ++gi )
						{
							CDmeTrackGroup *pTrackGroup = GetCurrentClip()->GetTrackGroup( gi );
							if ( !pTrackGroup || pTrackGroup->IsMinimized() || !pTrackGroup->IsVisible() )
								continue;

							int t0 = gi == nLastTrackGroupIndex ? nLastTrackIndex : 0;
							int tn = gi == nCurrTrackGroupIndex ? nCurrTrackIndex + 1 : pTrackGroup->GetTrackCount();
							for ( int ti = t0; ti < tn; ++ti )
							{
								CDmeTrack *pTrack = pTrackGroup->GetTrack( ti );
								if ( !pTrack )
									continue;

								CUtlVector< CDmeClip * > clipList;
								pTrack->FindClipsWithinTime( start, end, DMESKIP_INVISIBLE, clipList );
								doc->AddClipsToSelection( SELECT_MOVIE, true, clipList );
							}
						}
					}
				}
				else
				{
					m_pPage->RangeSelectFilmClips( GetClip() );
				}
			}
			else
			{
				m_pPage->SetLastClickedClip( GetClip() );
				doc->AddClipToSelection( SELECT_MOVIE, false, GetClip() );
			}
		}
		else if ( nomodifiers )
		{
			m_pPage->SetLastClickedClip( GetClip() );
			handled = true;
			if ( !isSelected )
			{
				m_pPage->AddClipToSelection( false, GetClip() );
			}
		}

		sgNotifySelection.Release();
		doc->NotifySelectionChanged();
	}
	else if ( code == MOUSE_RIGHT )
	{
		if ( GetDragMgr().GetDragOperation() )
		{
			handled = true;

			// since cliproll and cliprollstickroll don't have visible panels,
			// we need to pass along right mouse events here for preview position cycling
			if ( GetDragMgr().GetDragOperation() == m_pClipRoll )
			{
				m_pClipRoll->OnMouseDown( code );
			}
			else if ( GetDragMgr().GetDragOperation() == m_pClipRollStickRoll )
			{
				m_pClipRollStickRoll->OnMouseDown( code );
			}
			else if ( GetDragMgr().GetDragOperation() == m_pClipScale )
			{
				m_pClipScale->OnMouseDown( code );
			}
		}
	}

	m_pPage->RequestFocus();

	// Pass control to drag manager to see if we are operating on the selected clip
	if ( !handled )
	{
		if ( code != MOUSE_LEFT )
		{
			if ( code == MOUSE_RIGHT )
			{
				if ( !isSelected )
				{
					m_pPage->AddClipToSelection( false, GetClip() );
				}
			}

			// Kind of a hack, but it's a fast way for the parent to know 
			// if the mousepress actually occurred in a child timeline panel
			m_pTimeLine->SetChainingMousePressed( true );
			CallParentFunction( new KeyValues("MousePressed", "code", code) );
			m_pTimeLine->SetChainingMousePressed( false );
		}
		else
		{
			BaseClass::OnMousePressed( code );
		}
	}
}

void CTimeLinePanel::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetBgColor( pScheme->GetColor( "IFM.TimeLineBgColor", Color( 0, 0, 0, 128 ) ) );

	m_TextColor = pScheme->GetColor( "Label.TextColor", Color(255, 255, 255, 255) );

	m_SelectedBorderColor	= pScheme->GetColor( "Clip.Selected", Color(255, 255, 255, 255) );
	m_DefaultBorderColor	= pScheme->GetColor( "Clip.Unselected", Color( 100, 100, 100, 128 ) );

	m_BorderColor = m_bSelected ? m_SelectedBorderColor : m_DefaultBorderColor;

	m_pClipNameTextImage->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pClipTextTextImage->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pScaleTextImage->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pOffsetTextImage->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );
	m_pDurationTextImage->SetFont( pScheme->GetFont( "DefaultVerySmall" ) );

	m_BgColor = pScheme->GetColor( "Clip.BgColor", Color( 0, 0, 0, 0 ) );
	m_ActiveBgColor = pScheme->GetColor( "Clip.ActiveBgColor", Color( 255, 255, 0, 63 ) );

	m_pScaleTextImage->SetColor( m_TextColor );
	m_pOffsetTextImage->SetColor( m_TextColor );
	m_pDurationTextImage->SetColor( m_TextColor );

	m_pClipTextTextImage->SetColor( m_TextColor );
	if ( m_bSelected )
	{
		m_pClipNameTextImage->SetColor( Color( 0, 5, 226, 255 ) );
	}
	else
	{
		m_pClipNameTextImage->SetColor( m_TextColor );
	}
}

void CTimeLinePanel::OnMouseDoublePressed( MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		CMovieDoc *doc = GetDocument();
		CDmeClip *pClip = GetClip();
		if ( doc && pClip )
		{
			doc->PushCurrentClip( pClip );
			m_pPage->OnNewClip();
		}
	}
}

CDmeClip *CTimeLinePanel::GetClip() 
{ 
	return m_hClip; 
}

CDmeClip *CTimeLinePanel::GetNextClip() 
{ 
	return m_hNextClip; 
}

CDmeClip *CTimeLinePanel::GetPrevClip()
{
	return m_hPrevClip;
}

void CTimeLinePanel::OnStartDragging()
{
	BaseClass::OnStartDragging();

	if ( !GetDocument() )
		return;

	int mx, my;
	input()->GetCursorPos( mx, my );
	m_pTimeLine->ScreenToLocal( mx, my );

	DmeTime_t globalTime = m_pTimeLine->GetTimeForPixel( mx );
	DmeTime_t localTime = GetDocument()->ToCurrentMediaTime( globalTime, false );
	m_pTimeLine->SetDragStartTime( localTime );

	if ( !m_bMultiTrack )
		return;

	CUtlVector< CDmeClip * > selected;
	GetDocument()->GetSelectedClips( SELECT_MOVIE, selected );

	if ( selected.Count() == 0 )
	{
		m_pTimeLine->SetDragOffset( DmeTime_t( 0 ) );
		m_pTimeLine->SetDragClip( NULL );
		return;
	}

	if ( selected.Find( GetClip() ) != selected.InvalidIndex() )
	{
		// Use the clip the user clicked on to start dragging
		m_pTimeLine->SetDragOffset( localTime - GetClip()->GetStartTime() );
		m_pTimeLine->SetDragClip( GetClip() );
	}
	else
	{
		// Selected is sorted by start time, so use first item in list
		m_pTimeLine->SetDragOffset( localTime - selected[ 0 ]->GetStartTime() );
		m_pTimeLine->SetDragClip( selected[ 0 ] );
	}
}

void CTimeLinePanel::OnCreateDragData( KeyValues *msg )
{
	if ( m_hClip.Get() )
	{
		AddStandardElementKeys( msg, m_hClip );
	}
}

// For handling multiple selections...
void CTimeLinePanel::OnGetAdditionalDragPanels( CUtlVector< Panel * >& draggables )
{
	if ( m_pTimeLine )
	{
		m_pTimeLine->GetAdditionalDragPanels( this, draggables );
	}
}

void CTimeLinePanel::OnMouseWheeled( int delta )
{
	bool bCtrlDown  = input()->IsKeyDown( KEY_LCONTROL ) || input()->IsKeyDown( KEY_RCONTROL );
	if ( bCtrlDown )
	{
		CDmeClip *pClip = m_hClip;
		CDmeTrackGroup *pGroup = NULL;
		CDmeTrack *pTrack = NULL;
		
		FindTrackAndTrackGroupForClip( pClip, &pTrack, &pGroup );

		if ( m_pTimeLine->IsFilmTrackGroup() && 
			!m_pTimeLine->IsForceMultiTrack() )
		{
			// Mouse wheeling on shots when in single track, defers scaling up to the track instead
			pClip = NULL;
		}
		m_pPage->OnMouseWheelScaled( delta, pClip, pTrack, pGroup ); 
		return;
	}

	CallParentFunction( new KeyValues( "MouseWheeled", "delta", delta ) );
}


#define BLACK_FILM_OFFSET 10
#define MIN_BLACK_FILM_HEIGHT 10

//-----------------------------------------------------------------------------
//
// Panel used to deal with the empty film gaps
//
//-----------------------------------------------------------------------------
class CEmptyFilmPanel : public Panel
{
	DECLARE_CLASS_SIMPLE( CEmptyFilmPanel, Panel );

public:
	CEmptyFilmPanel( Panel *pParent, const char *pName, Panel *pActionMenuOwner );
	virtual void OnMousePressed( MouseCode code );

private:
	Panel *m_pActionMenuOwner;
};

CEmptyFilmPanel::CEmptyFilmPanel( Panel *pParent, const char *pName, Panel *pActionMenuOwner ) : BaseClass( pParent, pName )
{
	m_pActionMenuOwner = pActionMenuOwner;
}

void CEmptyFilmPanel::OnMousePressed( MouseCode code )
{
	BaseClass::OnMousePressed( code );
	if ( code == MOUSE_RIGHT )
	{
		PostMessage( m_pActionMenuOwner->GetVPanel(), new KeyValues( "OnMissingClipContextMenu" ) );
		return;
	}
	if ( code == MOUSE_LEFT )
	{
		PostMessage( m_pActionMenuOwner->GetVPanel(), new KeyValues( "ClearSelection" ) );
		return;
	}
}


//-----------------------------------------------------------------------------
// A set of controls that lives at the top of each track
//-----------------------------------------------------------------------------
class CTrackBar : public Panel
{
public:
	DECLARE_CLASS_SIMPLE( CTrackBar, Panel );

	CTrackBar( Panel *parent, CMovieDoc *pDoc, CDmeTrack *pTrack, CDmeTrackGroup *pTrackGroup );
	~CTrackBar();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( IScheme *pScheme );
	void SetTrackInfo( CDmeTrack *pTrack );
	void SetMovieDoc( CMovieDoc *pDoc );
	CDmeTrack *GetTrack() { return m_hTrack.Get(); }

private:
	MESSAGE_FUNC_PARAMS( OnSynch, "ButtonToggled", params );
	MESSAGE_FUNC_INT( OnExpanded, "Expanded", state );
	MESSAGE_FUNC_INT( OnCheckButtonChecked, "CheckButtonChecked", state );

	void SetSynchImage();

	ExpandButton *m_pExpand;
	ToggleButton *m_pSynched;
	IImage *m_pSynchImage;
	IImage *m_pUnSynchImage;
	CheckButton *m_pMuteBox;
	Label *m_pTrackName;
	Label *m_pClipCount;
	CDmeHandle<CDmeTrack> m_hTrack;
	CDmeHandle<CDmeTrackGroup> m_hTrackGroup;
	CMovieDoc *m_pDoc;
};

CTrackBar::CTrackBar( Panel *parent, CMovieDoc *pDoc, CDmeTrack *pTrack, CDmeTrackGroup *pTrackGroup ) : BaseClass( parent, "TrackBar" )
{
	m_pDoc = pDoc;

	m_pExpand = new ExpandButton( this, "ExpandButton" );
	m_pExpand->SetDefaultBorder( NULL );
	m_pExpand->SetDepressedBorder( NULL );
	m_pExpand->SetKeyFocusBorder( NULL );
	m_pExpand->SetKeyBoardInputEnabled( false );
	m_pExpand->AddActionSignalTarget( this );
 	m_pExpand->SetZPos( 1 );
	m_pExpand->GetTooltip()->SetText( "#TrackBar_Expand" );
	m_pExpand->GetTooltip()->SetTooltipFormatToSingleLine();
	m_pExpand->DrawFocusBox( false );

	m_pSynched = new ToggleButton( this, "SynchButton", "" );
	m_pSynched->AddActionSignalTarget( this );
	m_pSynched->SetKeyBoardInputEnabled( false );
	m_pSynched->GetTooltip()->SetText( "#TrackBar_Synch" );
	m_pSynched->GetTooltip()->SetTooltipFormatToSingleLine();
	m_pSynched->SetButtonBorderEnabled( false );
	m_pSynched->DrawFocusBox( false );

	m_pMuteBox = new CheckButton( this, "MuteCheck", "" );
	m_pMuteBox->AddActionSignalTarget( this );
	m_pMuteBox->SetKeyBoardInputEnabled( false );
	m_pMuteBox->GetTooltip()->SetText( "#TrackBar_Mute" );
	m_pMuteBox->GetTooltip()->SetTooltipFormatToSingleLine();
	m_pMuteBox->DrawFocusBox( false );

	m_pTrackName = new Label( this, "TrackName", pTrack->GetName() );
	m_pTrackName->SetContentAlignment( Label::a_west );
 	m_pTrackName->SetMouseInputEnabled( false );

	m_pClipCount = new Label( this, "ClipCount", "" );
	m_pClipCount->SetContentAlignment( Label::a_west );
	m_pClipCount->SetMouseInputEnabled( false );

	m_pSynchImage = m_pUnSynchImage = NULL;

	DisableMouseInputForThisPanel( true );

	SetTrackInfo( pTrack );
	m_hTrackGroup = pTrackGroup;
}

CTrackBar::~CTrackBar()
{
}

void CTrackBar::SetMovieDoc( CMovieDoc *pDoc )
{
	m_pDoc = pDoc;
}

void CTrackBar::SetSynchImage( )
{ 
	if ( m_pSynchImage && m_pUnSynchImage )
	{
		m_pSynched->SetImageAtIndex( 1, m_hTrack->IsSynched() ? m_pSynchImage : m_pUnSynchImage, -7 );
	}
}

void CTrackBar::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pSynchImage = scheme()->GetImage( "resource/icon_ifm_track_synched", false );
	m_pUnSynchImage = scheme()->GetImage( "resource/icon_ifm_track_unsynched", false );
	SetSynchImage();
	m_pSynched->SetDefaultBorder( NULL );
	m_pSynched->SetDepressedBorder( NULL );
	m_pSynched->SetKeyFocusBorder( NULL );

	m_pExpand->SetFont( pScheme->GetFont( "Marlett", IsProportional() ) );

	HFont hFont = pScheme->GetFont( "DefaultVerySmall" );
	m_pTrackName->SetFont( hFont );
	m_pClipCount->SetFont( hFont );
}

void CTrackBar::OnExpanded( int nState )
{
	if ( !m_hTrack )
		return;

	bool bCollapse = ( nState == 0 );
	bool bAll = input()->IsKeyDown( KEY_RSHIFT ) || input()->IsKeyDown( KEY_LSHIFT );
	if ( bAll || input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL ) )
	{
		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bAll ? ( bCollapse ? "Collapse All Tracks" : "Expand All Tracks" ) : "Expand Track And Collapse Others" );

		int nTracks = m_hTrackGroup ->GetTrackCount();
		for ( int i = 0; i < nTracks; ++i )
		{
			CDmeTrack *pTrack = m_hTrackGroup->GetTrack( i );
			if ( !pTrack )
				continue;

			pTrack->SetCollapsed( bAll ? bCollapse : pTrack->GetHandle() != m_hTrack.GetHandle() );

			GetParent()->InvalidateLayout(); // this is necessary to force the clicked button to the new state if different than the button expects
		}
	}
	else
	{
		if ( m_hTrack->IsCollapsed() != bCollapse )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bCollapse ? "Collapse Track" : "Expand Track" );
			m_hTrack->SetCollapsed( bCollapse );
		}
	}
}

void CTrackBar::OnSynch( KeyValues *pParams )
{
	vgui::Panel *pPanel = (vgui::Panel *)pParams->GetPtr( "panel" );
	if ( pPanel != m_pSynched )
		return;

	if ( !m_hTrack )
		return;

	int nState = pParams->GetInt( "state" );
	bool bSynch = ( nState == 1 );
	bool bAll = input()->IsKeyDown( KEY_RSHIFT ) || input()->IsKeyDown( KEY_LSHIFT );
	if ( bAll || input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL ) )
	{
		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bAll ? ( bSynch ? "Synch All Tracks" : "Unsynch All Tracks" ) : "Unsynch Track And Synch Others" );

		int nTracks = m_hTrackGroup->GetTrackCount();
		for ( int i = 0; i < nTracks; ++i )
		{
			CDmeTrack *pTrack = m_hTrackGroup->GetTrack( i );
			if ( !pTrack )
				continue;

			pTrack->SetSynched( bAll ? bSynch : pTrack->GetHandle() == m_hTrack.GetHandle() );
		}

		GetParent()->InvalidateLayout(); // this is necessary to force the clicked button to the new state if different than the button expects
	}
	else
	{
		if ( m_hTrack->IsSynched() != bSynch )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bSynch ? "Synch Track" : "Unsynch Track" );
			m_hTrack->SetSynched( bSynch );
			SetSynchImage();
		}
	}
}

void CTrackBar::OnCheckButtonChecked( int nState )
{
	if ( !m_hTrack )
		return;

	bool bMute = ( nState == 0 );
	bool bAll = input()->IsKeyDown( KEY_RSHIFT ) || input()->IsKeyDown( KEY_LSHIFT );
	if ( bAll || input()->IsKeyDown( KEY_RCONTROL ) || input()->IsKeyDown( KEY_LCONTROL ) )
	{
		CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bAll ? ( bMute ? "Mute All Tracks" : "Unmute All Tracks" ) : "Unmute Track And Mute Others" );

		int nTracks = m_hTrackGroup->GetTrackCount();
		for ( int i = 0; i < nTracks; ++i )
		{
			CDmeTrack *pTrack = m_hTrackGroup->GetTrack( i );
			if ( !pTrack )
				continue;

			pTrack->SetMute( bAll ? bMute : pTrack->GetHandle() != m_hTrack.GetHandle() );
		}

		GetParent()->InvalidateLayout(); // this is necessary to force the clicked button to the new state if different than the button expects
	}
	else
	{
		if ( m_hTrack->IsMute( false ) != bMute )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bMute ? "Mute Track" : "Unmute Track" );
			m_hTrack->SetMute( bMute );
		}
	}
}

void CTrackBar::SetTrackInfo( CDmeTrack *pTrack )
{
	// HACK: Silent mode prevents bogus initial button state messages
	// this is necessary because some buttons (but not Button itself) post signals in SetSelected
	m_pExpand->SetSilentMode( true );
	m_pSynched->SetSilentMode( true );
	m_pMuteBox->SetSilentMode( true );

	wchar_t pBuf[512];
	_snwprintf( pBuf, ARRAYSIZE( pBuf ), L"[%d items]", pTrack->GetClipCount() );
	m_pTrackName->SetText( pTrack->GetName() );
	m_pClipCount->SetText( pBuf );
	m_pTrackName->SizeToContents();
	m_pClipCount->SizeToContents();
	m_pMuteBox->SetSelected( !pTrack->IsMute( false ) );
	m_pExpand->SetSelected( !pTrack->IsCollapsed() );
	m_pSynched->SetSelected( pTrack->IsSynched() );
	SetSynchImage();
	m_hTrack = pTrack;

	m_pExpand->SetSilentMode( false );
	m_pSynched->SetSilentMode( false );
	m_pMuteBox->SetSilentMode( false );
}

void CTrackBar::PerformLayout()
{
	BaseClass::PerformLayout();
	int nTopBorder = 0;
	int nLeftBorder = 0;

	int x, y;
	GetPos( x, y );

	// Cause a clamp of the track controls to be on the left edge if the track goes offscreen
	int nOffset = (x < 0) ? -x : 0;
	nLeftBorder += nOffset;

	int pw, ph;
	GetParent()->GetSize( pw, ph );

	int w = GetWide();

	// Cause a clamp of the clip count to be on the right edge if the track goes offscreen
	if ( x + w > pw )
	{
		w = pw - x;
	}
	 
	m_pExpand->SetPos( nLeftBorder, nTopBorder );
	m_pExpand->SetSize( 16, 16 );
	m_pSynched->SetPos( 16 + nLeftBorder - 2, nTopBorder );
	m_pSynched->SetSize( 16, 16 );
	m_pMuteBox->SetPos( 32 + nLeftBorder - 8, nTopBorder - 7 );
	m_pMuteBox->SetSize( 28, 28 );
	m_pTrackName->SetPos( 48 + nLeftBorder, nTopBorder + 1 );
	  
	int tx, ty;
	m_pTrackName->GetPos( tx, ty );

	int tw, th, cw, ch;
	m_pTrackName->GetSize( tw, th );
	m_pClipCount->GetSize( cw, ch );

	if ( tx + tw < w - 2 - cw )
	{
		m_pClipCount->SetVisible( true );
		m_pClipCount->SetPos( w - 2 - cw, nTopBorder + 1 );
	}
	else
	{
		m_pClipCount->SetVisible( false );
	}
}


CClipTimeline::CClipTimeline( Panel *parent, CClipEditorTimelinePage *page, CDmeTrackGroup *pTrackGroup ) :
	BaseClass( parent, "ClipTimeLine" ),
	m_pPage( page ),
	m_hTrackGroup( pTrackGroup ),
	m_pFilmStrip( 0 ),
	m_nCursorBlinkMsec( 400 ),
	m_MultiTrackDividerColor( Color( 100, 100, 100, 128 ) ),
	m_RollStickHelper( page, this ),
	m_TrackNameFont( 0 ),
	m_DropTimeColor( Color( 255, 255, 255, 255 ) ),
	m_DropTimeColorBg( Color( 0, 0, 0, 128 ) ),
	m_DropTimeColorBorder( Color( 127, 127, 127, 128 ) ),
	m_StartDragColor( Color( 0, 255, 255, 128 ) ),
	m_DropTimeFont( 0 ),
	m_pDoc( 0 ),
	m_flAnimStartTime( -1.0f ),
	m_bSuppressLatchPrevious( false ),
	m_nMovieStartX( 0 ),
	m_nMovieEndX( 0 ),
	m_dragOffset( 0.0f ),
	m_dragStartTime( 0.0f ),
	m_bIsChainingMousePressFromChild( false ),
	m_pBlackFilm( 0 ),
	m_pRippleTape( 0 ),
	m_pZeroOffsetMark( 0 ),
	m_bPreviewingDrop( false )
{
	m_hPreviewNewTrack = NULL;

	m_pFilmStrip = new CFilmStripPanel( this, this, page, this, pTrackGroup );
	m_pFilmStrip->SetZPos( -2 );

	SetDropEnabled( true );

	g_pMovieMaker->AddDocumentChangedListener( this );

	m_Blink[ 0 ] = Color( 255, 255, 0, 255 );
	m_Blink[ 1 ] = Color( 100, 100, 100, 255 );

	m_pRippleTape = materials->FindMaterial( "vgui/tools/ifm/rippletape" , TEXTURE_GROUP_VGUI );
	m_pRippleTape->IncrementReferenceCount();

	m_pZeroOffsetMark = materials->FindMaterial( "vgui/tools/ifm/icon_zero_offset" , TEXTURE_GROUP_VGUI );
	m_pZeroOffsetMark->IncrementReferenceCount();

	m_pBlackFilm = new CEmptyFilmPanel( this, "Black", this );
	m_pBlackFilm->SetZPos( -1 );

	UpdateForceMultitrack();
}

CClipTimeline::~CClipTimeline()
{
	CleanupPreviewNewTrack();
	ClearDividers();
	if ( m_pRippleTape )
	{
		m_pRippleTape->DecrementReferenceCount();
	}
	if ( m_pZeroOffsetMark )
	{
		m_pZeroOffsetMark->DecrementReferenceCount();
	}
}

void CClipTimeline::UpdateForceMultitrack()
{
	bool bIsFilmTrackGroup = IsFilmTrackGroup();
	bool bForceMultitrack = IsForceMultiTrack();

	m_pBlackFilm->SetVisible( bIsFilmTrackGroup );

	if ( !bForceMultitrack && bIsFilmTrackGroup )
	{
		ShowAllClipPanels();
	}
}

//-----------------------------------------------------------------------------
// Creates preview tracks
//-----------------------------------------------------------------------------
void CClipTimeline::CreatePreviewNewTrack( CUtlVector< CDmeClip * >& clips )
{
	DmeClipType_t type = clips[0]->GetClipType();
	if ( !m_hPreviewNewTrack.Get() )
	{
		CDisableUndoScopeGuard guard;

		CDmeTrackGroup *pTrackGroup = GetTrackGroup();
		m_hPreviewNewTrack = pTrackGroup->AddTrack( "unnamed", type );
		UpdateTrackDividers();
	}
}


//-----------------------------------------------------------------------------
// Cleans up new preview tracks
//-----------------------------------------------------------------------------
void CClipTimeline::CleanupPreviewNewTrack()
{
	if ( m_hPreviewNewTrack.Get() )
	{
		CDisableUndoScopeGuard guard;

		CDmeTrackGroup *pTrackGroup = GetTrackGroup();
		pTrackGroup->RemoveTrack( m_hPreviewNewTrack );
		m_hPreviewNewTrack = NULL;
		UpdateTrackDividers();
	}
}


void CClipTimeline::SetChainingMousePressed( bool bIsChaining )
{
	m_bIsChainingMousePressFromChild = bIsChaining;
}


//-----------------------------------------------------------------------------
// Pastes clips into multitrack, returns false if pasting didn't occur.
//-----------------------------------------------------------------------------
bool CClipTimeline::PasteIntoMultiTrack( CUtlVector< KeyValues * >& list, bool bReference )
{
	CDmeTrack *pTrack = GetTrackUnderCursor();
	if ( !pTrack )
		return false;

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();

	int nDroppableClips = 0;
	DmeTime_t earliestTime = DMETIME_MAXTIME;
	int c = list.Count();
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pItem = IFM_GetDropClip( list[i], pTrackGroup, pTrack );
		if ( !pItem )
			continue;

		++nDroppableClips;
		if ( pItem->GetStartTime() < earliestTime )
		{
			earliestTime = pItem->GetStartTime();
		}
	}

	// If we don't have clips to paste, then fuggedaboutit
	if ( nDroppableClips == 0 )
		return false;

	{
		m_pDoc->ClearSelection( SELECT_MOVIE );

		// FIXME: Source isn't set to be the timeline since it currently requires a full rebuild
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Paste" );
		CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

		// Insert clips into the appropriate track
		for ( int i = 0; i < c; ++i )
		{
			CDmeClip *pItem = IFM_GetDropClip( list[i], pTrackGroup, pTrack );
			if ( !pItem )
				continue;

			CDmeClip *pInsertionClip = bReference ? pItem : pItem->Copy();
			DmeTime_t startTime = m_pDoc->GetCurrentMediaTime() + pInsertionClip->GetStartTime() - earliestTime;
			pInsertionClip->SetStartTime( startTime );
			pTrack->AddClip( pInsertionClip );
			m_pDoc->AddClipToSelection( SELECT_MOVIE, true, pInsertionClip ); 
		}
	}

	InvalidateLayout();
	PerformLayout();
	return true;
}


//-----------------------------------------------------------------------------
// Main implementation of paste
//-----------------------------------------------------------------------------
void CClipTimeline::PasteInto( bool bReference )
{
	CUtlVector< KeyValues * > list;
	g_pDataModel->GetClipboardData( list );

	if ( !IsDroppable( list ) || list.Count() == 0 )
		return;

	// FIXME: We should be able to paste in attributes too

	// Determine which clip types we have
	if ( !IsFilmTrackGroup() )
	{
		PasteIntoMultiTrack( list, bReference );
		return;
	}

	// Disable snapping
	m_dragStartTime = DmeTime_t( 0 );

	// Deal with film clips
	CUtlVector< CDmeClip * > clips;
	if ( !IFM_IsDroppingClips( GetTrackGroup(), GetTrackGroup()->GetFilmTrack(), clips, list ) )
		return;

	// FIXME: This doesn't do an iterative rebuild of the timeline UI yet, hence source == app
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Paste" );

	int i;
	CUtlVector< CDmeClip * > dmeclips;
	int c = clips.Count();
	for ( i = 0; i < c; ++i )
	{
		if ( !clips[ i ] )
			continue;
		dmeclips.AddToTail( bReference ? clips[ i ] : clips[ i ]->Copy( ) );
	}

	// See if anything is selected in this view
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	if ( selected.Count() > 0 )
	{
		m_ClipDropPos.where = DROP_TIME;
		m_ClipDropPos.droptime = selected[ 0 ]->GetStartTime();
	}
	else
	{
		m_ClipDropPos.where = DROP_END;
	}
	m_pPage->DropFilmClipsAtTime( GetTrackUnderCursor(), dmeclips, m_ClipDropPos );

	// Lay them out
	PerformLayout();
}

DmeTime_t CClipTimeline::GetTimeForPixel( int pixel ) const
{
	pixel += TIMELINE_BORDER + TIMELINE_INNER_BORDER;
	return m_pPage->GetTimeForPixel( pixel );
}

int CClipTimeline::GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle /* = ROUND_NEAREST */ )
{
	int pixel = m_pPage->GetPixelForTime( t, roundStyle );
	pixel -= TIMELINE_BORDER + TIMELINE_INNER_BORDER;
	return pixel;
}

void CClipTimeline::GetMovieBounds( int& startx, int& endx )
{
	startx = m_nMovieStartX;
	endx = m_nMovieEndX;
}

void CClipTimeline::StartAnimation()
{
	m_flAnimStartTime = system()->GetCurrentTime();
	ivgui()->AddTickSignal( GetVPanel(), 0 );
}

void CClipTimeline::UpdateLatchedClip( CDmeClip *clip )
{
	int i, c;
	c = m_ClipPanelList.Count();
	for ( i = 0 ; i < c; ++i )
	{
		CTimeLinePanel *curPanel = m_ClipPanelList[ i ].m_pPanel;
		if ( !curPanel || curPanel->GetClip() != clip )
			continue;

		OldClipPanel_t *latched = FindPrevInfo( clip );
		if ( !latched )
			continue;

		latched->m_rcBounds = m_ClipPanelList[ i ].m_rcDesiredPos;
		break;
	}
}

void CClipTimeline::LatchPrevClips()
{
	if ( m_bSuppressLatchPrevious )
		return;

	m_PrevClips.RemoveAll();

	int i, c;
	c = m_ClipPanelList.Count();
	for ( i = 0 ; i < c; ++i )
	{
		CTimeLinePanel *oldPanel = m_ClipPanelList[ i ].m_pPanel;
		if ( !oldPanel )
			continue;

		// If any old panel is being manipulated, lock the state changes
		if ( oldPanel->IsBeingDragged() )
		{
			m_bSuppressLatchPrevious = true;
		}

		OldClipPanel_t oldInfo;

		oldPanel->GetBounds( oldInfo.m_rcBounds.x, oldInfo.m_rcBounds.y, oldInfo.m_rcBounds.width, oldInfo.m_rcBounds.height );
		oldInfo.m_hClip = oldPanel->GetClip();

		m_PrevClips.AddToTail( oldInfo );
	}
}

void CClipTimeline::InterpolateRect( float frac, const Rect_t &src, const Rect_t &dst, Rect_t& out )
{
	out.x		= Lerp( frac, src.x, dst.x );
	out.y		= Lerp( frac, src.y, dst.y );
	out.width	= Lerp( frac, src.width, dst.width );
	out.height	= Lerp( frac, src.height, dst.height );
}

CClipTimeline::OldClipPanel_t *CClipTimeline::FindPrevInfo( CDmeClip *clip )
{
	int c = m_PrevClips.Count();
	for ( int i = 0; i < c; ++i )
	{
		OldClipPanel_t *info = &m_PrevClips[ i ];
		if ( info->m_hClip.Get() == clip )
			return info;
	}
	return NULL;
}

void CClipTimeline::SetDragOperationsEnabled( bool state )
{
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		ClipPanel_t *item = &m_ClipPanelList[ i ];
		item->m_pPanel->SetDragOperationsEnabled( state );
	}
}


void CClipTimeline::OnMouseDoublePressed( MouseCode code )
{ 
	BaseClass::OnMouseDoublePressed( code );

	// Compute track #
	int mx, my;
	input()->GetCursorPos( mx, my );
	int fx = mx, fy = my;
	ScreenToLocal( mx, my );
	m_pFilmStrip->ScreenToLocal( fx, fy );

	int fx1, fx2;
	m_pFilmStrip->GetMoviePixelRange( &fx1, &fx2 );

	// Check to see if the 
	CDmeTrack *track = NULL;
	if ( (fx >= fx1) && (fx <= fx2) )
	{
		track = GetTrack( my );
	}

	if ( !track )
	{
		CallParentFunction( new KeyValues("MouseDoublePressed", "code", code) );
	}
	else
	{
		CollapseTrack( track, !track->IsCollapsed() );
	}
}

void CClipTimeline::OnTick()
{
	BaseClass::OnTick();

	if ( m_flAnimStartTime <= 0.0f )
		return;

	// These don't do animation
	if ( !IsFilmTrackGroup() || IsForceMultiTrack() )
		return;

	SetDragOperationsEnabled( false );

	float elapsed = system()->GetCurrentTime() - m_flAnimStartTime;

	float snapTime = ifm_snapanimtime.GetFloat();
	snapTime = max( 0.0f, snapTime );
	if ( snapTime > 0.0f &&	elapsed <= snapTime )
	{
		float frac = clamp( elapsed / snapTime, 0.0f, 1.0f );

		// simple spline
		frac = 3 * frac * frac - 2 * frac * frac * frac;
		int c = m_ClipPanelList.Count();
		for ( int i = 0; i < c; ++i )
		{
			ClipPanel_t *item = &m_ClipPanelList[ i ];

			Rect_t tempOld;
			Rect_t current;
			Rect_t *pOld;

			OldClipPanel_t *old = FindPrevInfo( item->m_pPanel->GetClip() );
			if ( !old )
			{
				tempOld = item->m_rcDesiredPos;

				// Have totally new ones grow from center
				int nWideInsert = item->m_rcDesiredPos.width / 4;
				int nTallInset = 0;

				tempOld.x += nWideInsert;
				tempOld.y += nTallInset;
				tempOld.width -= 2 * nWideInsert;
				tempOld.height -= 2 * nTallInset;

				pOld = &tempOld;
				// Blend in alpha at same time
				item->m_pPanel->SetAlpha( ( int )( frac * 255.0f  ) );
			}
			else
			{
				pOld = &old->m_rcBounds;
			}

			InterpolateRect( frac, *pOld, item->m_rcDesiredPos, current );
			item->m_pPanel->SetBounds( current.x, current.y, current.width, current.height );
		}

		// Keep thinking...
		return;
	}

	SetDragOperationsEnabled( true );

	// Done, snap everything to correct pos
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		ClipPanel_t *item = &m_ClipPanelList[ i ];
		item->m_pPanel->SetAlpha( 255.0f );
		item->m_pPanel->SetBounds( item->m_rcDesiredPos.x, item->m_rcDesiredPos.y, item->m_rcDesiredPos.width, item->m_rcDesiredPos.height );
	}

	m_PrevClips.RemoveAll();
	m_flAnimStartTime = -1.0f;
	m_bSuppressLatchPrevious = false;

	ivgui()->RemoveTickSignal( GetVPanel() );
}

void CClipTimeline::OnOpenTrackContextMenu()
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	if ( !m_pDoc )
		return;

	// Compute track #
	int mx, my;
	input()->GetCursorPos( mx, my );
	int fx = mx, fy = my;
	ScreenToLocal( mx, my );
	m_pFilmStrip->ScreenToLocal( fx, fy );

	int fx1, fx2;
	m_pFilmStrip->GetMoviePixelRange( &fx1, &fx2 );

	// Check to see if the 
	CDmeTrack *pTrack = NULL;
	if ( (fx >= fx1) && (fx <= fx2) )
	{
		pTrack = GetTrack( my );
	}

	const char *trackName = pTrack ? pTrack->GetName() : "unnamed";

	m_hContextMenu = new Menu( m_pPage, "ActionMenu" );

	bool bAddSeparator = false;

	CDmElement *pElement = pTrack ? ( CDmElement* )pTrack : ( CDmElement* )GetTrackGroup();
	m_hContextMenu->AddMenuItem( "#BxShowInProperties", CreateElementKeyValues( "ShowInProperties", "element", pElement ), g_pMovieMaker );
	bAddSeparator = true;

	if ( m_pDoc->GetClipStackDepth() > 1 )
	{
		if ( bAddSeparator )
		{
			m_hContextMenu->AddSeparator();
		}

		m_hContextMenu->AddMenuItem( "#BxZoomOut", new KeyValues( "ZoomOut" ), m_pPage );
		bAddSeparator = true;
	}

	// NOTE: This is track-group specific 
	bool bIsFilmTrackGroup = IsFilmTrackGroup();
	if ( !pTrack )
	{
		if ( bAddSeparator )
		{
			m_hContextMenu->AddSeparator();
		}

		m_hContextMenu->AddMenuItem( "#create_trackgroup", new KeyValues( "CreateTrackGroup" ), m_pPage );
		m_hContextMenu->AddMenuItem( "#show_hide_trackgroups", new KeyValues( "ShowHideTrackGroup" ), m_pPage );

		KeyValues *pKeyValues = new KeyValues( "HideTrackGroup" );
		SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#hide_trackgroup", pKeyValues, m_pPage );

		if ( !bIsFilmTrackGroup )
		{
			pKeyValues = new KeyValues( "RenameTrackGroup" );
			SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
			m_hContextMenu->AddMenuItem( "#rename_trackgroup", pKeyValues, m_pPage );

			pKeyValues = new KeyValues( "RemoveTrackGroup" );
			SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
			m_hContextMenu->AddMenuItem( "#remove_trackgroup", pKeyValues, m_pPage );
		}

		m_hContextMenu->AddSeparator();

		pKeyValues = new KeyValues( "ExportToFCPXML" );
		SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#export_trackgroup_to_fcp_xml", pKeyValues, this );
	
		pKeyValues = new KeyValues( "MuteAndCopyToSequence" );
		SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#mute_and_copy_to_sequence", pKeyValues, this );

		bAddSeparator = true;
	}
	 
	if ( !bIsFilmTrackGroup )
	{
		if ( bAddSeparator )
		{
			m_hContextMenu->AddSeparator();
		}

		KeyValues *pKeyValues = new KeyValues( "InsertTrack" );
		SetElementKeyValue( pKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#BxInsertTrack", pKeyValues, m_pPage );
		bAddSeparator = true;
	}

	char menuitem[ 128 ];
	if ( bIsFilmTrackGroup )
	{
		if ( bAddSeparator )
		{
			m_hContextMenu->AddSeparator();
		}
		m_hContextMenu->AddMenuItem( "#BxCompactTrack", new KeyValues( "Compact" ), this );

		Menu *import = new Menu( this, "Import" );
 		import->AddMenuItem( "import_overlays", "#import_overlays", new KeyValues( "ImportOverlays" ), this );
		m_hContextMenu->AddCascadingMenuItem( "#BxImport", this, import );

		// Add the AVI controls
		CDmeFilmClip *pClip = GetCurrentSequence();
		if ( pClip )
		{
			KeyValues *pKeyValues = new KeyValues( "ExportToFCPXML" );
			SetElementKeyValue( pKeyValues, "sequence", m_pDoc->GetCurrentMovie() );
			m_hContextMenu->AddMenuItem( "#export_sequence_to_fcp_xml", pKeyValues, this );

			pKeyValues = new KeyValues( "MuteAndCopyToSequence" );
			SetElementKeyValue( pKeyValues, "sequence", m_pDoc->GetCurrentMovie() );
			m_hContextMenu->AddMenuItem( "#mute_and_copy_to_sequence", pKeyValues, this );
		}

		if ( m_hTrackGroup.Get() )
		{
			m_hContextMenu->AddSeparator();
			int id = m_hContextMenu->AddCheckableMenuItem( "#SFM_UseMultiTrackLayoutForFilmTrackGroup", new KeyValues( "OnToggleMultiTrackLayout" ), this );
			m_hContextMenu->SetMenuItemChecked( id, IsForceMultiTrack() );
		}

	}
	else if ( pTrack )
	{
		if ( bAddSeparator )
		{
			m_hContextMenu->AddSeparator();
		}

		KeyValues *kv;

		Q_snprintf( menuitem, sizeof( menuitem ), "Rename '%s'...", trackName );
		m_hContextMenu->AddMenuItem( menuitem, CreateElementKeyValues( "RenameTrack", "track", pTrack ), this );

		Q_snprintf( menuitem, sizeof( menuitem ), "Delete '%s'", trackName );
		m_hContextMenu->AddMenuItem( menuitem, CreateElementKeyValues( "DeleteTrack", "track", pTrack ), this );

		if ( pTrack->IsSoloTrack() )
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Remove solo '%s'", trackName );
		}
		else
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Solo on '%s'", trackName );
		}
		m_hContextMenu->AddMenuItem( menuitem, CreateElementKeyValues( "SoloTrack", "track", pTrack ), this );

		if ( pTrack->IsMute( false ) )
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Unmute '%s'", trackName );
		}
		else
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Mute '%s'", trackName );
		}
		m_hContextMenu->AddMenuItem( menuitem, CreateElementKeyValues( "MuteTrack", "track", pTrack ), this );

		if ( pTrack->IsCollapsed() )
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Expand '%s'", trackName );
		}
		else
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Collapse '%s'", trackName );
		}
		m_hContextMenu->AddMenuItem( menuitem, CreateElementKeyValues( "CollapseTrack", "track", pTrack ), this );

		m_hContextMenu->AddMenuItem( "Collapse All Tracks", new KeyValues( "CollapseAllTracks" ), this );
		m_hContextMenu->AddMenuItem( "Expand All Tracks", new KeyValues( "ExpandAllTracks" ), this );

		DmeTime_t localtime = m_pDoc->GetCurrentMediaTime();
		DmeTime_t globaltime = m_pDoc->GetTime();

		if ( pTrack->GetClipType() == DMECLIP_SOUND || pTrack->GetClipType() == DMECLIP_FX )
		{
			Q_snprintf( menuitem, sizeof( menuitem ), "Add clip..."  );

			kv = new KeyValues( "AddClipToTrack" );
			SetElementKeyValue( kv, "track", pTrack );
			kv->SetInt( "time", localtime.GetTenthsOfMS() );

			m_hContextMenu->AddMenuItem( menuitem, kv, this );
		}

		if ( pTrack->GetClipType() == DMECLIP_SOUND )
		{
			m_hContextMenu->AddMenuItem( "#set_volume", CreateElementKeyValues( "SetVolume", "track", pTrack ), this );
			m_hContextMenu->AddMenuItem( "#record_narration", CreateElementKeyValues( "RecordNarration", "track", pTrack ), this );

			if ( !pTrack->IsCollapsed() && !pTrack->IsMute() )
			{
				kv = new KeyValues( "ExportTrackToFCPXML" );
				SetElementKeyValue( kv, "track", pTrack	);
				m_hContextMenu->AddMenuItem( "#export_track_to_fcp_xml", kv, this );
			}

		}

		if ( pTrack->GetClipType() == DMECLIP_CHANNEL )
		{
			kv = CreateElementKeyValues( "AddCommandTrigger", "track", pTrack );
			kv->SetInt( "time", localtime.GetTenthsOfMS() );
			m_hContextMenu->AddMenuItem( "Add Command Trigger", kv, this );
		}

		Menu *selectMenu = new Menu( this, "SelectMenu" );

		Q_snprintf( menuitem, sizeof( menuitem ), "Clips in '%s' after %.3f", trackName, globaltime.GetSeconds() );

		kv = CreateElementKeyValues( "SelectInTrack", "track", pTrack );
		kv->SetInt( "time", localtime.GetTenthsOfMS() );
		kv->SetInt( "direction", 1 );
			  
		selectMenu->AddMenuItem( menuitem, kv, this );

		Q_snprintf( menuitem, sizeof( menuitem ), "Clips in '%s' before %.3f", trackName, globaltime.GetSeconds() );

		kv = CreateElementKeyValues( "SelectInTrack", "track", pTrack );
		kv->SetInt( "time", localtime.GetTenthsOfMS() );
		kv->SetInt( "direction", -1 );

		selectMenu->AddMenuItem( menuitem, kv, this );

		Q_snprintf( menuitem, sizeof( menuitem ), "All clips after %.3f", globaltime.GetSeconds() );

		kv = new KeyValues( "SelectAllTracks" );
		kv->SetInt( "time", localtime.GetTenthsOfMS() );
		kv->SetInt( "direction", 1 );

		selectMenu->AddMenuItem( menuitem, kv, this );

		Q_snprintf( menuitem, sizeof( menuitem ), "All clips before %.3f", globaltime.GetSeconds() );

		kv = new KeyValues( "SelectAllTracks" );
		kv->SetInt( "time", localtime.GetTenthsOfMS() );
		kv->SetInt( "direction", -1 );

		selectMenu->AddMenuItem( menuitem, kv, this );

		Q_snprintf( menuitem, sizeof( menuitem ), "All clips" );

		kv = new KeyValues( "SelectAllTracks" );
		kv->SetInt( "time", DMETIME_MINTIME.GetTenthsOfMS() );
		kv->SetInt( "direction", 1 );

		selectMenu->AddMenuItem( menuitem, kv, this );

		m_hContextMenu->AddCascadingMenuItem( "Select", this, selectMenu );

		KeyValues *pTrimHandlesKeyValues = new KeyValues( "TrimHandles" );
		SetElementKeyValue( pTrimHandlesKeyValues, "track", pTrack );
		m_hContextMenu->AddMenuItem( "#BxTrimHandles", pTrimHandlesKeyValues, m_pPage );

		if ( pTrack->GetClipType() == DMECLIP_CHANNEL )
		{
			KeyValues *pRemoveKeysKeyValues = new KeyValues( "RemoveRedundantKeysInLogs" );
			SetElementKeyValue( pRemoveKeysKeyValues, "track", pTrack );
			m_hContextMenu->AddMenuItem( "#BxRemoveRedundantKeysInLogs", pRemoveKeysKeyValues, m_pPage );
		}
	}
	else
	{
		KeyValues *pTrimHandlesKeyValues = new KeyValues( "TrimHandles" );
		SetElementKeyValue( pTrimHandlesKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#BxTrimHandles", pTrimHandlesKeyValues, m_pPage );

		KeyValues *pRemoveKeysKeyValues = new KeyValues( "RemoveRedundantKeysInLogs" );
		SetElementKeyValue( pRemoveKeysKeyValues, "trackGroup", GetTrackGroup() );
		m_hContextMenu->AddMenuItem( "#BxRemoveRedundantKeysInLogs", pRemoveKeysKeyValues, m_pPage );
	}

	CIFMTool::PlaceContextMenu( m_pPage, m_hContextMenu.Get() );
}

void CClipTimeline::OnMissingClipContextMenu()
{
	if ( m_hContextMenu.Get() )
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}

	if ( !m_pDoc || !IsFilmTrackGroup() )
		return;

	// Compute track #
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );

	DmeTime_t t = GetTimeForPixel( mx );
	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( t, false );

	m_hContextMenu = new Menu( this, "ActionMenu" );

	bool bClipAfterBlack = false;

	CDmeTrack *pFilmTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();
	int c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pClip = pFilmTrack->GetClip( i );
		if ( pClip->GetStartTime() >= localTime )
		{
			bClipAfterBlack = true;
			break;
		}
	}
	
	KeyValues *pKeyValues;
	if ( bClipAfterBlack )
	{
		pKeyValues = new KeyValues( "RemoveEmptyClip" );
		pKeyValues->SetInt( "time", localTime.GetTenthsOfMS() );
		m_hContextMenu->AddMenuItem( "#BxRemove", pKeyValues, this );
	}

	pKeyValues = new KeyValues( "ReplaceWithSlug" );
	pKeyValues->SetInt( "time", localTime.GetTenthsOfMS() );
	m_hContextMenu->AddMenuItem( "#BxReplaceWithSlug", pKeyValues, this );

	pKeyValues = new KeyValues( "OnAddClip" );
	pKeyValues->SetInt( "startTime", localTime.GetTenthsOfMS() );
	pKeyValues->SetInt( "mx", mx );
	pKeyValues->SetInt( "my", my );
	m_hContextMenu->AddMenuItem( "#BxAddClip", pKeyValues, this );

	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get() );
}

void CClipTimeline::OnAddClip( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	DmeTime_t startTime( data->GetFloat( "startTime" ) );
	// int mx = data->GetInt( "mx" );
	int my = data->GetInt( "my" );

	// FIXME: This doesn't do an iterative rebuild of the timeline UI yet, hence source == app
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Clip" );

	CDmeFilmClip *newClip = m_pDoc->CreateNewFilmClipInBin();
	if ( !newClip )
		return;

	// Now add it to the timeline
 	CDmeTrack *pTrack = GetTrack( my );
	if ( !pTrack )
		return;

	// If there are no clips in the sequence, just adds the clip at time zero, otherwise, finds the end time of the "previous" clip to the clicked time position
	//  and places the clip there.
	CDmeClip *pPrev, *pNext;

	pTrack->FindAdjacentFilmClips( startTime, pPrev, pNext );

	CUtlVector< CDmeClip * > clips;
	clips.AddToTail( newClip );
	ClipDropPos_t drop;
	drop.where = DROP_TIME;
	if ( pPrev )
	{
		drop.droptime = pPrev->GetEndTime();
	}
	else
	{
		drop.droptime = DmeTime_t( 0 );
	}
	m_pPage->DropFilmClipsAtTime( pTrack, clips, drop );
}

void CClipTimeline::OnExportToFCPXML( KeyValues *data )
{
	g_pMovieMaker->OnExportToFCPXML( data );
}

void CClipTimeline::OnMuteAndCopyToSequence( KeyValues *data )
{
	g_pMovieMaker->OnMuteAndCopyToSequence( data );
}


//-----------------------------------------------------------------------------
// Import overlays
//-----------------------------------------------------------------------------
void CClipTimeline::OnImportOverlays( )
{
	CDmeTrack *pTrack = GetTrackGroup()->GetFilmTrack();
	if ( !pTrack )
		return;

	// Compute current local time
	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( m_pDoc->GetTime(), false );

	const char *pDurationString = registry->ReadString( g_pMovieMaker->GetRegistryName(), "ImportOverlayDuration", "5.0" );
	InputDialog *pClipDuration = new InputDialog( this, "Enter clip duration", "Duration (sec):", pDurationString );
	pClipDuration->SetSmallCaption( true );
	pClipDuration->AddActionSignalTarget( this );
	pClipDuration->SetMultiline( false );
	pClipDuration->AllowNumericInputOnly( true );

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	SetElementKeyValue( pContextKeyValues, "track", pTrack );
	SetDmeTimeKeyValue( pContextKeyValues, "time", localTime );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_IMPORT_OVERLAYS );
	pClipDuration->DoModal( pContextKeyValues );
}


void CClipTimeline::OnCompact()
{
	if ( !m_pDoc )
		return;

	if ( !IsFilmTrackGroup() )
	{
		// Should never happen
		Assert( 0 );
		return;
	}

	Assert( GetTrackGroup()->IsFilmTrackGroup() );

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Compact clips" );

	CDmeTrack *pTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();
	if ( !pTrack )
		return;

	int c = pTrack->GetClipCount();
	if ( c <= 1 )
		return;

	pTrack->SortClipsByStartTime();
	DmeTime_t prevEnd = pTrack->GetClip( 0 )->GetEndTime();
	for ( int i = 1; i < c; ++i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );
		pClip->SetStartTime( prevEnd );
		prevEnd = pClip->GetEndTime();
	}
}


//-----------------------------------------------------------------------------
// Called from the track menu
//-----------------------------------------------------------------------------
void CClipTimeline::OnRenameTrack( KeyValues *pParams )
{
	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( !pTrack )
		return;

	const char *pTrackName = pTrack->GetName();

	InputDialog *pRenameTrackInput = new InputDialog( this, "Rename Track", "Track Name:", pTrackName );
	pRenameTrackInput->SetSmallCaption( true );
	pRenameTrackInput->AddActionSignalTarget( this );
	pRenameTrackInput->SetMultiline( false );

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	SetElementKeyValue( pContextKeyValues, "track", pTrack );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_RENAME_TRACK );
	pRenameTrackInput->DoModal( pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Called by the track context menu to delete tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnDeleteTrack( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( !pTrack )
		return;

	// FIXME: Source isn't set to timeline since this currently requires a full rebuild
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Delete Track" );
	m_hTrackGroup->RemoveTrack( pTrack );
}


//-----------------------------------------------------------------------------
// Called by the track context menu to solo tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnSoloTrack( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( !pTrack )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Solo Track" );
	if ( pTrack->IsSoloTrack( ) )
	{
		CDmeTrack::SetSoloTrack( pTrack->GetClipType(), NULL );
	}
	else
	{
		pTrack->SetSoloTrack( );
		if ( pTrack->IsMute( false ) )
		{
			pTrack->SetMute( false );
		}
	}
}


//-----------------------------------------------------------------------------
// Called by the track context menu to mute tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnMuteTrack( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( !pTrack )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Mute Track" );
	pTrack->SetMute( !pTrack->IsMute( false ) );
}


//-----------------------------------------------------------------------------
// Collapses a track
//-----------------------------------------------------------------------------
void CClipTimeline::CollapseTrack( CDmeTrack *pTrack, bool bCollapse )
{
	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bCollapse ? "Collapse Track" : "Expand Track" );
	pTrack->SetCollapsed( bCollapse );
}


//-----------------------------------------------------------------------------
// Called by the track context menu to collapse tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnCollapseTrack( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( pTrack )
	{
		CollapseTrack( pTrack, !pTrack->IsCollapsed() );
	}
}


//-----------------------------------------------------------------------------
// Called by the track context menu to collapse all tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnCollapseAllTracks()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Collapse All Tracks" );

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int nTracks = pTrackGroup->GetTrackCount( );
	for ( int i = 0; i < nTracks; ++i )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( i );
		pTrack->SetCollapsed( true );
	}
}


//-----------------------------------------------------------------------------
// Called by the track context menu to expand all tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnExpandAllTracks()
{
	if ( !m_pDoc )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Expand All Tracks" );

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int nTracks = pTrackGroup->GetTrackCount( );
	for ( int i = 0; i < nTracks; ++i )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( i );
		pTrack->SetCollapsed( false );
	}
}

//-----------------------------------------------------------------------------
// Called by the track context menu to set volume on sound clips in a track
//-----------------------------------------------------------------------------
void CClipTimeline::OnSetVolume( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" ); 
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_SOUND )
		return;

	float flVolume = -1.0f;

	// Start with the current sound volume
	// If the sounds have different volumes, use 1.0
	int nSoundClips = pTrack->GetClipCount();
	for ( int i = 0; i < nSoundClips; ++i )
	{
		CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pTrack->GetClip( i ) );
		if ( pSoundClip == NULL )
			continue;

		CDmeGameSound *pSound = CastElement< CDmeGameSound >( pSoundClip->m_Sound );
		if ( pSound == NULL )
			continue;

		if ( flVolume < 0.0f )
		{
			flVolume = pSound->m_Volume;
		}
		else if ( flVolume != pSound->m_Volume )
		{
			flVolume = 1.0f;
			break;
		}
	}

	if ( flVolume < 0.0f )
	{
		flVolume = 1.0f;
	}

	char pVolumeStr[32];
	sprintf( pVolumeStr, "%f", clamp( flVolume, 0, 1 ) );

	InputDialog *pVolumeInput = new InputDialog( this, "Edit Volume", "Enter volume", pVolumeStr );
	pVolumeInput->AddActionSignalTarget( this );
	pVolumeInput->SetMultiline( false );
	pVolumeInput->AllowNumericInputOnly( true );

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	SetElementKeyValue( pContextKeyValues, "track", pTrack );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_VOLUME );
	pVolumeInput->DoModal( pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Called by the track context menu to record narration into a sound track
//-----------------------------------------------------------------------------
void CClipTimeline::OnRecordNarration( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" ); 
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_SOUND )
		return;
	
	m_pDoc->OnRecordNarration( pTrack, m_pDoc->GetTime(), m_pDoc->GetTime() );
	m_pDoc->Unpause();
}


//-----------------------------------------------------------------------------
// Returns the current sequence
//-----------------------------------------------------------------------------
CDmeFilmClip* CClipTimeline::GetCurrentSequence( )
{
	CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( m_pDoc->GetCurrentClip() );
	if ( !pFilmClip )
		return NULL;

	CDmeTrack *pFilmTrack = pFilmClip->GetFilmTrack();
	if ( !pFilmTrack || pFilmTrack->GetClipCount() > 0 )
		return pFilmClip;

	return NULL;
}


//-----------------------------------------------------------------------------
// Called when the sound picker has picked a sound
//-----------------------------------------------------------------------------
void CClipTimeline::OnSoundSelected( KeyValues *pKeyValues )
{
	KeyValues *pContextKeyValues = pKeyValues->FindKey( "context" );
	DmeTime_t time( pContextKeyValues->GetInt( "time" ) );
	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pContextKeyValues, "track" );
	int nCount = pKeyValues->GetInt( "count" );
	KeyValues *pSounds = pKeyValues->FindKey( "wavs" );
	bool bIsGameSound = ( pSounds == NULL );
	if ( bIsGameSound )
	{
		pSounds = pKeyValues->FindKey( "gamesounds" );
	}
	if ( !pSounds || nCount == 0 )
		return;

	// FIXME: Source isn't set to timeline because this currently generates a rebuild
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Sound Clip(s)" );

	for ( int i = 0; i < nCount; ++i )
	{
		char pBuf[32];
		Q_snprintf( pBuf, sizeof(pBuf), "%d", i );

		const char *pSoundName = pSounds->GetString( pBuf, NULL );
		if ( pSoundName )
		{
			CDmeSoundClip *pClip = m_pDoc->CreateGameSoundAtTime( pTrack, pSoundName, bIsGameSound, time );
			if ( pClip )
			{
				time += pClip->GetTimeFrame()->GetDuration();
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Called when the string picker has picked a clip type
//-----------------------------------------------------------------------------
void CClipTimeline::OnPicked( KeyValues *pKeyValues )
{
	KeyValues *pContextKeyValues = pKeyValues->FindKey( "context" );
	DmeTime_t time( pContextKeyValues->GetInt( "time" ) );
	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pContextKeyValues, "track" );
	if ( !pTrack )
		return;

	int nChoiceIndex = pKeyValues->GetInt( "choiceIndex", -1 );
	if ( nChoiceIndex < 0 )
		return;

	const char *pElementType = CDmeFXClip::FXClipType( nChoiceIndex );

	char buf[512];
	Q_snprintf( buf, sizeof(buf), "Create %s Clip", pElementType );

	// FIXME: Source isn't set to timeline because this currently generates a rebuild
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, buf );

	CDmeFXClip *pClip = CastElement< CDmeFXClip >( m_pDoc->CreateClipOfType( pElementType, "New Clip", time, DmeTime_t( 1.0f ) ) );
	if ( pClip )
	{
		pTrack->AddClip( pClip );
	}
}


//-----------------------------------------------------------------------------
// Adds a clip to a track
//-----------------------------------------------------------------------------
void CClipTimeline::OnAddClipToTrack( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( data, "track" );
	DmeTime_t localTime = m_pDoc->GetCurrentMediaTime();

	// FIXME: This is sort of a hack for our demo
	switch ( pTrack->GetClipType() )
	{
	case DMECLIP_SOUND:
		{
			CSoundPickerFrame *pSoundPickerDialog = g_pMovieMaker->GetSoundPickerFrame( this, true /*allow multiselect*/ );

			KeyValues *pContextKeyValues = new KeyValues( "context" );
			pContextKeyValues->SetInt( "time", localTime.GetTenthsOfMS() );
			SetElementKeyValue( pContextKeyValues, "track", pTrack );
			pSoundPickerDialog->DoModal( CSoundPicker::PICK_WAVFILES, NULL, pContextKeyValues );
		}
		break;

	case DMECLIP_FX:
		{
			PickerList_t vec( 0, CDmeFXClip::FXClipTypeCount() );
			for ( int i = 0; i < CDmeFXClip::FXClipTypeCount(); ++i )
			{
				const char *pFXClipDescription = CDmeFXClip::FXClipDescription(i);
				int j = vec.AddToTail();
				vec[j].m_pChoiceString = pFXClipDescription;
				vec[j].m_pChoiceValue = pFXClipDescription;
			}

			CPickerFrame *pFXPickerDialog = new CPickerFrame( g_pMovieMaker->GetRootPanel(), "Select Effect Type", "Effect Type", NULL );
			KeyValues *pContextKeyValues = new KeyValues( "context" );
			pContextKeyValues->SetInt( "time", localTime.GetTenthsOfMS() );
			SetElementKeyValue( pContextKeyValues, "track", pTrack );
			pFXPickerDialog->AddActionSignalTarget( this );
			pFXPickerDialog->DoModal( vec, pContextKeyValues );
		}
		break;

	default:
		break;
	}
}


//-----------------------------------------------------------------------------
// Called by the track context menu to select clips in a track
//-----------------------------------------------------------------------------
void CClipTimeline::OnSelectInTrack( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( !pTrack )
		return;

	DmeTime_t localTime( pParams->GetInt( "time" ) );
	bool bForwards = pParams->GetInt( "direction" ) > 0;

	m_pDoc->ClearSelection( SELECT_MOVIE );
	m_pDoc->SelectInTrack( pTrack, SELECT_MOVIE, bForwards, localTime );
}


//-----------------------------------------------------------------------------
// Called by the track context menu to select clips in all tracks
//-----------------------------------------------------------------------------
void CClipTimeline::OnSelectAllTracks( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	m_pDoc->ClearSelection( SELECT_MOVIE );

	DmeTime_t localTime( data->GetInt( "time" ) );
	bool bForwards = data->GetInt( "direction" ) > 0;

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int nTracks = pTrackGroup->GetTrackCount( );
	for ( int i = 0; i < nTracks; ++i )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( i );
		m_pDoc->SelectInTrack( pTrack, SELECT_MOVIE, bForwards, localTime );
	}
}


//-----------------------------------------------------------------------------
// Removing empty gaps
//-----------------------------------------------------------------------------
void CClipTimeline::OnRemoveEmptyClip( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	DmeTime_t localTime( data->GetInt( "time" ) );

	// Compute the start + end time of the gap
	CDmeTrack *pTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();

	CDmeClip *pPreviousClip = NULL;
	CDmeClip *pNextClip = NULL;
	int c = pTrack ? pTrack->GetClipCount() : 0;
	for ( int i = 0; i < c; ++i )
	{
		pNextClip = pTrack->GetClip(i);
		if ( pNextClip->GetStartTime() >= localTime )
			break;
		pPreviousClip = pNextClip;
		pNextClip = NULL;
	}

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Empty Gap" );
	if ( !pPreviousClip )
	{
		DmeTime_t shiftTime = pNextClip->GetStartTime();
		pTrack->ShiftAllClips( -shiftTime ); 
	}
	else
	{
		DmeTime_t shiftTime = pNextClip->GetStartTime() - pPreviousClip->GetEndTime();
		pTrack->ShiftAllFilmClipsAfter( pPreviousClip, -shiftTime );
	}
}


//-----------------------------------------------------------------------------
// Replacing empty gaps with black slugs
//-----------------------------------------------------------------------------
void CClipTimeline::OnReplaceWithSlug( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	DmeTime_t localTime( data->GetInt( "time" ) );

	// Compute the start + end time of the gap
	CDmeTrack *pFilmTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	CDmeClip *pPreviousClip, *pNextClip;
	pFilmTrack->FindAdjacentFilmClips( localTime, pPreviousClip, pNextClip );

	CDmeClip *pParentClip = m_pDoc->GetCurrentClip();
	DmeTime_t startTime = pPreviousClip ? pPreviousClip->GetEndTime() : pParentClip->GetStartInChildMediaTime();
	DmeTime_t endTime = pNextClip ? pNextClip->GetStartTime() : pParentClip->GetEndInChildMediaTime();
	m_pDoc->InsertSlug( pFilmTrack, startTime, endTime );
}


//-----------------------------------------------------------------------------
// Add command trigger element and associated channelsclip and channel
//-----------------------------------------------------------------------------
void CClipTimeline::OnAddCommandTrigger( KeyValues *data )
{
	if ( !m_pDoc )
		return;

	// yes, the default text is incredibly situation-specific, but this is all a big hack anyways
	InputDialog *pInput = new InputDialog( this, "Edit Command", "Enter command", "ent_fire lcs_attack02 trigger 1" );
	pInput->AddActionSignalTarget( this );
	pInput->SetMultiline( false );

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( data, "track" );
	KeyValues *pContextKeyValues = new KeyValues( "context" );
	SetElementKeyValue( pContextKeyValues, "track", pTrack );
	pContextKeyValues->SetInt( "time", data->GetInt( "time" ) );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_ADD_COMMAND_TRIGGER );
	pInput->DoModal( pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Sets the volume on all clips in a track
//-----------------------------------------------------------------------------
void CClipTimeline::OnInputCompletedSetVolume( CDmeTrack *pTrack, float flVolume )
{
	if ( pTrack->GetClipType() != DMECLIP_SOUND )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Volume" );

	int nSoundClips = pTrack->GetClipCount();
	for ( int i = 0; i < nSoundClips; ++i )
	{
		CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pTrack->GetClip( i ) );
		if ( pSoundClip == NULL )
			continue;

		CDmeGameSound *pSound = CastElement< CDmeGameSound >( pSoundClip->m_Sound );
		if ( pSound == NULL )
			continue;

		pSound->m_Volume = flVolume;
	}
}


//-----------------------------------------------------------------------------
// We selected an asset
//-----------------------------------------------------------------------------
void CClipTimeline::OnAssetSelectedImportOverlays( KeyValues *pParams, KeyValues *pContext )
{
	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pContext, "track" );
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_FILM )
		return;

	KeyValues *pAssets = pParams->FindKey( "assets" );
	if ( !pAssets )
		return;

	DmeTime_t startTime = GetDmeTimeKeyValue( pContext, "time" );
	DmeTime_t clipDuration = GetDmeTimeKeyValue( pContext, "clipDuration" );

	CDmeClip *pClip = pTrack->FindFilmClipAtTime( startTime );
	if ( pClip )
	{
		startTime = pClip->GetStartTime();
	}
	else
	{
		CDmeClip *pPrevClip, *pNextClip;
		CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
		pTrack->FindAdjacentFilmClips( startTime, pPrevClip, pNextClip );
		startTime = pPrevClip ? pPrevClip->GetEndTime() : pCurrentClip->GetStartInChildMediaTime();
	}

	bool bFoundOverlay = false;

	{
		// FIXME: This currently doesn't set source to timeline because it generates a full rebuild
 		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Import Overlays" );
		KeyValues *pAsset;
		for ( pAsset = pAssets->GetFirstValue(); pAsset; pAsset = pAsset->GetNextValue() )
		{
			const char *pOverlayName = pAsset->GetString();
			if ( !pOverlayName || !pOverlayName[0] )
				continue;

			bFoundOverlay = true;
			pTrack->InsertSpaceInFilmTrack( startTime, startTime + clipDuration );

			char pOverlayBase[MAX_PATH];
			Q_FileBase( pOverlayName, pOverlayBase, sizeof( pOverlayBase ) );
			CDmeFilmClip *pFilmClip = CreateElement< CDmeFilmClip >( pOverlayBase, pTrack->GetFileId() );
			pFilmClip->CreateBookmarkSet();
			pFilmClip->SetStartTime( startTime );
			pFilmClip->SetDuration( clipDuration );
			pFilmClip->SetOverlay( pOverlayName );
			pFilmClip->SetClipText( pOverlayName );
			pTrack->AddClip( pFilmClip );

			startTime += clipDuration;
		}

		if ( bFoundOverlay )
		{
			m_pDoc->FixupFilmClipOverlaps( pTrack );
		}
		else
		{
			guard.Abort();
		}
	}

	if ( bFoundOverlay )
	{
		InvalidateLayout();
	}
}

	
//-----------------------------------------------------------------------------
// Called by a picker
//-----------------------------------------------------------------------------
void CClipTimeline::OnAssetSelected( KeyValues *pParams )
{
	KeyValues *pContext = pParams->FindKey( "context" );
	Assert( pContext );
	int nOperation = pContext->GetInt( "operation", -1 );

	switch( nOperation )
	{
	case ASSET_SELECTED_IMPORT_OVERLAYS:
		OnAssetSelectedImportOverlays( pParams, pContext );
		break;
	}
}


//-----------------------------------------------------------------------------
// Imports overlays into a film track
//-----------------------------------------------------------------------------
void CClipTimeline::OnInputCompletedImportOverlays( CDmeTrack *pTrack, DmeTime_t t, DmeTime_t clipDuration )
{
	if ( pTrack->GetClipType() != DMECLIP_FILM )
		return;

	if ( clipDuration <= DMETIME_ZERO )
		return;

	// Store setting to registry
	char pTempBuf[256];
	Q_snprintf( pTempBuf, sizeof(pTempBuf), "%.5f", clipDuration.GetSeconds() );
	registry->WriteString( g_pMovieMaker->GetRegistryName(), "ImportOverlayDuration", pTempBuf );

	// Choose materials
	CVMTPickerFrame *pOverlayPickerDialog = new CVMTPickerFrame( g_pMovieMaker->GetRootPanel(), "Select overlay material(s)", true );
	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "operation", ASSET_SELECTED_IMPORT_OVERLAYS );
	SetDmeTimeKeyValue( pContextKeyValues, "time", t );
	SetDmeTimeKeyValue( pContextKeyValues, "clipDuration", clipDuration );
	SetElementKeyValue( pContextKeyValues, "track", pTrack );
	pOverlayPickerDialog->AddActionSignalTarget( this );
	pOverlayPickerDialog->DoModal( pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Apply operations once the user has entered data into the input dialog
//-----------------------------------------------------------------------------
void CClipTimeline::OnInputCompleted( KeyValues *pParams )
{
	KeyValues *pContext = pParams->FindKey( "context" );
	Assert( pContext );

	const char *pText = pParams->GetString( "text" ); 

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pContext, "track" );
	int nOperation = pContext->GetInt( "operation", -1 );

	if ( pText == NULL || pTrack == NULL || nOperation < 0 )
		return;

	switch( nOperation )
	{
	case INPUT_OPERATION_SET_VOLUME:
		OnInputCompletedSetVolume( pTrack, Q_atof( pText ) );
		break;

	case INPUT_OPERATION_RENAME_TRACK:
		if ( m_pDoc )
		{
			CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Rename Track" );
			pTrack->SetName( pText );
		}
		break;

	case INPUT_OPERATION_ADD_COMMAND_TRIGGER:
		if ( m_pDoc )
		{
			DmeTime_t time( pContext->GetInt( "time" ) );
			m_pDoc->AddCommandTrigger( pTrack, pText, time );
		}
		break;

	case INPUT_OPERATION_IMPORT_OVERLAYS:
		{
			DmeTime_t startTime = GetDmeTimeKeyValue( pContext, "time" );
			DmeTime_t clipDuration = DmeTime_t( Q_atof( pText ) );
			OnInputCompletedImportOverlays( pTrack, startTime, clipDuration );
		}
		break;
	}
}


void CClipTimeline::OnOpenContextMenu()
{
	m_pPage->CreateActionMenu();
}

void CClipTimeline::ClearSelection( )
{
	if ( m_pDoc )
	{
		m_pPage->ClearBookmarkSelection();
		m_pPage->SetLastClickedClip( NULL );
		m_pDoc->ClearSelection( SELECT_MOVIE );
		m_pDoc->Pause();
	}
}


void CClipTimeline::OnMousePressed( MouseCode code )
{
	BaseClass::OnMousePressed( code );

	if ( code == MOUSE_RIGHT )
	{
		if ( !IsClipPanelBeingDragged() )
		{
			if ( !m_bIsChainingMousePressFromChild )
			{
				OnOpenTrackContextMenu();
			}
			else
			{
				OnOpenContextMenu();
			}
		}
	}
	else if ( code == MOUSE_LEFT )
	{
		ClearSelection();
	}

	RequestFocus();
}

void CClipTimeline::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_Blink[ 0 ] = pScheme->GetColor( "IFMDrop.BlinkCursor1", m_Blink[ 0 ] );
	m_Blink[ 1 ] = pScheme->GetColor( "IFMDrop.BlinkCursor2", m_Blink[ 1 ] );

	m_FilmColor[DMECLIP_FILM+1] = pScheme->GetColor( "FilmStrip.FilmBgColor", Color( 75, 75, 220, 128 ) );
	m_FilmColor[DMECLIP_SOUND+1] = pScheme->GetColor( "FilmStrip.AudioBgColor", Color( 75, 220, 75, 128 ) );
	m_FilmColor[DMECLIP_FX+1] = pScheme->GetColor( "FilmStrip.FXBgColor", Color( 220, 75, 75, 128 ) );
	m_FilmColor[DMECLIP_CHANNEL+1] = pScheme->GetColor( "FilmStrip.ChannelsBgColor", Color( 220, 220, 75, 128 ) );
	m_FilmColor[DMECLIP_UNKNOWN+1] = pScheme->GetColor( "FilmStrip.UnknownBgColor", Color( 255, 255, 255, 128 ) );

	m_MultiTrackDividerColor = pScheme->GetColor( "Clip.TrackBorder", Color( 100, 100, 100, 128 ) );

	m_TrackNameFont = pScheme->GetFont( "DefaultVerySmall" );
	m_DropTimeColor = pScheme->GetColor( "Clip.DropTimeColor", m_DropTimeColor );
	m_DropTimeColorBg = pScheme->GetColor( "Clip.DropTimeColorBg", m_DropTimeColorBg );
	m_DropTimeColorBorder = pScheme->GetColor( "Clip.DropTimeColorBorder", m_DropTimeColorBorder );
	m_StartDragColor = pScheme->GetColor( "Clip.StartDragColor", m_StartDragColor );

	m_DropTimeFont = pScheme->GetFont( "Default" );
}


// For handling multiple selections...

void CClipTimeline::GetAdditionalDragPanels( Panel *skip, CUtlVector< Panel * >& draggables )
{
	if ( !m_pDoc )
	{
		return;
	}
	int i, c;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	c = m_ClipPanelList.Count();
	if ( !c )
	{
		return;
	}

	for ( i = 0; i < c; ++i )
	{
		CTimeLinePanel *image = GetClipPanel( i )->m_pPanel;
		if ( image == skip )
			continue;

		// Already in list?
		if ( draggables.Find( (Panel *)image ) != draggables.InvalidIndex() )
			continue;

		CDmeClip *clip = image->GetClip();

		int idx = selected.Find( clip );
		if ( idx == selected.InvalidIndex() )
			continue;

		draggables.AddToTail( (Panel *)image );
	}	
}



float CClipTimeline::GetPixelsPerSecond()
{
	return 20.0f * m_pPage->GetScale();
}


void CClipTimeline::ShowFilmStrip( bool state )
{
	Assert( m_pFilmStrip );

	m_pFilmStrip->SetVisible( state );
}


void CClipTimeline::FindClipPanelsBeingDragged( CUtlVector< ClipPanel_t	* >& list )
{
	list.RemoveAll();
	int c = m_ClipPanelList.Count();
	for ( int i = 0 ; i < c ; ++i )
	{
		if ( m_ClipPanelList[ i ].m_pPanel->IsBeingDragged() )
		{
			list.AddToTail( &m_ClipPanelList[ i ] );
		}
	}
}


bool CClipTimeline::IsClipPanelBeingDragged()
{
	CUtlVector< ClipPanel_t	* > list ;
	FindClipPanelsBeingDragged( list );
	return list.Count() != 0;
}


int CClipTimeline::GetSingleTrackClipHeight()
{
	float flDefaultHeight = (float)DMEFILMCLIP_DEFAULT_SIZE;
	float flScale = 1.0f;
	if ( m_hTrackGroup )
	{
		flScale *= m_hTrackGroup->GetDisplayScale();
		if ( m_Dividers.Count() >= 1 )
		{
			Divider_t &div = m_Dividers[ 0 ];
			CTrackBar *pTrackBar = div.m_pTrackBar;
			CDmeTrack *pTrack = pTrackBar->GetTrack();
			if ( pTrack )
			{
				flScale *= pTrack->GetDisplayScale();
			}
		}
	}

	int height = (int)( flScale * flDefaultHeight );
	return height;
}

void CClipTimeline::GetSingleTrackClipTopBottom( int& top, int& bottom )
{ 
	int stripBoundary = 24 + TIMELINE_UPPER_BORDER_HEIGHT;
	top = 2 + stripBoundary;
	bottom = top + GetSingleTrackClipHeight();
}


int CClipTimeline::SingleTrackPerformLayout( int w )
{
	Assert( m_pDoc );

	if ( m_PrevClips.Count() == 0 && 
		IsClipPanelBeingDragged() && 
		!m_bSuppressLatchPrevious )
	{
		LatchPrevClips();
		m_bSuppressLatchPrevious = true;
	}

	int t, b;
	GetSingleTrackClipTopBottom( t, b );

	// Top of film strip
	int stripBoundary = t - 2 - TIMELINE_UPPER_BORDER_HEIGHT;
	// Clip track height
	int height = b - t;
	// Start at clip track top
	int ypos = t;
	// Final height required
	int bottomy = b + stripBoundary + 2;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
	DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );

	m_nMovieStartX	= GetPixelForTime( startTime );
	m_nMovieEndX	= GetPixelForTime( endTime );

	int c = m_ClipPanelList.Count();
	if ( c != 0 )
	{
		CUtlVector< CDmeClip * > selected;
		m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

		bool isTransitioning = m_PrevClips.Count() != 0;

		for ( int i = 0; i < c; ++i )
		{
			ClipPanel_t *info = GetClipPanel( i );
			Assert( info->m_pPanel );
			if ( !info->m_pPanel->IsVisible() )
				continue;
	
			CDmeClip *pClip = info->m_pPanel->GetClip();
			if ( !pClip || pClip->GetClipType() != DMECLIP_FILM )
				continue;

			startTime = m_pDoc->FromCurrentMediaTime( pClip->GetStartTime(), false );
			endTime   = m_pDoc->FromCurrentMediaTime( pClip->GetEndTime(), false );

			if ( startTime > endTime ) // if there's a negative scale up the clip hierarchy
			{
				V_swap( startTime, endTime );
			}

			int leftEdge  = GetPixelForTime( startTime );
			int rightEdge = GetPixelForTime( endTime );

			leftEdge  = clamp( leftEdge,  0, w );
			rightEdge = clamp( rightEdge, 0, w );

			int width = rightEdge - leftEdge;

			if ( m_bSuppressLatchPrevious || !isTransitioning )
			{
				info->m_pPanel->SetBounds( leftEdge, ypos, width, height );
			}

			info->m_rcDesiredPos.x		= leftEdge;
			info->m_rcDesiredPos.y		= ypos;
			info->m_rcDesiredPos.width	= width;
			info->m_rcDesiredPos.height = height;

			int idx = selected.Find( pClip );
			bool isSelected = idx  != selected.InvalidIndex();
			info->m_pPanel->SetPanelSelected( isSelected );
		}
	}

	Assert( m_pFilmStrip );

	int filmy = ypos - stripBoundary;
	int filmh = height + 2 * stripBoundary;

	PositionFilmStrip( 0, filmy, w, filmh );
	if ( m_Dividers.Count() > 0 )
	{
		m_Dividers[0].topy = filmy;
		m_Dividers[0].bottomy = filmy + filmh;
	}
	PositionEmptyFilm( 0, ypos - TIMELINE_UPPER_BORDER_HEIGHT, w, height );
	OnTick();

	return bottomy;
}

static void DrawJaggedEdge( bool rightFacing, int x1, int y1, int x2, int y2 )
{
	int h = y2 - y1;

	int jaggyWide = 3;
	int jaggyTall = 3;

	int numJaggies = h / ( 2 * jaggyTall );
	int remainder = h - numJaggies * 2 * jaggyTall;
	int ypos = y1;
	for ( int j = 0; j < numJaggies; ++j )
	{
		// Draw a jaggy
		if ( rightFacing )
		{
			for ( int x = x1; x < x1 + jaggyWide; ++x, ypos++ )
			{
                surface()->DrawFilledRect( x1, ypos, x, ypos + 1 );
			}
			for ( int x = x1 + jaggyWide - 1; x >= x1; --x, ypos++ )
			{
                surface()->DrawFilledRect( x1, ypos, x, ypos + 1 );
			}

			if ( --remainder >= 0 )
			{
				surface()->DrawFilledRect( x1 , ypos, x1 + 1, ypos + 1 );
				++ypos;
			}
		}
		else
		{
			for ( int x = x2-1; x >= x2 - jaggyWide; --x, ypos++ )
			{
                surface()->DrawFilledRect( x, ypos, x2, ypos + 1 );
			}
			for ( int x = x2 - jaggyWide; x < x2; ++x, ypos++ )
			{
                surface()->DrawFilledRect( x, ypos, x2, ypos + 1 );
			}

			if ( --remainder >= 0 )
			{
				surface()->DrawFilledRect( x2 , ypos, x2 - 1, ypos + 1 );
				++ypos;
			}
		}
	}
}

struct coord_t
{
	float x, y;
	float u, v;
	Color clr;
};

static void AddQuad( CUtlVector< coord_t >& list, int left, int top, int right, int bottom, byte r, byte g, byte b, byte lAlpha, byte rAlpha, float startu, float endu, bool flipY, bool splitY )
{
    float topv = 0.0f;
	float bottomv = 1.0f;

	if ( splitY )
	{
		if( !flipY )
		{
			topv = 0.0f;
			bottomv = 0.5f;
		}
		else
		{
			topv = 0.5f;
			bottomv = 0.0f;
		}
	}

	coord_t c;
	c.clr = Color( r, g, b, lAlpha );
	c.x = left;
	c.y = top;
	c.u = startu;
	c.v = topv;

	list.AddToTail( c );

	c.clr = Color( r, g, b, rAlpha );
	c.x = right;
	c.y = top;
	c.u = endu;
	c.v = topv;

	list.AddToTail( c );

	c.clr = Color( r, g, b, rAlpha );
	c.x = right;
	c.y = bottom;
	c.u = endu;
	c.v = bottomv;

	list.AddToTail( c );

	c.clr = Color( r, g, b, lAlpha );
	c.x = left;
	c.y = bottom;
	c.u = startu;
	c.v = bottomv;

	list.AddToTail( c );
}



void ComputeTexCoordAndAlpha( int xpos, float texWide, int startX, int bounds[ 4 ], byte alphas[ 4 ], float& u, byte& alpha )
{
	Assert( xpos >= bounds[ 0 ] );
	Assert( xpos <= bounds[ 3 ] );

	for ( int i = 0; i < 4; ++i )
	{
		if ( i < 3 )
		{
			int leftx = bounds[ i ];
			int rightx = bounds[ i + 1 ];

			if ( xpos < leftx || xpos > rightx )
			{
				continue;
			}

			byte leftAlpha = alphas[ i ];
			byte rightAlpha = alphas[ i + 1 ];

			float f = (float)( xpos - leftx ) / ( float )( rightx - leftx );

			alpha = Lerp( f, leftAlpha, rightAlpha );

			u = ( xpos - startX ) / texWide;
			return;
		}
	}

	Assert( 0 );
}

void AddMediaQuads( CUtlVector< coord_t >& coords, int bounds[ 4 ], int alpha, int startx, int endx, int zerox, float texWide, int y, int h, byte r, byte g, byte b, bool flipY, bool splitY )
{
	float u1 = 0.0f;
	float u2 = 1.0f;

	byte a1 = 0;
	byte a2 = 0;

	byte alphas[ 4 ];
	alphas[ 0 ] = 0;
	alphas[ 1 ] = alpha;
	alphas[ 2 ] = alpha;
	alphas[ 3 ] = 0;

	for ( int area = 0; area <= 2; ++area )
	{
		// Figure out how much is inside the left area
		int lx = max( bounds[ area ], startx );
		int rx = min( endx, bounds[ area+1 ] );

		if ( lx < rx )
		{
			ComputeTexCoordAndAlpha( lx, texWide, zerox, bounds, alphas, u1, a1 );
			ComputeTexCoordAndAlpha( rx, texWide, zerox, bounds, alphas, u2, a2 );

			AddQuad( coords, lx, y, rx, y + h, r, g, b, a1, a2, u1, u2, flipY, splitY );
		}
	}
}

void DrawMesh( IMesh *pMesh, const CUtlVector< coord_t > &coords, float zpos )
{
	int numquads = coords.Count() / 4;

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, numquads );

	for ( int i = 0; i < numquads; ++i )
	{
		int idx = i * 4;
		for ( int j = 0; j < 4; ++j )
		{
			const coord_t& tl = coords[ idx + j ];
			meshBuilder.Color4ub( tl.clr[0], tl.clr[1], tl.clr[2], tl.clr[3] );
			meshBuilder.TexCoord2f( 0, tl.u,tl.v );
			meshBuilder.Position3f( tl.x, tl.y, zpos );
			meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 1>();
		}
	}

	meshBuilder.End();
	pMesh->Draw();
}


void CClipTimeline::PaintMediaPreview()
{
	int i, c;

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	bool bIsFilmTrackGroup = pTrackGroup ? pTrackGroup->IsFilmTrackGroup() : false;
	bool bIsForceMultiTrack = IsForceMultiTrack();
	if ( bIsFilmTrackGroup && !bIsForceMultiTrack )
	{
		PaintEmptyFilm();
	}

#ifdef _DEBUG
	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeClip *pOwnerClip = pTrackGroup->GetOwnerClip();
	Assert( pOwnerClip && ( pCurrentClip == pOwnerClip ) );
#endif

	int xofs = 0, yofs = 0;
	LocalToScreen( xofs, yofs );

	int texWide = m_pRippleTape->GetMappingWidth();

	float zpos = surface()->GetZPos();

	CUtlVector< coord_t > mediaCoords, zeroOffsetCoords;

	CUtlVector< ClipPanel_t * > list;
	CUtlVector< CTimeLinePanel * > extended;

	FindClipPanelsBeingDragged( list );
	c = list.Count();
	for ( i = 0; i < c; ++i )
	{
		ClipPanel_t *cp = list[ i ];
		if ( !cp )
			continue;
		
		CDmeClip *clip = CastElement< CDmeClip >( cp->m_pPanel->GetClip() );
		if ( !clip )
			continue;

		if ( clip->IsA< CDmeSoundClip >() )
		{
			extended.AddToTail( cp->m_pPanel );
		}

		DmeTime_t subStartTime, subEndTime;
		if ( !m_pDoc->EstimateMediaRange( clip, subStartTime, subEndTime ) )
		{
			subStartTime = DMETIME_ZERO;
			subEndTime = DMETIME_ZERO;
		}

		DmeTime_t localZeroTime  = clip->FromChildMediaTime( DMETIME_ZERO, false );
		DmeTime_t localStartTime = clip->FromChildMediaTime( subStartTime, false );
		DmeTime_t localEndTime   = clip->FromChildMediaTime( subEndTime, false );

		DmeTime_t globalZeroTime  = m_pDoc->FromCurrentMediaTime( localZeroTime, false );
		DmeTime_t globalStartTime = m_pDoc->FromCurrentMediaTime( localStartTime, false );
		DmeTime_t globalEndTime   = m_pDoc->FromCurrentMediaTime( localEndTime, false );

		int zerox  = GetPixelForTime( globalZeroTime );
		int startx = GetPixelForTime( globalStartTime );
		int endx   = GetPixelForTime( globalEndTime );

		int outsidegap = texWide;

		int x, y, w, h;
		cp->m_pPanel->GetBounds( x, y, w, h );

		int border = 7;
		int tracktop, trackbottom;
		if ( bIsFilmTrackGroup && !bIsForceMultiTrack )
		{
			GetSingleTrackClipTopBottom( tracktop, trackbottom );
		}
		else
		{
			tracktop = y;
			trackbottom = y + h;
			border = 4;
		}

		int trackHeight = trackbottom - tracktop;

		bool flipY = ( i == 1 );
		bool splitY = ( c == 2 );

		if ( !splitY )
		{
			y = tracktop - border;
			h = trackHeight + 2 * border;
		}
		else
		{
			if ( i == 0 )
			{
				y = tracktop - border;
				h = trackHeight / 2 + border - 1;
			}
			else if ( i == 1 )
			{
				y = tracktop + trackHeight / 2;
				h = trackHeight / 2 + border - 1;
			}
			else
			{
				Assert( 0 );
			}
		}

		startx += xofs;
		endx += xofs;
		zerox += xofs;
//		x += xofs;
		y += yofs;

		int bounds[ 4 ];
		bounds[ 0 ] = xofs + clamp( x - outsidegap, 0, GetWide() );
		bounds[ 1 ] = xofs + clamp( x, 0, GetWide() );
		bounds[ 2 ] = xofs + clamp( x + w, 0, GetWide() );
		bounds[ 3 ] = xofs + clamp( x + w  + outsidegap, 0, GetWide() );

		float scale = clip->GetTimeScale();
		float texWide = trackHeight / scale;
		if ( texWide == 0.0f )
		{
			texWide = 1e-6f;
		}

		if ( startx > endx )
		{
			V_swap( startx, endx ); // negative scale
		}

		byte r = 255, g = 255, b = 255;
		if ( fabs( scale ) > 1.0f )
		{
			g = b = 128;
		}
		else if ( fabs( scale ) < 1.0f )
		{
			r = b = 128;
		}

		byte mediaAlpha = 192;
		byte emptyAlpha = 32;

		AddMediaQuads( mediaCoords, bounds, emptyAlpha, INT_MIN,  startx,  zerox, texWide, y, h, r, g, b, flipY, splitY );
		AddMediaQuads( mediaCoords, bounds, mediaAlpha, startx,   endx,    zerox, texWide, y, h, r, g, b, flipY, splitY );
		AddMediaQuads( mediaCoords, bounds, emptyAlpha, endx,     INT_MAX, zerox, texWide, y, h, r, g, b, flipY, splitY );

		// Draw zero offset bar
		if ( zerox > bounds[ 0 ] && zerox < bounds[ 3 ] )
		{
			byte alpha = ( zerox < startx || zerox > endx ) ? emptyAlpha : mediaAlpha;
			if ( zerox < bounds[ 1 ] )
			{
				alpha *= ( zerox - bounds[ 0 ] ) / float( bounds[ 1 ] - bounds[ 0 ] );
			}
			else if ( zerox > bounds[ 2 ] )
			{
				alpha *= ( bounds[ 3 ] - zerox ) / float( bounds[ 3 ] - bounds[ 2 ] );
			}

			int zw = 5;
			int zh = 10;
			float top = y + 0.5f * h - zh;
			float bottom = top + 2.0f * zh;
			AddQuad( zeroOffsetCoords, zerox - zw, top, zerox + zw, bottom, 255, 255, 255, alpha, alpha, 0.0f, 1.0f, false, false );
		}
	}

	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMediaMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pRippleTape );
	DrawMesh( pMediaMesh, mediaCoords, zpos );

	IMesh *pZeroMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_pZeroOffsetMark );
	DrawMesh( pZeroMesh, zeroOffsetCoords, zpos );

	// Now paint any extended area around certain panels (sound panels)
	c = extended.Count();
	for ( i = 0; i < c; ++i )
	{
		extended[ i ]->PaintExtendedMediaPreview();
	}
}


void CClipTimeline::PaintEmptyFilm()
{
	if ( !m_pBlackFilm || !m_pDoc )
		return;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	// Compute the starting + ending pixels of the timeline
	DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
	DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );
	int nStartPixel = GetPixelForTime( startTime );
	int nEndPixel   = GetPixelForTime( endTime ) + 1;

	surface()->DrawSetColor( 0, 0, 0, 255 );

	int x, y, w, h;
	m_pBlackFilm->GetBounds( x, y, w, h );

	int c = m_ClipPanelList.Count();
	int *pRemap = (int*)_alloca( c * sizeof(int) );
	for ( int i = 0; i < c; ++i )
	{
		pRemap[i] = i;
	}

	// Selection sort
	for ( int i = 0; i < c - 1; ++i )
	{
		int nMinIndex = i;
		int nMinX, nMinY;
		CTimeLinePanel *pImage = GetClipPanel( pRemap[i] )->m_pPanel;
		pImage->GetPos( nMinX, nMinY );

		for ( int j = i + 1; j < c; ++j )
		{
			int x, y;
			CTimeLinePanel *pImage = GetClipPanel( pRemap[j] )->m_pPanel;
			pImage->GetPos( x, y );
			if ( x < nMinX )
			{
				nMinX = x;
				nMinIndex = j;
			}
		}

		if ( nMinIndex != i )
		{
			int nTemp = pRemap[i];
			pRemap[i] = pRemap[nMinIndex];
			pRemap[nMinIndex] = nTemp;
		}
	}

	for ( int i = 0; i < c; ++i )
	{
		CTimeLinePanel *pImage = GetClipPanel( pRemap[i] )->m_pPanel;
		   
		int nCurrPixel, nCurrPixelY, nStartPixelY;
		pImage->GetPos( nCurrPixel, nCurrPixelY );
		if ( nCurrPixel > nStartPixel )
		{
			surface()->DrawFilledRect( nStartPixel, y, nCurrPixel, y+h );
		}
		pImage->GetSize( nStartPixel, nStartPixelY );
		nStartPixel += nCurrPixel;
	}
	if ( nEndPixel > nStartPixel )
	{
		surface()->DrawFilledRect( nStartPixel, y, nEndPixel, y+h );
	}
}


//-----------------------------------------------------------------------------
// Paint the background of the clip timeline
//-----------------------------------------------------------------------------
void CClipTimeline::PaintFilmStrip()
{
	int x, y, w, h;
	m_pFilmStrip->GetBounds( x, y, w, h );
	
	int nMovieStartX, nMovieStartY;
	GetMovieBounds( nMovieStartX, nMovieStartY );

	int left = max( m_nMovieStartX, x );
	int right = min( m_nMovieEndX, x+w );

	int nCount = m_Dividers.Count();

	// No tracks? Use the unknown color
	if ( nCount == 0 )
	{
		Color c = GetTrackGroup()->IsFilmTrackGroup() ? m_FilmColor[ DMECLIP_FILM + 1 ] : m_FilmColor[ DMECLIP_UNKNOWN + 1 ];
		c[3] = 32;
		surface()->DrawSetColor( c );
		surface()->DrawFilledRect( x, y, w, h );
		return;
	}

	for ( int i = 0; i < nCount; ++i )
	{
		Divider_t &div = m_Dividers[i];
		CDmeTrack *pTrack = div.m_pTrackBar->GetTrack();

		DmeClipType_t clipType = pTrack ? pTrack->GetClipType() : DMECLIP_UNKNOWN;
		Color c = m_FilmColor[ clipType + 1 ];

		surface()->DrawSetColor( c );
		surface()->DrawFilledRect( left, div.topy, right, div.bottomy );
		 
		c[3] = 32;
		surface()->DrawSetColor( c );
		if ( left > 0 )
		{
			surface()->DrawFilledRect( 0, div.topy, left, div.bottomy );
		}
		if ( right < w )
		{
			surface()->DrawFilledRect( right, div.topy, w, div.bottomy );
		}
	}
}


//-----------------------------------------------------------------------------
// Paint the background of the clip timeline
//-----------------------------------------------------------------------------
void CClipTimeline::PaintBackground()
{
	VPROF_BUDGET( "CClipTimeline::PaintBackground", "SFM" );

	BaseClass::PaintBackground();

	if ( !m_pDoc )
		return;

	PaintFilmStrip();

	if ( !IsFilmTrackGroup() || IsForceMultiTrack() )
	{
		surface()->DrawSetColor( m_MultiTrackDividerColor );

		int i, c;
		c = m_Dividers.Count();
		for ( i = 0; i < c; ++i )
		{
			surface()->DrawFilledRect( m_nMovieStartX, m_Dividers[ i ].topy, m_nMovieEndX, m_Dividers[ i ].topy +1 );
			if ( i == c - 1 )
			{
				surface()->DrawFilledRect( m_nMovieStartX, m_Dividers[ i ].bottomy, m_nMovieEndX, m_Dividers[ i ].bottomy +1 );
			}
		}
	}
}


CRollStickHelper& CClipTimeline::GetRollStickHelper()
{
	return m_RollStickHelper;
}

// static method

bool CClipTimeline::DmeTimeLineStartTimeLessFunc( CTimeLinePanel * const &p1, CTimeLinePanel * const  &p2 )
{
	CDmeClip *pClip1 = p1->GetClip();
	CDmeClip *pClip2 = p2->GetClip();

	DmeTime_t s1 = pClip1->GetStartTime();
	DmeTime_t s2 = pClip2->GetStartTime();
	if ( s1 < s2 )
		return true;
	if ( s1 > s2 )
		return false;

	// Start times same, prefer longer clips
	DmeTime_t e1 = pClip1->GetEndTime();
	DmeTime_t e2 = pClip2->GetEndTime();

	if ( e1 < e2 )
		return false;
	if ( e1 > e2 )
		return true;

	// Tie-break based on clip handle
	return pClip1->GetHandle() < pClip2->GetHandle();
}


void CClipTimeline::LayoutClipXPosOnly( CTimeLinePanel *item, int xofs )
{
	Assert( m_pDoc );
	if ( !m_pDoc )
		return;

	CDmeClip *clip = item->GetClip();
	Assert( clip );

	DmeTime_t st = m_pDoc->FromCurrentMediaTime( clip->GetStartTime(), false );
	DmeTime_t et = m_pDoc->FromCurrentMediaTime( clip->GetEndTime(), false );
	if ( st > et ) // if there's a negative scale up the clip hierarchy
	{
		V_swap( st, et );
	}

	int pw, ph;
	GetSize( pw, ph );

	int x, y, w, h;
	item->GetBounds( x, y, w, h );

	DmeTime_t t = m_pDoc->GetTime();
	int sx = GetPixelForTime( st, ROUND_DOWN );
	int ex = GetPixelForTime( et, ROUND_UP );
	x = clamp( sx, 0, pw );
	w = clamp( ex, 0, pw ) - x;

	item->SetBounds( x, y, w, h );
	item->LayoutXPosOnly();
}


void CClipTimeline::LayoutClipInRow( FloatBoundsMap_t &map, CTimeLinePanel *item, int xofs, float flItemHeight, float flYPos )
{
	Assert( m_pDoc );
	if ( !m_pDoc )
		return;

	CDmeClip *clip = item->GetClip();

	DmeTime_t st = m_pDoc->FromCurrentMediaTime( clip->GetStartTime(), false );
	DmeTime_t et = m_pDoc->FromCurrentMediaTime( clip->GetEndTime(), false );
	if ( st > et ) // if there's a negative scale up the clip hierarchy
	{
		V_swap( st, et );
	}

	int pw, ph;
	GetSize( pw, ph );

	int x, y, w, h;

	DmeTime_t t = m_pDoc->GetTime();

	x = GetPixelForTime( st, ROUND_DOWN );
	x = clamp( x, 0, pw );
	w = GetPixelForTime( et, ROUND_UP );
	w = clamp( w, 0, pw ) - x;

	y = (int)flYPos;
	h = (int)flItemHeight;

	item->SetBounds( x, y, w, h );

	int idx = map.Find( item );
	Assert( idx == map.InvalidIndex() );
	if ( idx == map.InvalidIndex() )
	{
		idx = map.Insert( item );
	}

	FloatBounds_t &bounds = map[ idx ];
	bounds.x = x;
	bounds.y = flYPos;
	bounds.w = w;
	bounds.h = flItemHeight;
}

typedef CUtlIntervalTree< CTimeLinePanel *, DmeTime_t > TreeType;

inline int CompareYPositions( const void *p1, const void *p2 )
{
	const TreeType::Value_t *pData1 = ( const TreeType::Value_t *)p1;
	const TreeType::Value_t *pData2 = ( const TreeType::Value_t *)p2;

	int x1, y1;
	int x2, y2;

	pData1->m_Data->GetPos( x1, y1 );
	pData2->m_Data->GetPos( x2, y2 );

	if ( y1 < y2 )
		return -1;
	else if ( y1 > y2 )
		return 1;
	return 0;
}

int CClipTimeline::PerformVerticalStacking( float flScale, CDmeTrack *track, CUtlMap< CDmeClip *, ClipPanel_t *, int >& mapClipsToClipPanels, int xofs, int verticalGap, int top )
{
	bool collapsed = track->IsCollapsed();

	CUtlVector< TreeType::Value_t >  list;

	int i;
	// Sort items
	int c = track->GetClipCount();
	for ( i = 0; i < c; i++ )
	{
		CDmeClip *clip = track->GetClip( i );
		if ( !clip )
			continue;

		int idx = mapClipsToClipPanels.Find( clip );
		if ( idx == mapClipsToClipPanels.InvalidIndex() )
			continue;

		CTimeLinePanel *panel = mapClipsToClipPanels[ idx ]->m_pPanel;
		panel->SetVisible( !collapsed );

		if ( collapsed )
			continue;

		TreeType::Value_t val;
		val.m_Data = panel;
		val.SetLowVal( panel->GetClip()->GetStartTime() );
		val.SetHighVal( panel->GetClip()->GetEndTime() );

		list.AddToTail( val );
	}

	if ( collapsed )
		return 0;

	TreeType intervalTree;
	intervalTree.BuildTree( list.Base(), list.Count() );

	// Assign sortkey
	for ( i = 0; i < list.Count(); ++i )
	{
		TreeType::Value_t &val = list[ i ];
		val.m_Data->SetSortKey( i );
	}

	float flSaveTop = (float)top;
	float flMaxYPos = (float)top;

	float flVerticalGap = (float)verticalGap;

	// Algorithm:
	// Building interval tree sorts list left to right by start time
	// We will visit each item
	//  At each item, we'll see if we intersect with any previously placed item
	//  if not, put it at top ypos and move on
	// If so, sort the intersections by ypos, and find the "gaps" in ypos and see if the candidate will fit in
	//  Skip any items with index >= candidate
	// If no luck, then put candidate after highest ypos seen

	FloatBoundsMap_t map( 0, 0, DefLessFunc( CTimeLinePanel * ) );

	for ( i = 0; i < list.Count(); ++i )
	{
		float ypos = flSaveTop;

		TreeType::Value_t *val = &list[ i ];

		CTimeLinePanel *panel = val->m_Data;
		Assert( panel->GetClip() );

		TreeType::Interval_t check;
		check.SetLowVal( panel->GetClip()->GetStartTime() );
		check.SetHighVal( panel->GetClip()->GetEndTime() );

		CUtlVector< TreeType::Value_t > overlapping;
		intervalTree.FindOverlaps( check, overlapping, false, true );

		// Remove self and any higher order spans
		for ( int j = overlapping.Count() - 1; j >= 0; --j )
		{
			TreeType::Value_t &val = overlapping[ j ];
			if ( val.m_Data->GetSortKey() >= i )
			{
				overlapping.FastRemove( j );
				continue;
			}
		}

		// Sort overlaps by ypos
		if ( overlapping.Count() >= 2 )
		{
			qsort( overlapping.Base(), overlapping.Count(), sizeof( TreeType::Value_t ), CompareYPositions );
		}

		float flItemHeight = ComputeClipDisplaySize( panel->GetClip(), flScale );
		float flTruePanelHeight = flItemHeight - flVerticalGap;
		panel->SetTall( flTruePanelHeight );

		if ( overlapping.Count() > 0 )
		{
			float flPrevYEnd = top;

			float flYPixelsRequired = flItemHeight;

			bool bFoundSlot = false;

			// Walk the overlap list
			for ( int j = 0; j < overlapping.Count(); ++j )
			{
				CTimeLinePanel *overlap = overlapping[ j ].m_Data;

				int idx = map.Find( overlap );
				Assert( idx != map.InvalidIndex() );

				FloatBounds_t &fb = map[ idx ];

				float ox, oy;
				ox = fb.x;
				oy = fb.y;

				float flNextYStart = oy;
				float flNextYEnd = oy + ( fb.h + flVerticalGap );

				float flAvailPixels = flNextYStart - flPrevYEnd;
				// Found a home
				if ( flAvailPixels >= ( flYPixelsRequired - 0.01f ) )
				{
					ypos = flPrevYEnd;
					LayoutClipInRow( map, panel, xofs, flTruePanelHeight, ypos );
					bFoundSlot = true;
					break;
				}

				flPrevYEnd = flNextYEnd;
			}

			if ( !bFoundSlot )
			{
				ypos = flPrevYEnd;
				LayoutClipInRow( map, panel, xofs, flTruePanelHeight, ypos );
			}
		}
		else
		{
			// Just put it in at ypos 0;
			LayoutClipInRow( map, panel, xofs, flTruePanelHeight, ypos );
		}

		flMaxYPos = max( flMaxYPos, ypos + flItemHeight );
	}

	if ( list.Count() == 0 )
	{
		return ( CLIPTIMELINE_DEFAULT_ITEM_HEIGHT * flScale );
	}

	return flMaxYPos - flSaveTop;
}

void CClipTimeline::PositionFilmStrip( int x, int y, int w, int h )
{
	m_pFilmStrip->SetBounds( x, y, w, h );
	m_pFilmStrip->PerformLayout();
}


void CClipTimeline::PositionEmptyFilm( int x, int y, int w, int h )
{	  
	if ( m_pBlackFilm && m_pDoc )
	{
		m_pBlackFilm->SetVisible( true );

		CDmeClip *pClip = m_pDoc->GetCurrentClip();
		DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pClip->GetStartTime(), false );
		DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pClip->GetEndTime(), false );
		if ( startTime > endTime ) // if there's a negative scale up the clip hierarchy
		{
			V_swap( startTime, endTime );
		}

		int sx = GetPixelForTime( startTime );
		int ex = GetPixelForTime( endTime );

		int pw, ph;
		GetSize( pw, ph );

		sx = clamp( sx, 0, pw );
		int w = clamp( ex, 0, pw ) - sx;

		int nBlackHeight = h - (BLACK_FILM_OFFSET * 2);
		if ( (nBlackHeight <= MIN_BLACK_FILM_HEIGHT) )
		{
			nBlackHeight = min( MIN_BLACK_FILM_HEIGHT, h );
		}
		int nOffset = ( h - nBlackHeight ) / 2;
		int nBlackY = y + nOffset;

		m_pBlackFilm->SetVisible( true );
		m_pBlackFilm->SetBounds( sx, nBlackY, w, nBlackHeight );
		m_pBlackFilm->PerformLayout();
	}
}


//-----------------------------------------------------------------------------
// Remove all dividers
//-----------------------------------------------------------------------------
void CClipTimeline::ClearDividers()
{
	int c = m_Dividers.Count();
	for ( int i = 0; i < c; ++i )
	{
		delete m_Dividers[ i ].m_pTrackBar;
	}
	m_Dividers.RemoveAll();
}


//-----------------------------------------------------------------------------
// Updates the divider list when the tracks change
//-----------------------------------------------------------------------------
void CClipTimeline::UpdateTrackDividers()
{
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int nTrackCount = pTrackGroup ? pTrackGroup->GetTrackCount( ) : 0;
	if ( nTrackCount == m_Dividers.Count() )
		return;

	ClearDividers();
	m_Dividers.EnsureCapacity( nTrackCount );
	for ( int row = 0; row < nTrackCount; ++row )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( row );
		if ( !pTrack )
			continue;

		Divider_t div;
		div.m_pTrackBar = new CTrackBar( this, m_pDoc, pTrack, m_hTrackGroup );
		div.m_pTrackBar->SetVisible( false );
		div.m_pTrackBar->SetZPos( 2 );
		m_Dividers.AddToTail( div );
	}
}


int CClipTimeline::MultiTrackPerformLayoutTimeChangeOnly( int w )
{
	Assert( m_pDoc );
	Assert( m_pFilmStrip );

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();

	DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
	DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );

    m_nMovieStartX	= GetPixelForTime( startTime );
    m_nMovieEndX	= GetPixelForTime( endTime );

	int xofs = GetPixelForTime( DmeTime_t( 0 ) );

	int i, c;
	c = m_ClipPanelList.Count();
	for ( i = 0; i < c; ++i )
	{
		ClipPanel_t *cp = &m_ClipPanelList[ i ];

		CTimeLinePanel *clipPanel = cp->m_pPanel;
		if ( !clipPanel )
			continue;

		if ( !clipPanel->IsVisible() )
			continue;

		LayoutClipXPosOnly( clipPanel, xofs );
	}

	int pw, ph;
	GetSize( pw, ph );

	int nDividerIndex = 0;
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int numTracks = pTrackGroup ? pTrackGroup->GetTrackCount( ) : 0;
	for ( int row = 0; row < numTracks; ++row )
	{
		CDmeTrack *track = pTrackGroup->GetTrack( row );
		if ( !track )
			continue;

		Divider_t &div = m_Dividers[nDividerIndex];
		++nDividerIndex;

		int x, y, w, h;
		div.m_pTrackBar->GetBounds( x, y, w, h );
		x = clamp( m_nMovieStartX, 0, pw );
		w = clamp( m_nMovieEndX, 0, pw ) - x;

		div.m_pTrackBar->SetBounds( x, y, w, h );
		div.m_pTrackBar->SetVisible( true );
		div.m_pTrackBar->PerformLayout();
	}
	Assert( nDividerIndex == m_Dividers.Count() );

	m_pFilmStrip->PerformLayout();

	return GetTall();
}

static ConVar ifm_fastlayout( "ifm_fastlayout", "1", 0, "IFM uses faster clip layout when only time is changing." );

int CClipTimeline::MultiTrackPerformLayout( int w )
{
	// Check for "faster" layout method
	if ( m_pPage->IsPerformingLayoutDueToTimeChange() && 
		ifm_fastlayout.GetBool() )
	{
		return MultiTrackPerformLayoutTimeChangeOnly( w );
	}

	Assert( m_pDoc );

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();

	DmeTime_t startTime = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
	DmeTime_t endTime   = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );

	m_nMovieStartX	= GetPixelForTime( startTime );
    m_nMovieEndX	= GetPixelForTime( endTime );

	int xofs = GetPixelForTime( DmeTime_t( 0 ) );
	  
	int stripBoundary = 1;
	int ypos = 2 + stripBoundary;
	int savey = ypos;
	 
	int rowGap = CLIPTIMELINE_DEFAULT_ITEM_ROW_GAP;
 	int fontTall = surface()->GetFontTall( m_TrackNameFont );

	int i, c;
		   
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int numTracks = pTrackGroup ? pTrackGroup->GetTrackCount( ) : 0;
	if ( numTracks == 0 )
	{
		if ( m_pFilmStrip )
		{
			ShowFilmStrip( true );
			PositionFilmStrip( 0, ypos, w, fontTall + 4 );
		}

		int nCount = m_Dividers.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_Dividers[i].m_pTrackBar->SetVisible( false );
		}
		return ypos + fontTall + 4 + 2 + stripBoundary;
	}

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	CUtlMap< CDmeClip *, ClipPanel_t *, int > mapClipsToClipPanels( 0, 0, DefLessFunc( CDmeClip * ) );

	// First pass, figure out # of tracks and track names and mark selected items as needed
	c = m_ClipPanelList.Count();
	for ( i = 0; i < c; ++i )
	{
		ClipPanel_t *cp = &m_ClipPanelList[ i ];

		CTimeLinePanel *clipPanel = cp->m_pPanel;
		if ( !clipPanel )
			continue;

		if ( m_bPreviewingDrop && !clipPanel->IsVisible() )
			continue;

		CDmeClip *pClip = clipPanel->GetClip();
		if ( !pClip )
			continue;

		// Deal with selection
		clipPanel->SetPanelSelected( selected.Find( pClip ) != selected.InvalidIndex() );

		mapClipsToClipPanels.Insert( pClip, cp );
	}

	int pw, ph;
	GetSize( pw, ph );

	int nDividerIndex = 0;
	for ( int row = 0; row < numTracks; ++row )
	{
		CDmeTrack *track = pTrackGroup->GetTrack( row );
		if ( !track )
			continue;

		// Leave enough space for the track bar
		int nTrackBarSize = fontTall + 2;

		float flScale = m_hTrackGroup->GetDisplayScale() * track->GetDisplayScale();

		int stackHeight = PerformVerticalStacking( flScale, track, mapClipsToClipPanels, xofs, rowGap, ypos + nTrackBarSize + 2 );

		// NOTE: We may have too few dividers during preview
		if ( nDividerIndex < m_Dividers.Count() )
		{
			Divider_t &div = m_Dividers[nDividerIndex];
			++nDividerIndex;

			div.topy = ypos;
			div.bottomy = ypos + stackHeight + nTrackBarSize;

			div.m_pTrackBar->SetTrackInfo( track );

			int sx = clamp( m_nMovieStartX, 0, pw );
			int w = clamp( m_nMovieEndX, 0, pw ) - sx;

			div.m_pTrackBar->SetPos( sx, ypos );
			div.m_pTrackBar->SetSize( w, nTrackBarSize );
			div.m_pTrackBar->SetVisible( true );
		}
		ypos += stackHeight + nTrackBarSize;
	}

	// Add a border to the bottom of the filmstrip
	ypos += 2;

	if ( m_pFilmStrip )
	{
		PositionFilmStrip( 0, savey, w, ypos - savey );
	}

	// Add a footer after the filmstrip bottom
	ypos += stripBoundary + 3;
	return ypos;
}

const int TIMELINE_EMPTY_HEIGHT = 110;

int CClipTimeline::GetEmptyHeight()
{
	float flScale = 1.0f;
	if ( m_hTrackGroup )
	{
		flScale *= m_hTrackGroup->GetDisplayScale();
	}
	
	return (int)( flScale * CLIPTIMELINE_DEFAULT_ITEM_HEIGHT + 0.5f );
}

int CClipTimeline::DoLayout()
{
	// We're not visible in the splitter...
	if ( !GetParent() )
	{
		return GetEmptyHeight();
	}

	int w = GetWide();

	if ( !m_pDoc || !m_pDoc->GetCurrentClip() )
	{
		ShowFilmStrip( false );
		return GetEmptyHeight();
	}

	ShowFilmStrip( true );

	int height = 0;
	if ( !IsFilmTrackGroup() || IsForceMultiTrack() )
	{
		height = MultiTrackPerformLayout( w );
	}
	else
	{
		height = SingleTrackPerformLayout( w );
	}
	return height;
}

void CClipTimeline::SizeToContent()
{
	int h = DoLayout();
	SetTall( h );
}

int CClipTimeline::ComputeVerticalPixelsUsedByScaledElements()
{
	if ( !GetParent() || !m_pDoc || !m_pDoc->GetCurrentClip() )
	{
		return GetEmptyHeight();
	}

	if ( !IsFilmTrackGroup() || IsForceMultiTrack() )
	{
		int nVerticalPixelsForScaledStuff = 0;
		int nDividerIndex = 0;

		int fontTall = surface()->GetFontTall( m_TrackNameFont );

		// Leave enough space for the track bar
		int nTrackBarSize = fontTall + 2;

		CDmeTrackGroup *pTrackGroup = GetTrackGroup();
		int numTracks = pTrackGroup ? pTrackGroup->GetTrackCount( ) : 0;
		for ( int row = 0; row < numTracks; ++row )
		{
			CDmeTrack *track = pTrackGroup->GetTrack( row );
			if ( !track )
				continue;
			Divider_t &div = m_Dividers[nDividerIndex++];
			int h = div.bottomy - div.topy;
			
			// Removed fixed sized stuff, leaving just the procedurally laid out stuff.
			h -= nTrackBarSize;
			
			nVerticalPixelsForScaledStuff += h;
		}

		return nVerticalPixelsForScaledStuff;
	}
	
	return GetSingleTrackClipHeight();
}

void CClipTimeline::UpdateClip( CDmeClip *pClip, bool bForceLayout /*= true*/ )
{
	// Update the movie layout
	if ( !m_pDoc )
		return;

	if ( pClip )
	{
		if ( pClip->GetClipType() == DMECLIP_FILM )
		{
			CDmeClip *pPrevClip, *pNextClip;
			CDmeTrack *pFilmTrack = GetTrackGroup()->GetFilmTrack( );
			if ( !pFilmTrack )
				return;

			pFilmTrack->FindAdjacentFilmClips( pClip, pPrevClip, pNextClip );

			CTimeLinePanel *pTimeLinePanel = GetClipTimelinePanel( pClip );

			// NOTE: pTimeLinePanel can be null if this is the owning sequence
			if ( pTimeLinePanel )
			{
				Assert( pTimeLinePanel->GetClip() == pClip );
				pTimeLinePanel->SetClipNeighbors( pPrevClip, pNextClip );
				pTimeLinePanel->UpdateClipLabels( );
			}
		}
		else
		{
			CTimeLinePanel *pTimeLinePanel = GetClipTimelinePanel( pClip );
			Assert( pTimeLinePanel && pTimeLinePanel->GetClip() == pClip );
			pTimeLinePanel->UpdateClipLabels( );
		}
	}

	if ( bForceLayout )
	{
		ForceLayout();
	}
}


CClipEditorBasePage *CClipTimeline::GetBasePage()
{
	return m_pPage;
}


void CClipTimeline::ShiftAllClipsAfter( CDmeClip *clip, DmeTime_t dt )
{
	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	if ( pTrackGroup )
	{
		DmeTime_t startTime = clip->GetStartTime();
		int c = pTrackGroup->GetTrackCount();
		for ( int i = 0; i < c; ++i )
		{
			pTrackGroup->GetTrack(i)->ShiftAllClipsAfter( startTime, dt );
		}
	}
}

int CClipTimeline::GetVerticalCenter()
{
	Assert( GetTrackGroup()->IsFilmTrackGroup() && !IsForceMultiTrack() );

	int t, b;
	GetSingleTrackClipTopBottom( t, b );
	int x = 0;
	int y = (t+b)/2;
	LocalToScreen( x, y );
	return y;
}

void CClipTimeline::ForceLayout()
{
	m_pPage->PerformLayout();
}


CClipTimeline::ClipPanel_t *CClipTimeline::GetClipPanel( int index )
{
	return &m_ClipPanelList[ index ];
}

CClipTimeline::ClipPanel_t *CClipTimeline::FindClipPanelForClip( CDmeClip *clip )
{
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		if ( m_ClipPanelList[ i ].m_pPanel->GetClip() == clip )
			return &m_ClipPanelList[ i ];
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Allocates a clip timeline panel, adds it to the list
//-----------------------------------------------------------------------------
int CClipTimeline::AddClipTimelinePanel( CDmeClip *pClip )
{
	ClipPanel_t cp;
	cp.m_pPanel = new CTimeLinePanel( this, this, m_pPage, "ClipImagePanel", pClip, !IsFilmTrackGroup() );
	return m_ClipPanelList.AddToTail( cp );
}

struct ClipPanelRebuildHelper_t
{
	ClipPanelRebuildHelper_t() : m_pClip( 0 ), m_Info(), m_bUsed( false ) {}

	static bool Less( const ClipPanelRebuildHelper_t &lhs, const ClipPanelRebuildHelper_t &rhs )
	{
		return lhs.m_pClip < rhs.m_pClip;
	}

	CDmeClip						*m_pClip;
	CClipTimeline::ClipPanel_t		m_Info;

	bool							m_bUsed;
};

//-----------------------------------------------------------------------------
// Rebuilds all clip panels
//-----------------------------------------------------------------------------
void CClipTimeline::RebuildClipPanels()
{
	//TIME_SCOPE( RebuildClipPanels );

	if ( !m_pDoc || !m_hTrackGroup.Get() )
		return;

	int i, c;

	LatchPrevClips();
	StartAnimation();
	UpdateTrackDividers();

	CUtlRBTree< ClipPanelRebuildHelper_t, int > oldClipPanelTree( 0, 0, ClipPanelRebuildHelper_t::Less );
	
	c = m_ClipPanelList.Count();
	oldClipPanelTree.EnsureCapacity( c );

	ClipPanelRebuildHelper_t old;

	for ( i = 0; i < c;  ++i )
	{
		ClipPanel_t *cp = GetClipPanel( i );
	
		old.m_bUsed = false;
		old.m_Info = *cp;
		old.m_pClip = cp->m_pPanel->GetClip();

		oldClipPanelTree.Insert( old ); 
	}
	m_ClipPanelList.RemoveAll();

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int nClipCount = pTrackGroup->GetSubClipCount();
	CDmeClip **ppClips = (CDmeClip**)_alloca( nClipCount * sizeof(CDmeClip*) );
	pTrackGroup->GetSubClips( ppClips );

	int nReused = 0;
	int nCreated = 0;

	for ( i = 0; i < nClipCount; ++i )
	{
		CDmeClip *pClip = ppClips[ i ];
		if ( !pClip )
			continue;

		// Find clip panel in old mapping
		ClipPanelRebuildHelper_t search;
		search.m_pClip = pClip;

		int idx = oldClipPanelTree.Find( search );
		if ( idx != oldClipPanelTree.InvalidIndex() )
		{
			ClipPanelRebuildHelper_t &prev = oldClipPanelTree[ idx ];
			prev.m_bUsed = true;
			prev.m_Info.m_pPanel->Init( pClip );
			m_ClipPanelList.AddToTail( prev.m_Info );
			++nReused;
		}
		else
		{
			AddClipTimelinePanel( pClip );
			++nCreated;
		}
	}

	int nDeleted = 0;

	for ( i = oldClipPanelTree.FirstInorder(); i != oldClipPanelTree.InvalidIndex(); i = oldClipPanelTree.NextInorder( i ) )
	{
		ClipPanelRebuildHelper_t &info = oldClipPanelTree[ i ];
		if ( !info.m_bUsed )
		{
			info.m_Info.m_pPanel->MarkForDeletion();
			info.m_Info.m_pPanel = NULL;
			++nDeleted;
		}
	}

	// Msg( "[%d] -- reused %d, created %d, deleted %d\n", nClipCount, nReused, nCreated, nDeleted );

	if ( IsFilmTrackGroup() && !IsForceMultiTrack() )
	{
		c = m_ClipPanelList.Count();
		for ( i = 0; i < c; ++i )
		{
			CTimeLinePanel *pPanel = GetClipPanel( i )->m_pPanel;
			CDmeClip *pPrevClip = ( i > 0 ) ? ppClips[i-1] : NULL;
			CDmeClip *pNextClip = ( i < c-1 ) ? ppClips[i+1] : NULL;
			pPanel->SetClipNeighbors( pPrevClip, pNextClip );
		}
	}

	m_pFilmStrip->SetSequenceClip( m_pDoc->GetCurrentClip() );
	SizeToContent();
}

void CClipTimeline::OnDataChanged( KeyValues *pKeyValues )
{ 
	if ( !m_pDoc || !m_hTrackGroup.Get() )
		return;

	int nNotifySource = pKeyValues->GetInt( "source" );
	int nNotifyFlags = pKeyValues->GetInt( "notifyFlags" );

	// This flag means we've already done our re-layout, so we don't need to do it again
	if ( nNotifySource == NOTIFY_SOURCE_TIMELINE )
	{
		Assert( m_pFilmStrip->GetSequenceClip() == m_pDoc->GetCurrentClip() );
		PerformLayout();
		return;
	}

	// If an attribute value only changed, then just perform layout + done
	int nChangeType = ( nNotifyFlags & NOTIFY_CHANGE_MASK );
	if ( !nChangeType || nChangeType == NOTIFY_CHANGE_ATTRIBUTE_VALUE )
	{
		Assert( m_pFilmStrip->GetSequenceClip() == m_pDoc->GetCurrentClip() );

		int nCount = m_ClipPanelList.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_ClipPanelList[i].m_pPanel->UpdateClipLabels();
		}

		PerformLayout();
		return;
	}

	RebuildClipPanels();
}


void CClipTimeline::OnSelectedClipChanged()
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	int i, c;

	c = m_ClipPanelList.Count();
	if ( !c )
		return;

	for ( i = 0; i < c; ++i )
	{
		CTimeLinePanel *pClipPanel = GetClipPanel( i )->m_pPanel;
		CDmeClip *clip = pClipPanel->GetClip();
		int idx = selected.Find( clip );
		bool isSelected = idx  != selected.InvalidIndex();
		pClipPanel->SetPanelSelected( isSelected );
	}
}


void CClipTimeline::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddSelectedClipChangedListenter( this );
	}

	int nCount = m_Dividers.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_Dividers[i].m_pTrackBar->SetMovieDoc( m_pDoc );
	}
}


void CClipTimeline::GetDropCaretTopBottom( int& top, int& bottom )
{
	top = 10;
	bottom = GetTall() - 10;

	if ( !m_pDoc )
	{
		return;
	}

	if ( !IsFilmTrackGroup() || IsForceMultiTrack() )
	{
		int mx, my;
		input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );

		int c = m_Dividers.Count();
		int prevy = 0;
		for ( int i = 0; i < c; ++i )
		{
			Divider_t& div = m_Dividers[ i ];
			if ( my >= div.topy && my < div.bottomy )
			{
				top = div.topy + 2;
				bottom = div.bottomy - 2;
				return;
			}
			prevy = div.bottomy;
		}

		top = prevy + 5;
		bottom = top + 35;
		return;
	}

	int c = m_ClipPanelList.Count();
	if ( !c )
	{
		return;
	}

	int dummy;
	GetClipPanel( 0 )->m_pPanel->GetPos( dummy, top );
	bottom = top + GetClipPanel( 0 )->m_pPanel->GetTall();

	top -= 10;
	bottom += 10;
}


void CClipTimeline::SetDragOffset( DmeTime_t localTime )
{
	m_dragOffset = localTime;
}


DmeTime_t CClipTimeline::GetDragOffset() const
{
	return m_dragOffset;
}


void CClipTimeline::SetDragClip( CDmeClip *clip )
{
	m_hDragClip = clip;
}


CDmeClip *CClipTimeline::GetDragClip()
{
	return m_hDragClip;
}


void CClipTimeline::SetDragStartTime( DmeTime_t localTime )
{
	m_dragStartTime = localTime;
}


DmeTime_t CClipTimeline::GetDragStartTime() const
{
	return m_dragStartTime;
}




void CClipTimeline::OverlayLabelBox( int x, int y, const char *text )
{
	wchar tlabel[ 128 ];
	_snwprintf( tlabel, ARRAYSIZE( tlabel ), L"%S", text);

	surface()->DrawSetTextColor( m_DropTimeColor );
	surface()->DrawSetTextFont( m_DropTimeFont );

	int textw, texth;
	surface()->GetTextSize( m_DropTimeFont, tlabel, textw, texth );

	int top, left;
	left = x - textw - 4 - 4;
	top = y - ( texth + 2 ) / 2 - 4;

	surface()->DrawSetColor( m_DropTimeColorBg );
	surface()->DrawFilledRect( left, top, left + textw + 4, top + texth + 4 );	

	surface()->DrawSetColor( m_DropTimeColorBorder );
	surface()->DrawOutlinedRect( left, top, left + textw + 4, top + texth + 4 );	

	surface()->DrawSetTextPos( left + 2 , top + 2 );
	surface()->DrawPrintText( tlabel, wcslen( tlabel ) );
}


void CClipTimeline::OnPanelEnteredDroppablePanel( CUtlVector< KeyValues * >& msglist )
{
	m_ClipDropPos.Reset();
	g_pDataModel->StartUndo( "Drag Clip", "Drag Clip" );
}


void CClipTimeline::OnPanelExitedDroppablePanel( CUtlVector< KeyValues * >& msglist )
{
	CDisableNotifyScopeGuard notify;
	g_pDataModel->AbortUndoableOperation();
	m_ClipDropPos.Reset();
	SizeToContent();
}

//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CClipTimeline::DrawDropPreviewInfo( int mx, int screenmy, DmeTime_t globalTime, bool bSnappedEndTime, DmeTime_t snappedEndTime )
{
	int x = 0, y = 0;
	LocalToScreen( x, y );

	int doubleBlink = m_nCursorBlinkMsec * 2;
	int remainder = system()->GetTimeMillis() % doubleBlink;
	int blink = ( remainder <= m_nCursorBlinkMsec ) ? 0 : 1;

	surface()->DrawSetColor( m_Blink[ blink ] );

	int savex = x;

	int top, bottom;
	GetDropCaretTopBottom( top, bottom );

	DmeTime_t curTime = m_pDoc->GetTime();

	if ( m_pDoc->GetLastSnapReason()[ 0 ] )
	{
		if ( bSnappedEndTime )
		{
			int endX = GetPixelForTime( snappedEndTime );

			x += endX;

			surface()->DrawFilledRect( x-1,	y + top+1,	x,		y + bottom-1 );
			surface()->DrawFilledRect( x,	y + top,	x+1,	y + bottom );
			surface()->DrawFilledRect( x+1,	y + top+1,	x+2,	y + bottom-1 );

			x = savex + mx;
		}
		else
		{
			x += mx;

			surface()->DrawFilledRect( x-1,	y + top+1,	x,		y + bottom-1 );
			surface()->DrawFilledRect( x,	y + top,	x+1,	y + bottom );
			surface()->DrawFilledRect( x+1,	y + top+1,	x+2,	y + bottom-1 );
		}
	}

	int sx, sy;
	surface()->GetScreenSize( sx, sy );
	x = clamp( x, 100, sx - 100 );

	char tlabel[ 128 ];

	if ( m_dragStartTime != DmeTime_t( 0 ) && !IsFilmTrackGroup() )
	{
		DmeTime_t stickTime = m_pDoc->FromCurrentMediaTime( m_dragStartTime - m_dragOffset, false );

		mx = GetPixelForTime( stickTime );
		surface()->DrawSetColor( m_StartDragColor );
		surface()->DrawFilledRect( savex + mx, y, savex + mx + 1, y + GetTall() );

		Q_snprintf( tlabel, sizeof( tlabel ), "dt=[ %.3f ]", ( globalTime - stickTime ).GetSeconds() );
		OverlayLabelBox( x, screenmy + 20, tlabel );

		if ( m_pDoc->GetLastSnapReason()[ 0 ] )
		{
			OverlayLabelBox( x, screenmy + 40, m_pDoc->GetLastSnapReason() );
		}
	}

	Q_snprintf( tlabel, sizeof( tlabel ), "t=[ %.3f ]", globalTime.GetSeconds() );
	OverlayLabelBox( x, screenmy, tlabel );
}


//-----------------------------------------------------------------------------
// Returns the pixel associated with the drop time
//-----------------------------------------------------------------------------
int CClipTimeline::GetPixelForDropTime()
{
	int mx = m_pPage->GetPixelForDropTime( m_ClipDropPos );
	int y = 0;
	m_pPage->LocalToScreen( mx, y );
	ScreenToLocal( mx, y );
	return mx;
}


//-----------------------------------------------------------------------------
// Mouse is now over a droppable panel
//-----------------------------------------------------------------------------
void CClipTimeline::OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< Panel * >& dragPanels )
{
	// BaseClass::OnDroppablePanelPaint( msglist, dragPanels );
	if ( !m_pDoc )
		return;

	if ( msglist.Count() == 0 )
		return;

	int mx, my;
	input()->GetCursorPos( mx, my );

	CDisableNotifyScopeGuard notify;
	g_pDataModel->AbortUndoableOperation();
	g_pDataModel->StartUndo( "Drag Clip", "Drag Clip" );

	bool bAllowChangeTracks = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	bool bIsDroppingHeterogenousClips = false;
	if ( !GetTrackGroup()->IsFilmTrackGroup() )
	{
		bIsDroppingHeterogenousClips = bAllowChangeTracks ?
			IFM_IsDroppingHeterogenousClips( GetTrackGroup(), msglist ) :
			IFM_IsDroppingAnyMultiTrackClips( GetTrackGroup(), msglist );
	}

	// Determine track we're dropping into
	CDmeTrack *pTrack = NULL;
	if ( !bIsDroppingHeterogenousClips )
	{
		int tx = mx, ty = my;
		ScreenToLocal( tx, ty );
		pTrack = GetTrack( ty );
	}

	CUtlVector< CDmeClip * > dropClips;
	if ( !IFM_IsDroppingClips( GetTrackGroup(), pTrack, dropClips, msglist ) )
	{
		if ( !IFM_IsDroppingAttributes( msglist ) )
			return;
	}

	// Don't generate any change messages
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	ClipDropPos_t lastDropInfo = m_ClipDropPos;
	m_ClipDropPos.Reset();

	int screenmy = my;
	ScreenToLocal( mx, my );

	DmeTime_t globalTime = GetTimeForPixel( mx );
	globalTime -= m_pDoc->FromCurrentMediaDuration( GetDragOffset() );
	mx = GetPixelForTime( globalTime );

	DmeTime_t localTime = m_pDoc->ToCurrentMediaTime( globalTime, false );

	bool bSnappedEndTime = false;
	DmeTime_t snappedEndTime = DmeTime_t::InvalidTime();

	bool bIsFilmTrackGroup = GetTrackGroup()->IsFilmTrackGroup();
	if ( bIsFilmTrackGroup )
	{
		if ( pTrack )
		{
			m_pPage->DetermineFilmClipDropPoint( localTime, dropClips, m_ClipDropPos );
			mx = GetPixelForDropTime();
		}

		localTime = m_ClipDropPos.droptime;
		globalTime = m_pDoc->FromCurrentMediaTime( localTime, false );
	}
	else
	{
		if ( !bAllowChangeTracks )
		{
			DmeTime_t globalMaxSnapTime = m_pPage->GetGlobalTimeDeltaForPixelDelta( m_pDoc->GetSnapPixels() );
			DmeTime_t localMaxSnapTime = m_pDoc->ToCurrentMediaDuration( globalMaxSnapTime );
			DmeTime_t leftEdgeTime = m_dragStartTime - m_dragOffset;

			if ( GetDragClip() != NULL )
			{
				DmeTime_t duration = GetDragClip()->GetDuration();
				DmeTime_t endTime = localTime + duration;
				localTime = m_pDoc->FindSnapTime( m_pDoc->GetCurrentClip(), localTime, localMaxSnapTime, SNAP_FRAME | SNAP_PARENT | SNAP_HEAD, leftEdgeTime );
				snappedEndTime = m_pDoc->FindSnapTime( m_pDoc->GetCurrentClip(), endTime, localMaxSnapTime, SNAP_PARENT | SNAP_HEAD );
				bSnappedEndTime = snappedEndTime != endTime;
				if ( bSnappedEndTime )
				{
					localTime = snappedEndTime - duration;
					snappedEndTime = m_pDoc->FromCurrentMediaTime( snappedEndTime, false );
				}
			}
			else
			{
				localTime = m_pDoc->FindSnapTime( m_pDoc->GetCurrentClip(), localTime, localMaxSnapTime, SNAP_FRAME | SNAP_PARENT | SNAP_HEAD | SNAP_FILMCLIPS, leftEdgeTime );
			}
			globalTime = m_pDoc->FromCurrentMediaTime( localTime, false );
		}

		// Multi track drop can occur anywhere...
		m_ClipDropPos.where = DROP_TIME;
		m_ClipDropPos.droptime = bAllowChangeTracks ? m_dragStartTime - m_dragOffset : localTime;
		mx = GetPixelForDropTime();
	}

	PreviewDrop( msglist, pTrack, bIsDroppingHeterogenousClips );

	m_hAttributeDropPreview = NULL;

	// Draw preview information
	DrawDropPreviewInfo( mx, screenmy, globalTime, bSnappedEndTime, snappedEndTime );

	// Lay them out again at their correct positions
	SizeToContent();

	// Restore the last clip drop pos if we're currently unknown
	// Unknown means we're dropping on top of one of the clips in the drop list 
	if ( m_ClipDropPos.where == DROP_UNKNOWN )
	{
		m_ClipDropPos = lastDropInfo;
	}
}


void CClipTimeline::HideClipPanels( CUtlVector< CDmeClip * >& clips )
{
	int nClips = clips.Count();
	for ( int i = 0 ; i < nClips; ++i )
	{
		CDmeClip *pClip = clips[ i ];
		if ( !pClip )
			continue;

		ClipPanel_t *cp = FindClipPanelForClip( pClip );
		if ( cp )
		{
			cp->m_pPanel->SetVisible( false );
		}
	}
}


void CClipTimeline::ShowAllClipPanels()
{
	int c = m_ClipPanelList.Count();
	for ( int i = 0; i < c; ++i )
	{
		ClipPanel_t *cp = GetClipPanel( i );
		if ( cp )
		{
			cp->m_pPanel->SetVisible( true );
		}
	}
}


//-----------------------------------------------------------------------------
// Create, destroy temporary clip panels for use in drag/drop preview
//-----------------------------------------------------------------------------
void CClipTimeline::CreateTemporaryClipPanels( CDmeTrack *pTrack, CUtlVector< int >& tempPanels, CUtlVector< KeyValues * >& msglist )
{
	CUtlVector< CDmeClip * > dropClips;
	IFM_IsDroppingClips( GetTrackGroup(), pTrack, dropClips, msglist );
	int c = dropClips.Count();
	for ( int i = 0; i < c; ++i )
	{	
		CDmeClip *clip = dropClips[ i ];
		 
		// This is a tricky piece of logic here.
		// The panels for everything in the drop list are always hidden, and temp clip
		// panels are always used to draw them during a drag. 
		// When DROP_UNKNOWN happens, it's because the mouse is over a panel that's in the 
		// drop list. In the case where we're dropping a list of clips where some of them 
		// are in the track, but others are not, we need to not create a temp panel for 
		// those clips which are not in the track if we're hovering over a panel that is in the track
		if ( ( m_ClipDropPos.where == DROP_UNKNOWN ) && ( pTrack->FindClip( clip ) < 0 ) )
			continue;

		tempPanels.AddToTail( AddClipTimelinePanel( clip ) );
	}
}


void CClipTimeline::RemoveTemporaryClipPanels( CUtlVector< int >& tempPanels )
{
	int c = tempPanels.Count();
	for ( int i = c - 1; i >= 0; --i )
	{
		delete m_ClipPanelList[ tempPanels[ i ] ].m_pPanel;
		m_ClipPanelList.Remove( tempPanels[ i ] );
	}
}


void CClipTimeline::CreateTemporaryAttributesPanels( CUtlVector< int >& tempPanels, CUtlVector< KeyValues * >& msglist )
{
	CUtlVector< DroppedAttribute_t > attributes;
	if ( !IFM_GetDroppedAttributes( msglist, attributes ) )
		return;

	Assert( !m_hAttributeDropPreview.Get() );
	const char *pClipName = (attributes.Count() == 1) ? attributes[0].m_AttributeName : "channels";
	m_hAttributeDropPreview = CreateElement< CDmeChannelsClip >( pClipName, m_pDoc->GetFileId() );
	tempPanels.AddToTail( AddClipTimelinePanel( m_hAttributeDropPreview ) );
}



//-----------------------------------------------------------------------------
// Name Collision helper functions
//-----------------------------------------------------------------------------

// returns true if any names match
bool FindNameCollisions( bool *pNameCollisions, const CUtlVector< CDmeClip * >& clips, CDmeTrack *pFilmTrack, bool &bAllClipsInTrack, bool &bAllNamesMatch, bool &bAllTimeframesMatch )
{
	bool bAnyNamesMatch = false;

	bAllClipsInTrack = true;
	bAllNamesMatch = true;
	bAllTimeframesMatch = true;

	int nClips = clips.Count();
	for ( int i = 0; i < nClips; ++i )
	{
		pNameCollisions[ i ] = false;
		CDmeClip *pClip = clips[ i ];
		if ( !pClip )
			continue;

		if ( pFilmTrack->FindClip( pClip ) >= 0 )
			continue;

		bAllClipsInTrack = false;

		CDmeClip *pMatchedClip = pFilmTrack->FindNamedClip( pClip->GetName() );
		if ( pMatchedClip && pMatchedClip != pClip )
		{
			pNameCollisions[ i ] = true;
			bAnyNamesMatch = true;

			if ( pMatchedClip->GetDuration  () != pClip->GetDuration  () ||
				pMatchedClip->GetTimeOffset() != pClip->GetTimeOffset() ||
				pMatchedClip->GetTimeScale () != pClip->GetTimeScale () )
			{
				bAllTimeframesMatch = false;
			}
		}
		else
		{
			bAllNamesMatch = false;
		}
	}

	return bAnyNamesMatch;
}


//-----------------------------------------------------------------------------
// Does a little setup work so we can call OnPanelDropped to preview a drop
//-----------------------------------------------------------------------------
void CClipTimeline::PreviewDrop( CUtlVector< KeyValues * >& msglist, CDmeTrack *pTrack, bool bIsDroppingHeterogenousClips )
{
	bool bSavePreviewingDrop = m_bPreviewingDrop;
	m_bPreviewingDrop = true;

	// Disable snapping
	DmeTime_t saveStartTime = m_dragStartTime; // CHECK
	m_dragStartTime = DmeTime_t( 0 );

	bool bSaveLatch = m_bSuppressLatchPrevious;
	m_bSuppressLatchPrevious = true;

	CUtlVector< CDmeClip * > dropClips;
	if ( IFM_IsDroppingClips( GetTrackGroup(), pTrack, dropClips, msglist ) )
	{
		if ( IsFilmTrackGroup() || !bIsDroppingHeterogenousClips )
		{
			// NOTE: Hide the clip panels for everything that's being dropped, even if they are in the track
			// Temp clip panels will be created for them in PreviewDrop.
			HideClipPanels( dropClips );
		}
	}

	CTimelineNotifyScopeGuard sg( "CClipTimeline::PreviewDrop", 0 );

	CUtlVector< int > tempPanels;

	if ( !bIsDroppingHeterogenousClips )
	{
		if ( !IsFilmTrackGroup() || pTrack )
		{
			if ( IsFilmTrackGroup() )
			{
				CDmeTrack *pFilmTrack = GetTrackGroup()->GetFilmTrack();

				int nClips = dropClips.Count();
				bool *pNameCollisions = ( bool* )stackalloc( nClips * sizeof( bool ) );

				bool bAllClipsInTrack = true;
				bool bAllNamesMatch = true;
				bool bAllTimeframesMatch = true;
				bool bAnyNamesMatch = FindNameCollisions( pNameCollisions, dropClips, pFilmTrack, bAllClipsInTrack, bAllNamesMatch, bAllTimeframesMatch );
	
				if ( !bAllClipsInTrack )
				{
					if ( bAllNamesMatch )
					{
						// hide clip panels that will be replaced by the dropped clips with matching names
						for ( int i = 0; i < nClips; ++i )
						{
							CDmeClip *pClip = dropClips[ i ];
							CDmeClip *pMatchedClip = pTrack->FindNamedClip( pClip->GetName() );
							ClipPanel_t *cp = FindClipPanelForClip( pMatchedClip );
							if ( cp )
							{
								cp->m_pPanel->SetVisible( false );
							}
						}
					}
					else if ( bAnyNamesMatch )
					{
						// if we're going to rename and drop clips, then rename them first so preview is accurate (and works at all)
						for ( int i = 0; i < nClips; ++i )
						{
							if ( !pNameCollisions[ i ] )
								continue;

							CDmeClip *pClip = dropClips[ i ];
							if ( !pClip )
								continue;

							const char *pName = pClip->GetName();

							char basename[ 256 ];
							int nIndex = SplitStringIntoBaseAndIntegerSuffix( pName, V_strlen( pName ), basename );

							nIndex = GenerateUniqueNameIndex( basename, pFilmTrack->GetClips(), nIndex );
							nIndex = V_GenerateUniqueNameIndex( basename, ElementArrayNameAccessor< CDmeClip* >( dropClips ), nIndex );

							char newname[ 256 ];
							Q_snprintf( newname, sizeof( newname ), "%s%d", basename, nIndex );

							pClip->SetName( newname );
						}
					}
				}
			}

			CreateTemporaryClipPanels( pTrack, tempPanels, msglist );
			if ( tempPanels.Count() == 0 )
			{
				CreateTemporaryAttributesPanels( tempPanels, msglist );
			}
		}
	}

	// Drop them
	OnPanelDropped( msglist );

	sg.Release();

	// Force panel to repaint itself...
	Repaint();
	surface()->SolveTraverse( GetVPanel(), true );
	surface()->PaintTraverse( GetVPanel() );

	RemoveTemporaryClipPanels( tempPanels );

	ShowAllClipPanels();

	m_bSuppressLatchPrevious = bSaveLatch;
	m_dragStartTime = saveStartTime;

	m_bPreviewingDrop = bSavePreviewingDrop;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : msglist - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CClipTimeline::IsDroppable( CUtlVector< KeyValues * >& msglist )
{
	bool bAllowChangeTracks = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	if ( !bAllowChangeTracks && IFM_IsDroppingAnyMultiTrackClips( GetTrackGroup(), msglist ) )
		return true;
	if ( bAllowChangeTracks && IFM_IsDroppingHeterogenousClips( GetTrackGroup(), msglist ) )
		return true;

	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	CDmeTrack *pTrack = GetTrack( my );

	CUtlVector< CDmeClip * > list;
	if ( IFM_IsDroppingClips( GetTrackGroup(), bAllowChangeTracks || GetTrackGroup()->IsFilmTrackGroup() ? pTrack : NULL, list, msglist ) )
		return true;

	if ( pTrack && pTrack->GetClipType() == DMECLIP_CHANNEL )
	{
		if ( IFM_IsDroppingAttributes( msglist ) )
			return true;
	}

	CleanupPreviewNewTrack();
	return false;
}


//-----------------------------------------------------------------------------
// Called when a clip is dropped onto a multitrack
//-----------------------------------------------------------------------------
void CClipTimeline::OnClipDroppedOntoMultiTrack( CUtlVector< CDmeClip * >& clips, 
	DmeTime_t t, CDmeTrack *pTrack, bool bDropAsReference )
{
	int c = clips.Count();
	if ( !m_pDoc || c == 0 )
		return;

	// FIXME: Doesn't set the source to TIMELINE because this generates a full rebuild
	// NOTE: CChangeNotifyScopeGuard is to disable notification if we don't want to invalidate layout
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Drop Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	if ( !pTrack )
	{
		CreatePreviewNewTrack( clips );
	}
	else
	{
		// Check if the track it found was a preview track
		if ( m_hPreviewNewTrack.Get() != pTrack )
		{
			CleanupPreviewNewTrack();
		}
	}

	if ( bDropAsReference )
	{
		m_pDoc->RemoveClipsFromMovie( m_pDoc->GetCurrentClip(), clips, false );
	}

	DmeTime_t dt = DmeTime_t( 0 );

	// The clicked clip sets the offset
	if ( GetDragClip() )
	{
		dt = t - GetDragClip()->GetStartTime();
	}
	// Otherwise, base it on the first in the sorted list...
	else if ( clips.Count() > 0 )
	{
		dt = t - clips[ 0 ]->GetStartTime();
	}

	for ( int i = 0 ; i < c; ++i )
	{
		DmeTime_t newStartTime = clips[ i ]->GetStartTime() + dt;

		// All clips are shifted by the appropriate offset
		CDmeClip *pInsertionClip = bDropAsReference ? clips[ i ] : clips[ i ]->Copy( );
		pInsertionClip->SetStartTime( newStartTime );

		CDmeTrack *pInsertionTrack = pTrack ? pTrack : m_hPreviewNewTrack;
		m_pDoc->AddMovieClip( pInsertionTrack, pInsertionClip );
	}

	// Reselect these clips
	m_pDoc->AddClipsToSelection( SELECT_MOVIE, false, clips );

	selchanged.Release();
	guard.Release();

	m_pDoc->NotifySelectionChanged();
	InvalidateLayout();
}


CDmeTrack *CClipTimeline::GetTrack( int my )
{
	Assert( m_pDoc );

	CDmeTrackGroup *pTrackGroup = GetTrackGroup();
	int numTracks = pTrackGroup ? pTrackGroup->GetTrackCount( ) : 0;

	int c = m_Dividers.Count();
	for ( int i = 0; i < c; ++i )
	{
		Divider_t& div = m_Dividers[ i ];
		if ( my >= div.topy && my < div.bottomy )
		{
			if ( i < numTracks )
			{
				CDmeTrack *pTrack = pTrackGroup->GetTrack( i );
				if ( pTrack )
					return pTrack;
			}

			break;
		}
	}
	return NULL;
}

const char *CClipTimeline::GetTrackName( int my )
{
	CDmeTrack *pTrack = GetTrack( my );
	if ( pTrack )
		return pTrack->GetName();

	return "unnamed";
}

CDmeTrack *CClipTimeline::GetTrackUnderCursor( )
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	ScreenToLocal( mx, my );
 	return GetTrack( my );
}


CDmeClip *CClipTimeline::GetClipUnderCursor( )
{
	int mx, my;
	input()->GetCursorPos( mx, my );
	int nCount = m_ClipPanelList.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( m_ClipPanelList[i].m_pPanel->IsWithin( mx, my ) )
			return m_ClipPanelList[i].m_pPanel->GetClip();
	}
	return NULL;
}



//-----------------------------------------------------------------------------
// Shift clips in time owing to a drag operation
//-----------------------------------------------------------------------------
void CClipTimeline::DragClipsInTime( CUtlVector< CDmeClip * >& clips,  bool bInvalidateLayout, DmeTime_t t )
{
	int c = clips.Count();
	if ( !m_pDoc || c == 0 )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Shift Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	DmeTime_t dt = DmeTime_t( 0 );

	// The clicked clip sets the offset
	if ( GetDragClip() )
	{
		dt = t - GetDragClip()->GetStartTime();
	}
	// Otherwise, base it on the first in the sorted list...
	else if ( clips.Count() > 0 )
	{
		dt = t - clips[ 0 ]->GetStartTime();
	}

	for ( int i = 0 ; i < c; ++i )
	{
		// All clips are shifted by the appropriate offset
		DmeTime_t newStartTime = clips[ i ]->GetStartTime() + dt;
		clips[ i ]->SetStartTime( newStartTime );
	}

	// Reselect these clips
	m_pDoc->AddClipsToSelection( SELECT_MOVIE, false, clips );

	selchanged.Release();
	guard.Release();

	if ( bInvalidateLayout )
	{
		m_pDoc->NotifySelectionChanged();
		InvalidateLayout();
	}
}

void CClipTimeline::OnClipsDropped( CDmeTrack *pTrack, CUtlVector< CDmeClip * >& clips )
{
	// Multi track drop can occur anywhere...
	if ( !GetTrackGroup()->IsFilmTrackGroup() )
	{
		// Figure out time and which track we are over, or allow dropping outside of tracks, too
		DmeTime_t t = m_ClipDropPos.droptime;
		OnClipDroppedOntoMultiTrack( clips, t, pTrack, true );
	}
	else
	{
		if ( pTrack ) 
		{
			CDmeTrack *pFilmTrack = GetTrackGroup()->GetFilmTrack();

			bool bAllClipsInTrack = true;
			bool bAllNamesMatch = true;
			bool bAllTimeframesMatch = true;
			int nClips = clips.Count();
			bool *pNameCollisions = ( bool* )stackalloc( nClips * sizeof( bool ) );
			bool bAnyNamesMatch = FindNameCollisions( pNameCollisions, clips, pFilmTrack, bAllClipsInTrack, bAllNamesMatch, bAllTimeframesMatch );

			if ( bAllClipsInTrack || !bAnyNamesMatch )
			{
				m_pPage->DropFilmClipsAtTime( pFilmTrack, clips, m_ClipDropPos );
			}
			else if ( bAllNamesMatch )
			{
				if ( m_bPreviewingDrop )
				{
					m_pPage->ReplaceFilmClipsByName( pFilmTrack, clips );
				}
				else
				{
					KeyValues *pKV = new KeyValues( "ReplaceClips" );
					SetElementKeyValue( pKV, "track", pTrack );
					pKV->SetInt( "nClips", nClips );
					for ( int i = 0; i < nClips; ++i )
					{
						SetElementKeyValue( pKV, CFmtStr( "clip%d", i ), clips[ i ] );
					}

					// pop up a dialog asking to replace clips
					vgui::MultiInputDialog *pDialog = new vgui::MultiInputDialog( this, "Replace Clips", "Replace" );
					pDialog->AddText( "Replace existing clips with dragged clips?" );
					if ( !bAllTimeframesMatch )
					{
						pDialog->AddEntry( "useExistingTimeframes", "When timeframes fail to match, use timeframes from existing clips", false );
					}
					pDialog->SetOKCommand( pKV );
					pDialog->DoModal();
				}
			}
			else
			{
				if ( m_bPreviewingDrop )
				{
					Assert( 0 ); // if previewing, the names should have already been fixed
					m_pPage->DropFilmClipsAtTime( pFilmTrack, clips, m_ClipDropPos );
				}
				else
				{
					KeyValues *pKV = new KeyValues( "DropAndRenameClips" );
					SetElementKeyValue( pKV, "track", pTrack );
					pKV->SetInt( "nClips", nClips );
					pKV->SetInt( "dropwhere", m_ClipDropPos.where );
					pKV->SetInt( "droptime", m_ClipDropPos.droptime.GetTenthsOfMS() );
					pKV->SetInt( "dropclip", m_ClipDropPos.m_hClip.GetHandle() );

					// pop up a dialog asking to replace clips
					vgui::MultiInputDialog *pDialog = new vgui::MultiInputDialog( this, "Drop And Rename Clips", "Drop And Rename" );
					pDialog->AddText( "Drop and rename clips?" );

					CUtlStringList newNames;
					for ( int i = 0; i < nClips; ++i )
					{
						CDmeClip *pClip = clips[ i ];
						if ( !pClip )
							continue;

						if ( pNameCollisions[ i ] )
							continue;

						newNames.CopyAndAddToTail( pClip->GetName() ); // add the non-conflicting names to the list first
					}

					for ( int i = 0; i < nClips; ++i )
					{
						CDmeClip *pClip = clips[ i ];
						if ( !pClip )
							continue;

						SetElementKeyValue( pKV, CFmtStr( "clip%d", i ), pClip );

						const char *pName = pClip->GetName();

						if ( pNameCollisions[ i ] )
						{
							char basename[ 256 ];
							int nIndex = SplitStringIntoBaseAndIntegerSuffix( pClip->GetName(), V_strlen( pName ), basename );

							nIndex = GenerateUniqueNameIndex( basename, pFilmTrack->GetClips(), nIndex );
							nIndex = V_GenerateUniqueNameIndex( basename, newNames, nIndex );

							char newname[ 256 ];
							Q_snprintf( newname, sizeof( newname ), "%s%d", basename, nIndex );

							newNames.CopyAndAddToTail( newname ); // add the resolved, post-conflict names

							pDialog->AddEntry( CFmtStr( "clipname%d", i ), CFmtStr( "New name for clip '%s'", pName ), newname );
						}
						else
						{
							pDialog->AddEntry( CFmtStr( "clipname%d", i ), CFmtStr( "New name for clip '%s'", pName ), pName );

						}
					}

					pDialog->SetOKCommand( pKV );
					pDialog->DoModal();
				}
			}
		}
	}

	// Lay them out
	SizeToContent();
}

void CClipTimeline::OnDropAndRenameClips( KeyValues *params )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Drop And Rename Clips" );

	int nClips = params->GetInt( "nClips" );
	CUtlVector< CDmeClip* > clips( 0, nClips );
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeClip *pClip = GetElementKeyValue< CDmeClip >( params, CFmtStr( "clip%d", i ) );
		clips.AddToTail( pClip );
		const char *pNewName = params->GetString( CFmtStr( "clipname%d", i ), "clip" );
		pClip->SetName( pNewName );
	}

	CDmeTrack *pTrack = GetElementKeyValue< CDmeTrack >( params, "track" );

	ClipDropPos_t clipDropPos;
	clipDropPos.where = ( ClipDragDrop_t )params->GetInt( "dropwhere" );
	clipDropPos.droptime.SetTenthsOfMS( params->GetInt( "droptime" ) );
	clipDropPos.m_hClip = ( DmElementHandle_t )params->GetInt( "dropclip" );

	m_pPage->DropFilmClipsAtTime( pTrack, clips, clipDropPos );
};

void CClipTimeline::OnReplaceClips( KeyValues *params )
{
	CDmeTrack *pTrack = GetElementKeyValue< CDmeTrack >( params, "track" );
	int nClips = params->GetInt( "nClips" );
	CUtlVector< CDmeClip* > clips( 0, nClips );
	for ( int i = 0; i < nClips; ++i )
	{
		clips.AddToTail( GetElementKeyValue< CDmeClip >( params, CFmtStr( "clip%d", i ) ) );
	}

	bool bUseExistingTimeframes = params->GetBool( "useExistingTimeframes" );
	m_pPage->ReplaceFilmClipsByName( pTrack, clips, bUseExistingTimeframes );
}

//-----------------------------------------------------------------------------
// For dropping attributes on a channels timeline
//-----------------------------------------------------------------------------
void CClipTimeline::OnAttributesDropped( CDmeTrack *pTrack, CUtlVector< DroppedAttribute_t > &attributes )
{
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_CHANNEL )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Create Attribute Channel Clip" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	// Create a channels clip to put the logs into
	const char *pClipName = (attributes.Count() == 1) ? attributes[0].m_AttributeName : "channels";
	CDmeChannelsClip *pClip = m_hAttributeDropPreview.Get();
	if ( !pClip )
	{
		pClip = CreateElement< CDmeChannelsClip >( pClipName, m_pDoc->GetFileId() );
	}
	pClip->SetStartTime( m_ClipDropPos.droptime );
	pClip->SetTimeOffset( DmeTime_t( 0 ) );
	pClip->SetDuration( DmeTime_t( 1.0f ) );

	int nCount = attributes.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !attributes[i].m_pOwner->HasAttribute( attributes[i].m_AttributeName ) )
			continue;

		CDmAttribute *pAttribute = attributes[i].m_pOwner->GetAttribute( attributes[i].m_AttributeName );

		// Create a log with a single key at this time
		CDmeLog *pLog = CDmeLog::CreateLog( pAttribute->GetType(), pTrack->GetFileId() );
		if ( !pLog )
			continue;

		pLog->SetKey( m_ClipDropPos.droptime, pAttribute, attributes[i].m_nArrayIndex );

		CDmeChannel *pChannel = CreateElement<CDmeChannel>( attributes[i].m_AttributeName, pTrack->GetFileId() );
		pChannel->SetLog( pLog );
		pChannel->SetOutput( attributes[i].m_pOwner, attributes[i].m_AttributeName, attributes[i].m_nArrayIndex );
		pChannel->SetMode( CM_PLAY );
		pClip->m_Channels.AddToTail( pChannel );
	}

	// Add the clip onto the track
	CUtlVector< CDmeClip * > clips;
	clips.AddToTail( pClip );

	selchanged.Release();

	// Figure out time and which track we are over, or allow dropping outside of tracks, too
	DmeTime_t t = m_ClipDropPos.droptime;
	OnClipDroppedOntoMultiTrack( clips, t, pTrack, true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CClipTimeline::OnPanelDropped( CUtlVector< KeyValues * >& msglist )
{
	if ( !m_bPreviewingDrop )
	{
		CDisableNotifyScopeGuard notify;
		g_pDataModel->AbortUndoableOperation();
		if ( m_ClipDropPos.where == DROP_UNKNOWN )
			return;
		g_pDataModel->StartUndo( "Drag Clip", "Drag Clip" );
	}

	// Disable snapping
	m_dragStartTime = DmeTime_t( 0 );

	bool bAllowChangeTracks = input()->IsKeyDown( KEY_LSHIFT ) || input()->IsKeyDown( KEY_RSHIFT );
	bool bIsDroppingHeterogenousClips = bAllowChangeTracks ?
		IFM_IsDroppingHeterogenousClips( GetTrackGroup(), msglist ) :
		IFM_IsDroppingAnyMultiTrackClips( GetTrackGroup(), msglist );

	if ( bIsDroppingHeterogenousClips )
	{
		DmeTime_t t = m_ClipDropPos.droptime;
		CUtlVector< CDmeClip * > clips;
		IFM_IsDroppingClips( GetTrackGroup(), NULL, clips, msglist );
		DragClipsInTime( clips, true, t );
	}
	else
	{
 		CDmeTrack *pTrack = GetTrackUnderCursor();

		CUtlVector< CDmeClip * > clips;
		if ( IFM_IsDroppingClips( GetTrackGroup(), pTrack, clips, msglist ) )
		{
			OnClipsDropped( pTrack, clips );
		}
		else if ( pTrack && pTrack->GetClipType() == DMECLIP_CHANNEL )
		{
			CUtlVector< DroppedAttribute_t > attributes;
			if ( IFM_GetDroppedAttributes( msglist, attributes ) )
			{
				OnAttributesDropped( pTrack, attributes );
			}
		}
	}

	if ( !m_bPreviewingDrop )
	{
		g_pDataModel->FinishUndo();
		m_ClipDropPos.Reset();

		// At this point, any tracks in use will remain in use
		m_hPreviewNewTrack = NULL;
	}
}

void CClipTimeline::OnMouseWheeled( int delta )
{   
	bool bCtrlDown = input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL);
	if ( !bCtrlDown )
	{
		m_pPage->OnMouseWheeled( delta );
		return;
	}


	m_pPage->OnMouseWheelScaled( delta, NULL, GetTrackUnderCursor(), m_hTrackGroup ); 
}

CFilmStripPanel *CClipTimeline::GetFilmStrip()
{
	return m_pFilmStrip;
}


void CClipTimeline::OnToggleMultiTrackLayout()
{
	if ( !m_hTrackGroup )
		return;

	CTimelineUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Toggle multitrack view" );
	m_hTrackGroup->SetForceMultiTrack( !m_hTrackGroup->GetForceMultiTrack() );
	UpdateForceMultitrack();
	InvalidateLayout();
}