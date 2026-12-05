//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "ClipEditorBasePage.h"
#include "ClipEditorTimelinePage.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/MenuItem.h"
#include "vgui_controls/MessageBox.h"
#include "vgui_controls/TextImage.h"
#include "vgui/ISurface.h"
#include "vgui/IInput.h"
#include "vgui/IVGui.h"
#include "vgui/ISystem.h"
#include "KeyValues.h"
#include "MovieDoc.h"
#include "datamodel/dmelement.h"
#include "vgui_controls/tgaimagepanel.h"
#include "MouseMessageForwardingPanel.h"
#include "movieobjects/DmeCamera.h"
#include "movieobjects/DmeTimeFrame.h"
#include "movieobjects/DmeClip.h"
#include "movieobjects/DmeTransform.h"
#include "movieobjects/DmeChannel.h"
#include "movieobjects/DmeTrackGroup.h"
#include "movieobjects/DmeGameModel.h"
#include "vgui/Cursor.h"
#include "toolviewportpage.h"
#include "moviemaker.h"
#include "dme_controls/dmepicker.h"
#include "dme_controls/dmelogeditpanel.h"
#include "ifm_dragdrop.h"
#include "matsys_controls/picker.h"
#include "matsys_controls/colorpickerpanel.h"
#include "movieobjects/DmeAnimationSet.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystemutil.h"
#include "materialsystem/imesh.h"
#include "AnimationSetEditor.h"
#include "AnimSetAttributeSliderPanel.h"
#include "movieobjects/dmesound.h"
#include "toolutils/enginetools_int.h"
#include "vgui_controls/perforcefilelistframe.h"
#include "p4lib/ip4.h"
#include <ctype.h>
#include "tier2/fileutils.h"
#include "dmetransformpath.h"
#include "setsoundnamedialog.h"
#include "MouseDragOperation.h"
#include "ViewPortArea.h"
#include "vgui_controls/FileOpenDialog.h"
#include "tier1/fmtstr.h"
#include "movieobjects/DmeAnimationList.h"
#include "dme_controls/dmecontrols_utils.h"
#include "sfmobjects/sfmanimationsetutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

class CImportAnimationsDialog : public Frame
{
	DECLARE_CLASS_SIMPLE( CImportAnimationsDialog, Frame );

public:
	CImportAnimationsDialog( Panel *pParent, bool bExport );
	~CImportAnimationsDialog();

	// Inherited from Frame
	virtual void OnCommand( const char *pCommand );

	virtual void PerformLayout();

	// Purpose: Activate the dialog
	// The message "ImportAnimations" or "ExportAnimations" will be sent if something is picked.
	// You can pass in keyvalues to get added to the message also.
	void DoModal( CUtlVector< CDmeFilmClip* > &filmClips, KeyValues *pContextKeyValues = NULL );

private:
	MESSAGE_FUNC_PARAMS( OnChooseFile, "ChooseFile", pParams );
	MESSAGE_FUNC_PARAMS( OnFileSelected, "FileSelected", pParams );
	void OnPickSoundDirectory();

	// Deletes the message
	void CleanUpMessage();

	void AddRow( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet );

	bool m_bExport;

	Label *m_pClipHeader;
	Label *m_pAnimsetHeader;
	Label *m_pImportHeader;
	Label *m_pFilenameHeader;

	Button *m_pAutoGenerateFilenameButton;

	Button *m_pOkayButton;
	Button *m_pCancelButton;

	CUtlVector< Label* > m_clipLabels;
	CUtlVector< Label* > m_animsetLabels;
	CUtlVector< CheckButton* > m_importChecks;
	CUtlVector< TextEntry* > m_filenameText;
	CUtlVector< Button* > m_browseButtons;

	CUtlVector< CDmeHandle< CDmeFilmClip     > > m_clips;
	CUtlVector< CDmeHandle< CDmeAnimationSet > > m_animsets;

	KeyValues *m_pContextKeyValues;
};

CImportAnimationsDialog::CImportAnimationsDialog( Panel *pParent, bool bExport ) :
	BaseClass( pParent, "ImportAnimationsDialog" ),
	m_bExport( bExport), m_pContextKeyValues( NULL )
{
	SetTitle( bExport ? "Export Animations" : "Import Animations", true );
	m_pClipHeader     = new Label( this, "clipHeader",     "FilmClip" );
	m_pAnimsetHeader  = new Label( this, "animsetHeader",  "AnimationSet" );
	m_pImportHeader   = new Label( this, "importHeader", bExport ? "Export" : "Import" );
	m_pFilenameHeader = new Label( this, "filenameHeader", "Filename" );

	m_pAutoGenerateFilenameButton = bExport ? new Button( this, "autoNameButton", "Auto-Generate Filenames", this, "AutoGenerateFilenames" ) : NULL;

	m_pOkayButton   = new Button( this, "okayButton", "Ok", this, "Ok" );
	m_pCancelButton = new Button( this, "cancelButton", "Cancel", this, "Cancel" );
}

CImportAnimationsDialog::~CImportAnimationsDialog()
{
	CleanUpMessage();
}

void CImportAnimationsDialog::CleanUpMessage()
{
	if ( m_pContextKeyValues )
	{
		m_pContextKeyValues->deleteThis();
		m_pContextKeyValues = NULL;
	}
}

void CImportAnimationsDialog::OnChooseFile( KeyValues *pParams )
{
	FileOpenDialog *pFileOpenDialog = new FileOpenDialog( this, "Choose Animation File", !m_bExport, pParams->MakeCopy() );
	pFileOpenDialog->AddFilter( "*.dmx", "dmx file (*.dmx)", true );
	pFileOpenDialog->AddFilter( "*.*", "any file (*.dmx)", false );

	int nIndex = pParams->GetInt( "index", -1 );
	if ( nIndex >= 0 )
	{
		char startdir[ FILENAME_MAX ];
		char filename[ FILENAME_MAX ];
		m_filenameText[ nIndex ]->GetText( filename, sizeof( filename ) );
		V_ExtractFilePath( filename, startdir, sizeof( startdir ) );
		if ( !V_IsAbsolutePath( startdir ) )
		{
			char modpath[ FILENAME_MAX ];
			GetModSubdirectory( NULL, modpath, sizeof( modpath ) );

			char abspath[ FILENAME_MAX ];
			V_MakeAbsolutePath( abspath, sizeof( abspath ), startdir, modpath );
			pFileOpenDialog->SetStartDirectory( abspath );
		}
		else
		{
			pFileOpenDialog->SetStartDirectory( startdir );
		}
	}

	pFileOpenDialog->DoModal();
}

void CImportAnimationsDialog::OnFileSelected( KeyValues *pParams )
{
	const char *pFullPath = pParams->GetString( "fullpath" );
	KeyValues *pContextKV = pParams->FindKey( "ChooseFile" );
	if ( !pContextKV )
	{
		// no context => choosing automatic filename generation
		int nRows = m_clipLabels.Count();
		for ( int i = 0; i < nRows; ++i )
		{
			CDmeFilmClip *pClip = m_clips[ i ];
			CDmeAnimationSet *pAnimSet = m_animsets[ i ];
			if ( !pClip || !pAnimSet )
				continue;

			vgui::TextEntry *pFilenameText = m_filenameText[ i ];
			if ( !pFilenameText || pFilenameText->GetTextLength() > 0 )
				continue;

			m_importChecks[ i ]->SetSelected( true );

			pFilenameText->SetText( CFmtStr( "%s\\%s_%s.dmx", pFullPath, pClip->GetName(), pAnimSet->GetName() ) );
		}
		return;
	}

	int nIndex = pContextKV->GetInt( "index", -1 );
	m_filenameText[ nIndex ]->SetText( pFullPath );
}

void CImportAnimationsDialog::PerformLayout()
{
	int nClipLabelMaxWidth, nAnimsetLabelMaxWidth, nImportButtonLabelWidth, nHeight;
	m_pClipHeader   ->GetContentSize( nClipLabelMaxWidth     , nHeight );
	m_pAnimsetHeader->GetContentSize( nAnimsetLabelMaxWidth  , nHeight );
	m_pImportHeader ->GetContentSize( nImportButtonLabelWidth, nHeight );

	int nRows = m_clipLabels.Count();
	for ( int i = 0; i < nRows; ++i )
	{
		int nClipLabelWidth, nAnimsetLabelWidth;
		m_clipLabels   [ i ]->GetContentSize( nClipLabelWidth   , nHeight );
		m_animsetLabels[ i ]->GetContentSize( nAnimsetLabelWidth, nHeight );
		nClipLabelMaxWidth    = MAX( nClipLabelMaxWidth   , nClipLabelWidth    );
		nAnimsetLabelMaxWidth = MAX( nAnimsetLabelMaxWidth, nAnimsetLabelWidth );
	}

	nClipLabelMaxWidth += 5;
	nAnimsetLabelMaxWidth += 5;

	int nFilenameTextWidth = 300;

	int x0 = 5;
	int x1 = x0 + nClipLabelMaxWidth + 5;
	int x2 = x1 + nAnimsetLabelMaxWidth + 5;
	int x3 = x2 + nImportButtonLabelWidth + 5;
	int x4 = x3 + nFilenameTextWidth + 5;

	int y0 = 30;

	int nButtonWidth = 100, nButtonHeight = 18;
	if ( m_browseButtons.Count() > 0 )
	{
		m_browseButtons[ 0 ]->GetContentSize( nButtonWidth, nButtonHeight );
	}
	nButtonWidth += 5;
	nButtonHeight += 5;

	int nMinWidth = x4 + nButtonWidth + 5;
	int nMinHeight = y0 + ( nRows + 3 ) * nButtonHeight + 10;
	if ( m_pAutoGenerateFilenameButton )
	{
		nMinHeight += nButtonHeight + 10;
	}
	SetMinimumSize( nMinWidth, nMinHeight );
	if ( GetWide() > nMinWidth )
	{
		int dWidth = GetWide() - nMinWidth;
		x4 += dWidth;
		nFilenameTextWidth += dWidth;
		nMinWidth += dWidth;
	}

	m_pClipHeader    ->SetBounds( x0, y0, nClipLabelMaxWidth,		nButtonHeight );
	m_pAnimsetHeader ->SetBounds( x1, y0, nAnimsetLabelMaxWidth,	nButtonHeight );
	m_pImportHeader  ->SetBounds( x2, y0, nImportButtonLabelWidth,	nButtonHeight );
	m_pFilenameHeader->SetBounds( x3, y0, nFilenameTextWidth,		nButtonHeight );

	int nButtonBaseY = nMinHeight - 3 * nButtonHeight / 2 - 5;
	int nMid = nMinWidth / 2;

	if ( m_pAutoGenerateFilenameButton )
	{
		m_pAutoGenerateFilenameButton->SetBounds( nMid - 100, nButtonBaseY - nButtonHeight - 10, 200, nButtonHeight );
	}

	m_pOkayButton  ->SetBounds( nMid - 75, nButtonBaseY, 50, nButtonHeight );
	m_pCancelButton->SetBounds( nMid + 25, nButtonBaseY, 50, nButtonHeight );

	for ( int i = 0; i < nRows; ++i )
	{
		int y = y0 + nButtonHeight * ( i + 1 );
		m_clipLabels   [ i ]->SetBounds( x0, y, nClipLabelMaxWidth,		 nButtonHeight );
		m_animsetLabels[ i ]->SetBounds( x1, y, nAnimsetLabelMaxWidth,	 nButtonHeight );
		m_importChecks [ i ]->SetBounds( x2, y, nImportButtonLabelWidth, nButtonHeight );
		m_filenameText [ i ]->SetBounds( x3, y, nFilenameTextWidth,		 nButtonHeight );
		m_browseButtons[ i ]->SetBounds( x4, y, nButtonWidth,			 nButtonHeight );
	}

	BaseClass::PerformLayout();
}


void CImportAnimationsDialog::DoModal( CUtlVector< CDmeFilmClip* > &filmClips, KeyValues *pContextKeyValues )
{
	CleanUpMessage();

	int nClips = filmClips.Count();
	for ( int ci = 0; ci < nClips; ++ci )
	{
		CDmeFilmClip *pFilmClip = filmClips[ ci ];
		if ( !pFilmClip )
			continue;

		CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			AddRow( pFilmClip, pAnimSet );
		}
	}

	PerformLayout();

	m_pContextKeyValues = pContextKeyValues;
	BaseClass::DoModal();
}

void CImportAnimationsDialog::AddRow( CDmeFilmClip *pFilmClip, CDmeAnimationSet *pAnimSet )
{
	m_clips   .AddToTail( pFilmClip->GetHandle() );
	m_animsets.AddToTail( pAnimSet ->GetHandle() );

	int nCount = m_clipLabels.Count();
	m_clipLabels   .AddToTail( new Label( this, CFmtStr( "clipLabel_%d",    nCount ), pFilmClip->GetName() ) );
	m_animsetLabels.AddToTail( new Label( this, CFmtStr( "animSetLabel_%d", nCount ), pAnimSet ->GetName() ) );

	char relativepath[ FILENAME_MAX ];
	const char *pFilename = pAnimSet->GetValueString( "lastImportedFilename" );
	if ( pFilename && *pFilename )
	{
		if ( V_IsAbsolutePath( pFilename ) )
		{
			// we're assuming that the mod directory is game\mod, and that content is next to game
			if ( const char *pContent = V_stristr( pFilename, "\\content\\" ) )
			{
				V_strncpy( relativepath, "..\\..", sizeof( relativepath ) );
				V_strncat( relativepath, pContent, sizeof( relativepath ) );
				pFilename = relativepath;
			}
			else if ( const char *pGame = V_stristr( pFilename, "\\game\\" ) )
			{
				V_strncpy( relativepath, "..\\..", sizeof( relativepath ) );
				V_strncat( relativepath, pGame, sizeof( relativepath ) );
				pFilename = relativepath;
			}
		}
	}

	CheckButton *pImportCheck = new CheckButton( this, CFmtStr( "importToggle_%d", nCount ), "" );
	pImportCheck->SetSelected( pFilename && *pFilename );
	m_importChecks.AddToTail( pImportCheck );

	TextEntry *pFilenameText = new TextEntry( this, CFmtStr( "filenameText_%d", nCount ) );
	pFilenameText->SetText( pFilename );
	m_filenameText.AddToTail( pFilenameText );

	Button *pBrowseButton = new Button( this, CFmtStr( "browseButton_%d", nCount ), "Browse...", this );
	KeyValues *pButtonKV = new KeyValues( "ChooseFile", "index", nCount );
	pBrowseButton->SetCommand( pButtonKV );
	m_browseButtons.AddToTail( pBrowseButton );
}

void CImportAnimationsDialog::OnCommand( const char *pCommand )
{
	if ( !Q_stricmp( pCommand, "AutoGenerateFilenames" ) )
	{
		FileOpenDialog *pFileOpenDialog = new FileOpenDialog( this, "Choose Target Directory", FOD_SELECT_DIRECTORY, NULL );
		pFileOpenDialog->DoModal();
		return;
	}

	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		char modpath[ FILENAME_MAX ];
		GetModSubdirectory( NULL, modpath, sizeof( modpath ) );

		KeyValues *pActionKeys = new KeyValues( m_bExport ? "ExportAnimations" : "ImportAnimations" );

		int nImportedAnimations = 0;
		int nRows = m_clipLabels.Count();
		for ( int i = 0; i < nRows; ++i )
		{
			CDmeFilmClip *pClip = m_clips[ i ];
			CDmeAnimationSet *pAnimSet = m_animsets[ i ];
			if ( !pClip || !pAnimSet )
				continue;

			if ( !m_importChecks[ i ]->IsSelected() )
				continue;

			char fullpath[ FILENAME_MAX ];
			m_filenameText[ i ]->GetText( fullpath, sizeof( fullpath ) );
			if ( !*fullpath )
				continue;

			char *pFilename = fullpath;
			char relativepath[ FILENAME_MAX ];
			if ( V_IsAbsolutePath( fullpath ) )
			{
				V_MakeRelativePath( fullpath, modpath, relativepath, sizeof( relativepath ) );
				pFilename = relativepath;
			}

			SetElementKeyValue( pActionKeys, CFmtStr( "clip_%d"   , nImportedAnimations ), pClip    );
			SetElementKeyValue( pActionKeys, CFmtStr( "animset_%d", nImportedAnimations ), pAnimSet );
			pActionKeys->SetString( CFmtStr( "filename_%d", nImportedAnimations ), pFilename );
			++nImportedAnimations;
		}

		pActionKeys->SetInt( "animation_count", nImportedAnimations );

		if ( m_pContextKeyValues )
		{
			pActionKeys->AddSubKey( m_pContextKeyValues );
			m_pContextKeyValues = NULL;
		}

		CloseModal();
		PostActionSignal( pActionKeys );
		return;
	}

	if ( !Q_stricmp( pCommand, "Cancel" ) )
	{
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}




//-----------------------------------------------------------------------------
//
// Head position (current time)
//
//-----------------------------------------------------------------------------
class CHeadPosition : public Panel
{
	DECLARE_CLASS_SIMPLE( CHeadPosition, Panel );

public:
	enum HeadPosType_t
	{
		MOVE_SCRUB_ONLY = 0,
		MOVE_CURTIME_ONLY
	};

	// Constructor
	CHeadPosition( Panel *pParent, CClipEditorBasePage *parent, HeadPosType_t type );

	// Inherited from Panel
	virtual void ApplySchemeSettings( IScheme *pScheme );
//	virtual void PaintBackground();
	virtual void OnMousePressed( MouseCode code );
	virtual void OnMouseDoublePressed( MouseCode code );
	virtual void OnCursorMoved( int x, int y );
	virtual void OnMouseCaptureLost();
	virtual void OnMouseReleased( MouseCode code );

	void ManualPaint();

private:
	// Message handlers
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );

	HeadPosType_t				m_Type;
	CClipEditorBasePage			*m_pBasePage;
	bool						m_bDragging;
	DmeTime_t					m_startTime;
	int							m_nStartX;
	int							m_nStartHeadPosition;
	CMovieDoc					*m_pDoc;
	Color						m_CurrentTimeColor;
};


CHeadPosition::CHeadPosition( Panel *pParent, CClipEditorBasePage *page, HeadPosType_t type ) :
	BaseClass( pParent, "HeadPosition" ),
	m_Type( type ),
	m_pBasePage( page ),
	m_bDragging( false ),
	m_startTime( 0.0f ),
	m_nStartX( 0 ),
	m_nStartHeadPosition( 0 ),
	m_pDoc( 0 )
{
	SetKeyBoardInputEnabled( false );
	SetPaintEnabled( false );
	SetCursor( dc_sizewe );

	// Don't initiate a drag if mouse is on top of thumb
	SetBlockDragChaining( true );

	g_pMovieMaker->AddDocumentChangedListener( this );

	m_CurrentTimeColor = Color( 200, 200, 255, 255 );
}

void CHeadPosition::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	m_CurrentTimeColor = pScheme->GetColor( "IFM.CurrentTimeScrubber", m_CurrentTimeColor );
}

void DrawHeadMarker( int x, int y, int w, int h, bool bPointDown, Color color )
{
	surface()->DrawSetColor( color );
	surface()->DrawSetTexture( -1 );	// Bind the white material

	float x0 = x;
	float x1 = 0.5f + x + w / 2;
	float x2 = x + w;

	int y0 = 1;
	int y1 = h / 2;
	int y2 = h;

	Vertex_t verts[6];
	// Top marker?
	if ( bPointDown )
	{
		verts[0].Init( Vector2D( x2, y + y0 ) );
		verts[1].Init( Vector2D( x2, y + y1 ) );
		verts[2].Init( Vector2D( x1 + 1, y + y2 ) );
		verts[3].Init( Vector2D( x1 - 1, y + y2 ) );
		verts[4].Init( Vector2D( x0, y + y1 ) );
		verts[5].Init( Vector2D( x0, y + y0 ) );
	}
	else
	{
		verts[0].Init( Vector2D( x0, y + h - y0 ) );
		verts[1].Init( Vector2D( x0, y + h - y1 ) );
		verts[2].Init( Vector2D( x1 - 1, y + h - y2 ) );
		verts[3].Init( Vector2D( x1 + 1, y + h - y2 ) );
		verts[4].Init( Vector2D( x2, y + h - y1 ) );
		verts[5].Init( Vector2D( x2, y + h - y0 ) );
	}

	surface()->DrawTexturedPolygon( 6, verts );
}

void CHeadPosition::ManualPaint()
{
	int x, y;
	GetPos( x, y );

	int w, h;
	GetSize( w, h );

	Color color = m_CurrentTimeColor;
	if ( m_pDoc && m_pDoc->IsPreviewing() )
	{
		color[3] = 63;
	}
	DrawHeadMarker( x, y, w, h, m_Type == MOVE_SCRUB_ONLY, color );
}

void CHeadPosition::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

void CHeadPosition::OnMousePressed( MouseCode code )
{
	bool shiftdown = input()->IsKeyDown( KEY_LSHIFT ) ||  input()->IsKeyDown( KEY_RSHIFT );
	// Pass along to parent
	if ( code != MOUSE_LEFT || shiftdown )
	{
		CallParentFunction( new KeyValues("MousePressed", "code", code) );
		return;
	}

	if ( m_bDragging )
		return;

	m_bDragging = true;

	if ( m_Type != MOVE_CURTIME_ONLY )
	{
		m_pDoc->SetScrubbing( true );
	}
	input()->SetMouseCaptureEx( GetVPanel(), code );

	int x, y;
	input()->GetCursorPos( x, y );
	m_pBasePage->ScreenToLocal( x, y );

	m_nStartX = x;

	Panel* pParent = GetParent();
	while ( pParent && !pParent->IsKeyBoardInputEnabled() )
	{
		pParent = pParent->GetParent();
	}
	if ( pParent )
	{
		pParent->RequestFocus();
	}

	// Clicking this slider pauses playback
	if ( m_pDoc )
	{
		m_pDoc->Pause();
		m_nStartHeadPosition = m_pBasePage->GetPixelForHead();
		m_startTime = m_pDoc->GetTime();
	}
}

void CHeadPosition::OnMouseDoublePressed( MouseCode code )
{
}

void CHeadPosition::OnCursorMoved( int x, int y )
{
	if ( !m_bDragging )
	{
		CallParentFunction( new KeyValues( "MouseMoved", "x", x, "y", y ) );
		return;
	}

	input()->GetCursorPos( x, y );
	m_pBasePage->ScreenToLocal( x, y );

	if ( m_pDoc )
	{
		if ( m_Type != MOVE_CURTIME_ONLY )
		{
			m_pBasePage->OnHeadMoved( m_pBasePage->GetTimeForPixel( x ), m_startTime );
		}
		else
		{
			m_pBasePage->SetPixelForHead( m_nStartHeadPosition + x - m_nStartX );
		}
	}

	m_pBasePage->OnTimeChanged();
}

void CHeadPosition::OnMouseCaptureLost()
{
	if ( !m_bDragging )
		return;

	m_bDragging = false;
	m_pDoc->SetScrubbing( false );
}

void CHeadPosition::OnMouseReleased( MouseCode code )
{
	if ( m_bDragging )
	{
		m_bDragging = false;
		m_pDoc->SetScrubbing( false );
		input()->SetMouseCapture( 0 );

		CAppUndoScopeGuard guard( 0, "Move Time" );
		if ( g_pDataModel->IsUndoEnabled() )
		{
			if ( m_Type != MOVE_CURTIME_ONLY )
			{
				CUndoJumpToTime *pUndo = new CUndoJumpToTime( m_pBasePage, m_startTime, m_pDoc->GetTime(), m_nStartHeadPosition, m_pBasePage->GetPixelForHead() );
				g_pDataModel->AddUndoElement( pUndo );
			}
			else
			{
				CUndoMoveHead *pUndo = new CUndoMoveHead( m_pBasePage, m_nStartHeadPosition, m_pBasePage->GetPixelForHead() );
				g_pDataModel->AddUndoElement( pUndo );
			}
		}
		return;
	}

	CallParentFunction( new KeyValues( "MouseReleased", "code", code ) );
}


//-----------------------------------------------------------------------------
//
// Base class for clip editors
//
//-----------------------------------------------------------------------------
CClipEditorBasePage::CClipEditorBasePage( Panel *parent, const char *panelName ) :
	BaseClass( parent, panelName ),
	m_pDoc( NULL ),
	m_movieTime( -1 ),
	m_bTimeChangeLayout( false ),
	m_nTimeZeroPosition( 250 ),
	m_nCursorBlinkMsec( 400 )
{
	SetPostChildPaintEnabled( true );

	// ActivateBuildMode();
	ivgui()->AddTickSignal( GetVPanel(), 0 );

	g_pMovieMaker->AddDocumentChangedListener( this );
	
	m_pHeadPosition[0] = new CHeadPosition( this, this, CHeadPosition::MOVE_SCRUB_ONLY );
	m_pHeadPosition[1] = new CHeadPosition( this, this, CHeadPosition::MOVE_CURTIME_ONLY );
	m_pHeadPosition[0]->SetZPos( 3 );
	m_pHeadPosition[1]->SetZPos( 3 );
	m_pHeadPosition[0]->SetKeyBoardInputEnabled( false );
	m_pHeadPosition[1]->SetKeyBoardInputEnabled( false );

	m_CurrentTimeBarColor = Color( 50, 150, 255, 63 );

	m_Blink[ 0 ] = Color( 255, 255, 0, 255 );
	m_Blink[ 1 ] = Color( 100, 100, 100, 255 );

	g_pMovieMaker->AddPreviewChangedListener( this );
}

CClipEditorBasePage::~CClipEditorBasePage()
{
}

void CClipEditorBasePage::PositionHeadPositionMarker()
{
	int h = GetTall();
	DmeTime_t time( m_pDoc ? m_pDoc->GetTime() : DMETIME_ZERO );
	int pos = GetPixelForTime( time );
	if ( pos > SHRT_MAX || pos < SHRT_MIN )
	{
		Assert( 0 );
	}

	m_pHeadPosition[0]->SetPos( pos - HEAD_POSITION_HALF_WIDTH, 0 );
	m_pHeadPosition[0]->SetSize( HEAD_POSITION_WIDTH, HEAD_POSITION_HEIGHT );

	m_pHeadPosition[1]->SetPos( pos - HEAD_POSITION_HALF_WIDTH, h - HEAD_POSITION_HEIGHT );
	m_pHeadPosition[1]->SetSize( HEAD_POSITION_WIDTH, HEAD_POSITION_HEIGHT );
}

void CClipEditorBasePage::PerformLayout()
{
	BaseClass::PerformLayout();

	if ( !IsVisible() )
		return;

	// There is vgui bug where a page which is hidden behind other pages will be completely faded out, 
	// but its visible flag will remain set to true, we still don't want to update the page in that case.
	if ( GetAlpha() <= 0 )
		return;

	// this a little bit of a hack made necessary by the fact that we don't get a time changed notification until the following frame
	if ( m_pDoc && m_movieTime != m_pDoc->GetTime() )
	{
		OnTimeChanged();
	}

	int pixel = GetPixelForHead();
	if ( pixel < HEAD_POSITION_INSET || pixel >= GetWide() - HEAD_POSITION_INSET )
	{
		int newPixel = clamp( pixel, HEAD_POSITION_INSET, GetWide() - HEAD_POSITION_INSET - 1 );
		DmeTime_t time = GetTimeForPixel( newPixel );
		SetHeadTime( m_pDoc ? m_pDoc->SnapTimeToFrame( time, pixel < HEAD_POSITION_INSET ? ROUND_UP : ROUND_DOWN ) : time );
	}

	PositionHeadPositionMarker();
}

void CClipEditorBasePage::ReparentHeadPanel( Panel *pParent )
{
	m_pHeadPosition[0]->SetParent( pParent );
	m_pHeadPosition[1]->SetParent( pParent );

	// FIXME: Set Parent resets Keyboard Input Enabled
	m_pHeadPosition[0]->SetKeyBoardInputEnabled( false );
	m_pHeadPosition[1]->SetKeyBoardInputEnabled( false );
}

void CClipEditorBasePage::StartDraggingHead( int x, MouseCode code )
{
	SetHeadTime( m_pDoc->SnapTimeToFrame( GetTimeForPixel( x ) ) );
	PositionHeadPositionMarker();
	m_pHeadPosition[ 0 ]->OnMousePressed( code );
}

void CClipEditorBasePage::SetNonlinear( bool nonlinear )
{
}

void CClipEditorBasePage::OnKBZoomOut()
{
	if ( m_pDoc->GetClipStackDepth() > 1 )
	{
		OnZoomOut();
	}
}

void CClipEditorBasePage::OnZoomOut()
{
	if ( !m_pDoc )
		return;

	CAppNotifyScopeGuard sg( "CClipEditorBasePage::OnZoomOut", 0 );
	m_pDoc->PopCurrentClip( false );
	OnNewClip();
}

void CClipEditorBasePage::OnZoomIn( int clip )
{
	if ( !m_pDoc )
		return;

	DmElementHandle_t handle = (DmElementHandle_t)clip;

	CDmeClip *pClip = GetElement< CDmeClip >( handle );
	if ( !pClip )
		return;

	CAppNotifyScopeGuard sg( "CClipEditorBasePage::OnZoomIn", 0 );
	m_pDoc->PushCurrentClip( pClip );
	OnNewClip();
}

void CClipEditorBasePage::OnSetActive( int selectionType )
{
	g_pMovieMaker->OnSetActive( selectionType );
	OnNewClip();
}

void CClipEditorBasePage::OnKBInsertClip()
{
	if ( !m_pDoc )
		return;	

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	if ( selected.Count() == 1  )
	{
		KeyValues *kv = new KeyValues( "AddClipDialog", "startTime", selected[ 0 ]->GetEndTime().GetSeconds() );
		PostMessage( GetVPanel(), kv, 0 );
	}
}

void CClipEditorBasePage::OnKBRemoveClipRight()
{
	OnRemoveClip_( true, false, false );
}

void CClipEditorBasePage::OnKBRemoveClipLeft()
{
	OnRemoveClip_( false, false, false );
}

void CClipEditorBasePage::OnRemoveClip()
{
	OnRemoveClip_( true, false, false );
}

void CClipEditorBasePage::OnRemoveClipGap()
{
	OnRemoveClip_( true, true, false );
}

void CClipEditorBasePage::OnRemoveClipBlack()
{
	OnRemoveClip_( true, true, true );
}

void CClipEditorBasePage::OnRemoveClip_( bool bSelectRight, bool bLeaveGap, bool bInsertBlackSlug )
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	int c = selected.Count();
	if ( !c )
	{
		Warning( "Can't remove clips, nothing selected\n" );
		return;
	}
	
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	CDmeClip *pToSelect = NULL;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeTrack *pFilmTrack = pCurrentClip->GetFilmTrack();

	if ( pFilmTrack )
	{
		CDmeFilmClip *pCurrentFilmClip = CastElement<CDmeFilmClip>( pCurrentClip );
		Assert( pCurrentFilmClip );

		CUtlVector< ClipAssociation_t > association;
		if ( !bInsertBlackSlug && !bLeaveGap )
		{
			pCurrentFilmClip->BuildClipAssociations( association );
		}

		bool bCtrl = input()->IsKeyDown(KEY_LCONTROL) || input()->IsKeyDown(KEY_RCONTROL);
		for ( int i = 0; i < c; ++i )
		{
			if ( bSelectRight && ( i == c - 1 ) )
			{
				pToSelect = pFilmTrack->FindNextFilmClip( selected[ i ] );
			}
			else if ( !bSelectRight && ( i == 0 ) )
			{
				pToSelect = pFilmTrack->FindPrevFilmClip( selected[ i ] );
			}

			DmeTime_t oldStart = selected[ i ]->GetStartTime();
			DmeTime_t oldDuration = selected[ i ]->GetDuration();

			bool bShift = !bCtrl && !bLeaveGap;
			m_pDoc->RemoveClipFromMovie( m_pDoc->GetCurrentClip(), selected[ i ], bShift );

			if ( bInsertBlackSlug )
			{
				m_pDoc->InsertSlug( pFilmTrack, oldStart, oldStart + oldDuration ); 
			}
		}

		if ( !bInsertBlackSlug && !bLeaveGap )
		{
			pCurrentFilmClip->UpdateAssociatedClips( association );
		}
	}

	// Deal with all non-film clips
	for ( int i = 0; i < c; ++i )
	{
		if ( selected[ i ]->GetClipType() != DMECLIP_FILM )
		{
			m_pDoc->RemoveClipFromMovie( m_pDoc->GetCurrentClip(), selected[ i ], false );
		}
	}

	SetLastClickedClip( NULL );
	m_pDoc->ClearSelection( SELECT_MOVIE );
	if ( pToSelect )
	{
		m_pDoc->AddClipToSelection( SELECT_MOVIE, false, pToSelect );
	}

	guard.Release();
	selchanged.Release();
	m_pDoc->NotifySelectionChanged();
}

void CClipEditorBasePage::RemoveClipFromSelection( CDmeClip *clip )
{
	if ( !m_pDoc )
		return;

	m_pDoc->RemoveClipFromSelection( SELECT_MOVIE, clip );
}

void CClipEditorBasePage::AddClipToSelection( bool multi, CDmeClip *clip )
{
	if ( !m_pDoc )
	{
		return;
	}

	m_pDoc->AddClipToSelection( SELECT_MOVIE, multi, clip );

	if ( !multi )
	{
		SetLastClickedClip( clip );
	}
}


//-----------------------------------------------------------------------------
// Generate the list of names for the old + new files
//-----------------------------------------------------------------------------
void CClipEditorBasePage::GenerateRenameInfo( KeyValues *pParams, KeyValues *pContext, CUtlVector<RenameInfo_t> &info )
{
	const char *pBaseName = pParams->GetString( "name" );
 	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	const char *pExtension = pContext->GetString( "extension" );
	bool bRenumberSounds = pParams->GetInt( "renumberSounds" ) != 0;
	int nFileIndex = pParams->GetInt( "firstNumber" );
	int nIncrement = pParams->GetInt( "increment" );
	int nNumDigits = bRenumberSounds ? pParams->GetInt( "numDigits" ) : 0;

	CUtlVector< CDmeSoundClip * > selectedSoundClips;
	m_pDoc->GetSelectedClips( selectionType, selectedSoundClips );
	int c = selectedSoundClips.Count();
	if ( c == 0 )
		return;

	if ( !bRenumberSounds && ( c > 1 ) )
	{
		nFileIndex = 1;
		nIncrement = 1;
		nNumDigits = 0;
	}

	// Generate a printf-style format string for creating the new file names
	char pFormatString[16];
	if ( nNumDigits > 0 )
	{
		Q_snprintf( pFormatString, sizeof(pFormatString), "%%s%%0%dd.%%s", nNumDigits );
	}
	else if ( bRenumberSounds )
	{
		Q_snprintf( pFormatString, sizeof(pFormatString), "%%s%%d.%%s" );
	}

	for ( int i = 0; i < c; ++i )
	{
		CDmeSound *pSound = selectedSoundClips[i]->m_Sound;
		if ( !pSound )
			continue;

		const char *pSoundName = pSound->m_SoundName;
		if ( !pSoundName[0] )
			continue;

		char pRelativePath[MAX_PATH];
		Q_snprintf( pRelativePath, sizeof(pRelativePath), "sound\\%s", pSoundName );

		// Compute the full path of the sound
		char pFullPath[MAX_PATH];
		g_pFileSystem->RelativePathToFullPath( pRelativePath, "GAME", pFullPath, sizeof(pFullPath) );

		// File not found? skip it
		if ( !Q_stricmp( pRelativePath, pFullPath ) )
		{
			int j = info.AddToTail();
			RenameInfo_t &renameInfo = info[j];
			renameInfo.m_OldRelativeName = pRelativePath;
			renameInfo.m_bFileNotFound = true;
			continue;
		}

		char pNewFullPath[MAX_PATH];
		if ( bRenumberSounds )
		{
			Q_snprintf( pNewFullPath, sizeof(pNewFullPath), pFormatString, pBaseName, nFileIndex, pExtension );
		}
		else
		{
			Q_snprintf( pNewFullPath, sizeof(pNewFullPath), "%s.%s", pBaseName, pExtension );
		}
		nFileIndex += nIncrement;

		char pNewRelativePath[MAX_PATH];
		g_pFileSystem->FullPathToRelativePathEx( pNewFullPath, "GAME", pNewRelativePath, sizeof(pNewRelativePath) );

		int j = info.AddToTail();
		RenameInfo_t &renameInfo = info[j];
		renameInfo.m_bFileNotFound = false;
		renameInfo.m_pSoundClip = selectedSoundClips[i];
		renameInfo.m_pSound = pSound;
		renameInfo.m_OldName = pFullPath;
		renameInfo.m_OldRelativeName = pRelativePath;
		renameInfo.m_NewName = pNewFullPath;
		renameInfo.m_NewRelativeName = pNewRelativePath;
	}
}


//-----------------------------------------------------------------------------
// Opens sound files
//-----------------------------------------------------------------------------
void CClipEditorBasePage::PerformSoundFileCopy( KeyValues *pContext )
{
 	CUtlVector<RenameInfo_t> info;
	GenerateRenameInfo( pContext, pContext, info );

	SoundFileOperation_t op = (	SoundFileOperation_t )pContext->GetInt( "operation" );
	bool bRenameClips = pContext->GetInt( "renameClips" ) != 0;
	const char *pTitle = ( op == SOUND_FILE_ACTION_COPY ) ? "Unable to Copy Sound Files" : "Unable to Rename Sound Files";

	// Actually rename the files, build an error dialog if necessary
	COperationFileListFrame *pErrorFrame = new COperationFileListFrame( g_pMovieMaker->GetRootPanel(), 
		pTitle, "Sound File", false, true, OPERATION_DIALOG_ID_ERROR_DISPLAY );
	pErrorFrame->SetOperationColumnHeaderText( "Error" );
	bool bShowErrorDialog = false;

	CUtlBuffer buf;

	int nCount = info.Count();
	bool *pFinished = (bool*)_alloca( nCount * sizeof(bool) );
	memset( pFinished, 0, nCount * sizeof(bool) );

	for ( int i = 0; i < nCount; ++i )
	{
		RenameInfo_t &renameInfo = info[i];

		buf.Clear();
		if ( !g_pFileSystem->ReadFile( renameInfo.m_OldRelativeName, "GAME", buf ) )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( "Unable to Read File", info[i].m_OldName ); 
			continue;
		}

		if ( !g_pFileSystem->WriteFile( renameInfo.m_NewRelativeName, "GAME", buf ) )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( "Unable to Write File", info[i].m_NewName ); 
			continue;
		}

		if ( op == SOUND_FILE_ACTION_MOVE )
		{
			g_pFileSystem->RemoveFile( renameInfo.m_OldRelativeName, "GAME" );
		}

		pFinished[i] = true;
	}

	{
		CChangeUndoScopeGuard sg( op == SOUND_FILE_ACTION_COPY, 
			(op == SOUND_FILE_ACTION_COPY) ? "Copy Sound Files" : "Move Sound Files",
			NOTIFY_SOURCE_APPLICATION, NOTIFY_SETDIRTYFLAG );

		for ( int i = 0; i < nCount; ++i )
		{
			if ( !pFinished[i] )
				continue;

			RenameInfo_t &renameInfo = info[i];

			// NOTE: By now, we've guaranteed the new relative name lies under the 'sound' directory
			const char *pNewSoundName = renameInfo.m_NewRelativeName.Get() + 6;
			renameInfo.m_pSound->m_SoundName = pNewSoundName;

			if ( bRenameClips )
			{
				renameInfo.m_pSound->SetName( pNewSoundName );
				renameInfo.m_pSoundClip->SetName( pNewSoundName );
			}
		}
	}

	if ( bShowErrorDialog )
	{
		pErrorFrame->DoModal();
	}
	else
	{
		delete pErrorFrame;
	}
}


//-----------------------------------------------------------------------------
// Shows dialogs for copying sound files
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnShowCopySoundFileDialogs( KeyValues *pParams )
{
	if ( pParams->GetInt( "operationPerformed" ) == 0 )
		return;

	KeyValues *pContext = pParams->FindKey( "context" );
	if ( !pContext )
		return;

	SoundFileOperation_t op = (	SoundFileOperation_t )pContext->GetInt( "operation" );
	CUtlVector<RenameInfo_t> info;
	GenerateRenameInfo( pContext, pContext, info );

	// Check to see if the destination files exist. If so, they need to be checked out.
	// Also look to see if the destination files are already open for delete or integrate. That would be bad.
	COperationFileListFrame *pErrorFrame = new COperationFileListFrame( g_pMovieMaker->GetRootPanel(), "Unable to Copy Sound Files", "Sound File", false, true, OPERATION_DIALOG_ID_ERROR_DISPLAY );
	pErrorFrame->SetOperationColumnHeaderText( "Error" );
	bool bShowErrorDialog = false;

	int nCount = info.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( info[i].m_bFileNotFound )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( "Source File Not Found", info[i].m_OldRelativeName ); 
			continue;
		}

		if ( op == SOUND_FILE_ACTION_MOVE )
		{
			const char *pOldFileName = info[i].m_OldName;
			if ( p4 && p4->IsFileInPerforce( pOldFileName ) )
			{
				bShowErrorDialog = true;
				pErrorFrame->AddOperation( "Old File In Perforce", pOldFileName ); 
				continue;
			}
		}

		const char *pNewFileName = info[i].m_NewName;
		if ( p4 && !p4->IsFileInPerforce( pNewFileName ) )
		{
	 		if ( g_pFileSystem->FileExists( pNewFileName ) && !g_pFileSystem->IsFileWritable( pNewFileName ) )
			{
				bShowErrorDialog = true;
				pErrorFrame->AddOperation( "Read Only File", pNewFileName ); 
			}
			continue;
		}
		
		P4FileState_t state = P4FILE_UNOPENED; 
		
		if ( p4 )
		{
			state = p4->GetFileState( pNewFileName );
		}

		if ( state == P4FILE_UNOPENED )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( "File Not Checked Out", pNewFileName ); 
		}
		else if ( state == P4FILE_OPENED_FOR_DELETE || state == P4FILE_OPENED_FOR_INTEGRATE )
		{
			bShowErrorDialog = true;
			const char *pOp = ( state == P4FILE_OPENED_FOR_DELETE ) ? "Already Opened For Delete" : "Already Opened For Integrate";
			pErrorFrame->AddOperation( pOp, pNewFileName ); 
		}
	}
	 
	if ( bShowErrorDialog )
	{
		pErrorFrame->DoModal();
		return;
	}

	// Don't need to show the error frame, just call the method directly
	delete pErrorFrame;
	PerformSoundFileCopy( pContext );
}


//-----------------------------------------------------------------------------
// Previews the file movement operation
//-----------------------------------------------------------------------------
void CClipEditorBasePage::PreviewSoundMoveOperation( KeyValues *pParams )
{
	KeyValues *pContextKeys = pParams->FindKey( "context" );
	SoundFileOperation_t op = (	SoundFileOperation_t )pContextKeys->GetInt( "operation" );

	CUtlVector<RenameInfo_t> info;
	GenerateRenameInfo( pParams, pParams->FindKey( "context" ), info );

	const char *pTitle = ( op == SOUND_FILE_ACTION_COPY ) ? "Copy sound files?" : "Move sound files?";
	COperationFileListFrame *pPreviewFrame = new COperationFileListFrame( g_pMovieMaker->GetRootPanel(), pTitle, "New File Name", false, false, OPERATION_DIALOG_ID_FILE_RENAME_PREVIEW );
	pPreviewFrame->SetOperationColumnHeaderText( "Old File Name" );

	int nCount = info.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !info[i].m_bFileNotFound )
		{
			pPreviewFrame->AddOperation( info[i].m_OldName, info[i].m_NewName );
		}
		else
		{
			pPreviewFrame->AddOperation( info[i].m_OldRelativeName, "<< no new file >>" );
		}
	}
		 
	KeyValues *pContext = pContextKeys->MakeCopy();
	pContext->SetString( "name", pParams->GetString( "name" ) );
	pContext->SetInt( "renumberSounds", pParams->GetInt( "renumberSounds" ) );
	pContext->SetInt( "firstNumber", pParams->GetInt( "firstNumber" ) );
	pContext->SetInt( "increment", pParams->GetInt( "increment" ) );
	pContext->SetInt( "numDigits", pParams->GetInt( "numDigits" ) );
	pContext->SetInt( "renameClips", pParams->GetInt( "renameClips" ) );
	pPreviewFrame->AddActionSignalTarget( this );
	pPreviewFrame->DoModal( pContext, "ShowCopySoundFileDialogs" );
}


//-----------------------------------------------------------------------------
// Called back by the file open dialog
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnSetSoundName( KeyValues *pParams )
{
	KeyValues *pContext = pParams->FindKey( "context" );
	if ( !pContext )
		return;
			 
	const char *pFullPath = pParams->GetString( "name" );

	char pRelativePath[MAX_PATH];
	if ( !g_pFileSystem->FullPathToRelativePathEx( pFullPath, "GAME", pRelativePath, sizeof(pRelativePath) ) )
	{
		char pMessage[1024];
		Q_snprintf( pMessage, sizeof(pMessage), "The file you selected must lie under the GAME search path!\n\n%s", pFullPath );
		MessageBox *pError = new MessageBox( "Sound File Error!", pMessage, g_pMovieMaker->GetRootPanel() );
		pError->SetSmallCaption( true );
		pError->DoModal();
		return;
	}

	int nLen = Q_strlen( pRelativePath );
	if ( pRelativePath[nLen-1] == '\\' || pRelativePath[nLen-1] == '/' )
	{
		char pMessage[1024];
		Q_snprintf( pMessage, sizeof(pMessage), "You have specified a directory name instead of a file name!\n\n%s", pFullPath );
		MessageBox *pError = new MessageBox( "Sound File Error!", pMessage, g_pMovieMaker->GetRootPanel() );
		pError->SetSmallCaption( true );
		pError->DoModal();
		return;
	}

	if ( !StringHasPrefix( pRelativePath, "sound\\" ) )
	{
		char pMessage[1024];
		Q_snprintf( pMessage, sizeof(pMessage), "The file you selected must lie under the 'sound' directory!\n\n%s", pFullPath );
		MessageBox *pError = new MessageBox( "Sound File Error!", pMessage, g_pMovieMaker->GetRootPanel() );
		pError->SetSmallCaption( true );
		pError->DoModal();
		return;
	}
	 
	char pScratchDir[MAX_PATH];
	Q_snprintf( pScratchDir, sizeof(pScratchDir), "sound\\%s", IFM_SCRATCH_SOUND_DIRECTORY );
	if ( StringHasPrefix( pRelativePath, pScratchDir ) )
	{
		char pMessage[1024];
		Q_snprintf( pMessage, sizeof(pMessage), "The file you selected must not lie under the scratch sound directory!\n\n%s", pFullPath );
		MessageBox *pError = new MessageBox( "Sound File Error!", pMessage, g_pMovieMaker->GetRootPanel() );
		pError->SetSmallCaption( true );
		pError->DoModal();
		return;
	}

	PreviewSoundMoveOperation( pParams );
}


//-----------------------------------------------------------------------------
// Methods related to sound files
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnCopySoundFiles( KeyValues *pParams )
{
	SelectionType_t selectionType = (SelectionType_t)pParams->GetInt( "selectionType" );

	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	char pTemp[MAX_PATH];
	if ( !selected[0]->m_Sound->ComputeSoundFullPath( pTemp, sizeof(pTemp) ) )
		return;
	const char *pExt = Q_GetFileExtension( pTemp );
	if ( !pExt || !pExt[0] )
	{
		pExt = "wav";
	}

	char pFullPath[MAX_PATH];
	Q_StripExtension( pTemp, pFullPath, sizeof(pFullPath) );

	// If there is different text in all the clips, then default to no text
	int nLen = Q_strlen( pFullPath );
	int nFirstNumber = 0;
	if ( nCount > 1 )
	{
		int nFirstDigit;
		for( nFirstDigit = nLen-1; nFirstDigit >= 0; --nFirstDigit )
		{
			if ( !isdigit( pFullPath[nFirstDigit] ) )
				break;
		}
		++nFirstDigit;
		nFirstNumber = atoi( &pFullPath[nFirstDigit] );
		pFullPath[nFirstDigit] = 0;
	}

	SoundFileOperation_t op = (	SoundFileOperation_t )pParams->GetInt( "operation" );
	KeyValues *pContextKeyValues = new KeyValues( "context", "operation", op );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetString( "extension", pExt );
	CSetSoundNameDialog *pSetSoundNameDialog = new CSetSoundNameDialog( g_pMovieMaker->GetRootPanel(), "Select Sound Name" );
	pSetSoundNameDialog->SetDeleteSelfOnClose( true );
	pSetSoundNameDialog->AddActionSignalTarget( this );
	pSetSoundNameDialog->DoModal( pFullPath, nFirstNumber, nCount, pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Deletes the currently selected sound files (and clips)
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnDeleteSoundFiles( KeyValues *pParams )
{
	if ( pParams->GetInt( "operationPerformed" ) == 0 )
		return;

	KeyValues *pContext = pParams->FindKey( "context" );
	if ( !pContext )
		return;

	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );

	CUtlVector< CDmeSoundClip * > selectedSoundClips;
	m_pDoc->GetSelectedClips( selectionType, selectedSoundClips );
	int c = selectedSoundClips.Count();
	if ( c == 0 )
		return;

	// Delete all files
	int nCount = selectedSoundClips.Count();
	CUtlVector< CDmeClip * > selectedClips( 0, nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		const char *pSoundName = selectedSoundClips[i]->m_Sound->m_SoundName;

		// Compute the full path of the sound
		char pRelativePath[MAX_PATH];
		Q_snprintf( pRelativePath, sizeof(pRelativePath), "sound\\%s", pSoundName );

		g_pFileSystem->RemoveFile( pRelativePath, "GAME" );
		selectedClips.AddToTail( selectedSoundClips[i] );
	}

	// Delete all clips -- not undoable since the sound files are toast.
	CAppDisableUndoScopeGuard guard( "CClipEditorBasePage::OnDeleteSoundFiles", NOTIFY_SETDIRTYFLAG );
	m_pDoc->RemoveClipsFromMovie( m_pDoc->GetCurrentClip(), selectedClips, false );
}


//-----------------------------------------------------------------------------
// Deletes the currently selected sound files (and clips)
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnPreviewDeleteSoundFiles( KeyValues *pParams )
{
	SelectionType_t selectionType = (SelectionType_t)pParams->GetInt( "selectionType" );

	CUtlVector< CDmeSoundClip * > selectedSoundClips;
	m_pDoc->GetSelectedClips( selectionType, selectedSoundClips );
	int c = selectedSoundClips.Count();
	if ( c == 0 )
		return;

	const char *pTitle = "Delete Sound files?";
	COperationFileListFrame *pPreviewFrame = new COperationFileListFrame( g_pMovieMaker->GetRootPanel(), pTitle, "File Name", false, false, OPERATION_DIALOG_ID_FILE_DELETE_PREVIEW );

	int nCount = selectedSoundClips.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		char pFullPath[MAX_PATH];
		if ( !selectedSoundClips[i]->m_Sound->ComputeSoundFullPath( pFullPath, sizeof(pFullPath) ) )
			continue;

		pPreviewFrame->AddOperation( "Delete", pFullPath );
	}

	KeyValues *pContext = new KeyValues( "context", "selectionType", selectionType );
	pPreviewFrame->AddActionSignalTarget( this );
	pPreviewFrame->DoModal( pContext, "DeleteSoundFiles" );
}


//-----------------------------------------------------------------------------
// Builds a list of sound files based on the current selection
//-----------------------------------------------------------------------------
bool CClipEditorBasePage::BuildSoundFileList( SelectionType_t selectionType, CPerforceFileListFrame *pFileListFrame )
{
	CUtlVector< CDmeSoundClip * > selectedSoundClips;
	m_pDoc->GetSelectedClips( selectionType, selectedSoundClips );
	int c = selectedSoundClips.Count();
	if ( c == 0 )
		return true;

	char pErrorMsg[1024];
	Q_snprintf( pErrorMsg, sizeof(pErrorMsg), "File Lies Under %s", IFM_SCRATCH_SOUND_DIRECTORY );
	COperationFileListFrame *pErrorFrame = new COperationFileListFrame( g_pMovieMaker->GetRootPanel(), "Unable to Perform Action", "Sound File", false, true, OPERATION_DIALOG_ID_ERROR_DISPLAY );
	pErrorFrame->SetOperationColumnHeaderText( "Error" );
	bool bShowErrorDialog = false;

	for ( int i = 0; i < c; ++i )
	{
		CDmeSound *pSound = selectedSoundClips[i]->m_Sound;
		if ( !pSound )
			continue;

		const char *pSoundName = pSound->m_SoundName;
		if ( !pSoundName[0] )
			continue;

		char pRelativePath[MAX_PATH];
		Q_snprintf( pRelativePath, sizeof(pRelativePath), "sound\\%s", pSoundName );
		Q_FixSlashes( pRelativePath );

		if ( StringHasPrefix( pSoundName, IFM_SCRATCH_SOUND_DIRECTORY ) )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( pErrorMsg, pRelativePath );
			continue;
		}

		if ( !g_pFileSystem->FileExists( pRelativePath, "GAME" ) )
		{
			bShowErrorDialog = true;
			pErrorFrame->AddOperation( "File Doesn't Exist", pRelativePath );
			continue;
		}

		pFileListFrame->AddFile( pRelativePath, "GAME" );
	}

	if ( bShowErrorDialog )
	{
		pErrorFrame->DoModal();
	}

	return !bShowErrorDialog;
}


//-----------------------------------------------------------------------------
// Sets up keys for use with OnSoundFilePerforceOperation
//-----------------------------------------------------------------------------
KeyValues *CClipEditorBasePage::CreatePerforceOpKeyValues( const char *pKeyName, SelectionType_t selectionType, const char *pTitle, const char *pFileType, PerforceAction_t action )
{
	KeyValues *pKeyValues = new KeyValues( pKeyName, "selectionType", (int)selectionType );
	pKeyValues->SetString( "title", pTitle );
	pKeyValues->SetString( "fileType", pFileType );
	pKeyValues->SetInt( "perforceAction", (int)action );
	return pKeyValues;
}


//-----------------------------------------------------------------------------
// Adds a set of sound files to perforce
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnSoundFilePerforceOperation( KeyValues *pParams )
{
	SelectionType_t selectionType = (SelectionType_t)pParams->GetInt( "selectionType" );
	const char *pTitle = pParams->GetString( "title" );
	const char *pFileType = pParams->GetString( "fileType" );
	PerforceAction_t action = (PerforceAction_t)pParams->GetInt( "perforceAction" );

	CPerforceFileListFrame *pPerforceFrame = new CPerforceFileListFrame( g_pMovieMaker->GetRootPanel(), pTitle, pFileType, action );
	if ( BuildSoundFileList( selectionType, pPerforceFrame ) )
	{
		pPerforceFrame->DoModal( );
	}
	else
	{
		delete pPerforceFrame;
	}
}

void CClipEditorBasePage::OnHeadMoved( DmeTime_t newTime, DmeTime_t originalTime )
{
	SetHeadTime( m_pDoc->SnapTimeToFrame( newTime ) );
}

//-----------------------------------------------------------------------------
// Called when time changes
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnTimeChanged()
{
	if ( m_pDoc->IsHeadFixed() )
	{
		DmeTime_t newTime = m_pDoc->GetTime();
		int nHeadPosition = GetPixelForTime( m_movieTime );
		SetPixelForTime( nHeadPosition, newTime );
	}
	PositionHeadPositionMarker();

	m_movieTime = m_pDoc->GetTime();
	m_bTimeChangeLayout = true;
	PerformLayout();
	m_bTimeChangeLayout = false;
}


//-----------------------------------------------------------------------------
// Purpose: Respond to preview changes, particularly watch for time changes.
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnPreviewChanged( EPreviewChangeType eChangeType, char const *pchReason )
{
	if ( m_pDoc && m_movieTime != m_pDoc->GetTime() )
	{
		OnTimeChanged();
	}
}


void CClipEditorBasePage::SetHeadTime( DmeTime_t time, bool bFreezeHeadAtPixel /* = false */, bool bCheckFrameSnap /* = false */ )
{
	int nHeadPosition = GetPixelForHead();
		
	if ( ( m_pDoc != NULL ) && ( bCheckFrameSnap == true ) )
	{
		if ( m_pDoc->IsUsingFrameSnapping() )
		{
			time = m_pDoc->SnapTimeToFrame( time );
		}
	}

	m_movieTime = time;
	if ( m_pDoc )
	{
		m_pDoc->JumpToTime( time );
	}
	if ( bFreezeHeadAtPixel )
	{
		SetPixelForHead( nHeadPosition );
	}
	else
	{
		PositionHeadPositionMarker();
	}
}

void CClipEditorBasePage::OnTick()
{
	BaseClass::OnTick();

	if ( !m_pDoc )
		return;

	if ( m_movieTime == m_pDoc->GetTime() )
		return;

	OnTimeChanged();
}

bool CClipEditorBasePage::IsPerformingLayoutDueToTimeChange() const
{
	return m_bTimeChangeLayout;
}

void CClipEditorBasePage::OnMousePressed( MouseCode code )
{
	if ( code == MOUSE_RIGHT )
	{
		CreateActionMenu();
	}
	else if ( code == MOUSE_LEFT )
	{
		if ( m_pDoc )
		{
			SetLastClickedClip( NULL );
			m_pDoc->ClearSelection( SELECT_MOVIE );
			m_pDoc->Pause();
		}
	}

	RequestFocus();
}



//-----------------------------------------------------------------------------
// Adds a clip to the movie
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnAddClip( KeyValues *params, KeyValues *pSubKey )
{
	if ( !m_pDoc )
		return;

	CDmeClip *pCurrentClip = CastElement< CDmeFilmClip >( m_pDoc->GetCurrentClip() );
	if ( !pCurrentClip )
		return;

	CDmeFilmClip *pClip = GetElementKeyValue< CDmeFilmClip >( params, "dme" );
	if ( !pClip )
		return;

	DmeTime_t startTime( pSubKey->GetFloat( "startTime", 0.0f ) );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "OnAddClip" );
	pClip->SetStartTime( startTime );
	m_pDoc->AddMovieClip( pCurrentClip->GetFilmTrack(), pClip );
}


//-----------------------------------------------------------------------------
// Adds a clip to the movie
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnDmeSelected( KeyValues *params )
{
	if ( !m_pDoc )
		return;

	KeyValues *pSubKey = params->FindKey( "AddClip" );
	if ( pSubKey )
	{
		OnAddClip( params, pSubKey );
		return;
	}

	pSubKey = params->FindKey( "EditChannel" );
	if ( pSubKey )
	{
		OnEditChannel( params, pSubKey );
		return;
	}
}


//-----------------------------------------------------------------------------
// Pops up the add clip dialog
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnAddClipDialog( KeyValues *kv )
{
	if ( !m_pDoc )
		return;

	// Don't show clips that are in the movie already
	CUtlVector< DmePickerInfo_t > availableClips;
	const CUtlVector< DmElementHandle_t > &clipList = m_pDoc->GetClipBin();
	int nCount = clipList.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( GetElement<CDmElement>( clipList[i] ) == m_pDoc->GetCurrentClip() )
			continue;

		bool bFound = false;
		CDmeTrack *pFilmTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();
		int c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
		for ( int j = 0; j < c; ++j )
		{
			CDmeClip *pClip = pFilmTrack->GetClip( j );
			if ( GetElement<CDmElement>( clipList[i] ) == pClip )
			{
				bFound = true;
				break;
			}
		}

		if ( !bFound )
		{
			int iIdx = availableClips.AddToTail();
			availableClips[iIdx].m_hElement = clipList[i];
			availableClips[iIdx].m_pChoiceString = NULL;
		}
	}

	CDmePickerFrame *pDmePickerDialog = new CDmePickerFrame( g_pMovieMaker->GetRootPanel(), "Select clip to add to movie" );
	pDmePickerDialog->AddActionSignalTarget( this );
	pDmePickerDialog->DoModal( availableClips, new KeyValues( "AddClip", "startTime", kv->GetFloat( "startTime", 0.0f ) ) );
}


//-----------------------------------------------------------------------------
// Adds a clip to the movie
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnEditChannel( KeyValues *params, KeyValues *pSubKey )
{
	CDmeChannel *pChannel = GetElementKeyValue< CDmeChannel >( params, "dme" );
	if ( pChannel )
	{
		DmeTime_t startTime( pSubKey->GetFloat( "startTime", 0.0f ) );
		DmeTime_t endTime  ( pSubKey->GetFloat( "endTime", 0.001f ) );

		char pBuf[512];
		Q_snprintf( pBuf, sizeof(pBuf), "Edit Channel \"%s\"", pChannel->GetName() );
		CDmeLogEditFrame *pLogEditFrame = new CDmeLogEditFrame( g_pMovieMaker->GetRootPanel(), pBuf );
		pLogEditFrame->DoModal( pChannel->GetLog(), startTime, endTime );
	}
}


//-----------------------------------------------------------------------------
// Pops up the select channel dialog
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnSelectChannel( int clip )
{
	DmElementHandle_t handle = (DmElementHandle_t)clip;
	CDmeChannelsClip *pClip = GetElement< CDmeChannelsClip >( handle );
	if ( !pClip )
		return;

	int nCount = pClip->m_Channels.Count();
	if ( nCount < 0 )
		return;
	
	CUtlVector< DmePickerInfo_t > vec( 0, nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		if ( pClip->m_Channels[i] )
		{
			int j = vec.AddToTail();
			vec[j].m_hElement = pClip->m_Channels[i]->GetHandle();
			vec[j].m_pChoiceString = NULL;
		}
	}

	// FIXME - need to revisit this to see if we can just send around DmeTime_t's (tms)
	KeyValues *pContextKeyValues = new KeyValues( "EditChannel" );
	pContextKeyValues->SetFloat( "startTime", pClip->GetStartTime().GetSeconds() );
	pContextKeyValues->SetFloat( "endTime", pClip->GetEndTime().GetSeconds() );
	if ( vec.Count() == 1 )
	{
		KeyValues *pKeyValues = new KeyValues( "DmeSelected" );
		SetElementKeyValue( pKeyValues, "dme", GetElement<CDmElement>( vec[0].m_hElement ) );
		pKeyValues->AddSubKey( pContextKeyValues );
		ivgui()->PostMessage( GetVPanel(), pKeyValues, GetVPanel() );
		return;
	}

	CDmePickerFrame *pChannelPickerDialog = new CDmePickerFrame( g_pMovieMaker->GetRootPanel(), "Select Channel To Edit" );
	pChannelPickerDialog->AddActionSignalTarget( this );
	pChannelPickerDialog->DoModal( vec, pContextKeyValues );
}


void CClipEditorBasePage::PostChildPaint()
{
	BaseClass::PostChildPaint();

	surface()->DrawSetColor( m_CurrentTimeBarColor);

	// this a little bit of a hack made necessary by the fact that we don't get a time changed notification until the following frame
	if ( m_pDoc && m_movieTime != m_pDoc->GetTime() )
	{
		OnTimeChanged();
	}

	int pos = GetPixelForHead();
	PositionHeadPositionMarker();

	if ( m_pDoc && m_pDoc->IsPreviewing() )
	{
		Color clr = m_CurrentTimeBarColor;
		clr[3] = 63;
		surface()->DrawSetColor( clr );
	}
	surface()->DrawFilledRect( pos - 1, HEAD_POSITION_HEIGHT, pos + 2, GetTall() - HEAD_POSITION_HEIGHT );

	m_pHeadPosition[ 0 ]->ManualPaint();
	m_pHeadPosition[ 1 ]->ManualPaint();
}

void CClipEditorBasePage::OnSetNewCamera()
{
	OnKBCreateCamera();
}

void CClipEditorBasePage::OnReattachToModel()
{
	if ( !m_pDoc )
		return;

	CUndoScopeGuard guard( "Reattach Models in Clips" );

	CUtlVector< CDmeFilmClip * > selectedFilmClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedFilmClips );

	int nClips = selectedFilmClips.Count();
	for ( int i = 0; i < nClips; ++i )
	{
		m_pDoc->ReattachToModel( selectedFilmClips[ i ] );
	}
}

void CClipEditorBasePage::OnBakeStaticTransforms()
{
	if ( !m_pDoc )
		return;

	CUndoScopeGuard guard( "Bake Static Transforms" );

	CUtlVector< CDmeFilmClip * > selectedFilmClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedFilmClips );

	int nClips = selectedFilmClips.Count();
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeFilmClip *pFilmClip = selectedFilmClips[ i ];
		if ( !pFilmClip )
			continue;

		CDmeDag *pScene = pFilmClip->GetScene();
		if ( !pScene )
			continue;

		pScene->BakeStaticTransforms();
	}
}

void CClipEditorBasePage::OnShowImportAnimationsDialog( int exporting )
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeFilmClip * > selectedFilmClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedFilmClips );

	if ( selectedFilmClips.Count() == 0 )
		return;

	CImportAnimationsDialog *pDialog = new CImportAnimationsDialog( this, exporting != 0 );
	pDialog->AddActionSignalTarget( this );
	pDialog->SetDeleteSelfOnClose( true );
	pDialog->DoModal( selectedFilmClips );
}


//-----------------------------------------------------------------------------
// Purpose: Utility dialog, used to ask yes/no questions of the user
//-----------------------------------------------------------------------------
class ListPanelDialog : public BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( ListPanelDialog, BaseInputDialog );

public:
	ListPanelDialog( Panel *parent, const char *title, bool bShowCancelButton = true )
		: BaseClass( parent, title, bShowCancelButton )
	{
		m_pListPanel = new ListPanel( this, "listpanel" );
		SetSize( 1000, 250 );
		SetSizeable( true );
	}
	~ListPanelDialog() {}

	ListPanel *GetListPanel() { return m_pListPanel; }

protected:
	virtual void PerformLayout( int x, int y, int w, int h )
	{
		m_pListPanel->SetBounds( x, y, w, h );
	}

private:
	ListPanel *m_pListPanel;
};


void CClipEditorBasePage::OnImportAnimations( KeyValues *params )
{
	CUndoScopeGuard sg( "Import Animations" );

	ListPanelDialog *pListPanelDialog = new ListPanelDialog( this, "Import Animations Summary", false );
	ListPanel *pListPanel = pListPanelDialog->GetListPanel();
	pListPanel->AddColumnHeader( 0, "filmclip",	"Film Clip",	 100, 50, 250 );
	pListPanel->AddColumnHeader( 1, "animset",	"Animation Set", 150, 50, 250 );
	pListPanel->AddColumnHeader( 2, "filename",	"Filename",		 350, 100, 600 );
	pListPanel->AddColumnHeader( 3, "status",	"Status",		 350, 100, 400, ListPanel::COLUMN_RESIZEWITHWINDOW );
	pListPanelDialog->RemoveActionSignalTarget( this ); // don't care about the message - this is just an informational dialog

	int nAnimations = params->GetInt( "animation_count" );
	for ( int i = 0; i < nAnimations; ++i )
	{
		CDmeFilmClip     *pFilmClip = GetElementKeyValue< CDmeFilmClip     >( params, CFmtStr( "clip_%d"    , i ) );
		CDmeAnimationSet *pAnimSet  = GetElementKeyValue< CDmeAnimationSet >( params, CFmtStr( "animset_%d" , i ) );
		const char *pFileName = params->GetString( CFmtStr( "filename_%d", i ) );

		CDisableUndoScopeGuard guard;

		char tmpbuf[ FILENAME_MAX ];
		const char *pFullPath = pFileName;
		if ( !V_IsAbsolutePath( pFullPath ) )
		{
			char modpath[ FILENAME_MAX ];
			GetModSubdirectory( NULL, modpath, sizeof( modpath ) );

			V_MakeAbsolutePath( tmpbuf, sizeof( tmpbuf ), pFullPath, modpath );
			pFullPath = tmpbuf;
		}

		CDmElement *pRoot;
		DmFileId_t fileId = g_pDataModel->RestoreFromFile( pFullPath, NULL, NULL, &pRoot, CR_FORCE_COPY );

		char msg[ 300 ];
		CDmeChannelsClip *pChannelsClip = NULL;
		if ( fileId == DMFILEID_INVALID )
		{
			V_strncpy( msg, "ERROR: Unable to read file.", sizeof( msg ) );
		}
		else
		{
			pChannelsClip = CastElement< CDmeChannelsClip >( pRoot );
			if ( !pChannelsClip )
			{
				CDmeAnimationList* pAnimationList = CastElement< CDmeAnimationList >( pRoot );
				if ( !pAnimationList )
				{
					pAnimationList = pRoot->GetValueElement< CDmeAnimationList >( "animationList" );
				}
				if ( !pAnimationList || pAnimationList->GetAnimationCount() == 0 )
				{
					V_strncpy( msg, "ERROR: No animation found in file.", sizeof( msg ) );
				}
				else if ( pAnimationList->GetAnimationCount() > 1 )
				{
					V_strncpy( msg, "ERROR: Multiple animations found in file.", sizeof( msg ) );
				}
				else
				{
					pChannelsClip = pAnimationList->GetAnimation( 0 );
					if ( !pChannelsClip )
					{
						V_strncpy( msg, "ERROR: Animation list is empty in file.", sizeof( msg ) );
					}
				}
			}
		}

		guard.Release();

		if ( pChannelsClip )
		{
			int nMatchingChannels, nMissingChannels, nSkippedChannels;
			ImportAnimation( pChannelsClip, pAnimSet, &nMatchingChannels, &nMissingChannels, &nSkippedChannels );
			if ( nMatchingChannels > 0 )
			{
				pAnimSet->SetValue( "lastImportedFilename", pFileName );
				V_snprintf( msg, sizeof( msg ), "Matched %d channels; missing %d channels; skipped %d channels.", nMatchingChannels, nMissingChannels, nSkippedChannels );
			}
			else
			{
				V_strncpy( msg, "ERROR: No imported channels matched existing channels.", sizeof( msg ) );
			}
		}

		if ( fileId != DMFILEID_INVALID )
		{
			// Cleanup the file
			CDisableUndoScopeGuard sg;
			g_pDataModel->RemoveFileId( fileId );
		}

		KeyValues *item = new KeyValues( "item" );
		item->SetString( "filmclip", pFilmClip->GetName() );
		item->SetString( "animset", pAnimSet->GetName() );
		item->SetString( "filename", pFileName );
		item->SetString( "status", msg );
		pListPanel->AddItem( item, 0, false, false );
	}

	pListPanelDialog->DoModal();
}

void CClipEditorBasePage::OnExportAnimations( KeyValues *params )
{
	int nAnimations = params->GetInt( "animation_count" );
	for ( int i = 0; i < nAnimations; ++i )
	{
//		CDmeFilmClip     *pFilmClip = GetElementKeyValue< CDmeFilmClip     >( params, CFmtStr( "clip_%d"    , i ) );
		CDmeAnimationSet *pAnimSet  = GetElementKeyValue< CDmeAnimationSet >( params, CFmtStr( "animset_%d" , i ) );
		const char *pFileName = params->GetString( CFmtStr( "filename_%d", i ) );

		char tmpbuf[ FILENAME_MAX ];
		const char *pFullPath = pFileName;
		if ( !V_IsAbsolutePath( pFullPath ) )
		{
			char modpath[ FILENAME_MAX ];
			GetModSubdirectory( NULL, modpath, sizeof( modpath ) );

			V_MakeAbsolutePath( tmpbuf, sizeof( tmpbuf ), pFullPath, modpath );
			pFullPath = tmpbuf;
		}

		pAnimSet->SetValue( "lastImportedFilename", pFullPath );

		CUtlVector< CDmeChannel* > channels( 0, 2 * pAnimSet->GetControls().Count() );
		GetControlChannelsForAnimSet( pAnimSet, channels );

		g_pMovieMaker->GetAnimationSetController()->ExportAnimation( pFullPath, pAnimSet->GetName(), channels, pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" ) );
	}
}

//-----------------------------------------------------------------------------
// Creates the action menu for the clips
//-----------------------------------------------------------------------------
void CClipEditorBasePage::CreateActionMenu()
{
	if ( !m_pDoc )
		return;

	if (m_hActionMenu.Get())
	{
		delete m_hActionMenu.Get();
		m_hActionMenu = NULL;
	}

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	CUtlVector< CDmeFilmClip * > selectedFilmClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedFilmClips );

	CUtlVector< CDmeChannelsClip * > selectedChannelsClips;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selectedChannelsClips );

	m_hActionMenu = g_pMovieMaker->CreateActionMenu( ACTION_MENU_CLIP, SELECT_MOVIE, this );
	if ( !m_hActionMenu.Get() )
		return;

	int c = selected.Count();
	bool bIsHomogenousSelection = true;
	if ( c > 1 )
	{
		DmeClipType_t type = selected[0]->GetClipType();
		for ( int i = 1; i < c; ++i )
		{
			if ( type != selected[i]->GetClipType() )
			{
				bIsHomogenousSelection = false;
				break;
			}
		}
	}

	if ( selectedFilmClips.Count() == 1 )
	{
		m_hActionMenu->AddSeparator();

		m_hActionMenu->AddMenuItem( "#BxSetCamera", new KeyValues( "SetNewCamera" ), this );
		m_hActionMenu->AddSeparator();

		m_hActionMenu->AddMenuItem( "#BxZoomIn", new KeyValues( "ZoomIn", "clip", (int)selected[ 0 ]->GetHandle() ), this );
		if ( m_pDoc->GetClipStackDepth() > 1 )
		{
			m_hActionMenu->AddMenuItem( "#BxZoomOut", new KeyValues( "ZoomOut" ), this );
		}
		m_hActionMenu->AddSeparator();
		m_hActionMenu->AddMenuItem( "#BxSetActive", new KeyValues( "SetActive", "selectionType", (int)SELECT_MOVIE ), this );
		m_hActionMenu->AddSeparator();

		m_hActionMenu->AddMenuItem( "#BxAddClipBeforeToMovie", new KeyValues( "AddClipDialog", "startTime", selected[ 0 ]->GetStartTime().GetSeconds() ), this );
		m_hActionMenu->AddMenuItem( "#BxAddClipAfterToMovie", new KeyValues( "AddClipDialog", "startTime", selected[ 0 ]->GetEndTime().GetSeconds() ), this );

		m_hActionMenu->AddSeparator();

		Menu *pCreateAnimSetMenu = new Menu( this, "CreateAnimSetMenu" );

		CAnimationSetEditor *pAnimSetEditor = g_pMovieMaker->GetAnimationSetEditor();

		pCreateAnimSetMenu->AddMenuItem( "#BxNewCamera",		new KeyValues( "CreateAnimationSetAndCamera" ),		pAnimSetEditor );
		pCreateAnimSetMenu->AddMenuItem( "#BxNewLight",			new KeyValues( "CreateAnimationSetAndLight" ),		pAnimSetEditor );
		pCreateAnimSetMenu->AddMenuItem( "#BxNewModel",			new KeyValues( "CreateAnimationSetAndModel" ),		pAnimSetEditor );
		pCreateAnimSetMenu->AddMenuItem( "#BxNewParticle",		new KeyValues( "CreateAnimationSetAndParticle" ),	pAnimSetEditor );
		pCreateAnimSetMenu->AddMenuItem( "#BxExistingElement",	new KeyValues( "CreateAnimationSetForElement" ),	pAnimSetEditor );

		m_hActionMenu->AddCascadingMenuItem( "#BxCreateAnimationSetFor", this, pCreateAnimSetMenu );
	}

	if ( selectedFilmClips.Count() > 0 )
	{
		m_hActionMenu->AddSeparator();

		m_hActionMenu->AddMenuItem( "#ShowImportAnimationsDialog", new KeyValues( "ShowImportAnimationsDialog", "exporting", 0 ), this );
		m_hActionMenu->AddMenuItem( "#ShowExportAnimationsDialog", new KeyValues( "ShowImportAnimationsDialog", "exporting", 1 ), this );
		m_hActionMenu->AddMenuItem( "#ReattachToModel", new KeyValues( "ReattachToModel" ), this );
		m_hActionMenu->AddMenuItem( "#BxBakeStaticTransforms", new KeyValues( "BakeStaticTransforms" ), this );

		m_hActionMenu->AddSeparator();
		m_hActionMenu->AddMenuItem( "#BxRemove", new KeyValues( "RemoveClip" ), this );
		m_hActionMenu->AddMenuItem( "#BxRemoveGap", new KeyValues( "RemoveClipGap" ), this );
		m_hActionMenu->AddMenuItem( "#BxRemoveBlack", new KeyValues( "RemoveClipBlack" ), this );
	}

	int nSelectedAudioClipCount = m_pDoc->NumSelectedClips< CDmeSoundClip >( SELECT_MOVIE );
	if ( nSelectedAudioClipCount > 0 )
	{
		Menu *pSoundFileMenu = new Menu( this, "SoundFileMenu" );
		KeyValues *pKeyValues;
		pKeyValues = new KeyValues( "CopySoundFiles", "selectionType", (int)SELECT_MOVIE );
		pKeyValues->SetInt( "operation", SOUND_FILE_ACTION_MOVE );
		pSoundFileMenu->AddMenuItem( "#rename_files", pKeyValues, this );
		pKeyValues = new KeyValues( "CopySoundFiles", "selectionType", (int)SELECT_MOVIE );
		pKeyValues->SetInt( "operation", SOUND_FILE_ACTION_COPY );
		pSoundFileMenu->AddMenuItem( "#copy_files", pKeyValues, this );
		pKeyValues = new KeyValues( "PreviewDeleteSoundFiles", "selectionType", (int)SELECT_MOVIE );
		pSoundFileMenu->AddMenuItem( "#delete_files", pKeyValues, this );

		pSoundFileMenu->AddSeparator();

		pKeyValues = CreatePerforceOpKeyValues( "SoundFilePerforceOperation", SELECT_MOVIE, "Add Sound Files To Perforce?", "Sound Files", PERFORCE_ACTION_FILE_ADD );
		pSoundFileMenu->AddMenuItem( "#perforce_add", pKeyValues, this );
		pKeyValues = CreatePerforceOpKeyValues( "SoundFilePerforceOperation", SELECT_MOVIE, "Check Out Sound Files From Perforce?", "Sound Files", PERFORCE_ACTION_FILE_EDIT );
		pSoundFileMenu->AddMenuItem( "#perforce_checkout", pKeyValues, this );
		pKeyValues = CreatePerforceOpKeyValues( "SoundFilePerforceOperation", SELECT_MOVIE, "Delete Sound Files From Perforce?", "Sound Files", PERFORCE_ACTION_FILE_DELETE );
		pSoundFileMenu->AddMenuItem( "#perforce_remove", pKeyValues, this );
		pKeyValues = CreatePerforceOpKeyValues( "SoundFilePerforceOperation", SELECT_MOVIE, "Revert Sound File Changes From Perforce?", "Sound Files", PERFORCE_ACTION_FILE_REVERT );
		pSoundFileMenu->AddMenuItem( "#perforce_revert", pKeyValues, this );
		pKeyValues = CreatePerforceOpKeyValues( "SoundFilePerforceOperation", SELECT_MOVIE, "Submit Sound File Change To Perforce?", "Sound Files", PERFORCE_ACTION_FILE_SUBMIT );
		pSoundFileMenu->AddMenuItem( "#perforce_submit", pKeyValues, this );
	
		m_hActionMenu->AddSeparator();
		m_hActionMenu->AddCascadingMenuItem( "#sound_files", this, pSoundFileMenu );
	}

	if ( selectedChannelsClips.Count() == 1 )
	{
		m_hActionMenu->AddSeparator();
		m_hActionMenu->AddMenuItem( "#BxEditChannel", new KeyValues( "SelectChannel", "clip", ( int )selected[ 0 ]->GetHandle() ), this );
	}

	if ( selectedFilmClips.Count() == 0 && selected.Count() > 0 )
	{
		m_hActionMenu->AddSeparator();
		m_hActionMenu->AddMenuItem( "#BxRemove", new KeyValues( "RemoveClip" ), this );
		if ( bIsHomogenousSelection )
		{
			m_hActionMenu->AddMenuItem( "#BxCreateGroup", new KeyValues( "CreateGroup" ), this );
		}
	}

	if ( selected.Count() > 1 )
	{
		m_hActionMenu->AddMenuItem( "#BxMergeClips", new KeyValues( "MergeClips" ), this );
	}

	CIFMTool::PlaceContextMenu( this, m_hActionMenu );
}

void CClipEditorBasePage::OnCreateGroup()
{
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	int c = selected.Count();
	if ( c == 0 )
		return;

	if ( m_hInputDialog.Get() )
	{
		delete m_hInputDialog.Get();
	}

	m_hInputDialog = new InputDialog( this, "Create Group", "Group Name:", "" );
	if ( m_hInputDialog.Get() )
	{
		m_hInputDialog->SetSmallCaption( true );
		m_hInputDialog->SetMultiline( false );
		m_hInputDialog->DoModal();
	}
}

void CClipEditorBasePage::OnMergeClips()
{
	if ( !m_pDoc )
		return;

	m_pDoc->MergeSelectedClips( m_pDoc->GetCurrentClip() );
}

void CClipEditorBasePage::OnPicked( KeyValues *pKeyValues )
{
	DmeClipType_t clipType = (DmeClipType_t)pKeyValues->GetInt( "choiceIndex", DMECLIP_UNKNOWN );
	KeyValues *pSubKey = pKeyValues->FindKey( "InsertTrack" );
	CDmeTrackGroup *pTrackGroup = pSubKey ? GetElementKeyValue<CDmeTrackGroup>( pSubKey, "trackGroup" ) : NULL;

	if ( m_hInputDialog.Get() )
	{
		delete m_hInputDialog.Get();
	}

	char defaultTrackName[ 256 ];
	GenerateUniqueName( defaultTrackName, sizeof( defaultTrackName ), "track", pTrackGroup->GetTracks( ) );

	m_hInputDialog = new InputDialog( this, "Create Track", "Track Name:", defaultTrackName );
	if ( m_hInputDialog.Get() )
	{
		KeyValues *pContextKeyValues = new KeyValues( "CreateTrack" );
		pContextKeyValues->SetInt( "clipType", clipType );
		SetElementKeyValue( pContextKeyValues, "trackGroup", pTrackGroup );
		m_hInputDialog->SetSmallCaption( true );
		m_hInputDialog->SetMultiline( false );
		m_hInputDialog->DoModal( pContextKeyValues );
	}
}

void CClipEditorBasePage::OnInsertTrack( KeyValues *pKeyValues )
{
	CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( pKeyValues, "trackGroup" );

	CPickerFrame *pClipTypePicker = new CPickerFrame( this, "Select Clip Type", "Clip Type", "clipTypeName" );
	PickerList_t clipTypeList( 0, DMECLIP_TYPE_COUNT );
	for ( DmeClipType_t i = DMECLIP_FIRST; i <= DMECLIP_LAST; ++i )
	{
		// NOTE: Don't allow film clips to be added
		COMPILE_TIME_ASSERT( DMECLIP_FILM == DMECLIP_LAST );
		if ( i != DMECLIP_FILM )
		{
			const char *pClipType = ClipTypeToString(i);
			int j = clipTypeList.AddToTail( );
			clipTypeList[j].m_pChoiceString = pClipType;
			clipTypeList[j].m_pChoiceValue = pClipType;
		}
	}

	KeyValues *pContextKeyValues = new KeyValues( "InsertTrack" );
	SetElementKeyValue( pContextKeyValues, "trackGroup", pTrackGroup );

	pClipTypePicker->AddActionSignalTarget( this );
	pClipTypePicker->DoModal( clipTypeList, pContextKeyValues );
}

void CClipEditorBasePage::OnRemoveRedundantKeysInLogs( KeyValues *pKeyValues )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Redundant Keys In Logs" );

	if ( CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pKeyValues, "track" ) )
	{
		m_pDoc->RemoveRedundantKeysInLogs( pTrack );
	}
	else if ( CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pKeyValues, "trackGroup" ) )
	{
		m_pDoc->RemoveRedundantKeysInLogs( pTrackGroup );
	}
	else
	{
		guard.Abort();
	}
}

void CClipEditorBasePage::OnShowTrimHandlesDialog( KeyValues *pKeyValues )
{
	if ( m_hTrimHandlesDialog.Get() )
	{
		delete m_hTrimHandlesDialog.Get();
	}

	bool bTrack = GetElementKeyValue<CDmeTrack>( pKeyValues, "track" ) != NULL;
	m_hTrimHandlesDialog = new TrimHandlesDialog( this, bTrack ? "Trim Handles In Track" : "Trim Handles In TrackGroup" );
	if ( m_hTrimHandlesDialog.Get() )
	{
		m_hTrimHandlesDialog->SetSmallCaption( true );
		m_hTrimHandlesDialog->DoModal( pKeyValues->MakeCopy() );
	}
}


//-----------------------------------------------------------------------------
// Called back by an InputDialog which queried the trim handle size
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnTrimHandles( DmeTime_t handle, bool bRemoveEffects, DmeTime_t logHandle, KeyValues *pParams )
{
	CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( m_pDoc->GetCurrentClip() );
	if ( pFilmClip == NULL )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Trim Handles" );

	CDmeTrack *pTrack = GetElementKeyValue<CDmeTrack>( pParams, "track" );
	if ( pTrack )
	{
		m_pDoc->TrimHandles( pFilmClip, pTrack, handle, bRemoveEffects, logHandle );
	}
	else
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue<CDmeTrackGroup>( pParams, "trackGroup" );
		m_pDoc->TrimHandles( pFilmClip, pTrackGroup, handle, bRemoveEffects, logHandle );
	}
}


//-----------------------------------------------------------------------------
// Called back by InputDialog in a number of instances
//-----------------------------------------------------------------------------
void CClipEditorBasePage::OnInputCompleted( KeyValues *pParams )
{
	if ( !m_pDoc )
		return;

	KeyValues *pTrimHandlesKeyValues = pParams->FindKey( "TrimHandles" );
	if ( pTrimHandlesKeyValues )
	{
		DmeTime_t handle( pParams->GetFloat( "handle" ) );
		bool bRemoveEffects = pParams->GetBool( "removeEffects" );
		bool bTrimLogs = pParams->GetBool( "trimLogs" );
		DmeTime_t logHandle = bTrimLogs ? DmeTime_t( pParams->GetFloat( "logHandle" ) ) : DMETIME_INVALID;

		OnTrimHandles( handle, bRemoveEffects, logHandle, pTrimHandlesKeyValues );
		return;
	}

	const char *pText = pParams->GetString( "text", NULL );
	if ( KeyValues *pContextKeyValues = pParams->FindKey( "CreateTrack" ) )
	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Insert Track" );

		DmeClipType_t clipType = (DmeClipType_t)pContextKeyValues->GetInt( "clipType" );
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pContextKeyValues, "trackGroup" );
		pTrackGroup->AddTrack( pText, clipType );
		return;
	}

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Create Group" );

	// Move selected clips into a new track in the trackgroup containing the most recently selected item

	// Walk through selection (sorted by selection order, last == most recently selected)
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected, false );
	int c = selected.Count();
	if ( c == 0 )
		return;

	// Creating a new group from the current selection, using the specified name
	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	CDmeTrackGroup *pTrackGroup = NULL;
	CDmeTrack *pOwnerTrack = pCurrentClip->FindTrackForClip( selected[c-1], &pTrackGroup );
	if ( !pOwnerTrack )
		return;

	DmeClipType_t trackType = selected[c-1]->GetClipType();
	CDmeTrack *pTrack = pTrackGroup->FindOrAddTrack( pText, trackType );
	if ( !pTrack )
		return;

	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *clip = selected[ i ];
		if ( trackType != clip->GetClipType() )
			continue;

		CDmeTrack *pCurTrack = pTrackGroup->FindTrackForClip( clip );
		if ( pCurTrack )
		{
			pCurTrack->RemoveClip( clip );
		}

		pTrack->AddClip( clip );
	}
}


void CClipEditorBasePage::OnDocumentChanged( KeyValues *data )
{
	CMovieDoc *pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( pDoc == m_pDoc )
		return;

	m_pDoc = pDoc;
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
		m_pDoc->AddSelectedClipChangedListenter( this );
	}
	OnNewClip();
}

CMovieDoc *CClipEditorBasePage::GetDocument()
{
	return m_pDoc;
}

void CClipEditorBasePage::OnStickInPosition()
{
	if ( m_pDoc == NULL )
		return;

	m_pDoc->StickInPosition( m_pDoc->GetCurrentMediaTime() );
}

void CClipEditorBasePage::OnRollInPosition()
{
	if ( m_pDoc == NULL )
		return;

	m_pDoc->RollInPosition( m_pDoc->GetCurrentMediaTime() );
}

void CClipEditorBasePage::OnStickInPositionSequence()
{
	if ( !m_pDoc || m_pDoc->GetCurrentMovie() != m_pDoc->GetCurrentClip() )
		return;

	m_pDoc->StickInPositionClip( m_pDoc->GetCurrentMovie(), m_pDoc->GetTime() );
}

void CClipEditorBasePage::OnRollInPositionSequence()
{
	if ( !m_pDoc || m_pDoc->GetCurrentMovie() != m_pDoc->GetCurrentClip() )
		return;

	m_pDoc->RollInPositionClip( m_pDoc->GetCurrentMovie(), m_pDoc->GetTime() );
}

void CClipEditorBasePage::OnStickOutPosition()
{
	if ( m_pDoc == NULL )
		return;

	m_pDoc->StickOutPosition( m_pDoc->GetCurrentMediaTime() );
}

void CClipEditorBasePage::OnRollOutPosition()
{
	if ( m_pDoc == NULL )
		return;

	m_pDoc->RollOutPosition( m_pDoc->GetCurrentMediaTime() );
}

void CClipEditorBasePage::OnStickOutPositionSequence()
{
	if ( !m_pDoc || m_pDoc->GetCurrentMovie() != m_pDoc->GetCurrentClip() )
		return;

	m_pDoc->StickOutPositionClip( m_pDoc->GetCurrentMovie(), m_pDoc->GetTime() );
}

void CClipEditorBasePage::OnRollOutPositionSequence()
{
	if ( !m_pDoc || m_pDoc->GetCurrentMovie() != m_pDoc->GetCurrentClip() )
		return;

	m_pDoc->RollOutPositionClip( m_pDoc->GetCurrentMovie(), m_pDoc->GetTime() );
}

void CClipEditorBasePage::OnKBSplitClip()
{
	if ( !m_pDoc )
		return;

	m_pDoc->SplitClipsAtTime( m_pDoc->GetCurrentMediaTime(), true );

	InvalidateLayout();
}

void CClipEditorBasePage::OnKBBladeTool()
{
	if ( !m_pDoc )
		return;

	m_pDoc->SplitClipsAtTime( m_pDoc->GetCurrentMediaTime(), false );

	InvalidateLayout();
}

void CClipEditorBasePage::OnKBCreateCamera()
{
	if ( !m_pDoc )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Create Camera" );

	m_pDoc->CopyCurrentCameraIntoShot( m_pDoc->GetCurrentShot() );
}

float CClipEditorBasePage::GetScale() const
{
	return 1.0f;
}

void CClipEditorBasePage::SetScale( float scale )
{
	// Nothing
	Assert( 0 );
}

int CClipEditorBasePage::GetAbsZeroPosition() const
{
	return m_nTimeZeroPosition;
}

int CClipEditorBasePage::GetPixelForHead()
{
	DmeTime_t time( m_pDoc ? m_pDoc->GetTime() : DMETIME_ZERO );
	return GetPixelForTime( time );
}

void CClipEditorBasePage::SetPixelForHead( int pixel )
{
	DmeTime_t time( m_pDoc ? m_pDoc->GetTime() : DMETIME_ZERO );
	pixel = clamp( pixel, HEAD_POSITION_INSET, GetWide() - HEAD_POSITION_INSET - 1 );
	SetPixelForTime( pixel, time );
}


void CClipEditorBasePage::MovePixelForHead( int nPixelOffset )
{
	int nHeadPixel = GetPixelForHead();
	SetPixelForHead( nHeadPixel + nPixelOffset );
	OnTimeChanged();
}

float CClipEditorBasePage::GetPixelsPerSecond() const
{
	return TIMELINE_PIXELS_PER_SECOND;
}


float CClipEditorBasePage::GetPixelsPerFrame() const
{
	DmeFramerate_t framerate = m_pDoc->GetFrameRate();
	float fps = framerate.GetFramesPerSecond();
	return GetPixelsPerSecond() / fps;
}

DmeTime_t CClipEditorBasePage::GetFirstVisibleTime()
{
	return GetTimeForPixel( HEAD_POSITION_INSET );
}

DmeTime_t CClipEditorBasePage::GetLastVisibleTime()
{
	return GetTimeForPixel( GetWide() - HEAD_POSITION_INSET - 1 );
}

void CClipEditorBasePage::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_CurrentTimeBarColor = pScheme->GetColor( "IFM.CurrentTimeBarColor", m_CurrentTimeBarColor );

	m_Blink[ 0 ] = pScheme->GetColor( "IFMDrop.BlinkCursor1", m_Blink[ 0 ] );
	m_Blink[ 1 ] = pScheme->GetColor( "IFMDrop.BlinkCursor2", m_Blink[ 1 ] );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CClipEditorBasePage::SetLastClickedClip( CDmeClip *clip )
{
	m_hLastSelectedClip = clip;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDmeClip *CClipEditorBasePage::GetLastClickedClip()
{
	return m_hLastSelectedClip.Get();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CClipEditorBasePage::RangeSelectFilmClips( CDmeClip *pClickedClip )
{
	if ( !m_pDoc )
		return;

	Assert( pClickedClip );

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	if ( !pCurrentClip )
		return;

	if ( !m_hLastSelectedClip.Get() )
	{
		m_pDoc->AddClipToSelection( SELECT_MOVIE, true, pClickedClip );
		return;
	}

	// If our last selection is in a non-film track, then don't change the selection
	CDmeTrack *pTrack = pCurrentClip->FindTrackForClip( m_hLastSelectedClip );
	if ( !pTrack || pTrack != pCurrentClip->GetFilmTrack() )
		return;
	if ( pTrack != pCurrentClip->FindTrackForClip( pClickedClip ) )
		return;

	m_pDoc->ClearSelection( SELECT_MOVIE );

	pTrack->SortClipsByStartTime();

	bool bFoundStart = false;

	int cc = pTrack->GetClipCount();
	for ( int i = 0; i < cc; ++i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );

		// If on edge
		if ( pClip == m_hLastSelectedClip.Get() || pClip == pClickedClip )
		{
			// Always add edges to selection
			m_pDoc->AddClipToSelection( SELECT_MOVIE, true, pClip );
			if ( !bFoundStart )
			{
				bFoundStart = true;
				// Start tracking everything until we find the other edge
			}
			else
			{
				break;
			}
			// Already added it...
			continue;
		}

		// We're still searching for the other edge
		if ( bFoundStart )
		{
			m_pDoc->AddClipToSelection( SELECT_MOVIE, true, pClip );
		}
	}
}


void CClipEditorBasePage::OnKBSelectAll()
{
	if ( !m_pDoc )
		return;

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeTrackGroup *pTrackGroup = pCurrentClip->GetFilmTrackGroup( );
	if ( pTrackGroup && pTrackGroup->IsVisible() && !pTrackGroup->IsMinimized() )
	{
		m_pDoc->SelectAll( SELECT_MOVIE, pTrackGroup );
	}

	int gc = pCurrentClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		pTrackGroup = pCurrentClip->GetTrackGroup( i );
		if ( pTrackGroup->IsVisible() && !pTrackGroup->IsMinimized() )
		{
			m_pDoc->SelectAll( SELECT_MOVIE, pTrackGroup );
		}
	}
}

void CClipEditorBasePage::OnKBDeselectAll()
{
	if ( !m_pDoc )
	{
		input()->OnKeyCodeUnhandled( KEY_ESCAPE );
		return;
	}

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	if ( selected.Count() <= 0 )
	{
		input()->OnKeyCodeUnhandled( KEY_ESCAPE );
		return;
	}

	SetLastClickedClip( NULL );
	m_pDoc->ClearSelection( SELECT_MOVIE );
}


//-----------------------------------------------------------------------------
// Returns the pixel for the drop time
//-----------------------------------------------------------------------------
int CClipEditorBasePage::GetPixelForDropTime( const ClipDropPos_t &pos )
{
	if ( !m_pDoc )
	{
		Assert( 0 );
		return 0;
	}

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	DmeTime_t time;

	switch( pos.where )
	{
	case DROP_START:
		time = m_pDoc->FromCurrentParentTime( pCurrentClip->GetStartTime(), false );
		return GetPixelForTime( time );

	case DROP_END:
		time = m_pDoc->FromCurrentParentTime( pCurrentClip->GetEndTime(), false );
		return GetPixelForTime( time );

	case DROP_UNKNOWN:
	case DROP_TIME:
		time = m_pDoc->FromCurrentMediaTime( pos.droptime, false );
		return GetPixelForTime( time );

	case DROP_CLIP_START:
		time = m_pDoc->FromCurrentMediaTime( pos.m_hClip->GetStartTime(), false );
		return GetPixelForTime( time );

	case DROP_CLIP_END:
		time = m_pDoc->FromCurrentMediaTime( pos.m_hClip->GetEndTime(), false );
		return GetPixelForTime( time );

	default:
		Assert(0);
		return 0;
	}
}


//-----------------------------------------------------------------------------
// Determine if we should be dropping clips at all
//-----------------------------------------------------------------------------
static bool ShouldDropFilmClips( CDmeTrack *pFilmTrack, CDmeClip *pDropClip, CUtlVector< CDmeClip * > &dropClips )
{
	// Is the clip we're dropping on in our list of clips to drop?
	// If not, then we want to drop.
	return ( dropClips.Find( pDropClip ) < 0 );
}


//-----------------------------------------------------------------------------
// Determine where to drop the film clip
//-----------------------------------------------------------------------------
void CClipEditorBasePage::DetermineFilmClipDropPoint( DmeTime_t localTime, CUtlVector< CDmeClip * > &dropClips, ClipDropPos_t &pos )
{
	if ( !m_pDoc )
		return;

	CDmeClip *pOwnerClip = m_pDoc->GetCurrentClip();
	if ( !pOwnerClip )
		return;

	CDmeTrack *pFilmTrack = pOwnerClip->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	CDmeClip *pClipUnderPixel = pFilmTrack->FindFilmClipAtTime( localTime );
	if ( pClipUnderPixel )
	{
		bool bLeftSide = ( localTime <= ( pClipUnderPixel->GetStartTime() + 0.5f * pClipUnderPixel->GetDuration() ) );
		pos.droptime = bLeftSide ? pClipUnderPixel->GetStartTime() : pClipUnderPixel->GetEndTime();

		// If the clip that's under us is one of the ones we plan on dropping, then abort
		if ( !ShouldDropFilmClips( pFilmTrack, pClipUnderPixel, dropClips ) )
		{
			pos.where = DROP_UNKNOWN;
			return;
		}
		 
		pos.where = bLeftSide ? DROP_CLIP_START : DROP_CLIP_END;
		pos.m_hClip = pClipUnderPixel;
		return;
	}

	// Clamp to the beginning + ending of the movie
	DmeTime_t ownerClipStartTime = pOwnerClip->GetStartInChildMediaTime();
	DmeTime_t ownerClipEndTime   = pOwnerClip->GetEndInChildMediaTime();

	// Time is within bounds of current movie
	CDmeClip *pPrevClip, *pNextClip;
	pFilmTrack->FindAdjacentFilmClips( localTime, pPrevClip, pNextClip );

	// Determine if the parent clip, or the first clip, has the earliest time
	// (Are there gaps at the beginning or end of the movie?)
	DmeTime_t minTime = ownerClipStartTime;
	DmeTime_t maxTime = ownerClipEndTime;
	if ( pNextClip )
	{
		minTime = MIN( minTime, pNextClip->GetStartTime() );
	}
	if ( pPrevClip )
	{
		maxTime = MAX( maxTime, pPrevClip->GetEndTime() );
	}

	// Found a gap, find the spot that's closest to the current time
	DmeTime_t prevTime = pPrevClip ? pPrevClip->GetEndTime() : minTime;
	DmeTime_t endTime = pNextClip ? pNextClip->GetStartTime() : maxTime;
 
	DmeTime_t flMidTime = ( prevTime + endTime ) * 0.5f;
	if ( localTime <= flMidTime )
	{
		if ( pPrevClip )
		{
			pos.where = DROP_CLIP_END;
			pos.m_hClip = pPrevClip;
		}
		else if ( minTime == ownerClipStartTime )
		{
			pos.where = DROP_START;
			pos.m_hClip = NULL;
		}
		else
		{
			pos.where = DROP_CLIP_START;
			pos.m_hClip = pNextClip;
		}
		pos.droptime = prevTime;
	}
	else
	{
		if ( pNextClip )
		{
			pos.where = DROP_CLIP_START;
			pos.m_hClip = pNextClip;
		}
		else if ( maxTime == ownerClipEndTime )
		{
			pos.where = DROP_END;
			pos.m_hClip = NULL;
		}
		else
		{
			pos.where = DROP_CLIP_END;
			pos.m_hClip = pPrevClip;
		}
		pos.droptime = endTime;
	}

	// If the clip we're dropping before/after is one of the ones we plan on dropping, then abort
	if ( pos.m_hClip.Get() && !ShouldDropFilmClips( pFilmTrack, pos.m_hClip.Get(), dropClips ) )
	{
		pos.where = DROP_UNKNOWN;
	}
}


//-----------------------------------------------------------------------------
// Drops a bunch of film clips at a specific time in the film track
//-----------------------------------------------------------------------------
void CClipEditorBasePage::DropFilmClipsAtTime( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& dmeclips, const ClipDropPos_t& droppos )
{
	if ( !m_pDoc )
		return;

	int c = dmeclips.Count();
	if ( c == 0 )
		return;

	if ( !pFilmTrack || !pFilmTrack->IsFilmTrack() )
		return;

	if ( droppos.where == DROP_UNKNOWN )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Drop Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );
	
	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeFilmClip *pFilmClip = CastElement<CDmeFilmClip>( pCurrentClip );
	Assert( pFilmClip );

	// Build a list of clips to shift with the film
	CUtlVector< ClipAssociation_t > association;
	pFilmClip->BuildClipAssociations( association );

	// Remove the film clips from the film track
	m_pDoc->RemoveClipsFromFilmTrack( pFilmTrack, dmeclips );

	switch ( droppos.where )
	{
	default:
	case DROP_UNKNOWN:
		Assert( 0 );
		break;

	case DROP_START:
		m_pDoc->AddFilmClipsToMovie( pCurrentClip, dmeclips, pCurrentClip->GetStartInChildMediaTime(), true );
		break;

	case DROP_END:
		{
			DmeTime_t duration( 0 );
			for ( int i = 0; i < c; ++i )
			{
				duration += dmeclips[i]->GetDuration();
			}
			m_pDoc->AddFilmClipsToMovie( pCurrentClip, dmeclips, pCurrentClip->GetEndInChildMediaTime() - duration, true );
		}
		break;

	case DROP_TIME:
		m_pDoc->AddFilmClipsToMovie( pCurrentClip, dmeclips, droppos.droptime, true );
		break;

	case DROP_CLIP_START:
		Assert( pFilmTrack->FindClip( const_cast< CDmeClip* >( droppos.m_hClip.Get() ) ) >= 0 );
		m_pDoc->AddFilmClipsToMovie( pCurrentClip, dmeclips, droppos.m_hClip->GetStartTime(), true );
		break;

	case DROP_CLIP_END:
		Assert( pFilmTrack->FindClip( const_cast< CDmeClip* >( droppos.m_hClip.Get() ) ) >= 0 );
		m_pDoc->AddFilmClipsToMovie( pCurrentClip, dmeclips, droppos.m_hClip->GetEndTime(), true );
		break;
	}

	pFilmClip->UpdateAssociatedClips( association );

	guard.Release();
	selchanged.Release();
	m_pDoc->NotifySelectionChanged();
}

void CClipEditorBasePage::ReplaceFilmClipsByName( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& dmeclips, bool bUseExistingTimeframes /*= false*/ )
{
	if ( !m_pDoc )
		return;

	int c = dmeclips.Count();
	if ( c == 0 )
		return;

	if ( !pFilmTrack || !pFilmTrack->IsFilmTrack() )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Replace Clips" );
	CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeFilmClip *pFilmClip = CastElement<CDmeFilmClip>( pCurrentClip );
	Assert( pFilmClip );

	if ( bUseExistingTimeframes )
	{
		// replace old clips with new, but keep existing timeframes
		for ( int i = 0; i < c; ++i )
		{
			CDmeClip *pNewClip = dmeclips[ i ];
			CDmeClip *pOldClip = pFilmTrack->FindNamedClip( pNewClip->GetName() );

			if ( !pOldClip || !pFilmTrack->RemoveClip( pOldClip ) )
				continue;

			m_pDoc->RemoveClipFromSelection( SELECT_MOVIE, pOldClip );

			pNewClip->SetStartTime ( pOldClip->GetStartTime () );
			pNewClip->SetDuration  ( pOldClip->GetDuration  () );
			pNewClip->SetTimeOffset( pOldClip->GetTimeOffset() );
			pNewClip->SetTimeScale ( pOldClip->GetTimeScale () );

			pOldClip->SetDuration( DMETIME_ZERO ); // HACK - needed so that CTimeLinePanel doesn't draw this panel in PaintBackground()

			pFilmTrack->AddClip( pNewClip );
		}

		m_pDoc->FixupFilmClipOverlaps( pFilmTrack );
	}
	else
	{
		// replace old clips with new, force new into same timeframe as old, and store new durations for later
		DmeTime_t *durations = ( DmeTime_t* )stackalloc( c * sizeof( DmeTime_t ) );
		DmeTime_t *offsets   = ( DmeTime_t* )stackalloc( c * sizeof( DmeTime_t ) );
		float     *scales    = ( float    * )stackalloc( c * sizeof( float ) );
		for ( int i = 0; i < c; ++i )
		{
			CDmeClip *pNewClip = dmeclips[ i ];
			CDmeClip *pOldClip = pFilmTrack->FindNamedClip( pNewClip->GetName() );

			if ( !pOldClip || !pFilmTrack->RemoveClip( pOldClip ) )
			{
				durations[ i ] = offsets[ i ] = DMETIME_INVALID;
				scales[ i ] = 1.0f;
				continue;
			}

			m_pDoc->RemoveClipFromSelection( SELECT_MOVIE, pOldClip );

			durations[ i ] = pNewClip->GetDuration();
			offsets  [ i ] = pNewClip->GetTimeOffset();
			scales   [ i ] = pNewClip->GetTimeScale();
			pNewClip->SetDuration  ( pOldClip->GetDuration() );
			pNewClip->SetTimeOffset( pOldClip->GetTimeOffset() );
			pNewClip->SetTimeScale ( pOldClip->GetTimeScale() );
			pNewClip->SetStartTime ( pOldClip->GetStartTime() );

			pOldClip->SetDuration( DMETIME_ZERO ); // HACK - needed so that CTimeLinePanel doesn't draw this panel in PaintBackground()

			pFilmTrack->AddClip( pNewClip );
		}

		// Build a list of clips to shift with the film
		CUtlVector< ClipAssociation_t > association;
		pFilmClip->BuildClipAssociations( association );

		// now set the new clips durations back to their original values, and let UpdateAssociatedClips do its thing
		for ( int i = 0; i < c; ++i )
		{
			if ( durations[ i ] == DMETIME_INVALID )
				continue;

			CDmeClip *pNewClip = dmeclips[ i ];
			DmeTime_t duration = pNewClip->GetDuration();
			if ( duration != durations[ i ] )
			{
				pNewClip->SetDuration( durations[ i ] );
				pFilmTrack->ShiftAllClipsAfter( pNewClip->GetStartTime(), durations[ i ] - duration );
			}
			pNewClip->SetTimeOffset( offsets[ i ] );
			pNewClip->SetTimeScale ( scales [ i ] );
		}

		m_pDoc->FixupFilmClipOverlaps( pFilmTrack );

		pFilmClip->UpdateAssociatedClips( association );
	}

	guard.Release();
	selchanged.Release();
	m_pDoc->NotifySelectionChanged();
}

void CClipEditorBasePage::OnKBFrameClips()
{
}

void CClipEditorBasePage::OnKBGroupClips()
{
	OnCreateGroup();
}

void CClipEditorBasePage::OnToggleHeadFixed()
{
	m_pDoc->SetHeadFixed( !m_pDoc->IsHeadFixed() );
}

DmeTime_t CClipEditorBasePage::GetTimeForPixelFraction( float flFrac ) const
{
	int px = (int)( flFrac * (float)( const_cast< CClipEditorBasePage * >( this )->GetWide() - 1 ) + 0.5f );
	return GetTimeForPixel( px );
}
