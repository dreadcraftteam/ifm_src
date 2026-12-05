//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef x3DCAMERATOOL_H
#define x3DCAMERATOOL_H
#ifdef _WIN32
#pragma once
#endif

#include "base3dviewporttool.h"
#include "CameraHelper.h"

class C3DCameraTool : public CBase3DViewportTool
{
	DECLARE_CLASS_SIMPLE( C3DCameraTool, CBase3DViewportTool );

public:

	C3DCameraTool( CViewPortArea *pViewPortArea, bool bFullScreen );
	~C3DCameraTool();
	
	virtual void Init();
	virtual void Shutdown();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ToolThink();

	virtual void Paint();

	virtual vgui::HCursor GetCursor();
	virtual char const *GetToolName();
	virtual char const *IconFile();

	// input messages
	virtual void OnMouseDoublePressed( vgui::MouseCode code );
	virtual void OnMousePressed(vgui::MouseCode code);
	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnMouseWheeled(int delta);
	virtual void OnKeyCodeTyped(vgui::KeyCode code);
	virtual void OnKillFocus();

	virtual bool IsBeingManipulated() const;

	bool		 IsLassoSelecting() const { return false; }


private:


	// Update the list of active puppets
	void UpdatePuppetList();

	// Update the currently highlighted puppet based on the current mouse position
	void UpdatePuppetHighlight();

	// Find the puppet who's selection point is nearest to the specified location in screen space
	CDmePuppet *FindNearestPuppet( int x, int y, float flMaxDistance );

	// Draw the selection locater for the specified puppet in the specified color
	void DrawPuppetLocator( CDmePuppet *pPuppet, const Color &color, bool bShowLabel );

	// Compute the screen space selection selection position for the specified dag node
	bool ComputePuppetSelectionPosition( CDmePuppet *pPuppet, int &x, int &y ) const;

	// Determine if the specified dag node is allowed to be selected
	bool IsSelectableDag( CDmeDag *pDag ) const;
	



	CameraHelper< C3DCameraTool >	m_CameraHelper;
	CUtlVector< CDmePuppet* >		m_PuppetList;
	bool							m_bSelecting;
	CDmePuppet						*m_pHighlightPuppet;
	vgui::TextImage					*m_pLabel;
	Color							m_PuppetLocatorColor;
	Color							m_PuppetHighlightColor;
};

#endif // 3DCAMERATOOL_H
