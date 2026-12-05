//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "comicbookdefines.h"
#include "dmecomicballoon.h"
#include "comicbookcontroller.h"
#include "dmecomicpath.h"
#include "dmecomicsettings.h"
#include "dmecomicboundingbox.h"
#include "comicbooklogging.h"
#include "cairocontext.h"
#include "comicvguihelper.h"
#include "comicmodelfactory.h"
#include "dmecomictextbox.h"
#include "comictemplatecontroller.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/dmattributevar.h"

// can be removed after DoCursorStuff found its place
#include "cairopangolayout.h"
#include <math.h>
#include <pango/pangocairo.h>
#include <glib.h>


#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!


//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicBalloon, CDmeComicBalloon );


//-----------------------------------------------------------------------------

void CDmeComicBalloon::OnConstruction()
{
	DmFileId_t myFileId = this->GetFileId();

	m_UseBackground.Set( true );
	m_UseBackground.GetAttribute()->AddFlag( FATTRIB_READONLY | FATTRIB_HIDDEN );

	m_TextBox.Init( this, "textBox" );
	m_TextBox.Set( CComicModelFactory::CreateTextBox( myFileId ) );

	m_TailArray.Init( this, "tails", FATTRIB_HAS_CALLBACK );
}


void CDmeComicBalloon::OnDestruction()
{

}

//-----------------------------------------------------------------------------


CDmeComicTextBox *CDmeComicBalloon::GetTextBox()
{
	return m_TextBox;
}

bool CDmeComicBalloon::IsEmpty()
{
	if( m_TextBox )
	{
		return 0 == m_TextBox->GetTextLength();
	}
	else
	{
		return true;
	}
}


CDmaElementArray< CDmeComicTail> *CDmeComicBalloon::GetTailArray()
{
	return &m_TailArray;
}

//-----------------------------------------------------------------------------

void CDmeComicBalloon::SetForegroundColor( Color newValue )
{
	BaseClass::SetForegroundColor( newValue );

	if( m_TextBox )
	{
		m_TextBox->OnSetForegroundColor( newValue );
	}
}

//-----------------------------------------------------------------------------

CDmeComicPoint *CDmeComicBalloon::GetPointUnderXY( float scaledX, 
												   float scaledY, 
												   float scaleFactor, 
												   ComicCurvePointType_t *selectedCurvePoint, 
												   CDmeComicPath **selectedPath )
{
	CDmeComicPoint *returnPoint = GetPointUnderXYInPath( GetPath(), scaledX, scaledY, scaleFactor, selectedCurvePoint );
	if( returnPoint )
	{
		*selectedPath = GetPath();
	} 
	else if( m_TextBox )
	{
		returnPoint = GetPointUnderXYInPath( m_TextBox->GetPath(), scaledX, scaledY, scaleFactor, selectedCurvePoint );
		if( returnPoint )
		{
			*selectedPath = m_TextBox->GetPath();
		}
	}
	return returnPoint;
}

void CDmeComicBalloon::MoveSelectedPointBy( float moveX, float moveY, bool isControlDown, bool shouldStoreUndo )
{
	if( GetSelectedPath() == GetPath() )
	{
		CDmeComicMetaObject::MoveSelectedPointBy( moveX, moveY, isControlDown, shouldStoreUndo );
	}
	else if ( m_TextBox && m_TextBox->GetPath() == GetSelectedPath() )
	{
		if( shouldStoreUndo )
		{
			GetPath()->StoreUndoValues();
		}
		m_TextBox->MoveSelectedPointBy( moveX, moveY, isControlDown, shouldStoreUndo );
	}
	return;
}

//------------------------------------------------------------------------------


//------------------------------------------------------------------------------

void CDmeComicBalloon::PaintToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	// SLA: Same adapting the boundingbox approach is needed in general...
	CDmeComicPath *myPath = GetPath();
	bool shouldUpdateBoundingBox = false; // temporary myPath->NeedsUpdateOfBoundingBoxByDrawing(); 
	// bool shouldDrawBackground = m_UseBackground && m_BackgroundColor.a() > 0;
	bool shouldDrawFrame = m_UseFrame && m_FrameColor.a() > 0 && m_FrameWidth > 0;

	float x1 = m_BoundingBox->GetX() + 20.0;
	float y1 = m_BoundingBox->GetY() + 20.0;
	float w = m_BoundingBox->GetW() - 40.0;
	float h = m_BoundingBox->GetH() - 40.0;

	if( false )
	{
	
	context->SetLineWidth( 20.0 );

	context->SetColor( 255, 0, 0, 128 );
	context->Rectangle( x1 , y1, w, h - 50); // outer shape
	context->Rectangle( x1 + 50  , y1 + 50, 50, h); // tail
	context->Stroke();

	context->SetColor( 255, 255, 255, 255 );
	context->Rectangle( x1 , y1, w, h - 50); // outer shape
	context->Rectangle( x1 + 50  , y1 + 50, 50, h); // tail
	context->FillPreserve();
	context->SetColor( 0, 255, 0, 128 );
	context->Fill();
	}


	if( true )
	{
		if(shouldDrawFrame && !m_bIsInSingleEditMode ) 
		{
			context->SetColor( m_FrameColor );
			context->SetLineWidth( m_FrameWidth );
			context->Path(GetPath());
			if( shouldUpdateBoundingBox ) 
			{
				float x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
				context->StrokeExtents( &x1, &y1, &x2, &y2 );
				myPath->GetBoundingBox()->SetXYXY( x1, y1, x2, y2 );
			}	
			context->Stroke();

			CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
			int tailCount = tailArray ? tailArray->Count() : 0;
			for( int i=0; i<tailCount; i++ )
			{
				tailArray->Element(i)->PaintFrameToCairoContext( context, 
					m_FrameWidth, m_FrameColor,	drawToScreen, isDragging );
				// CDmeComicPath *tailPath = tailArray->Element(i)->GetPath();
				// context->SetLineWidth( m_FrameWidth );
				// context->Path( tailPath );
				// context->Stroke();
			}
			context->Stroke();
		}
		
		if( true /* || shouldDrawBackground */) // because of the tail we always have to draw the background 
		{
			// context->SetColor( 255, 255, 255, 255 );
			context->Path(GetPath());
			if( shouldUpdateBoundingBox && !shouldDrawFrame ) 
			{
				float x1 = 0.0, y1 = 0.0, x2 = 0.0, y2 = 0.0;
				context->FillExtents ( &x1, &y1, &x2, &y2 );
				myPath->GetBoundingBox()->SetXYXY( x1, y1, x2, y2 );
				shouldUpdateBoundingBox = false;
			}
			context->SetColor( 255, 255, 255, 255 );
			context->FillPreserve();
			context->SetColor( m_BackgroundColor );
			context->Fill();

			CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
			int tailCount = tailArray ? tailArray->Count() : 0;
			for( int i=0; i<tailCount; i++ )
			{
				tailArray->Element(i)->PaintBackgroundToCairoContext( context,
					m_BackgroundColor,
					drawToScreen, 
					isDragging );
				// CDmeComicPath *tailPath = tailArray->Element(i)->GetPath();
				// context->Path( tailPath );
				// context->SetColor( 255, 255, 255, 255 );
				// context->FillPreserve();
				// context->SetColor( m_BackgroundColor );
				// context->Fill();
			}
		}	

		
		if ( !m_bIsInSingleEditMode )
		{
			if( m_TextBox ) 
			{
				m_TextBox->PaintToCairoContext( context, scaleFactor, drawToScreen, isDragging );
			}
		}


	}
}



void CDmeComicBalloon::PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	if( m_bIsInSingleEditMode ) 
	{
		float lineWidth = 2.0 / scaleFactor;
		float radius = COMICPOINT_RADIUS / scaleFactor;

		Color selectedPointColor = CDmeComicSettings::SingleEditSelectedPointColor( ); 
		Color selectionColor = CDmeComicSettings::SingleEditSelectionColor( );
		Color tailColor = CDmeComicSettings::SingleEditTailColor( );
		
		context->DrawOutlineForPath( GetPath(), lineWidth, &selectionColor );
		context->DrawControlPointsForPath( GetPath(), lineWidth, radius, &selectionColor, &selectedPointColor, &tailColor );

		if( m_TextBox ) 
		{
			m_TextBox->PaintSingleEditSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		}

		CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
		int tailCount = tailArray ? tailArray->Count() : 0;
		for( int i=0; i<tailCount; i++ )
		{
			tailArray->Element(i)->PaintSingleEditSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
		}
	}
}

void CDmeComicBalloon::PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	if( drawToScreen && m_bIsSelected ) 
	{
		float boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH;
		m_BoundingBox->GetXYWH( &boundingBoxX, &boundingBoxY, &boundingBoxW, &boundingBoxH );

		// bool modifierIsDown = CComicVGUIHelper::IsOnlyAltKeyDown() && (CComicBookController::Mode() == COMIC_LAYOUT_MODE);
		if( false /* && modifierIsDown */ )
		{
			float innerMinimumX, innerMinimumY, innerMaximumX, innerMaximumY;
			CDmeComicPath *path = GetPath();

			path->GetBoundingBox()->GetXYXY( &innerMinimumX, &innerMinimumY, &innerMaximumX, &innerMaximumY );

			context->SetColor( CDmeComicSettings::SingleEditSelectionColor() );
			context->SetLineWidth(3.0 / scaleFactor);
			context->NewPath();
			context->Rectangle(innerMinimumX, innerMinimumY, innerMaximumX - innerMinimumX, innerMaximumY - innerMinimumY);
			context->Stroke();
			
			float radius = COMICPOINT_RADIUS / scaleFactor;
			float lineWidth = 2.0 / scaleFactor;
			Color tailColor = CDmeComicSettings::SingleEditTailColor( );
			
			for( int i = 0; i < path->GetPointsCount() ; i++ )
			{
				CDmeComicPoint *currentPoint = path->GetNthPoint( i );
				if( currentPoint && currentPoint->GetIsTailPoint() )
				{
					context->ArcAtPoint( currentPoint->GetX(), currentPoint->GetY(), radius * 2, lineWidth, &tailColor, &tailColor);
				}
			}

			if( m_TextBox )
			{
				m_TextBox->PaintSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
			}
		}
		else
		{
			if( !isDragging )
			{
				context->SetColor( CDmeComicSettings::SelectionColor( CComicBookController::Mode() ));
				context->SetLineWidth(3.0 / scaleFactor);
				context->NewPath();
				context->Rectangle(boundingBoxX, boundingBoxY, boundingBoxW, boundingBoxH);
				context->Stroke();
			}

			if( m_TextBox ) 
			{
				m_TextBox->PaintSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
			}
			
			if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
			{
				CDmaElementArray< CDmeComicTail > *tailArray = GetTailArray();
				int tailCount = tailArray ? tailArray->Count() : 0;
				for( int i=0; i<tailCount; i++ )
				{
					tailArray->Element(i)->PaintSelectionToCairoContext( context, scaleFactor, drawToScreen, isDragging );
				}
			}
		}
	}

}

//-----------------------------------------------------------------------------

bool CDmeComicBalloon::ProcessKeyCodeTyped( vgui::KeyCode code )
{
	if( m_TextBox && CComicBookController::Mode() == COMIC_TEXT_MODE )
	{
		return m_TextBox->ProcessKeyCodeTyped( code );
	}
	return false;
}

bool CDmeComicBalloon::ProcessKeyTyped( wchar_t unichar )
{
	if( m_TextBox && CComicBookController::Mode() == COMIC_TEXT_MODE )
	{
		return m_TextBox->ProcessKeyTyped( unichar );
	}
	return false;
}

bool CDmeComicBalloon::ProcessMouseWheeled( int delta, bool isInSingleEditMode )
{
	if( m_TextBox && CComicBookController::Mode() == COMIC_TEXT_MODE )
	{
		if( CComicVGUIHelper::IsNoModifierKeyDown() || CComicVGUIHelper::IsOnlyControlKeyDown())
		{
			if( m_TextBox->GetTextLength() == 0 || m_TextBox->HasTextSelection() )
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Size", UndoChainMouseWheelFontSize );
				m_TextBox->OnSetFontDelta( -delta );
			}
			else
			{
				CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Size", UndoChainMouseWheelFontSize );
				m_TextBox->SetFontDeltaFromStartToEnd( -delta, 0, m_TextBox->GetTextLength() );
			}
			return true;
		}
		else if( CComicVGUIHelper::IsOnlyShiftKeyDown() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Resize Textbox", UndoChainMouseWheelResizeTextbox );
			ResizeTextBoxByDeltaPercentageOnCenter( (100 - delta) / 100.0, ForceUpdate );
			return true;
		}
	}
	else if( CComicBookController::Mode() == COMIC_LAYOUT_MODE )
	{
		if( CComicVGUIHelper::IsOnlyAltKeyDown() && !isInSingleEditMode )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Framewidth", UndoChainMouseWheelFrameWidth );
			SetFrameWidth( max( 0.0, GetFrameWidth() - (float)delta ));
			return true;
		}
		else if( CComicVGUIHelper::IsOnlyShiftKeyDown() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Resize Text Box", UndoChainMouseWheelResizeTextbox );
			ResizeTextBoxByDeltaPercentageOnCenter( (100 - delta) / 100.0, ForceUpdate );
			return true;
		}
		else if( m_TextBox && CComicVGUIHelper::IsOnlyControlKeyDown() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Size", UndoChainMouseWheelFontSize );
			m_TextBox->OnSetFontDelta( -delta );
			return true;
		}
		else if( CComicVGUIHelper::IsNoModifierKeyDown() )
		{
			CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Resize Bounding Box", UndoChainMouseWheelBoundingBox );
			ResizeBoundingBoxByDeltaPercentageOnCenter( (100 - delta) / 100.0 );
			return true;
		}
	}
	return false;
}

//-----------------------------------------------------------------------------

int CDmeComicBalloon::GetTextCursorIndex( )
{
	if( m_TextBox )
	{
		return m_TextBox->GetTextCursorIndex( );
	}
	else
	{
		return NoSelectionIndex;
	}
}

int CDmeComicBalloon::GetIndexForPosition( float scaledX, float scaledY )
{
	if( m_TextBox )
	{
		return m_TextBox->GetIndexForPosition( scaledX, scaledY );
	}
	else
	{
		return NoSelectionIndex;
	}
}

bool CDmeComicBalloon::ProcessMousePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	if( m_TextBox )
	{
		return m_TextBox->ProcessMousePressed( code, scaledX, scaledY, isShiftDown );
	}
	else
	{
		return false;
	}
}

bool CDmeComicBalloon::ProcessMouseDoublePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	if( m_TextBox )
	{
		return m_TextBox->ProcessMouseDoublePressed( code, scaledX, scaledY, isShiftDown );
	}
	else
	{
		return false;
	}
}

bool CDmeComicBalloon::ProcessMouseTriplePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	if( m_TextBox )
	{
		return m_TextBox->ProcessMouseTriplePressed( code, scaledX, scaledY, isShiftDown );
	}
	else
	{
		return false;
	}
}

void CDmeComicBalloon::SetCurrentTextStyleAccordingToTextCursorIndex()
{
	if( m_TextBox )
	{
		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Text Style", 0 );
		m_TextBox->SetCurrentTextStyleAccordingToTextCursorIndex();
	}
}

void CDmeComicBalloon::SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex, bool ensureTextCursorAtBeginOrEnd )
{
	if( m_TextBox )
	{
		if( selectionStartIndex == selectionEndIndex && selectionStartIndex != -1)
		{
			WantedLog("Error: selection start and end are the same...");
		}
		m_TextBox->SetTextSelectionIndexes( selectionStartIndex, selectionEndIndex, ensureTextCursorAtBeginOrEnd );
	}
}

int CDmeComicBalloon::GetStartSelectionIndex()
{
	if( m_TextBox )
	{
		return m_TextBox->GetTextSelectionStartIndex( );
	}
	else
	{
		return NoSelectionIndex;
	}
}

int CDmeComicBalloon::GetEndSelectionIndex()
{
	if( m_TextBox )
	{
		return m_TextBox->GetTextSelectionEndIndex( );
	}
	else
	{
		return NoSelectionIndex;
	}
}

void CDmeComicBalloon::SetFontFaceName( const char *name )
{
	if( m_TextBox )
	{
		 CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Face", 0 );
		m_TextBox->OnSetFontFaceName( name );
	}
}

const char *CDmeComicBalloon::GetFontFaceName()
{
	if( m_TextBox )
	{
		return m_TextBox->GetFontFaceName();
	}
	else
	{
		return NULL;
	}
}

void CDmeComicBalloon::SetFontSize( float fontSize )
{
	if( m_TextBox )
	{
		 CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Size", 0 );
		m_TextBox->OnSetFontSize( fontSize );
	}
}

void CDmeComicBalloon::SetFontDelta( float fontDelta )
{
	if( m_TextBox )
	{
		 CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Font Size", 0 );
		m_TextBox->OnSetFontDelta( fontDelta );
	}
}

float CDmeComicBalloon::GetFontSize( )
{
	if( m_TextBox )
	{ 
		return m_TextBox->GetFontSize();
	}
	else
	{
		return 0.0;
	}
}

//-----------------------------------------------------------------------------

void CDmeComicBalloon::SetVerticalAlignment( int alignment )
{
	if( m_TextBox )
	{
		 CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Vertical Alignment", 0 );
		m_TextBox->SetVerticalAlignment( alignment );
	}
}

int CDmeComicBalloon::GetVerticalAlignment( )
{
	if( m_TextBox )
	{
		return m_TextBox->GetVerticalAlignment();
	}
	else
	{
		return 0;
	}
}

void CDmeComicBalloon::SetHorizontalAlignment( int alignment )
{
	if( m_TextBox )
	{
		 CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Horizontal Alignment", 0 );
		m_TextBox->SetHorizontalAlignment( alignment );
	}
}

int CDmeComicBalloon::GetHorizontalAlignment( )
{
	if( m_TextBox )
	{
		return m_TextBox->GetHorizontalAlignment();
	}
	else
	{
		return 0;
	}
}

//-----------------------------------------------------------------------------

void CDmeComicBalloon::CycleThroughBalloonTemplates()
{
	DebugLog( "" );
	const char *nextTemplateID = CComicTemplateController::SharedTemplates()->GetNextBalloonTemplateID( this->GetTemplateBaseID() );
	if( nextTemplateID )
	{
		CDmeComicSettings::SetLastBalloonTemplateID( nextTemplateID );
		CComicTemplateController::SharedTemplates()->ReshapeBalloonAccordingToTemplateID( this, nextTemplateID );
	}
}

//------------------------------------------------------------------------------

void CDmeComicBalloon::ReplacePointsOfBodyPathWithPath( CDmeComicPath *path )
{
	// XXX please revisit
	CDmeComicPath *bodyPath = GetPath();
	bodyPath->ResetPath();
	for( int i=0; i < path->GetPointsCount(); i++ )
	{
		bodyPath->GetPoints().AddToTail( path->GetNthPoint( i ) );
	}
}

//-----------------------------------------------------------------------------

void CDmeComicBalloon::AddComicTail( CDmeComicTail *aTail )
{
	m_TailArray.AddToTail( aTail );
}

bool CDmeComicBalloon::RemoveComicTail( CDmeComicTail *aTail )
{
	int index = m_TailArray.Find( aTail );
	if( index != m_TailArray.InvalidIndex() )
	{
		m_TailArray.Remove( index );
		// XXX might have to adapt bounding box...
		return true;
	}
	else
	{
		return false;
	}
}

void CDmeComicBalloon::RemoveAllComicTails()
{
	m_TailArray.RemoveAll();
}
