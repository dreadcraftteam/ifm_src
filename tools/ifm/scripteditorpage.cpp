//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: Declaration of the CScriptEditorPage, a sfm specific implementation
// of the CScriptEditorControl, used to edit and run scripts within the sfm.
//
//===========================================================================//

#include "cbase.h"
#include "scripteditorpage.h"

#include "sfmobjects/sfmscriptmgr.h"
#include "moviedoc.h"
#include "animationseteditor.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CScriptEditorPage::CScriptEditorPage( vgui::Panel *pParent, const char *pName ) 
: BaseClass( pParent, pName )
{
	
}


//-----------------------------------------------------------------------------
// Purpose: Run the specified script 
//-----------------------------------------------------------------------------
void CScriptEditorPage::RunScript( const CUtlBuffer& scriptBuffer )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CAnimationSetControl *pAnimSetController = g_pMovieMaker->GetAnimationSetController();
	if ( !pAnimSetController )
		return;

	CDmeFilmClip *pShot = pAnimSetController->GetAnimationSetClip();
	if ( !pShot )
	{	
		Warning( "A shot must be selected before running a script.\n" );
		return;
	}

	// Find the currently selected animation set, if multiple animation
	// sets are selected use the last one in the selection list.
	CUtlVector< CDmeAnimationSet* > selectedAnimationSets;
	pAnimSetController->GetSelectedAnimationSets( selectedAnimationSets );

	CDmeAnimationSet *pAnimationSet = NULL;
	if ( selectedAnimationSets.Count() > 0 )
	{
		pAnimationSet = selectedAnimationSets.Tail();
	}

	// Run the script provided in the buffer
	pAnimSetController->RunScript( scriptBuffer, pAnimationSet );
}
