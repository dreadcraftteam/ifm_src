//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "sfmobjects/sfmanimsetscriptcontext.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/sfmrigutils.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmetransformcontrol.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmerig.h"
#include "tier3/tier3.h"
#include "tier1/fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-------------------------------------------------------------------------------------------------
// Purpose: Constructor, sets the pointer to the animation set to be operated on and gets the 
// game model and channels clip associated with the animation set.
//-------------------------------------------------------------------------------------------------
CSFMAnimSetScriptContext::CSFMAnimSetScriptContext( CDmeAnimationSet *pAnimSet, CDmeFilmClip *pShot, CDmeClip *pMovie, DmeTime_t time, ChannelMode_t channelMode )
: m_bValid( false )
, m_CurrentTime( time )
, m_ChannelMode( channelMode )
, m_pMovie( pMovie )
, m_pShot( pShot )
, m_pAnimSet( pAnimSet )
, m_pChannelsClip( NULL )
, m_pGameModel( NULL )
, m_pStudioHdr( NULL )
{
	// Make sure all of the required inputs were provided.
	if ( !pAnimSet || !pShot  || !pMovie )
		return;

	// Get the associated CDmeGameModel if any
	m_pGameModel = m_pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
	if ( m_pGameModel )
	{
		// Create the interface for accessing the mdl data.
		m_pStudioHdr = new CStudioHdr( m_pGameModel->GetStudioHdr(), g_pMDLCache );
	}

	// Get the channels clip for the animation set, or create one it one does not already exist.
	m_pChannelsClip = FindChannelsClip( m_pAnimSet );
	if ( m_pChannelsClip == NULL )
		return;

	// Set the flag indicating that the context has been properly initialized.
	m_bValid = true;

	// Set all of the channels in the channels clip to the current operation mode.
	SetChannelMode( channelMode );
}


//-------------------------------------------------------------------------------------------------
// Destructor, destroys the studio header instance.
//-------------------------------------------------------------------------------------------------
CSFMAnimSetScriptContext::~CSFMAnimSetScriptContext()
{
	// Return all channels to playback mode. If the UI is in record mode 
	// it is responsible for returning the needed channels to record mode. 
	SetChannelMode( CM_PLAY );

	delete m_pStudioHdr;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add the specified rig handle to the animation set
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::AddDagNode( CDmeDag *pRigHandle, CDmeRig *pRig, char const *pchControlGroupPath, bool bCreatePosition, bool bCreateRotation ) const
{
	// Make sure the context has been initialized.
	if ( !m_bValid )
		return;

	DmeClipStack_t clipStack;
	m_pChannelsClip->BuildClipStack( &clipStack, m_pMovie, m_pShot );
	DmeTime_t localTime = clipStack.ToChildMediaTime( m_CurrentTime, false );

	// Create a control for each channel and add it to the animation set
	CDmeTransformControl *pTransformControl = CreateTransformControl( pRigHandle );
	if ( pTransformControl)
	{
		AddControl( pTransformControl, pchControlGroupPath );

		// By default the channels will be set in play mode, be we want them to be in the same mode as the animation set context
		CDmeChannel *pPositionChannel = pTransformControl->GetPositionChannel();
		if ( pPositionChannel )
		{
			pPositionChannel->SetMode( m_ChannelMode );
			pPositionChannel->SetCurrentTime( localTime );
		}
		CDmeChannel *pOrientationChannel = pTransformControl->GetOrientationChannel();
		if ( pOrientationChannel )
		{
			pOrientationChannel->SetMode( m_ChannelMode );
			pOrientationChannel->SetCurrentTime( localTime );
		}
	}

	// Add the control and channels to the rig
	if ( pRig && pTransformControl )
	{
		pRig->AddElement( pTransformControl, m_pAnimSet );
		pRig->AddElement( pTransformControl->GetPositionChannel(), m_pAnimSet );
		pRig->AddElement( pTransformControl->GetOrientationChannel(), m_pAnimSet );
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Remove the specified rig handle from the animation set and destroy the associated 
// controls and channels.
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::RemoveRigHandle( CDmeRigHandle *pRigHandle ) const
{
	if ( !m_bValid )
		return;

	// Find and channels targeting the transform of the dag node
	CUtlVector< CDmeChannel* > channelList;
	FindAncestorsReferencingElement( pRigHandle->GetTransform(), channelList );

	int nChannels = channelList.Count();
	for ( int iChannel = 0; iChannel < nChannels; ++iChannel )
	{	
		CDmeChannel* pChannel = channelList[ iChannel ];

		// Destroy the control associated with the channel
		CDmElement* pControl = pChannel->GetFromElement();
		if ( pControl )
		{
			m_pAnimSet->RemoveControl( pControl );
			DestroyElement( pControl );
		}

		// Remove the channel from the clip
		m_pChannelsClip->RemoveChannel( pChannel );

		// Remove the channel from the rig it may be associated with
		CDmeRig::RemoveElementFromRig( pChannel );

		// Destroy the channel
		DestroyElement( pChannel );
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create a transform control of the specified type for the provided dag node and attach
// it to the specified channel.
//-------------------------------------------------------------------------------------------------
CDmeTransformControl *CSFMAnimSetScriptContext::CreateTransformControl( CDmeDag *pDag ) const
{
	if ( pDag == NULL )
		return NULL;

	return CreateTransformControlAndChannels( pDag->GetName(), pDag->GetTransform(), m_pChannelsClip, m_pChannelsClip, m_pAnimSet, false );
}


//-------------------------------------------------------------------------------------------------
// Add the specified constraint to the animation set
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::AddConstraint( CDmeRigBaseConstraintOperator *pConstraint, CDmeRig *pRig, const char *pchControlGroupPath  ) const
{	
	// Make sure the context has been initialized and the input is valid.
	if ( !m_bValid || ( pConstraint == NULL ) )
		return;

	// Create the channels for any of the constraint targets which no not already have weight channels.
	CreateWeightChannels( pConstraint, pRig );

	// Create a control for each of the channels and add it to the animation set
	const CDmaElementArray< CDmeConstraintTarget > &targetList = pConstraint->GetTargets();
	int nTargets = targetList.Count();
	for ( int iTarget = 0; iTarget < nTargets; ++iTarget )
	{		
		CDmeConstraintTarget *pTarget = targetList[ iTarget ];
		if ( pTarget == NULL )
			continue;

		CDmeChannel *pChannel = pTarget->FindWeightChannel();
		if ( pChannel == NULL )
			continue;

		// Construct the name for the new control
		CDmElement *pControl = CreateWeightControl( pConstraint->GetName(), pTarget, pChannel, true );
		if ( pControl )
		{
			CFmtStr groupPathName;
			if ( ( pchControlGroupPath != NULL ) && pchControlGroupPath[ 0 ] )
			{
				groupPathName.sprintf( "%s/%s", pchControlGroupPath, pConstraint->GetName() );
			}
			else
			{
				CDmElement *pControlGroup = NULL;
				const CDmeDag *pSlaveDag = pConstraint->GetSlave();

				if ( pSlaveDag )
				{				
					CDmeTransformControl *pTransformControl = pSlaveDag->FindTransformControl();
					if ( pTransformControl )
					{
						pControlGroup = FindReferringElement< CDmeControlGroup >( pTransformControl, "controls" );
					}
				}

				if ( pControlGroup )
				{
					groupPathName = pControlGroup->GetName();
				}
				else
				{
					groupPathName = pConstraint->GetName();
				}
			}

			AddControl( pControl, groupPathName );

			// Add the control to the active rig
			if ( pRig )
			{
				pRig->AddElement( pControl, m_pAnimSet );
			}
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Create the weight channels for the specified constraint
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::CreateWeightChannels( CDmeRigBaseConstraintOperator *pConstraint, CDmeRig *pRig ) const
{
	const CDmaElementArray< CDmeConstraintTarget > &targetList = pConstraint->GetTargets();
	
	int nTargets = targetList.Count();
	for ( int iTarget = 0; iTarget < nTargets; ++iTarget )
	{
		CDmeConstraintTarget *pTarget = targetList[ iTarget ];
		if ( pTarget == NULL )
			continue;

		// Check to see if the target already has a weight channel.
		if ( pTarget->FindWeightChannel() != NULL )
			continue;

		CDmeDag *pDag = pTarget->GetDag();
		if ( pDag == NULL )
			continue;
		
		// Create the weight channel
		char name[ 256 ];
		V_snprintf( name, sizeof( name ), "%s - %s targetWeight", pConstraint->GetName(), pDag->GetName() );
		CDmeChannel *pWeightChannel = CreateElement< CDmeChannel >( name, m_pChannelsClip->GetFileId() );
		pWeightChannel->SetMode( m_ChannelMode );
		pWeightChannel->SetOutput( pTarget->GetWeightAttribute() );

		// Add the channel to the clip
		m_pChannelsClip->m_Channels.AddToTail( pWeightChannel );

		// Add the channel to the rig
		if ( pRig )
		{
			pRig->AddElement( pWeightChannel, m_pAnimSet );
		}

		// Create the log and add a single key at the correct value
		CDmeTypedLog< float > *pWeightLog = pWeightChannel->CreateLog< float >();
		pWeightLog->SetKey( DMETIME_ZERO, pTarget->GetWeight() );
	}
}


//-------------------------------------------------------------------------------------------------
// Create a control for the specified weight channel and add it to the animation set
//-------------------------------------------------------------------------------------------------
CDmElement *CSFMAnimSetScriptContext::CreateWeightControl( const char *pBaseName, CDmeConstraintTarget *pTarget, CDmeChannel *pWeightChannel, bool rig ) const
{	
	if ( pTarget == NULL )
		return NULL;

	CDmeDag *pDag = pTarget->GetDag();
	if ( pDag == NULL )
		return NULL;

	// Construct the name to be given to the control
	char name[ 256 ];
	V_snprintf( name, sizeof( name ), "%s - %s weight", pBaseName, pDag->GetName() );

	// Check to see if the control is already in the animation set, if so just return it.
	CDmElement *pControl = m_pAnimSet->FindControl( name );
	if ( pControl )
		return pControl;

	// If the control was not in the animation set create it.
	pControl = CreateElement< CDmElement >( name, m_pAnimSet->GetFileId() );
		
	if ( pControl )
	{
		// Initialize the control
		pControl->SetValue< float >( "value", pTarget->GetWeight() );
		pControl->SetValue( "channel", pWeightChannel );
		pWeightChannel->SetInput( pControl, "value" );

		// Add the control to the animation set
		m_pAnimSet->AddControl( pControl );		
	}

	return pControl;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add a control with the specified name at the specified location to the animation set.
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::AddControl( CDmElement *pControl, const char *pchGroupPath ) const 
{
	CDmeControlGroup *pGroup = NULL;

	if ( pchGroupPath )
	{
		const char *pChar = pchGroupPath;
		char groupName[ MAX_PATH ];

		while ( *pChar )
		{
			// Skip all leading '/' or '\'
			while ( *pChar == '/' || *pChar == '\\' )
			{
				++pChar;
			}

			// Copy the current section of the path into the group name 
			int i = 0;
			while ( *pChar && *pChar != '/' && *pChar != '\\' )
			{
				if ( i < MAX_PATH )
				{
					groupName[ i++ ] = *pChar++;
				}
			}
			groupName[ i ] = 0;
			
			// Find or create the new group if the name is not empty
			if ( i > 0 )
			{
				pGroup = m_pAnimSet->FindOrAddControlGroup( pGroup, groupName );
			}
		}
	}

	// Add the control to the current group of the animation set
	if ( pGroup == NULL )
	{
		pGroup = m_pAnimSet->GetRootControlGroup();
	}

	if ( pGroup )
	{
		pGroup->AddControl( pControl );
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Find any dag node within the animation set with the specified name
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMAnimSetScriptContext::FindDagNode( const char *pchName ) const
{
	CDmeDag *pDagNode = NULL;

	if ( m_pAnimSet )
	{
		CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( m_pAnimSet->FindControl( pchName ) );
		if ( pTransformControl )
		{
			pDagNode = pTransformControl->GetDag();
		}
	}

	return pDagNode;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Find the dag node associated with the specified bone.
//-------------------------------------------------------------------------------------------------
CDmeDag *CSFMAnimSetScriptContext::FindBoneDag( const char *pchBoneName ) const
{
	if ( m_pStudioHdr == NULL )
		return NULL;

	int index = FindBoneIndex( m_pStudioHdr, pchBoneName );
	if ( index < 0 )
		return NULL;

	CDmeTransform *pBoneTransform = m_pGameModel->GetBone( index );
	if ( pBoneTransform == NULL )
		return NULL;

	return pBoneTransform->GetDag();
}



//-------------------------------------------------------------------------------------------------
// Purpose: Set the channel operation mode for all of the channels in the the clip associated with 
// the animation set
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::SetChannelMode( ChannelMode_t mode )
{
	if ( !m_bValid )
		return;

	m_ChannelMode = mode;
	m_pChannelsClip->SetChannelMode( m_ChannelMode );

	// If setting the mode to play operate the channels so the values driven by 
	// the channels are restore to the values in the channel immediately.
	if ( m_ChannelMode == CM_PLAY || m_ChannelMode == CM_RECORD )
	{
		m_pChannelsClip->PlayChannels();
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Set the current time and update the time of the channels in the animation set.
//-------------------------------------------------------------------------------------------------
void CSFMAnimSetScriptContext::SetCurrentTime( DmeTime_t time )
{
	if ( time != m_CurrentTime )
	{
		m_CurrentTime = time;
		
		// Build the clip stack for local channels
		DmeClipStack_t clipStack;
		m_pChannelsClip->BuildClipStack( &clipStack, m_pMovie, m_pShot );

		int nChannels = m_pChannelsClip->m_Channels.Count();
		for ( int iChannel = 0; iChannel < nChannels; ++iChannel )
		{
			CDmeChannel *pChannel = m_pChannelsClip->m_Channels[ iChannel ];
			if ( pChannel == NULL )
				continue;
			
			// Convert the global time to the local time of the channel
			DmeTime_t localTime = clipStack.ToChildMediaTime( time, false );
			
			// Set the channel time and play the channel at the
			// specified time if it is in playback or record mode.
			pChannel->SetCurrentTime( localTime );
			if ( ( m_ChannelMode == CM_PLAY ) || ( m_ChannelMode == CM_RECORD ) )
			{
				pChannel->Play();
			}
		}

	}
}

