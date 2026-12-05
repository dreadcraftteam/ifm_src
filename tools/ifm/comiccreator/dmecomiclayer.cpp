//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicbookdefines.h"
#include "dmecomiclayer.h"
#include "dmecomicpage.h"
#include "cairocontext.h"
#include "comicbooklogging.h"
#include "dmecomicmetaobject.h"
#include "dmecomicpanel.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------

IMPLEMENT_ELEMENT_FACTORY( DmeComicLayer, CDmeComicLayer );

//-----------------------------------------------------------------------------

void CDmeComicLayer::OnConstruction()
{
	m_Objects.Init( this, "objects" );
	
	m_ForegroundColor.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );
	m_FrameColor.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );
	m_FrameWidth.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );
	m_UseFrame.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );
	
	m_Path.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );
}


void CDmeComicLayer::OnDestruction()
{
}

//-----------------------------------------------------------------------------

bool CDmeComicLayer::IsAComicLayer()
{
	return true;
}

//-----------------------------------------------------------------------------

CDmeComicPage *CDmeComicLayer::GetPage()
{
	return FindReferringElement< CDmeComicPage >( this, "layers" );
}

CDmeComicLayer *CDmeComicLayer::GetLayer()
{
	return NULL;
}

CDmaElementArray< CDmeComicMetaObject > &CDmeComicLayer::GetObjects()
{
	return m_Objects;
}

void CDmeComicLayer::AddObject( CDmeComicMetaObject *object, int nInsertBeforeLayer )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Add Layer", 0 );
	if( nInsertBeforeLayer >= 0 && m_Objects.Count() <= nInsertBeforeLayer ) 
	{
		m_Objects.InsertBefore( nInsertBeforeLayer, object );
	} 
	else 
	{
		m_Objects.AddToTail( object );
	}
}

bool CDmeComicLayer::RemoveObject( CDmeComicMetaObject *object ) 
{
	int index = m_Objects.Find( object );
	if( index >= 0 ) 
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Remove Layer", 0 );
		m_Objects.Remove( index );

		CDmeComicPanel *pComicPanel = CastElement< CDmeComicPanel >( object );
		if( pComicPanel )
		{
			pComicPanel->RemoveShotFromPanel( );
		}
		return true;
	} 
	else 
	{
		return false;
	}
}

int CDmeComicLayer::FindObject( CDmeComicMetaObject *pObject )
{
	return m_Objects.Find( pObject );
}

//-----------------------------------------------------------------------------

void CDmeComicLayer::PaintToCairoContext( CCairoContext *context, 
										 float scaleFactor, 
										 bool drawToScreen,
										 bool isDragging )
{
	if( m_BackgroundColor.a() > 0 ) 
	{
		CDmeComicPage *page = GetPage();
		if( page )
		{
			int pageWidth = page->GetPageWidthInPixel();
			int pageHeight = page->GetPageHeightInPixel();

			context->SetColor( m_BackgroundColor );
			context->NewPath();
			context->Rectangle( 0.0, 0.0, pageWidth, pageHeight );
			context->Fill();
		}
	}
}