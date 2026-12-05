//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comictemplatescontentview.h"
#include "comicbooklogging.h"
#include <vgui/ISurface.h>
#include <tier0/memdbgon.h> // memdbgon must be the last include file in a .cpp file!!!


class CMouseDragOperation_ComicTemplate : public CMouseDragOperation
{
	typedef CMouseDragOperation BaseClass;

public:
	CMouseDragOperation_ComicTemplate( vgui::Panel *parent )
	  {
	  }

	  virtual const char *GetName()
	  {
		  return "Comic Template";
	  }

	  virtual const char *GetUndoDesc()
	  {
		  return "Comic Template";
	  }

	  virtual bool StartDrag( int startx, int starty )
	  {
		  bool bret = BaseClass::StartDrag( startx, starty );

		  return bret;
	  }

	  virtual void ContinueDrag( CMouseDragOperation::Params_t& params )
	  {
		  // int currentx = params.currentx;
		  // int currenty = params.currenty;

	  }

private:

};

CComicTemplatesContentView::CComicTemplatesContentView( vgui::Panel *parent, const char *panelName ) :
BaseClass( parent, panelName)
{
	m_MouseDragOperation_ComicTemplate = new CMouseDragOperation_ComicTemplate( this );

	GetDragMgr().AddOperation( m_MouseDragOperation_ComicTemplate,	
		MOUSE_LEFT, 
		vgui::MODIFIER_SHIFT | vgui::MODIFIER_CONTROL,
		vgui::surface()->CreateCursorFromFile( "resource/ifm_cliproll.cur" ) );
	
	SetDragEnabled( true );
	SetDropEnabled( true );
	SetDragSTartTolerance( 0 );
	//SetStartDragWhenMouseExitsPanel( true );
}

CComicTemplatesContentView::~CComicTemplatesContentView()
{
	GetDragMgr().RemoveAllOperations();
	delete m_MouseDragOperation_ComicTemplate;
}



void CComicTemplatesContentView::Paint()
{
	BaseClass::Paint();

	int width, height;
	GetSize( width, height );

	vgui::surface()->DrawSetColor( Color (100, 100, 200, 255) );
	vgui::surface()->DrawFilledRect( 0, 0, width, height );

}

//-----------------------------------------------------------------------------

void CComicTemplatesContentView::SetDragOperationsEnabled( bool state )
{
	DebugLog( "SetDragOperationsEnabled\n" );
	GetDragMgr().SetEnabled( state );
}

bool CComicTemplatesContentView::IsBeingDragged()
{
	DebugLog( "IsBeingDragged\n" );
	if ( GetDragMgr().IsDragging() )
		return true;

	return BaseClass::IsBeingDragged();
}

void CComicTemplatesContentView::OnMouseDragFinished()
{
	DebugLog( "IsBeingDragged\n" );
	BaseClass::OnMouseDragFinished();
}

void CComicTemplatesContentView::OnStartDragging()
{
	BaseClass::OnStartDragging();

	DebugLog("OnStartDragging\n");

}

void CComicTemplatesContentView::OnCreateDragData( KeyValues *msg )
{
	DebugLog( "OnCreateDragData\n" );

}