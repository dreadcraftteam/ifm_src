//====== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. =======
//
// Purpose: SFM Render Settings Dialog box
//
//=============================================================================

#include "cbase.h"
#include "SetProgressiveRefinementDialog.h"
#include "tier1/keyvalues.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "MovieDoc.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: Modal picker frame
//-----------------------------------------------------------------------------
CSetProgressiveRefinementDialog::CSetProgressiveRefinementDialog( vgui::Panel *pParent, const char *pTitle, CMovieDoc *pDoc ) : 
	BaseClass( pParent, pTitle ),
	m_pDoc( pDoc )
{
	Assert( m_pDoc );

	SetTitle( "Render Settings", true );
	SetVisible( true );

	SetSizeable( false );
	SetCloseButtonVisible( false );

	SetBlockDragChaining( true );

	LoadControlSettings( "resource/sfm_setprogressiverefinementdialog.res" );

	m_pProgressiveRefinementEnabled		= dynamic_cast< CheckButton* >( FindChildByName( "ProgressiveRefinementEnabled" ) );
	m_pDoFEnabledCheckBox				= dynamic_cast< CheckButton* >( FindChildByName( "DoFEnabled" ) );
	m_pMotionBlurEnabledCheckBox		= dynamic_cast< CheckButton* >( FindChildByName( "MotionBlurEnabled" ) );
	m_pAntialiasingEnabledCheckBox		= dynamic_cast< CheckButton* >( FindChildByName( "AntialiasingEnabled" ) );

	int nItemID = 0;

	m_pDoFQualityComboBox			= dynamic_cast< ComboBox* >( FindChildByName( "DoFQuality" ) );
	nItemID	= m_pDoFQualityComboBox->AddItem( "Use Camera Settings", NULL ); Assert( nItemID == 0 );
	nItemID	= m_pDoFQualityComboBox->AddItem( "8  (override)", NULL ); Assert( nItemID == 1 );
	nItemID	= m_pDoFQualityComboBox->AddItem( "16 (override)", NULL ); Assert( nItemID == 2 );
	nItemID	= m_pDoFQualityComboBox->AddItem( "32 (override)", NULL ); Assert( nItemID == 3 );

	m_pMotionBlurQualityComboBox	= dynamic_cast< ComboBox* >( FindChildByName( "MotionBlurQuality" ) );
	nItemID	= m_pMotionBlurQualityComboBox->AddItem( "Use Camera Settings", NULL ); Assert( nItemID == 0 );
	nItemID	= m_pMotionBlurQualityComboBox->AddItem( "8  (override)", NULL ); Assert( nItemID == 1 );
	nItemID	= m_pMotionBlurQualityComboBox->AddItem( "16 (override)", NULL ); Assert( nItemID == 2 );
	nItemID	= m_pMotionBlurQualityComboBox->AddItem( "32 (override)", NULL ); Assert( nItemID == 3 );
	nItemID	= m_pMotionBlurQualityComboBox->AddItem( "64 (override)", NULL ); Assert( nItemID == 4 );

	m_pAmbientOcclusionComboBox = dynamic_cast< ComboBox* >( FindChildByName( "AmbientOcclusionMode" ) );
	nItemID	= m_pAmbientOcclusionComboBox->AddItem( "Disabled", NULL ); Assert( nItemID == 0 );
	nItemID	= m_pAmbientOcclusionComboBox->AddItem( "AO Only", NULL ); Assert( nItemID == 1 );
	nItemID	= m_pAmbientOcclusionComboBox->AddItem( "Outline Only", NULL ); Assert( nItemID == 2 );
	nItemID	= m_pAmbientOcclusionComboBox->AddItem( "AO + Outline", NULL ); Assert( nItemID == 3 );

	m_pShowAmbientOcclusion = dynamic_cast< CheckButton* >( FindChildByName( "ShowAmbientOcclusion" ) );

	nItemID;

	g_pMovieMaker->AddDocumentChangedListener( this );
}

CSetProgressiveRefinementDialog::~CSetProgressiveRefinementDialog()
{
}

//-----------------------------------------------------------------------------
// Document changed
//-----------------------------------------------------------------------------
void CSetProgressiveRefinementDialog::OnDocumentChanged( KeyValues *data )
{
	m_pDoc = reinterpret_cast< CMovieDoc * >( data->GetPtr( "document" ) );
}

void CSetProgressiveRefinementDialog::GetMovieDocPRState( PRState_t &state )
{
	state.m_bPREnabled				= m_pDoc->IsSessionProgressiveRefinementEnabled();
	state.m_bDoFEnabled				= m_pDoc->IsSessionDepthOfFieldEnabled();
	state.m_bMotionBlurEnabled		= m_pDoc->IsSessionMotionBlurEnabled();
	state.m_bAntialiasingEnabled	= m_pDoc->IsSessionAntialiasingEnabled();
	state.m_nDoFQuality				= m_pDoc->SessionOverrideDepthOfFieldQuality() ? m_pDoc->SessionOverrideDepthOfFieldQualityValue() : -1;
	state.m_nMotionBlurQuality		= m_pDoc->SessionOverrideMotionBlurQuality() ? m_pDoc->SessionOverrideMotionBlurQualityValue() : -1;
	state.m_nAOMode					= m_pDoc->GetSessionAmbientOcclusionMode();
	state.m_bShowAmbientOcclusion	= m_pDoc->GetSessionShowAmbientOcclusion();
}

void CSetProgressiveRefinementDialog::SetMovieDocPRState( const PRState_t &state )
{
	m_pDoc->SetSessionProgressiveRefinementEnabled( state.m_bPREnabled );
	m_pDoc->SetSessionDepthOfFieldEnabled( state.m_bDoFEnabled );
	m_pDoc->SetSessionOverrideDepthOfFieldQuality( state.m_nDoFQuality >= 0 );
	if ( state.m_nDoFQuality >= 0 )
	{
		m_pDoc->SetSessionOverrideDepthOfFieldQualityValue( state.m_nDoFQuality );
	}
	m_pDoc->SetSessionMotionBlurEnabled( state.m_bMotionBlurEnabled );
	m_pDoc->SetSessionOverrideMotionBlurQuality( state.m_nMotionBlurQuality >= 0 );
	if ( state.m_nMotionBlurQuality >= 0 )
	{
		m_pDoc->SetSessionOverrideMotionBlurQualityValue( state.m_nMotionBlurQuality );
	}
	m_pDoc->SetSessionAntialiasingEnabled( state.m_bAntialiasingEnabled );

	m_pDoc->SetSessionAmbientOcclusionMode( state.m_nAOMode );

	m_pDoc->SetSessionShowAmbientOcclusion( state.m_bShowAmbientOcclusion && ( state.m_nAOMode != AOMODE_DISABLED ) );
}

void CSetProgressiveRefinementDialog::GetUIPRState( PRState_t &state )
{
	state.m_bPREnabled					= m_pProgressiveRefinementEnabled->IsSelected();
	state.m_bDoFEnabled					= m_pDoFEnabledCheckBox->IsSelected();
	state.m_bMotionBlurEnabled			= m_pMotionBlurEnabledCheckBox->IsSelected();
	state.m_bAntialiasingEnabled		= m_pAntialiasingEnabledCheckBox->IsSelected();
	state.m_nDoFQuality					= m_pDoFQualityComboBox->GetActiveItem() - 1;
	state.m_nMotionBlurQuality			= m_pMotionBlurQualityComboBox->GetActiveItem() - 1;
	state.m_nAOMode						= m_pAmbientOcclusionComboBox->GetActiveItem();
	state.m_bShowAmbientOcclusion		= m_pShowAmbientOcclusion->IsSelected();
}

void CSetProgressiveRefinementDialog::SetUIPRState( const PRState_t &state )
{
	m_pProgressiveRefinementEnabled->SetSelected( state.m_bPREnabled );
	m_pProgressiveRefinementEnabled->SetEnabled( true );

	m_pDoFEnabledCheckBox->SetEnabled( state.m_bPREnabled );
	m_pDoFEnabledCheckBox->SetSelected( state.m_bDoFEnabled );

	m_pDoFQualityComboBox->SetEnabled( state.m_bPREnabled && state.m_bDoFEnabled );
	m_pDoFQualityComboBox->ActivateItem( state.m_nDoFQuality + 1 );

	m_pMotionBlurEnabledCheckBox->SetEnabled( state.m_bPREnabled );
	m_pMotionBlurEnabledCheckBox->SetSelected( state.m_bMotionBlurEnabled );

	m_pMotionBlurQualityComboBox->SetEnabled( state.m_bPREnabled && state.m_bMotionBlurEnabled );
	m_pMotionBlurQualityComboBox->ActivateItem( state.m_nMotionBlurQuality + 1 );

	m_pAntialiasingEnabledCheckBox->SetEnabled( state.m_bPREnabled );
	m_pAntialiasingEnabledCheckBox->SetSelected( state.m_bAntialiasingEnabled );

	m_pAmbientOcclusionComboBox->SetEnabled( true );
	m_pAmbientOcclusionComboBox->ActivateItem( state.m_nAOMode );

	m_pShowAmbientOcclusion->SetSelected( state.m_bShowAmbientOcclusion && ( state.m_nAOMode != AOMODE_DISABLED ) );
	m_pShowAmbientOcclusion->SetEnabled( state.m_nAOMode != AOMODE_DISABLED );
}

//-----------------------------------------------------------------------------
// Purpose: Activate the dialog
//-----------------------------------------------------------------------------
void CSetProgressiveRefinementDialog::DoModal()
{
	// Gather current session settings from document to initialize the UI
	GetMovieDocPRState( m_originalState );

	// Set state of UI accordingly
	SetUIPRState( m_originalState );

	BaseClass::DoModal();
}

void CSetProgressiveRefinementDialog::OnThink()
{
	BaseClass::OnThink();

	// Running state of UI (not necessarily session settings)
	PRState_t state;
	GetUIPRState( state );

	if ( state != m_currentState )
	{
		m_currentState = state;

		// Enforce UI dependencies accordingly
		SetUIPRState( state );

		SetMovieDocPRState( state );

		// Tell the engine window to update
		m_pDoc->RefreshEngineWindow();
	}
}


//-----------------------------------------------------------------------------
// On command
//-----------------------------------------------------------------------------
void CSetProgressiveRefinementDialog::OnCommand( const char *pCommand )
{
	// User clicked-OK, so we need to propagate any state changes back to the session settings
	if ( !Q_stricmp( pCommand, "Ok" ) )
	{
		// Running state of UI (not necessarily session settings)
		PRState_t state;
		GetUIPRState( state );

		SetMovieDocPRState( state );

		// Tell the engine window to update
		m_pDoc->RefreshEngineWindow();

		CloseModal();
		return;
	}

	if ( !Q_stricmp( pCommand, "Cancel" ) )
	{
		SetMovieDocPRState( m_originalState );

		CloseModal();
		return;
	}

	BaseClass::OnCommand( pCommand );
}

	
