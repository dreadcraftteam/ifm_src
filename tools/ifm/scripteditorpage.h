//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: Declaration of the CScriptEditorPage, a sfm specific implementation
// of the CScriptEditorControl, used to edit and run scripts within the sfm.
//
//=============================================================================

#ifndef SCRIPTEDITORPAGE_H
#define SCRIPTEDITORPAGE_H

#ifdef _WIN32
#pragma once
#endif

#include "toolutils/scripteditorpanel.h"


//-----------------------------------------------------------------------------
// CScriptEditorPage -- The ScriptEditorPage class provides editing and 
// execution of scripts within the sfm. It is derived from CScriptEditorPanel
// which provides the script editing functionality and overrides the RunScript
// function in order to provide execution of a python script within the sfm
// context.
//-----------------------------------------------------------------------------
class CScriptEditorPage : public CScriptEditorPanel
{
	DECLARE_CLASS_SIMPLE( CScriptEditorPage, CScriptEditorPanel );

public:
	
	CScriptEditorPage( vgui::Panel *parent, const char *pchName );

	// Run the specified script 
	virtual void RunScript( const CUtlBuffer& scriptBuffer );
};



#endif // SCRIPTEDITORPAGE_H
