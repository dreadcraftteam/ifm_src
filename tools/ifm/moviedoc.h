//======= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
//===============================================================================

#ifndef MOVIEDOC_H
#define MOVIEDOC_H
#ifdef _WIN32
#pragma once
#endif


#include "vgui_controls/PHandle.h"
#include "vgui_controls/InputDialog.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/CheckButton.h"
#include "dme_controls/inotifyui.h"
#include "datamodel/dmehandle.h"
#include "tier1/UtlString.h"
#include "tier1/UtlRBTree.h"
#include "tier1/UtlDict.h"
#include "tier1/KeyValues.h"
#include "tier1/UtlLinkedList.h"
#include "toolframework/itoolentity.h"
#include "view_shared.h"
#include "color.h"
#include "tier1/utlntree.h"
#include "movieobjects/animsetattributevalue.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmelight.h"
#include "movieobjects/dmelog.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmematerialoverlayfxclip.h"
#include "moviemaker.h"
#include "sfmobjects/sfmsession.h"
#include "dme_controls/inotifyui.h"
#include "videocache/videocachecommands.h"

#include <utility>

#include <windows.h> // for midi code
#undef PostMessage
#undef SendMessage
#undef PropertySheet
#undef MessageBox
#undef ShellExecute
#undef GetCurrentTime
// HACK - need to unify time between the ifm/dmeclip and dmechannel/dmelog
#define TIME_TO_MS( t )			( floor( ( t ) * 1000.0f + 0.5f ) )
#define MS_TO_TIME( ms )		( ( ms ) * 0.001f )

// clip recording pre-roll and post-roll times
#define CLIP_PREROLL_TIME DmeTime_t( 5.0f )
#define CLIP_POSTROLL_TIME DmeTime_t( 5.0f )

#define IFM_SCRATCH_SOUND_DIRECTORY "sfm_scratch"

//-----------------------------------------------------------------------------
// movieobjects
//-----------------------------------------------------------------------------
class CDmeClip;
class CDmeTrack;
class CDmeFilmClip;
class CDmeSoundClip;
class CDmeChannelsClip;
class CDmeCamera;
class CDmeDag;
class CDmeGameModel;
class CDmeChannel;
class CDmeTransform;
class CDmeGameTempEnt;
class CDmeGamePortal;
class CDmeProjectedLight;
struct BGR888_t;
enum DmeClipType_t;
class CDmeParticleSystem;
class CDmeGameParticleSystem;
class CDmeTimeSelection;
class CDmePresetGroupInfo;

//-----------------------------------------------------------------------------
// others
//-----------------------------------------------------------------------------
class CFlexList;
class CBoneList;
class KeyValues;
class CDmePuppet;
class CMovieLayoffProgress;
struct model_t;
struct SpatializationInfo_t;
struct BaseEntityRecordingState_t;
struct BaseAnimatingRecordingState_t;
struct BaseFlexRecordingState_t;
struct CameraRecordingState_t;
struct PortalRecordingState_t;
struct MonitorRecordingState_t;
struct SpriteRecordingState_t;

class CDmElement;

namespace vgui
{
	class Panel;
	class Menu;
}


//-----------------------------------------------------------------------------
// Standard recording track groups
//-----------------------------------------------------------------------------
#define STANDARD_CHANNEL_TRACK_GROUP	"channelTrackGroup"
#define STANDARD_AUDIO_TRACK_GROUP		"audioTrackGroup"
#define STANDARD_EFFECTS_TRACK_GROUP	"effectsTrackGroup"

#define STANDARD_ANIMATIONSET_CHANNELS_TRACK	"animSetEditorChannels"


enum SnapLocationFlags_t
{
	SNAP_NONE			= 0x000,
	SNAP_ZERO			= 0x001,
	SNAP_HEAD			= 0x002,
	SNAP_PARENT			= 0x004,
	SNAP_SELECTED		= 0x008,
	SNAP_FILMCLIPS		= 0x010,
	SNAP_ORIGINAL		= 0x020,
	SNAP_BOOKMARKS		= 0x040,
	SNAP_TIMESELECTION	= 0x080,
	SNAP_FRAME			= 0x100,
};
DEFINE_ENUM_BITWISE_OPERATORS( SnapLocationFlags_t )

enum GameRenderFlags_t
{
	RENDER_GAME_NONE				= 0x00,

	// These are entities
	RENDER_GAME_PLAYERS				= 0x01,
	RENDER_GAME_NPCS				= 0x02,
	RENDER_GAME_OTHER_ENTITIES		= 0x04,

	// These are non-entity-based renderables
	RENDER_GAME_ROPES				= 0x08,
	RENDER_GAME_BEAMS				= 0x10,
	RENDER_GAME_PARTICLE_SYSTEMS	= 0x20,
	RENDER_GAME_WORLD_BRUSHES		= 0x40,
	RENDER_GAME_WORLD_PROPS			= 0x80,
};
DEFINE_ENUM_BITWISE_OPERATORS( GameRenderFlags_t )

enum ToolRenderFlags_t
{
	RENDER_TOOL_NONE				= 0x0,
	RENDER_TOOL_PUPPETS				= 0x1,
	RENDER_TOOL_EFFECTS				= 0x2,
	RENDER_TOOL_PARTICLE_SYSTEMS	= 0x4,
	RENDER_TOOL_LIGHTS				= 0x8,
};
DEFINE_ENUM_BITWISE_OPERATORS( ToolRenderFlags_t )

enum RenderQualityFlags_t
{
	RENDER_QUALITY_NONE						= 0x0,
	RENDER_QUALITY_PROGRESSIVE_REFINEMENT	= 0x1,	// Global toggle, turns everything on or off

	RENDER_QUALITY_MOTION_BLUR				= 0x2,
	RENDER_QUALITY_DEPTH_OF_FIELD			= 0x4,
	RENDER_QUALITY_SUBPIXEL_JITTER			= 0x8,
};
DEFINE_ENUM_BITWISE_OPERATORS( RenderQualityFlags_t )

enum RecordingOptionsFlags_t
{
	RECORD_NONE				= 0x0000,
	RECORD_PLAYERS			= 0x0001,
	RECORD_COMBAT_CHARACTERS= 0x0002,
	RECORD_PROPS			= 0x0004,
	RECORD_MISC_ENTITIES	= 0x0008,
	RECORD_BRUSH_MODELS		= 0x0010,
	RECORD_SPRITES			= 0x0020,
	RECORD_ENTITIES			= 0x003f,
	RECORD_EFFECTS			= 0x0040,
	RECORD_PARTICLE_SYSTEMS	= 0x0080,
	RECORD_CAMERA_POS		= 0x0100,
	RECORD_CAMERA_ROT		= 0x0200,
	RECORD_CAMERA_FOV		= 0x0400,
	RECORD_CAMERA			= 0x070,
	RECORD_SOUNDS			= 0x0800,
	RECORD_NARRATION		= 0x1000,
	RECORD_NARRATION_FROM_START	= 0x2000,
	RECORD_ALL				= 0xffff,
};
DEFINE_ENUM_BITWISE_OPERATORS( RecordingOptionsFlags_t )

enum VideoFileType_t
{
	VIDEO_FILE_TYPE_NONE,
	VIDEO_FILE_TYPE_AVI,
	VIDEO_FILE_TYPE_TGA,
	VIDEO_FILE_TYPE_PFM,
	VIDEO_FILE_TYPE_H264,
};

enum AudioFileType_t
{
	AUDIO_FILE_TYPE_NONE,
	AUDIO_FILE_TYPE_AVI,
	AUDIO_FILE_TYPE_WAV,
};

enum SessionSettingType_t
{
	SESSION_SETTING_RENDER					= 0,
	SESSION_SETTING_POSTER					= 1,
	SESSION_SETTING_MOVIE					= 2,
	SESSION_SETTING_PROGRESSIVE_REFINEMENT	= 3
};

enum TimeDisplayMode_t
{
	TDM_TOTAL_SECONDS,
	TDM_TOTAL_FRAMES,
	TDM_TIMECODE_SECONDS,
	TDM_TIMECODE_FRAMES,
	TDM_LAST,
};

enum MapLoadState_t
{
	MLS_MAP_LOADED,
	MLS_NO_MAP_LOADED,
	MLS_MAP_LOADING,
	MLS_WRONG_MAP_LOADED,
};


struct SoundState_t
{
	SoundState_t() : id( 0 ) {}
	SoundState_t( int guid, CDmeSoundClip* pSubClip, CDmeFilmClip *pParentClip ) : 
		id( guid ), 
		hClip( pSubClip ), 
		hFilmClip( pParentClip )
	{
	}
	SoundState_t( const SoundState_t &that ) :
		id( that.id ), 
		hClip( that.hClip ), 
		hFilmClip( that.hFilmClip )
	{
	}

	SoundState_t &operator=( const SoundState_t &that )
	{
		id = that.id;
		hClip = that.hClip;
		hFilmClip = that.hFilmClip;
		return *this;
	}

	static bool less_id  ( const SoundState_t& a, const SoundState_t& b ) { return a.id < b.id; }
	static bool less_clip( const SoundState_t& a, const SoundState_t& b ) { return ( a.hClip == b.hClip && a.hFilmClip < b.hFilmClip ) || a.hClip < b.hClip; }

	int id;
	CDmeHandle< CDmeSoundClip >	hClip;
	CDmeHandle< CDmeFilmClip >	hFilmClip;
};

struct SFMLightState_t
{
	unsigned int						m_FlashlightHandle;
	CTextureReference					m_FlashlightTexture;
	CDmeHandle< CDmeProjectedLight >	m_hLight;
};


struct DmeEntityLog_t
{
	DmeEntityLog_t( HTOOLHANDLE handle ) :
		hEntity( handle ),
		bTeleported( false ), bNoInterp( false ), m_bViewOverride( false )
	{
	}

	static bool less( DmeEntityLog_t* const& a, DmeEntityLog_t* const& b ) { return a->hEntity < b->hEntity; }

	HTOOLHANDLE					hEntity;

	bool bTeleported;
	bool bNoInterp; //should not interpolate between previous and current position.
	bool m_bViewOverride;
	Vector m_vecOverride;
	QAngle m_qaOverride;
	matrix3x4_t teleportMatrix;

	CDmeHandle< CDmeDag >				hModel;
	CDmeHandle< CDmeCamera >			hCamera;
	CDmeHandle< CDmeCamera >			hMonitor;
	CDmeHandle< CDmeGamePortal >		hPortal;
	CDmeHandle< CDmeDag >				hGroup;
	CDmeHandle< CDmeChannelsClip >		hChannelsClip;
	CDmeHandle< CDmeChannelsClip >		hCameraChannelsClip;
	CDmeHandle< CDmeChannelsClip >		hMonitorChannelsClip;
	CDmeHandle< CDmeAnimationSet >		m_hCameraAnimationSet;
	CDmeHandle< CDmElement >			hKeyValues;
};

struct DmeParticleEmitterLog_t
{
	KeyValues							*m_pKeyValues;
	bool								m_bIsActive;
	DmeTime_t							m_emissionStartTime;
	DmeTime_t							m_emissionTotalTime;
};

struct DmeOldParticleSystemLog_t
{
	CDmeHandle< CDmeParticleSystem >		m_hParticleSystem;
	int										m_nId;
	bool									m_bIsDestroyed;
	CDmeHandle< CDmeChannelsClip >			m_hChannelsClip;
	CDmeHandle< CDmeFloatLog >				m_hSimulationTimeLog;
	CUtlVector< DmeParticleEmitterLog_t >	m_EmitterLogs;
};

struct DmeParticleSystemLog_t
{
	CDmeHandle< CDmeDag >					m_hParticleSystemParent;
	CDmeHandle< CDmeGameParticleSystem >	m_hParticleSystem;
	int										m_nId;
	bool									m_bIsDestroyed;
	CDmeHandle< CDmeChannelsClip >			m_hChannelsClip;
	CDmeHandle< CDmeTimeLog >				m_hSimulationTimeLog;
	CDmeHandle< CDmeBoolLog >				m_hVisibleLog;
	CUtlVector< HTOOLHANDLE >				m_hControlPointObjects;
	CUtlVector< CDmeHandle< CDmeVector3Log > >		m_hControlPointPosLog;
	CUtlVector< CDmeHandle< CDmeQuaternionLog > >	m_hControlPointOrientLog;
};

struct DmeClipParams_t
{
	DmeClipParams_t() :
		start( 0.0f ),
		duration( 0.0f ),
		offset( 0.0f ),
		scale( 0.0f )
	{
		name[ 0 ] = 0;
	}

	DmeClipParams_t( const char *clipname, DmeTime_t st, DmeTime_t du, DmeTime_t of = DmeTime_t( 0 ), float sc = 1.0f ) :
		start( st ),
		duration( du ),
		offset( of ),
		scale( sc )
	{
		Q_strncpy( name, clipname ? clipname : "", sizeof( name ) );
	}

	char	name[ 128 ];

	DmeTime_t	start;
	DmeTime_t	duration;
	DmeTime_t	offset;
	float	scale;
};

struct LayoffState_t
{
	LayoffState_t() :
		m_bIsLayingOff( false ),
		m_bHitFirstLayoffFrame( false ),
		m_bHitLastLayoffFrame( false ),
		m_bIsCreatingCachedVideo( false ),
		m_nNumberOfFramesLayedOff( 0 ),
		m_nCurrentLayoffFrame( -1 ),
		m_pLayoffBuf( NULL ),
		m_fLastLayoffFrameTime( 0.0f ),
		m_fLayoffStartTime( 0.0f ),
		m_nSamplesLayedOff( 0 ),
		m_nTotalSamplesToLayOff( 0 ),
		m_VideoCacheSession( INVALID_VIDEO_HANDLE )
	{
	}

	void InitJournalFilename( const char *pFileName )
	{
		char pMachineName[64];
		unsigned long dwSize = sizeof( pMachineName );
		int nGotComputerName = GetComputerName( pMachineName, &dwSize );

		// Set up journal file that we use to log the behavior of a given layoff
		char szJournalFileName[MAX_PATH];
		V_strncpy( szJournalFileName, pFileName, sizeof( szJournalFileName ) );

		if ( nGotComputerName != 0 )
		{
			V_strncat( szJournalFileName, "_", sizeof( szJournalFileName ) );
			V_strncat( szJournalFileName, pMachineName, sizeof( szJournalFileName ) );
		}

		V_strncat( szJournalFileName, ".txt", sizeof( szJournalFileName ) );
		m_pJournalFileName.Set( szJournalFileName );
	}

	bool		m_bIsLayingOff;
	bool		m_bHitFirstLayoffFrame;
	bool		m_bHitLastLayoffFrame;
	bool		m_bIsCreatingCachedVideo;
	int			m_nNumberOfFramesLayedOff;
	int			m_nCurrentLayoffFrame;
	uint8		*m_pLayoffBuf;
	CUtlBuffer	m_writeBuffer;
	float		m_fLastLayoffFrameTime;
	float		m_fLayoffStartTime;
	int			m_nSamplesLayedOff;
	int			m_nTotalSamplesToLayOff;
	CUtlString	m_pJournalFileName;
	
	ServerVideoHandle_t			m_VideoCacheSession;
	CVideoEncodeSessionParams	m_VideoCacheSessionParms;
	
};

struct LayoffInfo_t
{
	LayoffInfo_t() :
		m_startTime( DmeTime_t::InvalidTime() ),
		m_endTime( DmeTime_t::InvalidTime() ),
		m_bPoster( false ),
		m_bRenderOnlySelectedClips( false )
	{
	}

	DmeTime_t			m_startTime;
	DmeTime_t			m_endTime;
	bool 				m_bPoster : 1;	// Laying off a poster, not a movie
	bool				m_bRenderOnlySelectedClips : 1;
};

struct ShotRecordState_t
{
	ShotRecordState_t() :
		m_nRecordFlags( RECORD_NONE )
	{
		m_sequenceName[ 0 ] = 0;
		m_shotName[ 0 ] = 0;
	}

	char m_sequenceName[ 256 ];
	char m_shotName[ 256 ];
	RecordingOptionsFlags_t m_nRecordFlags;
};

struct IFMTraceResult_t
{
	IFMTraceResult_t() 
	{
		Clear();
	}
	
	void Clear()
	{
		m_flFraction = 1.0f;
		m_BoneIndices.RemoveAll();
		m_Triangle[ 0 ].Init( 0, 0, 0 );
		m_Triangle[ 1 ].Init( 0, 0, 0 );
		m_Triangle[ 2 ].Init( 0, 0, 0 );
		m_Point.Init( 0, 0, 0 );
		m_hModel = DMELEMENT_HANDLE_INVALID;
		m_pPuppet = NULL;
	}

	float	m_flFraction;  // 1.0 == missed

	// Closest point on surface or closest triangle vertex
	Vector	m_Point;

	// Closest triangle
	Vector	m_Triangle[ 3 ];
	CUtlVector< int > m_BoneIndices;
	DmElementHandle_t m_hModel;
	CDmePuppet *m_pPuppet;
};

////////////////////////////////////////////////////////////////////////////////
//
// CPivotedSelection
//
//	helper class to implement windows explorer style selection
//
//	here are the expected usage patterns in response to user interaction:
//		any-click  :
//			bool bMultiSelect = StartSelection( item, GetModifiers() )
//			if ( bMultiSelect )
//				foreach i in item..pivot do ContinueSelection( itemN )
//			FinishSelection( false )
//
//	here are the advanced usage patterns for when drag is allowed
//		any-click  :
//			bool bMultiSelect = StartSelection( item, GetModifiers() )
//			if ( bMultiSelect )
//				foreach i in item..pivot do ContinueSelection( i )
//				FinishSelection( false )
//		any-release:
//				FinishSelection( false )
//		any-drag   :
//				FinishSelection( true )
//
//	when looping in multi-select, it's not necessary to revisit the original item
//	it's acceptable to call FinishSelection extra times - only the first after StartSelection will do anything
//
//	Note: if you want context menu clicks (usually right-click) to also select, pass in 0 as the modifier
//
////////////////////////////////////////////////////////////////////////////////

template< class T >
class CPivotedSelection
{
public:
	CPivotedSelection( const T &pivot ) : m_pivot( pivot ) {}

	const T&				GetPivot()						const	{ return m_pivot; }
	int						GetSelectionCount()				const	{ return m_selection.Count(); }
	const T&				GetSelection( int i )			const	{ return m_selection[ i ]; }
	T&						GetSelection( int i )					{ return m_selection[ i ]; }
	const CUtlVector< T >&	GetSelection()					const	{ return m_selection; }
	bool					IsSelected( const T &element )	const	{ return m_selection.Find( element ) >= 0; }

	// clear, find and remove, set pivot, and add are all helpers outside the normal selection paradigm
	void ClearSelection()
	{
		Assert( !m_state.m_bSelectionStarted );
		m_selection.RemoveAll();
	}
	bool FindAndRemove( const T &element )
	{
		Assert( !m_state.m_bSelectionStarted );
		return m_selection.FindAndRemove( element );
	}
	void SetPivot( const T &item )
	{
		Assert( !m_state.m_bSelectionStarted );
		m_pivot = item;
	}
	void AddToSelection( const T &item, bool bSetPivot = false )
	{
		Assert( !m_state.m_bSelectionStarted );
		if ( !IsSelected( item ) )
		{
			m_selection.AddToTail( item );
		}
		if ( bSetPivot )
		{
			m_pivot = item;
		}
	}

	// Start/Continue/Finish Selection are the main selection paradigm
	bool StartSelection( const T &item, int nModifiers )
	{
		Assert( !m_state.m_bSelectionStarted );
		m_state.m_bSelectionStarted = true;
		m_state.m_nModifiers = nModifiers;
		m_state.m_item = item;

		bool bCtrl = ( nModifiers & MODIFIER_CONTROL ) != 0;
		if ( nModifiers & MODIFIER_SHIFT )
		{
			// shift-click range selects (clear selection, then select pivot to clicked bookmark)
			// ctrl-shift-click adds the range to the selection and sets the pivot
			if ( !bCtrl )
			{
				m_selection.RemoveAll();
			}

			if ( !IsSelected( item ) )
			{
				m_selection.AddToTail( item );
			}

			return true; // range select
		}
		else
		{
			// click single-selects item if item not selected, otherwise single-selects item on release, or just sets pivot on drag
			// ctrl-click toggle-selects on release, or add-selects and sets pivot on drag
			if ( !bCtrl )
			{
				if ( !IsSelected( item ) )
				{
					m_selection.RemoveAll();
					m_selection.AddToTail( item );
				}
			}
			return false;
		}
	}
	void ContinueSelection( const T &item )
	{
		Assert( m_state.m_bSelectionStarted );
		Assert( m_state.m_nModifiers & MODIFIER_SHIFT );
		if ( !m_state.m_bSelectionStarted || ( m_state.m_nModifiers & MODIFIER_SHIFT ) == 0 )
			return;

		if ( !IsSelected( item ) )
		{
			m_selection.AddToTail( item );
		}
	}
	void FinishSelection( bool bDragStarted = false )
	{
		if ( !m_state.m_bSelectionStarted )
			return;

		m_state.m_bSelectionStarted = false;

		bool bCtrl = ( m_state.m_nModifiers & MODIFIER_CONTROL ) != 0;
		if ( m_state.m_nModifiers & MODIFIER_SHIFT )
		{
			if ( bCtrl )
			{
				m_pivot = m_state.m_item;
			}
		}
		else
		{
			m_pivot = m_state.m_item;
			if ( bDragStarted )
			{
				if ( !IsSelected( m_pivot ) )
				{
					m_selection.AddToTail( m_pivot );
				}
			}
			else
			{
				if ( bCtrl )
				{
					if ( !m_selection.FindAndRemove( m_pivot ) )
					{
						m_selection.AddToTail( m_pivot );
					}
				}
				else
				{
					m_selection.RemoveAll();
					m_selection.AddToTail( m_pivot );
				}
			}
		}
	}

private:
	// intermediate state - only valid while m_bSelectionStarted is true!
	struct State_t
	{
		State_t() : m_bSelectionStarted( false ) {}
		bool m_bSelectionStarted;
		int m_nModifiers;
		T m_item;
	};

	CUtlVector< T > m_selection;
	T m_pivot;
	State_t m_state;
};


//-----------------------------------------------------------------------------
// TrimHandlesDialog: dialog for input of clip/log handle culling/clipping
//-----------------------------------------------------------------------------
class TrimHandlesDialog : public vgui::BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( TrimHandlesDialog, vgui::BaseInputDialog );

public:
	TrimHandlesDialog( vgui::Panel *parent, const char *title ) :
	  vgui::BaseInputDialog( parent, title )
	  {
		  m_pHandlePrompt = new vgui::Label( this, "handlePrompt", "Remove clips outside the parent filmclip (in seconds):" );
		  m_pHandleInput  = new vgui::TextEntry( this, "handleText" );
		  m_pHandleInput->SetAllowNumericInputOnly( true );
		  m_pHandleInput->SetText( "5" );
		  m_pHandleInput->SelectAllText( true );
		  m_pHandleInput->RequestFocus();
		  m_pRemoveEffectsButton = new vgui::CheckButton( this, "RemoveEffectsButton", "Remove Trimmed Effects And Particle Systems" );
		  m_pTrimLogsButton = new vgui::CheckButton( this, "TrimLogsButton", "Trim Log Data" );
		  m_pLogHandlePrompt = new vgui::Label( this, "logHandlePrompt", "Remove log data outside any parent clips (in seconds):" );
		  m_pLogHandleInput = new vgui::TextEntry( this, "logHandleText" );
		  m_pLogHandleInput->SetAllowNumericInputOnly( true );
		  m_pLogHandleInput->SetText( "5" );

		  SetSize( 350, 200 );
	  }
	  ~TrimHandlesDialog() {}

protected:
	virtual void OnThink()
	{
		m_pLogHandleInput->SetEnabled( m_pTrimLogsButton->IsSelected() );
	}
	virtual void PerformLayout( int x, int y, int w, int h )
	{
		m_pHandlePrompt->SetBounds( x, y + 5, 275, 24 );
		m_pHandleInput->SetBounds( x + 275, y + 5, w - 275, 24 );
		m_pRemoveEffectsButton->SetBounds( x, y + 35, 275, 24 );

		m_pTrimLogsButton->SetBounds( x, y + 65, 275, 24 );
		m_pLogHandlePrompt->SetBounds( x, y + 95, 275, 24 );
		m_pLogHandleInput->SetBounds( x + 275, y + 95, w - 275, 24 );
	}
	virtual void WriteDataToKeyValues( KeyValues *pKV, bool bOk )
	{
		if ( !bOk )
			return;

		pKV->SetFloat( "handle", m_pHandleInput->GetValueAsFloat() );
		pKV->SetInt( "removeEffects", m_pRemoveEffectsButton->IsSelected() );
		pKV->SetInt( "trimLogs", m_pTrimLogsButton->IsSelected() );
		pKV->SetFloat( "logHandle", m_pLogHandleInput->GetValueAsFloat() );
	}

private:
	vgui::Label			*m_pHandlePrompt;
	vgui::TextEntry		*m_pHandleInput;
	vgui::CheckButton	*m_pRemoveEffectsButton;
	vgui::CheckButton	*m_pTrimLogsButton;
	vgui::Label			*m_pLogHandlePrompt;
	vgui::TextEntry		*m_pLogHandleInput;
};



class CMovieDoc;
typedef void (CMovieDoc::*MOVIEMSGHANDLERFUNC )( HTOOLHANDLE hEntity, KeyValues *msg );

class CMovieDoc : public CBaseElementPropertiesChoices, public IDmNotify, public IClipboardCleanup, public IDmeElementCreated
{
public:
	enum PlayWrapMode_t
	{
		PLAY_ONCE,
		PLAY_LOOP,
		PLAY_BOUNCE,
	};

// CONSTRUCTION/DESTRUCTION
	explicit CMovieDoc( const char *pFullPath, bool bNewMovie );
	void			Release();

	// Inherited from IDmNotify
	void NotifyDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags );

	// Inherited from IClipboardCleanup
	virtual void ReleaseClipboardData( CUtlVector< KeyValues * >& list );
	
	// inherited from IDmElementCreated
	virtual void OnElementCreated( CDmElement *pElement );

	// IElementPropertiesChoices
	virtual bool GetElementChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, ElementChoiceList_t &list );
	virtual bool GetIntChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, IntChoiceList_t &list );
	virtual const char *GetElementChoiceString( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, CDmElement *pValue );

// ROOT LEVEL INFO
	CDmElement	 *GetRootObject();

	void		SetDocumentFilename( const char *pFullPath );
	const char	*GetFileName() const;
	const char	*GetFileFormat() const;
	DmFileId_t	GetFileId() const;

	bool		IsValid() const;
	bool		IsDirty();
	void		SetDirty( bool dirty );
	void		SetCameraDirty();
	void		OnDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags ); // See IDataModel for source + flags
	void		NotifySelectionChanged();
	void		AddDataChangedListener( vgui::Panel *panel );
	void		AddSelectedClipChangedListenter( vgui::Panel *panel );

	void		RecomputeOperators();

	bool		IsSuppressingSelectionChanged() const;
	void		SetSuppressingSelectionChanged( bool state );

	bool		IsSuppressingRecording() const;
	void		SetSuppressingRecording( bool state );

	bool		SaveChanges();
	bool		SaveChanges( const char *pFilename );
	void		CreateNewMovie( const char *pSessionName );
	void		ReloadFromDatabase( const char *pFullPath );

	bool		IsNewMovie();

	void		ClearEntityLogs();

	// FIXME, this becomes an attribute of the active sequence/clip
	const char	*GetMapName();
	void		SetMapName( const char *pMapName );

	MapLoadState_t GetMapLoadState();

	CDmeFilmClip	*GetCurrentShot();
	bool		GetFilmMediaTimeRange( CDmeClip *pClip, DmeTime_t &start, DmeTime_t &end );

	// Based on current time, says we are on clip aciveClip and are 0->1 (frac) done with it
	bool		GetActiveClipFractionForTime( CDmeClip *pClip, DmeTime_t localTime, int& activeClip, float& frac );

	void		StartThrowWithScale( float scale );

	bool		IsGameInputEnabled() const;
	void		SetGameInputEnabled( bool state );

// IToolSystem HOOKS
	void		LevelInit( const char *mapname );
	void		LevelShutdown();
	void		RenderFrameBegin();
	void		RenderFrameEnd();
	void		RefreshEngineWindow();
	void		VGui_PreRender( int paintMode );
	void		VGui_PreSimulate();
	void		VGui_PostSimulate();

	bool		SetupEngineView( Vector &origin, QAngle &angles, float &fov );
	bool		SetupAudioState( AudioState_t &audioState );

	void		OnServerPreSetupVisibility();

// SELECTION OPERATIONS
	// Clips are added to selection generically, but the NumSeledcted/GetSelected is templatized by the type of clips
	//  you are interested in having the selection set
	void		AddClipToSelection( SelectionType_t type, bool allowmultipleselections, CDmeClip *clip );
	void		AddClipsToSelection( SelectionType_t type, bool allowmultipleselections, CUtlVector< CDmeClip * >& clips );
	void		RemoveClipFromSelection( SelectionType_t type, CDmeClip *clip );
	void		ClearSelection( SelectionType_t type );
	void		SelectAll( SelectionType_t type, CDmeTrackGroup *pTrackGroup = NULL );

	// Selects all clips to the right (or left) of startTime, including overlapping clips at that time.  If trackName is non-NULL, then restricts
	//  selection to clips with the specified trackname.  Clears any previous selection.
	void		SelectInTrack( CDmeTrack *pTrack, SelectionType_t type, bool bSelectToRight, DmeTime_t localTime );

	template< class clipType >
	int			NumSelectedClips( SelectionType_t type );
	template< class clipType >
	void		GetSelectedClips( SelectionType_t type, CUtlVector< clipType * >& list, bool bSortByTime = true );
	template< class clipType >
	clipType*	GetLastSelectedClip( SelectionType_t type );

	void CollectSounds( CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips = false, bool bTraverseMutedTracksAndTrackGroups = false );
	void CollectSounds( CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips = false, bool bTraverseMutedTracksAndTrackGroups = false );
	void CollectSounds( CDmeTrack *pTrack, CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips = false, bool bTraverseMutedTracksAndTrackGroups = false );


	template< class T >
	T *CreateClipOfType( const char *name, DmeTime_t start, DmeTime_t duration, DmeTime_t offset = DmeTime_t( 0 ), float scale = 1.0f );

	CDmeClip *CreateClipOfType( const char *pElementType, const char *name, DmeTime_t start, DmeTime_t duration, DmeTime_t offset = DmeTime_t( 0 ), float scale = 1.0f );

	CDmeFilmClip* DuplicateFilmClipAndInsert( CDmeFilmClip *pOriginClip, DmeTime_t originClipTime, DmeTime_t duration, bool selectNewClipAndMoveHead = true, bool extendMovie = true );

	CDmeClip*	SplitClip( CDmeTrack *pTrack, CDmeClip *pClip, DmeTime_t parentTime, bool bCreateCamera );
	void		SplitClips( CDmeTrackGroup *pTrackGroup, DmeTime_t time, bool bCreateCamera );
	void		SplitSelectedClips( CDmeClip *pParentClip, DmeTime_t localTime, bool bCreateCamera );
	void		SplitClipsAtTime( DmeTime_t time, bool bCreateCamera );

	void		MergeSelectedClips( CDmeClip *pParentClip );

	void		StickInPosition ( DmeTime_t localTime );
	void		RollInPosition  ( DmeTime_t localTime );
	void		StickOutPosition( DmeTime_t localTime );
	void		RollOutPosition ( DmeTime_t localTime );

	void		StickInPositionClip ( CDmeFilmClip *pFilmClip, DmeTime_t localTime );
	void		RollInPositionClip  ( CDmeFilmClip *pFilmClip, DmeTime_t localTime );
	void		StickOutPositionClip( CDmeFilmClip *pFilmClip, DmeTime_t localTime );
	void		RollOutPositionClip ( CDmeFilmClip *pFilmClip, DmeTime_t localTime );

// CAMERA OPERATIONS
	bool			IsWorkCameraActive() const;
	void			SetWorkCameraActive( bool bActive = true );
	void			UseLightAsCamera( CDmeLight *pLight );

	const CDmeDag	*GetCurrentCameraOrLight() const;
	CDmeDag			*GetCurrentCameraOrLight();
	CDmeDag			*GetCurrentCameraOrLight( CDmAttribute *&pFOVXAttr, CDmAttribute *&pFOVYAttr );

	bool			GetCameraTransform( matrix3x4_t &matAbsTransform );

	CDmeCamera		*GetWorkCamera();
	const CDmeCamera		*GetWorkCamera() const;
	void			SetCurrentCamera( CDmeCamera *pCamera );
	CDmeCamera		*AddCamera( const DmeCameraParams_t& params );
	CDmeCamera		*CopyCurrentCameraIntoShot( CDmeFilmClip *pShot );
	void			MoveCameraIntoClip( CDmeCamera *pCamera, const matrix3x4_t &cam2world, CDmeFilmClip *pClip );
	void			SetCameraOnClip( CDmeFilmClip *pClip, CDmeCamera *pCamera );
	void			UpdateWorkCameraHierarchy( bool bFireChangeListeners = true );
	CDmeDag			*GetWorkCameraParent();
	// During txform manipulation, the work camera needs to act like it's not parented to a CDmeDag in case that CDmeDag is the one being rotated, etc.
	void			FreezeWorkCamera();
	void			UnFreezeWorkCamera();

	// Snaps camera/eyes to position...
	bool			GetCameraState( Vector& org, QAngle& ang, float &fov, CDmeFilmClip *pShot = NULL, DmeTime_t time = DmeTime_t::InvalidTime() );
	const CUtlVector< DmElementHandle_t >& GetCameraBin();
	void			TeleportPlayerToCamera();
	void			ResetPlayerRollAndFOV();
	bool			IsThirdPersonCamera() const;

	void			OnPreviousWorkCamera();
	void			OnNextWorkCamera();
	void			LatchWorkCamera();
	void			UpdateWorkCamera();
	void			JumpToWorkCamera( CDmeFilmClip *pShot );

	// Gets at special tracks/trackgroups when doing recording
	CDmeTrackGroup *GetRecordingTrackGroup( DmeClipType_t clipType );

	// Creates trackgroups for recording into
	void CreateRecordingTrackgroups( CDmeFilmClip *pFilmClip, const char *pTrackGroupName );

	// Clip operations
	void			SetClipColor( const Color& c, int nCount, CDmeClip** ppClips );

// THE CLIP BIN
	CDmeFilmClip	*AddFilmClipToClipBin( const DmeClipParams_t& params );
	void			AddClipsToClipBin( int nCount, CDmeClip** ppClips );
	void			RemoveClipFromClipBin( CDmeClip *clip );
	CDmeFilmClip	*CreateNewFilmClipInBin();

	int				NumClipBinClips();
	const CUtlVector< DmElementHandle_t >& GetClipBin();
	CDmeClip		*GetClipBinClip( int index );

	bool			IsClipInClipBin( CDmeClip *clip );
	CDmeFilmClip	*GetCurrentMovie();
	void			SetCurrentMovie( CDmeFilmClip *pClip, bool bChangeMap = false );

	CDmeTrack*		GetCurrentFilmTrack();
	CDmeTrackGroup*	GetCurrentFilmTrackGroup();

	void			PushCurrentClip( CDmeClip *pClip );
	void			PopCurrentClip( bool bNeedOnDataChanged );
	CDmeClip*		GetCurrentClip();
	int				GetClipStackDepth();

	bool			GetThumbnailFileForClip( CDmeFilmClip *clip, char *buf, size_t buflen );
	void			InvalidateClipBitmap( CDmeFilmClip *clip );

	void			ReadPixelsFromLDRResultTexture( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat );

	// Inserts a slug into a film track
	void			InsertSlug( CDmeTrack *pFilmTrack, DmeTime_t startTime, DmeTime_t endTime );

	void			FixupFilmClipOverlaps( CDmeTrack *pFilmTrack );

	// Add, remove movie clips
	void			AddMovieClip( CDmeTrack *pTrack, CDmeClip *pChildClip );
	bool			RemoveMovieClip( CDmeClip *pParentClip, CDmeClip *pChildClip );

	// Finds film clip by time (they are non-overlapping in time)
	CDmeFilmClip	*FindFilmClipAtTime( CDmeClip *pClip, DmeTime_t parentTime, bool bOnlyUnmuted = false );

	// Finds any type of clips by time
	bool			SlugOrNoClip ( DmeTime_t time );
	bool			OpaqueOverlay( DmeTime_t time );

	// Adds film clips to the movie
	void			AddFilmClipsToMovie( CDmeClip *pClip, CUtlVector< CDmeClip * >& subClips, DmeTime_t firstClipStartTime, bool bMaintainGaps = false );

	// Removes clips from the movie
	void			RemoveClipsFromMovie( CDmeClip *pClip, CUtlVector< CDmeClip * >& subClips, bool bShiftSubsequentItemsLeft = true );
	void			RemoveClipFromMovie( CDmeClip *pClip, CDmeClip *pSubClip, bool bShiftSubsequentItemsLeft = true );

	// Removes clips from the film track
	void			RemoveClipsFromFilmTrack( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& subClips );

	// Creates a sound at a particular time, returns sound clip
	CDmeSoundClip*   CreateGameSoundAtTime( CDmeTrack *pTrack, const char *pWavFile, bool bIsGameSound, DmeTime_t time );

	bool			EstimateMediaRange( CDmeClip *pClip, DmeTime_t &localStartTime, DmeTime_t &localEndTime );

	float			GetSnapPixels() const;

	const char		*GetLastSnapReason();
	DmeTime_t		SnapMediaOffset( CDmeClip *pClip, CDmeClip *pSubClip, DmeTime_t startMediaTime, DmeTime_t maxdiff, bool snapToCurrentTimeAllowed );

	DmeTime_t		FindSnapTime( CDmeClip *pClip, DmeTime_t localTime, DmeTime_t &mindiff, SnapLocationFlags_t snapLocation, DmeTime_t dragStart = DMETIME_INVALID );
	DmeTime_t		FindSnapTime( CDmeClip *pClip, DmeTime_t localTime, DmeTime_t &minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, SnapLocationFlags_t snapLocation, DmeTime_t dragStart = DMETIME_INVALID );
	DmeTime_t		SnapTimeToFrame( const DmeClipStack_t &clipStack, DmeTime_t localTime, RoundStyle_t rounding = ROUND_NEAREST ) const;
	DmeTime_t		SnapTimeToFrame     ( DmeTime_t globalTime, RoundStyle_t rounding = ROUND_NEAREST ) const;
	DmeTime_t		SnapLocalTimeToFrame( DmeTime_t localTime,  RoundStyle_t rounding = ROUND_NEAREST ) const;

	void			SetUsingSnapping( bool state );
	bool			IsUsingSnapping() const;

	void			SetUsingFrameSnapping( bool state );
	bool			IsUsingFrameSnapping() const;

	void				SetTimeDisplayMode( TimeDisplayMode_t timeMode );
	void				NextTimeDisplayMode();
	TimeDisplayMode_t	GetTimeDisplayMode() { return m_timeDisplayMode; }


	void		GetGameModelOperators_R( CDmeDag *scene, CUtlVector< IDmeOperator * > &operators );
	void		GetGameModelOperatorsForClip_R( CDmeFilmClip *pFilmClip, DmeTime_t time, DmeTime_t sampleTime, CUtlVector< IDmeOperator * > &operators );
	void		PositionCameraFacingModel( CDmeGameModel *gameModel );
	void		PositionModelFacingCamera( CDmeGameModel *gameModel );

	void		AddFireWeaponEffects( CDmeGameModel *pGameModel, bool bDual = false, bool bLeft = false );

	void		PrintCurrentTimeAndDate( char *pBuf, int sizeOfBuf );

// For dealing with the Editor related scenes

	CDmeCamera		*CreateEditorCameraForShot( CDmeFilmClip *shot );
	CDmeGameModel	*CreateEditorGameModel
					( 
						CDmeFilmClip *shot, 
						studiohdr_t *hdr, 
						const char *basename, 
						const char *modelname,
						bool bCreateAtCamera
					);

	// APIs for dealing with time selection clipboard:  Maybe these should be part of CAnimationSetEditor?
	void		CutOrCopyControlSetSamplesToClipboard( bool cutSamples /*vs copy only if false*/, CDmeTimeSelection *ts );
	void		DeleteSamples( CDmeTimeSelection *pTimeSelection, bool bAddSamplesAtSelectionBoundary = true );
	void		CopySamplesToKeyValues( bool cutSamples /*vs copy only if false*/, CDmeTimeSelection *ts, CUtlVector< KeyValues * >& list, bool bAddSamplesAtSelectionBoundary = true );
	void		PasteControlSetSamplesFromClipboard( CDmeTimeSelection *ts, bool createRecordingLayer, bool bReverse, float intensity = -1.0f );
	void		PasteSamplesFromKeyValuesInLayer( CDmeTimeSelection *ts, CUtlVector< KeyValues * >& list, bool blendFalloff, bool bReverse, bool bRebaseTime, float intensity, bool updatePreview = true );
	void		PasteSamplesFromKeyValues( CDmeTimeSelection *ts, TimeSelection_t *pBaseTimes, DmeTime_t rebaseTime, CUtlVector< KeyValues * >& list, bool blendFalloff, bool bReverse, bool bReveal, float intensity, bool updatePreview = true );
	void		MakeRoomForSamples( CDmeTimeSelection *oldTS, CDmeTimeSelection *newTS );
	void		FilterSamples( int filterMode );
	void		ResampleAtBookmarks();
	bool		GetMinAndMaxLogSampleTimesFromControls( bool bAlsoCompareCurrentShotStartAndEnd, DmeTime_t *pflMinTime, DmeTime_t *pflMaxTime );
	void		OnAnimationSetFilmClipChanged( CDmeFilmClip *pFilmClip );

	void								SnapshotSamples();
	void								ResimplifySamples();
	bool								HasSnapshot( );

	CDmeLogLayer						*FindLayerInSnapshot( const  CDmrElementArray<CDmElement>& snapshotArray, CDmeLog *origLog );
	CDmAttribute						*GetSnapshotArray();

	KeyValues							*FindLayerInPasteData( const CUtlVector< KeyValues * > &list, CDmeLog *log, CDmeChannel *ch );

	bool								CreateProceduralPresetData( int nPresetType, AttributeDict_t *pPresetValuesDict, DmeTime_t tHeadShotTime, CDmeTimeSelection *pTimeSelection = NULL, int RandomSeed = 0 );
	CUtlVector< KeyValues * >			&GetProceduralPresetData( int nPresetType );
	
	void								GetBoundedTimeSelectionTimes( DmeTime_t curtime, CDmeTimeSelection *pTS, DmeTime_t times[ TS_TIME_COUNT ], bool bAlsoCompareCurrentShotStartAndEnd = false );

// SIMULATION HOOKS
	void		Simulate( float flTickInterval );
	void		JumpToTime( DmeTime_t t, bool bScrub = false, bool bForcePuppetCreation = false );
	void		SetNextTime( DmeTime_t t, bool bPause );
	DmeTime_t	GetTime() const;
	void		SetAltKeyTimeDownScale( bool bDownScale );

	DmeTime_t	GetCurrentMediaTime() const;
	DmeTime_t	ToCurrentMediaTime   ( DmeTime_t globalTime, bool bClamp = true ) const;
	DmeTime_t	FromCurrentMediaTime ( DmeTime_t localTime,  bool bClamp = true ) const;
	DmeTime_t	ToCurrentMediaDuration  ( DmeTime_t globalDuration ) const;
	DmeTime_t	FromCurrentMediaDuration( DmeTime_t localDuration ) const;
	DmeTime_t	FromCurrentParentTime( DmeTime_t parentTime,  bool bClamp = true ) const;
	DmeTime_t	FromClipMediaTime( CDmeClip *pClip, DmeTime_t localTime, bool bClamp = true ) const;

	DmeTime_t	GetPreviewTime() const;
	// If we are holding the alt key over the timeline, we want to render the scene from under the current mouse pos, we
	//  do this by going into a "preview" mode
	void		StartPreviewing( DmeTime_t t, bool bReleaseAtFrameEnd );
	void		FinishPreviewing();
	bool		IsPreviewing() const;

	void		SetScrubbing( bool scrub );
	bool		IsScrubbing() const;
	bool		IsStepping() const;

	bool		GetSessionSettingEngineSyncedToFixedFPS() const;
	bool		IsEngineSyncedToFixedFPS() const; // host_framerate specified and host_syncfps true
	void		SetSessionSettingEngineSyncedToFixedFPS( bool bSync );

	bool		IsLevelLoaded() const;
	bool		IsLevelLoading() const;
	bool		IsPaused() const;

	bool		LoadLevel( const char *pMapName = NULL );
	void		UnloadLevel();

	void		Pause();
	void		Unpause();

	void		PresentMovie( bool bFromBeginning );

	void		OnPlayReverse();
	void		OnPlayPauseToggled();
	void		OnPlayFaster();
	void		OnPlayReverseFaster();
	void		OnPlaySlower();
	void		OnPlayReverseSlower();
	void		OnRecord();

	void		OnClipTop();
	void		OnNextClipTop();
	void		OnPrevFrame();
	void		OnNextFrame();
	void		OnFirstFrame();
	void		OnLastFrame();
	void		OnNextHalfSecond();
	void		OnPrevHalfSecond();
	void		OnPrevEdit();
	void		OnNextEdit();

	void		AddCommandTrigger( CDmeTrack *pTrack, const char *pCommand, DmeTime_t time );

	// Removes channels that refer to elements that have been removed from the scene 
	void		RemoveOrphanedChannelsClips( CDmeTrack *pTrack, CDmeDag *pScene, CDmeCamera *pCamera );
	void		RemoveOrphanedChannelsClips( CDmeTrackGroup *pTrackGroup, CDmeDag *pScene, CDmeCamera *pCamera );
	void		RemoveOrphanedChannelsClips( CDmeClip *pClip, CDmeDag *pScene = NULL, CDmeCamera *pCamera = NULL );

	// If the channels refer to elements that are not in the scene but need to be, it re-adds them. 
	void		AdoptOrphanedSceneElements( CDmeTrack *pTrack, CDmeFilmClip *pFilmClip, CDmeDag *pScene, CDmeDag *&pAdoptedGroup );
	void		AdoptOrphanedSceneElements( CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CDmeDag *pScene, CDmeDag *pAdoptedGroup );
	void		AdoptOrphanedSceneElements( CDmeClip *pClip, CDmeFilmClip *pFilmClip = NULL, CDmeDag *pScene = NULL, CDmeDag *pAdoptedGroup = NULL );

	void		RemoveRedundantKeysInLogs( CDmeTrackGroup *pTrackGroup );
	void		RemoveRedundantKeysInLogs( CDmeTrack *pTrack );
	void		RemoveRedundantKeysInLogs( CDmeClip *pClip );
	void		RemoveConstantValuedChannels( CDmeTrackGroup *pTrackGroup );
	void		RemoveConstantValuedChannels( CDmeClip *pClip );
	void		TrimHandles( CDmeFilmClip *pFilmClip, CDmeTrack *pTrack, DmeTime_t handle, bool bRemoveEffects, DmeTime_t logHandle = DMETIME_INVALID ); // just the single track
	void		TrimHandles( CDmeFilmClip *pFilmClip, CDmeTrackGroup *pTrackGroup, DmeTime_t handle, bool bRemoveEffects, DmeTime_t logHandle = DMETIME_INVALID ); // all tracks in a track group, recursively
	void		TrimHandles( CDmeFilmClip *pFilmClip, DmeTime_t handle, bool bRemoveEffects, DmeTime_t logHandle = DMETIME_INVALID ); // all trackgroups within pFilmClip, recursively

	void		MoveTrackGroupsToNewFile( CDmeFilmClip **pFilmClipArray, int nFilmClips );
	void		LoadTrackGroups         ( CDmeFilmClip **pFilmClipArray, int nFilmClips, bool bLoad );
	void	    SetTransformManipulatorChannels( CUtlVector< DmElementHandle_t > &channels );

	void		ReattachToModel( CDmeFilmClip *pClip );

// RECORDING SYSTEM
	void		LayoffMovie( const LayoffInfo_t &info, bool bIgnoreFileExistsCheck = false );
	void		LayoffMovie( bool bIgnoreFileExistsCheck = false );
	bool		IsLayingOffMovie() const;


	bool		IsRecordingGame() const;
	bool		IsRecordingSounds() const;
	bool		IsRecordingWorld() const;
	bool		IsRecordingCamera() const;
	bool		IsRecordingNarration() const;
	
	// Combo of above
	bool		IsRecordingGameOrNarration() const; 

	// Is a recording about to begin
	bool		IsPreparingToRecord() const;

	PlayWrapMode_t	GetPlayWrapMode();
	void		SetPlayWrapMode( PlayWrapMode_t mode );
	void		GetPlayTimeRange( DmeTime_t &start, DmeTime_t &end );

	bool		IsTrackingMidiTime() const;
	void		StartTrackingMidiTime( uint nMidiDeviceID );
	void		StopTrackingMidiTime();

	bool		IsHeadFixed() const;
	void		SetHeadFixed( bool bFixed );

	DmeTime_t	GetLastFrameTime() const;
	float		GetSimulationTimeScale() const;
	void		SetClipRenderTime( CDmeClip *pClip, DmeTime_t time, DmeTime_t sampleTime, CUtlVector< DmElementHandle_t > &channels, bool bForceNoClampTime );
	void		ReplaceLogsWithSingleSampleAtTime( CDmeClip *pClip, DmeTime_t time );

// Record to AVI
	void		OnLayoffFirstFrame( );
	void		EndLayoff();
	int			ComputeSamplesToLayOff( DmeTime_t startTime, DmeTime_t endTime );

	void		OnFinishedRecordDemoUsingFilmMaker();
	void		OnFinishedRecordEntities();
	void		OnRecordEntities( const char *pMapName,  const char *pSequenceName, const char *pShotName, RecordingOptionsFlags_t nRecordFlags );
	void		OnRecordDemo    ( const char *pDemoName, const char *pSequenceName, const char *pShotName, RecordingOptionsFlags_t nRecordFlags );
	void		OnRecordNarration( CDmeTrack *pTrack, DmeTime_t recordStartTime, DmeTime_t postRecordResetTime );
	void		OnFinishNarration();

	void		ProcessMessage( HTOOLHANDLE hEntity, KeyValues *msg );

// Rendering
	void		SetRenderQuality( RenderQualityFlags_t nMask, bool bEnable );
	void		SetAutoFocusDepth( float fX, float fY );
	int			NumMotionBlurTimeSteps( CDmeCamera *pCamera = NULL );
	void		ComputeSampleCounts( int *pNSamplesPerTimeStep, int *pNTotalSamples, CDmeCamera *pCamera = NULL );

	CDmElement*	GetRenderSettings() const;
	CDmElement*	GetMovieSettings () const;
	CDmElement* GetSharedPresetGroupSettings() const;

	bool		ImportRenderSettings( const char *pFileName );
	bool		ImportMovieSettings ( const char *pFileName );

	bool		IsSessionProgressiveRefinementEnabled() const;
	void		SetSessionProgressiveRefinementEnabled( bool bEnable );

	bool		IsSessionDepthOfFieldEnabled() const;
	bool		IsSessionAntialiasingEnabled() const;
	bool		IsSessionMotionBlurEnabled() const;
	bool		IsSessionShowingFocalPlane() const;
	bool		IsSessionShowingCameraFrustum() const;
	bool		IsSessionShowingViewTargets() const;
	bool		IsSessionEngineCameraEffectsEnabled() const;
	bool		IsSessionStereoFlipEnabled() const;

	bool		SessionOverrideShutterSpeed() const;
	DmeTime_t	SessionOverrideShutterSpeedValue() const;
	bool		SessionOverrideDepthOfFieldQuality() const;
	int			SessionOverrideDepthOfFieldQualityValue() const;
	bool		SessionOverrideMotionBlurQuality() const;
	int			SessionOverrideMotionBlurQualityValue() const;
	DmeTime_t	GetShutterSpeed() const;
	int			GetSessionAmbientOcclusionMode() const;
	bool		GetSessionShowAmbientOcclusion() const;
	int			GetDepthOfFieldQuality( const CDmeCamera *pCamera ) const;
	int			GetMotionBlurQuality( const CDmeCamera *pCamera ) const;

	void		SetSessionDepthOfFieldEnabled( bool bEnable );
	void		SetSessionOverrideDepthOfFieldQuality( bool bEnable );
	void		SetSessionOverrideDepthOfFieldQualityValue( int nValue );
	void		SetSessionMotionBlurEnabled( bool bEnable );
	void		SetSessionOverrideMotionBlurQuality( bool bEnable );
	void		SetSessionOverrideMotionBlurQualityValue( int nValue );
	void		SetSessionAntialiasingEnabled( bool bEnable );
	void		SetSessionShowingFocalPlane( bool bEnable );
	void		SetSessionShowingCameraFrustum( bool bEnable );
	void		SetSessionShowingViewTargets( bool bEnable );
	void		SetSessionStereoFlipEnabled( bool bEnable );
	void		SetSessionEngineCameraEffectsEnabled( bool bEnable );
	void		SetSessionOverrideShutterSpeed( bool bEnable );
	void		SetSessionOverrideShutterSpeedValue( DmeTime_t shutterSpeed );
	void		SetSessionAmbientOcclusionMode( int nMode );
	void		SetSessionShowAmbientOcclusion( bool bShowAO );
	void		SetSessionFramerate( float fps );

	GameRenderFlags_t GetSessionDrawGameRenderablesMask() const;
	ToolRenderFlags_t GetSessionDrawToolRenderablesMask() const;
	void		SetSessionDrawGameRenderablesMask( GameRenderFlags_t mask );
	void		SetSessionDrawToolRenderablesMask( ToolRenderFlags_t mask );

	bool		IsDrawingRecordedRenderableInTool( ToolRenderFlags_t flag ) const;
	bool		IsDrawingGameRenderableInTool    ( GameRenderFlags_t flag ) const;


	int			GetTotalSamples( void );
	int			GetCurrentSample( void );

	void		ForceFocalPlaneDrawing( bool bEnable );
	bool		IsUpdatingFocalPlane() const;
	void		SetMovingFocalPlane( bool bMoving, CDmeCamera *pCamera );
	float		MoveFocalPlane( int nPixelsMoved, CDmeCamera *pCamera );

	void		SetShowTransformManipulatorDepthPlane( bool bShow );
	void		ShowTransformManipulatorDepthPlane();

	void		SetOrthoCamera();
	void		ClearOrthoCamera();
	bool		IsOrtho() const;
	CDmeTransform *GetOrthoTransform();
	void		UpdateOrthoTransform();
	void		SetupInitialOrtho( CDmeCamera *pCamera );
	void		OrthoOverrideView( CViewSetup &view, bool bExactFOV );
	void		CreateOrthoPickingRay( float x, float y, int w, int h, Vector &org, Vector &fwd );

	void		UpdateWorldToScreenMatrix();

// Session poster settings (to preserve layoff settings across layoffs)
	void		SetSessionPosterWidth( int nWidth );
	int			GetSessionPosterWidth() const;
	void		SetSessionPosterHeight( int nHeight );
	int			GetSessionPosterHeight() const;
	void		SetSessionPosterDPI( int nDPI );
	int			GetSessionPosterDPI() const;
	void		SetSessionPosterConstrainAspect( bool bConstrainAspect );
	bool		GetSessionPosterConstrainAspect() const;
	void		SetSessionPosterHeightInPixels( bool bHeightInPixels );
	bool		GetSessionPosterHeightInPixels() const;
	void		SetSessionPosterWidthInPixels( bool bWidthInPixels );
	bool		GetSessionPosterWidthInPixels() const;
	void		SetSessionPosterFilename( const char *pFilename );
	const char *GetSessionPosterFilename();

// Session movie settings (to preserve layoff settings across layoffs)
	void		SetSessionMovieVideoTarget( VideoFileType_t targetFileType );
	VideoFileType_t GetSessionMovieVideoTarget() const;
	void		SetSessionMovieAudioTarget( AudioFileType_t targetFileType );
	AudioFileType_t GetSessionMovieAudioTarget() const;
	void		SetSessionMovieStereoscopic( bool bStereoscopic );
	bool		GetSessionMovieStereoscopic() const;
	void		SetSessionMovieStereoSingleFile( bool bStereoSingleFile );
	bool		GetSessionMovieStereoSingleFile() const;
	void		SetSessionMovieClearDecals( bool bClearDecals );
	bool		GetSessionMovieClearDecals() const;
	void		SetSessionMovieHeight( int bHeightInPixels );
	int			GetSessionMovieHeight() const;
	void		SetSessionMovieWidth( int bWidthInPixels );
	int			GetSessionMovieWidth() const;
	void		SetSessionMovieFilename( const char *pFilename );
	const char *GetSessionMovieFilename();

	float		GetSessionToneMapScale() const;


// User toggles
	void		SetDrawRecordedRenderablesInTool( ToolRenderFlags_t nMask, bool bEnable );
	void		SetDrawGameRenderablesInTool( GameRenderFlags_t nMask, bool bEnable );
	void		SetDrawPuppetsInGame( bool bDrawPuppetsInGame );
	void		SetDrawHUD( bool bDrawHUD );
	bool		GetDrawHUD();
	void		SetViewThroughPlayerCamera( bool bViewPlayerCam );
	void		SetRecordStationaryEnts( bool bRecordStationary );
	void		SetTeleportSetsFOV( bool bTeleportSetsFOV );
	bool		GetTeleportSetsFOV( );

	bool		IsDrawingPuppetsInGame() const;

	bool		IsLightingEnabled() const;
	void		EnableLighting( bool bEnable );

	void		SetTriggerTempEntsOnDeactivate( bool bTriggerOnDeactivate );
	bool		ShouldTriggerTempEntsOnDeactivate() const;

	void		SetForceToolCamera( bool bForce );
	bool		GetForceToolCamera() const;
	void		OnSnapToVideoSize( int nVideoHeight, int nVideoWidth );

// Poster Rendering
	bool		IsRenderingPoster() const;
	void		CompositeAndLayoffPoster( int nWidth, int nHeight, DmeTime_t curSampleTime, bool bQuickThumbnail );
	void		CacheFullSceneState();
	void		UncacheFullSceneState();
	void		StopUpdatingEngineWindow();
	void		StartUpdatingEngineWindow();
	bool		ShouldUpdateEngineWindow();

// PLAYBACK SYSTEM
	bool		GetSoundSpatialization( int iUserData, int guid, SpatializationInfo_t& info );

	// Should we use the player camera?
	bool		ShouldUsePlayerCamera() const;
	bool		ShouldDrawGameRenderable( GameRenderFlags_t flag );
	bool		ShouldDrawRecordedRenderable( ToolRenderFlags_t flag );
	bool		ShouldDrawPuppets();
	bool		ShouldDrawEntity( HTOOLHANDLE handle, EntitySearchResult sr );
	void		UpdateEntityVisibility();

	// What's the frame rate of the document?
	DmeFramerate_t	GetFrameRate() const;

	// Finds a game model associated with a particular entity currently being recorded
	CDmeDag		*FindGameModel( int nEntIndex, bool bFindWeaponIfViewModel = true );

	// Finds a puppet that refers to a particular game model
	bool GetPuppetBBox( Vector &minv, Vector &maxv );
	CDmePuppet	*FindPuppetFromGameModel( CDmeDag *pDag ) const;
	bool		TraceAnimationSetPuppet( const Vector &start, const Vector &end, struct IFMTraceResult_t &result );
	bool		TraceScenePuppet( const Vector &start, const Vector &end, struct IFMTraceResult_t &result, CUtlVector< CDmeDag *> *pSelectionList = NULL, CUtlVector< CDmeDag * > *pSkipList = NULL );
	bool		TraceGameModel( CDmeGameModel *pGameModel, const Vector &start, const Vector &end, struct IFMTraceResult_t &result );

	// Gets all puppets
	int GetPuppetCount() const;
	int GetPuppets( CDmePuppet **ppPuppets, int nArrayLen ) const;

// SESSION SETTINGS
	void		CreateSessionSettings();

	void		UpdateRecordingVisibility();

	// Methods to set/get various settings
	template< class T > const T& GetSettings( const char *pSettingName ) const;
	template< class E > E* GetSettingsElement( const char *pSettingName ) const;
	template< class T > void SetSettings( const char *pSettingName, const T& value );
	CDmAttribute *GetSettingsAttribute( const char *pSettingName, DmAttributeType_t type );

	void ResolveUISettings();
	
	void SetVideoCacheSessionParams( CVideoEncodeSessionParams *params )	{ m_LayoffState.m_VideoCacheSessionParms = *params; }
	void SetVideoCacheSessionState( bool state )							{ m_LayoffState.m_bIsCreatingCachedVideo = state; }
	void SetVideoCacheSessionHandle( ServerVideoHandle_t theHandle )		{ m_LayoffState.m_VideoCacheSession = theHandle; }

private:
	// Simulation
	struct Simulation_t
	{
		Simulation_t() :
			m_pPrevious( 0 ),
			m_playbackTime( 0.0f ),
			m_prevSoundTime( 0.0f ),
			m_bPreviewing( false ),
			m_bStopPreviewAtFrameEnd( false ),
			m_previewTime( 0.0f ),
			m_flTimeScale( 1.0f ),
			m_bAltKeyTimeDownscale( false ),
			m_bTimeJumped( false ),
			m_bScrubbing( false ),
			m_bStepping( false ),
			m_nSteppingStartFrame( -1 ),
			m_bPaused( true ),
			m_lastFrameTime( 0.0f ),
			m_flTickIntervalRoundoffError( 0.0 )
		{
		}

		CDmeFilmClip*	m_pPrevious;

		DmeTime_t	m_playbackTime;
		DmeTime_t	m_prevSoundTime;
		bool		m_bTimeJumped;
		bool		m_bScrubbing;
		bool		m_bStepping;
		int			m_nSteppingStartFrame;

		bool		m_bPreviewing;
		bool		m_bStopPreviewAtFrameEnd;
		DmeTime_t	m_previewTime;

		bool		m_bPaused;
		float		m_flTimeScale;
		bool		m_bAltKeyTimeDownscale;

		DmeTime_t	m_lastFrameTime;

		// Tick interval can be 0.0166666666, but in TMS it's 0.0167 so over time
		//  the movie will get "ahead" of the engine clock, this is used to accumulate
		//  error and update it during simulation
		double		m_flTickIntervalRoundoffError;
	};

	struct RebuildThumbnail_t
	{
		RebuildThumbnail_t() :
			m_bActive( false ),
			m_bFullscreen( false ),
			m_bGameInputEnabled( false ),
			m_nFrameCount( -1 )
		{
		}
		bool					m_bActive;
		bool					m_bFullscreen;
		bool					m_bGameInputEnabled;
		int						m_nFrameCount;
		CDmeHandle< CDmeFilmClip >	m_hClip;
		int						m_nCursorPos[2];
	};

	struct RenderPosterInfo_t
	{
		DmeTime_t m_time;

		// Absolute (x,y) of the upper left of the current viewport
		int m_nViewportX;
		int m_nViewportY;

		// Size of the viewport
		int m_nViewportWidth;
		int m_nViewportHeight;

		// Size of the poster in pixels
		int m_nTotalWidth;
		int m_nTotalHeight;

		// Which sample (i.e. which entry to use from the jitter table)
		int m_nSample;
		int m_nNumTotalSamples;

		// These are in normalized coordinates
		float m_flBottom;
		float m_flTop;
		float m_flLeft;
		float m_flRight;
		float m_flPosterAspect;
		float m_flTileAspect;
	};

// SNAP
	void		PlaySnapSound();
	void		RememberSnap( const char *reason );
	void		CheckSnapSoundReset();

// THUMBNAILS
	bool		ShouldRebuildThumbnails() const;
	void		SetShouldRebuildThumbnails( bool state );
	bool		ShouldRebuildThumbnail( CDmeFilmClip *clip );
	void		RequestRebuildThumbnail( CDmeFilmClip *clip );
	void		PerformRebuildThumbnail();
	int			FindOrAddClipThumbnailInfo( CDmeFilmClip *clip );

	// Assigns a shot a name
	void		AssignShotName( CDmeClip *pShot, CDmeTrack *pTrack );

// LOGGING METHODS 
	DmeEntityLog_t* FindEntityLog( HTOOLHANDLE handle, const char *pModelName = NULL );
	DmeEntityLog_t *AddEntityLoggingElements( HTOOLHANDLE handle, const char *modelname, HTOOLHANDLE hOwner, bool bViewModel, bool bWorldModel, bool bPortalDuplicatedWorldModel, bool bLocalPlayer, bool bThirdPersonCamera, bool bSprite, bool bCamera, bool bPortal, bool bMonitor, bool bGameKeyValues, bool bRecordEntity, const char *pGroupName );

	void		RecordBaseEntity( DmeEntityLog_t *log, BaseEntityRecordingState_t *pBaseEntity, bool bCreateChannels );
	void		RecordBaseAnimating( DmeEntityLog_t *log, BaseAnimatingRecordingState_t *pAnimating, bool bCreateChannels, bool bIsVisible, bool bRecordFinalVisibleSample );
	void		RecordBaseFlex( DmeEntityLog_t *log, BaseFlexRecordingState_t *pFlex, bool bCreateChannels, bool bIsVisible, bool bRecordFinalVisibleSample );
	void		RecordCamera( DmeEntityLog_t *log, CameraRecordingState_t *pCamera, bool bCreateChannels, bool bLocalPlayer );
	void		RecordSprite( DmeEntityLog_t *log, BaseEntityRecordingState_t *pBaseEntity, SpriteRecordingState_t *pSprite, bool bCreateChannels );
	void		RecordPortal( DmeEntityLog_t *log, PortalRecordingState_t *pPortal, bool bCreateChannels );
	void		RecordMonitor( DmeEntityLog_t *log, MonitorRecordingState_t *pPortal, BaseEntityRecordingState_t *pBaseEntity, bool bCreateChannels );
	void		RecordGameKeyValues( DmeEntityLog_t *log, KeyValues *pGameKeyValues, bool bCreateChannels );
	void		UpdateGamePortalState( );
	void		UpdateGameKeyValueState( );

	// Deal with non-interpolation of position + orientation
	enum LogType_t
	{
		LOG_ENTITY,
		LOG_CAMERA,
		LOG_MONITOR,
	};
	void		EntityTeleported( DmeEntityLog_t *log, const Vector &currentOrigin, const Quaternion &currentRotation, const Vector *pPreTeleportOrigin, const Quaternion *pPreTeleportQuaternion, LogType_t logType );

	CDmeChannelsClip *GetChannelsClipForCamera( CDmeFilmClip *pFilmClip, CDmeCamera *pCamera );

// RECORDING SET UP
	// Returns the map to record with
	void		GetRecordingMap( const char *pSpecifiedMapName, char *pMapName, int nMapNameLen );

	// Called when it's time to start recording
	void		FindOrCreateRecordingMovie( const char *pSequenceName );

	// Finds of creates the shot to record into
	void		FindOrCreateRecordingClip( const char *pShotName, int nRecordFlags );

	// Creates the scene + channels	track to record into
	void		CreateRecordingSceneAndTracks( );

	// Makes the player FOV match the camera FOV, returns player's prior fov
	void		MatchPlayerFOVtoCameraFOV( int nRecordFlags );

	void		QueueShotRecording( const char *pSequenceName, const char *pShotName, RecordingOptionsFlags_t nRecordFlags );

	// Set up the various recording modes
	void		ComputeRecordingModes( RecordingOptionsFlags_t nRecordFlags );

	// Plays, stops preroll + postroll sounds
	void		PlayRecordingStatusSounds( DmeTime_t preRollTime, DmeTime_t recordClipDuration );
	void		StopRecordingStatusSounds();

	// Creates a narration track
	CDmeTrack	*CreateNarrationTrack( CDmeFilmClip *pParentClip );

// SIMULATION
	void		Sim_ChangeClip( CDmeFilmClip *clip, bool bForcePuppetCreation = false, bool bForceConCommands = false );
	void		UpdateSimulationTime( DmeTime_t frametime );

	void		AddMessageHandler( const char *msg, MOVIEMSGHANDLERFUNC pfn );
	void		InitMessageHandlers();

	void		MsgFunc_Created( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_Deleted( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_EntityState( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_MaterialProxyState( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_StartSound( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_StopSound( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_TempEntity( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_OldParticleSystemCreate( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_OldParticleSystemActivateEmitter( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_OldParticleSystemDestroy( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemCreate( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemStopEmission( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemSetControlPointObject( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemSetControlPointPosition( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemSetControlPointOrientation( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemDestroy( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_FlashlightState( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_EntityTeleported( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_EntityNoInterp( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ParticleSystemUpdated( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_EffectsOwner( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_OnEngineLevelLoadingFinished( HTOOLHANDLE hEntity, KeyValues *msg );
	void		MsgFunc_ReplayDialog( HTOOLHANDLE hEntity, KeyValues *msg );
	int			FindOldParticleSystemById( int id );
	void		ShutdownOldParticleSystem( DmeTime_t flEngineTime, int nIndex );
	void		CreateParticleEmitter( CDmeParticleSystem *pParticleSystem, DmeParticleEmitterLog_t &log, DmeTime_t time );
	void		FixupParticleSystemEntKeyValues( KeyValues *msg );

	// Recording new particle systems
	int			FindParticleSystemById( int id );
	void		ShutdownParticleSystem( DmeTime_t flEngineTime, int nIndex );

// PLAYBACK
	void		SoundThink( );
	void		PlaybackPuppets( CDmeFilmClip *pFilmClip, CDmeTrack *pTrack, DmeTime_t time );
	void		PlaybackPuppets( CDmeFilmClip *pFilmClip, DmeTime_t time );
	void		PlaybackSounds( CUtlRBTree< SoundState_t > &playingSounds, CDmeFilmClip *pFilmClip, CDmeTrack *pTrack, DmeTime_t time, bool bResetSound, float flScale, float flVolume = 1.0 );
	void		PlaybackSounds( CUtlRBTree< SoundState_t > &playingSounds, CDmeFilmClip *pFilmClip, DmeTime_t time, bool bResetSound, float flScale, float flVolume = 1.0 );

	void		CreatePuppets( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera = NULL, bool bRenderWithFirstPersonCamera = false, bool bPortalDuplicatedWorldModel = false );
	void		DestroyAllPuppets();

	void		BuildModelList( CUtlVector< CUtlString > &list );
	void		BuildModelList_R( CUtlSymbolTable &list, CDmeFilmClip *pClip );
	void		BuildModelList_R( CUtlSymbolTable &list, CDmeDag *pDag );
	void		PrefetchClipSounds( CDmeFilmClip *pClip );
	void		BuildSoundListForClip_R( CUtlSymbolTable &list, CDmeFilmClip *pFilmClip );

	void		PrepareToPlayChannels();

	void		RunConCommands( CDmeFilmClip *pClip, CDmeFilmClip *pPrevClip = NULL );

// HELPERS
	// Pointer to a member method of StickInClip/RollInClip/StickOutClip/RollOutClip
	typedef void (CMovieDoc::*StickRollFunc_t)( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime );

	void		StickInClip ( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime );
	void		RollInClip  ( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime );
	void		StickOutClip( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime );
	void		RollOutClip ( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime );

	void		StickRollClip			( StickRollFunc_t func, const char *pUndoString, CDmeFilmClip *pFilmClip, DmeTime_t localTime );
	void		StickRollTrackGroup		( StickRollFunc_t func, const char *pUndoString, CDmeTrackGroup *pTrackGroup, DmeTime_t localTime );
	void		StickRollSelectedClips	( StickRollFunc_t func, const char *pUndoString, CDmeClip *pParentClip, DmeTime_t localTime );
	void		StickRoll				( StickRollFunc_t func, const char *pUndoString, DmeTime_t localTime );

	void		MoveTrackGroupsToNewFile( CDmeFilmClip *pFilmClip );

	void		ReattachToModel( CDmeFilmClip *pClip, CDmeDag *pRootDag );

	void		SnapToSubClip( CDmeClip *pSubClip, DmeTime_t time, DmeTime_t &bestTime, DmeTime_t &minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping, bool bSnapToStart, bool bSnapToEnd, char *&pSnapOut );
	bool		FindBestLocalSnapTime( DmeTime_t current, DmeTime_t test, DmeTime_t& bestSnap, DmeTime_t& minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping );
	bool		FindBestLocalSnapTime( DmeTime_t current, DmeTime_t test, DmeTime_t& bestSnap, DmeTime_t& minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping, char *&pReasonOut, char *pReasonIn );


// RENDERING
	float		RenderFrameBeginFindAutoFocusDepth();
	void		ShowFocalPlane();
	void		ShowCameraFrustum();
	void		SetupDOFMatrixSkewView( const CDmeCamera *pCamera, int nSample, CViewSetup& viewSetup );
	void		SetupStereoOffcenterView( const CDmeCamera *pCamera, CViewSetup& viewSetup, bool bStereoLeft );
	void		SetupSampleView( int x, int y, int w, int h, int sample, CViewSetup& viewSetup, int &nDrawFlags, bool bEngineCameraEffects, bool bExactFOV, bool bStereoLeft );
	void		SetupSampleView( const CDmeDag *pCameraOrLight, int x, int y, int w, int h, int nSample, CViewSetup& viewSetup, bool bEngineCameraEffects, bool bExactFOV, bool bStereoLeft );
	void		SetupPosterSampleView( const RenderPosterInfo_t& info, CViewSetup& viewSetup, int &nDrawFlags );

	void		SetRenderPositionsForPuppets( );
	void		UpdateRecordingManager();
	void		BuildOperatorList( DmeTime_t time, DmeTime_t sampleTime );

	void		SetupRenderState( DmeTime_t time, DmeTime_t sampleTime );
	void		SetupPuppetVisibility();
	void		SetupRenderFlags( int &flags );
	void		RenderLayoffFrame( DmeTime_t time, int nCurSample, int nNumTotalSamples, bool bEngineCameraEffects, bool bStereoLeft );
	bool		RenderInteractiveFrame( DmeTime_t time, int nCurSample, int nNumTotalSamples, bool bEngineCameraEffects );
	bool		ShouldShowResultToUser( int nCurSample, int nNumTotalSamples );
	void		RenderPosterTile( const RenderPosterInfo_t& info );
	void		RenderMonitor( int nCurSample, int nNumTotalSamples );
	void		UpdateSpotlight( DmeTime_t time, int nCurSample, int nNumTotalSamples );
	void		UpdateWorldRenderingForMap( bool bMapLoaded );

	void		ResolveRenderSettings();
	void		SetEngineFrameSync( bool bSync );
	Vector2D	GetJitter( const int nSample, const int nNumSamples );
	Vector2D	DepthOfFieldJitter( const int nSample );

	// Session settings for poster and movie properties
	template< class T >
	void SetSessionSetting( SessionSettingType_t sessionSettingType, const T &value, const char *strSetting );
	template< class T >
	void GetSessionSetting( SessionSettingType_t sessionSettingType, const T &value, const char *strSetting );
	CDmElement *GetSessionSettingElement( SessionSettingType_t sessionSettingType ) const;
	float GetSessionSettingFloat( SessionSettingType_t sessionSettingType, const char *strSetting, float flDefaultValue = 0.0f ) const;
	int  GetSessionSettingInt( SessionSettingType_t sessionSettingType, const char *strSetting, int nDefaultValue = -1 ) const;
	bool GetSessionSettingBool( SessionSettingType_t sessionSettingType, const char *strSetting ) const;
	DmeTime_t GetSessionSettingTime( SessionSettingType_t sessionSettingType, const char *strSetting ) const;
	DmeFramerate_t GetSessionSettingFramerate( SessionSettingType_t sessionSettingType, const char *strSetting ) const;
	const char *GetSessionSettingString( SessionSettingType_t sessionSettingType, const char *strSetting );

	// Lays off a single frame of the engine
	void		LayoffFrame( int nFrame, bool bStereoLeft );

	// Correct for non-16:9 aspect output sizes
	void		CorrectLayoffAspect( const Rect_t *destRect, Rect_t *srcRect );

	// Composites frames for layoff
	void		CompositeAndLayoffFrame( int nFrame, bool bStereoLeft );

	// Called to perform screen-space overlays
	void		RenderOverlaysFromClip( CDmeFilmClip *pFilmClip, DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect );

	// Called to perform screen-space effects
	void		RenderEffects( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect );
	void		RenderEffectsFromClip( CDmeFilmClip *pFilmClip, DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect );
	void		SetupStateForEffects( Rect_t &currentRect );
	void		CleanupStateForEffects( void );

	// Brutal hack for temp ents, particle systems, and portals
	bool ShouldRenderWithCamera( CDmeDag *pDag, CDmeCamera *&pFirstPersonCamera );
	void AddTempEntsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera = NULL );
	void RemoveAllTempEnts();
	void AddOldParticleSystemsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera = NULL );
	void RemoveAllOldParticleSystems();
	void AddParticleSystemsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera = NULL );
	void RemoveAllParticleSystems();
	void AddPortalsToSceneGraph( CDmeDag *pDag );
	void RemoveAllPortals();
	void AddGameEntityKeyValuesToSceneGraph( CDmeDag *pDag );
	void RemoveAllGameEntityKeyValues();
	void AddLightsToSceneGraph( CDmeDag *pDag );
	void RemoveAllLights( );
	void UpdateGameLightState();

	void UpdateGameElements( CDmeDag *pScene );
	void DeleteGameElements();

//	void ReloadSharedPresets();


	// TODO - after Karl's change, this should all happen through the game model, *not* through the puppet (which may not even exist), and so this can become a global function
	bool GetAttachment( CDmeGameModel *pGameModel, const char *pAttachmentName, matrix3x4_t &matLocalAttachment );

	CDmElement *GetUISettings() const;


private:
	enum DmRecordMode_t
	{
		RM_PLAYING_CLIP,
		RM_PLAYING_GAME,
		RM_RECORDING_GAME,
	};

	struct ThumbnailInfo_t
	{
		ThumbnailInfo_t() :
			clip( 0 ),
			bitmapChecked( false ),
			validBitmap( false ),
			forceRebuild( false )
		{
		}

		CDmeFilmClip	*clip;
		bool		bitmapChecked;
		bool		validBitmap;
		bool		forceRebuild;

		static bool LessFunc( const ThumbnailInfo_t& lhs, const ThumbnailInfo_t& rhs )
		{
			return lhs.clip < rhs.clip;
		}
	};

// ROOT INFO
	bool								m_bValid;
	bool								m_bDirty;
	bool								m_bNewMovie;
	bool								m_bWaitingForLevelLoad;
	bool								m_bInLevelInit;
	bool								m_bInLevelShutdown;

	CUtlVector< vgui::PHandle >			m_ChangeListeners;
	CUtlVector< vgui::PHandle >			m_SelectionListeners;
	bool								m_bSuppressSelectionChanged;
	bool								m_bSuppressRecording;
	bool								m_bRefreshEngineWindow;

	bool								m_bSnapping;
	bool								m_bFrameSnapping;
	TimeDisplayMode_t					m_timeDisplayMode;

	bool								m_bRebuildBitmaps;
	RebuildThumbnail_t					m_ThumbnailRebuild;
	CUtlRBTree< ThumbnailInfo_t >		m_ThumbNailInfo;
	
	CSFMSession							m_Session;
	CDmeHandle< CDmeFilmClip >			m_hCurrentMovie; 
	DmeClipStack_t						m_hClipStack;
	DmeClipStack_t						m_hSelectedClip[ NUM_SELECTION_TYPES ];

	char								m_szLastSnapReason[ 128 ];
	char								m_szPrevSnapReason[ 128 ];
	int									m_nLastSnapFrame;

	CUtlMap< ConVar*, CUtlString >		m_prevConVarValues;

// LAYOFF
	LayoffInfo_t						m_LayoffInfo;
	LayoffState_t						m_LayoffState;
	vgui::DHANDLE< CMovieLayoffProgress > m_hLayoffProgressDialog;

// POSTER RENDERING
	bool								m_bIsRenderingPoster;
	bool								m_bUpdateEngineWindow;
	bool                                m_bUpdateOnNextFrame;
	bool								m_bCacheFullSceneState;	// Full scene cached mode
	DmeTime_t							m_PosterTime;


// RECORDING
	DmeTime_t							m_recordStartTime; // time offset from game time to scrubber time when recording
	bool								m_bRecordingIntoClip;
	int									m_gameFOV;
	int									m_nPrerollSoundGuid;
	int									m_nPostrollSoundGuid;
	int									m_nNarrationFileIndex;
	HTOOLHANDLE							m_hEffectOwner;
	bool								m_bEffectViewModel;

	CUtlVector< DmElementHandle_t >		m_CurrentOperators;
	bool								m_bRecomputeOperators;
	bool								m_bInLayerRecording;

	CDmeHandle< CDmeFilmClip >			m_hRecordingClip;
	CDmeHandle< CDmeTrackGroup >		m_hRecordingTrackGroup;
	CDmeHandle< CDmeDag >				m_hRecordingScene;
	CDmeHandle< CDmeTrack >				m_hRecordingNarrationTrack;

	
	RecordingOptionsFlags_t				m_entityRecordFlags;

	DmRecordMode_t						m_cameraPosRecordMode;
	DmRecordMode_t						m_cameraRotRecordMode;
	DmRecordMode_t						m_cameraFovRecordMode;
	DmRecordMode_t						m_soundRecordMode;
	DmRecordMode_t						m_narrationRecordMode;

	PlayWrapMode_t						m_playWrapMode;
	bool								m_bIsHeadFixed;
	HMIDIIN								m_hMidiIn;
	MIDIHDR								m_midiHdr;
	DmeTime_t							m_lastSetTime;
	bool								m_bDelayedSetTime;

	ShotRecordState_t					*m_pShotRecordState;

	CUtlDict< MOVIEMSGHANDLERFUNC, unsigned short >	m_MsgHandlers;

	CUtlVector< KeyValues* >			m_kvSoundEvents;
	CUtlVector< std::pair< HTOOLHANDLE, KeyValues* > > m_materialEvents;
	CUtlMap< CDmeDag*, CDmePuppet* >	m_puppets;
	CUtlRBTree< DmeEntityLog_t* >		m_entityLog;
	CUtlRBTree< HTOOLHANDLE >			m_createdEntities;
	CUtlRBTree< SoundState_t >			m_playingSounds;
	CUtlRBTree< SoundState_t >			m_recordingSounds;
	CUtlVector< CDmeChannel* >			m_RecordedTempEntChannels;
	CDmeChannelsClip*					m_pRecordedActiveMonitorChannelsClip;
	CUtlVector< DmElementHandle_t >		m_tempents;
	CUtlVector< DmeOldParticleSystemLog_t >	m_RecordedOldParticleSystems;
	CUtlVector< DmeParticleSystemLog_t >	m_RecordedParticleSystems;
 	CUtlVector< DmElementHandle_t >		m_OldParticleSystems;
	CUtlVector< DmElementHandle_t >		m_ParticleSystems;
	CUtlVector< SFMLightState_t >			m_Lights;
	CUtlVector< DmElementHandle_t >		m_Portals;
	struct GameEntityKeyValuesRecords_t
	{
		DmElementHandle_t kvElement;
		DmElementHandle_t parentDag;
	};
	CUtlVector< GameEntityKeyValuesRecords_t >		m_GameEntityKeyValues;
	CUtlMap< int, CDmeHandle< CDmeChannelsClip > > m_recordedFlashlights;

	CUtlSymbol							m_CurrentNarrationFile;
	DmeTime_t							m_narrationStartTime;
	DmeTime_t							m_PostNarrationResetTime;

// REPLAY DEMO RECORDING
	bool								m_bRecordingReplayDemo;

// SIMULATION
	bool								m_bWorkCameraActive;
	CDmeHandle< CDmeLight >				m_hLightUsedAsCamera;
	CDmeHandle< CDmeCamera, HT_STRONG >	m_hWorkCamera;
	CDmeHandle< CDmeCamera >			m_hCurrentCamera;
	Simulation_t						m_Simulation;
	bool								m_bWorkCameraFrozen;
	CDmeHandle< CDmeDag >				m_hWorkCameraParent;

	struct AppSettings_t
	{
		AppSettings_t() :
			m_bSyncEngineFramerate( false ),
			m_bShowFocalPlane( false ),
			m_bShowCameraFrustum( false ),
			m_bShowViewTargets( false ),
			m_bStereoFlip( false )
		{
		}
		bool m_bSyncEngineFramerate;
		bool m_bShowFocalPlane;
		bool m_bShowCameraFrustum;
		bool m_bShowViewTargets;
		bool m_bStereoFlip;
	};

	AppSettings_t m_appSettings;

// RENDERING
	// These fields are used to determine if the camera has changed
	// so that we can stop or start doing blur
	DmeTime_t	m_lastRenderTime;

	bool	m_bCameraDirty : 1;
	bool	m_bForceToolCamera : 1;
	bool	m_bDrawPuppetsInGame : 1;
	bool	m_bDrawHUD : 1;
	bool	m_bViewPlayerCam : 1;
	bool	m_bRecordStationary : 1;
	bool	m_bTeleportSetsFOV : 1;
	bool	m_bTriggerTempEntsOnDeactivate : 1;
	bool	m_bForceFocalPlaneDrawing : 1;
	bool	m_bMovingFocalPlane : 1;
	bool	m_bLightingEnabled : 1;
	bool	m_bShowTransformManipulatorDepthPlane : 1;

	float	m_flFocalPlaneDistance;
	int		m_nFocalPlaneDragTime;

	int			m_nCurrentSample;		// Current sample (cuts across time, DoF and AA)
	DmeTime_t	m_curSampleTime;		// Current sample time
	DmeTime_t	m_timeStepSize;			// Amount of time between time samples

	CUtlVector< DmElementHandle_t > m_TransformManipulatorChannels;
	CUtlVector< KeyValues * >		m_ProceduralPresetData;
	int								m_nProceduralPresetDataType;

	CDmeHandle< CDmeTransform > m_OrthoTransform;
};


//-----------------------------------------------------------------------------
// Purpose: Returns the number of selected clips of a particular type
//-----------------------------------------------------------------------------
template< class clipType >
inline int CMovieDoc::NumSelectedClips( SelectionType_t type )
{
	DmeClipStack_t& selection = m_hSelectedClip[ (int)type ];
	int match = 0;
	int c = selection.GetClipCount();
	for ( int i = 0 ; i < c; ++i )
	{
		CDmeClip *clip = selection.GetClip( i );
		if ( CastElement< clipType >( clip ) )
		{
			++match;
		}
	}
	return match;
}

template< class T >
bool IFM_ClipStartLessFunc( T * const & lhs, T * const & rhs )
{
	return ((T *)lhs)->GetStartTime() < ((T *)rhs)->GetStartTime();
}

//-----------------------------------------------------------------------------
// Purpose: Returns a list of selected clips
//-----------------------------------------------------------------------------
template< class clipType >
inline void CMovieDoc::GetSelectedClips( SelectionType_t type, CUtlVector< clipType * >& list, bool bSortByTime )
{
	DmeClipStack_t& selection = m_hSelectedClip[ (int)type ];

	list.RemoveAll();
	int c = selection.GetClipCount();
	list.EnsureCapacity( c );

	if ( !bSortByTime )
	{
		int i;
		for ( i = 0; i < c; ++i )
		{
			clipType *pClip = CastElement< clipType >( selection.GetClip( i ) );
			if ( pClip )
			{
				list.AddToTail( pClip );
			}
		}
		return;
	}

	CUtlRBTree< clipType *, int > sorted( 0, 0, IFM_ClipStartLessFunc< clipType > );

	int i;
	for ( i = 0; i < c; ++i )
	{
		clipType *pClip = CastElement< clipType >( selection.GetClip( i ) );
		if ( pClip )
		{
			sorted.Insert( pClip );
		}
	}

	// Now add to actual list
	for ( i = sorted.FirstInorder(); i != sorted.InvalidIndex(); i = sorted.NextInorder( i ) )
	{
		list.AddToTail( sorted[ i ] );
	}
}

template< class clipType >
inline clipType* CMovieDoc::GetLastSelectedClip( SelectionType_t type )
{
	DmeClipStack_t& selection = m_hSelectedClip[ (int)type ];

	int c = selection.m_clips.Count();
	for ( int i = c; --i >= 0; )
	{
		clipType *pClipType = CastElement< clipType >( selection.m_clips[ i ] );
		if ( pClipType )
			return pClipType;
	}

	return NULL;
}

template< class T >
inline T *CMovieDoc::CreateClipOfType( const char *name, DmeTime_t start, DmeTime_t duration, DmeTime_t offset /*=DmeTime_t( 0 )*/, float scale /*=1.0f*/ )
{
	T *pNewClip = CreateElement< T >( name, GetFileId() );
	if ( pNewClip )
	{
		// Set parameters
		pNewClip->SetName( name );
		pNewClip->GetTimeFrame()->SetName( "timeframe" );

		pNewClip->SetStartTime( start );
		pNewClip->SetDuration( duration );
		pNewClip->SetTimeOffset( offset );
		pNewClip->SetTimeScale( scale );
	}

	return newClip;
}


//-----------------------------------------------------------------------------
// Inline methods related to rendering
//-----------------------------------------------------------------------------
inline bool CMovieDoc::IsDrawingPuppetsInGame() const
{
	return m_bDrawPuppetsInGame;
}


//-----------------------------------------------------------------------------
// Returns the file id
//-----------------------------------------------------------------------------
inline DmFileId_t CMovieDoc::GetFileId() const
{
	return m_Session.Root() ?  m_Session.Root()->GetFileId() : DMFILEID_INVALID;
}


//-----------------------------------------------------------------------------
// Method to get at various settings
//-----------------------------------------------------------------------------
template< class T >
inline const T& CMovieDoc::GetSettings( const char *pSettingName ) const
{
	return m_Session.GetSettings< T >( pSettingName );
}

inline CDmAttribute *CMovieDoc::GetSettingsAttribute( const char *pSettingName, DmAttributeType_t type )
{
	return m_Session.GetSettingsAttribute( pSettingName, type );
}

template< class T > 
inline void CMovieDoc::SetSettings( const char *pSettingName, const T& value )
{
	return m_Session.SetSettings< T >( pSettingName, value );
}


//-----------------------------------------------------------------------------
// Method to get at various settings
//-----------------------------------------------------------------------------
template< class E >
inline E* CMovieDoc::GetSettingsElement( const char *pSettingName ) const
{
	return m_Session.GetSettingsElement< E >( pSettingName );
}


//-----------------------------------------------------------------------------
// Purpose: Simple helper class to disable OnDataChanged from current scope
//-----------------------------------------------------------------------------
class CDisableSelectionChangedScopeGuard
{
public:
	CDisableSelectionChangedScopeGuard( CMovieDoc *doc ) :
		m_pDoc( doc )
	{
		if ( m_pDoc )
		{
			m_bOldValue = m_pDoc->IsSuppressingSelectionChanged();
			m_pDoc->SetSuppressingSelectionChanged( true );
		}
	};
	~CDisableSelectionChangedScopeGuard()
	{
		if ( m_pDoc )
		{
			m_pDoc->SetSuppressingSelectionChanged( m_bOldValue );
		}
	}

	void		Release()
	{
		// Releases the guard...
		if ( m_pDoc )
		{
			m_pDoc->SetSuppressingSelectionChanged( m_bOldValue );
		}
		m_pDoc = NULL;
	}

private:
	CMovieDoc	*m_pDoc;
	bool		m_bOldValue;
};


//-----------------------------------------------------------------------------
// Purpose: Simple helper class to disable recording from current scope
//-----------------------------------------------------------------------------
class CSuppressRecordingScopeGuard
{
public:
	CSuppressRecordingScopeGuard( CMovieDoc *doc ) : m_pDoc( doc )
	{
		if ( m_pDoc )
		{
			m_bOldValue = m_pDoc->IsSuppressingRecording();
			m_pDoc->SetSuppressingRecording( true );
		}
	};

	~CSuppressRecordingScopeGuard()
	{
		if ( m_pDoc )
		{
			m_pDoc->SetSuppressingRecording( m_bOldValue );
		}
	}

	void Release()
	{
		// Releases the guard...
		if ( m_pDoc )
		{
			m_pDoc->SetSuppressingRecording( m_bOldValue );
		}
		m_pDoc = NULL;
	}

private:
	CMovieDoc	*m_pDoc;
	bool		m_bOldValue;
};

CDmeGameParticleSystem *CreateParticleSystem( CDmeDag *pParentDag, CDmeTrackGroup *pTrackGroup, const char *pName, const char *pParticleSystemType, DmeTime_t tStart, DmeTime_t tEmissionDuration, DmeTime_t tRenderDuration,
											 CDmeDag **ppParticleSystemParent = NULL, CDmeChannelsClip **ppChannelsClip = NULL, CDmeChannel **ppSimChannel = NULL );
CDmeGameTempEnt *CreateTempEnt( CDmeDag *pParent, CDmeTrackGroup *pTrackGroup, const char *pName, DmeTime_t time, CDmeChannel **ppActiveChannel = NULL );

#endif // BXMOVIEDOC_H
