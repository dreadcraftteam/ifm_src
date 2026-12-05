//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "ClipPlayer.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/RadioButton.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui_controls/ToggleButton.h"
#include "vgui_controls/Tooltip.h"
#include "vgui_controls/Slider.h"
#include "vgui_controls/ImagePanel.h"
#include "matsys_controls/AssetPicker.h"
#include "vgui/IVgui.h"
#include "vgui/IScheme.h"
#include "vgui/IInput.h"
#include "vgui/ISurface.h"
#include "vgui/KeyCode.h"
#include "vgui/MouseCode.h"
#include "vgui/Cursor.h"
#include "MovieDoc.h"
#include "datamodel/dmelement.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetransform.h"
#include "toolutils/enginetools_int.h"
#include "moviemaker.h"
#include "tier1/KeyValues.h"
#include "toolframework/ienginetool.h"
#include "midiutils.h"

#include <windows.h> // for midi code
#undef PostMessage
#undef SendMessage

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

class CSliderNoTicks : public vgui::Slider
{
	DECLARE_CLASS_SIMPLE( CSliderNoTicks, vgui::Slider );

public:
	CSliderNoTicks(Panel *parent, const char *panelName) : 
	  BaseClass( parent, panelName )
	{
	}

	virtual void Paint()
	{
		// Don't draw the ticks
		// Draw nob last so it draws over ticks.
		DrawNob();
	}

	virtual void OnMousePressed( MouseCode code )
	{
		if ( code == MOUSE_RIGHT )
		{
			// Reset to default
			SetValue( 75, true );
			return;
		}
		BaseClass::OnMousePressed( code );

	}
};

class CChooseMidiSource : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CChooseMidiSource, vgui::Frame );
public:
	CChooseMidiSource( vgui::Panel * parent, char const *className );
};

CChooseMidiSource::CChooseMidiSource( vgui::Panel * parent, char const *className )
: BaseClass( parent, className )
{
	SetSmallCaption( true );
	SetVisible( true );
	SetTitle( "Choose Midi Source", true );
	SetPaintEnabled( true );
	SetPaintBackgroundEnabled( true );
	SetSizeable( false );
	SetCloseButtonVisible( false );

	uint nMidiDevs = midiInGetNumDevs();
	Msg( "########################################\n" );
	Msg( "# %d midi devices found:\n", nMidiDevs );
	ComboBox *pMidiSourceList = new ComboBox( this, "MidiSource", nMidiDevs, false );
	for ( uint i = 0; i < nMidiDevs; ++i )
	{
		MIDIINCAPS caps;
		MMRESULT mmr = midiInGetDevCaps( i, &caps, sizeof( caps ) );
		Msg( "# %d:\tmid: %d\n# \tpid: %d\n# \tver: %d\n# \tname: %s\n", i, caps.wMid, caps.wPid, caps.vDriverVersion, caps.szPname );
		if ( mmr != MMSYSERR_NOERROR )
		{
			Warning( "ERROR in midiInGetDevCaps!\n" );
			break;
		}

		pMidiSourceList->AddItem( caps.szPname, new KeyValues( "data", "midiDeviceID", i ) );
	}
	Msg( "########################################\n" );

	pMidiSourceList->ActivateItemByRow( 0 );
	pMidiSourceList->AddActionSignalTarget( parent );

	LoadControlSettings( "resource/BxChooseMidiSource.res" );

	MoveToCenterOfScreen();
	//	AddActionSignalTarget( this );
	SetKeyBoardInputEnabled( true );
}

class CRecordDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CRecordDialog, vgui::Frame );
public:
	CRecordDialog( vgui::Panel * parent, char const *className );
	virtual void OnThink();
private:
};

CRecordDialog::CRecordDialog( vgui::Panel * parent, char const *className )
	: BaseClass( parent, className )
{
	SetSmallCaption( true );
	SetVisible( false );
	SetTitle( "#SFM_RecordGame_Title", true );
	SetPaintEnabled(true);
	SetPaintBackgroundEnabled(true);
	SetSizeable( false );
	SetCloseButtonVisible( false );
	LoadControlSettings( "resource/BxRecordGame.res" );
	MoveToCenterOfScreen();
//	AddActionSignalTarget( this );
	SetKeyBoardInputEnabled( true );
}

bool IsButtonSelected( Panel *pPanel )
{
	Button *pButton = dynamic_cast< Button* >( pPanel );
	return pButton != NULL && pButton->IsSelected();
}

void EnableAndSetButtonIfDisabled( Panel *pPanel, bool bEnable, bool bSet )
{
	Button *pButton = dynamic_cast< Button* >( pPanel );
	if ( pButton == NULL )
		return;

	pButton->SetEnabled( bEnable );
	if ( !bEnable )
	{
		pButton->SetSelected( bSet );
	}
}

void GetTextEntryText( Panel *pPanel, char *pText, int nSize )
{
	if ( pText == NULL || nSize < 1 )
		return;

	TextEntry *pTextEntry = dynamic_cast< TextEntry* >( pPanel );
	if ( pTextEntry )
	{
		pTextEntry->GetText( pText, nSize );
	}
	else
	{
		pText[ 0 ] = '\0';
	}
}

void SetTextEntryText( Panel *pPanel, const char *pText )
{
	TextEntry *pTextEntry = dynamic_cast< TextEntry* >( pPanel );
	if ( pTextEntry )
	{
		pTextEntry->SetText( pText );
	}
}

void CRecordDialog::OnThink()
{
	BaseClass::OnThink();

	if ( !IsVisible() )
		return;

	Panel *pDemLabel  = FindChildByName( "ChooseDemLabel" );
	Panel *pDemText   = FindChildByName( "ChooseDemText" );

	char pDemName[ 256 ];
	GetTextEntryText( pDemText, pDemName, sizeof( pDemName ) );
	bool hasDem = pDemName[ 0 ] != 0;

	Panel *pMapLabel  = FindChildByName( "ChooseMapLabel" );
	Panel *pMapText   = FindChildByName( "ChooseMapText" );
	Panel *pMapButton = FindChildByName( "ChooseMapButton" );
	Panel *pShotText  = FindChildByName( "ShotText" );
	Panel *pViewPlayerCamButton = FindChildByName( "ViewPlayerCam" );

	char pMapName[ 256 ];
	GetTextEntryText( pMapText, pMapName, sizeof( pMapName ) );
	bool hasMap = !hasDem && pMapName[ 0 ] != 0; // demo recording takes precedence

	pMapLabel->SetEnabled( !hasDem );
	pMapText->SetEnabled( !hasDem );
	pMapButton->SetEnabled( !hasDem );

	pDemLabel->SetEnabled( !hasMap );
	pDemText->SetEnabled( !hasMap );

	bool bRecordCameraPos	= IsButtonSelected( FindChildByName( "RecordCameraPos" ) );
	bool bRecordCameraRot	= IsButtonSelected( FindChildByName( "RecordCameraRot" ) );
	bool bRecordCameraFOV	= IsButtonSelected( FindChildByName( "RecordCameraFOV" ) );
	bool bRecordPlayers		= IsButtonSelected( FindChildByName( "RecordPlayers" ) );
	bool bRecordCombatChars	= IsButtonSelected( FindChildByName( "RecordCombatChars" ) );
	bool bRecordProps		= IsButtonSelected( FindChildByName( "RecordProps" ) );
	bool bRecordMiscEnts	= IsButtonSelected( FindChildByName( "RecordMiscEnts" ) );
	bool bRecordEffects		= IsButtonSelected( FindChildByName( "RecordEffects" ) );
	bool bRecordSprites		= IsButtonSelected( FindChildByName( "RecordSprites" ) );
	bool bRecordSounds		= IsButtonSelected( FindChildByName( "RecordSounds" ) );
	bool bRecordNarration	= IsButtonSelected( FindChildByName( "RecordNarration" ) );
	bool bViewPlayerCam		= IsButtonSelected( pViewPlayerCamButton );

	bool bRecordCamera = bRecordCameraPos || bRecordCameraRot || bRecordCameraFOV;
	bool bRecordWorld = bRecordPlayers || bRecordCombatChars || bRecordProps || bRecordMiscEnts || bRecordEffects || bRecordSprites;

	EnableAndSetButtonIfDisabled( pViewPlayerCamButton, !bRecordCamera, true );

	EnableAndSetButtonIfDisabled( FindChildByName( "NoClip" ), bViewPlayerCam, false );

	EnableAndSetButtonIfDisabled( FindChildByName( "RecordStationary" ), bRecordPlayers || bRecordProps || bRecordMiscEnts, false );

	bool bRecordNarrationOnly = !bRecordCamera && !bRecordWorld && !bRecordSounds && bRecordNarration;
	pShotText->SetEnabled( !bRecordNarrationOnly );
	EnableAndSetButtonIfDisabled( FindChildByName( "RecordNarrationFromStart" ), bRecordNarrationOnly, false );
}

//-----------------------------------------------------------------------------
// ClipPlayer:
//		panel of vcr controls
//-----------------------------------------------------------------------------

vgui::Frame			*ClipPlayer::s_pRecordGameDialog	= NULL;
CAssetPickerFrame	*ClipPlayer::s_pBspPickerFrame		= NULL;
vgui::Frame			*ClipPlayer::s_pMidiSourceDialog	= NULL;

ClipPlayer::ClipPlayer(Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_pDoc( NULL )
{
	SetPaintEnabled(true);
	SetPaintBackgroundEnabled(true);

	SetVisible( true );

	LoadControlSettings("Resource\\BxClipPlayer.res");

	m_pFirstFrame		= dynamic_cast< Button* >( FindChildByName( "FirstFrame" ) );
	m_pPrevClipTop		= dynamic_cast< Button* >( FindChildByName( "PrevClipTop" ) );
	m_pPrevFrame		= dynamic_cast< Button* >( FindChildByName( "PrevFrame" ) );

	m_pTogglePlayback	= dynamic_cast< Button* >( FindChildByName( "PlayPause" ) );
	m_pRecordGame		= dynamic_cast< Button* >( FindChildByName( "GameRec" ) );

	m_pNextFrame		= dynamic_cast< Button* >( FindChildByName( "NextFrame" ) );
	m_pNextClipTop		= dynamic_cast< Button* >( FindChildByName( "NextClipTop" ) );
	m_pLastFrame		= dynamic_cast< Button* >( FindChildByName( "LastFrame" ) );

	m_pTrackMidiTime	= dynamic_cast< Button* >( FindChildByName( "TrackMidiTime" ) );

	m_pRepeatType		= dynamic_cast< Button* >( FindChildByName( "RepeatType" ) );

	SetKeyBoardInputEnabled( false );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	g_pMovieMaker->AddDocumentChangedListener( this );
}

void ClipPlayer::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pFirstFrame->SetTextInset( 0, -5 );
	m_pPrevFrame->SetTextInset( 0, -5 );
	m_pTogglePlayback->SetTextInset( 0, -5 );
	m_pNextFrame->SetTextInset( 0, -5 );
	m_pRecordGame->SetTextInset( 0, -5 );
	m_pLastFrame->SetTextInset( 0, -5 );

	m_pTrackMidiTime->SetTextInset( 0, -5 );

	m_pPrevClipTop->SetTextInset( -2, 0 );
	m_pNextClipTop->SetTextInset( -2, 0 );

	// set record button to be red
	Color fg( 255, 0, 0, 255 );
	Color bg( 0, 0, 0, 0 );
	m_pRecordGame->SetFgColor( fg );
	m_pRecordGame->SetBgColor( bg );
	m_pRecordGame->SetDefaultColor( fg, bg );
	m_pRecordGame->SetArmedColor( fg, bg );
	m_pRecordGame->SetDepressedColor( fg, bg );

	IImage *pRepeatImage = NULL;
	CMovieDoc::PlayWrapMode_t playMode = m_pDoc == NULL ? CMovieDoc::PLAY_ONCE : m_pDoc->GetPlayWrapMode();
	switch ( playMode )
	{
	case CMovieDoc::PLAY_ONCE:
		pRepeatImage = scheme()->GetImage( "resource/icon_play_once", false );
		break;
	case CMovieDoc::PLAY_LOOP:
		pRepeatImage = scheme()->GetImage( "resource/icon_play_loop", false );
		break;
	case CMovieDoc::PLAY_BOUNCE:
		pRepeatImage = scheme()->GetImage( "resource/icon_play_bounce", false );
		break;
	}
	pRepeatImage->SetSize( 16, 16 );
	m_pRepeatType->SetTextInset( 1, 1 );

//	m_pRepeatType->ClearImages();
	m_pRepeatType->SetImageAtIndex( 0, pRepeatImage, 0 );
}

void ShiftPanel( Panel *pPanel, int dx, int dy )
{
	int x, y;
	pPanel->GetPos( x, y );
	pPanel->SetPos( x + dx, y + dy );
}

void ClipPlayer::PerformLayout()
{
	BaseClass::PerformLayout();

	// center vcr buttons (but not repeat type button)
	int unused, left, right;
	m_pFirstFrame->GetPos( left, unused );
	m_pLastFrame->GetPos( right, unused );
	right += m_pLastFrame->GetWide();
	int width = right - left;
	int dx = ( GetWide() - width ) / 2 - left;

	ShiftPanel( m_pFirstFrame, dx, 0 );
	ShiftPanel( m_pPrevClipTop, dx, 0 );
	ShiftPanel( m_pPrevFrame, dx, 0 );

	ShiftPanel( m_pTogglePlayback, dx, 0 );
	ShiftPanel( m_pRecordGame, dx, 0 );

	ShiftPanel( m_pNextFrame, dx, 0 );
	ShiftPanel( m_pNextClipTop, dx, 0 );
	ShiftPanel( m_pLastFrame, dx, 0 );

}

void ClipPlayer::OnTick()
{
	BaseClass::OnTick();

	m_pFirstFrame->SetEnabled( true );
	m_pPrevClipTop->SetEnabled( true );
	m_pPrevFrame->SetEnabled( true );
	m_pNextFrame->SetEnabled( true );
	m_pNextClipTop->SetEnabled( true );
	m_pLastFrame->SetEnabled( true );

	if ( !m_pDoc )
	{
		// Update text
		m_pTogglePlayback->SetEnabled( false );
		m_pTogglePlayback->SetText( "R" );

		m_pRecordGame->SetEnabled( false );
//		m_pRecordGame->SetText( "Z" );
		return;
	}

	if ( m_pDoc->IsPreparingToRecord() )
	{
		m_pFirstFrame->SetEnabled( false );
		m_pPrevClipTop->SetEnabled( false );
		m_pPrevFrame->SetEnabled( false );
		m_pNextFrame->SetEnabled( false );
		m_pNextClipTop->SetEnabled( false );
		m_pLastFrame->SetEnabled( false );

		m_pTogglePlayback->SetEnabled( false );
		m_pTogglePlayback->SetText( "R" );
		m_pRecordGame->SetEnabled( false );
		return;
	}

	if ( m_pDoc->IsScrubbing() || m_pDoc->IsLayingOffMovie() )
	{
		m_pTogglePlayback->SetEnabled( false );
		m_pTogglePlayback->SetText( "R" );

		m_pRecordGame->SetEnabled( false );
//		m_pRecordGame->SetText( "Z" );
		return;
	}

	// Update text
	m_pTogglePlayback->SetEnabled( true );
	m_pTogglePlayback->SetText( m_pDoc->IsPaused() ? "R" : "P" );

	m_pTrackMidiTime->SetText( m_pDoc->IsTrackingMidiTime() ? "P" : "R" );

	m_pRecordGame->SetEnabled( true );
	m_pRecordGame->SetText( m_pDoc->IsRecordingGameOrNarration() ? "T" : "Z" );
}

void ClipPlayer::CreateRecordDialog()
{
// create record game dialog
	if ( s_pRecordGameDialog || s_pBspPickerFrame )
		return;

	s_pRecordGameDialog = new CRecordDialog( g_pMovieMaker, "RecordGame" );

	// create bsp picker dialog
	s_pBspPickerFrame = new CAssetPickerFrame( s_pRecordGameDialog, "Choose Map", "BSP Files", "bsp", "maps", "bspName" );
	s_pBspPickerFrame->SetVisible( false );
	s_pBspPickerFrame->SetSmallCaption( true );
	s_pBspPickerFrame->SetDeleteSelfOnClose( false ); // the default is true
	s_pBspPickerFrame->AddActionSignalTarget( this );
	s_pBspPickerFrame->SetKeyBoardInputEnabled( true );

	TextEntry *pMapText = dynamic_cast< TextEntry* >( s_pRecordGameDialog->FindChildByName( "ChooseMapText" ) );
	if ( pMapText )
	{
		pMapText->RequestFocus();
	}
}

void ClipPlayer::OnCommand( char const *cmd )
{
	if ( !m_pDoc )
	{
		BaseClass::OnCommand( cmd );
		return;
	}

	if ( !Q_stricmp( cmd, "OnPlayPause" ) )
	{
		m_pDoc->OnPlayPauseToggled();
		return;
	}

	if ( !Q_stricmp( cmd, "OnFirstFrame" ) )
	{
		m_pDoc->OnFirstFrame();
		return;
	}
	
	if ( !Q_stricmp( cmd, "OnPrevFrame" ) )
	{
		m_pDoc->OnPrevFrame();
		return;
	}
	
	if ( !Q_stricmp( cmd, "OnNextFrame" ) )
	{
		m_pDoc->OnNextFrame();
		return;
	}

	if ( !Q_stricmp( cmd, "OnShowRecordGameDialog" ) )
	{
		if ( m_pDoc->IsRecordingGameOrNarration() )
		{
			m_pDoc->OnFinishedRecordEntities();
			return;
		}

		CreateRecordDialog();
		s_pRecordGameDialog->AddActionSignalTarget( this );

		const char *pMapName = m_pDoc->GetMapName();
		if ( pMapName == NULL || pMapName[ 0 ] == '\0' )
		{
			pMapName = enginetools->GetCurrentMap();
		}
		char map[ 256 ];
		Q_FileBase( pMapName, map, sizeof( map ) );

		SetTextEntryText( s_pRecordGameDialog->FindChildByName( "ChooseMapText" ), map );

		CDmeFilmClip *pShot = m_pDoc->GetCurrentShot();
		SetTextEntryText( s_pRecordGameDialog->FindChildByName( "ShotText" ), pShot ? pShot->GetName() : "shot" );

		CDmeFilmClip *pMovie = m_pDoc->GetCurrentMovie();
		SetTextEntryText( s_pRecordGameDialog->FindChildByName( "SequenceText" ), pMovie ? pMovie->GetName() : "sequence" );

		s_pRecordGameDialog->SetVisible( true );
		s_pRecordGameDialog->SetEnabled( true );
		s_pRecordGameDialog->MoveToFront();

		s_pRecordGameDialog->InvalidateLayout();
		s_pRecordGameDialog->RequestFocus();

		vgui::input()->SetAppModalSurface( s_pRecordGameDialog->GetVPanel() );
		return;
	}
	
	if ( !Q_stricmp( cmd, "OnPrevClipTop" ) )
	{
		m_pDoc->OnClipTop();
		return;
	}
	
	if ( !Q_stricmp( cmd, "OnNextClipTop" ) )
	{
		m_pDoc->OnNextClipTop();
		return;
	}
	
	if ( !Q_stricmp( cmd, "OnLastFrame" ) )
	{
		m_pDoc->OnLastFrame();
		return;
	}
	
	if ( !Q_stricmp( cmd, "RepeatType" ) )
	{
		// TODO - clean this all up with a MultiStateImageButton class or something

		CMovieDoc::PlayWrapMode_t playMode = m_pDoc->GetPlayWrapMode();

		IImage *pRepeatImage = NULL;
		switch ( playMode )
		{
		case CMovieDoc::PLAY_ONCE:
			playMode = CMovieDoc::PLAY_LOOP;
			pRepeatImage = scheme()->GetImage( "resource/icon_play_loop", false );
			break;
		case CMovieDoc::PLAY_LOOP:
			playMode = CMovieDoc::PLAY_BOUNCE;
			pRepeatImage = scheme()->GetImage( "resource/icon_play_bounce", false );
			break;
		case CMovieDoc::PLAY_BOUNCE:
			playMode = CMovieDoc::PLAY_ONCE;
			pRepeatImage = scheme()->GetImage( "resource/icon_play_once", false );
			break;
		}
		m_pDoc->SetPlayWrapMode( playMode );

		pRepeatImage->SetSize( 16, 16 );
		m_pRepeatType->SetTextInset( 1, 1 );

		//	m_pRepeatType->ClearImages();
		m_pRepeatType->SetImageAtIndex( 0, pRepeatImage, 0 );
		return;
	}

	if ( !Q_stricmp( cmd, "TrackMidiTime" ) )
	{
		bool bTrack = m_pDoc->IsTrackingMidiTime();
		if ( bTrack )
		{
			m_pDoc->StopTrackingMidiTime();
		}
		else
		{
			if ( !s_pMidiSourceDialog )
			{
				s_pMidiSourceDialog = new CChooseMidiSource( this, "ChooseMidiSource" );
			}

			s_pMidiSourceDialog->AddActionSignalTarget( this );

			s_pMidiSourceDialog->SetVisible( true );
			s_pMidiSourceDialog->SetEnabled( true );
			s_pMidiSourceDialog->MoveToFront();

			s_pMidiSourceDialog->InvalidateLayout();
			s_pMidiSourceDialog->RequestFocus();

			vgui::input()->SetAppModalSurface( s_pMidiSourceDialog->GetVPanel() );
		}
		return;
	}

	Msg( "ClipPlayer: unhandled message <%s> - handing off to base class\n", cmd );
	BaseClass::OnCommand( cmd );
}

void ClipPlayer::OnChooseMidiSource()
{
	if ( m_pDoc )
	{
		ComboBox *pComboBox = ( ComboBox* )s_pMidiSourceDialog->FindChildByName( "MidiSource" );
		Assert( pComboBox );
		if ( pComboBox )
		{
			KeyValues *pKV = pComboBox->GetActiveItemUserData();
			if ( pKV )
			{
				uint nMidiDeviceID = ( uint )pKV->GetInt( "midiDeviceID", -1 );
				m_pDoc->StartTrackingMidiTime( nMidiDeviceID );
			}
		}
	}

	s_pMidiSourceDialog->SetVisible( false );
	s_pMidiSourceDialog->RemoveActionSignalTarget( this );

	vgui::input()->ReleaseAppModalSurface();
}

void ClipPlayer::OnCancelChooseMidiSource()
{
	if ( m_pDoc )
	{
		if ( m_pDoc->IsTrackingMidiTime() )
		{
			m_pDoc->StopTrackingMidiTime();
		}
	}

	s_pMidiSourceDialog->SetVisible( false );
	s_pMidiSourceDialog->RemoveActionSignalTarget( this );

	vgui::input()->ReleaseAppModalSurface();
}

void ClipPlayer::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

void ClipPlayer::OnRecordGame()
{
	if ( m_pDoc )
	{
		char pMapName[ 256 ];
		GetTextEntryText( s_pRecordGameDialog->FindChildByName( "ChooseMapText" ), pMapName, sizeof( pMapName ) );

		char pDemName[ 256 ];
		GetTextEntryText( s_pRecordGameDialog->FindChildByName( "ChooseDemText" ), pDemName, sizeof( pDemName ) );

		char pShotName[ 256 ];
		GetTextEntryText( s_pRecordGameDialog->FindChildByName( "ShotText" ), pShotName, sizeof( pShotName ) );

		char pSequenceName[ 256 ];
		GetTextEntryText( s_pRecordGameDialog->FindChildByName( "SequenceText" ), pSequenceName, sizeof( pSequenceName ) );

		RecordingOptionsFlags_t nRecordFlags = RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordCameraPos" ) ) ? RECORD_CAMERA_POS : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordCameraRot" ) ) ? RECORD_CAMERA_ROT : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordCameraFOV" ) ) ? RECORD_CAMERA_FOV : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordPlayers"   ) ) ? RECORD_PLAYERS : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordCombatChars"   ) ) ? RECORD_COMBAT_CHARACTERS : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordProps"     ) ) ? RECORD_PROPS : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordMiscEnts"  ) ) ? RECORD_MISC_ENTITIES | RECORD_BRUSH_MODELS: RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordEffects"   ) ) ? RECORD_EFFECTS | RECORD_PARTICLE_SYSTEMS: RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordSprites"   ) ) ? RECORD_SPRITES : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordSounds"    ) ) ? RECORD_SOUNDS : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordNarration" ) ) ? RECORD_NARRATION : RECORD_NONE;
		nRecordFlags |= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordNarrationFromStart" ) ) ? RECORD_NARRATION_FROM_START : RECORD_NONE;

		bool bTeleportPlayer	= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "TeleportPlayer" ) );
		bool bViewPlayerCam		= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "ViewPlayerCam" ) );
		bool bRecordStationary	= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "RecordStationary" ) );
		bool bNoClip			= IsButtonSelected( s_pRecordGameDialog->FindChildByName( "NoClip" ) );

		EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
		if ( bNoClip != servertools->IsInNoClipMode( ( IClientEntity* )pPlayer ) )
		{
			enginetools->Command( "noclip" );
		}

		if ( bTeleportPlayer )
		{
			m_pDoc->TeleportPlayerToCamera();
		}
		m_pDoc->SetViewThroughPlayerCamera( bViewPlayerCam );
		m_pDoc->SetRecordStationaryEnts( bRecordStationary );

		// demo recording takes precedence
		if ( pDemName[ 0 ] )
		{
			m_pDoc->OnRecordDemo( pDemName, pSequenceName, pShotName, nRecordFlags );
		}
		else if ( pMapName[ 0 ] || ( ( nRecordFlags & ( RECORD_NARRATION | RECORD_NARRATION_FROM_START ) ) == nRecordFlags ) )
		{
			m_pDoc->OnRecordEntities( pMapName, pSequenceName, pShotName, nRecordFlags );
		}
		else
		{
			Warning( "Can't record, no map or demo name specified\n" );
		}
	}

	s_pRecordGameDialog->SetVisible( false );
	s_pRecordGameDialog->RemoveActionSignalTarget( this );

	vgui::input()->ReleaseAppModalSurface();
}

void ClipPlayer::OnCancelRecord()
{
	s_pRecordGameDialog->SetVisible( false );
	s_pRecordGameDialog->RemoveActionSignalTarget( this );

	vgui::input()->ReleaseAppModalSurface();
}

void ClipPlayer::OnShowBspPicker()
{
	CreateRecordDialog();

	s_pBspPickerFrame->DoModal();
}

void ClipPlayer::OnBspSelected( KeyValues *data )
{
	SetTextEntryText( s_pRecordGameDialog->FindChildByName( "ChooseMapText" ), data->GetString( "asset" ) );

	Button *pRecordButton = dynamic_cast< Button* >( s_pRecordGameDialog->FindChildByName( "Record" ) );
	Assert( pRecordButton );
	if ( pRecordButton )
	{
		pRecordButton->RequestFocus();
	}
}
