//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
// $NoKeywords: $
//
//===========================================================================//

#ifndef CLIPTIMELINE_H
#define CLIPTIMELINE_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/KeyValues.h"
#include "tier1/UtlMap.h"
#include "tier1/UtlVector.h"
#include "tier1/UtlSymbol.h"
#include "vgui_controls/Panel.h"
#include "datamodel/dmehandle.h"
#include "rollstickhelper.h"
#include "ifm_dragdrop.h"
#include "moviedoc.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CFilmStripPanel;
class CTimeLinePanel;
class CTrackBar;


//-----------------------------------------------------------------------------
// Layout-related enums
//-----------------------------------------------------------------------------
enum
{
	TIMELINE_BORDER = 4,
	TIMELINE_SCALER_HEIGHT = 8,
	TIMELINE_INNER_BORDER = 4,
	TIMELINE_TICK_TRACK_HEIGHT = 16
};


//-----------------------------------------------------------------------------
// Drag-drop enums + structures
//-----------------------------------------------------------------------------
enum ClipDragDrop_t
{
	DROP_UNKNOWN = 0,
	DROP_START,
	DROP_END,
	DROP_TIME,
	DROP_CLIP_START,
	DROP_CLIP_END,
};

struct ClipDropPos_t
{
	ClipDropPos_t() : 
		where( DROP_UNKNOWN ),
		droptime( 0.0f )
	{
	}

	void Reset()
	{
		where = DROP_UNKNOWN;
		droptime = DmeTime_t( 0 );
		m_hClip = NULL;
	}

	ClipDragDrop_t	where;
	DmeTime_t		droptime;
	CDmeHandle< CDmeClip > m_hClip;
};


//-----------------------------------------------------------------------------
//
// Base class for the timeline + storyboard timeline view
//
//-----------------------------------------------------------------------------
class CClipTimeline : public vgui::Panel, public IUpdateClip
{
	DECLARE_CLASS_SIMPLE( CClipTimeline, vgui::Panel );

public:
	CClipTimeline( vgui::Panel *parent, CClipEditorTimelinePage *page, CDmeTrackGroup *pTrackGroup );
	~CClipTimeline();
	
	virtual void		UpdateClip( CDmeClip *clip, bool forceLayout = true );
	virtual CClipEditorBasePage *GetBasePage();
	virtual void		ShiftAllClipsAfter( CDmeClip *clip, DmeTime_t dt );
	virtual int			GetVerticalCenter();
	virtual void		ForceLayout();
	CClipEditorTimelinePage * GetTimelinePage() { return m_pPage; }

	virtual void		OnPanelEnteredDroppablePanel( CUtlVector< KeyValues * >& msglist );
	virtual void		OnPanelExitedDroppablePanel ( CUtlVector< KeyValues * >& msglist );

	void				GetAdditionalDragPanels( vgui::Panel *skip, CUtlVector< vgui::Panel * >& draggables );

 	CDmeTrackGroup		*GetTrackGroup();
	bool				IsFilmTrackGroup();
	bool				IsForceMultiTrack();

	void				ShowNeighborInfo( CTimeLinePanel *item, bool state );
	void				SetChainingMousePressed( bool bIsChaining );
	void				SetDragOperationsEnabled( bool state );

	DmeTime_t			GetTimeForPixel( int pixel ) const;
	int					GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST );

	void				GetMovieBounds( int& startx, int& endx );
	void				SetDragOffset( DmeTime_t localOffset );
	DmeTime_t			GetDragOffset() const;
	void				SetDragStartTime( DmeTime_t localTime );
	DmeTime_t			GetDragStartTime() const;

	void				SetDragClip( CDmeClip *clip );
	CDmeClip			*GetDragClip();

	void				UpdateLatchedClip( CDmeClip *clip );

	void				UpdateTrackDividers();

	// Implemented
	void				PaintMediaPreview();

	virtual void		OnMousePressed( vgui::MouseCode code );
	virtual void		PaintBackground();
	virtual void		OnMouseWheeled(int delta);

	// Mouse is now over a droppable panel
	virtual void		OnDroppablePanelPaint( CUtlVector< KeyValues * >& msglist, CUtlVector< vgui::Panel * >& dragPanels );
	virtual void		OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool		IsDroppable( CUtlVector< KeyValues * >& msglist );
 	virtual void		ApplySchemeSettings( vgui::IScheme *pScheme );
  	virtual void		OnMouseDoublePressed( vgui::MouseCode code );

	MESSAGE_FUNC( ClearSelection, "ClearSelection" );
	MESSAGE_FUNC_PARAMS( OnDataChanged, "DataChanged", params );

	void				RebuildClipPanels();
	void				PasteInto( bool reference );
	CDmeTrack			*GetTrackUnderCursor( );
	CDmeClip			*GetClipUnderCursor( );

	CFilmStripPanel		*GetFilmStrip();

	// Helper to translate a y position into a track name
	CDmeTrack			*GetTrack( int my );
	const char			*GetTrackName( int my );

	struct ClipPanel_t
	{
		ClipPanel_t() : m_pPanel( 0 )
		{
			m_rcDesiredPos.x = m_rcDesiredPos.y = m_rcDesiredPos.width = m_rcDesiredPos.height = 0;
		}

		CTimeLinePanel		*m_pPanel;
		Rect_t				m_rcDesiredPos;
	};

	int					DoLayout();
	void				SizeToContent();
	int					ComputeVerticalPixelsUsedByScaledElements();

protected:

	void				CollapseTrack( CDmeTrack *pTrack, bool bCollapse );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC( OnSelectedClipChanged, "SelectedClipChanged" );
	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );
	MESSAGE_FUNC_PARAMS( OnRenameTrack, "RenameTrack", data );
	MESSAGE_FUNC_PARAMS( OnDeleteTrack, "DeleteTrack", data );

	MESSAGE_FUNC_PARAMS( OnSoloTrack, "SoloTrack", data );
	MESSAGE_FUNC_PARAMS( OnMuteTrack, "MuteTrack", data );
	MESSAGE_FUNC_PARAMS( OnCollapseTrack, "CollapseTrack", data );

	MESSAGE_FUNC( OnCollapseAllTracks, "CollapseAllTracks" );
	MESSAGE_FUNC( OnExpandAllTracks, "ExpandAllTracks" );

	MESSAGE_FUNC_PARAMS( OnSetVolume, "SetVolume", data );
	MESSAGE_FUNC_PARAMS( OnRecordNarration, "RecordNarration", data );

	MESSAGE_FUNC_PARAMS( OnExportToFCPXML, "ExportToFCPXML", data );
	MESSAGE_FUNC_PARAMS( OnMuteAndCopyToSequence, "MuteAndCopyToSequence", data );

	MESSAGE_FUNC_PARAMS( OnAddCommandTrigger, "AddCommandTrigger", data );

	MESSAGE_FUNC_PARAMS( OnSoundSelected, "SoundSelected", data );
	MESSAGE_FUNC_PARAMS( OnAddClipToTrack, "AddClipToTrack", data );
	MESSAGE_FUNC_PARAMS( OnSelectInTrack, "SelectInTrack", data );
	MESSAGE_FUNC_PARAMS( OnSelectAllTracks, "SelectAllTracks", data );
	MESSAGE_FUNC_PARAMS( OnRemoveEmptyClip, "RemoveEmptyClip", data );
	MESSAGE_FUNC_PARAMS( OnReplaceWithSlug, "ReplaceWithSlug", data );
	MESSAGE_FUNC_PARAMS( OnAddClip, "OnAddClip", data );
	MESSAGE_FUNC_PARAMS( OnAssetSelected, "AssetSelected", data );

	MESSAGE_FUNC_PARAMS( OnPicked, "Picked", data );

	MESSAGE_FUNC_PARAMS( OnInputCompleted, "InputCompleted", params );

	MESSAGE_FUNC( OnCompact, "Compact" );
	MESSAGE_FUNC( OnImportOverlays, "ImportOverlays" );

	MESSAGE_FUNC( OnToggleMultiTrackLayout, "OnToggleMultiTrackLayout" );

private:
	enum
	{
		TIMELINE_UPPER_BORDER_HEIGHT = 1
	};

	enum
	{
		INPUT_OPERATION_SET_VOLUME = 0,
		INPUT_OPERATION_RENAME_TRACK,
		INPUT_OPERATION_ADD_COMMAND_TRIGGER,
		INPUT_OPERATION_IMPORT_OVERLAYS,
	};

	enum
	{
		ASSET_SELECTED_IMPORT_OVERLAYS = 0,
	};

	struct OldClipPanel_t
	{
		CDmeHandle< CDmeClip >		m_hClip;
		Rect_t						m_rcBounds;
	};

	struct Divider_t
	{
		int			topy;
		int			bottomy;
		CTrackBar	*m_pTrackBar;
	};

private:
	// Creates preview tracks
	void CreatePreviewNewTrack( CUtlVector< CDmeClip * >& clips );

	// Cleans up new preview tracks
	void CleanupPreviewNewTrack();

	// Draws preview information when doing a drop
	void DrawDropPreviewInfo( int mx, int screenmy, DmeTime_t globalTime, bool bSnappedEndTime, DmeTime_t snappedEndTime );

	CRollStickHelper&	GetRollStickHelper();

	void ShowFilmStrip( bool state );

	// Pastes clips into multitrack, returns false if pasting didn't occur.
	bool PasteIntoMultiTrack( CUtlVector< KeyValues * > &list, bool bReference );

	// Sets the volume on all clips in a track
	void OnInputCompletedSetVolume( CDmeTrack *pTrack, float flVolume );

	// Imports overlays into a film track
	void OnInputCompletedImportOverlays( CDmeTrack *pTrack, DmeTime_t startTime, DmeTime_t clipDuration );
	void OnAssetSelectedImportOverlays( KeyValues *pParams, KeyValues *pContext );

	// Paint the background of the clip timeline
	void PaintFilmStrip();

	int					SingleTrackPerformLayout( int w );
	int					MultiTrackPerformLayout( int w );
	int					MultiTrackPerformLayoutTimeChangeOnly( int w );
	void				PositionFilmStrip( int x, int y, int w, int h );
	void				PositionEmptyFilm( int x, int y, int w, int h );
	int					GetEmptyHeight();
	int					GetSingleTrackClipHeight();

//	int					AddClipToList( const TimelineClipDescription_t& clip, bool firstClip, bool lastClip );

	void				GetSelectedPanels( vgui::Panel *skip, CUtlVector< vgui::Panel * >& list );
	ClipPanel_t			*GetClipPanel( int index );
	ClipPanel_t			*FindClipPanelForClip( CDmeClip *clip );

	float				GetPixelsPerSecond();

	void				GetDropCaretTopBottom( int& top, int& bottom );

	void				PreviewDrop( CUtlVector< KeyValues * >& msglist, CDmeTrack *pTrack, bool bIsDroppingHeterogenousClips );
	void				HideClipPanels( CUtlVector< CDmeClip * >& list );
	void				ShowAllClipPanels();

	void				CreateTemporaryClipPanels( CDmeTrack *pTrack, CUtlVector< int >& tempPanels, CUtlVector< KeyValues * >& msglist );
	void				CreateTemporaryAttributesPanels( CUtlVector< int >& tempPanels, CUtlVector< KeyValues * >& msglist );
	void				RemoveTemporaryClipPanels( CUtlVector< int >& tempPanels );

	void				OverlayLabelBox( int x, int y, const char *text );

	// Handler for OnPanelDropped with multi track timeline
	void				OnClipDroppedOntoMultiTrack( CUtlVector< CDmeClip * >& clips, DmeTime_t t, CDmeTrack *pTrack, bool dropAsReference );

	// Shift clips in time owing to a drag operation
	void				DragClipsInTime( CUtlVector< CDmeClip * >& clips, bool bInvalidateLayout, DmeTime_t t );

	int					PerformVerticalStacking( float flScale, CDmeTrack *track, CUtlMap< CDmeClip *, ClipPanel_t *, int >& mapClipsToClipPanels, int xofs, int verticalGap, int top );

	struct FloatBounds_t
	{
		float x, y, w, h;
	};

	typedef CUtlMap< CTimeLinePanel *, FloatBounds_t > FloatBoundsMap_t;

	void				LayoutClipInRow( FloatBoundsMap_t &map, CTimeLinePanel *item, int xofs, float flItemHeight, float flYPos );
	void				LayoutClipXPosOnly( CTimeLinePanel *item, int xofs );

	void				ClearDividers();

	// Returns the pixel associated with the drop time
	int					GetPixelForDropTime();

	MESSAGE_FUNC( OnOpenTrackContextMenu, "OpenTrackContextMenu" );
	MESSAGE_FUNC( OnMissingClipContextMenu, "OnMissingClipContextMenu" );

	MESSAGE_FUNC_PARAMS( OnReplaceClips, "ReplaceClips", params );
	MESSAGE_FUNC_PARAMS( OnDropAndRenameClips, "DropAndRenameClips", params );

	static bool DmeTimeLineStartTimeLessFunc( CTimeLinePanel * const &p1, CTimeLinePanel * const &p2 );

// Steps:
// 1.  When layout gets changed, before destroying the m_ClipPanelList, for each panel:
// remember which clip it was using and the old x, y, w, h -- LatchPrevClips() -- calls m_PrevClips.RemoveAll
// 2.  Instead of calling SetBounds(or SetPos/SetSize) on current panel, call SetDesiredPosition which fills in m_DesiredPos
// 3.  Initiate an OnTick handler which:
//    a.  For each panel not in the old list, fade in alpha to desired global level over animation time
//    b.  For each panel existing in old list, animate x, y, w, h over animation time.  If values are at desired pos, then remove from OldClipPanels list
// 4.  When m_PrevClips is empty, disable the OnTick handler
	void							StartAnimation();
	void							LatchPrevClips();

	void							InterpolateRect( float frac, const Rect_t &src, const Rect_t &dst, Rect_t& out );
	virtual void					OnTick();
	bool							IsClipPanelBeingDragged();
	void 							FindClipPanelsBeingDragged( CUtlVector< ClipPanel_t	* >&list );
	void							GetSingleTrackClipTopBottom( int& top, int& bottom );
	void							PaintEmptyFilm();
	void							OnClipsDropped( CDmeTrack *pTrack, CUtlVector< CDmeClip * > &clips );
	void							OnAttributesDropped( CDmeTrack *pTrack, CUtlVector< DroppedAttribute_t > &attributes );

	// Returns the current sequence
	CDmeFilmClip *					GetCurrentSequence( );

	OldClipPanel_t					*FindPrevInfo( CDmeClip *clip );

	// Allocates a clip timeline panel, adds it to the list
	int								AddClipTimelinePanel( CDmeClip *pClip );

	void							UpdateForceMultitrack();

private:
	float							m_flAnimStartTime; // in real time, not ifm time
	CUtlVector< OldClipPanel_t >	m_PrevClips;
	CUtlVector< ClipPanel_t >		m_ClipPanelList;

	vgui::DHANDLE< vgui::Menu >		m_hContextMenu;

	CClipEditorTimelinePage			*m_pPage;
	CMovieDoc						*m_pDoc;
	CFilmStripPanel					*m_pFilmStrip;
	ClipDropPos_t					m_ClipDropPos;
	int								m_nCursorBlinkMsec;
	Color							m_Blink[2];
	CDmeHandle<CDmeTrackGroup>		m_hTrackGroup;
	Color							m_MultiTrackDividerColor;
	vgui::Panel						*m_pBlackFilm;

	CUtlVector< Divider_t >			m_Dividers;
	vgui::HFont						m_TrackNameFont;
	Color							m_DropTimeColor;
	Color							m_DropTimeColorBg;
	Color							m_DropTimeColorBorder;
	Color							m_StartDragColor;

	vgui::HFont						m_DropTimeFont;
	CRollStickHelper				m_RollStickHelper;

	CDmeHandle< CDmeChannelsClip >	m_hAttributeDropPreview;
	int								m_nMovieStartX;
	int								m_nMovieEndX;
	DmeTime_t						m_dragOffset;
	DmeTime_t						m_dragStartTime;
	CDmeHandle< CDmeClip >			m_hDragClip;
	Color							m_FilmColor[DMECLIP_TYPE_COUNT + 1];
	IMaterial						*m_pRippleTape;
	IMaterial						*m_pZeroOffsetMark;
	CDmeHandle< CDmeTrack >			m_hPreviewNewTrack;
	bool							m_bSuppressLatchPrevious;
	bool							m_bIsChainingMousePressFromChild;
	bool							m_bPreviewingDrop;
};


//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------
inline CDmeTrackGroup *CClipTimeline::GetTrackGroup()
{
	return m_hTrackGroup.Get();
}

inline bool CClipTimeline::IsFilmTrackGroup()
{
	return m_hTrackGroup->IsFilmTrackGroup();
}

inline bool CClipTimeline::IsForceMultiTrack()
{
	return m_hTrackGroup->IsFilmTrackGroup() && m_hTrackGroup->GetForceMultiTrack();
}


#endif // CLIPTIMELINE_H
