//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "AnimationSetEditorController.h"
#include "AnimationSetEditor.h"
#include "MovieMaker.h"
#include "MovieDoc.h"
#include "viewportarea.h"
#include "toolviewportpage.h"
#include "sfmobjects/sfmscriptmgr.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmeanimationlist.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmemodel.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmetimeselection.h"
#include "dmeutils/dmanimutils.h"
#include "dme_controls/dmepicker.h"
#include "vgui_controls/MessageBox.h"
#include "vgui_controls/perforcefilelistframe.h"
#include "tier2/fileutils.h"

#include <windows.h> // for GetLocalTime, GetUserName, GetComputerName
#undef PostMessage
#undef SendMessage
#undef PropertySheet
#undef MessageBox
#undef ShellExecute
#undef GetCurrentTime

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CAnimationSetControl::CAnimationSetControl()
	: CBaseAnimationSetControl(),
	m_RecordingState( AS_PREVIEW ),
	m_PreviousRecordingState( AS_PREVIEW ),
	m_bRequestedRebuildHierarchy( false )
{
}

void CAnimationSetControl::ChangeAnimationSetClip( CDmeFilmClip *pFilmClip )
{
	m_bRequestedRebuildHierarchy = true;

	RebuildControlList( m_FullControlList, pFilmClip );

	CBaseAnimationSetControl::ChangeAnimationSetClip( pFilmClip );

	ComputeContextsAncestorBeingManipulated();
}

void CAnimationSetControl::OnControlsAddedOrRemoved()
{
	m_bRequestedRebuildHierarchy = true;

	RemoveNullControls( m_FullControlList );
	AddMissingControls( m_FullControlList, m_hFilmClip );

	CBaseAnimationSetControl::OnControlsAddedOrRemoved();

	ComputeContextsAncestorBeingManipulated();
}

SelectionInfo_t *CAnimationSetControl::FindSelectionInfoForControl( const CDmElement *pControl )
{
	return ::FindSelectionInfoForControl( m_FullControlList, pControl );
}

void CAnimationSetControl::OnSliderRangeRemapped()
{
	g_pMovieMaker->CompleteModificationLayer();
}

void CAnimationSetControl::FireControlSelectionChangedListeners()
{
	UpdateTransforms( false, false );

	ComputeContextsAncestorBeingManipulated();

	CBaseAnimationSetControl::FireControlSelectionChangedListeners();
}

void CAnimationSetControl::FireRebuildControlHierarchyListeners()
{
	ComputeContextsAncestorBeingManipulated();

	CBaseAnimationSetControl::FireRebuildControlHierarchyListeners();
}

CUtlLinkedList< LogPreview_t* >& CAnimationSetControl::GetSelectedControlList()
{
	return *( CUtlLinkedList< LogPreview_t* >* )&m_SelectionHistory; // TODO - refactor CBaseAnimationSetControl to be templatized on the SelectionInfo_t type to avoid these ugly casts
}

CUtlVector< LogPreview_t* >& CAnimationSetControl::GetFullControlList()
{
	return m_FullControlList;
}

int CAnimationSetControl::BuildVisibleChannelList( CUtlVector< CDmeChannel* > &channels, CDmeAnimationSet *pAnimSet )
{
	CUtlLinkedList< LogPreview_t* > &selection = GetSelectedControlList();
	for ( int i = selection.Head(); i != selection.InvalidIndex(); i = selection.Next( i ) )
	{
		LogPreview_t *pControl = selection[ i ];
		if ( pControl->m_hAnimSet.Get() != pAnimSet )
			continue;

		for ( int j = 0; j < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++j )
		{
			CDmeChannel *pChannel = pControl->GetSelectedChannel( j );
			if ( !pChannel )
				continue;

			channels.AddToTail( pChannel );
		}
	}
	return channels.Count();
}

int CAnimationSetControl::BuildFullChannelList( CUtlVector< CDmeChannel* > &channels, CDmeAnimationSet *pAnimSet )
{
	GetControlChannelsForAnimSet( pAnimSet, channels );
	return channels.Count();
}

void CAnimationSetControl::PerformRecomputePreview()
{
	if ( !m_bRequestedRebuildHierarchy )
		return;

	if ( GetAnimationSetClip() )
	{
		FireRebuildControlHierarchyListeners();
	}

	m_bRequestedRebuildHierarchy = false;
}

// Selects an animation to import
void CAnimationSetControl::SelectImportAnimation( CDmeAnimationList *pAnimationList, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFileName /*= NULL*/ )
{
	KeyValues *pContextKeyValues = new KeyValues( "context" );
	SetElementKeyValue( pContextKeyValues, "animationList", pAnimationList );
	pContextKeyValues->SetInt( "visibleOnly", bVisibleOnly );
	pContextKeyValues->SetString( "filename", pFileName );
	SetElementKeyValue( pContextKeyValues, "animset", pAnimSet );

	int nCount = pAnimationList->GetAnimationCount();
	CUtlVector< DmePickerInfo_t > choices( 0, nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeChannelsClip *pAnimation = pAnimationList->GetAnimation( i );
		if ( !pAnimation )
			continue;

		int j = choices.AddToTail();
		DmePickerInfo_t& info = choices[j];
		info.m_hElement = pAnimation->GetHandle();
		info.m_pChoiceString = pAnimation->GetName();
	}

	CDmePickerFrame *pAnimationPicker = new CDmePickerFrame( m_pEditor, "Select Animation To Import" );
	pAnimationPicker->DoModal( choices, pContextKeyValues );
}

void FormatChannelTargetString( char *pMsg, int nMsgLen, CDmeChannel *pChannel )
{
	CDmElement *pToElement = pChannel->GetToElement();
	if ( !pToElement )
	{
		V_snprintf( pMsg, nMsgLen, "channel '%s' invalid", pChannel->GetName() );
	}
	else
	{
		V_snprintf( pMsg, nMsgLen, "'%s' : '%s'", pToElement->GetName(), pChannel->GetValueString( "toAttribute" ) );
	}
}


// Imports a specific channels clip into the animation set
void CAnimationSetControl::ImportAnimations( CDmeChannelsClip *pChannelsClip, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFilename /*= NULL*/ )
{
	CUndoScopeGuard guard( "Import Animation" );

	if ( pFilename )
	{
		pAnimSet->SetValue( "lastImportedFilename", pFilename );
	}

	CUtlVector< CDmeChannel* > channels;
	int nChannels = bVisibleOnly ? BuildVisibleChannelList( channels, pAnimSet ) : BuildFullChannelList( channels, pAnimSet );
	for ( int i = 0; i < nChannels; ++i )
	{
		ImportChannel( channels[ i ], pChannelsClip );
	}
}

void CAnimationSetControl::ShowImportAnimationConfirmationDialog( CDmeChannelsClip *pChannelsClip, bool bVisibleOnly, CDmeAnimationSet *pAnimSet, const char *pFilename /*= NULL*/ )
{
	COperationFileListFrame *pStatusFrame = new COperationFileListFrame( m_pEditor, "Import the Following Channels?", "Target Control", false );
	pStatusFrame->SetCloseButtonVisible( false );
	pStatusFrame->SetOperationColumnHeaderText( "Source Channel" );

	int nSrcCount = pChannelsClip->m_Channels.Count();
	CDmeChannel** ppFoundChannels = (CDmeChannel**)_alloca( nSrcCount * sizeof(CDmeChannel*) );
	int nFoundCount = 0;

	CUtlVector< CDmeChannel* > channels;
	int nChannels = bVisibleOnly ? BuildVisibleChannelList( channels, pAnimSet ) : BuildFullChannelList( channels, pAnimSet );
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = channels[ i ];
		if ( !pChannel || pChannel->GetToElement() == NULL )
			continue;

		char pChannelInfo[512];
		FormatChannelTargetString( pChannelInfo, sizeof( pChannelInfo ), pChannel );

		CDmeChannel *pImportChannel = FindImportChannel( pChannel, pChannelsClip );
		if ( !pImportChannel )
		{
			pStatusFrame->AddOperation( "No source channel", pChannelInfo, Color( 255, 0, 0, 255 ) ); 
			continue;
		}

		ppFoundChannels[nFoundCount++] = pImportChannel;

		char pImportInfo[512];
		FormatChannelTargetString( pImportInfo, sizeof( pImportInfo ), pImportChannel );
		pStatusFrame->AddOperation( pImportInfo, pChannelInfo, Color( 0, 255, 0, 255 ) );
	}

	for ( int i = 0; i < nSrcCount; ++i )
	{
		CDmeChannel *pMissingChannel  = pChannelsClip->m_Channels[i];
		if ( !pMissingChannel )
			continue;

		int j;
		for ( j = 0; j < nFoundCount; ++j )
		{
			if ( ppFoundChannels[j] == pMissingChannel )
				break;
		}

		if ( j != nFoundCount )
			continue;

		char pImportInfo[512];
		FormatChannelTargetString( pImportInfo, sizeof( pImportInfo ), pMissingChannel );
		pStatusFrame->AddOperation( pImportInfo, "No destination control", Color( 255, 255, 0, 255 ) );
	}

	KeyValues *pContext = new KeyValues( "context" );
	SetElementKeyValue( pContext, "channelsClip", pChannelsClip );
	SetElementKeyValue( pContext, "animset", pAnimSet );
	pContext->SetInt( "visibleOnly", bVisibleOnly );
	if ( pFilename )
	{
		pContext->SetString( "filename", pFilename );
	}
	pStatusFrame->DoModal( pContext, "ImportConfirmed" );
}

void RenameDagsAndTransforms_R( CDmeDag *pDag )
{
	const char *pName = pDag->GetName();
	const char *pParen = strrchr( pName, '(' );
	const char *pParen2 = pParen ? strchr( pParen, ')' ) : NULL;
	if ( pParen2 )
	{
		++pParen; --pParen2; // remove parens
		char temp[ 256 ];
		int nLen = MIN( sizeof( temp ), pParen2 - pParen + 1 );
		V_memcpy( temp, pParen, nLen );
		temp[ nLen ] = 0;
		pDag->SetName( temp );
		pDag->GetTransform()->SetName( temp );
	}

	int nChildren = pDag->GetChildCount();
	for ( int i = 0; i < nChildren; ++i )
	{
		CDmeDag *pChild = pDag->GetChild( i );
		if ( !pChild )
			continue;

		RenameDagsAndTransforms_R( pChild );
	}
}

void CAnimationSetControl::OnExportAnimation_FileSelected( KeyValues *kv )
{
	CDisableUndoScopeGuard guard;

	KeyValues *pContextKeyValues = kv->FindKey( "ExportAnimation" );
	if ( !pContextKeyValues )
	{
		Assert( 0 );
		return;
	}

	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pContextKeyValues, "animset" );
	if ( !pAnimSet )
		return;

	const char *pFileName = kv->GetString( "fullpath", NULL );
	if ( !pFileName )
		return;

	bool bVisibleOnly = pContextKeyValues->GetBool( "visibleOnly" );

	CUtlVector< CDmeChannel* > channels;
	int nChannels = bVisibleOnly ? BuildVisibleChannelList( channels, pAnimSet ) : BuildFullChannelList( channels, pAnimSet );
	if ( nChannels == 0 )
	{
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( "Error Exporting Animations\n", 
			bVisibleOnly ? "Cannot export because there are no visible controls!\n" : "Cannot export because there are no controls in selected animationset!\n",
			m_pEditor->GetParent() );
		pMessageBox->DoModal();
		return;
	}

	ExportAnimation( pFileName, pAnimSet->GetName(), channels, pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" ) );
}

void CAnimationSetControl::ExportAnimation( const char *pFileName, const char *pAnimName, const CUtlVector< CDmeChannel* > &channels, CDmeGameModel *pGameModel )
{
	CUtlVector< CDmElement* > copyFrom, copyTo;

	bool bSingleRoot = false;
	if ( pGameModel )
	{
		bSingleRoot = true;
		copyFrom.AddToTail( pGameModel );

		int nChildren = pGameModel->GetChildCount();
		for ( int i = 0; i < nChildren; ++i )
		{
			CDmeDag *pChild = pGameModel->GetChild( i );
			if ( !pChild )
				continue;

			copyFrom.AddToTail( pChild );
		}
	}
	int nCopiedDags = copyFrom.Count();

	int nChannels = channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = channels[ i ];
		if ( !pChannel )
			continue;

		if ( !pChannel->GetToElement() )
			continue;

		copyFrom.AddToTail( pChannel );
	}

	if ( copyFrom.Count() == 0 )
	{
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( "Error Exporting Animations\n", 
			"Cannot export because there are no controls selected!\n", m_pEditor->GetParent() );
		pMessageBox->DoModal();
		return;
	}

	CopyElements( copyFrom, copyTo, TD_ALL );

	CDmElement *pRoot = CreateElement< CDmElement >( "root", DMFILEID_INVALID );

	SYSTEMTIME systime;
	GetLocalTime( &systime );

	char username[ 256 ];
	DWORD len = sizeof( username );
	GetUserName( username, &len );

	char computername[ 256 ];
	len = sizeof( computername );
	GetComputerName( computername, &len );

	CDmElement *pExportTags = CreateElement< CDmElement >( "sfm_exportTags", DMFILEID_INVALID );
	pExportTags	->SetValue( "date", CFmtStr( "%04d/%02d/%02d", systime.wYear, systime.wMonth, systime.wDay ).Access() );
	pExportTags	->SetValue( "time", CFmtStr( "%02d:%02d:%02d", systime.wHour, systime.wMinute, systime.wSecond ).Access() );
	pExportTags	->SetValue( "user", username );
	pExportTags	->SetValue( "machine", computername );
	pExportTags	->SetValue( "os", "" );
	pExportTags	->SetValue( "cpu", "" );
	pExportTags	->SetValue( "gfx", "" );
	//	pExportTags	->SetValue( "mayaMode", "gui" ); // change this to "mode" for both sfm & maya, for when we can export from sfm via commandline script?
	pExportTags	->SetValue( "app", "sfm" );
	pExportTags	->SetValue( "appVersion", "" ); // TODO - query p4?
	//	pExportTags	->SetValue( "cmdLine", "" ); // TODO - once we can export from sfm via commandline script
	pRoot->SetValue( "sfm_exportTags", pExportTags );

	// TODO - makefile?

	CDmeModel *pModel = CreateElement< CDmeModel >( pAnimName, DMFILEID_INVALID );
	pRoot->SetValue( "skeleton", pModel );

	CDmeAnimationList *pAnimationList = CreateElement< CDmeAnimationList >( pAnimName, DMFILEID_INVALID );
	CDmeChannelsClip *pChannelsClip = CreateElement< CDmeChannelsClip >( pAnimName, DMFILEID_INVALID );
	pAnimationList->AddAnimation( pChannelsClip );
	pRoot->SetValue( "animationList", pAnimationList );

	int ci = 0;
	if ( bSingleRoot )
	{
		CDmElement *pElement = copyTo[ ci++ ];
		CDmeDag *pDagRoot = CastElement< CDmeDag >( pElement );
		Assert( pDagRoot );
		if ( pDagRoot && pDagRoot->GetTransform() )
		{
			pDagRoot->SetFileId( DMFILEID_INVALID, TD_DEEP );
			pModel->SetValue( "transform", pDagRoot->GetTransform() );
		}
	}

	while ( ci < nCopiedDags )
	{
		CDmElement *pElement = copyTo[ ci++ ];
		CDmeDag *pChild = CastElement< CDmeDag >( pElement );
		Assert( pChild );
		if ( !pChild )
			continue;

		pChild->SetFileId( DMFILEID_INVALID, TD_DEEP );

		RenameDagsAndTransforms_R( pChild );

		pModel->AddChild( pChild );

		// TODO - populate model's jointTransforms? (this would happen automatically if pChild was a joint)
	}

	// TODO - baseStates?

	int nCopiedElements = copyTo.Count();
	while ( ci < nCopiedElements )
	{
		CDmeChannel *pChannel = CastElement< CDmeChannel >( copyTo[ ci++ ] );
		Assert( pChannel );
		if ( !pChannel )
			continue;

		pChannel->SetFileId( DMFILEID_INVALID, TD_DEEP );

		CDmElement *pToElement = pChannel->GetToElement();
		if ( CDmeTransform *pTransform = CastElement< CDmeTransform >( pToElement ) )
		{
			bool bTranslation = pChannel->GetToAttribute()->GetType() == AT_VECTOR3;
			char temp[ 256 ];
			V_snprintf( temp, sizeof( temp ), "%s_%s", pTransform->GetName(), bTranslation ? "p" : "o" );
			pChannel->SetName( temp );
		}

		TransformBoneChannel( pChannel, false );

		pChannelsClip->m_Channels.AddToTail( pChannel );
	}

	bool bSuccess = g_pDataModel->SaveToFile( pFileName, NULL, "binary", "model", pRoot );
	if ( !bSuccess )
	{
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( "Error Exporting Animations\n", 
			"Cannot write to selected file!\n", m_pEditor->GetParent() );
		pMessageBox->DoModal();
		return;
	}

	DestroyElement( pRoot, TD_DEEP );
}

void CAnimationSetControl::OnImportAnimation_FileSelected( KeyValues *kv )
{
	KeyValues *pContextKeyValues = kv->FindKey( "ImportAnimation" );
	if ( !pContextKeyValues )
	{
		Assert( 0 );
		return;
	}

	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pContextKeyValues, "animset" );
	if ( !pAnimSet )
		return;

	bool bVisibleOnly = pContextKeyValues->GetBool( "visibleOnly" );
	if ( bVisibleOnly )
	{
		CUtlVector< CDmeChannel* > channels;
		int nChannels = bVisibleOnly ? BuildVisibleChannelList( channels, pAnimSet ) : BuildFullChannelList( channels, pAnimSet );
		if ( nChannels == 0 )
		{
			vgui::MessageBox *pMessageBox = new vgui::MessageBox( "Error Importing Animations\n", 
				"Cannot import because there are no visible controls!\n", m_pEditor->GetParent() );
			pMessageBox->DoModal( );
			return;
		}
	}

	const char *pFileName = kv->GetString( "fullpath", NULL );
	if ( !pFileName )
		return;

	CDmElement *pRoot;
	CDisableUndoScopeGuard guard;
	DmFileId_t fileId = g_pDataModel->RestoreFromFile( pFileName, NULL, NULL, &pRoot, CR_FORCE_COPY );
	guard.Release();

	if ( fileId == DMFILEID_INVALID )
		return;

	CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pRoot );
	if ( pChannelsClip )
	{
		ShowImportAnimationConfirmationDialog( pChannelsClip, bVisibleOnly, pAnimSet, pFileName );
		return;
	}

	CDmeAnimationList* pAnimationList = CastElement< CDmeAnimationList >( pRoot );
	if ( !pAnimationList )
	{
		pAnimationList = pRoot->GetValueElement< CDmeAnimationList >( "animationList" );
	}

	if ( !pAnimationList || pAnimationList->GetAnimationCount() == 0 )
	{
		char pBuf[1024];
		Q_snprintf( pBuf, sizeof(pBuf), "File \"%s\" contains no animations!\n", pFileName ); 
		vgui::MessageBox *pMessageBox = new vgui::MessageBox( "Error Importing Animations\n", pBuf, m_pEditor->GetParent() );
		pMessageBox->DoModal( );

		CDisableUndoScopeGuard sg;
		g_pDataModel->RemoveFileId( pRoot->GetFileId() );
		sg.Release();
		return;
	}

	if ( pAnimationList->GetAnimationCount() == 1 )
	{
		ShowImportAnimationConfirmationDialog( pAnimationList->GetAnimation( 0 ), bVisibleOnly, pAnimSet, pFileName );
	}
	else
	{
		SelectImportAnimation( pAnimationList, bVisibleOnly, pAnimSet, pFileName );
	}
}

void CAnimationSetControl::GetSelectedAnimationSets( CUtlVector< CDmeAnimationSet* > &animationSetList ) const
{
	// Compile a list of all of the animation sets that currently have selected controls.
	for ( int iNode = m_SelectionHistory.Head(); iNode != m_SelectionHistory.InvalidIndex(); iNode = m_SelectionHistory.Next( iNode ) )
	{
		CDmeAnimationSet *pAnimationSet = m_SelectionHistory[ iNode ]->m_hAnimSet.Get();		
		if ( pAnimationSet )
		{
			if ( animationSetList.Find( pAnimationSet ) == animationSetList.InvalidIndex() )
			{
				animationSetList.AddToTail( pAnimationSet );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Get the list of standard script files that are available to run on 
// an animation set.
//-----------------------------------------------------------------------------
void CAnimationSetControl::GetAnimationSetScriptList( CUtlVector< CUtlString > &scriptList )
{	
	char scriptDirectory[ MAX_PATH ];
	GetModSubdirectory( "scripts\\sfm\\animset", scriptDirectory, sizeof(scriptDirectory) );
	AddFilesToList( scriptList, scriptDirectory, NULL, "py" );
}


//-----------------------------------------------------------------------------
// Get a list of script files available to run on the currently selected set of
// dag nodes. 
//-----------------------------------------------------------------------------
void CAnimationSetControl::GetDagScriptList( CUtlVector< CUtlString > &scriptList )
{	
	char scriptDirectory[ MAX_PATH ];

	// Determine how many transforms are currently selected
	CUtlVector< CDmeDag* > dagSelection;
	GetSelectedDagNodes( dagSelection );
	int nNumDagNodes = dagSelection.Count();

	// If there is more than one transform selected include the scripts from the multi-script directory
	if ( nNumDagNodes > 1 )
	{
		GetModSubdirectory( "scripts\\sfm\\dag\\multi", scriptDirectory, sizeof(scriptDirectory) );
		AddFilesToList( scriptList, scriptDirectory, NULL, "py" );
	}

	// Add the scripts from the directory specifying the exact number of dag nodes which must be selected
	if ( nNumDagNodes > 0 )
	{
		char exactMatchDirectory[ MAX_PATH ];
		V_snprintf( exactMatchDirectory, MAX_PATH, "scripts\\sfm\\dag\\exact\\count%i", nNumDagNodes );
		GetModSubdirectory( exactMatchDirectory, scriptDirectory, sizeof(scriptDirectory) );
		AddFilesToList( scriptList, scriptDirectory, NULL, "py" );
	}
}



void CAnimationSetControl::SetRecordingState( RecordingState_t state, bool /*updateSettings*/ )
{
	m_PreviousRecordingState = m_RecordingState;
	m_RecordingState = state;

	m_bRequestedRebuildHierarchy = true;
}

RecordingState_t CAnimationSetControl::GetRecordingState() const
{
	return m_RecordingState;
}


RecordingState_t CAnimationSetControl::GetPreviousRecordingState() const
{
	return m_PreviousRecordingState;
}


void CAnimationSetControl::OnLoadRigScript_FileSelected( KeyValues *kv )
{
	KeyValues *pContextKeyValues = kv->FindKey( "LoadRigScript" );
	if ( !pContextKeyValues )
	{
		Assert( 0 );
		return;
	}

	CDmeAnimationSet *pAnimSet = GetElementKeyValue< CDmeAnimationSet >( pContextKeyValues, "animset" );
	const char *pFileName = kv->GetString( "fullpath", NULL );

	RunScript( pFileName, pAnimSet );
}


//-----------------------------------------------------------------------------
// Purpose: Load the script from the specified file and run it.
//-----------------------------------------------------------------------------
bool CAnimationSetControl::RunScript( const char *pFileName, CDmeAnimationSet *pAnimSet )
{
	if ( !pFileName )
		return false;

	// Load the specified script file
	CUtlBuffer scriptBuffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
	if ( !g_pFullFileSystem->ReadFile( pFileName, "", scriptBuffer ) )
	{
		Warning( "Couldn't load python script file '%s'\n", pFileName );
		return false;
	}
	
	// Run the script from the buffer
	return RunScript( scriptBuffer, pAnimSet );
}

//-----------------------------------------------------------------------------
// Purpose: Run the script in the provided buffer with the specified animation
// set as that active animation set.
//-----------------------------------------------------------------------------
bool CAnimationSetControl::RunScript( const CUtlBuffer &scriptBuffer, CDmeAnimationSet *pAnimSet )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return false;

	CDmeClip *pMovie = pDoc->GetCurrentMovie();
	CDmeFilmClip *pShot = GetAnimationSetClip();
	if ( !pShot )
		return false;

	// Get the list of currently selected dag nodes to be passed on to the script
	CUtlVector< CDmeDag * > selectedDagNodes;
	GetSelectedDagNodes( selectedDagNodes );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Run script on animation set" );

	CUtlString errorMsg;
	CSFMScriptMgr::RunScript( scriptBuffer, CSFMScriptContext( pMovie, pShot, pDoc->GetTime(), pDoc->GetFrameRate(), pAnimSet, &selectedDagNodes, pDoc->GetSharedPresetGroupSettings() ), &errorMsg );
	if ( !errorMsg.IsEmpty() )
	{
		vgui::MessageBox *pMsgBox = new vgui::MessageBox( "Errors running script", errorMsg, m_pEditor );
		pMsgBox->DoModal();

		// If the script failed we don't want partial effects 
		// of the script to remain, so undo what was done.
		guard.Abort();

		return false;
	}

	// Make sure the control selection is valid, this also results in an update of channel operation mode
	FireRebuildControlHierarchyListeners();

	return true;
}


//-----------------------------------------------------------------------------
// Remove and any override parent on the specified dag
//-----------------------------------------------------------------------------
void CAnimationSetControl::SetOverrideParentOnDag( CDmeDag *pTargetDag, CDmeDag *pParentDag, bool bPosition, bool bRotation )
{
	CUndoScopeGuard guard( "Change dag lock state" );
	
	if ( pTargetDag == NULL )
		return;

	// Finish any currently active recording layer.
	if ( g_pChannelRecordingMgr )
	{
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->FinishModificationLayer();
	}

	CDmAnimUtils::SetOverrideParent( pTargetDag, pParentDag, bPosition, bRotation );

	// Perform the updates required to account for
	// the change in the hierarchy and log data
	FireRebuildControlHierarchyListeners();
	FireOverrideParentChangedListeners( pTargetDag );

}


//-----------------------------------------------------------------------------
// Toggle the override parent of the specified dag node. If the dag currently 
// has no override parent, set its override parent to the world (scene), or 
// if the dag has an override parent, disable the override parent.
//-----------------------------------------------------------------------------
void CAnimationSetControl::ToggleOverrideParentOnDag( CDmeDag *pTargetDag, bool bTogglePosition, bool bToggleRotation )
{
	CUndoScopeGuard guard( "Change dag lock state" );

	if ( pTargetDag == NULL )
		return;

	// Finish any currently active recording layer.
	if ( g_pChannelRecordingMgr )
	{
		g_pMovieMaker->PreModificationLayerFinished();
		g_pChannelRecordingMgr->FinishModificationLayer();
	}

	bool bPosition = false;
	bool bRotation = false;

	bool bHasPosition = false;
	bool bHasRotation = false;
	const CDmeDag *pOverrideParent = pTargetDag->GetOverrideParent( bHasPosition, bHasRotation );

	if ( bTogglePosition && bToggleRotation )
	{
		bPosition = ( bHasPosition || bHasRotation ) ? false : true;
		bRotation = bPosition;
	}
	else
	{
		bPosition = bTogglePosition ? !bHasPosition : bHasPosition;
		bRotation = bToggleRotation ? !bHasRotation : bHasRotation;
	}

	if ( pOverrideParent == NULL )
	{
		CDmeFilmClip *pAnimationSetClip = GetAnimationSetClip();
		if ( pAnimationSetClip )
		{
			pOverrideParent = pAnimationSetClip->GetScene();
		}
	}

	CDmAnimUtils::SetOverrideParent( pTargetDag, pOverrideParent, bPosition, bRotation );
		
	// Perform the updates required to account for
	// the change in the hierarchy and log data
	FireRebuildControlHierarchyListeners();
	FireOverrideParentChangedListeners( pTargetDag );
}


//-----------------------------------------------------------------------------
// Attach the currently selected transforms to the specified target, optionally
// with maintaining the the current offset or applying an alternate offset.
//-----------------------------------------------------------------------------
void CAnimationSetControl::AttachSelectedTransformsToTarget( const CDmeDag *pTargetDag, const Vector& vOffset, bool bMaintainOffset )
{	
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();

	// Get the active time selection.
	DmeLog_TimeSelection_t timeSelection;
	g_pMovieMaker->GetActiveTimeSelectionParams( timeSelection );

	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i ) )
	{	
		const SelectionInfo_t *pSelectionInfo = m_SelectionHistory[ i ];
		if ( pSelectionInfo == NULL )
			continue;

		const CDmeTransformControl *pTransfromControl = CastElement< CDmeTransformControl >( pSelectionInfo->m_hControl );
		if ( pTransfromControl == NULL )
			continue;

		CDmeDag *pDag = pTransfromControl->GetDag();
		if ( pDag == NULL )
			continue;

		// Attach the target dag's position to the camera for the selected time range.
		pDag->BindTransformToDmeDag( pTargetDag, timeSelection, pMovie, vOffset, pSelectionInfo->IsPositionFullySelected(), pSelectionInfo->IsRotationFullySelected(), bMaintainOffset );
	}

	// Update the log previews to reflect the changes in the logs
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CAnimationSetEditor::AttachSelectedTransformsToTarget()" );
}


void CAnimationSetControl::MoveSelectedTransformsToTarget( CDmeDag *pTargetDag )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();

	// Get the active time selection.
	DmeLog_TimeSelection_t timeSelection;
	g_pMovieMaker->GetActiveTimeSelectionParams( timeSelection );

	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i ) )
	{	
		const SelectionInfo_t *pSelectionInfo = m_SelectionHistory[ i ];
		if ( pSelectionInfo == NULL )
			continue;

		const CDmeTransformControl *pTransfromControl = CastElement< CDmeTransformControl >( pSelectionInfo->m_hControl );
		if ( pTransfromControl == NULL )
			continue;

		CDmeDag *pDag = pTransfromControl->GetDag();
		if ( pDag == NULL )
			continue;

		pDag->MoveToTarget( pTargetDag, timeSelection, pMovie );
	}

	// Update the log previews to reflect the changes in the logs
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "CAnimationSetEditor::AttachSelectedTransformsToTarget()" );
}


//-----------------------------------------------------------------------------
// Remove all of the constraints from the selected dag nodes. This function 
// will remove the constraints without applying the results of their operation,
// so unless generate samples has previously been called to evaluate the 
// constraints and  record the result in the logs the dag will return to its 
// position and orientation before the constraints were created.
//-----------------------------------------------------------------------------
void CAnimationSetControl::RemoveConstraintsFromSelectedDags()
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Constraints" );	

	CUtlVector< CDmeDag * > selectedDagList;
	GetSelectedDagNodes( selectedDagList );

	int nNumDags = selectedDagList.Count();
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeDag *pTargetDag = selectedDagList[ iDag ];
		CDmeRigBaseConstraintOperator::RemoveConstraintsFromDag( pTargetDag );
	}
}


//-----------------------------------------------------------------------------
// Update the position and orientation logs for the selected dag nodes which
// have constraints attached to reflect the evaluation of the constraints for
// the active time selection. Note this function only updates the logs it does 
// not remove the constraints from dag node.
//-----------------------------------------------------------------------------
void CAnimationSetControl::BakeConstraintsOnSelectedDags()
{
	DmeLog_TimeSelection_t timeSelectionParams;
	g_pMovieMaker->GetActiveTimeSelectionParams( timeSelectionParams );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Bake Constraints" );

	CUtlVector< CDmeDag * > selectedDagList;
	GetSelectedDagNodes( selectedDagList );

	int nNumDags = selectedDagList.Count();
	for ( int iDag = 0; iDag < nNumDags; ++iDag )
	{
		CDmeDag *pTargetDag = selectedDagList[ iDag ];
		if ( CDmAnimUtils::DagHasConstraints( pTargetDag ) )
		{
			CDmAnimUtils::GenerateLogSamples( pTargetDag, pTargetDag->GetParent(), true, true, &timeSelectionParams );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Reset the pivot offset of the currently active transform to the 
// local origin of the transform.
//-----------------------------------------------------------------------------
void CAnimationSetControl::ResetTransformPivot( bool bViewCenter )
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();

	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i )	)
	{
		SelectionInfo_t *psi = m_SelectionHistory[ i ];
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( psi->m_hControl );
		if ( !pTransformControl )
			continue;

		CDmeTransform *pTransform = pTransformControl->GetTransform();

		if ( bViewCenter && pDoc && pTransform )
		{
			const CDmeDag *pCamera = pDoc->GetCurrentCameraOrLight();
			CDmeTransform *pOrtho = pDoc->GetOrthoTransform();

			// Get the transform matrix for the camera, be it and orthogonal or a perspective camera.
			matrix3x4_t cameraAbsTransform;
			SetIdentityMatrix( cameraAbsTransform );

			if ( pDoc->IsOrtho() && pDoc->IsWorkCameraActive() )
			{
				if ( pOrtho )
				{
					pOrtho->GetTransform( cameraAbsTransform );
				}
			}
			else if ( pCamera )
			{
				pCamera->GetAbsTransform( cameraAbsTransform );
			}

			Vector basePosition( 10, 0, 0 );

			CDmeDag* pDagNode = pTransform->GetDag();
			if ( pDagNode )
			{			
				Vector position;
				matrix3x4_t mLocalToWorld;
				pDagNode->GetAbsTransform( mLocalToWorld );
				MatrixPosition( mLocalToWorld, position );

				Vector cameraPosition;
				MatrixPosition( cameraAbsTransform, cameraPosition );

				Vector vToObj = position - cameraPosition;
				Vector vViewDir;
				MatrixGetColumn( cameraAbsTransform, 0, vViewDir );
				VectorNormalize( vViewDir );

				float dist = vViewDir.Dot( vToObj );
				if ( dist > 0 )
				{
					basePosition.x = max( 1, dist );
				}
			}


			// Convert the pivot point in the camera's local space into a world space position.
			Vector worldPivot;
			VectorTransform( basePosition, cameraAbsTransform, worldPivot );

			// Update the pivot position
			CToolViewportPage *pViewport = g_pMovieMaker->GetViewport();
			if ( pViewport )
			{
				CViewPortArea *pArea = pViewport->GetViewportArea();
				if ( pArea )
				{
					pArea->SetPivotPointWorldSpace( worldPivot );
				}
			}
		}
		else
		{
			pTransformControl->SetPivotOffset( vec3_origin );
			g_pMovieMaker->FirePreviewChangedListeners( PCL_RESET_PIVOTS, "CAnimationSetEditor::OnResetTransformPivot()" );
		}
	}
}

void CAnimationSetControl::ImportSequence( CUtlVector< KeyValues * > &importData, DmeTime_t &importDuration, const char *pSequenceName, const CUtlVector< float > *pPoseParameters, const CUtlVector< MDLSquenceLayer_t > *pLayers,bool bRootMotion )
{
	if ( !pSequenceName || !pSequenceName[ 0 ] )
		return;

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pFilmClip = GetAnimationSetClip();
	if ( !pFilmClip )
		return;

	// right-clicking on a tree item selects the controls below it, marking one of them as the most recent (the tail)
	// so the animationset of that item is the animationset corresponding to the right click -> option menu
	int i = m_SelectionHistory.Tail();
	if ( i == m_SelectionHistory.InvalidIndex() )
		return;

	SelectionInfo_t *psi = m_SelectionHistory[ i ];
	CDmeAnimationSet *pAnimSet = psi->m_hAnimSet;
	if ( !pAnimSet )
		return;

	// Find the index of the sequence using the provided name.
	CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( pGameModel == NULL)
		return;

	studiohdr_t *pHdr = pGameModel->GetStudioHdr();

	int nSequences = pHdr->GetNumSeq();
	int sequenceIndex = -1;

	for ( int iSeq = 0; iSeq < nSequences; ++iSeq )
	{
		const mstudioseqdesc_t &desc = pHdr->pSeqdesc( iSeq );

		if ( V_stricmp( desc.pszLabel(), pSequenceName ) == 0 )
		{
			sequenceIndex = iSeq;
			break;
		}
	}

	// If a valid sequence index was found, import the sequence for the currently selected animation set.
	if ( sequenceIndex <= 0 )
		return;

	// Import the animation from the sequence at the specified time and write it into the currently selected logs.
	DmeTime_t currentTime = pDoc->GetTime();
	ImportAnimationLogs( importData, importDuration, currentTime, pDoc->GetFrameRate(), pDoc->GetCurrentMovie(), pFilmClip, GetSelectedControlList(), pGameModel, sequenceIndex, pPoseParameters, pLayers, bRootMotion );
}

CDmeTransform *GetTransformForControl( const CDmElement *pControl )
{
	CDmeTransform *pTransform = NULL;
	const CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );
	if ( pTransformControl )
	{
		pTransform = pTransformControl->GetTransform();			
	}

	return pTransform;
}


bool CAnimationSetControl::AreMultipleTransformsSelected()
{
	CDmeTransform *pTransform = NULL;
	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i ) )
	{		
		const SelectionInfo_t *psi = m_SelectionHistory[ i ];
		CDmeTransform *pControlTransform = GetTransformForControl( psi->m_hControl );
		if ( pControlTransform != NULL )
		{
			// If one transform has already been found and another is found then 
			// there are multiple controls in the selection, no need to look any further.
			if ( ( pTransform != NULL ) && ( pTransform != pControlTransform ) )
				return true;

			pTransform = pControlTransform;
		}
	}

	return false;
}


void CAnimationSetControl::GetSelectedDagNodes( CUtlVector< CDmeDag* > &dagList )
{	
	int nSelected = m_SelectionHistory.Count();
	dagList.RemoveAll();
	dagList.EnsureCapacity( nSelected );

	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i ) )
	{	
		const SelectionInfo_t *psi = m_SelectionHistory[ i ];
		CDmeTransform *pTransform = GetTransformForControl( psi->m_hControl );

		if ( pTransform )
		{
			CDmeDag *pDag = pTransform->GetDag();
			if ( pDag )
			{
				if ( dagList.Find( pDag ) == dagList.InvalidIndex() )
				{
					dagList.AddToTail( pDag );
				}
			}
		}
	}
}


void CAnimationSetControl::GetSelectedControlGroups( CUtlVector< CDmeControlGroup * > &groupList ) const
{
	CUtlVector< CDmeAnimationSet * > animationSetList;
	GetSelectedAnimationSets( animationSetList );

	// Find all the animation sets
	int nNumAnimationSets = animationSetList.Count();
	for ( int iAnimSet = 0; iAnimSet < nNumAnimationSets; ++iAnimSet )
	{
		CDmeAnimationSet *pAnimSet = animationSetList[ iAnimSet ];
		if ( pAnimSet == NULL )
			continue;

		CDmeControlGroup *pRootGroup = pAnimSet->GetRootControlGroup();
		if ( pRootGroup == NULL )
			continue;
		
		GetSelectedControlGroups_R( pRootGroup, groupList );
	}
}


void CAnimationSetControl::GetSelectedControlGroups_R( CDmeControlGroup *pControlGroup, CUtlVector< CDmeControlGroup * > &groupList ) const
{
	SelectionState_t selectionState = GetSelectionState( pControlGroup );

	if ( selectionState == SEL_ALL )
	{
		groupList.AddToTail( pControlGroup );
	}
	else if ( selectionState == SEL_SOME )
	{
		const CDmaElementArray< CDmeControlGroup > &children = pControlGroup->Children();
		int nNumChildren = children.Count();
		for ( int iChild = 0; iChild < nNumChildren; ++iChild )
		{
			GetSelectedControlGroups_R( children[ iChild ], groupList );
		}
	}
}


bool CAnimationSetControl::ChangeSelectedControlGroupsVisible( ChangeFlag_t changeType )
{
	CUtlVector< CDmeControlGroup * > selectedGroups;
	GetSelectedControlGroups( selectedGroups );
	
	int nNumGroups = selectedGroups.Count();
	if ( nNumGroups == 0 )
		return false;

	CUndoScopeGuard undoSg( NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER, "Change group visibility" );

	for ( int iGroup = 0; iGroup < nNumGroups; ++iGroup )
	{
		CDmeControlGroup *pGroup = selectedGroups[ iGroup ];
		if ( pGroup == NULL )
			continue;

		// Don't allow a group's visibility to be changed 
		// if its parent is currently not visible.
		CDmeControlGroup *pParent = pGroup->FindParent();
		if ( pParent && pParent->IsVisible() == false )
			continue;
		
		// Determine if the visibility state should be set or cleared
		bool bVisible = ( changeType == CHANGE_FLAG_SET ) || ( changeType == CHANGE_FLAG_TOGGLE && !pGroup->Visible() );
		pGroup->SetVisible( bVisible );

		// If making a group not visible, remove it from the selection
		if ( bVisible )
		{
			SelectControlGroup( pGroup, SELECTION_REMOVE );
		}	
	}	

	return true;
}


bool CAnimationSetControl::ChangeSelectedControlGroupsSelectable( ChangeFlag_t changeType )
{
	CUtlVector< CDmeControlGroup * > selectedGroups;
	GetSelectedControlGroups( selectedGroups );
	int nNumGroups = selectedGroups.Count();

	if ( nNumGroups == 0 )
		return false;

	CUndoScopeGuard undoSg( "Change group selectable state" );

	for ( int iGroup = 0; iGroup < nNumGroups; ++iGroup )
	{
		CDmeControlGroup *pGroup = selectedGroups[ iGroup ];
		if ( pGroup == NULL )
			continue;

		// Don't allow a group's selectable state to be changed 
		// if its parent is currently not selectable.
		CDmeControlGroup *pParent = pGroup->FindParent();
		if ( pParent && pParent->IsSelectable() == false )
			continue;

		// Determine if the selectable state should be set or cleared
		bool bSelectable = ( changeType == CHANGE_FLAG_SET ) || ( changeType == CHANGE_FLAG_TOGGLE && !pGroup->Selectable() );
		pGroup->SetSelectable( bSelectable );

		// If making not selectable, remove the controls from the current selection
		if ( !bSelectable )
		{
			SelectControlGroup( pGroup, SELECTION_REMOVE );
		}	
	}

	return true;
}


template< class T >
void GetValueFromChannel( CDmeFilmClip *movie, CDmeFilmClip *shot, DmeTime_t tGlobal, CDmeChannel *pChannel, T &value )
{
	Assert( pChannel );
	if ( !pChannel )
		return;

	DmeClipStack_t clipStack;
	pChannel->BuildClipStack( &clipStack, movie, shot );
	DmeTime_t tLocal = clipStack.ToChildMediaTime( tGlobal, false );

	pChannel->GetPlaybackValueAtTime< T >( tLocal, value );
}

void CAnimationSetControl::ProceduralPreset_UpdateCrossfade( AttributeDict_t *pPresetValuesLookup, int nPresetType )
{
	// the base class takes care of zero, half, one and default
	CBaseAnimationSetControl::ProceduralPreset_UpdateCrossfade( pPresetValuesLookup, nPresetType );

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *movie = pDoc->GetCurrentMovie();
	if ( !movie )
		return;

	CDmeFilmClip *shot = m_hFilmClip;
	if ( !shot )
		return;

	CDisableUndoScopeGuard guard;

	DmeLog_TimeSelection_t	params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	DmeTime_t globalSrcTime = DMETIME_ZERO;
	switch ( nPresetType )
	{
	case PROCEDURAL_PRESET_HEAD_CROSSFADE:
		globalSrcTime = pDoc->GetTime();
		break;
	case PROCEDURAL_PRESET_IN_CROSSFADE:
		globalSrcTime = params.m_nTimes[ TS_LEFT_FALLOFF ];
		break;
	case PROCEDURAL_PRESET_OUT_CROSSFADE:
		globalSrcTime = params.m_nTimes[ TS_RIGHT_FALLOFF ];
		break;
	default:
		return; // base class takes care of zero, half, one and default
	}

	EnsureCrossfadePresetControlValues( m_SelectionHistory.Count() );

	pPresetValuesLookup->RemoveAll();

	int pcvi = -1;
	for ( int i = m_SelectionHistory.Head(); i != m_SelectionHistory.InvalidIndex(); i = m_SelectionHistory.Next( i ) )
	{
		SelectionInfo_t *psi = m_SelectionHistory[ i ];
		CDmElement *pControl = psi->m_hControl;
		if ( !pControl )
			continue;

		CDmElement *pPresetControlValue = m_crossfadePresetControlValues[ ++pcvi ];

		DmElementHandle_t handle;
		handle = pControl->GetHandle();
		int idx = pPresetValuesLookup->Find( handle );
		if ( idx == pPresetValuesLookup->InvalidIndex() )
		{
			idx = pPresetValuesLookup->Insert( handle );
		}
		AnimationControlAttributes_t &val = pPresetValuesLookup->Element( idx );
		val.Clear();

		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );
		if ( pTransformControl )
		{			
			if ( psi->AreAnyPositionComponentsSelected() )
			{
				CDmAttribute *pValueAttribute = pPresetControlValue->AddAttribute( "valuePosition", AT_VECTOR3 );
				Assert( pValueAttribute );
				if ( !pValueAttribute )
					continue;

				Vector pos = pTransformControl->GetDefaultPosition();
				GetValueFromChannel( movie, shot, globalSrcTime, pTransformControl->GetPositionChannel(), pos );
				pValueAttribute->SetValue( pos );

				val.m_pValueAttribute[ ANIM_CONTROL_TXFORM_POSITION ] = pValueAttribute;
				val.m_Vector = pValueAttribute->GetValue< Vector >();
			}
			
			if ( psi->AreAnyOrientationComponentsSelected() )
			{
				CDmAttribute *pValueAttribute = pPresetControlValue->AddAttribute( "valueOrientation", AT_QUATERNION );
				Assert( pValueAttribute );
				if ( !pValueAttribute )
					continue;

				Quaternion quat = pTransformControl->GetDefaultOrientation();
				GetValueFromChannel( movie, shot, globalSrcTime, pTransformControl->GetOrientationChannel(), quat );
				pValueAttribute->SetValue( quat );

				val.m_pValueAttribute[ ANIM_CONTROL_TXFORM_ORIENTATION ] = pValueAttribute;
				val.m_Quaternion = pValueAttribute->GetValue< Quaternion >();
			}
		}
		else if ( IsStereoControl( pControl ) )
		{
			CDmAttribute *pLeftValueAttribute  = pPresetControlValue->AddAttribute( "leftValue",  AT_FLOAT );
			CDmAttribute *pRightValueAttribute = pPresetControlValue->AddAttribute( "rightValue", AT_FLOAT );
			Assert( pLeftValueAttribute && pRightValueAttribute );
			if ( !pLeftValueAttribute || !pRightValueAttribute )
				continue;

			float flLeftValue = pControl->GetValue< float >( "defaultValue" );
			float flRightValue = flLeftValue;

			CDmeChannel *pLeftChannel  = pControl->GetValueElement< CDmeChannel >( "leftvaluechannel" );
			CDmeChannel *pRightChannel = pControl->GetValueElement< CDmeChannel >( "rightvaluechannel" );
			GetValueFromChannel( movie, shot, globalSrcTime, pLeftChannel,  flLeftValue );
			GetValueFromChannel( movie, shot, globalSrcTime, pRightChannel, flRightValue );

			pLeftValueAttribute ->SetValue( flLeftValue );
			pRightValueAttribute->SetValue( flRightValue );

			val.m_pValueAttribute[ ANIM_CONTROL_VALUE_LEFT  ] = pLeftValueAttribute;
			val.m_pValue         [ ANIM_CONTROL_VALUE_LEFT  ] = pLeftValueAttribute->GetValue< float >();
			val.m_pValueAttribute[ ANIM_CONTROL_VALUE_RIGHT ] = pRightValueAttribute;
			val.m_pValue         [ ANIM_CONTROL_VALUE_RIGHT ] = pRightValueAttribute->GetValue< float >();
		}
		else
		{
			CDmAttribute *pValueAttribute = pPresetControlValue->AddAttribute( "value", AT_FLOAT );
			Assert( pValueAttribute );
			if ( !pValueAttribute )
				continue;

			float flValue = pControl->GetValue< float >( "defaultValue" );
			CDmeChannel *pChannel = pControl->GetValueElement< CDmeChannel >( "channel" );
			GetValueFromChannel( movie, shot, globalSrcTime, pChannel, flValue );
			pValueAttribute->SetValue( flValue );

			val.m_pValueAttribute[ ANIM_CONTROL_VALUE ] = pValueAttribute;
			val.m_pValue         [ ANIM_CONTROL_VALUE ] = pValueAttribute->GetValue< float >();
		}
	}
}

DmeTime_t CAnimationSetControl::GetHeadTimeInShotTime() const
{
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return DMETIME_INVALID;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	const CDmeFilmClip *pShot = m_hFilmClip;
	if ( !pMovie || !pShot )
		return DMETIME_INVALID;

	DmeTime_t tHead = pMovie->ToChildMediaTime( pDoc->GetTime(), false );
	return pShot->ToChildMediaTime( tHead, false );
}

void CAnimationSetControl::GetAnimatedPresetTimeParameters( DmeTime_t &tHead, DmeTime_t &tStart, DmeTime_t &tEnd )
{
	const CDmeTimeSelection *pTimeSelection = g_pMovieMaker->GetTimeSelection();
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( !pDoc )
		return;

	CDmeFilmClip *pMovie = pDoc->GetCurrentMovie();
	CDmeFilmClip *pShot = GetAnimationSetClip();
	if ( !pMovie || !pShot )
		return;

	tHead = pDoc->GetTime();

	tStart = DMETIME_MINTIME / 2;
	tEnd   = DMETIME_MAXTIME / 2;
	if ( !pTimeSelection->IsInfinite( 0 ) )
	{
		tStart = pTimeSelection->GetAbsTime( tHead, TS_LEFT_FALLOFF );
		tStart = pMovie->ToChildMediaTime( tStart, false );
		tStart = pShot ->ToChildMediaTime( tStart, false );
	}
	if ( !pTimeSelection->IsInfinite( 1 ) )
	{
		tEnd = pTimeSelection->GetAbsTime( tHead, TS_RIGHT_FALLOFF );
		tEnd = pMovie->ToChildMediaTime( tEnd, false );
		tEnd = pShot ->ToChildMediaTime( tEnd, false );
	}

	tHead = pMovie->ToChildMediaTime( tHead, false );
	tHead = pShot ->ToChildMediaTime( tHead, false );
}



//
// from CViewPortArea:
//

bool CAnimationSetControl::AreAnyAncestorsInList( CUtlLinkedList< LogPreview_t* >& fullList, int checkIndex ) const
{
	Assert( checkIndex >= 0 && checkIndex < fullList.MaxElementIndex() );

	Context_t *pContext = fullList[ checkIndex ]->m_pTransformContext;
	Assert( pContext );
	if ( !pContext )
		return false;

	CDmeDag *pDag = pContext->m_hDrag;
	Assert( pDag );
	if ( !pDag )
		return false;

	CUtlVector< CDmeChannel * > channelList( 0, 64 );
	CUtlVector< CDmeOperator * > operatorList( 0, 64 );

	pDag->FindRelevantOperators( channelList, operatorList );
	int nChannels = channelList.Count();

	// Now see if any of our other stack members are referenced by other transform selections
	for ( int j = fullList.Head(); j != fullList.InvalidIndex(); j = fullList.Next( j ) )
	{
		// Skip this one
		if ( j == checkIndex )
			continue;

		LogPreview_t *lp = fullList[ j ];
		if ( lp->m_nComponentFlags == 0 )
			continue;

		Context_t *ctx = lp->m_pTransformContext;
		if ( !ctx )
			continue;

		// Skip the contexts referring to the same dag as the one we are checking
		if ( ctx->m_hDrag == pDag )
			continue;

		// Check to see if the channel associated with the current drag
		// control is a channel on which the test control depends.
		for ( int iChannel = 0; iChannel < nChannels; ++iChannel )
		{
			CDmElement *pFromElement = channelList[ iChannel ]->GetFromElement();
			if ( pFromElement == lp->m_hControl )
			{
				return true;
			}
		}
	}

	return false;
}

void CAnimationSetControl::ComputeContextsAncestorBeingManipulated()
{
	VPROF_BUDGET( "CViewPortArea::ComputeContextsAncestorBeingManipulated", "SFM" );

	CUtlLinkedList< LogPreview_t* > &selection = GetSelectedControlList();
	for ( int i = selection.Head(); i != selection.InvalidIndex(); i = selection.Next( i ) )
	{
		LogPreview_t *lp = selection[ i ];
		Context_t *ctx = lp->m_pTransformContext;
		if ( !ctx )
			continue;

		Assert( ctx->m_bValid && ctx->m_hDrag );
		if ( !ctx->m_bValid || !ctx->m_hDrag )
			continue;

		ctx->m_bHasAncestorsBeingManipulated = AreAnyAncestorsInList( selection, i );
	}
}


bool CAnimationSetControl::AreAnyControlsForOperatorsSelected( const CUtlVector< CDmeOperator * > &operatorList ) const
{
	int nNumOperators = operatorList.Count();
	for ( int iOperator = 0; iOperator < nNumOperators; ++iOperator )
	{
		CDmeChannel *pChannel = CastElement< CDmeChannel >( operatorList[ iOperator ] );
		if ( pChannel == NULL )
			continue;
	
		if ( IsControlSelected( pChannel->GetFromElement() ) )
			return true;
	}

	return false;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Get the transform context which corresponds to the most recently selected transform.
//-------------------------------------------------------------------------------------------------
LogPreview_t *CAnimationSetControl::GetPrimaryTransformContext()
{
	CUtlLinkedList< LogPreview_t* > &selection = GetSelectedControlList();

	// Search the selection history backwards for the last selected control that is a transform control.
	for ( int i = selection.Tail(); i != selection.InvalidIndex(); i = selection.Previous( i ) )
	{
		LogPreview_t *lp = selection[ i ];
		CDmElement *pControl = lp->m_hControl;
		if ( !pControl )
			continue;

		if ( lp->m_pTransformContext )
			return lp;
	}

	return NULL;
}

CDmeTransformControl *CAnimationSetControl::GetMostRecentlySelectedTransformControl()
{
	LogPreview_t *lp = GetPrimaryTransformContext();
	if ( !lp )
		return NULL;

	return CastElement< CDmeTransformControl >( lp->m_hControl );
}


//
// from C3DMoveTransformTool:
//

void CAnimationSetControl::SelectTransform( LogPreview_t *pTransform, ESelectionMode selectMode )
{
	if ( !pTransform )
	{
		ClearSelection();
	}
	else
	{
		SetRangeSelectionState( true );

		SelectControl( pTransform->m_hControl, selectMode, TRANSFORM_COMPONENT_ALL, true );

		// only set selection on the first control, otherwise we'll de-select everything but the last control
		if ( selectMode == SELECTION_SET )
		{
			selectMode = SELECTION_ADD;
		}

		// NOTE - this code goes away once we move translation and rotation onto same control
		Context_t *pTranslationContext = pTransform->m_pTransformContext;
		Assert( pTranslationContext );
		if ( pTranslationContext )
		{
			int n = m_FullControlList.Count();
			for ( int i = 0; i < n; ++i )
			{
				LogPreview_t *lp = m_FullControlList[ i ];
				if ( lp == pTransform )
					continue;

				Context_t *pRotationContext = lp->m_pTransformContext;
				if ( !pRotationContext )
					continue;

				if ( pRotationContext->m_hDrag != pTranslationContext->m_hDrag )
					continue;

				SelectControl( lp->m_hControl, selectMode, TRANSFORM_COMPONENT_ALL, true );
				break;
			}
		}

		SetRangeSelectionState( false );
	}
}

void CAnimationSetControl::UpdateTransforms( bool bForceAll, bool bInitialAndCurrent )
{
	for ( int i = 0; i < m_FullControlList.Count(); ++i )
	{
		LogPreview_t *lp = m_FullControlList[ i ];
		Context_t *ctx = lp->m_pTransformContext;
		if ( ctx && ( ( lp->m_nComponentFlags != 0 ) || bForceAll ) )
		{
			ctx->UpdatePosition( bInitialAndCurrent );
		}
	}
}
