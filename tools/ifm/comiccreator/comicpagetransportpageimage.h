//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICPAGETRANSPORTPAGEIMAGE_H
#define COMICPAGETRANSPORTPAGEIMAGE_H
#ifdef _WIN32
#pragma once
#endif

#define TransportPageImageMaximumScale 0.1

#define LIBCAIRO_EXPORTS
#include <cairo.h>

#include "cairoview.h"

class CDmeComicPage;

class CComicPageTransportPageImage : public CCairoView
{
	DECLARE_CLASS_SIMPLE( CComicPageTransportPageImage, CCairoView );

public:

	CComicPageTransportPageImage( vgui::Panel *parent, const char *panelName );
	CComicPageTransportPageImage( vgui::Panel *parent, const char *panelName, int backendTextureWidth, int backendTextureHeight ); 
	~CComicPageTransportPageImage();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void OnMousePressed( vgui::MouseCode code );

	virtual CDmeComicPage *GetPage();
	virtual void SetPage( CDmeComicPage *newValue, float previewFactor );
	virtual void GetPagePreviewDimensions( CDmeComicPage *page, float factor, float *x, float *y, float *w, float *h);

	static int GetCompleteBorderWidth();
	static int GetCompleteBorderHeight();

	virtual void Paint();

protected:
	virtual void CommonInit();
	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true );
	virtual void PaintPageNumberToContext( CCairoContext *context, int pageNumber, bool isSelected, float pageX, float pageY, float pageW, float pageH  );
	virtual void PaintPlaceholderToContext( CCairoContext *context );

private:
	CDmeComicPage *m_Page;
	float m_flPreviewFactor;
	Color m_PillBackgroundColor;
	Color m_PillTextColor;

	Color m_NoImageBackgroundColor;
	Color m_NoImageDashColor;
	double m_NoImageDashes[4];
	float m_NoImageDashOffset;
};


#endif // COMICPAGETRANSPORTPAGEIMAGE_H
