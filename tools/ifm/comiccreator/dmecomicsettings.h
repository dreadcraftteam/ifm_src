//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICSETTINGS_H
#define DMECOMICSETTINGS_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"
#include "comicmodes.h"
#include "dmecomictextstyle.h"
#include "movieobjects/idmeusersettingschangedlistener.h"

class CDmeComicSettings : public CDmElement, public IDmeUserSettingsChangedListener
{
	DEFINE_ELEMENT( CDmeComicSettings, CDmElement );

public:
	static bool ShouldSelectObjectInNerdEditorOnSelect();
	static float MouseWheelZoomFactor();
	static int RenderCacheCountMinimum();
	static Color SelectionColor( ComicEditorMode_t mode = COMIC_LAYOUT_MODE );
	static Color SelectionContentModeColor();
	static Color SingleEditSelectionColor();
	static Color SingleEditSelectedPointColor();
	static Color SingleEditTailColor();
	static Color TextBoundingBoxColor();
	static Color ViewPortPanelCutoutColor();
	static Color TextCursorColor();
	static Color TextSelectionColor();
	static const char* MenuFontFaceNames();
	static const char *MenuFontSizes();
	static const char *MenuFrameSizes();

	static const char *LastBalloonTemplateID();
	static void SetLastBalloonTemplateID( const char *lastBalloonTemplateID );

	static const char *DefaultBalloonFontFaceName();
	static float DefaultBalloonFontSize();

	virtual	void OnAttributeChanged( CDmAttribute *pAttribute );

	int GetDefaultPageWidthInPixel() const { return m_nDefaultPageWidthInPixel.Get(); }
	int GetDefaultPageHeightInPixel() const { return m_nDefaultPageHeightInPixel.Get(); }

	float GetDefaultPanelSizeFactor() const { return m_flDefaultPanelSizeFactor.Get(); }
	Color GetDefaultPanelBackgroundColor() const { return  m_DefaultPanelBackgroundColor.Get(); }
	bool GetDefaultPanelUseBackground() const { return m_bDefaultPanelUseBackground.Get(); }
	Color GetDefaultPanelFrameColor() const { return  m_DefaultPanelFrameColor.Get(); }
	float GetDefaultPanelFrameWidth() const { return m_flDefaultPanelFrameWidth.Get(); }
	Color GetDefaultPanelForegroundColor() const { return  m_DefaultPanelForegroundColor.Get(); }
	bool GetDefaultPanelUseFrame() const { return m_bDefaultPanelUseFrame.Get(); }
	float GetPanelSplitDistance() const { return m_flPanelSplitDistance.Get(); }

	float GetDefaultBalloonSizeFactor() const { return m_flDefaultBalloonSizeFactor.Get(); }
	Color GetDefaultBalloonBackgroundColor() const { return  m_DefaultBalloonBackgroundColor.Get(); }
	bool GetDefaultBalloonUseBackground() const { return m_bDefaultBalloonUseBackground.Get(); }
	Color GetDefaultBalloonFrameColor() const { return  m_DefaultBalloonFrameColor.Get(); }
	float GetDefaultBalloonFrameWidth() const { return m_flDefaultBalloonFrameWidth.Get(); }
	Color GetDefaultBalloonForegroundColor() const { return  m_DefaultBalloonForegroundColor.Get(); }
	bool GetDefaultBalloonUseFrame() const { return m_bDefaultBalloonUseFrame.Get(); }

	CDmeComicTextStyle *GetCurrentTextStyle() { return m_CurrentTextStyle; }
	void SetCurrentTextStyle( CDmeComicTextStyle * style) { m_CurrentTextStyle.Set( style ); }
	CDmaElementArray <CDmeComicTextStyle > &GetStyleArray() { return m_StyleArray; }
	
	const char *GetDefaultBalloonFontFaceName() const { return m_DefaultBalloonFontFaceName.Get(); }
	float GetDefaultBalloonFontSize() const { return m_flDefaultBalloonFontSize.Get(); }
	bool GetDefaultBalloonFontIsBold() const { return m_bDefaultBallooonFontIsBold.Get(); }
	bool GetDefaultBalloonFontIsItalic() const { return m_bDefaultBallooonFontIsItalic.Get(); }

	void OnUserSettingsChanged( KeyValues *message );

protected:
	CDmaVar < int > m_nDefaultPageWidthInPixel;
	CDmaVar < int > m_nDefaultPageHeightInPixel;

	CDmaVar < float > m_flDefaultPanelSizeFactor;
	CDmaColor m_DefaultPanelBackgroundColor;
	CDmaVar < bool > m_bDefaultPanelUseBackground;
	CDmaColor m_DefaultPanelFrameColor;
	CDmaVar <  float > m_flDefaultPanelFrameWidth;
	CDmaColor m_DefaultPanelForegroundColor;
	CDmaVar < bool > m_bDefaultPanelUseFrame;	
	CDmaVar < float > m_flPanelSplitDistance;

	CDmaVar < float > m_flDefaultBalloonSizeFactor;
	CDmaColor m_DefaultBalloonBackgroundColor;
	CDmaVar < bool > m_bDefaultBalloonUseBackground;
	CDmaColor m_DefaultBalloonFrameColor;
	CDmaVar <  float > m_flDefaultBalloonFrameWidth;
	CDmaColor m_DefaultBalloonForegroundColor;
	CDmaVar < bool > m_bDefaultBalloonUseFrame;	

	CDmaElement < CDmeComicTextStyle > m_CurrentTextStyle;
	CDmaElementArray < CDmeComicTextStyle > m_StyleArray;

	CDmaString m_DefaultBalloonFontFaceName;
	CDmaVar < float > m_flDefaultBalloonFontSize;
	CDmaVar < bool > m_bDefaultBallooonFontIsBold;
	CDmaVar < bool > m_bDefaultBallooonFontIsItalic;
};


#endif // DMECOMICSETTINGS_H