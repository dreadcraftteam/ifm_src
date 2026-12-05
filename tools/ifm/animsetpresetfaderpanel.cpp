//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "AnimSetPresetFaderPanel.h"
#include "AnimationSetEditor.h"
#include "ClipEditorTimelinePage.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "vgui/ILocalize.h"
#include "vgui/ISystem.h"
#include "moviedoc.h"
#include "moviemaker.h"
#include "AnimSetAttributeSliderPanel.h"
#include "AnimationSetEditorController.h"
#include "animsettimelineoverlaypanel.h"
#include "movieobjects/dmeanimationset.h"
#include "dme_controls/dmecontrols_utils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

CAnimSetPresetFaderPanel::CAnimSetPresetFaderPanel( vgui::Panel *parent, char const *className, CBaseAnimationSetEditor *editor ) :
	BaseClass( parent, className, editor ),
	m_pDoc( NULL )
{
	g_pMovieMaker->AddDocumentChangedListener( this );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CAnimSetPresetFaderPanel::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

CAnimationSetControl *CAnimSetPresetFaderPanel::GetController()
{
	return ( CAnimationSetControl* )m_pController;
}

void CAnimSetPresetFaderPanel::DispatchCurve( int nCurveType )
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();

	if ( pTimelinePage )
	{
		CDisableNotifyScopeGuard notify;
		pTimelinePage->SetCurveType( nCurveType, true );
		notify.Release();
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Change curve type\n" );
}
