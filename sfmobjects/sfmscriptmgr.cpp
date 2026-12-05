//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: Implementation of the CSFMScriptMgr class. The CSFMScriptMgr class 
// is used to run scripts and provides the interface used by the scripts 
// perform system operations.
//
//=============================================================================

#include "sfmobjects/sfmscriptmgr.h"
#include "sfmobjects/sfmanimsetscriptcontext.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmedag.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmerig.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmecamera.h"
#include "tier1/timeutils.h"
#include "filesystem.h"
#include "python/2.5/Python.h"
#include "python/valvePython/valvePython.h"
#include "python/datamodel_lib_movieobjects_only.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-------------------------------------------------------------------------------------------------
//
//
// CSFMScriptContext 
//
//
//-------------------------------------------------------------------------------------------------


//-------------------------------------------------------------------------------------------------
// Purpose: Constructor
//-------------------------------------------------------------------------------------------------
CSFMScriptContext::CSFMScriptContext( CDmeClip *pMovie, CDmeFilmClip *pShot, DmeTime_t time, DmeFramerate_t framerate, CDmeAnimationSet *pActiveAnimSet, const CUtlVector< CDmeDag * > *pSelectedDagList, CDmElement *pSharedPresetGroupSettings )
: m_pMovie( pMovie )
, m_pShot( pShot )
, m_pActiveAnimSet( pActiveAnimSet )
, m_pCurrentRig( NULL )
, m_CurrentTime( time )
, m_Framerate( framerate )
, m_ChannelMode( CM_PASS )
, m_CurrentControlIndex( 0 )
, m_CurrentDagIndex( 0 )
, m_pSharedPresetGroupSettings( pSharedPresetGroupSettings )
{
	InititalizeContext();

	// If a selection list was provided copy it into the active selection for the context
	if ( pSelectedDagList )
	{
		m_Selection = *pSelectedDagList;
	}

	// Operations which use the time selection work like attribute sliders, modifying a single control at a time.
	m_TimeSelection.SetRecordingMode( RECORD_ATTRIBUTESLIDER );
}

//-------------------------------------------------------------------------------------------------
// Purpose: Destructor, destroys the animation set context if created
//-------------------------------------------------------------------------------------------------
CSFMScriptContext::~CSFMScriptContext()
{
	// Destroy all of the animation set contexts that were created for each of the animation sets.
	DestroyAnimSetContexts();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Destroy all of the animation set contexts
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::DestroyAnimSetContexts()
{
	int nAnimSets = m_AnimSetContextList.Count();
	for ( int iAnimSet = 0; iAnimSet < nAnimSets; ++iAnimSet )
	{
		CSFMAnimSetScriptContext *pAnimSetContext = m_AnimSetContextList[ iAnimSet ];
		delete pAnimSetContext;
	}
	m_AnimSetContextList.Purge();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Initialize the context, including creating a default time selection and creating the 
// animation set context.
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::InititalizeContext()
{	
	// Destroy any existing anim set contexts.
	DestroyAnimSetContexts();

	// Initialize the time selection to the entire shot plus a two second handle on either side.
	TimeSelectAll( DmeTime_t( 2.0f ) );

	if ( m_pShot )
	{
		CAnimSetGroupAnimSetTraversal traversal( m_pShot );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			CSFMAnimSetScriptContext *pAnimSetContext = new CSFMAnimSetScriptContext( pAnimSet, m_pShot, m_pMovie, m_CurrentTime, m_ChannelMode );
			if ( pAnimSetContext )
			{
				m_AnimSetContextList.AddToTail( pAnimSetContext );
			}
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the primary selection
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMScriptContext::PrimaryDagSelection() const
{
	if ( m_Selection.Count() <= 0 )
		return NULL;

	return m_Selection.Tail();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Clear the current selection.
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::ClearSelection()
{
	m_Selection.RemoveAll();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add the specified node to the current selection.
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::AddToSelection( CDmeDag *pDagNode, SelectMode_t mode )
{
	if ( pDagNode == NULL )
		return;

	// Make sure the node is not already in the selection, if it is
	// remove it so it may be added to the end of the selection list.
	bool removed = RemoveFromSelection( pDagNode, false );

	// Skip adding the node if the selection mode is toggle add the node was 
	// already in the selection or if the selection mode is remove.
	if ( ( removed && ( mode == SELECT_TOGGLE ) ) || ( mode == SELECT_REMOVE ) )
		return;

	// Add the specified node to the selection
	m_Selection.AddToTail( pDagNode );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Remove the specified dag node from the current selection.
//-------------------------------------------------------------------------------------------------
bool CSFMScriptContext::RemoveFromSelection( CDmeDag *pDagNode, bool preserveOrder )
{
	if ( pDagNode == NULL )
		return false;

	// Search the selection for the dag node and remove it.
	for ( int i = 0; i < m_Selection.Count(); ++i )
	{
		if ( m_Selection[ i ] == pDagNode )
		{
			if ( preserveOrder )
			{
				m_Selection.Remove( i );
			}
			else
			{
				m_Selection.FastRemove( i );
			}
			return true;
		}
	}

	return false;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add the list of dag nodes to the current selection
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::AddListSelection( const CUtlVector< CDmeDag* > &dagList )
{
	int nDags = dagList.Count();
	for ( int i = 0; i < nDags; ++i )
	{
		CDmeDag *pDagNode = dagList[ i ];
		if ( pDagNode )
		{
			AddToSelection( pDagNode, SELECT_ADD );
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Push the current selection on to the stack
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::PushSelection()
{
	m_SelectionStack.Push();
	CUtlVector< CDmeDag * > &selectionSet = m_SelectionStack.Top();
	selectionSet = m_Selection;
	m_Selection.RemoveAll();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Pop the last selection from the stack
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::PopSelection()
{
	CUtlVector< CDmeDag * > &selectionList = m_SelectionStack.Top();
	m_Selection = selectionList;
	m_SelectionStack.Pop();
}

//-------------------------------------------------------------------------------------------------
// Purpose: Make the time selection include the entire shot
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::TimeSelectAll( DmeTime_t handleTime )
{
	Assert( m_pShot );
	if ( m_pShot == NULL )
		return;

	const CDmeTimeFrame *pTimeFrame = m_pShot->GetTimeFrame();
	if ( pTimeFrame )
	{
		m_TimeSelection.m_nTimes[ 0 ] = pTimeFrame->GetStartTime() - handleTime - DmeTime_t::MinTimeDelta();
		m_TimeSelection.m_nTimes[ 1 ] = pTimeFrame->GetStartTime() - handleTime;
		m_TimeSelection.m_nTimes[ 2 ] = pTimeFrame->GetStartTime() + handleTime + pTimeFrame->GetDuration();
		m_TimeSelection.m_nTimes[ 3 ] = m_TimeSelection.m_nTimes[ 2 ] + DmeTime_t::MinTimeDelta();
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Select time relative to the shot
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::TimeSelectShot( float leftFalloff, float leftHold, float rightHold, float rightFalloff, int leftFalloffType, int rightFalloffType )
{
	Assert( m_pShot );
	if ( m_pShot == NULL )
		return;

	if ( ( leftFalloff == 0 ) && ( leftHold == 0 ) && ( rightHold == 0 ) && ( rightFalloff == 0 ) )
	{
		TimeSelectAll();
	}
	else
	{		
		const CDmeTimeFrame *pTimeFrame = m_pShot->GetTimeFrame();
		if ( pTimeFrame )
		{
			DmeTime_t shotStartTime = pTimeFrame->GetStartTime();
			DmeTime_t duration = pTimeFrame->GetDuration();
			DmeTime_t times[ 4 ];
			times[ 0 ] = shotStartTime + ( duration * leftFalloff);
			times[ 1 ] = shotStartTime + ( duration * leftHold );
			times[ 2 ] = shotStartTime + ( duration * rightHold );
			times[ 3 ] = shotStartTime + ( duration * rightFalloff );

			m_TimeSelection.m_nTimes[ 0 ] = times[ 0 ];
			m_TimeSelection.m_nTimes[ 1 ] = MAX( m_TimeSelection.m_nTimes[ 0 ] + DmeTime_t::MinTimeDelta(), times[ 1 ] );
			m_TimeSelection.m_nTimes[ 2 ] = MAX( m_TimeSelection.m_nTimes[ 1 ] + DmeTime_t::MinTimeDelta(), times[ 2 ] );
			m_TimeSelection.m_nTimes[ 3 ] = MAX( m_TimeSelection.m_nTimes[ 2 ] + DmeTime_t::MinTimeDelta(), times[ 3 ] );

			m_TimeSelection.m_nFalloffInterpolatorTypes[ 0 ] = leftFalloffType;
			m_TimeSelection.m_nFalloffInterpolatorTypes[ 1 ] = rightFalloffType;
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Select the specified frames relative to the active shot
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::TimeSelectFrames( int leftFalloff, int leftHold, int rightHold, int rightFalloff, int leftFalloffType, int rightFalloffType )
{
	Assert( m_pShot );
	if ( m_pShot == NULL )
		return;

	DmeTime_t frameTime = m_Framerate.GetTimePerFrame();
	DmeTime_t relativeTimes[ 4 ];
	relativeTimes[ 0 ] = leftFalloff * frameTime;
	relativeTimes[ 1 ] = MAX( relativeTimes[ 0 ] + DmeTime_t::MinTimeDelta(), leftHold * frameTime );
	relativeTimes[ 2 ] = MAX( relativeTimes[ 1 ] + DmeTime_t::MinTimeDelta(), rightHold * frameTime );
	relativeTimes[ 3 ] = MAX( relativeTimes[ 2 ] + DmeTime_t::MinTimeDelta(), rightFalloff * frameTime );

	const CDmeTimeFrame *pTimeFrame = m_pShot->GetTimeFrame();
	if ( pTimeFrame )
	{
		DmeTime_t shotStartTime = pTimeFrame->GetStartTime();
		m_TimeSelection.m_nTimes[ 0 ] = shotStartTime + relativeTimes[ 0 ];
		m_TimeSelection.m_nTimes[ 1 ] = shotStartTime + relativeTimes[ 1 ];
		m_TimeSelection.m_nTimes[ 2 ] = shotStartTime + relativeTimes[ 2 ];
		m_TimeSelection.m_nTimes[ 3 ] = shotStartTime + relativeTimes[ 3 ];

		m_TimeSelection.m_nFalloffInterpolatorTypes[ 0 ] = leftFalloffType;
		m_TimeSelection.m_nFalloffInterpolatorTypes[ 1 ] = rightFalloffType;
	}
}



//-------------------------------------------------------------------------------------------------
// Purpose: Get the current time a frame relative to the start of the shot
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::SetCurrentFrame( int frame )
{
	Assert( m_pShot );
	if ( m_pShot == NULL )
		return;

	const CDmeTimeFrame *pTimeFrame = m_pShot->GetTimeFrame();
	if ( pTimeFrame )
	{
		DmeTime_t frameTime = m_Framerate.GetTimePerFrame();
		DmeTime_t shotStartTime = pTimeFrame->GetStartTime();
		DmeTime_t relativeTime( frame, m_Framerate );
		m_CurrentTime = shotStartTime + relativeTime;
	}


	int nAnimSets = m_AnimSetContextList.Count();
	for ( int iAnimSet = 0; iAnimSet < nAnimSets; ++iAnimSet )
	{
		CSFMAnimSetScriptContext *pContext = m_AnimSetContextList[ iAnimSet ];
		if ( pContext )
		{
			pContext->SetCurrentTime( m_CurrentTime );
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the current frame relative to the start of the shot
//-------------------------------------------------------------------------------------------------
int CSFMScriptContext::GetCurrentFrame() const
{
	Assert( m_pShot );
	if ( m_pShot == NULL )
		return -1;

	int frame = 0;
	const CDmeTimeFrame *pTimeFrame = m_pShot->GetTimeFrame();
	if ( pTimeFrame )
	{
		DmeTime_t shotStartTime = pTimeFrame->GetStartTime();
		DmeTime_t relativeTime = m_CurrentTime - shotStartTime;	
		frame = FrameForTime( relativeTime, m_Framerate );
	}

	return frame;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the channel operating mode
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::SetChannelMode( ChannelMode_t mode )
{
	m_ChannelMode = mode;

	int nAnimSets = m_AnimSetContextList.Count();
	for ( int iAnimSet = 0; iAnimSet < nAnimSets; ++iAnimSet )
	{
		CSFMAnimSetScriptContext *pContext = m_AnimSetContextList[ iAnimSet ];
		if ( pContext )
		{
			pContext->SetChannelMode( m_ChannelMode );			
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Set the current ( global ) time
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::SetCurrentTime( DmeTime_t globalTime )
{
	m_CurrentTime = globalTime;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the active animation set
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::SetActiveAnimationSet( CDmeAnimationSet *pAnimationSet )
{
	m_pActiveAnimSet = pAnimationSet;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the specified animation set context
//-------------------------------------------------------------------------------------------------
CSFMAnimSetScriptContext *CSFMScriptContext::GetAnimSetContext( int index ) const
{
	if ( index >= m_AnimSetContextList.Count() )
		return NULL;

	return m_AnimSetContextList[ index ];
}


//-------------------------------------------------------------------------------------------------
// Purpose: Find the animation set context for the specified animation set.
//-------------------------------------------------------------------------------------------------
CSFMAnimSetScriptContext *CSFMScriptContext::FindAnimationSetContext( CDmeAnimationSet *pAnimationSet ) const
{
	int nContexts = m_AnimSetContextList.Count();

	for ( int iContext = 0; iContext < nContexts; ++iContext )
	{
		CSFMAnimSetScriptContext *pContext = m_AnimSetContextList[ iContext ];
		if ( pContext )
		{
			if ( pContext->GetAnimationSet() == pAnimationSet )
			{
				return pContext;
			}
		}
	}

	return NULL;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the first selected dag node in the selection list and initialize the iterator
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMScriptContext::GetFirstSelectedDag()
{
	m_CurrentDagIndex = 0;

	if ( m_Selection.Count() <= 0 )
		return NULL;

	m_CurrentDagIndex = 1;
	return m_Selection[ 0 ];
}


//-------------------------------------------------------------------------------------------------
// Purpose:  Get the next selected dag node in the selection list
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMScriptContext::GetNextSelectedDag()
{
	int nSelectedDags = m_Selection.Count();
	if ( m_CurrentDagIndex >= nSelectedDags )
	{
		m_CurrentDagIndex = 0;
		return NULL;
	}

	return m_Selection[ m_CurrentDagIndex++ ];
}


//-------------------------------------------------------------------------------------------------
// Purpose: Start a new rig or continue an existing one if a rig with the specified name already 
// exists
//-------------------------------------------------------------------------------------------------
CDmeRig *CSFMScriptContext::BeginRig( const char *pchRigName, bool bAllowAppend )
{
	// Must have an active shot to which the rig may be added.
	if ( m_pShot == NULL )
		return NULL;
	
	// BeginRig() cannot be called while there is already an active rig (there is no stack 
	// functionality), so EndRig must always be called between any two calls to BeginRig();
	if ( m_pCurrentRig != NULL )
		return NULL;

	CDmeDag *pScene = m_pShot->GetScene();
	if ( pScene == NULL )
		return NULL;

	// Find the rig with the specified name, or add one if one does not already exist.
	CDmeDag *pDag = pScene->FindChildByName_R( pchRigName );

	if ( pDag == NULL )
	{
		m_pCurrentRig = CreateElement< CDmeRig >( pchRigName, m_pShot->GetFileId() );
		if ( m_pCurrentRig )
		{
			pScene->AddChild( m_pCurrentRig );
		}
	}
	else if ( bAllowAppend )
	{
		m_pCurrentRig = CastElement< CDmeRig >( pDag );
	}
	
	return m_pCurrentRig;
}


//-------------------------------------------------------------------------------------------------
// Purpose: End the current rig
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::EndRig()
{
	m_pCurrentRig = NULL;
}


//-------------------------------------------------------------------------------------------------
// Add an element to the currently active rig
//-------------------------------------------------------------------------------------------------
void CSFMScriptContext::AddElementToRig( CDmElement *pElement, CDmeAnimationSet *pAnimSet )
{
	if ( m_pCurrentRig )
	{
		m_pCurrentRig->AddElement( pElement, pAnimSet );
	}
}



//-------------------------------------------------------------------------------------------------
//
//
// CSFMScriptMgr
//
//
//-------------------------------------------------------------------------------------------------


CreateInterfaceFn CSFMScriptMgr::sm_pToolsFactory = NULL;

// Global pointer to the active script manager, created and destroyed by RunScript()
CSFMScriptMgr *g_pScriptMgr = NULL;

// Function for registering a script command module
void RegisterSfmScriptModule();

//-------------------------------------------------------------------------------------------------
// Constructor
//-------------------------------------------------------------------------------------------------
CSFMScriptMgr::CSFMScriptMgr( CSFMScriptContext& context )
: m_Context( context )
{

}


//-------------------------------------------------------------------------------------------------
// Destructor
//-------------------------------------------------------------------------------------------------
CSFMScriptMgr::~CSFMScriptMgr()
{

}

//-------------------------------------------------------------------------------------------------
// Purpose: Set the pointer to the interface factory to be used when initializing python
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::SetInterfaceFactory( CreateInterfaceFn factory )
{
	sm_pToolsFactory = factory;
}

//-------------------------------------------------------------------------------------------------
// Purpose: Initialize the python script interface and register the sfm module.
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::InitializeScriptInterface()
{
	if ( Py_IsInitialized() )
		return;

	Assert( sm_pToolsFactory );

	Msg( "Initializing python...\n" );

	Valve_Py_Initialize();

	Msg( "Registering sfm import module into python\n" );

	PyObject *pMainModule = PyImport_AddModule( "__main__" );
	PyObject *pMainDict = PyModule_GetDict( pMainModule );
	PyObject *pPyAppFactory = PyCObject_FromVoidPtr( sm_pToolsFactory, NULL );
	PyDict_SetItemString( pMainDict, "gAppFactory", pPyAppFactory );
	Py_DECREF( pPyAppFactory );

	PythonToSpew();

	EmbedPyDataModel_movieobjects_only();

	RegisterSfmScriptModule();
}


//-------------------------------------------------------------------------------------------------
// Purpose: Shutdown the python script interface
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::ShutdownScriptInterface()
{
	if ( Py_IsInitialized() )
	{
		Msg( "Shutting down python...\n" );
		Py_Finalize();
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Execute the specified script
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::ExecuteScript( const CUtlBuffer &scriptBuffer )
{
	InitializeScriptInterface();

	ClearErrorMessage();
	
	Msg( "Running script...\n" );

	bool success = true;

	const char *pScriptBuffer = (const char *)scriptBuffer.Base();
	if ( pScriptBuffer != NULL)
	{	
		PyObject *pMainModule = PyImport_AddModule( "__main__" );
		PyObject *pDictionary = PyModule_GetDict( pMainModule );

		PyRun_SimpleString( "import sfmUtils\n"
			"import warnings\n"
			"reload(sfmUtils)\n"
			"warnings.simplefilter( 'always', RuntimeWarning ) \n" );

		PyObject *pResult = PyRun_String( pScriptBuffer, Py_file_input, pDictionary, pDictionary );

		if ( PyErr_Occurred() )
		{	
			PyErr_Print();
			success = false;
		}

		if ( pResult )
			Py_DECREF( pResult );
	}

	return success;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Run the script provided in the buffer.
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::RunScript( const CUtlBuffer &scriptBuffer, CSFMScriptContext &context, CUtlString *pErrorMsg )
{
	// The script manager should always be destroyed at the end of processing a script. If this 
	// assert is hit either the script manager was not destroyed properly or RunScript() has been 
	// re-entered before completion ( script commands cannot call RunScript() ).
	Assert( g_pScriptMgr == NULL );
	if ( g_pScriptMgr != NULL )
		return false;

	// Create the script manager, this initialize the python script interface.
	g_pScriptMgr = new CSFMScriptMgr( context );
	if ( g_pScriptMgr == NULL )
		return false;

	// Execute the script
	bool success = g_pScriptMgr->ExecuteScript( scriptBuffer );

	if ( pErrorMsg != NULL )
	{
		*pErrorMsg = g_pScriptMgr->GetErrorMessage();
	}

	// Destroy the script manager, this shuts down the python script interface.
	delete g_pScriptMgr;
	g_pScriptMgr = NULL;

	return success;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Find an animation set by name.
//-------------------------------------------------------------------------------------------------
CDmeAnimationSet *CSFMScriptMgr::FindAnimationSet( const char *pchAnimSetPath, CDmeAnimationSet *pDefaultAnimSet ) const
{	
	if ( pchAnimSetPath == NULL )
		return pDefaultAnimSet;

	if ( *pchAnimSetPath == 0)
		return pDefaultAnimSet;

	const CDmeFilmClip *pShot = m_Context.Shot();
	if ( !pShot )
		return pDefaultAnimSet;

	return pShot->FindAnimationSet( pchAnimSetPath );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the currently active animation set that will be used when an animation set is not 
// explicitly specified
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::SetActiveAnimationSet( const char *pchAnimSetPath ) const
{
	CDmeAnimationSet *pAnimationSet = FindAnimationSet( pchAnimSetPath );
	if ( pAnimationSet == NULL )
		return false;

	m_Context.SetActiveAnimationSet( pAnimationSet );

	return true;
}

//-------------------------------------------------------------------------------------------------
// Create an animation set for the specified element
//-------------------------------------------------------------------------------------------------
CDmeAnimationSet *CSFMScriptMgr::CreateDagAnimationSet( CDmeDag *pDag, const char *pName ) const
{	
	static const CUtlSymbolLarge DmeProjectedLightSym = g_pDataModel->GetSymbol( "DmeProjectedLight" );
	static const CUtlSymbolLarge DmeCameraSym = g_pDataModel->GetSymbol( "DmeCamera" );
	static const CUtlSymbolLarge DmeGameModelSym = g_pDataModel->GetSymbol( "DmeGameModel" );


	CDmeFilmClip *pMovie = CastElement< CDmeFilmClip >( m_Context.Movie() );
	CDmeFilmClip *pShot = m_Context.Shot();

	if ( ( pName == NULL ) || ( pDag == NULL ) || ( pMovie == NULL ) || ( pShot == NULL ) )
		return NULL;
	
	int nIndex = GenerateUniqueNameIndex( pName, pShot->GetAnimationSets().Get(), 1 );
	CFmtStr animSetName( ( nIndex == 1 ) ? "%s" : "%s%d", pName, nIndex );

	CDmeAnimationSet *pAnimationSet = NULL;

	if ( pDag->IsA( CDmeProjectedLight::GetStaticTypeSymbol() ) )
	{
		CDmeProjectedLight *pLight = CastElement< CDmeProjectedLight >( pDag );
		pAnimationSet = CreateAnimationSet( pShot, animSetName, pLight );
	}
	else if ( pDag->IsA( CDmeCamera::GetStaticTypeSymbol() ) )
	{
		CDmeCamera *pCamera = CastElement< CDmeCamera >( pDag );
		pAnimationSet = CreateAnimationSet( pShot, animSetName, pCamera );
	}
	else if ( pDag->IsA( CDmeGameModel::GetStaticTypeSymbol() ) )
	{
		CDmeGameModel *pModel = CastElement< CDmeGameModel >( pDag );
		pAnimationSet = CreateAnimationSet( pMovie, m_Context.Shot(), pModel, animSetName, false, m_Context.SharedPresetGroupSettings() );
	}
	else
	{
		pAnimationSet = CreateAnimationSetForDag( pShot, animSetName, pDag );
	}

	if ( pAnimationSet )
	{
		pShot->GetAnimationSets().AddToTail( pAnimationSet );
	}

	return pAnimationSet;
}


//-------------------------------------------------------------------------------------------------
// Create a game model referencing the specified mdl
//-------------------------------------------------------------------------------------------------
CDmeGameModel *CSFMScriptMgr::CreateGameModel( const char *pRelativeModelName ) const
{
	return ::CreateGameModel( m_Context.Shot(), pRelativeModelName );
}


//-------------------------------------------------------------------------------------------------
// Purpose:  Separate the target name from the path of a animation set / dag name path.
//-------------------------------------------------------------------------------------------------
const char *CSFMScriptMgr::SeparatePath( const char *pchAnimSetDagPath, char *pchAnimSetPath, int maxLength )
{
	// Check the path to see if contains an animation set path in addition to the dag node name.
	const char *pDagName = V_strrchr( pchAnimSetDagPath, ':' );
	int dagNameStart = pDagName - pchAnimSetDagPath;

	if ( pDagName )
	{
		// Skip the ':' and any following spaces
		while ( ( *pDagName == ':' || *pDagName == ' ' || *pDagName == '\t' ) && *pDagName )
		{
			++pDagName;
		}
	}
	else 
	{
		// If there was no ':' in the string then there is only the dag name.
		*pchAnimSetPath = 0;
		return pchAnimSetDagPath;
	}
	
		
	// Copy the dag and animation set path and then truncate the dag name.
	int pathLength = V_strlen( pchAnimSetDagPath );
	if ( pathLength >= maxLength )
	{
		Assert( pathLength < maxLength );
		*pchAnimSetPath = 0;
		return NULL;
	}

	V_strcpy( pchAnimSetPath, pchAnimSetDagPath );

	// Replace the ':' and any trailing white space with 0
	char *pCharLoc = pchAnimSetPath + dagNameStart;
	while ( ( *pCharLoc == ':' || *pCharLoc == ' ' || *pCharLoc == '\t' ) && ( pCharLoc > pchAnimSetPath ) )
	{
		*pCharLoc = 0;
		--pCharLoc;
	}

	return pDagName;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Find a dag by name and animation set path
//-------------------------------------------------------------------------------------------------
CDmeDag* CSFMScriptMgr::FindDag( const char *pchAnimSetDagPath, CDmeAnimationSet **pAnimationSet, const char **pReturnDagName ) const
{
	if ( pchAnimSetDagPath == NULL )
		return NULL;

	if ( *pchAnimSetDagPath == 0 )
		return NULL;

	// Separate the dag name from the path and find the animation set using the path
	char animSetPath[ MAX_PATH ];
	const char *pDagName = SeparatePath( pchAnimSetDagPath, animSetPath, sizeof( animSetPath ) );
	CDmeAnimationSet *pFoundAnimSet = FindAnimationSet( animSetPath, m_Context.ActiveAnimationSet() );
	if ( pAnimationSet )
	{
		*pAnimationSet = pFoundAnimSet;
	}
	if ( pReturnDagName )
	{
		*pReturnDagName = pDagName;
	}


	// Find the dag node, either in the animation set or 
	// in the scene if no animation set was specified.
	CDmeDag *pDagNode = NULL;
	if ( pFoundAnimSet )
	{
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pFoundAnimSet->FindControl( pDagName ) );
		if ( pTransformControl )
		{
			pDagNode = pTransformControl->GetDag();
		}
	}
	else
	{
		CDmeFilmClip *pShot = m_Context.Shot();
		if ( ( pDagNode == NULL ) && pShot )
		{
			CDmeDag *pScene = pShot->GetScene();
			if ( pScene )
			{
				pDagNode = pScene->FindChildByName_R( pDagName );
			}
		}
	}

	return pDagNode;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get a list of the dag nodes within the specified selection group. 
// Additionally get the selection groups to which each of the dag nodes belong.
//-------------------------------------------------------------------------------------------------
void GetDagsInControlGroup( CDmeAnimationSet *pAnimationSet, CDmeControlGroup *pParentControlGroup, CUtlVector< CDmeDag* > &dagSelectionList )
{
	if ( ( pParentControlGroup == NULL) || ( pAnimationSet == NULL ) )
		return;

	// Get a list of the control selection elements within the group
	CUtlVector< CDmElement * > controlList( 0, 32 );
	pParentControlGroup->GetControlsInGroup( controlList, true );

	int nControls = controlList.Count();
	for ( int iControl = 0; iControl < nControls; ++iControl )
	{
		CDmElement *pControl = controlList[ iControl ];				
		if ( pControl == NULL )
			continue;

		// If the control is a transform control add the associated dag node to the list
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );
		if ( pTransformControl )
		{
			CDmeTransform *pTransform = pTransformControl->GetTransform();
			if ( pTransform )
			{
				CDmeDag *pDagNode = pTransform->GetDag();
				if ( ( pDagNode ) && ( dagSelectionList.Find( pDagNode ) == dagSelectionList.InvalidIndex() ) )
				{
					// Add the dag node to the selection list and the corresponding 
					// selection group to the parallel group list.
					dagSelectionList.AddToTail( pDagNode );	
				}
			}
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add the controls and dag nodes within the specified selection group to the current
// selection set
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::Select( const char *pchPath, CSFMScriptContext::SelectMode_t mode ) const
{
	CUtlVector< CDmeDag* > dagSelectionList( 0, 32 );		 
	//CUtlVector< CDmeControlGroup* > dagGroupList( 0, 32 );

	// Separate the dag name from the path and find the animation set using the path
	char animSetPath[ MAX_PATH ];
	const char *pchName = SeparatePath( pchPath, animSetPath, sizeof( animSetPath ) );
	
	CDmeAnimationSet *pAnimationSet = NULL;
	bool selectAnimSet = false;

	// If there is only a name, check to if is an animation set
	if ( animSetPath[ 0 ] == 0 )
	{		
		pAnimationSet = FindAnimationSet( pchName );
		if ( pAnimationSet )
		{
			selectAnimSet = true;
		}
	}

	if ( !selectAnimSet )
	{
		pAnimationSet = FindAnimationSet( animSetPath, m_Context.ActiveAnimationSet() );
	}

	if ( pAnimationSet == NULL )
		return false;



	if ( selectAnimSet )
	{
		GetDagsInControlGroup( pAnimationSet, pAnimationSet->GetRootControlGroup(), dagSelectionList );
	}
	else
	{
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pAnimationSet->FindControl( pchName ) );
		if ( pTransformControl )
		{
			CDmeDag *pDag = pTransformControl->GetDag();
			dagSelectionList.AddToTail( pDag );
		}
		else
		{
			// If a dag node or animation set was not named directly, assume the name corresponds to a selection group.
			CDmeControlGroup *pControlGroup = pAnimationSet->FindControlGroup( pchName );
			GetDagsInControlGroup( pAnimationSet, pControlGroup, dagSelectionList );
		}
	}
	

	// Now add or remove the specified controls and dag nodes from the selection based on the mode.
	if ( dagSelectionList.Count() > 0 )
	{
		int nDagNodes = dagSelectionList.Count();
		for ( int iDag = 0; iDag < nDagNodes; ++iDag )
		{
			CDmeDag *pDag = dagSelectionList[ iDag ];
			m_Context.AddToSelection( pDag, mode );
		}	
		return true;
	}

	return false;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add All of the dag nodes and controls of the animation set to the current selection
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::SelectAnimSet( const char *pchAnimSetDagPath ) const
{
	CDmeAnimationSet *pAnimSet = FindAnimationSet( pchAnimSetDagPath, m_Context.ActiveAnimationSet() );

	if ( pAnimSet )
	{
		// Build a list of all of the dag nodes in the animation set
		CUtlVector< CDmeDag * > dagNodeList;
		pAnimSet->CollectDagNodes( dagNodeList );

		// Add all of the dag nodes from the animation set into the current selection
		m_Context.AddListSelection( dagNodeList );

		return true;
	}

	return false;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Make the primary selection dag node the parent of all other selected dag nodes
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::ParentDags( bool bMaintainWorldPos, bool bParentToWorld, ReParentLogMode_t logMode ) const
{
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();
	int nChildren = ( bParentToWorld ? selection.Count() : ( selection.Count() - 1 ) );
	
	// If there are no children, there is nothing to do.
	if ( nChildren < 1 )
		return false;

	// If parenting to the world, the parent is NULL. Otherwise get the last dag node in the 
	// selection, which is to become the parent of all of the other nodes in the selection. 
	CDmeDag *pParentDag = NULL;
	CDmeAnimationSet *pParentAnimSet = NULL;
	if ( bParentToWorld == false )
	{
		pParentDag = selection[ nChildren ];
		pParentAnimSet = FindAnimationSetForDag( pParentDag );
	}

	// Iterate through all other nodes in the current selection and make each node a child
	// of the parent dag and fix up the transform logs of the child dag accordingly.
	for ( int iChild = 0; iChild < nChildren; ++iChild )
	{
		CDmeDag *pChild = selection[ iChild ];
		if ( pChild == NULL )
			continue;

		CDmeAnimationSet *pAnimSet = FindAnimationSetForDag( pChild );

		if ( ( pParentDag == NULL ) || ( pAnimSet == pParentAnimSet ) )
		{
			CDmAnimUtils::ReParentDagNode( pChild, pParentDag, bMaintainWorldPos, logMode );
		}
	}

	return true;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create a rig handle with the specified name, add it to the active rig if any.
//-------------------------------------------------------------------------------------------------
CDmeRigHandle *CSFMScriptMgr::CreateRigHandle( char const *pchAnimSetDagPath, char const *pchRigSubGroup, const Vector &position, const Quaternion &orientation, bool bPositionControl, bool bRotationControl ) const
{
	char animSetPath[ MAX_PATH ];
	const char *pchHandleName = SeparatePath( pchAnimSetDagPath, animSetPath, sizeof( animSetPath ) );

	CDmeAnimationSet *pAnimSet = FindAnimationSet( animSetPath, m_Context.ActiveAnimationSet() );
	if ( pAnimSet == NULL )
		return NULL;
	
	CSFMAnimSetScriptContext *pAnimSetContext = m_Context.FindAnimationSetContext( pAnimSet );
	if ( pAnimSetContext == NULL )
		return NULL;

	CDmeRigHandle *pHandle = CSFMRigUtils::CreateRigHandle( pchHandleName, position, orientation, m_Context.Shot() );
	if ( pHandle  )
	{
		CDmeRig *pRig = m_Context.CurrentRig();

		if ( bPositionControl || bRotationControl )
		{
			pAnimSetContext->AddDagNode( pHandle, pRig, pchRigSubGroup, bPositionControl, bRotationControl );
		}

		// Add the rig handle to the currently active rig, placing it in the 
		// rig's list of elements as well as making it a child of the rig.
		if ( pRig )
		{
			pRig->AddElement( pHandle, pAnimSet );

			CDmeDag *pOldParent = pHandle->GetParent();
			if ( pOldParent )
			{				
				pOldParent->RemoveChild( pHandle );
			}
			pRig->AddChild( pHandle );
		}
	}

	return pHandle;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create a dag and associated control for the specified attachment position.
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMScriptMgr::CreateAttachmentHandle( const char *pchAttachmentName ) const
{
	CDmeAnimationSet *pAnimSet = m_Context.ActiveAnimationSet();
	CSFMAnimSetScriptContext *pAnimSetContext = m_Context.FindAnimationSetContext( pAnimSet );
	if ( pAnimSetContext == NULL )
		return NULL;

	CDmeGameModel *pModel = pAnimSetContext->GetGameModel();
	if ( pModel == NULL )
		return NULL;

	// Create a dag node at the position of the specified attachment
	// point and make it a child of the bone to which the attachment belongs
	CDmeDag *pAttachmentDag = pModel->CreateDagForAttachment( pchAttachmentName );
	
	
	if ( pAttachmentDag != NULL )
	{
		// Create a position transform control for the new dag
		CDmeRig *pRig = m_Context.CurrentRig();
		pAnimSetContext->AddDagNode( pAttachmentDag, pRig, NULL, true, false );

		// Add the new dag node to the list of nodes owned by the rig
		if ( pRig )
		{
			pRig->AddElement( pAttachmentDag, pAnimSet );
		}
	}

	return pAttachmentDag;
}



//-------------------------------------------------------------------------------------------------
// Create a dag node and add controls for it to the specified animation set
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMScriptMgr::CreateDag( const char *pName, const Vector &pos, const Quaternion &orient, CDmeAnimationSet *pAnimSet, CDmeDag *pParent ) const
{
	if ( pAnimSet == NULL )
	{
		pAnimSet = m_Context.ActiveAnimationSet();
	}

	if ( pAnimSet == NULL )
		return NULL;

	bool bLocalAnimSetContext = false;
	CSFMAnimSetScriptContext *pAnimSetContext = m_Context.FindAnimationSetContext( pAnimSet );

	if ( pAnimSetContext == NULL )
	{
		bLocalAnimSetContext = true;
		pAnimSetContext = new CSFMAnimSetScriptContext( pAnimSet, m_Context.Shot(), m_Context.Movie(), m_Context.CurrentTime(), m_Context.ChannelMode() );
	}

	CDmeDag *pDag = CDmAnimUtils::CreateDag( pName, pos, orient, pParent );
	pAnimSetContext->AddDagNode( pDag, m_Context.CurrentRig() );
	
	if ( bLocalAnimSetContext )
	{
		delete pAnimSetContext;
		pAnimSetContext = NULL;
	}

	return pDag;
}


//-------------------------------------------------------------------------------------------------
// Construct a name for constraint on the specified dag 
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::ConstructNameForConstraint( EConstraintType constraintType, CDmeDag *pDag, const char *pchConstraintName, CFmtStr &name ) const
{
	// If a name was not provided construct one from the constraint 
	// type and the name of the slave the constraint will target.
	if ( pchConstraintName != NULL && pchConstraintName[ 0 ] )
	{
		name.sprintf( "%s", pchConstraintName );
	}
	else
	{
		// Find the animation set the dag belongs to, if the dag node cannot be identified
		// as belonging to a specific animation set just the the active animation set.
		CDmeAnimationSet *pAnimSet = FindAnimationSetForDag( pDag );
		if ( pAnimSet == NULL )
		{	
			pAnimSet = m_Context.ActiveAnimationSet();
		}
		
		const char *pName = pDag->GetName();
		if ( pAnimSet )
		{
			CDmeTransformControl *pTransformControl = pDag->FindTransformControl();
			if ( pTransformControl )
			{
				pName = pTransformControl->GetName();
			}
		}
		
		name.sprintf( "%s_%s", CDmeRigBaseConstraintOperator::ConstraintTypeName( constraintType ), pName );
	}
}


//-------------------------------------------------------------------------------------------------
// Perform processing which is done on all newly created constraints
//-------------------------------------------------------------------------------------------------
CDmeConstraintTarget *CSFMScriptMgr::ProcessNewConstraint( CDmeDag *pSlaveDag, CDmeRigBaseConstraintOperator* pConstraint, const char *pchRigSubGroup, bool bCreateControls ) const
{
	CDmeConstraintTarget* pConstraintTarget = NULL;

	if ( pConstraint )
	{		
		// Find the animation set the dag belongs to, if the dag node cannot be identified
		// as belonging to a specific animation set just the the active animation set.
		CDmeAnimationSet *pAnimSet = FindAnimationSetForDag( pSlaveDag );
		if ( pAnimSet == NULL )
		{	
			pAnimSet = m_Context.ActiveAnimationSet();
		}
		Assert( pAnimSet );

		CSFMAnimSetScriptContext *pAnimSetContext = m_Context.FindAnimationSetContext( pAnimSet );
		if ( pAnimSetContext && bCreateControls )
		{
			pAnimSetContext->AddConstraint( pConstraint, m_Context.CurrentRig(), pchRigSubGroup );
		}

		// Add the constraint to the list of operators of the animation set
		// or to the shot if there is not an active animation set.
		if ( pAnimSet )
		{
			pAnimSet->AddOperator( pConstraint );
		}
		else if ( m_Context.Shot() )
		{
			m_Context.Shot()->AddOperator( pConstraint );
		}

		// Add the constraint to the currently active rig
		m_Context.AddElementToRig( pConstraint, pAnimSet );

		const CDmaElementArray< CDmeConstraintTarget > &constraintTargets = pConstraint->GetTargets();
		if ( constraintTargets.Count() > 0 )
		{
			pConstraintTarget = constraintTargets.Element( 0 );
		}
	}
	
	return pConstraintTarget;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create a constraint of the specified type using the current selection.
//-------------------------------------------------------------------------------------------------
CDmeConstraintTarget *CSFMScriptMgr::CreateConstraint( char const *pchConstraintName, char const *pchRigSubGroup, int constraintType, bool bPreserveOffset, float weight, bool bCreateControls, bool bOperate ) const
{
	EConstraintType type = static_cast< EConstraintType >( constraintType );

	// Make sure there is an appropriate selection
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();
	int nSelected = selection.Count();
	CDmeDag *pPrimarySelection = m_Context.PrimaryDagSelection();
	if ( ( pPrimarySelection == NULL ) || ( nSelected < 2 ) )
	{
		return NULL;
	}

	// Use the provided name for the constraint or construct one if not specified.
	CFmtStr name;
	ConstructNameForConstraint( type, pPrimarySelection, pchConstraintName, name );

	// Create the constraint using the current selection. A copy of the the selection
	// list is made so that the last dag can be removed and passed in as the target.
	CUtlVector< CDmeDag* > targetList;
	targetList = selection;
	targetList.RemoveMultipleFromTail( 1 );
	CDmeRigBaseConstraintOperator *pConstraint = CDmAnimUtils::CreateConstraint( name, type, pPrimarySelection, targetList, bPreserveOffset, weight, true );

	return ProcessNewConstraint( pPrimarySelection, pConstraint, pchRigSubGroup, bCreateControls );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create an aim constraint using the current selection.
//-------------------------------------------------------------------------------------------------
CDmeConstraintTarget* CSFMScriptMgr::CreateAimConstraint( char const *pchConstraintName, char const *pchRigSubGroup, bool bPreserveOffset, float weight, bool bCreateControls, const Vector &upVector, TransformSpace_t upSpace, const CDmeDag *pRefDag ) const
{	
	// Make sure there is an appropriate selection
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();
	int nSelected = selection.Count();
	CDmeDag *pPrimarySelection = m_Context.PrimaryDagSelection();
	if ( ( pPrimarySelection == NULL ) || ( nSelected < 2 ) )
	{
		return NULL;
	}

	// Use the provided name for the constraint or construct one if not specified.
	CFmtStr name;
	ConstructNameForConstraint( CT_AIM, pPrimarySelection, pchConstraintName, name );

	// Create the constraint using the current selection. A copy of the the selection
	// list is made so that the last dag can be removed and passed in as the target.
	CUtlVector< CDmeDag* > targetList;
	targetList = selection;
	targetList.RemoveMultipleFromTail( 1 );
	CDmeRigBaseConstraintOperator *pConstraint = CDmAnimUtils::CreateAimConstraint( name, pPrimarySelection, targetList, bPreserveOffset, weight, upVector, upSpace, pRefDag );

	return ProcessNewConstraint( pPrimarySelection, pConstraint, pchRigSubGroup, bCreateControls );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create an IK constraint using he current selection
//-------------------------------------------------------------------------------------------------
CDmeConstraintTarget *CSFMScriptMgr::CreateIKConstraint( char const *pchConstraintName, char const *pchRigSubGroup, bool bPreserveOffset, bool bCreateControls, const Vector &poleVector, CDmeDag *pPoleVectorTarget ) const
{
	// Make sure there is an appropriate selection
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();
	int nSelected = selection.Count();
	
	// There must be three nodes selected for an ik constraint
	if ( nSelected < 3 )
		return NULL;

	// All of the selection nodes must be valid
	CDmeDag *pTargetDag    = selection[ 0 ];
	CDmeDag *pChainRootDag = selection[ 1 ];
	CDmeDag *pChainEndDag  = selection[ 2 ];
	if ( pTargetDag == NULL || pChainRootDag == NULL || pChainEndDag == NULL )
		return NULL;

	// Use the provided name for the constraint or construct one if not specified.
	CFmtStr name;
	ConstructNameForConstraint( CT_IK, pTargetDag, pchConstraintName, name );

	// Create the constraint using the current selection. A copy of the the selection
	// list is made so that the last dag can be removed and passed in as the target.
	CDmeRigBaseConstraintOperator *pConstraint = CDmAnimUtils::CreateIKConstraint( name, pChainRootDag, pChainEndDag, pTargetDag, bPreserveOffset, poleVector, pPoleVectorTarget );

	return ProcessNewConstraint( pTargetDag, pConstraint, pchRigSubGroup, bCreateControls );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Remove all constraints from the currently selected dag nodes.
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::RemoveConstraints() const
{
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();

	int nSelected = selection.Count();
	for ( int i = 0; i < nSelected; ++i )
	{
		CDmeDag *pDag = selection[ i ];
		CDmeRigBaseConstraintOperator::RemoveConstraintsFromDag( pDag );		
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Generate position and orientation logs for the currently selected dag nodes. If a 
// parent is specified the samples will be generated in the space of that node, otherwise the 
// samples will be generated in the space of the parent of each node, unless bWorld is true in 
// which case samples for all dags will be generated in world space.
//-------------------------------------------------------------------------------------------------
bool CSFMScriptMgr::GenerateLogSamples( CDmeDag *pParent, bool bPosition, bool bOrientation, bool bWorld ) const
{
	const CUtlVector< CDmeDag * > &selection = m_Context.Selection();
	int nSelected = selection.Count();

	if ( nSelected == 0 )
		return false;
	
	// Make sure there are dag nodes to generate samples for.
	if ( nSelected < 1 )
	{
		Msg( "No dag nodes selected for sample generation. \n" );
		return false;
	}

	// Make sure at least one component is selected
	if ( !bPosition && !bOrientation )
	{
		Msg( "Neither position nor rotation is selected for sample generation, nothing will be done.\n" );
		return false;
	}

	// If the world space is specified clear out the parent
	if ( bWorld )
	{
		pParent = NULL;
	}

	// Iterate through the selected dag nodes and generate the logs for 
	// the position and orientation of the transform of each dag node.
	for ( int i = 0; i < nSelected; ++i )
	{
		CDmeDag *pDag = selection[ i ];
		if ( pDag )
		{
			if ( ( bWorld == false ) && ( pParent == NULL ) )
			{
				pParent = pDag->GetParent();
			}
			CDmAnimUtils::GenerateLogSamples( pDag, pParent, bPosition, bOrientation, &m_Context.TimeSelection() );
		}
	}

	return true;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the averaged position of the selected dag nodes
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::GetDagPosition( Vector &position, TransformSpace_t space, const CDmeDag *pReferenceSpaceDag ) const
{
	// Get a list of the currently selected dag nodes
	const CUtlVector< CDmeDag* > &selection = m_Context.Selection();

	// Calculate the average position of the selected dag nodes in the specified space
	Quaternion orientation = quat_identity;
	CDmAnimUtils::GetDagPositionOrienation( position, orientation, selection, space, pReferenceSpaceDag );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the average orientation of the selected dag nodes
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::GetDagRotation( Vector &rotation, TransformSpace_t space, const CDmeDag *pReferenceSpaceDag ) const
{
	// Get a list of the currently selected dag nodes
	const CUtlVector< CDmeDag* > &selection = m_Context.Selection();

	// Calculate the average position of the selected dag nodes in the specified space
	Vector position = vec3_origin;
	Quaternion orientation = quat_identity;
	CDmAnimUtils::GetDagPositionOrienation( position, orientation, selection, space, pReferenceSpaceDag );

	// Convert the quaternion to Euler rotation  
	RadianEuler eulerRotation( orientation );
	rotation.x =  RAD2DEG( eulerRotation.x );
	rotation.y =  RAD2DEG( eulerRotation.y );
	rotation.z =  RAD2DEG( eulerRotation.z );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the current position and rotation as the default for the transforms of the selected
// dag nodes.
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::SetDagTransformDefaults( bool bPosition, bool bOrientation ) const
{
	// Get a list of the currently selected dag nodes
	const CUtlVector< CDmeDag* > &selection = m_Context.Selection();

	// Copy the current position and rotation to the default 
	// position and rotation values for the selected nodes.
	CDmAnimUtils::SetDagTransformDefaults( selection, bPosition, bOrientation );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Move the selected dag nodes to the specified position or by specified amount
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::MoveDags( const Vector &offset, TransformSpace_t space, bool bRelative, bool bOffsetMode, CDmeDag *pReferenceDag )
{
	// Get a list of the currently selected dag nodes within the animation set
	const CUtlVector< CDmeDag* > &selection = m_Context.Selection();

	// Move the selected dag nodes in the specified space
	CDmAnimUtils::MoveDagNodes( offset, selection, bRelative, space, pReferenceDag );

	// Apply the results to the channels of the selected dag nodes
	DmeLog_TimeSelection_t timeSelection = m_Context.TimeSelection();
	if ( bOffsetMode )
	{
		timeSelection.m_TransformWriteMode = TRANSFORM_WRITE_MODE_OFFSET;
		timeSelection.SetRecordingMode( RECORD_ATTRIBUTESLIDER );
	}
	CDmAnimUtils::OperateDagChannels( selection, m_Context.ChannelMode(), timeSelection, m_Context.Shot(), m_Context.Movie() );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Rotate the selected dag nodes to the specified position or by specified amount
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::RotateDags( const Vector &rotation, TransformSpace_t space, bool bRelative, bool bOffsetMode, CDmeDag *pReferenceDag )
{
	// Get a list of the currently selected dag nodes within the animation set
	const CUtlVector< CDmeDag* > &selection = m_Context.Selection();
	
	// Rotate the selected dag nodes in the specified space	
	CDmAnimUtils::RotateDagNodes( rotation, selection, bRelative, space, pReferenceDag );

	// Apply the results to the channels of the selected dag nodes
	DmeLog_TimeSelection_t timeSelection = m_Context.TimeSelection();
	if ( bOffsetMode )
	{
		timeSelection.m_TransformWriteMode = TRANSFORM_WRITE_MODE_OFFSET;
		timeSelection.SetRecordingMode( RECORD_ATTRIBUTESLIDER );
	}
	CDmAnimUtils::OperateDagChannels( selection, m_Context.ChannelMode(), m_Context.TimeSelection(), m_Context.Shot(), m_Context.Movie() );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the currently selected dag nodes to their reference pose position.
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::SetReferencePose() const
{
	int nAnimSets = m_Context.NumAnimationSets();
	for ( int iAnimSet = 0; iAnimSet < nAnimSets; ++iAnimSet )
	{
		CSFMAnimSetScriptContext *pAnimSetContext = m_Context.GetAnimSetContext( iAnimSet );
		if ( pAnimSetContext == NULL )
			continue;

		CDmeAnimationSet *pAnimSet = pAnimSetContext->GetAnimationSet();
		if ( pAnimSet == NULL )
			continue;

		CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
		if ( pGameModel == NULL )
			continue;
		
		// Set all of the controls of the selected dag nodes to the reference pose position.
		CDmAnimUtils::SetReferencePose( pGameModel, m_Context.Selection() );

		// Apply the results to the channels of the selected dag nodes
		CDmAnimUtils::OperateDagChannels( m_Context.Selection(), m_Context.ChannelMode(), m_Context.TimeSelection(), m_Context.Shot(), m_Context.Movie() );
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Clear the error message buffer
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::ClearErrorMessage()
{
	m_ErrorBuffer = "";
}


//-------------------------------------------------------------------------------------------------
// Purpose: Append the provided string to the current error message
//-------------------------------------------------------------------------------------------------
void CSFMScriptMgr::AppendErrorMessage( const char *errorString )
{
	m_ErrorBuffer += errorString;
}

//-------------------------------------------------------------------------------------------------
// Purpose: Get the current error message string
//-------------------------------------------------------------------------------------------------
const char *CSFMScriptMgr::GetErrorMessage() const
{
	return m_ErrorBuffer.Get();
}

