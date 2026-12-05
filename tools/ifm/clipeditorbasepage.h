//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef CLIPEDITORBASEPAGE_H
#define CLIPEDITORBASEPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/PropertyPage.h"
#include "vgui_controls/Slider.h"
#include "vgui/KeyCode.h"
#include "datamodel/dmehandle.h"
#include "movieobjects/dmetrackgroup.h"
#include "moviedoc.h"
#include "tier1/UtlSymbol.h"
#include "cliptimeline.h"
#include "ipreviewchangedlistener.h"

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CMovieDoc;
class CDmElement;
class CDmeClip;
class CDmeCamera;
class CHeadPosition;
class CColorPickerFrame;
class CPerforceFileListFrame;
class CDmeChannel;
enum P4FileState_t;
enum PerforceAction_t;
template< class T > class CDmeTypedLogLayer;
class CAnimSetAttributeSliderPanel;
class CDmeTransformPath;

namespace vgui
{
	class Menu;
}


//-----------------------------------------------------------------------------
// #defines and enums
//-----------------------------------------------------------------------------
#define TIMELINE_PIXELS_PER_SECOND ( 20.0f * GetScale() )
#define HEAD_POSITION_HALF_WIDTH 8
#define HEAD_POSITION_WIDTH ( 2 * HEAD_POSITION_HALF_WIDTH + 1 )
#define HEAD_POSITION_HEIGHT 20
#define HEAD_POSITION_INSET	25



class CClipEditorBasePage : public vgui::PropertyPage, IPreviewChangedListener
{
	DECLARE_CLASS_SIMPLE( CClipEditorBasePage, vgui::PropertyPage );

public:
	CClipEditorBasePage( vgui::Panel *parent, const char *panelName );
	virtual				~CClipEditorBasePage();

	void				AddClipToSelection( bool multi, CDmeClip *clip );
	void				RemoveClipFromSelection( CDmeClip *clip );
	void				SetLastClickedClip( CDmeClip *clip );
	CDmeClip			*GetLastClickedClip();
	void				RangeSelectFilmClips( CDmeClip *clickedClip );

	virtual void		PostChildPaint();
	virtual void		OnMousePressed( vgui::MouseCode code );

	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	CMovieDoc			*GetDocument();
	virtual void		OnTick();
	virtual void		PerformLayout();
	void				SetNonlinear( bool nonlinear );
	int					GetAbsZeroPosition() const;
	virtual float		GetScale() const;
	virtual void		SetScale( float scale );
	float				GetPixelsPerSecond() const;
	float				GetPixelsPerFrame() const;
	DmeTime_t			GetFirstVisibleTime();
	DmeTime_t			GetLastVisibleTime();

	virtual DmeTime_t	GetTimeForPixel( int pixel ) const = 0;
	DmeTime_t			GetTimeForPixelFraction( float flFrac ) const;

	virtual int			GetPixelForTime( DmeTime_t t, RoundStyle_t roundStyle = ROUND_NEAREST ) const = 0;
	virtual void		SetPixelForTime( int pixel, DmeTime_t t ) = 0;

	int					GetPixelForHead();
	void				SetPixelForHead( int pixel );
	void				MovePixelForHead( int nPixelOffset );


	void				DropFilmClipsAtTime( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& dmeclips, const ClipDropPos_t& droppos );
	void				ReplaceFilmClipsByName( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& dmeclips, bool bUseExistingTimeframes = false );

	// Determine where to drop the film clip
	void				DetermineFilmClipDropPoint( DmeTime_t localTime, CUtlVector< CDmeClip * > &dropClips, ClipDropPos_t& droppos );

	// Returns the pixel for the drop time
	int					GetPixelForDropTime( const ClipDropPos_t &pos );

	bool				IsPerformingLayoutDueToTimeChange() const;
	virtual void		OnTimeChanged();
	virtual	void		OnHeadMoved( DmeTime_t newTime, DmeTime_t originalTime );
	void				SetHeadTime( DmeTime_t time, bool bFreezeHeadAtPixel = false, bool bCheckFrameSnap = false );

	// IPreviewChangedListener
	virtual void		OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason );

	KEYBINDING_FUNC( deleteclipr, KEY_DELETE, 0, OnKBRemoveClipRight, "#deleteclipr_help", 0 );
	KEYBINDING_ADDBINDING( deleteclipr, KEY_PAD_DECIMAL, 0 );

	KEYBINDING_FUNC( deleteclipl, KEY_BACKSPACE, 0, OnKBRemoveClipLeft, "#deleteclipl_help", 0 );

	KEYBINDING_FUNC( insertclip, KEY_INSERT, 0, OnKBInsertClip, "#insertclip_help", 0 );
	KEYBINDING_ADDBINDING( insertclip, KEY_PAD_0, 0 );

	KEYBINDING_FUNC( stick_in, KEY_I, 0, OnStickInPosition, "#stick_in_help", 0 );
	KEYBINDING_FUNC( roll_in, KEY_I, vgui::MODIFIER_SHIFT, OnRollInPosition, "#roll_in_help", 0 );
	KEYBINDING_FUNC( stick_in_seq, KEY_I, vgui::MODIFIER_ALT, OnStickInPositionSequence, "#stick_in_seq_help", 0 );
	KEYBINDING_FUNC( roll_in_seq, KEY_I, vgui::MODIFIER_ALT | vgui::MODIFIER_SHIFT, OnRollInPositionSequence, "#roll_in_seq_help", 0 );
	KEYBINDING_FUNC( stick_out, KEY_O, 0, OnStickOutPosition, "#stick_out_help", 0 );
	KEYBINDING_FUNC( roll_out, KEY_O, vgui::MODIFIER_SHIFT, OnRollOutPosition, "#roll_out_help", 0 );
	KEYBINDING_FUNC( stick_out_seq, KEY_O, vgui::MODIFIER_ALT, OnStickOutPositionSequence, "#stick_out_seq_help", 0 );
	KEYBINDING_FUNC( roll_out_seq, KEY_O, vgui::MODIFIER_ALT | vgui::MODIFIER_SHIFT, OnRollOutPositionSequence, "#roll_out_seq_help", 0 );

	KEYBINDING_FUNC( splitclip, KEY_K, 0, OnKBSplitClip, "#splitclip_help", 0 );
	KEYBINDING_FUNC( bladetool, KEY_B, 0, OnKBBladeTool, "#bladetool_help", 0 );
	KEYBINDING_FUNC( createcamera, KEY_C, 0, OnKBCreateCamera, "#createcamera_help", 0 );

	KEYBINDING_FUNC( frameclips, KEY_F, 0, OnKBFrameClips, "#frameclips_help", 0 );
	KEYBINDING_FUNC( groupclips, KEY_G, 0, OnKBGroupClips, "#groupclips_help", 0 );

	KEYBINDING_FUNC( selectall, KEY_A, vgui::MODIFIER_CONTROL, OnKBSelectAll, "#selectall_help", 0 );
	KEYBINDING_FUNC( deselectall, KEY_ESCAPE, 0, OnKBDeselectAll, "#deselectall_help", 0 );

	MESSAGE_FUNC( CreateActionMenu, "OpenContextMenu" );

	KEYBINDING_FUNC( zoomout, KEY_U, 0, OnKBZoomOut, "#BxZoomOut", 0 );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void ReparentHeadPanel( vgui::Panel *pParent );
	void StartDraggingHead( int x, vgui::MouseCode code );

	MESSAGE_FUNC( OnZoomOut, "ZoomOut" );
	MESSAGE_FUNC_INT( OnZoomIn, "ZoomIn", clip );
	MESSAGE_FUNC_INT( OnSetActive, "SetActive", selectionType );
	MESSAGE_FUNC( OnRemoveClip, "RemoveClip" );
	MESSAGE_FUNC( OnRemoveClipGap, "RemoveClipGap" );
	MESSAGE_FUNC( OnRemoveClipBlack, "RemoveClipBlack" );
	MESSAGE_FUNC_PARAMS( OnDmeSelected, "DmeSelected", params );
	MESSAGE_FUNC_PARAMS( OnAddClipDialog, "AddClipDialog", params );
	MESSAGE_FUNC_INT( OnSelectChannel, "SelectChannel", clip );
	MESSAGE_FUNC( OnSetNewCamera, "SetNewCamera" );
	MESSAGE_FUNC( OnCreateGroup, "CreateGroup" );
	MESSAGE_FUNC( OnToggleHeadFixed, "ToggleHeadFixed" );
	MESSAGE_FUNC( OnMergeClips, "MergeClips" );
	MESSAGE_FUNC_PARAMS( OnPicked, "Picked", params );
	MESSAGE_FUNC_PARAMS( OnInsertTrack, "InsertTrack", params );
	MESSAGE_FUNC_PARAMS( OnRemoveRedundantKeysInLogs, "RemoveRedundantKeysInLogs", params );
	MESSAGE_FUNC_PARAMS( OnShowTrimHandlesDialog, "TrimHandles", params );
	MESSAGE_FUNC_PARAMS( OnInputCompleted, "InputCompleted", params );
	MESSAGE_FUNC( OnReattachToModel, "ReattachToModel" );
	MESSAGE_FUNC( OnBakeStaticTransforms, "BakeStaticTransforms" );
	MESSAGE_FUNC_INT( OnShowImportAnimationsDialog, "ShowImportAnimationsDialog", exporting );
	MESSAGE_FUNC_PARAMS( OnImportAnimations, "ImportAnimations", params );
	MESSAGE_FUNC_PARAMS( OnExportAnimations, "ExportAnimations", params );
	MESSAGE_FUNC_PARAMS( OnSetSoundName, "SetSoundName", params );
	MESSAGE_FUNC_PARAMS( OnCopySoundFiles, "CopySoundFiles", params );
	MESSAGE_FUNC_PARAMS( OnDeleteSoundFiles, "DeleteSoundFiles", params );
	MESSAGE_FUNC_PARAMS( OnPreviewDeleteSoundFiles, "PreviewDeleteSoundFiles", params );
	MESSAGE_FUNC_PARAMS( OnSoundFilePerforceOperation, "SoundFilePerforceOperation", params );
	MESSAGE_FUNC_PARAMS( OnShowCopySoundFileDialogs, "ShowCopySoundFileDialogs", params );

private:
	enum SoundFileOperation_t
	{
		SOUND_FILE_ACTION_MOVE = 0,
		SOUND_FILE_ACTION_COPY,
	};

	struct SubmitInfo_t
	{
		CUtlString m_FileName;
		P4FileState_t m_State;
	};

	struct RenameInfo_t
	{
		bool m_bFileNotFound;
		CDmeSoundClip *m_pSoundClip;
		CDmeSound *m_pSound;
		CUtlString m_OldRelativeName;
		CUtlString m_OldName;
		CUtlString m_NewRelativeName;
		CUtlString m_NewName;
	};

	void OnAddClip( KeyValues *pParams, KeyValues *pContextKeys );
	void OnEditChannel( KeyValues *pParams, KeyValues *pContextKeys );

	void OnRemoveClip_( bool selectRight, bool leaveGap, bool insertBlackSlug );
	void PositionHeadPositionMarker();
	virtual vgui::Panel* GetTimelineAreaPanel() { return this; }
	virtual void OnNewClip() = 0;

	// Previews the file movement operation
	void PreviewSoundMoveOperation( KeyValues *pParams );

	// Builds a list of sound files from the selected clips
	bool BuildSoundFileList( SelectionType_t selectionType, CPerforceFileListFrame *pFileListFrame );

	// Generate the list of names for the old + new files
	void GenerateRenameInfo( KeyValues *pParams, KeyValues *pContext, CUtlVector<RenameInfo_t> &info );

	// Called back by an InputDialog which queried the trim handle size
	void OnTrimHandles( DmeTime_t handle, bool bRemoveEffects, DmeTime_t logHandle, KeyValues *pParams );

	// Sets up keys for use with OnSoundFilePerforceOperation
	KeyValues *CreatePerforceOpKeyValues( const char *pKeyName, SelectionType_t selectionType, const char *pTitle, const char *pFileType, PerforceAction_t action );

	// Performs the file copy
	void PerformSoundFileCopy( KeyValues *pParams );

protected:
	CMovieDoc			*m_pDoc;
	int					m_nTimeZeroPosition;

	ClipDropPos_t		m_ClipDropPos;
	int					m_nCursorBlinkMsec;
	Color				m_Blink[2];

private:
	vgui::DHANDLE< vgui::Menu > m_hActionMenu; // Action Menu
	DmeTime_t			m_movieTime;
	CHeadPosition		*m_pHeadPosition[2];
	Color				m_CurrentTimeBarColor;
	CDmeHandle< CDmeClip >	m_hLastSelectedClip;
	bool				m_bTimeChangeLayout;
	vgui::DHANDLE< vgui::InputDialog >	m_hInputDialog;
	vgui::DHANDLE< TrimHandlesDialog >	m_hTrimHandlesDialog;
};

void DrawHeadMarker( int x, int y, int w, int h, bool bPointDown, Color color );

class CUndoMoveHead : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoMoveHead( CClipEditorBasePage *page, int oldPos, int newPos ) : 
		BaseClass( "Change Head Position" ),
		m_pPage( page ), m_nOldPos( oldPos ), m_nNewPos( newPos )
	{
	}

	virtual void Undo()
	{
		m_pPage->SetPixelForHead( m_nOldPos );
	}

	virtual void Redo()
	{
		m_pPage->SetPixelForHead( m_nNewPos );
	}

private:
	int						m_nOldPos;
	int						m_nNewPos;
	CClipEditorBasePage		*m_pPage;
};

class CUndoJumpToTime : public CUndoElement
{
	typedef CUndoElement BaseClass;

public:
	CUndoJumpToTime( CClipEditorBasePage *page, DmeTime_t oldTime, DmeTime_t newTime, int nOldHeadPosition = INT_MIN, int nNewHeadPosition = INT_MIN ) :
		BaseClass( "Change Head Time" ),
		m_pPage( page ), m_OldTime( oldTime ), m_NewTime( newTime ), m_nOldHeadPos( nOldHeadPosition ), m_nNewHeadPos( nNewHeadPosition )
	{
	}

	virtual void Undo()
	{
		m_pPage->SetHeadTime( m_OldTime );
		if ( m_nOldHeadPos == INT_MIN && m_nNewHeadPos == INT_MIN )
			return;
		m_pPage->SetPixelForHead( m_nOldHeadPos );
	}

	virtual void Redo()
	{
		m_pPage->SetHeadTime( m_NewTime );
		if ( m_nOldHeadPos == INT_MIN && m_nNewHeadPos == INT_MIN )
			return;
		m_pPage->SetPixelForHead( m_nNewHeadPos );
	}

private:
	DmeTime_t				m_OldTime;
	DmeTime_t				m_NewTime;
	int						m_nOldHeadPos;
	int						m_nNewHeadPos;
	CClipEditorBasePage		*m_pPage;
};


#endif // BXCLIPEDITORBASEPAGE_H
