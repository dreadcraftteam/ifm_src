//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h" // must be before class header file
#include "datamodel/dmelementfactoryhelper.h"
#include "dmecomictextbox.h"
#include "comicbookcontroller.h"
#include "comicbookpasteboard.h"
#include "cairocontext.h"
#include "dmecomicpoint.h"
#include "dmecomicpath.h"
#include "dmecomicmetaobject.h"
#include "dmecomictextchar.h"
#include "comicbooklogging.h"
#include "comicmodelfactory.h"
#include "comicalignment.h"
#include "cairopangolayout.h"
#include "comicvguihelper.h"
#include "dmecomicsettings.h"
#include "comicundoelements.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//-----------------------------------------------------------------------------
IMPLEMENT_ELEMENT_FACTORY( DmeComicTextBox, CDmeComicTextBox );

//-----------------------------------------------------------------------------

void CDmeComicTextBox::OnConstruction()
{
	m_bIsDuringUndo = false;

	m_VerticalAlignment.Init( this, "verticalAlignment" );
	m_HorizontalAlignment.Init( this, "horizontalAlignment" );
	m_WrapMode.Init( this, "wrapMode" );
	m_Indent.Init( this, "indent" );
	m_Spacing.Init( this, "spacing" );

	m_TextCharArray.Init( this, "textCharArray", FATTRIB_HAS_CALLBACK );
	
	SetVerticalAlignment( Middle_VerticalAlignment );
	SetHorizontalAlignment( Center_HorizontalAlignment );
	
	m_WrapMode.Set( WrapMode_WordChar );
	m_Indent.Set( 0.0 );
	m_Spacing.Set( 0.0 );

	m_CairoPangoLayout = NULL;
	
	m_nTextCursorIndex = 0;
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
}

void CDmeComicTextBox::OnDestruction()
{
}

void CDmeComicTextBox::OnElementUnserialized()
{
	BaseClass::OnElementUnserialized();
	UpdateMarkupTextOfPangoLayout();
}

void CDmeComicTextBox::OnAttributeChanged( CDmAttribute *pAttribute )
{
	BaseClass::OnAttributeChanged( pAttribute );

	if( !m_bIsDuringUndo )
	{
		if( pAttribute == m_TextCharArray.GetAttribute() )
		{
			UpdateMarkupTextOfPangoLayout();
		}
	}
}

//-----------------------------------------------------------------------------

CDmeComicMetaObject *CDmeComicTextBox::GetParentObject()
{
	return FindReferringElement< CDmeComicMetaObject >( this, "textBox" );
}

bool CDmeComicTextBox::HasParentObject()
{
	return true;
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::SetSelectedPath( CDmeComicPath *newValue )
{
	DebugLog("XXX THIS SHOULD NOT HAPPEN");
}

CDmeComicPath *CDmeComicTextBox::GetSelectedPath()
{
	return GetPath();
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::SetVerticalAlignment( int verticalAlignment )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Vertical Alignment", 0 );
	m_VerticalAlignment.Set( verticalAlignment );
}

int CDmeComicTextBox::GetVerticalAlignment()
{
	return m_VerticalAlignment.Get();
}

void CDmeComicTextBox::SetHorizontalAlignment( int horizontalAlignment )
{
	CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Set Horizontal Alignment", 0 );
	m_HorizontalAlignment.Set( horizontalAlignment );
}

int CDmeComicTextBox::GetHorizontalAlignment()
{
	return m_HorizontalAlignment.Get();
}

//-----------------------------------------------------------------------------

CCairoPangoLayout *CDmeComicTextBox::GetCairoPangoLayout()
{
	return m_CairoPangoLayout;
}




int CDmeComicTextBox::GetTextLength()
{
	return m_TextCharArray.Count();
}


void CDmeComicTextBox::ResetText( )
{
	if( m_TextCharArray.Count() > 0 )
	{
		m_TextCharArray.RemoveAll();
		m_TextCharArray.Purge();
	}
}

void CDmeComicTextBox::MarkupStringWithStyle( CUtlString& string, 
											 CDmeComicTextStyle *style,
											 CUtlString& markupString )
{
	if( style != NULL )
	{
		if( style->IsBold() )
		{
			markupString = markupString + "<b>";
		}
		if( style->IsItalic() )
		{
			markupString = markupString + "<i>";
		}
		markupString = markupString +
			"<span " +
			style->GetSpanArguments() +
			">" +
			string +
			"</span>";
		if( style->IsItalic() )
		{
			markupString = markupString + "</i>";
		}
		if( style->IsBold() )
		{
			markupString = markupString + "</b>";
		}
	}
}

void CDmeComicTextBox::UpdateMarkupTextOfPangoLayout()
{
	if( m_CairoPangoLayout != NULL )
	{
		CUtlString completeMarkupString;
		CUtlString currentMarkupString;
		int textCharArrayCount =  m_TextCharArray.Count();
		CDmeComicTextStyle *currentStyle = NULL;
		for( int i = 0; i < textCharArrayCount; i++ )
		{
			if( currentStyle == m_TextCharArray[ i ]->GetStyle() )
			{
				currentMarkupString = currentMarkupString + m_TextCharArray[ i ]->GetUTF8Char();
			}
			else
			{
				if( currentStyle != NULL )
				{
					MarkupStringWithStyle( currentMarkupString, currentStyle, completeMarkupString );
				}			

				currentStyle = m_TextCharArray[ i ]->GetStyle();
				currentMarkupString = m_TextCharArray[ i ]->GetUTF8Char();
			}
		}
		if( currentMarkupString.Length() > 0 )
		{
			MarkupStringWithStyle( currentMarkupString, currentStyle, completeMarkupString );
		}
		completeMarkupString = completeMarkupString + "\0";	
		m_CairoPangoLayout->SetMarkupText( completeMarkupString.Get() );
	}
}

void CDmeComicTextBox::DeleteTextSelection()
{
	if( HasTextSelection() )
	{
		if( GetTextCursorIndex() != GetTextSelectionStartIndex() )
		{
			SetTextCursorIndex( GetTextSelectionStartIndex() );
		}
		m_TextCharArray.RemoveMultiple( GetTextSelectionStartIndex(), GetTextSelectionEndIndex() - GetTextSelectionStartIndex());
		SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	}
}


//-----------------------------------------------------------------------------

CCairoContext *CDmeComicTextBox::EnsureCairoPangoLayout( CCairoContext *context )
{
	CCairoContext *oldContext = NULL;
	if( m_CairoPangoLayout == NULL )
	{
		m_CairoPangoLayout = new CCairoPangoLayout( context );
		UpdateMarkupTextOfPangoLayout();
		UpdatePangoLayoutWithCurrentStyle();
	} 
	else if( context != m_CairoPangoLayout->GetCairoContext() )
	{
		oldContext = m_CairoPangoLayout->GetCairoContext();
		m_CairoPangoLayout->SetCairoContext( context );
		UpdateMarkupTextOfPangoLayout();
	}
	return oldContext;
}

//-----------------------------------------------------------------------------

int CDmeComicTextBox::GetPangoIndexForTextIndex( int textIndex )
{
	int returnIndex = 0;
	for( int i=0; i < min( textIndex, m_TextCharArray.Count()); i++ )
	{
		returnIndex += m_TextCharArray[i]->GetCharLength();
	}
	return returnIndex;
}

int CDmeComicTextBox::GetTextIndexForPangoIndex( int pangoIndex)
{
	int pangoCounter = 0;
	int returnIndex = 0;
	for( int i=0; i < m_TextCharArray.Count(); i++ )
	{
		pangoCounter += m_TextCharArray[i]->GetCharLength();
		returnIndex = i;
		if( pangoCounter > pangoIndex )
		{
			break;
		}
	}

	return returnIndex;
}

int CDmeComicTextBox::GetLineForTextIndex( int textIndex )
{
	int pangoIndex = GetPangoIndexForTextIndex( textIndex );
	return m_CairoPangoLayout->GetLineOfPangoIndex( pangoIndex );
}

int CDmeComicTextBox::GetTextIndexForLineRelativeToTextIndex( int textIndex, bool isAbove )
{
	int pangoIndex = GetPangoIndexForTextIndex( textIndex );
	int returnPangoIndex = m_CairoPangoLayout->GetPangoIndexForLineRelativeToIndex( pangoIndex, isAbove );
	return GetTextIndexForPangoIndex( returnPangoIndex );
}

void CDmeComicTextBox::GetTextIndicesOfLine( int line, int *textStart, int *textEnd )
{
	int pangoStart, pangoLength;
	m_CairoPangoLayout->GetPangoIndicesOfLine( line, &pangoStart, &pangoLength );
	*textStart = GetTextIndexForPangoIndex( pangoStart );
	*textEnd = GetTextIndexForPangoIndex( pangoStart + pangoLength );
}

int CDmeComicTextBox::GetTotalLineCount()
{
	return m_CairoPangoLayout ? m_CairoPangoLayout->GetTotalLineCount() : 0;
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::PaintPangoTextSelection( CCairoContext *context )
{
	// the drawing needs to be done here, because of the umlauts etc...
	Color selectionColor = CDmeComicSettings::TextSelectionColor();

	float originX, originY;
	m_CairoPangoLayout->GetLayoutOrigin( this, &originX, &originY );
	
	context->SetLineWidth( 1.0 );
	int red, green, blue, alpha;
	selectionColor.GetColor( red, green, blue, alpha );
	context->SetColor( red, green, blue );
	PangoRectangle graphemRectangle;
	int currentTextLength = GetTextLength();

	if( m_nSelectionStartIndex >= 0 
		&& m_nSelectionStartIndex < currentTextLength 
		&& m_nSelectionEndIndex >= m_nSelectionStartIndex 
		&& m_nSelectionEndIndex  < currentTextLength + 1)
	{

		context->PushGroup();

		int currentPangoIndex = GetPangoIndexForTextIndex( m_nSelectionStartIndex );
		for( int i = m_nSelectionStartIndex; i < m_nSelectionEndIndex; i++ )
		{
			CDmeComicTextChar *currentChar = m_TextCharArray[ i ];

			pango_layout_index_to_pos( m_CairoPangoLayout->GetPangoLayout(), currentPangoIndex, &graphemRectangle);
			context->NewPath();
			context->Rectangle( 
				originX + pango_units_to_double( graphemRectangle.x),
				originY + pango_units_to_double( graphemRectangle.y), 
				pango_units_to_double( graphemRectangle.width) + 0.1,
				pango_units_to_double( graphemRectangle.height ) + 0.1
				);
			context->StrokePreserve();
			context->Fill();
			currentPangoIndex += currentChar->GetCharLength();
		}

		context->PopGroupToSource();
		context->PaintWithAlpha( alpha );
	}
}

void CDmeComicTextBox::PaintPangoLayoutToCairoContext( CCairoContext *context , 
													  float scaleFactor, 
													  bool drawToScreen, 
													  bool isDragging,
													  bool drawSelected
													  )
{
	CCairoContext *restoreCairoContext = EnsureCairoPangoLayout( context );

	CDmeComicPoint *textboxPoint = this->GetPath()->GetUpperLeftPoint();
	context->Save();
	context->MoveTo( textboxPoint->GetX() , textboxPoint->GetY() );
	
	context->SetColor( 0, 0, 0, 255 );
	m_CairoPangoLayout->UpdateLayout( this );
	if( drawSelected && drawToScreen && HasTextSelection() )
	{
		PaintPangoTextSelection( context );
	}
	context->SetColor( 0, 0, 0, 255 );
	m_CairoPangoLayout->PaintLayout( this );
	
	if( drawSelected && drawToScreen )
	{
		Color cursorColor = CDmeComicSettings::TextCursorColor();
		int pangoIndex = GetPangoIndexForTextIndex( GetTextCursorIndex( ) );
		m_CairoPangoLayout->PaintTextCursorAtPangoIndex( this, &cursorColor, scaleFactor, pangoIndex );
	}
	context->Restore();

	if( !drawToScreen && context != restoreCairoContext )
	{
		// Restore the old cairo context
		EnsureCairoPangoLayout( restoreCairoContext );
	}
}

void CDmeComicTextBox::PaintBoundingBoxToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, Color *color )
{
	CDmeComicPath *textBoxPath = GetPath( );
	if( textBoxPath )
	{
		context->Save();
		context->SetColor( *color );
		context->SetLineWidth( TEXTBOX_LINE_WIDTH / scaleFactor );
		context->Path( textBoxPath );
		context->Stroke();
		context->Restore();
	}
}

void CDmeComicTextBox::PaintToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	PaintPangoLayoutToCairoContext( context, scaleFactor, drawToScreen, isDragging, false);
}

void CDmeComicTextBox::PaintSingleEditSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	CDmeComicMetaObject *parentObject = GetParentObject();

	if( parentObject )
	{
		float lineWidth = 2.0 / scaleFactor;
		float radius = COMICPOINT_RADIUS / scaleFactor;

		Color selectedPointColor = CDmeComicSettings::SingleEditSelectedPointColor( ); 
		Color color = CDmeComicSettings::TextBoundingBoxColor( );
		Color tailColor = CDmeComicSettings::SingleEditTailColor( );

		PaintBoundingBoxToCairoContext( context, scaleFactor, drawToScreen, &color );
		PaintPangoLayoutToCairoContext( context, scaleFactor, drawToScreen, isDragging, false );

		CDmeComicPath *textBoxPath = GetPath( );
		if( textBoxPath )
		{
			context->DrawControlPointsForPath( textBoxPath, lineWidth, radius, &color, &selectedPointColor, &tailColor);
		}
	}
}

void CDmeComicTextBox::PaintSelectionToCairoContext( CCairoContext *context , float scaleFactor, bool drawToScreen, bool isDragging )
{
	CDmeComicMetaObject *parentObject = GetParentObject();

	if( parentObject )
	{
		PaintPangoLayoutToCairoContext( context, scaleFactor, drawToScreen, isDragging, CComicBookController::Mode() == COMIC_TEXT_MODE );
	}
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::UpdatePangoLayoutWithCurrentStyle()
{
	CDmeComicTextStyle *currentStyle = NULL;
	if( GetTextLength() > 0 )
	{
		int styleCursorIndex = max( 0, m_nTextCursorIndex - 1);
		CDmeComicTextChar *currentTextChar = m_TextCharArray[ styleCursorIndex ]; 
		if( currentTextChar )
		{
			currentStyle = currentTextChar->GetStyle(); 
		}
	}
	else
	{
		currentStyle = CDmeComicTextStyle::Current();
	}

	if( m_CairoPangoLayout != NULL && currentStyle != NULL )
	{
		m_CairoPangoLayout->SetDefaultFontFaceNameAndSize( currentStyle->GetFontFaceName(), currentStyle->GetFontSize() );
	}
}

void CDmeComicTextBox::SetTextCursorIndex( int newIndex )
{
	m_nTextCursorIndex = newIndex;
	UpdatePangoLayoutWithCurrentStyle();
}

int CDmeComicTextBox::GetTextCursorIndex( )
{
	return m_nTextCursorIndex;
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::OnMoveCharacterLeft()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		SetTextCursorIndex( GetTextSelectionStartIndex() );
	}
	else {
		if( !IsCursorAtBegin() )
		{
			SetTextCursorIndex( GetTextCursorIndex() - 1 );
		}
	}
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );

}

void CDmeComicTextBox::OnMoveCharacterRight()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		SetTextCursorIndex( GetTextSelectionEndIndex() );
	}
	else {
		if( !IsCursorAtEnd() )
		{
			SetTextCursorIndex( GetTextCursorIndex() + 1 );
		}
	}
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
}

void CDmeComicTextBox::OnMoveLineUp()
{
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );

	int currentTextLine = GetLineForTextIndex( GetTextCursorIndex() );
	if(	currentTextLine > 0 )
	{
		int textIndex = GetTextIndexForLineRelativeToTextIndex( GetTextCursorIndex(), true );
		SetTextCursorIndex( textIndex );
	}
}

void CDmeComicTextBox::OnMoveLineDown()
{
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );

	int currentTextLine = GetLineForTextIndex( GetTextCursorIndex() );
	int currentTotalLineCount = GetTotalLineCount();

	if( currentTextLine + 1 < currentTotalLineCount )
	{
		int textIndex = GetTextIndexForLineRelativeToTextIndex( GetTextCursorIndex(), false );
		SetTextCursorIndex( textIndex );
	}
}

void CDmeComicTextBox::OnMoveLineBeginningUp()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	int textCursorIndex = GetTextCursorIndex();
	int lineNumber = GetLineForTextIndex( textCursorIndex );
	int startIndex, endIndex;
	GetTextIndicesOfLine( lineNumber, &startIndex, &endIndex );
	
	if( startIndex == textCursorIndex )
	{
		if( lineNumber != 0 )
		{
			GetTextIndicesOfLine( lineNumber - 1, &startIndex, &endIndex);
			SetTextCursorIndex( startIndex );
		}
	}
	else
	{
		SetTextCursorIndex( startIndex );
	}
}

void CDmeComicTextBox::OnMoveLineBeginningDown()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	int textCursorIndex = GetTextCursorIndex();
	if( IsCursorInLastLine() )
	{
		OnMoveToEnd();
	}
	else
	{
		int lineNumber = GetLineForTextIndex( textCursorIndex );
		int startIndex, endIndex;
		GetTextIndicesOfLine( lineNumber + 1, &startIndex, &endIndex);
		SetTextCursorIndex( startIndex );
	}
}

void CDmeComicTextBox::OnSelectLineBeginningUp()
{
	DebugLog( "" );
	int textCursorIndex = HasTextSelection() ? GetTextSelectionStartIndex() : GetTextCursorIndex();
	int lineNumber = GetLineForTextIndex( textCursorIndex );
	int endIndex = HasTextSelection() ? GetTextSelectionEndIndex() : GetTextCursorIndex();
	int startIndex, lineEndIndex;
	GetTextIndicesOfLine( lineNumber, &startIndex, &lineEndIndex );
	if( startIndex == textCursorIndex )
	{
		if( lineNumber != 0 )
		{
			GetTextIndicesOfLine( lineNumber - 1, &startIndex, &lineEndIndex);
			SetTextCursorIndex( startIndex );
			SetTextSelectionIndexes( startIndex, endIndex );
		}
	}
	else
	{
		SetTextCursorIndex( startIndex );
		SetTextSelectionIndexes( startIndex, endIndex );
	}

}

void CDmeComicTextBox::OnSelectLineBeginningDown()
{
	DebugLog( "" );
	int textCursorIndex = HasTextSelection() ? GetTextSelectionEndIndex() : GetTextCursorIndex();
	int startIndex = HasTextSelection() ? GetTextSelectionStartIndex() : GetTextCursorIndex();
	if( IsCursorInLastLine() )
	{
		OnSelectAllWordsAfter();
	}
	else
	{
		int lineNumber = GetLineForTextIndex( textCursorIndex );
		int startLineIndex, endLineIndex;
		GetTextIndicesOfLine( lineNumber + 1, &startLineIndex, &endLineIndex );
		SetTextCursorIndex( startLineIndex );
		SetTextSelectionIndexes( startIndex, startLineIndex );
	}
}

//=============================================================================

void CDmeComicTextBox::OnBackspace()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		DeleteTextSelection();
	}
	else if( !IsCursorAtBegin() )
	{
		// first move then backspace
		OnMoveCharacterLeft();
		m_TextCharArray.Remove( GetTextCursorIndex() );
	}
}

void CDmeComicTextBox::OnDelete()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		DeleteTextSelection();
	}
	else if( !IsCursorAtEnd() )
	{
		m_TextCharArray.Remove( GetTextCursorIndex() );
	}
}

void CDmeComicTextBox::OnMoveToBegin()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	SetTextCursorIndex( 0 );
}

void CDmeComicTextBox::OnMoveToEnd()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	SetTextCursorIndex( GetTextLength() );
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::OnSelectCharacterLeft()
{
	DebugLog( "" );
	if( !IsCursorAtBegin() )
	{
		int textCursorIndex = GetTextCursorIndex();
		if( HasTextSelection() )
		{
			if( textCursorIndex == GetTextSelectionEndIndex() )
			{
				if( GetTextSelectionEndIndex() - GetTextSelectionStartIndex() == 1 )
				{
					SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
					SetTextCursorIndex( textCursorIndex - 1 );
				}
				else 
				{
					SetTextSelectionIndexes( GetTextSelectionStartIndex() , GetTextSelectionEndIndex() - 1 );
				}
			}
			else
			{
				SetTextSelectionIndexes( GetTextSelectionStartIndex() - 1, GetTextSelectionEndIndex() );
			}
		}
		else
		{
			if( textCursorIndex != NoSelectionIndex )
			{			
				SetTextSelectionIndexes( textCursorIndex - 1, textCursorIndex ); 
				SetTextCursorIndex( textCursorIndex - 1 );
			}
		}
	}
}

void CDmeComicTextBox::OnSelectCharacterRight()
{
	DebugLog( "" );
	if( !IsCursorAtEnd() )
	{
		int textCursorIndex = GetTextCursorIndex();
		if( HasTextSelection() )
		{
			if( textCursorIndex == GetTextSelectionStartIndex() )
			{
				if( GetTextSelectionEndIndex() - GetTextSelectionStartIndex() == 1 )
				{
					SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
					SetTextCursorIndex( textCursorIndex + 1 );
				}
				else 
				{
					SetTextSelectionIndexes( GetTextSelectionStartIndex() + 1, GetTextSelectionEndIndex() );
				}
			}
			else
			{
				SetTextSelectionIndexes( GetTextSelectionStartIndex(), GetTextSelectionEndIndex() + 1 );
			}
		}
		else
		{
			if( textCursorIndex != NoSelectionIndex )
			{
				SetTextSelectionIndexes( textCursorIndex, textCursorIndex + 1 );
				SetTextCursorIndex( textCursorIndex + 1 );
			}
		}
	}
}


void CDmeComicTextBox::FindWordBoundaryBackwardFromIndex( int index, int *wordIndex, bool *isAtStart)
{
	*isAtStart = (index == 0);
	*wordIndex = NoSelectionIndex;
	if( index > 0 )
	{
		int currentIndex = index - 1;
		
		if( m_TextCharArray[ currentIndex ]->IsWhitespace() )
		{
			while( currentIndex > 0 && m_TextCharArray[ --currentIndex ]->IsWhitespace() )
				;
			if( m_TextCharArray[ currentIndex ]->IsAlphaNumeric() )
			{
				while( currentIndex > 0 && m_TextCharArray[ --currentIndex ]->IsAlphaNumeric() )
					;
			} 
			else if( m_TextCharArray[ currentIndex ]->IsPunctuation() )
			{
				while( currentIndex > 0 && m_TextCharArray[ --currentIndex ]->IsPunctuation() )
					;
			}
		}
		else if( m_TextCharArray[ currentIndex ]->IsPunctuation() )
		{
			while( currentIndex > 0 && m_TextCharArray[ --currentIndex ]->IsPunctuation() )
				;
		}
		else if( m_TextCharArray[ currentIndex ]->IsAlphaNumeric() )
		{
			while( currentIndex > 0 && m_TextCharArray[ --currentIndex ]->IsAlphaNumeric() )
				;
		}
		*isAtStart = (currentIndex == 0);
		*wordIndex = *isAtStart ? currentIndex : currentIndex + 1;
		
	}
}

void CDmeComicTextBox::FindWordBoundaryForwardFromIndex( int index, int *wordIndex, bool *isAtEnd )
{
	int maximumIndex = GetTextLength() - 1;
	*isAtEnd = (index == maximumIndex);
	*wordIndex = NoSelectionIndex;
	
	if( index <= maximumIndex )
	{
		int currentIndex = index;

		if( m_TextCharArray[ currentIndex ]->IsWhitespace() )
		{
			while( currentIndex < maximumIndex && m_TextCharArray[ ++currentIndex ]->IsWhitespace() )
				;
		}
		else if( m_TextCharArray[ currentIndex ]->IsPunctuation() )
		{
			while( currentIndex < maximumIndex && m_TextCharArray[ ++currentIndex ]->IsPunctuation() )
				;
			if( m_TextCharArray[ currentIndex ]->IsWhitespace() )
			{
				while( currentIndex < maximumIndex && m_TextCharArray[ ++currentIndex ]->IsWhitespace() )
					;
			}
		}
		else if( m_TextCharArray[ currentIndex ]->IsAlphaNumeric() )
		{
			while( currentIndex < maximumIndex && m_TextCharArray[ ++currentIndex ]->IsAlphaNumeric() )
				;
			if( m_TextCharArray[ currentIndex ]->IsWhitespace() )
			{
				while( currentIndex < maximumIndex && m_TextCharArray[ ++currentIndex ]->IsWhitespace() )
					;
			}
		}
		*isAtEnd = (currentIndex == maximumIndex);
		*wordIndex = *isAtEnd ? currentIndex + 1 : currentIndex;
	}
}

void CDmeComicTextBox::OnMoveWordLeft()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );

	int wordIndex;
	bool isAtStart;
	FindWordBoundaryBackwardFromIndex( GetTextCursorIndex(), &wordIndex, &isAtStart );

	if( wordIndex == NoSelectionIndex && isAtStart )
	{
		OnMoveCharacterLeft();
	}
	else
	{
		SetTextCursorIndex( wordIndex );
	}
}

void CDmeComicTextBox::OnMoveWordRight()
{
	DebugLog( "" );
	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );

	int wordIndex;
	bool isAtEnd;
	FindWordBoundaryForwardFromIndex( GetTextCursorIndex(), &wordIndex, &isAtEnd );
	if( wordIndex == NoSelectionIndex && isAtEnd )
	{
		OnMoveCharacterRight();
	}
	else
	{
		SetTextCursorIndex( wordIndex );
	}
}

void CDmeComicTextBox::OnSelectWordLeft()
{
	DebugLog( "" );
	int textCursorIndex = GetTextCursorIndex();
	bool isAtStart;
	int wordIndex;
	FindWordBoundaryBackwardFromIndex( textCursorIndex, &wordIndex, &isAtStart );

	if( wordIndex == NoSelectionIndex )
	{
		OnSelectCharacterLeft();
	}
	else
	{
		if( HasTextSelection() )
		{

			if( textCursorIndex == GetTextSelectionEndIndex() )
			{
				if( wordIndex <= GetTextSelectionStartIndex() )
				{
					SetTextSelectionIndexes( wordIndex, GetTextSelectionStartIndex() );
				}
				else
				{
					SetTextSelectionIndexes( GetTextSelectionStartIndex(), wordIndex );
				}
			}
			else
			{
				SetTextSelectionIndexes( wordIndex, GetTextSelectionEndIndex() );
			}
		}
		else
		{
			SetTextSelectionIndexes( wordIndex, textCursorIndex );
		}
		SetTextCursorIndex( wordIndex );
	}
}

void CDmeComicTextBox::OnSelectWordRight()
{
	DebugLog( "" );
	int textCursorIndex = GetTextCursorIndex();
	int wordIndex;
	bool isAtEnd;
	FindWordBoundaryForwardFromIndex( textCursorIndex, &wordIndex, &isAtEnd );

	if( wordIndex == NoSelectionIndex )
	{
		OnSelectCharacterRight();
	}
	else
	{
		if( HasTextSelection() )
		{
			if( textCursorIndex == GetTextSelectionStartIndex() )
			{
				if( wordIndex >= GetTextSelectionEndIndex() )
				{
					SetTextSelectionIndexes( GetTextSelectionEndIndex(), wordIndex );
				}
				else
				{
					SetTextSelectionIndexes( wordIndex, GetTextSelectionEndIndex() );
				}
			}
			else
			{
				SetTextSelectionIndexes( GetTextSelectionStartIndex(), wordIndex );
			}
		}
		else
		{
			SetTextSelectionIndexes( textCursorIndex, wordIndex );
		}
		SetTextCursorIndex( wordIndex );
	}
}

void CDmeComicTextBox::OnSelectAllWordsBefore()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		SetTextSelectionIndexes( 0, GetTextSelectionEndIndex() );
	}
	else
	{
		SetTextSelectionIndexes( 0, GetTextCursorIndex() );
		SetTextCursorIndex( 0 );
	}
}

void CDmeComicTextBox::OnSelectAllWordsAfter()
{
	DebugLog( "" );
	int lastCharacterIndex = GetTextLength();
	if( HasTextSelection() )
	{
		SetTextSelectionIndexes( GetTextSelectionStartIndex(), lastCharacterIndex );
	}
	else
	{
		SetTextSelectionIndexes( GetTextCursorIndex(), lastCharacterIndex );
		SetTextCursorIndex( lastCharacterIndex );
	}
}

void CDmeComicTextBox::OnSelectLineUp()
{
	DebugLog( "" );
	int textCursorIndex = GetTextCursorIndex();
	int currentTextLine = GetLineForTextIndex( textCursorIndex );

	int textIndex = (currentTextLine != 0 ) ? GetTextIndexForLineRelativeToTextIndex( textCursorIndex, true ) : 0;
	if( HasTextSelection() )
	{
		SetTextSelectionIndexes( textIndex, GetTextSelectionEndIndex() );
	}
	else
	{
		SetTextSelectionIndexes( textIndex, textCursorIndex );
	}
	SetTextCursorIndex( textIndex );
}

void CDmeComicTextBox::OnSelectLineDown()
{
	DebugLog( "" );
	int textCursorIndex = GetTextCursorIndex();
	int currentTextLine = GetLineForTextIndex( textCursorIndex );
	int currentTotalLineCount = GetTotalLineCount();

	int textIndex = ( currentTextLine + 1 < currentTotalLineCount ) ? 
		GetTextIndexForLineRelativeToTextIndex( GetTextCursorIndex(), false ) : GetTextLength();
	if( HasTextSelection() )
	{
		SetTextSelectionIndexes( GetTextSelectionStartIndex(), textIndex );
	}
	else
	{
		SetTextSelectionIndexes( textCursorIndex, textIndex );
	}
	SetTextCursorIndex( textIndex );
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::OnSelectAll()
{
	DebugLog( "" );
	int lastCharacterIndex = GetTextLength();
	SetTextSelectionIndexes( 0, lastCharacterIndex );
	SetTextCursorIndex( lastCharacterIndex );
}

void CDmeComicTextBox::OnToggleSelectedTextBold()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		for( int i = GetTextSelectionStartIndex(); i < GetTextSelectionEndIndex(); i++ )
		{
			m_TextCharArray[i]->SetBold( !m_TextCharArray[i]->IsBold() );
		}
		UpdateMarkupTextOfPangoLayout();
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		bool newBold = !currentTextStyle->IsBold();	
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithBold( true, newBold );
		CDmeComicTextStyle::SetCurrent( newTextStyle );
	}
}

void CDmeComicTextBox::OnToggleSelectedTextItalic()
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		for( int i = GetTextSelectionStartIndex(); i < GetTextSelectionEndIndex(); i++ )
		{
			m_TextCharArray[i]->SetItalic( !m_TextCharArray[i]->IsItalic() );
		}
		UpdateMarkupTextOfPangoLayout();
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		bool newItalic = !currentTextStyle->IsItalic();	
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithItalic( true, newItalic );
		CDmeComicTextStyle::SetCurrent( newTextStyle );
	}
}

void CDmeComicTextBox::OnShiftEnter()
{
	InsertWCHARInTextFromTyping( L'\n' );
}

void CDmeComicTextBox::OnSetFontFaceName( const char *name )
{
	DebugLog( "" );
	if( HasTextSelection() )
	{
		for( int i = GetTextSelectionStartIndex(); i < GetTextSelectionEndIndex(); i++ )
		{
			m_TextCharArray[i]->SetFontFaceName( name );
		}
		UpdateMarkupTextOfPangoLayout();
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithFontFaceName( true, name);
		CDmeComicTextStyle::SetCurrent( newTextStyle );
	}
}

const char *CDmeComicTextBox::GetFontFaceName()
{
	// XXX SLA Be aware: the value might not be the right one
	if( m_CairoPangoLayout )
	{
		return m_CairoPangoLayout->GetDefaultFontFaceName();
	}
	else
	{
		return NULL;
	}
}

void CDmeComicTextBox::OnSetFontSize( float size )
{
	if( HasTextSelection() )
	{
		for( int i = GetTextSelectionStartIndex(); i < GetTextSelectionEndIndex(); i++ )
		{
			m_TextCharArray[i]->SetFontSize( size);
		}
		UpdateMarkupTextOfPangoLayout();
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithFontSize( true, size);
		CDmeComicTextStyle::SetCurrent( newTextStyle );
	}
}

void CDmeComicTextBox::SetFontDeltaFromStartToEnd( float delta, int startIndex, int endIndex )
{
	for( int i = startIndex; i < endIndex; i++ )
	{
		float newFontSize = max( 3.0, m_TextCharArray[i]->GetFontSize() + (float)delta);
		m_TextCharArray[i]->SetFontSize( newFontSize );
	}
	UpdateMarkupTextOfPangoLayout();

	CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
	float newTextStyleSize = max( 3.0, currentTextStyle->GetFontSize() + (float)delta);
	CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithFontSize( true, newTextStyleSize );
	CDmeComicTextStyle::SetCurrent( newTextStyle );
}

void CDmeComicTextBox::OnSetFontDelta( float delta )
{
	if( HasTextSelection() && GetTextLength() > 0 )
	{
		SetFontDeltaFromStartToEnd( delta, GetTextSelectionStartIndex(), GetTextSelectionEndIndex() );
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		float newFontSize = max( 3.0, currentTextStyle->GetFontSize() + (float)delta);
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithFontSize( true, newFontSize );
		CDmeComicTextStyle::SetCurrent( newTextStyle );
		
		m_CairoPangoLayout->SetDefaultFontFaceNameAndSize( newTextStyle->GetFontFaceName(), newTextStyle->GetFontSize() );
	}
}

float CDmeComicTextBox::GetFontSize()
{
	// XXX SLA Be aware: the value might not be the right one
	if( m_CairoPangoLayout )
	{
		return m_CairoPangoLayout->GetDefaultFontSize();
	}
	else
	{
		return 0.0;
	}
}

void CDmeComicTextBox::OnSetForegroundColor( Color color )
{
	if( HasTextSelection() )
	{
		for( int i = GetTextSelectionStartIndex(); i < GetTextSelectionEndIndex(); i++ )
		{
			m_TextCharArray[i]->SetColor( color );
		}
		UpdateMarkupTextOfPangoLayout();
	}
	else
	{
		CDmeComicTextStyle *currentTextStyle = CDmeComicTextStyle::Current();
		CDmeComicTextStyle *newTextStyle = currentTextStyle->FindSameWithColor( true, color);
		CDmeComicTextStyle::SetCurrent( newTextStyle );
	}
}

void CDmeComicTextBox::OnCut()
{
	OnCopy();
	OnDelete();
}

void CDmeComicTextBox::OnCopy()
{
	CUtlVector< CDmeComicTextChar *>copiedChars;

	int startIndex = 0;
	int endIndex = GetTextLength();
	if( HasTextSelection() )
	{
		startIndex = GetTextSelectionStartIndex();
		endIndex = GetTextSelectionEndIndex();
	}

	for( int i = startIndex; i < endIndex; i++ )
	{
		copiedChars.AddToTail( m_TextCharArray[i]->Copy( TD_DEEP ) );
	}

	if( copiedChars.Count() > 0 )
	{
		CComicBookController::GeneralPasteboard()->SetObjects( copiedChars );
	}
}


void CDmeComicTextBox::OnPaste()
{
	CUtlVector< KeyValues * > keyValuesList;
	CComicBookController::GeneralPasteboard()->GetClipboardData( keyValuesList );
	
	CUtlVector< CDmeComicTextChar *>textCharVector;
	bool pasteboardWasUnicodeAndContainedMultipleBalloons = false;

	if( CComicBookController::GeneralPasteboard()->IsUnicodeString() )
	{
		const wchar_t *pUnicodeString = keyValuesList[0]->GetWString( "unicode" );
		int positionOfCRLFCRLF = CComicVGUIHelper::GetPositionOfCRLFCRLFInUnicode( pUnicodeString );
		int pUnicodeLength = V_wcslen( pUnicodeString );	
		if( positionOfCRLFCRLF >= 0 )
		{
			pasteboardWasUnicodeAndContainedMultipleBalloons = true;
			pUnicodeLength = positionOfCRLFCRLF;
		}
		for( int i = 0; i<pUnicodeLength; i++ )
		{
			wchar_t currentWChar = pUnicodeString[ i ];
			if( currentWChar != '\n' )
			{
				CDmeComicTextChar *currentTextChar = CComicModelFactory::CreateTextChar( 
					this->GetFileId(), 
					currentWChar,
					CDmeComicTextStyle::Current() );
					currentTextChar = currentTextChar->Copy( TD_DEEP );
					textCharVector.AddToTail( currentTextChar );
			}
		}
	}
	else if ( CComicBookController::GeneralPasteboard()->IsAllTextChars() )
	{
		for( int i = 0; i<keyValuesList.Count(); i++ )
		{
			KeyValues *currentKeyValues = keyValuesList[i];
			CDmeComicTextChar *currentTextChar = NULL;
			bool success = CComicSFMHelper::GetFromKeyValues< CDmeComicTextChar >( currentKeyValues, currentTextChar );
			if( success )
			{
				currentTextChar = currentTextChar->Copy( TD_DEEP );
				textCharVector.AddToTail( currentTextChar );
			}
		}
	}
	
	int textCharVectorCount = textCharVector.Count();

	if( textCharVectorCount > 0 )
	{
		int startIndex = GetTextCursorIndex();
		int currentIndex = startIndex;

		if( HasTextSelection() )
		{
			startIndex = GetTextSelectionStartIndex();
			DeleteTextSelection();
		}

		bool isCursorAtEnd = ( IsCursorAtEnd() ) || ( GetTextLength() == 0);
		for( int i=0; i < textCharVectorCount; i++)
		{
			CDmeComicTextChar *currentTextChar = textCharVector[ i ];
			if( isCursorAtEnd )
			{
				m_TextCharArray.AddToTail( currentTextChar );
			}
			else
			{
				m_TextCharArray.InsertBefore( currentIndex , currentTextChar );
			}
			currentIndex++;
		}
		SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex ); 
		SetTextCursorIndex( startIndex + textCharVectorCount );
	}
	if( pasteboardWasUnicodeAndContainedMultipleBalloons )
	{
		CComicBookController::SharedController()->ActionPasteUnicodeStringFromPasteboard( true );
	}
}

void CDmeComicTextBox::OnSetHorizontalAlignment( int alignment )
{
	SetHorizontalAlignment( alignment );
}

void CDmeComicTextBox::OnSetVerticalAlignment( int alignment )
{
	SetVerticalAlignment( alignment );
}

//-----------------------------------------------------------------------------
bool CDmeComicTextBox::ProcessKeyCodeTyped( vgui::KeyCode code )
{
	return false;
}

void CDmeComicTextBox::InsertUnicodeString( wchar_t *pUnicodeString )
{
	int pUnicodeLength = V_wcslen( pUnicodeString );

	int textCursorIndex = GetTextCursorIndex();
	DmFileId_t fileId = this->GetFileId();
	CDmeComicTextStyle *textStyle = CDmeComicTextStyle::Current();
	bool isCursorAtEnd = IsCursorAtEnd();
	CDmeComicTextChar *newTextChar = NULL;

	for( int i=0; i<pUnicodeLength; i++ )
	{
		wchar_t currentWChar = pUnicodeString[ i ];
		if( currentWChar != '\n' )
		{
			newTextChar = CComicModelFactory::CreateTextChar( fileId, currentWChar,textStyle );
			if( isCursorAtEnd )
			{
				m_TextCharArray.AddToTail( newTextChar );
			}
			else
			{
				m_TextCharArray.InsertBefore( textCursorIndex , newTextChar );
			}
			textCursorIndex++;
		}
	}
	SetTextCursorIndex( textCursorIndex );


}

void CDmeComicTextBox::InsertWCHARInTextFromTyping( wchar_t unichar )
{
	DeleteTextSelection();

	{
		CDisableUndoScopeGuard disabledGuard;

		CDmeComicTextChar *newTextChar = CComicModelFactory::CreateTextChar( this->GetFileId(), 
			unichar,
			CDmeComicTextStyle::Current() );

		int textCursorIndex = GetTextCursorIndex();
		if( IsCursorAtEnd() )
		{
			m_TextCharArray.AddToTail( newTextChar );
		}
		else
		{
			m_TextCharArray.InsertBefore( textCursorIndex , newTextChar );
		}
		SetTextCursorIndex( GetTextCursorIndex() + 1 );

		CEnableUndoScopeGuard enableUndoScopeGuard;

		CAppUndoScopeGuard guard( CC_UNDO_NOTIFY , "Type character", UndoChainKeyCodeTyping );
		CUndoInsertWCHARFromTyping *pUndo = new CUndoInsertWCHARFromTyping(
			this, textCursorIndex, newTextChar );
		CComicSFMHelper::AddUndoElement( pUndo );
		CComicSFMHelper::MainDocumentHasChanged( "Type character", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_ATTRIBUTE_VALUE );
	}
}

bool CDmeComicTextBox::ProcessKeyTyped( wchar_t unichar )
{
	if( CComicVGUIHelper::IsControlKeyDown() )
	{
		return false;
	}

	// DebugLog("WCHAR %lc %d", unichar, utf8NullTerminated[0] );
	if( unichar == L'\b'     /* Backspace */
		|| unichar == 27 /* Escape Key */
		|| unichar == L'\t' /* Tab Key */
		|| unichar == L'\r' /* Enter Key */
		|| unichar == L'\n'
		)
	{
		return true; // will be processed by ProcessKeyCodeTyped
	}
	else
	{
		InsertWCHARInTextFromTyping( unichar );
	}
	
	return true;
}

//-----------------------------------------------------------------------------

int CDmeComicTextBox::GetIndexForPosition( float scaledX, float scaledY )
{
	int pangoIndex, pangoTrailing;
	bool isInside;
	m_CairoPangoLayout->GetPangoIndexForPixelXY( this, scaledX, scaledY, &pangoIndex, &pangoTrailing, &isInside );
	
	int textIndex = GetTextIndexForPangoIndex( pangoIndex );
	if( pangoTrailing > 0 )
	{
		textIndex = textIndex + 1;
	}
	return textIndex; 
}

bool CDmeComicTextBox::ProcessMousePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	int index = GetIndexForPosition( scaledX, scaledY );
	SetTextCursorIndex( index );
	return true;
}

bool CDmeComicTextBox::ProcessMouseDoublePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	int index = GetIndexForPosition( scaledX, scaledY );
	DebugLog( "ProcessMouseClick %d", index );
	SetTextCursorIndex( index );

	bool isAtStart, isAtEnd;
	int startIndex, endIndex;

	FindWordBoundaryBackwardFromIndex( index, &startIndex, &isAtStart );
	FindWordBoundaryForwardFromIndex( index, &endIndex, &isAtEnd );

	if( startIndex != NoSelectionIndex && endIndex != NoSelectionIndex )
	{
		SetTextSelectionIndexes( startIndex, endIndex );
		SetTextCursorIndex( endIndex );
	}
	else
	{
		SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
		SetTextCursorIndex( index );
	}
	return true;
}

bool CDmeComicTextBox::ProcessMouseTriplePressed( vgui::MouseCode code, float scaledX, float scaledY, bool isShiftDown )
{
	DebugLog( "" );
	OnSelectAll();
	return true;
}


void CDmeComicTextBox::SetCurrentTextStyleAccordingToTextCursorIndex()
{
	if( GetTextLength() > 0 )
	{
		int styleCursorIndex = max( 0, GetTextCursorIndex() - 1);
		CDmeComicTextStyle *currentStyle = m_TextCharArray[ styleCursorIndex ]->GetStyle(); 
		CDmeComicTextStyle::SetCurrent( currentStyle );
		m_CairoPangoLayout->SetDefaultFontFaceNameAndSize( currentStyle->GetFontFaceName(), currentStyle->GetFontSize() );
	}
}

void CDmeComicTextBox::SetTextSelectionIndexes( int selectionStartIndex, int selectionEndIndex, bool ensureTextCursorAtBeginOrEnd )
{
	// ensure, that textcursor is at start or end of selection
	int textCursorIndex = GetTextCursorIndex();
	bool textCursorIndexWasAtSelectionStart = (textCursorIndex == GetTextSelectionStartIndex());
	bool textCursorIndexWasAtSelectionEnd = (textCursorIndex == GetTextSelectionEndIndex());

	m_nSelectionStartIndex = selectionStartIndex;
	m_nSelectionEndIndex = selectionEndIndex;

	if( ensureTextCursorAtBeginOrEnd )
	{
		if( textCursorIndexWasAtSelectionStart 
			&& selectionStartIndex != textCursorIndex 
			&& selectionStartIndex != NoSelectionIndex )
		{
			SetTextCursorIndex( selectionStartIndex );
		}
		if( textCursorIndexWasAtSelectionEnd 
			&& selectionEndIndex != textCursorIndex 
			&& selectionStartIndex != NoSelectionIndex )
		{
			SetTextCursorIndex( selectionEndIndex );
		}
	}
}

int CDmeComicTextBox::GetTextSelectionStartIndex()
{
	return m_nSelectionStartIndex;
}

int CDmeComicTextBox::GetTextSelectionEndIndex()
{
	return m_nSelectionEndIndex;
}

int CDmeComicTextBox::GetTextSelectionLength()
{
	if( HasTextSelection() )
	{
		return GetTextSelectionEndIndex() - GetTextSelectionStartIndex();
	}
	else
	{
		return 0;
	}
}

bool CDmeComicTextBox::HasTextSelection()
{
	return (m_nSelectionStartIndex != NoSelectionIndex) && (m_nSelectionEndIndex != NoSelectionIndex);
}



//-----------------------------------------------------------------------------

bool CDmeComicTextBox::IsCursorAtBegin()
{
	return GetTextCursorIndex() == 0;
}

bool CDmeComicTextBox::IsCursorAtEnd()
{
	return GetTextCursorIndex() ==  GetTextLength();
}

bool CDmeComicTextBox::IsCursorInFirstLine()
{
	return GetLineForTextIndex( GetTextCursorIndex() ) == 0;
}

bool CDmeComicTextBox::IsCursorInLastLine()
{
	int currentTextLine = GetLineForTextIndex( GetTextCursorIndex() );
	int currentTotalLineCount = GetTotalLineCount();
	return currentTextLine == (currentTotalLineCount - 1);
}

//-----------------------------------------------------------------------------

void CDmeComicTextBox::RemoveTextCharFromUndo( CDmeComicTextChar *pTextChar )
{
	m_bIsDuringUndo = true;
	CDisableUndoScopeGuard disabledGuard; // xxx is this necessary ???
	int index = m_TextCharArray.Find( pTextChar );
	if( index != m_TextCharArray.InvalidIndex() )
	{
		m_TextCharArray.Remove( index );
		SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
		SetTextCursorIndex( index );
		UpdateMarkupTextOfPangoLayout();
	}
	m_bIsDuringUndo = false;
	UpdateMarkupTextOfPangoLayout();
	CEnableUndoScopeGuard enableUndoScopeGuard; // for now manually enabling
}

void CDmeComicTextBox::InsertTextCharFromRedo( CDmeComicTextChar *pTextChar, int nInsertionIndex )
{
	m_bIsDuringUndo = true;
	CDisableUndoScopeGuard disabledGuard; // XXX is this necessary ???

	int textCursorIndex = nInsertionIndex;
	if( nInsertionIndex >= GetTextLength() )
	{
		m_TextCharArray.AddToTail( pTextChar );
		textCursorIndex = GetTextLength();
	}
	else
	{
		m_TextCharArray.InsertBefore( textCursorIndex , pTextChar );
	}

	SetTextSelectionIndexes( NoSelectionIndex, NoSelectionIndex );
	SetTextCursorIndex( textCursorIndex );
	m_bIsDuringUndo = false;
	UpdateMarkupTextOfPangoLayout();
	CEnableUndoScopeGuard enableUndoScopeGuard; // for now manually enabling
}


//=============================================================================

void CDmeComicTextBox::FixPointsFromUndoPathHack()
{
	DebugLog(" XXX " );
}