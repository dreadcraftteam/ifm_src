//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================
#include "cbase.h"
#include "infopage.h"
#include "vgui/isurface.h"
#include "moviemaker.h"
#include "movieobjects/dmeclip.h"
#include "tier1/keyvalues.h"
#include "tier1/fmtstr.h"
#include "moviedoc.h"
#include "vgui_controls/textimage.h"
#include "vgui_controls/combobox.h"
#include "vgui_controls/treeview.h"
#include "vgui_controls/richtext.h"
#include "vgui_controls/splitter.h"
#include "vgui/ivgui.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

const float MAX_REFRESH_SECONDS = 0.02f;

CElementTypeCounts::CElementTypeCounts() : 
	m_TypeID( UTL_INVAL_SYMBOL_LARGE ), m_nCount( 0 ), m_pDesc( new TextImage( "" ) ) 
{
}

CElementTypeCounts::~CElementTypeCounts()
{
	delete m_pDesc;
}

bool CElementTypeCounts::Less( CElementTypeCounts *const &lhs, CElementTypeCounts *const &rhs )
{
	return lhs->m_TypeID < rhs->m_TypeID;
}

void CElementTypeCounts::UpdateText()
{
	m_pDesc->SetText( CFmtStr( "%s:  %d", m_TypeID.String(), m_nCount ) );
}

struct InstanceEntry_t
{
	DmElementHandle_t	m_hInstance;
	CDmElement			*m_pElement;
};

class CInfoTreeView : public vgui::TreeView
{
	DECLARE_CLASS_SIMPLE( CInfoTreeView, vgui::TreeView );
public:
	CInfoTreeView( CInfoPageLeftPane *parent, const char *panelName );

	void Update( CUtlRBTree< CElementTypeCounts *, int > &rTypeCounts );

protected:

	// functions to override
	// called when a node, marked as "Expand", needs to generate it's child nodes when expanded
	virtual void GenerateChildrenOfNode(int itemIndex);
	
	CUtlVector< InstanceEntry_t > m_Instances;
	int m_nRootItem;
	CInfoPageLeftPane *m_pInfoPageLeftPane;
};

DECLARE_BUILD_FACTORY( CInfoTreeView );

CInfoTreeView::CInfoTreeView( CInfoPageLeftPane *parent, const char *panelName ) :
	BaseClass( (Panel *)parent, panelName ),
	m_pInfoPageLeftPane( parent ),
	m_nRootItem( -1 )
{
}

void CInfoTreeView::Update( CUtlRBTree< CElementTypeCounts *, int > &rTypeCounts )
{
	RemoveAll();

	m_Instances.RemoveAll();
	m_pInfoPageLeftPane->BuildInstanceList( m_Instances );

	// Insert summary node
	int nCount = m_Instances.Count();

	CUtlString title;
	title = CFmtStr( "%d items", nCount );

	KeyValues *root = new KeyValues( "item" );
	root->SetString( "Text", title.String() );
	root->SetInt( "expand", 1 );

	m_nRootItem = AddItem( root, -1 );
}

void CInfoTreeView::GenerateChildrenOfNode(int itemIndex)
{
	if ( itemIndex == m_nRootItem )
	{
		// Just generate first level items
		for ( int i = 0; i < m_Instances.Count(); ++i )
		{
			InstanceEntry_t &entry = m_Instances[ i ];

			KeyValues *item = new KeyValues( "item" );
			item->SetInt( "handle", entry.m_hInstance );
			item->SetString( "Text", entry.m_pElement->GetName() );
			AddItem( item, itemIndex );
			item->deleteThis();
		}
	}
	else
	{
		Assert( 0 );
	}
}

CInfoPageLeftPane::CInfoPageLeftPane( CInfoPage *info, Panel *parent, const char *panelName) : 
	BaseClass( parent, panelName ), m_pInfoPage( info ),
	m_TypeCounts( 0, 0, CElementTypeCounts::Less )
{
	m_pInfo = new TextImage( "" );

	m_sCurrentFilter = "Dags";

	m_pFilter = new ComboBox( this, "Filter", 5, false );
	int nId = m_pFilter->AddItem( "Dags", NULL );
	m_pFilter->AddItem( "Lights", NULL );
	m_pFilter->AddItem( "Cameras", NULL );
	m_pFilter->AddItem( "Shots", NULL );
	m_pFilter->AddItem( "Elements", NULL );
	m_pFilter->ActivateItem( nId );
	m_pFilter->SetText( m_sCurrentFilter.String() );

	m_pInstances = new CInfoTreeView( this, "Instances" );
}

CInfoPageLeftPane::~CInfoPageLeftPane()
{
	delete m_pInfo;

	PurgeCounts();
}

void CInfoPageLeftPane::Paint()
{
	BaseClass::Paint();
	int w = GetWide();

	int xPos = 5;
	int yPos = 5;

	m_pInfo->SetPos( xPos, yPos );
	m_pInfo->SetSize( w, 15 );
	m_pInfo->Paint();
}

void CInfoPageLeftPane::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pInfo->SetFont( pScheme->GetFont( "DefaultVerySmall", false ) );
	m_pInstances->SetFont( pScheme->GetFont( "DefaultVerySmall", false ) );

	LoadControlSettings( "resource/infopage_leftpane.res" );
}

void CInfoPageLeftPane::SetText( char const *pDesc )
{
	m_pInfo->SetText( pDesc );
}


void CInfoPageLeftPane::OnFilterChanged( char const *pFilterText )
{
	m_sCurrentFilter = pFilterText;
	Refresh( m_hClip );
}

void CInfoPageLeftPane::PurgeCounts()
{
	for ( int i = m_TypeCounts.FirstInorder(); i != m_TypeCounts.InvalidIndex(); i = m_TypeCounts.NextInorder( i ) )
	{
		delete m_TypeCounts[ i ];
	}

	m_TypeCounts.Purge();

}

void CInfoPageLeftPane::GatherElementTypes( const CDmElement *pCurrent )
{
	if ( !pCurrent )
		return;

	DmElementHandle_t handle = pCurrent->GetHandle();
	if ( m_Refresh.m_Visited.Find( handle ) != m_Refresh.m_Visited.InvalidIndex() )
		return;
	m_Refresh.m_Visited.Insert( handle );

	CElementTypeCounts search;
	search.m_TypeID = pCurrent->GetType();
	int idx = m_TypeCounts.Find( &search );
	if ( idx == m_TypeCounts.InvalidIndex() )
	{
		CElementTypeCounts *newElement = new CElementTypeCounts;
		newElement->m_TypeID = search.m_TypeID;

		idx = m_TypeCounts.Insert( newElement );
	}

	CElementTypeCounts *update = m_TypeCounts[ idx ];

	update->m_nCount++;
	update->m_Instances.AddToTail( pCurrent->GetHandle() );

	// Now iterate children
	for ( const CDmAttribute *pAttr = pCurrent->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
	{
		Assert( pAttr );
		switch ( pAttr->GetType() )
		{
		default:
			break;
		case AT_ELEMENT:
			{
				const CDmElement *pElement = pAttr->GetValueElement<CDmElement>();
				if ( pElement )
				{
					m_Refresh.m_WorkItems.AddToTail( pElement->GetHandle() );
				}
			}
			break;
		case AT_ELEMENT_ARRAY:
			{
				CDmrElementArrayConst<> array( pAttr );
				for ( int i = 0; i < array.Count(); ++i )
				{
					const CDmElement *pElement = array[ i ];
					if ( pElement )
					{
						m_Refresh.m_WorkItems.AddToTail( pElement->GetHandle() );
					}
				}
			}
			break;
		}
	}
}

void CInfoPageLeftPane::OnTick()
{
	if ( !m_hClip.Get() )
	{
		ivgui()->RemoveTickSignal( GetVPanel() );
		m_Refresh.m_bRefreshing = false;
		SetText( "" );
		return;
	}

	SetText( CFmtStr( "%s: %s (refreshing...)", 
		m_hClip->GetName(), 
		Q_pretifymem( m_Refresh.m_nMemory, 3 ) ) );

	float flStartTime = Plat_FloatTime();

	int nCount = m_Refresh.m_WorkItems.Count();
	while ( nCount > 0 )
	{
		float flElapsed = Plat_FloatTime() - flStartTime;
		if ( flElapsed >= MAX_REFRESH_SECONDS )
			break;

		CDmElement *pElement = g_pDataModel->GetElement( m_Refresh.m_WorkItems[ nCount - 1 ] );
		m_Refresh.m_WorkItems.Remove( nCount - 1 );

		GatherElementTypes( pElement );
		nCount = m_Refresh.m_WorkItems.Count();
	}

	if ( !nCount )
	{
		SetText( CFmtStr( "%s: %s", 
			m_hClip->GetName(), 
			Q_pretifymem( m_Refresh.m_nMemory, 3 ) ) );
		m_pInstances->Update( m_TypeCounts );
		ivgui()->RemoveTickSignal( GetVPanel() );
		m_Refresh.m_bRefreshing = false;
	}
}

void CInfoPageLeftPane::Refresh( CDmeClip *pClip )
{
	m_hClip = pClip;

	PurgeCounts();
	if ( !pClip )
	{
		m_pInstances->RemoveAll();
		m_pInfo->SetText( "" );
		return;
	}

	// Gather memory data for clip
	int nMemory = pClip->EstimateMemoryUsage( TD_DEEP );
	SetText( CFmtStr( "%s: %s (refreshing)", pClip->GetName(), Q_pretifymem( nMemory, 3 ) ) );

	m_Refresh.m_bRefreshing = true;
	m_Refresh.m_Visited.RemoveAll();
	m_Refresh.m_WorkItems.RemoveAll();
	m_Refresh.m_WorkItems.AddToTail( pClip->GetHandle() );
	m_Refresh.m_nMemory = nMemory;
	ivgui()->AddTickSignal( GetVPanel(), 0 );
}

void CInfoPageLeftPane::OnTreeViewItemSelected()
{
	if ( m_pInstances->GetSelectedItemCount() <= 0 )
		return;

	int nSelectedItemID = m_pInstances->GetFirstSelectedItem();
	KeyValues *data = m_pInstances->GetItemData( nSelectedItemID );
	if ( !data )
		return;

	DmElementHandle_t hData = ( DmElementHandle_t )( data->GetInt( "handle" ) );
	CDmElement *pElement = g_pDataModel->GetElement( hData );
	if ( pElement )
	{
		m_pInfoPage->GetRightPanel()->UpdateInfo( pElement );
	}
}

void CInfoPageLeftPane::BuildInstanceList( CUtlVector< InstanceEntry_t > &list )
{
	CUtlSymbolLarge symId = UTL_INVAL_SYMBOL_LARGE;

	if ( m_sCurrentFilter == "Dags" )
	{
		symId = CDmeDag::GetStaticTypeSymbol();
	}
	else if ( m_sCurrentFilter == "Lights" )
	{
		symId = CDmeLight::GetStaticTypeSymbol();
	}
	else if ( m_sCurrentFilter == "Shots" )
	{
		symId = CDmeFilmClip::GetStaticTypeSymbol();
	}
	else if ( m_sCurrentFilter == "Cameras" )
	{
		symId = CDmeCamera::GetStaticTypeSymbol();
	}
	else if ( m_sCurrentFilter == "Elements" )
	{
		symId = CDmElement::GetStaticTypeSymbol();
	}

	Assert( symId != UTL_INVAL_SYMBOL_LARGE );

	for ( int i = m_TypeCounts.FirstInorder(); i != m_TypeCounts.InvalidIndex() ; i = m_TypeCounts.NextInorder( i ) )
	{
		const CElementTypeCounts *items = m_TypeCounts[ i ];
		for ( int i = 0; i < items->m_Instances.Count(); ++i )
		{
			DmElementHandle_t hInstance = items->m_Instances[ i ];
			CDmElement *pElement = g_pDataModel->GetElement( hInstance );
			if ( pElement && pElement->IsA( symId ) )
			{
				InstanceEntry_t &entry = list[ list.AddToTail() ];
				entry.m_hInstance = hInstance;
				entry.m_pElement = pElement;
			}
		}
	}
}

CInfoPageRightPane::CInfoPageRightPane( CInfoPage *info, Panel *parent, const char *panelName) : 
	BaseClass( parent, panelName ), m_pInfoPage( info )
{
	m_pInstanceInfo = new RichText( this, "Info" );
	m_pInstanceInfo->AddActionSignalTarget( this );
}

CInfoPageRightPane::~CInfoPageRightPane()
{
}

void CInfoPageRightPane::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/infopage_rightpane.res" );
}

void CInfoPageRightPane::UpdateInfo( CDmElement *pElement )
{
	m_pInstanceInfo->SetText( "" );

	m_hElement = pElement;

	if ( !pElement )
		return;

	//	m_pInstanceInfo->AddItem( pName, NULL );
	m_pInstanceInfo->InsertColorChange( Color( 255, 255, 0, 255 ) );
	m_pInstanceInfo->InsertString( CFmtStr( "Name:  %s\n", pElement->GetName() ) );
	m_pInstanceInfo->InsertColorChange( Color( 255, 255, 255, 255 ) );
	m_pInstanceInfo->InsertString( CFmtStr( "Type:  %s\n", pElement->GetTypeString() ) );
	m_pInstanceInfo->InsertColorChange( Color( 0, 255, 0, 255 ) );
	m_pInstanceInfo->InsertString( CFmtStr( "Memory:  %s\n", Q_pretifymem( pElement->EstimateMemoryUsage( TD_DEEP ), 3 ) ) );
	// Build list of ancestors, etc.
}

void CInfoPageRightPane::Refresh( CDmeClip *pClip )
{
}

CInfoPage::CInfoPage( Panel *parent, char const *pchName ) :
	BaseClass( parent, pchName ),
	m_pDoc( NULL )
{
	SetPaintEnabled( true );

	g_pMovieMaker->AddDocumentChangedListener( this );

	m_pVerticalSplitter = new vgui::Splitter( this, "Splitter", SPLITTER_MODE_VERTICAL, 1 );

	Panel *left = m_pVerticalSplitter->GetChild( 0 );
	Panel *right = m_pVerticalSplitter->GetChild( 1 );

	m_pLeftPane = SETUP_PANEL( new CInfoPageLeftPane( this, left, "LeftPane" ) );
	m_pRightPane = SETUP_PANEL( new CInfoPageRightPane( this, right, "RightPane" ) );
}

CInfoPage::~CInfoPage()
{
}

CInfoPageLeftPane *CInfoPage::GetLeftPane()
{
	return m_pLeftPane;
}

CInfoPageRightPane *CInfoPage::GetRightPanel()
{
	return m_pRightPane;
}


void CInfoPage::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	LoadControlSettings( "resource/infopage.res" );
	m_pVerticalSplitter->SetAutoResize( PIN_TOPLEFT, AUTORESIZE_DOWNANDRIGHT, 0, 0, 0, 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CInfoPage::OnDocumentChanged( KeyValues *data )
{
	// Reset animation sets
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
	if ( m_pDoc )
	{
		m_pDoc->AddDataChangedListener( this );
		m_pDoc->AddSelectedClipChangedListenter( this );
	}
}

void CInfoPage::OnSelectedClipChanged()
{
	// See if there's only one clip selected and we're not locked
	//	if ( m_pLockButton->IsSelected() )
	//		return;

	if ( !m_pDoc )
		return;

	CUtlVector< CDmeFilmClip * > selected;
	m_pDoc->GetSelectedClips( SELECT_MOVIE, selected );
	if ( selected.Count() < 1 )
		return;

	CDmeFilmClip *sel = selected[ 0 ];
	Assert( sel );
	if ( !sel )
		return;

	if ( m_hClip == sel )
		return;

	m_hClip = sel;
	FullRefresh();
}

void CInfoPage::FullRefresh()
{
	m_pLeftPane->Refresh( m_hClip );
	m_pRightPane->Refresh( m_hClip );
}

void CInfoPage::OnDataChanged( KeyValues *params )
{
	int nNotifyFlags = params->GetInt( "notifyFlags" );
	if ( !( nNotifyFlags & NOTIFY_CHANGE_MASK ) )
		return;

	FullRefresh();
}