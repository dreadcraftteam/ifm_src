//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: Adds SFM-specific behavior to the element properties tree
//
//=============================================================================

#include "cbase.h"
#include "dme_controls/inotifyui.h"
#include "dme_controls/channelgraphpanel.h"
#include "dme_controls/dmepanel.h"
#include "PropertiesContainer.h"
#include "toolutils/toolwindowfactory.h"
#include "MovieMaker.h"
#include "vgui_controls/Menu.h"
#include "vgui_controls/TextEntry.h"
#include "tier1/KeyValues.h"
#include "MovieDoc.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmedag.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmelog.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmeparticlesystemdefinition.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "createsfmanimation.h"
#include "dmegameparticlesystem.h"
#include "AnimationSetEditor.h"
#include "dme_controls/dmecontrols_utils.h"
#include "movieobjects/dmeeditortypedictionary.h"
#include "movieobjects/dmeusersettings.h"
#include "vgui/ISurface.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

void ImportHL2PhonemePresets( CDmeAnimationSet *pAnimSet );

//-----------------------------------------------------------------------------
// DmePanel connection
//-----------------------------------------------------------------------------
IMPLEMENT_DMEPANEL_FACTORY_OVERRIDE( CPropertiesContainer, DmElement, "DmeElementDefault", "Dme Element Editor", true );


// this method assumes that all elements that should be traversed have a parity of !bParity
template < class T >
static void GatherElementsOfType_R( CDmElement *pElement, CUtlVector< T * > &list, CUtlHash< DmElementHandle_t > &visited )
{
	DmElementHandle_t h = pElement->GetHandle();

	if ( visited.Find( h ) != visited.InvalidHandle() )
		return;
	visited.Insert( h );

	T *pOfType = CastElement< T >( pElement );
	if ( pOfType )
	{
		list.AddToTail( pOfType );
	}

	for ( const CDmAttribute *pAttr = pElement->FirstAttribute(); pAttr != NULL; pAttr = pAttr->NextAttribute() )
	{
		if ( pAttr->GetType() == AT_ELEMENT )
		{
			CDmElement *pChild = pAttr->GetValueElement<CDmElement>();
			if ( !pChild )
				continue;
			GatherElementsOfType_R( pChild, list, visited );
		}
		else if ( pAttr->GetType() == AT_ELEMENT_ARRAY )
		{
			const CDmrElementArrayConst<> elementArrayAttr( pAttr );
			int nChildren = elementArrayAttr.Count();
			for ( int i = 0; i < nChildren; ++i )
			{
				CDmElement *pChild = elementArrayAttr[ i ];
				if ( !pChild )
					continue;
				GatherElementsOfType_R( pChild, list, visited );
			}
		}
	}
}

static bool HandleCompare( const DmElementHandle_t & a, const DmElementHandle_t &b )
{
	return a == b;
}

static unsigned int HandleHash( const DmElementHandle_t &h )
{
	return (unsigned int)h;
}

static void GatherLayers_R( CUtlVector< CDmeLogLayer * > &layers, CDmElement *pRoot )
{
	if ( !pRoot )
		return;

	CUtlHash< DmElementHandle_t > visited( 1024, 0, 0, HandleCompare, HandleHash );
	GatherElementsOfType_R( pRoot, layers, visited );
}

static void GatherCompressibleLayers( CUtlVector< CDmeLogLayer * > &layers, CDmElement *pRoot, int &nCompressed, int &nUncompressed )
{
	GatherLayers_R( layers, pRoot );
	for ( int i = layers.Count() - 1; i >= 0; --i )
	{
		CDmeLogLayer *pLayer = layers[ i ];
		if ( !pLayer ||
			!( pLayer->IsA< CDmeQuaternionLogLayer >() ||
			pLayer->IsA< CDmeVector3LogLayer >() ) )
		{
			layers.Remove( i );
		}

		if ( pLayer->IsCompressed() )
		{
			nCompressed++;
		}
		else
		{
			nUncompressed++;
		}
	}
}

//-----------------------------------------------------------------------------
//
// Adds an action menu to the element properties
//
//-----------------------------------------------------------------------------
CPropertiesContainer::CPropertiesContainer( vgui::Panel *parent, const char *pName ) :
	BaseClass( parent, g_pMovieMaker, NULL, true, g_pEditorTypeDict )
{
	SetBlockDragChaining( false );
	m_hContextParentElement   = DMELEMENT_HANDLE_INVALID;
	m_hContextSelectedElement = DMELEMENT_HANDLE_INVALID;

	CDmeUserSettings::InitSettingsValue( "properties\\showLines", false );
	CDmeUserSettings::InitSettingsValue( "properties\\showAlternateRowColors", false );
	CDmeUserSettings::InitSettingsValue( "properties\\showTypeSubColumn", true );
	CDmeUserSettings::InitSettingsValue( "properties\\fontSize", 1 );
	CDmeUserSettings::InitSettingsValue( "properties\\showMemoryUsage", false );
	CDmeUserSettings::InitSettingsValue( "properties\\showUniqueID", true );

	CDmeUserSettings::SharedUserSettings()->AddUserSettingsChangedListener( this );

	if( m_pTree )
	{
		RefreshDrawingGridFromUserSettings();
		RefreshDrawingAlternateRowColorsFromUserSettings();
		RefreshHideTypeSubColumnFromUserSettings();
		RefreshFontSizeFromUserSettings();
		RefreshShowMemoryUsageFromUserSettings();
		RefreshShowUniqueIDFromUserSettings();
	}
}

void CPropertiesContainer::OnOpenContextMenu( KeyValues *params )
{
	if ( m_hRootContextMenu.Get() )
	{
		delete m_hRootContextMenu.Get();
		m_hRootContextMenu = NULL;
	}

	m_hRootContextMenu = new Menu( this, "ActionMenu" );
	int id = 0;

	m_hRootContextMenu->AddMenuItem( "#BxShowRoot", new KeyValues( "OnShowRoot" ), this );
	m_hRootContextMenu->AddMenuItem( "#BxShowUserSettings", new KeyValues( "OnShowUserSettings" ), this );
	m_hRootContextMenu->AddSeparator();

	id = m_hRootContextMenu->AddCheckableMenuItem( "Show Type", new KeyValues( "OnToggleHideSubColumn" ), this );
	m_hRootContextMenu->SetMenuItemChecked( id, !m_pTree->IsHidingTypeSubColumn() );
	m_hRootContextMenu->AddSeparator();
	
	id = m_hRootContextMenu->AddCheckableMenuItem( "Draw Lines", new KeyValues( "OnToggleLines" ), this );
	m_hRootContextMenu->SetMenuItemChecked( id, m_pTree->IsDrawingGrid() );
	id = m_hRootContextMenu->AddCheckableMenuItem( "Draw Alternate Row Colors", new KeyValues( "OnToggleDrawAlternateRowColors" ), this );
	m_hRootContextMenu->SetMenuItemChecked( id, m_pTree->IsDrawingAlternatingRowColors() );

	m_hRootContextMenu->AddMenuItem( "Text Size Bigger", new KeyValues( "OnFontSizeBigger" ), this );
	m_hRootContextMenu->AddMenuItem( "Text Size Smaller", new KeyValues( "OnFontSizeSmaller" ), this );
	m_hRootContextMenu->AddSeparator();

	id = m_hRootContextMenu->AddCheckableMenuItem( "Show Memory Usage", new KeyValues( "OnToggleShowMemoryUsage" ), this );
	m_hRootContextMenu->SetMenuItemChecked( id, m_bShowMemoryUsage );
	id = m_hRootContextMenu->AddCheckableMenuItem( "Show Unique ID", new KeyValues( "OnToggleShowUniqueID" ), this );
	m_hRootContextMenu->SetMenuItemChecked( id, m_bShowUniqueID );

	//m_hRootContextMenu->AddSeparator();
	Panel *rpanel = reinterpret_cast< Panel * >( params->GetPtr( "contextlabel" ) );
	CIFMTool::PlaceContextMenu( this, m_hRootContextMenu.Get(), rpanel );
}

void CPropertiesContainer::OnShowRoot()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	g_pMovieMaker->ShowElementInProperties( doc->GetRootObject() );
}

void CPropertiesContainer::OnShowUserSettings()
{
	if ( !g_pMovieMaker )
		return;

	g_pMovieMaker->ShowElementInProperties( CDmeUserSettings::SharedUserSettings() );
}

void CPropertiesContainer::SetDmeElement( CDmElement *pElement )
{
	SetObject( pElement );
}

void CPropertiesContainer::OnToggleLines()
{
	m_pTree->ToggleDrawGrid();
	CDmeUserSettings::SetSettingsValue( "properties\\showLines", m_pTree->IsDrawingGrid() );
}

void CPropertiesContainer::OnToggleDrawAlternateRowColors()
{
	m_pTree->ToggleDrawAlternatingRowColors();
	CDmeUserSettings::SetSettingsValue( "properties\\showAlternateRowColors", m_pTree->IsDrawingAlternatingRowColors() );
}

void CPropertiesContainer::OnToggleHideSubColumn()
{
	m_pTree->ToggleHideSubColumn();
	Refresh( REFRESH_TREE_VIEW, true );
	CDmeUserSettings::SetSettingsValue( "properties\\showTypeSubColumn", !m_pTree->IsHidingTypeSubColumn() );
}

void CPropertiesContainer::OnFontSizeBigger()
{
	m_pTree->SetFontSize( m_pTree->GetFontSize() + 1 );
	CDmeUserSettings::SetSettingsValue( "properties\\fontSize", m_pTree->GetFontSize() );
}

void CPropertiesContainer::OnFontSizeSmaller()
{
	m_pTree->SetFontSize( m_pTree->GetFontSize() - 1 );
	CDmeUserSettings::SetSettingsValue( "properties\\fontSize", m_pTree->GetFontSize() );
}

void CPropertiesContainer::OnToggleShowMemoryUsage()
{
	BaseClass::OnToggleShowMemoryUsage();
	CDmeUserSettings::SetSettingsValue( "properties\\showMemoryUsage", IsShowingMemoryUsage() );
}

void CPropertiesContainer::OnToggleShowUniqueID()
{
	BaseClass::OnToggleShowUniqueID();
	CDmeUserSettings::SetSettingsValue( "properties\\showUniqueID", IsShowingUniqueID() );
}

//-----------------------------------------------------------------------------

void CPropertiesContainer::GenerateContextMenu( int itemIndex, int x, int y )
{
	BaseClass::GenerateContextMenu( itemIndex, x, y );

	m_hContextParentElement   = DMELEMENT_HANDLE_INVALID;
	m_hContextSelectedElement = DMELEMENT_HANDLE_INVALID;
	m_sContextAttributeName		= "";

	KeyValues *data = GetTreeItemData( itemIndex );
	if ( data == NULL )
		return;

	if ( m_hContextMenu.Get() == NULL )
		return;

	bool bRoot = m_pTree->GetTree()->GetRootItemIndex() == itemIndex;

	m_hContextParentElement = DmElementHandle_t( data->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) );

	CDmElement *pOwner = reinterpret_cast< CDmElement * >( g_pDataModel->GetElement( m_hContextParentElement ) );
	const char *pAttributeName = data->GetString( "attributeName" );
	m_sContextAttributeName = pAttributeName;
	CDmAttribute *pAttribute = pOwner->GetAttribute( pAttributeName );
	DmAttributeType_t attrType = pAttribute ? pAttribute->GetType() : AT_UNKNOWN;
	if ( attrType == AT_ELEMENT || attrType == AT_ELEMENT_ARRAY || bRoot )
	{
		m_hContextSelectedElement = DmElementHandle_t( data->GetInt( "dmeelement", DMELEMENT_HANDLE_INVALID ) );

		bool bClickedOnCompressibleLogLayer = false;

		CDmElement *obj = reinterpret_cast< CDmElement * >( g_pDataModel->GetElement( m_hContextSelectedElement ) );
		if ( obj )
		{
			if ( obj->IsA< CDmeClip >() )
			{
				m_hContextMenu->AddSeparator();

				if ( obj->IsA< CDmeFilmClip >() )
				{
					KeyValues *pKV = new KeyValues( "RemoveOrphanedChannelsClips" );
					m_hContextMenu->AddMenuItem( "#DmeElementPropertiesRemoveOrphanedChannelsClips", pKV, this );

					pKV = new KeyValues( "AdoptOrphanedSceneElements" );
					m_hContextMenu->AddMenuItem( "#DmeElementPropertiesAdoptOrphanedSceneElements", pKV, this );

					pKV = new KeyValues( "TrimHandles" );
					m_hContextMenu->AddMenuItem( "#DmeElementPropertiesTrimHandles", pKV, this );
				}

				KeyValues *pKV = new KeyValues( "RemoveRedundantKeysInLogs" );
				m_hContextMenu->AddMenuItem( "#DmeElementPropertiesRemoveRedundantKeysInLogs", pKV, this );

				pKV = new KeyValues( "RemoveConstantValuedChannels" );
				m_hContextMenu->AddMenuItem( "#DmeElementPropertiesRemoveConstantValuedChannels", pKV, this );
			}
			if ( obj->IsA< CDmeChannel >() || obj->IsA< CDmeLog >() || obj->IsA< CDmeChannelsClip >() )
			{
				m_hContextMenu->AddSeparator();

				KeyValues *pKV = new KeyValues( "ShowLogFilterDialog" );
				m_hContextMenu->AddMenuItem( "#DmeElementPropertiesShowLogFilterDialog", pKV, this );
			}
			if ( obj->IsA< CDmeChannel >() )
			{
				KeyValues *pKV = new KeyValues( "ShowChannelGraph" );
				m_hContextMenu->AddMenuItem( "#DmeElementPropertiesShowChannelGraph", pKV, this );
			}
			if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( obj ) )
			{
				m_hContextMenu->AddSeparator();
				m_hContextMenu->AddMenuItem( "#BxFaceModel", new KeyValues( "OnFaceModel" ), this );
				m_hContextMenu->AddMenuItem( "#BxTeleportModel", new KeyValues( "OnTeleportModel" ), this );
				m_hContextMenu->AddMenuItem( "#BxAddIllumPositionDag", new KeyValues( "OnAddIllumPositionDag" ), this );
				if ( pGameModel->FindAttachment( "muzzle_flash" ) > 0 )
				{
					m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffects", new KeyValues( "OnAddFireWeaponEffects" ), this );
				}
				else if ( pGameModel->FindAttachment( "muzzle_flash_l" ) > 0 )
				{
					m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffectsLeft",  new KeyValues( "OnAddLRFireWeaponEffects", "left", true  ), this );
					m_hContextMenu->AddMenuItem( "#BxAddFireWeaponEffectsRight", new KeyValues( "OnAddLRFireWeaponEffects", "left", false ), this );
				}
			}
			if ( obj->IsA< CDmeDag >() || obj->IsA< CDmeParticleSystemDefinition >() )
			{
				m_hContextMenu->AddSeparator();

				KeyValues *kv = new KeyValues( "OnShowFileDialog", "title", "Export Element" );
				kv->SetInt( "openOnly", 0 );
				kv->SetString( "format", "pcf" );
				kv->AddSubKey( new KeyValues( "context", "command", "ExportParticleSystemDefinitions" ) );
				m_hContextMenu->AddMenuItem( "#BxExportParticleSystemDefinitions", kv, this );
			}
			if ( obj->IsA< CDmeDag >() )
			{
				m_hContextMenu->AddMenuItem( "#BxMoveCurrentCameraHere", new KeyValues( "OnMoveCurrentCameraHere" ), this );

				m_hContextMenu->AddMenuItem( "#BxBakeStaticTransforms", new KeyValues( "BakeStaticTransforms" ), this );

				if ( FindAncestorReferencingElement< CDmeAnimationSet >( obj ) == NULL )
				{
					CUtlVector< CDmeFilmClip* > filmclips;
					FindAncestorsOfElement( obj, filmclips, false );
					if ( filmclips.Count() == 1 )
					{
						if ( obj->IsA< CDmeCamera >() || obj->IsA< CDmeLight >() || obj->IsA< CDmeGameModel >() || obj->IsA< CDmeGameParticleSystem >() )
						{
							m_hContextMenu->AddMenuItem( "#CreateAnimationSetForElement", new KeyValues( "CreateAnimationSet", "hElement", ( int )obj->GetHandle() ), this );
						}
						else
						{
							Menu *addMenu = new Menu( this, "#DmeAddTransformControlToAnimationSet" );
							addMenu->SetFont( m_pTree->GetTree()->GetFont() );
							m_hContextMenu->AddCascadingMenuItem( "#DmeAddTransformControlToAnimationSet", this, addMenu );

							PopulateMenuWithAnimationSets( addMenu, filmclips[ 0 ], "OnAddTransformControlToAnimationSetDialog", true );
						}
					}
				}
			}
			if ( obj->IsA< CDmeFloatLogLayer >() )
			{
				m_hContextMenu->AddSeparator();
				KeyValues *pKV = new KeyValues( "OnDumpLog" );
				m_hContextMenu->AddMenuItem( "#BxDumpLog", pKV, this );
			}
			if ( obj->IsA< CDmeQuaternionLogLayer >() )
			{
				m_hContextMenu->AddSeparator();
				KeyValues *pKV = new KeyValues( "ShowLogGenerationDialog" );
				m_hContextMenu->AddMenuItem( "#DmeElementPropertiesShowLogGenerationDialog", pKV, this );
			}
			if ( obj->IsA< CDmeGameParticleSystem >() )
			{
				m_hContextMenu->AddSeparator();
				KeyValues *pKV = new KeyValues( "CreateParticleSystemInstance" );
				m_hContextMenu->AddMenuItem( "#BxCreateParticleSystemInstance", pKV, this );
			}
			if ( obj->IsA< CDmeAnimationSet >() )
			{
				m_hContextMenu->AddSeparator();
				KeyValues *pKV = new KeyValues( "ResetPhonemeMappings" );
				m_hContextMenu->AddMenuItem( "#SFMResetPhonemeMappings", pKV, this );
				pKV = new KeyValues( "ImportHL2PhonemePresets" );
				m_hContextMenu->AddMenuItem( "#SFMImportHL2PhonemePresets", pKV, this );
			}

			if ( obj->IsA< CDmeQuaternionLogLayer >() ||
				 obj->IsA< CDmeVector3LogLayer >())
			{
				CDmeLogLayer *pLayer = CastElement< CDmeLogLayer >( obj );
				if ( pLayer )
				{
					bClickedOnCompressibleLogLayer = true;

					m_hContextMenu->AddSeparator();
					m_hContextMenu->AddMenuItem
						( 
						pLayer->IsCompressed() ? "#SFM_DecompressLayer": "#SFM_CompressLayer", 
						new KeyValues( "OnToggleLayerCompression" ), this 
						);
				}
			}
		}

		// Guard against showing the same UI choice basically twice
		if ( !bClickedOnCompressibleLogLayer )
		{
			Menu *addMenu = new Menu( this, "#SFM_LogCompressionMenu" );
			addMenu->SetFont( m_pTree->GetTree()->GetFont() );

			// Show them both UIs even if only one of the operations would work
			addMenu->AddMenuItem( "#SFM_DecompressLogs", new KeyValues( "OnDecompressLogs" ), this );
			addMenu->AddMenuItem( "#SFM_CompressLogs", new KeyValues( "OnCompressLogs" ), this );

			m_hContextMenu->AddCascadingMenuItem( "#SFM_LogCompressionMenu", this, addMenu );
		}
	}

	if ( attrType == AT_FLOAT )
	{
		Menu *addMenu = new Menu( this, "#DmeAddAttributeToAnimationSet" );
		addMenu->SetFont( m_pTree->GetTree()->GetFont() );
		m_hContextMenu->AddCascadingMenuItem( "#DmeAddAttributeToAnimationSet", this, addMenu );

		CUtlVector< CDmeFilmClip* > filmclips;
		FindAncestorsOfElement( pOwner, filmclips, false );
		if ( filmclips.Count() == 1 )
		{
			PopulateMenuWithAnimationSets( addMenu, filmclips[ 0 ], "OnShowAddAttributeToAnimationSetDialog", true );
		}
	}

	// will this double-placement cause problems?
	CIFMTool::PlaceContextMenu( this, m_hContextMenu.Get() );
}

void CPropertiesContainer::PopulateMenuWithAnimationSets( Menu *pMenu, CDmeFilmClip *pFilmClip, const char *pMsgName, bool bAddItemForCreateNew )
{
	if ( !pFilmClip )
		return;

	if ( bAddItemForCreateNew )
	{
		pMenu->AddMenuItem( "<Create New Animationset>", new KeyValues( pMsgName, "hElement", ( int )pFilmClip->GetHandle() ), this );
	}

	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		pMenu->AddMenuItem( pAnimSet->GetName(), new KeyValues( pMsgName, "hElement", ( int )pAnimSet->GetHandle() ), this );
	}
}

CAppUndoScopeGuard *CPropertiesContainer::FindOrAddAnimationSetFromParams( int hElement, CDmeAnimationSet *&pAnimSet, CDmeFilmClip *&pFilmClip, CDmeChannelsClip *&pChannelsClip, CDmeControlGroup *&pSelectionGroup )
{
	CAppUndoScopeGuard *pGuard = NULL;

	if ( pAnimSet = GetElement< CDmeAnimationSet >( ( DmElementHandle_t )hElement ) )
	{
		pGuard = new CAppUndoScopeGuard( NOTIFY_SETDIRTYFLAG, "Add attribute(s) to animation set" );
		pFilmClip = FindReferringElement< CDmeFilmClip >( pAnimSet, "animationSets" );
		pChannelsClip = FindChannelsClip( pAnimSet );
		pSelectionGroup = pAnimSet->FindControlGroup( "all" );
		if ( !pSelectionGroup )
		{
			pSelectionGroup = pAnimSet->FindControlGroup( "Unknown" );
		}
	}
	else if ( pFilmClip = GetElement< CDmeFilmClip >( ( DmElementHandle_t )hElement ) )
	{
		pGuard = new CAppUndoScopeGuard( NOTIFY_SETDIRTYFLAG, "Create animation set for attribute(s)" );

		pAnimSet = CreateEmptyAnimationSet( pFilmClip, "animation set", &pChannelsClip, &pSelectionGroup );
		if ( !pAnimSet )
		{
			delete pGuard;
			return NULL;
		}

		pFilmClip->GetAnimationSets().AddToTail( pAnimSet );
	}
	else
		return NULL;

	g_pMovieMaker->GetAnimationSetEditor()->OnControlsAddedOrRemoved();

	return pGuard;
}

void CPropertiesContainer::OnKeyGroup()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	CUtlVector< KeyValues * > selected;
	m_pTree->GetTree()->GetSelectedItemData( selected );

	int nSelected = selected.Count();
	if ( nSelected == 0 )
		return;

	// place group in last selected item's owner
	KeyValues *pDestItem = selected[ nSelected - 1 ];
	CDmeDag *pDestOwner = GetElementKeyValue< CDmeDag >( pDestItem, "ownerelement" );
	if ( pDestOwner == NULL )
		return;

	CDmAttribute *pDestAttribute = pDestOwner->GetAttribute( pDestItem->GetString( "attributeName" ) );
	if ( !pDestAttribute || ( pDestAttribute->GetType() != AT_ELEMENT && pDestAttribute->GetType() != AT_ELEMENT_ARRAY ) )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Group" );
		CDmeDag *pGroup = CreateElement< CDmeDag >( "group", pDestOwner->GetFileId() );

		for ( int si = 0; si < nSelected; ++si )
		{
			KeyValues *pItem = selected[ si ];

			CDmElement *pOwner = GetElementKeyValue< CDmElement >( pItem, "ownerelement" );
			if ( !pOwner )
				continue;

			CDmAttribute *pAttribute = pOwner->GetAttribute( pItem->GetString( "attributeName" ) );
			if ( !pAttribute )
				continue;

			if ( pAttribute->GetType() == AT_ELEMENT )
			{
				CDmeDag *pDag = pAttribute->GetValueElement< CDmeDag >();
				if ( pDag )
				{
					pGroup->AddChild( pDag );
					pAttribute->SetValue( DMELEMENT_HANDLE_INVALID );
				}
			}
			else if ( pAttribute->GetType() == AT_ELEMENT_ARRAY )
			{
				CDmrElementArray<CDmElement> arrayAttr( pAttribute );
				int nCount = arrayAttr.Count();
				int nIndex = pItem->GetInt( "arrayIndex", -1 );

				if ( nIndex >= 0 )
				{
					CDmeDag *pDag = CastElement< CDmeDag >( arrayAttr[ nIndex ] );
					if ( pDag )
					{
						pGroup->AddChild( pDag );
						arrayAttr.Remove( nIndex );
					}
				}
				else
				{
					for ( int i = nCount - 1; i >= 0; --i )
					{
						CDmeDag *pDag = CastElement< CDmeDag >( arrayAttr[ i ] );
						if ( pDag )
						{
							pGroup->AddChild( pDag );
							arrayAttr.Remove( i );
						}
					}
				}
			}
			else
				continue;
		}

		if ( pDestAttribute->GetType() == AT_ELEMENT )
		{
			pDestAttribute->SetValue( pGroup->GetHandle() );
		}
		else if ( pDestAttribute->GetType() == AT_ELEMENT_ARRAY )
		{
			CDmrElementArray<CDmElement> arrayAttr( pDestAttribute );
			arrayAttr.AddToTail( pGroup );
		}
		else
		{
			Assert( 0 );
		}
	}

	// Refresh the tree
	Refresh( REFRESH_TREE_VIEW );
	doc->SetCameraDirty();
}

void CPropertiesContainer::OnKeyAddItem()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Add Item" );
	OnAddItem();
}

void CPropertiesContainer::OnKeyToggleVisibility()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Toggle Visibility" );

		CUtlVector< KeyValues * > selection;
		m_pTree->GetTree()->GetSelectedItemData( selection );

		bool bVisible = false;

		int nSelected = selection.Count();
		CUtlVector< CDmElement* > elements( 0, nSelected );
		for ( int i = 0 ; i < nSelected; ++i )
		{
			KeyValues *item = selection[ i ];
			CDmElement *pElement = GetElement< CDmElement >( DmElementHandle_t( item->GetInt( "dmeelement", DMELEMENT_HANDLE_INVALID ) ) );
			if ( pElement )
			{
				if ( pElement->HasAttribute( "visible" ) )
				{
					bVisible = bVisible || pElement->GetValue< bool >( "visible" );
					elements.AddToTail( pElement );
				}
				else if ( pElement->HasAttribute( "mute" ) )
				{
					bVisible = bVisible || !pElement->GetValue< bool >( "mute" );
					elements.AddToTail( pElement );
				}
			}
			else
			{
				CDmElement *pOwner = GetElement< CDmElement >( DmElementHandle_t( item->GetInt( "ownerelement", DMELEMENT_HANDLE_INVALID ) ) );
				const char *pAttributeName = item->GetString( "attributeName" );

				if ( pOwner == NULL || pAttributeName[ 0 ] == '\0' )
					continue;

				CDmAttribute *pAttribute = pOwner->GetAttribute( pAttributeName );
				if ( !pAttribute || pAttribute->GetType() != AT_ELEMENT_ARRAY )
					continue;

				const CDmrElementArray<CDmElement> elementArray( pAttribute );
				int nElements = elementArray.Count();
				for ( int i = 0; i < nElements; ++i )
				{
					CDmElement *pElement = elementArray[ i ];
					if ( pElement )
					{
						if ( pElement->HasAttribute( "visible" ) )
						{
							bVisible = bVisible || pElement->GetValue< bool >( "visible" );
							elements.AddToTail( pElement );
						}
						else if ( pElement->HasAttribute( "mute" ) )
						{
							bVisible = bVisible || !pElement->GetValue< bool >( "mute" );
							elements.AddToTail( pElement );
						}
					}
				}
			}
		}

		bVisible = !bVisible;

		int nElements = elements.Count();
		for ( int i = 0 ; i < nElements; ++i )
		{
			CDmElement *pElement = elements[ i ];
			if ( pElement->HasAttribute( "visible" ) )
			{
				pElement->SetValue( "visible", bVisible );
			}
			else if ( pElement->HasAttribute( "mute" ) )
			{
				pElement->SetValue( "mute", !bVisible );
			}
		}
	}

	Refresh( REFRESH_VALUES_ONLY, true );
	doc->SetCameraDirty();
}

void CPropertiesContainer::OnRemoveOrphanedChannelsClips()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Remove Orphaned ChannelsClips" );

		CUtlVector< KeyValues * > selection;
		m_pTree->GetTree()->GetSelectedItemData( selection );
		int nSelected = selection.Count();
		for ( int i = 0 ; i < nSelected; ++i )
		{
			CDmeFilmClip *pFilmClip = GetElementKeyValue< CDmeFilmClip >( selection[ i ], "dmeelement" );
			if ( !pFilmClip )
				continue;

			doc->RemoveOrphanedChannelsClips( pFilmClip );
		}
	}

	Refresh( REFRESH_TREE_VIEW, true );
}

void CPropertiesContainer::OnAdoptOrphanedSceneElements()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Adopt Orphaned Scene Elements" );

		CUtlVector< KeyValues * > selection;
		m_pTree->GetTree()->GetSelectedItemData( selection );
		int nSelected = selection.Count();
		for ( int i = 0 ; i < nSelected; ++i )
		{
			CDmeFilmClip *pFilmClip = GetElementKeyValue< CDmeFilmClip >( selection[ i ], "dmeelement" );
			if ( !pFilmClip )
				continue;

			doc->AdoptOrphanedSceneElements( pFilmClip );
		}
	}

	Refresh( REFRESH_VALUES_ONLY, true );
	doc->SetCameraDirty();
}

void CPropertiesContainer::OnRemoveRedundantKeysInLogs()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Remove Redundant Keys In Logs" );

		CUtlVector< KeyValues * > selection;
		m_pTree->GetTree()->GetSelectedItemData( selection );
		int nSelected = selection.Count();
		for ( int i = 0 ; i < nSelected; ++i )
		{
			CDmeClip *pClip = GetElementKeyValue< CDmeClip >( selection[ i ], "dmeelement" );
			if ( !pClip )
				continue;

			doc->RemoveRedundantKeysInLogs( pClip );
		}
	}

	Refresh( REFRESH_VALUES_ONLY, true );
}

void CPropertiesContainer::OnRemoveConstantValuedChannels()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Remove Constant Valued Channels" );

		CUtlVector< KeyValues * > selection;
		m_pTree->GetTree()->GetSelectedItemData( selection );
		int nSelected = selection.Count();
		for ( int i = 0 ; i < nSelected; ++i )
		{
			CDmeClip *pClip = GetElementKeyValue< CDmeClip >( selection[ i ], "dmeelement" );
			if ( !pClip )
				continue;

			doc->RemoveConstantValuedChannels( pClip );
		}
	}	

	Refresh( REFRESH_TREE_VIEW, true );
}

void CPropertiesContainer::OnShowTrimHandlesDialog()
{
	TrimHandlesDialog *pTrimHandlesDialog = new TrimHandlesDialog( this, "Trim Handles in FilmClip(s)" );
	pTrimHandlesDialog->DoModal( new KeyValues( "TrimHandles" ) );
}

void CPropertiesContainer::OnInputCompleted( KeyValues *pParams )
{
	KeyValues *pContextKV = pParams->FindKey( "TrimHandles" );
	if ( pContextKV )
	{
		DmeTime_t handle( pParams->GetFloat( "handle" ) );
		bool bRemoveEffects = pParams->GetBool( "removeEffects" );
		bool bTrimLogs = pParams->GetBool( "trimLogs" );
		DmeTime_t logHandle = bTrimLogs ? DmeTime_t( pParams->GetFloat( "logHandle" ) ) : DMETIME_INVALID;

		CMovieDoc *doc = g_pMovieMaker->GetDocument();
		if ( !doc )
			return;

		{
			CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Trim Handles" );

			CUtlVector< KeyValues * > selection;
			m_pTree->GetTree()->GetSelectedItemData( selection );
			int nSelected = selection.Count();
			for ( int i = 0 ; i < nSelected; ++i )
			{
				CDmeFilmClip *pFilmClip = GetElementKeyValue< CDmeFilmClip >( selection[ i ], "dmeelement" );
				if ( !pFilmClip )
					continue;

				doc->TrimHandles( pFilmClip, handle, bRemoveEffects, logHandle );
			}
		}

		Refresh( REFRESH_TREE_VIEW, true );
		return;
	}

	pContextKV = pParams->FindKey( "AddAttributesToAnimationSet", false );
	if ( pContextKV )
	{
		CDmeChannelsClip *pChannelsClip = NULL;
		CDmeControlGroup *pSelectionGroup = NULL;
		CDmeFilmClip *pFilmClip = NULL;
		CDmeAnimationSet *pAnimSet = NULL;

		CAppUndoScopeGuard *pGuard = FindOrAddAnimationSetFromParams( pContextKV->GetInt( "hElement", DMELEMENT_HANDLE_INVALID ), pAnimSet, pFilmClip, pChannelsClip, pSelectionGroup );

		if ( pChannelsClip )
		{
			int nAttrs = pParams->GetInt( "nAttrs" );
			for ( int i = 0; i < nAttrs; ++i )
			{
				char str[ 64 ];
				V_snprintf( str, sizeof( str ), "attr%d", i );
				CDmAttribute *pAttr = ( CDmAttribute* )pParams->GetPtr( str );
				V_snprintf( str, sizeof( str ), "min%d", i );
				float flMin = pParams->GetFloat( str );
				V_snprintf( str, sizeof( str ), "max%d", i );
				float flMax = pParams->GetFloat( str );
				AddFloatControlToAnimationSet( pFilmClip, pAnimSet, pChannelsClip, pSelectionGroup, pAttr, flMin, flMax );
			}
		}
		else if ( pGuard )
		{
			pGuard->Abort();
		}

		delete pGuard;
	}

	BaseClass::OnInputCompleted( pParams );
}

void CPropertiesContainer::OnShowChannelGraph()
{
	CDmeChannel *pChannel = GetElement< CDmeChannel >( m_hContextSelectedElement );
	if ( !pChannel )
		return;

	CChannelGraphFrame *pGraph = new CChannelGraphFrame( this, pChannel->GetName() );
	pGraph->SetChannel( pChannel );

	pGraph->SetVisible( true );
	pGraph->SetEnabled( true );
	pGraph->MoveToFront();

	pGraph->InvalidateLayout();
	pGraph->RequestFocus();
}

void CPropertiesContainer::OnShowLogFilterDialog()
{
	if ( m_hShowLogFilterDialog.Get() == NULL )
	{
		m_hShowLogFilterDialog = new vgui::Frame( this, "FilterLog" );
	}

	m_hShowLogFilterDialog->SetSmallCaption( true );
	m_hShowLogFilterDialog->SetSizeable( false );
	m_hShowLogFilterDialog->SetCloseButtonVisible( false );
	m_hShowLogFilterDialog->LoadControlSettings( "resource/BxFilterLog.res" );
	m_hShowLogFilterDialog->MoveToCenterOfScreen();
	m_hShowLogFilterDialog->AddActionSignalTarget( this );
	m_hShowLogFilterDialog->SetKeyBoardInputEnabled( true );
	m_hShowLogFilterDialog->SetDeleteSelfOnClose( false ); // the default is true

	m_hShowLogFilterDialog->SetVisible( true );
	m_hShowLogFilterDialog->SetEnabled( true );
	m_hShowLogFilterDialog->MoveToFront();

	m_hShowLogFilterDialog->InvalidateLayout();
	m_hShowLogFilterDialog->RequestFocus();

	vgui::input()->SetAppModalSurface( m_hShowLogFilterDialog->GetVPanel() );
}

void CPropertiesContainer::OnToggleLayerCompression()
{
	CDmElement *obj = GetElement< CDmElement >( m_hContextSelectedElement );
	if ( !obj )
		return;

	if ( !obj->IsA< CDmeQuaternionLogLayer >() && !obj->IsA< CDmeVector3LogLayer >() )
	{
		Assert( 0 ); // shouldn't have gotten in here
		return;
	}

	CDmeLogLayer *pLayer = CastElement< CDmeLogLayer >( obj );
	if ( !pLayer )
		return;

	if ( pLayer->IsCompressed() )
	{
		pLayer->Decompress();
	}
	else
	{
		pLayer->Compress();
	}
	Refresh( REFRESH_TREE_VIEW, true );
}

void CPropertiesContainer::GetSelectionElements( CUtlVector< CDmElement * > &list )
{
	CDmElement *obj = GetElement< CDmElement >( m_hContextSelectedElement );
	if ( obj )
	{
		list.AddToTail( obj );
		return;
	}
	
	CDmElement *parent = GetElement< CDmElement >( m_hContextParentElement );
	if ( !parent )
		return;

	CDmAttribute *pAttr = parent->GetAttribute( m_sContextAttributeName.String() );
	if ( !pAttr )
		return;

	if ( pAttr->GetType() == AT_ELEMENT )
	{
		CDmElement *pChild = pAttr->GetValueElement<CDmElement>();
		if ( !pChild )
			return;
		list.AddToTail( pChild );
	}
	else if ( pAttr->GetType() == AT_ELEMENT_ARRAY )
	{
		const CDmrElementArrayConst<> elementArrayAttr( pAttr );
		int nChildren = elementArrayAttr.Count();
		for ( int i = 0; i < nChildren; ++i )
		{
			CDmElement *pChild = elementArrayAttr[ i ];
			if ( !pChild )
				continue;
			list.AddToTail( pChild );
		}
	}
}

void CPropertiesContainer::OnDecompressLogs()
{
	CUtlVector< CDmElement * > elementList;
	GetSelectionElements( elementList );
	if ( elementList.Count() == 0 )
		return;

	CUtlVector< CDmeLogLayer * > list;
	int nCompressed = 0, nUncompressed = 0;

	for ( int i = 0; i < elementList.Count(); ++i )
	{
		GatherCompressibleLayers( list, elementList[ i ], nCompressed, nUncompressed );
	}

	if ( list.Count() == 0 )
		return;

	if ( nCompressed == 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Decompress Logs" );

	for ( int i = 0; i < list.Count(); ++i )
	{
		CDmeLogLayer *pLayer = list[ i ];
		pLayer->Decompress();				 
	}

	Refresh( REFRESH_TREE_VIEW, true );
}

void CPropertiesContainer::OnCompressLogs()
{
	CUtlVector< CDmElement * > elementList;
	GetSelectionElements( elementList );
	if ( elementList.Count() == 0 )
		return;

	CUtlVector< CDmeLogLayer * > list;
	int nCompressed = 0, nUncompressed = 0;

	for ( int i = 0; i < elementList.Count(); ++i )
	{
		GatherCompressibleLayers( list, elementList[ i ], nCompressed, nUncompressed );
	}

	if ( list.Count() == 0 )
		return;

	if ( nUncompressed == 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Compress Logs" );

	uint64 nOriginalData = 0u, nCompressedData = 0u;
	int nLayersCompressed = 0;
	for ( int i = 0; i < list.Count(); ++i )
	{
		CDmeLogLayer *pLayer = list[ i ];
		pLayer->Compress();				 

		uint64 uncompressedSize = pLayer->GetKeyCount() * pLayer->GetDataSize();
		nOriginalData += uncompressedSize;
		if ( pLayer->IsCompressed() )
		{
			++nLayersCompressed;
			nCompressedData += pLayer->GetCompressedSize();
		}
		else
		{
			nCompressedData += uncompressedSize;
		}
	}

	if ( nOriginalData > 0 )
	{
		Msg( "%s, %d out of %d layers compressed to %llu bytes, original %llu [ratio %f]\n", elementList[ 0 ]->GetName(), nLayersCompressed, list.Count(), nCompressedData, nOriginalData, (double)nCompressedData / (double)nOriginalData );
	}
	
	Refresh( REFRESH_TREE_VIEW, true );
}


// defined in ClipPlayer.cpp - I should really create a vgui_utils.cpp or something
bool IsButtonSelected( Panel *pPanel );

float GetTextEntryFloat( Panel *pPanel )
{
	TextEntry *pTextEntry = dynamic_cast< TextEntry* >( pPanel );
	if ( pTextEntry )
	{
		char text[ 256 ];
		pTextEntry->GetText( text, sizeof( text ) );
		return atof( text );
	}
	else
	{
		return 0.0f;
	}
}

bool GetTextEntryVector( Panel *pPanel, Vector *pVec )
{
	TextEntry *pTextEntry = dynamic_cast< TextEntry* >( pPanel );
	if ( pTextEntry )
	{
		char text[ 256 ];
		pTextEntry->GetText( text, sizeof( text ) );
		if ( sscanf( text, "%f %f %f", &pVec->x, &pVec->y, &pVec->z ) != 3 )
		{
			pVec->Init();
			return false;
		}
		return true;
	}

	pVec->Init();
	return false;
}


class AttributeRangeInputDialog : public BaseInputDialog
{
	DECLARE_CLASS_SIMPLE( AttributeRangeInputDialog, BaseInputDialog );

public:
	AttributeRangeInputDialog( vgui::Panel *parent, const char *title ) :
	BaseInputDialog( parent, title )
	{
		m_pMinLabel = new vgui::Label( this, "minlabel", "Min" );
		m_pMaxLabel = new vgui::Label( this, "maxlabel", "Max" );

		SetSize( 200, 120 );
	}
	~AttributeRangeInputDialog() {}

	void AddAttribute( CDmAttribute *pAttr )
	{
		int i = m_attrs.AddToTail();
		AttrInfo_t &info = m_attrs[ i ];
		info.pAttr = pAttr;

		info.pLabel = new vgui::Label( this, "label", pAttr->GetName() );

		info.pMinTE = new vgui::TextEntry( this, "minTE" );
		info.pMinTE->SetAllowNumericInputOnly( true );
		info.pMinTE->SetText( "0.0" );

		info.pMaxTE = new vgui::TextEntry( this, "maxTE" );
		info.pMaxTE->SetAllowNumericInputOnly( true );
		info.pMaxTE->SetText( "1.0" );

		int yspacing = 30;
		SetSize( 200, 120 + yspacing * m_attrs.Count() );
	}

protected:
	struct AttrInfo_t
	{
		CDmAttribute *pAttr;
		vgui::Label *pLabel;
		vgui::TextEntry *pMinTE;
		vgui::TextEntry *pMaxTE;
	};
	virtual void PerformLayout( int x, int y, int w, int h )
	{
		int yspacing = 30;
		int height = 24;
		int labelwidth = 70;
		int minmaxwidth = 50;
		int minx = x + labelwidth;
		int maxx = minx + minmaxwidth;

		m_pMinLabel->SetBounds( minx, y, minmaxwidth, height );
		m_pMaxLabel->SetBounds( maxx, y, minmaxwidth, height );
		int nRows = m_attrs.Count();
		for ( int i = 0; i < nRows; ++i )
		{
			y += yspacing;
			const AttrInfo_t &info = m_attrs[ i ];
			info.pLabel->SetBounds( x, y, labelwidth, height );
			info.pMinTE->SetBounds( minx, y, minmaxwidth, height );
			info.pMaxTE->SetBounds( maxx, y, minmaxwidth, height );
		}
	}
	virtual void WriteDataToKeyValues( KeyValues *pKV, bool bOk )
	{
		if ( !bOk )
			return;

		int nAttrs = m_attrs.Count();
		pKV->SetInt( "nAttrs", nAttrs );
		for ( int i = 0; i < nAttrs; ++i )
		{
			AttrInfo_t &info = m_attrs[ i ];
			char str[ 64 ];
			V_snprintf( str, sizeof( str ), "attr%d", i );
			pKV->SetPtr( str, info.pAttr );
			V_snprintf( str, sizeof( str ), "min%d", i );
			pKV->SetFloat( str, GetTextEntryFloat( info.pMinTE ) );
			V_snprintf( str, sizeof( str ), "max%d", i );
			pKV->SetFloat( str, GetTextEntryFloat( info.pMaxTE ) );
		}
	}

private:
	CUtlVector< AttrInfo_t > m_attrs;
	vgui::Label *m_pMinLabel;
	vgui::Label *m_pMaxLabel;
};


void CPropertiesContainer::OnShowAddAttributeToAnimationSetDialog( int hElement )
{
	AttributeRangeInputDialog *pDialog = new AttributeRangeInputDialog( this, "Add Attributes To Animation Set" );

	// name, min/max
	CUtlVector< KeyValues * > selected;
	m_pTree->GetTree()->GetSelectedItemData( selected );

	int nSelected = selected.Count();
	for ( int si = 0; si < nSelected; ++si )
	{
		KeyValues *pItem = selected[ si ];

		CDmElement *pOwner = GetElementKeyValue< CDmElement >( pItem, "ownerelement" );
		if ( !pOwner )
			continue;

		CDmAttribute *pAttribute = pOwner->GetAttribute( pItem->GetString( "attributeName" ) );
		if ( !pAttribute )
			continue;

		DmAttributeType_t attrType = pAttribute->GetType();
		if ( attrType != AT_FLOAT )
			continue;

		pDialog->AddAttribute( pAttribute );
	}

	pDialog->AddActionSignalTarget( this );
	pDialog->DoModal( new KeyValues( "AddAttributesToAnimationSet", "hElement", hElement ) );
}


void CPropertiesContainer::FilterLog( CDmeLog *pLog, float flSamplesPerSecond, int nSampleRadius )
{
	if ( !pLog )
		return;

	if ( flSamplesPerSecond > 0.0f )
	{
		pLog->Resample( flSamplesPerSecond );
	}

	if ( nSampleRadius > 0 )
	{
		pLog->Filter( nSampleRadius );
	}
}


//-----------------------------------------------------------------------------
// Filters a log
//-----------------------------------------------------------------------------
void CPropertiesContainer::OnFilterLog( KeyValues *pParams )
{
	bool bResample = IsButtonSelected( m_hShowLogFilterDialog->FindChildByName( "Resample" ) );
	float flSamplesPerSecond = GetTextEntryFloat( m_hShowLogFilterDialog->FindChildByName( "FramerateText" ) );
	if ( !bResample )
	{
		flSamplesPerSecond = 0.0f;
	}

	bool bFilter = IsButtonSelected( m_hShowLogFilterDialog->FindChildByName( "Smooth" ) );
	int nSampleRadius = ( int )GetTextEntryFloat( m_hShowLogFilterDialog->FindChildByName( "FilterWidthText" ) );
	if ( !bFilter )
	{
		nSampleRadius = 0;
	}

	if ( ( flSamplesPerSecond <= 0.0f ) && ( nSampleRadius <= 0 ) )
	{
		OnCancelFilter();
		return;
	}

	CDmElement *obj = GetElement< CDmElement >( m_hContextSelectedElement );

	bool bDidWork = false;
	CDmeLogLayer *pLogLayer = CastElement< CDmeLogLayer >( obj ); // FIXME - IsA fails for abstract base types, since their m_classType is never set by a factory!!!
	if ( pLogLayer )
	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Filter Log" );
		if ( flSamplesPerSecond > 0.0f )
		{
			pLogLayer->Resample( flSamplesPerSecond );
		}

		if ( nSampleRadius > 0 )
		{
			pLogLayer->Filter( nSampleRadius );
		}
		bDidWork = true;
	}
	else
	{
		CDmeChannel *pChannel = CastElement< CDmeChannel >( obj );
		if ( pChannel )
		{
			CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Filter Log" );
			FilterLog( pChannel->GetLog(), flSamplesPerSecond, nSampleRadius );
			bDidWork = true;
		}
		else if ( dynamic_cast< CDmeLog* >( obj ) ) // FIXME - IsA fails for abstract base types, since their m_classType is never set by a factory!!!
		{
			CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Filter Log" );
			FilterLog( dynamic_cast< CDmeLog* >( obj ), flSamplesPerSecond, nSampleRadius );
			bDidWork = true;
		}
		else if ( CastElement< CDmeChannelsClip >( obj ) )
		{
			CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Filter Log" );
			CDmeChannelsClip *pClip = CastElement< CDmeChannelsClip >( obj );
			int nChannelsCount = pClip->m_Channels.Count();
			for ( int i = 0; i < nChannelsCount; ++i )
			{
				FilterLog( pClip->m_Channels[i]->GetLog(), flSamplesPerSecond, nSampleRadius );
			}
			bDidWork = true;
		}
	}

	if ( !bDidWork )
	{
		Assert( 0 );
		OnCancelFilter();
		return;
	}

	Refresh( REFRESH_VALUES_ONLY, true );

	m_hShowLogFilterDialog->SetVisible( false );
	vgui::input()->ReleaseAppModalSurface();
}

void CPropertiesContainer::OnCancelFilter()
{
	m_hShowLogFilterDialog->SetVisible( false );
	vgui::input()->ReleaseAppModalSurface();
}


//-----------------------------------------------------------------------------
// Generates rotating log data
//-----------------------------------------------------------------------------
void CPropertiesContainer::OnShowLogGenerationDialog()
{
	if ( m_hLogGenerationDialog.Get() == NULL )
	{
		m_hLogGenerationDialog = new vgui::Frame( this, "GenerateLog" );
	}

	m_hLogGenerationDialog->SetSmallCaption( true );
	m_hLogGenerationDialog->SetSizeable( false );
	m_hLogGenerationDialog->SetCloseButtonVisible( false );
	m_hLogGenerationDialog->LoadControlSettings( "resource/LogGenerationDialog.res" );
	m_hLogGenerationDialog->MoveToCenterOfScreen();
	m_hLogGenerationDialog->AddActionSignalTarget( this );
	m_hLogGenerationDialog->SetKeyBoardInputEnabled( true );
	m_hLogGenerationDialog->SetDeleteSelfOnClose( false ); // the default is true

	m_hLogGenerationDialog->SetVisible( true );
	m_hLogGenerationDialog->SetEnabled( true );
	m_hLogGenerationDialog->MoveToFront();

	m_hLogGenerationDialog->InvalidateLayout();
	m_hLogGenerationDialog->RequestFocus();

	vgui::input()->SetAppModalSurface( m_hLogGenerationDialog->GetVPanel() );
}


//-----------------------------------------------------------------------------
// Generates a log
//-----------------------------------------------------------------------------
void CPropertiesContainer::OnGenerateLog( KeyValues *pParams )
{
	CDmeQuaternionLogLayer *pLogLayer = GetElement< CDmeQuaternionLogLayer >( m_hContextSelectedElement );
	if ( !pLogLayer )
		return;

	Vector vecAxis;
	if ( !GetTextEntryVector( m_hLogGenerationDialog->FindChildByName( "AxisText" ), &vecAxis ) )
	{
		vecAxis.Init( 0, 0, 1 );
	}
	else
	{
		VectorNormalize( vecAxis );
	}

	DmeTime_t pTime[4];
	float pRevolutionsPerSec[4];
	for ( int i = 0; i < 4; ++i )
	{
		char buf[256];
		Q_snprintf( buf, sizeof(buf), "Time%dText", i );
		float flTime = GetTextEntryFloat( m_hLogGenerationDialog->FindChildByName( buf ) );
		pTime[i].SetSeconds( flTime );

		Q_snprintf( buf, sizeof(buf), "Speed%dText", i );
		pRevolutionsPerSec[i] = GetTextEntryFloat( m_hLogGenerationDialog->FindChildByName( buf ) );
	}

	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Generate Log" );
		GenerateRotationLog( pLogLayer, vecAxis, pTime, pRevolutionsPerSec );
	}

	m_hLogGenerationDialog->SetVisible( false );
	vgui::input()->ReleaseAppModalSurface();

	Refresh( REFRESH_VALUES_ONLY, true );
}

void CPropertiesContainer::OnCancelLogGeneration()
{
	m_hLogGenerationDialog->SetVisible( false );
	vgui::input()->ReleaseAppModalSurface();
}


void CPropertiesContainer::OnFaceModel()
{
	CDmElement *obj = GetElement< CDmElement >( m_hContextSelectedElement );
	CDmeGameModel *gameModel = CastElement< CDmeGameModel >( obj );
	if ( !gameModel )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	doc->PositionCameraFacingModel( gameModel );
}

void CPropertiesContainer::OnTeleportModel()
{
	CDmeGameModel *gameModel = GetElement< CDmeGameModel >( m_hContextSelectedElement );
	if ( !gameModel )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	doc->PositionModelFacingCamera( gameModel );
}

void CPropertiesContainer::OnAddIllumPositionDag()
{
	CDmeGameModel *pGameModel = GetElement< CDmeGameModel >( m_hContextSelectedElement );
	if ( !pGameModel )
		return;

	pGameModel->AddAttributeElement< CDmeDag >( "illumPositionDag" );
}

void CPropertiesContainer::OnAddFireWeaponEffects()
{
	CDmeGameModel *pGameModel = GetElement< CDmeGameModel >( m_hContextSelectedElement );
	if ( !pGameModel )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	pDoc->AddFireWeaponEffects( pGameModel );
}

void CPropertiesContainer::OnAddLRFireWeaponEffects( int left )
{
	CDmeGameModel *pGameModel = GetElement< CDmeGameModel >( m_hContextSelectedElement );
	if ( !pGameModel )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	pDoc->AddFireWeaponEffects( pGameModel, true, left != 0 );
}

void CPropertiesContainer::OnMoveCurrentCameraHere()
{
	CDmeDag *pParent = GetElement< CDmeDag >( m_hContextSelectedElement );
	if ( !pParent )
		return;

	CDmeFilmClip *pFilmClip = FindFilmClipContainingDag( pParent );
	if ( !pFilmClip )
		return;

	CDmeCamera *pCamera = pFilmClip->GetCamera();
	if ( !pCamera )
		return;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Move Camera Under Dag" );

		pCamera->OnAttachToDmeDag( pParent );
	}

	// Refresh the tree
	Refresh( REFRESH_VALUES_ONLY );
}

void CPropertiesContainer::OnBakeStaticTransforms()
{
	if ( !g_pMovieMaker )
		return;

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( !doc )
		return;

	CUtlVector< KeyValues * > selected;
	m_pTree->GetTree()->GetSelectedItemData( selected );

	int nSelected = selected.Count();
	if ( nSelected == 0 )
		return;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bake Static Transforms" );

		for ( int i = 0; i < nSelected; ++i )
		{
			CDmeDag *pDag = GetElementKeyValue< CDmeDag >( selected[ i ], "dmeelement" );
			if ( !pDag )
				continue;

			pDag->BakeStaticTransforms();
		}
	}

	// Refresh the tree
	Refresh( REFRESH_VALUES_ONLY );
}

void CPropertiesContainer::OnFileSelected( KeyValues *params ) // overriding CElementPropertiesTreeInternal::MESSAGE_FUNC_PARAMS( OnFileSelected )
{
	KeyValues *pContext = params->FindKey( "context" );
	const char *pCommand = pContext->GetString( "command" );
	if ( V_strcmp( pCommand, "ExportParticleSystemDefinitions" ) == 0 )
	{
		ExportParticleSystemDefinitions( params->GetString( "fullpath" ) );
	}
	else
	{
		BaseClass::OnFileSelected( params );
	}
}

void CPropertiesContainer::CollectParticleSystemDefinitions( CDmElement *pElement, CDmrElementArray< CDmeParticleSystemDefinition > &collection )
{
	if ( CDmeParticleSystemDefinition *pDef = CastElement< CDmeParticleSystemDefinition >( pElement ) )
	{
		if ( collection.Find( pDef ) == collection.InvalidIndex() )
		{
			collection.AddToTail( pDef );
		}
		return;
	}

	if ( CDmeDag *pDag = CastElement< CDmeDag >( pElement ) )
	{
		if ( CDmeGameParticleSystem *pParticleSystem = CastElement< CDmeGameParticleSystem > ( pDag  ) )
		{
			CDmeParticleSystemDefinition *pDef = pParticleSystem->GetValueElement< CDmeParticleSystemDefinition >( "particleSystemDefinition" );
			if ( pDef && ( collection.Find( pDef ) == collection.InvalidIndex() ) )
			{
				collection.AddToTail( pDef );
			}
		}
		else
		{
			int nChildren = pDag->GetChildCount();
			for ( int i = 0; i < nChildren; ++i )
			{
				CollectParticleSystemDefinitions( pDag->GetChild( i ), collection );
			}
		}
	}

}

void CPropertiesContainer::ExportParticleSystemDefinitions( const char *pFullPath )
{
	CDisableUndoScopeGuard sg;

	CUtlVector< CDmElement* > selectedElements;
	CollectSelectedElements( selectedElements );

	if ( selectedElements.Count() < 1 )
		return;

	// HACK - this is just a temporary hack - we should really force serialization to traverse past fileid changes in this case
	DmFileId_t fileid = selectedElements[ 0 ]->GetFileId();

	CDmElement *pRoot = CreateElement< CDmElement >( pFullPath, fileid );
	CDmrElementArray< CDmeParticleSystemDefinition > children( pRoot, "particleSystemDefinitions", true );

	int nSelected = selectedElements.Count();
	for ( int i = 0; i < nSelected; ++i )
	{
		CollectParticleSystemDefinitions( selectedElements[ i ], children );
	}

	// if this control is ever moved to vgui_controls, change the default format to "dmx", the generic dmx format
	const char *pFileFormat = "pcf";
	const char *pFileEncoding = g_pDataModel->GetDefaultEncoding( pFileFormat );
	g_pDataModel->SaveToFile( pFullPath, NULL, pFileEncoding, pFileFormat, pRoot );

	DestroyElement( pRoot );
}

void CPropertiesContainer::OnAddTransformControlToAnimationSetDialog( int hElement )
{
	CUtlVector< KeyValues * > selected;
	m_pTree->GetTree()->GetSelectedItemData( selected );

	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeControlGroup *pSelectionGroup = NULL;
	CDmeFilmClip *pFilmClip = NULL;
	CDmeAnimationSet *pAnimSet = NULL;

	CAppUndoScopeGuard *pGuard = FindOrAddAnimationSetFromParams( hElement, pAnimSet, pFilmClip, pChannelsClip, pSelectionGroup );
	if ( !pGuard )
		return;

	int nSelected = selected.Count();
	for ( int si = 0; si < nSelected; ++si )
	{
		KeyValues *pItem = selected[ si ];

		CDmeDag *pDag = GetElementKeyValue< CDmeDag >( pItem, "dmeelement" );
		CDmAttribute *pAttribute = pDag ? pDag->GetAttribute( "transform" ) : NULL;

// 		CDmElement *pOwner = GetElementKeyValue< CDmElement >( pItem, "ownerelement" );
// 		const char *pAttributeName = pItem->GetString( "attributeName" );
// 		CDmAttribute *pAttribute = pOwner ? pOwner->GetAttribute( pAttributeName ) : NULL;
		if ( !pAttribute )
			continue;

		AddTransformControlsToAnimationSet( pFilmClip, pAnimSet, pChannelsClip, pSelectionGroup, pDag->GetTransform(), pDag->GetName() );
//		AddTransformControlsToAnimationSet( pFilmClip, pAnimSet, pChannelsClip, pSelectionGroup, pAttribute );
	}

	delete pGuard;
}

void CPropertiesContainer::OnCreateAnimationSet( int hElement )
{
	CDmeDag *pTarget = GetElement< CDmeDag >( ( DmElementHandle_t )hElement );
	if ( !pTarget )
		return;

	CUtlVector< CDmeFilmClip* > filmclips;
	FindAncestorsOfElement( pTarget, filmclips, false );
	if ( filmclips.Count() != 1 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "CreateAnimationSet" );

	CreateAndNameAnimationSet( filmclips[ 0 ], pTarget );
}


void CPropertiesContainer::OnDumpLog()
{
	CDmeFloatLogLayer *log = GetElement< CDmeFloatLogLayer >( m_hContextSelectedElement );
	if ( !log )
		return;

	int c = log->GetKeyCount();
	for ( int i = 0; i < c; ++i )
	{
		DmeTime_t t = log->GetKeyTime( i );
		Msg( "%d %f %f\n", i, t.GetSeconds(), log->GetValue( t ) );
	}
}

void CPropertiesContainer::OnResetPhonemeMappings()
{
	CDmeAnimationSet *set = GetElement< CDmeAnimationSet >( m_hContextSelectedElement );
	if ( !set )
		return;

	Msg( "Restoring phoneme mappings for %s\n", set->GetName() );
	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Reset Phoneme Mappings" );
		set->RestoreDefaultPhonemeMap();
	}

	Refresh( REFRESH_TREE_VIEW, true );
}

//-----------------------------------------------------------------------------
// Causes a recording to use a copy of the current particle system
//-----------------------------------------------------------------------------
void CPropertiesContainer::OnCreateParticleSystemInstance()
{
	CDmeGameParticleSystem *pParticleSystem = GetElement< CDmeGameParticleSystem >( m_hContextSelectedElement );
	if ( !pParticleSystem )
		return;

	bool bChanged;
	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Instance Particle System" );
		bChanged = pParticleSystem->CreateInstance();
	}

	if ( bChanged )
	{
		Refresh( REFRESH_TREE_VIEW, true );
	}
}

void CPropertiesContainer::OnImportHL2PhonemePresets()
{
	CDmeAnimationSet *set = GetElement< CDmeAnimationSet >( m_hContextSelectedElement );
	if ( !set )
		return;

	if ( !g_pMovieMaker->GetAnimationSetController() )
		return;

	Msg( "Importing HL2 phoneme presets for %s\n", set->GetName() );
	{
		CElementTreeUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, m_pNotify, "Import HL2 Phoneme Mappings" );
		ImportHL2PhonemePresets( set );
	}

	Refresh( REFRESH_TREE_VIEW, true );
}

//-----------------------------------------------------------------------------

CDmeEditorAttributeInfo *CPropertiesContainer::GetDefaultEditorAttributeInfo( CDmAttribute *pAttribute )
{
	static CUtlMap< CDmAttribute*, CDmeEditorAttributeInfo* > s_AttributeToEditorAttributeInfo( ( DefLessFunc( CDmAttribute * ) ));
	
	int index = s_AttributeToEditorAttributeInfo.Find( pAttribute );
	if( s_AttributeToEditorAttributeInfo.IsValidIndex( index ) )
	{
		return s_AttributeToEditorAttributeInfo.Element( index );
	}
	else 
	{
		CDmeEditorAttributeInfo* newInfo = CreateElement< CDmeEditorAttributeInfo >( "PropertiesContainerDefaultEditorInfo", DMFILEID_INVALID );
		s_AttributeToEditorAttributeInfo.InsertOrReplace( pAttribute, newInfo );
		return newInfo;
	}
}

void CPropertiesContainer::SetupWidgetInfo( AttributeWidgetInfo_t *pInfo, CDmElement *obj, CDmAttribute *pAttribute, int nArrayIndex )
{
	BaseClass::SetupWidgetInfo( pInfo, obj, pAttribute, nArrayIndex );

	if( pInfo->m_pEditorInfo == NULL )
	{
		pInfo->m_pEditorInfo = GetDefaultEditorAttributeInfo( pAttribute );
	}
	pInfo->m_pEditorInfo->m_bHideType = m_pTree->IsHidingTypeSubColumn();
	pInfo->m_bShowMemoryUsage = IsShowingMemoryUsage();
	pInfo->m_bShowUniqueID = IsShowingUniqueID();

	if( (pAttribute && pAttribute->GetType() == AT_ELEMENT)
		|| (pAttribute == NULL) )
	{
		pInfo->m_pEditorInfo->m_bHideValue = false;
		// pInfo->m_pEditorInfo->m_bHideType = true;
	}

}

//-----------------------------------------------------------------------------

void CPropertiesContainer::OnUserSettingsChanged( KeyValues *data )
{
	const char *registryPath = data->GetString( "registryPath", NULL );
	if( registryPath && StringHasPrefix( registryPath, "properties\\" ))
	{
		if( StringHasPrefix( registryPath, "properties\\showLines" ) )
		{
			RefreshDrawingGridFromUserSettings();
		}
		else if( StringHasPrefix( registryPath, "properties\\showAlternateRowColors" ) )
		{
			RefreshDrawingAlternateRowColorsFromUserSettings();
		}
		else if( StringHasPrefix( registryPath, "properties\\showTypeSubColumn" ) )
		{
			RefreshHideTypeSubColumnFromUserSettings();
		}
		else if( StringHasPrefix( registryPath, "properties\\fontSize" ) )
		{
			RefreshFontSizeFromUserSettings();
		}
		else if( StringHasPrefix( registryPath, "properties\\showMemoryUsage" ) )
		{
			RefreshShowMemoryUsageFromUserSettings();
		}
		else if( StringHasPrefix( registryPath, "properties\\showUniqueID") )
		{
			RefreshShowUniqueIDFromUserSettings();
		}
	}
}

void CPropertiesContainer::RefreshDrawingGridFromUserSettings()
{
	bool drawGrid = CDmeUserSettings::GetSettingsValue< bool >( "properties\\showLines", false );
	if( m_pTree->IsDrawingGrid() != drawGrid )
	{
		m_pTree->ToggleDrawGrid();
	}
}

void CPropertiesContainer::RefreshDrawingAlternateRowColorsFromUserSettings()
{
	bool drawAlternateRowColors = CDmeUserSettings::GetSettingsValue< bool >( "properties\\showAlternateRowColors", false );
	if( m_pTree->IsDrawingAlternatingRowColors() != drawAlternateRowColors  )
	{
		m_pTree->ToggleDrawAlternatingRowColors();
	}
}

void CPropertiesContainer::RefreshHideTypeSubColumnFromUserSettings()
{
	bool hideColumns = !CDmeUserSettings::GetSettingsValue< bool >( "properties\\showTypeSubColumn", true );
	if( m_pTree->IsHidingTypeSubColumn() != hideColumns  )
	{
		OnToggleHideSubColumn();
	}
}

void CPropertiesContainer::RefreshFontSizeFromUserSettings()
{
	int fontSize= CDmeUserSettings::GetSettingsValue< int >( "properties\\fontSize", 1 );
	m_pTree->SetFontSize( fontSize );
}

void CPropertiesContainer::RefreshShowMemoryUsageFromUserSettings()
{
	bool bShowMemory = CDmeUserSettings::GetSettingsValue< bool >( "properties\\showMemoryUsage", false );
	if( IsShowingMemoryUsage() != bShowMemory  )
	{
		OnToggleShowMemoryUsage();
	}
}

void CPropertiesContainer::RefreshShowUniqueIDFromUserSettings()
{
	bool bShowUniqueID = CDmeUserSettings::GetSettingsValue< bool >( "properties\\showUniqueID", true );
	if( IsShowingUniqueID() != bShowUniqueID  )
	{
		OnToggleShowUniqueID();
	}
}