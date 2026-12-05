//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: Core Movie Maker UI API
//
//=============================================================================

#include "cbase.h"
#include "moviemaker.h"
#include "tier1/keyvalues.h"
#include "tier0/icommandline.h"
#include "datacache/idatacache.h"
#include "datacache/imdlcache.h"
#include "IStudioRender.h"
#include "engine/ivmodelinfo.h"
#include "engine/ivmodelrender.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/IMesh.h"
#include "materialsystem/IColorCorrection.h"
#include "ivrenderview.h"
#include "bitmap/TGALoader.h"
#include "bitmap/TGAWriter.h"
#include "vgui/ILocalize.h"
#include "vgui/IInput.h"
#include "vgui/cursor.h"
#include "vgui/ISystem.h"
#include "vgui/MouseCode.h"
#include "vgui/isurface.h"
#include "vgui/IVGui.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/MenuItem.h"
#include "vgui_controls/TextEntry.h"
#include "vgui_controls/RadioButton.h"
#include "vgui_controls/FileOpenDialog.h"
#include "vgui_controls/MessageBox.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "dme_controls/baseanimsetattributesliderpanel.h"
#include "vgui_controls/AnimationController.h"
#include "matsys_controls/vmtpicker.h"
#include "dme_controls/dmepanel.h"
#include "toolutils/enginetools_int.h"
#include "toolutils/toolmenubar.h"
#include "toolutils/recentfilelist.h"
#include "toolutils/toolmenubutton.h"
#include "toolutils/tooleditmenubutton.h"
#include "toolutils/toolhelpmenubutton.h"
#include "toolutils/toolswitchmenubutton.h"
#include "toolframework/ienginetool.h"
#include "particles/particles.h"
#include "MovieDoc.h"
#include "ClipBrowserPage.h"
#include "ClipEditorTimelinePage.h"
#include "ClipEditorStoryboardPage.h"
#include "toolutils/ConsolePage.h"
#include "toolviewportpage.h"
#include "toolviewportfullscreenpage.h"
#include "toolreplayeditorpage.h"
#include "SetClipNameDialog.h"
#include "SetProgressiveRefinementDialog.h"
#include "toolutils/savewindowpositions.h"
#include "CompositingMaterialProxies.h"
#include "datamodel/dmelement.h"
#include "movieobjects/dmeeditortypedictionary.h"
#include "dme_controls/filelistmanager.h"
#include "statusbar.h"
#include "vguimatsurface/imatsystemsurface.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetimeframe.h"
#include "avi/iavi.h"
#include "materialsystem/IMaterialSystem.h"
#include "materialsystem/IMesh.h"
#include "materialsystem/IMaterial.h"
#include "MovieLayoff.h"
#include "posterlayoff.h"
#include "PropertiesContainer.h"
#include "matsys_controls/colorpickerpanel.h"
#include "dme_controls/dmepicker.h"
#include "dme_controls/soundpicker.h"
#include "matsys_controls/assetpicker.h"
#include "sfmobjects/sfmscriptmgr.h"
#include "sfmobjects/dmegrapheditorstate.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmesound.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmeparticlesystemdefinition.h"
#include "iscenetokenprocessor.h"
#include "AnimationSetEditor.h"
#include "AnimationSetEditorController.h"
#include "tier3/tier3.h"
#include "vgui_controls/propertysheet.h"
#include "tier2/fileutils.h"
#include "cdll_int.h"
#include "dmserializers/idmserializers.h"
#include "sfmobjects/SFMPhonemeExtractor.h"
#include "ipreviewchangedlistener.h"
#include "dmepuppetcollide.h"
#include "vphysics_interface.h"
#include "tier1/convar.h"
#include "PhonemeConverter.h"
#include <ctype.h>
#include "animsettimelineoverlaypanel.h"
#include "tier3/scenetokenprocessor.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "soundchars.h"
#include "dmetransformpath.h"
#include "ViewPortArea.h"
#include "scripteditorpage.h"
#include "p4lib/ip4.h"

#include "videocachectrl.h"

#include "comiccreator/comicbookdefines.h"
#include "comiccreator/comicbookcontroller.h"
#include "comiccreator/comiceditorpage.h"
#include "comiccreator/comictemplatespage.h"
#include "comiccreator/comicpagetransportpage.h"

#include "movieobjects/dmeusersettings.h"

// Embed python
#include "python/2.5/Python.h"
#include "python/valvePython/valvePython.h"

#include "infopage.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

CON_COMMAND( ifm_releasemousecapture, "This is a hack which releases any current mouse capture." )
{
	vgui::input()->SetMouseCapture( NULL );
}

CON_COMMAND( sfm_symbols, "Display datamodel symbol table" )
{
	g_pDataModel->DumpSymbolTable();
}

CON_COMMAND( sfm_memory, "Display memory used by the SFM, add shots to break down on per-shot basis" )
{
	if ( args.ArgC() == 2 && !Q_stricmp( args.Arg(1 ), "shots" ) )
	{
		CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
		if ( pDoc )
		{
			CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
			if ( pMovie )
			{
				CDmeTrack *pFilmTrack = pMovie->GetFilmTrack();
				int c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
				for ( int i = 0; i < c; ++i )
				{
					CDmeFilmClip *pSubClip = static_cast< CDmeFilmClip* >( pFilmTrack->GetClip( i ) );
					if ( !pSubClip )
						continue;

					Msg( "memory for shot %s\n", pSubClip->GetName() );
					g_pDataModel->DisplayMemoryStats( pSubClip->GetHandle() );
				}
			}
		}

		Msg( "totals\n" );
	}

	g_pDataModel->DisplayMemoryStats( );
}

static bool g_bHideFilmMaker = false;

// NOTE: Not sure if this is the proper way to have a ConCommand double as a var.
CON_COMMAND( sfm_visible, "Show/hide SFM." )
{
	if ( args.ArgC() != 2 )
	{
		DevMsg( "Failed.  Use: sfm_visible <0 or 1>\n" );
		return;
	}

	g_bHideFilmMaker = *args[1] == '0';

	if ( g_pMovieMaker && g_pMovieMaker->GetDocument() )
	{
		if ( g_bHideFilmMaker )
		{
			g_pMovieMaker->GetDocument()->SetGameInputEnabled( false );
		}
		else
		{
			g_pMovieMaker->PerformNew();
		}
	}
}

CON_COMMAND( sfm_reloadschemes, "Reload scheme files." )
{
	vgui::scheme()->ReloadSchemes();
	if ( g_pMovieMaker )
	{
		g_pMovieMaker->InvalidateLayout( false, true );
	}
}

#define IFM_UNDODENY_SOUND "tools/ifm/ifm_denyundo.wav"

//-----------------------------------------------------------------------------
// Default rendering dimensions
//-----------------------------------------------------------------------------
#define DEFAULT_LAYOFF_WIDTH		1280
#define DEFAULT_LAYOFF_HEIGHT		720
#define DEFAULT_GUARDBAND_HEIGHT	36

//-----------------------------------------------------------------------------
// Singleton interfaces
//-----------------------------------------------------------------------------
extern IVModelInfoClient *modelinfoclient;
IVModelRender *modelrender = NULL;
IVRenderView *render = NULL;
IPhysicsSurfaceProps* physprops = NULL;
CDmeEditorTypeDictionary *g_pEditorTypeDict = NULL;
CIFMTool *g_pMovieMaker = NULL;
class IVEngineClient *engineClient = NULL;
CreateInterfaceFn g_pToolsFactory = NULL;

extern IParticleSystemQuery *g_pDmeParticleSystemQuery;
void SetDmeBaseParticleSystemQuery( IParticleSystemQuery *pBaseQuery ); // 

const char *GetVGuiControlsModuleName()
{
	return "IFM";
}


USING_DMEPANEL_FACTORY( CParticleSystemPreviewPanel, DmeParticleSystemDefinition );
USING_DMEPANEL_FACTORY( CParticleSystemDmePanel, DmeParticleSystemDefinition );


//-----------------------------------------------------------------------------
// Connect, disconnect
//-----------------------------------------------------------------------------
bool ConnectTools( CreateInterfaceFn factory )
{
	g_pToolsFactory = factory;

	if (
		 !( modelrender = ( IVModelRender * )factory( VENGINE_HUDMODEL_INTERFACE_VERSION, NULL ) ) ||
		 !( render = ( IVRenderView * )factory( VENGINE_RENDERVIEW_INTERFACE_VERSION, NULL ) ) ||
		 !( physprops = (IPhysicsSurfaceProps *)factory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, NULL  ) ) ||
		 !( engineClient = ( IVEngineClient * )factory( VENGINE_CLIENT_INTERFACE_VERSION, NULL ) )
		)
	{
		Warning( "IFM is missing required interfaces!\n" );
		return false;
	}

	if ( !g_pDmElementFramework || !materials || !colorcorrection || 
		 !g_pMaterialSystemHardwareConfig || !g_pDataCache || !g_pMDLCache || 
		 !studiorender || !g_pAVI || !g_pMatSystemSurface )
	{
		Warning( "IFM is missing required interfaces!\n" );
		return false;
	}

	return true;
}

void DisconnectTools( )
{
	modelinfoclient = NULL;
	modelrender = NULL;
	render = NULL;
	engineClient = NULL;
	physprops = NULL;
}


//-----------------------------------------------------------------------------
// Singleton instance
//-----------------------------------------------------------------------------
CIFMTool *g_pIFMTool = NULL;

void CreateTools()
{
	g_pMovieMaker = g_pIFMTool = new CIFMTool( "#CIFMTool" );
}



//-----------------------------------------------------------------------------
//
// The File menu
//
//-----------------------------------------------------------------------------
class CIFMFileMenuButton : public CToolFileMenuButton
{
	DECLARE_CLASS_SIMPLE( CIFMFileMenuButton, CToolFileMenuButton );
public:
	CIFMFileMenuButton( CIFMTool *parent, const char *panelName, const char *text, vgui::Panel *pActionSignalTarget, IFileMenuCallbacks *pFileMenuCallback );
	virtual void OnShowMenu(vgui::Menu *menu);

private:
	CIFMTool *m_pTool;
	vgui::Menu *m_pExport;
	vgui::Menu *m_pImport;
};

CIFMFileMenuButton::CIFMFileMenuButton( CIFMTool *parent, const char *panelName, const char *text, vgui::Panel *pActionSignalTarget, IFileMenuCallbacks *pFileMenuCallback )
	: BaseClass( parent, panelName, text, pActionSignalTarget, pFileMenuCallback )
{
	int findSlot = FindMenuItem( "exit" );

	m_pExport = new vgui::Menu( this, "Export" );
	int nExport = m_pMenu->AddCascadingMenuItem( "#BxExport", pActionSignalTarget, m_pExport );
	m_pExport->AddMenuItem( "layoff", "#BxLayoff", new KeyValues( "OnLayoff" ), pActionSignalTarget );
	m_pExport->AddMenuItem( "poster", "#BxLayoffPoster", new KeyValues( "OnLayoffPoster" ), pActionSignalTarget );
	m_pExport->AddMenuItem( "export_render_settings", "#BxExportRenderSettings", new KeyValues( "ExportRenderSettings" ), pActionSignalTarget );
	m_pExport->AddMenuItem( "export_movie_settings",  "#BxExportMovieSettings",  new KeyValues( "ExportMovieSettings" ),  pActionSignalTarget );

	m_pImport = new vgui::Menu( this, "Import" );
	int nImport = m_pMenu->AddCascadingMenuItem( "#BxImport", pActionSignalTarget, m_pImport );
	m_pImport->AddMenuItem( "import_render_settings", "#BxImportRenderSettings", new KeyValues( "ImportRenderSettings" ), pActionSignalTarget );
	m_pImport->AddMenuItem( "import_movie_settings",  "#BxImportMovieSettings",  new KeyValues( "ImportMovieSettings" ),  pActionSignalTarget );

	int nPublish = AddMenuItem( "publish", "#BxPublish", new KeyValues( "OnPublish" ), pActionSignalTarget );

	int nExportMovie = AddMenuItem( "Export Movie", "#BxExportMovie", new KeyValues( "OnLayoff" ), pActionSignalTarget, NULL, "file_layoff" );
	int nLoadMap = AddMenuItem( "Load Map", "#BxLoadMap", new KeyValues( "OnLoadMap" ), pActionSignalTarget, NULL, "file_load_map" );

	MoveMenuItem( nLoadMap, findSlot );
	MoveMenuItem( nImport, findSlot );
	MoveMenuItem( nExport, findSlot );
	MoveMenuItem( nExportMovie, findSlot );
	MoveMenuItem( nPublish, findSlot );
	AddSeparatorAfterItem( "publish" );
	m_pTool = parent;
}

void CIFMFileMenuButton::OnShowMenu( vgui::Menu *menu )
{
	BaseClass::OnShowMenu( menu );

	// Update the menu
	int id;

	CMovieDoc *pDoc = m_pTool->GetDocument();

	//id = FindMenuItem( "import" );
	//m_pMenu->SetItemEnabled( id, pDoc != NULL ? true : false );

	id = FindMenuItem( "layoff" );
	m_pMenu->SetItemEnabled( id, pDoc != NULL ? true : false );

	id = FindMenuItem( "poster" );
	m_pMenu->SetItemEnabled( id, pDoc != NULL ? true : false );
}


//-----------------------------------------------------------------------------
//
// The View menu
//
//-----------------------------------------------------------------------------
class CIFMViewMenuButton : public CToolMenuButton
{
	DECLARE_CLASS_SIMPLE( CIFMViewMenuButton, CToolMenuButton );
public:
	CIFMViewMenuButton( CIFMTool *parent, const char *panelName, const char *text, vgui::Panel *pActionSignalTarget );
	virtual void OnShowMenu(vgui::Menu *menu);

private:
	CIFMTool *m_pTool;
};

class SFMToolManager
{
public:

	struct SFMToolInfo_t
	{
		int				m_nMenuGroup;
		CUtlString		m_ShortName;
		CUtlString		m_ToolName;
		int				m_nDefaultLayoutGroup;    // 0, 1, 2, etc.
		int				m_nDefaultLayoutPosition;  // Position w/in group

		bool			m_bContextMenu;
		// Menu item in view button
		int				m_nMenuID;
		// ptr to tool
		vgui::PHandle	m_hToolInstance;

		static bool DefaultLayoutLessFunc( SFMToolInfo_t * const &lhs, SFMToolInfo_t * const &rhs )
		{
			if ( lhs->m_nDefaultLayoutGroup != rhs->m_nDefaultLayoutGroup )
			{
				return lhs->m_nDefaultLayoutGroup < rhs->m_nDefaultLayoutGroup;
			}

			return lhs->m_nDefaultLayoutPosition < rhs->m_nDefaultLayoutPosition;
		}
	};

	SFMToolManager()
	{
		AddEntry( 0, "properties",						"#BxElementProperties",				0, 0 );
		AddEntry( 0, "clipbrowser",						"#BxToolClipBrowser",				0, 1 );
		AddEntry( 0, "animseteditor",					"#BxToolAnimationSetEditor",		0, 2 );
		AddEntry( 0, "filemanager",						"#BxFileManager",					0, 3 );
		AddEntry( 0, "scripteditor",					"#BxScriptEditor",					0, 4 );
		AddEntry( 0, "infopage",						"#SFMInfoPage",						0, 5 );
		AddEntry( 0, "timeline",						"#BxToolTimeline",					1, 0 );
		AddEntry( 0, "storyboard",						"#BxToolStoryboard",				1, 1 );
		AddEntry( 0, "engineviewport",					"#BxToolEngineViewport",			2, 0 );
		AddEntry( 0, "console",							"#BxConsole",						2, 1 );

		AddEntry( 1, COMICEDITORPAGE_MENUID,			COMICEDITORPAGE_MENUTEXT,			2, 2 );
		AddEntry( 1, COMICPAGETRANSPORTPAGE_MENUID,		COMICPAGETRANSPORTPAGE_MENUTEXT,	1, 2 );
		AddEntry( 1, COMICTEMPLATESPAGE_MENUID,			COMICTEMPLATESPAGE_MENUTEXT,		0, 6 );
	}

	void AddSFMTool( char const *pToolName, Panel *pTool, bool bHasContextMenu = true )
	{
		SFMToolInfo_t *pInfo = FindSFMToolByName( pToolName );
		Assert( pInfo );
		if ( !pInfo )
		{
			return;
		}
		pInfo->m_hToolInstance = pTool;
		pInfo->m_bContextMenu = bHasContextMenu;
	}

	SFMToolInfo_t *FindSFMToolByPanel( Panel *pPanel )
	{
		for ( int i = 0; i < m_ToolInfo.Count(); ++i )
		{
			SFMToolInfo_t *pInfo = &m_ToolInfo[ i ];
			if ( pInfo->m_hToolInstance == pPanel )
				return pInfo;
		}
		return NULL;
	}


	SFMToolInfo_t *FindSFMToolByName( char const *pToolName )
	{
		for ( int i = 0; i < m_ToolInfo.Count(); ++i )
		{
			SFMToolInfo_t *pInfo = &m_ToolInfo[ i ];
			if ( !Q_stricmp( pToolName, pInfo->m_ToolName ) )
				return pInfo;
		}
		return NULL;
	}

	int Count() const
	{
		return m_ToolInfo.Count();
	}

	SFMToolInfo_t *Get( int index )
	{
		return &m_ToolInfo[ index ];
	}

	const SFMToolInfo_t *Get( int index ) const
	{
		return &m_ToolInfo[ index ];
	}
private:

	void AddEntry( int nMenuGroup, char const *pShortName, char const *pToolName, int nDefaultLayoutGroup, int nDefaultLayoutGroupPosition )
	{
		 SFMToolInfo_t *pInfo = &m_ToolInfo[ m_ToolInfo.AddToTail() ];
		 pInfo->m_nMenuGroup = nMenuGroup;
		 pInfo->m_ShortName = pShortName;
		 pInfo->m_ToolName = pToolName;
		 pInfo->m_nDefaultLayoutGroup = nDefaultLayoutGroup;    // 0, 1, 2, etc.
		 pInfo->m_nDefaultLayoutPosition = nDefaultLayoutGroupPosition;  // Position w/in group
	}

	CUtlVector< SFMToolInfo_t > m_ToolInfo;
};

static SFMToolManager g_ToolMgr;

CIFMViewMenuButton::CIFMViewMenuButton( CIFMTool *parent, const char *panelName, const char *text, vgui::Panel *pActionSignalTarget )
	: BaseClass( parent, panelName, text, pActionSignalTarget )
{
	m_pTool = parent;

	int nCurGroup = 0;
	for ( int i = 0; i < g_ToolMgr.Count(); ++i )
	{
		SFMToolManager::SFMToolInfo_t *info = g_ToolMgr.Get( i );
		if ( info->m_nMenuGroup != nCurGroup )
		{
			AddSeparator();
			nCurGroup = info->m_nMenuGroup;
		}

		info->m_nMenuID = AddCheckableMenuItem( info->m_ShortName, info->m_ToolName, new KeyValues ( "OnToggleToolWindow", "name", info->m_ToolName ), pActionSignalTarget );
	}

	AddSeparator();
	AddMenuItem( "defaultlayout", "#BxViewDefaultLayout", new KeyValues ( "Command", "command", "OnDefaultLayout"), pActionSignalTarget );

	SetMenu(m_pMenu);
}

void CIFMViewMenuButton::OnShowMenu(vgui::Menu *menu)
{
	BaseClass::OnShowMenu( menu );

	// Update the menu
	int id;

	CMovieDoc *pDoc = m_pTool->GetDocument();
	if ( pDoc )
	{
		for ( int i = 0; i < g_ToolMgr.Count(); ++i )
		{
			SFMToolManager::SFMToolInfo_t *info = g_ToolMgr.Get( i );
			m_pMenu->SetItemEnabled( info->m_nMenuID, true );
			m_pMenu->SetMenuItemChecked( info->m_nMenuID, info->m_hToolInstance->GetParent() ? true : false );
		}

		id = m_Items.Find( "defaultlayout" );
		m_pMenu->SetItemEnabled( id, true );
	}
	else
	{
		for ( int i = 0; i < g_ToolMgr.Count(); ++i )
		{
			SFMToolManager::SFMToolInfo_t *info = g_ToolMgr.Get( i );
			m_pMenu->SetItemEnabled( info->m_nMenuID, false );
		}

		id = m_Items.Find( "defaultlayout" );
		m_pMenu->SetItemEnabled( id, false );
	}
}


//-----------------------------------------------------------------------------
//
// The IFM Tool class
//
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
ConVar replay_editor_test( "replay_editor_test", "0" );
CIFMTool::CIFMTool( const char *panelName ) :
	CBaseToolSystem( panelName ),
	m_HDRMode( HDR_TYPE_NONE ),
	m_bAutoKeyBookmarksModeEnabled( false ),
	m_bPlaybackHeadFixed( false ),
	m_pAnimationSetController( NULL )
{
	m_CachedWorldToScreenMatrix.Identity();

	m_bTransformBeingDragged = false;
	m_bCreatedInitialDoc = false;

	m_pDoc = NULL;
	m_bRenderingOffscreenSamples = false;

	SetPaintEnabled(false);
	SetPaintBorderEnabled(false);

	AddActionSignalTarget( this );
	
	SetupUISettings();
	CDmeUserSettings::SharedUserSettings()->AddUserSettingsChangedListener( this );
}

//-----------------------------------------------------------------------------
// Init, shutdown
//-----------------------------------------------------------------------------
bool CIFMTool::Init()
{
	// Has to happen before BaseClass::Init
	g_pVGuiLocalize->AddFile( "resource/boxrocket_%language%.txt" );

	if ( !BaseClass::Init() )
		return false;
	
	// Start up Video Caching App
	InitVideoCacheSystem();
	
	if( g_pVideoCacheCtrl )
	{
		if ( g_pVideoCacheCtrl->StartupVideoCacheService() )
		{
			if ( g_pVideoCacheCtrl->EstablishCacheConnection() )
			{
				// hardcoded
				g_pVideoCacheCtrl->BeginVideoCacheSession( 1280, 720 );
			}
		}
	}
	
	g_pDataModel->SetUndoDepth( 4096 );

	CreateInterfaceFn factory;
	enginetools->GetClientFactory( factory );
	IParticleSystemQuery *pQuery = (IParticleSystemQuery*)factory( PARTICLE_SYSTEM_QUERY_INTERFACE_VERSION, NULL );
	SetDmeBaseParticleSystemQuery( pQuery );

	g_pParticleSystemMgr->Init( g_pDmeParticleSystemQuery, true );
	// tell particle mgr to add the default simulation + rendering ops
	g_pParticleSystemMgr->AddBuiltinSimulationOperators();
	g_pParticleSystemMgr->AddBuiltinRenderingOperators();

	KeyValues *pManifest = new KeyValues( "QueryParticleManifest" );
	clienttools->PostToolMessage( pManifest );
	for ( KeyValues *pSubKey = pManifest->GetFirstTrueSubKey(); pSubKey; pSubKey = pSubKey->GetNextTrueSubKey() )
	{
		g_pParticleSystemMgr->ReadParticleConfigFile( pSubKey->GetString( "file" ), true, false );
	}
	g_pParticleSystemMgr->DecommitTempMemory();
	pManifest->deleteThis();

	m_bInLevel = false;
	m_bToggleArmed = false;

	g_pDataModel->InstallNotificationCallback( this );

	m_RecentFiles.LoadFromRegistry( GetRegistryName() );

	InitEditorTypes();

	AddDocumentChangedListener( this );

	UpdateTitle( false );

	SETUP_PANEL( this );

	m_pAnimationSetController = new CAnimationSetControl();

	m_hStoryboard = new CClipEditorStoryboardPage( NULL, "#BxToolStoryboard" );
	m_hTimeline = new CClipEditorTimelinePage( NULL, "#BxToolTimeline" );
	m_hBrowser = new CClipBrowserPage( NULL, "#BxToolClipBrowser" );
	m_hProperties = new CDmePanel( NULL, "Properties" );
	m_hFileManager = new CFileListManager( NULL );
	m_hConsole = new CConsolePage( NULL, false );
	m_hScriptEditor = new CScriptEditorPage( NULL, "ScriptEditor" );
	m_hAnimationSetEditor = new CAnimationSetEditor( NULL, "#BxToolAnimationSetEditor", m_pAnimationSetController );
	m_hAnimationSetEditor->CreateToolsSubPanels();
	m_hViewport = new CToolViewportPage( NULL, "#BxToolEngineViewport" );
	m_hFullscreenViewport = new CToolViewportFullscreenPage( this, "FullscreenViewport" );
	m_hInfoPage = new CInfoPage( NULL, "InfoPage" );

	// ComicBook
	CComicBookController::SharedController()->CreatePages();

	g_ToolMgr.AddSFMTool( "#BxToolStoryboard", m_hStoryboard, false );
	g_ToolMgr.AddSFMTool( "#BxToolTimeline", m_hTimeline );
	g_ToolMgr.AddSFMTool( "#BxToolClipBrowser", m_hBrowser );
	g_ToolMgr.AddSFMTool( "#BxElementProperties", m_hProperties );
	g_ToolMgr.AddSFMTool( "#BxFileManager", m_hFileManager );
	g_ToolMgr.AddSFMTool( "#BxConsole", m_hConsole );
	g_ToolMgr.AddSFMTool( "#BxScriptEditor", m_hScriptEditor );
	g_ToolMgr.AddSFMTool( "#BxToolAnimationSetEditor", m_hAnimationSetEditor );
	g_ToolMgr.AddSFMTool( "#BxToolEngineViewport", m_hViewport );
	g_ToolMgr.AddSFMTool( "#SFMInfoPage", m_hInfoPage );

	g_ToolMgr.AddSFMTool( COMICEDITORPAGE_MENUTEXT, CComicBookController::SharedController()->GetEditorPage(), CComicBookController::SharedController()->GetEditorPage()->HasContextMenu() );
	g_ToolMgr.AddSFMTool( COMICPAGETRANSPORTPAGE_MENUTEXT, CComicBookController::SharedController()->GetPageTransportPage(), CComicBookController::SharedController()->GetPageTransportPage()->HasContextMenu() );
	g_ToolMgr.AddSFMTool( COMICTEMPLATESPAGE_MENUTEXT, CComicBookController::SharedController()->GetTemplatesPage(), CComicBookController::SharedController()->GetTemplatesPage()->HasContextMenu() );

	// Properties
	m_hProperties->SetDefaultEditorType( "DmeElementDefault" );
	m_hProperties->AddActionSignalTarget( this );

	// These panels are save
	for ( int i = 0; i < g_ToolMgr.Count(); ++i )
	{
		SFMToolManager::SFMToolInfo_t *info = g_ToolMgr.Get( i );
		windowposmgr->RegisterPanel( info->m_ToolName, info->m_hToolInstance, info->m_bContextMenu );
		RegisterToolWindow( info->m_hToolInstance );
	}

	// Register keybindings
	m_hFullscreenViewport->SetKeyBindingsContext( GetKeyBindingsHandle() );

	m_HDRMode = g_pMaterialSystemHardwareConfig->GetHDRType();

	// Init the textures and materials for scene image processing
	InitSceneImageProcessing();

	m_nDashedTextureId = vgui::surface()->CreateNewTextureID();	
	vgui::surface()->DrawSetTextureFile( m_nDashedTextureId, "vgui/dashed_line", true, false );

	if ( !windowposmgr->LoadPositions( "cfg/ifm.txt", GetClientArea(), &m_ToolWindowFactory, "IFM" ) )
	{
		SETUP_PANEL( this );
		OnDefaultLayout();
	}

	ShowTools( m_pDoc != NULL ? true : false );
	sfm_phonemeextractor->Init();
	PuppetCollision_Init();

	// g_pToolsFactory is set by ConnectTools, otherwise use the client factory
	CSFMScriptMgr::SetInterfaceFactory( g_pToolsFactory ? g_pToolsFactory : factory );

	// TODO
	m_bReplayMode = replay_editor_test.GetInt() != 0;

	return true;
}

void CIFMTool::Shutdown()
{

	if( g_pVideoCacheCtrl )
	{
		g_pVideoCacheCtrl->ShutdownVideoCacheService();
		ShutdownVideoCacheSystem();
	}


	if ( m_hSoundPickerFrame )
	{
		delete m_hSoundPickerFrame.Get();
	}

	CSFMScriptMgr::ShutdownScriptInterface();

	PuppetCollision_Shutdown();
	if ( m_hClipTextInput )
	{
		delete m_hClipTextInput.Get();
		m_hClipTextInput = NULL;
	}

	sfm_phonemeextractor->Shutdown();

	g_pDataModel->ClearUndo();

	m_RecentFiles.SaveToRegistry( GetRegistryName() );

	g_pDataModel->RemoveNotificationCallback( this );

	CDisableUndoScopeGuard sg;
	{
		int nElements = m_toolElements.Count();
		for ( int i = 0; i < nElements; ++i )
		{
			g_pDataModel->DestroyElement( m_toolElements[ i ] );
		}
	}

	m_bInLevel = false;

	DestroyToolContainers( true );

	delete m_pAnimationSetController;
	m_pAnimationSetController = NULL;

	if ( m_pDoc )
	{
		m_pDoc->Release();	
		m_pDoc = NULL;

		OnDocumentChanged( NULL );
	}

	m_nDashedTextureId = -1;

	// Shutdown the textures and materials for scene image processing
	ShutdownSceneImageProcessing();

	BaseClass::Shutdown();

	// find element leaks in tools
	// this should really happen in CToolFrameworkInternal::ShutdownTools just before ShutdownModules (where the memory for the elements gets dropped)
	int c = g_pDataModel->GetAllocatedElementCount();
	if ( c > 0 )
	{
		Msg( "%i elements left in memory!!!\n", c );

#ifdef _DEBUG
		for ( DmElementHandle_t hElement = g_pDataModel->FirstAllocatedElement();
			hElement != DMELEMENT_HANDLE_INVALID;
			hElement = g_pDataModel->NextAllocatedElement( hElement ) )
		{
			CDmElement *pElement = g_pDataModel->GetElement( hElement );
			Assert( pElement );
			if ( pElement )
			{
				char idstr[ 256 ];
				UniqueIdToString( pElement->GetId(), idstr, sizeof( idstr ) );
				Msg( "  %32s <%s> \"%s\"\n", pElement->GetTypeString(), idstr, pElement->GetName() );
			}
		}
#endif
	}
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the materials used for processing scene images in textures
//-----------------------------------------------------------------------------
void CIFMTool::InitSceneImageProcessing()
{
	m_nLayoffHeight = CommandLine()->ParmValue( "-sfm_resolution", DEFAULT_LAYOFF_HEIGHT );
	m_nLayoffWidth  =
		m_nLayoffHeight >= 1556 ? 2048 :
		m_nLayoffHeight >= 1080 ? 1920 : DEFAULT_LAYOFF_WIDTH;

	float flAspect = ( (float) m_nLayoffWidth ) / ( (float) m_nLayoffHeight );

	m_nGuardBandHeight = CommandLine()->ParmValue( "-sfm_guardband", DEFAULT_GUARDBAND_HEIGHT );
	m_nGuardBandWidth = (int) ( 0.5f + ( ( (float) m_nGuardBandHeight ) * flAspect ) );

	m_nHalfGuardBandWidth = m_nGuardBandWidth / 2;
	m_nHalfGuardBandHeight = m_nGuardBandHeight / 2;

	int nRenderWidth  = m_nLayoffWidth  + 2 * m_nGuardBandWidth;
	int nRenderHeight = m_nLayoffHeight + 2 * m_nGuardBandHeight;

    g_pMaterialSystem->BeginRenderTargetAllocation();								// Begin allocating RTs which IFM can scribble into

	// Offscreen surface for rendering individual samples
	ImageFormat AccumSampleFormat = (m_HDRMode == HDR_TYPE_FLOAT) ? IMAGE_FORMAT_RGBA32323232F : g_pMaterialSystem->GetBackBufferFormat();
	m_AccumBuffSample.Init( g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Accum_Sample", nRenderWidth, nRenderHeight, RT_SIZE_OFFSCREEN,
		AccumSampleFormat, MATERIAL_RT_DEPTH_SHARED, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ) );

	// If the main window size is too small, the preview size may actually be different:
	m_nRenderWidth = m_AccumBuffSample->GetActualWidth();
	m_nRenderHeight = m_AccumBuffSample->GetActualHeight();

	m_nHalfRenderWidth = m_nRenderWidth / 2;
	m_nHalfRenderHeight = ( int )( m_nHalfRenderWidth / flAspect + 0.5f );

	// Offscreen surface for rendering back-facing ND image (only in float HDR mode)
	if ( m_HDRMode == HDR_TYPE_FLOAT )
	{
		m_FrontNDBuffer.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
			"_rt_IFM_Front_ND_Buffer", m_nRenderWidth, m_nRenderHeight, RT_SIZE_OFFSCREEN,
			IMAGE_FORMAT_RGBA32323232F, MATERIAL_RT_DEPTH_SHARED, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));
	}

	// Ping-Pong textures for accumulating result prior to final tone map
	ImageFormat PingPongFormat = (m_HDRMode == HDR_TYPE_FLOAT) ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA16161616F;
	m_AccumBuffPingPong[0].Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Ping", m_nRenderWidth, m_nRenderHeight, RT_SIZE_OFFSCREEN,
		PingPongFormat, MATERIAL_RT_DEPTH_NONE,TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));
	m_AccumBuffPingPong[1].Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Pong", m_nRenderWidth, m_nRenderHeight, RT_SIZE_OFFSCREEN,
		PingPongFormat, MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));

	m_AccumBuffHalfSize0.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Accum_HalfSize0", m_nHalfRenderWidth, m_nHalfRenderHeight, RT_SIZE_OFFSCREEN,
		(m_HDRMode == HDR_TYPE_FLOAT) ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_NONE ));

	m_AccumBuffHalfSize1.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_IFM_Accum_HalfSize1", m_nHalfRenderWidth, m_nHalfRenderHeight, RT_SIZE_OFFSCREEN,
		(m_HDRMode == HDR_TYPE_FLOAT) ? IMAGE_FORMAT_RGBA32323232F : IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_NONE ));

	// LDR temp needed for screen space ambient occlusion
	m_PaddedTempTexture.Init( g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_SFMGuardbandTemp", m_nRenderWidth, m_nRenderHeight, RT_SIZE_OFFSCREEN,
		g_pMaterialSystem->GetBackBufferFormat(), MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ) );

	// High precision, tone-mapped final result
	m_LayoffResult.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_LayoffResult", m_nLayoffWidth, m_nLayoffHeight, RT_SIZE_OFFSCREEN,
		PingPongFormat, MATERIAL_RT_DEPTH_SHARED, TEXTUREFLAGS_BORDER ));

	// Temp needed for special effects such as screen space ambient occlusion and post FX like HSL film grain
	m_TempTexture.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_SFMTemp", m_nLayoffWidth, m_nLayoffHeight, RT_SIZE_OFFSCREEN,
		IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));

	// Temp needed for bloom in L4D engine post
	m_BlurTexture.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_SFMBlurTemp", m_nLayoffWidth, m_nLayoffHeight, RT_SIZE_OFFSCREEN,
		IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));

	// 8888 buffer needed for eventually writing files to disk
	m_LDRResult.Init(g_pMaterialSystem->CreateNamedRenderTargetTextureEx2(
		"_rt_SFM8888Result", m_nLayoffWidth, m_nLayoffHeight, RT_SIZE_OFFSCREEN,
		g_pMaterialSystem->GetBackBufferFormat(), MATERIAL_RT_DEPTH_NONE, TEXTUREFLAGS_POINTSAMPLE | TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT ));

	m_nCurrentPingPong = 0;															// Current ping-pong buffer

    g_pMaterialSystem->EndRenderTargetAllocation();									// End allocating RTs which IFM can scribble into

	// Linear to Gamma Blt, using the hardware sRGB write (i.e. won't work into a floating point surface)
	KeyValues *pVMTKeyValues = NULL;
	pVMTKeyValues= new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_LayoffResult->GetName() );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	pVMTKeyValues->SetInt( "$gammacolorread", 1 );	// no sRGB read
	pVMTKeyValues->SetInt( "$linearwrite", 0 );		// enable sRGB write
	m_LinearToGammaBltMatRef.Init( "SFM_LinearToGammaBlt", pVMTKeyValues );
	m_LinearToGammaBltMatRef->Refresh();

	// Linear to Gamma Blt, using the hardware sRGB write (i.e. won't work into a floating point surface)
	pVMTKeyValues = NULL;
	pVMTKeyValues= new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_AccumBuffPingPong[0]->GetName() );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	pVMTKeyValues->SetInt( "$gammacolorread", 1 );	// no sRGB read
	pVMTKeyValues->SetInt( "$linearwrite", 0 );		// enable sRGB write
	m_LinearToGammaPPMatRef[0].Init( "SFM_LinearToGammaBltPP0", pVMTKeyValues );
	m_LinearToGammaPPMatRef[0]->Refresh();

	// Linear to Gamma Blt, using the hardware sRGB write (i.e. won't work into a floating point surface)
	pVMTKeyValues = NULL;
	pVMTKeyValues= new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_AccumBuffPingPong[1]->GetName() );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	pVMTKeyValues->SetInt( "$gammacolorread", 1 );	// no sRGB read
	pVMTKeyValues->SetInt( "$linearwrite", 0 );		// enable sRGB write
	m_LinearToGammaPPMatRef[1].Init( "SFM_LinearToGammaBltPP1", pVMTKeyValues );
	m_LinearToGammaPPMatRef[1]->Refresh();

	// No color space modification
	pVMTKeyValues = NULL;
	pVMTKeyValues= new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_LDRResult->GetName() );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pVMTKeyValues->SetInt( "$ignorez", 1 );
	pVMTKeyValues->SetInt( "$gammacolorread", 1 );	// no sRGB read
	pVMTKeyValues->SetInt( "$linearwrite", 1 );		// no sRGB write
	m_BltMatRef.Init( "SFM_Blt", pVMTKeyValues );
	m_BltMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_AccumBuffSample->GetName() );
	pVMTKeyValues->SetInt( "$nofog", 1 );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	m_ThumbnailMatRef.Init( "PosterSceneMaterial", pVMTKeyValues );
	m_ThumbnailMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "accumbuff4sample" );
	pVMTKeyValues->SetString( "$TEXTURE0", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE1", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE2", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$TEXTURE3", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$WEIGHTS", "[0.25 0.75 0.0 0.0]" );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	KeyValues *pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "accumbuff4sample", true ); // create
	m_FourSampleResolveMatRef.Init( "accumbuff4sample", pVMTKeyValues );
	m_FourSampleResolveMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "sfm_blurfilterx_shader" );
	pVMTKeyValues->SetString( "$BASETEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_blurfilterx_proxy", true ); // create
	m_BlurXMatRef.Init( "sfm_blurfilterx_material", pVMTKeyValues );
	m_BlurXMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "sfm_shape_shader" );
	pVMTKeyValues->SetString( "$BASETEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_shape_proxy", true ); // create
	m_DownsampleMatRef.Init( "sfm_shape_material", pVMTKeyValues );
	m_DownsampleMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "sfm_blurfiltery_shader" );
	pVMTKeyValues->SetString( "$BASETEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_blurfiltery_proxy", true ); // create
	m_BlurYMatRef.Init( "sfm_blurfiltery_material", pVMTKeyValues );
	m_BlurYMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "sfm_integercombine_shader" );
	pVMTKeyValues->SetString( "$ORIGINALTEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$BLURREDTEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$BLOOMAMOUNT", "[0.35 0.75 0.0 0.0]" );
	pVMTKeyValues->SetString( "$ISFLOAT", m_HDRMode == HDR_TYPE_FLOAT ? "1" : "0" );
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_integercombine_proxy", true ); // create
	m_CombineIntegerMatRef.Init( "sfm_integercombine_material", pVMTKeyValues );
	m_CombineIntegerMatRef->Refresh();

	pVMTKeyValues = new KeyValues( "sfm_integercombine_shader" );
	pVMTKeyValues->SetString( "$ORIGINALTEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$BLURREDTEXTURE", m_AccumBuffSample->GetName() ); // Dummy
	pVMTKeyValues->SetString( "$BLOOMAMOUNT", "[0.35 0.75 0.0 0.0]" );
	pVMTKeyValues->SetString( "$ISFLOAT", "0" );								// LINEAR - this is how this matref differs from m_CombineIntegerMatRef
	pVMTKeyValues->SetInt( "$nocull", 1 );
	pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
	pProxiesKV->FindKey( "sfm_integercombine_proxy", true ); // create
	m_CombineLinearFloatMatRef.Init( "sfm_integercombine_material", pVMTKeyValues );
	m_CombineLinearFloatMatRef->Refresh();

	if ( m_HDRMode == HDR_TYPE_FLOAT )
	{
		pVMTKeyValues = new KeyValues( "sfm_ambientocclusion_shader" );
		pVMTKeyValues->SetString( "$FRONTNDTEXTURE", m_FrontNDBuffer->GetName() );
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
		pProxiesKV->FindKey( "sfm_ambientocclusion_proxy", true ); // create
		m_AmbientOcclusionMatRef.Init( "sfm_ambientocclusion_material", pVMTKeyValues );
		m_AmbientOcclusionMatRef->Refresh();

/*
		pVMTKeyValues = new KeyValues( "sfm_ao_blur_shader" );
		pVMTKeyValues->SetString( "$FRONTNDTEXTURE", m_FrontNDBuffer->GetName() );
		pVMTKeyValues->SetString( "$AOTEXTURE", m_TempTexture->GetName() ); ////
		pVMTKeyValues->SetInt( "$nocull", 1 );
		pProxiesKV = pVMTKeyValues->FindKey( "proxies", true );	// create a subkey
		pProxiesKV->FindKey( "sfm_ao_blur_proxy", true ); // create
		m_AOBlurMatRef.Init( "sfm_ao_blur_material", pVMTKeyValues );
		m_AOBlurMatRef->Refresh();
*/
	}
}

void CIFMTool::ShutdownSceneImageProcessing()
{
	// Shutdown all of the render targets
	m_AccumBuffSample.Shutdown( true );
	m_AccumBuffPingPong[0].Shutdown( true );
	m_AccumBuffPingPong[1].Shutdown( true );
	m_AccumBuffHalfSize0.Shutdown( true );
	m_AccumBuffHalfSize1.Shutdown( true );
	m_LayoffResult.Shutdown( true );
	m_LDRResult.Shutdown( true );
	m_TempTexture.Shutdown( true );
	m_BlurTexture.Shutdown( true );
	m_PaddedTempTexture.Shutdown( true );
	m_FrontNDBuffer.Shutdown( true );

	// Shutdown the material references
	m_FourSampleResolveMatRef.Shutdown();
	m_BltMatRef.Shutdown();
	m_LinearToGammaBltMatRef.Shutdown();
	m_ThumbnailMatRef.Shutdown();
	m_DownsampleMatRef.Shutdown();
	m_BlurXMatRef.Shutdown();
	m_BlurYMatRef.Shutdown();
	m_CombineIntegerMatRef.Shutdown();
	m_CombineLinearFloatMatRef.Shutdown();
	m_AmbientOcclusionMatRef.Shutdown();
//	m_AOBlurMatRef.Shutdown();

}


//-----------------------------------------------------------------------------
// Set up editor types
//-----------------------------------------------------------------------------
void CIFMTool::InitEditorTypes()
{
	CDisableUndoScopeGuard sg;

	g_pEditorTypeDict = CreateElement< CDmeEditorTypeDictionary >( "DmeEditorTypeDictionary", DMFILEID_INVALID );
	m_toolElements.AddToTail( g_pEditorTypeDict->GetHandle() );

	//-------------------------------------
	// DmeFilmClip EditorType

	CDmeEditorType *pFilmClipEditorType = AddEditorType( "DmeFilmClip" );

	AddEditorAttributeInfo( pFilmClipEditorType, "map info", "mapname", "bsppicker", "bspName" );
	AddEditorAttributeInfo( pFilmClipEditorType, "overlay info", "overlay", "vmtpicker", "vmtName" );
	AddEditorAttributeInfo( pFilmClipEditorType, "avi info", "aviFile", "avipicker", "aviName" );

	CDmeEditorChoicesInfo *pChoicesInfo = CreateElement< CDmeEditorChoicesInfo >( "camera info", DMFILEID_INVALID );
	pFilmClipEditorType->AddAttributeInfo( "camera", pChoicesInfo ); 
	pChoicesInfo->m_Widget = "elementchoice";
	pChoicesInfo->SetChoiceType( "DmeCamera" );
	pChoicesInfo->SetValue( "texttype", "cameraName" );
	m_toolElements.AddToTail( pChoicesInfo->GetHandle() );

	pChoicesInfo = CreateElement< CDmeEditorChoicesInfo >( "scene info", DMFILEID_INVALID );
	pFilmClipEditorType->AddAttributeInfo( "scene", pChoicesInfo ); 
	pChoicesInfo->m_Widget = "elementchoice";
	pChoicesInfo->SetChoiceType( "DmeDag" );
	m_toolElements.AddToTail( pChoicesInfo->GetHandle() );


	//-------------------------------------
	// DmeFloatLog editor type for curveTypes array
	CDmeEditorType *pFloatLogEditorType = AddEditorType( "DmeFloatLog" );

	CDmeEditorAttributeInfo *pInfo = CreateElement< CDmeEditorAttributeInfo >( "curve info", DMFILEID_INVALID );
	pFloatLogEditorType->AddAttributeInfo( "curvetypes", pInfo );
	m_toolElements.AddToTail( pInfo->GetHandle() );

	CDmeEditorAttributeInfo *pArrayInfo = CreateElement< CDmeEditorAttributeInfo >( "interpolator info", DMFILEID_INVALID );
	pInfo->SetArrayInfo( pArrayInfo );
	pArrayInfo->m_Widget = "interpolatorchoice";
	pArrayInfo->SetValue( "texttype", "curvetypes" );
	m_toolElements.AddToTail( pArrayInfo->GetHandle() );

	pInfo = CreateElement< CDmeEditorAttributeInfo >( "default curve type info", DMFILEID_INVALID );
	pFloatLogEditorType->AddAttributeInfo( "defaultCurveType", pInfo ); 
	pInfo->m_Widget = "interpolatorchoice";
	m_toolElements.AddToTail( pInfo->GetHandle() );

	pInfo = CreateElement< CDmeEditorAttributeInfo >( "left edge curve type info", DMFILEID_INVALID );
	pFloatLogEditorType->AddAttributeInfo( "leftEdgeCurveType", pInfo ); 
	pInfo->m_Widget = "interpolatorchoice";
	m_toolElements.AddToTail( pInfo->GetHandle() );

	pInfo = CreateElement< CDmeEditorAttributeInfo >( "right edge curve type info", DMFILEID_INVALID );
	pFloatLogEditorType->AddAttributeInfo( "rightEdgeCurveType", pInfo ); 
	pInfo->m_Widget = "interpolatorchoice";
	m_toolElements.AddToTail( pInfo->GetHandle() );


	CDmeEditorType *pMaterialOverlayFXClipEditorType = AddEditorType( "DmeMaterialOverlayFXClip" );
	AddEditorAttributeInfo( pMaterialOverlayFXClipEditorType, "material info", "material", "vmtpicker", "vmtName" );

	CDmeEditorType *pHSLGrainFXClipEditorType = AddEditorType( "DmeHSLGrainFXClip" );
	AddEditorAttributeInfo( pHSLGrainFXClipEditorType, "material info", "material", "vmtpicker", "vmtName" );

	CDmeEditorType *pColorCorrectionFXClipEditorType = AddEditorType( "DmeColorCorrectionFXClip" );
	AddEditorAttributeInfo( pColorCorrectionFXClipEditorType, "color correction info", "filename", "rawpicker", "rawName" );

	CDmeEditorType *pGameSoundEditorType = AddEditorType( "DmeGameSound" );
	AddEditorAttributeInfo( pGameSoundEditorType, "sound info", "soundname", "soundpicker", "soundName" );

	CDmeEditorType *pProjectedLightEditorType = AddEditorType( "DmeProjectedLight" );
	AddEditorAttributeInfo( pProjectedLightEditorType, "projected light info", "texture", "vtfpicker", "vtfName" );
}

CDmeEditorType *CIFMTool::AddEditorType( const char *pElementType )
{
	CDmeEditorType *pEditorType = CreateElement< CDmeEditorType >( pElementType, DMFILEID_INVALID );
	m_toolElements.AddToTail( pEditorType->GetHandle() );
	g_pEditorTypeDict->AddEditorType( pEditorType );
	return pEditorType;
}

CDmeEditorAttributeInfo *CIFMTool::AddEditorAttributeInfo( CDmeEditorType *pEditorType, const char *pInfoName, const char *pAttributeName, const char *pWidgetName, const char *pTextType )
{
	CDmeEditorAttributeInfo *pAttrInfo = CreateElement< CDmeEditorAttributeInfo >( pInfoName, DMFILEID_INVALID );
	pEditorType->AddAttributeInfo( pAttributeName, pAttrInfo ); 
	pAttrInfo->m_Widget = pWidgetName;
	pAttrInfo->SetValue( "texttype", pTextType );
	m_toolElements.AddToTail( pAttrInfo->GetHandle() );
	return pAttrInfo;
}

void CIFMTool::WarnIfFileShouldntBeEdited()
{
	const char *pFileName = m_pDoc->GetFileName();
	if ( p4 && p4->IsConnectedToServer( false ) && p4->IsFileInPerforce( pFileName ) && p4->GetFileState( pFileName ) == P4FILE_UNOPENED )
	{
		P4File_t fileInfo;
		p4->GetFileInfo( pFileName, &fileInfo );

		if ( fileInfo.m_iHaveRevision != fileInfo.m_iHeadRevision )
		{
			// out of date file - suggest sync
			vgui::MessageBox *pDialog = new vgui::MessageBox( "File out of date", "This file is out of date. You should sync if you want to see the latest version or make edits.", g_pMovieMaker );
			pDialog->DoModal();
		}
		else if ( fileInfo.m_bOpenedByOther )
		{
			vgui::MessageBox *pDialog = new vgui::MessageBox( "File opened by another user", "WARNING: This file is checked out by another user. Any changes you make to this file could be overwritten by theirs. (or vice versa)", g_pMovieMaker );
			pDialog->DoModal();
		}
	}
}


//-----------------------------------------------------------------------------
// Tool activation/deactivation
//-----------------------------------------------------------------------------
void CIFMTool::OnToolActivate()
{
	BaseClass::OnToolActivate();

	if ( m_pDoc )
	{
		// This is necessary because other tools may have slammed the global operator list
		m_pDoc->RecomputeOperators();
	}
	else
	{
		if ( !m_bCreatedInitialDoc )
		{
			m_bCreatedInitialDoc = true;

			const char *pSessionName = CommandLine()->ParmValue( "-sfm_loadsession" );
			if ( pSessionName && *pSessionName && LoadDocument( pSessionName ) )
			{
				WarnIfFileShouldntBeEdited();
			}
			else
			{
				OnNew();
			}
		}
	}
}

void CIFMTool::OnToolDeactivate()
{
	BaseClass::OnToolDeactivate();
}

void CIFMTool::OnModeChanged( )
{
	BaseClass::OnModeChanged();
	if ( m_pDoc )
	{ 
		if ( !IsGameInputEnabled() )
		{
			if ( m_pDoc->IsRecordingGameOrNarration() )
			{
				m_pDoc->OnFinishedRecordEntities();
			}
		}

		m_pDoc->UpdateEntityVisibility();

		// If we're switching away from this tool, then don't reset everything
		// That way paused stuff shows up in the other tools
		if ( IsActiveTool() )
		{
			m_pDoc->UpdateRecordingVisibility( );
		}
	}

	bool bIsFullscreen = m_pDoc && IsFullscreen();
	if ( m_hFullscreenViewport )
	{
		if ( m_hFullscreenViewport->IsVisible() != bIsFullscreen )
		{
			m_hFullscreenViewport->SetVisible( bIsFullscreen );
			if ( bIsFullscreen && !m_bReplayMode )
			{
				m_hFullscreenViewport->InvalidateLayout();
				m_hFullscreenViewport->RequestFocus();
			}
		}
	}
	SetToolUIVisible( !bIsFullscreen );
}

void CIFMTool::ToggleForceToolCamera()
{
	if ( m_pDoc )
	{
		m_pDoc->SetForceToolCamera( !m_pDoc->GetForceToolCamera() );
	}
}

void CIFMTool::BringConsoleToFront()
{
	CConsolePage *p = GetConsole();
	Panel *pPage = p->GetParent();
	if ( pPage == NULL )
	{
		OnToggleToolWindow( "Console" );
	}
	else
	{
		ToolWindow *tw = dynamic_cast< ToolWindow * >( pPage->GetParent() );
		if ( tw )
		{
			if ( !m_PreviouslyActiveTool.Get() )
			{
				Panel *pMostRecent = GetMostRecentlyFocusedTool();
				m_PreviouslyActiveTool = pMostRecent;

				tw->SetActivePage( p );
				vgui::surface()->SetForegroundWindow( tw->GetVPanel() );
				p->TextEntryRequestFocus();
			}
			else
			{
				// Find the ToolWindow for the tool
				Panel *pPreviousActiveToolPage = m_PreviouslyActiveTool->GetParent();
				if ( pPreviousActiveToolPage )
				{
					ToolWindow *pPreviousActiveToolWindow = dynamic_cast< ToolWindow * >( pPreviousActiveToolPage->GetParent() );
					if ( pPreviousActiveToolWindow )
					{
						// Success, activate the previous tool/page
						pPreviousActiveToolWindow->SetActivePage( m_PreviouslyActiveTool );
						vgui::surface()->SetForegroundWindow( pPreviousActiveToolWindow->GetVPanel() );
						m_PreviouslyActiveTool->RequestFocus();
					}
				}

				m_PreviouslyActiveTool = NULL;
			}
		}
	}
}

bool CIFMTool::TrapKey( ButtonCode_t key, bool down )
{
	// If a vgui dialog is AppModal, then don't interfere with keys
	if ( vgui::input()->GetAppModalSurface() != 0 )
	{
		bool bResult = CBaseToolSystem::TrapKey( key, down );
		
		// Ensure the game does not get an escape key message while input is disabled.
		if ( !IsGameInputEnabled() && ( key == KEY_ESCAPE ) )
			return true;
		
		return bResult;
	}

	// If recording make ECSAPE stop the recording instead of bringing up the game menu
	if ( m_pDoc && m_pDoc->IsRecordingGameOrNarration() && ( key == KEY_ESCAPE ) )
	{
		if ( !IsGameInputEnabled() && !IsFullscreen() )
		{
			// NOTE: This can happen when hitting ESC to leave narration only recording
			m_pDoc->OnFinishedRecordEntities();
		}
		else
		{
			SetMode( false, false );
		}
		return true;
	}

	if ( !IsGameInputEnabled() && !IsFullscreen() && ( key == KEY_BACKQUOTE ) && down )
	{
		BringConsoleToFront();
		return true;
	}

	return CBaseToolSystem::TrapKey( key, down );
}

//-----------------------------------------------------------------------------
// Derived classes can implement this to get a new scheme to be applied to this tool
//-----------------------------------------------------------------------------
vgui::HScheme CIFMTool::GetToolScheme() 
{ 
	return vgui::scheme()->LoadSchemeFromFile( "Resource/BoxRocket.res", "BoxRocket" );
}


//-----------------------------------------------------------------------------
// Creates the action menu
//-----------------------------------------------------------------------------
vgui::Menu *CIFMTool::CreateActionMenu( vgui::Panel *pParent )
{
	vgui::Menu *pActionMenu = new Menu( pParent, "ActionMenu" );
	pActionMenu->SetAllowKeyBindingChainToParent( false );
	pActionMenu->AddMenuItem( "#ToolHide", new KeyValues( "Command", "command", "HideActionMenu" ), GetActionTarget() );
	return pActionMenu;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pParent - 
// Output : Panel
//-----------------------------------------------------------------------------
Panel *CIFMTool::CreateStatusBar( vgui::Panel *pParent )
{
	m_pStatusBar = new CStatusBar( pParent, "Status Bar" );
	return (Panel *)m_pStatusBar;
}

void CIFMTool::UpdateMenu( vgui::Menu *menu )
{
	for ( int i = m_IFMMenus.First(); i != m_IFMMenus.InvalidIndex(); i = m_IFMMenus.Next( i ) )
	{
		CToolMenuButton *button = m_IFMMenus[ i ];
		if ( button->GetMenu() != menu )
			continue;

		// Found it
		if ( !Q_stricmp( m_IFMMenus.GetElementName( i ), "file" ) )
		{
		}
		else if ( !Q_stricmp( m_IFMMenus.GetElementName( i ), "edit" ) )
		{
			int id;
			id = button->FindMenuItem( "properties" );
			button->SetItemEnabled( id, m_pDoc ? true : false );

			id = button->FindMenuItem( "preferences" );
			button->SetItemEnabled( id, false );
		
		}	
		else if ( !Q_stricmp( m_IFMMenus.GetElementName( i ), "view" ) )
		{
		}			
		else if ( !Q_stricmp( m_IFMMenus.GetElementName( i ), "switch" ) )
		{
		}
		break;
	}
}

//-----------------------------------------------------------------------------
// Initializes the menu bar
//-----------------------------------------------------------------------------
vgui::MenuBar *CIFMTool::CreateMenuBar( CBaseToolSystem *pParent ) 
{
	m_pMenuBar = new CToolFileMenuBar( this, "Main Menu Bar" );

	// Sets info in the menu bar
	char title[ 64 ];
	ComputeMenuBarTitle( title, sizeof( title ) );
	m_pMenuBar->SetInfo( title );
	m_pMenuBar->SetToolName( GetToolName() );
	UpdateTitle( false );

	CToolMenuButton *pFileButton = new CIFMFileMenuButton( this, "File", "#BxMenuFile", GetActionTarget(), this );

	CToolMenuButton *pEditButton = CreateToolEditMenuButton( this, "Edit", "#BxMenuEdit", GetActionTarget() );

	pEditButton->AddMenuItem( "cut", "#BxEditCut", new KeyValues( "OnCut" ), GetActionTarget(), NULL, "edit_cut" );
	pEditButton->AddMenuItem( "copy", "#BxEditCopy", new KeyValues( "OnCopy" ), GetActionTarget(), NULL, "edit_copy" );
	pEditButton->AddMenuItem( "paste", "#BxEditPaste", new KeyValues( "OnPaste" ), GetActionTarget(), NULL, "edit_paste" );
	pEditButton->AddMenuItem( "pastereference", "#BxEditPasteReference", new KeyValues( "OnPasteReference" ), GetActionTarget(), NULL, "edit_pastereference" );
	pEditButton->AddMenuItem( "pasteinsert", "#BxEditPasteInsert", new KeyValues( "OnPasteInsert" ), GetActionTarget(), NULL, "edit_pasteinsert" );
	pEditButton->AddMenuItem( "pasteattributes", "#BxEditPasteAttributes", new KeyValues( "OnPasteAttributes" ), GetActionTarget() ); // , NULL, "edit_pasteattributes" );
	pEditButton->AddMenuItem( "delete", "#BxEditDelete", new KeyValues( "OnEditDelete" ), GetActionTarget(), NULL, "edit_delete" );
	pEditButton->AddMenuItem( "properties", "#BxProperties", new KeyValues( "OnProperties" ), GetActionTarget(), NULL, "edit_properties" );
	pEditButton->AddMenuItem( "describeclipboard", "#BxDescribeClipboard", new KeyValues( "OnDescribeClipboard" ), GetActionTarget() ); // , NULL, "edit_describeclipboard" );
	pEditButton->AddMenuItem( "preferences", "#BxEditPreferences", new KeyValues( "OnPreferences" ), GetActionTarget() ); // , NULL, "edit_preferences" );

	// re-arrange so that it appears to be a somewhat more normal edit menu.
	pEditButton->MoveMenuItem( pEditButton->FindMenuItem( "describe" ), pEditButton->FindMenuItem( "preferences" ) );
	pEditButton->MoveMenuItem( pEditButton->FindMenuItem( "wipeundo" ), pEditButton->FindMenuItem( "preferences" ) );
	pEditButton->MoveMenuItem( pEditButton->FindMenuItem( "editkeybindings" ), pEditButton->FindMenuItem( "preferences" ) );

	// Now add separators with the assumption that none exist.
	// They had to be removed due to the fact that RemoveSeparatorAfterItem does not exist
	// and it was impossible to re-arrange this menu because MoveMenuItem was dragging
	// the old separators around [ mss ]
	pEditButton->AddSeparatorAfterItem( "redo" );
	pEditButton->AddSeparatorAfterItem( "delete" );
	pEditButton->AddSeparatorAfterItem( "properties" );
	pEditButton->AddSeparatorAfterItem( "wipeundo" );

	// disable the items that are not implemented yet
	pEditButton->SetItemEnabled( pEditButton->FindMenuItem( "pasteinsert" ), false );
	pEditButton->SetItemEnabled( pEditButton->FindMenuItem( "pasteattributes" ), false );

	CIFMViewMenuButton *pViewButton = new CIFMViewMenuButton( this, "View", "#BxMenuWindows", GetActionTarget() );
	CToolMenuButton *pSwitchButton = CreateToolSwitchMenuButton( this, "Switcher", "#BxMenuSwitchTools", GetActionTarget() );
	CToolMenuButton *pHelpButton = CreateToolHelpMenuButton( GetToolName(), "ifm_help", this, "Help", "#BxMenuHelp", GetActionTarget() );

	m_IFMMenus.Insert( "file", pFileButton );
	m_IFMMenus.Insert( "edit", pEditButton );
	m_IFMMenus.Insert( "view", pViewButton );
	m_IFMMenus.Insert( "switch", pSwitchButton );
	m_IFMMenus.Insert( "help", pHelpButton );

	m_pMenuBar->AddButton( pFileButton );
	m_pMenuBar->AddButton( pEditButton );
	m_pMenuBar->AddButton( pViewButton );
	m_pMenuBar->AddButton( pSwitchButton );
	m_pMenuBar->AddButton( pHelpButton );

	return m_pMenuBar;
}


//-----------------------------------------------------------------------------
// Menubar update methods
//-----------------------------------------------------------------------------
void CIFMTool::SetToolName( const char *name )
{
	m_pMenuBar->SetToolName( name );
}

void CIFMTool::SetFileName( const char *filename, bool dirty )
{
	if ( dirty )
	{
		char sz[ 512 ];
		Q_snprintf( sz, sizeof( sz ), "* %s", filename );

		m_pMenuBar->SetFileName( sz );
	}
	else
	{
		m_pMenuBar->SetFileName( filename );
	}
}

//-----------------------------------------------------------------------------
// Methods related to Documents
//-----------------------------------------------------------------------------
void CIFMTool::DocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	
	EnableFullscreenToolMode( m_pDoc != NULL );
	OnModeChanged();
	ShowTools( m_pDoc != NULL );
	ShowMiniViewport( !m_pDoc );

	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( m_hFileManager );
		FixUISettingsInDocument();
	}

	m_bInLevel = enginetools->IsInGame();
	PuppetCollision_Reset();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CIFMTool::OnExit()
{
	enginetools->Command( "quit\n" );
}

//-----------------------------------------------------------------------------
// Command handling main entry point
//-----------------------------------------------------------------------------
void CIFMTool::OnCommand( const char *cmd )
{
	if ( !V_stricmp( "OnSaveKB", cmd ) )
	{
		// Save out all keybindings files
		SaveKeyBindings( GetKeyBindingsHandle() );
	}
	else if ( const char *pSuffix = StringAfterPrefix( cmd, "console " ) )
	{
		Warning( "Got console command '%s'\n", pSuffix );
	}
	else if ( const char *pSuffix = StringAfterPrefix( cmd, "OnRecent" ) )
	{
		int idx = Q_atoi( pSuffix );
		OpenFileFromHistory( idx, cmd );
	}
	else if ( const char *pSuffix = StringAfterPrefix( cmd, "OnTool" ) )
	{
		int idx = Q_atoi( pSuffix );
		if ( idx != 0 )
		{
			enginetools->SwitchToTool( idx );
		}
	}
	else if ( !V_stricmp( cmd, "OnUndo" ) )
	{
		OnUndo();
	}
	else if ( !V_stricmp( cmd, "OnRedo" ) )
	{
		OnRedo();
	}
	else if ( !V_stricmp( cmd, "OnDescribeUndo" ) )
	{
		OnDescribeUndo();
	}
	else if ( !V_stricmp( cmd, "OnWipeUndo" ) )
	{
		Msg( "%d objects\n", g_pDataModel->GetAllocatedElementCount() );
		g_pDataModel->ClearUndo();
		Msg( "%d objects\n", g_pDataModel->GetAllocatedElementCount() );
	}
	else
	{
		BaseClass::OnCommand( cmd );
	}
}


//-----------------------------------------------------------------------------
// Derived classes can implement this to get notified when files are saved/loaded
//-----------------------------------------------------------------------------
void CIFMTool::OnFileOperationCompleted( const char *pFileType, bool bWroteFile, vgui::FileOpenStateMachine::CompletionState_t state, KeyValues *pContextKeyValues )
{
	if ( bWroteFile )
	{
		OnMarkNotDirty();
	}

	if ( state == FileOpenStateMachine::FILE_NOT_CHECKED_OUT )
	{
		// Display an error message
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( "File was not saved", 
			"File was not saved because the file exists in Perforce\n"																	
			"and you chose not to open the file for editing.", GetRootPanel() );
		pMessageBox->DoModal();
		return;
	}

	if ( !pContextKeyValues )
		return;

	if ( state != FileOpenStateMachine::SUCCESSFUL )
		return;

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnNew" ) )
	{
		PerformNew();
		return;
	}

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnClose" ) )
	{
		OnCloseNoSave();
		return;
	}

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnQuit" ) )
	{
		OnCloseNoSave();
		vgui::ivgui()->PostMessage( GetVPanel(), new KeyValues( "OnExit" ), 0 );
		return;
	}

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnUnload" ) )
	{
		enginetools->Command( "toolunload ifm -nosave\n" );
		return;
	}

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnLayoff" ) )
	{
		PerformLayoff();
		return;
	}

	if ( !Q_stricmp( pContextKeyValues->GetName(), "OnLayoffPoster" ) )
	{
		PerformLayoffPoster();
		return;
	}
}


//-----------------------------------------------------------------------------
// Called by SaveFile to allow clients to set up the save dialog
//-----------------------------------------------------------------------------
void CIFMTool::SetupFileOpenDialog( vgui::FileOpenDialog *pDialog, bool bOpenFile, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	if ( !Q_stricmp( pFileFormat, "fcp_xml" ) )
	{
		// Compute starting directory
		char pStartingDir[ MAX_PATH ];
		GetModSubdirectory( NULL, pStartingDir, sizeof(pStartingDir) );
		Q_StripTrailingSlash( pStartingDir );

		if ( bOpenFile )
		{
			pDialog->SetTitle( "Import Final Cut Pro XML Interchange File", true );
		}
		else
		{
			pDialog->SetTitle( "Save Final Cut Pro XML Interchange File As", true );
		}

		pDialog->SetStartDirectoryContext( "fcp_xml", pStartingDir );
		pDialog->AddFilter( "*.*", "All Files (*.*)", false, bOpenFile ? NULL : pFileFormat );
		pDialog->AddFilter( "*.xml", "Final Cut Pro SML Interchange Files (*.xml)", true, pFileFormat );
		return;
	}

	if ( bOpenFile )
	{
		pDialog->SetTitle( "Open Movie Session File", true );
	}
	else
	{
		pDialog->SetTitle( "Save Movie Session File As", true );
	}

	// Compute starting directory
	char pStartingDir[ MAX_PATH ];
	GetModSubdirectory( NULL, pStartingDir, sizeof( pStartingDir ) );
	V_strncat( pStartingDir, "\\elements\\sessions", sizeof( pStartingDir ) );
	pDialog->SetStartDirectoryContext( "ifm_session", pStartingDir );
	pDialog->AddFilter( "*.*", "All Files (*.*)", false, bOpenFile ? NULL : pFileFormat );

	const char *pExtension = g_pDataModel->GetFormatExtension( pFileFormat );
	const char *pDescription = g_pDataModel->GetFormatDescription( pFileFormat );
	char filter[ 16 ];
	char filterName[ 256 ];
	V_snprintf( filter, sizeof( filter ), "*.%s", pExtension );
	V_snprintf( filterName, sizeof( filterName ), "%s (*.%s)", pDescription, pExtension );
	pDialog->AddFilter( filter, filterName, true, pFileFormat );
}

void BeginXMLTag( CUtlBuffer &buf, const char *pTag )
{
	buf.Printf( "<%s>\n", pTag );
	buf.PushTab();
}

void BeginXMLTag( CUtlBuffer &buf, const char *pTag, const char *pVar, const char *pValue )
{
	buf.Printf( "<%s %s=\"%s\">\n", pTag, pVar, pValue );
	buf.PushTab();
}

void EndXMLTag( CUtlBuffer &buf, const char *pTag )
{
	buf.PopTab();
	buf.Printf( "</%s>\n", pTag );
}

void PutXMLInt( CUtlBuffer &buf, const char *pTag, int value )
{
	buf.Printf( "<%s>%d</%s>\n", pTag, value, pTag );
}

void PutXMLString( CUtlBuffer &buf, const char *pTag, const char *pValue )
{
	buf.Printf( "<%s>%s</%s>\n", pTag, pValue, pTag );
}

int ConvertTime( float flSeconds, DmeFramerate_t framerate )
{
	return ( int )( flSeconds * framerate.GetFramesPerSecond() + 0.5f );
}

int ConvertTime( DmeTime_t time, DmeFramerate_t framerate )
{
	return FrameForTime( time, framerate );
}


int SoundInfo_TrackLess( const SoundClipTrackInfo_t *pA, const SoundClipTrackInfo_t *pB )
{
	return pA->m_pTrack - pB->m_pTrack;
}

bool CIFMTool::WriteFCPXMLFile( const char *pFileName, CUtlVector< SoundClipTrackInfo_t > &sounds )
{
	DmeFramerate_t framerate = m_pDoc->GetFrameRate();

	CUtlBuffer buf( 0, 0, CUtlBuffer::TEXT_BUFFER );

	buf.PutString( "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" );
	buf.PutString( "<!DOCTYPE xmeml>\n" );

	BeginXMLTag( buf, "xmeml", "version", "2" );
	BeginXMLTag( buf, "sequence", "id", "Sequence" );
	PutXMLString( buf, "name", "Sequence" );
	PutXMLInt( buf, "duration", ConvertTime( 60.0f, framerate ) ); // arbitrarily pick 60 seconds for now...

	BeginXMLTag( buf, "rate" );
	PutXMLString( buf, "ntsc", "TRUE" );
	PutXMLInt( buf, "timebase", ( int )( framerate.GetFramesPerSecond() + 0.5f ) );
	EndXMLTag( buf, "rate" );

	BeginXMLTag( buf, "media" );
	BeginXMLTag( buf, "audio" );

	BeginXMLTag( buf, "format" );
	BeginXMLTag( buf, "samplecharacteristics" );
	PutXMLInt( buf, "depth", 16 );
	PutXMLInt( buf, "samplerate", 44100 );
	EndXMLTag( buf, "samplecharacteristics" );
	EndXMLTag( buf, "format" );

	sounds.Sort( SoundInfo_TrackLess );

	CDmeTrack *pLastTrack = NULL;
	int nSounds = sounds.Count();
	for ( int i = 0; i < nSounds; ++i )
	{
		SoundClipTrackInfo_t &sound = sounds[ i ];
		if ( sound.m_pTrack != pLastTrack )
		{
			if ( pLastTrack )
			{
				EndXMLTag( buf, "track" );
			}
			BeginXMLTag( buf, "track " );
		}

		CDmeSound *pSound = sound.m_pSoundClip->m_Sound.GetElement();
		float flWavDuration = enginetools->GetSoundDuration( pSound->m_SoundName.Get() );


		DmeClipStack_t clipStack;
		sound.m_pSoundClip->BuildClipStack( &clipStack, m_pDoc->GetCurrentMovie(), sound.m_pFilmClip );

		DmeTime_t tIn  = sound.m_pSoundClip->GetStartInChildMediaTime();
		DmeTime_t tOut = sound.m_pSoundClip->GetEndInChildMediaTime();
		DmeTime_t tStart = clipStack.FromChildMediaTime( sound.m_pSoundClip->GetStartInChildMediaTime() );
		DmeTime_t tEnd   = clipStack.FromChildMediaTime( sound.m_pSoundClip->GetEndInChildMediaTime() );

		BeginXMLTag( buf, "clipitem" );
		PutXMLString( buf, "name", pSound->GetName() );
		PutXMLInt( buf, "duration", ConvertTime( flWavDuration, framerate ) );
		PutXMLInt( buf, "in", ConvertTime( tIn, framerate ) );
		PutXMLInt( buf, "out", ConvertTime( tOut, framerate ) );
		PutXMLInt( buf, "start", ConvertTime( tStart, framerate ) );
		PutXMLInt( buf, "end", ConvertTime( tEnd, framerate ) );
		PutXMLString( buf, "enabled", sound.m_pSoundClip->IsMute() ? "FALSE" : "TRUE " );

		BeginXMLTag( buf, "file", "id", pSound->m_SoundName.Get() );
		PutXMLString( buf, "name", pSound->GetName() );


		// get full path to sound file and clean up for mike's mac
		const char *pSoundName = pSound->m_SoundName.Get();
		const char *pCleanedName = PSkipSoundChars(pSoundName);
		char chResolveName[ 256 ] = {0}, chResolveNameArg[ 256 ] = {0};
		Q_snprintf( chResolveNameArg, sizeof( chResolveNameArg ) - 1, "sound/%s", pCleanedName );
		g_pFileSystem->RelativePathToFullPath( chResolveNameArg, "game", chResolveName, sizeof( chResolveName ) - 1 );
		int depth = 0;
		char *pMainName = NULL;
		for(int i = 0; i < sizeof(chResolveName); i++)
		{
			if(chResolveName[i] == '\\')
			{
				depth++;
				chResolveName[i] = '/';
				if(depth == 2)
					pMainName = chResolveName + i + 1;
			}
		}
		char pFullPath[256];
		sprintf(pFullPath, "file://localhost/Volumes/DEV/valve_depots/ValveGames/%s", pMainName);

		PutXMLString( buf, "pathurl", pFullPath );

		PutXMLInt( buf, "duration", ConvertTime( flWavDuration, framerate ) );
		EndXMLTag( buf, "file" );

		EndXMLTag( buf, "clipitem" );

		pLastTrack = sound.m_pTrack;
	}
	if ( pLastTrack )
	{
		EndXMLTag( buf, "track" );
	}

	EndXMLTag( buf, "audio" );
	EndXMLTag( buf, "media" );
	EndXMLTag( buf, "sequence" );
	EndXMLTag( buf, "xmeml" );

	return g_pFullFileSystem->WriteFile( pFileName, NULL, buf );
}

bool CIFMTool::CollectSounds( CUtlVector< SoundClipTrackInfo_t > &sounds, KeyValues *pContextKeyValues )
{
	if ( pContextKeyValues->FindKey( "soundClipSelectionType" ) )
	{
		SelectionType_t selectionType = (SelectionType_t)pContextKeyValues->GetInt( "soundClipSelectionType", SELECT_MOVIE );
		CUtlVector< CDmeSoundClip * > selected;
		m_pDoc->GetSelectedClips( selectionType, selected );
		int nCount = selected.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			CDmeSoundClip *pSoundClip = selected[ i ];
			if ( !pSoundClip )
				continue;

			CDmeTrack *pTrack = pSoundClip ? FindReferringElement< CDmeTrack >( pSoundClip, g_pDataModel->GetSymbol( "children" ) ) : NULL;
			CDmeTrackGroup *pTrackGroup = pTrack ? FindReferringElement< CDmeTrackGroup >( pTrack, g_pDataModel->GetSymbol( "tracks" ) ) : NULL;
			CDmeFilmClip *pFilmClip = pTrackGroup ? FindReferringElement< CDmeFilmClip >( pTrackGroup, g_pDataModel->GetSymbol( "trackGroups" ) ) : NULL;
			sounds.AddToTail( SoundClipTrackInfo_t( selected[ i ], pTrack, pTrackGroup, pFilmClip ) );
		}
	}
	else if ( pContextKeyValues->FindKey( "filmClipSelectionType" ) )
	{
		SelectionType_t selectionType = (SelectionType_t)pContextKeyValues->GetInt( "filmClipSelectionType", SELECT_MOVIE );
		CUtlVector< CDmeFilmClip * > selected;
		m_pDoc->GetSelectedClips( selectionType, selected );
		int nCount = selected.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_pDoc->CollectSounds( selected[ i ], sounds, false );
		}
	}
	else if ( pContextKeyValues->FindKey( "trackGroup" ) )
	{
		CDmeTrackGroup *pTrackGroup = GetElementKeyValue< CDmeTrackGroup >( pContextKeyValues, "trackGroup" );
		CDmeFilmClip *pFilmClip = FindReferringElement< CDmeFilmClip >( pTrackGroup, g_pDataModel->GetSymbol( "trackGroups" ) );
		m_pDoc->CollectSounds( pTrackGroup, pFilmClip, sounds, false );
	}
	else if ( pContextKeyValues->FindKey( "track" ) )
	{
		CDmeTrack *pTrack = GetElementKeyValue< CDmeTrack >( pContextKeyValues, "track" );
		CDmeTrackGroup *pTrackGroup = pTrack ? FindReferringElement< CDmeTrackGroup >( pTrack, g_pDataModel->GetSymbol( "tracks" ) ) : NULL;
		CDmeFilmClip *pFilmClip = pTrackGroup ? FindReferringElement< CDmeFilmClip >( pTrackGroup, g_pDataModel->GetSymbol( "trackGroups" ) ) : NULL;
		m_pDoc->CollectSounds( pTrack, pTrackGroup, pFilmClip, sounds, false );
	}
	else if ( pContextKeyValues->FindKey( "sequence" ) )
	{
		CDmeFilmClip *pSequence = GetElementKeyValue< CDmeFilmClip >( pContextKeyValues, "sequence" );
		m_pDoc->CollectSounds( pSequence, sounds, false );

		SelectionType_t selectionType = (SelectionType_t)pContextKeyValues->GetInt( "filmClipSelectionType", SELECT_MOVIE );
		CUtlVector< CDmeFilmClip * > selected;
		m_pDoc->GetSelectedClips( selectionType, selected );
		int nCount = selected.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			m_pDoc->CollectSounds( selected[ i ], sounds, false );
		}
	}
	else
	{
		return false;
	}

	return true;
}

bool CIFMTool::OnExportFCPXMLToDisk( const char *pFileName, KeyValues *pContextKeyValues )
{
	CUtlVector< SoundClipTrackInfo_t > sounds;
	bool bSuccess = CollectSounds( sounds, pContextKeyValues );
	if ( !bSuccess )
	{
		Assert( 0 );
		Warning( "Unable to get sounds from keyvalues data in OnExportFCPXMLToDisk\n" );
		return false;
	}

	return WriteFCPXMLFile( pFileName, sounds );
}


//-----------------------------------------------------------------------------
// Called by OpenFile to allow clients to actually read the file in
//-----------------------------------------------------------------------------
bool CIFMTool::OnReadFileFromDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	vgui::surface()->SetCursor( dc_waitarrow );

	if ( !V_stricmp( pFileFormat, "fcp_xml" ) )
		return false; // TODO - implement if we want to also import Final Cut Pro XML Interchange files

	if ( !V_stricmp( pFileFormat, "sfm_settings" ) )
	{
		const char *pCommand = pContextKeyValues ? pContextKeyValues->GetName() : NULL;
		if ( pCommand )
		{
			if ( !V_stricmp( pCommand, "ImportRenderSettings" ) )
			{
				m_pDoc->ImportRenderSettings( pFileName );
			}
			else if ( !V_stricmp( pCommand, "ImportMovieSettings" ) )
			{
				m_pDoc->ImportMovieSettings( pFileName );
			}
		}

		return false;
	}

	OnCloseNoSave();
	if ( !LoadDocument( pFileName ) )
		return false;

	WarnIfFileShouldntBeEdited();

	SetFileName( pFileName, false );
	return true;
}

//-----------------------------------------------------------------------------
// Called by SaveFile to allow clients to actually write the file out
//-----------------------------------------------------------------------------
bool CIFMTool::OnWriteFileToDisk( const char *pFileName, const char *pFileFormat, KeyValues *pContextKeyValues )
{
	if ( !V_stricmp( pFileFormat, "fcp_xml" ) )
		return OnExportFCPXMLToDisk( pFileName, pContextKeyValues );

	if ( !V_stricmp( pFileFormat, "sfm_settings" ) )
	{
		const char *pCommand = pContextKeyValues ? pContextKeyValues->GetName() : NULL;
		if ( pCommand )
		{
			if ( !V_stricmp( pCommand, "ExportRenderSettings" ) )
			{
				return g_pDataModel->SaveToFile( pFileName, "GAME", g_pDataModel->GetDefaultEncoding( pFileFormat ), pFileFormat, m_pDoc->GetRenderSettings() );
			}
			else if ( !V_stricmp( pCommand, "ExportMovieSettings" ) )
			{
				return g_pDataModel->SaveToFile( pFileName, "GAME", g_pDataModel->GetDefaultEncoding( pFileFormat ), pFileFormat, m_pDoc->GetMovieSettings() );
			}
		}

		return false;
	}

	if ( V_strcmp( pFileFormat, SFM_SESSION_FILE_FORMAT ) != 0 )
	{
		Error( "OnWriteFileToDisk: unknown format '%s'\n", pFileFormat );
		return false;
	}

	SetDocumentFilename( pFileName );
	if ( !m_pDoc->SaveChanges() )
		return false;

	m_RecentFiles.Add( pFileName, pFileFormat );
	m_RecentFiles.SaveToRegistry( GetRegistryName() );
	SetFileName( pFileName, false );
	return true;
}

	
//-----------------------------------------------------------------------------
// Various command handlers related to the File menu
//-----------------------------------------------------------------------------
void CIFMTool::PerformNew()
{
	OnCloseNoSave();

	static int docnum = 1;
	char fn[ 512 ];
	Q_snprintf( fn, sizeof( fn ), "Session%i.dmx", docnum++ );

	CreateNewMovie( fn );
}

void CIFMTool::OnNew()
{
	// Create a new movie
	if ( HasDocument() )
	{
		if ( m_pDoc->IsDirty() )
		{
			SaveToFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY,
				new KeyValues( "OnNew" ) );
			return;
		}
	}
	PerformNew();
}

void CIFMTool::OnOpen()
{
	if ( HasDocument() )
	{
		int nFlags = 0;
		if ( m_pDoc->IsDirty() )
		{
			nFlags = FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY;
		}

		OpenFile( SFM_SESSION_FILE_FORMAT, m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), nFlags );
	}
	else
	{
		OpenFile( SFM_SESSION_FILE_FORMAT );
	}
}

void CIFMTool::OnSave()
{
	if ( !m_pDoc )
		return;

	SaveToFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), m_bReplayMode ? 0 : FOSM_SHOW_PERFORCE_DIALOGS );
}

void CIFMTool::OnSaveAs()
{
	if ( m_pDoc )
	{
		SaveToFile( NULL, m_pDoc->GetFileFormat(), FOSM_SHOW_PERFORCE_DIALOGS );
	}
}

void CIFMTool::OnClose()
{
	if ( m_pDoc && m_pDoc->IsDirty() )
	{
		SaveToFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY,
			new KeyValues( "OnClose" ) );
		return;
	}

	OnCloseNoSave();
}

void CIFMTool::OnCloseNoSave()
{
	if ( m_pDoc )
	{
		windowposmgr->SavePositions( "cfg/ifm.txt", "IFM" );

		ShowTools( false );

		m_pDoc->Release();
		m_pDoc = NULL;

		OnDocumentChanged( NULL );
	}
	
	UpdateTitle( false );
}

void CIFMTool::OnMarkNotDirty()
{
	if ( m_pDoc )
	{
		m_pDoc->SetDirty( false );
	}
}

void CIFMTool::OnImportRenderSettings()
{
	OpenFile( "sfm_settings", NULL, NULL, 0, new KeyValues( "ImportRenderSettings" ) );
}

void CIFMTool::OnImportMovieSettings()
{
	OpenFile( "sfm_settings", NULL, NULL, 0, new KeyValues( "ImportMovieSettings" ) );
}

void CIFMTool::OnExportRenderSettings()
{
	SaveFile( NULL, "sfm_settings", FOSM_SHOW_PERFORCE_DIALOGS, new KeyValues( "ExportRenderSettings" ) );
}

void CIFMTool::OnExportMovieSettings()
{
	SaveFile( NULL, "sfm_settings", FOSM_SHOW_PERFORCE_DIALOGS, new KeyValues( "ExportMovieSettings" ) );
}



//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CIFMTool::PlayUndoDenySound()
{
	enginetools->StartSound( 0, true, -1, CHAN_STATIC, IFM_UNDODENY_SOUND, 
		0.5f, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
}


//-----------------------------------------------------------------------------
// Called by the DmePanel when something changes
//-----------------------------------------------------------------------------
void CIFMTool::OnDmeElementChanged( KeyValues *pKeyValues )
{
	if ( m_pDoc )
	{
		int nNotifyFlags = pKeyValues->GetInt( "notifyFlags" );
		int nNotifySource = pKeyValues->GetInt( "source" );
		const char *pReason = pKeyValues->GetString( "reason" );
		m_pDoc->OnDataChanged( pReason, nNotifySource, nNotifyFlags | NOTIFY_SETDIRTYFLAG );
		m_pDoc->NotifySelectionChanged();
	}
}


//-----------------------------------------------------------------------------
// Various command handlers related to the Edit menu
//-----------------------------------------------------------------------------
void CIFMTool::OnUndo()
{
	// Check to see if there is anything to undo, or if the transform
	// is currently being dragged. In either case do not attempt to undo.
	if ( !g_pDataModel->CanUndo() || m_bTransformBeingDragged )
	{
		PlayUndoDenySound();
		return;
	}

	CDisableUndoScopeGuard guard;
	g_pDataModel->Undo();
	guard.Release();

	if ( m_pDoc )
	{
		m_pDoc->NotifySelectionChanged();
	}
	RefreshProperties();
	if ( CAnimationSetEditor *pController = GetAnimationSetEditor() )
	{
		pController->OnControlsAddedOrRemoved();
	}
}

void CIFMTool::OnRedo()
{
	if ( !g_pDataModel->CanRedo() )
	{
		PlayUndoDenySound();
		return;
	}

	CDisableUndoScopeGuard guard;
	g_pDataModel->Redo();
	guard.Release();

	if ( m_pDoc )
	{
		m_pDoc->NotifySelectionChanged();
	}
	RefreshProperties();
}


void CIFMTool::OnToggleTimeDisplayMode()
{
	CMovieDoc *doc = GetDocument();
	if ( doc )
	{
		doc->NextTimeDisplayMode();
	}
}

void CIFMTool::OnDescribeUndo()
{
	CUtlVector< UndoInfo_t > list;
	g_pDataModel->GetUndoInfo( list );

	Msg( "%i operations in stack\n", list.Count() );

	bool verbose = true;
	if ( list.Count() > 50 )
	{
		verbose = false;
	}

	for ( int i = list.Count() - 1; i >= 0; --i )
	{
		UndoInfo_t& entry = list[ i ];
		if ( entry.terminator )
		{
			Msg( "[ '%s' ] - %i operations\n", entry.undo, entry.numoperations );
			if ( i < 50 && !verbose )
			{
				verbose = true;
			}
		}

		if ( verbose )
		{
			Msg( "   +%s\n", entry.desc );
		}
	}

	Msg( "%d objects\n", g_pDataModel->GetAllocatedElementCount() );
}

void CIFMTool::OnKBTogglePlay()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlayPauseToggled();
}

void CIFMTool::OnKBToggleDir()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlayReverse();
}

void CIFMTool::OnPlayFaster()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlayFaster();
}

void CIFMTool::OnPlayReverseFaster()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlayReverseFaster();
}

void CIFMTool::OnPlaySlower()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlaySlower();
}

void CIFMTool::OnPlayReverseSlower()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnPlayReverseSlower();
}

void CIFMTool::OnDefaultLayout()
{
	int x, y;
	GetPos( x, y );
	LocalToScreen( x, y );

	y += m_pMenuBar->GetTall();

	int usew, useh;
	GetSize( usew, useh );

	useh -= y;
	if ( m_pStatusBar )
	{
		useh -= m_pStatusBar->GetTall();
	}

	DestroyToolContainers( false );

	Assert( ToolWindow::GetToolWindowCount() == 0 );

	CUtlVector< ToolWindow * > toolWindows;

	CUtlRBTree< SFMToolManager::SFMToolInfo_t *, int > sorted( 0, 0, SFMToolManager::SFMToolInfo_t::DefaultLayoutLessFunc );

	for ( int i = 0; i < g_ToolMgr.Count(); ++i )
	{
		SFMToolManager::SFMToolInfo_t *info = g_ToolMgr.Get( i );
		sorted.Insert( info );
	}

	int nCurrentToolWindow = -1;
	for ( int i = sorted.FirstInorder(); i != sorted.InvalidIndex(); i = sorted.NextInorder( i ) )
	{
		SFMToolManager::SFMToolInfo_t *info = sorted[ i ];
		if ( info->m_nDefaultLayoutGroup != nCurrentToolWindow )
		{
			nCurrentToolWindow = info->m_nDefaultLayoutGroup;
			ToolWindow *tw = m_ToolWindowFactory.InstanceToolWindow( GetClientArea(), true, info->m_hToolInstance, info->m_ToolName, info->m_bContextMenu );
			toolWindows.AddToTail( tw );
		}
		else
		{
			toolWindows[ nCurrentToolWindow ]->AddPage( info->m_hToolInstance, info->m_ToolName, info->m_bContextMenu );
		}
	}

	Assert( toolWindows.Count() == 3 );

	int timelineToolWindowH = 300;
	int halfScreen = usew / 2;
	int offCenter = 150;
	int bottom = useh - timelineToolWindowH + y;

	toolWindows[ 0 ]->SetBounds( 0, y, halfScreen - offCenter, bottom - y );
	toolWindows[ 1 ]->SetBounds( 0, bottom, usew, timelineToolWindowH );
	toolWindows[ 2 ]->SetBounds( halfScreen - offCenter, y, halfScreen + offCenter, bottom - y );
}

void CIFMTool::OnSnapToVideoSize( int nVideoHeight, int nVideoWidth )
{
	CToolViewportPage *viewportMenuBar;	// Pointer to the panel with the menu
	CToolViewportPage *viewportWindow;	// Pointer to the base panel for the tool viewport
	CToolViewportPage *viewport = GetViewport(); // Viewport

	if ( !viewport )
		return;

	// If possible, go up to the parent again (the whole viewport window)
	if ( viewportMenuBar = (CToolViewportPage *) viewport->GetParent() )
	{
		if ( viewportWindow = (CToolViewportPage *) viewportMenuBar->GetParent() )
		{
			// Hack...
			int nSlopW = 46;
			int nSlopH = 150;

			int w, h;		// Get size of tool window
			GetSize( w, h );

			// Exit if our overall tool window is too small to hold the desired viewport window
			if ( ((nVideoWidth + nSlopW) > w) || ((nVideoHeight + nSlopH) > h) )
				return;

			viewportWindow->SetBounds( w - nVideoWidth - nSlopW, 0, nVideoWidth + nSlopW, nVideoHeight + nSlopH );
		}
	}
}

void CIFMTool::OnToggleToolWindow( char const *pToolName )
{
	SFMToolManager::SFMToolInfo_t *pInfo = g_ToolMgr.FindSFMToolByName( pToolName );
	if ( !pInfo )
		return;

	Panel *pTool = pInfo->m_hToolInstance;
	if ( !pTool )
		return;

	if ( pTool->GetParent() == NULL )
	{
		m_ToolWindowFactory.InstanceToolWindow( GetClientArea(), true, pTool, pInfo->m_ToolName, pInfo->m_bContextMenu );
	}
	else
	{
		ToolWindow *tw = dynamic_cast< ToolWindow * >( pTool->GetParent()->GetParent() );
		Assert( tw );
		tw->RemovePage( pTool );
	}
}

bool CIFMTool::GetDrawingOfPathSettingsInViewport( bool *showTransformLabels, 
												   bool *showTransormLocators,
												   bool *showTransformPath,
												   bool *showPathBumpers,
												   bool *showBookmarks )
{
	CToolViewportPage *pViewTransportPage = this->GetViewport();
	if( pViewTransportPage )
	{
		CViewPortArea *pArea = pViewTransportPage->GetViewportArea();
		if( pArea ) 
		{
			*showTransformLabels = pArea->ShowTransformLabels();
			*showTransormLocators = pArea->ShowTransformLocators();
			*showTransformPath = pArea->ShowTransformPath();
			*showPathBumpers = pArea->ShowPathBumpers();
			*showBookmarks = pArea->ShowBookmarks();
			return true;
		}
	}
	return false;
}

bool CIFMTool::SetDrawingOfPathSettingsInViewport( bool showTransformLabels, 
												  bool showTransormLocators,
												  bool showTransformPath,
												  bool showPathBumpers,
												  bool showBookmarks )
{
	CToolViewportPage *pViewTransportPage = this->GetViewport();
	if( pViewTransportPage )
	{
		CViewPortArea *pArea = pViewTransportPage->GetViewportArea();
		if( pArea ) 
		{
			pArea->SetShowTransformLabels( showTransformLabels );
			pArea->SetShowTransformLocators( showTransormLocators );
			pArea->SetShowTransformPath( showTransformPath );
			pArea->SetShowPathBumpers( showPathBumpers );
			pArea->SetShowBookmarks( showBookmarks );
			return true;
		}
	}
	return false;
}

void CIFMTool::CreateHardTimeSelectionInAnimSetOverlay( DmeTime_t aTime, float aTimeDelta )
{
	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	if( pTimelinePage )
	{
		DmeTime_t inpointTime = DmeTime_t( -aTimeDelta );
		DmeTime_t outpointTime = DmeTime_t( aTimeDelta );
		inpointTime += aTime;
		outpointTime += aTime; 
		DmeTime_t panelSelectionTimes[ TS_TIME_COUNT ] = { inpointTime, inpointTime, outpointTime, outpointTime };
		pTimelinePage->SetTimeSelectionTimes( aTime, panelSelectionTimes );
	}
}

RecordingState_t CIFMTool::GetRecordModeFromAnimationSetEditor()
{
	// turns out, that the AnimationSetEditor is not storing that information
	RecordingState_t state = this->GetRecordingState();
	return state;
}

void CIFMTool::SetRecordModeInAnimationSetEditor( RecordingState_t newState )
{
	CAnimationSetEditor *pSetEditor = this->GetAnimationSetEditor();
	RecordingState_t state = this->GetRecordingState();
	if( state == newState ) 
	{
		return;
	} 
	else 
	{
		if ( pSetEditor )
		{
			pSetEditor->SetRecordingState( newState, true );
		}
		else
		{
			CUndoScopeGuard guard( "Change Recording State" );
			this->SetRecordingState( newState );
		}
	}
}

bool CIFMTool::GetEnableModificationLayer()
{
	return g_pChannelRecordingMgr->IsModificationLayerActive();
}

void CIFMTool::SetEnableModificationLayer( bool newValue)
{
	g_pChannelRecordingMgr->EnableModificationLayer( newValue );
}

void CIFMTool::SelectAllTime()
{
	CMovieDoc *doc = GetDocument();
	if ( !doc )
		return;

	CDmeTimeSelection *ts = GetTimeSelection();
	Assert( ts );
	if ( !ts )
		return;

	DmeTime_t t = doc->GetTime();

	CUndoScopeGuard guard( "SelectAllTime" );

	ts->SetRelative( t, false );

	ts->SetAbsFalloff( t, 0, DMETIME_MINTIME );
	ts->SetAbsHold( t, 0, DMETIME_MINTIME );
	ts->SetAbsHold( t, 1, DMETIME_MAXTIME );
	ts->SetAbsFalloff( t, 1, DMETIME_MAXTIME );

	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	if ( pTimelinePage )
	{
		pTimelinePage->UpdateTimeSelection();
	}
}

// --------------------------------------------------------------------------

void CIFMTool::OnMousePressed( MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		//Msg ("Left click.\n");
		//Msg("focus?: %s\n", HasFocus()?"yes":"no");
		//Assert ( 0 );
		//SetPopup(true);
		//MoveToFront();
		//SetVisible(true);
		//AddActionSignalTarget(this);
		//RequestFocus();
	}
	else
	{
		BaseClass::OnMousePressed( code );
	}

	RequestFocus();
}

void CIFMTool::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(pScheme->GetColor( "IfmWorkspace.BgColor", GetBgColor() ));
}

bool CIFMTool::LoadDocument( const char *docname )
{
	if ( m_pDoc )
	{
		Assert( !m_pDoc->IsDirty() );
		OnCloseNoSave();
	}

	Assert( !m_pDoc );
	
	CMovieDoc *pDoc = new CMovieDoc( docname, false );
	if ( pDoc && pDoc->IsValid() )
	{
		OnDocumentChanged( pDoc );
		g_pDataModel->ClearUndo();

		// lets make the element browser show us the root clip
		// fixme, should only do this if the element browser is visable
		ShowElementInProperties( m_pDoc->GetRootObject() );

		// jump to start of movie
		if ( pDoc->GetCurrentMovie() )
		{
			pDoc->JumpToTime( pDoc->GetCurrentMovie()->GetStartTime() );
		}

		m_RecentFiles.Add( pDoc->GetFileName(), pDoc->GetFileFormat() );
		m_RecentFiles.SaveToRegistry( GetRegistryName() );

		UpdateTitle( false );
		return true;
	}

	if ( pDoc )
	{
		pDoc->Release();
		pDoc = NULL;
	}

	MessageBox *pMessageBox = new MessageBox( "Load Document Error", CFmtStr( "Fatal error loading '%s'\n", docname ), this );
	pMessageBox->DoModal();
	return false;
}

void CIFMTool::CreateNewMovie( const char *docname )
{
	Assert( !m_pDoc );

	CMovieDoc *pDoc = new CMovieDoc( docname, true );
	if ( pDoc )
	{
		if ( !pDoc->IsValid() )
		{
			pDoc->Release();
			pDoc = NULL;
			Warning( "Fatal error creating '%s'\n", docname );
			return;
		}

		OnDocumentChanged( pDoc );
 		g_pDataModel->ClearUndo();

		// lets make the element browser show us the root clip
		ShowElementInProperties( m_pDoc->GetRootObject(), false );

		// Select first shot and jump to start of movie
		if ( pDoc->GetCurrentMovie() )
		{
			pDoc->JumpToTime( pDoc->GetCurrentMovie()->GetStartTime() );
			if ( pDoc->GetCurrentShot() )
			{
				pDoc->AddClipToSelection( SELECT_MOVIE, false, pDoc->GetCurrentShot() );
			}
		}
	}

	UpdateTitle( false );
}


void CIFMTool::OpenSpecificFile( const char *pFileName, const char *pFileFormat )
{
	int nFlags = 0;
	const char *pSaveFileName = NULL;
	const char *pSaveFileFormat = NULL;
	if ( m_pDoc )
	{
		// File is already open
		if ( !Q_stricmp( m_pDoc->GetFileName(), pFileName ) )
			return;

		if ( m_pDoc->IsDirty() )
		{
			nFlags = FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY;
			pSaveFileName = m_pDoc->GetFileName();
			pSaveFileFormat = m_pDoc->GetFileFormat();
		}
		else
		{
			OnCloseNoSave();
		}
	}

	OpenFile( pFileName, pFileFormat, pSaveFileName, pSaveFileFormat, nFlags );
}

void CIFMTool::OpenFileFromHistory( int slot, const char *pCommand )
{
	const char *pFileName = m_RecentFiles.GetFile( slot );
	if ( !pFileName )
		return;
	OpenSpecificFile( pFileName, m_RecentFiles.GetFileFormat( slot ) );
}


void CIFMTool::SaveToFile( const char *pFileName, const char *pFileType, int nFlags, KeyValues *pKeyValues )
{
	// Make sure the modification layer has been finished before saving, otherwise the temporary log
	// layers may be saved causing bugs when the file is re-loaded and the modification layer is not active.
	CompleteModificationLayer();
	
	SaveFile( pFileName, pFileType, nFlags, pKeyValues );
}

//-----------------------------------------------------------------------------
// Inherited from IFileMenuCallbacks
//-----------------------------------------------------------------------------
int	CIFMTool::GetFileMenuItemsEnabled( )
{
	int nFlags;
	if ( !m_pDoc )
	{
		nFlags = FILE_NEW | FILE_OPEN | FILE_RECENT;
	}
	else
	{
		nFlags = FILE_NEW | FILE_OPEN | FILE_SAVE | FILE_SAVEAS | FILE_CLOSE | FILE_RECENT;
	}
	if ( m_RecentFiles.IsEmpty() )
	{
		nFlags &= ~FILE_RECENT;
	}
	return nFlags;
}

void CIFMTool::AddRecentFilesToMenu( vgui::Menu *pMenu )
{
	m_RecentFiles.AddToMenu( pMenu, GetActionTarget(), "OnRecent" );
}


//-----------------------------------------------------------------------------
// Returns the file name for perforce
//-----------------------------------------------------------------------------
bool CIFMTool::GetPerforceFileName( char *pFileName, int nMaxLen ) 
{ 
	if ( !m_pDoc )
		return false;
    Q_strncpy( pFileName, m_pDoc->GetFileName(), nMaxLen );
	return true;
}


//-----------------------------------------------------------------------------
// Sets the document file name
//-----------------------------------------------------------------------------
void CIFMTool::SetDocumentFilename( const char *docname )
{
	bool dirty = false;

	if ( m_pDoc )
	{
		m_pDoc->SetDocumentFilename( docname );
		dirty = m_pDoc->IsDirty();
	}

	SetFileName( docname, dirty );
}

bool CIFMTool::CanQuit( const char *pExitMsg )
{
	if ( m_pDoc && m_pDoc->IsDirty() )
	{
		// Show Save changes Yes/No/Cancel and re-quit if hit yes/no
		SaveFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY, new KeyValues( pExitMsg ) ); 
		return false;
	}

	if ( m_pDoc )
	{
		windowposmgr->SavePositions( "cfg/ifm.txt", "IFM" );
	}

	return true;
}

void CIFMTool::ClientLevelInitPostEntity()
{
	if ( m_bInLevel )
	{
		return;
	}

	m_bInLevel = true;

	// Detect HDR mode change on level init and react accordingly
	HDRType_t newHDRMode = g_pMaterialSystemHardwareConfig->GetHDRType();
	if ( m_HDRMode != newHDRMode )
	{
		ShutdownSceneImageProcessing();
		m_HDRMode = newHDRMode;
		InitSceneImageProcessing();
	}
}

void CIFMTool::ClientLevelShutdownPreEntity()
{
	PuppetCollision_Reset();
	if ( !m_bInLevel )
	{
		return;
	}

	m_bInLevel = false;

	if ( m_pDoc )
	{
		m_pDoc->LevelShutdown();
	}
}

void CIFMTool::ServerFrameUpdatePreEntityThink()
{

}

void CIFMTool::ServerPreSetupVisibility()
{
	if ( m_pDoc && enginetools->IsInGame())
	{
		m_pDoc->OnServerPreSetupVisibility();
	}
}

void CIFMTool::ClientPostRender()
{
	CToolViewportPage *pViewportPage = GetViewport();
	CViewPortArea *pViewportArea = pViewportPage->GetViewportArea();
	pViewportArea->Render3DOverlay();
}

bool CIFMTool::HasDocument()
{
	return m_pDoc != NULL;
}

void CIFMTool::UpdateTitle( bool dirty )
{
	if ( !m_pDoc )
	{
		SetFileName( "#BxNoFile", false );
		return;
	}

	SetFileName( m_pDoc->GetFileName(), dirty );
}

void CIFMTool::OnPublish()
{
	vgui::MessageBox *mb = new vgui::MessageBox( "Publish", "Done.", GetRootPanel() );
	mb->SetSmallCaption( true );
	mb->DoModal();
}

void CIFMTool::OnLoadMap()
{
	m_hViewport->OnLoadMap();
}

void CIFMTool::OnLayoffMovie()
{
	m_pDoc->LayoffMovie( true );
}

void CIFMTool::PerformLayoff()
{
	if ( m_hLayoffDialog.Get() )
	{
		m_hLayoffDialog->UpdateDefaults();
		m_hLayoffDialog->DoModal();
	}
	else
	{
		m_hLayoffDialog = new CMovieLayoff( GetRootPanel(), "MovieRecord", m_pDoc );
	}
}

void CIFMTool::OnLayoff()
{
	if ( !m_pDoc )
		return;

	if ( HasDocument() && m_pDoc->IsDirty() )
	{
		SaveToFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), 
			FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY, new KeyValues("OnLayoff") );
		return;
	}
	PerformLayoff();
}

void CIFMTool::PerformLayoffPoster()
{
	if ( !m_hPosterLayoffDialog.Get() )
	{
		m_hPosterLayoffDialog = new CPosterLayoff( GetRootPanel(), "PosterLayoff", m_pDoc );
	}
}

void CIFMTool::OnLayoffPoster()
{
	if ( !m_pDoc )
		return;

	if ( HasDocument() && m_pDoc->IsDirty() )
	{
		SaveToFile( m_pDoc->GetFileName(), m_pDoc->GetFileFormat(), 
			FOSM_SHOW_PERFORCE_DIALOGS | FOSM_SHOW_SAVE_QUERY, new KeyValues("OnLayoffPoster") );
		return;
	}

	PerformLayoffPoster();
}

void CIFMTool::OnProperties()
{
	if ( !m_pDoc )
	{
		return;
	}

	ShowElementInProperties( m_pDoc->GetRootObject() );
}

void CIFMTool::OnPresentMovie()
{
	if ( !m_pDoc )
	{
		return;
	}

	m_pDoc->PresentMovie( true );
}

void CIFMTool::OnCut()
{
	PostMessageToActiveTool( "OnCut" );
}

void CIFMTool::OnCutSelectedClips( int selectionType )
{
	// FIXME: Note selection type is ignored at the moment
	PostMessageToActiveTool( new KeyValues( "OnCut", "selectionType", selectionType ) );
}

void CIFMTool::OnCopySelectedClips( int selectionType )
{
	// FIXME: Note selection type is ignored at the moment
	PostMessageToActiveTool( new KeyValues( "OnCopy", "selectionType", selectionType ) );
}

void CIFMTool::OnDeleteSelectedClips( int selectionType )
{
	// FIXME: Note selection type is ignored at the moment
	PostMessageToActiveTool( new KeyValues( "OnDelete", "selectionType", selectionType ) );
}

void CIFMTool::OnResetOffsetAndScale( int selectionType )
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( ( SelectionType_t )selectionType, selected );

	int nSelected = selected.Count();
	if ( nSelected <= 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Reset offset and scale" );

	DmeTime_t delta = DMETIME_INVALID;
	CDmeClip *pCurrentClip = m_pDoc->GetCurrentClip();
	CDmeTrack *pFilmTrack = pCurrentClip->GetFilmTrack();
	int nFilmClips = pFilmTrack->GetClipCount();
	for ( int i = 0; i < nFilmClips; ++i )
	{
		CDmeClip *pClip = pFilmTrack->GetClip( i );
		Assert( CastElement< CDmeFilmClip >( pClip ) );

		if ( !selected.FindAndRemove( pClip ) ) // removing to make search progressively faster
			continue;

		if ( delta == DMETIME_INVALID )
		{
			delta = pClip->GetTimeOffset() - pClip->GetStartTime();
		}

		pClip->SetTimeOffset( pClip->GetStartTime() + delta );
		pClip->SetTimeScale( 1.0f );
	}
}

void CIFMTool::OnBakeTimeScale( int selectionType )
{
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( ( SelectionType_t )selectionType, selected );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bake Time Scale" );
	int nCount = selected.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeClip *pClip = selected[ i ];
		if ( !pClip )
			continue;

		pClip->BakeTimeScale();
	}
}

void CIFMTool::OnShowWaveFormSelectedClips( KeyValues *pKeyValues )
{
	SelectionType_t selectionType = (SelectionType_t)pKeyValues->GetInt( "selectionType", SELECT_MOVIE );
	bool bShowWave = pKeyValues->GetInt( "showwave", 0 ) != 0;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bShowWave ? "Show Waveforms" : "Hide Waveforms" );
	int nCount = selected.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeSoundClip *soundClip = CastElement< CDmeSoundClip >( selected[ i ] );
		if ( soundClip )
		{
			soundClip->SetShowWave( bShowWave );
		}
	}
}

void CIFMTool::OnMuteSelectedClips( KeyValues *pKeyValues )
{
	SelectionType_t selectionType = (SelectionType_t)pKeyValues->GetInt( "selectionType", SELECT_MOVIE );
	bool bMute = pKeyValues->GetInt( "mute", 0 ) != 0;

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, bMute ? "Mute Clips" : "Unmute Clips", bMute ? "Unmute Clips" : "Mute Clips" );
	int nCount = selected.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		selected[i]->SetMute( bMute );
	}
}

static void DescKV( KeyValues *kv )
{
	for ( KeyValues *sub = kv->GetFirstSubKey(); sub; sub = sub->GetNextKey() )
	{
		const char *keyName = sub->GetName();
		switch ( sub->GetDataType() )
		{
		default:
		case KeyValues::TYPE_NONE:
			Msg( "%s of TYPE_NONE\n", keyName );
			break;
		case KeyValues::TYPE_STRING:
			Msg( "%s = '%s'\n", keyName, sub->GetString() );
			break;
		case KeyValues::TYPE_INT:
			Msg( "%s = %d\n", keyName, sub->GetInt() );
			break;
		case KeyValues::TYPE_FLOAT:
			Msg( "%s = %f\n", keyName, sub->GetFloat() );
			break;
		case KeyValues::TYPE_PTR:
			Msg( "%s = %p\n", keyName, sub->GetPtr() );
			break;
		case KeyValues::TYPE_WSTRING:
			Msg( "%s = %S\n", keyName, sub->GetWString() );
			break;
		case KeyValues::TYPE_COLOR:
			{
				Color clr;
				clr = sub->GetColor();
				Msg( "%s = (%d %d %d %d)\n", keyName, clr.r(), clr.g(), clr.b(), clr.a() );
			}
			break;
		}
	}
}

void CIFMTool::PostMessageToActiveTool( const char *pMessage, float flDelay )
{
	// When in record mode or curve editing mode, process the keys for those modes first
	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	RecordingState_t recordMode = GetRecordingState();

	if ( pTimelinePage && ( ( recordMode == AS_RECORD ) || ( recordMode == AS_CURVEEDIT ) ) )
	{
		pTimelinePage->PostMessageToActiveTool( new KeyValues( pMessage ), flDelay );
	}
	else
	{
		BaseClass::PostMessageToActiveTool( pMessage, flDelay );
	}
}

void CIFMTool::PostMessageToActiveTool( KeyValues *pKeyValues, float flDelay )
{
	// When in record mode or curve editing mode, process the keys for those modes first
	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	RecordingState_t recordMode = GetRecordingState();

	if ( pTimelinePage && ( ( recordMode == AS_RECORD ) || ( recordMode == AS_CURVEEDIT ) ) )
	{
		pTimelinePage->PostMessageToActiveTool( pKeyValues, flDelay );
	}
	else
	{
		BaseClass::PostMessageToActiveTool( pKeyValues, flDelay );
	}
}

void CIFMTool::OnCopy()
{
	PostMessageToActiveTool( "OnCopy" );
}

void CIFMTool::OnPaste()
{
	PostMessageToActiveTool( "OnPaste" );
}

void CIFMTool::OnPasteInsert()
{
	PostMessageToActiveTool( "OnPasteInsert" );
}

void CIFMTool::OnPasteReference()
{
	PostMessageToActiveTool( "OnPasteReference" );
}

void CIFMTool::OnEditDelete()
{
	PostMessageToActiveTool( "OnEditDelete" );
}

void CIFMTool::OnDescribeClipboard()
{
	CUtlVector< KeyValues * > list;
	g_pDataModel->GetClipboardData( list );
	int c = list.Count();
	for ( int i = 0; i < c; ++i )
	{
		DescKV( list[ i ] );
	}
	Warning( "%d items on clipboard\n", c );
}

void CIFMTool::Think( bool finalTick )
{
	BaseClass::Think( finalTick );
	
	if( g_pVideoCacheCtrl )
	{
		g_pVideoCacheCtrl->UpdateVideoCacheConnection();
	}

}

void CIFMTool::PostToolMessage( HTOOLHANDLE hEntity, KeyValues *message )
{
	if ( m_pDoc )
	{
		m_pDoc->ProcessMessage( hEntity, message );
	}
}

void CIFMTool::RenderFrameBegin()
{
	if ( !IsActiveTool() )
		return;

	if ( m_pDoc )
	{
		m_pDoc->RenderFrameBegin();
	}
	else
	{
		BaseClass::RenderFrameBegin();
	}
}

void CIFMTool::RenderFrameEnd()
{
	if ( !IsActiveTool() )
		return;

	if ( m_pDoc )
	{
		m_pDoc->RenderFrameEnd();
	}
	else
	{
		BaseClass::RenderFrameEnd();
	}
}

void CIFMTool::VGui_PreRender( int paintMode )
{
	if ( m_pDoc )
	{
		m_pDoc->VGui_PreRender( paintMode );
	}
}

void CIFMTool::VGui_PreSimulate()
{
	if ( m_pDoc )
	{
		m_pDoc->Simulate( enginetools->GetRealFrameTime() );
		m_pDoc->VGui_PreSimulate();
	}
	CBaseToolSystem::VGui_PreSimulate();
}

void CIFMTool::VGui_PostSimulate()
{
	if ( m_pDoc )
	{
		m_pDoc->VGui_PostSimulate();
	}
}

void CIFMTool::RefreshProperties( bool bValuesOnly )
{
	CDmePanel *properties = GetProperties();
	if ( properties )
	{
		properties->Refresh( bValuesOnly );
	}
}

void CIFMTool::RefreshFileManager()
{
	CFileListManager *filemanager = GetFileManager();
	if ( filemanager )
	{
		filemanager->Refresh();
	}
}

//-----------------------------------------------------------------------------
// Let tool override viewport for engine
//-----------------------------------------------------------------------------
void CIFMTool::AdjustEngineViewport( int& x, int& y, int& width, int& height )
{
	// Only adjust if tool is enabled and visible
	bool vis = IsVisible();
	if ( !vis )
		return;

	if ( !m_pDoc )
	{
		return BaseClass::AdjustEngineViewport( x, y, width, height );
	}

	bool enabled;
	int vpx, vpy, vpw, vph;
	
	MovieMaker_GetViewport( enabled, vpx, vpy, vpw, vph );

	if ( !enabled )
		return;

	x = vpx;
	y = vpy;
	width = vpw;
	height = vph;
}

//-----------------------------------------------------------------------------
// Let tool override viewport for engine
//-----------------------------------------------------------------------------
bool CIFMTool::SetupEngineView( Vector &origin, QAngle &angles, float &fov )
{
	if ( m_pDoc == NULL )
		return false;

	return m_pDoc->SetupEngineView( origin, angles, fov );
}

//-----------------------------------------------------------------------------
// Let tool override viewport for engine
//-----------------------------------------------------------------------------
bool CIFMTool::SetupAudioState( AudioState_t &audioState )
{
	if ( m_pDoc == NULL )
		return false;

	return m_pDoc->SetupAudioState( audioState );
}

//-----------------------------------------------------------------------------
// Should the game be allowed to render the view?
//-----------------------------------------------------------------------------
bool CIFMTool::ShouldGameRenderView()
{
	if ( !m_pDoc )
		return BaseClass::ShouldGameRenderView();

	// If we're doing our own accumulation buffer style
	// rendering to offscreen surfaces, don't let the game render
	if ( IsVisible() )
	{
		return false;
	}
	else
	{
		// Don't draw the 3D scene in the engine if we're using an AVI
		CDmeFilmClip *pClip = m_pDoc->GetCurrentShot();
		return ( !pClip || !pClip->IsUsingCachedVersion() );
	}
}


//-----------------------------------------------------------------------------
// Specify if the game should play sounds. This will only return true when in 
// game mode or recording. It will return false at all other times so that game
// sounds are not captured when exporting a wav file and are not played in the
// background while working.
//-----------------------------------------------------------------------------
bool CIFMTool::ShouldGamePlaySounds()
{
	if ( IsGameInputEnabled() )
		return true;

	if ( m_pDoc )
	{
		if ( m_pDoc->IsRecordingGame() )
			return true;
	}

	return false;		
}


bool CIFMTool::IsThirdPersonCamera()
{
	if ( m_pDoc == NULL )
		return BaseClass::IsThirdPersonCamera();

	return m_pDoc->IsThirdPersonCamera();
}

bool CIFMTool::IsToolRecording()
{
	if ( m_pDoc == NULL )
		return BaseClass::IsToolRecording();

	return m_pDoc->IsRecordingGame();
}

IMaterialProxy *CIFMTool::LookupProxy( const char *proxyName )
{
	CreateInterfaceFn IFMFactory = Sys_GetFactoryThis();
	if( !IFMFactory )
		return NULL;

	// allocate exactly enough memory for the versioned name on the stack.
	char *proxyVersionedName;
	int buflen = strlen( proxyName ) + 
		strlen( IMATERIAL_PROXY_INTERFACE_VERSION ) + 1;

	proxyVersionedName = 
		( char * )_alloca( buflen );
	Q_strncpy( proxyVersionedName, proxyName, buflen );
	Q_strncat( proxyVersionedName, IMATERIAL_PROXY_INTERFACE_VERSION, buflen, COPY_ALL_CHARACTERS );
	return ( IMaterialProxy * )IFMFactory( proxyVersionedName, NULL );
}

bool CIFMTool::GetSoundSpatialization( int iUserData, int guid, SpatializationInfo_t& info )
{
	if ( m_pDoc )
	{
		m_pDoc->GetSoundSpatialization( iUserData, guid, info );
	}
	return true;
}

void CIFMTool::OnDocumentChanged( CMovieDoc *pNewDoc )
{
	CAppDisableUndoScopeGuard guard( "CIFMTool::OnDocumentChanged", NOTIFY_CHANGE_OTHER | NOTIFY_CHANGE_TOPOLOGICAL );

	m_pDoc = pNewDoc;

	int c = m_ChangeListeners.Count();
	for ( int i = c - 1; i >= 0; --i )
	{
		Panel *panel = m_ChangeListeners[ i ].Get();
		if ( !panel )
		{
			m_ChangeListeners.Remove( i );
			continue;
		}

		// Send "DataChanged" message
		KeyValues *kv = new KeyValues( "DocumentChanged" );
		kv->SetPtr( "document", pNewDoc );
		vgui::ipanel()->SendMessage( panel->GetVPanel(), kv, 0 );
	}
	// the notification "DocumentChanged" only works with panels: ComicCreator has a controller...
	CComicBookController::SharedController()->OnMovieMakerDocumentHasChanged();

}

void CIFMTool::AddDocumentChangedListener( vgui::Panel *panel )
{
	PHandle h;
	h = panel;
	m_ChangeListeners.AddToTail( h );

	// Send "DataChanged" message right away
	KeyValues *kv = new KeyValues( "DocumentChanged" );
	kv->SetPtr( "document", m_pDoc );
	vgui::ipanel()->SendMessage( panel->GetVPanel(), kv, 0 );
}

static vgui::KeyBindingContextHandle_t MovieMaker_GetKeyBindingsContext()
{
	return g_pIFMTool->GetKeyBindingsContext();
}


void CIFMTool::ShowTransientHintInStatusBar( TransientHintPriority_t priority, const char *hint )
{
	if ( m_pStatusBar )
	{
		( ( CStatusBar * )m_pStatusBar)->ShowTransientHint( priority, hint );
	}
}

void CIFMTool::ShowHintInStatusBar( const char *hint )
{
	if ( m_pStatusBar )
	{
		( ( CStatusBar * )m_pStatusBar)->ShowHint( hint );
	}
}

void CIFMTool::Record()
{
	OnLayoff();
}


void CIFMTool::BeginRenderingSample( int nSample )
{
	BeginRenderingSample( nSample, 0, 0, -1, -1, 1.0f ); // Specify full viewport if none provided
}


//------------------------------------------------------------------------------------
// Clears the layoff result to black (useful for layoff which wants some black frames)
//------------------------------------------------------------------------------------
void CIFMTool::ClearToBlack()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	// Bind the resolving material
	AccumParams_t accParms = { m_AccumBuffSample, m_AccumBuffSample, 0.0f, true }; // true to clear
	pRenderContext->Bind( m_FourSampleResolveMatRef, &accParms );

	// Render black quad to the layoff result
	pRenderContext->PushRenderTargetAndViewport( m_LayoffResult, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Render black quad to the temp texture
	pRenderContext->PushRenderTargetAndViewport( m_TempTexture, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Render black quad to the blur texture
	pRenderContext->PushRenderTargetAndViewport( m_BlurTexture, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Render black quad to the LDR result texture
	pRenderContext->PushRenderTargetAndViewport( m_LDRResult, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();
}

//------------------------------------------------------------------------------------
// Copy from high precision intermediate surface to LDR surface
//------------------------------------------------------------------------------------
void CIFMTool::CopyFinalResultToLDRResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->Bind( m_LinearToGammaBltMatRef  );

	// Copy to LDR texture since someone wants to read the 8888 bits
	pRenderContext->PushRenderTargetAndViewport( m_LDRResult, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();
}

//------------------------------------------------------------------------------------
// Copy from high precision padded intermediate surface to padded temp texture
//------------------------------------------------------------------------------------
void CIFMTool::CopyFeatheredPosterResultToPaddedTemp()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->Bind( m_LinearToGammaPPMatRef[m_nCurrentPingPong]  );

	// Copy to 8888 Padded temp texture since someone wants to read the bits
	pRenderContext->PushRenderTargetAndViewport( m_PaddedTempTexture, 0, 0, m_nRenderWidth, m_nRenderHeight );
	DrawResolvingQuad( m_nRenderWidth, m_nRenderHeight );
	pRenderContext->PopRenderTargetAndViewport();
}

ConVar mat_force_tonemap_scale( "mat_force_tonemap_scale", "0.0", FCVAR_CHEAT );

//-----------------------------------------------------------------------------
// Called when we begin rendering
//-----------------------------------------------------------------------------
void CIFMTool::BeginRenderingSample( int nSample, int x, int y, int nWidth, int nHeight, float fTonemapScale, RenderTargetType_t rtType /* = SFM_RTT_DEFAULT */ )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	switch ( rtType )
	{
		default:
		case SFM_RTT_DEFAULT:
			if ( nSample == 0 )				// Always start on ping-pong buffer zero
			{
				m_nCurrentPingPong = 0;
			}

			mat_force_tonemap_scale.SetValue( fTonemapScale );

			pRenderContext->PushRenderTargetAndViewport( m_AccumBuffSample, x, y, nWidth, nHeight );
			break;
		case SFM_RTT_FRONT_ND_IMAGE:
			pRenderContext->PushRenderTargetAndViewport( m_FrontNDBuffer, x, y, nWidth, nHeight );
			break;
	}
}


void CIFMTool::ComputeAmbientOcclusion( int x, int y, int nWidth, int nHeight, float fNoiseOffset, CViewSetup view, float flBias, float flStrength, float flRadius, bool bShowAmbientOcclusion, int nAOMode )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	Vector4D vEyePosZnear( view.origin.x, view.origin.y, view.origin.z, view.zNear );

	VMatrix matViewProj;
	enginetools->GetWorldToScreenMatrixForView( view, &matViewProj );

	Vector vForward, vRight, vUp;
	AngleVectors( view.angles, &vForward, &vRight, &vUp );
	vForward.NormalizeInPlace();
	Vector4D vForwardOverFar;
	vForwardOverFar.x = vForward.x / view.zFar;
	vForwardOverFar.y = vForward.y / view.zFar;
	vForwardOverFar.z = vForward.z / view.zFar;
	vForwardOverFar.w = 1.0f;
	
	// Bind the ambient occlusion material
	AmbientOcclusionParams_t aoParams = { m_FrontNDBuffer, fNoiseOffset, vEyePosZnear, vForwardOverFar, view.zFar, flBias, flStrength, flRadius, matViewProj, nAOMode - 1 };
	pRenderContext->Bind( m_AmbientOcclusionMatRef, &aoParams );

	// Render resolving quad to LDR temporary buffer
	pRenderContext->PushRenderTargetAndViewport( bShowAmbientOcclusion ? m_AccumBuffSample : m_PaddedTempTexture, x, y, nWidth, nHeight );
	DrawResolvingQuad( nWidth, nHeight, view );
	pRenderContext->PopRenderTargetAndViewport();

/*
	Hook this up if we want some smart blurring after a given AO rendering

	// Bind the ambient occlusion blur material
	AOBlurParams_t aoBlurParams = { m_FrontNDBuffer, m_PaddedTempTexture, fNoiseOffset + 0.27f }; // Offset noise from above
	pRenderContext->Bind( m_AOBlurMatRef, &aoBlurParams );

	// Render resolving quad to accumulation buffer result image
	pRenderContext->PushRenderTargetAndViewport( m_AccumBuffSample, x, y, nWidth, nHeight );
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();
*/

}

void CIFMTool::ResolveSamples( int nSample, DmeTime_t frametime, int x, int y, int nWidth, int nHeight, bool bShowUser, bool bComposeFloatFrame, bool bFeather, float flBloomScale, float flBloomWidth )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	// Bind the resolving material
	AccumParams_t accParms = { m_AccumBuffSample, m_AccumBuffPingPong[(m_nCurrentPingPong+1)%2], 1.0f / (float) (nSample + 1.0f), false };
	pRenderContext->Bind( m_FourSampleResolveMatRef, &accParms );

	// Render resolving quad to current ping-pong buffer
	pRenderContext->PushRenderTargetAndViewport( m_AccumBuffPingPong[m_nCurrentPingPong], x, y, nWidth, nHeight );
	DrawResolvingQuad( nWidth, nHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// If we want to show accumulated result to user...
	if ( bShowUser )
	{
		if ( !m_pDoc->IsRenderingPoster() )
		{
			// Downsample the HDR image into m_AccumBuffHalfSize0
			DownsampleParams_t downsampleParms = { m_AccumBuffPingPong[m_nCurrentPingPong] };							// Current resolved image
			pRenderContext->Bind( m_DownsampleMatRef, &downsampleParms );
			pRenderContext->PushRenderTargetAndViewport( m_AccumBuffHalfSize0, x, y, m_nHalfRenderWidth, m_nHalfRenderHeight );
			DrawResolvingQuad( m_nRenderWidth, m_nRenderHeight );
			pRenderContext->PopRenderTargetAndViewport();

			// Blur in X direction, into m_AccumBuffHalfSize1
			GaussParams_t blurXParms = { m_AccumBuffHalfSize0, flBloomWidth / 2.0f };		// halve the bloom width
			pRenderContext->Bind( m_BlurXMatRef, &blurXParms );
			pRenderContext->PushRenderTargetAndViewport( m_AccumBuffHalfSize1, x, y, m_nHalfRenderWidth, m_nHalfRenderHeight );
			DrawResolvingQuad( m_nHalfRenderWidth, m_nHalfRenderHeight );
			pRenderContext->PopRenderTargetAndViewport();

			// Blur in Y direction, back into m_AccumBuffHalfSize0
			GaussParams_t blurYParms = { m_AccumBuffHalfSize1, flBloomWidth / 2.0f };		// halve the bloom width
			pRenderContext->Bind( m_BlurYMatRef, &blurYParms );
			pRenderContext->PushRenderTargetAndViewport( m_AccumBuffHalfSize0, x, y, m_nHalfRenderWidth, m_nHalfRenderHeight );
			DrawResolvingQuad( m_nHalfRenderWidth, m_nHalfRenderHeight );
			pRenderContext->PopRenderTargetAndViewport();

			// From here down, we're rendering into non-guardband images

			// Combine original accumulated result with blurred image
			CombineParams_t combineParms = { m_AccumBuffPingPong[m_nCurrentPingPong], m_AccumBuffHalfSize0, flBloomScale, false };
			pRenderContext->Bind( m_CombineIntegerMatRef, &combineParms );
			pRenderContext->PushRenderTargetAndViewport( m_LayoffResult, x, y, m_nLayoffWidth, m_nLayoffHeight );
			DrawResolvingQuadInset( m_nRenderWidth, m_nRenderHeight, m_nHalfRenderWidth, m_nHalfRenderHeight, m_nGuardBandWidth, m_nGuardBandHeight, m_nHalfGuardBandWidth, m_nHalfGuardBandHeight );
			pRenderContext->PopRenderTargetAndViewport();

			//
			// TODO: get center of layoff blurred layoff buffer into blur texture
			//
		}
		else // Poster path
		{
			if ( bFeather )
			{
				// Just a blit, using the gamma curve in this material (going from float linear to LDR gamma buffer)
				CombineParams_t combineParms = { m_AccumBuffPingPong[m_nCurrentPingPong], m_AccumBuffPingPong[m_nCurrentPingPong], 0 };
				pRenderContext->Bind( m_CombineIntegerMatRef, &combineParms );

				// Blt over to other ping-pong buffer
				pRenderContext->PushRenderTargetAndViewport( m_AccumBuffPingPong[(m_nCurrentPingPong+1)%2], 0, 0, m_nRenderWidth, m_nRenderHeight );
				DrawResolvingQuad( m_nRenderWidth, m_nRenderHeight );
				pRenderContext->PopRenderTargetAndViewport();
			}
			else // traditional, non-feathering path
			{

				// Just a blit, using the gamma curve in this material (going from float linear to LDR gamma buffer)
				CombineParams_t combineParms = { m_AccumBuffPingPong[m_nCurrentPingPong], m_AccumBuffPingPong[(m_nCurrentPingPong+1)%2], 0 };
				pRenderContext->Bind( m_CombineIntegerMatRef, &combineParms );

				// Composite central subrect, of m_nRenderWidth x m_nRenderHeight image into m_nLayoffWidth x m_nLayoffHeight buffer
				pRenderContext->PushRenderTargetAndViewport( m_LayoffResult, x, y, m_nLayoffWidth, m_nLayoffHeight );
				DrawResolvingQuadInset( m_nRenderWidth, m_nRenderHeight, m_nGuardBandWidth, m_nGuardBandHeight );
				pRenderContext->PopRenderTargetAndViewport();
			}
		}
	}

	m_nCurrentPingPong = (m_nCurrentPingPong + 1) % 2;		// Flip the ping-pong buffers
}


//-----------------------------------------------------------------------------
// Called when we end rendering
//-----------------------------------------------------------------------------
void CIFMTool::EndRendering()
{
	mat_force_tonemap_scale.SetValue( 0.0f );
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PopRenderTargetAndViewport();
}

void CIFMTool::PushFinalResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PushRenderTargetAndViewport( m_LayoffResult );
}

void CIFMTool::PopFinalResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PopRenderTargetAndViewport();
}

void CIFMTool::PushLDRResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PushRenderTargetAndViewport( m_LDRResult );
}

void CIFMTool::PopLDRResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PopRenderTargetAndViewport();
}

void CIFMTool::PushPaddedTempTexture()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PushRenderTargetAndViewport( m_PaddedTempTexture );
}

void CIFMTool::PopPaddedTempTexture()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PopRenderTargetAndViewport();
}

void CIFMTool::PushHDRResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PushRenderTargetAndViewport( m_AccumBuffSample );
}

void CIFMTool::PopHDRResult()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PopRenderTargetAndViewport();
}


//-----------------------------------------------------------------------------
// Composites subrect from cached low resolution glow buffer over top of
// image in m_LayoffResult.  This is called at the end of each poster tile
// rendering to add in the appropriate glow (scaled by flBloomScale)
//-----------------------------------------------------------------------------
void CIFMTool::CompositeGlowSubrect( Rect_t effectRect, Rect_t totalRect, float flBloomScale, float flBloomWidth )
{
	float flPosterAspect = ( (float) totalRect.width ) / ( (float) totalRect.height );
	float flTileAspect   = ( (float) m_nLayoffWidth ) / ( (float) m_nLayoffHeight );
	float flPosterMinX = 0.0f, flPosterMinY = 0.0f;
	float flGlowCoordX, flGlowCoordY, flGlowWidth, flGlowHeight;

	// Compute 0..1 origin for inset into glow buffer (since it's always the render size and shape)
	if ( flPosterAspect <= flTileAspect ) // Tall poster
	{
		flPosterMinX = MAX( 0, ((m_nLayoffWidth - (m_nLayoffHeight * flPosterAspect)) / 2.0f) / m_nLayoffWidth );
	}
	else // Wide poster
	{
		flPosterMinY = MAX( 0, ((m_nLayoffHeight - (m_nLayoffWidth / flPosterAspect)) / 2.0f) / m_nLayoffHeight );
	}

	float flPosterWidth  = 1.0f - ( 2.0f * flPosterMinX );
	float flPosterHeight = 1.0f - ( 2.0f * flPosterMinY );

	// 0..1 x offset of subrect into poster rect
	flGlowCoordX = flPosterWidth * ( ( (float) effectRect.x     ) / ( (float) totalRect.width ) ) + flPosterMinX;
	flGlowWidth  = flPosterWidth * ( ( (float) m_nLayoffWidth ) / ( (float) totalRect.width ) );

	// 0..1 y offset of subrect into poster rect
	flGlowCoordY = flPosterHeight * ( ( (float) effectRect.y      ) / ( (float) totalRect.height ) ) + flPosterMinY;
	flGlowHeight = flPosterHeight * ( ( (float) m_nLayoffHeight ) / ( (float) totalRect.height ) );
/*
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	// Combine original accumulated result with blurred image back into m_AccumBuffSample
	CombineParams_t combineParms = { m_LayoffResult, m_PosterBloomCache, flBloomScale };
	pRenderContext->Bind( m_CombineIntegerMatRef, &combineParms );
	pRenderContext->PushRenderTargetAndViewport( m_AccumBuffSample, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight, flGlowCoordX, flGlowCoordY, flGlowWidth, flGlowHeight );
	pRenderContext->PopRenderTargetAndViewport();

	// Copy combined image to final layoff surface
	pRenderContext->Bind( m_ThumbnailMatRef );
	pRenderContext->PushRenderTargetAndViewport( m_LayoffResult, 0, 0, m_nLayoffWidth, m_nLayoffHeight );
	DrawResolvingQuad( m_nLayoffWidth, m_nLayoffHeight );
	pRenderContext->PopRenderTargetAndViewport();
*/
}


//-----------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed
//-----------------------------------------------------------------------------
void CIFMTool::DrawResolvingQuad( int nWidth, int nHeight )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon = 0.5f / ((float) nWidth);
	float fHeightEpsilon = 0.5f / ((float) nHeight);

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 0.0f + fHeightEpsilon );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 1.0f + fHeightEpsilon );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5f );	// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 1.0f + fHeightEpsilon );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5f );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 0.0f + fHeightEpsilon );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.End();
	pMesh->Draw();
}


//------------------------------------------------------------------------------------------------
// Draws a quad to resolve accumulation buffer samples as needed, including inset
//------------------------------------------------------------------------------------------------
void CIFMTool::DrawResolvingQuadInset( int nWidth, int nHeight, int nInsetW, int nInsetH )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon  = 0.5f / ((float) nWidth );
	float fHeightEpsilon = 0.5f / ((float) nHeight);
	float fWidthInset  = ((float) nInsetW) / ((float) nWidth );
	float fHeightInset = ((float) nInsetH) / ((float) nHeight);

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon + fWidthInset, 0.0f + fHeightEpsilon + fHeightInset );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon + fWidthInset, 1.0f + fHeightEpsilon - fHeightInset );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5f );	// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon - fWidthInset, 1.0f + fHeightEpsilon - fHeightInset );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5f );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon - fWidthInset, 0.0f + fHeightEpsilon + fHeightInset );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.End();
	pMesh->Draw();
}



//------------------------------------------------------------------------------------------------
// Draws a quad with two sets of texture coordinates
// accumulation buffer samples as needed, including inset
//
//------------------------------------------------------------------------------------------------
void CIFMTool::DrawResolvingQuadInset( int nWidth0, int nHeight0, int nWidth1, int nHeight1, int nInsetW0, int nInsetH0, int nInsetW1, int nInsetH1 )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon0  = 0.5f / ( (float) nWidth0  );
	float fHeightEpsilon0 = 0.5f / ( (float) nHeight0 );
	float fWidthEpsilon1  = 0.5f / ( (float) nWidth1  );
	float fHeightEpsilon1 = 0.5f / ( (float) nHeight1 );

	float fWidthInset0  = ( (float) nInsetW0 ) / ((float) nWidth0  );
	float fHeightInset0 = ( (float) nInsetH0 ) / ((float) nHeight0 );
	float fWidthInset1  = ( (float) nInsetW1 ) / ((float) nWidth1  );
	float fHeightInset1 = ( (float) nInsetH1 ) / ((float) nHeight1 );


	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon0 + fWidthInset0, 0.0f + fHeightEpsilon0 + fHeightInset0 );
	meshBuilder.TexCoord2f( 1, 0.0f + fWidthEpsilon1 + fWidthInset1, 0.0f + fHeightEpsilon1 + fHeightInset1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon0 + fWidthInset0, 1.0f + fHeightEpsilon0 - fHeightInset0 );
	meshBuilder.TexCoord2f( 1, 0.0f + fWidthEpsilon1 + fWidthInset1, 1.0f + fHeightEpsilon1 - fHeightInset1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5f );	// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon0 - fWidthInset0, 1.0f + fHeightEpsilon0 - fHeightInset0 );
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon1 - fWidthInset1, 1.0f + fHeightEpsilon1 - fHeightInset1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5f );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon0 - fWidthInset0, 0.0f + fHeightEpsilon0 + fHeightInset0 );
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon1 - fWidthInset1, 0.0f + fHeightEpsilon1 + fHeightInset1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 1>();

	meshBuilder.End();
	pMesh->Draw();
}


//------------------------------------------------------------------------------------------------
// Draws a quad with two sets of texture coordinates:
//  tex coord 0 spans the texture of nWidth0 x nHeight0 with 1:1 texel to pixel mapping
//  tex coord 1 is already in 0..1 range and specifies subrect completely (origin and dimensions)
//------------------------------------------------------------------------------------------------
void CIFMTool::DrawResolvingQuad( int nWidth0, int nHeight0, float fX1, float fY1, float fWidth1, float fHeight1 )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon0  = 0.5f / ((float) nWidth0 );
	float fHeightEpsilon0 = 0.5f / ((float) nHeight0);

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon0, 0.0f + fHeightEpsilon0 );
	meshBuilder.TexCoord2f( 1, fX1, fY1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon0, 1.0f + fHeightEpsilon0 );
	meshBuilder.TexCoord2f( 1, fX1, fY1 + fHeight1);
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5f );	// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon0, 1.0f + fHeightEpsilon0 );
	meshBuilder.TexCoord2f( 1, fX1 + fWidth1, fY1 + fHeight1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5f );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon0, 0.0f + fHeightEpsilon0 );
	meshBuilder.TexCoord2f( 1, fX1 + fWidth1, fY1 );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
// Draws a quad to resolve kick off ambient occlusion processing
//-----------------------------------------------------------------------------
void CIFMTool::DrawResolvingQuad( int nWidth, int nHeight, CViewSetup view )
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;

	// Epsilons for 1:1 texel to pixel mapping
	float fWidthEpsilon  = 0.5f / ((float) nWidth);
	float fHeightEpsilon = 0.5f / ((float) nHeight);

	float flFovX = view.fov;
	float flFovY = CalcFovY( flFovX, view.m_flAspectRatio );

	// Far plane quad
	Vector vForward, vRight, vUp;
	AngleVectors( view.angles, &vForward, &vRight, &vUp );
	vForward *= view.zFar;
	vRight *= view.zFar * tan( DEG2RAD( 0.5f * flFovX ) );
	vUp *= view.zFar * tan( DEG2RAD( 0.5f * flFovY ) );
	Vector vFarUpperLeft  = vForward + vUp - vRight;
	Vector vFarLowerLeft  = vForward - vUp - vRight;
	Vector vFarUpperRight = vForward + vUp + vRight;
	Vector vFarLowerRight = vForward - vUp + vRight;

	Vector vSubrectFarUpperLeft  = vFarUpperLeft;
	Vector vSubrectFarLowerLeft  = vFarLowerLeft;
	Vector vSubrectFarUpperRight = vFarUpperRight;
	Vector vSubrectFarLowerRight = vFarLowerRight;

	// Handle off-center subrect projections, as in poster rendering
	// This is just a pair of trilerps on the far plane in order to pull in the far
	// corners of the frustum according to the subrect specified by the offcenter projection
	if ( view.m_bOffCenter )
	{
		// Pull vectors in from the left/right according to subrect
		vSubrectFarUpperLeft  = vFarUpperLeft * ( 1.0f - view.m_flOffCenterLeft ) + vFarUpperRight * view.m_flOffCenterLeft;
		vSubrectFarUpperRight = vFarUpperLeft * ( 1.0f - view.m_flOffCenterRight ) + vFarUpperRight * view.m_flOffCenterRight;
		vSubrectFarLowerLeft  = vFarLowerLeft * ( 1.0f - view.m_flOffCenterLeft ) + vFarLowerRight * view.m_flOffCenterLeft;
		vSubrectFarLowerRight = vFarLowerLeft * ( 1.0f - view.m_flOffCenterRight ) + vFarLowerRight * view.m_flOffCenterRight;

		// Pull vectors in from the top/bottom according to subrect
		Vector vTempSubrectFarUpperLeft = vSubrectFarUpperLeft;
		vSubrectFarUpperLeft  = vSubrectFarUpperLeft * view.m_flOffCenterTop + vSubrectFarLowerLeft * ( 1.0f - view.m_flOffCenterTop );
		Vector vTempSubrectFarUpperRight = vSubrectFarUpperRight;
		vSubrectFarUpperRight = vSubrectFarUpperRight * view.m_flOffCenterTop + vSubrectFarLowerRight * ( 1.0f - view.m_flOffCenterTop );

		vSubrectFarLowerLeft  = vSubrectFarLowerLeft  * ( 1.0f - view.m_flOffCenterBottom ) + vTempSubrectFarUpperLeft  * view.m_flOffCenterBottom;
		vSubrectFarLowerRight = vSubrectFarLowerRight * ( 1.0f - view.m_flOffCenterBottom ) + vTempSubrectFarUpperRight * view.m_flOffCenterBottom;
	}						  

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	meshBuilder.Position3f( -1.0f, 1.0f, 0.5f );	// Upper left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 0.0f + fHeightEpsilon );
	meshBuilder.TexCoord3fv( 1, vSubrectFarUpperLeft.Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( -1.0f,  -1.0f, 0.5f );	// Lower left
	meshBuilder.TexCoord2f( 0, 0.0f + fWidthEpsilon, 1.0f + fHeightEpsilon );
	meshBuilder.TexCoord3fv( 1, vSubrectFarLowerLeft.Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( 1.0f, -1.0f, 0.5f );	// Lower right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 1.0f + fHeightEpsilon );
	meshBuilder.TexCoord3fv( 1, vSubrectFarLowerRight.Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.Position3f( 1.0f, 1.0f, 0.5f );		// Upper right
	meshBuilder.TexCoord2f( 0, 1.0f + fWidthEpsilon, 0.0f + fHeightEpsilon );
	meshBuilder.TexCoord3fv( 1, vSubrectFarUpperRight.Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 2>();

	meshBuilder.End();
	pMesh->Draw();
}



//-----------------------------------------------------------------------------
// Material used to preview the engine
//-----------------------------------------------------------------------------
IMaterial *CIFMTool::GetPreviewMaterial()
{
	return m_BltMatRef;
}

IMaterial *CIFMTool::GetThumbnailMaterial()
{
	return m_ThumbnailMatRef;
}

ITexture *CIFMTool::GetTempTexture()
{
	return m_TempTexture;
}

ITexture *CIFMTool::GetBlurTexture()
{
	return m_BlurTexture;
}

ITexture *CIFMTool::GetPaddedTempTexture()
{
	return m_PaddedTempTexture;
}

ITexture *CIFMTool::GetLDRResultTexture()
{
	return m_LayoffResult;
}

ITexture *CIFMTool::GetAccumSampleTexture()
{
	return m_AccumBuffSample;
}

void CIFMTool::GetPreviewSize( int *w, int *h )	const
{
	*w = m_nRenderWidth;
	*h = m_nRenderHeight;
}

void CIFMTool::GetLayoffSize( int *w, int *h )	const
{
	*w = m_nLayoffWidth;
	*h = m_nLayoffHeight;
}

void CIFMTool::GetGuardbandSize( int *w, int *h )	const
{
	*w = m_nGuardBandWidth;
	*h = m_nGuardBandHeight;
}

bool CIFMTool::IsEngineWindowVisible()
{
	return IsVisible();
}

HDRType_t CIFMTool::GetHDRMode()
{
	return m_HDRMode;
}


//-----------------------------------------------------------------------------
// Returns the root tool panel
//-----------------------------------------------------------------------------
vgui::Panel *CIFMTool::GetRootPanel()
{
	return this;
}


//-----------------------------------------------------------------------------
// This is necessary because it's implemented in the base class + also is in IMovieMaker
//-----------------------------------------------------------------------------
void CIFMTool::SetDirty( bool dirty )
{
	UpdateTitle( dirty );
	if( dirty )
	{
		CComicBookController::SharedController()->OnMovieMakerGotDirty( );
	}
}

void CIFMTool::OnShowHelp()
{
	wchar_t *url = g_pVGuiLocalize->Find( "#help_url" );
	if ( url && url[ 0 ] != L'\0' )
	{
		char ansi[ 512 ];
		g_pVGuiLocalize->ConvertUnicodeToANSI( url, ansi, sizeof( ansi ) );
		system()->ShellExecute( "open", ansi );
	}
}

void CIFMTool::ShowTools( bool state )
{
	int c = ToolWindow::GetToolWindowCount();
	for ( int i = c - 1; i >= 0 ; --i )
	{
		ToolWindow *tool = ToolWindow::GetToolWindow( i );
		if ( tool )
		{
			tool->SetVisible( state );
		}
	}
}

void CIFMTool::DestroyToolContainers( bool destroyTools )
{
	int c = ToolWindow::GetToolWindowCount();
	for ( int i = c - 1; i >= 0 ; --i )
	{
		ToolWindow *kill = ToolWindow::GetToolWindow( i );
		delete kill;
	}

	if ( !destroyTools )
		return;

	UnregisterAllToolWindows();
	if ( m_hStoryboard.Get() )
	{
		windowposmgr->UnregisterPanel( m_hStoryboard.Get() );
		delete m_hStoryboard.Get();
		m_hStoryboard = NULL;
	}
	if ( m_hTimeline.Get() )
	{
		windowposmgr->UnregisterPanel( m_hTimeline.Get() );
		delete m_hTimeline.Get();
		m_hTimeline = NULL;
	}
	if ( m_hViewport.Get() )
	{
		windowposmgr->UnregisterPanel( m_hViewport.Get() );
		delete m_hViewport.Get();
		m_hViewport = NULL;
	}
	if ( m_hFullscreenViewport.Get() )
	{
		windowposmgr->UnregisterPanel( m_hFullscreenViewport.Get() );
		delete m_hFullscreenViewport.Get();
		m_hFullscreenViewport = NULL;
	}
	if ( m_hBrowser.Get() )
	{
		windowposmgr->UnregisterPanel( m_hBrowser.Get() );
		delete m_hBrowser.Get();
		m_hBrowser = NULL;
	}
	if ( m_hProperties.Get() )
	{
		windowposmgr->UnregisterPanel( m_hProperties.Get() );
		delete m_hProperties.Get();
		m_hProperties = NULL;
	}
	if ( m_hFileManager.Get() )
	{
		windowposmgr->UnregisterPanel( m_hFileManager.Get() );
		delete m_hFileManager.Get();
		m_hFileManager = NULL;
	}
	if ( m_hConsole.Get() )
	{
		windowposmgr->UnregisterPanel( m_hConsole.Get() );
		delete m_hConsole.Get();
		m_hConsole = NULL;
	}
	if ( m_hScriptEditor.Get () )
	{
		windowposmgr->UnregisterPanel( m_hScriptEditor.Get() );
		delete m_hScriptEditor.Get();
		m_hScriptEditor = NULL;
	}
	if ( m_hAnimationSetEditor.Get() )
	{
		windowposmgr->UnregisterPanel( m_hAnimationSetEditor.Get() );
		delete m_hAnimationSetEditor.Get();
		m_hAnimationSetEditor = NULL;
	}
	if ( m_hInfoPage.Get() )
	{
		windowposmgr->UnregisterPanel( m_hInfoPage.Get() );
		delete m_hInfoPage.Get();
		m_hInfoPage = NULL;
	}

	CComicBookController::SharedController()->DestroyPages();
}

void CIFMTool::OnOptions()
{
	if ( !m_pDoc )
		return;

	if ( !m_pDoc->GetRootObject() )
		return;

	ShowElementInProperties( m_pDoc->GetRootObject() );
}

//-----------------------------------------------------------------------------
// Inherited from INotifyUI
//-----------------------------------------------------------------------------
void CIFMTool::NotifyDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags )
{
	if ( m_pDoc )
	{
		m_pDoc->OnDataChanged( pReason, nNotifySource, nNotifyFlags );
	}
}

bool CIFMTool::GetBoolChoiceList( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, const char *pChoiceStrings[2] )
{
	if ( m_pDoc )
		return m_pDoc->GetBoolChoiceList( pChoiceListType, pElement, pAttributeName, bArrayElement, pChoiceStrings );

	return false;
}

bool CIFMTool::GetIntChoiceList( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, IntChoiceList_t &list )
{
	if ( m_pDoc )
		return m_pDoc->GetIntChoiceList( pChoiceListType, pElement, pAttributeName, bArrayElement, list );

	return false;
}

bool CIFMTool::GetStringChoiceList( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, StringChoiceList_t &list )
{
	if ( m_pDoc )
		return m_pDoc->GetStringChoiceList( pChoiceListType, pElement, pAttributeName, bArrayElement, list );

	return false;
}

bool CIFMTool::GetElementChoiceList( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, ElementChoiceList_t &list )
{
	if ( m_pDoc )
		return m_pDoc->GetElementChoiceList( pChoiceListType, pElement, pAttributeName, bArrayElement, list );

	return false;
}

const char *CIFMTool::GetElementChoiceString( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, CDmElement *pValue )
{
	if ( m_pDoc )
		return m_pDoc->GetElementChoiceString( pChoiceListType, pElement, pAttributeName, bArrayElement, pValue );

	return NULL;
}


//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
void CIFMTool::ShowElementInProperties( CDmElement *element, bool bringToFront )
{
	m_hProperties->SetDmeElement( element );

	PropertySheet *ps = dynamic_cast< PropertySheet * >( m_hProperties->GetParent() );
	if ( !ps )
	{
		SFMToolManager::SFMToolInfo_t *pInfo = g_ToolMgr.FindSFMToolByPanel( m_hProperties );
		if ( pInfo )
		{
			m_ToolWindowFactory.InstanceToolWindow( GetClientArea(), true, pInfo->m_hToolInstance, pInfo->m_ToolName, pInfo->m_bContextMenu );
		}
		else
		{
			Assert( !"Element properties tool missing!!!" );
		}
	}
	else if ( bringToFront )
	{
		ps->SetActivePage( m_hProperties );
	}
}

CClipBrowserPage *CIFMTool::GetClipBrowser()
{
	return m_hBrowser;
}

CClipEditorStoryboardPage *CIFMTool::GetStoryboardPage()
{
	return m_hStoryboard;
}

CClipEditorTimelinePage *CIFMTool::GetTimelinePage()
{
	return m_hTimeline;
}

const CClipEditorTimelinePage *CIFMTool::GetTimelinePage() const
{
	return const_cast< vgui::DHANDLE<CClipEditorTimelinePage> & > ( m_hTimeline ).Get();
}

CDmeTimeSelection *CIFMTool::GetTimeSelection()
{
	return GetSettingsElement< CDmeTimeSelection >( "timeSelection" );
}

const CDmeTimeSelection *CIFMTool::GetTimeSelection() const
{
	return GetSettingsElement< CDmeTimeSelection >( "timeSelection" );
}

CGraphEditor *CIFMTool::GetGraphEditor() 
{
	CClipEditorTimelinePage *pTimelinePage = m_hTimeline;
	if ( pTimelinePage )
	{
		return pTimelinePage->GetGraphEditor();
	}

	return NULL;
}

CDmeGraphEditorState *CIFMTool::GetGraphEditorState() 
{
	return GetSettingsElement< CDmeGraphEditorState >( "graphEditorState" );
}

CAnimationSetEditor *CIFMTool::GetAnimationSetEditor()
{
	return m_hAnimationSetEditor;
}

CAnimationSetControl *CIFMTool::GetAnimationSetController()
{
	return m_pAnimationSetController;
}

CToolViewportPage *CIFMTool::GetViewport()
{
	return m_hViewport;
}

CDmePanel *CIFMTool::GetProperties()
{
	return m_hProperties;
}

CFileListManager *CIFMTool::GetFileManager()
{
	return m_hFileManager;
}

CConsolePage *CIFMTool::GetConsole()
{
	return m_hConsole;
}

CScriptEditorPage *CIFMTool::GetScriptEditor()
{
	return m_hScriptEditor;
}

CInfoPage *CIFMTool::GetInfoPage()
{
	return m_hInfoPage;
}

//-----------------------------------------------------------------------------
// Methods related to the clip action menu
//-----------------------------------------------------------------------------
void CIFMTool::OnShowInProperties( KeyValues *params )
{
	ShowElementInProperties( GetElementKeyValue< CDmElement >( params, "element" ) );
}

void CIFMTool::OnColorPickerPicked( KeyValues *params )
{
	KeyValues *pContext = params->FindKey( "context" );
	Assert( pContext );
	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );

	Color clr = params->GetColor( "color" );
	m_pDoc->SetClipColor( clr, selected.Count(), selected.Base() );
}

void CIFMTool::OnSetClipColor( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	if ( selected.Count() > 0 )
	{
		CColorPickerFrame *pColorPicker = new CColorPickerFrame( GetClientArea(), "Choose Clip Color" );
		pColorPicker->AddActionSignalTarget( this );
		Color c = selected[0]->GetClipColor();
		if ( c.a() == 0 )
		{
			c[3] = 255;
		}		  
		pColorPicker->DoModal( c, new KeyValues( "context", "selectionType", selectionType ) );
	}
}


//-----------------------------------------------------------------------------
// Rebuilds clip thumbnails
//-----------------------------------------------------------------------------
void CIFMTool::OnRebuildBitmaps()
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );

	int c = selected.Count();
	for ( int i = 0; i < c; ++i )
	{
		m_pDoc->InvalidateClipBitmap( selected[ i ] );
	}
}


//-----------------------------------------------------------------------------
// Called by the change camera dialog message when it's time to change the camera
//-----------------------------------------------------------------------------
void CIFMTool::OnChangeCamera( KeyValues *params )
{
	KeyValues *pContext = params->FindKey( "context" );
	if( !pContext )
		return;

	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	if ( selected.Count() != 1 )
		return;

	CDmeCamera *pCamera = GetElementKeyValue< CDmeCamera >( params, "dme" );
	if ( pCamera )
	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Change Camera", "Change Camera" );
		m_pDoc->SetCameraOnClip( selected[ 0 ], pCamera );
		guard.Release();
	}
}


//-----------------------------------------------------------------------------
// Pops up a dialog to change the camera
//-----------------------------------------------------------------------------
void CIFMTool::OnChangeCameraDialog( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	CDmePickerFrame *pDmePickerDialog = new CDmePickerFrame( GetClientArea(), "Select camera to associate with clip" );
	pDmePickerDialog->AddActionSignalTarget( this );

	CUtlVector< DmePickerInfo_t > vec;
	for ( int i = 0; i < m_pDoc->GetCameraBin().Count(); i++ )
	{
		int j = vec.AddToTail();
		vec[j].m_hElement = m_pDoc->GetCameraBin()[i];
		vec[j].m_pChoiceString = NULL;
	}

	pDmePickerDialog->DoModal( vec, new KeyValues( "context", "selectionType", selectionType ) );
}

//-----------------------------------------------------------------------------
// Purpose: Utility dialog base class - just has context kv and ok/cancel buttons
//-----------------------------------------------------------------------------
class TimeScaleInputDialog : public BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( TimeScaleInputDialog, BaseInputDialog );

public:
	TimeScaleInputDialog( vgui::Panel *parent, const char *title, bool bAllowStartTimeChange, float defaultScale = 1.0f ) :
		BaseInputDialog( parent, title ), m_bAllowStartTimeChange( bAllowStartTimeChange )
	{
		m_pScalePrompt = new vgui::Label( this, "scalePrompt", "scale:" );
		m_pScaleInput  = new vgui::TextEntry( this, "scaleText" );
		char text[ 32 ];
		V_snprintf( text, sizeof( text ), "%f", defaultScale );
		m_pScaleInput->SetText( text );
		m_pScaleInput->SelectAllText( true );
		m_pScaleInput->RequestFocus();

		m_pCenterPrompt     = new vgui::Label( this, "centerPrompt", "scale center:" );
		m_pCenterInButton   = new vgui::RadioButton( this, "centerInButton",   "start" );
		m_pCenterInButton->SetSelected( true );
		m_pCenterOutButton  = new vgui::RadioButton( this, "centerOutButton",  "end" );
		m_pCenterHeadButton = new vgui::RadioButton( this, "centerHeadButton", "head" );

		m_pChangeDurationButton = new vgui::CheckButton( this, "changeDurationToggle", "change duration" );

		SetSize( 240, 200 );
	}
	~TimeScaleInputDialog() {}

	virtual void OnThink()
	{
		if ( !m_bAllowStartTimeChange )
		{
			bool bChangeDuration = m_pChangeDurationButton->IsSelected();
			if ( bChangeDuration )
			{
				m_pCenterInButton->SetSelected( true );
			}
			m_pCenterInButton  ->SetEnabled( !bChangeDuration );
			m_pCenterOutButton ->SetEnabled( !bChangeDuration );
			m_pCenterHeadButton->SetEnabled( !bChangeDuration );
		}
	}

protected:
	virtual void PerformLayout( int x, int y, int w, int h )
	{
		m_pScalePrompt->SetBounds( x, y, 100, 24 );
		m_pScaleInput->SetBounds( x + 110, y, w - 110, 24 );

		m_pCenterPrompt->SetBounds( x, y + 30, 100, 24 );
		m_pCenterInButton->SetBounds( x + 110, y + 30, w - 110, 24 );
		m_pCenterOutButton->SetBounds( x + 110, y + 50, w - 110, 24 );
		m_pCenterHeadButton->SetBounds( x + 110, y + 70, w - 110, 24 );

		m_pChangeDurationButton->SetBounds( x, y + 100, w, 24 );
	}
	virtual void WriteDataToKeyValues( KeyValues *pKV, bool bOk )
	{
		if ( !bOk )
			return;

		pKV->SetFloat( "timeScale", m_pScaleInput->GetValueAsFloat() );
		pKV->SetInt( "scaleCenterIn",   m_pCenterInButton->IsSelected() );
		pKV->SetInt( "scaleCenterOut",  m_pCenterOutButton->IsSelected() );
		pKV->SetInt( "scaleCenterHead", m_pCenterHeadButton->IsSelected() );
		pKV->SetInt( "changeDuration",  m_pChangeDurationButton->IsSelected() );
	}

private:
	bool				m_bAllowStartTimeChange;
	vgui::Label			*m_pScalePrompt;
	vgui::TextEntry		*m_pScaleInput;
	vgui::Label			*m_pCenterPrompt;
	vgui::RadioButton	*m_pCenterInButton;
	vgui::RadioButton	*m_pCenterOutButton;
	vgui::RadioButton	*m_pCenterHeadButton;
	vgui::CheckButton	*m_pChangeDurationButton;
};


//-----------------------------------------------------------------------------
// Pops up a dialog to change the clip's time scale
//-----------------------------------------------------------------------------
void CIFMTool::OnSetTimeScaleDialog( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	float scale = selected[ 0 ]->GetTimeScale();
	bool bAllowStartTimeChange = !selected[ 0 ]->IsA< CDmeFilmClip >();

	for ( int i = 1; i < nCount; ++i )
	{
		if ( scale != selected[ i ]->GetTimeScale() )
		{
			scale = -FLT_MAX;
		}
		if ( selected[ i ]->IsA< CDmeFilmClip >() )
		{
			bAllowStartTimeChange = false;
		}
	}

	char buf[ 256 ];
	Q_snprintf( buf, sizeof(buf), "Edit Time Scale (%d clips)", nCount );
	TimeScaleInputDialog *pDialog = new TimeScaleInputDialog( this, buf, bAllowStartTimeChange, scale );

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_TIME_SCALE );
	pDialog->DoModal( pContextKeyValues );
}

//-----------------------------------------------------------------------------
// Called when a sound is selected
//-----------------------------------------------------------------------------
void CIFMTool::OnSoundSelected( KeyValues *params )
{
	KeyValues *pContext = params->FindKey( "context" );
	Assert( pContext );
	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Change Sound", "Change Sound" );

	const char *pSoundName = params->GetString( "wav" );
	const char *pGameSoundName = NULL;
	bool bIsGameSound = ( pSoundName == NULL );
	CSoundParameters soundParams;
	if ( bIsGameSound )
	{
		pGameSoundName = params->GetString( "gamesound" );
		if ( !g_pSoundEmitterSystem->GetParametersForSound( pGameSoundName, soundParams, GENDER_NONE ) )
		{
			pSoundName = soundParams.soundname;
		}
	}

	for ( int i = 0; i < nCount; ++i )
	{
		CDmeSound* pSound = selected[i]->m_Sound;
		pSound->m_SoundName = pSoundName;
		pSound->m_GameSoundName = pGameSoundName;
		selected[i]->SetName( pGameSoundName ? pGameSoundName : pSoundName );

		if ( pGameSoundName && pSoundName )
		{
			CDmeGameSound *pGameSound = CastElement< CDmeGameSound >( pSound );
			pGameSound->m_Volume = soundParams.volume;
			pGameSound->m_Level = soundParams.soundlevel;
			pGameSound->m_Pitch = soundParams.pitch;
		}
	}
}

	
//-----------------------------------------------------------------------------
// Pops up a dialog to change the volume
//-----------------------------------------------------------------------------
void CIFMTool::OnSetVolumeSelectedClips( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	float flVolume = -1.0f;

	// Start with the current sound volume
	// If the sounds have different volumes, use 1.0
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( selected[i] );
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
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_VOLUME );
	pVolumeInput->DoModal( pContextKeyValues );
}

class CExtractPhonemesDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CExtractPhonemesDialog, vgui::Frame );
public:
	CExtractPhonemesDialog( Panel *parent, CUtlVector< CDmeSoundClip * >& clips );

private:

	virtual void OnThink();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void	PopulateControls();

	bool	CanReapply();
	bool	CanExtract();

	// Returns animation set sliders
	CDmeFilmClip *GetAnimationSetActiveShot();

	// Builds the list of visible controls in the animation set contributing to facial animation
	bool BuildFacialControlList( bool bVisibleOnly, CUtlVector< LogPreview_t* > &list );

	MESSAGE_FUNC( OnCancel, "Cancel" );
	MESSAGE_FUNC( OnExtract, "Extract" );
	MESSAGE_FUNC( OnReApply, "ReApply" );
	MESSAGE_FUNC( OnPlay, "Play" );

	MESSAGE_FUNC( OnTextChanged, "TextChanged" );
	MESSAGE_FUNC( OnItemSelected, "ItemSelected" );

	struct ClipInfo_t 
	{
		CDmeHandle< CDmeSoundClip > m_Clip;
		CDmeHandle< CDmeGameSound > m_hSound;
		CDmeHandle< CDmElement >	m_hSettings;

		char const *GetText( char *buffer, size_t bufsize ) const;
		void SetText( char const *pszText );
	};

	CUtlVector< ClipInfo_t >	m_Sounds;
	vgui::ListPanel				*m_pWaves;

	vgui::Button				*m_pExtractButton;
	vgui::Button				*m_pReApplyButton;
	vgui::Button				*m_pCancelButton;
	vgui::Button				*m_pPlay;

	vgui::TextEntry				*m_pSentenceText;
	vgui::TextEntry				*m_pSampleRate;
	vgui::TextEntry				*m_pFilterSize;

	vgui::CheckButton			*m_pUseWavePhonemes;
	vgui::CheckButton			*m_pIgnoreAnimationSetControlVisibility;
	vgui::CheckButton			*m_pCreateBookmarks;

	vgui::ComboBox				*m_pWipe;
	vgui::ComboBox				*m_pFilterType;
};

char const *CExtractPhonemesDialog::ClipInfo_t::GetText( char *buffer, size_t bufsize ) const
{
	if ( !m_hSettings.Get() )
	{
		buffer[ 0 ] = 0;
	}
	else
	{
		m_hSettings->GetValueAsString( "text", buffer, bufsize );
	}
	return buffer;
}

void CExtractPhonemesDialog::ClipInfo_t::SetText( char const *pszText )
{
	if ( !m_hSettings.Get() )
	{
		return;
	}
	m_hSettings->AddAttribute( "text", AT_STRING );
	m_hSettings->SetValueFromString( "text", pszText );
}

class EnumInfo_t
{
public:
	int			m_EnumValue;
	char const *m_pszLabel;
};

static EnumInfo_t g_WipeTypes[] =
{
	{ EXTRACT_WIPE_RANGE,	"#SFM_Extraction_ZeroRange"  },	// Wipe logs from start of first selected clip to end of last selected clip
	{ EXTRACT_WIPE_CLIP,	"#SFM_Extraction_ZeroClip"   },	// Wipe all log entries (for facial controls) over entire clip
	{ EXTRACT_WIPE_SOUNDS,	"#SFM_Extraction_ZeroSounds" },	// Leave logs untouched, except underneath each selected .wav file
};

static EnumInfo_t g_FilterTypes[] =
{
	{ EXTRACT_FILTER_HOLD,			"#SFM_Filter_Hold"			}, // hold for phoneme duration
	{ EXTRACT_FILTER_LINEAR,		"#SFM_Filter_Linear"		}, // linearly blend from phoneme start to next phoneme
	{ EXTRACT_FILTER_FIXED_WIDTH,	"#SFM_Filter_Fixed_Width"	}, // hold and linearly falloff before and after
};

CExtractPhonemesDialog::CExtractPhonemesDialog( Panel *parent, CUtlVector< CDmeSoundClip * >& clips ) :
	BaseClass( parent, "ExtractPhonemesDialog" )
{
	for ( int i = 0 ; i < clips.Count(); ++i )
	{
		ClipInfo_t ci;
		ci.m_Clip = clips[ i ];
		ci.m_hSound = CastElement< CDmeGameSound >( clips[ i ]->m_Sound );
		ci.m_hSettings = ci.m_hSound->FindOrAddPhonemeExtractionSettings();
		m_Sounds.AddToTail( ci );
	}

	SetSizeable( false );
	SetCloseButtonVisible( true );
	SetMinimumSize( 600, 350 );

	m_pWipe = new ComboBox( this, "Wipe", 3, false );
	for ( int i = 0; i < NUM_EXTRACT_WIPE_TYPES; ++i )
	{
		Assert( g_WipeTypes[ i ].m_EnumValue == i );
		m_pWipe->AddItem( g_WipeTypes[ i ].m_pszLabel, NULL );
	}

	m_pFilterType = new ComboBox( this, "FilterType", 3, false );
	for ( int i = 0; i < NUM_EXTRACT_FILTER_TYPES; ++i )
	{
		Assert( g_FilterTypes[ i ].m_EnumValue == i );
		m_pFilterType->AddItem( g_FilterTypes[ i ].m_pszLabel, NULL );
	}

	m_pWaves = new ListPanel( this, "Waves" );
	m_pWaves->AddActionSignalTarget( this );
	m_pWaves->AddColumnHeader( 0, "text", "Text", 250 );
	m_pWaves->AddColumnHeader( 1, "wav", "Wav", 250 );

	m_pExtractButton = new Button( this, "Extract", "#extract_button", this );
	m_pExtractButton->SetCommand( new KeyValues( "Extract" ) );
	m_pExtractButton->SetEnabled( false );
	m_pReApplyButton = new Button( this, "Reapply", "#reapply_button", this );
	m_pReApplyButton->SetCommand( new KeyValues( "ReApply" ) );
	m_pReApplyButton->SetEnabled( false );
	m_pCancelButton = new Button( this, "Cancel", "#vgui_Cancel", this );
	m_pCancelButton->SetCommand( new KeyValues( "Cancel" ) );
	m_pPlay = new Button( this, "Play", "#sfm_play", this );
	m_pPlay->SetCommand( new KeyValues( "Play" ) );

	m_pSentenceText = new TextEntry( this, "SentenceText" );
	m_pSampleRate = new TextEntry( this, "SampleRate" );
	m_pFilterSize = new TextEntry( this, "FilterSize" );

	m_pUseWavePhonemes = new CheckButton( this, "UseWave", "#SFM_UseWaveFilePhonemes" );
	m_pIgnoreAnimationSetControlVisibility = new CheckButton( this, "IgnoreVisibility", "#SFM_IgnoreAnimationSetVisibility" );
	m_pCreateBookmarks = new CheckButton( this, "CreateBookmarks", "#SFM_CreateBookmarks" );

	LoadControlSettings( "resource/SFMExtractPhonemesDialog.res" );

	m_pSampleRate->SetText( "20" );
	m_pFilterSize->SetText( "0.08" );

	SetTitle( "#SFM_Extract_Phonemes_Title", false );

	PopulateControls();
	MoveToCenterOfScreen();

	m_pSentenceText->SelectAllOnFocusAlways( true );
	m_pWipe->ActivateItem( EXTRACT_WIPE_RANGE );
	m_pFilterType->ActivateItem( EXTRACT_FILTER_FIXED_WIDTH );

	if ( !CanReapply() )
	{
		if ( !CanExtract() )
		{
			m_pSentenceText->RequestFocus();
		}
		else
		{
			m_pExtractButton->RequestFocus();
		}
	}
	else
	{
		m_pReApplyButton->RequestFocus();
	}
}

void CExtractPhonemesDialog::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
}

void CExtractPhonemesDialog::OnTextChanged()
{
	int item = m_pWaves->GetSelectedItem( 0 );
	if ( item == -1 )
		return;

	char scratch[ 2048 ];
	m_pSentenceText->GetText( scratch, sizeof( scratch ) );

	ClipInfo_t& ci = m_Sounds[ item ];
	ci.SetText( scratch );
	KeyValues *kv = m_pWaves->GetItem( item );
	if ( kv )
	{
		kv->SetString( "text", scratch );
	}
}

void CExtractPhonemesDialog::OnItemSelected()
{
	int item = m_pWaves->GetSelectedItem( 0 );
	if ( item == -1 )
	{
		m_pSentenceText->SetEnabled( false );
		return;
	}

	char scratch[ 2048 ];
	ClipInfo_t& ci = m_Sounds[ item ];
	m_pSentenceText->SetEnabled( true );
	m_pSentenceText->SetText( ci.GetText( scratch, sizeof( scratch ) ) );
}

void CExtractPhonemesDialog::PopulateControls()
{
	int nSoundCount = m_Sounds.Count();
	m_pUseWavePhonemes->SetSelected( false );
	m_pUseWavePhonemes->SetEnabled( false );
	m_pWipe->SetVisible( nSoundCount > 1 );

	char scratch[ 2048 ];
	for ( int i = 0; i < nSoundCount; ++i )
	{
		ClipInfo_t& ci = m_Sounds[ i ];
		if ( !ci.m_hSettings.Get() )
			continue; 

		KeyValues *item = new KeyValues( "item" );
		item->SetString( "text", ci.GetText( scratch, sizeof( scratch ) ) );
		item->SetString( "wav", ci.m_hSound->m_SoundName );

		m_pUseWavePhonemes->SetEnabled( true );
		
		if ( Q_strlen( scratch ) <= 0 )
		{
			// See if there is wave data instead
			CSentence sentence;
			if ( sfm_phonemeextractor->GetSentence( ci.m_hSound, sentence ) )
			{
				// If nothing typed in, use what's in the .wav
				ci.SetText( sentence.GetText() );
			}
		}

		m_pWaves->AddItem( item, 0, false, false );
	}

	// Select first item
	if ( nSoundCount > 0 )
	{
		m_pWaves->SetSingleSelectedItem( 0 );
	}
}

void CExtractPhonemesDialog::OnThink()
{
	BaseClass::OnThink();

	m_pExtractButton->SetEnabled( CanExtract() );
	m_pReApplyButton->SetEnabled( CanReapply () );

	SFMPhonemeFilterType_t filterType = ( SFMPhonemeFilterType_t )m_pFilterType->GetActiveItem();
	bool bShowFilterParams = filterType == EXTRACT_FILTER_FIXED_WIDTH;
	m_pSampleRate->SetEnabled( bShowFilterParams );
	m_pFilterSize->SetEnabled( bShowFilterParams );
}

bool CExtractPhonemesDialog::CanExtract()
{
	return true;	// Always allow phonemes extraction even if the text field is empty

	bool bEnableExtract = true;

	char scratch[ 2048 ];
	// Show extract button if the sentence text length is non-zero
	for ( int i = 0; i < m_Sounds.Count(); ++i )
	{
		ClipInfo_t& ci = m_Sounds[ i ];
		if ( !ci.m_hSettings.Get() )
			continue; 
		ci.GetText( scratch, sizeof( scratch ) );
		if ( Q_strlen( scratch ) <= 0 )
		{
			bEnableExtract = false;
			break;
		}
	}

	return bEnableExtract;
}

void CExtractPhonemesDialog::OnCancel()
{
	Close();
}

void CExtractPhonemesDialog::OnPlay()
{
	int item = m_pWaves->GetSelectedItem( 0 );
	if ( item == -1 )
		return;

	ClipInfo_t& ci = m_Sounds[ item ];
	const char *pSoundName = ci.m_hSound->m_SoundName;

	static int s_nLastPreviewSoundGuid = -1;
	static char s_pLastSoundName[256];

	if ( s_nLastPreviewSoundGuid != -1 && enginetools->IsSoundStillPlaying( s_nLastPreviewSoundGuid ) )
	{
		enginetools->StopSoundByGuid( s_nLastPreviewSoundGuid );
		s_nLastPreviewSoundGuid = -1;

		// If we hit previewed the same sound last time, don't replay it.
		if ( !Q_stricmp( s_pLastSoundName, pSoundName ) )
			return;
	}

	s_nLastPreviewSoundGuid = enginetools->StartSound( 0, true, -1, CHAN_STATIC, pSoundName, 
		VOL_NORM, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
	Q_strncpy( s_pLastSoundName, pSoundName, sizeof( s_pLastSoundName ) );
}

CDmeFilmClip *CExtractPhonemesDialog::GetAnimationSetActiveShot()
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	return pController ? pController->GetAnimationSetClip() : NULL;
}

//-----------------------------------------------------------------------------
// Builds the list of visible controls in the animation set contributing to facial animation
//-----------------------------------------------------------------------------
bool CExtractPhonemesDialog::BuildFacialControlList( bool bVisibleOnly, CUtlVector< LogPreview_t* > &list )
{
	// Remove "transform" entries since we really just care about facial controls
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();

	if ( bVisibleOnly )
	{
		CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
		for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
		{
			LogPreview_t *plp = selectedControls[ i ];
			CDmElement *pControl = plp->m_hControl;
			if ( !pControl || IsTransformControl( pControl ) )
				continue;

			list.AddToTail( plp );
		}
	}
	else
	{
		CUtlVector< LogPreview_t* > &controlList = pController->GetFullControlList();
		int nControls = controlList.Count();
		for ( int i = 0; i < nControls; ++i )
		{
			LogPreview_t *plp = controlList[ i ];
			CDmElement *pControl = plp->m_hControl;
			if ( !pControl || IsTransformControl( pControl ) )
				continue;

			list.AddToTail( plp );
		}
	}

	if ( list.Count() <= 0 )
	{
		Warning( "Can't use phonemes, no facial controls in working set!!!\n" );
		return false;
	}

	return true;
}


void CExtractPhonemesDialog::OnExtract()
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pFilmClip = pController->GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	// TODO - we should be storing which animationset an item is associated with
	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	CDmeAnimationSet *pAnimationSet = traversal.Next();
	Assert( !traversal.IsValid() );

	char sz[ 32 ];
	m_pSampleRate->GetText( sz, sizeof( sz ) );
	float flRate = Q_atof( sz );
	if ( flRate == 0.0f )
	{
		flRate = 20.0f;
	}
	m_pFilterSize->GetText( sz, sizeof( sz ) );
	float flFilterSize = Q_atof( sz );
	if ( flFilterSize == 0.0f )
	{
		flFilterSize = 0.08f;
	}

	bool bUseWavePhonemes = m_pUseWavePhonemes->IsEnabled() && m_pUseWavePhonemes->IsSelected();
	bool bIgnoreVisibility = m_pIgnoreAnimationSetControlVisibility->IsSelected();
	bool bCreateBookmarks = m_pCreateBookmarks->IsSelected();

	ExtractDesc_t desc;

	char scratch[ 2048 ];

	int i;
	for ( i = 0; i < m_Sounds.Count(); ++i )
	{
		ClipInfo_t& ci = m_Sounds[ i ];
		if ( !ci.m_hSettings.Get() )
			continue; 

		ci.GetText( scratch, sizeof( scratch ) );

		Msg( "[%d/%d] Performing extraction on %s [s]\n",
			i + 1, m_Sounds.Count(), ci.m_hSound->m_SoundName.Get(), scratch );

		CExtractInfo info;
		info.m_pClip = ci.m_Clip.Get();
		info.m_pSound = ci.m_hSound.Get();
		info.m_sHintText = scratch;
		info.m_bUseSentence = bUseWavePhonemes;

		desc.m_WorkList.AddToTail( info );
	}

	// Now that we have the list of presets where care about, we can check the visible list 
	// of attribute sliders to determine which channels should go into record mode
	if ( !BuildFacialControlList( !bIgnoreVisibility, desc.m_ControlList ) )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Extract Phonemes" );

	desc.m_nExtractType = EXTRACT_WIPE_SOUNDS;
	if ( desc.m_WorkList.Count() > 0 )
	{
		desc.m_nExtractType = (SFMPhonemeExtractType_t)clamp( m_pWipe->GetActiveItem(), 0, NUM_EXTRACT_WIPE_TYPES - 1 );
	}
	desc.m_bCreateBookmarks = bCreateBookmarks;

	desc.m_nFilterType = ( SFMPhonemeFilterType_t )m_pFilterType->GetActiveItem();

	desc.m_pSet = pAnimationSet;
	desc.m_pMovie = g_pMovieMaker->GetDocument()->GetCurrentMovie();
	desc.m_pShot = GetAnimationSetActiveShot();
	desc.m_flSampleRateHz = flRate;
	desc.m_flSampleFilterSize = flFilterSize; 
	sfm_phonemeextractor->Extract( SPEECH_API_LIPSINC, desc );

	for ( i = 0; i < desc.m_WorkList.Count(); ++i )
	{
		CExtractInfo &results = desc.m_WorkList[ i ];
		ClipInfo_t& ci = m_Sounds[ i ];

		ci.m_hSettings->SetValue< float >( "duration", results.m_flDuration );
		// Store off phonemes
		if ( !ci.m_hSettings->HasAttribute( "results" ) )
		{
			ci.m_hSettings->AddAttribute( "results", AT_ELEMENT_ARRAY );
		}

		CDmrElementArray< CDmElement > resultsArray( ci.m_hSettings->GetAttribute( "results" ) );
		resultsArray.RemoveAll();
		for ( int i = 0; i < results.m_ApplyTags.Count(); ++i )
		{
			CBasePhonemeTag *tag = results.m_ApplyTags[ i ];
			CDmElement *tagElement = CreateElement< CDmElement >( ConvertPhoneme( tag->GetPhonemeCode() ), g_pMovieMaker->GetDocument()->GetFileId() );
			tagElement->SetValue< float >( "start", tag->GetStartTime() );
			tagElement->SetValue< float >( "end", tag->GetEndTime() );
			resultsArray.AddToTail( tagElement );
		}
	}

	OnCancel();
}

bool CExtractPhonemesDialog::CanReapply()
{
	for ( int i = 0; i < m_Sounds.Count(); ++i )
	{
		ClipInfo_t& ci = m_Sounds[ i ];
		if ( !ci.m_hSettings.Get() )
			return false;

		CDmrElementArray< CDmElement > resultsArray( ci.m_hSettings->GetAttribute( "results" ) );
		if ( !resultsArray.IsValid() )
		{
			return false;
		}
	
		if ( resultsArray.Count() == 0 )
		{
			return false;
		}
	}

	return true;
}

void CExtractPhonemesDialog::OnReApply()
{
	if ( !CanReapply() )
	{
		Msg( "Previous results missing or invalid.  You must extract phonemes successfully at least once before you can reapply them.\n" );
		return;
	}

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pFilmClip = pController->GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	// TODO - we should be storing which animationset an item is associated with
	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	CDmeAnimationSet *pAnimationSet = traversal.Next();
	Assert( !traversal.IsValid() );

	char sz[ 32 ];
	m_pSampleRate->GetText( sz, sizeof( sz ) );
	float flRate = Q_atof( sz );
	if ( flRate == 0.0f )
	{
		flRate = 20.0f;
	}
	m_pFilterSize->GetText( sz, sizeof( sz ) );
	float flFilterSize = Q_atof( sz );
	if ( flFilterSize == 0.0f )
	{
		flFilterSize = 0.08f;
	}

	bool bUseWavePhonemes = m_pUseWavePhonemes->IsEnabled() && m_pUseWavePhonemes->IsSelected();
	bool bIgnoreVisibility = m_pIgnoreAnimationSetControlVisibility->IsSelected();
	bool bCreateBookmarks = m_pCreateBookmarks->IsSelected();

	ExtractDesc_t desc;

	char scratch[ 2048 ];
	for ( int i = 0; i < m_Sounds.Count(); ++i )
	{
		ClipInfo_t& ci = m_Sounds[ i ];

		ci.GetText( scratch, sizeof( scratch ) );

		Msg( "[%d/%d] Reapplying extraction on %s [s]\n",
			i + 1, m_Sounds.Count(),
			ci.m_hSound->m_SoundName.Get(), 
			scratch );

		CExtractInfo info;
		info.m_pClip = ci.m_Clip.Get();
		info.m_pSound = ci.m_hSound.Get();
		info.m_sHintText = scratch;
		info.m_bUseSentence = bUseWavePhonemes;
		info.m_flDuration = ci.m_hSettings->GetValue< float >( "duration" );

		CDmrElementArray< CDmElement > resultsArray( ci.m_hSettings->GetAttribute( "results" ) );
		for ( int i = 0; i < resultsArray.Count(); ++i )
		{
			CDmElement *tagElement = resultsArray.Get( i );
			if ( !tagElement )
				continue;

			float st = tagElement->GetValue< float >( "start" );
			float ed = tagElement->GetValue< float >( "end" );
			int code = TextToPhoneme( tagElement->GetName() );

			CBasePhonemeTag *tag = new CBasePhonemeTag();
			tag->SetPhonemeCode( code );
			tag->SetStartTime( st );
			tag->SetEndTime( ed );

			info.m_ApplyTags.AddToTail( tag );
		}

		desc.m_WorkList.AddToTail( info );
	}

	// Now that we have the list of presets where care about, we can check the visible list 
	// of attribute sliders to determine which channels should go into record mode
	if ( !BuildFacialControlList( !bIgnoreVisibility, desc.m_ControlList ) )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Re-Apply Phonemes" );

	desc.m_nExtractType = EXTRACT_WIPE_SOUNDS;
	if ( desc.m_WorkList.Count() > 0 )
	{
		desc.m_nExtractType = (SFMPhonemeExtractType_t)clamp( m_pWipe->GetActiveItem(), 0, NUM_EXTRACT_WIPE_TYPES - 1 );
	}
	desc.m_bCreateBookmarks = bCreateBookmarks;

	desc.m_nFilterType = ( SFMPhonemeFilterType_t )m_pFilterType->GetActiveItem();

	desc.m_pSet = pAnimationSet;
	desc.m_pMovie = g_pMovieMaker->GetDocument()->GetCurrentMovie();
	desc.m_pShot = GetAnimationSetActiveShot();
	desc.m_flSampleRateHz = flRate;
	desc.m_flSampleFilterSize = flFilterSize; 
	sfm_phonemeextractor->ReApply( desc );

	OnCancel();
}

void CIFMTool::OnExtractPhonemes( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	// Bring up extracion UI
	CExtractPhonemesDialog *dlg = new CExtractPhonemesDialog( this, selected );
	if ( dlg )
	{
		dlg->DoModal();
	}
}

void CIFMTool::OnExportToFCPXML( KeyValues *params )
{
	SaveToFile( NULL, "fcp_xml", 0, params->MakeCopy() ); // params is deleted by the messaging system once we return
}

void CIFMTool::OnMuteAndCopyToSequence( KeyValues *params )
{
	CUtlVector< SoundClipTrackInfo_t > sounds;
	bool bSuccess = CollectSounds( sounds, params );
	if ( !bSuccess || sounds.Count() == 0 )
	{
		Assert( 0 );
		Warning( "Unable to get sounds from keyvalues data in OnExportFCPXMLToDisk\n" );
		return;
	}

	CDmeFilmClip *pSequence = m_pDoc->GetCurrentMovie();
	if ( !pSequence )
		return;

	char name[ 256 ];
	if ( !GenerateUniqueName( name, sizeof( name ), "soundCopyTrackGroup", pSequence->GetTrackGroups() ) )
		return;

	CDmeTrackGroup *pTrackGroup = pSequence->AddTrackGroup( name );
	if ( !pTrackGroup )
		return;

	CDmeTrack *pTrack = pTrackGroup->AddTrack( "soundCopyTrack", DMECLIP_SOUND );
	if ( !pTrack )
		return;

	CUndoScopeGuard guard( "Mute Sounds and Copy To Sequence" );

	int nSounds = sounds.Count();
	for ( int i = 0; i < nSounds; ++i )
	{
		SoundClipTrackInfo_t &sound = sounds[ i ];
		if ( !sound.m_pSoundClip )
			continue;

		DmeTime_t tStart = sound.m_pSoundClip->GetStartTime();
		DmeTime_t tEnd  = sound.m_pSoundClip->GetEndTime();
		if ( sound.m_pFilmClip && sound.m_pFilmClip != pSequence )
		{
			tStart = sound.m_pFilmClip->FromChildMediaTime( tStart );
			tEnd   = sound.m_pFilmClip->FromChildMediaTime( tEnd );
		}

		if ( tEnd <= tStart )
			continue;

		CDmeSoundClip *pSoundClip = sound.m_pSoundClip->Copy();
		pSoundClip->SetStartTime( tStart );
		pSoundClip->SetDuration( tEnd - tStart );
		pTrack->AddClip( pSoundClip );

		sound.m_pTrack->SetMute(true);
	}
}

//-----------------------------------------------------------------------------
// Plays the selected sound clip
//-----------------------------------------------------------------------------
void CIFMTool::OnPlaySelectedSound( int selectionType )
{
	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( (SelectionType_t)selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	CDmeSound *pCurrentSound = selected[0]->m_Sound;
	enginetools->StartSound( 0, true, -1, CHAN_STATIC, pCurrentSound->m_SoundName, 
		VOL_NORM, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
}


//-----------------------------------------------------------------------------
// Pops up a dialog to change the sound
//-----------------------------------------------------------------------------
void CIFMTool::OnChangeSoundDialog( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	CUtlVector< CDmeSoundClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	const char *pCurrentSound = selected[0]->m_Sound->m_SoundName;
		    
	// If there is different sound in all the clips, then default to no sound
	for ( int i = 1; i < nCount; ++i )
	{
		if ( Q_strcmp( pCurrentSound, selected[i]->m_Sound->m_SoundName ) )
		{
			pCurrentSound = NULL;
			break;
		}
	}

	// Open file
	CSoundPickerFrame *pSoundPickerDialog = GetSoundPickerFrame( this, false /*no multiselect*/ );
	pSoundPickerDialog->DoModal( CSoundPicker::PICK_WAVFILES, pCurrentSound, new KeyValues( "context", "selectionType", selectionType ) );
}

CSoundPickerFrame *CIFMTool::GetSoundPickerFrame( Panel *messageTarget, bool bAllowMultiSelect )
{
	if ( !m_hSoundPickerFrame )
	{
		m_hSoundPickerFrame = new CSoundPickerFrame( GetClientArea(), "Select sound", CSoundPicker::PICK_WAVFILES );
		m_hSoundPickerFrame->SetDeleteSelfOnClose( false );
	}

	if ( m_hSoundPickerActionSignalTarget )
	{
		m_hSoundPickerFrame->RemoveActionSignalTarget( m_hSoundPickerActionSignalTarget.Get() );
	}
	m_hSoundPickerActionSignalTarget = messageTarget;
	m_hSoundPickerFrame->AddActionSignalTarget( messageTarget );
	m_hSoundPickerFrame->SetAllowMultiselect( bAllowMultiSelect );

	Assert( m_hSoundPickerFrame.Get() );
	return m_hSoundPickerFrame;
}

//-----------------------------------------------------------------------------
// Purpose: Utility dialog base class - just has context kv and ok/cancel buttons
//-----------------------------------------------------------------------------
class FadeTimesInputDialog : public BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( FadeTimesInputDialog, BaseInputDialog );

public:
	FadeTimesInputDialog( vgui::Panel *parent, const char *title, DmeTime_t defaultFadeIn = DMETIME_INVALID, DmeTime_t defaultFadeOut = DMETIME_INVALID ) :
		BaseInputDialog( parent, title )
	{
		char text[ 32 ];

		m_pFadeInPrompt = new vgui::Label( this, "fadeInPrompt", "fade in:" );
		m_pFadeInInput  = new vgui::TextEntry( this, "fadeInText" );
		V_snprintf( text, sizeof( text ), "%f", defaultFadeIn.GetSeconds() );
		m_pFadeInInput->SetText( text );
		m_pFadeInInput->SelectAllText( true );
		m_pFadeInInput->RequestFocus();

		m_pFadeOutPrompt = new vgui::Label( this, "fadeOutPrompt", "fade out:" );
		m_pFadeOutInput  = new vgui::TextEntry( this, "fadeOutText" );
		V_snprintf( text, sizeof( text ), "%f", defaultFadeOut.GetSeconds() );
		m_pFadeOutInput->SetText( text );

		SetSize( 200, 120 );
	}
	~FadeTimesInputDialog() {}

protected:
	virtual void PerformLayout( int x, int y, int w, int h )
	{
		m_pFadeInPrompt->SetBounds( x, y, 60, 24 );
		m_pFadeInInput->SetBounds( x + 70, y, w - 70, 24 );
		m_pFadeOutPrompt->SetBounds( x, y + 30, 60, 24 );
		m_pFadeOutInput->SetBounds( x + 70, y + 30, w - 70, 24 );
	}
	virtual void WriteDataToKeyValues( KeyValues *pKV, bool bOk )
	{
		if ( !bOk )
			return;

		pKV->SetFloat( "fadeInTime",  m_pFadeInInput ->GetValueAsFloat() );
		pKV->SetFloat( "fadeOutTime", m_pFadeOutInput->GetValueAsFloat() );
	}

private:
	vgui::Label		*m_pFadeInPrompt;
	vgui::TextEntry	*m_pFadeInInput;
	vgui::Label		*m_pFadeOutPrompt;
	vgui::TextEntry	*m_pFadeOutInput;
};

//-----------------------------------------------------------------------------
// Pops up a dialog to change the clip's fade in and fade out times
//-----------------------------------------------------------------------------
void CIFMTool::OnSetFadeTimesDialog( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeClip* > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();

	int nFadableClips = 0;
	DmeTime_t fadein  = DMETIME_ZERO;
	DmeTime_t fadeout = DMETIME_ZERO;

	for ( int i = 0; i < nCount; ++i )
	{
		DmeTime_t fi, fo;
		CDmeClip *pClip = selected[ i ];
		if ( CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip ) )
		{
			fi = pFilmClip->GetFadeInTime();
			fo = pFilmClip->GetFadeOutTime();
		}
		else if ( CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pClip ) )
		{
			fi = pSoundClip->GetFadeInTime();
			fo = pSoundClip->GetFadeOutTime();
		}
		else
			continue;

		fadein  = nFadableClips > 0 && fi != fadein  ? DMETIME_ZERO : fi;
		fadeout = nFadableClips > 0 && fo != fadeout ? DMETIME_ZERO : fo;
		++nFadableClips;
	}

	if ( nFadableClips == 0 )
		return;

	char buf[ 256 ];
	Q_snprintf( buf, sizeof(buf), "Edit Fade Times (%d clips)", nFadableClips );
	FadeTimesInputDialog *pDialog = new FadeTimesInputDialog( this, buf, fadein, fadeout );

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_FADE_TIMES );
	pDialog->DoModal( pContextKeyValues );
}

//-----------------------------------------------------------------------------
// Called by the input dialog when it's time to set clip text
//-----------------------------------------------------------------------------
void CIFMTool::OnInputCompleted( KeyValues *params )
{
	KeyValues *pLoadMapKV = params->FindKey( "load map" );
	if ( pLoadMapKV )
	{
		const char *pMapName = pLoadMapKV->GetString( "mapname" );
		if ( pMapName && m_pDoc )
		{
			if ( !m_pDoc->LoadLevel( pMapName ) )
			{
				Msg( "Unable to load map '%s'\n", pMapName );
			}
		}
		return;
	}

	KeyValues *pContext = params->FindKey( "context" );
	if ( pContext == NULL )
		return;

	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	InputOperation_t op = (InputOperation_t)pContext->GetInt( "operation" );

	const char *pText = params->GetString( "text" );

	switch( op )
	{
	case INPUT_OPERATION_SET_VOLUME:
		{
			CUtlVector< CDmeSoundClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Clip Volume" );

			float flVolume = atof( pText );
			for ( int i = 0; i < nCount; ++i )
			{
				CDmeSoundClip *pSoundClip = selected[i];
				CDmeGameSound *pSound = CastElement< CDmeGameSound >( pSoundClip->m_Sound );
				if ( pSound == NULL )
					continue;

				pSound->m_Volume = flVolume;
			}
		}
		break;

	case INPUT_OPERATION_SET_CLIP_TEXT:
		{
			CUtlVector< CDmeFilmClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Clip Text" );

			for ( int i = 0; i < nCount; ++i )
			{
				selected[i]->SetClipText( pText );
			}
		}
		break;

	case INPUT_OPERATION_SET_CLIP_OVERLAY_ALPHA:
 		{
			CUtlVector< CDmeFilmClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Clip Overlay Alpha" );

			float alpha = Q_atof( pText );
			for ( int i = 0; i < nCount; ++i )
			{
				selected[i]->SetOverlayAlpha( alpha );
			}
		}
		break;

	case INPUT_OPERATION_TRIM_HANDLES:
		{
			CUtlVector< CDmeFilmClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Trim Handles" );

			DmeTime_t handle( params->GetFloat( "handle" ) );
			bool bRemoveEffects = params->GetBool( "removeEffects" );
			bool bTrimLogs = params->GetBool( "trimLogs" );
			DmeTime_t logHandle = bTrimLogs ? DmeTime_t( params->GetFloat( "logHandle" ) ) : DMETIME_INVALID;

			for ( int i = 0; i < nCount; ++i )
			{
				m_pDoc->TrimHandles( selected[i], handle, bRemoveEffects, logHandle );
			}
		}
		break;

	case INPUT_OPERATION_SET_FADE_TIMES:
		{
			CUtlVector< CDmeClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			DmeTime_t fadeIn ( params->GetFloat( "fadeInTime"  ) );
			DmeTime_t fadeOut( params->GetFloat( "fadeOutTime" ) );

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Fade Times" );

			for ( int i = 0; i < nCount; ++i )
			{
				CDmeClip *pClip = selected[ i ];
				if ( CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip ) )
				{
					pFilmClip->SetFadeTimes( fadeIn, fadeOut );
				}
				else if ( CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pClip ) )
				{
					pSoundClip->SetFadeTimes( fadeIn, fadeOut );
				}
			}
		}
		break;

	case INPUT_OPERATION_SET_TIME_SCALE:
		{
			CUtlVector< CDmeClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );
			int nCount = selected.Count();
			if ( nCount == 0 )
				break;

			float scale = params->GetFloat( "timeScale" );
			bool bCenterIn   = params->GetInt( "scaleCenterIn" ) != 0;
//			bool bCenterOut  = params->GetInt( "scaleCenterOut" ) != 0;
			bool bCenterHead = params->GetInt( "scaleCenterHead" ) != 0;
			bool bChangeDuration = params->GetInt( "changeDuration" ) != 0;

			CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Time Scale" );

			for ( int i = 0; i < nCount; ++i )
			{
				CDmeClip *pClip = selected[ i ];
				DmeTime_t center = bCenterIn ? pClip->GetStartTime() : pClip->GetEndTime();
				if ( bCenterHead )
				{
					center = m_pDoc->GetCurrentMediaTime();
				}
				pClip->GetTimeFrame()->SetTimeScale( scale, center, bChangeDuration );
			}
		}
		break;
	}
}


//-----------------------------------------------------------------------------
// Pops up a dialog to change the clip text
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipTextDialog( KeyValues *params )
{
	// Open file
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	const char *pCurrentText = selected[0]->GetClipText();
		    
	// If there is different text in all the clips, then default to no text
	for ( int i = 1; i < nCount; ++i )
	{
		if ( Q_strcmp( pCurrentText, selected[i]->GetClipText() ) )
		{
			pCurrentText = "<< WARNING: non-matching clip text in multi-selection >>";
			break;
		}
	}

	char buf[256];
	Q_snprintf( buf, sizeof(buf), "Edit Clip Text (%d clips)", nCount );
	InputDialog *pClipTextInput = new InputDialog( GetClientArea(), buf, "Enter text to associate with clip(s)", pCurrentText );
	pClipTextInput->AddActionSignalTarget( this );
	pClipTextInput->SetSizeable( true );
	pClipTextInput->SetMultiline( true );
	pClipTextInput->SetSize( 320, 320 );
	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_CLIP_TEXT );
	pClipTextInput->DoModal( pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Called by CSetClipNameDialog if we should set the name
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipName( KeyValues *params )
{
	KeyValues *pContext = params->FindKey( "context" );
	Assert( pContext );
	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );
	const char *pName = params->GetString( "name" ); 

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Clip Name" );

		bool bRenumber = params->GetInt( "renumberClips", 0 ) != 0;
		if ( !bRenumber )
		{
			for ( int i = 0; i < nCount; ++i )
			{
				selected[i]->SetName( pName );
			}
		}
		else
		{
			char pFormat[32];
			int nNumber = params->GetInt( "firstNumber" );
			int nIncrement = params->GetInt( "increment" );
			int nNumDigits = params->GetInt( "numDigits" );
			if ( nIncrement == 0 )
			{
				nIncrement = 1;
			}
			if ( nNumDigits < 0 )
			{
				nNumDigits = 0;
			} 
			if ( nNumDigits != 0 )
			{
				Q_snprintf( pFormat, sizeof(pFormat), "%%s%%0%dd", nNumDigits );
			}
			else
			{
				Q_strncpy( pFormat, "%s%d", sizeof(pFormat) );
			}

			char pNameBuf[512];
			for ( int i = 0; i < nCount; ++i, nNumber += nIncrement )
			{
				Q_snprintf( pNameBuf, sizeof(pNameBuf), pFormat, pName, nNumber );
				selected[i]->SetName( pNameBuf );
			}
		}
	}
}


void CIFMTool::OnSetProgressiveRefinementDialog()
{
	CMovieDoc *pDoc = GetDocument();
	if ( !pDoc )
		return;

	if ( !m_hSetProgressiveRefinement.Get() )
	{
		m_hSetProgressiveRefinement = new CSetProgressiveRefinementDialog( this, "ProgressiveRefinementSettings", pDoc );
		m_hSetProgressiveRefinement->AddActionSignalTarget( this );
	}

	m_hSetProgressiveRefinement->DoModal();

}



//-----------------------------------------------------------------------------
// Pops up a dialog to change the clip name
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipNameDialog( KeyValues *params )
{
	// Open file
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	const char *pCurrentName = selected[0]->GetName();
		    
	// If there is different text in all the clips, then default to no text
	int nLen = Q_strlen( pCurrentName );
	char *pTempBuf = (char*)_alloca( nLen + 1 );
	int nFirstNumber = 0;
	if ( nCount > 1 )
	{
		int nFirstDigit;
		memcpy( pTempBuf, pCurrentName, nLen+1 );
		for( nFirstDigit = nLen-1; nFirstDigit >= 0; --nFirstDigit )
		{
			if ( !isdigit( pTempBuf[nFirstDigit] ) )
				break;
		}
		++nFirstDigit;
		nFirstNumber = atoi( &pTempBuf[nFirstDigit] );
		pTempBuf[nFirstDigit] = 0;
		pCurrentName = pTempBuf;
	}

	// Storing it in a non-autodelete dialog so it maintains state between being brought up
	if ( !m_hClipTextInput.Get() )
	{
		m_hClipTextInput = new CSetClipNameDialog( this, "Edit Clip Name" );
		m_hClipTextInput->AddActionSignalTarget( this );
	}

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	m_hClipTextInput->DoModal(  pCurrentName, nFirstNumber, nCount, pContextKeyValues );
}


//-----------------------------------------------------------------------------
// Pops up a dialog to change the clip name
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipOverlayAlphaDialog( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	float alpha = selected[ 0 ]->GetOverlayAlpha();

	// If there is different text in all the clips, then default to no text
	for ( int i = 1; i < nCount; ++i )
	{
		if ( alpha != selected[ i ]->GetOverlayAlpha() )
		{
			alpha = 1.0f;
			break;
		}
	}

	char alphaStr[32];
	sprintf( alphaStr, "%f", clamp( alpha, 0, 1 ) );

	char buf[256];
	Q_snprintf( buf, sizeof(buf), "Edit Overlay Alpha (%d clips)", nCount );
	InputDialog *pClipTextInput = new InputDialog( this, buf, "Enter clip overlay alpha", alphaStr );
	pClipTextInput->AddActionSignalTarget( this );
	pClipTextInput->SetMultiline( false );

	TextEntry *pTextEntry = dynamic_cast< TextEntry* >( pClipTextInput->FindChildByName( "Text" ) );
	Assert( pTextEntry );
	if ( pTextEntry )
	{
		pTextEntry->SetAllowNumericInputOnly( true );
	}

	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_SET_CLIP_OVERLAY_ALPHA );
	pClipTextInput->DoModal( pContextKeyValues );
}

//-----------------------------------------------------------------------------
// Called by the change camera dialog message when it's time to change the camera
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipOverlay( KeyValues *pParams )
{
	KeyValues *pAssets = pParams->FindKey( "assets" );
	if ( !pAssets )
		return;

	KeyValues *pContext = pParams->FindKey( "context" );
	Assert( pContext );
	SelectionType_t selectionType = (SelectionType_t)pContext->GetInt( "selectionType" );

	// Get clips, sorted by click order
	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected, false );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Change Overlays", "Change Overlays" );
		CDisableSelectionChangedScopeGuard selchanged( m_pDoc );

		// Assign overlays to each associated clip
		int nAssetCount = 0;
		KeyValues *pAsset, *pLastAsset = NULL;
		for ( pAsset = pAssets->GetFirstValue(); pAsset; pAsset = pAsset->GetNextValue() )
		{
			if ( nAssetCount >= nCount )
				break;
			selected[ nAssetCount ]->SetOverlay( pAsset->GetString() );
			++nAssetCount;
			pLastAsset = pAsset;
		}

		// In this case, no overlays were selected
		if ( !pLastAsset )
		{
			guard.Abort();
			return;
		}

		// If we have more clips than overlays, assign the last overlay to each clip
		for ( int i = nAssetCount; i < nCount; ++i )
		{
			selected[ i ]->SetOverlay( pLastAsset->GetString() );
		}

		CDmeTrack *pTrack = m_pDoc->GetCurrentClip()->GetFilmTrack();
		if ( pAsset && pTrack )
		{
			// If we have more overlays than clips, divide the last clip
			int nOverflow = 0;
			KeyValues *pTemp;
			for ( pTemp = pAsset; pTemp; pTemp = pTemp->GetNextValue() )
			{
				++nOverflow;
			}

			CDmeFilmClip *pLastClip = selected[ nCount - 1 ];
			DmeTime_t endTime = pLastClip->GetEndTime();
			DmeTime_t duration = pLastClip->GetDuration() / ( nOverflow + 1 ); 
			DmeTime_t startTime = pLastClip->GetStartTime() + duration;
			pLastClip->SetDuration( duration );

			int i = 0;
			for ( ; pAsset; ++i, pAsset = pAsset->GetNextValue() )
			{
				const char *pOverlayName = pAsset->GetString();

				char pDefaultClipName[ 256 ];
				GenerateUniqueName( pDefaultClipName, sizeof( pDefaultClipName ), "shot", pTrack->GetClips() );

				CDmeFilmClip *pFilmClip = CreateElement< CDmeFilmClip >( pDefaultClipName, m_pDoc->GetFileId() );
				pFilmClip->CreateBookmarkSet();
				pFilmClip->SetStartTime( startTime );
				// NOTE: This logic eliminates roundoff error
				pFilmClip->SetDuration( ( i != nOverflow-1 ) ? duration : endTime - startTime );
				pFilmClip->SetOverlay( pOverlayName );
				pTrack->AddClip( pFilmClip );
				m_pDoc->AddClipToSelection( selectionType, true, pFilmClip );
				startTime += duration;
			}

			m_pDoc->FixupFilmClipOverlaps( pTrack );
		}
	}

	m_pDoc->NotifySelectionChanged();
}


//-----------------------------------------------------------------------------
// Pops up a dialog to change the camera
//-----------------------------------------------------------------------------
void CIFMTool::OnSetClipOverlayDialog( KeyValues *params )
{
	// Open file
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );
	int nClipCount = m_pDoc->NumSelectedClips<CDmeFilmClip>( selectionType );
	if ( nClipCount == 0 )
		return;

	const char *pTitle = nClipCount > 1 ? "Select material(s) to draw over clips" : "Select material(s) to draw over clip";
	CVMTPickerFrame *pVMTPickerDialog = new CVMTPickerFrame( GetClientArea(), pTitle, true );
	pVMTPickerDialog->AddActionSignalTarget( this );
	pVMTPickerDialog->DoModal( new KeyValues( "context", "selectionType", selectionType ) );
}


//-----------------------------------------------------------------------------
// Pops up a dialog to remove clips outside of the parent
//-----------------------------------------------------------------------------
void CIFMTool::OnShowTrimHandlesDialog( KeyValues *params )
{
	// Open file
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	TrimHandlesDialog *pTrimHandlesDialog = new TrimHandlesDialog( this, nCount == 1 ? "Trim Handles in FilmClip" : "Trim Handles in FilmClips" );
	KeyValues *pContextKeyValues = new KeyValues( "context" );
	pContextKeyValues->SetInt( "selectionType", selectionType );
	pContextKeyValues->SetInt( "operation", INPUT_OPERATION_TRIM_HANDLES );
	pTrimHandlesDialog->DoModal( pContextKeyValues );
}

void CIFMTool::OnRemoveOrphanedChannelsClips( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Orphaned ChannelsClips" );

	for ( int i = 0; i < nCount; ++i )
	{
		m_pDoc->RemoveOrphanedChannelsClips( selected[ i ] );
	}
}

void CIFMTool::OnRemoveRedundantKeysInLogs( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	int nCount = selected.Count();
	if ( nCount == 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Redundant Keys In Logs" );

	for ( int i = 0; i < nCount; ++i )
	{
		m_pDoc->RemoveRedundantKeysInLogs( selected[ i ] );
	}
}

void CIFMTool::OnMoveTrackGroupsToNewFile( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	m_pDoc->MoveTrackGroupsToNewFile( selected.Base(), selected.Count() );
}

void CIFMTool::OnUnloadTrackGroups( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	m_pDoc->LoadTrackGroups( selected.Base(), selected.Count(), false );
}

void CIFMTool::OnLoadTrackGroups( KeyValues *params )
{
	SelectionType_t selectionType = (SelectionType_t)params->GetInt( "selectionType" );

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( selectionType, selected );
	m_pDoc->LoadTrackGroups( selected.Base(), selected.Count(), true );
}

//-----------------------------------------------------------------------------
// Creates an action menu for clips
//-----------------------------------------------------------------------------
vgui::Menu* CIFMTool::CreateActionMenu( ActionMenuType_t type, SelectionType_t selectionType, vgui::Panel *pParent )
{
	switch( type )
	{
	case ACTION_MENU_CLIP:
		{
			CUtlVector< CDmeClip * > selected;
			m_pDoc->GetSelectedClips( selectionType, selected );

			CUtlVector< CDmeFilmClip * > selectedFilmClips;
			m_pDoc->GetSelectedClips( selectionType, selectedFilmClips );

			CUtlVector< CDmeSoundClip * > selectedSoundClips;
			m_pDoc->GetSelectedClips( selectionType, selectedSoundClips );

			if ( !selected.Count() )
				return NULL;

			vgui::Menu* pActionMenu = new Menu( pParent, "ActionMenu" );
			pActionMenu->SetAllowKeyBindingChainToParent( false );

			if ( selected.Count() == 1 )
			{
				pActionMenu->AddMenuItem( "#BxShowInProperties", CreateElementKeyValues( "ShowInProperties", "element", selected[ 0 ] ), this );
				pActionMenu->AddSeparator();
			}

			if ( selectedFilmClips.Count() >= 1 )
			{
				Menu *pCleanupMenu = new vgui::Menu( this, "SessionCleanupMenu" );
				pCleanupMenu->AddMenuItem( "#BxRemoveOrphanedChannelsClips", new KeyValues( "OnRemoveOrphanedChannelsClips", "selectionType", (int)selectionType ), this );
				pCleanupMenu->AddMenuItem( "#BxRemoveRedundantKeysInLogs", new KeyValues( "OnRemoveRedundantKeysInLogs", "selectionType", (int)selectionType ), this );
				pCleanupMenu->AddMenuItem( "#BxTrimHandles", new KeyValues( "OnShowTrimHandlesDialog", "selectionType", (int)selectionType ), this );
				pActionMenu->AddCascadingMenuItem( "#BxCleanupMenu", this, pCleanupMenu );

				if ( selectedFilmClips.Count() == 1 )
				{
					pActionMenu->AddMenuItem( "#BxChangeCamera", new KeyValues( "ChangeCameraDialog" ), this );
				}

				pActionMenu->AddMenuItem( "#BxMoveTrackGroupsToNewFile", new KeyValues( "OnMoveTrackGroupsToNewFile", "selectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#BxUnloadTrackGroups", new KeyValues( "OnUnloadTrackGroups", "selectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#BxLoadTrackGroups", new KeyValues( "OnLoadTrackGroups", "selectionType", (int)selectionType ), this );

				pActionMenu->AddSeparator();

				pActionMenu->AddMenuItem( "#export_clips_to_fcp_xml", new KeyValues( "ExportToFCPXML", "filmClipSelectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#mute_and_copy_to_sequence", new KeyValues( "MuteAndCopyToSequence", "filmClipSelectionType", (int)selectionType ), this );

				pActionMenu->AddSeparator();
			}

			int nSelectedSoundClipCount = selectedSoundClips.Count();
			if ( nSelectedSoundClipCount >= 1 )
			{
				if ( nSelectedSoundClipCount == 1 )
				{
					pActionMenu->AddMenuItem( "#BxPlaySound", new KeyValues( "PlaySelectedSound", "selectionType", (int)selectionType ), this );
				}

				pActionMenu->AddMenuItem( "#BxChangeSound", new KeyValues( "ChangeSoundDialog", "selectionType", (int)selectionType ), this );

				bool bIsShowingWave = false;
				for ( int i = 0; i < nSelectedSoundClipCount; ++i )
				{
					if ( selectedSoundClips[i]->ShouldShowWave() )
					{
						bIsShowingWave = true;
						break;
					}
				}

				KeyValues *pWaveKeys = new KeyValues( "ShowWaveFormSelectedClips", "selectionType", (int)selectionType );
				pWaveKeys->SetInt( "showwave", !bIsShowingWave );
				pActionMenu->AddMenuItem( bIsShowingWave ? "#set_hidewave" : "#set_showwave", pWaveKeys, this );
				pActionMenu->AddMenuItem( "#set_volume", new KeyValues( "SetVolumeSelectedClips", "selectionType", (int)selectionType ), this );

				CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
				if ( pController && pController->GetAnimationSetClip() )
				{
					if ( nSelectedSoundClipCount >= 1 )
					{
						pActionMenu->AddMenuItem( "#extract_phonemes", new KeyValues( "ExtractPhonemes", "selectionType", (int)selectionType ), this );
					}
				}

				pActionMenu->AddSeparator();

				pActionMenu->AddMenuItem( "#export_clips_to_fcp_xml", new KeyValues( "ExportToFCPXML", "soundClipselectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#mute_and_copy_to_sequence", new KeyValues( "MuteAndCopyToSequence", "filmClipSelectionType", (int)selectionType ), this );

				pActionMenu->AddSeparator();
			}

			int nSelectedCount = selected.Count();
			if ( nSelectedCount >= 1 )
			{
				bool bIsMute = true;
				for ( int i = 0; i < nSelectedCount; ++i )
				{
					if ( !selected[i]->IsMute() )
					{
						bIsMute = false;
						break;
					}
				}

				KeyValues *pMuteKeys = new KeyValues( "MuteSelectedClips", "selectionType", (int)selectionType );
				pMuteKeys->SetInt( "mute", !bIsMute );
				pActionMenu->AddMenuItem( bIsMute ? "#BxClip_UnMute" : "#BxClip_Mute", pMuteKeys, this );

				pActionMenu->AddMenuItem( "#BxEditCut", new KeyValues( "CutSelectedClips", "selectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#BxEditCopy", new KeyValues( "CopySelectedClips", "selectionType", (int)selectionType ), this );
				pActionMenu->AddMenuItem( "#BxEditDelete", new KeyValues( "DeleteSelectedClips", "selectionType", (int)selectionType ), this );

				pActionMenu->AddSeparator();

				Menu *pEditClipMenu = new vgui::Menu( this, "EditClipMenu" );

				pEditClipMenu->AddMenuItem( "#BxClipName", new KeyValues( "OnSetClipNameDialog", "selectionType", (int)selectionType ), this );
				pEditClipMenu->AddMenuItem( "#BxClipColor", new KeyValues( "OnSetClipColor", "selectionType", (int)selectionType ), this );
				pEditClipMenu->AddMenuItem( "#BxClipText", new KeyValues( "OnSetClipTextDialog", "selectionType", (int)selectionType ), this );

				pEditClipMenu->AddSeparator();

				pEditClipMenu->AddMenuItem( "#BxSetTimeScale", new KeyValues( "SetTimeScaleDialog", "selectionType", (int)selectionType ), this );
				pEditClipMenu->AddMenuItem( "#BxResetOffsetAndScale", new KeyValues( "ResetOffsetAndScale", "selectionType", (int)selectionType ), this );
				pEditClipMenu->AddMenuItem( "#BxBakeTimeScale", new KeyValues( "BakeTimeScale", "selectionType", (int)selectionType ), this );

				if ( selectedFilmClips.Count() >= 1 )
				{
					pEditClipMenu->AddSeparator();
					pEditClipMenu->AddMenuItem( "#BxSetOverlayAlpha", new KeyValues( "OnSetClipOverlayAlphaDialog", "selectionType", (int)selectionType ), this );
					pEditClipMenu->AddMenuItem( "#BxSetOverlayMaterial", new KeyValues( "OnSetClipOverlayDialog", "selectionType", (int)selectionType ), this );
				}

				if ( selectedFilmClips.Count() >= 1 || selectedSoundClips.Count() >= 1 )
				{
					pEditClipMenu->AddMenuItem( "#BxSetFadeTimes", new KeyValues( "OnSetFadeTimesDialog", "selectionType", (int)selectionType ), this );
				}

				pActionMenu->AddCascadingMenuItem( "#BxEditClipMenu", this, pEditClipMenu );
				pActionMenu->AddSeparator();
			}

			pActionMenu->AddMenuItem( "#BxRebuildBitmap", new KeyValues( "RebuildBitmaps" ), this );
			return pActionMenu;
		}
	}

	return NULL;
}

void CIFMTool::OnSetActive( int selectionType )
{
	if ( !m_pDoc )
		return;

	CUtlVector< CDmeFilmClip * > selectedFilmClips;
	m_pDoc->GetSelectedClips( (SelectionType_t )selectionType, selectedFilmClips );

	if ( selectedFilmClips.Count() != 1 )
		return;

	CDmeFilmClip *filmClip = selectedFilmClips[ 0 ];
	if ( !filmClip )
		return;

	m_pDoc->SetCurrentMovie( filmClip );
	m_pDoc->OnDataChanged( "CClipEditorBasePage::OnZoomIn", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
}

const char *CIFMTool::GetLogoTextureName()
{
	return "vgui/tools/ifm/ifm_logo";
}


void CIFMTool::SetTransformBeingDragged( bool state )
{
	m_bTransformBeingDragged = state;
}

bool CIFMTool::IsTransformBeingDragged() const
{
	return m_bTransformBeingDragged;
}

void CIFMTool::SetRecordingState( RecordingState_t state )
{
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( pTimeSelection	)
	{	
		RecordingState_t currentState = pTimeSelection->GetRecordingState();

		if ( ( currentState != AS_RECORD ) && ( currentState != AS_CURVEEDIT ) && ( m_pDoc ) )
		{
			m_bPlaybackHeadFixed = m_pDoc->IsHeadFixed();
		}

		if ( pTimeSelection->GetRecordingState() != state )
		{
			CUndoScopeGuard guard( "Change Recording Mode" );
			pTimeSelection->SetRecordingState( state );
		}

		pTimeSelection->SetEnabled( state == AS_RECORD );

		CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
		if ( pTimelinePage )
		{
			pTimelinePage->SetRecordingState( state );
		}
	}

	if ( m_pDoc )
	{
		if ( ( state == AS_RECORD ) || ( state == AS_CURVEEDIT ) )
		{
			m_pDoc->SetHeadFixed( false );
		}
		else
		{
			m_pDoc->SetHeadFixed( m_bPlaybackHeadFixed );
		}
	}
}

RecordingState_t CIFMTool::GetRecordingState() const
{
	const CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( pTimeSelection )
	{
		return pTimeSelection->GetRecordingState();
	}
	return AS_OFF;
}


bool CIFMTool::IsTimeSelectionModeEnabled()
{
	const CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	return pTimeSelection && pTimeSelection->IsEnabled();
}

void CIFMTool::SetTimeSelectionModeType( int modeType )
{
	if ( m_pDoc == NULL ) 
		return;

	DmeTime_t curtime = m_pDoc->GetTime();
	CDmeTimeSelection *pTimeSelection = GetTimeSelection();

	if ( pTimeSelection )
	{	
		CUndoScopeGuard guard( 0, NOTIFY_SETDIRTYFLAG, "Change Time Selection Mode" );

		switch ( modeType )
		{
		default:
		case CIFMTool::MODE_UNKNOWN:
		case CIFMTool::MODE_ATTACHED:
			pTimeSelection->SetRelative( curtime, true );
			break;
		case CIFMTool::MODE_DETACHED:
			pTimeSelection->SetRelative( curtime, false );
			break;
		}
	}

	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	if ( pTimelinePage )
	{
		pTimelinePage->UpdateTimeSelection();
	}
}

int CIFMTool::GetTimeSelectionModeType()
{
	const CDmeTimeSelection *pTimeSelection = GetTimeSelection();
	if ( !pTimeSelection )
		return CIFMTool::MODE_DETACHED;

	if ( !pTimeSelection->IsRelative() )
		return CIFMTool::MODE_DETACHED;

	return CIFMTool::MODE_ATTACHED;
}

void CIFMTool::GetActiveTimeSelectionParams( DmeLog_TimeSelection_t& params ) const
{
	CDmeTimeSelection *pTimeSelection = const_cast< CDmeTimeSelection * >( GetTimeSelection() );

	if ( ( m_pDoc == NULL ) || ( pTimeSelection == NULL	) )
		return;

	DmeTime_t curtime = m_pDoc->GetTime();

	if ( !m_pDoc->IsPaused() )
	{
		params.StartTimeAdvancing();
	}

	DmeTime_t tsTimes[ TS_TIME_COUNT ];
	m_pDoc->GetBoundedTimeSelectionTimes( curtime, pTimeSelection, tsTimes, false );

	// Add samples to clipboard (all visible controls from animation set)
	params.m_flIntensity = 1.0f;
	params.m_bAttachedMode					= pTimeSelection->IsRelative();
	params.m_flThreshold					= pTimeSelection->GetThreshold();
	params.m_nTimes[ TS_LEFT_FALLOFF ]		= tsTimes[ TS_LEFT_FALLOFF ];
	params.m_nTimes[ TS_LEFT_HOLD ]			= tsTimes[ TS_LEFT_HOLD ];
	params.m_nTimes[ TS_RIGHT_HOLD ]		= tsTimes[ TS_RIGHT_HOLD ];
	params.m_nTimes[ TS_RIGHT_FALLOFF ]		= tsTimes[ TS_RIGHT_FALLOFF ];
	params.m_nFalloffInterpolatorTypes[ 0 ] = pTimeSelection->GetFalloffInterpolatorType( 0 );
	params.m_nFalloffInterpolatorTypes[ 1 ] = pTimeSelection->GetFalloffInterpolatorType( 1 );
	params.m_nResampleInterval				= pTimeSelection->GetResampleInterval();
	params.m_bInfinite[ 0 ]					= pTimeSelection->IsInfinite( 0 );
	params.m_bInfinite[ 1 ]					= pTimeSelection->IsInfinite( 1 );
	params.m_tHeadPosition					= curtime;
}

ConVar sfm_debugpreviewchanges( "sfm_debugpreviewchanges", "0", 0, "Debug log preview change messages." );

void CIFMTool::FirePreviewChangedListeners( EPreviewChangeType eChangeType, char const *pchFormat, ... )
{
	// Stack overflow guard
	static bool bReentry = false; 
	if ( bReentry )
	{
		return;
	}
	bReentry = true;

	VPROF_BUDGET( "CIFMTool::FirePreviewChangedListeners", "SFM" );

	char reason[ 512 ];
	va_list argptr;
	va_start( argptr, pchFormat );
	Q_vsnprintf( reason, sizeof( reason ), pchFormat, argptr );
	va_end( argptr );

	if ( sfm_debugpreviewchanges.GetBool() )
	{
		if ( eChangeType & PCL_RESAMPLE_LOGS )
		{
			Msg( "PCL_RESAMPLE_LOGS\n" );
		}
		if ( eChangeType & PCL_RESET_PIVOTS )
		{
			Msg( "PCL_RESET_PIVOTS\n" );
		}
		if ( eChangeType & PCL_UPDATE_PIVOTS )
		{
			Msg( "PCL_UPDATE_PIVOTS\n" );
		}
	}

	for ( int i = 0; i < m_PreviewChangedListeners.Count(); ++i )
	{
        m_PreviewChangedListeners[ i ]->OnPreviewChanged( eChangeType, reason );
	}

	bReentry = false;
}


//-----------------------------------------------------------------------------
// Purpose: Complete the currently active modification layer
//-----------------------------------------------------------------------------
void CIFMTool::CompleteModificationLayer()
{
	if ( g_pChannelRecordingMgr )
	{
		if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
		{			
			g_pChannelRecordingMgr->FinishModificationLayer();
			FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CIFMTool::CompleteModificationLayer()" );

			if ( m_bAutoKeyBookmarksModeEnabled )
			{
				AutoKeyBookmarks();
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Cancel the currently active modification layer
//-----------------------------------------------------------------------------
void CIFMTool::CancelModificationLayer()
{
	if ( g_pChannelRecordingMgr )
	{
		if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
		{
			g_pDataModel->StartUndo( "Cancel Modification Layer", "Cancel Modification Layer" );

			m_pDoc->FreezeWorkCamera();
			g_pChannelRecordingMgr->FinishModificationLayer( false );
			FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CIFMTool::CancelModificationLayer()" );
			m_pDoc->UnFreezeWorkCamera();

			g_pDataModel->FinishUndo();
		}
	}
}

void CIFMTool::PreModificationLayerFinished()
{
	if ( !g_pChannelRecordingMgr || !g_pChannelRecordingMgr->IsModificationLayerActive() )
		return;

	if ( !m_bAutoKeyBookmarksModeEnabled )
		return;

	AutoKeyBookmarks();
}

void CIFMTool::OnLayerRecordingFinished()
{
	if ( g_pChannelRecordingMgr && g_pChannelRecordingMgr->IsModificationLayerEnabled() )
		return;

	if ( !m_bAutoKeyBookmarksModeEnabled )
		return;

	AutoKeyBookmarks();
}

void CIFMTool::EnableAutoKeyBookmarksMode( bool bEnable )
{
	m_bAutoKeyBookmarksModeEnabled = bEnable;
}

bool CIFMTool::IsAutoKeyBookmarksModeEnabled() const
{
	return m_bAutoKeyBookmarksModeEnabled;
}

void CIFMTool::AutoKeyBookmarks()
{
	CAnimationSetControl *pController = GetAnimationSetController();
	if ( !pController || !pController->GetAnimationSetClip() )
		return;

	CClipEditorTimelinePage *pTimeline = GetTimelinePage();
	if ( !pTimeline )
		return;

	CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
	CDmeFilmClip *pFilmClip = pTimeline->GetBookmarks( pBookmarks );

	if ( pBookmarks == NULL )
		return;

	DmeLog_TimeSelection_t params;
	GetActiveTimeSelectionParams( params );

	CUndoScopeGuard sg( "Auto-key Bookmarks" );

	for ( int i = 0; i < 4; ++i )
	{
		pTimeline->AddBookmarkAtTime( pBookmarks, pFilmClip, params.m_nTimes[ i ] );
	}
}

void CIFMTool::ReflectMessageToAnimSetOverlay( const char *msg )
{
	unsigned short idx = m_MessageFrameFilter.Find( msg );
	if ( idx == m_MessageFrameFilter.InvalidIndex() )
	{
		idx = m_MessageFrameFilter.Insert( msg, -1 );
	}

	if ( m_MessageFrameFilter[ idx ] == enginetools->HostFrameCount() )
		return;
	m_MessageFrameFilter[ idx ] = enginetools->HostFrameCount();

	CClipEditorTimelinePage *pTimelinePage = GetTimelinePage();
	if ( pTimelinePage )
	{
		pTimelinePage->PostMessageToActiveTool( new KeyValues( msg ), 0 );
	}
}

void CIFMTool::OnTSToggleDrawPoints()
{
	ReflectMessageToAnimSetOverlay( "OnKBToggleDrawPoints" );
}

void CIFMTool::OnTSCenter()
{
	ReflectMessageToAnimSetOverlay( "OnCenter" );
}

void CIFMTool::OnTSToggleAnimPlayback()
{
	CAnimationSetEditor *pSetEditor = GetAnimationSetEditor();
	RecordingState_t state = GetRecordingState();

	if ( ( state == AS_CURVEEDIT ) && ( pSetEditor ) )
	{
		RecordingState_t prevState = pSetEditor->GetController()->GetPreviousRecordingState();
		state = ( prevState == AS_RECORD ) ? AS_RECORD : AS_PLAYBACK;
	}
	else
	{
		state = ( state != AS_RECORD ) ? AS_RECORD : AS_PLAYBACK;
	}

	if ( pSetEditor )
	{
		pSetEditor->SetRecordingState( state, true );
	}
	else
	{
		CUndoScopeGuard guard( "Change Recording State" );
		SetRecordingState( state );
	}
}

void CIFMTool::OnTSToggleGraphEditor()
{
	RecordingState_t state = GetRecordingState();
	CAnimationSetEditor *pSetEditor = GetAnimationSetEditor();

	if ( state == AS_CURVEEDIT )
	{
		if ( pSetEditor )
		{
			RecordingState_t prevState = pSetEditor->GetController()->GetPreviousRecordingState();
			state = ( prevState == AS_RECORD ) ? AS_RECORD : AS_PLAYBACK;
		}
		else
		{
			state = AS_PLAYBACK;
		}
	}
	else
	{
		state = AS_CURVEEDIT;
	}

	if ( pSetEditor )
	{
		pSetEditor->SetRecordingState( state, true );
	}
	else
	{
		CUndoScopeGuard guard( "Change Recording State" );
		SetRecordingState( state );
	}
}


void CIFMTool::OnKBPrevFrame()
{
	if ( m_pDoc )
	{
		m_pDoc->OnPrevFrame();
	}
}

void CIFMTool::OnKBNextFrame()
{
	if ( m_pDoc )
	{
		m_pDoc->OnNextFrame();
	}
}

void CIFMTool::OnKBPrevHalfSecond()
{
	if ( m_pDoc )
	{
		m_pDoc->OnPrevHalfSecond();
	}
}

void CIFMTool::OnKBNextHalfSecond()
{
	if ( m_pDoc )
	{
		m_pDoc->OnNextHalfSecond();
	}
}

void CIFMTool::OnKBClipTop()
{
	if ( m_pDoc )
	{
		m_pDoc->OnClipTop();
	}
}

void CIFMTool::OnKBNextClipTop()
{
	if ( m_pDoc )
	{
		m_pDoc->OnNextClipTop();
	}
}

void CIFMTool::OnKBPrevEdit()
{
	if ( m_pDoc )
	{
		m_pDoc->OnPrevEdit();
	}
}

void CIFMTool::OnKBNextEdit()
{
	if ( m_pDoc )
	{
		m_pDoc->OnNextEdit();
	}
}

void CIFMTool::OnKBSequenceTop()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnFirstFrame();
}

void CIFMTool::OnKBSequenceBottom()
{
	if ( !m_pDoc )
		return;

	m_pDoc->OnLastFrame();
}

void CIFMTool::OnKBPrevBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBPrevBookmark();
}

void CIFMTool::OnKBNextBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBNextBookmark();
}

void CIFMTool::OnKBScrubPrevBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBScrubPrevBookmark();
}

void CIFMTool::OnKBScrubNextBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBScrubNextBookmark();
}

void CIFMTool::OnKBScrubPrevHalfBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBScrubPrevHalfBookmark();
}

void CIFMTool::OnKBScrubNextHalfBookmark()
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();
	if ( !pTimelinePage )
		return;

	pTimelinePage->OnKBScrubNextHalfBookmark();
}


void CIFMTool::SetCachedWorldToScreenMatrix( const VMatrix& worldToScreen )
{
	m_CachedWorldToScreenMatrix = worldToScreen;
}

const VMatrix& CIFMTool::GetCachedWorldToScreenMatrix() const
{
	return m_CachedWorldToScreenMatrix;
}

void CIFMTool::AddPreviewChangedListener( IPreviewChangedListener *pListener )
{
	if ( m_PreviewChangedListeners.Find( pListener ) == m_PreviewChangedListeners.InvalidIndex() )
	{
		m_PreviewChangedListeners.AddToTail( pListener );
	}
}

void CIFMTool::RemovePreviewChangedListener( IPreviewChangedListener *pListener )
{
	m_PreviewChangedListeners.FindAndRemove( pListener );
}

void CIFMTool::OnKBPreviousWorkCamera()
{
	if ( m_pDoc )
	{
		m_pDoc->OnPreviousWorkCamera();
	}
}

void CIFMTool::OnKBNextWorkCamera()
{
	if ( m_pDoc )
	{
		m_pDoc->OnNextWorkCamera();
	}
}


class CConsoleCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBasePythonCommand BaseClass;
public:
	CConsoleCommand() :
	  BaseClass( "console", METH_VARARGS, "Dispatch string to command console", &m_ParameterMap )
	  {
	  }

	  virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	  {
		  Assert( args.Count() == 2 );
		  enginetools->Command( args[ 1 ].String() );
		  enginetools->Execute();
		  return NULL;
	  }

	  virtual void SetDefaults()
	  {
	  }
};


BEGIN_PY_PARAMETERS( CConsoleCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CConsoleCommand );

void CIFMTool::PlaceContextMenu( vgui::Panel *pParent, vgui::Menu *pMenu, vgui::Panel *pRelativeTo /*= NULL*/ )
{
	Assert( pParent );
	Assert( pMenu );

	if ( !pMenu	 )
		return;

	// SFM Context menus are center aligned
	pMenu->SetContentAlignment( Label::a_center );

	if ( pRelativeTo )
	{
		// force the menu to compute required width/height
		pMenu->PerformLayout();
		pMenu->PositionRelativeToPanel( pRelativeTo, Menu::DOWN, 0, true );
	}
	else
	{
		Menu::PlaceContextMenu( pParent, pMenu );
	}
}

//-----------------------------------------------------------------------------

void CIFMTool::OnUserSettingsChanged( KeyValues *data )
{
	CMovieDoc *currentDocument = GetDocument();
	const char *registryPath = data->GetString( "registryPath", NULL );
	if( registryPath && StringHasPrefix( registryPath, "uiSettings\\" ) && currentDocument )
	{
		currentDocument->ResolveUISettings();
	}
}

void CIFMTool::SetupUISettings()
{
	CDmeUserSettings::InitSettingsValue( "uiSettings\\toolWindowStickyEdges", true );
	CDmeUserSettings::InitSettingsValue( "uiSettings\\animationSetOverlayBackground", Color( 0, 0, 0, 192 ) );

	CDmeUserSettings::InitSettingsValue( "uiSettings\\standardColors\\color1", Color( 0, 0, 0, 128 ) );
	CDmeUserSettings::InitSettingsValue( "uiSettings\\standardColors\\color2", Color( 194, 120, 0, 128 ) );
	CDmeUserSettings::InitSettingsValue( "uiSettings\\standardColors\\color3", Color( 255, 0, 100, 128 ) );
	CDmeUserSettings::InitSettingsValue( "uiSettings\\standardColors\\color4", Color( 200, 200, 255, 128 ) );
	CDmeUserSettings::InitSettingsValue( "uiSettings\\standardColors\\color5", Color( 255, 255, 255, 128 ) );
}

void CIFMTool::FixUISettingsInDocument()
{
	
}

//-----------------------------------------------------------------------------
