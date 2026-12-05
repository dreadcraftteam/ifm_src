//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef BASE3DVIEWPORTTOOL_H
#define BASE3DVIEWPORTTOOL_H
#ifdef _WIN32
#pragma once
#endif

#include "i3dviewporttool.h"
#include "vgui_controls/EditablePanel.h"
#include "materialsystem/materialsystemutil.h"
#include "tier1/timeutils.h"

class CViewPortArea;
class CDmeCamera;
class CDmePuppet;
class CDmeDag;

namespace vgui
{
	class Panel;
	class TextImage;
	class IScheme;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CBase3DViewportTool : public I3DViewportTool
{
	DECLARE_CLASS_SIMPLE( CBase3DViewportTool, I3DViewportTool );

public:
	CBase3DViewportTool( CViewPortArea *pArea, bool bFullScreen );
	~CBase3DViewportTool();

	virtual void Init();
	virtual void Shutdown();

	virtual void ActivateTool() { } 
	virtual void DeactivateTool() { } 

	virtual void ToolThink();
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnCursorMoved( int mx, int my ) { }

	virtual void OnMouseDoublePressed( vgui::MouseCode code ) { } 
	virtual void OnMouseReleased( vgui::MouseCode code ) { } 
	virtual void OnMouseWheeled(int delta) { }
	virtual void OnKeyCodeTyped( vgui::KeyCode code ) { } 

	virtual void Paint();
	virtual vgui::HCursor GetCursor();

	virtual vgui::IImage *GetButtonIcon() { return m_pIcon; }

	virtual char const *IconFile() = 0;
	virtual char const *GetToolName() = 0;

	CViewPortArea *GetArea();

	virtual void		AlterContextMenu( vgui::Menu *pMenu, bool pathMenu ) {}

	virtual void		GetDisplayName( char *buf, size_t bufsize ) { Q_strncpy( buf, GetToolName(), bufsize ); }

	virtual bool		IsBeingManipulated() const = 0;

	virtual bool		PreviewAllowed() const { return true; }

	virtual void		Render3DOverlay() {}

	void	SetOrthoCamera();
	void	ClearOrtho();
	bool	IsOrtho() const;
	CDmeCamera *GetWorkCamera();
	float	GetOrthoZoomFactor() const;
	bool	IsPreviewing() const;
			
	void				CreatePickingRayForLocation( int x, int y, Vector &pos, Vector &end );
	CDmePuppet			*FindPuppetAtLocation( int x, int y, CUtlVector< CDmeDag *> *pSelectionList = NULL );

protected:

	virtual void AppendTransformPathOptionsSubMenu( vgui::Menu *pMenu );
	virtual void AppendViewOptionsSubMenu( vgui::Menu *pMenu );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	bool	WorldToLocal( const Vector& worldPos, int& x, int& y ) const;

	DmeTime_t GetTimeForPixel( int pixel ) const;

	MESSAGE_FUNC( OnOpenContextMenu, "OpenContextMenu" );
	enum
	{
		TXFORMPATH_USEKEYS = 0,
		TXFORMPATH_24FPS,
		TXFORMPATH_12FPS,
		TXFORMPATH_6FPS,
		TXFORMPATH_3FPS,

		TXFORMPATH_NUMSUBMENUS,
	};
	MESSAGE_FUNC_INT( OnTransformPathMenuItem, "OnTransformPathMenuItem", item );
	MESSAGE_FUNC( OnShowTransformLabels, "OnShowTransformLabels" );
	MESSAGE_FUNC( OnShowTransformLocators, "OnShowTransformLocators" );
	MESSAGE_FUNC( OnShowTransformPath, "OnShowTransformPath" );
	MESSAGE_FUNC( OnShowBumpers, "OnShowBumpers" );
	MESSAGE_FUNC( OnShowBookmarks, "OnShowBookmarks" );
	MESSAGE_FUNC_INT( OnPlotPointRelative, "OnPlotPointRelative", enable );
	MESSAGE_FUNC( OnShowPulse, "OnShowPulse" );
	MESSAGE_FUNC_INT( OnSetTransformPathDuration, "OnSetTransformPathDuration", duration );
	
	CMaterialReference	m_pWhite;
	CViewPortArea		*m_pArea;

private:

	vgui::TextImage		*m_pToolModeImage;
	vgui::TextImage		*m_pOrthImage;
	vgui::IImage		*m_pIcon;

	bool				m_bFullScreen;

	bool				m_bPreviewing;			// Flag indicating if currently previewing
	int					m_nPreviewPosX;			// X Virtual position of the mouse for previewing
	int					m_nPreviewStartX;		// X Position of the mouse at the start of the preview operation
	int					m_nPreviewStartY;		// Y Position of the mouse at the start of the preview operation
	DmeTime_t			m_tPreviewCurrentTime;	// The current time being previewed	

protected:

	DmeTime_t			m_tPreviewStartTime;	// Time at the beginning of the preview operation
};

void CreatePickingRay( float x, float y, int w, int h, Vector& org, Vector& forward );

#endif // BASE3DVIEWPORTTOOL_H
