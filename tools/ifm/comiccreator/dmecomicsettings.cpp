//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "dmecomicsettings.h"
#include "comicbookcontroller.h"
#include "comicbookdefines.h"
#include "comicmodelfactory.h"
#include "comicrendertask.h"
#include "comicbooklogging.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "datamodel/dmattribute.h"
#include "movieobjects/dmeusersettings.h"
#include "datamodel/dmvar.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicSettings, CDmeComicSettings );


//-----------------------------------------------------------------------------

void CDmeComicSettings::OnConstruction()
{
	m_nDefaultPageWidthInPixel.InitAndSet( this, "defaultPageWidthInPixel", 1920, FATTRIB_HAS_CALLBACK );
	m_nDefaultPageHeightInPixel.InitAndSet( this, "defaultPageHeightInPixel", 1080, FATTRIB_HAS_CALLBACK );

	m_flDefaultPanelSizeFactor.InitAndSet( this, "defaultPanelSizeFactor", 0.45 );
	m_DefaultPanelBackgroundColor.Init( this, "defaultPanelBackgroundColor" );
	m_DefaultPanelBackgroundColor.Set( Color(255, 255, 255, 255) );
	m_bDefaultPanelUseBackground.InitAndSet( this, "defaultPanelUseBackground", true );
	m_DefaultPanelFrameColor.Init( this, "defaultPanelFrameColor" );
	m_DefaultPanelFrameColor.Set( Color(0, 0, 0, 255) );
	m_flDefaultPanelFrameWidth.InitAndSet( this, "defaultPanelFrameWidth", 5.0 );
	m_DefaultPanelForegroundColor.Init( this, "defaultPanelForegroundColor" );
	m_DefaultPanelForegroundColor.Set( Color(0, 0, 0, 255) );
	m_bDefaultPanelUseFrame.InitAndSet( this, "defaultPanelUseFrame", true );
	m_flPanelSplitDistance.InitAndSet( this, "panelSplitDistance", 10.0 );

	m_flDefaultBalloonSizeFactor.InitAndSet( this, "defaultBalloonSizeFactor", 0.45 );
	m_DefaultBalloonBackgroundColor.Init( this, "defaultBalloonBackgroundColor" );
	m_DefaultBalloonBackgroundColor.Set( Color(255, 255, 255, 255) );
	m_bDefaultBalloonUseBackground.InitAndSet( this, "defaultBalloonUseBackground", true );
	m_DefaultBalloonFrameColor.Init( this, "defaultBalloonFrameColor" );
	m_DefaultBalloonFrameColor.Set( Color(0, 0, 0, 255) );
	m_flDefaultBalloonFrameWidth.InitAndSet( this, "defaultBalloonFrameWidth", 6.0 );
	m_DefaultBalloonForegroundColor.Init( this, "defaultBalloonForegroundColor" );
	m_DefaultBalloonForegroundColor.Set( Color(0, 0, 0, 255) );
	m_bDefaultBalloonUseFrame.InitAndSet( this, "defaultBalloonUseFrame", true );

	m_DefaultBalloonFontFaceName.Init( this, "defaultBalloonFontFaceName", FATTRIB_HAS_CALLBACK );
	m_DefaultBalloonFontFaceName.Set( "Comic Sans MS" );
	m_flDefaultBalloonFontSize.InitAndSet( this, "defaultBalloonFontSize", 14.0 , FATTRIB_HAS_CALLBACK );
	m_bDefaultBallooonFontIsBold.InitAndSet( this, "defaultBalloonFontIsBold", false, FATTRIB_HAS_CALLBACK );
	m_bDefaultBallooonFontIsItalic.InitAndSet( this, "defaultBalloonFontIsItalic", false, FATTRIB_HAS_CALLBACK );

	m_CurrentTextStyle.Init( this , "currentTextStyle", FATTRIB_HIDDEN  );
	m_CurrentTextStyle.Set( NULL );
	m_StyleArray.Init( this, "styleArray", FATTRIB_HIDDEN );

	CDmeUserSettings::InitSettingsValue( "ComicCreator\\shouldSelectObjectInNerdEditorOnSelect", true );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\mouseWheelZoomFactor", 0.1f );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\renderCacheCountMinimum", RenderCacheCountDefault );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\selectionColor", Color( 248, 139, 0, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\selectionContentModeColor", Color( 248, 180, 0, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\singleEditSelectionColor", Color( 0, 139, 248, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\singleEditSelectedPointColor", Color( 255, 0, 0, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\singleEditTailColor", Color( 0, 70, 255, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\textBoundingBoxColor", Color( 0, 40, 248, 255) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\viewPortPanelCutoutColor", Color( 100, 100, 100, 100) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\textSelectionColor", Color( 100, 100, 255, 128) );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\textCursorColor", Color( 255, 0, 0, 255) );

	// CDmeStringLog menuFontFaceNames;
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\menuFontFaceNames", "Comic Sans MS,Verdana,Impact" );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\menuFontSizes", "9,10,11,12,13,14,18,24,36,48,64,72,96,144" );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\menuFrameSizes", "1,2,3,4,5,6,7,8,9,10,12,15,20" );

	CDmeUserSettings::InitSettingsValue( "ComicCreator\\lastBalloonTemplateID", "Round" );
	
	// auto positioning
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\autoPositioning\\panelBorderX", 30.f );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\autoPositioning\\panelBorderY", 30.f );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderX", 30.f );
	CDmeUserSettings::InitSettingsValue( "ComicCreator\\autoPositioning\\balloonBorderY", 30.f );

	// Registering for change
	CDmeUserSettings::SharedUserSettings()->AddUserSettingsChangedListener( this );
}


void CDmeComicSettings::OnDestruction()
{
}

//-----------------------------------------------------------------------------

void CDmeComicSettings::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );
	CComicBookController *controller = CComicBookController::SharedController();

	if ( pAttribute == m_nDefaultPageWidthInPixel.GetAttribute() 
		|| pAttribute == m_nDefaultPageHeightInPixel.GetAttribute() )
	{
		controller->DefaultPageWidthAndHeightHasChanged( m_nDefaultPageWidthInPixel.Get(), m_nDefaultPageHeightInPixel.Get() );
	}
	else if( StringHasPrefix( pAttribute->GetName(), "defaultBalloonFont" ))
	{
		DebugLog("Something in the font has changed %s", pAttribute->GetName() );
		// even if the correct behaviour would be to recreate the style with all values,
		// we only create the style with the changed value, because thats, what the
		// user expects...
		CDmeComicTextStyle *currentStyle = CDmeComicTextStyle::Current();
		CDmeComicTextStyle *newStyle = NULL;

		if( currentStyle )
		{	
			if( pAttribute == m_DefaultBalloonFontFaceName.GetAttribute() )
			{
				newStyle = currentStyle->FindSameWithFontFaceName( true, m_DefaultBalloonFontFaceName);
			}
			else if( pAttribute == m_flDefaultBalloonFontSize.GetAttribute() )
			{
				newStyle = currentStyle->FindSameWithFontSize( true, m_flDefaultBalloonFontSize);
			}
			else if( pAttribute == m_bDefaultBallooonFontIsBold.GetAttribute() )
			{
				newStyle = currentStyle->FindSameWithBold( true, m_bDefaultBallooonFontIsBold);
			}
			else if( pAttribute == m_bDefaultBallooonFontIsItalic.GetAttribute() )
			{
				newStyle = currentStyle->FindSameWithItalic( true, m_bDefaultBallooonFontIsItalic);
			}
			if( newStyle )
			{
				CDmeComicTextStyle::SetCurrent( newStyle );
			}
		}
	}
}

void CDmeComicSettings::OnUserSettingsChanged( KeyValues *data )
{
	const char *registryPath = data->GetString( "registryPath", NULL );
	if( registryPath && StringHasPrefix( registryPath, "ComicCreator\\renderCacheCountMinimum" ) )
	{
		CComicRenderTask::SetRenderCacheCount( CDmeComicSettings::RenderCacheCountMinimum() );
	}
}

//-----------------------------------------------------------------------------

bool CDmeComicSettings::ShouldSelectObjectInNerdEditorOnSelect()
{
	return CDmeUserSettings::GetSettingsValue< bool >( "ComicCreator\\shouldSelectObjectInNerdEditorOnSelect", true );
}

float CDmeComicSettings::MouseWheelZoomFactor()
{
	return CDmeUserSettings::GetSettingsValue< float >( "ComicCreator\\mouseWheelZoomFactor", 0.1f );
}

int CDmeComicSettings::RenderCacheCountMinimum()
{
	return CDmeUserSettings::GetSettingsValue< int >( "ComicCreator\\renderCacheCountMinimum", RenderCacheCountDefault );
}

Color CDmeComicSettings::SelectionColor( ComicEditorMode_t mode )
{
	static Color defaultSelectionColor = Color( 248, 139, 0, 255);
	Color returnColor = CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\selectionColor", defaultSelectionColor );
	if( mode == COMIC_CONTENT_MODE || mode == COMIC_TEXT_MODE )
	{
		returnColor = SelectionContentModeColor();
	}
	return returnColor;
}

Color CDmeComicSettings::SelectionContentModeColor( )
{
	static Color defaultSelectionContentModeColor = Color( 248, 180, 0, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\selectionContentModeColor", defaultSelectionContentModeColor );
}

Color CDmeComicSettings::SingleEditSelectionColor()
{
	static Color defaultSingleEditSelectionColor = Color( 0, 139, 248, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\singleEditSelectionColor", defaultSingleEditSelectionColor );
}

Color CDmeComicSettings::SingleEditSelectedPointColor()
{
	static Color defaultSingleEditSelectedPointColor = Color( 255, 0, 0, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\singleEditSelectedPointColor", defaultSingleEditSelectedPointColor );
}

Color CDmeComicSettings::SingleEditTailColor()
{
	static Color defaultSingleEditTailColor = Color( 0, 70, 255, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\singleEditTailColor", defaultSingleEditTailColor );
}

Color CDmeComicSettings::TextBoundingBoxColor()
{
	static Color defaultTextBoundingBoxColor = Color( 0, 40, 248, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\textBoundingBoxColor", defaultTextBoundingBoxColor );
}

Color CDmeComicSettings::ViewPortPanelCutoutColor()
{
	static Color defaultViewPortPanelCutoutColor = Color( 100, 100, 100, 100);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\viewPortPanelCutoutColor", defaultViewPortPanelCutoutColor );
}

Color CDmeComicSettings::TextSelectionColor( )
{
	static Color defaultTextSelectionColor = Color( 100, 100, 255, 128);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\textSelectionColor", defaultTextSelectionColor );
}

Color CDmeComicSettings::TextCursorColor( )
{
	static Color defaultTextCursorColor = Color( 255, 0, 0, 255);
	return CDmeUserSettings::GetSettingsValue< Color >( "ComicCreator\\textCursorColor", defaultTextCursorColor );
}

const char* CDmeComicSettings::MenuFontFaceNames()
{
	static CUtlSymbolLarge defaultMenuFontFaceNames = g_pDataModel->GetSymbol( "Comic Sans MS,Verdana,Impact" );
	CUtlSymbolLarge symbol = CDmeUserSettings::GetSettingsValue< CUtlSymbolLarge >( "ComicCreator\\menuFontFaceNames", defaultMenuFontFaceNames);
	return symbol.String();
}

const char *CDmeComicSettings::MenuFontSizes()
{
	static CUtlSymbolLarge defaultMenuFontSizes = g_pDataModel->GetSymbol( "9,10,11,12,13,14,18,24,36,48,64,72,96,144");
	CUtlSymbolLarge symbol = CDmeUserSettings::GetSettingsValue< CUtlSymbolLarge >( "ComicCreator\\menuFontSizes", defaultMenuFontSizes );
	return symbol.String();
}

const char *CDmeComicSettings::MenuFrameSizes()
{
	static CUtlSymbolLarge defaultMenuFrameSizes = g_pDataModel->GetSymbol( "1,2,3,4,5,6,7,8,9,10,12,15,20");
	CUtlSymbolLarge symbol = CDmeUserSettings::GetSettingsValue< CUtlSymbolLarge >( "ComicCreator\\menuFrameSizes", defaultMenuFrameSizes );
	return symbol.String();
}

//-----------------------------------------------------------------------------

const char *CDmeComicSettings::LastBalloonTemplateID()
{
	static CUtlSymbolLarge lastBalloonTemplateID = g_pDataModel->GetSymbol( "Round" );
	CUtlSymbolLarge symbol = CDmeUserSettings::GetSettingsValue< CUtlSymbolLarge >( "ComicCreator\\lastBalloonTemplateID", lastBalloonTemplateID );
	return symbol.String();
}

void CDmeComicSettings::SetLastBalloonTemplateID( const char *lastBalloonTemplateID )
{
	CUtlSymbolLarge valueToStore = g_pDataModel->GetSymbol( lastBalloonTemplateID );
	CDmeUserSettings::SetSettingsValue< CUtlSymbolLarge >( "ComicCreator\\lastBalloonTemplateID", valueToStore );
}

const char *CDmeComicSettings::DefaultBalloonFontFaceName()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	if( pSettings )
	{
		return pSettings->GetDefaultBalloonFontFaceName();

	} 
	return "Comic Sans MS";
}

float CDmeComicSettings::DefaultBalloonFontSize()
{
	CComicBookController *controller = CComicBookController::SharedController();
	CDmeComicSettings *pSettings = controller->GetComicSettings();
	if( pSettings )
	{
		return pSettings->GetDefaultBalloonFontSize();
	}
	return 30.0;
}

//-----------------------------------------------------------------------------