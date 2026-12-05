//====== Copyright © 1996-2004, Valve Corporation, All rights reserved. =======
//
// A class used to build flex animation controls for an animation set
//
//=============================================================================

#include "sfmobjects/flexcontrolbuilder.h"
#include "studio.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmechannel.h"
#include "tier1/utlsymbol.h"


// Names of attributes in controls we attach channels to
static const char *s_pChannelControls[] =
{
	"channel", "rightvaluechannel", "leftvaluechannel"
};

static const char *s_pValueControls[] =
{
	"value", "rightValue", "leftValue"
};

//-----------------------------------------------------------------------------
// Flex controller
//-----------------------------------------------------------------------------
class CDefaultGlobalFlexController : public IGlobalFlexController
{
public:
	CDefaultGlobalFlexController() : m_SymbolTable( 0, 32, true ) {}

	virtual int	FindGlobalFlexController( const char *name )
	{
		return m_SymbolTable.AddString( name );
	}

	virtual const char *GetGlobalFlexControllerName( int idx )
	{
		return m_SymbolTable.String( (CUtlSymbol)idx );
	}

private:
	CUtlSymbolTable m_SymbolTable;
};

static CDefaultGlobalFlexController s_GlobalFlexController;
extern IGlobalFlexController *g_pGlobalFlexController;


//-----------------------------------------------------------------------------
// This builds a list of the desired flex controllers we need to have controls for
// by the time we're all done with this enormous process.
//-----------------------------------------------------------------------------
void CFlexControlBuilder::BuildDesiredFlexControlList( CDmeGameModel *pGameModel )
{
	CStudioHdr cHdr( pGameModel->GetStudioHdr() );
	LocalFlexController_t nCount = cHdr.numflexcontrollers();

	m_FlexControllerInfo.EnsureCapacity( nCount );
	for ( LocalFlexController_t i = LocalFlexController_t(0); i < nCount; ++i )
	{
		int j = m_FlexControllerInfo.AddToTail();

		FlexControllerInfo_t& info = m_FlexControllerInfo[j];
		mstudioflexcontroller_t *pFlex = cHdr.pFlexcontroller( i );
		Q_strncpy( info.m_pFlexControlName, pFlex->pszName(), sizeof( info.m_pFlexControlName ) );
		info.m_nGlobalIndex = g_pGlobalFlexController->FindGlobalFlexController( pFlex->pszName() );
		info.m_flDefaultValue = 0.0f;
		if ( pFlex->max != pFlex->min )
		{
			// FIXME: Is this the correct default value?
			info.m_flDefaultValue = ( 0.0f - pFlex->min ) / ( pFlex->max - pFlex->min );
		}
	}
}


//-----------------------------------------------------------------------------
// This builds a list of the desired input controls we need to have controls for
// by the time we're all done with this enormous process.
//-----------------------------------------------------------------------------
void CFlexControlBuilder::BuildDesiredControlList( CDmeGameModel *pGameModel )
{
	int nCount = m_FlexControllerInfo.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		int j = m_ControlInfo.AddToTail();
		ControlInfo_t &controlInfo = m_ControlInfo[j];
		memset( &controlInfo, 0, sizeof(ControlInfo_t) );

		FlexControllerInfo_t& info = m_FlexControllerInfo[i];
		const char *pFlexName = info.m_pFlexControlName;

		// Deal with stereo/mono controls
		if ( !Q_strnicmp( "right_", pFlexName, 6 ) && ( i < nCount - 1 ) )
		{
			FlexControllerInfo_t& leftInfo = m_FlexControllerInfo[i+1];
			Assert( !Q_strnicmp( "left_", leftInfo.m_pFlexControlName, 5 ) );

			controlInfo.m_bIsStereo = true;
			controlInfo.m_pControllerIndex[ CONTROL_MONO ] = -1;
			controlInfo.m_pControllerIndex[ CONTROL_RIGHT ] = i;
			controlInfo.m_pControllerIndex[ CONTROL_LEFT ] = i+1;
			Q_strncpy( controlInfo.m_pControlName, pFlexName + 6, sizeof(controlInfo.m_pControlName) );

			controlInfo.m_flDefaultValue = 0.5f * ( info.m_flDefaultValue + leftInfo.m_flDefaultValue );

			// Skip the 'left_' flex control
			++i;
		}
		else
		{
			controlInfo.m_bIsStereo = false;
			controlInfo.m_pControllerIndex[ CONTROL_MONO ] = i;
			controlInfo.m_pControllerIndex[ CONTROL_RIGHT ] = -1;
			controlInfo.m_pControllerIndex[ CONTROL_LEFT ] = -1;
			Q_strncpy( controlInfo.m_pControlName, pFlexName, sizeof(controlInfo.m_pControlName) );
			controlInfo.m_flDefaultValue = info.m_flDefaultValue;
		}
	}
}


//-----------------------------------------------------------------------------
// Finds a desired flex controller index in the m_FlexControllerInfo array
//-----------------------------------------------------------------------------
int CFlexControlBuilder::FindDesiredFlexController( const char *pFlexControllerName ) const
{
	int nCount = m_FlexControllerInfo.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !Q_stricmp( pFlexControllerName, m_FlexControllerInfo[i].m_pFlexControlName ) )
			return i;
	}
	return -1;
}


//-----------------------------------------------------------------------------
// Removes a channel from the channels clip referring to it.
//-----------------------------------------------------------------------------
void CFlexControlBuilder::RemoveChannelFromClips( CDmeChannel *pChannel )
{
	// First, try to grab the channels referring to this op
	CUtlVector< CDmeChannelsClip* > channelsClips;
	FindAncestorsReferencingElement( pChannel, channelsClips );
	int nChannelsClips = channelsClips.Count();
	for ( int i = 0; i < nChannelsClips; ++i )
	{
		channelsClips[ i ]->RemoveChannel( pChannel );
	}

	// Next, remove the channel from values controls it may be attached to
	for ( int i = 0; i < CONTROL_FIELD_COUNT; ++i ) 
	{
		CUtlSymbolLarge symChannelControl = g_pDataModel->GetSymbol( s_pChannelControls[i] );
		CDmElement *pControl = FindReferringElement< CDmElement >( pChannel, symChannelControl );
		if ( pControl )
		{
			pControl->RemoveAttribute( s_pChannelControls[i] );
		}
	}
}


//-----------------------------------------------------------------------------
// Blows away the various elements trying to control a flex controller op
//-----------------------------------------------------------------------------
void CFlexControlBuilder::CleanupExistingFlexController( CDmeGameModel *pGameModel, CDmeGlobalFlexControllerOperator *pOp )
{
	// First, try to grab the channel referring to this op
	const static CUtlSymbolLarge symToElement = g_pDataModel->GetSymbol( "toElement" );
	CDmeChannel *pChannel = FindReferringElement< CDmeChannel >( pOp, symToElement );
	if ( pChannel )
	{
		RemoveChannelFromClips( pChannel );
		DestroyElement( pChannel );
	}

	pGameModel->RemoveGlobalFlexController( pOp );
	DestroyElement( pOp );
}

bool RemoveChannelIfUnused( CDmeChannel *pChannel, CDmeChannelsClip *pChannelsClip )
{
	if ( !pChannel )
		return false;
	if ( pChannel->GetToElement() != NULL )
		return false;

	pChannelsClip->RemoveChannel( pChannel );
	DestroyElement( pChannel );
	return true;
}

// finds controls whose channels don't point to anything anymore, and deletes both the channels and the control
void CFlexControlBuilder::RemoveUnusedControlsAndChannels( CDmeAnimationSet *pAnimationSet, CDmeChannelsClip *pChannelsClip )
{
	CDmrElementArray<> controls = pAnimationSet->GetControls();
	int nControls = controls.Count();
	for ( int i = nControls - 1; i >= 0 ; --i )
	{
		CDmElement *pControl = controls[ i ];
		if ( pControl )
		{
			bool bRemoved = false;
			for ( int j = 0; j < CONTROL_FIELD_COUNT; ++j )
			{
				bRemoved = bRemoved || RemoveChannelIfUnused( pControl->GetValueElement< CDmeChannel >( s_pChannelControls[ j ] ), pChannelsClip );
			}

			if ( !bRemoved )
				continue;

			// This will remove the control from the animation set's control list, which controls is 
			// a reference to, but because the list is iterated backwards it is not an issue. Also 
			// removes the control from the control groups and from the name table.
			pAnimationSet->RemoveControl( pControl );
		}
		else
		{
			controls.Remove( i );
		}
	}
}

//-----------------------------------------------------------------------------
// This removes existing controls on the animationset that aren't in the desired state
//-----------------------------------------------------------------------------
void CFlexControlBuilder::RemoveUnusedExistingFlexControllers( CDmeGameModel *pGameModel )
{
	// These are the current flex controllers
	// NOTE: Name of these controllers should match the names of the flex controllers
	int nCount = pGameModel->NumGlobalFlexControllers();
	for ( int i = nCount; --i >= 0; )
	{
		CDmeGlobalFlexControllerOperator *pOp = pGameModel->GetGlobalFlexController( i );
		Assert( pOp );
		if ( pOp && FindDesiredFlexController( pOp->GetName() ) < 0 )
		{
			Msg( "removing flex controller %s\n", pOp->GetName() );

			CleanupExistingFlexController( pGameModel, pOp );
		}
	}
}


//-----------------------------------------------------------------------------
// Returns an existing mono log
//-----------------------------------------------------------------------------
void CFlexControlBuilder::GetExistingMonoLog( ExistingLogInfo_t *pExistingLog, 
											 CDmeFilmClip *pClip, CDmeGlobalFlexControllerOperator *pMonoOp )
{
	pExistingLog->m_pLog = NULL;

	const static CUtlSymbolLarge symToElement = g_pDataModel->GetSymbol( "toElement" );
	CDmeChannel *pMonoChannel = FindReferringElement< CDmeChannel >( pMonoOp, symToElement );
	if ( !pMonoChannel )
		return;

	// First, try to grab the channel referring to this op
	CDmeFloatLog *pLog = CastElement< CDmeFloatLog >( pMonoChannel->GetLog() );
	if ( !pLog )
		return;

	if ( ComputeChannelTimeTransform( &pExistingLog->m_GlobalOffset, &pExistingLog->m_flGlobalScale, pClip, pMonoChannel ) )
	{
		pExistingLog->m_pLog = pLog;
	}
}


//-----------------------------------------------------------------------------
// Finds a channels clip containing a particular channel
//-----------------------------------------------------------------------------
CDmeChannelsClip* CFlexControlBuilder::FindChannelsClipContainingChannel( CDmeFilmClip *pClip, CDmeChannel *pSearch )
{
	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )

			int nChannels = pChannelsClip->m_Channels.Count();
		for ( int j = 0; j < nChannels; ++j )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ j ];
			if ( pChannel == pSearch )
				return pChannelsClip;
		}

		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Computes a global offset and scale to convert from log time to global time
//-----------------------------------------------------------------------------
void CFlexControlBuilder::ComputeChannelTimeTransform( DmeTime_t *pOffset, double *pScale, CDmeChannelsClip *pChannelsClip )
{
	// Determine the global time of the start + end of the log
	DmeClipStack_t srcStack;
	pChannelsClip->BuildClipStack( &srcStack, m_pMovie, NULL );

	*pOffset = srcStack.FromChildMediaTime( DMETIME_ZERO, false );
	DmeTime_t duration = srcStack.FromChildMediaTime( DmeTime_t( 10000 ), false );
	duration -= *pOffset;
	*pScale = duration.GetSeconds();
}

bool CFlexControlBuilder::ComputeChannelTimeTransform( DmeTime_t *pOffset, double *pScale, CDmeFilmClip* pClip, CDmeChannel* pChannel )
{
	CDmeChannelsClip *pChannelsClip = FindChannelsClipContainingChannel( pClip, pChannel );
	if ( !pChannelsClip )
		return false;

	ComputeChannelTimeTransform( pOffset, pScale, pChannelsClip );
	return true;
}


//-----------------------------------------------------------------------------
// Fixup list of existing flex controller logs
// - reattach flex controls that were removed from the gamemodel's list
//-----------------------------------------------------------------------------
void CFlexControlBuilder::FixupExistingFlexControlLogList( CDmeFilmClip *pCurrentClip, CDmeGameModel *pGameModel )
{
	int nTrackGroups = pCurrentClip->GetTrackGroupCount();
	for ( int gi = 0; gi < nTrackGroups; ++gi )
	{
		CDmeTrackGroup *pTrackGroup = pCurrentClip->GetTrackGroup( gi );
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int ci = 0; ci < nChannels; ++ci )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ ci ];
				if ( !pChannel )
					continue;

				CDmeGlobalFlexControllerOperator *pOp = CastElement< CDmeGlobalFlexControllerOperator >( pChannel->GetToElement() );
				if ( !pOp )
					continue;

				if ( pOp->m_gameModel != pGameModel->GetHandle() )
					continue;

				int nGlobalIndex = pOp->GetGlobalIndex();
				CDmeGlobalFlexControllerOperator *pFoundOp = pGameModel->FindGlobalFlexController( nGlobalIndex );
				if ( pFoundOp == pOp )
					continue;

				if ( !pFoundOp )
				{
					Msg( "adding missing flex controller %d %s\n", nGlobalIndex, pOp->GetName() );
					pFoundOp = pGameModel->AddGlobalFlexController( pOp->GetName(), nGlobalIndex );
				}
				pChannel->SetOutput( pFoundOp, pChannel->GetToAttribute()->GetName() );
				if ( pChannel->GetFromElement() == pOp )
				{
					pChannel->SetInput( pFoundOp, pChannel->GetFromAttribute()->GetName() );
				}
				Msg( "removing duplicate flex controller %d %s\n", nGlobalIndex, pOp->GetName() );
				RemoveElementFromRefereringAttributes( pOp );
				DestroyElement( pOp	);
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END();
	}
}

//-----------------------------------------------------------------------------
// Build list of existing flex controller logs
//-----------------------------------------------------------------------------
void CFlexControlBuilder::BuildExistingFlexControlLogList( CDmeFilmClip *pCurrentClip, CDmeGameModel *pGameModel )
{
	// These are the current flex controllers that also exist in the desired list
	// NOTE: Name of these controllers should match the names of the flex controllers
	int nCount = m_ControlInfo.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		ControlInfo_t &info = m_ControlInfo[i];

		if ( info.m_bIsStereo )
		{
			int nRightFlex = info.m_pControllerIndex[ CONTROL_RIGHT ];
			int nLeftFlex  = info.m_pControllerIndex[ CONTROL_LEFT ];
			FlexControllerInfo_t *pRightInfo = &m_FlexControllerInfo[nRightFlex];
			FlexControllerInfo_t *pLeftInfo = &m_FlexControllerInfo[nLeftFlex];

			CDmeGlobalFlexControllerOperator *pRightOp = pGameModel->FindGlobalFlexController( pRightInfo->m_nGlobalIndex );
			CDmeGlobalFlexControllerOperator *pLeftOp = pGameModel->FindGlobalFlexController( pLeftInfo->m_nGlobalIndex );
			if ( pRightOp && pLeftOp )
			{
				Msg( "replacing stereo flex controllers %s and %s\n", pRightOp->GetName(), pRightOp->GetName() );

				GetExistingMonoLog( &info.m_pExistingLog[ CONTROL_RIGHT ], pCurrentClip, pRightOp );
				GetExistingMonoLog( &info.m_pExistingLog[ CONTROL_LEFT  ], pCurrentClip, pLeftOp );

				CleanupExistingFlexController( pGameModel, pRightOp );
				CleanupExistingFlexController( pGameModel, pLeftOp );
			}
		}
		else
		{
			int nFlex = info.m_pControllerIndex[ CONTROL_MONO ];
			FlexControllerInfo_t *pInfo = &m_FlexControllerInfo[nFlex];

			CDmeGlobalFlexControllerOperator *pMonoOp = pGameModel->FindGlobalFlexController( pInfo->m_nGlobalIndex );
			if ( pMonoOp )
			{
				Msg( "replacing mono flex controller %s\n", pMonoOp->GetName() );

				GetExistingMonoLog( &info.m_pExistingLog[ CONTROL_MONO ], pCurrentClip, pMonoOp );
				CleanupExistingFlexController( pGameModel, pMonoOp );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Creates a flex controller and a channel connecting it to a control
//-----------------------------------------------------------------------------
void CFlexControlBuilder::BuildFlexControllerOps( CDmeGameModel *pGameModel, CDmeChannelsClip *pChannelsClip, ControlInfo_t &info, ControlField_t field )
{
	// Get the global flex controller name and index
	const FlexControllerInfo_t& fcInfo = m_FlexControllerInfo[ info.m_pControllerIndex[field] ];

	// Create operator which drives facial flex setting
	CDmeGlobalFlexControllerOperator *pFlexControllerOp = pGameModel->AddGlobalFlexController( 
		fcInfo.m_pFlexControlName, fcInfo.m_nGlobalIndex );

	// Create a channel which passes from the control value to the global flex controller
	char pName[ 256 ];
	Q_snprintf( pName, sizeof( pName ), "%s_flex_channel", fcInfo.m_pFlexControlName );
	info.m_ppControlChannel[field] = pChannelsClip->CreatePassThruConnection( pName, 
		info.m_pControl, s_pValueControls[ field ], pFlexControllerOp, "flexWeight" );

	// NOTE: The animation set slider panel looks for these custom attributes
	info.m_pControl->SetValue( s_pChannelControls[ field ], info.m_ppControlChannel[field] );

	// Switch the channel into play mode by default
	info.m_ppControlChannel[field]->SetMode( CM_PLAY );
}

//-----------------------------------------------------------------------------
// Build the infrastructure of the ops that connect that control to the dmegamemodel
//-----------------------------------------------------------------------------
void CFlexControlBuilder::AttachControlsToGameModel( CDmeAnimationSet *pAnimationSet,
													CDmeGameModel *pGameModel, CDmeChannelsClip *pChannelsClip )
{
	// Build the infrastructure of the ops that connect that control to the dmegamemodel
	int c = m_ControlInfo.Count();
	for ( int i = 0; i < c; ++i )
	{
		ControlInfo_t &info = m_ControlInfo[i];
		if ( info.m_bIsStereo )
		{
			BuildFlexControllerOps( pGameModel, pChannelsClip, info, CONTROL_RIGHT );
			BuildFlexControllerOps( pGameModel, pChannelsClip, info, CONTROL_LEFT );
		}
		else
		{
			BuildFlexControllerOps( pGameModel, pChannelsClip, info, CONTROL_MONO );
		}
	}
}


//-----------------------------------------------------------------------------
// Initializes the fields of a flex control
//-----------------------------------------------------------------------------
void CFlexControlBuilder::InitializeFlexControl( ControlInfo_t &info )
{
	CDmElement *pControl = info.m_pControl;

	// Remove these, if they exist...
	for ( int i = 0; i < CONTROL_FIELD_COUNT; ++i )
	{
		pControl->RemoveAttribute( s_pChannelControls[i] );
	}

	pControl->SetValue< float >( "defaultValue", info.m_flDefaultValue );

	// These can keep their value if they already exist
	if ( info.m_bIsStereo )
	{
		pControl->RemoveAttribute( "value" );
		pControl->InitValue< float >( "leftValue",  info.m_flDefaultValue );
		pControl->InitValue< float >( "rightValue", info.m_flDefaultValue );
	}
	else
	{
		pControl->InitValue< float >( "value", info.m_flDefaultValue );
		pControl->RemoveAttribute( "leftValue" );
		pControl->RemoveAttribute( "rightValue" );
	}
}


//-----------------------------------------------------------------------------
// Creates all controls for flexes
//-----------------------------------------------------------------------------
void CFlexControlBuilder::CreateFlexControls( CDmeAnimationSet *pAnimationSet )
{
	// Create a facial control for all input controls
	int c = m_ControlInfo.Count();
	for ( int i = 0; i < c; ++i )
	{
		ControlInfo_t &info = m_ControlInfo[i];

		// Check to see if the animation set already has the control
		info.m_pControl = pAnimationSet->FindOrAddControl( info.m_pControlName, false );

		// Now initialize the fields of the flex control
		InitializeFlexControl( info );
	}
}


//-----------------------------------------------------------------------------
// Attaches existing logs and sets default values for logs
//-----------------------------------------------------------------------------
void CFlexControlBuilder::SetupLogs( CDmeChannelsClip *pChannelsClip, bool bUseExistingLogs )
{
	DmeTime_t targetOffset;
	double flTargetScale;
	ComputeChannelTimeTransform( &targetOffset, &flTargetScale, pChannelsClip );
	double flOOTargetScale = ( flTargetScale != 0.0 ) ? 1.0 / flTargetScale : 1.0;

	// Build the infrastructure of the ops that connect that control to the dmegamemodel
	int c = m_ControlInfo.Count();
	for ( int i = 0; i < c; ++i )
	{
		ControlInfo_t &info = m_ControlInfo[i];
		for ( int j = 0; j < CONTROL_FIELD_COUNT; ++j )
		{
			// stereo controls don't have channel, non-stereo don't have leftValueChannel, rightValueChannel
			if ( !info.m_ppControlChannel[j] )
				continue;

			// Replace the existing log if we need to
			CDmeFloatLog *pFloatLog = CastElement< CDmeFloatLog >( info.m_ppControlChannel[j]->GetLog() );
			if ( bUseExistingLogs && info.m_pExistingLog[j].m_pLog )
			{
				info.m_ppControlChannel[j]->SetLog( info.m_pExistingLog[j].m_pLog );
				DestroyElement( pFloatLog );
				pFloatLog = info.m_pExistingLog[j].m_pLog;

				// Apply transform to get the log into the space of the current channel
				double flTotalScale = info.m_pExistingLog[j].m_flGlobalScale * flOOTargetScale;
				DmeTime_t totalOffset = info.m_pExistingLog[j].m_GlobalOffset - targetOffset;
				totalOffset.SetSeconds( totalOffset.GetSeconds() * flOOTargetScale );
				pFloatLog->ScaleBiasKeyTimes( flTotalScale, totalOffset );
			}

			// Set the default value for this log
			pFloatLog->SetDefaultValue( info.m_flDefaultValue );
		}
	}
}


//-----------------------------------------------------------------------------
// Main entry point for creating flex animation set controls
//-----------------------------------------------------------------------------
void CFlexControlBuilder::CreateAnimationSetControls( CDmeFilmClip *pMovie, CDmeAnimationSet *pAnimationSet, 
	CDmeGameModel *pGameModel, CDmeFilmClip *pSourceClip, CDmeChannelsClip *pDestClip, bool bUseExistingLogs )
{
	m_pMovie = pMovie;

	FixupExistingFlexControlLogList( pSourceClip, pGameModel );

	// First, look at the current mdl and determine what are its low-level flexcontrollers
	// [these are the outputs eventually driven by the animation set controls]
	BuildDesiredFlexControlList( pGameModel );

	// Next, based on the list of low-level flexcontrollers, determine a high-level set of input controls
	BuildDesiredControlList( pGameModel );

	// Next look at what the animation set currently thinks are the input controls + low-level flexcontrollers
	// and remove the unused ones
	RemoveUnusedExistingFlexControllers( pGameModel );

	RemoveUnusedControlsAndChannels( pAnimationSet, pDestClip );

	if ( bUseExistingLogs )
	{
		// Look at the current input controls + low-level flexcontrollers
		// and grab logs that drive them so we can apply them to the new controls
		BuildExistingFlexControlLogList( pSourceClip, pGameModel );
	}

	// Create the input controls we decided we needed in BuildDesiredControlList
	CreateFlexControls( pAnimationSet );

	// Build channels + control logis attaching the input controls to the low level flex controls
	AttachControlsToGameModel( pAnimationSet, pGameModel, pDestClip );

	// Attach existing logs to the new input controls created in CreateFlexControls
	SetupLogs( pDestClip, bUseExistingLogs );
}


//-----------------------------------------------------------------------------
// Initialize default global flex controller
//-----------------------------------------------------------------------------
void SetupDefaultFlexController()
{
	g_pGlobalFlexController = &s_GlobalFlexController;
}