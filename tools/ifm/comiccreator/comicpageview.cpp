//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicpageview.h"
#include "cairocontext.h"
#include "dmecomicpage.h"
#include "dmecomicmetaobject.h"
#include "comicbookcontroller.h"
#include "dmecomicsettings.h"
#include "comicbooklogging.h"
#include "comicvguihelper.h"
#include "comicmodelfactory.h"
#include "comicviewportarea.h"
#include "dmecomicselectionbox.h"
#include "comicbookdefines.h"
#include "3dcameratool.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------

void CComicPageView::CommonInit()
{
	SetAllowKeyBindingChainToParent( false );

	SetCairoContext( new CCairoContext( RENDER_TO_PIXEL_SURFACE, COMICPAGEVIEW_BACKEND_WIDTH, COMICPAGEVIEW_BACKEND_HEIGHT ));
	m_nTextureID = vgui::surface()->CreateNewTextureID( true );
	vgui::surface()->DrawTexturedRect( 1, 1, COMICPAGEVIEW_BACKEND_WIDTH, COMICPAGEVIEW_BACKEND_HEIGHT );

	ResetLastDrawnComicPage();
	m_SingleEditSelectedObject = NULL;
	m_bIsDragging = false;
	m_bIsFirstMoveAfterDragging = false;
	
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
	SetDragEnabled( false );
	SetDropEnabled( true );

	V_snprintf( m_LastExportLowResPNGFilename, sizeof( m_LastExportLowResPNGFilename ), "" );

	m_SelectionBox = CComicModelFactory::CreateSelectionBox( DMFILEID_INVALID );

	m_DragPoint = NULL;
	m_DragPointObject = NULL;

}

CComicPageView::CComicPageView( vgui::Panel *parent, const char *panelName ):
BaseClass( parent, panelName ),
m_CameraHelper( this ),
m_bIsUsingCameraHelper( false ), 
m_flLastMousePressedX( UNKNOWN_COORDINATE ),
m_flLastMousePressedY( UNKNOWN_COORDINATE ),
m_nLastMouseCode( BUTTON_CODE_NONE ),
m_bHandlingMousePressed( false )
{	
	CommonInit();
}

CComicPageView::CComicPageView( vgui::Panel *parent, const char *panelName, 
					   int backendTextureWidth, int backendTextureHeight ) :
BaseClass( parent, panelName, backendTextureWidth, backendTextureHeight ),
m_CameraHelper( this ),
m_bIsUsingCameraHelper( false ),
m_flLastMousePressedX( UNKNOWN_COORDINATE ),
m_flLastMousePressedY( UNKNOWN_COORDINATE ),
m_nLastMouseCode( BUTTON_CODE_NONE ),
m_bHandlingMousePressed( false )
{	
	CommonInit();
}

CComicPageView::~CComicPageView()
{

}

//-----------------------------------------------------------------------------
// SETTERS/GETTERS

CDmeComicPage *CComicPageView::GetPage()
{
	CComicBookController *controller = CComicBookController::SharedController();
	return controller ? controller->GetSelectedComicPage() : NULL;
}

CCairoContext *CComicPageView::GetCairoContext()
{
	return m_CairoContext;
}

//-----------------------------------------------------------------------------

void CComicPageView::ViewToPageXY( int x, int y, float *pageX, float *pageY ) 
{
	float scaleFactor = GetScaleFactor( );
	*pageX = (float)x / scaleFactor;
	*pageY = (float)y / scaleFactor;
}

float CComicPageView::GetScaleFactor( )
{
	float returnValue = 1.0;

	CDmeComicPage *page = GetPage();
	if( page )
	{
		int viewWidth, viewHeight;
		GetSize( viewWidth, viewHeight );
		returnValue = (float)viewWidth / page->GetPageWidthInPixel();
	}
	return returnValue;
}

float CComicPageView::GetScaledKnobWidth()
{
	return SELECTION_KNOB_WIDTH / GetScaleFactor();
}

//-----------------------------------------------------------------------------

HCursor	CComicPageView::GetCursor()
{
	if( m_bIsUsingCameraHelper )	
	{
		HCursor cursor;
		bool set = m_CameraHelper.GetCursor( cursor );
		if ( set )
		{
			return cursor;
		}
	}
	return BaseClass::GetCursor();
}

void CComicPageView::SetViewPortArea( CComicViewPortArea *pViewPortArea )
{
	m_ViewPortArea = pViewPortArea;
}


bool CComicPageView::ShouldUseCameraHelper()
{
	return CComicBookController::Mode() == COMIC_CONTENT_MODE;
}

void CComicPageView::OnThink()
{
	if( m_bIsUsingCameraHelper )
	{
		m_CameraHelper.Think();
	}
}

void CComicPageView::OnTick()
{
	BaseClass::OnTick();

	long currentMilliseconds = CComicVGUIHelper::GetCurrentMilliseconds(); 

	if( m_bDraggingWantsRedraw && (currentMilliseconds - m_flLastDraggingRedrawMilliseconds) > 100 ) 
	{
		// DebugLog("%d %d %d", m_flLastDraggingRedrawMilliseconds, currentMilliseconds, (currentMilliseconds - m_flLastDraggingRedrawMilliseconds));	
		// update position at THIS time
		int x,y;
		CComicVGUIHelper::GetCursorPosition( &x, &y );
		ScreenToLocal( x,y );
		HandleCursorMovedDuringDraggingToViewXY( x, y );

		SetNeedsRedraw( true );
		m_bDraggingWantsRedraw = false;
		m_flLastDraggingRedrawMilliseconds = currentMilliseconds;
	}
}

void CComicPageView::OnSetFocus()
{
	BaseClass::OnSetFocus( );
	DebugLog( "XXX: Fix OnSetFocus" );

	m_bHandlingMousePressed = false;
	m_nLastMouseCode = BUTTON_CODE_NONE;
}


