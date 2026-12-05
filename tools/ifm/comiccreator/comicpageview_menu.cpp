//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "comicbookcontroller.h"
#include "comicbooklogging.h"
#include "dmecomicmetaobject.h"
#include "dmecomicballoon.h"
#include "dmecomicpanel.h"
#include "dmecomicpath.h"
#include "dmecomicpoint.h"
#include "comicsfmhelper.h"
#include "dmecomicsettings.h"
#include "comicalignment.h"
#include "comicpagetransportview.h"
#include "comicpagetransportpage.h"
#include "comictemplatecontroller.h"
#include "tier1/KeyValues.h"
#include "vgui_controls/Menu.h"

#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

using namespace vgui;

//-----------------------------------------------------------------------------

vgui::Menu *CComicPageView::CreateFontFaceMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_FontFace" );
	int id = 0;
	int countSelection = m_SelectedObjects.Count(); 
	bool singleSelectedAndBalloon = countSelection == 1 ? m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() : false;

	CUtlVector<char*, CUtlMemory<char*, int> > outStrings;
	const char *inString = CDmeComicSettings::MenuFontFaceNames();

	V_SplitString( inString, ",", outStrings );
	for( int i = 0; i < outStrings.Count(); i++ )
	{
		id = returnMenu->AddMenuItem(outStrings[ i ] , new KeyValues( "FontFaceName", "name", outStrings[ i ] ), this );
		returnMenu->SetItemEnabled( id, singleSelectedAndBalloon );
	}
	outStrings.PurgeAndDeleteElements();

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateFontSizeMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_FontSize" );
	int id = 0;
	int countSelection = m_SelectedObjects.Count(); 
	bool singleSelectedAndBalloon = countSelection == 1 ? m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() : false;

	id = returnMenu->AddMenuItem( "#CC_Menu_FontBigger", new KeyValues( "FontDelta", "delta", +1.0 ), this );
	returnMenu->SetItemEnabled( id, singleSelectedAndBalloon );
	id = returnMenu->AddMenuItem( "#CC_Menu_FontSmaller", new KeyValues( "FontDelta", "delta", -1.0 ), this );
	returnMenu->SetItemEnabled( id, singleSelectedAndBalloon );
	returnMenu->AddSeparator();

	CUtlVector<char*, CUtlMemory<char*, int> > outStrings;
	const char *inString = CDmeComicSettings::MenuFontSizes();
	// "9,10,11,12,13,14,18,24,36,48,64,72,96,144";

	V_SplitString( inString, ",", outStrings );
	for( int i = 0; i < outStrings.Count(); i++ )
	{
		float currentSize = atof( outStrings[ i ]);
		id = returnMenu->AddMenuItem(outStrings[ i ] , new KeyValues( "FontSize", "size", currentSize ), this );
		returnMenu->SetItemEnabled( id, singleSelectedAndBalloon );
	}
	outStrings.PurgeAndDeleteElements();

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateFrameSizeMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_FrameSize" );
	int id = 0;
	int countSelection = m_SelectedObjects.Count(); 

	id = returnMenu->AddMenuItem( "#CC_Menu_FrameBigger", new KeyValues( "FrameDelta", "delta", +1.0 ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	id = returnMenu->AddMenuItem( "#CC_Menu_FrameSmaller", new KeyValues( "FrameDelta", "delta", -1.0 ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	returnMenu->AddSeparator();

	CUtlVector<char*, CUtlMemory<char*, int> > outStrings;
	const char *inString = CDmeComicSettings::MenuFrameSizes();
	// "9,10,11,12,13,14,18,24,36,48,64,72,96,144";

	V_SplitString( inString, ",", outStrings );
	for( int i = 0; i < outStrings.Count(); i++ )
	{
		float currentSize = atof( outStrings[ i ]);
		id = returnMenu->AddMenuItem(outStrings[ i ] , new KeyValues( "FrameSize", "size", currentSize ), this );
		returnMenu->SetItemEnabled( id, countSelection > 0 );
	}
	outStrings.PurgeAndDeleteElements();

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateFormatMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Format" );
	int id = 0;
	
	int countSelection = m_SelectedObjects.Count(); 
	bool singleSelectedAndBalloon = countSelection == 1 ? m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() : false;

	if( singleSelectedAndBalloon )
	{
		returnMenu->AddCascadingMenuItem( "#CC_Menu_FontSize", this, CreateFontSizeMenu( m_hContextMenu ) );
		returnMenu->AddSeparator();
		returnMenu->AddCascadingMenuItem( "#CC_Menu_FontFace", this, CreateFontFaceMenu( m_hContextMenu ) );
		id = returnMenu->AddMenuItem( "#CC_Menu_Bold", new KeyValues( "ToggleSelectedTextBold" ), this );
		returnMenu->SetItemEnabled( id, currentMode == COMIC_TEXT_MODE );
		id = returnMenu->AddMenuItem( "#CC_Menu_Italic", new KeyValues( "ToggleSelectedTextItalic" ), this );
		returnMenu->SetItemEnabled( id, currentMode == COMIC_TEXT_MODE );
		returnMenu->AddSeparator();
	}

	if( !singleSelectedAndBalloon )
	{
		id = returnMenu->AddMenuItem( "#CC_Menu_ToggleUseBackground", new KeyValues( "ToggleUseBackground" ), this );
		returnMenu->SetItemEnabled( id, countSelection > 0 );
	}
	id = returnMenu->AddMenuItem( "#CC_Menu_BackgroundColor", new KeyValues( "SetBackgroundColor" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	returnMenu->AddSeparator();

	returnMenu->SetItemEnabled( id, countSelection > 0 );
	id = returnMenu->AddMenuItem( "#CC_Menu_ToggleUseFrame", new KeyValues( "ToggleUseFrame" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	id = returnMenu->AddCascadingMenuItem( "#CC_Menu_FrameSize", this, CreateFrameSizeMenu( m_hContextMenu ) );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	id = returnMenu->AddMenuItem( "#CC_Menu_FrameColor", new KeyValues( "SetFrameColor" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	returnMenu->AddSeparator();

	id = returnMenu->AddMenuItem( "#CC_Menu_ForegroundColor", new KeyValues( "SetForegroundColor" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 0 );
	
	return returnMenu;
}

//-----------------------------------------------------------------------------

vgui::Menu *CComicPageView::CreateEditMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Edit" );
	int id = 0;
	
	id = returnMenu->AddMenuItem( "#CC_Menu_Cut", new KeyValues( "Cut" ), this );
	returnMenu->SetItemEnabled( id, currentMode == COMIC_LAYOUT_MODE );
	id = returnMenu->AddMenuItem( "#CC_Menu_Copy", new KeyValues( "Copy" ), this );
	returnMenu->SetItemEnabled( id, currentMode == COMIC_LAYOUT_MODE );
	id = returnMenu->AddMenuItem( "#CC_Menu_Paste", new KeyValues( "Paste" ), this );
	returnMenu->SetItemEnabled( id, currentMode == COMIC_LAYOUT_MODE );
	id = returnMenu->AddMenuItem( "#CC_Menu_Delete", new KeyValues( "Delete" ), this );
	returnMenu->SetItemEnabled( id, currentMode == COMIC_LAYOUT_MODE );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_SelectAll", new KeyValues( "SelectAll" ), this );
	returnMenu->SetItemEnabled( id, currentMode == COMIC_LAYOUT_MODE );
	return returnMenu;
}

vgui::Menu *CComicPageView::CreateArrangeMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Arrange" );
	int countSelection = m_SelectedObjects.Count(); 
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_BringToFront", new KeyValues( "BringToFront" ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_SendToBack", new KeyValues( "SendToBack" ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignLeftEdges", new KeyValues( "AlignLeftEdges" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignRightEdges", new KeyValues( "AlignRightEdges" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignTopEdges", new KeyValues( "AlignTopEdges" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignBottomEdges", new KeyValues( "AlignBottomEdges" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignVerticalCenters", new KeyValues( "AlignVerticalCenters" ), this);
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_AlignHorizontalCenters", new KeyValues( "AlignHorizontalCenters" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_MakeCenteredRow", new KeyValues( "MakeCenteredRow" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_MakeCenteredColumn", new KeyValues( "MakeCenteredColumn" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_MakeSameWidth", new KeyValues( "MakeSameWidth" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_MakeSameHeight", new KeyValues( "MakeSameHeight" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_MakeSameSize", new KeyValues( "MakeSameSize" ), this );
	returnMenu->SetItemEnabled( id, countSelection > 1 );
	return returnMenu;
}

vgui::Menu *CComicPageView::CreateExportMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Export" );
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_ExportLowResPNG", new KeyValues( "ExportLowResPNG" ), this );
	returnMenu->SetItemEnabled( id, true );
	
	return returnMenu;
}

vgui::Menu *CComicPageView::CreateBalloonShapeMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_BalloonShape" );
	int countSelection = m_SelectedObjects.Count(); 
	bool singleSelectedAndBalloon = countSelection == 1 ? m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() : false;
	int id = 0;

	for( int i = 0; i < CComicTemplateController::SharedTemplates()->GetBalloonTemplates().Count(); i++ )
	{
		const char *currentName = CComicTemplateController::SharedTemplates()->GetBalloonTemplates()[i]->GetName();
		if( currentName )
		{
			id = returnMenu->AddMenuItem( currentName, new KeyValues( "BalloonShape", "shape", currentName ), this );
			returnMenu->SetItemEnabled( id, singleSelectedAndBalloon );
		}
	}
	
	return returnMenu;
}

vgui::Menu *CComicPageView::CreateSplitMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_SplitPanel" );
	int countSelection = m_SelectedObjects.Count(); 
	int id = 0;

	id = returnMenu->AddMenuItem( "1x2", new KeyValues( "SplitPanelMByN", "columns", 1, "rows", 2 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "1x3", new KeyValues( "SplitPanelMByN", "columns", 1, "rows", 3 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "1x4", new KeyValues( "SplitPanelMByN", "columns", 1, "rows", 4 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "2x1", new KeyValues( "SplitPanelMByN", "columns", 2, "rows", 1 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "2x2", new KeyValues( "SplitPanelMByN", "columns", 2, "rows", 2 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "2x3", new KeyValues( "SplitPanelMByN", "columns", 2, "rows", 3 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "2x4", new KeyValues( "SplitPanelMByN", "columns", 2, "rows", 4 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "3x1", new KeyValues( "SplitPanelMByN", "columns", 3, "rows", 1 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "3x2", new KeyValues( "SplitPanelMByN", "columns", 3, "rows", 2 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "3x3", new KeyValues( "SplitPanelMByN", "columns", 3, "rows", 3 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "3x4", new KeyValues( "SplitPanelMByN", "columns", 3, "rows", 4 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "4x1", new KeyValues( "SplitPanelMByN", "columns", 4, "rows", 1 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "4x2", new KeyValues( "SplitPanelMByN", "columns", 4, "rows", 2 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "4x3", new KeyValues( "SplitPanelMByN", "columns", 4, "rows", 3 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );
	id = returnMenu->AddMenuItem( "4x4", new KeyValues( "SplitPanelMByN", "columns", 4, "rows", 4 ), this );
	returnMenu->SetItemEnabled( id, countSelection == 1 );

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateVerticalMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_VerticalAlignment" );
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_Vertical_Top", new KeyValues( "VerticalAlignment", "alignment", Top_VerticalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Vertical_Middle", new KeyValues( "VerticalAlignment", "alignment", Middle_VerticalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Vertical_Bottom", new KeyValues( "VerticalAlignment", "alignment", Bottom_VerticalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateHorizontalMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_HorizontalAlignment" );
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_Horizontal_Left", new KeyValues( "HorizontalAlignment", "alignment", Left_HorizontalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Horizontal_Center", new KeyValues( "HorizontalAlignment", "alignment", Center_HorizontalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Horizontal_Right", new KeyValues( "HorizontalAlignment", "alignment", Right_HorizontalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	id = returnMenu->AddMenuItem( "#CC_Menu_Horizontal_Justify", new KeyValues( "HorizontalAlignment", "alignment", Justified_HorizontalAlignment ), this );
	returnMenu->SetItemEnabled( id, true );
	return returnMenu;
}

//=============================================================================

vgui::Menu *CComicPageView::CreatePanelMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Panel" );
	int selectionCount = m_SelectedObjects.Count(); 
	int id = 0;

	id = returnMenu->AddMenuItem( "#CC_Menu_ResetFOVValue", new KeyValues( "ResetFOVValueOfPanel" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddCascadingMenuItem( "#CC_Menu_SplitPanel", this, CreateSplitMenu( m_hContextMenu ) );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_GotoAssociatedTimeInShot", new KeyValues( "GotoTimeInShot" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	id = returnMenu->AddMenuItem( "#CC_Menu_RefreshPanel", new KeyValues( "RefreshContentsOfPanel" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_EnterSingleEditMode", new KeyValues( "EnterSingleEditMode" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 && currentMode == COMIC_LAYOUT_MODE );
	id = returnMenu->AddMenuItem( "#CC_Menu_Properties", new KeyValues( "ShowPropertiesInMovieMaker" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );

	return returnMenu;
}

vgui::Menu *CComicPageView::CreateBalloonMenu( vgui::Menu *parentMenu, ComicEditorMode_t currentMode )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Balloon" );
	int selectionCount = m_SelectedObjects.Count(); 
	int id = 0;

	returnMenu->AddCascadingMenuItem( "#CC_Menu_BalloonShape", this, CreateBalloonShapeMenu( m_hContextMenu ) );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddSeparator();
	returnMenu->AddCascadingMenuItem( "#CC_Menu_VerticalAlignment", this, CreateHorizontalMenu( m_hContextMenu ) );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddCascadingMenuItem( "#CC_Menu_HorizontalAlignment", this, CreateVerticalMenu( m_hContextMenu ) );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );
	returnMenu->AddSeparator();
	id = returnMenu->AddMenuItem( "#CC_Menu_EnterSingleEditMode", new KeyValues( "EnterSingleEditMode" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 && currentMode == COMIC_LAYOUT_MODE  );
	id = returnMenu->AddMenuItem( "#CC_Menu_Properties", new KeyValues( "ShowPropertiesInMovieMaker" ), this );
	returnMenu->SetItemEnabled( id, selectionCount == 1 );

	return returnMenu;
}

//-----------------------------------------------------------------------------

vgui::Menu *CComicPageView::CreatePageMenu( vgui::Menu *parentMenu )
{
	vgui::Menu *returnMenu = new vgui::Menu( parentMenu, "#CC_Menu_Page" );
	CComicBookController *controller = CComicBookController::SharedController();
	CComicPageTransportPage *transportPage = controller->GetPageTransportPage();

	int id = 0;
	char addPageString[255];
	char localizedString[100];
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	CComicVGUIHelper::Localize( "#CC_Menu_CreateNewPage", 100, localizedString );
	V_snprintf( addPageString, 255, "%s (%dx%d)", localizedString, 
		pSettings->GetDefaultPageWidthInPixel(), 
		pSettings->GetDefaultPageHeightInPixel());
	
	id = returnMenu->AddMenuItem( addPageString, new KeyValues( "CreateNewPage" ), transportPage );
	returnMenu->AddCascadingMenuItem( "#CC_Menu_AddPage", this, CComicPageTransportView::CreateAddPageMenu( m_hContextMenu, transportPage) );
	returnMenu->AddCascadingMenuItem( "#CC_Menu_GoPage", this, CComicPageTransportView::CreatePageGoMenu( m_hContextMenu, transportPage) );
	
	return returnMenu;
}

//-----------------------------------------------------------------------------

void CComicPageView::UpdateContextMenuWhenNoContentYet()
{
	ResetContextMenu();
	m_hContextMenu = new vgui::Menu( this, "#CC_ContextMenu_PageView" );
	int id = 0;

	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicBook *comicBook = controller->GetActiveComicBook();

	if( comicBook )
	{
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_CreateNewPage", new KeyValues( "AddPageAfterSelectedPage" ), this );	
	}
	else
	{
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_CreateComic", new KeyValues( "CreateComic" ), this );
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::UpdateContextMenuWithMode( ComicEditorMode_t currentMode )
{
	ResetContextMenu();
	m_hContextMenu = new vgui::Menu( this, "#CC_ContextMenu_PageView" );

	int selectionCount = m_SelectedObjects.Count(); 
	CComicBookController *controller = CComicBookController::SharedController();
	int id = 0;

	if( currentMode == COMIC_LAYOUT_MODE )
	{
		// id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddPanel", new KeyValues( "AddNewPanel" ), this );
		// m_hContextMenu->SetItemEnabled( id, controller->CanSelectPanelsInLayoutMode() );
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddPanel", new KeyValues( "SelectContentForPanel" ), this );
		m_hContextMenu->SetItemEnabled( id, controller->CanSelectPanelsInLayoutMode() );

		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddBalloon", new KeyValues( "AddNewBalloon" ), this );
		m_hContextMenu->SetItemEnabled( id, controller->CanSelectBalloonsInLayoutMode() );
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_Remove", new KeyValues( "Delete" ), this );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );

		m_hContextMenu->AddSeparator();
		if( selectionCount == 1 && m_SelectedObjects.Head()->IsA< CDmeComicPanel >() )
		{
			m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Panel", this, CreatePanelMenu( m_hContextMenu, currentMode ) );
		}
		if( selectionCount == 1 && m_SelectedObjects.Head()->IsA< CDmeComicBalloon >() )
		{
			m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Balloon", this, CreateBalloonMenu( m_hContextMenu, currentMode ) );
		}

		m_hContextMenu->AddSeparator();
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Edit", this, CreateEditMenu( m_hContextMenu, currentMode ) );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Format", this, CreateFormatMenu( m_hContextMenu, currentMode ) );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Arrange", this, CreateArrangeMenu( m_hContextMenu ) );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Page", this, CreatePageMenu( m_hContextMenu ) );
		m_hContextMenu->SetItemEnabled( id, true );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Export", this, CreateExportMenu( m_hContextMenu ) );
	}
	else if( currentMode == COMIC_TEXT_MODE )
	{
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddBalloon", new KeyValues( "AddNewBalloon" ), this );
		m_hContextMenu->AddSeparator();
		m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Balloon", this, CreateBalloonMenu( m_hContextMenu, currentMode ) );
		m_hContextMenu->AddSeparator();
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Edit", this, CreateEditMenu( m_hContextMenu, currentMode ) );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Format", this, CreateFormatMenu( m_hContextMenu, currentMode ) );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Arrange", this, CreateArrangeMenu( m_hContextMenu ) );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );
		id = m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Export", this, CreateExportMenu( m_hContextMenu ) );
	}
	else if( currentMode == COMIC_CONTENT_MODE )
	{
		m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Panel", this, CreatePanelMenu( m_hContextMenu, currentMode ) );
		m_hContextMenu->AddSeparator();
		m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Edit", this, CreateEditMenu( m_hContextMenu, currentMode ) );
		m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Arrange", this, CreateArrangeMenu( m_hContextMenu ) );
		m_hContextMenu->SetItemEnabled( id, selectionCount > 0 );
		m_hContextMenu->AddCascadingMenuItem( "#CC_Menu_Export", this, CreateExportMenu( m_hContextMenu ) );
	}
	m_hContextMenu->AddSeparator();
	id = m_hContextMenu->AddCheckableMenuItem( "#CC_Menu_ToggleEditorHUD", new KeyValues( "ToggleOverlayVisibilityRespectMode", "respectMode", 0 ), this );
	m_hContextMenu->SetMenuItemChecked( id, controller->GetEditorOverlayIsVisible() );

	id = m_hContextMenu->AddMenuItem( "#CC_Menu_ComicSettings", new KeyValues( "ShowComicSettingsInMovieMaker" ), this );
}

//-----------------------------------------------------------------------------

void CComicPageView::UpdateSingleEditContextMenuWithMode( ComicEditorMode_t currentMode )
{
	ResetContextMenu();
	if( m_SingleEditSelectedObject )
	{
		m_hContextMenu = new vgui::Menu( this, "#CC_ContextMenu_PageView" );

		CDmeComicPoint *selectedPoint = GetSelectedPoint();
		bool hasSelectedPoint = (selectedPoint != NULL);
		bool canDeleteSelectedPoint =  GetSingleEditSelectedObject()->GetPath()->CanRemovePoint( selectedPoint );
		bool selectedPointIsTailPoint = selectedPoint ? selectedPoint->GetIsTailPoint() : false;

		int id = 0;
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_RemovePoint", new KeyValues( "SingleEditRemovePoint" ), this );
		m_hContextMenu->SetItemEnabled( id, hasSelectedPoint && canDeleteSelectedPoint );
		m_hContextMenu->AddSeparator();
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddLine", new KeyValues( "SingleEditAddLine" ), this );
		m_hContextMenu->SetItemEnabled( id, true );
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddCurve", new KeyValues( "SingleEditAddCurve" ), this );
		m_hContextMenu->SetItemEnabled( id, true );
		m_hContextMenu->AddSeparator();
		if( selectedPoint )
		{
			if( !selectedPoint->IsLineTo() )
			{
				id = m_hContextMenu->AddMenuItem( "#CC_Menu_ChangeToLine", new KeyValues( "SingleEditChangeToLine" ), this);
				m_hContextMenu->SetItemEnabled( id, hasSelectedPoint );
			}
			if( !selectedPoint->IsCurveTo() )
			{
				id = m_hContextMenu->AddMenuItem( "#CC_Menu_ChangeToCurve", new KeyValues( "SingleEditChangeToCurve" ), this );
				m_hContextMenu->SetItemEnabled( id, hasSelectedPoint );
			}
			if( GetSingleEditSelectedObject()->IsA< CDmeComicBalloon >() )
			{
				if( selectedPointIsTailPoint )
				{
					id = m_hContextMenu->AddMenuItem( "#CC_Menu_RemoveTailPoint", new KeyValues( "SingleEditRemoveTailPoint" ), this );
					m_hContextMenu->SetItemEnabled( id, hasSelectedPoint );
				}
				else
				{
					id = m_hContextMenu->AddMenuItem( "#CC_Menu_MakeTailPoint", new KeyValues( "SingleEditMakeTailPoint" ), this );
					m_hContextMenu->SetItemEnabled( id, hasSelectedPoint );
				}
			}
		}
		
		m_hContextMenu->AddSeparator();
		id = m_hContextMenu->AddMenuItem( "Experimental Export", new KeyValues( "SingleEditExperimentalExport" ), this );
		m_hContextMenu->SetItemEnabled( id, true );
		id = m_hContextMenu->AddMenuItem( "Experimental Import", new KeyValues( "SingleEditExperimentalImport" ), this );
		m_hContextMenu->SetItemEnabled( id, true );

		m_hContextMenu->AddSeparator();
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_ExitSingleEditMode", new KeyValues( "SingleEditExitSingleEditMode" ), this );
		m_hContextMenu->SetItemEnabled( id, true );
	}

}

//-----------------------------------------------------------------------------

void CComicPageView::HandlePotentialStillOpenContextMenu()
{
	if(m_hContextMenu != NULL && m_hContextMenu->IsVisible()) 
	{
		m_hContextMenu->SetVisible(false);
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::ResetContextMenu()
{
	if ( m_hContextMenu.Get() ) 
	{
		delete m_hContextMenu.Get();
		m_hContextMenu = NULL;
	}
}

//-----------------------------------------------------------------------------

void CComicPageView::OnOpenContextMenu()
{
	if( !GetPage() )
	{
		UpdateContextMenuWhenNoContentYet();
	}
	else if( IsInSingleEditSelectionMode() )
	{
		UpdateSingleEditContextMenuWithMode( CComicBookController::Mode());
	}
	else 
	{
		UpdateContextMenuWithMode( CComicBookController::Mode() );
	}	
	CComicSFMHelper::PlaceContextMenuInMovieMaker( this, m_hContextMenu.Get(), NULL );
}

//-----------------------------------------------------------------------------

void CComicPageView::OnOpenNewElementMenu()
{
	ResetContextMenu();
	m_hContextMenu = new vgui::Menu( this, "#CC_ContextMenu_PageView" );
	int id = 0;

	if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		CComicBookController *controller = CComicBookController::SharedController();
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddPanel", new KeyValues( "AddNewPanel" ), this );
		m_hContextMenu->SetItemEnabled( id, controller->CanSelectPanelsInLayoutMode() );
		id = m_hContextMenu->AddMenuItem( "#CC_Menu_AddBalloon", new KeyValues( "AddNewBalloon" ), this );
		m_hContextMenu->SetItemEnabled( id, controller->CanSelectBalloonsInLayoutMode() );

		CComicSFMHelper::PlaceContextMenuInMovieMaker( this, m_hContextMenu.Get(), NULL );
	}
}