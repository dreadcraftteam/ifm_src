//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//

#include "cbase.h"
#include "tier1/KeyValues.h"
#include "AnimSetAttributeSliderPanel.h"
#include "AnimationSetEditor.h"
#include "ClipEditorTimelinePage.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmetransformcontrol.h"
#include "MovieDoc.h"
#include "MovieMaker.h"
#include "dme_controls/dmecontrols_utils.h"
#include "dme_controls/BaseAnimSetPresetFaderPanel.h"
#include "dme_controls/attributeslider.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "sfmobjects/grapheditor.h"
#include "dmeutils/dmanimutils.h"
#include "vstdlib/random.h"
#include "dmepuppet.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

enum
{
	// Just some arbitrary number that we're not likely to see in another .lib or the main app's code
	UNDO_CHAIN_MOUSEWHEEL_ATTRIBUTE_SLIDER = 9876,
};

CAnimSetAttributeSliderPanel::CAnimSetAttributeSliderPanel( vgui::Panel *parent, char const *className, CBaseAnimationSetEditor *editor ) :
	BaseClass( parent, className, editor ),
	m_bRecordVisibleSliders( false ),
	m_bInCurveEditOperation( false ),
	m_nActiveControlSetMode( -1 ),
	m_pDoc( NULL )
{
	g_pMovieMaker->AddDocumentChangedListener( this );
	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->AddControlSelectionChangedListener( this );
	}
}

CAnimSetAttributeSliderPanel::~CAnimSetAttributeSliderPanel()
{
	if ( g_pMovieMaker->GetAnimationSetController() )
	{
		g_pMovieMaker->GetAnimationSetController()->RemoveControlSelectionChangedListener( this );
	}
}


template< typename T >
Vector GetVectorValue( const T &val )
{
	return vec3_origin;
}

template<>
Vector GetVectorValue( const Vector &val )
{
	return val;
}

template< typename T >
Quaternion GetQuaternionValue( const T &val )
{
	return quat_identity;
}

template<>
Quaternion GetQuaternionValue( const Quaternion &val )
{
	return val;
}


template< class T >
void CAnimSetAttributeSliderPanel::_StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const T& value )
{
	CUndoScopeGuard guard( UNDO_CHAIN_MOUSEWHEEL_ATTRIBUTE_SLIDER, "Set Slider Value" );

	
	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( control );

	switch( type )
	{
	case ANIM_CONTROL_VALUE:
		Assert( !IsStereoControl( control ) );
		control->SetValue< T >( "value", value, false );
		break;
	case ANIM_CONTROL_VALUE_LEFT:
		Assert( IsStereoControl( control ) );
		control->SetValue< T >( "leftValue", value, false );
		break;
	case ANIM_CONTROL_VALUE_RIGHT:
		Assert( IsStereoControl( control ) );
		control->SetValue< T >( "rightValue", value, false );
		break;
	case ANIM_CONTROL_TXFORM_POSITION:
		Assert( pTransformControl );
		if ( pTransformControl )
		{
			Vector currentPosition = pTransformControl->GetPosition();
			Vector newPosition = GetVectorValue( value );

			matrix3x4_t transformMatrix;
			SetIdentityMatrix( transformMatrix );
			PositionMatrix( newPosition - currentPosition, transformMatrix );
			pTransformControl->SetManipulationTransform( transformMatrix );
			pTransformControl->SetPosition( newPosition );
		}
		break;
	case ANIM_CONTROL_TXFORM_ORIENTATION:
		Assert( pTransformControl );
		if ( pTransformControl )
		{
			Quaternion currentOrientation = pTransformControl->GetOrientation();
			Quaternion newOrientation = GetQuaternionValue( value );
			
			Quaternion invCurrent;
			Quaternion deltaRotation;
			QuaternionInvert( currentOrientation, invCurrent );
			QuaternionMult( invCurrent, newOrientation, deltaRotation );
			
			matrix3x4_t transformMatrix;
			QuaternionMatrix( deltaRotation, transformMatrix );
					
			pTransformControl->SetManipulationTransform( transformMatrix );
			pTransformControl->SetOrientation( newOrientation );
		}
		break;
	}

	CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
	GetChannelsForControl( control, ctrlChannels );

	RecordingState_t rs = g_pMovieMaker->GetRecordingState();

	if ( rs == AS_CURVEEDIT )
	{
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{		
			CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
			if ( pDoc )
			{
				DmeTime_t keyTime = pDoc->GetTime();
				CUtlVector< CDmeChannel* > channelList;
				FindAncestorsReferencingElement( control, channelList );
				pGraphEditor->SetKeysForChannels( channelList, keyTime, true );			
			}
		}
	}
	else
	{
		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		params.SetRecordingMode( RECORD_ATTRIBUTESLIDER );

		g_pChannelRecordingMgr->StartModificationLayer( &params );
		g_pChannelRecordingMgr->StartLayerRecording( "Dragging Sliders" );

		// Rebase type
		int nChannelBase = type;
		if ( nChannelBase >= ANIM_CONTROL_TXFORM_POSITION )
		{
			nChannelBase -= ANIM_CONTROL_TXFORM_POSITION;
		}

		g_pChannelRecordingMgr->AddChannelToRecordingLayer( ctrlChannels[ nChannelBase ], LOG_COMPONENTS_ALL, m_pDoc->GetCurrentMovie(), GetController()->GetAnimationSetClip() );

		SetTimeSelectionParametersForRecordingChannels();

		// This is a bit of a hack, but we need "record" to get called
		for ( int i = 0; i < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++i )
		{
			if ( ctrlChannels[ i ] )
			{
				ctrlChannels[ i ]->Operate();
			}
		}

		// Finalize any previously recording layers!!!
		g_pChannelRecordingMgr->FinishLayerRecording( params.m_flThreshold );
		g_pMovieMaker->OnLayerRecordingFinished();
	}

	CMovieDoc *doc = g_pMovieMaker->GetDocument();
	if ( doc )
	{
		doc->RefreshEngineWindow();
	}
}

void CAnimSetAttributeSliderPanel::StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const float &flValue )
{
	_StampValueIntoLogs( control, type, flValue );
}

void CAnimSetAttributeSliderPanel::StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const Vector &vecValue )
{
	if ( type == ANIM_CONTROL_TXFORM_ORIENTATION )
	{
		// If we are curve editing mode and given a vector value for a rotation we don't want to convert it into
		// a quaternion directly, instead we want to tell the graph editor to set a key on each component of the 
		// Euler curve and then perform its normal update process to convert back to quaternion.
		if ( g_pMovieMaker->GetRecordingState() == AS_CURVEEDIT )
		{
			CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( control );
			if ( pTransformControl )
			{
				CUndoScopeGuard guard( UNDO_CHAIN_MOUSEWHEEL_ATTRIBUTE_SLIDER, "Set Slider Value" );

				CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
				if ( pGraphEditor )
				{		
					CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
					if ( pDoc )
					{	
						DmeTime_t keyTime = pDoc->GetTime();
						CDmeChannel *controlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
						GetChannelsForControl( control, controlChannels );

						CDmeChannel *pOrientChannel = controlChannels[ LOG_PREVIEW_ORIENTATION ];
						if ( pOrientChannel )
						{				
							pGraphEditor->SetValuesForChannel( pOrientChannel, keyTime, vecValue.Base(), 3 );
						}
					}
				}
			}
		}
		else
		{
			QAngle angValue( vecValue.x, vecValue.y, vecValue.z );
			Quaternion qValue;
			AngleQuaternion( angValue, qValue );
			_StampValueIntoLogs( control, type, qValue );
		}
	}
	else
	{
		_StampValueIntoLogs( control, type, vecValue );
	}
}

void CAnimSetAttributeSliderPanel::StampValueIntoLogs( CDmElement *control, AnimationControlType_t type, const Quaternion &qValue )
{
	_StampValueIntoLogs( control, type, qValue );
}

void CAnimSetAttributeSliderPanel::GetTypeInValueForControl( CDmElement *pControl, bool bOrientation, AttributeValue_t &controlValue, const AttributeValue_t &sliderValue )
{
	BaseClass::GetTypeInValueForControl( pControl, bOrientation, controlValue, sliderValue );

	RecordingState_t recordingState = g_pMovieMaker->GetRecordingState();
	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );

	if ( ( recordingState == AS_CURVEEDIT ) && pTransformControl && bOrientation )
	{	
		CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
		if ( pGraphEditor )
		{
			CDmeChannel *controlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
			GetChannelsForControl( pControl, controlChannels );

			CDmeChannel *pOrientChannel = controlChannels[ LOG_PREVIEW_ORIENTATION ];
			if ( pOrientChannel )
			{							
				DmeTime_t currentTime = m_pDoc->GetTime();
				pGraphEditor->GetValuesForChannel( pOrientChannel, currentTime, controlValue.m_Vector.Base(), 3 );
			}
		}
	}	
}


bool CAnimSetAttributeSliderPanel::ApplySliderValues( bool force )
{
	if ( !m_pController->GetAnimationSetClip() )
		return false;

	if ( !m_pDoc )
		return false;

	bool bPreviouslyDragged = m_pController->IsPresetFaderBeingDragged();

	force = force || ( m_nActiveControlSetMode == CM_RECORD ) || bPreviouslyDragged;

	float flIntensity = bPreviouslyDragged ? m_pController->GetPreviousPresetAmount() : 1.0f;
	g_pChannelRecordingMgr->SetIntensityOnAllLayers( flIntensity );

	bool bTimeAdvancing = !m_pDoc->IsPaused();
	if ( bTimeAdvancing && force )
	{
		g_pChannelRecordingMgr->SetRecordingMode( bPreviouslyDragged ? RECORD_PRESET : RECORD_ATTRIBUTESLIDER );
		SetTimeSelectionParametersForRecordingChannels();
	}

	if ( m_nActiveControlSetMode == CM_RECORD ) 
	{
		g_pChannelRecordingMgr->UpdateTimeAdvancing( m_pDoc->IsPaused(), m_pDoc->GetTime() );

		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		g_pChannelRecordingMgr->UpdateRecordingTimeSelectionTimes( params );
	}

	bool valuesChanged = BaseClass::ApplySliderValues( force );

	if ( valuesChanged && m_pDoc )
	{
		DmeTime_t previewTime = m_pDoc->GetTime();

		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );

		// Don't preview in curve edit mode
		RecordingState_t recordingState = g_pMovieMaker->GetRecordingState();
		if ( recordingState != AS_CURVEEDIT )
		{
			// If the preview time is outside the time selection reset it to be the middle of the time selection, unless
			// time is advancing, in which case we want to allow it to be outside the time selection otherwise recording 
			// with with time running does not work correctly when the time is outside the time selection.
			if ( !params.IsTimeAdvancing() )
			{			
				if ( ( previewTime <= params.m_nTimes[ 0 ] && previewTime < params.m_nTimes[ 1 ] ) ||
					 ( previewTime >= params.m_nTimes[ 3 ] && previewTime > params.m_nTimes[ 2 ] ) )
				{
					previewTime = ( params.m_nTimes[ 1 ] + params.m_nTimes[ 2 ] ) * 0.5f;
					g_pChannelRecordingMgr->UpdateRecordingChannelHeadPositions( previewTime );
				}
			}

			m_pDoc->StartPreviewing( previewTime, true );
		}
		m_pDoc->RefreshEngineWindow();
	}
	return true;
}

void CAnimSetAttributeSliderPanel::SetTimeSelectionParametersForRecordingChannels()
{
	CBaseAnimSetPresetFaderPanel *pPresets = m_hEditor->GetPresetFader();
	if ( !pPresets )
	{
		Assert( 0 );
		return;
	}

	FaderPreview_t fader;
	pPresets->GetPreviewFader( fader );
	if ( !fader.values )
		return;

	if ( m_pController->HasPresetSliderChanged() )
	{
		SetupForPreset( fader );
	}

	int c = g_pChannelRecordingMgr->GetLayerRecordingChannelCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeChannel *ch = g_pChannelRecordingMgr->GetLayerRecordingChannel( i );
		if ( !ch )
			continue;

		CDmElement *pControl = ch->GetFromElement();
		if ( !pControl )
			continue;

		CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
		GetChannelsForControl( pControl, ctrlChannels );
		for ( int j = 0 ; j < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++j )
		{
			if ( ch != ctrlChannels[ j ] )
				continue;

			const CDmAttribute *pPresetValue = NULL;
			const CDmAttribute *pPresetTimes = NULL;
			int faderIndex = fader.values->Find( pControl->GetHandle() );
			if ( faderIndex != fader.values->InvalidIndex() )
			{
				AnimationControlAttributes_t &val = (*fader.values)[ faderIndex ];
				int nControlType = IsTransformControl( pControl ) ? j + ANIM_CONTROL_TXFORM_POSITION : j;
				pPresetValue = val.m_pValueAttribute[ nControlType ];
				pPresetTimes = val.m_pTimesAttribute[ nControlType ];
			}

			g_pChannelRecordingMgr->SetPresetValue( ch, pPresetValue, pPresetTimes );
			break;
		}
	}
}


void DisableOverrideParent( CDmeChannel *pChannel )
{
	if ( pChannel == NULL )	
		return;
		
	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pChannel->GetFromElement() );
	if ( pTransformControl  )
	{
		CDmAnimUtils::ToggleOverrideParent( pTransformControl->GetDag(), false );
	}
}

void EnableOverrideParent( CDmeChannel *pChannel )
{
	if ( pChannel == NULL )	
		return;
		
	CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pChannel->GetFromElement() );
	if ( pTransformControl  )
	{
		CDmAnimUtils::ToggleOverrideParent( pTransformControl->GetDag(), true );
	}
}


void CAnimSetAttributeSliderPanel::ActivateControlSetInMode( int mode, int otherChannelsMode, int hiddenChannelsMode, CAttributeSlider *whichSlider /*= NULL*/, bool recordVisible /*= false*/ )
{
	if ( !m_pController->GetAnimationSetClip() )
		return;

	bool updateChannelsModeChanged = m_nActiveControlSetMode != mode;
	bool addRecordVisible = ( ( mode == CM_RECORD ) && ( recordVisible == true ) && ( m_bRecordVisibleSliders == false ) );
	if ( !updateChannelsModeChanged && !addRecordVisible )
		return;

	int previousMode = m_nActiveControlSetMode;
	m_nActiveControlSetMode = mode;
	m_bRecordVisibleSliders = recordVisible && ( mode == CM_RECORD );

	if ( ( previousMode == CM_RECORD ) && updateChannelsModeChanged )
	{
		DmeLog_TimeSelection_t params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		g_pChannelRecordingMgr->FinishLayerRecording( params.m_flThreshold );
		g_pMovieMaker->OnLayerRecordingFinished();

		// Make sure the modification layer is updated after competing the drag of a slider. This fixes
		// an issue where the recording of a slider over time would not be updated properly on completion.
		g_pChannelRecordingMgr->SetModificationLayerDirty();
	}

	DmeTime_t tHeadShotTime = GetController()->GetHeadTimeInShotTime();

	ChannelMode_t channelMode = ( ChannelMode_t )mode;

	// Build the list of channels to alter
	CUtlVector< ModifyChannel > updateChannels;
	CUtlVector< ModifyChannel > otherChannels;
	CUtlVector< ModifyChannel > hiddenChannels;

	CDisableUndoScopeGuard guard;

	FaderPreview_t fader;
	if ( CBaseAnimSetPresetFaderPanel *pPresets = m_hEditor->GetPresetFader() )
	{
		pPresets->GetPreviewFader( fader );
	}

	int nSliders = m_SliderList.Count();
	for ( int i = 0; i < nSliders; ++i )
	{
		CAttributeSlider *slider = m_SliderList[ i ];
		Assert( slider );
		if ( !slider )
			continue;

		CDmElement *ctrl = slider->GetControl();
		if ( !ctrl )
			continue;

		CDmeChannel *ctrlChannels[ LOG_PREVIEW_MAX_CHANNEL_COUNT ];
		GetChannelsForControl( ctrl, ctrlChannels );

		bool bTransform = IsTransformControl( ctrl );
		if ( bTransform )
		{
			int nChannelIndex = slider->IsOrientation() ? LOG_PREVIEW_ORIENTATION : LOG_PREVIEW_POSITION;

			if ( !ctrlChannels[ nChannelIndex ] )
				continue;

			CUtlVector< ModifyChannel > *useArray = NULL;

			// now characterize it
			bool hidden = ( !slider->IsVisible() || ( slider->VisibleComponents() == LOG_COMPONENTS_NONE ) );
			if ( hidden )
			{
				useArray = &hiddenChannels;
			}
			else
			{
				if ( !whichSlider || slider == whichSlider )
				{
					bool bFound = !fader.values || fader.values->Count() == 0 || fader.values->Find( ctrl->GetHandle() ) != fader.values->InvalidIndex();
					if ( bFound )
					{
						useArray = &updateChannels;
					}
					else
					{
						useArray = &otherChannels;
					}
				}
				else
				{
					useArray = &otherChannels;
				}
			}

			useArray->AddToTail( ModifyChannel( ctrlChannels[ nChannelIndex ], slider->VisibleComponents() ) );
		}
		else
		{
			for ( int j = 0 ; j < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++j )
			{								    
				CDmeChannel *pChannel = ctrlChannels[ j ];
				if ( pChannel == NULL )
					continue;

				CUtlVector< ModifyChannel > *useArray = NULL;;

				// now characterize it
				bool hidden = !slider->IsVisible();
				if ( hidden )
				{
					useArray = &hiddenChannels;
				}
				else
				{
					if ( !whichSlider || slider == whichSlider || m_bRecordVisibleSliders )
					{
						bool bFound = !fader.values || fader.values->Count() == 0 || fader.values->Find( ctrl->GetHandle() ) != fader.values->InvalidIndex();
						if ( bFound )
						{
							useArray = &updateChannels;
						}
						else
						{
							useArray = &otherChannels;
						}
					}
					else
					{
						useArray = &otherChannels;
					}
				}

				useArray->AddToTail( ModifyChannel( ctrlChannels[ j ], slider->VisibleComponents() ) );
			}
		}
	}

	if ( updateChannels.Count() == 0 )
	{
		m_nActiveControlSetMode = previousMode;
		m_bRecordVisibleSliders = false;
	}

	guard.Release();

	int c = updateChannels.Count();
	if ( c > 0 )
	{
		if ( channelMode == CM_RECORD )
		{
			DmeLog_TimeSelection_t	params;
			g_pMovieMaker->GetActiveTimeSelectionParams( params );
			params.SetRecordingMode( ( NULL == whichSlider ) ? RECORD_PRESET : RECORD_ATTRIBUTESLIDER );

			// If the procedural type is drop only operate on an existing modification layer, do not create a new one.
			if ( updateChannelsModeChanged )
			{
				bool createLayer = ( fader.nProceduralType != PROCEDURAL_PRESET_DROP_LAYER );
				g_pChannelRecordingMgr->StartModificationLayer( &params, createLayer );

				if ( ( fader.nProceduralType == PROCEDURAL_PRESET_NOT ) || ( fader.nProceduralType == PROCEDURAL_PRESET_DEFAULT_CROSSFADE ) )
				{
					g_pChannelRecordingMgr->StartLayerRecording( "Dragging Sliders", fader.values, tHeadShotTime, fader.nProceduralType, RECORD_OPERATION_FLAG_PRESET, DisableOverrideParent, EnableOverrideParent );
				}
				else
				{	
					int nOperationFlags = RECORD_OPERATION_FLAG_PRESET;
					nOperationFlags |= ( fader.nProceduralType == PROCEDURAL_PRESET_PASTE ) ? RECORD_OPERATION_FLAG_REBASE_TIME | RECORD_OPERATION_FLAG_REVEAL : 0;
					g_pChannelRecordingMgr->StartLayerRecording( "Dragging Sliders", NULL, tHeadShotTime, fader.nProceduralType, nOperationFlags );
				}
			}

			for ( int i = 0; i < c; ++i )
			{
				if ( updateChannels[ i ].m_pChannel->GetMode() != CM_RECORD )
				{
					// THIS PUTS THEM INTO CM_RECORD
					g_pChannelRecordingMgr->AddChannelToRecordingLayer( updateChannels[ i ].m_pChannel, updateChannels[ i ].m_nComponentFlags, m_pDoc->GetCurrentMovie(), GetController()->GetAnimationSetClip() );
				}
			}

			SetTimeSelectionParametersForRecordingChannels();
		}
		else
		{
			// Don't create undo records for this
			CDisableUndoScopeGuard guard;
			for ( int i = 0; i < c; ++i )
			{
				updateChannels[ i ].m_pChannel->SetMode( channelMode );
			}
		}
	}

	c = otherChannels.Count();
	if ( c > 0 )
	{
		// Don't create undo records for this
		CDisableUndoScopeGuard guard;

		for ( int i = 0; i < c; ++i )
		{
			// These should never go into record!!!
			Assert( (ChannelMode_t)otherChannelsMode != CM_RECORD );
			otherChannels[ i ].m_pChannel->SetMode( (ChannelMode_t)otherChannelsMode );
		}
	}

	c = hiddenChannels.Count();
	if ( c > 0 )
	{
		// Don't create undo records for this
		CDisableUndoScopeGuard guard;

		// For now these should only be able to go into Playback
		//Assert( (ChannelMode_t)hiddenChannelsMode == CM_PLAY );

		for ( int i = 0; i < c; ++i )
		{
			hiddenChannels[ i ].m_pChannel->SetMode( (ChannelMode_t)hiddenChannelsMode );
		}
	}
}

void CAnimSetAttributeSliderPanel::UpdateControlSetMode( bool changingvalues, bool previewing, CAttributeSlider *dragSlider )
{
	switch ( m_pController->GetRecordingState() )
	{
	default:
		Assert( 0 );
		break;
	case AS_OFF:
		{
			ActivateControlSetInMode( CM_OFF, CM_OFF, CM_OFF, NULL );
		}
		break;
	case AS_CURVEEDIT:
		{
			if ( changingvalues )
			{
				if ( m_bInCurveEditOperation == false )
				{		
					if ( StartCurveEditing( dragSlider ) )
					{
						m_bInCurveEditOperation = true;
						
						// For curve editing we are just calling
						// this for the preset setup it performs.
						SetTimeSelectionParametersForRecordingChannels();
					}
				}
			}

			if ( m_bInCurveEditOperation )
			{				
				ActivateControlSetInMode( CM_PASS, CM_PLAY, CM_PLAY, NULL );

				// If changingvalues is false finish the operation and set m_bCurveEditOperation 
				// to false. If changingvalues is true update the operation and continue.
				UpdateCurveEditing( dragSlider, !changingvalues );
				m_bInCurveEditOperation = changingvalues;
			}
			else
			{
				ActivateControlSetInMode( CM_PLAY, CM_PLAY, CM_PLAY, NULL );
			}
		}
		break;
	case AS_RECORD:
		{
			if ( changingvalues )
			{
				bool recordVisible = m_pController->GetDominantSliderIndex() >= 0;
				ActivateControlSetInMode( CM_RECORD, CM_PLAY, CM_PLAY, dragSlider, recordVisible );
			}
			else if ( previewing )
			{
				ActivateControlSetInMode( CM_PASS, CM_PLAY, CM_PLAY, dragSlider );
			}
			else
			{
				ActivateControlSetInMode( CM_PLAY, CM_PLAY, CM_PLAY, dragSlider );
			}
		}
		break;
	case AS_PLAYBACK:
		{
			// Put things into playback, except if dragging a slider, to preview
			if ( changingvalues || previewing )
			{
				ActivateControlSetInMode( CM_PASS, CM_PLAY, CM_PLAY, NULL );
			}
			else
			{
				ActivateControlSetInMode( CM_PLAY, CM_PLAY, CM_PLAY, NULL );
			}
		}
		break;
	case AS_PREVIEW:
		{
			// Put things into passthru
			ActivateControlSetInMode( CM_PASS, CM_PASS, CM_PLAY, NULL );
		}
		break;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *data - 
//-----------------------------------------------------------------------------
void CAnimSetAttributeSliderPanel::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}


//-----------------------------------------------------------------------------
// Purpose: Update the current animation set group and construct the associated
// sliders.
//-----------------------------------------------------------------------------
void CAnimSetAttributeSliderPanel::ChangeAnimationSetClip( CDmeFilmClip *pFilmClip )
{
	BaseClass::ChangeAnimationSetClip( pFilmClip );

	m_nActiveControlSetMode = -1;
	m_bRecordVisibleSliders = false;

	SetupForDefaultPreset();

	// Construct the control dependency map with the controls form all of the animations sets.
	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	CAnimSetControlDependencyMap dependencyMap;
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		dependencyMap.AddAnimationSet( pAnimSet );
	}

	// Find the dependencies for the controls of each slider and construct a list of the corresponding sliders.
	int nSliders = m_SliderList.Count();
	for ( int iSlider = 0; iSlider < nSliders; ++iSlider )
	{
		CAttributeSlider *pSlider = m_SliderList[ iSlider ];
		if ( pSlider == NULL )
			continue;

		pSlider->ClearDependencies();

		CDmElement *pControl = pSlider->GetControl();
		if ( pControl == NULL )
			continue;

		const CUtlVector< const CDmElement * > *pControlDependencies = dependencyMap.GetControlDepndencies( pControl );
		if ( pControlDependencies )
		{	
			int nDependencies = pControlDependencies->Count();
			for ( int iDep = 0; iDep < nDependencies; ++iDep )
			{
				const CDmElement *pDepElement = pControlDependencies->Element( iDep );
				CAttributeSlider *pSliderDependency = FindSliderForControl( pDepElement );
				pSlider->AddDependency( pSliderDependency );
			}
		}
		
	}
}

void CAnimSetAttributeSliderPanel::OnControlSelectionChanged()
{
	BaseClass::OnControlSelectionChanged();

	// Force mode to recompute
	m_nActiveControlSetMode = -1;
	m_bRecordVisibleSliders = false;
}

void CAnimSetAttributeSliderPanel::OnThink()
{
	BaseClass::OnThink();

	GetController()->PerformRecomputePreview();
}


//-----------------------------------------------------------------------------
// Purpose: Initialize the default attributes that are needed in order for the 
// default preset slider to work properly.
//-----------------------------------------------------------------------------
void CAnimSetAttributeSliderPanel::SetupForDefaultPreset()
{
	CDisableUndoScopeGuard disableUndoSG;

	CAnimSetGroupAnimSetTraversal traversal( m_pController->GetAnimationSetClip() );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		// Update the default values for all of the transform controls in 
		// the animation set that are associated with bones in the model.
		if ( pAnimSet )
		{
			pAnimSet->UpdateTransformDefaults();
		}
	}

	// TODO - move the following code into CDmeAnimationSet::UpdateTransformDefaults
	// also, figure out whether the viewtarget default should depend only on rootTransform (its parent) or head/eyes

	// The default value for the view target is special case that is calculated as position 
	// relative to the eyes attachment point, so it must be handled separately.
	traversal.Reset( m_pController->GetAnimationSetClip() );
	while ( CDmeAnimationSet* pAnimSet = traversal.Next() )
	{
		if ( pAnimSet == NULL )
			continue;

		// Get the game model associated with the animation set
		CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
		if ( pGameModel == NULL )
			continue;

		// Find the puppet which is associated with the game model, this is needed to find the default view target
		// position, so if a puppet cannot be found there is not point in trying to update the view target default.
		CDmePuppet *pPuppet = m_pDoc->FindPuppetFromGameModel( pGameModel );
		if ( pPuppet == NULL )
			continue;
		
		// Get the view target transform specified by the game model.
		CDmeTransform *pViewTargetTransform = NULL;
		CDmeDag *pViewTargetDag = pGameModel->GetValueElement< CDmeDag >( "viewTargetDag" );
		if ( pViewTargetDag == NULL )
			continue;

		// Get the transform of the view target dag, if it is not valid then nothing can be done.
		pViewTargetTransform = pViewTargetDag->GetTransform();
		if ( pViewTargetTransform == NULL )
			continue;

		// Check to see if the view target is a child of the game model or an independent 
		// dag, if not it should not be modified as it is part of some other hierarchy.
		CDmeDag *pParent = NULL;
		int childIndex = pGameModel->FindChild( pParent, pViewTargetDag );
		if ( ( childIndex < 0 ) && ( pViewTargetDag->GetParent() != NULL ) )
			continue;		
			
		// Find the control in the animation set that drives the view target
		CDmeTransformControl *pTransformControl = pViewTargetDag->FindTransformControl();
	
		// If there are any controls driving the view target, calculate the current
		// default position for the view target and apply this to the controls.
		if ( pTransformControl == NULL )
			continue;

		// Get the world space position of the view target
		Vector viewTargetPositionWS;
		pPuppet->GetDefaultViewTargetPosition( viewTargetPositionWS );
		
		// Convert the world space position into the parent space of the view target so 
		// that it may be used directly as a default position for the view target.
		matrix3x4_t parentToWorld;
		pViewTargetDag->GetParentWorldMatrix( parentToWorld );
		matrix3x4_t worldToParent;
		MatrixInvert( parentToWorld, worldToParent );
		Vector viewTargetPositionLS;
		VectorTransform( viewTargetPositionWS, worldToParent, viewTargetPositionLS );

		pTransformControl->SetDefaultPosition( viewTargetPositionLS );
	}
}

void CAnimSetAttributeSliderPanel::SetupForPreset( FaderPreview_t &fader )
{
	BaseClass::SetupForPreset( fader );

	switch ( fader.nProceduralType )
	{
	default:
		g_pChannelRecordingMgr->SetProceduralTarget( fader.nProceduralType, NULL );
		break;

	case PROCEDURAL_PRESET_REVEAL:
		g_pChannelRecordingMgr->SetProceduralTarget( PROCEDURAL_PRESET_REVEAL, g_pMovieMaker->GetDocument()->GetSnapshotArray() );
		break;

	case PROCEDURAL_PRESET_INOUT:
	case PROCEDURAL_PRESET_SMOOTH:
	case PROCEDURAL_PRESET_JITTER:
	case PROCEDURAL_PRESET_STAGGER:
	case PROCEDURAL_PRESET_SHARPEN:
	case PROCEDURAL_PRESET_SOFTEN:
	case PROCEDURAL_PRESET_PASTE:
	case PROCEDURAL_PRESET_SPLINE:
	case PROCEDURAL_PRESET_HOLD:
	case PROCEDURAL_PRESET_RELEASE:
	case PROCEDURAL_PRESET_STEADY:
	case PROCEDURAL_PRESET_NOT: // needs to be here for animated presets - if none animated, then the list will be empty
		{
			// Choose a random value that will be used for generating random values in the preset data, 
			// this value is constant for the recording layer so that the recording layer can be repeated consistently.
			int randomSeed = RandomInt( 1, 1000 );
			DmeTime_t tHeadShotTime = GetController()->GetHeadTimeInShotTime();
			g_pMovieMaker->GetDocument()->CreateProceduralPresetData( fader.nProceduralType, fader.values, tHeadShotTime, NULL, randomSeed );
			CUtlVector< KeyValues * > &list = m_pDoc->GetProceduralPresetData( fader.nProceduralType );
			g_pChannelRecordingMgr->SetProceduralTarget( fader.nProceduralType, list, randomSeed );
		}
		break;
	}
}

void CAnimSetAttributeSliderPanel::UpdatePreview( char const *pchFormat, ... )
{
	char reason[ 512 ];
	va_list argptr;
	va_start( argptr, pchFormat );
	Q_vsnprintf( reason, sizeof( reason ), pchFormat, argptr );
	va_end( argptr );

	g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ), "%s", reason );
}

void CAnimSetAttributeSliderPanel::DispatchCurve( int nCurveType )
{
	CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage();

	if ( pTimelinePage )
	{
		CDisableNotifyScopeGuard notify;
		pTimelinePage->SetCurveType( nCurveType, true );
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Change curve type\n" );
}



bool CAnimSetAttributeSliderPanel::StartCurveEditing( CAttributeSlider *pSlider )
{
	CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
	if ( pGraphEditor == NULL )
		return false;
	
	bool bValidOperation = false;

	if ( pSlider )
	{
		CDmElement *pControl = pSlider->GetControl();
		if ( pControl )
		{
			bValidOperation = true;
		}
	}
	else 
	{
		CBaseAnimSetPresetFaderPanel *pPresets = m_hEditor->GetPresetFader();
		CPresetSlider *pPresetSlider = NULL;
		if ( pPresets )
		{
			pPresetSlider = pPresets->GetActivePresetSlider();
		}

		if ( pPresetSlider )
		{
			int nType = pPresetSlider->GetProceduralPresetType();
			int nSelectedKeys = pGraphEditor->GetNumSelectedKeys();

			// The graph editor groups procedural presets into three categories, sliders 
			// which drive to a single value may always be used, sliders which interpolate
			// between adjacent values may be used if there are keys selected, and sliders
			// which apply sample data over time that may never be used.
			switch ( nType )
			{
				// Single value presets, always available
				case PROCEDURAL_PRESET_NOT:
				case PROCEDURAL_PRESET_DEFAULT_CROSSFADE:
				case PROCEDURAL_PRESET_ZERO_CROSSFADE:
				case PROCEDURAL_PRESET_HALF_CROSSFADE:
				case PROCEDRUAL_PRESET_ONE_CROSSFADE:
					bValidOperation = true;
					break;
				// Adjacent value presets, require key selection
				case PROCEDURAL_PRESET_IN_CROSSFADE:
				case PROCEDURAL_PRESET_OUT_CROSSFADE:
				case PROCEDURAL_PRESET_HEAD_CROSSFADE:
					bValidOperation = ( nSelectedKeys > 0 );
					break;
				// Sample data blending, never allowed
				default:
					break;
			}
		}
	}

	if ( bValidOperation )
	{
		pGraphEditor->StartOperation();
	}

	return bValidOperation;
}

void CAnimSetAttributeSliderPanel::UpdateCurveEditing( CAttributeSlider *pSlider, bool bFinal )
{
	CGraphEditor *pGraphEditor = g_pMovieMaker->GetGraphEditor();
	if ( pGraphEditor == NULL )
		return;

	if ( bFinal )
	{
		pGraphEditor->FinishOperation();
		return;
	}	

	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc )
	{
		DmeTime_t keyTime = pDoc->GetTime();

		if ( pSlider )
		{			
			CUtlVector< CDmeChannel * > channelList( 0, 4 );
			CDmElement *pControl = pSlider->GetControl();
			if ( pControl )
			{
				FindAncestorsReferencingElement( pControl, channelList );	
				pGraphEditor->SetKeysForChannels( channelList, keyTime, bFinal );
			}
		}
		else
		{	
			int nType = g_pChannelRecordingMgr->GetProceduralType();

			int nSliders = GetSliderCount();
			CUtlVector< CDmeChannel * > channelList( 0, nSliders * 2 );
			CUtlVector< Vector4D > valueList( 0, nSliders * 2 );

			for ( int iSlider = 0; iSlider < nSliders; ++iSlider )
			{
				CAttributeSlider *pSlider = GetSlider( iSlider );
				if ( !pSlider || !pSlider->IsVisible() )
					continue;

				CDmElement *pControl = pSlider->GetControl();
				if ( !pControl )
					continue;	

				const AttributeValue_t &attributeValue = pSlider->GetPreviewFull();

				CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );

				if ( pTransformControl )
				{					
					if ( pSlider->IsOrientation() )
					{
						CDmeChannel *pChannel = pTransformControl->GetOrientationChannel();
						if ( pChannel )
						{
							const Quaternion &orient = attributeValue.m_Quaternion;
							channelList.AddToTail( pChannel );
							valueList.AddToTail( Vector4D( orient.x, orient.y, orient.z, orient.w ) );
						}
					}
					else
					{
						CDmeChannel *pChannel = pTransformControl->GetPositionChannel();
						if ( pChannel )
						{
							const Vector &pos = attributeValue.m_Vector;
							channelList.AddToTail( pChannel );
							valueList.AddToTail( Vector4D( pos.x, pos.y, pos.z, 0 ) );
						}
					}
				}
				else if ( IsStereoControl( pControl ) )
				{
					CDmeChannel *pRightChannel = pControl->GetValueElement< CDmeChannel >( "rightvaluechannel" );
					if ( pRightChannel )
					{
						channelList.AddToTail( pRightChannel );
						valueList.AddToTail( Vector4D( attributeValue.m_pValue[ ANIM_CONTROL_VALUE_RIGHT ], 0, 0, 0 ) );
					}

					CDmeChannel *pLeftChannel = pControl->GetValueElement< CDmeChannel >( "leftvaluechannel" );
					if ( pLeftChannel )
					{
						channelList.AddToTail( pLeftChannel );
						valueList.AddToTail( Vector4D( attributeValue.m_pValue[ ANIM_CONTROL_VALUE_LEFT ], 0, 0, 0 ) );
					}
				}
				else
				{
					CDmeChannel *pChannel = pControl->GetValueElement< CDmeChannel >( "channel" );
					if ( pChannel )
					{
						channelList.AddToTail( pChannel );
						valueList.AddToTail( Vector4D( attributeValue.m_pValue[ ANIM_CONTROL_VALUE ], 0, 0, 0 ) );
					}
				}
			}

			Assert( channelList.Count() == valueList.Count() );

			float flBlendFactor = m_pController->GetPreviousPresetAmount();
			
			DmeLog_TimeSelection_t timeSelction;
			g_pMovieMaker->GetActiveTimeSelectionParams( timeSelction );

			// If there are no selected keys and the preset is not procedural (it is a single value) 
			// then set the key at the current time to the value. If the preset is procedural or 
			// there are selected keys apply the value to the selected keys only.
			int nSelectedKeys = pGraphEditor->GetNumSelectedKeys();
	
			if ( nSelectedKeys == 0 )
			{	
				// Types which should not operate without keys selected should have been filtered by StartCurveEditing()
				pGraphEditor->SetKeysForChannels( channelList, keyTime, bFinal );
			}
			else
			{
				switch ( nType )
				{
					case PROCEDURAL_PRESET_NOT:
					case PROCEDURAL_PRESET_DEFAULT_CROSSFADE:
					case PROCEDURAL_PRESET_ZERO_CROSSFADE:
					case PROCEDURAL_PRESET_HALF_CROSSFADE:
					case PROCEDRUAL_PRESET_ONE_CROSSFADE:
						pGraphEditor->BlendSelectedKeysForChannels( channelList, valueList, flBlendFactor, bFinal );
						break;
					case PROCEDURAL_PRESET_IN_CROSSFADE:
						pGraphEditor->BlendSelectedKeysForChannels( channelList, timeSelction.m_nTimes[ TS_LEFT_FALLOFF ], flBlendFactor, bFinal );
						break;
					case PROCEDURAL_PRESET_OUT_CROSSFADE:
						pGraphEditor->BlendSelectedKeysForChannels( channelList, timeSelction.m_nTimes[ TS_RIGHT_FALLOFF ], flBlendFactor, bFinal );
						break;
					case PROCEDURAL_PRESET_HEAD_CROSSFADE:
						pGraphEditor->BlendSelectedKeysForChannels( channelList, timeSelction.m_tHeadPosition, flBlendFactor, bFinal );
						break;
					default:
						break;
				}				
			}
			
		}
	}
}

