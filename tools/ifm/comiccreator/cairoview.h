//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef CAIROVIEW_H
#define CAIROVIEW_H

#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"
#include "vgui/IScheme.h"

class CCairoContext;

class CCairoView : public CMouseDraggablePanel
{
	DECLARE_CLASS_SIMPLE( CCairoView, CMouseDraggablePanel );

public:

	CCairoView( vgui::Panel *parent, const char *panelName );
	CCairoView( vgui::Panel *parent, const char *panelName, int backendTextureWidth, int backendTextureHeight ); 
	CCairoView( vgui::Panel *parent, const char *panelName, bool useScreenSizedTextureBackend );
	~CCairoView();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// SETTER/GETTER
	virtual void SetNeedsRedraw( bool needsRedraw );
	virtual bool GetNeedsRedraw();

	// CALLBACKS 
	virtual void OnSizeChanged( int newWidth, int newHeight );

	// DRAWING
	virtual void Repaint();
	virtual void PaintBackground();
	virtual void Paint();

	virtual void SetCairoContext( CCairoContext *newContext );
	virtual CCairoContext *GetCairoContext();
	virtual int GetTextureID();


	// DRAG & DROP
	virtual void SetDragOperationsEnabled( bool state );
	virtual bool IsBeingDragged();
	virtual void OnMouseDragFinished();
	virtual void OnStartDragging();
	virtual void OnCreateDragData( KeyValues *msg );
	virtual void OnDragFailed( CUtlVector< KeyValues * >& msglist );
	virtual void OnPanelDropped( CUtlVector< KeyValues * >& msglist );
	virtual bool IsDroppable( CUtlVector< KeyValues * >& msglist );

protected:
	virtual void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true );
	virtual bool IsPaintToTextureNecessary( int currentWidth, int currentHeight );
	void PaintToTexture(int drawWidth, int drawHeight);
	void AdjustTextureIfNecessary(int drawWidth, int drawHeight);
	void PaintFromTexture(int drawX, int drawY, int drawWidth, int drawHeight);

	bool m_bNeedsRedraw;
	int m_nTextureID;
	int m_nTextureWidth;
	int m_nTextureHeight;
	bool m_bTextureIsCreatedWithScreenSize;
	int m_nLastDrawnWidth;
	int m_nLastDrawnHeight;

	CCairoContext *m_CairoContext;
	int m_nContextWidth;
	int m_nContextHeight;

private:
	void Init(int textureWidth, int textureHeight);



};

#endif // CAIROVIEW_H
