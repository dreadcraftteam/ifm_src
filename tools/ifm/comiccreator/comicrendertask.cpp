//============ Copyright (c) Valve Corporation, All rights reserved. ============

#include "cbase.h"
#include "comicrendertask.h"
#include "comicbooklogging.h"
#include "dmecomicpanel.h"
#include "dmecomicpage.h"
#include "dmecomiclayer.h"
#include "cairorendercontext.h"
#include "comicbookcontroller.h"
#include "comicsfmhelper.h"
#include "tier0/memdbgon.h" // memdbgon must be the last include file in a .cpp file!!!

//------------------------------------------------------------------------------

static int s_nRenderCacheCount = RenderCacheCountDefault;
static CUtlVector< DmeTime_t > s_RenderShotTimeQueue;
static CUtlMap< DmeTime_t, CCairoRenderContext *> s_TimeToRenderContext( DefLessFunc( DmeTime_t ) );
static CUtlVector< CCairoRenderContext * > s_UnusedRenderContextVector;

//=============================================================================

void CComicRenderTask::SetRenderCacheCount( int count )
{
	s_nRenderCacheCount  = max( RenderCacheCountDefault, count);
}

//=============================================================================

CCairoRenderContext *CComicRenderTask::GetOldestRenderContext( CDmeComicPanel *panel )
{
	CCairoRenderContext *returnContext = NULL;
	CDmeComicPage *panelPage = panel->GetPage();
	long oldestRenderTime = CComicVGUIHelper::GetCurrentMilliseconds();
	long oldestRenderTimeOnOtherPage = CComicVGUIHelper::GetCurrentMilliseconds();
	bool hasRenderOnOtherPage = false;

	for ( int i = s_TimeToRenderContext.FirstInorder(); i != s_TimeToRenderContext.InvalidIndex(); i = s_TimeToRenderContext.NextInorder( i ) )
	{
		CCairoRenderContext *currentContext = s_TimeToRenderContext[ i ]; 
		long currentRenderingTime = currentContext->GetTimeOfRendering();
		if( (currentContext->GetComicPanel()->GetPage() != panelPage) )
		{
			hasRenderOnOtherPage = true;
			if( currentRenderingTime < oldestRenderTimeOnOtherPage )
			{
				oldestRenderTimeOnOtherPage = currentRenderingTime;
				returnContext = currentContext;
			}
		}
		if( !hasRenderOnOtherPage && currentContext->GetTimeOfRendering() < oldestRenderTime )
		{
			oldestRenderTime = currentRenderingTime;
			returnContext = currentContext;
		}
	}	
	
	return returnContext;
}

CCairoRenderContext *CComicRenderTask::GetRenderContextForTime( DmeTime_t someTime, 
															    bool createIfFailedAndNecessary, 
																CDmeComicPanel *newlyCreatedPanel
																)
{
	CCairoRenderContext *returnContext = NULL;

	int contextIndex = s_TimeToRenderContext.Find( someTime );
	if( s_TimeToRenderContext.IsValidIndex( contextIndex ) )
	{
		returnContext = s_TimeToRenderContext.Element( contextIndex );
	}
	
	if( returnContext == NULL && createIfFailedAndNecessary )
	{
		CDmeComicPage *page = CComicBookController::SharedController()->GetSelectedComicPage();
		CDmeComicPanel *panel = newlyCreatedPanel;
		if( page && newlyCreatedPanel == NULL)
		{
			panel = page->GetPanelForTimeOnPage( someTime );
		}
		if( panel )
		{
			if( s_TimeToRenderContext.Count() < (unsigned)s_nRenderCacheCount )
			{
				if( s_UnusedRenderContextVector.Count() > 0 )
				{
					returnContext = s_UnusedRenderContextVector.Head();
					s_UnusedRenderContextVector.Remove( 0 );
					DebugLog( "Render: Use unused RenderContext for %d (Panel: 0x%p) (Cache: %d/%d/%d)", 
						someTime, panel, s_TimeToRenderContext.Count(), s_nRenderCacheCount, s_UnusedRenderContextVector.Count() );
				}
				else
				{
					int layoffWidth = CComicSFMHelper::GetLayoffWidthFromMovieMaker();
					int layoffHeight = CComicSFMHelper::GetLayoffHeightFromMovieMaker();
					returnContext = new CCairoRenderContext( RENDER_TO_PIXEL_RGB24, layoffWidth, layoffHeight );
					DebugLog( "Render: Create new RenderContext for %d (Panel: 0x%p) (Cache: %d/%d/%d)", 
						someTime, panel, s_TimeToRenderContext.Count(), s_nRenderCacheCount, s_UnusedRenderContextVector.Count() );
				}
			}
			else
			{
				returnContext = GetOldestRenderContext( panel );
				if( returnContext )
				{
					CDmeComicPanel *panelToKick = returnContext->GetComicPanel() ;
					DebugLog( "Render: Too many panels on current page for %d (Panel: 0x%p) (Cache: %d/%d/%d)", 
						someTime, panel, s_TimeToRenderContext.Count(), s_nRenderCacheCount, s_UnusedRenderContextVector.Count()
						
						);
					DebugLog("Render: Kick %d (Panel: 0x%p)",
						panelToKick ? panelToKick->GetGlobalShotTime() : DMETIME_INVALID, panelToKick);
					s_TimeToRenderContext.Remove( panelToKick->GetGlobalShotTime() ); 
				}
				else
				{
					DebugLog( "Render: Can't find oldes render context: can't render %d (Panel: 0x%p) (Cache: %d/%d/%d)",
						someTime, panel, s_TimeToRenderContext.Count(), s_nRenderCacheCount, s_UnusedRenderContextVector.Count());
				}
			}

			if( returnContext )
			{
				returnContext->SetComicPanel( panel );
				s_TimeToRenderContext.InsertOrReplace( someTime, returnContext );
			}
		}
	}

	return returnContext;
}

CCairoRenderContext *CComicRenderTask::GetRenderContextForPanel( CDmeComicPanel *panel )
{
	CCairoRenderContext *returnContext = NULL;
	if( panel)
	{
		returnContext = GetRenderContextForTime( panel->GetGlobalShotTime(), false, NULL );
	}
	return returnContext;
}

//=============================================================================

void CComicRenderTask::RequestRenderingOfPanelsForPage( CDmeComicPage *page )
{
	int counter = 0;

	CDmaElementArray< CDmeComicLayer > &layers = page->GetLayers();
	int layersCount = layers.Count();

	for ( int i = layersCount-1; i >= 0; i-- ) 
	{
		CDmeComicLayer *currentLayer = layers[i];
		CDmaElementArray< CDmeComicMetaObject > &currentLayerObjects = currentLayer->GetObjects();
		int objectsCount = currentLayerObjects.Count();
		for ( int k = objectsCount-1; k >= 0; k-- ) 
		{
			CDmeComicPanel *currentPanel =  CastElement< CDmeComicPanel >(currentLayerObjects[k]);
			if( currentPanel ) 
			{
				if( !GetRenderContextForPanel( currentPanel ) )
				{
					RequestRenderingOfPanelInMovieMaker( currentPanel );
				}
				counter++;
				if( counter >= s_nRenderCacheCount )
				{
					WantedLog( "Render: Too many panels on one page" );
					return;
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------

void CComicRenderTask::RequestRenderingOfPanelInMovieMaker( CDmeComicPanel *panel )
{
	// there is a semantic difference between requesting a render (which might be offscreen)
	// and actually jump in the document to a given time.
	DmeTime_t globalPanelTime = panel->GetGlobalShotTime();

	int index = s_RenderShotTimeQueue.Find( globalPanelTime );
	if( index == s_RenderShotTimeQueue.InvalidIndex() )
	{
		s_RenderShotTimeQueue.AddToTail( globalPanelTime );
		DebugLog( "Render: Adding %d to ShotQueue (%d)", globalPanelTime, s_RenderShotTimeQueue.Count() );
	}
	else
	{
		DebugLog( "Render: %d already in ShotQueue at %d (%d)", globalPanelTime, index + 1, s_RenderShotTimeQueue.Count() );
	}

	if( s_RenderShotTimeQueue.Count() > 0 ) 
	{ 
		CComicSFMHelper::JumpToGlobalTimeInMovieMaker( s_RenderShotTimeQueue.Element( 0 ), true );
	}
}

//=============================================================================

void CComicRenderTask::UpdateRenderingForTime( DmeTime_t someTime, CDmeComicPanel *newlyCreatedPanel )
{
	CMovieDoc *document = CComicSFMHelper::GetMainDocumentFromMovieMaker();
	if( someTime.IsValid() && document )
	{
		CCairoRenderContext *renderContext = GetRenderContextForTime( someTime, true, newlyCreatedPanel );
		if( renderContext )
		{
			renderContext->UpdateRenderingFromDocument( document, newlyCreatedPanel != NULL );
		}
	}
}

void CComicRenderTask::FinalizeRenderingForTime( DmeTime_t someTime )
{
	CComicRenderTask::RemoveGlobalTimeFromRenderShotTimeQueue( someTime );

	if( s_RenderShotTimeQueue.Count() > 0 ) 
	{ 
		CComicSFMHelper::JumpToGlobalTimeInMovieMaker( s_RenderShotTimeQueue.Element( 0 ), true );
	}
}

//=============================================================================

void CComicRenderTask::RemovePanelFromRendering( CDmeComicPanel *panel )
{
	DmeTime_t panelTime = panel->GetGlobalShotTime();
	CComicRenderTask::RemoveGlobalTimeFromRenderShotTimeQueue( panelTime );
	
	CCairoRenderContext *renderContext = GetRenderContextForTime( panelTime, false, NULL );
	if( renderContext )
	{
		renderContext->SetComicPanel( NULL );
		s_TimeToRenderContext.Remove( panelTime );
		s_UnusedRenderContextVector.AddToTail( renderContext );
		DebugLog( "Render: Adding unused render context (Cache: %d/%d/%d)",
			s_TimeToRenderContext.Count(), s_nRenderCacheCount, s_UnusedRenderContextVector.Count());
	}
}

void CComicRenderTask::RemoveGlobalTimeFromRenderShotTimeQueue( DmeTime_t aGlobalTime )
{
	int index = s_RenderShotTimeQueue.Find( aGlobalTime );
	if( index != s_RenderShotTimeQueue.InvalidIndex() )
	{
		s_RenderShotTimeQueue.Remove( index );
		while( s_RenderShotTimeQueue.FindAndRemove(aGlobalTime) ) 
		{
			;
		}
		DebugLog( "Render: Remove %d from ShotQueue (%d)", aGlobalTime, s_RenderShotTimeQueue.Count() );
	}
}


//=============================================================================
// DEPRECATED ?

/*
int CComicRenderTask::IndexOfOldestRenderContext()
{
	int indexOfOldestContext = s_RenderContextVector.InvalidIndex();
	long oldestRenderTime = CComicVGUIHelper::GetCurrentMilliseconds();

	for( int i=0; i < s_RenderContextVector.Count(); i++ )
	{
		CDmeComicPanel *currentPanel = s_RenderContextVector[i]->GetComicPanel();

		if( s_RenderContextVector[i]->GetTimeOfRendering() < oldestRenderTime )
		{
			oldestRenderTime = s_RenderContextVector[i]->GetTimeOfRendering();
			indexOfOldestContext = i;
			if( currentPanel == NULL )
			{
				break;
			}
		}
	}
	return indexOfOldestContext;
}
*/

/*
CCairoRenderContext *renderContext = GetRenderContextForPanel( panel);
if( renderContext == NULL )
{
int layoffWidth = CComicSFMHelper::GetLayoffWidthFromMovieMaker();
int layoffHeight = CComicSFMHelper::GetLayoffHeightFromMovieMaker();
int indexOfOldestContext = CComicRenderTask::IndexOfOldestRenderContext();

if( indexOfOldestContext != s_RenderContextVector.InvalidIndex())
{
renderContext = s_RenderContextVector[ indexOfOldestContext ];
DebugLog("Render: Reuse CCairoRenderContext for %p %d (was %p %d)", 
panel, 
panel->GetGlobalShotTime(), 
renderContext->GetComicPanel(), 
renderContext->GetComicPanel() ? renderContext->GetComicPanel()->GetGlobalShotTime() : DMETIME_ZERO);
s_RenderContextVector.Remove( indexOfOldestContext );
}
else
{
renderContext = new CCairoRenderContext( RENDER_TO_PIXEL_RGB24, layoffWidth, layoffHeight );
DebugLog( "Render: New CCairoRenderContext for %p %d", panel, panel->GetGlobalShotTime() );
}

renderContext->SetComicPanel( panel );
renderContext->Rectangle( 0, 0, layoffWidth, layoffHeight );
renderContext->Fill();
s_RenderContextVector.AddToHead( renderContext );
}
*/