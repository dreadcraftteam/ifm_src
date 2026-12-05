//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Implementation of the CGraphEditorView class
//
//=============================================================================
#include "sfmobjects/grapheditorview.h"
#include "sfmobjects/dmegrapheditorstate.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


static const float MAX_VERTICAL_SCALE = 20000.0f;
static const float MIN_VERTICAL_SCALE = 0.1f;


//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CGraphEditorView::CGraphEditorView( CGraphEditor &graphEditor )
: m_GraphEditor( graphEditor )
, m_LogGraph( MIN_VERTICAL_SCALE, MAX_VERTICAL_SCALE )
, m_CurrentOperation( GRAPH_OPERATION_NONE )
, m_AxisMode( AXIS_MODE_XY )
, m_bUnifiedTangents( true )
, m_SelectionMode( SELECT_SET )
, m_flVerticalScale( 1000.0f )
, m_ActiveStartTime( DMETIME_ZERO )
, m_ActiveEndTime( DMETIME_ZERO )
, m_StartDocTime( DMETIME_ZERO )
, m_CurrentDocTime( DMETIME_ZERO )
, m_CursorPos( 0, 0 )
, m_CursorDelta( 0, 0 )
, m_StartCursorPos( 0, 0 )
, m_pfnSetHeadTime( NULL )
, m_pfnMoveHead( NULL )
, m_pfnScaleAboutHead( NULL )
, m_pfnSetTimeSelection( NULL )
, m_pCallbackData( NULL )
{
	m_SelectionRect.x = 0;
	m_SelectionRect.y = 0;
	m_SelectionRect.width = 0;
	m_SelectionRect.height = 0;
	m_GraphArea.x = 0;
	m_GraphArea.y = 0;
	m_GraphArea.width = 0;
	m_GraphArea.height = 0;
}


//-----------------------------------------------------------------------------
// Set the head position and time manipulation callback functions
//-----------------------------------------------------------------------------
void CGraphEditorView::SetCallbacks( FnSetHeadTime pfnSetHeadTime, FnMoveHead pfnSetMoveTime, FnScaleAboutHead pfnScaleAboutHead, FnSetTimeSelection pfnSetTimeSelection, void *pData )
{
	m_pfnSetHeadTime = pfnSetHeadTime;
	m_pfnMoveHead = pfnSetMoveTime;
	m_pfnScaleAboutHead = pfnScaleAboutHead;
	m_pfnSetTimeSelection = pfnSetTimeSelection;
	m_pCallbackData = pData;
}


//-----------------------------------------------------------------------------
// Draw the background for the panel
//-----------------------------------------------------------------------------
void CGraphEditorView::DrawBackground( DmeFramerate_t framerate, bool bDisplayFrames, bool bFrameSnap, const DmeClipStack_t &shotToRoot )
{	
	CDmeGraphEditorState *pGraphEditorState = m_GraphEditor.GetStateElement();

	bool bDrawGrid = true;
	if ( pGraphEditorState )
	{
		bDrawGrid = pGraphEditorState->ShouldDisplayGrid();	
	}

	m_LogGraph.DrawBackground( bDrawGrid, framerate, bDisplayFrames, shotToRoot );
	
	if ( m_CurrentOperation == GRAPH_OPERATION_SCALE_KEYS )
	{
		// Convert a panel coordinate into a graph pixel coordinate
		int xPos = m_StartCursorPos.x;
		int yPos = m_StartCursorPos.y;
		m_LogGraph.PanelPositionToPixel( xPos, yPos );
		m_LogGraph.DrawCrosshair( xPos, yPos, framerate, bDisplayFrames, bFrameSnap, shotToRoot );
	}
	if ( m_CurrentOperation == GRAPH_OPERATION_DRAG_KEYS && ( m_GraphEditor.GetNumSelectedKeys() >= 1 ) )
	{
		// If there is a single selected key and the operation mode is moving 
		// selected keys, display a cross hair at the location of that key.
		CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
		m_GraphEditor.GetSelectedKeysByCurve( curveKeyList );
		
		int nCurves = curveKeyList.Count();
		DmeTime_t minTime = DMETIME_MAXTIME;
		CDmeCurveKey *pMinTimeKey = NULL;

		for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
		{
			CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];
			int nNumKeys = keyList.Count();

			CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
			if ( pCurve )
			{
				const CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
				for ( int iKey = 0; iKey < nNumKeys; ++iKey )
				{
					CDmeCurveKey *pKey = keyList[ iKey ];
					DmeTime_t keyTime = pChannelsClip->FromChildMediaTime( pKey->GetTime() );
					if ( keyTime < minTime )
					{
						minTime = keyTime;
						pMinTimeKey = pKey;
					}
				}
			}
		}

		if ( pMinTimeKey )
		{
			int xPos = m_LogGraph.GetPixelForTime( minTime );
			int yPos = m_LogGraph.GetPixelForValue( pMinTimeKey->GetValue() );
			m_LogGraph.DrawCrosshair( xPos, yPos, framerate, bDisplayFrames, bFrameSnap, shotToRoot );	
		}
	}
}


//-----------------------------------------------------------------------------
// Draw the currently active curves
//-----------------------------------------------------------------------------
void CGraphEditorView::Draw()
{
	CDmeGraphEditorState *pGraphEditorState = m_GraphEditor.GetStateElement();
	if ( pGraphEditorState == NULL )
		return;

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = pGraphEditorState->GetActiveCurveList();
	int nNumCurves = curveList.Count();
	
	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{		
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL ) 
			continue;
		
		const CDmeLog *pLog = pCurve->GetEditLog();
		if ( pLog == NULL )
			continue;
		
		DmeClipStack_t clipstack;
		CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
		if ( pChannelsClip )
		{
			clipstack.AddClipToTail( pChannelsClip );
			m_LogGraph.DrawLog( pLog, clipstack, pCurve->GetComponentFlags() );
		}
	}

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{		
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL ) 
			continue;
		
		DmeClipStack_t clipstack;
		CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
		if ( pChannelsClip )
		{
			clipstack.AddClipToTail( pChannelsClip );
			m_LogGraph.DrawGraphCurve( pCurve, clipstack );
		}
	}

	m_LogGraph.DrawTimeRangeBounds( m_ActiveStartTime, m_ActiveEndTime );
}


//-----------------------------------------------------------------------------
// Draw the selection preview of the keys
//-----------------------------------------------------------------------------
void CGraphEditorView::DrawSelection() const
{
	if ( m_CurrentOperation != GRAPH_OPERATION_SELECT )
		return;

	CDmeGraphEditorState *pGraphEditorState = m_GraphEditor.GetStateElement();
	if ( pGraphEditorState == NULL )
		return;

	CUtlVector< CDmeCurveKey * > keyList( 0, 32 );

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = pGraphEditorState->GetActiveCurveList();
	int nNumCurves = curveList.Count();

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;	

		// Find all of the keys on the current curve that are in the current selection area.
		keyList.RemoveAll();
		FindKeysInRectangle( pCurve, m_SelectionRect, keyList );

		int nKeys = keyList.Count();
		if ( nKeys > 0 )
		{
			// Construct the clipstack for the current curve 
			// so that it may be used to convert the key times.
			DmeClipStack_t clipstack;
			clipstack.AddClipToTail( pCurve->GetChannelsClip() );

			// Draw the keys within the selected area with colors based on their
			// current selection state and the specified selection mode.
			m_LogGraph.DrawKeysSelectionPreview( keyList, clipstack, m_SelectionMode );
		}
	}


	// Draw the selection rectangle if the cursor has moved from the start of the selection
	if ( ( m_CursorPos.x != m_StartCursorPos.x ) || ( m_CursorPos.y != m_StartCursorPos.y ) )
	{
		m_LogGraph.DrawSelectionRect( m_SelectionRect );
	}
}


//-----------------------------------------------------------------------------
// Start an operation of the specified type if an operation is not currently 
// underway
//-----------------------------------------------------------------------------
bool CGraphEditorView::StartOperation( GraphOperationType_t operationType )
{
	// Can't start one operation while another is active
	if ( m_CurrentOperation != GRAPH_OPERATION_NONE )
		return false;

	// Don't allow the start of key dragging if no keys are selected
	if ( ( ( operationType == GRAPH_OPERATION_DRAG_KEYS ) || ( operationType == GRAPH_OPERATION_SCALE_KEYS ) ) && ( m_GraphEditor.GetNumSelectedKeys() <= 0 ) )
		return false;


	m_CurrentOperation	= operationType;
	m_StartCursorPos	= m_CursorPos;
	m_StartDocTime		= m_CurrentDocTime;
	m_SelectionMode		= SELECT_SET;
	m_AxisMode			= AXIS_MODE_XY;
	m_bUnifiedTangents	= true;

	if ( ( m_CurrentOperation == GRAPH_OPERATION_DRAG_KEYS ) || ( m_CurrentOperation == GRAPH_OPERATION_SCALE_KEYS ) )
	{
		m_GraphEditor.StartOperation();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Complete the current active operation
//-----------------------------------------------------------------------------
void CGraphEditorView::FinishOperation()
{
	switch ( m_CurrentOperation )
	{
		case GRAPH_OPERATION_SELECT:
			ComputeSelectionRectangle( m_StartCursorPos, m_CursorPos, m_SelectionRect );
			SelectKeysInRectangle( m_SelectionRect, m_SelectionMode );
			break;
		case GRAPH_OPERATION_DRAG_KEYS:
		case GRAPH_OPERATION_SCALE_KEYS:
			m_GraphEditor.FinishOperation();
			break;
		default:
			break;
	}

	m_CurrentOperation = GRAPH_OPERATION_NONE;
	m_SelectionMode = SELECT_SET;
	m_AxisMode = AXIS_MODE_XY;
	m_bUnifiedTangents = true;
}


//-----------------------------------------------------------------------------
// Update the currently active operation
//-----------------------------------------------------------------------------
bool CGraphEditorView::UpdateOperation( int nCursorPosX, int nCursorPosY, bool bCtrlDown, bool bAltDown, bool bShiftDown, bool bFrameSnap, DmeTime_t currentTime, SelectionMode_t selectionMode, bool bFinal )
{
	bool bRequiresPreviewUpdate = false;

	// Update the cursor movement delta and then update the current position
	m_CursorDelta.x = nCursorPosX - m_CursorPos.x;
	m_CursorDelta.y = nCursorPosY - m_CursorPos.y;
	m_CursorPos.x = nCursorPosX;
	m_CursorPos.y = nCursorPosY;
	
	// Update the current time
	m_CurrentDocTime = currentTime;

	// Perform the update specific to the current operation
	switch ( m_CurrentOperation )
	{	
		case GRAPH_OPERATION_SELECT:
			UpdateSelection( selectionMode );
			break;
		case GRAPH_OPERATION_PAN:
			UpdatePanning( !bCtrlDown, bShiftDown );
			break;
		case GRAPH_OPERATION_ZOOM:
			UpdateZoom( bShiftDown );
			break;
		case GRAPH_OPERATION_DRAG_KEYS:
			bRequiresPreviewUpdate = UpdateKeyManipulation( bShiftDown, bFrameSnap, !bCtrlDown, GRAPH_OPERATION_DRAG_KEYS, bFinal );
			break;
		case GRAPH_OPERATION_SCALE_KEYS:
			bRequiresPreviewUpdate = UpdateKeyManipulation( bShiftDown, bFrameSnap, !bCtrlDown, GRAPH_OPERATION_SCALE_KEYS, bFinal );
			break;
		default:
			break;
	}

	return bRequiresPreviewUpdate;
}


//-----------------------------------------------------------------------------
// Update the axis mode based on the mouse movement
//-----------------------------------------------------------------------------
bool CGraphEditorView::UpdateAxisMode( bool bAxisLock )
{
	const int nThreshold = 4;

	if ( bAxisLock && ( m_AxisMode == AXIS_MODE_XY ) )
	{
		m_AxisMode = AXIS_MODE_SELECT;
	}
	
	if ( m_AxisMode == AXIS_MODE_SELECT )
	{
		int xAbs = abs( m_CursorPos.x - m_StartCursorPos.x );
		int yAbs = abs( m_CursorPos.y - m_StartCursorPos.y );
		if ( ( xAbs > nThreshold ) && ( xAbs >= yAbs ) )
		{
			m_AxisMode = AXIS_MODE_X;
		} 
		else if ( yAbs > nThreshold )
		{
			m_AxisMode = AXIS_MODE_Y;
		}
	}

	// Return false if the axis mode is still select to
	// indicate that there should be no manipulation.
	return ( m_AxisMode != AXIS_MODE_SELECT );
}


//-----------------------------------------------------------------------------
// Update the panning operation based on the current cursor position and the
// specified panning options.
//-----------------------------------------------------------------------------
void CGraphEditorView::UpdatePanning( bool bMoveHead, bool bAxisLock )
{
	UpdateAxisMode( bAxisLock );

	// If moving the head reset the start position and time, 
	// since it is only used when not moving the head.
	if ( bMoveHead )
	{
		m_StartCursorPos = m_CursorPos;
		m_StartDocTime = m_CurrentDocTime;
	}

	// Perform the vertical (value) panning if in free pan mode or locked to the y axis
	if ( ( m_AxisMode == AXIS_MODE_XY ) || ( m_AxisMode == AXIS_MODE_Y ) )
	{
		m_LogGraph.ApplyVerticalOffset( m_CursorDelta.y );
	}

	// Perform the horizontal (time) panning if in free pan mode or locked to the x axis
	if ( ( m_AxisMode == AXIS_MODE_XY ) || ( m_AxisMode == AXIS_MODE_X ) )
	{		
	
		// If bMoveHead is true the panning will move the head position in step with the timeline 
		// and graph, resulting in the document time staying the same, but the position of the head
		// moving on screen. In this mode panning will only continue until the head reaches the 
		// edge of the panel as the head is not allowed to go beyond the extents of the panel.
		if ( bMoveHead )
		{
			if ( m_pfnMoveHead )
			{
				m_pfnMoveHead( m_CursorDelta.x, m_pCallbackData );
			}
		}
		else
		{
			
			// If bMoveHead was not specified the time will be shifted so that the head stays 
			// in the same location on the screen while the timeline moves, resulting in the 
			// document time changing. Because the head time is actually being modified the 
			// frame snapping mode must be respected, resulting on only allowing the panel to 
			// move if steps corresponding to frames.
			int nOffsetX = m_StartCursorPos.x - m_CursorPos.x;
			DmeTime_t shiftTime( nOffsetX / m_LogGraph.GetPixelsPerSecond() );
			DmeTime_t goalTime = m_StartDocTime + shiftTime;
			
			if ( m_pfnSetHeadTime )
			{
				m_pfnSetHeadTime( goalTime, m_pCallbackData );
			}			
		}
	}
}


//-----------------------------------------------------------------------------
// Update the zoom operation
//-----------------------------------------------------------------------------
void CGraphEditorView::UpdateZoom( bool bAxisLock )
{
	UpdateAxisMode( bAxisLock );

	float flCenterY = clamp( ( m_StartCursorPos.y - m_GraphArea.y ) / ( float )( m_GraphArea.height ), 0, 1 );

	if ( m_AxisMode == AXIS_MODE_XY )
	{

		float flFactorX = powf( 1.005f, (float)m_CursorDelta.x );
		float flFactorY = powf( 1.005f, -(float)m_CursorDelta.x );

		if ( m_pfnScaleAboutHead )
		{
			m_pfnScaleAboutHead( flFactorX, m_pCallbackData );
		}

		float flScaleY = flFactorY * m_LogGraph.GetVerticalScale();
		m_LogGraph.SetVerticalScale( flScaleY, flCenterY );
	}
	else if ( m_AxisMode == AXIS_MODE_X )
	{
		float flFactorX = powf( 1.005f, (float)m_CursorDelta.x );
		if ( m_pfnScaleAboutHead )
		{
			m_pfnScaleAboutHead( flFactorX, m_pCallbackData );
		}
	}
	else if ( m_AxisMode == AXIS_MODE_Y )
	{		
		float flFactorY = powf( 1.025f, (float)m_CursorDelta.y );
		float flScaleY = flFactorY * m_LogGraph.GetVerticalScale();
		m_LogGraph.SetVerticalScale( flScaleY, flCenterY );
	}
}


//-----------------------------------------------------------------------------
// Update the specified key manipulation
//-----------------------------------------------------------------------------
bool CGraphEditorView::UpdateKeyManipulation( bool bAxisLock, bool bSnapToFrames, bool bUnifiedTangents, GraphOperationType_t operationType, bool bFinal )
{
	// Scale only allows operation on a single axis at a time because it is to difficult to control
	// both at once, so in scale mode always update the axis mode as if the axis lock flag is true.
	UpdateAxisMode( bAxisLock || ( operationType == GRAPH_OPERATION_SCALE_KEYS ) );

	// Don't do anything if the mouse has not moved
	if ( ( m_CursorPos.x == m_StartCursorPos.x ) && ( m_CursorPos.y == m_StartCursorPos.y ) )
		return false;

	float flDeltaValue = 0;
	int xOffset = 0;
	int yOffset = 0;
	DmeTime_t deltaTime = DMETIME_ZERO;
	float timePerPixel = m_LogGraph.GetTimePerPixel();

	if ( ( m_AxisMode == AXIS_MODE_XY ) || ( m_AxisMode == AXIS_MODE_X ) )
	{		
		xOffset = m_CursorPos.x - m_StartCursorPos.x;
		deltaTime = DmeTime_t( (int)(timePerPixel * xOffset) );
	}

	if ( ( m_AxisMode == AXIS_MODE_XY ) || ( m_AxisMode == AXIS_MODE_Y ) )
	{
		float flUnitsPerPixel = m_LogGraph.GetUnitsPerPixel();
		yOffset = m_CursorPos.y - m_StartCursorPos.y;
		flDeltaValue = -flUnitsPerPixel * yOffset;
	}

	// Set the current unified tangent mode to false if the update calls for non-unified tangent 
	// manipulation, but never reset to true during an operation. This causes pressing control to switch
	// to broken tangent manipulation, but releasing it will not return to unified tangent manipulation,
	// which prevents accidentally switching back to unified mode when completing the operation.
	if ( bUnifiedTangents == false )
	{
		m_bUnifiedTangents = false;
	}

	// If this is the final iteration of the operation do not save changes 
	// to the edit layer in the undo buffer as the edit layer will be destroyed.
	bool bEditLayerUndoable = !bFinal;

	DmeTime_t cursorTime = m_LogGraph.GetTimeForPixel( m_StartCursorPos.x - m_GraphArea.x );	
	float flCursorValue = m_LogGraph.GetValueForPixel( m_StartCursorPos.y - m_GraphArea.y );

	if ( operationType == GRAPH_OPERATION_DRAG_KEYS )
	{
		m_GraphEditor.MoveSelectedKeys( deltaTime, flDeltaValue, m_LogGraph.GetUnitsPerPixel(), timePerPixel, cursorTime, bSnapToFrames, m_bUnifiedTangents, bEditLayerUndoable );
	}
	else if ( operationType == GRAPH_OPERATION_SCALE_KEYS )
	{
		// Compute the scale factor. The scale factor is based on the position of the cursor at the start 
		// of the operation, if the cursor is currently at that location then the scale factor should be 1.0.
		const float flScaleUnit = 50.0f;
		float flTimeScaleFactor = ( xOffset / flScaleUnit ) + 1.0f;
		float flValueScaleFactor = -( yOffset / flScaleUnit ) + 1.0f;

		m_GraphEditor.ScaleSelectedKeys( flTimeScaleFactor, flValueScaleFactor, cursorTime, flCursorValue, bEditLayerUndoable );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Update the selection operation
//-----------------------------------------------------------------------------
void CGraphEditorView::UpdateSelection( SelectionMode_t selectionMode )
{
	m_SelectionMode = selectionMode;
	ComputeSelectionRectangle( m_StartCursorPos, m_CursorPos, m_SelectionRect );
}


//-----------------------------------------------------------------------------
// Compute the selection rectangle base on the current cursor position and the 
// pressed cursor position
//-----------------------------------------------------------------------------
void CGraphEditorView::ComputeSelectionRectangle( const Point_t &startPoint, const Point_t &endPoint, Rect_t &selectionRect ) const
{
	const int nMinExtent = 2;

	int xMin = MIN( startPoint.x, endPoint.x ) - nMinExtent;
	int yMin = MIN( startPoint.y, endPoint.y ) - nMinExtent;
	int xMax = MAX( startPoint.x, endPoint.x ) + nMinExtent;
	int yMax = MAX( startPoint.y, endPoint.y ) + nMinExtent;

	selectionRect.x = xMin;
	selectionRect.y = yMin;
	selectionRect.width = xMax - xMin;
	selectionRect.height = yMax - yMin;
}


//-----------------------------------------------------------------------------
// Handle mouse wheel movement events
//-----------------------------------------------------------------------------
void CGraphEditorView::ApplyVerticalScale( int delta, int nCursorPosY )
{
	float center = ( nCursorPosY - m_GraphArea.y ) / ( float )( m_GraphArea.height );
	center = clamp( center, 0, 1 );

	float factor = pow( 1.1, -delta );
	float scale = factor * m_LogGraph.GetVerticalScale();
	m_LogGraph.SetVerticalScale( scale, center );
}


//-----------------------------------------------------------------------------
// Set the vertical range of the graph
//-----------------------------------------------------------------------------
void CGraphEditorView::SetVerticalRange( float flMinValue, float flMaxValue )
{
	m_LogGraph.SetVerticalRange( flMinValue, flMaxValue );
}


//-----------------------------------------------------------------------------
// Set the area in which the curve graph may be drawn
//-----------------------------------------------------------------------------
void CGraphEditorView::SetGraphDisplayBounds( int x, int y, int width, int height )
{
	m_GraphArea.x = x;
	m_GraphArea.y = y;
	m_GraphArea.width = width;
	m_GraphArea.height = height;
	m_LogGraph.SetGraphDisplayBounds( x, y, width, height );
}


//-----------------------------------------------------------------------------
// Set the time range currently being displayed by the graph
//-----------------------------------------------------------------------------
void CGraphEditorView::SetGraphTimeRange( DmeTime_t minTime, DmeTime_t maxTime )
{
	m_LogGraph.SetGraphTimeRange( minTime, maxTime );
}


//-----------------------------------------------------------------------------
// Set the active time range, this time range where the graph operations are 
// effective, such as the time range of the current shot, operations outside
// this time range may not be immediately reflected.
//-----------------------------------------------------------------------------
void CGraphEditorView::SetActiveTimeRange( DmeTime_t startTime, DmeTime_t endTime )
{
	m_ActiveStartTime = startTime;
	m_ActiveEndTime = endTime;
}


//-----------------------------------------------------------------------------
// Set the screen position 
//-----------------------------------------------------------------------------
void CGraphEditorView::SetScreenPosition( int x, int y )
{
	m_LogGraph.SetScreenPosition( x, y );
}


//-----------------------------------------------------------------------------
// Determine if the specified point is currently within the graph display area
//-----------------------------------------------------------------------------
bool CGraphEditorView::IsPointInGraphArea( int x, int y ) const
{	
	if ( x < m_GraphArea.x ) return false;
	if ( y < m_GraphArea.y ) return false;
	if ( x > ( m_GraphArea.x + m_GraphArea.width ) ) return false;
	if ( y > ( m_GraphArea.y + m_GraphArea.height) ) return false;

	return true;
}


//-----------------------------------------------------------------------------
// Select the keys in the specified rectangle
//-----------------------------------------------------------------------------
void CGraphEditorView::SelectKeysInRectangle( const Rect_t &rect, SelectionMode_t selectionMode )
{
	CDmeGraphEditorState *pGraphEditorState = m_GraphEditor.GetStateElement();
	if ( pGraphEditorState == NULL )
		return;

	CUndoScopeGuard sg( "Select Keys" );

	CUtlVector< CDmeCurveKey * > keyList( 0, 128 );

	const CDmaElementArray< CDmeGraphEditorCurve > &curveList = pGraphEditorState->GetActiveCurveList();
	int nNumCurves = curveList.Count();

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		FindKeysInRectangle( pCurve, rect, keyList );
	}

	if ( keyList.Count() > 0 )
	{
		m_GraphEditor.SelectKeys( keyList, selectionMode );
	}

	// If no keys were in the specified rectangle try selecting
	// the tangents of the currently selected keys.
	if ( keyList.Count() == 0 )
	{
		CUtlVector< bool > inTangents, outTangents;
		FindKeyTangentsInRectangle( rect, keyList, inTangents, outTangents );
		m_GraphEditor.SelectKeyTangents( keyList, inTangents, outTangents, selectionMode );
	}

	// If no keys or tangents were in the rectangle, try selecting curves
	if ( keyList.Count() == 0 )
	{
		CUtlVector< CDmeGraphEditorCurve* > selectedCurveList;
		CUtlVector< LogComponents_t > componentFlagsList;
		FindCurvesInRectangle( rect, selectedCurveList, componentFlagsList );
		m_GraphEditor.SelectCurveComponents( selectedCurveList, componentFlagsList, selectionMode );
	}

	// Update the time selection based on the current key selection
	if ( m_pfnSetTimeSelection )
	{
		DmeTime_t timeSelectionTimes[ 4 ];
		if ( m_GraphEditor.ComputeTimeSelction( timeSelectionTimes ) )
		{
			m_pfnSetTimeSelection( timeSelectionTimes, m_pCallbackData );
		}
	}

}


//-----------------------------------------------------------------------------
// Determine if two rectangles are overlapping
//-----------------------------------------------------------------------------
bool AreRectanglesOverlapping( const Rect_t &rectA, const Rect_t &rectB )
{
	if ( rectA.x > ( rectB.x + rectB.width  ) ) return false;
	if ( rectA.y > ( rectB.y + rectB.height ) ) return false;
	if ( rectB.x > ( rectA.x + rectA.width  ) ) return false;
	if ( rectB.y > ( rectA.y + rectA.height ) ) return false;

	return true;
}


//-----------------------------------------------------------------------------
// Determine if a line segment intersects the specified rectangle
//-----------------------------------------------------------------------------
bool IsLineSegmentInRectImpl( const Vector2D &vMax, Vector2D vPointA, Vector2D vPointB )
{
	Vector2D vMin( 0, 0 );
	
	// Make sure vPointA is the point with the smaller x value
	if ( vPointB.x < vPointA.x )
	{
		Vector2D vTemp = vPointA;
		vPointA = vPointB;
		vPointB = vPointA;
	}

	// First check to see if the x range of the segment overlaps the 
	// x range of the rectangle, if not there can be no intersection.
	if ( ( vPointB.x < vMin.x ) || ( vPointA.x > vMax.x ) )
		return false;

	// Clip the segment to the x range
	float flSlope = ( vPointB.y - vPointA.y ) / ( vPointB.x - vPointA.x );
	if ( vPointA.x < vMin.x )
	{
		vPointA.y = vPointA.y + ( vMin.x - vPointA.x ) * flSlope;
		vPointA.x = vMin.x;
	}

	if ( vPointB.x > vMax.x )
	{
		vPointB.y = vPointB.y + ( vMax.x - vPointB.x ) * flSlope;
		vPointB.x = vMax.x;
	}

	// Test to see of the clipped segment overlaps the y range of the rectangle
	if ( ( ( vPointA.y < vMin.y ) && ( vPointB.y < vMin.y ) ) ||
		 ( ( vPointA.y > vMax.y ) && ( vPointB.y > vMax.y ) ) )
	{
		return false;
	}

	return true;
}



//-----------------------------------------------------------------------------
// Determine if a line segment intersects the specified rectangle
//-----------------------------------------------------------------------------
bool IsLineSegmentInRect( const Rect_t &rect, const CGraphEditorView::Point_t &pointA, const CGraphEditorView::Point_t &pointB )
{
	Vector2D vMax( rect.width, rect.height );
	Vector2D vPointA( pointA.x - rect.x, pointA.y - rect.y );
	Vector2D vPointB( pointB.x - rect.x, pointB.y - rect.y );

	return IsLineSegmentInRectImpl( vMax, vPointA, vPointB );
}


//-----------------------------------------------------------------------------
// Determine if a line segment intersects the specified rectangle
//-----------------------------------------------------------------------------
bool IsLineSegmentInRect( const Vector2D &vRectOrigin, const Vector2D &vRectSize, const Vector2D &pointA, const Vector2D &pointB )
{
	Vector2D vPointA( pointA.x - vRectOrigin.x, pointA.y - vRectOrigin.y );
	Vector2D vPointB( pointB.x - vRectOrigin.x, pointB.y - vRectOrigin.y );
	
	return IsLineSegmentInRectImpl( vRectSize, vPointA, vPointB );
}




//-----------------------------------------------------------------------------
// Determine which components of the specified curve intersect the specified 
// rectangle
//-----------------------------------------------------------------------------
void CGraphEditorView::FindCurveComponentsInRectangle( const Rect_t &rect, CDmeGraphEditorCurve *pCurve, LogComponents_t &nComponentFlags ) const
{
	nComponentFlags = LOG_COMPONENTS_NONE;

	if ( pCurve == NULL )
		return;

	const CDmeLog *pLog = pCurve->GetEditLog();
	if ( pLog == NULL )
		return;
		
	DmeClipStack_t clipstack;
	if ( pCurve->GetChannelsClip() )
	{
		clipstack.AddClipToTail( pCurve->GetChannelsClip() );
	}

	switch ( pLog->GetDataType() )
	{
		case AT_BOOL:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< bool > >( pLog ), clipstack, nComponentFlags );
		case AT_INT:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< int > >( pLog ), clipstack, nComponentFlags );
		case AT_FLOAT:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< float > >( pLog ), clipstack, nComponentFlags );
		case AT_COLOR:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< Color > >( pLog ), clipstack, nComponentFlags );
		case AT_VECTOR2:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< Vector2D > >( pLog ), clipstack, nComponentFlags );
		case AT_VECTOR3:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< Vector > >( pLog ), clipstack, nComponentFlags );
		case AT_VECTOR4:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< Vector4D > >( pLog ), clipstack, nComponentFlags );
		case AT_QANGLE:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< QAngle > >( pLog ), clipstack, nComponentFlags );
		case AT_QUATERNION:
			return IsLogInRectangle( rect, CastElementConst< CDmeTypedLog< Quaternion > >( pLog ), clipstack, nComponentFlags );
		default:
			break;
	}
}


//-----------------------------------------------------------------------------
// Determine if the specified log intersects the specified rectangle.
//-----------------------------------------------------------------------------
template < typename T >
void CGraphEditorView::IsLogInRectangle( const Rect_t &rect, const CDmeTypedLog< T > *pLog, const DmeClipStack_t &curveClipStack, LogComponents_t &nComponentFlags ) const
{
	nComponentFlags = LOG_COMPONENTS_NONE;

	DmeTime_t minTime = curveClipStack.ToChildMediaTime( m_LogGraph.GetTimeForPixel( rect.x ), false );
	DmeTime_t maxTime = curveClipStack.ToChildMediaTime( m_LogGraph.GetTimeForPixel( rect.x + rect.width), false );

	float flRectY1 = m_LogGraph.GetValueForPixel( rect.y );
	float flRectY2 = m_LogGraph.GetValueForPixel( rect.y + rect.height );
	float flMinValue = MIN( flRectY1, flRectY2 );
	float flMaxValue = MAX( flRectY1, flRectY2 );

	int nNumKeys = pLog->GetKeyCount();

	// Find the first key which is not before the time range of the rectangle
	int nFirstKey = -1;
	int nCurrentKey = 0;
	DmeTime_t firstKeyTime = DMETIME_MINTIME;

	while ( nCurrentKey < nNumKeys )
	{
		DmeTime_t keyTime = pLog->GetKeyTime( nCurrentKey );
		if ( keyTime >= minTime )
		{
			nFirstKey = nCurrentKey;
			firstKeyTime = keyTime;
			break;
		}
		++nCurrentKey;
	}

	int nNumComponents = pLog->GetNumBookmarkComponents();

	// If all keys are before time range test the value of the last key against the rectangle, or
	// if all keys are after the time range, test the value of the first key against the rectangle
	if ( ( nFirstKey < 0 ) || ( ( nFirstKey == 0 ) && ( firstKeyTime >= maxTime ) ) )
	{		
		int nKeyIndex = ( nFirstKey < 0 ) ? ( nNumKeys - 1 ) : nFirstKey;
		T testValue = ( nNumKeys > 0 ) ? pLog->GetKeyValue( nKeyIndex ) : pLog->GetDefaultValue();

		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			float flCompValue = GetComponent( testValue, iComp );
			nComponentFlags |= ( ( flCompValue <= flMaxValue ) && ( flCompValue >= flMinValue ) ) ? static_cast< LogComponents_t >( 1 << iComp ) : LOG_COMPONENTS_NONE;
		}
		return;
	} 

	
	// Construct a rectangle with the x values specified in the local time of the log.
	Vector2D vRectPos;
	Vector2D vRectSize;

	vRectPos.x = ( float )( minTime.GetTenthsOfMS() );
	vRectPos.y = flMinValue;
	vRectSize.x = ( float )( maxTime.GetTenthsOfMS() - minTime.GetTenthsOfMS() );
	vRectSize.y = flMaxValue - flMinValue;

	// Compute the components flag value for all components being set 
	LogComponents_t nAllComponents = static_cast< LogComponents_t >( ( 1 << nNumComponents ) - 1 );

	// Get the time and value of the key before the first key within the time range, if the first key 
	// within the time range is key zero, then just use key 0's value and the starting time, this is 
	// correct since a log evaluate to the value of the first key for any time before the first key.
	DmeTime_t prevKeyTime = ( nFirstKey == 0 ) ? minTime : pLog->GetKeyTime( nFirstKey - 1 );
	T prevKeyValue = ( nFirstKey == 0 ) ? pLog->GetKeyValue( nFirstKey ) : pLog->GetKeyValue( nFirstKey - 1 );

	// Now test all of the segments within the time range of the rectangle stopping when time
	// range has been past or all the components have been found to be within the rectangle.
	nCurrentKey = nFirstKey;
	while ( ( nCurrentKey < nNumKeys ) && ( nComponentFlags != nAllComponents ) )
	{		
		DmeTime_t keyTime = pLog->GetKeyTime( nCurrentKey );
		T keyValue = pLog->GetKeyValue( nCurrentKey );

		float timeA = ( float )( prevKeyTime.GetTenthsOfMS() );
		float timeB = ( float )( keyTime.GetTenthsOfMS() );

		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );

			// Skip this component if it has already been found to be intersecting.
			if ( ( nComponentFlags & nCompFlag ) == nCompFlag ) 
				continue;

			Vector2D vPointA( timeA, GetComponent( prevKeyValue, iComp ) );
			Vector2D vPointB( timeB, GetComponent( keyValue, iComp ) );
			if ( IsLineSegmentInRect( vRectPos, vRectSize, vPointA, vPointB ) )
			{
				nComponentFlags |= nCompFlag;
			}
		}
		
		// If this key is past the end of the time range 
		// there is no need to test any additional segments.
		if ( keyTime > maxTime )
			break;
		
		prevKeyTime = keyTime;
		prevKeyValue = keyValue;

		++nCurrentKey;
	}
}


//-----------------------------------------------------------------------------
// Get a list of the keys in the rectangle specified local to the panel
//-----------------------------------------------------------------------------
void CGraphEditorView::FindKeysInRectangle( CDmeGraphEditorCurve *pCurve, const Rect_t &rect, CUtlVector< CDmeCurveKey * > &keyList ) const
{		
	if ( pCurve == NULL )
		return;

	// Construct the selection rectangle as the intersection 
	// of the graph area and the specified rectangle
	int xMin = MAX( m_GraphArea.x, rect.x );
	int yMin = MAX( m_GraphArea.y, rect.y );
	int xMax = MIN( m_GraphArea.x + m_GraphArea.width, rect.x + rect.width );
	int yMax = MIN( m_GraphArea.y + m_GraphArea.height, rect.y + rect.height );
	if ( ( xMin > xMax ) || ( yMin > yMax ) )
		return;

	// Construct a version of the rectangle in the graph local space.
	Rect_t selectionArea;
	selectionArea.x = xMin - m_GraphArea.x;
	selectionArea.y = yMin - m_GraphArea.y;
	selectionArea.width = xMax - xMin;
	selectionArea.height = yMax - yMin;

	int nComponents = pCurve->GetNumComponents();
	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{	
		if ( pCurve->IsComponentVisible( iComp ) == false )
			continue;

		int nKeys = pCurve->GetNumKeys( iComp );
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = pCurve->GetKey( iKey, iComp );
			Rect_t pointRect;
			float flValue = pKey->GetValue();
			DmeTime_t keyTime = pCurve->GetKeyShotTime( iKey, iComp );
			m_LogGraph.GetPointRect( flValue, keyTime, pointRect );

			if ( AreRectanglesOverlapping( selectionArea, pointRect ) )
			{
				keyList.AddToTail( pKey );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Get a list of the tangents belonging to the provided keys that are in the 
// specified rectangle 
//-----------------------------------------------------------------------------
void CGraphEditorView::FindKeyTangentsInRectangle( const Rect_t &rect, CUtlVector< CDmeCurveKey * > &selectedKeyList, CUtlVector< bool > &inTangents, CUtlVector< bool > &outTangents ) const
{
	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	
	m_GraphEditor.GetSelectedKeysByCurve( curveKeyList );
	int nCurves = curveKeyList.Count();

	// Construct the selection rectangle as the intersection 
	// of the graph area and the specified rectangle
	int xMin = MAX( m_GraphArea.x, rect.x );
	int yMin = MAX( m_GraphArea.y, rect.y );
	int xMax = MIN( m_GraphArea.x + m_GraphArea.width, rect.x + rect.width );
	int yMax = MIN( m_GraphArea.y + m_GraphArea.height, rect.y + rect.height );
	if ( ( xMin > xMax ) || ( yMin > yMax ) )
		return;

	// Construct a version of the rectangle in the graph local space.
	Rect_t selectionArea;
	selectionArea.x = xMin - m_GraphArea.x;
	selectionArea.y = yMin - m_GraphArea.y;
	selectionArea.width = xMax - xMin;
	selectionArea.height = yMax - yMin;

	for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
	{
		const CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];
		int nKeys = keyList.Count();
	
		if ( nKeys <= 0 )
			continue;

		CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
		if ( pCurve == NULL )
			continue;
	
		DmeClipStack_t clipstack;
		CDmeChannelsClip *pChannelsClip = pCurve->GetChannelsClip();
		if ( pChannelsClip )
		{
			clipstack.AddClipToTail( pChannelsClip );
		}


		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			CDmeCurveKey *pKey = keyList[ iKey ];
			
			Vector vPos, vInPos, vOutPos;
			m_LogGraph.ComputeKeyPositionTangents( pKey, clipstack, vPos, vInPos, vOutPos, false );

			Point_t	keyPoint, inPoint, outPoint;
			keyPoint.x = RoundFloatToInt( vPos.x );
			keyPoint.y = RoundFloatToInt( vPos.y );
			inPoint.x  = RoundFloatToInt( vInPos.x );
			inPoint.y  = RoundFloatToInt( vInPos.y );
			outPoint.x = RoundFloatToInt( vOutPos.x );
			outPoint.y = RoundFloatToInt( vOutPos.y );
			
			bool bInTangent = IsLineSegmentInRect( selectionArea, inPoint, keyPoint );
			bool bOutTangent = IsLineSegmentInRect( selectionArea, keyPoint, outPoint );
			if ( bInTangent || bOutTangent )
			{
				selectedKeyList.AddToTail( pKey );
				inTangents.AddToTail( bInTangent );
				outTangents.AddToTail( bOutTangent );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Find the curves at the specified location
//-----------------------------------------------------------------------------
void CGraphEditorView::FindCurvesAtPosition( int nPosX, int nPosY, CUtlVector< CDmeGraphEditorCurve * > &curveList, CUtlVector< LogComponents_t > &componentFlags ) const
{
	Rect_t selectionRect;
	Point_t centerPoint( nPosX, nPosY );
	ComputeSelectionRectangle( centerPoint, centerPoint, selectionRect );
	FindCurvesInRectangle( selectionRect, curveList, componentFlags );
}



//-----------------------------------------------------------------------------
// Get a list of the curves in the specified rectangle
//-----------------------------------------------------------------------------
void CGraphEditorView::FindCurvesInRectangle( const Rect_t &rect, CUtlVector< CDmeGraphEditorCurve * > &curvesInRectangle, CUtlVector< LogComponents_t > &componentFlags ) const
{
	// Construct the selection rectangle as the intersection 
	// of the graph area and the specified rectangle
	int xMin = MAX( m_GraphArea.x, rect.x );
	int yMin = MAX( m_GraphArea.y, rect.y );
	int xMax = MIN( m_GraphArea.x + m_GraphArea.width, rect.x + rect.width );
	int yMax = MIN( m_GraphArea.y + m_GraphArea.height, rect.y + rect.height );
	if ( ( xMin > xMax ) || ( yMin > yMax ) )
		return;

	// Construct a version of the rectangle in the graph local space.
	Rect_t selectionArea;
	selectionArea.x = xMin - m_GraphArea.x;
	selectionArea.y = yMin - m_GraphArea.y;
	selectionArea.width = xMax - xMin;
	selectionArea.height = yMax - yMin;

	CUtlVector< CDmeGraphEditorCurve * > curveList;
	m_GraphEditor.GetActiveCurves( curveList );
	int nNumCurves = curveList.Count();

	for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
	{
		CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
		if ( pCurve == NULL )
			continue;

		LogComponents_t nSelectedComponentFlags = LOG_COMPONENTS_NONE;
		FindCurveComponentsInRectangle( selectionArea, pCurve, nSelectedComponentFlags );
		
		LogComponents_t nFinalComponentFlags = LOG_COMPONENTS_NONE;
		int nNumComponents = pCurve->GetNumComponents();
		for ( int iComp = 0; iComp < nNumComponents; ++iComp )
		{
			if ( pCurve->IsComponentVisible( iComp ) )
			{
				LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );
				nFinalComponentFlags |= ( nCompFlag & nSelectedComponentFlags );
			}
		}

		if ( nFinalComponentFlags > 0 )
		{
			curvesInRectangle.AddToTail( pCurve );
			componentFlags.AddToTail( nFinalComponentFlags );
		}
	}

	Assert( curvesInRectangle.Count() == componentFlags.Count() );
}


//-----------------------------------------------------------------------------
// Compute the bounding area of the current selection
//-----------------------------------------------------------------------------
bool CGraphEditorView::ComputeSelectionBounds( DmeTime_t &minTime, DmeTime_t &maxTime, float &flMinValue, float &flMaxValue ) const
{
	minTime = DMETIME_MAXTIME;
	maxTime = DMETIME_MINTIME;
	flMinValue = FLT_MAX;
	flMaxValue = -FLT_MAX;

	CUtlVector< CUtlVector< CDmeCurveKey * > > curveKeyList;
	int nTotalKeys = m_GraphEditor.GetSelectedKeysByCurve( curveKeyList );

	bool bValid = false;

	// If there are selected keys compute the bounds of the selected keys and their
	// associated curve segments. If there are no selected keys compute the value range
	// of the samples within the current time frame, but do not modify the time frame.
	if ( nTotalKeys > 0 )
	{
		int nCurves = curveKeyList.Count();

		for ( int iCurve = 0; iCurve < nCurves; ++iCurve )
		{
			const CUtlVector< CDmeCurveKey * > &keyList = curveKeyList[ iCurve ];
			int nKeys = keyList.Count();

			if ( nKeys <= 0 )
				continue;

			CDmeGraphEditorCurve *pCurve = keyList[ 0 ]->GetCurve();
			if ( pCurve == NULL )
				continue;

			DmeTime_t curveMinTime = DMETIME_MAXTIME;
			DmeTime_t curveMaxTime = DMETIME_MINTIME;

			for ( int iKey = 0; iKey < nKeys; ++iKey )
			{
				CDmeCurveKey *pKey = keyList[ iKey ];
				if ( pKey == NULL )
					continue;

				bValid = true;

				float flValue = pKey->GetValue();
				float flInValue = flValue + pKey->GetInDelta();
				float flOutValue = flValue + pKey->GetOutDelta();

				DmeTime_t keyTime, inTime, outTime;
				pCurve->GetKeyShotTimes( pKey, keyTime, inTime, outTime );

				flMinValue = MIN( flValue, flMinValue );
				flMaxValue = MAX( flValue, flMaxValue );
				flMinValue = MIN( flInValue,  flMinValue );
				flMaxValue = MAX( flInValue,  flMaxValue );
				flMinValue = MIN( flOutValue, flMinValue );
				flMaxValue = MAX( flOutValue, flMaxValue );
				curveMinTime = MIN( inTime, curveMinTime );
				curveMaxTime = MAX( outTime, curveMaxTime );

				CDmeCurveKey *pPrevKey = NULL;
				CDmeCurveKey *pNextKey = NULL;
				pCurve->FindKeyNeighbors( pKey, pPrevKey, pNextKey );

				if ( pPrevKey )
				{
					keyTime = pCurve->GetKeyShotTime( pPrevKey );
					flValue = pPrevKey->GetValue();
					flInValue = flValue + pPrevKey->GetInDelta();
					flOutValue = flValue + pPrevKey->GetOutDelta();
					flMinValue = MIN( flValue, flMinValue );
					flMaxValue = MAX( flValue, flMaxValue );
					flMinValue = MIN( flInValue,  flMinValue );
					flMaxValue = MAX( flInValue,  flMaxValue );
					flMinValue = MIN( flOutValue, flMinValue );
					flMaxValue = MAX( flOutValue, flMaxValue );
					curveMinTime = MIN( keyTime, curveMinTime );
				}

				if ( pNextKey )
				{
					keyTime = pCurve->GetKeyShotTime( pNextKey );
					flValue = pNextKey->GetValue();
					flInValue = flValue + pNextKey->GetInDelta();
					flOutValue = flValue + pNextKey->GetOutDelta();
					flMinValue = MIN( flValue, flMinValue );
					flMaxValue = MAX( flValue, flMaxValue );
					flMinValue = MIN( flInValue,  flMinValue );
					flMaxValue = MAX( flInValue,  flMaxValue );
					flMinValue = MIN( flOutValue, flMinValue );
					flMaxValue = MAX( flOutValue, flMaxValue );
					curveMaxTime = MAX( keyTime, curveMaxTime );
				}
			}

			minTime = MIN( curveMinTime, minTime );
			maxTime = MAX( curveMaxTime, maxTime );
		}
	}
	else
	{
		DmeTime_t logMinTime = m_LogGraph.GetMinTime();
		DmeTime_t logMaxTime = m_LogGraph.GetMaxTime();

		CUtlVector< CDmeGraphEditorCurve * > curveList;
		m_GraphEditor.GetActiveCurves( curveList );
		
		int nNumCurves = curveList.Count();
		for ( int iCurve = 0; iCurve < nNumCurves; ++iCurve )
		{
			CDmeGraphEditorCurve *pCurve = curveList[ iCurve ];
			float flMinSampleValue =  FLT_MIN;
			float flMaxSampleValue = -FLT_MAX;
			pCurve->GetValueRangeForTime( logMinTime, logMaxTime, flMinSampleValue, flMaxSampleValue );
			flMinValue = MIN( flMinSampleValue, flMinValue );
			flMaxValue = MAX( flMaxSampleValue, flMaxValue );			
			bValid = true;
		}
	}
		
	
	if ( bValid )
	{
		// Ensure the range is never less than the minimum scale
		if ( ( flMaxValue - flMinValue ) < MIN_VERTICAL_SCALE )
		{
			float center = ( flMaxValue + flMinValue ) * 0.5f;
			flMaxValue = center + ( MIN_VERTICAL_SCALE * 0.5f );
			flMinValue = center - ( MIN_VERTICAL_SCALE * 0.5f );
		}

		// Adjust the range so that there is a border of a specified number of pixels
		int nBorderSize = 10;
		float valueRange = flMaxValue - flMinValue;

		if ( m_GraphArea.height > ( 4 * nBorderSize ) )
		{
			int displayRange = m_GraphArea.height - ( 2 * nBorderSize );
			float unitsPerPixel = valueRange / ( float )( displayRange );
			
			float center = ( flMaxValue + flMinValue ) * 0.5f;
			float totalUnits = m_GraphArea.height * unitsPerPixel;
			flMinValue = center - ( totalUnits * 0.5f );
			flMaxValue = center + ( totalUnits * 0.5f );
		}
	}

	return bValid;
}


