//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =====//
//
// Purpose: Core Movie Maker UI API
//
//===========================================================================//

#ifndef MOVIEMAKER_H
#define MOVIEMAKER_H

#ifdef _WIN32
#pragma once
#endif

#include "vgui/KeyCode.h"
#include "toolutils/basetoolsystem.h"
#include "toolutils/toolfilemenubutton.h"
#include "toolutils/toolwindowfactory.h"
#include "vgui_controls/perforcefilelistframe.h"
#include "movieobjects/dmetimeselection.h"
#include "dme_controls/inotifyui.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "datamodel/dmehandle.h"
#include "movieobjects/idmeusersettingschangedlistener.h"
#include "view_shared.h"
#include "tier3/tier3.h"

#define DEFAULT_SEQUENCE_DURATION	 DmeTime_t( 5.0f )

//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class IMaterial;
class ITexture;
class CDmeClip;
class CDmeSoundClip;
class CDmeFilmClip;
class CDmeTrack;
class CDmeTrackGroup;
class CClipScrubber;
class CDmeEditorTypeDictionary;
class IPhysicsSurfaceProps;
class IMatSystemSurface;
class IAvi;
class ITextureManager;
class CDmePanel;
class IMovieMaker;
class CFileListManager;
class CClipBrowserPage;
class CClipEditorStoryboardPage;
class CClipEditorTimelinePage;
class CToolViewportPage;
class CToolViewportFullscreenPage;
class CReplayEditorPage;
class CConsolePage;
class CMovieDoc;
class CAnimationSetEditor;
class CDmElement;
class CToolFileMenuBar;
enum HDRType_t;
class CMovieLayoff;
class CPosterLayoff;
enum DmClipboardContext_t;
class CDmeFilmClip;
class CDmeGameModel;
class DmeLog_TimeSelection_t;
class CDmeChannel;
class CSetClipNameDialog;
class CSetProgressiveRefinementDialog;
enum RecordingState_t;
class IPreviewChangedListener;
class CDmeTransformPath;
enum EPreviewChangeType;
class CScriptEditorPage;
class CInfoPage;
class CSoundPickerFrame;
class CGraphEditor;
class CDmeGraphEditorState;
class CComicBookController;
class CAnimationSetControl;
class PropertyDialog;
struct LogPreview_t;
class CDmeEditorType;
class CDmeEditorAttributeInfo;


// These are the unique "chaining" ids which tell the undo system that if this operation is pushed onto the undo stack N times in a row
//   to aggregate all of the operations into a single Undo event
enum
{
	UNDO_CHAIN_MOUSEWHEEL_SCALE_TIMESELECTION = 1,
};

enum RenderTargetType_t
{
	SFM_RTT_DEFAULT			= 0,
	SFM_RTT_FRONT_ND_IMAGE	= 1
};

namespace vgui
{
	class Panel;
	class Menu;
	class ToolWindow;
	class IToolWindowFactory;
};


struct SoundClipTrackInfo_t
{
	SoundClipTrackInfo_t( CDmeSoundClip *pSoundClip, CDmeTrack *pTrack = NULL, CDmeTrackGroup *pTrackGroup = NULL, CDmeFilmClip *pFilmClip = NULL )
		: m_pSoundClip( pSoundClip ), m_pTrack( pTrack ), m_pTrackGroup( pTrackGroup ), m_pFilmClip( pFilmClip )
	{
	}

	CDmeSoundClip	*m_pSoundClip;
	CDmeTrack		*m_pTrack;
	CDmeTrackGroup	*m_pTrackGroup;
	CDmeFilmClip	*m_pFilmClip;
};


//-----------------------------------------------------------------------------
// sfm file formats
//-----------------------------------------------------------------------------
#define SFM_SESSION_FILE_FORMAT	"sfm_session"
#define TRACKGROUP_FILE_FORMAT	"sfm_trackgroup"


//-----------------------------------------------------------------------------
// Enumeration of operation dialog ids
//-----------------------------------------------------------------------------
enum
{
	OPERATION_DIALOG_ID_ERROR_DISPLAY = OPERATION_DIALOG_STANDARD_ID_MAX+1,
	OPERATION_DIALOG_ID_FILE_RENAME_PREVIEW,
	OPERATION_DIALOG_ID_FILE_DELETE_PREVIEW,
};


//-----------------------------------------------------------------------------
// Action menu types
//-----------------------------------------------------------------------------
enum ActionMenuType_t
{
	ACTION_MENU_CLIP = 0,
};

enum SelectionType_t
{
	SELECT_BROWSER = 0,
	SELECT_MOVIE,

	// Must be last
	NUM_SELECTION_TYPES
};


// Additional flags for INotifyUI
enum
{
	NOTIFY_SOURCE_TIMELINE = NOTIFY_SOURCE_FIRST_APPLICATION_SOURCE,
};

enum TransientHintPriority_t
{
	TH_PRIORITY_UNKNOWN = 0,
	TH_PRIORITY_LOW,
	TH_PRIORITY_HIGH,
};

DEFINE_SOURCE_UNDO_SCOPE_GUARD( Timeline, NOTIFY_SOURCE_TIMELINE );
DEFINE_SOURCE_NOTIFY_SCOPE_GUARD( Timeline, NOTIFY_SOURCE_TIMELINE );

//-----------------------------------------------------------------------------
// The Main IFM Tool class
//-----------------------------------------------------------------------------
class CIFMTool : public CBaseToolSystem, public IFileMenuCallbacks, public IDmNotify, public IElementPropertiesChoices, public IDmeUserSettingsChangedListener
{
	DECLARE_CLASS_SIMPLE( CIFMTool, CBaseToolSystem );

public:
	CIFMTool( const char *panelName );

	// Inherited from vgui::Panel
	virtual void	OnCommand( const char *cmd );
	virtual void	OnMousePressed( vgui::MouseCode code );
	virtual void	ApplySchemeSettings( vgui::IScheme *pScheme );

	// Inherited from IToolSystem
	virtual const char *GetToolName() { return "Source Filmmaker"; }
	virtual bool	Init( );
    virtual void	Shutdown();
	virtual bool	CanQuit( const char *pExitMsg ); 
    virtual void	PostToolMessage( HTOOLHANDLE hEntity, KeyValues *message );
	virtual void	Think( bool finalTick );
	virtual void	ClientLevelInitPostEntity();
	virtual void	ClientLevelShutdownPreEntity();
	virtual void	ServerFrameUpdatePreEntityThink();
	virtual void	ServerPreSetupVisibility();
	virtual void	ClientPreRender() {}
	virtual void	ClientPostRender();
	virtual void	AdjustEngineViewport( int& x, int& y, int& width, int& height );
	virtual bool	SetupEngineView( Vector &origin, QAngle &angles, float &fov );
	virtual bool	SetupAudioState( AudioState_t &audioState );
	virtual bool	ShouldGameRenderView();
	virtual bool	ShouldGamePlaySounds();
	virtual bool	IsThirdPersonCamera();
	virtual bool	IsToolRecording();
	virtual IMaterialProxy *LookupProxy( const char *proxyName );

	virtual	bool	GetSoundSpatialization( int iUserData, int guid, SpatializationInfo_t& info );
	virtual void	RenderFrameBegin();
	virtual void	RenderFrameEnd();
	virtual void	VGui_PreRender( int paintMode );
	virtual void	VGui_PostRender( int paintMode ) {}
	virtual void	VGui_PreSimulate();
	virtual void	VGui_PostSimulate();

	// MOVIE VIEW STUFF
	virtual void			OnOptions();
	virtual CClipBrowserPage				*GetClipBrowser();
	virtual CClipEditorStoryboardPage		*GetStoryboardPage();
	virtual CClipEditorTimelinePage			*GetTimelinePage();
	virtual const CClipEditorTimelinePage	*GetTimelinePage() const;

	CDmeTimeSelection						*GetTimeSelection();
	const CDmeTimeSelection					*GetTimeSelection() const;
	CDmeGraphEditorState					*GetGraphEditorState();
	CGraphEditor							*GetGraphEditor();

	virtual CToolViewportPage				*GetViewport();
	virtual CDmePanel						*GetProperties();
	virtual CFileListManager				*GetFileManager();
	virtual CConsolePage					*GetConsole();
	virtual CScriptEditorPage				*GetScriptEditor();
	virtual CAnimationSetEditor				*GetAnimationSetEditor();
	virtual CInfoPage						*GetInfoPage();

	CAnimationSetControl					*GetAnimationSetController();

	
	virtual void 							ShowElementInProperties( CDmElement *element, bool bringToFront = true );
	// Creates an action menu
	virtual vgui::Menu						*CreateActionMenu( ActionMenuType_t type, SelectionType_t selectionType, vgui::Panel *pParent );
	CMovieDoc								*GetDocument();

	// Settings
	template< class T > const T&			GetSettings( const char *pSettingName ) const;
	template< class E > E*					GetSettingsElement( const char *pSettingName ) const;
	virtual void							SetupUISettings();
	virtual void							FixUISettingsInDocument();

	virtual	void							RefreshProperties( bool bValuesOnly = false );
	virtual	void							RefreshFileManager();

	virtual void							OnSetActive( int selectionType );

	// IDmNotify
	virtual void NotifyDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags );

	// IElementPropertiesChoices
	virtual bool GetBoolChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, const char *pChoiceStrings[2] );
	virtual bool GetIntChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, IntChoiceList_t &list );
	virtual bool GetStringChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, StringChoiceList_t &list );
	virtual bool GetElementChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, ElementChoiceList_t &list );
	virtual const char *GetElementChoiceString( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, CDmElement *pValue );

	// Inherited from IFileMenuCallbacks
	virtual int		GetFileMenuItemsEnabled( );
	virtual void	AddRecentFilesToMenu( vgui::Menu *menu );
	virtual bool	GetPerforceFileName( char *pFileName, int nMaxLen );

	// Inherited from CBaseToolSystem
	virtual vgui::HScheme GetToolScheme();
	virtual vgui::MenuBar *CreateMenuBar(CBaseToolSystem *pParent );
	virtual void UpdateMenu( vgui::Menu *menu );
	virtual vgui::Panel *CreateStatusBar( vgui::Panel *pParent );
	virtual const char *GetRegistryName() { return "IFM"; }
	virtual const char *GetBindingsContextFile() { return "cfg/InteractiveFilmMakerTools.kb"; }
	virtual vgui::Menu *CreateActionMenu( vgui::Panel *pParent );
	virtual void OnToolActivate();
	virtual void OnToolDeactivate();
	virtual bool TrapKey( ButtonCode_t key, bool down );
	virtual void SetupFileOpenDialog( vgui::FileOpenDialog *pDialog, bool bOpenFile, const char *pFileFormat, KeyValues *pContextKeyValues );
	virtual bool OnReadFileFromDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues );
	virtual bool OnWriteFileToDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues );
	virtual void OnFileOperationCompleted( const char *pFileType, bool bWroteFile, vgui::FileOpenStateMachine::CompletionState_t state, KeyValues *pContextKeyValues );

public:
	// Other public methods
	void	AddDocumentChangedListener( vgui::Panel *panel );
	void	LoadKeyBindings();
	void	SetDirty( bool dirty );
	void	Record();
	void	ClearToBlack();
	void	CopyFinalResultToLDRResult();
	void	CopyFeatheredPosterResultToPaddedTemp();
	void	BeginRenderingSample( int nSample );
	void	BeginRenderingSample( int nSample, int x, int y, int nWidth, int nHeight, float fTonemapScale, RenderTargetType_t rtType = SFM_RTT_DEFAULT );
	void	ResolveSamples( int nSample, DmeTime_t frametime, int x, int y, int nWidth, int nHeight, bool bShowUser, bool bComposeFloatFrame, bool bFeather, float flBloomScale, float flBloomWidth );
	void	ComputeAmbientOcclusion( int x, int y, int nWidth, int nHeight, float fNoiseOffset, CViewSetup view, float flBias, float flStrength, float flRadius, bool bShowAmbientOcclusion, int nAOMode );
	void	CompositeGlowSubrect( Rect_t effectRect, Rect_t totalRect, float flBloomScale, float flBloomWidth );
	void	EndRendering();
	void	PushFinalResult();
	void	PopFinalResult();
	void	PushHDRResult();
	void	PopHDRResult();
	void	PushLDRResult();
	void	PopLDRResult();
	void	PushPaddedTempTexture();
	void	PopPaddedTempTexture();
	bool	IsEngineWindowVisible();
	HDRType_t	GetHDRMode();
	IMaterial *GetPreviewMaterial();
	IMaterial *GetThumbnailMaterial();
	ITexture *GetTempTexture();
	ITexture *GetBlurTexture();
	ITexture *GetPaddedTempTexture();
	ITexture *GetLDRResultTexture();
	ITexture *GetAccumSampleTexture();
	void	GetPreviewSize( int *w, int *h ) const;
	void	GetLayoffSize( int *w, int *h )	const;
	void	GetGuardbandSize( int *w, int *h )	const;
	void	ShowHintInStatusBar( const char *txt );
	void	ShowTransientHintInStatusBar( TransientHintPriority_t priority, const char *txt );

 	vgui::Panel *GetRootPanel();

	bool		LoadDocument( const char *docname );
	void		CreateNewMovie( const char *docname );
	void		SetDocumentFilename( const char *docname );
	void		PerformNew();

	void		OpenFileFromHistory( int slot, const char *pCommand );
	void		OpenSpecificFile( const char *pFileName, const char *pFileFormat );

	void		SaveToFile( const char *pFileName, const char *pFileType, int nFlags, KeyValues *pKeyValues = NULL );

	bool		HasDocument();

	void		ToggleForceToolCamera();

	void		UpdateTitle( bool dirty );

	void		OnDocumentChanged( CMovieDoc *newDoc );

	void		SetToolName( const char *name );
	void		SetFileName( const char *filename, bool dirty );

	static void	PlaceContextMenu( vgui::Panel *pParent, vgui::Menu *pMenu, vgui::Panel *pRelativeTo = NULL );

	// Export menu
	MESSAGE_FUNC( OnLayoff, "OnLayoff" );
	MESSAGE_FUNC( OnLayoffPoster, "OnLayoffPoster" );
	MESSAGE_FUNC_PARAMS( OnSetClipName, "SetClipName", kv );
	void PerformLayoff();
	void PerformLayoffPoster();
	MESSAGE_FUNC( OnLayoffMovie, "LayoffMovie" );

	void WarnIfFileShouldntBeEdited();

	MESSAGE_FUNC( OnPublish, "OnPublish" );

	MESSAGE_FUNC( OnLoadMap, "OnLoadMap" );

	MESSAGE_FUNC_PARAMS( OnExportToFCPXML, "ExportToFCPXML", params );
	MESSAGE_FUNC_PARAMS( OnMuteAndCopyToSequence, "MuteAndCopyToSequence", params );

	MESSAGE_FUNC( OnSetProgressiveRefinementDialog, "OnSetProgressiveRefinementDialog" );

	bool	OnExportFCPXMLToDisk( const char *pFileName, KeyValues *pContextKeyValues );

	void	OnSnapToVideoSize( int nVideoHeight, int nVideoWidth );

	//void	EnableTimeSelectionMode( bool state );
	bool	IsTimeSelectionModeEnabled();
	void	SetTransformBeingDragged( bool state );
	bool	IsTransformBeingDragged() const;

	void	SetRecordingState( RecordingState_t state );
	RecordingState_t GetRecordingState() const;

	enum
	{
		MODE_UNKNOWN = 0,
		MODE_ATTACHED,  // Time selection is attached/relative to head position
		MODE_DETACHED,      // Time selection is absolute/detached from head
	};

	void	SetTimeSelectionModeType( int modeType );
	int		GetTimeSelectionModeType();
	void	GetActiveTimeSelectionParams( DmeLog_TimeSelection_t& params ) const;

	int		GetDashedTextureId() { return m_nDashedTextureId; }

	void	SetCachedWorldToScreenMatrix( const VMatrix& worldToScreen );
	const VMatrix& GetCachedWorldToScreenMatrix() const;

	void	AddPreviewChangedListener( IPreviewChangedListener *pListener );
	void	RemovePreviewChangedListener( IPreviewChangedListener *pListener );
	void	FirePreviewChangedListeners( EPreviewChangeType eChangeType, char const *pchFormat, ... );

	void	CompleteModificationLayer();
	void	CancelModificationLayer();

	void	EnableAutoKeyBookmarksMode( bool bEnable );
	bool	IsAutoKeyBookmarksModeEnabled() const;

	void	PreModificationLayerFinished();
	void	OnLayerRecordingFinished();

	CSoundPickerFrame *GetSoundPickerFrame( Panel *messageTarget, bool bAllowMultiSelect );

	// ComicCreator induced stuff
	bool GetDrawingOfPathSettingsInViewport( bool *showTransformLabels, 
		bool *showTransormLocators,
		bool *showTransformPath,
		bool *showPathBumpers,
		bool *showBookmarks );
	bool SetDrawingOfPathSettingsInViewport( bool showTransformLabels, 
		bool showTransormLocators,
		bool showTransformPath,
		bool showPathBumpers,
		bool showBookmarks );	
	RecordingState_t GetRecordModeFromAnimationSetEditor();
	void SetRecordModeInAnimationSetEditor( RecordingState_t newState );
	bool GetEnableModificationLayer();
	void SetEnableModificationLayer( bool newValue);

	void SelectAllTime();
	void CreateHardTimeSelectionInAnimSetOverlay(DmeTime_t aTime, float aTimeDelta );

	KEYBINDING_FUNC( undo, KEY_Z, vgui::MODIFIER_CONTROL, OnUndo, "#undo_help", 0 );
	KEYBINDING_FUNC( redo, KEY_Z, vgui::MODIFIER_CONTROL | vgui::MODIFIER_SHIFT, OnRedo, "#redo_help", 0 );

private:
	virtual void OnModeChanged();

	void	AutoKeyBookmarks();

	void	PostMessageToActiveTool( const char *msg, float flDelay = 0.0f );
	void	PostMessageToActiveTool( KeyValues *pKeyValues, float flDelay = 0.0f );
	void	ShowTools( bool state );

	void	InitEditorTypes();

	CDmeEditorType *AddEditorType( const char *pElementType );
	CDmeEditorAttributeInfo *AddEditorAttributeInfo( CDmeEditorType *pEditorType, const char *pInfoName, const char *pAttributeName, const char *pWidgetName, const char *pTextType );


	void InitSceneImageProcessing();
	void ShutdownSceneImageProcessing();
	void DrawResolvingQuad( int nWidth, int nHeight );
	void DrawResolvingQuad( int nWidth0, int nHeight0, float fX1, float fY1, float fWidth1, float fHeight1 );
	void DrawResolvingQuad( int nWidth, int nHeight, CViewSetup view );
	void DrawResolvingQuadInset( int nWidth, int nHeight, int nInsetW, int nInsetH );
	void DrawResolvingQuadInset( int nWidth0, int nHeight0, int nWidth1, int nHeight1, int nInsetW0, int nInsetH0, int nInsetW1, int nInsetH1 );

	virtual const char *GetLogoTextureName();

	MESSAGE_FUNC( OnNew, "OnNew" );
	MESSAGE_FUNC( OnOpen, "OnOpen" );
	MESSAGE_FUNC( OnSave, "OnSave" );
	MESSAGE_FUNC( OnSaveAs, "OnSaveAs" );
	MESSAGE_FUNC( OnClose, "OnClose" );
	MESSAGE_FUNC( OnProperties, "OnProperties" );
	MESSAGE_FUNC( OnCloseNoSave, "OnCloseNoSave" );
	MESSAGE_FUNC( OnExit, "OnExit" );
	MESSAGE_FUNC( OnMarkNotDirty, "OnMarkNotDirty" );
	MESSAGE_FUNC( OnShowHelp, "OnHelp" );

	MESSAGE_FUNC( OnImportRenderSettings, "ImportRenderSettings" );
	MESSAGE_FUNC( OnImportMovieSettings,  "ImportMovieSettings" );
	MESSAGE_FUNC( OnExportRenderSettings, "ExportRenderSettings" );
	MESSAGE_FUNC( OnExportMovieSettings,  "ExportMovieSettings" );

	MESSAGE_FUNC_CHARPTR( OnToggleToolWindow, "OnToggleToolWindow", name );

	MESSAGE_FUNC( OnDefaultLayout, "OnDefaultLayout" );

	void	OnDescribeUndo();
	void	PlayUndoDenySound();
	void	BringConsoleToFront();

	MESSAGE_FUNC_PARAMS( DocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC_PARAMS( OnUserSettingsChanged, "OnUserSettingsChanged", message );

	MESSAGE_FUNC_INT( OnCutSelectedClips, "CutSelectedClips", selectionType );
	MESSAGE_FUNC_INT( OnCopySelectedClips, "CopySelectedClips", selectionType );
	MESSAGE_FUNC_INT( OnDeleteSelectedClips, "DeleteSelectedClips", selectionType );
	MESSAGE_FUNC_INT( OnResetOffsetAndScale, "ResetOffsetAndScale", selectionType );
	MESSAGE_FUNC_INT( OnBakeTimeScale, "BakeTimeScale", selectionType );
	MESSAGE_FUNC_PARAMS( OnMuteSelectedClips, "MuteSelectedClips", kv );
	MESSAGE_FUNC_PARAMS( OnShowWaveFormSelectedClips, "ShowWaveFormSelectedClips", kv );
	MESSAGE_FUNC( OnCut, "OnCut" );
	MESSAGE_FUNC( OnCopy, "OnCopy" );
	MESSAGE_FUNC( OnPaste, "OnPaste" );
	MESSAGE_FUNC( OnPasteReference, "OnPasteReference" );
	MESSAGE_FUNC( OnPasteInsert, "OnPasteInsert" );
	MESSAGE_FUNC( OnEditDelete, "OnEditDelete" );
	MESSAGE_FUNC( OnDescribeClipboard, "OnDescribeClipboard" );

	KEYBINDING_FUNC( timedisplay, KEY_T, vgui::MODIFIER_CONTROL, OnToggleTimeDisplayMode, "#timedisplay_help", 0 );

	KEYBINDING_FUNC( toggleplay, KEY_SPACE, 0, OnKBTogglePlay, "#toggleplay_help", 0 );
	KEYBINDING_FUNC( toggledir, KEY_SPACE, vgui::MODIFIER_CONTROL, OnKBToggleDir, "#toggledir_help", 0 );

	KEYBINDING_FUNC( playfaster, KEY_PERIOD, 0, OnPlayFaster, "#playfaster_help", 0 );
	KEYBINDING_FUNC( playreversefaster, KEY_COMMA, 0, OnPlayReverseFaster, "#playreversefaster_help", 0 );
	KEYBINDING_FUNC( playslower, KEY_PERIOD, vgui::MODIFIER_CONTROL, OnPlaySlower, "#playslower_help", 0 );
	KEYBINDING_FUNC( playreverseslower, KEY_COMMA, vgui::MODIFIER_CONTROL, OnPlayReverseSlower, "#playreverseslower_help", 0 );

	// Since OnOpen is already declared, use the NODECLARE version
	KEYBINDING_FUNC_NODECLARE( file_open, KEY_O, vgui::MODIFIER_CONTROL, OnOpen, "#file_open_help", 0 );
	KEYBINDING_FUNC_NODECLARE( file_new, KEY_N, vgui::MODIFIER_CONTROL, OnNew, "#file_new_help", 0 );
	KEYBINDING_FUNC_NODECLARE( file_save, KEY_S, vgui::MODIFIER_CONTROL, OnSave, "#file_save_help", 0 );

	KEYBINDING_FUNC_NODECLARE( file_load_map, KEY_L, vgui::MODIFIER_CONTROL, OnLoadMap, "#file_load_map_help", 0 );
	KEYBINDING_FUNC_NODECLARE( file_layoff, KEY_M, vgui::MODIFIER_CONTROL, OnLayoff, "#file_layoff_help", 0 );

	KEYBINDING_FUNC_NODECLARE( edit_cut, KEY_X, vgui::MODIFIER_CONTROL, OnCut, "#edit_cut_help", 0 );
	KEYBINDING_FUNC_NODECLARE( edit_copy, KEY_C, vgui::MODIFIER_CONTROL, OnCopy, "#edit_copy_help", 0 );
	KEYBINDING_FUNC_NODECLARE( edit_paste, KEY_V, vgui::MODIFIER_CONTROL, OnPaste, "#edit_paste_help", 0 );

	KEYBINDING_FUNC_NODECLARE( edit_pastereference, KEY_V, vgui::MODIFIER_SHIFT, OnPasteReference, "#edit_pastereference_help", 0 );
	KEYBINDING_FUNC_NODECLARE( edit_delete, KEY_DELETE, 0, OnEditDelete, "#edit_delete_help", 0 );

	KEYBINDING_FUNC_NODECLARE( edit_properties, KEY_ENTER, vgui::MODIFIER_ALT, OnProperties, "#edit_properties_help", 0 );

	KEYBINDING_FUNC( presentmovie, KEY_ENTER, vgui::MODIFIER_CONTROL, OnPresentMovie, "#presentmovie_help", 0 );

	KEYBINDING_FUNC_NODECLARE( ifm_help, KEY_F1, 0, OnShowHelp, "#ifm_help_help", 0 );

	// Timeline commands which are available everywhere
	KEYBINDING_FUNC( ts_toggledrawpoints,	KEY_P, 0,								OnTSToggleDrawPoints,	"#toggledrawpoints_help", 0 );
	KEYBINDING_FUNC( ts_center,				KEY_C, 0,								OnTSCenter,				"#ts_center_help", 0 );
	KEYBINDING_FUNC( ts_toggle_anim_playback,	KEY_TAB,	0,						OnTSToggleAnimPlayback,	"#ts_toggle_anim_playback", 0 );
	KEYBINDING_FUNC( ts_toggle_graph_editor,	KEY_TAB,	vgui::MODIFIER_CONTROL,	OnTSToggleGraphEditor,	"#ts_toggle_graph_editor", 0 );


	KEYBINDING_FUNC( cliptop,     KEY_UP,   0, OnKBClipTop,     "#cliptop_help", 0 );
	KEYBINDING_FUNC( nextcliptop, KEY_DOWN, 0, OnKBNextClipTop, "#nextcliptop_help", 0 );
	KEYBINDING_FUNC( prevframe, KEY_LEFT,  0, OnKBPrevFrame, "#prevframe_help", 0 );
	KEYBINDING_FUNC( nextframe, KEY_RIGHT, 0, OnKBNextFrame, "#nextframe_help", 0 );
	KEYBINDING_FUNC( prevhalfsecond, KEY_LEFT,  vgui::MODIFIER_CONTROL, OnKBPrevHalfSecond, "#prevhalfsecond_help", 0 );
	KEYBINDING_FUNC( nexthalfsecond, KEY_RIGHT, vgui::MODIFIER_CONTROL, OnKBNextHalfSecond, "#nexthalfsecond_help", 0 );
	KEYBINDING_FUNC( sequencetop,    KEY_HOME, 0, OnKBSequenceTop,    "#sequencetop_help", 0 );
	KEYBINDING_FUNC( sequencebottom, KEY_END,  0, OnKBSequenceBottom, "#sequencebottom_help", 0 );
	KEYBINDING_ADDBINDING( sequencetop,    KEY_UP,   vgui::MODIFIER_SHIFT );
	KEYBINDING_ADDBINDING( sequencebottom, KEY_DOWN, vgui::MODIFIER_SHIFT );
	KEYBINDING_FUNC( prevedit, KEY_UP,   vgui::MODIFIER_CONTROL, OnKBPrevEdit, "#prevedit_help", 0 );
	KEYBINDING_FUNC( nextedit, KEY_DOWN, vgui::MODIFIER_CONTROL, OnKBNextEdit, "#nextedit_help", 0 );

	KEYBINDING_FUNC( prev_bookmark,			KEY_LEFT,	vgui::MODIFIER_ALT | vgui::MODIFIER_CONTROL,	OnKBPrevBookmark,		"#prev_bookmark",		0 );
	KEYBINDING_FUNC( next_bookmark,			KEY_RIGHT,	vgui::MODIFIER_ALT | vgui::MODIFIER_CONTROL,	OnKBNextBookmark,		"#next_bookmark",		0 );
	KEYBINDING_FUNC( scrub_prev_bookmark,	KEY_LBRACKET,	0,											OnKBScrubPrevBookmark,	"#scrub_prev_bookmark",		0 );
	KEYBINDING_FUNC( scrub_next_bookmark,	KEY_RBRACKET,	0,											OnKBScrubNextBookmark,	"#scrub_next_bookmark",		0 );

	KEYBINDING_FUNC( scrub_prev_half_bookmark,	KEY_LBRACKET,	vgui::MODIFIER_ALT ,					OnKBScrubPrevHalfBookmark,	"#scrub_prev_half_bookmark",		0 );
	KEYBINDING_FUNC( scrub_next_half_bookmark,	KEY_RBRACKET,	vgui::MODIFIER_ALT ,					OnKBScrubNextHalfBookmark,	"#scrub_next_half_bookmark",		0 );

	KEYBINDING_FUNC( prev_work_camera,	KEY_PAGEUP,		0,					OnKBPreviousWorkCamera,	"#prev_work_camera",		0 );
	KEYBINDING_FUNC( next_work_camera,	KEY_PAGEDOWN,	0,					OnKBNextWorkCamera,		"#next_work_camera",		0 );

	void	ReflectMessageToAnimSetOverlay( const char *msg );

	void	DestroyToolContainers( bool destroyTools );

	// Methods related to the clip action menu
	MESSAGE_FUNC_PARAMS( OnShowInProperties, "ShowInProperties", params );
	MESSAGE_FUNC_PARAMS( OnSetClipColor, "OnSetClipColor", params );
	MESSAGE_FUNC_PARAMS( OnSetClipNameDialog, "OnSetClipNameDialog", params );
	MESSAGE_FUNC_PARAMS( OnSetClipTextDialog, "OnSetClipTextDialog", params );
	MESSAGE_FUNC_PARAMS( OnSetClipOverlayAlphaDialog, "OnSetClipOverlayAlphaDialog", params );
	MESSAGE_FUNC_PARAMS( OnSetFadeTimesDialog, "OnSetFadeTimesDialog", params );
	MESSAGE_FUNC_PARAMS( OnShowTrimHandlesDialog, "OnShowTrimHandlesDialog", params );
	MESSAGE_FUNC_PARAMS( OnRemoveOrphanedChannelsClips, "OnRemoveOrphanedChannelsClips", params );
	MESSAGE_FUNC_PARAMS( OnRemoveRedundantKeysInLogs, "OnRemoveRedundantKeysInLogs", params );
	MESSAGE_FUNC_PARAMS( OnSetClipOverlay, "AssetSelected", params );
	MESSAGE_FUNC_PARAMS( OnSetClipOverlayDialog, "OnSetClipOverlayDialog", params );
	MESSAGE_FUNC_PARAMS( OnColorPickerPicked, "ColorPickerPicked", params );
	MESSAGE_FUNC_PARAMS( OnSoundSelected, "SoundSelected", params );
	MESSAGE_FUNC_PARAMS( OnChangeCamera, "DmeSelected", params );
	MESSAGE_FUNC_PARAMS( OnChangeCameraDialog, "ChangeCameraDialog", params );
	MESSAGE_FUNC_PARAMS( OnSetTimeScaleDialog, "SetTimeScaleDialog", params );
	MESSAGE_FUNC_PARAMS( OnChangeSoundDialog, "ChangeSoundDialog", params );
	MESSAGE_FUNC_INT( OnPlaySelectedSound, "PlaySelectedSound", selectionType );
	MESSAGE_FUNC_PARAMS( OnInputCompleted, "InputCompleted", params );
	MESSAGE_FUNC_PARAMS( OnSetVolumeSelectedClips, "SetVolumeSelectedClips", params );
	MESSAGE_FUNC_PARAMS( OnMoveTrackGroupsToNewFile, "OnMoveTrackGroupsToNewFile", params );
	MESSAGE_FUNC_PARAMS( OnUnloadTrackGroups, "OnUnloadTrackGroups", params );
	MESSAGE_FUNC_PARAMS( OnLoadTrackGroups, "OnLoadTrackGroups", params );
	MESSAGE_FUNC_PARAMS( OnExtractPhonemes, "ExtractPhonemes", params );
	MESSAGE_FUNC( OnRebuildBitmaps, "RebuildBitmaps" );

	// Called by the DmePanel when something changes
	MESSAGE_FUNC_PARAMS( OnDmeElementChanged, "DmeElementChanged", params );

	bool CollectSounds( CUtlVector< SoundClipTrackInfo_t > &sounds, KeyValues *pContextKeyValues );
	bool WriteFCPXMLFile( const char *pFileName, CUtlVector< SoundClipTrackInfo_t > &sounds );

private:
	enum InputOperation_t
	{
		INPUT_OPERATION_SET_CLIP_TEXT = 0,
		INPUT_OPERATION_SET_CLIP_OVERLAY_ALPHA,
		INPUT_OPERATION_SET_FADE_TIMES,
		INPUT_OPERATION_SET_TIME_SCALE,
		INPUT_OPERATION_TRIM_HANDLES,
		INPUT_OPERATION_SET_VOLUME,
	};

	CToolFileMenuBar			*m_pMenuBar;
	Panel						*m_pStatusBar;
	CMovieDoc					*m_pDoc;
	CUtlVector< vgui::PHandle >	m_ChangeListeners;
	DmClipboardContext_t		m_hClipboardContext;

	bool						m_bInLevel;
	bool						m_bToggleArmed;
	bool						m_bCreatedInitialDoc;
	CToolWindowFactory< vgui::ToolWindow >	m_ToolWindowFactory;

	HDRType_t					m_HDRMode;							// Rendering controls

	int							m_nRenderWidth;						//
	int							m_nRenderHeight;					//
	int							m_nLayoffWidth;						// Rendering dimensions
	int							m_nLayoffHeight;					//
	int							m_nGuardBandWidth;					//
	int							m_nGuardBandHeight;					//
	int							m_nHalfGuardBandWidth;				//
	int							m_nHalfGuardBandHeight;				//

	CTextureReference			m_AccumBuffSample;					//
	CTextureReference			m_AccumBuffPingPong[2];				//
	int							m_nCurrentPingPong;					//
	CMaterialReference			m_FourSampleResolveMatRef;			// Buffers and materials for ping-pong accumulation buffer
	CMaterialReference			m_ThumbnailMatRef;					//
	CMaterialReference			m_LinearToGammaBltMatRef;			//
	CMaterialReference			m_BltMatRef;						//
	CMaterialReference			m_LinearToGammaPPMatRef[2];			//

	CTextureReference			m_AccumBuffHalfSize0;				//
	CTextureReference			m_AccumBuffHalfSize1;				//
	int							m_nHalfRenderWidth;					//
	int							m_nHalfRenderHeight;				//
	CMaterialReference			m_DownsampleMatRef;					//
	CMaterialReference			m_BlurXMatRef;						//
	CMaterialReference			m_BlurYMatRef;						// Buffers and materials for HDR image processing
	CMaterialReference			m_CombineIntegerMatRef;				//
	CMaterialReference			m_CombineLinearFloatMatRef;			//
	CMaterialReference			m_PosterGlowMatRef;					//

	CTextureReference			m_FrontNDBuffer;					// Buffer for ambient occlusion
	CMaterialReference			m_AmbientOcclusionMatRef;			// Material reference for ambient occlusion
	CMaterialReference			m_AOBlurMatRef;						// Material reference for ambient occlusion blur

	CTextureReference			m_PaddedTempTexture;				// LDR temp used for Screen Space AO (includes guard band)
	CTextureReference			m_LayoffResult;						// Final frame (output resolution (720p))
	CTextureReference			m_TempTexture;						// LDR temp used for post effects like HSL film grain (output resolution (720p))
	CTextureReference			m_BlurTexture;						// LDR blur used for engine post effects (output resolution (720p))
	CTextureReference			m_LDRResult;						// 8888 final result read into memory for writing to disk (output resolution (720p))
		
	int							m_nDashedTextureId;

	bool						m_bAutoKeyBookmarksModeEnabled : 1;
	bool						m_bTransformBeingDragged : 1;
	bool						m_bRenderingOffscreenSamples : 1;
	bool						m_bPlaybackHeadFixed;
	CUtlDict< CToolMenuButton *, unsigned short > m_IFMMenus;

	// MOVIE VIEW STUFF
	// The tools
	CAnimationSetControl								*m_pAnimationSetController;

	vgui::DHANDLE< CClipEditorStoryboardPage >			m_hStoryboard;
	vgui::DHANDLE< CClipEditorTimelinePage >			m_hTimeline;
public:
	vgui::DHANDLE< CToolViewportPage >					m_hViewport;
private:
	vgui::DHANDLE< CClipBrowserPage >					m_hBrowser;
	vgui::DHANDLE< CDmePanel >							m_hProperties;
	vgui::DHANDLE< CFileListManager>					m_hFileManager;
	vgui::DHANDLE< CConsolePage >						m_hConsole;
	vgui::DHANDLE< CScriptEditorPage >					m_hScriptEditor;
	vgui::DHANDLE< CAnimationSetEditor >				m_hAnimationSetEditor;

	vgui::DHANDLE< CMovieLayoff >						m_hLayoffDialog;
	vgui::DHANDLE< CPosterLayoff >						m_hPosterLayoffDialog;
	vgui::DHANDLE< CSetClipNameDialog >					m_hClipTextInput;
	vgui::DHANDLE< CSetProgressiveRefinementDialog >	m_hSetProgressiveRefinement;
	vgui::DHANDLE< CToolViewportFullscreenPage	>		m_hFullscreenViewport;

	vgui::DHANDLE< CInfoPage >							m_hInfoPage;

	CUtlVector< DmElementHandle_t >						m_toolElements;

	VMatrix												m_CachedWorldToScreenMatrix;
	CUtlVector< IPreviewChangedListener * >				m_PreviewChangedListeners;

	CUtlDict< int, unsigned short >						m_MessageFrameFilter;

	vgui::DHANDLE< CSoundPickerFrame >					m_hSoundPickerFrame;
	vgui::PHandle										m_hSoundPickerActionSignalTarget;

	bool												m_bReplayMode;

	// When hitting ` to toggle between console and another tab, this stores the previous tab
	// TODO:  maybe this should be a feature of CBaseToolSystem (BringConsoleToFront would move there, too)
	vgui::PHandle										m_PreviouslyActiveTool;

	friend class CComicBookController;
};


//-----------------------------------------------------------------------------
// Inlines
//-----------------------------------------------------------------------------
inline CMovieDoc *CIFMTool::GetDocument()
{
	return m_pDoc;
}

template< class T > 
inline const T& CIFMTool::GetSettings( const char *pSettingName ) const
{
	if ( m_pDoc )
		return m_pDoc->GetSettings<T>( pSettingName );

	static T defaultVal;
	CDmAttributeInfo<T>::SetDefaultValue( defaultVal );
	return defaultVal;
}

template< class E > 
inline E* CIFMTool::GetSettingsElement( const char *pSettingName ) const
{
	return m_pDoc ? m_pDoc->GetSettingsElement<E>( pSettingName ) : NULL;
}





//-----------------------------------------------------------------------------
// Singleton interfaces
//-----------------------------------------------------------------------------
extern CDmeEditorTypeDictionary *g_pEditorTypeDict;
extern CIFMTool *g_pMovieMaker;
extern IPhysicsSurfaceProps* physprops;


#endif // MOVIEMAKER_H
