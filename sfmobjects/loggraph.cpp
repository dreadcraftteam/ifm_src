//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Declaration of CGraphEditorPanel, a vgui panel which provides an interface
// to the graph editor.
//
//=============================================================================
#include "sfmobjects/loggraph.h"
#include "sfmobjects/dmegrapheditorcurve.h"
#include "movieobjects/dmelog.h"
#include "vgui/isurface.h"
#include "vgui_controls/controls.h"
#include "materialsystem/imesh.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


struct DrawPoint_t
{
	Vector	m_vPos;
	int		m_nSize;
	int		m_nColor;
};

//-----------------------------------------------------------------------------
// Utility to convert a frame number into a time based on the provided 
// frame rate.
//-----------------------------------------------------------------------------
DmeTime_t GetTimeForFrame( float frame, const DmeFramerate_t &framerate )
{
	int nFrame = (int)frame;
	float frameFrac = frame - nFrame;
	DmeTime_t frameFracTime = framerate.GetTimePerFrame() * frameFrac;
	DmeTime_t frameTime = DmeTime_t( frame, framerate) + frameFracTime;
	return frameTime;
}


//-----------------------------------------------------------------------------
// Utility for floating point to integer rounding with optional round up or
// round down.
//-----------------------------------------------------------------------------
inline int RoundFloatToInt( float f, RoundStyle_t s )
{
	return ( int )( s == ROUND_UP ? ceil( f ) : floor( s == ROUND_DOWN ? f : f + 0.5f ) );
}


//-----------------------------------------------------------------------------
// Helper function to add a point of the specified size to the provided mesh
// builder
//-----------------------------------------------------------------------------
void AddFilledPointToMesh( const DrawPoint_t &point, CMeshBuilder &meshBuilder )
{
	meshBuilder.Color4Packed( point.m_nColor );
	meshBuilder.Position3f( point.m_vPos.x + point.m_nSize, point.m_vPos.y + point.m_nSize, point.m_vPos.z );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( point.m_nColor );
	meshBuilder.Position3f( point.m_vPos.x - point.m_nSize, point.m_vPos.y + point.m_nSize, point.m_vPos.z );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( point.m_nColor );
	meshBuilder.Position3f( point.m_vPos.x - point.m_nSize, point.m_vPos.y - point.m_nSize, point.m_vPos.z );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( point.m_nColor );
	meshBuilder.Position3f( point.m_vPos.x + point.m_nSize, point.m_vPos.y - point.m_nSize, point.m_vPos.z );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
}


//-----------------------------------------------------------------------------
// Helper function to add an outlined point of the specified sider to the 
// provided mesh builder.
//-----------------------------------------------------------------------------
void AddOutlinedPointToMesh( const DrawPoint_t &point, CMeshBuilder &meshBuilder )
{
	Vector points[ 5 ];
	points[ 0 ] = Vector( point.m_vPos.x + point.m_nSize, point.m_vPos.y + point.m_nSize, point.m_vPos.z );
	points[ 1 ] = Vector( point.m_vPos.x - point.m_nSize, point.m_vPos.y + point.m_nSize, point.m_vPos.z );
	points[ 2 ] = Vector( point.m_vPos.x - point.m_nSize, point.m_vPos.y - point.m_nSize, point.m_vPos.z );
	points[ 3 ] = Vector( point.m_vPos.x + point.m_nSize, point.m_vPos.y - point.m_nSize, point.m_vPos.z );
	points[ 4 ] = points[ 0 ];

	for ( int i = 0; i < 4; ++i )
	{		
		meshBuilder.Color4Packed( point.m_nColor );
		meshBuilder.Position3fv( points[ i ].Base() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

		meshBuilder.Color4Packed( point.m_nColor );
		meshBuilder.Position3fv( points[ i + 1 ].Base() );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
	}
}


//-----------------------------------------------------------------------------
// Helper function to initialize a point structure and add to the specified list.
//-----------------------------------------------------------------------------
void AddPointToList( const Vector &vPos, int nSize, int nColor, CUtlVector< DrawPoint_t > &rectList )
{
	int index = rectList.AddToTail();
	DrawPoint_t &newRect = rectList[ index ];

	newRect.m_vPos = vPos;
	newRect.m_nSize = nSize;
	newRect.m_nColor = nColor;
}


//-----------------------------------------------------------------------------
// Helper function to convert from a Color to integer value representing a 
// color
//-----------------------------------------------------------------------------
int PackColor( const Color &color )
{
	int nColor = color[2] | (color[1] << 8) | (color[0] << 16) | (color[3] << 24);
	return nColor;
}



//-----------------------------------------------------------------------------
// Constructor
//-----------------------------------------------------------------------------
CLogGraph::CLogGraph( float minScale, float maxScale )
: m_hFont( 0 )
, m_nPointSize( 2 )
, m_flMinScale( minScale )
, m_flMaxScale( maxScale )
, m_flMinValue( -361.0f )
, m_flMaxValue( 361.0f )
, m_MinTime( 0 )
, m_MaxTime( 100000 )
, m_nScreenPosX( 0 )
, m_nScreenPosY( 0 )
, m_nAreaX( 0 )
, m_nAreaY( 0 )
, m_nAreaWidth( 0 )
, m_nAreaHeight( 0 )
{
	m_ColorSettings.m_BackgroundColor		= Color( 0, 0, 0, 255 );
	m_ColorSettings.m_TimeBoundsColor		= Color( 128, 128, 128, 128 );
	m_ColorSettings.m_GridColor				= Color( 255, 255, 255, 255 );
	m_ColorSettings.m_FontColor				= Color( 255, 255, 255, 255 );		
	m_ColorSettings.m_CurveColor			= Color( 192, 192, 128, 255 );
	m_ColorSettings.m_SegmentColor			= Color( 32, 255, 255, 255 );
	m_ColorSettings.m_SelectionColor		= Color( 192, 192, 192, 128 );
	m_ColorSettings.m_CrossHairColor		= Color( 0, 0, 0, 255 );
	m_ColorSettings.m_KeyColor				= Color( 0, 0, 0, 255 );
	m_ColorSettings.m_KeySelectedColor		= Color( 255, 255, 32, 255 );
	m_ColorSettings.m_KeyAddColor			= Color( 32, 255, 32, 255 );
	m_ColorSettings.m_KeyRemoveColor		= Color( 64, 64, 255, 255 );
	m_ColorSettings.m_TangentColor			= Color( 96, 64, 64, 255 );
	m_ColorSettings.m_BrokenTangentColor	= Color( 96, 64, 192, 255 );
	m_ColorSettings.m_CurveColorX			= Color( 255, 0, 0, 255 );
	m_ColorSettings.m_CurveColorY			= Color( 0, 255, 0, 255 );
	m_ColorSettings.m_CurveColorZ			= Color( 0, 0, 255, 255 );

	// Initialize the material to be used to draw the log data
	m_pMaterial.Init( "vgui/white", TEXTURE_GROUP_OTHER, false );
	if ( !m_pMaterial )
	{
		Warning("Unable to load material vgui/white!\n");
	}	
}


//-----------------------------------------------------------------------------
// Set the screen space position of the graph area
//-----------------------------------------------------------------------------
void CLogGraph::SetScreenPosition( int x, int y )
{
	m_nScreenPosX = x;
	m_nScreenPosY = y;
}


//-----------------------------------------------------------------------------
// Set the area in which the graph may be drawn
//-----------------------------------------------------------------------------
void CLogGraph::SetGraphDisplayBounds( int x, int y, int width, int height )
{
	m_nAreaX = x;
	m_nAreaY = y;
	m_nAreaWidth = width;
	m_nAreaHeight = height;
}


//-----------------------------------------------------------------------------
// Set the time range being displayed by the graph
//-----------------------------------------------------------------------------
void CLogGraph::SetGraphTimeRange( DmeTime_t minTime, DmeTime_t maxTime )
{
	m_MinTime = minTime;
	m_MaxTime = maxTime;
}


//-----------------------------------------------------------------------------
// Apply an offset to the graph range specified in pixels
//-----------------------------------------------------------------------------
void CLogGraph::ApplyVerticalOffset( int nPixels )
{	
	float flValueOffset = (float)nPixels / GetPixelsPerUnit();
	m_flMinValue += flValueOffset;
	m_flMaxValue += flValueOffset;
}


//-----------------------------------------------------------------------------
// Get the current vertical scale ( total vertical value range )
//-----------------------------------------------------------------------------
float CLogGraph::GetVerticalScale() const
{
	return ( m_flMaxValue - m_flMinValue );
}


//-----------------------------------------------------------------------------
// Set the current vertical scale
//-----------------------------------------------------------------------------
void CLogGraph::SetVerticalScale( float flScale, float flCenter )
{
	flScale = clamp( flScale, m_flMinScale, m_flMaxScale );

	// Update the range of the graph
	float flCenterValue = ( m_flMaxValue * ( 1.0f - flCenter ) ) + ( m_flMinValue * flCenter );
	m_flMinValue = flCenterValue - ( flScale * ( 1.0f - flCenter ) );
	m_flMaxValue = flCenterValue + ( flScale * flCenter );
}


//-----------------------------------------------------------------------------
// Set the vertical range of the graph
//-----------------------------------------------------------------------------
void CLogGraph::SetVerticalRange( float flMinValue, float flMaxValue )
{
	m_flMinValue = flMinValue;
	m_flMaxValue = flMaxValue;
}


//-----------------------------------------------------------------------------
// Convert a panel coordinate into a graph pixel coordinate
//-----------------------------------------------------------------------------
void CLogGraph::PanelPositionToPixel( int &x, int &y )
{
	x = x - m_nAreaX;
	y = y - m_nAreaY;
}


//-----------------------------------------------------------------------------
// Get the number of pixels per unit of time displayed on the graph
//-----------------------------------------------------------------------------
float CLogGraph::GetPixelsPerSecond() const
{
	int range = m_MaxTime.GetTenthsOfMS() - m_MinTime.GetTenthsOfMS();
	float pixelsPerSecond = (float)( m_nAreaWidth * 10000 ) / (float)(range);
	return pixelsPerSecond;
}


//-----------------------------------------------------------------------------
// Get the time for the specified pixel within the graph area
//-----------------------------------------------------------------------------
DmeTime_t CLogGraph::GetTimeForPixel( int xPos ) const
{
	DmeTime_t time( ( xPos * ( m_MaxTime.GetTenthsOfMS() - m_MinTime.GetTenthsOfMS() ) ) / m_nAreaWidth + m_MinTime.GetTenthsOfMS() );
	return time;
}


//-----------------------------------------------------------------------------
// Get the value for the specified pixel within the graph area
//-----------------------------------------------------------------------------
float CLogGraph::GetValueForPixel( int yPos ) const
{
	return m_flMaxValue - ( yPos * GetUnitsPerPixel() );
}


//-----------------------------------------------------------------------------
// Get the x coordinate of the pixel representing the specified time within the
// graph
//-----------------------------------------------------------------------------
int CLogGraph::GetPixelForTime( DmeTime_t time, RoundStyle_t roundStyle ) const
{
	DmeTime_t localTime = time - m_MinTime;
	float flPixelOffset = localTime.GetSeconds() * GetPixelsPerSecond();
	int nPixelOffset = RoundFloatToInt( flPixelOffset, roundStyle );
	return nPixelOffset;
}


//-----------------------------------------------------------------------------
// Get the number of pixels per value unit
//-----------------------------------------------------------------------------
float CLogGraph::GetPixelsPerUnit() const
{
	return (float)m_nAreaHeight / ( m_flMaxValue - m_flMinValue );
}


//-----------------------------------------------------------------------------
// Get the number of units per pixel
//-----------------------------------------------------------------------------
float CLogGraph::GetUnitsPerPixel() const
{
	return ( m_flMaxValue - m_flMinValue ) / (float)m_nAreaHeight;
}


//-----------------------------------------------------------------------------
// Get the amount of time for single pixel
//-----------------------------------------------------------------------------
float CLogGraph::GetTimePerPixel() const
{
	return ( m_MaxTime.GetTenthsOfMS() - m_MinTime.GetTenthsOfMS() ) / (float)m_nAreaWidth;
}


//-----------------------------------------------------------------------------
// Get the x coordinate of the pixel representing the specified time within the
// graph
//-----------------------------------------------------------------------------
int CLogGraph::GetPixelForValue( float flValue, RoundStyle_t roundStyle ) const
{
	float flValueParam = 1.0f - ( ( flValue - m_flMinValue ) / ( m_flMaxValue - m_flMinValue ) );
	float flPixelOffset = m_nAreaHeight * flValueParam;
	int nPixelOffset = RoundFloatToInt( flPixelOffset, roundStyle );
	return nPixelOffset;
}


//-----------------------------------------------------------------------------
// Set the font with which the graph should display its text
//-----------------------------------------------------------------------------
void CLogGraph::SetFont( vgui::HFont hFont )
{
	m_hFont = hFont;
}


//-----------------------------------------------------------------------------
// Set the colors with which the graph is to be displayed
//-----------------------------------------------------------------------------
void CLogGraph::SetColors( const ColorSettings_t &colors )
{
	m_ColorSettings = colors;
}


//-----------------------------------------------------------------------------
// Draw the graph background 
//-----------------------------------------------------------------------------
void CLogGraph::DrawBackground( bool bDrawGrid, const DmeFramerate_t &framerate, bool bDisplayFrames, const DmeClipStack_t &shotToRoot ) const
{
	// Draw the background fill rectangle
	vgui::surface()->DrawSetColor( m_ColorSettings.m_BackgroundColor );
	vgui::surface()->DrawFilledRect( m_nAreaX, m_nAreaY, m_nAreaX + m_nAreaWidth, m_nAreaY + m_nAreaHeight );

	if ( bDrawGrid == false )
		return;

	// Draw the vertical grid lines corresponding to the time or frames
	{
		int	nPower = 0;
		float flStartUnits = 0;
		float flEndUnits = 0;

		vgui::surface()->DrawSetColor( m_ColorSettings.m_GridColor );


		DmeTime_t globalMinTime = shotToRoot.FromChildMediaTime( m_MinTime, false );
		DmeTime_t globalMaxTime	= shotToRoot.FromChildMediaTime( m_MaxTime, false );

		if ( bDisplayFrames )
		{
			float pixelPerFrame = GetPixelsPerSecond() / framerate.GetFramesPerSecond();
			nPower = (int)ceil( log10( 30 / pixelPerFrame ) );

			flStartUnits = (float)globalMinTime.CurrentFrame( framerate, ROUND_DOWN );
			flEndUnits = (float)globalMaxTime.CurrentFrame( framerate, ROUND_UP );
		}
		else
		{
			nPower = (int)ceil( log10( 30 / GetPixelsPerSecond() ) );
			flStartUnits = globalMinTime.GetSeconds();
			flEndUnits = globalMaxTime.GetSeconds();
		}

		// Calculate the increments where the grid lines are to be displayed
		float flIncrement = pow( 10.0f, nPower );
		int nStart = (int)floor( flStartUnits / flIncrement );
		int nEnd = (int)ceil( flEndUnits / flIncrement );

		int nTickCount = (nEnd - nStart);
		for ( int nCounter = 0; nCounter <= nTickCount; ++nCounter )
		{
			float t = nCounter * flIncrement + nStart * flIncrement;
			DmeTime_t stepTime = bDisplayFrames ? GetTimeForFrame( t, framerate ) : DmeTime_t( t );
			DmeTime_t localStepTime = shotToRoot.ToChildMediaTime( stepTime, false );
			int xpos = GetPixelForTime( localStepTime );
			if ( xpos < 0 || xpos >= m_nAreaWidth )
				continue;

			vgui::surface()->DrawLine( xpos + m_nAreaX, m_nAreaY, xpos + m_nAreaX, m_nAreaY + m_nAreaHeight );

			// Make the line for the 0 time thicker
			if ( stepTime.GetTenthsOfMS() == 0 )
			{
				vgui::surface()->DrawLine( xpos + m_nAreaX + 1, m_nAreaY, xpos + m_nAreaX + 1, m_nAreaY + m_nAreaHeight );
			}
		}
	}


	// Draw the horizontal grid lines corresponding to values
	float pixelsPerUnit = m_nAreaHeight / ( m_flMaxValue - m_flMinValue );
	float flLog = log10( 3.0f / pixelsPerUnit );
	int nPower = (int)ceil( flLog );
	float flMinorIncrement = pow( 10.0f, nPower );
	float flMajorIncrement = flMinorIncrement * 10.0f;
	int nStart = (int)floor( m_flMinValue / flMajorIncrement );
	int nEnd = (int)ceil( m_flMaxValue / flMajorIncrement );

	Color gridColorMinor = m_ColorSettings.m_GridColor;
	float flFrac = clamp( nPower - flLog, 0.0f, 1.0f );
	gridColorMinor[ 3 ] = (int)( flFrac * 255.0f );

	int nLineCount = 10 * ( nEnd - nStart );
	for ( int nCounter = 0; nCounter <= nLineCount; ++nCounter )
	{
		bool bDrawMajor = (nCounter % 10) == 0;
		float value = nCounter * flMinorIncrement + nStart * flMajorIncrement;

		int ypos = GetPixelForValue( value );
		if ( ypos < 0 || ypos >= m_nAreaHeight )
			continue;

		// If the line is a major line draw it at full opacity, otherwise
		// draw minor lines with partial opacity based on the scale.
		if ( bDrawMajor )
		{
			vgui::surface()->DrawSetColor( m_ColorSettings.m_GridColor );
			vgui::surface()->DrawLine( m_nAreaX, ypos + m_nAreaY, m_nAreaX + m_nAreaWidth, ypos + m_nAreaY );

			// Make the line for the 0 value thicker
			if ( fabs( value ) < ( m_flMinScale * 0.001f ) )
			{
				vgui::surface()->DrawLine( m_nAreaX, ypos + m_nAreaY + 1, m_nAreaX + m_nAreaWidth, ypos + m_nAreaY + 1 );
			}
		}
		else
		{
			vgui::surface()->DrawSetColor( gridColorMinor );
			vgui::surface()->DrawLine( m_nAreaX, ypos + m_nAreaY, m_nAreaX + m_nAreaWidth, ypos + m_nAreaY );
		}
	}

	
	if ( m_hFont )
	{	

		int nDecimalPlaces = (nPower < -1) ? -nPower-1 : 0;
		int nStep = 10;

		if ( nLineCount <= 40 )
		{
			nDecimalPlaces = (nPower <= -1) ? -nPower : 0;
			nStep = 5;
		}

		wchar_t pFormat[ 32 ];
		_snwprintf( pFormat, sizeof( pFormat ), L"%%.%df", nDecimalPlaces );

		vgui::surface()->DrawSetTextFont( m_hFont );
		vgui::surface()->DrawSetTextColor( m_ColorSettings.m_FontColor );

		for ( int nCounter = 0; nCounter <= nLineCount; nCounter += nStep )
		{
			float value = nCounter * flMinorIncrement + nStart * flMajorIncrement;

			// Set very small values to 0 so that -0 is not displayed
			value = ( fabs( value ) < ( m_flMinScale * 0.001f ) ) ? 0.0f : value;

			wchar_t sz[ 32 ];
			_snwprintf( sz, sizeof( sz ), pFormat, value );

			int ypos = GetPixelForValue( value );			
			vgui::surface()->DrawSetTextPos( m_nAreaX + 2, m_nAreaY + ypos );
			vgui::surface()->DrawPrintText( sz, wcslen( sz ) );
		}
	}
}


//-----------------------------------------------------------------------------
// Draw the bounds of the specified time range as rectangles extending to the 
// edge of the graph area
//-----------------------------------------------------------------------------
void CLogGraph::DrawTimeRangeBounds( DmeTime_t startTime, DmeTime_t endTime )
{	
	
	vgui::surface()->DrawSetColor( m_ColorSettings.m_TimeBoundsColor );

	int nStartX = GetPixelForTime( startTime );
	int nEndX = GetPixelForTime( endTime );

	if ( nStartX > 0 )
	{
		int nWidth = MIN( nStartX, m_nAreaWidth );
		vgui::surface()->DrawFilledRect( m_nAreaX, m_nAreaY, m_nAreaX + nWidth, m_nAreaY + m_nAreaHeight );
	}

	if ( nEndX < m_nAreaWidth )
	{
		int nStart = MAX( 0, nEndX );
		vgui::surface()->DrawFilledRect( m_nAreaX + nStart, m_nAreaY, m_nAreaX + m_nAreaWidth, m_nAreaY + m_nAreaHeight );
	}

}


//-----------------------------------------------------------------------------
// Draw the specified rectangle to show the selection area
//-----------------------------------------------------------------------------
void CLogGraph::DrawSelectionRect( const Rect_t &rect ) const
{
	int x0 = rect.x;
	int y0 = rect.y;
	int x1 = rect.x + rect.width;
	int y1 = rect.y + rect.height;

	vgui::surface()->DrawSetColor( m_ColorSettings.m_SelectionColor );
	vgui::surface()->DrawOutlinedRect( x0, y0, x1, y1 );
}


//-----------------------------------------------------------------------------
// Draw a cross hair display across the graph at the specified location
//-----------------------------------------------------------------------------
void CLogGraph::DrawCrosshair( int x, int y, const DmeFramerate_t &frameRate, bool bDrawFrames, bool bFrameSnap, const DmeClipStack_t &shotToRoot ) const
{	
	vgui::surface()->DrawSetColor( m_ColorSettings.m_CrossHairColor );
	vgui::surface()->DrawLine( x + m_nAreaX, m_nAreaY, x + m_nAreaX, m_nAreaY + m_nAreaHeight );
	vgui::surface()->DrawLine( m_nAreaX, y + m_nAreaY, m_nAreaX + m_nAreaWidth, y + m_nAreaY );
	vgui::surface()->DrawOutlinedCircle( x + m_nAreaX, y + m_nAreaY, 5, 16 );

	if ( m_hFont )
	{
		vgui::surface()->DrawSetTextFont( m_hFont );
		vgui::surface()->DrawSetTextColor( m_ColorSettings.m_FontColor );

		// Display the time along the top edge of the graph
		DmeTime_t time = GetTimeForPixel( x );
		DmeTime_t globalTime = shotToRoot.FromChildMediaTime( time, false );

		float flTimeDisplay = globalTime.GetSeconds();
		if ( bDrawFrames )
		{
			if ( bFrameSnap )
			{
				flTimeDisplay = globalTime.CurrentFrame( frameRate, ROUND_NEAREST );
			}
			else
			{
				int nFrame = globalTime.CurrentFrame( frameRate );
				float flFrac = GetFractionOfTimeBetween( globalTime, globalTime.TimeAtCurrentFrame( frameRate ), globalTime.TimeAtNextFrame( frameRate ) );
				flTimeDisplay = nFrame + flFrac;
			}
		}

		wchar_t sz[ 32 ];
		_snwprintf( sz, sizeof( sz ), L"%.2f", flTimeDisplay );
		vgui::surface()->DrawSetTextPos( x + 2 + m_nAreaX, m_nAreaY );
		vgui::surface()->DrawPrintText( sz, wcslen( sz ) );


		// Display the value along the left edge of the graph
		float flValue = GetValueForPixel( y );
		_snwprintf( sz, sizeof( sz ), L"%.2f", flValue );
		vgui::surface()->DrawSetTextPos( m_nAreaX, y + m_nAreaY );
		vgui::surface()->DrawPrintText( sz, wcslen( sz ) );
	}
}


//-----------------------------------------------------------------------------
// Draw the specified graph curve and the keys on the curve if specified
//-----------------------------------------------------------------------------
void CLogGraph::DrawGraphCurve( const CDmeGraphEditorCurve *pCurve, const DmeClipStack_t &channelToRoot ) const
{
	if ( pCurve == NULL )
		return;

	IMesh *pMesh = GetDynamicRenderMesh();
	if ( pMesh == NULL )
		return;

	const CDmeLog *pLog = pCurve->GetEditLog();
	if ( pLog == NULL )
		return;
	
	DrawSelectedCurveSegments( pCurve, channelToRoot, pMesh );
	DrawCurveKeys( pCurve, channelToRoot, pMesh );
	
	int nNumComponents = pCurve->GetNumComponents();
	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{
		LogComponents_t nCompFlag = static_cast< LogComponents_t >( 1 << iComp );

		int nNumKeys = pCurve->GetNumKeys( iComp );
		if ( nNumKeys > 0 )
		{
			const CDmeCurveKey *pFirstKey = pCurve->GetKey( 0, iComp );
			if ( ( pFirstKey ) && ( pFirstKey->IsSelected() ) )
			{
				DrawLog( pLog, channelToRoot, nCompFlag, DMETIME_MINTIME, pFirstKey->GetTime(), &m_ColorSettings.m_SegmentColor );
			}

			const CDmeCurveKey *pLastKey = pCurve->GetKey( nNumKeys - 1, iComp );
			if ( ( pLastKey ) && ( pLastKey->IsSelected() ) )
			{
				DrawLog( pLog, channelToRoot, nCompFlag, pLastKey->GetTime(), DMETIME_MAXTIME, &m_ColorSettings.m_SegmentColor );				
			}
		}
		else if ( pCurve->IsComponentSelected( iComp ) )
		{			
			DrawLog( pLog, channelToRoot, nCompFlag, DMETIME_MINTIME, DMETIME_MAXTIME, &m_ColorSettings.m_SegmentColor );	
		}
	}
}


//-----------------------------------------------------------------------------
// Get a temporary render mesh
//-----------------------------------------------------------------------------
IMesh *CLogGraph::GetDynamicRenderMesh() const
{
	// Const cast the material returned from the reference so that the function can be 
	// declared constant changes to the material don't really represent changes to the graph.
	const IMaterial *pConstMaterial = m_pMaterial;
	IMaterial *pMaterial = const_cast< IMaterial* >( pConstMaterial );
	CMatRenderContextPtr pRenderContext( materials );
	IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, pMaterial );
	return pMesh;
}


//-----------------------------------------------------------------------------
// Compute the screen space position of the specified key. Return false if the
// key is outside the bounds of the graph.
//-----------------------------------------------------------------------------
bool CLogGraph::ComputeKeyPosition( const CDmeCurveKey *pKey, DmeTime_t timeMin, DmeTime_t timeMax, Vector &vPos ) const
{
	DmeTime_t timeRange = timeMax - timeMin;
	float valueRange = m_flMaxValue - m_flMinValue;
	int xOffset = m_nScreenPosX + m_nAreaX;
	int yOffset = m_nScreenPosY + m_nAreaY;	
	
	// Make sure the key is in the visible range of the graph
	DmeTime_t keyTime = pKey->GetTime();
	if ( ( keyTime < timeMin ) || ( keyTime > timeMax ) )
		return false;

	// Compute the graph position of the key
	float keyValue = pKey->GetValue();
	float flNormX = ( keyTime - timeMin ) / timeRange;
	float flNormY = ( keyValue - m_flMinValue ) / valueRange;
	vPos.x = flNormX * m_nAreaWidth + xOffset;
	vPos.y = ( 1.0 - flNormY ) * m_nAreaHeight + yOffset;
	vPos.z = 0;

	return true;
}


//-----------------------------------------------------------------------------
// Compute the screen space position of the specified key and its tangent end 
// point positions
//-----------------------------------------------------------------------------
bool CLogGraph::ComputeKeyPositionTangents( const CDmeCurveKey *pKey, DmeTime_t timeMin, DmeTime_t timeMax, Vector &vPos, Vector &vInPos, Vector &vOutPos, bool bScreenSpace, bool bNormalizeUnweighted, float flPointOffset ) const
{
	const float flTangentLength = pKey->GetUnweightedDisplayLength();

	bool bInGraph = true;

	DmeTime_t timeRange = timeMax - timeMin;
	float valueRange = m_flMaxValue - m_flMinValue;
	int xOffset = 0; 
	int yOffset = 0; 

	if ( bScreenSpace )
	{
		xOffset = m_nScreenPosX + m_nAreaX;
		yOffset = m_nScreenPosY + m_nAreaY;	
	}

	// Make sure the key is in the visible range of the graph
	DmeTime_t keyTime = pKey->GetTime();
	DmeTime_t outTime = keyTime + pKey->GetOutTime();
	DmeTime_t inTime = keyTime - pKey->GetInTime();
	if ( ( outTime < timeMin ) || ( inTime > timeMax ) )
	{
		bInGraph = false;
	}

	// Compute the graph position of the key
	float keyValue = pKey->GetValue();
	float flKeyNormX = ( keyTime - timeMin ) / timeRange;
	float flKeyNormY = ( keyValue - m_flMinValue ) / valueRange;
	vPos.x = flKeyNormX * m_nAreaWidth + xOffset;
	vPos.y = ( 1.0 - flKeyNormY ) * m_nAreaHeight + yOffset;
	vPos.z = 0;

	// Compute the graph position of the tangent end points
	float inValue = keyValue + pKey->GetInDelta();
	float flInNormX = ( inTime - timeMin ) / timeRange;
	float flInNormY = ( inValue - m_flMinValue ) / valueRange;
	vInPos.x = flInNormX * m_nAreaWidth + xOffset;
	vInPos.y = ( 1.0 - flInNormY ) * m_nAreaHeight + yOffset;
	vInPos.z = 0;
	
	float outValue = keyValue + pKey->GetOutDelta();
	float flOutNormX = ( outTime - timeMin ) / timeRange;
	float flOutNormY = ( outValue - m_flMinValue ) / valueRange;
	vOutPos.x = flOutNormX * m_nAreaWidth + xOffset;
	vOutPos.y = ( 1.0 - flOutNormY ) * m_nAreaHeight + yOffset;
	vOutPos.z = 0;

	// If the key is not weighted and the normalize flag is true re-compute the tangent end point positions so they 
	// are at the specified distance along the line defined by the tangent instead of at the actual tangent end point.
	if ( bNormalizeUnweighted && !pKey->IsKeyWeighted() )
	{
		Vector vIn = vInPos - vPos;
		vIn.NormalizeInPlace();
		vInPos = vPos + vIn * ( flTangentLength + flPointOffset );
			
		Vector vOut = vOutPos - vPos;
		vOut.NormalizeInPlace();
		vOutPos = vPos + vOut * ( flTangentLength + flPointOffset );
	}

	return bInGraph;
}


//-----------------------------------------------------------------------------
// Compute the screen space position of the specified key
//-----------------------------------------------------------------------------
bool CLogGraph::ComputeKeyPositionTangents( const CDmeCurveKey *pKey, const DmeClipStack_t &channelToRoot, Vector &vPos, Vector &vInPos, Vector &vOutPos, bool bScreenSpace ) const
{
	// Calculate the min time and max time of the graph in the time space of the channel
	DmeTime_t timeMin = channelToRoot.ToChildMediaTime( m_MinTime, false );
	DmeTime_t timeMax = channelToRoot.ToChildMediaTime( m_MaxTime, false );

	return ComputeKeyPositionTangents( pKey, timeMin, timeMax, vPos, vInPos, vOutPos, bScreenSpace, true, ( m_nPointSize / 2) );
}


//-----------------------------------------------------------------------------
// Draw the keys for the specified curve 
//-----------------------------------------------------------------------------
void CLogGraph::DrawCurveKeys( const CDmeGraphEditorCurve *pCurve, const DmeClipStack_t &channelToRoot, IMesh *pMesh ) const
{
	if ( ( pCurve == NULL ) || ( pMesh == NULL ) )
		return;

	int nComponents = pCurve->GetNumComponents();

	// Calculate the min time and max time of the graph in the time space of the channel
	DmeTime_t timeMin = channelToRoot.ToChildMediaTime( m_MinTime, false );
	DmeTime_t timeMax = channelToRoot.ToChildMediaTime( m_MaxTime, false );

	CUtlVector< Vector > tangentPoints;
	CUtlVector< int > tangentColors;

	for ( int iComp = 0; iComp < nComponents; ++iComp )
	{	
		if ( pCurve->IsComponentVisible( iComp ) == false )
			continue;

		int nKeys = pCurve->GetNumKeys( iComp );
		if ( nKeys == 0 )
			continue;

		// Initialize an array to hold the points for the line segments to draw the tangents.
		tangentPoints.RemoveAll();
		tangentPoints.EnsureCapacity( nKeys * 4 );
		tangentColors.RemoveAll();
		tangentColors.EnsureCapacity( nKeys * 2 );


		Vector vPos;
		Vector vInPos;
		Vector vOutPos;
		int nKeyColor = PackColor( m_ColorSettings.m_KeyColor );
		int nSelectedColor = PackColor( m_ColorSettings.m_KeySelectedColor );
		int nTangentColor = PackColor( m_ColorSettings.m_TangentColor );
		int nBrokenTangentColor = PackColor( m_ColorSettings.m_BrokenTangentColor );


		// Construct two lists of points to be drawn for the keys, one list of filled points for the keys and 
		// the tangents of weighted keys, and one list of outlined points for the tangents of unweighted keys.
		CUtlVector< DrawPoint_t > filledPoints( 0, nKeys * 3 );
		CUtlVector< DrawPoint_t > outlinedPoints( 0, nKeys * 2 );

		const CDmeCurveKey *pPrevKey = NULL;
		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			const CDmeCurveKey *pKey = pCurve->GetKey( iKey, iComp );
			bool bIsSelected = pKey->IsSelected();

			if ( bIsSelected )
			{
				bool bInSelected = pKey->InTangentSelected();
				bool bOutSelected = pKey->OutTangentSelected();

				if ( ComputeKeyPositionTangents( pKey, timeMin, timeMax, vPos, vInPos, vOutPos, true, true ) )
				{
					int nInTangentColor = bInSelected ? nSelectedColor : ( pKey->IsKeyUnified() ? nTangentColor : nBrokenTangentColor );
					int nOutTangentColor = bOutSelected ? nSelectedColor : nTangentColor;
					int nCurKeyColor = ( bInSelected || bOutSelected ) ? nKeyColor : nSelectedColor;

					bool bDrawIn = ( ( ( pPrevKey == NULL ) && ( !pKey->IsKeyStepped() ) ) || 
						             ( ( pPrevKey != NULL ) && ( !pPrevKey->IsKeyStepped() ) ) );

					bool bDrawOut = ( !pKey->IsKeyStepped() && ( ( ( iKey + 1) < nKeys ) || ( pPrevKey == NULL ) || ( !pPrevKey->IsKeyStepped() ) ) );

					if ( pKey->IsKeyWeighted() )
					{
						if ( bDrawIn )
						{
							AddPointToList( vInPos, m_nPointSize, nInTangentColor, filledPoints );
						}
						if ( bDrawOut )
						{
							AddPointToList( vOutPos, m_nPointSize, nOutTangentColor, filledPoints );
						}
					}
					else
					{
						Vector vInPoint = vec3_origin;
						Vector vOutPoint = vec3_origin;
						ComputeKeyPositionTangents( pKey, timeMin, timeMax, vPos, vInPoint, vOutPoint, true, true, ( m_nPointSize / 2 ) );
						if ( bDrawIn )
						{
							AddPointToList( vInPoint, m_nPointSize, nInTangentColor, outlinedPoints );
						}
						if ( bDrawOut )
						{
							AddPointToList( vOutPoint, m_nPointSize, nOutTangentColor, outlinedPoints );
						}
					}

					AddPointToList( vPos, m_nPointSize, nCurKeyColor, filledPoints );

					if ( bDrawIn )
					{
						tangentPoints.AddToTail( vInPos );
						tangentPoints.AddToTail( vPos );
						tangentColors.AddToTail( nInTangentColor );
					}

					if ( bDrawOut )
					{
						tangentPoints.AddToTail( vPos );
						tangentPoints.AddToTail( vOutPos );
						tangentColors.AddToTail( nOutTangentColor );
					}
				}
			}
			else if ( ComputeKeyPosition( pKey, timeMin, timeMax, vPos ) )
			{
				AddPointToList( vPos, m_nPointSize, nKeyColor, filledPoints );
			}

			pPrevKey = pKey;
		}


		
		// Construct a mesh of quads for the filled points
		int nNumFilledPoints = filledPoints.Count();
		if ( nNumFilledPoints > 0 )
		{			
			CMeshBuilder filledPointBuilder;
			filledPointBuilder.Begin( pMesh, MATERIAL_QUADS, nNumFilledPoints );

			for ( int iPoint = 0; iPoint < nNumFilledPoints; ++iPoint )
			{
				DrawPoint_t &point = filledPoints[ iPoint ];
				AddFilledPointToMesh( point, filledPointBuilder );
			}

			filledPointBuilder.End();
			pMesh->Draw();
		}

		
		// Construct a mesh of line segments for the outlined points
		int nNumOutlinedPoints = outlinedPoints.Count();

		if ( nNumOutlinedPoints > 0 )
		{
			CMeshBuilder outlinedPointBuilder;
			outlinedPointBuilder.Begin( pMesh, MATERIAL_LINES, nNumOutlinedPoints * 8 );

			for ( int iPoint = 0; iPoint < nNumOutlinedPoints; ++iPoint )
			{
				DrawPoint_t &point = outlinedPoints[ iPoint ];
				AddOutlinedPointToMesh( point, outlinedPointBuilder );
			}

			outlinedPointBuilder.End();
			pMesh->Draw();
		}


		// Construct a mesh of lines segments for the tangent handles.
		int nLines = tangentPoints.Count() / 2;
		if ( nLines > 0 )
		{
			CMeshBuilder lineMeshBuilder;
			lineMeshBuilder.Begin( pMesh, MATERIAL_LINES, nLines * 2 );
			
			int iPoint = 0;
			int iTangent = 0;

			for ( int iLine = 0; iLine < nLines; ++iLine )
			{
				int nColor = tangentColors[ iTangent ];

				const Vector &vPosA = tangentPoints[ iPoint + 0 ];
				lineMeshBuilder.Color4Packed( nColor );
				lineMeshBuilder.Position3f( vPosA.x, vPosA.y, vPosA.z );
				lineMeshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
				lineMeshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

				const Vector &vPosB = tangentPoints[ iPoint + 1 ];
				lineMeshBuilder.Color4Packed( nColor );
				lineMeshBuilder.Position3f( vPosB.x, vPosB.y, vPosB.z );
				lineMeshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
				lineMeshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

				iPoint += 2;
				iTangent += 1;
			}
			
			lineMeshBuilder.End();
			pMesh->Draw();
		}

	} // For each component
}


//-----------------------------------------------------------------------------
// Draw the curve segments associated with the selected keys of the specified 
// curve
//-----------------------------------------------------------------------------
void CLogGraph::DrawSelectedCurveSegments( const CDmeGraphEditorCurve *pCurve, const DmeClipStack_t &channelToRoot, IMesh *pMesh  ) const
{
	if ( ( pCurve == NULL ) || ( pMesh == NULL ) )
		return;

	// Calculate the min time and max time of the graph in the time space of the channel
	DmeTime_t channelTimeMin = channelToRoot.ToChildMediaTime( m_MinTime, false );
	DmeTime_t channelTimeMax = channelToRoot.ToChildMediaTime( m_MaxTime, false );

	int nNumComponents = pCurve->GetNumComponents();

	for ( int iComp = 0; iComp < nNumComponents; ++iComp )
	{	
		if ( pCurve->IsComponentVisible( iComp ) == false )
			continue;

		int nKeys = pCurve->GetNumKeys( iComp );
		if ( nKeys == 0 )
			continue;
		
		const CDmeCurveKey *pPrevKey = NULL;

		for ( int iKey = 0; iKey < nKeys; ++iKey )
		{
			const CDmeCurveKey *pKey = pCurve->GetKey( iKey, iComp );
			Assert( pKey );
			if ( pKey == NULL )
				continue;

			bool bIsSelected = pKey->IsSelected();

			if ( bIsSelected )
			{
				// If this is not the last key, draw the segment from this key to the next key.
				if ( iKey < ( nKeys - 1 ) )
				{
					const CDmeCurveKey *pNextKey = pCurve->GetKey( iKey + 1, iComp );
					DrawCurveSegment( pKey, pNextKey, channelTimeMin, channelTimeMax, pMesh );
				}
				
				// If the previous key is valid ( this is not the first key and the last key was 
				// not selected ), draw the curve segment from the previous key to the current key.
				if ( pPrevKey != NULL )
				{
					DrawCurveSegment( pPrevKey, pKey, channelTimeMin, channelTimeMax, pMesh );
				}

				// If this key was selected then the curve from it to the next key 
				// has been drawn, so the next key should not try to draw it as well.
				pPrevKey = NULL;
			}
			else
			{
				pPrevKey = pKey;
			}
		}
	}

}


//-----------------------------------------------------------------------------
// Draw the curve segment between the two specified keys
//-----------------------------------------------------------------------------
void CLogGraph::DrawCurveSegment( const CDmeCurveKey *pStartKey, const CDmeCurveKey *pEndKey, DmeTime_t channelMinTime, DmeTime_t channelMaxTime, IMesh *pMesh ) const
{
	Vector vControlPoints[ 4 ];
	Vector vIn, vOut;

	// Don't draw the curve if the tangent times are not valid.
	if ( ( pStartKey->IsOutTangentValid() == false ) || ( pEndKey->IsInTangentValid() == false ) )
		return;

	// Dont't draw the curve if it is not in the time range of the graph
	if ( ( pStartKey->GetTime() > channelMaxTime ) || ( pEndKey->GetTime() < channelMinTime ) )
		return;

	// Compute the control points from the keys
	ComputeKeyPositionTangents( pStartKey, channelMinTime, channelMaxTime, vControlPoints[ 0 ], vIn, vControlPoints[ 1 ], true, false );
	ComputeKeyPositionTangents( pEndKey, channelMinTime, channelMaxTime, vControlPoints[ 3 ], vControlPoints[ 2 ], vOut, true, false );

	if ( pStartKey->IsKeyStepped() )
	{
		DrawCurveStep( vControlPoints[ 0 ], vControlPoints[ 3 ], pMesh );
	}
	else
	{
		CCubicBezierCurve< Vector > curveSegment( vControlPoints );
		DrawCurveSegment( curveSegment, pMesh );
	}

}


//-----------------------------------------------------------------------------
// Draw a curve segment as a step
//-----------------------------------------------------------------------------
void CLogGraph::DrawCurveStep( const Vector &vStart, const Vector &vEnd, IMesh *pMesh ) const
{	
	int nColor = PackColor( m_ColorSettings.m_SegmentColor );

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINES, 4 );

	meshBuilder.Color4Packed( nColor );
	meshBuilder.Position3f( vStart.x, vStart.y, 0 );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( nColor );
	meshBuilder.Position3f( vEnd.x, vStart.y, 0 );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( nColor );
	meshBuilder.Position3f( vEnd.x, vStart.y, 0 );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();

	meshBuilder.Color4Packed( nColor );
	meshBuilder.Position3f( vEnd.x, vEnd.y, 0 );
	meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
	meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
	
	meshBuilder.End();
	pMesh->Draw();
}

//-----------------------------------------------------------------------------
// Draw the specified Bezier curve segment
//-----------------------------------------------------------------------------
void CLogGraph::DrawCurveSegment( const CCubicBezierCurve< Vector > &curveSegment, IMesh *pMesh ) const
{
	const int maxPoints = 64;
	Vector points[ maxPoints ];

	// Determine how many segments the curve should be drawn with
	// based on the number of pixels between the key values.
	float flDist = fabs( curveSegment.ControlPoint( 0 ).x - curveSegment.ControlPoint( 3 ).x );
	int nPoints = MIN( MAX( 10, ( flDist * 0.1f ) ), maxPoints );
	
	// Calculate the point positions
	curveSegment.ComputePoints( points, nPoints );

	int nColor = PackColor( m_ColorSettings.m_SegmentColor );
	
	// Draw a line connecting the points
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, nPoints );
	
	for ( int i = 0; i < nPoints; ++i )
	{
		meshBuilder.Position3f( points[ i ].x, points[ i ].y, points[ i ].z );
		meshBuilder.Color4Packed( nColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
	}
		
	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
// Draw the specified set of keys with selection preview coloring
//-----------------------------------------------------------------------------
void CLogGraph::DrawKeysSelectionPreview( const CUtlVector< CDmeCurveKey * > &keyList, const DmeClipStack_t &channelToRoot, int nSelectionMode ) const
{
	int nKeys = keyList.Count();
	if ( nKeys <= 0 )
		return;

	IMesh *pMesh = GetDynamicRenderMesh();
	if ( pMesh == NULL )
		return;

	DmeTime_t timeMin = channelToRoot.ToChildMediaTime( m_MinTime, false );
	DmeTime_t timeMax = channelToRoot.ToChildMediaTime( m_MaxTime, false );
	int nAddColor = PackColor( m_ColorSettings.m_KeyAddColor );
	int nRemoveColor = PackColor( m_ColorSettings.m_KeyRemoveColor );
	
	Vector vPos;
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, nKeys );

	for ( int iKey = 0; iKey < nKeys; ++iKey )
	{
		const CDmeCurveKey *pKey = keyList[ iKey ];
		int nColor = nAddColor;

		if ( nSelectionMode == SELECT_REMOVE )
		{
			if ( !pKey->IsSelected() )
				continue;
			nColor = nRemoveColor;
		}
		else if ( nSelectionMode == SELECT_TOGGLE )
		{
			nColor = pKey->IsSelected() ? nRemoveColor : nAddColor;
		}

		if ( ComputeKeyPosition( pKey, timeMin, timeMax, vPos ) )
		{
			DrawPoint_t point;
			point.m_vPos = vPos;
			point.m_nSize = m_nPointSize;
			point.m_nColor = nColor;
			AddFilledPointToMesh( point, meshBuilder );
		}	
	}

	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
// Draw the specified log
//-----------------------------------------------------------------------------
void CLogGraph::DrawLog( const CDmeLog *pLog, const DmeClipStack_t &channelToRoot, LogComponents_t componentFlags, DmeTime_t minTime, DmeTime_t maxTime, const Color *pColor, IMesh *pMesh ) const
{
	if ( pLog == NULL )
		return;

	if ( pMesh == NULL )
	{
		pMesh = GetDynamicRenderMesh();
	}

	if ( pMesh == NULL )
		return;

	DmAttributeType_t dataType = pLog->GetDataType();

	switch ( dataType )
	{
		case AT_BOOL:
			DrawLog( CastElementConst< CDmeTypedLog< bool > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_INT:
			DrawLog( CastElementConst< CDmeTypedLog< int > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_FLOAT:
			DrawLog( CastElementConst< CDmeTypedLog< float > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
 			break;
		case AT_COLOR:
			DrawLog( CastElementConst< CDmeTypedLog< Color > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_VECTOR2:
			DrawLog( CastElementConst< CDmeTypedLog< Vector2D > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_VECTOR3:
			DrawLog( CastElementConst< CDmeTypedLog< Vector > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_VECTOR4:
			DrawLog( CastElementConst< CDmeTypedLog< Vector4D > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_QANGLE:
			DrawLog( CastElementConst< CDmeTypedLog< QAngle > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		case AT_QUATERNION:
			DrawLog( CastElementConst< CDmeTypedLog< Quaternion > >( pLog ), channelToRoot, componentFlags, minTime, maxTime, pColor, pMesh );
			break;
		default:
			break;
	}
}


//-----------------------------------------------------------------------------
// Draw the log of the specified type
//-----------------------------------------------------------------------------
template < typename T >
void CLogGraph::DrawLog( const CDmeTypedLog< T > *pLog, const DmeClipStack_t &channelToRoot, LogComponents_t nComponentFlags, DmeTime_t minTime, DmeTime_t maxTime, const Color *pColor, IMesh *pMesh ) const
{
	if ( pLog == NULL )
		return;

	int nLayers = pLog->GetNumLayers();
	for ( int iLayer = 0; iLayer < nLayers; ++iLayer )
	{
		// If the flag is set to highlight the top layer and there is more 
		// than one layer, check to see if this layer is the top layer.
		bool bSubLayer = iLayer < ( nLayers - 1 );

		const CDmeTypedLogLayer< T > *pLayer = pLog->GetLayer( iLayer );
		DrawLogLayer( pLog, pLayer, channelToRoot, nComponentFlags, bSubLayer, minTime, maxTime, pColor, pMesh );		
	}	
}


//-----------------------------------------------------------------------------
// Draw the specified log layer
//-----------------------------------------------------------------------------
template < typename T >
void CLogGraph::DrawLogLayer( const CDmeLog *pLog, const CDmeTypedLogLayer< T > *pLogLayer, const DmeClipStack_t &channelToRoot, LogComponents_t nComponentFlags, bool bSubLayer, DmeTime_t minTime, DmeTime_t maxTime, const Color *pColor, IMesh *pMesh ) const
{	
	if ( ( m_pMaterial == NULL ) && ( pMesh == NULL ) )
		return;

	// Build a list of all of the keys which will be displayed. Also add a leading and trailing 
	// key if needed to ensure the display continues to the edge of the graph.
	int nKeyCount = pLogLayer->GetKeyCount();
	CUtlVector< LogKeyValue_t< T > > displayKeys( 0, nKeyCount + 2 );

	DmeTime_t logTimeMin = channelToRoot.ToChildMediaTime( m_MinTime, false );
	DmeTime_t logTimeMax = channelToRoot.ToChildMediaTime( m_MaxTime, false );
	DmeTime_t displayTimeMin = MAX( minTime, logTimeMin );
	DmeTime_t displayTimeMax = MIN( maxTime, logTimeMax );

	if ( nKeyCount > 0 )
	{
		int nFirstKey = 0;
		LogKeyValue_t< T > key;
		pLogLayer->GetKeyValue( 0, key );

		// Add a key at the minimum display time
		key.value = pLogLayer->GetValue( displayTimeMin );
		key.time = displayTimeMin;
		displayKeys.AddToTail( key );

		// Find the first key inside the time range
		while ( nFirstKey < nKeyCount )
		{
			if ( pLogLayer->GetKeyTime( nFirstKey ) > displayTimeMin )
				break;
			++nFirstKey;				
		}

		// Add all the keys within the time range
		int nCurrentKey = nFirstKey;
		while ( nCurrentKey < nKeyCount )
		{
			pLogLayer->GetKeyValue( nCurrentKey, key );
			if ( key.time >= displayTimeMax )
				break;

			displayKeys.AddToTail( key );
			++nCurrentKey;
		}
		
		// Add a final key at the maximum display time.
		key.value = pLogLayer->GetValue( displayTimeMax );
		key.time = displayTimeMax;
		displayKeys.AddToTail( key );			
	}
	else
	{
		// If the log is empty add a key at each edge using the default value
		LogKeyValue_t< T > key;
		const CDmeTypedLog< T > *pOwner = pLogLayer->GetTypedOwnerLog();
		if ( pOwner )
		{			
			if ( pOwner->HasDefaultValue() )
			{
				key.value = pOwner->GetDefaultValue();
			}
			else
			{
				CDmAttributeInfo< T >::SetDefaultValue( key.value );
			}

			key.time = displayTimeMin;
			displayKeys.AddToTail( key );

			key.time = displayTimeMax;
			displayKeys.AddToTail( key );
		}
	}

	// Now draw the keys which need to be displayed.
	if ( displayKeys.Count() > 1 )
	{
		DrawLogKeys( displayKeys, nComponentFlags, bSubLayer, logTimeMin, logTimeMax, pColor, pMesh );
	}
}


//-----------------------------------------------------------------------------
// Draw a set of float log keys
//-----------------------------------------------------------------------------
template<>
void CLogGraph::DrawLogKeys( CUtlVector< LogKeyValue_t< float > > &displayKeys, LogComponents_t componentFlags, bool bSubLayer, DmeTime_t logTimeMin, DmeTime_t logTimeMax, const Color *pColor, IMesh *pMesh ) const
{
	// Convert the key values into the graph range and 
	// construct a mesh of line strips to draw the log.
	float flPosZ = vgui::surface()->GetZPos();
	float valueRange = m_flMaxValue - m_flMinValue;
	DmeTime_t logTimeRange = logTimeMax - logTimeMin;

	int xOffset = m_nScreenPosX + m_nAreaX;
	int yOffset = m_nScreenPosY + m_nAreaY;

	int nDisplayKeys = displayKeys.Count();

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, nDisplayKeys );


	Color compColor =  m_ColorSettings.m_CurveColor;
	Color curveColor = ( pColor != NULL ) ? *pColor : compColor;
	if ( bSubLayer )
	{		
		int nDesat = 160;
		int nDesatR = Lerp( 0.7f, compColor.r(), nDesat );
		int nDesatG = Lerp( 0.7f, compColor.g(), nDesat );
		int nDesatB = Lerp( 0.7f, compColor.b(), nDesat );
		curveColor = Color( nDesatR, nDesatG, nDesatB, 255 );
	}

	int nColor = PackColor( curveColor );


	for ( int iKey = 0; iKey < nDisplayKeys; ++iKey )
	{
		LogKeyValue_t< float > &key = displayKeys[ iKey ];
		float flNormX = ( key.time - logTimeMin ) / logTimeRange;
		float flNormY = ( key.value - m_flMinValue ) / valueRange;
		float flPosX = flNormX * m_nAreaWidth + xOffset;
		float flPosY = ( 1.0 - flNormY ) * m_nAreaHeight + yOffset;

		meshBuilder.Position3f( flPosX, flPosY, flPosZ );
		meshBuilder.Color4Packed( nColor );
		meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
		meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
	}

	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
// Draw a set of vector log keys
//-----------------------------------------------------------------------------
template<> 
void CLogGraph::DrawLogKeys( CUtlVector< LogKeyValue_t< Vector > > &displayKeys, LogComponents_t nComponentFlags, bool bSubLayer, DmeTime_t logTimeMin, DmeTime_t logTimeMax, const Color *pColor, IMesh *pMesh ) const
{
	LogComponents_t componentSet[ 3 ] = { LOG_COMPONENTS_X, LOG_COMPONENTS_Y, LOG_COMPONENTS_Z };
	Color colorSet[ 3 ] = { m_ColorSettings.m_CurveColorX, m_ColorSettings.m_CurveColorY, m_ColorSettings.m_CurveColorZ };

	int xOffset = m_nScreenPosX + m_nAreaX;
	int yOffset = m_nScreenPosY + m_nAreaY;
	int nDisplayKeys = displayKeys.Count();

	float flPosZ = vgui::surface()->GetZPos();
	float valueRange = m_flMaxValue - m_flMinValue;
	DmeTime_t logTimeRange = logTimeMax - logTimeMin;

	for ( int iComp = 0; iComp < 3; ++iComp )
	{
		if ( ( nComponentFlags & componentSet[ iComp ] ) == LOG_COMPONENTS_NONE )
			continue;


		Color compColor = colorSet[ iComp ];
		Color curveColor = ( pColor != NULL ) ? *pColor : compColor;
		if ( bSubLayer )
		{		
			int nDesat = 160;
			int nDesatR = Lerp( 0.7f, compColor.r(), nDesat );
			int nDesatG = Lerp( 0.7f, compColor.g(), nDesat );
			int nDesatB = Lerp( 0.7f, compColor.b(), nDesat );
			curveColor = Color( nDesatR, nDesatG, nDesatB, 255 );
		}
		
		int nColor = PackColor( curveColor );


		CMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_LINE_STRIP, nDisplayKeys );

		for ( int iKey = 0; iKey < nDisplayKeys; ++iKey )
		{
			LogKeyValue_t< Vector > &key = displayKeys[ iKey ];
			float flNormX = ( key.time - logTimeMin ) / logTimeRange;
			float flNormY = ( key.value[ iComp ] - m_flMinValue ) / valueRange;
			float flPosX = flNormX * m_nAreaWidth + xOffset;
			float flPosY = ( 1.0 - flNormY ) * m_nAreaHeight + yOffset;

			meshBuilder.Position3f( flPosX, flPosY, flPosZ );
			meshBuilder.Color4Packed( nColor );
			meshBuilder.TexCoord2f( 0, 0.0f, 0.0f );
			meshBuilder.AdvanceVertexF< VTX_HAVEPOS | VTX_HAVECOLOR, 1 >();
		}

		meshBuilder.End();
		pMesh->Draw();
	}	
}


//-----------------------------------------------------------------------------
// Draw a set of log key values. This generic implementation does nothing, 
// see the specialized versions for the actual implementations.
//-----------------------------------------------------------------------------
template< typename T > 
void CLogGraph::DrawLogKeys( CUtlVector< LogKeyValue_t< T > > &displayKeys, LogComponents_t componentFlags, bool bSubLayer, DmeTime_t logTimeMin, DmeTime_t logTimeMax, const Color *pColor, IMesh *pMesh ) const
{

}



//-----------------------------------------------------------------------------
// Get the pixel rectangle of a point at the specified location using the 
// current rendering point size
//-----------------------------------------------------------------------------
void CLogGraph::GetPointRect( float flValue, DmeTime_t time, Rect_t &rect ) const
{
	int x = GetPixelForTime( time );
	int y = GetPixelForValue( flValue );
	rect.x = x - m_nPointSize;
	rect.y = y - m_nPointSize;
	rect.width = m_nPointSize * 2;
	rect.height = m_nPointSize * 2;
}

