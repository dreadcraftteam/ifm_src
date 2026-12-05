//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef CAIRORENDERCONTEXT_H
#define CAIRORENDERCONTEXT_H

#ifdef _WIN32
#pragma once
#endif

#include "MovieDoc.h"
#include "cairocontext.h"

class CDmeComicPanel;

class CCairoRenderContext : public CCairoContext 
{
DECLARE_CLASS_SIMPLE( CCairoRenderContext, CCairoContext );
public:

	CCairoRenderContext( CairoContextRenderType_t renderType, int width, int height );
	~CCairoRenderContext();

	void SetComicPanel( CDmeComicPanel *pPanel );
	CDmeComicPanel *GetComicPanel();
	long GetTimeOfRendering();
	void UpdateRenderingFromDocument( CMovieDoc *document ,bool force = false );

private:
	long m_nTimeOfRendering;
	CDmeComicPanel *m_Panel;
};

#endif // CAIRORENDERCONTEXT_H
