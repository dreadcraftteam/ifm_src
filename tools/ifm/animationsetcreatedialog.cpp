//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "AnimationSetCreateDialog.h"
#include "tier1/keyvalues.h"
#include "tier1/fmtstr.h"
#include "vgui/IVGui.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/ListPanel.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "datamodel/dmelement.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmedag.h"
#include "movieobjects/dmegamemodel.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "matsys_controls/MDLPicker.h"
#include "dme_controls/dmecontrols_utils.h"
#include "moviemaker.h"
#include "MovieDoc.h"
#include "ViewPortArea.h"
#include "DmePuppet.h"
#include "dmegameparticlesystem.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


using namespace vgui;


void CollectSearchPaths( CUtlVector< CUtlString > &paths )
{
	// Add all mods
	int nLen = g_pFullFileSystem->GetSearchPath( "GAME", false, NULL, 0 );
	char *pSearchPath = (char*)stackalloc( nLen * sizeof(char) );
	g_pFullFileSystem->GetSearchPath( "GAME", false, pSearchPath, nLen );
	char *pPath = pSearchPath;
	while( pPath )
	{
		char *pSemiColon = strchr( pPath, ';' );
		if ( pSemiColon )
		{
			*pSemiColon = 0;
		}

		Q_StripTrailingSlash( pPath );
		Q_FixSlashes( pPath );

		paths.AddToTail( pPath );

		pPath = pSemiColon ? pSemiColon + 1 : NULL;
	}
}

void GetPuppetList_R( CDmeDag *pDag, CUtlVector< CDmeDag* >& list )
{
	if ( pDag == NULL )
		return;

	if ( pDag->IsA< CDmeGameModel >() || pDag->IsA< CDmeCamera >() || pDag->IsA< CDmeProjectedLight >() || pDag->IsA< CDmeGameParticleSystem >() )
	{
		if ( list.Find( pDag ) == list.InvalidIndex() )
		{
			list.AddToTail( pDag );
		}
	}

	if ( !pDag->IsVisible() )
		return;

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		GetPuppetList_R( pDag->GetChild( i ), list );
	}
}

void RemovePuppetsAlreadyUsedByCurrentAnimationSets( CUtlVector< CDmeDag* >& list, CDmeFilmClip *pFilmClip )
{
	if ( pFilmClip == NULL )
		return ;

	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		CDmeDag *pDag = GetAnimSetTargetDag( pAnimSet );
		if ( !pDag )
			continue;

		list.FindAndRemove( pDag );
	}
}

//-----------------------------------------------------------------------------
// Purpose: particle system picker dialog
//-----------------------------------------------------------------------------
CParticleSystemPickerFrame::CParticleSystemPickerFrame( vgui::Panel *pParent, const char *pTitle )
: BaseClass( pParent, pTitle )
{
	SetDeleteSelfOnClose( true );

	SetSize( 450, 200 );

	m_pFileLabel	= new vgui::Label( this, "FileLabel",	  "Particle System Definition File:" );
	m_pPSLabel		= new vgui::Label( this, "PSLabel",		  "Particle System Definition:" );
	m_pStartLabel	= new vgui::Label( this, "StartLabel",	  "Start Time:" );
	m_pDurationLabel= new vgui::Label( this, "DurationLabel", "Emission Duration:" );
	m_pLifetimeLabel= new vgui::Label( this, "LifetimeLabel", "Particle System Lifetime:" );

	m_pFileList				= new vgui::ComboBox( this, "FileCombo", 10, false );
	m_pParticleSystemList	= new vgui::ComboBox( this, "PSCombo", 10, false );
	m_pParticleSystemList->RemoveActionSignalTarget( this );

	m_pStartText	= new vgui::TextEntry( this, "StartText" );
	m_pDurationText = new vgui::TextEntry( this, "DurationText" );
	m_pLifetimeText = new vgui::TextEntry( this, "LifetimeText" );

	m_pStartText   ->RemoveActionSignalTarget( this );
	m_pDurationText->RemoveActionSignalTarget( this );
	m_pLifetimeText->RemoveActionSignalTarget( this );
}

void CParticleSystemPickerFrame::DoModal( KeyValues *pContextKeyValues /*=NULL*/ )
{
	PopulateFileList();
	PopulateParticleSystemList();
	if ( CMovieDoc *pDoc = g_pMovieMaker->GetDocument() )
	{
		DmeTime_t time = pDoc->GetTime();
		m_pStartText->SetText( CFmtStr( "%.4f", time.GetSeconds() ) );
	}
	BaseClass::DoModal( pContextKeyValues );
}

void CParticleSystemPickerFrame::PopulateFileList()
{
	m_pFileList->SetText( "" );
	m_pFileList->DeleteAllItems();

	CUtlVector< CUtlString > paths;
	CollectSearchPaths( paths );

	int nPaths = paths.Count();
	for ( int pi = 0; pi < nPaths; ++pi )
	{
		const char *pPath = paths[ pi ];
		char mod[ MAX_PATH ];
		V_FileBase( pPath, mod, sizeof( mod ) );

		char filter[ MAX_PATH ];
		V_snprintf( filter, sizeof( filter ), "%s\\particles\\*.pcf", pPath );

		FileFindHandle_t handle;
		const char *pFileName = g_pFullFileSystem->FindFirst( filter, &handle );
		while ( pFileName )
		{
			char fullpath[ MAX_PATH ];
			V_snprintf( fullpath, sizeof( fullpath ), "%s\\particles\\%s", mod, pFileName );
			m_pFileList->AddItem( fullpath, NULL );

			pFileName = g_pFullFileSystem->FindNext( handle );
		}
	}

	m_pFileList->SetNumberOfEditLines( m_pFileList->GetItemCount() );
}

void CParticleSystemPickerFrame::PopulateParticleSystemList()
{
	m_pParticleSystemList->SetText( "" );
	m_pParticleSystemList->DeleteAllItems();

	char filename[ MAX_PATH ];
	m_pFileList->GetText( filename, sizeof( filename ) );

	CDisableUndoScopeGuard sg;

	CDmElement *pRoot = NULL;
	DmFileId_t fileid = g_pDataModel->RestoreFromFile( filename, NULL, NULL, &pRoot, CR_FORCE_COPY );
	if ( !pRoot )
		return;

	CDmrElementArray<> particleSystemList( pRoot, "particleSystemDefinitions" );
	int nParticleSystems = particleSystemList.Count();
	for ( int i = 0; i < nParticleSystems; ++i )
	{
		CDmElement *pParticleSystemDefinition = particleSystemList[i];
		if ( !pParticleSystemDefinition )
			continue;

		const char *pName = pParticleSystemDefinition->GetName();
		if ( !pName || !*pName )
			continue;

		m_pParticleSystemList->AddItem( pName, NULL );
	}

	m_pParticleSystemList->SetNumberOfEditLines( m_pParticleSystemList->GetItemCount() );

	g_pDataModel->UnloadFile( fileid );
}

void CParticleSystemPickerFrame::PerformLayout( int x, int y, int w, int h )
{
	y += 5;
	m_pFileLabel->SetBounds( x, y, 160, 20 );
	m_pFileList ->SetBounds( x + 160, y, 270, 20 );

	y += 25;
	m_pPSLabel			 ->SetBounds( x, y, 160, 20 );
	m_pParticleSystemList->SetBounds( x + 160, y, 270, 20 );

	y += 25;
	m_pStartLabel->SetBounds( x, y, 160, 20 );
	m_pStartText ->SetBounds( x + 160, y, 100, 20 );

	y += 25;
	m_pDurationLabel->SetBounds( x, y, 160, 20 );
	m_pDurationText ->SetBounds( x + 160, y, 100, 20 );

	y += 25;
	m_pLifetimeLabel->SetBounds( x, y, 160, 20 );
	m_pLifetimeText ->SetBounds( x + 160, y, 100, 20 );
}

void CParticleSystemPickerFrame::WriteDataToKeyValues( KeyValues *pKV, bool bOk )
{
	char text[ 256 ];
	m_pParticleSystemList->GetText( text, sizeof( text ) );
	pKV->SetString( "particleSystem", text );

	pKV->SetFloat( "start",				m_pStartText->GetValueAsFloat() );
	pKV->SetFloat( "emissionDuration",	m_pDurationText->GetValueAsFloat() );
	pKV->SetFloat( "renderDuration",	m_pLifetimeText->GetValueAsFloat() );
}

void CParticleSystemPickerFrame::OnTextChanged( const char *text )
{
	PopulateParticleSystemList();
}


//-----------------------------------------------------------------------------
// Sort by MDL name
//-----------------------------------------------------------------------------
static int __cdecl AnimationSetPuppetBrowserSortFunc( vgui::ListPanel *pPanel, const ListPanelItem &item1, const ListPanelItem &item2 )
{
	CDmeDag *pDag1 = GetElementKeyValue< CDmeDag >( item1.kv, "handle" );
	CDmeDag *pDag2 = GetElementKeyValue< CDmeDag >( item2.kv, "handle" );

	if ( !pDag1 )
		return -1;
	if ( !pDag2 )
		return 1;

	CUtlSymbolLarge symType1 = pDag1->GetType();
	CUtlSymbolLarge symType2 = pDag2->GetType();
	if ( symType1 != symType2 )
	{
		// TODO - clean this up
		if ( pDag1->IsA< CDmeCamera >() )
			return -1;
		if ( pDag2->IsA< CDmeCamera >() )
			return 1;
		if ( pDag1->IsA< CDmeLight >() )
			return -1;
		if ( pDag2->IsA< CDmeLight >() )
			return 1;
		if ( pDag1->IsA< CDmeGameModel >() )
			return -1;
		if ( pDag2->IsA< CDmeGameModel >() )
			return 1;

		return symType1 < symType2 ? -1 : 1;
	}

	const char *string1 = item1.kv->GetString( "modelname" );
	const char *string2 = item2.kv->GetString( "modelname" );
	bool bBrushModel1 = *string1 == '*';
	bool bBrushModel2 = *string2 == '*';
	if ( bBrushModel1 != bBrushModel2 )
		return bBrushModel1 ? -1 : 1;

	return Q_stricmp( string1, string2 );
}


//-----------------------------------------------------------------------------
// Purpose: Constructor, destructor
//-----------------------------------------------------------------------------
CAnimationSetModelPickerFrame::CAnimationSetModelPickerFrame( vgui::Panel *pParent, const char *pTitle, CDmeFilmClip *pClip, CViewPortArea *pViewportArea ) : 
	BaseClass( pParent, "AnimationSetModelPickerFrame" ), m_pViewportArea( pViewportArea ), m_bMouseDown( false )
{
	Assert( pClip );
	m_hFilmClip = pClip;
	m_pContextKeyValues = NULL;
	SetDeleteSelfOnClose( true );
	SetBlockDragChaining( true );

	m_pModelBrowser = new vgui::ListPanel( this, "AnimationSetBrowser" );
 	m_pModelBrowser->AddColumnHeader( 0, "modelname", "Puppets", 150, 0 );
 	m_pModelBrowser->SetDragEnabled( true );
 	m_pModelBrowser->AddActionSignalTarget( this );
	m_pModelBrowser->SetSortFunc( 0, AnimationSetPuppetBrowserSortFunc );
	m_pModelBrowser->SetSortColumn( 0 );

	// filter selection
	m_pFilterList = new TextEntry( this, "FilterList" );
	m_pFilterList->AddActionSignalTarget( this );

	// Ok, cancel
	m_pOpenButton = new Button( this, "OkButton", "#VGui_OK", this, "Ok" );
	m_pCancelButton = new Button( this, "CancelButton", "#VGui_Cancel", this, "Cancel" );

	m_hEyeDropperCursor = surface()->CreateCursorFromFile( "resource/eyedropper.cur" );

	LoadControlSettingsAndUserConfig( "resource/SFM_AnimationSetModelPickerFrame.res" );
	SetTitle( pTitle, false );
}

CAnimationSetModelPickerFrame::~CAnimationSetModelPickerFrame()
{
	CleanUpMessage();
}


//-----------------------------------------------------------------------------
// Deletes the message
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::CleanUpMessage()
{
	if ( m_pContextKeyValues )
	{
		m_pContextKeyValues->deleteThis();
		m_pContextKeyValues = NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: called to open
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::Activate()
{
	PopulateBrowser();
	BaseClass::Activate();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::OnKeyCodeTyped( KeyCode code )
{
	if ( ( code == KEY_UP ) || ( code == KEY_DOWN ) || ( code == KEY_PAGEUP ) || ( code == KEY_PAGEDOWN ) )
	{
		KeyValues *pMsg = new KeyValues( "KeyCodeTyped", "code", code );
		vgui::ipanel()->SendMessage( m_pModelBrowser->GetVPanel(), pMsg, GetVPanel());
		pMsg->deleteThis();
	}
	else
	{
		BaseClass::OnKeyCodeTyped( code );
	}
}

void AddItemToModelBrowser( vgui::ListPanel *pModelBrowser, const char *pModelName, CDmeDag *pDag )
{
	KeyValues *kv = new KeyValues( "node", "modelname", pModelName );
	SetElementKeyValue( kv, "handle", pDag );
	pModelBrowser->AddItem( kv, 0, false, false );
}

//-----------------------------------------------------------------------------
// Purpose: refreshes the file list
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::PopulateBrowser()
{
	m_pModelBrowser->RemoveAll();

	if ( !m_hFilmClip.Get() )
		return;

	m_DagPickList.RemoveAll();
	m_DagPickList.AddToTail( m_hFilmClip->GetCamera() );
	GetPuppetList_R( m_hFilmClip->GetScene(), m_DagPickList );

	// Now remove any puppets referenced by current animation sets
	RemovePuppetsAlreadyUsedByCurrentAnimationSets( m_DagPickList, m_hFilmClip );

	// Check the filter matches
	int nCount = m_DagPickList.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeDag *pDag = m_DagPickList[ i ];
		if ( !pDag )
			continue;

		const char *pName = pDag->GetName();
		if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pDag ) )
		{
			pName = pGameModel->GetModelName();
		}

		if ( !pName || !*pName )
			continue;

		if ( m_Filter.Length() && !Q_stristr( pName, m_Filter.Get() ) )
			continue;

		AddItemToModelBrowser( m_pModelBrowser, pName, pDag );
	}

	m_pModelBrowser->SortList();
}


//-----------------------------------------------------------------------------
// Purpose: refreshes dialog on text changing
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::OnTextChanged()
{
	char filter[ 256 ];
	m_pFilterList->GetText( filter, sizeof( filter ) );
	if ( Q_stricmp( filter, m_Filter ) )
	{
		int nLength = m_pFilterList->GetTextLength();
		m_Filter.SetLength( nLength );
		if ( nLength > 0 )
		{
			m_pFilterList->GetText( m_Filter.Get(), nLength+1 );
		}
		PopulateBrowser();
	}
}


//-----------------------------------------------------------------------------
// Purpose: Activate the dialog
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::DoModal( KeyValues *pKeyValues )
{
	CleanUpMessage();
	m_pContextKeyValues = pKeyValues;
	m_bAnimsetsCreated = false;
	PopulateBrowser();
	BaseClass::DoModal();
}

//-----------------------------------------------------------------------------
// On command
//-----------------------------------------------------------------------------
void CAnimationSetModelPickerFrame::OnCommand( const char *pCommand )
{
	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		int nSelected = m_pModelBrowser->GetSelectedItemsCount();
		if ( nSelected == 0 || m_bAnimsetsCreated )
		{
			CloseModal();
			return;
		}

		m_bAnimsetsCreated = true;

		KeyValues *pActionKeys = new KeyValues( "AnimationSetModelPicked" );
		SetElementKeyValue( pActionKeys, "clip", m_hFilmClip );

		int nSelectedAndValid = 0;
		for ( int i = 0; i < nSelected; ++i )
		{
			int nIndex = m_pModelBrowser->GetSelectedItem( i );
			KeyValues *pItemKeyValues = m_pModelBrowser->GetItem( nIndex );

			CDmeDag *pDag = GetElementKeyValue< CDmeDag >( pItemKeyValues, "handle" );

			SetElementKeyValue( pActionKeys, CFmtStr( "target%d", nSelectedAndValid ), pDag );

			++nSelectedAndValid;
		}

		pActionKeys->SetInt( "count", nSelectedAndValid );

		if ( m_pContextKeyValues )
		{
			pActionKeys->AddSubKey( m_pContextKeyValues );

			// This prevents them from being deleted later
			m_pContextKeyValues = NULL;
		}

		PostActionSignal( pActionKeys );
		CloseModal();
		return;
	}

	if ( !Q_stricmp( pCommand, "Cancel" ) )
	{
		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}

void CAnimationSetModelPickerFrame::OnThink()
{
	BaseClass::OnThink();

	if ( !IsVisible() || !m_pViewportArea )
		return;

	// If the cursor was clicked outside the dialog and within
	// the viewport determine which puppet was under the cursor
	int mx, my;
	vgui::input()->GetCursorPos( mx, my );
	if ( !IsWithin( mx, my ) && m_pViewportArea->IsWithin( mx, my ) )
	{
		vgui::surface()->SetCursor( m_hEyeDropperCursor );

		// Determine if the mouse was just clicked
		bool bMouseDown = vgui::input()->IsMouseDown( MOUSE_LEFT );
		if ( bMouseDown && !m_bMouseDown )
		{
			CDmePuppet *pPuppet = m_pViewportArea->FindPuppetUnderCursor( &m_DagPickList );
			CDmeDag *pPickedDag = pPuppet ? pPuppet->GetDmeModel() : NULL;
			if ( pPickedDag )
			{
				for ( int itemID = m_pModelBrowser->FirstItem(); itemID != m_pModelBrowser->InvalidItemID(); itemID = m_pModelBrowser->NextItem( itemID ) )
				{
					if ( m_pModelBrowser->IsItemSelected( itemID ) )
						continue;

					KeyValues *pItemData = m_pModelBrowser->GetItem( itemID );
					CDmeDag *pItemDag = GetElementKeyValue< CDmeDag >( pItemData, "handle" );
					if ( pItemDag == pPickedDag )
					{
						m_pModelBrowser->AddSelectedItem( itemID );
						m_pModelBrowser->ScrollToItem( itemID );
						break;
					}
				}
			}
		}

		m_bMouseDown = bMouseDown;
	}
}
