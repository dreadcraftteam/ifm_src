//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "cairorendercontext.h"
#include "comicbooklogging.h"
#include "dmecomicpanel.h"
#include "comicvguihelper.h"
#include "comicsfmhelper.h"
#include <vgui/ISurface.h>
#include "datamodel/dmattributevar.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

CCairoRenderContext::CCairoRenderContext( CairoContextRenderType_t renderType, int width, int height ) :
BaseClass( renderType, width, height),
m_Panel( NULL ),
m_nTimeOfRendering( 0 )
{	
}

CCairoRenderContext::~CCairoRenderContext()
{
}

//-----------------------------------------------------------------------------

void CCairoRenderContext::SetComicPanel( CDmeComicPanel *pPanel )
{
	m_Panel = pPanel;
	m_nTimeOfRendering = CComicVGUIHelper::GetCurrentMilliseconds();

	// clear context with default color
	Save();
	SetColor( 124, 255, 106, 255 );
	Rectangle( 0, 0, GetWidth(), GetHeight() );
	Fill();
	Restore();
}

CDmeComicPanel *CCairoRenderContext::GetComicPanel()
{
	return m_Panel;
}

long CCairoRenderContext::GetTimeOfRendering()
{
	return m_nTimeOfRendering;
}

//-----------------------------------------------------------------------------

void CCairoRenderContext::UpdateRenderingFromDocument( CMovieDoc *document, bool force )
{
	
	if( force ||
		( m_Panel && document && m_Panel->GetShot() && document->GetTime() == m_Panel->GetGlobalShotTime()) )
	{
		m_nTimeOfRendering = CComicVGUIHelper::GetCurrentMilliseconds();

		unsigned char *bufferRGB = GetRawSurfaceData();
		int nLayoffWidth = CComicSFMHelper::GetLayoffWidthFromMovieMaker( );
		int nLayoffHeight = CComicSFMHelper::GetLayoffHeightFromMovieMaker( );

		document->ReadPixelsFromLDRResultTexture( 0, 0, nLayoffWidth, nLayoffHeight, bufferRGB, IMAGE_FORMAT_BGRA8888 );
		CCairoContext::SurfaceMarkDirty( GetCairoSurface() );
		GetComicPanel()->RenderingHasChanged();
	}
}

//-----------------------------------------------------------------------------

