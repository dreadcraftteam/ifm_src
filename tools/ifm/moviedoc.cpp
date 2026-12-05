//======= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
//===============================================================================

#include "cbase.h"
#include "MovieDoc.h"
#include "KeyValues.h"
#include "vgui_controls/Panel.h"
#include "toolviewportpage.h"
#include "ViewPortArea.h"
#include "FileSystem.h"
#include "tier0/icommandline.h"
#include "toolutils/enginetools_int.h"
#include "const.h"
#include "engine/ivmodelinfo.h"
#include "engine/ienginetrace.h"
#include "engine/ivdebugoverlay.h"
#include "iclientrenderable.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "materialsystem/icolorcorrection.h"
#include "engine/ivmodelinfo.h"
#include "engine/iclientleafsystem.h"
#include "studio.h"
#include "moviemaker.h"
#include "DmePuppet.h"
#include "tools/bonelist.h"
#include "vgui/ivgui.h"
#include "vgui/IInput.h"
#include "vgui_controls/menu.h"
#include "vgui_controls/messagebox.h"
#include "vgui/ISurface.h"
#include "toolframework/ienginetool.h"
#include "datamodel/idatamodel.h"
#include "toolutils/attributeelementchoicelist.h"
#include "datamodel/dmelement.h"
#include "ienginevgui.h"
#include "moviemaker.h"
#include "cdll_int.h"
#include "vgui/isurface.h"
#include "movieobjects/dmebookmark.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetrack.h"
#include "movieobjects/dmetrackgroup.h"
#include "movieobjects/dmetimeframe.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmetransform.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmesound.h"
#include "movieobjects/dmechannel.h"
#include "movieobjects/dmematerialoverlayfxclip.h"
#include "movieobjects/dmeexpressionoperator.h"
#include "movieobjects/dmematerial.h"
#include "movieobjects/dmeanimationset.h"
#include "sfmobjects/dmeprojectedlight.h"
#include "dmeparticlesystem.h"
#include "dmegametempent.h"
#include "dmegamecommand.h"
#include "dmegameparticlesystem.h"
#include "bitmap/TGALoader.h"
#include "bitmap/TGAWriter.h"
#include "ifm_dragdrop.h"
#include "vstdlib/random.h"
#include "icliententity.h"
#include "iserverentity.h"
#include "toolframework/itoolframework.h"
#include "clipeditorstoryboardpage.h"
#include "clipeditortimelinepage.h"
#include "dmetransformpath.h"
#include "tier1/strtools.h"
#include "tier2/tier2.h"
#include "materialsystem/imaterialvar.h"
#include "dme_controls/dmecontrols.h"
#include "movieobjects/dmetimeselection.h"
#include "dmepuppetcollide.h"
#include "AnimationSetEditor.h"
#include "sfm_utils.h"
#include "midiutils.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "movielayoff.h"
#include "sfm_poisson.h"
#include "createsfmanimation.h"
#include "ipreviewchangedlistener.h"
#include "renderparm.h"
#include "bitmap/floatbitmap.h"
#include "mathlib/halton.h"
#include "engine/SndInfo.h"
#include "shaderapi/ishaderapi.h"
#include "p4lib/ip4.h"
#include "comiccreator/comicbookcontroller.h"
#include "soundchars.h"
#include "SetProgressiveRefinementDialog.h"
#include "sfmobjects/sfmanimationsetutils.h"
#include "tier2/fileutils.h"
#include "movieobjects/dmeusersettings.h"
#include "qtremotematerial.h"
#include "videocachectrl.h"
#include "tier0/stacktools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define IFM_SNAP_SOUND "tools/ifm/ifm_snap.wav"

using namespace vgui;

static HaltonSequenceGenerator_t g_Halton(17);
static CUniformRandomStream g_Random;
IUniformRandomStream &random = g_Random;

extern IVModelInfoClient *modelinfoclient;
bool ScreenTransformToPanelFromMatrix( const VMatrix &worldToScreen, const Vector& point, int w, int h, int &x, int &y );

#define SFM_MAX_MOTION_BLUR_QUALITY 4
#define SFM_SUBPIXEL_JITTER_SAMPLES	4
#define SFM_CHEAP_DOF_SAMPLES		4

#define SFM_TIME_DOWNSCALE_FACTOR		( 0.5f )

class CPixHelper
{
public:
	CPixHelper( const char *pName )
	{
		IShaderAPI *pShaderAPI = (IShaderAPI *)g_pMaterialSystem->QueryInterface( SHADERAPI_INTERFACE_VERSION );
		if ( pShaderAPI )
			pShaderAPI->BeginPIXEvent( 0xFF0000, pName );
	}

	~CPixHelper()
	{
		IShaderAPI *pShaderAPI = (IShaderAPI *)g_pMaterialSystem->QueryInterface( SHADERAPI_INTERFACE_VERSION );
		if ( pShaderAPI )
			pShaderAPI->EndPIXEvent();
	}
};
static ConVar sfm_prefetchsounds( "sfm_prefetchsounds", "1", 0, "Prefetch sounds when moving to new shot" );
static ConVar sfm_preloadmodels( "sfm_preloadmodels", "1", 0, "After loading level, also load any .mdl files referenced only in the session data" );
//-----------------------------------------------------------------------------
//
// debugging utilities
//
//-----------------------------------------------------------------------------
void PrintElementAttribute( CDmElement *pElement )
{
	char valuestring[ 256 ];
	UniqueIdToString( pElement->GetId(), valuestring, sizeof( valuestring ) );
	Msg( "[%s] '%s' 0x%x {%s}\n", pElement->GetTypeString(), pElement->GetName(), pElement->GetHandle(), valuestring );
}

void PrintAttribute( CDmAttribute *pAttr )
{
	Msg( "  [%s] '%s': ", pAttr->GetTypeString(), pAttr->GetName() );
	DmAttributeType_t type = pAttr->GetType();
	if ( type == AT_ELEMENT )
	{
		CDmElement *pElement = pAttr->GetValueElement< CDmElement >();
		if ( pElement )
		{
			PrintElementAttribute( pElement );
		}
		else
		{
			Msg( "NULL\n" );
		}
	}
	else if ( IsArrayType( type ) )
	{
		CDmrGenericArrayConst array( pAttr );
		Msg( "(%d items)\n", array.Count() );
	}
	else
	{
		char valuestring[ 256 ];
		Msg( "%s\n", pAttr->GetValueAsString( valuestring, sizeof( valuestring ) ) );
	}
}

void PrintElement( CDmElement *pElement )
{
	if ( !pElement )
	{
		Msg( "NULL\n" );
	}

	char valuestring[ 256 ];

	Msg( "[%s] 0x%x\n", pElement->GetTypeString(), pElement->GetHandle() );
	UniqueIdToString( pElement->GetId(), valuestring, sizeof( valuestring ) );
	Msg( "  id:  \t%s\n", valuestring );
//	Msg( "  name:\t%s\n", pElement->GetName() );

	for ( CDmAttribute *pAttr = pElement->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
	{
		PrintAttribute( pAttr );
	}
}

CDmElement *GetElementFromUserString( const char *pStr )
{
	DmElementHandle_t hElement = DMELEMENT_HANDLE_INVALID;
	int nLength = V_strlen( pStr );
	bool bIsHandle = nLength == 8;
	if ( bIsHandle )
	{
		V_hextobinary( pStr, 8, ( byte* )&hElement, sizeof( hElement ) );
	}
	else
	{
		DmObjectId_t objectid;
		if ( UniqueIdFromString( &objectid, pStr ) )
		{
			hElement = g_pDataModel->FindElement( objectid );
		}
	}

	return g_pDataModel->GetElement( hElement );
}

static void CC_sfm_printElement( const CCommand &command )
{
	if ( command.ArgC() != 2 )
	{
		Msg( "Usage:  sfm_printElement <elementid or handle>\n" );
		return;
	}

	CDmElement *pElement = GetElementFromUserString( command.Arg( 1 ) );
	if ( !pElement )
	{
		Msg( "element %s not found\n", command.Arg( 1 ) );
		return;
	}

	PrintElement( pElement );
}



static void CC_sfm_findReferers( const CCommand &command )
{
	if ( command.ArgC() != 2 )
	{
		Msg( "Usage:  sfm_printElement <elementid or handle>\n" );
		return;
	}

	CDmElement *pElement = GetElementFromUserString( command.Arg( 1 ) );
	if ( !pElement )
	{
		Msg( "element %s not found\n", command.Arg( 1 ) );
		return;
	}
#if 0
	CUtlVector< CDmElement* > referers;
	FindAncestorsReferencingElement( pElement, referers );
	int nReferers = referers.Count();
	if ( nReferers == 0 )
	{
		Msg( "no elements found referencing " );
		PrintElementAttribute( pElement );
		return;
	}

	for ( int i = 0; i < nReferers; ++i )
	{
		PrintElementAttribute( referers[ i ] );
	}
#else
	for ( DmAttributeReferenceIterator_t it = g_pDataModel->FirstAttributeReferencingElement( pElement->GetHandle() );
		it != DMATTRIBUTE_REFERENCE_ITERATOR_INVALID;
		it = g_pDataModel->NextAttributeReferencingElement( it ) )
	{
		CDmAttribute *pAttr = g_pDataModel->GetAttribute( it );
		Assert( pAttr );
		CDmElement *pOwner = pAttr->GetOwner();
		Assert( pOwner );
		if ( !pOwner )
			continue;

		PrintElementAttribute( pOwner );
		if ( IsArrayType( pAttr->GetType() ) )
		{
			CDmrElementArrayConst< CDmElement > array( pAttr );
			int i = array.Find( pElement->GetHandle() );
			if ( i >= 0 )
			{
				Msg( "  %s[%d]\n", pAttr->GetName(), i );
			}
			else
			{
				Msg( "  %s[???]\n", pAttr->GetName() );
			}
		}
		else
		{
			Msg( "  %s\n", pAttr->GetName() );
		}
	}
#endif
}

static void CC_sfm_operatorOrder( const CCommand &command )
{
	const CUtlVector< IDmeOperator* > &operatorList = g_pDmElementFramework->GetSortedOperators();

	Msg( "=====================================================================\n" );
	Msg( "Active operator ordering\n" );
	Msg( "=====================================================================\n" );
	int nOperators = operatorList.Count();
	for ( int iOperator = 0; iOperator < nOperators; ++iOperator )
	{
		if ( operatorList[ iOperator ] )
		{
			Msg( "Operator %03i: %s\n", iOperator, operatorList[ iOperator ]->GetOperatorName() );
		}
	}
}

static ConCommand sfm_printElement( "sfm_printElement", CC_sfm_printElement, "prints element to console" );
static ConCommand sfm_findReferers( "sfm_findReferers", CC_sfm_findReferers, "prints element referers" );
static ConCommand sfm_operatorOrder( "sfm_operatorOrder", CC_sfm_operatorOrder, "prints the current operators in order of evaluation" );

//-----------------------------------------------------------------------------
//
// entity recording helper methods
//
//-----------------------------------------------------------------------------
bool InvalidModelName( const char *pModelName )
{
	return pModelName == NULL || 
		   pModelName[ 0 ] == '\0' || 
		   Q_strcmp( pModelName, "?" ) == 0 || 
		   ( pModelName[ 0 ] == '*' && modelinfoclient->GetModelIndex( pModelName ) == -1 ); // Only care about making sure there is a match for inline/submodels
}

bool ConstCharPointerLessFunc( const char* const & a, const char* const & b )
{
	if ( !a || !b )
		return a < b;
	return Q_strcmp( a, b ) < 0;
}

bool ShouldRecordEntity( HTOOLHANDLE handle, RecordingOptionsFlags_t nRecordFlags )
{
	if ( !clienttools->ShouldRecord( handle ) )
		return false;

	// TODO - should we change GetClassname to take an esr to avoid having to attach worldspawn/infodecals/etc here?
	const char *pClassName = clienttools->GetClassname( handle );
	Assert( pClassName );

#ifdef _DEBUG
	static CUtlRBTree< const char*, int > s_classSet( 0, 0, ConstCharPointerLessFunc );
	if ( s_classSet.Find( pClassName ) == s_classSet.InvalidIndex() )
	{
		Msg( "new classname found: '%s'\n", pClassName );
		s_classSet.Insert( strdup( pClassName ) );
	}
#endif

	if ( !Q_stricmp( pClassName, "class C_World" ) ||
		!Q_stricmp( pClassName, "class C_RopeKeyframe" ) ||
		!Q_stricmp( pClassName, "class C_FuncReflectiveGlass" ) ||
		!Q_stricmp( pClassName, "class C_LightGlow" ) ||
		!Q_stricmp( pClassName, "class C_SpotlightEnd" ) ||
		!Q_stricmp( pClassName, "class C_FuncOccluder" ) ||
		!Q_stricmp( pClassName, "class C_PrecipitationBlocker" ) ||
		!Q_stricmp( pClassName, "class CClient_Precipitation" ) )
		return false;

	EntitySearchResult esr = clienttools->GetEntity( handle );

	if ( clienttools->IsSprite( esr ) )
		return ( nRecordFlags & RECORD_SPRITES ) != RECORD_NONE;

	if ( clienttools->IsPlayer( esr ) )
		return ( nRecordFlags & ( RECORD_PLAYERS | RECORD_CAMERA ) ) != RECORD_NONE;

	if ( clienttools->IsViewModelOrAttachment( esr ) )
		return ( nRecordFlags & RECORD_PLAYERS ) != RECORD_NONE;

	if ( clienttools->IsWeapon( esr ) )
		return ( nRecordFlags & RECORD_PLAYERS ) != RECORD_NONE;

	if ( clienttools->IsCombatCharacter( esr ) )
		return ( nRecordFlags & RECORD_COMBAT_CHARACTERS ) != RECORD_NONE;

	if ( clienttools->IsRagdoll( esr ) )
		return ( nRecordFlags & ( RECORD_PLAYERS | RECORD_COMBAT_CHARACTERS ) ) != RECORD_NONE;

	if ( !Q_stricmp( pClassName, "class C_Guts" ) )
		return ( nRecordFlags & ( RECORD_PLAYERS | RECORD_COMBAT_CHARACTERS ) ) != RECORD_NONE;

	if ( clienttools->IsProp( esr ) )
		return ( nRecordFlags & RECORD_PROPS ) != RECORD_NONE;

	if ( clienttools->IsBrush( esr ) )
		return ( nRecordFlags & RECORD_BRUSH_MODELS ) != RECORD_NONE;

	return ( nRecordFlags & RECORD_MISC_ENTITIES ) != RECORD_NONE;
}

bool ShouldRecordCamera( HTOOLHANDLE handle )
{
	// TODO - should we change GetClassname to take an esr to avoid having to attach worldspawn/infodecals/etc here?
	const char *pClassName = clienttools->GetClassname( handle );
	Assert( pClassName );

	EntitySearchResult localPlayer = clienttools->GetLocalPlayer();
	HTOOLHANDLE hLocalPlayer = clienttools->AttachToEntity( localPlayer );

	// FIXME: We should only record steadycams whose owner entity is the local player
	return !Q_stricmp( pClassName, "weapon_ifm_steadycam" ) || ( handle == hLocalPlayer );
}

//-----------------------------------------------------------------------------
// Marks particular entities for recording
//-----------------------------------------------------------------------------
void MarkEntitiesForRecording( RecordingOptionsFlags_t nRecordFlags )
{
	bool bIsRecordingCamera = ( nRecordFlags & ( RECORD_CAMERA_POS | RECORD_CAMERA_ROT | RECORD_CAMERA_FOV ) ) ? true : false;
	for ( EntitySearchResult sr = clienttools->FirstEntity(); sr != NULL; sr = clienttools->NextEntity( sr ) )
	{
		HTOOLHANDLE handle = clienttools->AttachToEntity( sr );
		bool bRecord = ShouldRecordEntity( handle, nRecordFlags );
		bRecord = bRecord || ( bIsRecordingCamera && ShouldRecordCamera( handle ) );
		clienttools->SetRecording( handle, bRecord );
	}

	bool bIsRecordingParticleSystems = ( nRecordFlags & RECORD_PARTICLE_SYSTEMS ) ? true : false;
	for ( ParticleSystemSearchResult sr = clienttools->FirstParticleSystem(); sr != NULL; sr = clienttools->NextParticleSystem( sr ) )
	{
		clienttools->SetRecording( sr, bIsRecordingParticleSystems );
	}
}


static bool IsOrIsOwnedByNPC( void* entity )
{
	while ( entity )
	{
		if ( clienttools->IsNPC( entity ) )
			return true;

		entity = clienttools->GetOwnerEntity( entity );
	}

	return false;
}

static bool IsOrIsOwnedByPlayer( void* entity )
{
	while ( entity )
	{
		if ( clienttools->IsPlayer( entity ) )
			return true;

		entity = clienttools->GetOwnerEntity( entity );
	}

	return false;
}

float GetViewModelFOVOffset()
{
	ConVar *pVMFov = ( ConVar * )cvar->FindVar( "viewmodel_fov" );
	float flVMDefaultFov = pVMFov ? pVMFov->GetFloat() : 54.0f;

	ConVar *pFov = ( ConVar * )cvar->FindVar( "default_fov" );
	float flDefaultFov = pFov ? pFov->GetFloat() : 75.0f;

	return flVMDefaultFov - flDefaultFov;
}

float ExpandFOVForGuardband( float flFOV, float flGuardbandRatio )
{
	float t = tan( 0.5f * flFOV );
	t += t * flGuardbandRatio;
	return 2.0f * atan( t );
}

float ExpandFOVForGuardband( float flFOV )
{
	int nGuardBandWidth, nGuardBandHeight;
	g_pMovieMaker->GetGuardbandSize( &nGuardBandWidth, &nGuardBandHeight );

	// Widen the fov to account for guard band
	int nWidth, nHeight;
	g_pMovieMaker->GetLayoffSize( &nWidth, &nHeight );

	return ExpandFOVForGuardband( flFOV, nGuardBandWidth / ( 0.5f * nWidth ) );
}


//-----------------------------------------------------------------------------
//
// sound start/stop helper methods
//
//-----------------------------------------------------------------------------
void PlayErrorSound()
{
	enginetools->StartSound( 0, true, -1, CHAN_STATIC, "tools/ifm/ifm_denyundo.wav", 0.5f, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
}

int StartPlayingSound( CDmeGameSound *pSound, DmeTime_t delay, float flScale, float flVolume )
{
	return enginetools->StartSound(	0, // user data
									pSound->m_IsStatic,
									-1, // entity to follow
									pSound->m_Channel,
									pSound->m_SoundName,
									clamp( flVolume, 0.0, 1.0 ),
									(soundlevel_t)pSound->m_Level.Get(),
									pSound->m_Origin,
									pSound->m_Direction,
									pSound->m_Flags,
									( int )( pSound->m_Pitch * flScale + 0.5f ),
									false, // whether to follow the entity above
									delay.GetSeconds(),
									-1 ); // entity to lipsync
}

void SetSoundVolume( int id, CDmeGameSound *pSound, float flVolume )
{
	enginetools->SetVolumeByGuid( id, flVolume );
}

void StopPlayingSound( int id, CDmeSound *pSound )
{
	enginetools->StopSoundByGuid( id );

	{
		// disable undo setting the engineid, since otherwise something may undo it for us
		CDisableUndoScopeGuard guard;
		pSound->SetValue( "engineid", 0 );
		pSound->SetValue( "oldvolume", 0.0f );
	}
}

void StopPlayingSound( SoundState_t &sound )
{
	StopPlayingSound( sound.id, sound.hClip->m_Sound );
}


//-----------------------------------------------------------------------------
//
// precaching helper methods
//
//-----------------------------------------------------------------------------
bool PrecacheSounds( CDmeClip *pClip );

bool PrecacheSounds( CDmeTrackGroup *pTrackGroup )
{
	if ( !pTrackGroup || !pTrackGroup->IsSubClipTypeAllowed( DMECLIP_SOUND ) )
		return true;

	bool bSuccess = true;
	DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeSoundClip, pTrackGroup, pTrack, pSoundClip )
		CDmeSound *pSound = pSoundClip->m_Sound.GetElement();
		Assert( pSound );
		if ( pSound == NULL )
			continue;

		const char *pSoundName = pSound->m_SoundName.Get();
		bSuccess = bSuccess && enginetools->PrecacheSound( pSoundName );
	DMETRACKGROUP_FOREACH_CLIP_TYPE_END();

	DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pClip )
		bSuccess = bSuccess && PrecacheSounds( pClip );
    DMETRACKGROUP_FOREACH_CLIP_END()

	return bSuccess;
}

bool PrecacheSounds( CDmeClip *pClip )
{
	if ( pClip == NULL )
		return true;

	bool bSuccess = true;
	if ( pClip->GetFilmTrackGroup() )
	{
		bSuccess &= PrecacheSounds( pClip->GetFilmTrackGroup() );
	}

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		bSuccess &= PrecacheSounds( pTrackGroup );
	}

	return bSuccess;
}

bool PrecacheModels( CDmeDag *pDag )
{
	if ( pDag == NULL )
		return true;

	bool success = true;

	CDmeGameModel *pModel = CastElement< CDmeGameModel >( pDag );
	if ( pModel )
	{
		const char *pModelName = pModel->GetValueString( "modelName" );
		if ( !InvalidModelName( pModelName ) )
		{
			success &= enginetools->PrecacheModel( pModelName );
		}
	}

	int nChildren = pDag->GetChildCount();
	for ( int i = 0; i < nChildren; ++i )
	{
		CDmeDag *pChild = pDag->GetChild( i );
		success &= PrecacheModels( pChild );
	}

	return success;
}

bool PrecacheModels( CDmeFilmClip *pClip )
{
	if ( pClip == NULL )
		return true;

	bool bSuccess = PrecacheModels( pClip->GetScene() );

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	int c = pFilmTrack ? pFilmTrack->GetClipCount() : 0;
	for ( int i = 0; i < c; ++i )
	{
		CDmeFilmClip *pSubClip = static_cast< CDmeFilmClip* >( pFilmTrack->GetClip( i ) );
		bSuccess = bSuccess && PrecacheModels( pSubClip );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
//
// midi callback
//
//-----------------------------------------------------------------------------

DmeTime_t MidiTimeCodeToDmeTime( MidiTimeCode_t timecode )
{
	byte mfr = timecode.nFrameRate;
	int fps = mfr == MFR_24 ? 24 : mfr == MFR_25 ? 25 : 30;
	int nMinutes = timecode.nMinutes + 60 * timecode.nHours;
	int nSeconds = timecode.nSeconds + 60 * nMinutes;
	int nFrames = timecode.nFrames + fps * nSeconds;
	return DmeTime_t( nFrames, DmeFramerate_t( fps ) );
}

void PrintMidiError( const char *pPrefix, MMRESULT mmr )
{
	char errmsg[ 256 ];
	midiInGetErrorText( mmr, errmsg, sizeof( errmsg ) );
	char msg[ 256 ];
	V_snprintf( msg, sizeof( msg ), "%s%s\n", pPrefix, errmsg );
	::OutputDebugString( msg );
}

void __stdcall MidiCallback( HMIDIIN hMidiIn, UINT wMsg, DWORD dwInstance, DWORD dwParam1, DWORD dwParam2 )
{
	CMovieDoc *pMovieDoc = ( CMovieDoc* )dwInstance;

	switch ( wMsg )
	{
	case MIM_OPEN:
#ifdef _DEBUG
		::OutputDebugString( "o\n" );
#endif
		break;
	case MIM_CLOSE:
#ifdef _DEBUG
		::OutputDebugString( "c\n" );
#endif
		break;
	case MIM_DATA:
		{
			WORD loword = LOWORD( dwParam1 );
//			WORD hiword = HIWORD( dwParam1 );
			byte status = LOBYTE( loword );
			byte data1 = HIBYTE( loword );
//			byte data2 = LOBYTE( hiword );
			int ms = dwParam2;
			if ( ms == 0 )
				break; // skip messages that might have been queue'd from before

			if ( status == 0xf1 )
			{
				static MidiQuarterFrameParser quarterFrameParser;
#if 0 // def _DEBUG
				byte index = ( data1 >> 4 ) & 0x7;
				char msg[ 256 ];
				V_snprintf( msg, sizeof( msg ), "q%d", index );
				::OutputDebugString( msg );
#endif
				MidiTimeCode_t timecode = quarterFrameParser.ParseMessage( data1 );
				if ( timecode.bValid )
				{
#ifdef _DEBUG
					byte mfr = timecode.nFrameRate;
					char *pFrameRate = mfr == MFR_24 ? "24" : mfr == MFR_25 ? "25" : mfr == MFR_30 ? "30" : mfr == MFR_30_DROPFRAME ? "30 (drop-frame)" : "??";
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), "t %dms %02d:%02d:%02d:%02d %s fps\n",
						ms, timecode.nHours, timecode.nMinutes, timecode.nSeconds, timecode.nFrames, pFrameRate );
					::OutputDebugString( msg );
#endif
					DmeTime_t time = MidiTimeCodeToDmeTime( timecode );
					pMovieDoc->SetNextTime( time, false );
				}
			}
#ifdef _DEBUG
			else
			{
				if ( ( status & 0x80 ) == 0 )
				{
					::OutputDebugString( "midi warning: ignoring running status message\n" );
				}
				else
				{
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), "ignoring midi '%s' message received at %dms\n", MidiMessageName( status ), ms );
					::OutputDebugString( msg );
				}
			}
#endif
			break;
		}
	case MIM_LONGDATA:
		{
			MIDIHDR *pMidiHdr = ( MIDIHDR* )dwParam1;
			byte *pData = ( byte* )pMidiHdr->lpData;
			int ms = dwParam2;
			if ( ms == 0 )
				break; // skip messages that might have been queue'd from before

			if ( pMidiHdr->dwBytesRecorded > 5 && pData[ 0 ] == 0xf0 && pData[ 1 ] == 0x7f && pData[ 3 ] == 0x06 ) // MMC message
			{
//				byte channel = pData[ 2 ];
				if ( pMidiHdr->dwBytesRecorded > 12 && pData[ 4 ] == 0x44 && pData[ 5 ] == 0x06 && pData[ 6 ] == 0x01 )
				{
					Assert( pData[ 12 ] == 0xf7 );
					MidiTimeCode_t timecode = ParseTimeCode( pData + 7, 5 );
#ifdef _DEBUG
					byte mfr = timecode.nFrameRate;
					char *pFrameRate = mfr == MFR_24 ? "24" : mfr == MFR_25 ? "25" : mfr == MFR_30 ? "30" : mfr == MFR_30_DROPFRAME ? "30 (drop-frame)" : "??";
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), "g %dms %02d:%02d:%02d:%02d %s fps\n",
						ms, timecode.nHours, timecode.nMinutes, timecode.nSeconds, timecode.nFrames, pFrameRate );
					::OutputDebugString( msg );
#endif
					DmeTime_t time = MidiTimeCodeToDmeTime( timecode );
					pMovieDoc->SetNextTime( time, true );
				}
#ifdef _DEBUG
				else if ( pData[ 4 ] >= 0x01 && pData[ 4 ] <= 0x09 && pData[ 4 ] != 0x08 )
				{
					Assert( pData[ 5 ] == 0xf7 );
					char *commandString[ 9 ] = { "stop", "play", "deferred play", "fast forward", "rewind", "record strobe (punch in)", "record exit (punch out)", "???", "pause" };
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), "ignoring MMC command: %s\n", commandString[ pData[ 4 ] - 1 ] );
					::OutputDebugString( msg );
				}
				else
				{
					::OutputDebugString( "ignoring MMC misc message\n" );
				}
#endif
			}
			else if ( pMidiHdr->dwBytesRecorded > 9 && pData[ 0 ] == 0xf0 && pData[ 1 ] == 0x7f && pData[ 3 ] == 0x01 && pData[ 4 ] == 0x01 ) // full frame timecode
			{
//				byte channel = pData[ 2 ];

				Assert( pData[ 9 ] == 0xf7 );
				MidiTimeCode_t timecode = ParseTimeCode( pData + 5, 4 );
#ifdef _DEBUG
				byte mfr = timecode.nFrameRate;
				char *pFrameRate = mfr == MFR_24 ? "24" : mfr == MFR_25 ? "25" : mfr == MFR_30 ? "30" : mfr == MFR_30_DROPFRAME ? "30 (drop-frame)" : "??";
				char msg[ 256 ];
				V_snprintf( msg, sizeof( msg ), "t %dms %02d:%02d:%02d:%02d %s fps\n", ms, timecode.nHours, timecode.nMinutes, timecode.nSeconds, timecode.nFrames, pFrameRate );
				::OutputDebugString( msg );
#endif
				DmeTime_t time = MidiTimeCodeToDmeTime( timecode );
				pMovieDoc->SetNextTime( time, true );
			}
#ifdef _DEBUG
			else
			{
				if ( ( pData[ 0 ] & 0x80 ) == 0 )
				{
					::OutputDebugString( "midi warning: ignoring running status message: " );
				}
				else
				{
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), "ignoring midi '%s' message received at %dms: ", MidiMessageName( pData[ 0 ] ), ms );
					::OutputDebugString( msg );
				}
				for ( uint i = 0; i < pMidiHdr->dwBytesRecorded; ++i )
				{
					char msg[ 256 ];
					V_snprintf( msg, sizeof( msg ), " %02x", pData[ i ] );
					::OutputDebugString( msg );
				}
				::OutputDebugString( "\n" );
			}
#endif
			// hand buffer back
			if ( pMidiHdr->dwUser )
			{
				MMRESULT mmr = midiInAddBuffer( hMidiIn, pMidiHdr, sizeof( MIDIHDR ) );
				if ( mmr != MMSYSERR_NOERROR )
				{
					PrintMidiError( "midiInAddBuffer error: ", mmr );
				}
			}
			break;
		}
	case MIM_MOREDATA:
		{
			int ms = dwParam2;
			if ( ms == 0 )
				break; // skip messages that might have been queue'd from before

#ifdef _DEBUG
			WORD loword = LOWORD( dwParam1 );
			byte status = LOBYTE( loword );
			char msg[ 256 ];
			V_snprintf( msg, sizeof( msg ), "skipping overflow midi '%s' message received at %dms\n", MidiMessageName( status ), ms );
			::OutputDebugString( msg );
#endif
			break;
		}
	case MIM_ERROR:
		{
			int invalidMsg = dwParam1;
			int ms = dwParam2;
			if ( ms == 0 )
				break; // skip messages that might have been queue'd from before

			char msg[ 256 ];
			V_snprintf( msg, sizeof( msg ), "midi error 0x%x at %dms\n", invalidMsg, ms );
			::OutputDebugString( msg );
			break;
		}
	case MIM_LONGERROR:
		{
			MIDIHDR *pMidiHdr = ( MIDIHDR* )dwParam1;
			byte *pData = ( byte* )pMidiHdr->lpData;
			int ms = dwParam2;
			if ( ms == 0 )
				break; // skip messages that might have been queue'd from before

			char msg[ 256 ];
			V_snprintf( msg, sizeof( msg ), "midi error at %dms:", ms );
			::OutputDebugString( msg );
			for ( uint i = 0; i < pMidiHdr->dwBytesRecorded; ++i )
			{
				V_snprintf( msg, sizeof( msg ), " %02x", pData[ i ] );
				::OutputDebugString( msg );
			}
			::OutputDebugString( "\n" );

			// hand buffer back
			if ( pMidiHdr->dwUser )
			{
				MMRESULT mmr = midiInAddBuffer( hMidiIn, pMidiHdr, sizeof( MIDIHDR ) );
				if ( mmr != MMSYSERR_NOERROR )
				{
					PrintMidiError( "midiInAddBuffer error: ", mmr );
				}
			}
			break;
		}
	default:
#ifdef _DEBUG
		char msg[ 256 ];
		V_snprintf( msg, sizeof( msg ), "invalid message: %d\n", wMsg );
		::OutputDebugString( msg );
#endif
		break;
	}
}

//-----------------------------------------------------------------------------
//
// debugging helper methods
//
//-----------------------------------------------------------------------------

void ReportElementStats()
{
	int nCurrentElements = g_pDataModel->GetAllocatedElementCount();
	int nTotalElements = g_pDataModel->GetElementsAllocatedSoFar();
	int nMaxElements = g_pDataModel->GetMaxNumberOfElements();

//	int nCurrentAttributes = g_pDataModel->GetAllocatedAttributeCount();
	Msg( "element count: current = %d max = %d total = %d\n", nCurrentElements, nMaxElements, nTotalElements );
}

#define CLIP_BITMAP_W	180
#define CLIP_BITMAP_H	100

// Store our files in the MOD path for now...
#define IFM_PATHID		"GAME"

CMovieDoc::CMovieDoc( const char *pFullPath, bool bNewMovie ) :
	m_bValid( false ),
	m_bDirty( false ),
	m_bWaitingForLevelLoad( false ),
	m_bInLevelInit( false ),
	m_bInLevelShutdown( false ),
	m_nNarrationFileIndex( -1 ),
	m_bRebuildBitmaps( false ),
	m_bNewMovie( bNewMovie ),
	m_bWorkCameraActive( false ),
	m_hLightUsedAsCamera( NULL ),
	m_hWorkCamera( NULL ),
	m_bWorkCameraFrozen( false ),
	m_hCurrentCamera( NULL ),
	m_hCurrentMovie( NULL ),
	m_entityLog( 0, 0, DmeEntityLog_t::less ),
	m_createdEntities( 0, 0, DefLessFunc( HTOOLHANDLE ) ),
	m_playingSounds( 0, 0, SoundState_t::less_clip ),
	m_recordingSounds( 0, 0, SoundState_t::less_id ),
	m_recordedFlashlights( DefLessFunc( int ) ),
	m_entityRecordFlags( RECORD_NONE ),
	m_cameraPosRecordMode( RM_PLAYING_GAME ),
	m_cameraRotRecordMode( RM_PLAYING_GAME ),
	m_cameraFovRecordMode( RM_PLAYING_GAME ),
	m_soundRecordMode( RM_PLAYING_GAME ),
	m_narrationRecordMode( RM_PLAYING_GAME ),
	m_pShotRecordState( NULL ),
	m_narrationStartTime( 0.0f ),
	m_playWrapMode( PLAY_ONCE ),
	m_bIsHeadFixed( true ),
	m_hMidiIn( 0 ),
	m_lastSetTime( DMETIME_INVALID ),
	m_bDelayedSetTime( false ),
	m_recordStartTime( 0.0f ),
	m_bRecordingIntoClip( false ),
	m_pRecordedActiveMonitorChannelsClip( NULL ),
	m_gameFOV( 0 ),
	m_ThumbNailInfo( 0, 0, ThumbnailInfo_t::LessFunc ),
	m_bSuppressSelectionChanged( false ),
	m_bSuppressRecording( false ),
	m_bRefreshEngineWindow( false ),
	m_bSnapping( true ),
	m_bFrameSnapping( true ),
	m_timeDisplayMode ( TDM_TIMECODE_FRAMES ),
	m_bIsRenderingPoster( false ),
	m_PosterTime( DmeTime_t::InvalidTime() ),
	m_lastRenderTime( DmeTime_t::InvalidTime() ),
	m_nCurrentSample( 0 ),
	m_bForceFocalPlaneDrawing( false ),
	m_bShowTransformManipulatorDepthPlane( false ),
	m_bMovingFocalPlane( false ),
	m_bLightingEnabled( true ),
	m_flFocalPlaneDistance( 0.0f ),
	m_nFocalPlaneDragTime( -1 ),
	m_bCameraDirty( false ),
	m_bDrawPuppetsInGame( true ),
	m_bDrawHUD( false ),
	m_bViewPlayerCam( false ),
	m_bRecordStationary( true ),
	m_bTeleportSetsFOV( true ),
	m_bTriggerTempEntsOnDeactivate( false ),
	m_bForceToolCamera( false ),
	m_bUpdateEngineWindow( true ),
	m_bUpdateOnNextFrame( false ),
	m_bCacheFullSceneState( false ),
	m_curSampleTime( 0.0f ),
	m_timeStepSize( 0.0f ),
	m_hEffectOwner( HTOOLHANDLE_INVALID ),
	m_bEffectViewModel( false ),
	m_bRecomputeOperators( false ),
	m_bInLayerRecording( false ),
	m_nProceduralPresetDataType( PROCEDURAL_PRESET_NOT ),
	m_prevConVarValues( DefLessFunc( ConVar* ) ),
	m_puppets( DefLessFunc( CDmeDag* ) ),
	m_bRecordingReplayDemo( false )
{
	m_szLastSnapReason[ 0 ] = 0;
	m_szPrevSnapReason[ 0 ] = 0;
	m_nLastSnapFrame = -1;
	m_nPrerollSoundGuid = -1;
	m_nPostrollSoundGuid = -1;
	
	g_pDataModel->AddOnElementCreatedCallback( "DmeFilmClip", this );

	// clear out midi header data pointer so we don't try to delete it
	m_midiHdr.lpData = 0;

	InitMessageHandlers();

	// This is not undoable...
	CDisableUndoScopeGuard guard;

	m_hWorkCamera = CreateElement< CDmeCamera >( "work camera", DMFILEID_INVALID );

	if ( !bNewMovie )
	{
        ReloadFromDatabase( pFullPath );
	}
	else
	{
		CreateNewMovie( pFullPath );
	}

#ifdef _DEBUG
	ReportElementStats();
#endif

	guard.Release();

	// Wipe out undo
	g_pDataModel->ClearUndo();
	SetElementPropertiesChoices( this );

	if ( const char *pMovieSettingsFilename = CommandLine()->ParmValue( "-sfm_moviesettings" ) )
	{
		ImportMovieSettings( pMovieSettingsFilename );
	}

	if ( const char *pRenderSettingsFilename = CommandLine()->ParmValue( "-sfm_rendersettings" ) )
	{
		ImportRenderSettings( pRenderSettingsFilename );
	}

	const char *pLayoffFilename = CommandLine()->ParmValue( "-sfm_autolayoff" );
	if ( m_hCurrentMovie.Get() && pLayoffFilename && *pLayoffFilename )
	{
		char absoluteFilenameBuf[ MAX_PATH ];
		const char *pAbsoluteFilename = pLayoffFilename;
		if ( !V_IsAbsolutePath( pLayoffFilename ) )
		{
			GenerateFullPath( pLayoffFilename, IFM_PATHID, absoluteFilenameBuf, sizeof( absoluteFilenameBuf ) );
			pAbsoluteFilename = absoluteFilenameBuf;
		}

		SetSessionMovieFilename( pAbsoluteFilename );

		LayoffInfo_t info;
		info.m_startTime = DMETIME_MAXTIME;
		info.m_endTime   = DMETIME_MINTIME;
		info.m_bPoster = false;
		info.m_bRenderOnlySelectedClips = false;

		if ( const char *pShotList = CommandLine()->ParmValue( "-sfm_layoffshotlist" ) ) // shot1,shot2,shot9,shot17 = 4 shots
		{
			CDmeTrack *pFilmTrack = m_hCurrentMovie->GetFilmTrack();

			CUtlVector< char* > shotnames;
			V_SplitString( pShotList, ",", shotnames );
			int nShots = shotnames.Count();
			for ( int i = 0; i < nShots; ++i )
			{
				CDmeClip *pClip = pFilmTrack->FindNamedClip( shotnames[ i ] );
				if ( !pClip )
					continue;

				DmeTime_t tStart = m_hCurrentMovie->FromChildMediaTime( pClip->GetStartTime() );
				DmeTime_t tEnd   = m_hCurrentMovie->FromChildMediaTime( pClip->GetEndTime() );

				info.m_startTime = MIN( info.m_startTime, tStart );
				info.m_endTime   = MAX( info.m_endTime,   tEnd );

				AddClipToSelection( SELECT_MOVIE, true, pClip );
			}
			shotnames.PurgeAndDeleteElements();

			info.m_bRenderOnlySelectedClips = true;
		}
		else if ( const char *pShotRange = CommandLine()->ParmValue( "-sfm_layoffshotrange" ) ) // shot1,shot17 = 17 shots
		{
			CDmeTrack *pFilmTrack = m_hCurrentMovie->GetFilmTrack();

			CUtlVector< char* > shotnames;
			V_SplitString( pShotRange, ",", shotnames );
			if ( shotnames.Count() == 2 )
			{
				CDmeClip *pStartClip = pFilmTrack->FindNamedClip( shotnames[ 0 ] );
				CDmeClip *pEndClip   = pFilmTrack->FindNamedClip( shotnames[ 1 ] );
				if ( pStartClip && pEndClip )
				{
					info.m_startTime = m_hCurrentMovie->FromChildMediaTime( pStartClip->GetStartTime() );
					info.m_endTime   = m_hCurrentMovie->FromChildMediaTime( pEndClip->GetEndTime() );
				}
			}
			shotnames.PurgeAndDeleteElements();
		}
		else if ( const char *pFrameRange = CommandLine()->ParmValue( "-sfm_layoffframerange" ) ) // 101,113 = 13 frames
		{
			int nStartFrame = 0, nEndFrame = 0;
			if ( sscanf_s( pFrameRange, "%d,%d", &nStartFrame, &nEndFrame ) == 2 )
			{
				DmeFramerate_t framerate = GetFrameRate();
				info.m_startTime = DmeTime_t( nStartFrame, framerate );
				info.m_endTime = DmeTime_t( nEndFrame, framerate );
			}
		}
		else // the whole shebang
		{
			info.m_startTime = GetCurrentMovie()->GetStartTime();
			info.m_endTime = GetCurrentMovie()->GetDuration();
		}

		if ( info.m_endTime >= info.m_startTime )
		{
			char pPathName[MAX_PATH];
			V_ExtractFilePath( pAbsoluteFilename, pPathName, sizeof( pPathName ) );
			g_pFileSystem->CreateDirHierarchy( pPathName );

			LayoffMovie( info );
		}
		else
		{
			Msg( "invalid -sfm_autolayoff parameters\n" );
			enginetools->Command( "quit\n" );
		}
	}
}


//-----------------------------------------------------------------------------
// Inherited from INotifyUI
//-----------------------------------------------------------------------------
void CMovieDoc::NotifyDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags )
{
	// NOTE: I never expect this call to be used, it's here simply because CIFMTool
	// delegates all INotifyUI calls to the active document
	OnDataChanged( pReason, nNotifySource, nNotifyFlags );
}


//-----------------------------------------------------------------------------
// Populate element choice lists
//-----------------------------------------------------------------------------
bool CMovieDoc::GetElementChoiceList( const char *pChoiceListType, CDmElement *pElement, 
	const char *pAttributeName, bool bArrayElement, ElementChoiceList_t &list )
{
	if ( !Q_stricmp( pChoiceListType, "allelements" ) )
	{
		AddElementsRecursively( m_Session.Root(), list );
		return true;
	}

	// by default, try to treat the choice list type as a Dme element type
	AddElementsRecursively( m_Session.Root(), list, pChoiceListType );

	return list.Count() > 0;
}


bool CMovieDoc::GetIntChoiceList( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, IntChoiceList_t &list )
{
	if ( !Q_stricmp( pChoiceListType, "particlefield" ) )
	{
		for ( int i = 0; i < MAX_PARTICLE_ATTRIBUTES; ++i )
		{
			const char *pName = g_pParticleSystemMgr->GetParticleFieldName( i );
			if ( pName )
			{
				int j = list.AddToTail();
				list[j].m_nValue = i;
				list[j].m_pChoiceString = pName;
			}
		}
		return true;
	}

	if ( !Q_stricmp( pChoiceListType, "particlefield_scalar" ) )
	{
		for ( int i = 0; i < MAX_PARTICLE_ATTRIBUTES; ++i )
		{
			if ( ( ATTRIBUTES_WHICH_ARE_VEC3S_MASK & ( 1 << i ) ) != 0 )
				continue;

			const char *pName = g_pParticleSystemMgr->GetParticleFieldName( i );
			if ( pName )
			{
				int j = list.AddToTail();
				list[j].m_nValue = i;
				list[j].m_pChoiceString = pName;
			}
		}
		return true;
	}

	if ( !Q_stricmp( pChoiceListType, "particlefield_vector" ) )
	{
		for ( int i = 0; i < MAX_PARTICLE_ATTRIBUTES; ++i )
		{
			if ( ( ATTRIBUTES_WHICH_ARE_VEC3S_MASK & ( 1 << i ) ) == 0 )
				continue;

			const char *pName = g_pParticleSystemMgr->GetParticleFieldName( i );
			if ( pName )
			{
				int j = list.AddToTail();
				list[j].m_nValue = i;
				list[j].m_pChoiceString = pName;
			}
		}
		return true;
	}

	if ( !Q_stricmp( pChoiceListType, "particlefield_rotation" ) )
	{
		for ( int i = 0; i < MAX_PARTICLE_ATTRIBUTES; ++i )
		{
			if ( ( ATTRIBUTES_WHICH_ARE_ROTATION & ( 1 << i ) ) == 0 )
				continue;

			const char *pName = g_pParticleSystemMgr->GetParticleFieldName( i );
			if ( pName )
			{
				int j = list.AddToTail();
				list[j].m_nValue = i;
				list[j].m_pChoiceString = pName;
			}
		}
		return true;
	}

	if ( !Q_stricmp( pChoiceListType, "particlefield_activity" ) )
	{
		for ( int i = 0; i < g_pParticleSystemMgr->Query()->GetActivityCount(); ++i )
		{
			const char *pName = g_pParticleSystemMgr->Query()->GetActivityNameFromIndex( i );
			if ( pName )
			{
				int j = list.AddToTail();
				list[j].m_nValue = i;
				list[j].m_pChoiceString = pName;
			}
		}
		return true;
	}

	return false;
}


const char *CMovieDoc::GetElementChoiceString( const char *pChoiceListType, CDmElement *pElement, 
		const char *pAttributeName, bool bArrayElement, CDmElement *pValue )
{
	return GetChoiceString( pValue );
}

void CMovieDoc::Release()
{
	// And clears the undo history
	g_pDataModel->ClearUndo();

	// This is not undoable...
	CDisableUndoScopeGuard guard;

	DeleteGameElements();

	if ( IsTrackingMidiTime() )
	{
		StopTrackingMidiTime();
	}
	if ( m_midiHdr.lpData )
	{
		delete[] m_midiHdr.lpData;
	}

	m_CurrentOperators.RemoveAll();
	// Clear out the entire operator list
	CUtlVector< IDmeOperator* > nullOperators;
	g_pDmElementFramework->SetOperators( nullOperators );

	m_Session.Shutdown();

	ReleaseClipboardData( m_ProceduralPresetData );
	m_ProceduralPresetData.Purge();

	ReportElementStats();
	SetElementPropertiesChoices( NULL );
	
	g_pDataModel->RemoveOnElementCreatedCallback( "DmeFilmClip", this );
	
	delete this;
}

CDmElement *CMovieDoc::GetUISettings() const
{
	CDmElement *pSettings = m_Session.GetSettings();
	if ( !pSettings )
		return NULL;

	return pSettings->GetValueElement< CDmElement >( "uiSettings" );
}

CDmElement* CMovieDoc::GetRenderSettings() const
{
	CDmElement *pSettings = m_Session.GetSettings();
	if ( !pSettings )
		return NULL;

	return pSettings->GetValueElement< CDmElement >( "renderSettings" );
}

CDmElement* CMovieDoc::GetMovieSettings() const
{
	CDmElement *pSettings = m_Session.GetSettings();
	if ( !pSettings )
		return NULL;

	return pSettings->GetValueElement< CDmElement >( "movieSettings" );
}

CDmElement* CMovieDoc::GetSharedPresetGroupSettings() const
{
	CDmElement *pSettings = m_Session.GetSettings();
	if ( !pSettings )
		return NULL;

	return pSettings->GetValueElement< CDmElement >( "sharedPresetGroupSettings" );
}

bool CMovieDoc::ImportRenderSettings( const char *pFileName )
{
	CDmElement *pRenderSettings = NULL;
	DmFileId_t fid = g_pDataModel->RestoreFromFile( pFileName, "GAME", "sfm_settings", &pRenderSettings, CR_COPY_NEW );
	if ( fid != DMFILEID_INVALID && pRenderSettings )
	{
		if ( !V_stricmp( pRenderSettings->GetName(), "renderSettings" ) )
		{
			if ( CDmElement *pSettings = m_Session.GetSettings() )
			{
				CUndoScopeGuard sg( "Import Render Settings" );
				pSettings->SetValue< CDmElement >( "renderSettings", pRenderSettings );
				return true;
			}
		}
		g_pDataModel->UnloadFile( fid );
	}
	return false;
}

bool CMovieDoc::ImportMovieSettings( const char *pFileName )
{
	CDmElement *pMovieSettings = NULL;
	DmFileId_t fid = g_pDataModel->RestoreFromFile( pFileName, "GAME", "sfm_settings", &pMovieSettings, CR_COPY_NEW );
	if ( fid != DMFILEID_INVALID && pMovieSettings )
	{
		if ( !V_stricmp( pMovieSettings->GetName(), "movieSettings" ) )
		{
			if ( CDmElement *pSettings = m_Session.GetSettings() )
			{
				CUndoScopeGuard sg( "Import Movie Settings" );
				pSettings->SetValue< CDmElement >( "movieSettings", pMovieSettings );
				return true;
			}
		}
		g_pDataModel->UnloadFile( fid );
	}
	return false;
}

void CMovieDoc::ResolveUISettings()
{
	/*
	CDmElement *pUISettings = GetUISettings();
	if ( !pUISettings )
		return;
bool bStickyEdges = pUISettings->GetValue< bool >( "toolWindowStickyEdges" );
	*/
	
	
	bool bStickyEdges = CDmeUserSettings::GetSettingsValue< bool >( "uiSettings\\toolWindowStickyEdges", true);

	// Tell the toolwindows
	for ( int i = 0; i < ToolWindow::s_ToolWindows.Count(); ++i )
	{
		ToolWindow *pToolWindow = ToolWindow::s_ToolWindows[ i ];
		if ( pToolWindow )
		{
			pToolWindow->EnableStickyEdges( bStickyEdges );
		}
	}
}

void CMovieDoc::ResolveRenderSettings()
{
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return;

	static ConVarRef ConvarPortalsOpenAll( "r_portalsopenall" );
	static ConVarRef ConvarMotionBlurPercentScreenMax( "mat_motion_blur_percent_of_screen_max" );
	static ConVarRef ConvarMotionBlurStrength( "mat_motion_blur_strength" );
	static ConVarRef ConvarLightAveraging( "r_lightaverage" );
	static ConVarRef ConvarLOD( "r_lod" );

	if ( ConvarPortalsOpenAll.IsValid() )
	{
		ConvarPortalsOpenAll.SetValue( 1 );
	}

	if ( ConvarMotionBlurPercentScreenMax.IsValid() )
	{
		ConvarMotionBlurPercentScreenMax.SetValue( 100.0f );
	}

	if ( ConvarMotionBlurStrength.IsValid() )
	{
		ConvarMotionBlurStrength.SetValue( 6.66666f );
	}

	if ( ConvarLightAveraging.IsValid() )
	{
		ConvarLightAveraging.SetValue( pRenderSettings->GetValue( "lightAverage", 0 ) );
	}

	if ( ConvarLOD.IsValid() )
	{
		ConvarLOD.SetValue( pRenderSettings->GetValue( "modelLod", 0 ) );
	}
}

void CMovieDoc::SetEngineFrameSync( bool bSync )
{
	static ConVarRef host_syncfps( "host_syncfps" );
	static ConVarRef host_framerate( "host_framerate" );

	if ( host_syncfps.IsValid() && host_framerate.IsValid() )
	{
		float fps = GetFrameRate().GetFramesPerSecond();
		if ( host_syncfps.GetBool() != bSync )
		{
			host_syncfps.SetValue( bSync );
			host_framerate.SetValue( bSync ? fps : 0.0f );

			if ( bSync )
			{
				Msg( "Enabled engine frame syncing, %f fps\n", fps );
			}
			else
			{
				Msg( "Disabled engine frame syncing\n" );
			}
		}
		if ( bSync && host_framerate.GetFloat() != fps )
		{
			Msg( "Changed frame sync framerate to %f fps\n", fps );
			host_framerate.SetValue( fps );
		}
	}
}


bool CMovieDoc::SaveChanges( const char *pFilename )
{
	if ( m_bValid && m_Session.Root() )
	{
		// This is not undoable...
		CDisableUndoScopeGuard guard;

		// Don't store work camera into file
		CDmeDag *pWorkParent = m_hWorkCamera->GetParent();
		m_hWorkCamera->OnAttachToDmeDag( NULL, false );

		bool bSuccess = g_pDataModel->SaveToFile( pFilename, IFM_PATHID, g_pDataModel->GetDefaultEncoding( SFM_SESSION_FILE_FORMAT ), SFM_SESSION_FILE_FORMAT, m_Session.Root() );

		m_hWorkCamera->OnAttachToDmeDag( pWorkParent, false );

		if ( !bSuccess )
		{
			return false;
		}

		SetDirty( false );
		// No longer a "new" movie
		m_bNewMovie = false;

		guard.Release();

		// This clears the undo history
		// g_pDataModel->ClearUndo();
	}

	return true;
}

bool CMovieDoc::SaveChanges()
{
	return SaveChanges( GetFileName() );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : char
//-----------------------------------------------------------------------------
const char *CMovieDoc::GetFileName() const
{
	return g_pDataModel->GetFileName( GetFileId() );
}

const char *CMovieDoc::GetFileFormat() const
{
	return SFM_SESSION_FILE_FORMAT;
}


//-----------------------------------------------------------------------------
// What's the frame rate of the document?
//-----------------------------------------------------------------------------
DmeFramerate_t CMovieDoc::GetFrameRate() const
{
	return GetSessionSettingFramerate( SESSION_SETTING_RENDER, "frameRate" );
}

void CMovieDoc::SetSessionFramerate( float fps )
{
	SetSessionSetting( SESSION_SETTING_RENDER, fps, "frameRate" );
	ResolveRenderSettings();
}


template< class T >
void CMovieDoc::SetSessionSetting( SessionSettingType_t sessionSettingType, const T &value, const char *strSetting )
{
	CDisableUndoScopeGuard sg;

	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );
	if ( !pSettings )
		return;

	pSettings->SetValue( strSetting, value );
}

CDmElement *CMovieDoc::GetSessionSettingElement( SessionSettingType_t sessionSettingType ) const
{
	switch ( sessionSettingType )
	{
	case SESSION_SETTING_RENDER:
		return GetRenderSettings();

	case SESSION_SETTING_POSTER:
		{
			CDmElement *pSettings = m_Session.GetSettings();
			return pSettings ? pSettings->GetValueElement< CDmElement >( "posterSettings" ) : pSettings;
		}
	case SESSION_SETTING_MOVIE:
		return GetMovieSettings();

	case SESSION_SETTING_PROGRESSIVE_REFINEMENT:
		{
			CDmElement *pRenderSettings = GetRenderSettings();
			return pRenderSettings ? pRenderSettings->GetValueElement< CDmElement >( "ProgressiveRefinement" ) : NULL;
		}
	default:
		return NULL;
	}
}

float CMovieDoc::GetSessionSettingFloat( SessionSettingType_t sessionSettingType, const char *strSetting, float flDefaultValue /* = 0.0f */ ) const
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return flDefaultValue;

	return pSettings->GetValue<float>( strSetting, flDefaultValue );
}

int CMovieDoc::GetSessionSettingInt( SessionSettingType_t sessionSettingType, const char *strSetting, int nDefaultValue /* = -1 */ ) const
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return -1;

	return pSettings->GetValue<int>( strSetting, nDefaultValue );
}

bool CMovieDoc::GetSessionSettingBool( SessionSettingType_t sessionSettingType, const char *strSetting ) const
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return false;

	return pSettings->GetValue<bool>( strSetting, false );
}

const char *CMovieDoc::GetSessionSettingString( SessionSettingType_t sessionSettingType, const char *strSetting )
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return NULL;

	return pSettings->GetValueString( strSetting );
}

DmeTime_t CMovieDoc::GetSessionSettingTime( SessionSettingType_t sessionSettingType, const char *strSetting ) const
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return DMETIME_INVALID;

	return pSettings->GetValue<DmeTime_t>( strSetting, DMETIME_INVALID );
}

DmeFramerate_t CMovieDoc::GetSessionSettingFramerate( SessionSettingType_t sessionSettingType, const char *strSetting ) const
{
	CDmElement *pSettings = GetSessionSettingElement( sessionSettingType );

	if ( !pSettings )
		return DmeFramerate_t( 24.0f );

	return DmeFramerate_t( pSettings->GetValue<float>( strSetting, 24.0f ) );
}

// Poster layoff dialog settings
void CMovieDoc::SetSessionPosterWidth( int nWidth )
{
	SetSessionSetting( SESSION_SETTING_POSTER, nWidth, "width" );
}

float CMovieDoc::GetSessionToneMapScale() const
{
	return GetSessionSettingFloat( SESSION_SETTING_RENDER, "toneMapScale", 1.0f );
}

int CMovieDoc::GetSessionPosterWidth() const
{
	return GetSessionSettingInt( SESSION_SETTING_POSTER, "width" );
}

void CMovieDoc::SetSessionPosterHeight( int nHeight )
{
	SetSessionSetting( SESSION_SETTING_POSTER, nHeight, "height" );
}

int CMovieDoc::GetSessionPosterHeight() const
{
	return GetSessionSettingInt( SESSION_SETTING_POSTER, "height" );
}

void CMovieDoc::SetSessionPosterDPI( int nDPI )
{
	SetSessionSetting( SESSION_SETTING_POSTER, nDPI, "DPI" );
}

int CMovieDoc::GetSessionPosterDPI() const
{
	return GetSessionSettingInt( SESSION_SETTING_POSTER, "DPI" );
}

void CMovieDoc::SetSessionPosterConstrainAspect( bool bConstrainAspect )
{
	SetSessionSetting( SESSION_SETTING_POSTER, bConstrainAspect, "constrainAspect" );
}

bool CMovieDoc::GetSessionPosterConstrainAspect() const
{
	return GetSessionSettingBool( SESSION_SETTING_POSTER, "constrainAspect" );
}

void CMovieDoc::SetSessionPosterHeightInPixels( bool bHeightInPixels )
{
	SetSessionSetting( SESSION_SETTING_POSTER, bHeightInPixels, "heightInPixels" );
}

bool CMovieDoc::GetSessionPosterHeightInPixels() const
{
	return GetSessionSettingBool( SESSION_SETTING_POSTER, "heightInPixels" );
}

void CMovieDoc::SetSessionPosterWidthInPixels( bool bWidthInPixels )
{
	SetSessionSetting( SESSION_SETTING_POSTER, bWidthInPixels, "widthInPixels" );
}

bool CMovieDoc::GetSessionPosterWidthInPixels() const
{
	return GetSessionSettingBool( SESSION_SETTING_POSTER, "widthInPixels" );
}

void CMovieDoc::SetSessionPosterFilename( const char *pFilename )
{
	SetSessionSetting( SESSION_SETTING_POSTER, pFilename, "filename" );
}

const char *CMovieDoc::GetSessionPosterFilename()
{
	return GetSessionSettingString( SESSION_SETTING_POSTER, "filename" );
}

// Movie layoff dialog settings
void CMovieDoc::SetSessionMovieVideoTarget( VideoFileType_t targetFileType )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, ( int )targetFileType, "videoTarget" );
}

VideoFileType_t CMovieDoc::GetSessionMovieVideoTarget() const
{
	return ( VideoFileType_t )GetSessionSettingInt( SESSION_SETTING_MOVIE, "videoTarget" );
}

void CMovieDoc::SetSessionMovieAudioTarget( AudioFileType_t targetFileType )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, ( int )targetFileType, "audioTarget" );
}

AudioFileType_t CMovieDoc::GetSessionMovieAudioTarget() const
{
	return ( AudioFileType_t )GetSessionSettingInt( SESSION_SETTING_MOVIE, "audioTarget" );
}

void CMovieDoc::SetSessionMovieStereoscopic( bool bStereoscopic )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, bStereoscopic, "stereoscopic" );
}

bool CMovieDoc::GetSessionMovieStereoscopic() const
{
	return GetSessionSettingBool( SESSION_SETTING_MOVIE, "stereoscopic" );
}

void CMovieDoc::SetSessionMovieStereoSingleFile( bool bStereoSingleFile )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, bStereoSingleFile, "stereoSingleFile" );
}

bool CMovieDoc::GetSessionMovieStereoSingleFile() const
{
	return GetSessionSettingBool( SESSION_SETTING_MOVIE, "stereoSingleFile" );
}

void CMovieDoc::SetSessionMovieClearDecals( bool bClearDecals )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, bClearDecals, "clearDecals" );
}

bool CMovieDoc::GetSessionMovieClearDecals() const
{
	return GetSessionSettingBool( SESSION_SETTING_MOVIE, "clearDecals" );
}

void CMovieDoc::SetSessionMovieHeight( int nHeight )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, nHeight, "height" );
}

int CMovieDoc::GetSessionMovieHeight() const
{
	return GetSessionSettingInt( SESSION_SETTING_MOVIE, "height" );
}

void CMovieDoc::SetSessionMovieWidth( int nWidth )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, nWidth, "width" );
}

int CMovieDoc::GetSessionMovieWidth() const
{
	return GetSessionSettingInt( SESSION_SETTING_MOVIE, "width" );
}

void CMovieDoc::SetSessionMovieFilename( const char *pFilename )
{
	SetSessionSetting( SESSION_SETTING_MOVIE, pFilename, "filename" );
}

const char *CMovieDoc::GetSessionMovieFilename()
{
	return GetSessionSettingString( SESSION_SETTING_MOVIE, "filename" );
}


GameRenderFlags_t CMovieDoc::GetSessionDrawGameRenderablesMask() const
{
	return ( GameRenderFlags_t )GetSessionSettingInt( SESSION_SETTING_RENDER, "drawGameRenderablesMask" );
}

ToolRenderFlags_t CMovieDoc::GetSessionDrawToolRenderablesMask() const
{
	return ( ToolRenderFlags_t )GetSessionSettingInt( SESSION_SETTING_RENDER, "drawToolRenderablesMask" );
}

void CMovieDoc::SetSessionDrawGameRenderablesMask( GameRenderFlags_t mask )
{
	SetSessionSetting( SESSION_SETTING_RENDER, ( int )mask, "drawGameRenderablesMask" );
}

void CMovieDoc::SetSessionDrawToolRenderablesMask( ToolRenderFlags_t mask )
{
	SetSessionSetting( SESSION_SETTING_RENDER, ( int )mask, "drawToolRenderablesMask" );
}

bool CMovieDoc::IsDrawingRecordedRenderableInTool( ToolRenderFlags_t flag ) const
{
	return ( GetSessionDrawToolRenderablesMask() & flag ) != 0;
}

bool CMovieDoc::IsDrawingGameRenderableInTool( GameRenderFlags_t flag ) const
{
	return ( GetSessionDrawGameRenderablesMask() & flag ) != 0;
}

bool CMovieDoc::IsSessionProgressiveRefinementEnabled() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" );
}

void CMovieDoc::SetSessionProgressiveRefinementEnabled( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "on" );
}

void CMovieDoc::SetSessionDepthOfFieldEnabled( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "useDepthOfField" );
}

//-----------------------------------------------------------------------------
// Does the session have Depth of Field enabled?
//-----------------------------------------------------------------------------
bool CMovieDoc::IsSessionDepthOfFieldEnabled() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" ) && GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "useDepthOfField" );
}


void CMovieDoc::SetSessionAntialiasingEnabled( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "useAntialiasing" );
}

//-----------------------------------------------------------------------------
// Does the session have AA Jitter enabled?
//-----------------------------------------------------------------------------
bool CMovieDoc::IsSessionAntialiasingEnabled() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" ) && GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "useAntialiasing" );
}

void CMovieDoc::SetSessionShowingFocalPlane( bool bEnable )
{
	m_appSettings.m_bShowFocalPlane = bEnable;
}

bool CMovieDoc::IsSessionShowingFocalPlane() const
{
	return m_appSettings.m_bShowFocalPlane;
}

void CMovieDoc::SetSessionShowingCameraFrustum( bool bEnable )
{
	m_appSettings.m_bShowCameraFrustum = bEnable;
}

bool CMovieDoc::IsSessionShowingCameraFrustum() const
{
	return m_appSettings.m_bShowCameraFrustum;
}

void CMovieDoc::SetSessionShowingViewTargets( bool bEnable )
{
	m_appSettings.m_bShowViewTargets = bEnable;
}

bool CMovieDoc::IsSessionShowingViewTargets() const
{
	return m_appSettings.m_bShowViewTargets;
}

void CMovieDoc::SetSessionEngineCameraEffectsEnabled( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_RENDER, bEnable, "engineCameraEffects" );
}

bool CMovieDoc::IsSessionEngineCameraEffectsEnabled() const
{
	return GetSessionSettingBool( SESSION_SETTING_RENDER, "engineCameraEffects" );
}

void CMovieDoc::SetSessionStereoFlipEnabled( bool bEnable )
{
	m_appSettings.m_bStereoFlip = bEnable;
}

bool CMovieDoc::IsSessionStereoFlipEnabled() const
{
	return m_appSettings.m_bStereoFlip;
}

int CMovieDoc::GetSessionAmbientOcclusionMode() const
{
	return GetSessionSettingInt( SESSION_SETTING_RENDER, "ambientOcclusionMode", 0 );
}

void CMovieDoc::SetSessionAmbientOcclusionMode( int nMode )
{
	SetSessionSetting( SESSION_SETTING_RENDER, nMode, "ambientOcclusionMode" );
}

bool CMovieDoc::GetSessionShowAmbientOcclusion() const
{
	return GetSessionSettingBool( SESSION_SETTING_RENDER, "showAmbientOcclusion" );
}

void CMovieDoc::SetSessionShowAmbientOcclusion( bool bShowAO )
{
	SetSessionSetting( SESSION_SETTING_RENDER, bShowAO, "showAmbientOcclusion" );
}


void CMovieDoc::SetSessionMotionBlurEnabled( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "useMotionBlur" );
}

//-----------------------------------------------------------------------------
// Does the session have Motion Blur enabled?
//-----------------------------------------------------------------------------
bool CMovieDoc::IsSessionMotionBlurEnabled() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" ) && GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "useMotionBlur" );
}

//-----------------------------------------------------------------------------
// Is the session overriding shutter speed across all shots?
//-----------------------------------------------------------------------------
bool CMovieDoc::SessionOverrideShutterSpeed() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "overrideShutterSpeed" );
}

//-----------------------------------------------------------------------------
// What is the shutter speed override value?
//-----------------------------------------------------------------------------
DmeTime_t CMovieDoc::SessionOverrideShutterSpeedValue() const
{
	DmeTime_t defaultShutterSpeed = 0.5f * GetFrameRate().GetTimePerFrame();
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return defaultShutterSpeed;

	CDmElement *pRefinementSettings = pRenderSettings->GetValueElement< CDmElement >( "ProgressiveRefinement" );

	return pRefinementSettings ? pRefinementSettings->GetValue< DmeTime_t >( "overrideShutterSpeedValue", defaultShutterSpeed ) : defaultShutterSpeed;
}

void CMovieDoc::SetSessionOverrideShutterSpeed( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "overrideShutterSpeed" );
}

void CMovieDoc::SetSessionOverrideShutterSpeedValue( DmeTime_t shutterSpeed )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, shutterSpeed, "overrideShutterSpeedValue" );
}

void CMovieDoc::SetSessionOverrideDepthOfFieldQuality( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "overrideDepthOfFieldQuality" );
}

//-----------------------------------------------------------------------------
// Is the session overriding Depth of Field quality across all shots?
//-----------------------------------------------------------------------------
bool CMovieDoc::SessionOverrideDepthOfFieldQuality() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" ) && GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "overrideDepthOfFieldQuality" );
}

void CMovieDoc::SetSessionOverrideDepthOfFieldQualityValue( int nValue )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, nValue, "overrideDepthOfFieldQualityValue" );
}

//-----------------------------------------------------------------------------
// What is the Depth of Field Quality override value?
//-----------------------------------------------------------------------------
int CMovieDoc::SessionOverrideDepthOfFieldQualityValue() const
{
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return 0;

	CDmElement *pRefinementSettings = pRenderSettings->GetValueElement< CDmElement >( "ProgressiveRefinement" );
	if ( !pRefinementSettings )
		return 0;

	return pRefinementSettings->GetValue<int>( "overrideDepthOfFieldQualityValue", 1 );
}

void CMovieDoc::SetSessionOverrideMotionBlurQuality( bool bEnable )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, bEnable, "overrideMotionBlurQuality" );
}

//-----------------------------------------------------------------------------
// Is the session overriding Motion Blur quality across all shots?
//-----------------------------------------------------------------------------
bool CMovieDoc::SessionOverrideMotionBlurQuality() const
{
	return GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "on" ) && GetSessionSettingBool( SESSION_SETTING_PROGRESSIVE_REFINEMENT, "overrideMotionBlurQuality" );
}

void CMovieDoc::SetSessionOverrideMotionBlurQualityValue( int nValue )
{
	SetSessionSetting( SESSION_SETTING_PROGRESSIVE_REFINEMENT, nValue, "overrideMotionBlurQualityValue" );
}

//-----------------------------------------------------------------------------
// What is the Motion Blur Quality override value?
//-----------------------------------------------------------------------------
int CMovieDoc::SessionOverrideMotionBlurQualityValue() const
{
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return 0;

	CDmElement *pRefinementSettings = pRenderSettings->GetValueElement< CDmElement >( "ProgressiveRefinement" );
	if ( !pRefinementSettings )
		return 0;

	return pRefinementSettings->GetValue<int>( "overrideMotionBlurQualityValue", 1 );
}


//
// Getters for Shutter Speed, AA, DoF and Motion blur
// These resolve session-wide overrides vs individual camera settings
//
DmeTime_t CMovieDoc::GetShutterSpeed() const
{
	if ( SessionOverrideShutterSpeed() )
		return SessionOverrideShutterSpeedValue();

	if ( const CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() ) )
		return pCamera->GetShutterSpeed();

	return 0.5f * GetFrameRate().GetTimePerFrame();
}

int CMovieDoc::GetDepthOfFieldQuality( const CDmeCamera *pCamera ) const
{
	if ( !IsSessionDepthOfFieldEnabled() )
		return 0;

	if ( !pCamera )
	{
		pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	}

	if ( SessionOverrideDepthOfFieldQuality() )
	{
		return clamp( SessionOverrideDepthOfFieldQualityValue(), 0, SFM_MAX_DOF_QUALITY );
	}
	else
	{
		return pCamera ? clamp( pCamera->GetDepthOfFieldQuality(), 0, SFM_MAX_DOF_QUALITY ) : 0;
	}
}

int CMovieDoc::GetMotionBlurQuality( const CDmeCamera *pCamera ) const
{
	if ( !IsSessionMotionBlurEnabled() )
		return 0;

	if ( !pCamera )
	{
		pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	}

	if ( SessionOverrideMotionBlurQuality() )
	{
		return clamp( SessionOverrideMotionBlurQualityValue(), 0, SFM_MAX_MOTION_BLUR_QUALITY );
	}
	else
	{
		return pCamera ? clamp( pCamera->GetMotionBlurQuality(), 0, SFM_MAX_MOTION_BLUR_QUALITY ) : 0;
	}
}

const char *CMovieDoc::GetMapName()
{
	if ( m_hCurrentMovie.Get() == NULL )
		return "";

	const char *pMapName = m_hCurrentMovie->GetMapName();
	if ( !pMapName || !*pMapName )
	{
		CDmeFilmClip *pShot = GetCurrentShot();
		pMapName = pShot ? pShot->GetMapName() : "";
	}
	return pMapName;
}

void CMovieDoc::SetMapName( const char *pMapName )
{
	CDmeFilmClip *pMovie = m_hCurrentMovie;
	if ( !pMovie )
		return;

	const char *pMovieMapName = pMovie->GetMapName();
	if ( !pMovieMapName || !*pMovieMapName )
	{
		if ( CDmeFilmClip *pShot = GetCurrentShot() )
		{
			const char *pShotMapName = pShot->GetMapName();
			if ( pShotMapName && *pShotMapName )
			{
				pShot->SetMapName( pMapName );
				return;
			}
		}
	}

	pMovie->SetMapName( pMapName );
}


bool CMovieDoc::IsDirty()
{
	return m_bDirty;
}

void CMovieDoc::SetDirty( bool dirty )
{
	bool changed = dirty != m_bDirty;

	m_bDirty = dirty;
	if ( changed )
	{
		g_pMovieMaker->SetDirty( m_bDirty );
	}
}

void CMovieDoc::SetCameraDirty()
{
	m_bCameraDirty = true;
}


CDmeGameModel *FindDmeGameModel( CDmeDag *pDag, CDmeChannel *pChannel )
{
	if ( pDag == NULL || pChannel == NULL )
		return NULL;

	CDmElement *pToElement = pChannel->GetToElement();

	int nChildren = pDag->GetChildCount();
	for ( int i = 0; i < nChildren; ++i )
	{
		CDmeDag *pChild = pDag->GetChild( i );
		if ( pChild == pToElement || pChild->GetTransform() == pToElement )
		{
			Assert( pChild->IsA< CDmeGameModel >() );
			return CastElement< CDmeGameModel >( pChild );
		}
	}

	Assert( 0 );
	return NULL;
}

CDmeChannel *FindVisibilityChannel( CDmeChannelsClip *pChannelsClip )
{
	int nChannels = pChannelsClip->m_Channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
		const char *pFromAttr = pChannel->GetValueString ( "fromAttribute" );
		if ( Q_strcmp( pFromAttr, "visible" ) == 0 )
		{
			return pChannel;
		}
	}
	return NULL;
}

CDmeChannel *FindChannel( CDmeChannelsClip *pChannelsClip, CDmElement *pToElement, const char *pToAttr = NULL )
{
	if ( pChannelsClip == NULL )
		return NULL;

	int nChannels = pChannelsClip->m_Channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
		if ( !pChannel )
			continue;

		CDmElement *pElement = pChannel->GetValueElement< CDmElement >( "toElement" );
		if ( pElement != pToElement )
			continue;

		if ( !pToAttr )
			return pChannel;

		const char *pAttr = pChannel->GetValueString( "toAttribute" );
		if ( !Q_strcmp( pToAttr, pAttr ) )
			return pChannel;
	}
	return NULL;
}

CDmeChannel *FindChannel( CDmeFilmClip *pFilmClip, CDmElement *pToElement, const char *pToAttr, CDmeChannelsClip **ppChannelsClip = NULL, CDmeTrack **ppTrack = NULL, CDmeTrackGroup **ppTrackGroup = NULL )
{
	int nTrackGroups = pFilmClip->GetTrackGroupCount();
	for ( int i = 0; i < nTrackGroups; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pFilmClip->GetTrackGroup( i );
		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
			CDmeChannel *pChannel = FindChannel( pChannelsClip, pToElement, pToAttr );
			if ( pChannel )
			{
				if ( ppChannelsClip )
				{
					*ppChannelsClip = pChannelsClip;
				}
				if ( ppTrack )
				{
					*ppTrack = pTrack;
				}
				if ( ppTrackGroup )
				{
					*ppTrackGroup = pTrackGroup;
				}
				return pChannel;
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END();
	}
	return NULL;
}

CDmeChannel *CopyChannel( CDmeChannel *pChannel, CDmeChannelsClip *pChannelsClip, CDmElement *pFromElement, CDmElement *pToElement )
{
	if ( pChannel == NULL )
		return NULL;

	CDmeChannel *pNewChannel = pChannel->Copy( );

	pNewChannel->SetValue( "fromElement", pFromElement );
	pNewChannel->SetValue( "toElement", pToElement );

	pChannelsClip->m_Channels.AddToTail( pNewChannel );

	return pChannel;
}

template < class T >
CDmeChannel *CreateRecordingChannel( const char *pName, CDmeChannelsClip *pChannelsClip, CDmElement *pElement, const char *pAttrName, const T &value )
{
	pElement->SetValue( pAttrName, value ); // must do this first, in case it needs to create the attribute, which must exist before trying to get the log

	CDmeChannel *pChannel = CreateElement< CDmeChannel >( pName, pChannelsClip->GetFileId() );
	pChannel->SetMode( CM_RECORD );
	pChannel->SetInput( pElement, pAttrName );
	pChannel->SetOutput( pElement, pAttrName );

	pChannelsClip->m_Channels.AddToTail( pChannel );

	return pChannel;
}

template < class T >
void CreateRecordingChannelFromArray( DmeEntityLog_t *pLog, CDmElement *pElement, const char *pAttrNameStem, const T* pValues, int nNumElements )
{
	for ( int i = 0; i < nNumElements; ++i )
	{
		char szAttName[32];
		Q_snprintf( szAttName, sizeof( szAttName ), "%s_%d", pAttrNameStem, i );
		CreateRecordingChannel( szAttName, pLog->hChannelsClip, pLog->hModel, szAttName, pValues[ i ] );
	}
}

int g_nTotalChannels = 0;
int g_nRemovedChannels = 0;
int g_nTotalKeys = 0;
int g_nRemovedKeys = 0;

void RemoveConstantValuedChannelsFromChannelsClip( CDmeChannelsClip *pChannelsClip )
{
	int nChannels = pChannelsClip->m_Channels.Count();
	int nOriginalChannels = nChannels;
	for ( int ci = 0; ci < nChannels; ++ci )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ ci ];
		if ( !pChannel )
			continue;

		CDmeLog *pLog = pChannel->GetLog();
		if ( !pLog || !pLog->IsConstantValued() )
			continue;

		pChannelsClip->m_Channels.FastRemove( ci );
		--ci;
		--nChannels;
	}

	g_nTotalChannels += nOriginalChannels;
	g_nRemovedChannels += nOriginalChannels - nChannels;
}

void CMovieDoc::RemoveConstantValuedChannels( CDmeTrackGroup *pTrackGroup )
{
	if ( pTrackGroup && pTrackGroup->IsSubClipTypeAllowed( DMECLIP_CHANNEL ) )
	{
		int nTracks = pTrackGroup->GetTrackCount();
		for ( int ti = 0; ti < nTracks; ++ti )
		{
			CDmeTrack *pTrack = pTrackGroup->GetTrack( ti );
			int nClips = pTrack->GetClipCount();
			for ( int ci = 0; ci < nClips; ++ci )
			{
				CDmeClip *pClip = pTrack->GetClip( ci );
				RemoveConstantValuedChannels( pClip );

				if ( pClip->GetClipType() == DMECLIP_CHANNEL )
				{
					CDmeChannelsClip *pChannelsClip = static_cast< CDmeChannelsClip* >( pClip );
					if ( pChannelsClip->m_Channels.Count() == 0 )
					{
						pTrack->RemoveClip( ci );
						--ci;
						--nClips;
					}
				}
			}
		}
	}
}

void CMovieDoc::RemoveConstantValuedChannels( CDmeClip *pParentClip )
{
	if ( pParentClip->GetClipType() == DMECLIP_CHANNEL )
	{
		RemoveConstantValuedChannelsFromChannelsClip( static_cast<CDmeChannelsClip*>( pParentClip ) );
	}

	if ( pParentClip->GetFilmTrackGroup() )
	{
		RemoveConstantValuedChannels( pParentClip->GetFilmTrackGroup() );
	}

	int gc = pParentClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		RemoveConstantValuedChannels( pParentClip->GetTrackGroup(i) );
	}
}

void RemoveRedundantKeysInLogsFromChannelsClip( CDmeChannelsClip *pChannelsClip )
{
	int nChannels = pChannelsClip->m_Channels.Count();
	for ( int ci = 0; ci < nChannels; ++ci )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ ci ];
		if ( !pChannel )
			continue;

		CDmeLog *pLog = pChannel->GetLog();
		if ( !pLog )
			continue;

		int nKeys = pLog->GetKeyCount();
		pLog->RemoveRedundantKeys( false );
		g_nTotalKeys += nKeys;
		g_nRemovedKeys += nKeys - pLog->GetKeyCount();
	}
}

void CMovieDoc::RemoveRedundantKeysInLogs( CDmeTrack *pTrack )
{
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_CHANNEL )
		return;

	int nClips = pTrack->GetClipCount();
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeChannelsClip *pClip = CastElement< CDmeChannelsClip >( pTrack->GetClip( i ) );
		if ( !pClip )
			continue;

		RemoveRedundantKeysInLogs( pClip );
	}
}

void CMovieDoc::RemoveRedundantKeysInLogs( CDmeTrackGroup *pTrackGroup )
{
	if ( !pTrackGroup || !pTrackGroup->IsSubClipTypeAllowed( DMECLIP_CHANNEL ) )
		return;

	int nTracks = pTrackGroup->GetTrackCount();
	for ( int i = 0; i < nTracks; ++i )
	{
		RemoveRedundantKeysInLogs( pTrackGroup->GetTrack( i ) );
	}
}

void CMovieDoc::RemoveRedundantKeysInLogs( CDmeClip *pParentClip )
{
	if ( pParentClip->GetClipType() == DMECLIP_CHANNEL )
	{
		RemoveRedundantKeysInLogsFromChannelsClip( static_cast< CDmeChannelsClip* >( pParentClip ) );
		return;
	}

	if ( pParentClip->GetFilmTrackGroup() )
	{
		RemoveRedundantKeysInLogs( pParentClip->GetFilmTrackGroup() );
	}

	int gc = pParentClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		RemoveRedundantKeysInLogs( pParentClip->GetTrackGroup(i) );
	}
}

void CMovieDoc::ClearEntityLogs()
{
	DestroyAllPuppets();

	for ( int i = m_entityLog.FirstInorder(); i != m_entityLog.InvalidIndex(); i = m_entityLog.NextInorder( i ) )
	{
		delete m_entityLog[ i ];
		m_entityLog[ i ] = NULL;
	}

	m_entityLog.RemoveAll();
	m_createdEntities.RemoveAll();
}

void CMovieDoc::ReloadFromDatabase( const char *pFullPath )
{
	CDisableUndoScopeGuard guard;

	Assert( !m_Session.Root() );
	m_bValid = false;

	CDmElement *root = NULL;
	COM_TimestampedLog( "CMovieDoc::ReloadFromDatabase(Start)" );
	float flStart = Plat_FloatTime();
	DmFileId_t fid = g_pDataModel->RestoreFromFile( pFullPath, IFM_PATHID, SFM_SESSION_FILE_FORMAT, &root, CR_DELETE_NEW );
	float flEnd = Plat_FloatTime();
	COM_TimestampedLog( "CMovieDoc::ReloadFromDatabase(End)" );
	DevMsg( "Unserialize %s took %.3f seconds\n", pFullPath, flEnd - flStart );
	if ( fid == DMFILEID_INVALID )
		return;

	m_Session.SetRoot( root );
	if ( !m_Session.Root() )
		return;

	// FIXME!
	m_Session.Root()->SetValue( "editorType", "ifm" );

	m_hCurrentMovie = m_Session.Root()->GetValueElement< CDmeFilmClip >( "activeClip" );
	m_hClipStack.RemoveAll();
	m_hClipStack.AddClipToTail( m_hCurrentMovie );
	RunConCommands( m_hCurrentMovie );

	m_Session.CreateSessionSettings();

// 	ReloadSharedPresets();

	// Set up environment to correspond to settings
	ResolveRenderSettings();
	ResolveUISettings();

	if ( !m_hCurrentMovie.Get() )
		return;

	m_entityRecordFlags = RECORD_NONE;
	m_cameraPosRecordMode = RM_PLAYING_CLIP;
	m_cameraRotRecordMode = RM_PLAYING_CLIP;
	m_cameraFovRecordMode = RM_PLAYING_CLIP;
	m_soundRecordMode = RM_PLAYING_CLIP;
	m_narrationRecordMode = RM_PLAYING_GAME;

	m_bValid = true;
	SetDirty( false );

#if DMX_PROFILE_UNSERIALIZE > 1
	exit( 1 );
#endif

	if ( !CommandLine()->FindParm( "-sfm_noload" ) )
	{
		LoadLevel();
	}
}

void CMovieDoc::CreateNewMovie( const char *pSessionName )
{
	// This is not undoable...
	CAppDisableUndoScopeGuard guard( "CMovieDoc::CreateNewMovie", NOTIFY_CHANGE_OTHER );

	Assert( !m_Session.Root() );
	m_bValid = false;

	// a movie currently consists of: (this is all just temporary until clips take over more completely)
	// a generic "root" node
	//		movie - a clip node whose subclips are the movie sequence
	//		cameras - an array of cameras used throughout the movie
	//		clips - an array of clips used throughout the movie
	m_Session.Init();
	CDmElement *pRoot = m_Session.Root();
	if ( !pRoot )
		return;

	// Set up environment to correspond to settings
	ResolveRenderSettings();	
	ResolveUISettings();

	DmFileId_t fileid = g_pDataModel->FindOrCreateFileId( pSessionName );
	pRoot->SetFileId( fileid, TD_DEEP );
	g_pDataModel->SetFileRoot( fileid, pRoot->GetHandle() );

	m_hCurrentMovie = m_Session.Root()->GetValueElement<CDmeFilmClip>( "sequence" );
	m_hClipStack.RemoveAll();
	m_hClipStack.AddClipToTail( m_hCurrentMovie );
	RunConCommands( m_hCurrentMovie );

	// Wipe undo history...
	g_pDataModel->ClearUndo();

	m_entityRecordFlags = RECORD_NONE;
	m_soundRecordMode = RM_PLAYING_GAME;
	m_cameraPosRecordMode = RM_PLAYING_GAME;
	m_cameraRotRecordMode = RM_PLAYING_GAME;
	m_cameraFovRecordMode = RM_PLAYING_GAME;
	m_narrationRecordMode = RM_PLAYING_GAME;

	// New files are dirty by default
	if ( m_Session.Root() )
	{
		m_bValid = true;
		SetDirty( false );
	}
}

void CMovieDoc::ReattachToModel( CDmeFilmClip *pClip )
{
	if ( !pClip )
		return;

	CAnimSetGroupAnimSetTraversal traversal( pClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		ReattachAnimationSetToGameModel( pAnimSet, pClip );
	}

	ReattachToModel( pClip, pClip->GetScene() );

	if ( CAnimationSetEditor *pAnimSetEditor = g_pMovieMaker->GetAnimationSetEditor() )
	{
		pAnimSetEditor->OnControlsAddedOrRemoved();
	}
}

void CMovieDoc::ReattachToModel( CDmeFilmClip *pClip, CDmeDag *pRootDag )
{
	if ( !pClip || !pRootDag )
		return;

	CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( pRootDag );
	if ( pGameModel )
	{
		CDmeAnimationSet *pAnimationSet = FindAncestorReferencingElement< CDmeAnimationSet >( pGameModel );
		CDmeChannelsClip *pChannelsClip = FindChannelsClip( pGameModel );
		if ( pChannelsClip )
		{
			ReattachJointControls( pAnimationSet, pGameModel, pClip, pChannelsClip );
		}
		return; // stop early, since we don't expect gamemodels to have gamemodels as children
	}

	int nChildren = pRootDag->GetChildCount();
	for ( int i = 0; i < nChildren; ++i )
	{
		ReattachToModel( pClip, pRootDag->GetChild( i ) );
	}
}

void CMovieDoc::AddDataChangedListener( Panel *panel )
{
	PHandle h;
	h = panel;
	m_ChangeListeners.AddToTail( h );
}

static DmeTime_t g_flLastHostTime = DmeTime_t::InvalidTime();
static int	g_nOnDataChangedAtThisTime;
static CUtlVector< CUtlSymbol > g_changeCallStack;

void CMovieDoc::OnDataChanged( const char *pReason, int nNotifySource, int nNotifyFlags )
{
	VPROF_BUDGET( "CMovieDoc::OnDataChanged", VPROF_BUDGETGROUP_TOOLS );

	RefreshEngineWindow();

//	Msg( "%d %s\n", enginetools->HostFrameCount(), reason );

	bool bDirty = ( nNotifyFlags & NOTIFY_SETDIRTYFLAG ) != 0;
	bool bRefreshUI = ( nNotifyFlags & NOTIFY_CHANGE_MASK ) != 0; 
	bool bRefreshProperties = ( nNotifySource != NOTIFY_SOURCE_PROPERTIES_TREE ) &&
		( ( nNotifyFlags & ( NOTIFY_CHANGE_TOPOLOGICAL | NOTIFY_CHANGE_ATTRIBUTE_ARRAY_SIZE ) ) != 0 );
	bool bRefreshPropertyValues = ( nNotifySource != NOTIFY_SOURCE_PROPERTIES_TREE ) &&
		( nNotifyFlags & NOTIFY_CHANGE_ATTRIBUTE_VALUE ) != 0;

	DmeTime_t hosttime( enginetools->HostTime() );
	if ( hosttime == g_flLastHostTime )
	{
		++g_nOnDataChangedAtThisTime;
		if ( g_nOnDataChangedAtThisTime > 1 )
		{
			Warning( "Multiple calls (%i) to CMovieDoc::OnDataChanged in a single frame, consider optimization\n", g_nOnDataChangedAtThisTime );
			if ( g_nOnDataChangedAtThisTime == 2 )
			{
				Warning( "  %i -> '%s'\n", 1, g_changeCallStack[ 0 ].String() );
			}

			Warning( "  %i -> '%s'\n", g_nOnDataChangedAtThisTime, pReason );
		}
	}
	else
	{
		g_changeCallStack.RemoveAll();
		g_nOnDataChangedAtThisTime = 1;
		g_flLastHostTime = hosttime;
	}

	CUtlSymbol sym;
	sym = pReason;
	g_changeCallStack.AddToTail( sym );

	if ( bDirty )
	{
		SetDirty( true );
	}

	CDmeFilmClip *newMovie = m_Session.Root()->GetValueElement< CDmeFilmClip >( "activeClip" );
	if ( newMovie && m_hCurrentMovie.Get() != newMovie )
	{
		m_hCurrentMovie = newMovie;
		m_hClipStack.RemoveAll();
		m_hClipStack.AddClipToTail( m_hCurrentMovie );
		RunConCommands( m_hCurrentMovie );
	}

	Sim_ChangeClip( GetCurrentShot(), true );

	if ( bRefreshUI )
	{
		VPROF_BUDGET( "CMovieDoc::OnDataChanged: refreshUI", VPROF_BUDGETGROUP_TOOLS );

		int c = m_ChangeListeners.Count();
		for ( int i = c - 1; i >= 0; --i )
		{
			Panel *panel = m_ChangeListeners[ i ].Get();
			if ( !panel )
			{
				m_ChangeListeners.Remove( i );
				continue;
			}

			// Send "DataChanged" message
			KeyValues *kv = new KeyValues( "DataChanged", "notifyFlags", nNotifyFlags );
			kv->SetInt( "source", nNotifySource );
			vgui::ivgui()->PostMessage( panel->GetVPanel(), kv, 0 );
		}
	}

	if ( bRefreshProperties || bRefreshPropertyValues )
	{
		g_pMovieMaker->RefreshProperties( !bRefreshProperties );
	}

	ResolveRenderSettings();
	ResolveUISettings();
}

void CMovieDoc::AddSelectedClipChangedListenter( Panel *panel )
{
	PHandle h;
	h = panel;
	m_SelectionListeners.AddToTail( h );
}

static int	g_nSelectionChangedAtThisTime;
static DmeTime_t g_flSCLastHostTime = DmeTime_t::InvalidTime();
ConVar ifm_debug_notify_selection_changed( "ifm_debug_notify_selection_changed", "0", 0, "Print timing information about clip selection changes" );

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CMovieDoc::NotifySelectionChanged()
{
	VPROF_BUDGET( "CMovieDoc::NotifySelectionChanged", VPROF_BUDGETGROUP_TOOLS );

	if ( IsSuppressingSelectionChanged() )
		return;

	DmeTime_t hosttime( enginetools->HostTime() );
	if ( hosttime == g_flSCLastHostTime )
	{
		++g_nSelectionChangedAtThisTime;
		if ( g_nSelectionChangedAtThisTime > 1 )
		{
			Warning( "Multiple calls (%i) to CMovieDoc::NotifySelectionChanged in a single frame, consider optimization\n", g_nSelectionChangedAtThisTime );
		}
	}
	else
	{
		g_nSelectionChangedAtThisTime = 1;
		g_flSCLastHostTime = hosttime;
	}

	bool bSpew = ifm_debug_notify_selection_changed.GetBool();

	CFastTimer total;
	total.Start();

	int c = m_SelectionListeners.Count();
	for ( int i = c - 1; i >= 0; --i )
	{
		Panel *panel = m_SelectionListeners[ i ].Get();
		if ( !panel )
		{
			m_SelectionListeners.Remove( i );
			continue;
		}

		CFastTimer timer;
		timer.Start();
		// Send "DataChanged" message
		KeyValues *kv = new KeyValues( "SelectedClipChanged" );
		vgui::ipanel()->SendMessage( panel->GetVPanel(), kv, 0 );
		kv->deleteThis();
		timer.End();

		if ( bSpew )
		{
			Msg( "%s took %.3f msec\n", panel->GetName(), timer.GetDuration().GetMillisecondsF() );
		}
	}

	total.End();

	if ( bSpew )
	{
		Msg( " === total %.3f msec\n", total.GetDuration().GetMillisecondsF() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : type - 
//			*clip - 
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveClipFromSelection( SelectionType_t type, CDmeClip *clip )
{
	DmeClipStack_t& list = m_hSelectedClip[ (int)type ];
	bool changed = false;
	int index = list.FindClip( clip );
	if ( index != list.InvalidClipIndex() )
	{
		changed = true;
		list.RemoveClip( index );
	}

	if ( changed )
	{
		NotifySelectionChanged();
	}
}

void CMovieDoc::AddClipsToSelection( SelectionType_t type, bool bAllowMultipleSelections, CUtlVector< CDmeClip * >& clips )
{
	if ( clips.Count() > 0 && type == SELECT_MOVIE )
	{
		g_pMovieMaker->GetTimelinePage()->ClearBookmarkSelection(); // HACK required by selection being implemented all over the place
	}

	int c = clips.Count();

	DmeClipStack_t& list = m_hSelectedClip[ (int)type ];

	bool bChanged = false;

	// If the lists are identical, don't tear down and rebuild the list
	if ( c == list.GetClipCount() )
	{
		for ( int i = 0; i < c ; ++i )
		{
			if ( clips[ i ] != list.GetClip( i ) )
			{
				bChanged = true;
				break;
			}
		}
	}
	else
	{
		bChanged = true;
	}

	if ( bChanged )
	{
		if ( !bAllowMultipleSelections )
		{
			list.RemoveAll();
		}

		for ( int i = 0; i < c ; ++i )
		{
			if ( !clips[ i ] )
				continue;

			// Already in list?
			CDmeClip *pClip = clips[ i ];
			int nSlot = list.FindClip( pClip );
			if ( nSlot != list.InvalidClipIndex() )
			{
				// This guarantees the most recently selected clip is at the end of the list
				list.RemoveClip( nSlot );
			}

			list.AddClipToTail( pClip );
		}

		NotifySelectionChanged();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : type - 
//			multiselect - 
//			*clip - 
//-----------------------------------------------------------------------------
void CMovieDoc::AddClipToSelection( SelectionType_t type, bool multiselect, CDmeClip *clip )
{
	CUtlVector< CDmeClip * > clips;
	clips.AddToTail( clip );
	AddClipsToSelection( type, multiselect, clips );
}


//-----------------------------------------------------------------------------
// Clears the list of selected clips
//-----------------------------------------------------------------------------
void CMovieDoc::ClearSelection( SelectionType_t type )
{
	CUtlVector< CDmeClip * > clips;
	AddClipsToSelection( type, false, clips );
}


//-----------------------------------------------------------------------------
// Select clips in a track based on time
//-----------------------------------------------------------------------------
void CMovieDoc::SelectInTrack( CDmeTrack *pTrack, SelectionType_t type, bool bSelectToRight, DmeTime_t localTime )
{
	VPROF_BUDGET( "CMovieDoc::SelectInTrack", VPROF_BUDGETGROUP_TOOLS );

	int nClipCount = pTrack->GetClipCount();
	for ( int i = 0; i < nClipCount; ++i )
	{
		CDmeClip *pClip = pTrack->GetClip( i );
		if ( !pClip )
			continue;

		DmeTime_t st = pClip->GetStartTime();
		DmeTime_t et = pClip->GetEndTime();

		// Overlapping clips always get added
		// FIXME:  Should they?
		/*
		if ( t >= st && t < et )
		{
			AddClipToSelection( type, true, pClip );
			continue;
		}
		*/

		if ( et < localTime && !bSelectToRight )
		{
			AddClipToSelection( type, true, pClip );
		}
		else if ( st >= localTime && bSelectToRight )
		{
			AddClipToSelection( type, true, pClip );
		}
	}
}


//-----------------------------------------------------------------------------
// Select all clips (either in the browser, or in a specified track group)
//-----------------------------------------------------------------------------
void CMovieDoc::SelectAll( SelectionType_t type, CDmeTrackGroup *pTrackGroup )
{
	DmeClipStack_t& list = m_hSelectedClip[ (int)type ];

	bool bChanged = false;

	switch ( type )
	{
	case SELECT_MOVIE:
		{
			if ( !pTrackGroup )
				return;

			DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pClip );
				if ( pTrack->IsCollapsed() )
					continue;

				// Already in list?
				int nSlot = list.FindClip( pClip );
				if ( nSlot != list.InvalidClipIndex() )
				{
					list.RemoveClip( nSlot ); 
				}
				else
				{
					bChanged = true;
				}
				list.AddClipToTail( pClip );
			DMETRACKGROUP_FOREACH_CLIP_END();
		}
		break;

	default:
		return;
	}

	if ( bChanged )
	{
		NotifySelectionChanged();
	}
}

//-----------------------------------------------------------------------------
// Sound collection methods
//-----------------------------------------------------------------------------
void CMovieDoc::CollectSounds( CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips /*= false*/, bool bTraverseMutedTracksAndTrackGroups /*= false*/ )
{
	if ( !pFilmClip )
		return;

	int nTrackGroups = pFilmClip->GetTrackGroupCount();
	for ( int i = 0; i < nTrackGroups; ++i )
	{
		CollectSounds( pFilmClip->GetTrackGroup( i ), pFilmClip, sounds, bCollectMutedSoundClips, bTraverseMutedTracksAndTrackGroups );
	}
}

void CMovieDoc::CollectSounds( CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips /*= false*/, bool bTraverseMutedTracksAndTrackGroups /*= false*/ )
{
	if ( !pTrackGroup )
		return;

	if ( !bTraverseMutedTracksAndTrackGroups && pTrackGroup->IsMute() )
		return;

	int nTracks = pTrackGroup->GetTrackCount();
	for ( int i = 0; i < nTracks; ++i )
	{
		CollectSounds( pTrackGroup->GetTrack( i ), pTrackGroup, pFilmClip, sounds, bCollectMutedSoundClips, bTraverseMutedTracksAndTrackGroups );
	}
}

void CMovieDoc::CollectSounds( CDmeTrack *pTrack, CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CUtlVector< SoundClipTrackInfo_t > &sounds, bool bCollectMutedSoundClips /*= false*/, bool bTraverseMutedTracksAndTrackGroups /*= false*/ )
{
	if ( !pTrack )
		return;

	if ( pTrack->GetClipType() != DMECLIP_SOUND )
		return;

	if ( !bTraverseMutedTracksAndTrackGroups && pTrack->IsMute() )
		return;

	int nClips = pTrack->GetClipCount();
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pTrack->GetClip( i ) );
		if ( !pSoundClip || ( !bCollectMutedSoundClips && pSoundClip->IsMute() ) )
			continue;

		sounds.AddToTail( SoundClipTrackInfo_t( pSoundClip, pTrack, pTrackGroup, pFilmClip ) );
	}
}


//-----------------------------------------------------------------------------
// Inserts an event which generates a console command into a channels track
//-----------------------------------------------------------------------------
void CMovieDoc::AddCommandTrigger( CDmeTrack *pTrack, const char *pCommand, DmeTime_t time )
{
	if ( !pTrack || pTrack->GetClipType() != DMECLIP_CHANNEL )
		return;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Command Trigger" );

		// create channels clip
		CDmeChannelsClip *pChannelsClip = CreateElement< CDmeChannelsClip >( "command channelsclip", pTrack->GetFileId() );
		if ( !pChannelsClip )
			return;

		DmeFramerate_t framerate = GetFrameRate();
		pChannelsClip->SetStartTime( time - DmeTime_t( 1, framerate ) );
		pChannelsClip->SetDuration( DmeTime_t( 2, framerate ) );

		// create channel
		CDmeChannel *pChannel = CreateElement< CDmeChannel >( "activate command channel", pTrack->GetFileId() );
		if ( !pChannel )
			return;

		pChannel->SetMode( CM_PLAY );

		// create log
		CDmeTypedLog< bool > *pActiveLog = CreateElement< CDmeTypedLog< bool > >( "active log", pTrack->GetFileId() );
		if ( !pActiveLog )
			return;

		time = pChannelsClip->ToChildMediaTime( time, false );
		pActiveLog->SetKey( time - DmeTime_t::MinTimeDelta(), false );
		pActiveLog->SetKey( time, true );

		// create game command
		CDmeGameCommand *pGameCommand = CreateElement< CDmeGameCommand >( "command", pTrack->GetFileId() );
		if ( !pGameCommand )
			return;

		pGameCommand->m_Command.Set( pCommand );

		// add to misc bin
		CDmrElementArray<> miscBin( m_Session.Root(), "miscBin", true );
		if ( !miscBin.IsValid() )
			return;

		miscBin.AddToTail( pGameCommand );

		// hook everything up
		pTrack->AddClip( pChannelsClip );
		pChannelsClip->m_Channels.AddToTail( pChannel );
		pChannel->SetLog( pActiveLog );
		pChannel->SetOutput( pGameCommand, "active" );
	}
}

bool ElementFoundInTree( CDmElement *pElement, CDmElement *pRoot, CUtlVector< ElementPathItem_t > &elementPath, TraversalDepth_t depth )
{
	elementPath.RemoveAll();
	if ( !pElement || !pRoot )
		return false;
#if 1
	return pElement == pRoot || pElement->FindReferer( pRoot->GetHandle(), elementPath, depth );
#else
	return pRoot->FindElement( pElement, elementPath, depth );
#endif
}

//-----------------------------------------------------------------------------
// Removes channels that refer to elements that have been removed from the scene 
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveOrphanedChannelsClips( CDmeTrack *pTrack, CDmeDag *pScene, CDmeCamera *pCamera )
{
	if ( pTrack->GetClipType() != DMECLIP_CHANNEL )
		return;

	CUtlVector< ElementPathItem_t > elementPath; // shared among all instances to avoid reallocs

	int nChannelsClips = pTrack->GetClipCount();
	for ( int ci = 0; ci < nChannelsClips; ++ci )
	{
		CDmeChannelsClip *pChannelsClip = static_cast< CDmeChannelsClip* >( pTrack->GetClip( ci ) );

		int nChannels = pChannelsClip->m_Channels.Count();
		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
			if ( !pChannel )
				continue;

			if ( CDmElement *pToElement = pChannel->GetToElement() )
			{
				if ( !pToElement->IsA< CDmeTransform >() && !pToElement->IsA< CDmeDag >() )
					continue;
				if ( pCamera && ( pToElement == pCamera || pToElement == pCamera->GetTransform() ) )
					continue;
				if ( ElementFoundInTree( pToElement, pScene, elementPath, TD_DEEP ) )
					continue;
			}

			pChannelsClip->m_Channels.FastRemove( i );
			--i;
			--nChannels;
		}

		if ( nChannels == 0 )
		{
			pTrack->RemoveClip( ci );
			--ci;
			--nChannelsClips;
		}
	}
}


//-----------------------------------------------------------------------------
// Removes channels that refer to elements that have been removed from the scene 
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveOrphanedChannelsClips( CDmeTrackGroup *pTrackGroup, CDmeDag *pScene, CDmeCamera *pCamera )
{
	if ( !pTrackGroup )
		return;

	int nTracks = pTrackGroup->GetTrackCount( );
	for ( int ti = 0; ti < nTracks; ++ti )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( ti );
		if ( !pTrack || pTrack->GetClipType() != DMECLIP_CHANNEL )
			continue;

		RemoveOrphanedChannelsClips( pTrack, pScene, pCamera );
		if ( pTrack->GetClipCount() == 0 )
		{
			pTrackGroup->RemoveTrack( ti );
			--ti;
			--nTracks;
		}
	}

	DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pSubClip )
		RemoveOrphanedChannelsClips( pSubClip, pScene, pCamera );
	DMETRACKGROUP_FOREACH_CLIP_END()
}


//-----------------------------------------------------------------------------
// Removes channels that refer to elements that have been removed from the scene 
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveOrphanedChannelsClips( CDmeClip *pClip, CDmeDag *pScene, CDmeCamera *pCamera )
{
	// Grab scene + camera if the clip is a film clip
	CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pClip );
	if ( pFilmClip )
	{
		pScene = pFilmClip->GetScene();
		pCamera = pFilmClip->GetCamera();

		RemoveOrphanedChannelsClips( pFilmClip->GetFilmTrackGroup(), pScene, pCamera );
	}

	int nTrackGroupCount = pClip->GetTrackGroupCount();
	for ( int i = 0; i < nTrackGroupCount; ++i )
	{
		RemoveOrphanedChannelsClips( pClip->GetTrackGroup( i ), pScene, pCamera );
	}
}


//-----------------------------------------------------------------------------
// If the channels refer to elements that are not in the scene but need to be, it re-adds them. 
//-----------------------------------------------------------------------------
void CMovieDoc::AdoptOrphanedSceneElements( CDmeTrack *pTrack, CDmeFilmClip *pFilmClip, CDmeDag *pScene, CDmeDag *&pAdoptedGroup )
{
	if ( pTrack->GetClipType() != DMECLIP_CHANNEL )
		return;

	int nChannelsClips = pTrack->GetClipCount();
	for ( int ci = 0; ci < nChannelsClips; ++ci )
	{
		CDmeChannelsClip *pChannelsClip = static_cast< CDmeChannelsClip* >( pTrack->GetClip( ci ) );

		int nChannels = pChannelsClip->m_Channels.Count();
		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];

			CDmeDag *pDag = CastElement< CDmeDag >( pChannel->GetToElement() );

			CUtlVector< ElementPathItem_t > elementPath;
			if ( !pScene->FindElement( pDag, elementPath, TD_DEEP ) )
			{
				if ( pAdoptedGroup == NULL )
				{
					pAdoptedGroup = CreateElement< CDmeDag >( "adopted", pScene->GetFileId() );
					pScene->AddChild( pAdoptedGroup );
				}

				pAdoptedGroup->AddChild( pDag );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// If the channels refer to elements that are not in the scene but need to be, it re-adds them. 
//-----------------------------------------------------------------------------
void CMovieDoc::AdoptOrphanedSceneElements( CDmeTrackGroup *pTrackGroup, CDmeFilmClip *pFilmClip, CDmeDag *pScene, CDmeDag *pAdoptedGroup )
{
	if ( !pTrackGroup )
		return;

	int nTracks = pTrackGroup->GetTrackCount( );
	for ( int ti = 0; ti < nTracks; ++ti )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( ti );
		AdoptOrphanedSceneElements( pTrack, pFilmClip, pScene, pAdoptedGroup );
	}

	DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pSubClip )
		AdoptOrphanedSceneElements( pSubClip, pFilmClip, pScene, pAdoptedGroup );
	DMETRACKGROUP_FOREACH_CLIP_END()
}


//-----------------------------------------------------------------------------
// If the channels refer to elements that are not in the scene but need to be, it re-adds them. 
//-----------------------------------------------------------------------------
void CMovieDoc::AdoptOrphanedSceneElements( CDmeClip *pClip, CDmeFilmClip *pFilmClip, CDmeDag *pScene, CDmeDag *pAdoptedGroup )
{
	CDmeFilmClip *pMyFilmClip = CastElement< CDmeFilmClip >( pClip );
	if ( pMyFilmClip )
	{
		pFilmClip = pMyFilmClip;
		pScene = pFilmClip->GetScene( true );
		pAdoptedGroup = NULL;

		AdoptOrphanedSceneElements( pFilmClip->GetFilmTrackGroup(), pFilmClip, pScene, pAdoptedGroup ); 
	}

	int nTrackGroupCount = pClip->GetTrackGroupCount();
	for ( int i = 0; i < nTrackGroupCount; ++i )
	{
		AdoptOrphanedSceneElements( pClip->GetTrackGroup( i ), pFilmClip, pScene, pAdoptedGroup ); 
	}
}

//-----------------------------------------------------------------------------
// Trim handles of all clips in a single track 
//-----------------------------------------------------------------------------
void CMovieDoc::TrimHandles( CDmeFilmClip *pOwnerFilmClip, CDmeTrack *pTrack, DmeTime_t handleDuration, bool bRemoveEffects, DmeTime_t logHandle /*=DMETIME_INVALID*/ )
{
	handleDuration = pOwnerFilmClip->ToChildMediaDuration( handleDuration );
	DmeTime_t startTime = pOwnerFilmClip->GetStartInChildMediaTime() - handleDuration;
	DmeTime_t endTime   = pOwnerFilmClip->GetEndInChildMediaTime()   + handleDuration;

	int nClips = pTrack->GetClipCount();
	for ( int ci = nClips - 1; ci >= 0; --ci )
	{
		CDmeClip *pSubClip = pTrack->GetClip( ci );

		if ( pSubClip->GetStartTime() > endTime || pSubClip->GetEndTime() < startTime )
		{
			bool bRemoveClip = true;
			if ( CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pSubClip ) )
			{
				if ( pSubClip->GetEndTime() < startTime )
				{
					// don't remove channelsclips with channels that shared among other (presumably bladed) channelsclips
					// if this channelsclip is earlier, it still needs to exist to ensure that values aren't always overridden by the later channelsclip

					int nChannels = pChannelsClip->m_Channels.Count();
					for ( int i = 0; i < nChannels && bRemoveClip; ++i )
					{
						CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
						if ( !pChannel )
							continue;

						DmAttributeReferenceIterator_t hAttr = g_pDataModel->FirstAttributeReferencingElement( pChannel->GetHandle() );
						for ( ; hAttr != DMATTRIBUTE_REFERENCE_ITERATOR_INVALID; hAttr = g_pDataModel->NextAttributeReferencingElement( hAttr ) )
						{
							CDmAttribute *pAttr = g_pDataModel->GetAttribute( hAttr );
							if ( !pAttr )
								continue;

							CDmeChannelsClip *pOwner = CastElement< CDmeChannelsClip >( pAttr->GetOwner() );
							if ( pOwner && pOwner != pChannelsClip )
							{
								bRemoveClip = false;
								break;
							}
						}
					}
				}
				if ( bRemoveClip && bRemoveEffects )
				{
					// check if this channelsclip is driving an effect, and if so, delete the effect

					int nChannels = pChannelsClip->m_Channels.Count();
					for ( int i = 0; i < nChannels; ++i )
					{
						CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
						if ( !pChannel )
							continue;

						CDmeDag *pDag = CastElement< CDmeDag >( pChannel->GetToElement() );
						if ( !pDag )
							continue;

						if ( !pDag->IsA< CDmeGameParticleSystem >() && !pDag->IsA< CDmeGameTempEnt >() && !pDag->IsA< CDmeParticleSystem >() )
							continue;

						RemoveDagFromParents( pDag, true );
					}
				}
			}
			if ( bRemoveClip )
			{
				pTrack->RemoveClip( ci );
			}
		}

		// Recursive into film clips
		if ( CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pSubClip ) )
		{
			TrimHandles( pFilmClip, handleDuration, bRemoveEffects, logHandle );
		}
		else if ( CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pSubClip ) )
		{
			if ( logHandle.IsValid() )
			{
				DmeTime_t localStartTime = pChannelsClip->ToChildMediaTime( startTime, false );
				DmeTime_t localEndTime   = pChannelsClip->ToChildMediaTime( endTime, false );
				DmeTime_t localLogHandle = pChannelsClip->ToChildMediaDuration( logHandle );
				localStartTime = MAX( localStartTime, pChannelsClip->GetStartInChildMediaTime() - localLogHandle );
				localEndTime   = MIN( localEndTime,   pChannelsClip->GetEndInChildMediaTime()   + localLogHandle );
				int nChannels = pChannelsClip->m_Channels.Count();
				for ( int i = 0; i < nChannels; ++i )
				{
					CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
					if ( !pChannel )
						continue;

					CDmeLog *pLog = pChannel->GetLog();
					if ( !pLog )
						continue;

					pLog->TrimKeys( localStartTime, localEndTime );
				}
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Removes subclips that are before or after the clip (for memory optimization)
//-----------------------------------------------------------------------------
void CMovieDoc::TrimHandles( CDmeFilmClip *pOwnerFilmClip, CDmeTrackGroup *pTrackGroup, DmeTime_t handleDuration, bool bRemoveEffects, DmeTime_t logHandle /*=DMETIME_INVALID*/ )
{
	if ( !pTrackGroup || !pOwnerFilmClip )
		return;

	int nTrackCount = pTrackGroup->GetTrackCount();
	for ( int j = 0; j < nTrackCount; ++j )
	{
		TrimHandles( pOwnerFilmClip, pTrackGroup->GetTrack( j ), handleDuration, bRemoveEffects, logHandle );
	}
}


//-----------------------------------------------------------------------------
// all tracks within pFilmClip
//-----------------------------------------------------------------------------
void CMovieDoc::TrimHandles( CDmeFilmClip *pFilmClip, DmeTime_t handleDuration, bool bRemoveEffects, DmeTime_t logHandle /*=DMETIME_INVALID*/ )
{
	if ( !pFilmClip )
		return;

	TrimHandles( pFilmClip, pFilmClip->GetFilmTrackGroup(), handleDuration, bRemoveEffects, logHandle );

	int nTrackGroupCount = pFilmClip->GetTrackGroupCount();
	for ( int j = 0; j < nTrackGroupCount; ++j )
	{
		CDmeTrackGroup *pTrackGroup = pFilmClip->GetTrackGroup( j );
		Assert( !pTrackGroup || pTrackGroup->GetOwnerClip() == pFilmClip );
		TrimHandles( pFilmClip, pTrackGroup, handleDuration, bRemoveEffects, logHandle );
	}
}

void CreateTrackGroupsFilename( const char *pBaseFileName, const char *pClipName, char *pFilename, int nFilenameSize, char *pDirname, int nDirnameSize )
{
	V_StripExtension( pBaseFileName, pDirname, nDirnameSize );

	char base[ 256 ];
	V_FileBase( pBaseFileName, base, sizeof( base ) );

	const char *ext = "dmx"; // V_GetFileExtension( pClipFilename );
	V_snprintf( pFilename, nFilenameSize, "%s\\%s_%s.%s", pDirname, base, pClipName, ext );
}

void CMovieDoc::LoadTrackGroups( CDmeFilmClip **pFilmClipArray, int nFilmClips, bool bLoad )
{
	CAppNotifyScopeGuard guard( "CMovieDoc::LoadTrackGroups", 0 );

	for ( int i = 0; i < nFilmClips; ++i )
	{
		CDmeFilmClip *pFilmClip = pFilmClipArray[ i ];

		const char *pClipFilename = g_pDataModel->GetFileName( pFilmClip->GetFileId() );

		char newFilename[ 256 ];
		char newDirname[ 256 ];
		CreateTrackGroupsFilename( pClipFilename, pFilmClip->GetName(), newFilename, sizeof( newFilename ), newDirname, sizeof( newDirname ) );

		DmFileId_t fileid = g_pDataModel->GetFileId( newFilename );

		if ( bLoad )
		{
			if ( fileid != DMFILEID_INVALID )
			{
				if ( g_pDataModel->IsFileLoaded( fileid ) )
					return;
			}

			CDmElement *pRoot = NULL;
			g_pDataModel->RestoreFromFile( newFilename, NULL, TRACKGROUP_FILE_FORMAT, &pRoot );
		}
		else
		{
			if ( fileid == DMFILEID_INVALID )
			{
				MoveTrackGroupsToNewFile( pFilmClip );

				fileid = g_pDataModel->GetFileId( newFilename );
			}

			if ( !g_pDataModel->IsFileLoaded( fileid ) )
				return;

			bool bChanged = true; // FIXME - need to create a way of knowing which file (or subfile) was changed!
			if ( bChanged )
			{
				CDmElement *pRoot = GetElement< CDmElement >( g_pDataModel->GetFileRoot( fileid ) );
				Assert( pRoot );

				// Don't store work camera into file
				CDmeDag *pWorkParent = NULL;
				{
					CDisableUndoScopeGuard temp;
					pWorkParent = m_hWorkCamera->GetParent();
					m_hWorkCamera->OnAttachToDmeDag( NULL, false );
				}

				g_pDataModel->SaveToFile( newFilename, NULL, g_pDataModel->GetDefaultEncoding( TRACKGROUP_FILE_FORMAT ), TRACKGROUP_FILE_FORMAT, pRoot );

				{
					CDisableUndoScopeGuard temp;
					m_hWorkCamera->OnAttachToDmeDag( pWorkParent, false );
				}
			}

			g_pDataModel->UnloadFile( fileid );
		}
	}
}

void CMovieDoc::MoveTrackGroupsToNewFile( CDmeFilmClip *pFilmClip )
{
	const char *pClipFilename = g_pDataModel->GetFileName( pFilmClip->GetFileId() );

	char newFilename[ 256 ];
	char newDirname[ 256 ];
	CreateTrackGroupsFilename( pClipFilename, pFilmClip->GetName(), newFilename, sizeof( newFilename ), newDirname, sizeof( newDirname ) );

	if ( !g_pFileSystem->FileExists( newDirname ) )
	{
		g_pFileSystem->CreateDirHierarchy( newDirname );
	}
	else if ( !g_pFileSystem->IsDirectory( newDirname ) )
	{
		Warning( "Unable to create directory %s since a file of that name already exists!\n", newDirname );
		return;
	}

	DmFileId_t newFileid = g_pDataModel->FindOrCreateFileId( newFilename );
	Assert( newFileid != DMFILEID_INVALID );
	if ( newFileid == DMFILEID_INVALID )
		return;

	CDmElement *pDummyRoot = NULL;
	{
		CDisableUndoScopeGuard sg;

		pDummyRoot = CreateElement< CDmElement >( "dummyroot", newFileid );
		Assert( pDummyRoot );
		if ( !pDummyRoot )
			return;

		g_pDataModel->SetFileRoot( newFileid, pDummyRoot->GetHandle() );

		CDmrElementArray<> children( pDummyRoot, "children", true );
		children = pFilmClip->GetTrackGroups();
	}

	pDummyRoot->SetFileId( newFileid, TD_DEEP ); // recursively set the filed on the dummyroot, the trackgroups, and their descendants

	// Never store work camera into file
	CDmeDag *pWorkParent = NULL;
	{
		CDisableUndoScopeGuard temp;
		pWorkParent = m_hWorkCamera->GetParent();
		m_hWorkCamera->OnAttachToDmeDag( NULL, false );
	}

	g_pDataModel->SaveToFile( newFilename, NULL, g_pDataModel->GetDefaultEncoding( TRACKGROUP_FILE_FORMAT ), TRACKGROUP_FILE_FORMAT, pDummyRoot );

	{
		CDisableUndoScopeGuard temp;
		m_hWorkCamera->OnAttachToDmeDag( pWorkParent, false );
	}
}

void CMovieDoc::MoveTrackGroupsToNewFile( CDmeFilmClip **pFilmClipArray, int nFilmClips )
{
	CAppNotifyScopeGuard notify( "CMovieDoc::MoveTrackGroupsToNewFile", NOTIFY_SETDIRTYFLAG );
	for ( int i = 0; i < nFilmClips; ++i )
	{
		MoveTrackGroupsToNewFile( pFilmClipArray[ i ] );
	}
}


const CUtlVector< DmElementHandle_t >& CMovieDoc::GetCameraBin()
{
	CDmrElementArray<> array( m_Session.Root(), "cameraBin" );
	return array.Get();
}

bool CMovieDoc::IsWorkCameraActive() const
{
	return m_bWorkCameraActive;
}

void CMovieDoc::SetWorkCameraActive( bool bActive /* = true */ )
{
	m_bWorkCameraActive = bActive;
	m_hLightUsedAsCamera = NULL;
	SetCameraDirty();
}

void CMovieDoc::UseLightAsCamera( CDmeLight *pLight )
{
	m_hLightUsedAsCamera = pLight;
}

const CDmeDag *CMovieDoc::GetCurrentCameraOrLight() const
{
	if ( const CDmeLight *pLight = m_hLightUsedAsCamera.Get() )
		return pLight;

	return m_bWorkCameraActive ? m_hWorkCamera.Get() : m_hCurrentCamera.Get();
}

CDmeDag *CMovieDoc::GetCurrentCameraOrLight()
{
	if ( CDmeLight *pLight = m_hLightUsedAsCamera.Get() )
		return pLight;

	return m_bWorkCameraActive ? m_hWorkCamera.Get() : m_hCurrentCamera.Get();
}

CDmeDag *CMovieDoc::GetCurrentCameraOrLight( CDmAttribute *&pFOVXAttr, CDmAttribute *&pFOVYAttr )
{
	if ( m_hLightUsedAsCamera )
	{
		CDmeDag *pLight = m_hLightUsedAsCamera;
		pFOVXAttr = pLight->GetAttribute( "horizontalFOV" );
		pFOVYAttr = pLight->GetAttribute( "verticalFOV" );
		return pLight;
	}

	if ( CDmeCamera *pCamera = m_bWorkCameraActive ? m_hWorkCamera.Get() : m_hCurrentCamera.Get() )
	{
		pFOVXAttr = pCamera->GetAttribute( "fieldOfView" );
		pFOVYAttr = NULL;
		return pCamera;
	}

	pFOVXAttr = pFOVYAttr = NULL;
	return NULL;
}

CDmeCamera *CMovieDoc::GetWorkCamera()
{
	return m_hWorkCamera.Get();
}

const CDmeCamera *CMovieDoc::GetWorkCamera() const
{
	return m_hWorkCamera.Get();
}

void CMovieDoc::SetCurrentCamera( CDmeCamera *pCamera )
{
	CAppNotifyScopeGuard notify( "CMovieDoc::SetCurrentCamera", NOTIFY_SETDIRTYFLAG );
	if ( m_bWorkCameraActive )
	{
		SetWorkCameraActive( false );
	}

	SetCameraOnClip( GetCurrentShot(), pCamera );
	SetCameraDirty();
}

CDmeCamera *CMovieDoc::CopyCurrentCameraIntoShot( CDmeFilmClip *pShot )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Camera", "Remove Camera" );

	CDmeCamera *newCamera;
	matrix3x4_t cam2world;

	CDmeCamera *pCamera = pShot ? pShot->GetCamera() : NULL;
	if ( pCamera )
	{
		newCamera = pCamera->Copy();

		pCamera->GetAbsTransform( cam2world );
	}
	else
	{
		DmeCameraParams_t camparams;
		EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
		camparams.fov = servertools->GetPlayerFOV( ( IClientEntity* )pPlayer );
		if ( !servertools->GetPlayerPosition( camparams.origin, camparams.angles, ( IClientEntity* )pPlayer ) )
			return NULL;

		AngleMatrix( camparams.angles, camparams.origin, cam2world );

		newCamera = AddCamera( camparams );
	}

	MoveCameraIntoClip( newCamera, cam2world, pShot );

	return newCamera;
}

void CMovieDoc::MoveCameraIntoClip( CDmeCamera *pCamera, const matrix3x4_t &cam2world, CDmeFilmClip *pClip )
{
	SetCameraOnClip( pClip, pCamera );

	CDmeDag *pScene = pClip->GetScene( true );
	CDmeDag *pCamerasDag = pScene->FindOrAddChild( "Cameras" );

	pCamera->SetName( "camera1" );
	MakeElementNameUnique( pCamera, pCamerasDag->GetChildren() );
	pCamerasDag->AddChild( pCamera );

	pCamera->SetAbsTransform( cam2world );
}

CDmeCamera *CMovieDoc::AddCamera( const DmeCameraParams_t& params )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Camera", "Add Camera" );
	return m_Session.CreateCamera( params );
}


//-----------------------------------------------------------------------------
// Clip operations
//-----------------------------------------------------------------------------
void CMovieDoc::SetClipColor( const Color& c, int nCount, CDmeClip** ppClips )
{
	CAppUndoScopeGuard guard(  NOTIFY_SETDIRTYFLAG, "Set Clip Color" );
	for ( int i = 0; i < nCount; ++i )
	{
		ppClips[ i ]->SetClipColor( c );
	}
}


void CMovieDoc::SetCameraOnClip( CDmeFilmClip *pClip, CDmeCamera *pCamera )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Set Camera On Clip" );
	pClip->SetCamera( pCamera );
	guard.Release();

	if ( pClip == GetCurrentShot() )
	{
		m_hCurrentCamera = pCamera;
	}
}


void CMovieDoc::AddClipsToClipBin( int nCount, CDmeClip** ppClips )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Clip(s) to Clip Bin" );

	CDmrElementArray< CDmeClip > children( m_Session.Root(), "clipBin", true );
	if ( !children.IsValid() )
	{
		Assert( 0 );
		return;
	}

	// Don't add clips multiple times
	for ( int i = 0; i < nCount; ++i )
	{
		if ( IsClipInClipBin( ppClips[i] ) )
			continue;
		children.AddToTail( ppClips[i] );
	}
}


//-----------------------------------------------------------------------------
// Creates elements that inherit from CDmeClip
//-----------------------------------------------------------------------------
CDmeClip *CMovieDoc::CreateClipOfType( const char *pElementType, const char *pName, DmeTime_t start, DmeTime_t duration, DmeTime_t offset /*=DmeTime_t( 0 )*/, float scale /*=1.0f*/ )
{
	CDmeClip *pNewClip = CreateElement< CDmeClip >( pElementType, pName, GetFileId() );
	if ( pNewClip )
	{
		// Set parameters
		pNewClip->GetTimeFrame()->SetName( "timeframe" );

		pNewClip->SetStartTime( start );
		pNewClip->SetDuration( duration );
		pNewClip->SetTimeOffset( offset );
		pNewClip->SetTimeScale( scale );
	}

	return pNewClip;
}

CDmeFilmClip *CMovieDoc::AddFilmClipToClipBin( const DmeClipParams_t& params )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Clip", "Add Clip" );

	CDmrElementArray< CDmeClip > children( m_Session.Root(), "clipBin", true );
	if ( !children.IsValid() )
	{
		Assert( 0 );
		return NULL;
	}

	CDmeFilmClip *newClip = CreateElement< CDmeFilmClip >( params.name, GetFileId() );
	if ( newClip )
	{
		MakeElementNameUnique( newClip, children.Get() );
		children.AddToTail( newClip );

		// Set parameters
		newClip->GetTimeFrame()->SetName( "timeframe" );
		newClip->SetStartTime( params.start );
		newClip->SetDuration( params.duration );
		newClip->SetTimeOffset( params.offset );
		newClip->SetTimeScale( params.scale );
		newClip->CreateBookmarkSet();
	}

	return newClip;
}

//------------------------------------------------------------------------------
//
//------------------------------------------------------------------------------

/*
void CMovieDoc::EnsureClipAtEndOfMovie( CDmeFilmClip *pNewClip )
{
	CDmeFilmClip *currentMovie = GetCurrentMovie();
	CDmeTrack *pTrack = currentMovie->GetFilmTrack(); 

	if( !pOriginClip || !pTrack )
		return NULL;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Ensure Clip At End Of Movie" );

	AssignShotName( pNewClip, pTrack );
	// CopyCurrentCameraIntoShot( CastElement< CDmeFilmClip >( pNewClip ) );

	pNewClip->SetStartTime( originEndTime );
	pNewClip->SetDuration( duration );
	pNewClip->SetTimeOffset( originClipTime - originStartTime + pOriginClip->GetTimeOffset() );

	pTrack->InsertSpaceInFilmTrack( pNewClip->GetStartTime(), pNewClip->GetEndTime() );
	pTrack->AddClip( pNewClip );
	FixupFilmClipOverlaps( pTrack );

	currentMovie->SetDuration( currentMovie->GetDuration() + duration ); 

}
*/

//-----------------------------------------------------------------------------
// Duplicate clip and inserts it right after itself (based on SplitClip)
//-----------------------------------------------------------------------------

CDmeFilmClip* CMovieDoc::DuplicateFilmClipAndInsert( CDmeFilmClip *pOriginClip, 
													 DmeTime_t originClipTime, 
													 DmeTime_t duration,
													 bool selectNewClipAndMoveHead, 
													 bool extendMovie
													 )
{
	CDmeFilmClip *currentMovie = GetCurrentMovie();
	CDmeTrack *pTrack = currentMovie->GetFilmTrack(); 
	DmeTime_t originStartTime = pOriginClip->GetStartTime(); 
	DmeTime_t originEndTime = pOriginClip->GetEndTime(); 
	
	if( !pOriginClip || !pTrack || originStartTime > originClipTime || originEndTime < originClipTime)
		return NULL;

	CDmeFilmClip *pNewClip = NULL;
	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Duplicate Clip" );
		pNewClip = pOriginClip->Copy( TD_DEEP );

		if ( pNewClip )
		{
			AssignShotName( pNewClip, pTrack );
			CopyCurrentCameraIntoShot( CastElement< CDmeFilmClip >( pNewClip ) );
	
			pNewClip->SetStartTime( originEndTime );
			pNewClip->SetDuration( duration );
			pNewClip->SetTimeOffset( originClipTime - originStartTime + pOriginClip->GetTimeOffset() );

			pTrack->InsertSpaceInFilmTrack( pNewClip->GetStartTime(), pNewClip->GetEndTime() );
			pTrack->AddClip( pNewClip );
			FixupFilmClipOverlaps( pTrack );
			if( extendMovie )
			{
				currentMovie->SetDuration( currentMovie->GetDuration() + duration ); 
			}

			if( selectNewClipAndMoveHead )
			{
				JumpToTime( pNewClip->GetStartTime() );
				RefreshEngineWindow();
				AddClipToSelection( SELECT_MOVIE, false, pNewClip );
			}
			
		}	
	}
	return pNewClip;
}

//-----------------------------------------------------------------------------
// Splits a clip at a particular time, adds the new clip to the track
//-----------------------------------------------------------------------------
CDmeClip* CMovieDoc::SplitClip( CDmeTrack *pTrack, CDmeClip *pClip, DmeTime_t parentTime, bool bCreateCamera )
{
	if ( !pTrack || !pClip )
		return NULL;

	// Clip has to be a child of the track
	// NOTE: The second assertion is more correct, but too expensive!
	Assert( pClip->GetClipType() == pTrack->GetClipType() );
	Assert( pTrack->FindClip( pClip ) >= 0 );

	DmeTime_t startTime = pClip->GetStartTime(); 
	DmeTime_t endTime = pClip->GetEndTime(); 
	if ( startTime >= parentTime || endTime <= parentTime )
		return NULL;

	bool bIsFilmClip = pClip->GetClipType() == DMECLIP_FILM;
	bool bIsChannelsClip = pClip->GetClipType() == DMECLIP_CHANNEL;
	CDmeClip *pNewClip = NULL;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Split Clip" );

		pNewClip = pClip->Copy( bIsChannelsClip ? TD_SHALLOW : TD_DEEP ); // if we're splitting a channelsclip, don't copy the channels
		Assert( pNewClip );
		if ( pNewClip == NULL )
			return NULL;

		if ( bIsFilmClip )
		{
			AssignShotName( pNewClip, pTrack );

			if ( bCreateCamera )
			{
				Assert( pNewClip->IsA< CDmeFilmClip >() );
				CopyCurrentCameraIntoShot( CastElement< CDmeFilmClip >( pNewClip ) );
			}
		}

		DmeTime_t timeFromStart = parentTime - startTime;

		pNewClip->SetStartTime( parentTime );
		pNewClip->SetDuration( endTime - parentTime );
		pNewClip->SetTimeOffset( timeFromStart + pClip->GetTimeOffset() );

		pClip->SetDuration( timeFromStart );

		pTrack->AddClip( pNewClip );

		// NOTE: Even though this method is called many times in the methods below,
		// we expect this to only be called once because film clips are non-overlapping
		if ( bIsFilmClip )
		{
			FixupFilmClipOverlaps( pTrack );
		}
	}

	return pNewClip;
}


//-----------------------------------------------------------------------------
// Splits all clips in a track group that intersect with a particular time
//-----------------------------------------------------------------------------
void CMovieDoc::SplitClips( CDmeTrackGroup *pTrackGroup, DmeTime_t time, bool bCreateCamera )
{
	if ( !pTrackGroup )
		return;

	ClearSelection( SELECT_MOVIE );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Split Clips" );

	int nClipsSplit = 0;
	int tc = pTrackGroup->GetTrackCount();
	for ( int i = 0; i < tc; ++i )
	{
		CDmeTrack *pTrack = pTrackGroup->GetTrack( i );
		if ( !pTrack ) 
			continue;

		int c = pTrack->GetClipCount();
		for ( int j = 0; j < c; ++j )
		{
			CDmeClip *pClip = pTrack->GetClip( j );
			if ( !SplitClip( pTrack, pClip, time, bCreateCamera ) )
				continue;

			++nClipsSplit;
		}
	}

	if ( nClipsSplit == 0 )
	{
		guard.Abort();
		PlayErrorSound();
	}
}


//-----------------------------------------------------------------------------
// Splits all clips in the selection group
//-----------------------------------------------------------------------------
void CMovieDoc::SplitSelectedClips( CDmeClip *pParentClip, DmeTime_t localTime, bool bCreateCamera )
{
	if ( !pParentClip )
		return;

	CUtlVector< CDmeClip * > selected;
	GetSelectedClips( SELECT_MOVIE, selected );

	if ( selected.Count() <= 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Split Clips" );

	int nClipsSplit = 0;
	int nSelected = selected.Count();
	for ( int i = 0; i < nSelected; ++i )
	{
		CDmeTrack *pTrack = pParentClip->FindTrackForClip( selected[i] );
		if ( pTrack )
		{
			CDmeClip *pNewClip = SplitClip( pTrack, selected[ i ], localTime, bCreateCamera );
			if ( !pNewClip )
				continue;

			AddClipToSelection( SELECT_MOVIE, true, pNewClip );
			++nClipsSplit;
		}
	}

	if ( nClipsSplit == 0 )
	{
		guard.Abort();
		PlayErrorSound();
	}
}

void CMovieDoc::SplitClipsAtTime( DmeTime_t time, bool bCreateCamera )
{
	CDmeClip *pClip = GetCurrentClip();
	if ( !pClip )
		return;

	if ( NumSelectedClips<CDmeClip>( SELECT_MOVIE ) == 0 )
	{
		SplitClips( pClip->GetFilmTrackGroup(), time, bCreateCamera );
	}
	else
	{
		SplitSelectedClips( pClip, time, bCreateCamera );
	}
}


//-----------------------------------------------------------------------------
// helpers for MergeSelectedClips
//-----------------------------------------------------------------------------
int CompareClipStartTime( CDmeClip * const *a, CDmeClip * const *b )
{
	return ( *a )->GetStartTime().GetTenthsOfMS() - ( *b )->GetStartTime().GetTenthsOfMS();
}

bool ShouldMergeClips( CDmeClip *a, CDmeClip *b )
{
	Assert( a->GetClipType() == b->GetClipType() );

	if ( a->GetEndTime() != b->GetStartTime() )
		return false;

	if ( a->GetClipType() == DMECLIP_FILM )
		return true; // film clips don't need to share their name

	return V_strcmp( a->GetName(), b->GetName() ) == 0;
}

void MergeClipsInTrack( CDmeTrack *pTrack, CUtlVector< CDmeClip* > &clips )
{
	clips.Sort( CompareClipStartTime );

	int nClips = clips.Count();
	for ( int i = nClips - 1; i >= 0; --i )
	{
		CDmeClip *pEndClip = clips[ i ];
		DmeTime_t start = pEndClip->GetStartTime();
		DmeTime_t end = pEndClip->GetEndTime();

		for ( int j = i - 1; j >= 0; --j )
		{
			CDmeClip *pClip = clips[ j ];
			if ( ShouldMergeClips( pClip, pEndClip ) )
			{
				bool bMoreFound = false;
				for ( int k = j - 1; k >= 0; --k )
				{
					if ( ShouldMergeClips( clips[ k ], pEndClip ) )
					{
						bMoreFound = true;
						break;
					}
				}

				if ( bMoreFound )
				{
					Warning( "MergeClips: Multiple clips found that match start time of clip '%s'", pClip->GetName() );
				}
				else
				{
					pClip->SetDuration( end - pClip->GetStartTime() );
					pTrack->RemoveClip( pEndClip );
				}
				break;
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Merges neighboring clips in the selection group
//-----------------------------------------------------------------------------
void CMovieDoc::MergeSelectedClips( CDmeClip *pParentClip )
{
	CUtlVector< CDmeClip * > selected;
	GetSelectedClips( SELECT_MOVIE, selected );

	if ( selected.Count() <= 0 )
		return;

	ClearSelection( SELECT_MOVIE );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Merge Clips" );

	int nSelected = selected.Count();
	for ( int i = 0; i < nSelected; ++i )
	{
		CDmeTrack *pTrack = pParentClip->FindTrackForClip( selected[ i ] );
		if ( pTrack )
		{
			CUtlVector< CDmeClip* > clipsInTrack;
			clipsInTrack.AddToTail( selected[ i ] );
			selected.FastRemove( i );
			--nSelected;
			--i;

			for ( int j = i + 1; j < nSelected; ++j )
			{
				if ( pTrack == pParentClip->FindTrackForClip( selected[ j ] ) )
				{
					clipsInTrack.AddToTail( selected[ j ] );
					selected.FastRemove( j );
					--j;
					--nSelected;
				}
			}

			MergeClipsInTrack( pTrack, clipsInTrack );
		}
	}
}

//-----------------------------------------------------------------------------
// Stick/roll helpers for clips
//-----------------------------------------------------------------------------
void CMovieDoc::StickInClip( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime )
{
	DmeTime_t startTime = pSubClip->GetStartTime();
	DmeTime_t preTime = localTime - startTime;

	pSubClip->SetDuration( pSubClip->GetDuration() - preTime );
	pSubClip->SetTimeOffset( pSubClip->GetTimeOffset() + preTime );

	if ( pOwnerClip )
	{
		if ( pSubClip->GetClipType() == DMECLIP_FILM )
		{
			CDmeTrack *pTrack = pOwnerClip->GetFilmTrack();
			Assert( pTrack );
			if ( pTrack )
			{
				pTrack->ShiftAllClipsAfter( startTime, -preTime );
			}

			JumpToTime( FromClipMediaTime( pOwnerClip, startTime ) );
		}
		else
		{
			pSubClip->SetStartTime( startTime + preTime );
		}
	}
	else
	{
		JumpToTime( startTime );
	}
}

void CMovieDoc::RollInClip( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime )
{
	DmeTime_t startTime = pSubClip->GetStartTime();
	DmeTime_t preTime = localTime - startTime;

	pSubClip->SetTimeOffset( pSubClip->GetTimeOffset() + preTime );

	if ( pOwnerClip && pSubClip->GetClipType() == DMECLIP_FILM )
	{
		JumpToTime( FromClipMediaTime( pOwnerClip, startTime ) );
	}
	else
	{
		pSubClip->SetStartTime( startTime + preTime );
	}
}

void CMovieDoc::StickOutClip( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime )
{
	DmeTime_t startTime = pSubClip->GetStartTime();
	DmeTime_t preTime = localTime - startTime;

	DmeTime_t endTime = pSubClip->GetEndTime();
	DmeTime_t postTime = endTime - localTime;

	pSubClip->SetDuration( preTime );

	if ( !pOwnerClip )
		return;

	if ( pSubClip->GetClipType() == DMECLIP_FILM )
	{
		CDmeTrack *pTrack = pOwnerClip->GetFilmTrack();
		if ( pTrack )
		{
			pTrack->ShiftAllClipsAfter( startTime, -postTime );
		}
	}

	JumpToTime( FromClipMediaTime( pOwnerClip, localTime - DmeTime_t::MinTimeDelta() ) );
}

void CMovieDoc::RollOutClip( CDmeClip *pOwnerClip, CDmeClip *pSubClip, DmeTime_t localTime )
{
	DmeTime_t endTime = pSubClip->GetEndTime();
	DmeTime_t postTime = endTime - localTime;

	pSubClip->SetTimeOffset( pSubClip->GetTimeOffset() - postTime );

	if ( pOwnerClip && pSubClip->GetClipType() == DMECLIP_FILM )
	{
		JumpToTime( FromClipMediaTime( pOwnerClip, endTime - DmeTime_t::MinTimeDelta() ) );
	}
	else
	{
		pSubClip->SetStartTime( localTime - pSubClip->GetDuration() );

		if ( pOwnerClip )
		{
			JumpToTime( FromClipMediaTime( pOwnerClip, localTime - DmeTime_t::MinTimeDelta() ) );
		}
	}
}


//-----------------------------------------------------------------------------
// Position Stick/roll helpers
//-----------------------------------------------------------------------------
void CMovieDoc::StickRollClip( StickRollFunc_t func, const char *pUndoString, CDmeFilmClip *pFilmClip, DmeTime_t localTime )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, pUndoString );
	(this->*func)( NULL, pFilmClip, localTime );
}

void CMovieDoc::StickRollTrackGroup( StickRollFunc_t func, const char *pUndoString, CDmeTrackGroup *pTrackGroup, DmeTime_t localTime )
{
	if ( !pTrackGroup )
		return;

	if ( pTrackGroup->IsFilmTrackGroup() )
	{
		CDmeTrack *pFilmTrack = pTrackGroup->GetFilmTrack();
		if ( !pFilmTrack )
			return;

		CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
		if ( !pSubClip )
		{
			PlayErrorSound();
			return;
		}

		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, pUndoString );

		CDmeFilmClip *pOwnerClip = CastElement<CDmeFilmClip>( pTrackGroup->GetOwnerClip() );
		CUtlVector< ClipAssociation_t > association;
		DmeTime_t oldOffset = pSubClip->GetTimeOffset();

		if ( pOwnerClip )
		{
			pOwnerClip->BuildClipAssociations( association );
		}
		(this->*func)( pOwnerClip, pSubClip, localTime );
		if ( pOwnerClip )
		{
			pOwnerClip->UpdateAssociatedClips( association );
		}
	}
	else
	{
		bool bFoundClip = false;

		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, pUndoString );
		 
		DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pSubClip )
			if ( ( pSubClip->GetStartTime() <= localTime ) && ( pSubClip->GetEndTime() > localTime ) )
			{
				(this->*func)( pTrackGroup->GetOwnerClip(), pSubClip, localTime );
				bFoundClip = true;
			}
		DMETRACKGROUP_FOREACH_CLIP_END()

		if ( !bFoundClip ) 
		{
			guard.Abort();
			PlayErrorSound();
		}
	}
}

void CMovieDoc::StickRollSelectedClips( StickRollFunc_t func, const char *pUndoString, CDmeClip *pParentClip, DmeTime_t localTime )
{
	// Get selected clips
	int c = m_hSelectedClip[ SELECT_MOVIE ].GetClipCount();
	if ( c == 0 )
		return;

	bool bFoundClip = false;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, pUndoString );

	// Do non-film clips first
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pClip = m_hSelectedClip[ SELECT_MOVIE ].GetClip( i );
		if ( !pClip )
			continue;

		if ( pClip->GetClipType() == DMECLIP_FILM )
			continue;

		if ( ( pClip->GetStartTime() > localTime ) || ( pClip->GetEndTime() <= localTime ) )
			continue;

		CDmeTrack *pTrack = pParentClip->FindTrackForClip( pClip );
		if ( !pTrack )
			continue;

		bFoundClip = true;
		(this->*func)( pParentClip, pClip, localTime );
	}

	// Do film clip last
	CDmeFilmClip *pParentFilmClip = CastElement< CDmeFilmClip >( pParentClip );
	CDmeTrack *pTrack = pParentFilmClip ? pParentFilmClip->GetFilmTrack() : NULL;
	if ( pTrack )
	{
		CUtlVector< ClipAssociation_t > association;
		for ( int i = 0; i < c; ++i )
		{
			CDmeClip *pClip = m_hSelectedClip[ SELECT_MOVIE ].GetClip( i );
			if ( !pClip )
				continue;

			if ( pClip->GetClipType() != DMECLIP_FILM )
				continue;

			if ( ( pClip->GetStartTime() > localTime ) || ( pClip->GetEndTime() <= localTime ) )
				continue;

			if ( pTrack->FindClip( pClip ) < 0 )
				continue;

			bFoundClip = true;

			DmeTime_t oldOffset = pClip->GetTimeOffset();
			pParentFilmClip->BuildClipAssociations( association );
			(this->*func)( pParentClip, pClip, localTime );
			pParentFilmClip->UpdateAssociatedClips( association );
			break;
		}
	}

	if ( !bFoundClip ) 
	{
		guard.Abort();
		PlayErrorSound();
	}
}

void CMovieDoc::StickRoll( StickRollFunc_t func, const char *pUndoString, DmeTime_t localTime )
{
	if ( NumSelectedClips<CDmeClip>( SELECT_MOVIE ) == 0 )
	{
		StickRollTrackGroup( func, pUndoString, GetCurrentClip()->GetFilmTrackGroup(), localTime );
	}
	else
	{
		StickRollSelectedClips( func, pUndoString, GetCurrentClip(), localTime );
	}
}


void CMovieDoc::StickInPosition( DmeTime_t localTime )
{
	StickRoll( &CMovieDoc::StickInClip, "Stick In Position", localTime );
}

void CMovieDoc::RollInPosition( DmeTime_t localTime )
{
	StickRoll( &CMovieDoc::RollInClip, "Roll In Position", localTime );
}

void CMovieDoc::StickOutPosition( DmeTime_t localTime )
{
	StickRoll( &CMovieDoc::StickOutClip, "Stick Out Position", localTime );
}

void CMovieDoc::RollOutPosition( DmeTime_t localTime )
{
	StickRoll( &CMovieDoc::RollOutClip, "Roll Out Position",localTime );
}


void CMovieDoc::StickInPositionClip( CDmeFilmClip *pFilmClip, DmeTime_t localTime )
{
	StickRollClip( &CMovieDoc::StickInClip, "Stick In Position", pFilmClip, localTime );
}

void CMovieDoc::RollInPositionClip( CDmeFilmClip *pFilmClip, DmeTime_t localTime )
{
	StickRollClip( &CMovieDoc::RollInClip, "Roll In Position", pFilmClip, localTime );
}

void CMovieDoc::StickOutPositionClip( CDmeFilmClip *pFilmClip, DmeTime_t localTime )
{
	StickRollClip( &CMovieDoc::StickOutClip, "Stick Out Position", pFilmClip, localTime );
}

void CMovieDoc::RollOutPositionClip( CDmeFilmClip *pFilmClip, DmeTime_t localTime )
{
	StickRollClip( &CMovieDoc::RollOutClip, "Roll Out Position", pFilmClip, localTime );
}


void CMovieDoc::RemoveClipFromClipBin( CDmeClip *clip )
{
	Assert( clip );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Clip" );
	CDmrElementArray<CDmElement> clipBinArray( GetRootObject(), "clipBin" );
	if ( clipBinArray.IsValid() )
	{
		int nCount = clipBinArray.Count();

		// Gotta iterate in reverse so removal doesn't screw indices
		for ( int i = nCount; --i >= 0; )
		{
			if ( clipBinArray[ i ] == clip )
			{
				clipBinArray.Remove( i );
			}
		}
	}
}

int CMovieDoc::NumClipBinClips()
{
	CDmrElementArray<> clipBin( m_Session.Root(), "clipBin" );
	return clipBin.Count();
}

CDmeClip *CMovieDoc::GetClipBinClip( int index )
{
	CDmrElementArray<CDmeClip> clipBin( m_Session.Root(), "clipBin" );
	return clipBin[ index ];
}

const CUtlVector< DmElementHandle_t >& CMovieDoc::GetClipBin()
{
	CDmrElementArray<> array( m_Session.Root(), "clipBin" );
	return array.Get();
}

bool CMovieDoc::IsClipInClipBin( CDmeClip *clip )
{
	const CUtlVector< DmElementHandle_t > &clipbin = GetClipBin();
	return clipbin.Find( clip->GetHandle() ) != clipbin.InvalidIndex();
}

bool CMovieDoc::LoadLevel( const char *pMapName )
{
	if ( m_bWaitingForLevelLoad )
		return false;

	// Make sure correct map is playing and the game is not paused
	char mapname[ 256 ];
	Q_FileBase( pMapName ? pMapName : GetMapName(), mapname, sizeof ( mapname ) );

	if ( enginetools->IsMapValid( mapname ) )
	{
		m_bWaitingForLevelLoad = true;

		char cmd[ 256 ];
		Q_snprintf( cmd, sizeof( cmd ), "wait; map %s\n", mapname );
		enginetools->Command( cmd );
		enginetools->Execute();
		return true;
	}

	return false;
}

void CMovieDoc::OnRecord()
{
	g_pMovieMaker->Record();
}


//-----------------------------------------------------------------------------
// Alternates jumping to the end of the prev clip, then the start of that clip, etc.
//-----------------------------------------------------------------------------
void CMovieDoc::OnPrevEdit()
{
	CDmeFilmClip *pMovie = GetCurrentMovie();
	if ( pMovie == NULL )
		return;

	CDmeTrack *pFilmTrack = pMovie->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	CDmeClip *pClip = GetCurrentShot();
	if ( pClip == NULL )
	{
		pClip = pFilmTrack->GetClip( 0 );
		if ( pClip )
		{
			JumpToTime( pMovie->FromChildMediaTime( pClip->GetStartTime() ) );
		}
		return;
	}

	DmeTime_t startTime = pMovie->FromChildMediaTime( pClip->GetStartTime() );
	if ( GetTime() == startTime )
	{
		if ( pClip == pFilmTrack->GetClip( 0 ) )
			return;

		JumpToTime( startTime - DmeTime_t::MinTimeDelta() ); // end of previous shot
	}
	else
	{
		JumpToTime( startTime ); // beginning of current shot
	}
}

void CMovieDoc::OnNextEdit()
{
	CDmeFilmClip *pMovie = GetCurrentMovie();
	if ( pMovie == NULL )
		return;

	CDmeTrack *pFilmTrack = pMovie->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	int tc = pFilmTrack->GetClipCount();
	CDmeClip *pClip = GetCurrentShot();
	if ( pClip == NULL )
	{
		if ( tc > 0 )
		{
			pClip = pFilmTrack->GetClip( 0 );
			JumpToTime( pMovie->FromChildMediaTime( pClip->GetStartTime() ) );
		}
		return;
	}

	DmeFramerate_t framerate = GetFrameRate();
	DmeTime_t endTime = pMovie->FromChildMediaTime( pClip->GetEndTime() );
	if ( GetTime() >= endTime - DmeTime_t( 1, framerate ) )
	{
		Assert( tc > 0 );
		if ( pClip == pFilmTrack->GetClip( tc-1 ) )
			return;

		CDmeClip *pNext = pFilmTrack->FindNextFilmClip( pClip );
		JumpToTime( pMovie->FromChildMediaTime( pNext->GetStartTime() ) ); // end of previous shot
	}
	else
	{
		JumpToTime( endTime - DmeTime_t::MinTimeDelta() ); // end of current shot
	}
}


//-----------------------------------------------------------------------------
// Jumps to the start of the previous clip
//-----------------------------------------------------------------------------
void CMovieDoc::OnClipTop()
{
	if ( !GetCurrentMovie() )
		return;

	CDmeClip *pCurrentMovie = GetCurrentMovie();
	CDmeTrack *pFilmTrack = pCurrentMovie->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	DmeTime_t localTime = pCurrentMovie->ToChildMediaTime( GetTime(), false );

	// This algorithm requires sorted clips
	pFilmTrack->SortClipsByStartTime();

	CDmeClip *pPrevClip = NULL;
	CDmeClip *pOnClip = NULL;
	int c = pFilmTrack->GetClipCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pSubClip = pFilmTrack->GetClip( i );
		if ( localTime >= pSubClip->GetEndTime() )
		{
			pPrevClip = pSubClip;
			continue;
		} 
		if ( localTime >= pSubClip->GetStartTime() )
		{
			pOnClip = pSubClip;
		}
		break;
	}

	if ( pOnClip )
	{
		// If we're at the beginning of the clip, jump to the previous one
		if ( localTime == pOnClip->GetStartTime() )
		{
			pOnClip = pPrevClip;
		}
	}
	else
	{
		pOnClip = pPrevClip;
	}
	 
	if ( pOnClip )
	{
		// Jump to the end of the previous clip if we're currently in a gap area
		bool bUseStartTime = ( pOnClip != pPrevClip ) || ( pOnClip->GetEndTime() == localTime );
		DmeTime_t jumpTime = bUseStartTime ? pOnClip->GetStartTime() : pOnClip->GetEndTime();
		jumpTime = pCurrentMovie->FromChildMediaTime( jumpTime );
		JumpToTime( jumpTime );
	}
	else
	{
		JumpToTime( pCurrentMovie->GetStartTime() );
	}
}

//-----------------------------------------------------------------------------
// Jumps to the start of the next clip
//-----------------------------------------------------------------------------
void CMovieDoc::OnNextClipTop()
{
	if ( !GetCurrentMovie() )
		return;

	CDmeClip *pCurrentMovie = GetCurrentMovie();
	CDmeTrack *pFilmTrack = pCurrentMovie->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	DmeTime_t localTime = pCurrentMovie->ToChildMediaTime( GetTime(), false );

	// This algorithm requires sorted clips
	pFilmTrack->SortClipsByStartTime();
		 
	CDmeClip *pNextClip = NULL;
	CDmeClip *pOnClip = NULL;
	int c = pFilmTrack->GetClipCount();
	for ( int i = c; --i >= 0; )
	{ 
		CDmeClip *pSubClip = pFilmTrack->GetClip( i );
		if ( localTime < pSubClip->GetStartTime() )
		{
			pNextClip = pSubClip;
			continue;
		} 
		if ( localTime < pSubClip->GetEndTime() )
		{
			pOnClip = pSubClip;
		}
		break;
	}

	if ( pNextClip )
	{
		bool bGap = pOnClip && ( pOnClip->GetEndTime() != pNextClip->GetStartTime() );

		// Jump to the end of the current clip if we're about to enter a gap area
		DmeTime_t jumpTime = bGap ? pOnClip->GetEndTime() : pNextClip->GetStartTime();
		jumpTime = pCurrentMovie->FromChildMediaTime( jumpTime );
		JumpToTime( jumpTime );
	}
	else if ( pOnClip )
	{
		// Jump to the end of the current clip if we're about to enter a gap 
		// between the end of this clip and the end of the sequence
		// if the clip and sequence end together, stop at the last frame before the end of the sequence
		DmeTime_t onEndTime = pCurrentMovie->FromChildMediaTime( pOnClip->GetEndTime() );
		bool bGap = onEndTime != pCurrentMovie->GetEndTime();
		DmeFramerate_t framerate = GetFrameRate();
		DmeTime_t jumpTime = bGap ? onEndTime : pCurrentMovie->GetEndTime().TimeAtPrevFrame( framerate );
		JumpToTime( jumpTime );
	}
	else
	{
		JumpToTime( pCurrentMovie->GetEndTime() );
	}
}


void CMovieDoc::OnPrevFrame()
{
	DmeFramerate_t framerate = GetFrameRate();
	JumpToTime( GetTime().TimeAtPrevFrame( framerate ), true );
}

void CMovieDoc::OnNextFrame()
{
	DmeFramerate_t framerate = GetFrameRate();
	JumpToTime( GetTime().TimeAtNextFrame( framerate ), true );
}

void CMovieDoc::OnNextHalfSecond()
{
	JumpToTime( GetTime() + DmeTime_t( 0.5f ) );
}

void CMovieDoc::OnPrevHalfSecond()
{
	JumpToTime( GetTime() - DmeTime_t( 0.5f ) );
}

void CMovieDoc::OnFirstFrame()
{
	if ( !GetCurrentMovie() )
		return;

	DmeTime_t start = GetCurrentMovie()->GetStartTime();
	if ( !m_bIsHeadFixed )
	{
		CClipEditorTimelinePage *pPage = g_pMovieMaker->GetTimelinePage();
		if ( !pPage )
			return;

		start = pPage->GetFirstVisibleTime();
	}

	JumpToTime( start.TimeAtCurrentFrame(GetFrameRate(), ROUND_UP ) );
}

void CMovieDoc::OnLastFrame()
{
	if ( !GetCurrentMovie() )
		return;

	DmeTime_t end = GetCurrentMovie()->GetEndTime();
	if ( !m_bIsHeadFixed )
	{
		CClipEditorTimelinePage *pPage = g_pMovieMaker->GetTimelinePage();
		if ( !pPage )
			return;

		end = pPage->GetLastVisibleTime();
	}

	JumpToTime( end.TimeAtCurrentFrame( GetFrameRate(), ROUND_DOWN ) );
}

void CMovieDoc::SetScrubbing( bool scrub )
{
	m_Simulation.m_bScrubbing = scrub;
}

bool CMovieDoc::IsScrubbing() const
{
	return m_Simulation.m_bScrubbing || m_Simulation.m_bStepping;
}

bool CMovieDoc::IsStepping() const
{
	return m_Simulation.m_bStepping;
}

void CMovieDoc::OnPlayReverse()
{
	if ( m_Simulation.m_bPaused )
	{
		Unpause();
		m_Simulation.m_flTimeScale = -1.0f;
		// and load level, once we put that back in...
	}
	else
	{
		m_Simulation.m_flTimeScale = -m_Simulation.m_flTimeScale;
	}
}

void CMovieDoc::OnPlayFaster()
{
	if ( m_Simulation.m_bPaused )
	{
		Unpause();
		m_Simulation.m_flTimeScale = 1.0f;
	}
	else if ( m_Simulation.m_flTimeScale > 0.0f )
	{
		m_Simulation.m_flTimeScale *= 2.0f;
	}
	else
	{
		m_Simulation.m_flTimeScale = 1.0f;
	}
}

void CMovieDoc::OnPlayReverseFaster()
{
	if ( m_Simulation.m_bPaused )
	{
		Unpause();
		m_Simulation.m_flTimeScale = -1.0f;
	}
	else if ( m_Simulation.m_flTimeScale < 0.0f )
	{
		m_Simulation.m_flTimeScale *= 2.0f;
	}
	else
	{
		m_Simulation.m_flTimeScale = -1.0f;
	}
}

void CMovieDoc::OnPlaySlower()
{
	if ( m_Simulation.m_bPaused )
	{
		Unpause();
		m_Simulation.m_flTimeScale = 1.0f;
	}
	else if ( m_Simulation.m_flTimeScale > 0.0f )
	{
		m_Simulation.m_flTimeScale *= 0.5f;
	}
	else
	{
		m_Simulation.m_flTimeScale = 1.0f;
	}
}

void CMovieDoc::OnPlayReverseSlower()
{
	if ( m_Simulation.m_bPaused )
	{
		Unpause();
		m_Simulation.m_flTimeScale = -1.0f;
	}
	else if ( m_Simulation.m_flTimeScale < 0.0f )
	{
		m_Simulation.m_flTimeScale *= 0.5f;
	}
	else
	{
		m_Simulation.m_flTimeScale = -1.0f;
	}
}

void CMovieDoc::OnPlayPauseToggled()
{
	if ( m_Simulation.m_bPaused )
	{
		DmeFramerate_t framerate = GetFrameRate();
		m_Simulation.m_flTimeScale = 1.0f;

		if ( m_playWrapMode == PLAY_ONCE )
		{
			DmeTime_t start, end;
			GetPlayTimeRange( start, end );
			if ( m_Simulation.m_playbackTime >= end - DmeTime_t( 1, framerate ) - DmeTime_t::MinTimeDelta() )
			{
				// if at the end of the movie in play_once mode, play from the beginning instead
				JumpToTime( start );
			}
		}

		Unpause();
	}
	else
	{
		Pause();
	}
}

bool CMovieDoc::IsPaused() const
{
	if ( IsRecordingGame() )
		return enginetools->IsGamePaused();

	return m_Simulation.m_bPaused;
}

void CMovieDoc::Pause()
{
	// If in synchronized playback mode set the playback time to an exact frame time when
	// done playing since the frame snap will only be applied while playing and we don't 
	// want the next call to GetTime() to return a different value.
	if ( !m_Simulation.m_bPaused && IsEngineSyncedToFixedFPS() )
	{
		m_Simulation.m_playbackTime = SnapTimeToFrame( m_Simulation.m_playbackTime );
		SetEngineFrameSync( false );
	}

	m_Simulation.m_flTimeScale = 1.0f;
	m_Simulation.m_bPaused = true;

	if ( IsRecordingNarration() )
	{
		OnFinishNarration();
	}
}

void CMovieDoc::Unpause()
{
	// Enable the actual syncing of the framerate when starting playback, this ensures that the 
	// rendering framerate matches the session framerate, this is only done while playing because it 
	// actually affects the entire UI, not just the viewport, so if the session frame rate is low it 
	// essentially acts like the entire tool is running slowly if the framerate sync is always on.
	if ( m_Simulation.m_bPaused && IsEngineSyncedToFixedFPS() )
	{
		SetEngineFrameSync( true );
	}

	m_Simulation.m_bPaused = false;
}

void CMovieDoc::UnloadLevel()
{
	enginetools->Command( "disconnect\n" );
	m_bRebuildBitmaps = false;
	Pause();

	const char *pDesiredMap = GetMapName();
	if ( pDesiredMap && *pDesiredMap )
	{
		UpdateWorldRenderingForMap( false );
	}
}

bool CMovieDoc::IsLevelLoaded() const
{
	return enginetools->IsInGame();
}

bool CMovieDoc::IsLevelLoading() const
{
	return m_bWaitingForLevelLoad;
}

DmeTime_t CMovieDoc::GetCurrentMediaTime() const
{
	return ToCurrentMediaTime( GetTime(), false );
}

DmeTime_t CMovieDoc::ToCurrentMediaTime( DmeTime_t globalTime, bool bClamp /* = true */ ) const
{
	return m_hClipStack.ToChildMediaTime( globalTime, bClamp );
}

DmeTime_t CMovieDoc::FromCurrentMediaTime( DmeTime_t localTime, bool bClamp /* = true */ ) const
{
	return m_hClipStack.FromChildMediaTime( localTime, bClamp );
}

DmeTime_t CMovieDoc::ToCurrentMediaDuration( DmeTime_t globalDuration ) const
{
	return m_hClipStack.ToChildMediaDuration( globalDuration );
}

DmeTime_t CMovieDoc::FromCurrentMediaDuration( DmeTime_t localDuration ) const
{
	return m_hClipStack.FromChildMediaDuration( localDuration );
}

DmeTime_t CMovieDoc::FromCurrentParentTime( DmeTime_t parentTime, bool bClamp /* = true */ ) const
{
	DmeTime_t time = parentTime;

	int nClips = m_hClipStack.GetClipCount();
	for ( int i = nClips-2; i >= 0; --i )
	{
		time = m_hClipStack.GetClip( i )->FromChildMediaTime( time, bClamp );
	}

	return time;
}

DmeTime_t CMovieDoc::FromClipMediaTime( CDmeClip *pClip, DmeTime_t localTime, bool bClamp /* = true */ ) const
{
	DmeTime_t time = localTime;

	int i = m_hClipStack.GetClipCount() - 1;
	while ( i >= 0 && m_hClipStack.GetClip( i ) != pClip )
	{
		--i;
	}

	if ( i < 0 )
	{
		Assert( 0 );
		return DmeTime_t( 0 );
	}

	for ( ; i >= 0; --i )
	{
		time = m_hClipStack.GetClip( i )->FromChildMediaTime( time, bClamp );
	}

	return time;
}

DmeTime_t CMovieDoc::GetTime() const
{
	if ( enginetools->IsInGame() && IsRecordingGame() )
		return DmeTime_t( enginetools->ClientTime() ) - m_recordStartTime;

	DmeTime_t returnTime = m_Simulation.m_playbackTime;

	if ( !m_Simulation.m_bPaused && IsEngineSyncedToFixedFPS() )
	{
		returnTime = SnapTimeToFrame( m_Simulation.m_playbackTime );
	}
	
	return returnTime;
}

DmeTime_t CMovieDoc::GetPreviewTime() const
{
	if ( IsLayingOffMovie() )
	{
		return DmeTime_t( m_LayoffState.m_nCurrentLayoffFrame, GetFrameRate() );
	}

	return m_Simulation.m_bPreviewing ? m_Simulation.m_previewTime : GetTime();
}

void CMovieDoc::StartPreviewing( DmeTime_t t, bool bReleaseAtFrameEnd )
{
	m_Simulation.m_bPreviewing = true;
	m_Simulation.m_bStopPreviewAtFrameEnd = bReleaseAtFrameEnd;
	m_Simulation.m_previewTime = t;
}

void CMovieDoc::FinishPreviewing()
{
	if ( m_Simulation.m_bPreviewing )
	{
		m_Simulation.m_bPreviewing = false;
	}
	m_Simulation.m_previewTime.SetSeconds( 0.0f );
}

bool CMovieDoc::IsPreviewing() const
{
	return m_Simulation.m_bPreviewing;
}


//-----------------------------------------------------------------------------
// Lookup film clips by time
//-----------------------------------------------------------------------------
CDmeFilmClip *CMovieDoc::FindFilmClipAtTime( CDmeClip *pClip, DmeTime_t parentTime, bool bOnlyUnmuted /*= false*/ )
{
	if ( !pClip )
		return NULL;

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( !pFilmTrack )
		return NULL;

	if ( bOnlyUnmuted )
	{
		CDmeTrackGroup *pFilmTrackGroup = pClip->GetFilmTrackGroup();
		if ( !pFilmTrackGroup )
			return NULL;

		if ( pFilmTrackGroup->IsMute( ) || pFilmTrack->IsMute( ) )
			return NULL;
	}

	DmeTime_t localTime = pClip->ToChildMediaTime( parentTime, false );
	CDmeFilmClip *pFilmClip = CastElement< CDmeFilmClip >( pFilmTrack->FindFilmClipAtTime( localTime ) );
	if ( !pFilmClip )
		return NULL;

	if ( bOnlyUnmuted )
	{
		if ( pFilmClip->IsMute() )
			return NULL;
	}

	return pFilmClip;
}


CDmeFilmClip *CMovieDoc::GetCurrentShot()
{
	if ( !m_hCurrentMovie.Get() )
	{
		return NULL;
	}

	return CastElement< CDmeFilmClip >( FindFilmClipAtTime( m_hCurrentMovie.Get(), GetTime() ) );
}

bool CMovieDoc::GetActiveClipFractionForTime( CDmeClip *pClip, DmeTime_t localTime, int& activeClip, float& frac )
{
	activeClip = -1;
	frac = 0.0f;

	if ( !pClip || !pClip->IsSubClipTypeAllowed( DMECLIP_FILM ) )
		return false;

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( !pFilmTrack )
		return false;

	CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
	if ( pSubClip )
	{
		frac = GetFractionOfTimeBetween( localTime, pSubClip->GetStartTime(), pSubClip->GetEndTime() );
		activeClip = pFilmTrack->FindClip( pSubClip );
		if ( activeClip < 0 )
		{
			Assert( 0 );
			activeClip = 0;
		}
	}
	else
	{
		activeClip = 0;
		frac = 0.0f;

		if ( m_hCurrentMovie.Get() )
		{
			DmeTime_t start, end;
			GetFilmMediaTimeRange( pClip, start, end );
			if ( localTime >= end )
			{
				activeClip = pFilmTrack->GetClipCount() - 1;
				frac = 1.0f;
			}
		}
	}
	return true;
}

bool CMovieDoc::GetFilmMediaTimeRange( CDmeClip *pClip, DmeTime_t &start, DmeTime_t &end )
{
	start = end = DmeTime_t( 0 );

	if ( pClip == NULL )
		return false;

	CDmeTrack *pTrack = pClip->GetFilmTrack();
	if ( pTrack == NULL || pTrack->GetClipCount() < 1 )
		return false;

	CDmeClip *pStartClip = pTrack->GetClip( 0 );
	if ( pStartClip )
	{
		start = pStartClip->GetStartTime();
	}

	CDmeClip *pEndClip = pTrack->GetClip( pTrack->GetClipCount()-1 );
	if ( pEndClip )
	{
		end = pEndClip->GetEndTime();
	}

	return true;
}

void CMovieDoc::JumpToTime( DmeTime_t t, bool bScrub /*= false*/, bool bForcePuppetCreation /*= false*/ )
{
	VPROF_BUDGET( "CMovieDoc::JumpToTime", VPROF_BUDGETGROUP_TOOLS );

	m_Simulation.m_bTimeJumped = t < m_Simulation.m_playbackTime || t > m_Simulation.m_playbackTime.TimeAtNextFrame( GetFrameRate() );

	m_lastSetTime = t;

	m_Simulation.m_playbackTime = m_Simulation.m_prevSoundTime = t;
	m_Simulation.m_lastFrameTime = DMETIME_ZERO;
	m_Simulation.m_flTimeScale = 1.0f;
	m_Simulation.m_bPaused = true;
//	OnDataChanged( "CMovieDoc::JumpToTime", NOTIFY_REFRESH_PROPERTIES_VALUES );
	if ( m_hCurrentMovie.Get() == NULL )
		return;

	PerformRebuildThumbnail();

	Sim_ChangeClip( FindFilmClipAtTime( m_hCurrentMovie, t ), bForcePuppetCreation );

	if ( bScrub )
	{
		m_Simulation.m_bStepping = true;
		m_Simulation.m_nSteppingStartFrame = enginetools->HostFrameCount();
	}

	if ( CClipEditorTimelinePage *pTimelinePage = g_pMovieMaker->GetTimelinePage() )
	{
		if ( pTimelinePage->ShouldAutoFalloffToBookmarks() )
		{
			pTimelinePage->AutoFalloffToBookmarks( t );
		}
	}

	g_pMovieMaker->FirePreviewChangedListeners( PCL_UPDATE_PIVOTS, "PreviewUpdate:  JumpToTime\n" );
}

void CMovieDoc::SetNextTime( DmeTime_t t, bool bPause )
{
	m_lastSetTime = t;
	m_bDelayedSetTime = true;

	m_Simulation.m_flTimeScale = 1.0f;
	m_Simulation.m_bPaused = bPause;
}

CMovieDoc::PlayWrapMode_t CMovieDoc::GetPlayWrapMode()
{
	return m_playWrapMode;
}

void CMovieDoc::SetPlayWrapMode( CMovieDoc::PlayWrapMode_t mode )
{
	m_playWrapMode = mode;
}

bool CMovieDoc::IsTrackingMidiTime() const
{
	return m_hMidiIn != 0;
}

void CMovieDoc::StartTrackingMidiTime( uint nMidiDeviceID )
{
	Assert( !m_hMidiIn );

	uint nMidiDevs = midiInGetNumDevs();
	if ( nMidiDeviceID >= nMidiDevs )
	{
		Warning( "StartTrackingMidiTime: no such midi device available!\n" );
		return;
	}

	MMRESULT mmr = midiInOpen( &m_hMidiIn, nMidiDeviceID, ( DWORD_PTR )MidiCallback, ( DWORD_PTR )this, CALLBACK_FUNCTION | MIDI_IO_STATUS );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInOpen error: ", mmr );
		Assert( !m_hMidiIn );
		m_hMidiIn = 0;
		return;
	}

	mmr = midiInStart( m_hMidiIn );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInStart error: ", mmr );
		midiInClose( m_hMidiIn );
		m_hMidiIn = 0;
		return;
	}

	const int MIDI_BUFFER_SIZE = 256;
	m_midiHdr.lpData = new char[ MIDI_BUFFER_SIZE ];
	m_midiHdr.dwBufferLength = MIDI_BUFFER_SIZE;
	m_midiHdr.dwFlags = 0;
	m_midiHdr.dwUser = 1; // mark as continue using

	mmr = midiInPrepareHeader( m_hMidiIn, &m_midiHdr, sizeof( m_midiHdr ) );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInPrepareHeader error: ", mmr );
		return;
	}

	mmr = midiInAddBuffer( m_hMidiIn, &m_midiHdr, sizeof( m_midiHdr ) );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInAddBuffer error: ", mmr );
		return;
	}
}

void CMovieDoc::StopTrackingMidiTime()
{
	Assert( m_hMidiIn );
/*
	MMRESULT mmr = midiInStop( m_hMidiIn );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInStop error: ", mmr );
	}
*/
	m_midiHdr.dwUser = 0; // mark as stop using
	MMRESULT mmr = midiInReset( m_hMidiIn ); // midi callback gets called on all outstanding buffers inside this function
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInReset error: ", mmr );
	}

	mmr = midiInUnprepareHeader( m_hMidiIn, &m_midiHdr, sizeof( MIDIHDR ) );
	if ( mmr != MMSYSERR_NOERROR )
	{
		PrintMidiError( "midiInUnprepareHeader error: ", mmr );
	}

	if ( m_midiHdr.lpData )
	{
		delete[] m_midiHdr.lpData;
		m_midiHdr.lpData = 0;
	}

	mmr = midiInClose( m_hMidiIn );
	if ( mmr != MMSYSERR_NOERROR )
	{
		Warning( "midiInClose error!!!\n" );
	}

	m_hMidiIn = 0;

	Pause();
}

bool CMovieDoc::IsHeadFixed() const
{
	return m_bIsHeadFixed;
}

void CMovieDoc::SetHeadFixed( bool bFixed )
{
	m_bIsHeadFixed = bFixed;
}

DmeTime_t CMovieDoc::GetLastFrameTime() const
{
	return m_Simulation.m_lastFrameTime;
}

float CMovieDoc::GetSimulationTimeScale() const
{
	return m_Simulation.m_flTimeScale;
}

void CMovieDoc::GetPlayTimeRange( DmeTime_t &start, DmeTime_t &end )
{
	start = m_hCurrentMovie->GetStartTime();
	end = m_hCurrentMovie->GetEndTime();

	if ( IsEngineSyncedToFixedFPS() )
	{
		start = SnapTimeToFrame( start );
		end = SnapTimeToFrame( end );
	}

	if ( !m_bIsHeadFixed )
	{
		CClipEditorTimelinePage *pPage = g_pMovieMaker->GetTimelinePage();
		if ( !pPage )
			return;

		start = pPage->GetFirstVisibleTime();
		end = pPage->GetLastVisibleTime();
	}
}

//-----------------------------------------------------------------------------
// Updates the current simulation time
//-----------------------------------------------------------------------------
void CMovieDoc::UpdateSimulationTime( DmeTime_t frametime )
{
	if ( IsLevelLoading() )
		return;

	if ( IsTrackingMidiTime() )
	{
		if ( m_bDelayedSetTime )
		{
			// since the midicallback is in another thread, we wait to fully update time until here
			m_Simulation.m_prevSoundTime = m_lastSetTime - frametime;
			m_Simulation.m_playbackTime = m_lastSetTime;
			m_Simulation.m_lastFrameTime = frametime;
			m_bDelayedSetTime = false;
			return;
		}
		
		if ( !IsPaused() && !IsScrubbing() )
		{
			// TODO - this should really be 2 frames plus some margin for drift, instead of a fixed value,
			// since quarter frame messages only update time every 2 frames
			// if this drift is too large, we can have each quarter frame message estimate the time,
			// rather than only update after a full (2 frame) set of 8 messages.
			DmeTime_t drift( 0.2 );
			DmeTime_t time = m_Simulation.m_playbackTime + frametime;
			if ( time > m_lastSetTime + drift )
			{
#ifdef _DEBUG
				Msg( "Fixing midi drift from %.3f to %.3f", time.GetSeconds(), m_lastSetTime.GetSeconds() );
#endif
				JumpToTime( m_lastSetTime );
				return;
			}
		}
	}

	m_Simulation.m_lastFrameTime = frametime;

	if ( m_Simulation.m_bPaused )
		return;

	m_Simulation.m_playbackTime += ( m_Simulation.m_flTimeScale * frametime );

	if ( IsTrackingMidiTime() )
		return;

	if ( IsRecordingGameOrNarration() )
		return;

	DmeTime_t start, end;
	GetPlayTimeRange( start, end );

	if ( m_Simulation.m_playbackTime >= start && m_Simulation.m_playbackTime < end )
		return;

	switch ( m_playWrapMode )
	{
	case PLAY_ONCE:
		if ( m_Simulation.m_playbackTime < start )
		{
			m_Simulation.m_playbackTime = start;
			Pause();
		}
		else if ( m_Simulation.m_playbackTime >= end )
		{
			m_Simulation.m_playbackTime = end;
			Pause();
		}
		break;

	case PLAY_LOOP:
		{
			DmeTime_t dur = end - start;
			DmeTime_t t = ( m_Simulation.m_playbackTime - start ) % dur;
			if ( t < DmeTime_t( 0 ) )
			{
				t += dur; // we really want fmod to return values in [0,n), rather than (-n,n) here...
			}
			m_Simulation.m_playbackTime = start + t;
			m_Simulation.m_prevSoundTime = m_Simulation.m_playbackTime; // this causes a sound reset
		}
		break;

	case PLAY_BOUNCE:
		{
			DmeTime_t dur = end - start;
			DmeTime_t t = ( m_Simulation.m_playbackTime - start ) % ( 2 * dur );
			if ( t < DmeTime_t( 0 ) )
			{
				m_Simulation.m_flTimeScale = fabs( m_Simulation.m_flTimeScale );
				t = -t;
			}
			else if ( t >= dur )
			{
				m_Simulation.m_flTimeScale = -fabs( m_Simulation.m_flTimeScale );
				t = 2 * dur - t;
			}
			m_Simulation.m_playbackTime = start + t;
		}
		break;
	}

//	OnDataChanged( "CMovieDoc::UpdateSimulationTime", NOTIFY_REFRESH_PROPERTIES_VALUES );
}


int CMovieDoc::ComputeSamplesToLayOff( DmeTime_t startTime, DmeTime_t endTime )
{
	int nNumSamples = 0;

	CDmeTrack *pFilmTrack = m_hCurrentMovie->GetFilmTrack();

	int nNumClips = pFilmTrack->GetClipCount();

	DmeTime_t lastClipEndTime = DMETIME_INVALID;

	for ( int i=0; i<nNumClips; i++ )
	{
		CDmeFilmClip *pClip = CastElement<CDmeFilmClip>( pFilmTrack->GetClip(i) );

		DmeTime_t clipStartTime = m_hCurrentMovie->FromChildMediaTime( pClip->GetStartTime() );
		DmeTime_t clipEndTime   = m_hCurrentMovie->FromChildMediaTime( pClip->GetEndTime() );

		DmeTime_t clipStart = MAX( clipStartTime, startTime );	// start of overlap
		DmeTime_t clipEnd   = MIN( clipEndTime,   endTime );	// end of overlap

		int nStartFrame = clipStart.CurrentFrame( GetFrameRate(), ROUND_UP );
		int nEndFrame   = clipEnd  .CurrentFrame( GetFrameRate(), ROUND_DOWN );

		if ( nStartFrame >= nEndFrame )
			continue;

		int nNumFrames = nEndFrame - nStartFrame + 1;

		int nSamplesPerTimeStep, nTotalSamples;
		ComputeSampleCounts( &nSamplesPerTimeStep, &nTotalSamples, pClip->GetCamera() );
		if ( m_LayoffInfo.m_bRenderOnlySelectedClips )
		{
			CUtlVector< CDmeFilmClip* > selected;
			GetSelectedClips( SELECT_MOVIE, selected );
			if ( selected.Find( pClip ) < 0 )
			{
				nTotalSamples = 1;
			}
		}
		else if ( !Q_strcmp( "slug", pClip->GetName() ) )
		{
			nTotalSamples = 1;
		}
		nNumSamples += nTotalSamples * nNumFrames;
	}

	return nNumSamples;
}

void GenerateLayoffImageFilename( const char *pFileNameBase, char *pOutBuf, int nBufLen, int nFrame, const char *pSuffix )
{
	Q_snprintf( pOutBuf, nBufLen, "%s%06d.%s", pFileNameBase, nFrame, pSuffix );
}

//-----------------------------------------------------------------------------
// This is called the first frame of the movie layoff
// We need to do this here to get the audio perfectly in sync with the video
// (since the ifm drives video recording, and the engine drives audio recording)
//-----------------------------------------------------------------------------
void CMovieDoc::OnLayoffFirstFrame()
{
	KeyValues *kv = new KeyValues( "avi" );
	kv->SetString( "filename", GetSessionMovieFilename() );
	kv->SetFloat( "framerate", GetFrameRate().GetFramesPerSecond() );
	kv->SetInt( "width", GetSessionMovieWidth() );
	kv->SetInt( "height", GetSessionMovieHeight() );
	kv->SetBool( "outputavi", GetSessionMovieVideoTarget() == VIDEO_FILE_TYPE_AVI );
	kv->SetBool( "outputtga", false );
	// kv->SetBool( "outputjpg", true );
	// kv->SetInt( "jpeg_quality", 90 );
	kv->SetBool( "outputwav", GetSessionMovieAudioTarget() == AUDIO_FILE_TYPE_WAV );
	kv->SetBool( "avisoundonly", true );

	enginetools->StartMovieRecording( kv );
	kv->deleteThis();

	if ( m_hLayoffProgressDialog.Get() )
	{
		m_hLayoffProgressDialog->DoModal();
	}
	else
	{
		m_hLayoffProgressDialog = new CMovieLayoffProgress( g_pMovieMaker, "MovieRecordProgress", this );
	}

	// Set up to compute progress based on samples
	m_LayoffState.m_nSamplesLayedOff = 0;
	m_LayoffState.m_nTotalSamplesToLayOff = ComputeSamplesToLayOff( m_LayoffInfo.m_startTime, m_LayoffInfo.m_endTime );

	int nRevision = 0;
	const char *pSessionFilename = GetFileName();
	P4File_t fileInfo;
	if ( p4 )
	{
		if ( p4->IsConnectedToServer( false ) && p4->GetFileInfo( pSessionFilename, &fileInfo ) )
		{
			pSessionFilename = p4->String( fileInfo.m_sDepotFile );
			nRevision = fileInfo.m_iHaveRevision;
		}
	}

	int nMotionBlurTimeSteps = 1;
	if ( IsSessionMotionBlurEnabled() )
	{
		if ( !SessionOverrideMotionBlurQuality() )
		{
			nMotionBlurTimeSteps = -1;
		}
		else
		{
			nMotionBlurTimeSteps = ( int )pow( 2.0f, SessionOverrideMotionBlurQualityValue() + 3 );
		}
	}

	int nDepthOfFieldSamples = 1;
	if ( IsSessionDepthOfFieldEnabled() )
	{
		if ( !SessionOverrideDepthOfFieldQuality() )
		{
			nDepthOfFieldSamples = -1;
		}
		else
		{
			nDepthOfFieldSamples = s_DoFQualityToSamples[ SessionOverrideDepthOfFieldQualityValue() ];
		}
	}

	VideoFileType_t videoTarget = GetSessionMovieVideoTarget();
	if ( videoTarget != VIDEO_FILE_TYPE_NONE )
	{
		FileHandle_t hJournalFile = g_pFileSystem->Open( m_LayoffState.m_pJournalFileName, "w" );

		g_pFileSystem->FPrintf( hJournalFile, "%s#%d\n", pSessionFilename, nRevision );
		g_pFileSystem->FPrintf( hJournalFile, "%dx%d @%.2f fps%s\n", GetSessionMovieWidth(), GetSessionMovieHeight(), GetFrameRate().GetFramesPerSecond(), GetSessionMovieStereoscopic() ? " (x2 - stereoscopic)" : "" );
		g_pFileSystem->FPrintf( hJournalFile, "motion blur samples:    %s\n", nMotionBlurTimeSteps > 0 ? CFmtStr( "%d", nMotionBlurTimeSteps ).Access() : "per-camera settings" );
		g_pFileSystem->FPrintf( hJournalFile, "depth of field samples: %s\n", nDepthOfFieldSamples > 0 ? CFmtStr( "%d", nDepthOfFieldSamples ).Access() : "per-camera settings" );
		g_pFileSystem->FPrintf( hJournalFile, "Frame   Frame  Total Shot             Map                     DoF   MBlur Total\n" );
		g_pFileSystem->FPrintf( hJournalFile, "Number  Time   Time  Name             Name                    Count Count Count\n" );

		g_pFileSystem->Close( hJournalFile );
	}

	m_LayoffState.m_fLastLayoffFrameTime = m_LayoffState.m_fLayoffStartTime = enginetools->GetRealTime();
}

//-----------------------------------------------------------------------------
// This turns off layoff
//-----------------------------------------------------------------------------
void CMovieDoc::EndLayoff()
{
	m_LayoffState.m_bIsLayingOff = false;
	enginetools->EndMovieRecording();
	
	// End any video caching that we are doing
	
	if ( m_LayoffState.m_bIsCreatingCachedVideo )	
	{
		if ( !g_pVideoCacheCtrl->CmdEndEncodingSession( m_LayoffState.m_VideoCacheSession ) )
		{
			// couldn't terminate layoff state?
			Assert( false );
		}
		
		m_LayoffState.m_bIsCreatingCachedVideo = false;
		m_LayoffState.m_VideoCacheSession = INVALID_VIDEO_HANDLE;
		
		// assign cached video file to shot?
	}
	
	if ( m_LayoffState.m_pLayoffBuf )
	{
		delete[] m_LayoffState.m_pLayoffBuf;
		m_LayoffState.m_pLayoffBuf = NULL;
	}

	m_LayoffState.m_writeBuffer.Purge();

	Pause();
	m_hLayoffProgressDialog->CloseModal();
	UpdateEntityVisibility();
	OnDataChanged( "CMovieDoc::EndLayoff", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );

	const char *pLayoffFilename = CommandLine()->ParmValue( "-sfm_autolayoff" );
	if ( pLayoffFilename && *pLayoffFilename )
	{
		enginetools->Command( "quit\n" );
	}	
}


void CMovieDoc::VGui_PostSimulate()
{
	if ( !IsRecordingGame() )
	{
		DmeTime_t time = GetPreviewTime();
		CDmeFilmClip *pClip = FindFilmClipAtTime( m_hCurrentMovie, time );
		Sim_ChangeClip( pClip );
	}
}

void CMovieDoc::SetAltKeyTimeDownScale( bool bDownScale )
{
	m_Simulation.m_bAltKeyTimeDownscale = bDownScale;
}

//-----------------------------------------------------------------------------
// This gets called before each frame is rendered
//-----------------------------------------------------------------------------
void CMovieDoc::Simulate( float flTickInterval )
{
	VPROF_BUDGET( "CMovieDoc::Simulate", VPROF_BUDGETGROUP_TOOLS );

	if ( m_hCurrentMovie.Get() == NULL )
		return;

	DmeTime_t frametime( flTickInterval );
	// If converting to TMS has a roundoff error, we need to accumulate it so that movie layoff audio is sync'ed to video (since audio is recorded by the engine)
	if ( frametime.GetSeconds() != flTickInterval )
	{
		m_Simulation.m_flTickIntervalRoundoffError += ( flTickInterval - frametime.GetSeconds() );
		// Have we accumlated +/- one TMS of error
		if ( fabs( m_Simulation.m_flTickIntervalRoundoffError ) > DMETIME_MINDELTA.GetSeconds() )
		{
			// Remove from error and add to this frame interval
			DmeTime_t offset( m_Simulation.m_flTickIntervalRoundoffError );
			m_Simulation.m_flTickIntervalRoundoffError -= offset.GetSeconds();
			frametime += offset;
		}
	}

	if ( m_Simulation.m_bAltKeyTimeDownscale && !IsLayingOffMovie() )
	{
		frametime *= SFM_TIME_DOWNSCALE_FACTOR;
	}

	// Useful for debugging sound synchronization
	//if ( IsLayingOffMovie() )
	//{
	//	Msg( "%d %f simulation time %f\n", enginetools->HostTick(), enginetools->HostTime(), m_Simulation.m_playbackTime.GetSeconds() );
	//}

	UpdateSimulationTime( frametime );

	UpdateWorkCameraHierarchy();

	// if we're recording into a clip, and we've passed the end of its timeframe, stop recording
	if ( m_bRecordingIntoClip )
	{
		DmeTime_t localtime = m_hCurrentMovie->ToChildMediaTime( m_Simulation.m_playbackTime );
		if ( localtime >= m_hRecordingClip->GetEndTime() + CLIP_POSTROLL_TIME ) // stop recording 5 seconds past the clip end time
		{
			OnFinishedRecordEntities();
			g_pMovieMaker->SetMode( false, false );
			return;
		}
	}

	SoundThink();

	m_Simulation.m_bTimeJumped = false;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *clip - 
// Output : int
//-----------------------------------------------------------------------------
int CMovieDoc::FindOrAddClipThumbnailInfo( CDmeFilmClip *clip )
{
	ThumbnailInfo_t search;
	search.clip = clip;
	int idx = m_ThumbNailInfo.Find( search );
	if ( idx == m_ThumbNailInfo.InvalidIndex() )
	{
		idx = m_ThumbNailInfo.Insert( search );
	}
	return idx;
}

void CMovieDoc::InvalidateClipBitmap( CDmeFilmClip *clip )
{
	int infoSlot = FindOrAddClipThumbnailInfo( clip );
	if ( infoSlot == m_ThumbNailInfo.InvalidIndex() )
	{
		Assert( 0 );
		return;
	}

	ThumbnailInfo_t *info = &m_ThumbNailInfo[ infoSlot ];
	info->bitmapChecked = false;
	info->validBitmap = false;
	info->forceRebuild = true;
}


//-----------------------------------------------------------------------------
// Purpose: Fixme, this should see if the clip is "dirty" and return true automatically, if so
// Input  : *clip - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CMovieDoc::ShouldRebuildThumbnail( CDmeFilmClip *clip )
{
	if ( !ShouldRebuildThumbnails() )
		return false;

	int infoSlot = FindOrAddClipThumbnailInfo( clip );
	if ( infoSlot == m_ThumbNailInfo.InvalidIndex() )
	{
		Assert( 0 );
		return false;
	}

	ThumbnailInfo_t *info = &m_ThumbNailInfo[ infoSlot ];
	if ( info->bitmapChecked )
		return false;

	info->bitmapChecked = true;

	char buf[ 256 ];
	bool fileok = GetThumbnailFileForClip( clip, buf, sizeof( buf ) );
	if ( !fileok )
		return false;

	if ( info->forceRebuild )
		return true;

	// Try and load it
	char modpath[ 512 ];
	Q_snprintf( modpath, sizeof( modpath ), "//MOD/%s", buf );

	// load the file
	int dummy[2];
	CUtlMemory<unsigned char> tga;
	if ( TGALoader::LoadRGBA8888( modpath, tga, dummy[0], dummy[1] ) )
	{
		info->validBitmap = true;
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Finds a game model associated with a particular entity currently being recorded
//-----------------------------------------------------------------------------
CDmeDag *CMovieDoc::FindGameModel( int nEntIndex, bool bFindWeaponIfViewModel )
{
	// use weapon entindex if this is from a viewmodel
	if ( bFindWeaponIfViewModel )
	{
		int nWeaponIndex = clienttools->GetOwningWeaponEntIndex( nEntIndex );
		if ( nWeaponIndex >= 0 )
		{
			nEntIndex = nWeaponIndex;
		}
	}

	HTOOLHANDLE hToolEntity = clienttools->GetToolHandleForEntityByIndex( nEntIndex );
	const char *pModelName = clienttools->GetModelName( hToolEntity );
	DmeEntityLog_t *pLog = FindEntityLog( hToolEntity, pModelName );
	return pLog ? pLog->hModel.Get() : NULL;
}


//-----------------------------------------------------------------------------
// Should we render this with the first-person camera?
//-----------------------------------------------------------------------------
bool CMovieDoc::ShouldRenderWithCamera( CDmeDag *pDag, CDmeCamera *&pFirstPersonCamera )
{
	if ( pDag == NULL )
		return false;

	CDmeCamera *pCamera = pDag->GetValueElement< CDmeCamera >( "firstPersonCamera" );
	if ( pCamera )
	{
		pFirstPersonCamera = pCamera;
	}

	if ( pDag->HasAttribute( "renderWithFirstPersonCamera" ) )
	{
		bool bRenderWithFirstPersonCamera = pDag->GetValue<bool>( "renderWithFirstPersonCamera" );
		if ( !pFirstPersonCamera )
			return !bRenderWithFirstPersonCamera;

		const CDmeDag *pCurrentCamera = IsThirdPersonCamera() ? CastElement< CDmeCamera >( GetCurrentCameraOrLight() ) : NULL;
		if ( bRenderWithFirstPersonCamera )
		{
			if ( pFirstPersonCamera != pCurrentCamera )
				return false;
		}
		else
		{
			if ( pFirstPersonCamera == pCurrentCamera )
				return false;
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// FIXME! This is a brutal hack used to suppress temp ent activity if they
// are not in an active scene graph
//-----------------------------------------------------------------------------
void CMovieDoc::AddTempEntsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera )
{
	VPROF_BUDGET( "CMovieDoc::AddTempEntsToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( !ShouldRenderWithCamera( pDag, pFirstPersonCamera ) )
		return;

	if ( !pDag->IsVisible() )
		return;

	CDmeGameTempEnt *pTempEnt = CastElement< CDmeGameTempEnt >( pDag );
	if ( pTempEnt )
	{
		pTempEnt->MarkInSceneGraph( true );
		m_tempents.AddToTail( pTempEnt->GetHandle() );
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddTempEntsToSceneGraph( pDag->GetChild( i ), pFirstPersonCamera );
	}
}

void CMovieDoc::RemoveAllTempEnts()
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllTempEnts", VPROF_BUDGETGROUP_TOOLS );

	int nCount = m_tempents.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeGameTempEnt *pTempEnt = GetElement< CDmeGameTempEnt >( m_tempents[ i ] );
		if ( pTempEnt )
		{
			pTempEnt->MarkInSceneGraph( false );
		}
	}
	m_tempents.RemoveAll();
}

//-----------------------------------------------------------------------------
// Make particle systems show up in the scene
//-----------------------------------------------------------------------------
void CMovieDoc::AddOldParticleSystemsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera )
{
	VPROF_BUDGET( "CMovieDoc::AddOldParticleSystemsToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( !ShouldRenderWithCamera( pDag, pFirstPersonCamera ) )
		return;

	if ( !pDag->IsVisible() )
		return;

	CDmeParticleSystem *pParticleSystem = CastElement<CDmeParticleSystem>( pDag );
	if ( pParticleSystem )
	{
		pParticleSystem->DrawInEngine( true );
		m_OldParticleSystems.AddToTail( pParticleSystem->GetHandle() );
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddOldParticleSystemsToSceneGraph( pDag->GetChild( i ), pFirstPersonCamera );
	}
}

void CMovieDoc::RemoveAllOldParticleSystems( )
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllOldParticleSystems", VPROF_BUDGETGROUP_TOOLS );

	int nCount = m_OldParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeParticleSystem *pParticleSystem = GetElement< CDmeParticleSystem >( m_OldParticleSystems[ i ] );
		if ( pParticleSystem )
		{
			pParticleSystem->DrawInEngine( false );
		}
	}
	m_OldParticleSystems.RemoveAll();
}


//-----------------------------------------------------------------------------
// Make new-style particle systems show up in the scene
//-----------------------------------------------------------------------------
void CMovieDoc::AddParticleSystemsToSceneGraph( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera )
{
	VPROF_BUDGET( "CMovieDoc::AddParticleSystemsToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( !ShouldRenderWithCamera( pDag, pFirstPersonCamera ) )
		return;

	CDmeGameParticleSystem *pParticleSystem = CastElement<CDmeGameParticleSystem>( pDag );
	if ( pParticleSystem )
	{
		pParticleSystem->DrawInEngine( true );
		m_ParticleSystems.AddToTail( pParticleSystem->GetHandle() );
	}
	else if ( !pDag->IsVisible() )
		return;

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddParticleSystemsToSceneGraph( pDag->GetChild( i ), pFirstPersonCamera );
	}
}

void CMovieDoc::RemoveAllParticleSystems()
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllParticleSystems", VPROF_BUDGETGROUP_TOOLS );

	int nCount = m_ParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeGameParticleSystem *pParticleSystem = GetElement< CDmeGameParticleSystem >( m_ParticleSystems[ i ] );
		if ( pParticleSystem )
		{
			pParticleSystem->DrawInEngine( false );
		}
	}
	m_ParticleSystems.RemoveAll();
}


//-----------------------------------------------------------------------------
// Find the lights in the dag hierarchy and add the to the set of lights that
// are currently being rendered in the engine.
//-----------------------------------------------------------------------------
void CMovieDoc::AddLightsToSceneGraph( CDmeDag *pDag )
{
	VPROF_BUDGET( "CMovieDoc::AddLightsToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( !pDag || !pDag->IsVisible() )
		return;

	CDmeProjectedLight *pLight = CastElement<CDmeProjectedLight>( pDag );
	if ( pLight )
	{	
		// Add the light to the list of active lights
		int nIndex = m_Lights.AddToTail();
		SFMLightState_t &lightState = m_Lights[ nIndex ];
		lightState.m_hLight = pLight->GetHandle();
		lightState.m_FlashlightHandle = CLIENTSHADOW_INVALID_HANDLE;
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddLightsToSceneGraph( pDag->GetChild( i ) );
	}
}

void CMovieDoc::RemoveAllLights()
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllLights", VPROF_BUDGETGROUP_TOOLS );

	int nCount = m_Lights.Count();
	for ( int iLight = 0; iLight < nCount; ++iLight )
	{
		SFMLightState_t &lightState = m_Lights[ iLight ];
		if ( lightState.m_FlashlightHandle != CLIENTSHADOW_INVALID_HANDLE  )
		{
			clienttools->DestroyFlashlight( lightState.m_FlashlightHandle );
		}
	}

	// Remove all of the lights from the active list, note that this results in
	// the destruction of the texture references, which may result in the 
	// release of the texture if there are no other references.
	m_Lights.RemoveAll();
}


void CMovieDoc::UpdateGameLightState()
{
	VPROF_BUDGET( "CMovieDoc::UpdateActiveLights", VPROF_BUDGETGROUP_TOOLS );

	int nNumLights = m_Lights.Count();
	for ( int iLight = 0; iLight < nNumLights; ++iLight )
	{
		SFMLightState_t &lightState = m_Lights[ iLight ];

		CDmeProjectedLight *pLight = lightState.m_hLight;
		if ( pLight )
		{
			// Initialize the texture if not yet initialized or different from the current texture
			const char *pTexutureName = pLight->GetFlashlightTexture();
			if ( !lightState.m_FlashlightTexture.IsValid() || ( V_stricmp( lightState.m_FlashlightTexture->GetName(), pTexutureName ) != 0 ) )
			{
				lightState.m_FlashlightTexture.Init( pTexutureName, TEXTURE_GROUP_OTHER, true );
			}

			// Fill out the structure which will be used to describe 
			// the current state of the flashlight to the engine.
			FlashlightState_t flashlightState;
			pLight->GetFlashlightState( flashlightState, lightState.m_FlashlightTexture );

			// Update the corresponding flashlight in the engine,
			// or create one if it does not already exist.
			if ( lightState.m_FlashlightHandle == CLIENTSHADOW_INVALID_HANDLE )
			{
				lightState.m_FlashlightHandle = clienttools->CreateFlashlight( flashlightState );
			}
			else
			{
				clienttools->UpdateFlashlightState( lightState.m_FlashlightHandle, flashlightState );
			}

			clienttools->UpdateProjectedTexture( lightState.m_FlashlightHandle, true );
		}
	}
}


//-----------------------------------------------------------------------------
// Make portals show up in the scene
//-----------------------------------------------------------------------------
void CMovieDoc::AddPortalsToSceneGraph( CDmeDag *pDag )
{
	VPROF_BUDGET( "CMovieDoc::AddPortalsToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( pDag == NULL )
		return;

	CDmeGamePortal *pPortal = CastElement<CDmeGamePortal>( pDag );
	if ( pPortal )
	{
		m_Portals.AddToTail( pPortal->GetHandle() );
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddPortalsToSceneGraph( pDag->GetChild( i ) );
	}
}

void CMovieDoc::RemoveAllPortals( )
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllPortals", VPROF_BUDGETGROUP_TOOLS );

	m_Portals.RemoveAll();
}


//-----------------------------------------------------------------------------
// Store off non-conformant data
//-----------------------------------------------------------------------------
void CMovieDoc::AddGameEntityKeyValuesToSceneGraph( CDmeDag *pDag )
{
	VPROF_BUDGET( "CMovieDoc::AddGameEntityKeyValuesToSceneGraph", VPROF_BUDGETGROUP_TOOLS );

	if ( pDag == NULL )
		return;

	CDmAttribute *pGameKeyValuesAttribute = pDag->GetAttribute( "Game Entity KeyValues", AT_ELEMENT );
	if ( pGameKeyValuesAttribute )
	{
		GameEntityKeyValuesRecords_t temp;
		temp.kvElement = pGameKeyValuesAttribute->GetValueElement<CDmElement>()->GetHandle();
		temp.parentDag = pDag->GetHandle();
		m_GameEntityKeyValues.AddToTail( temp );
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		AddGameEntityKeyValuesToSceneGraph( pDag->GetChild( i ) );
	}
}

void CMovieDoc::RemoveAllGameEntityKeyValues( )
{
	VPROF_BUDGET( "CMovieDoc::RemoveAllGameEntityKeyValues", VPROF_BUDGETGROUP_TOOLS );

	m_GameEntityKeyValues.RemoveAll();

	if( clienttools )
	{
		//notify the game
		KeyValues *pRemoveAllMsg = new KeyValues( "Game Entity KeyValues" );
		pRemoveAllMsg->SetBool( "RemoveAll", true );
		clienttools->PostToolMessage( pRemoveAllMsg );
		pRemoveAllMsg->deleteThis();
	}
}



void CMovieDoc::UpdateGameElements( CDmeDag *pScene )
{
	if ( !m_bInLevelInit && !IsLevelLoaded() )
		return;

	CDisableUndoScopeGuard guard;

	if ( ShouldDrawRecordedRenderable( RENDER_TOOL_EFFECTS ) )
	{
		AddTempEntsToSceneGraph( pScene );
	}

	if ( ShouldDrawRecordedRenderable( RENDER_TOOL_EFFECTS ) )
	{
		AddOldParticleSystemsToSceneGraph( pScene );
	}

	if ( ShouldDrawRecordedRenderable( RENDER_TOOL_PARTICLE_SYSTEMS ) )
	{
		AddParticleSystemsToSceneGraph( pScene );
	}

	if ( IsLightingEnabled() && ShouldDrawRecordedRenderable( RENDER_TOOL_LIGHTS ) )
	{
		AddLightsToSceneGraph( pScene );
	}

	AddPortalsToSceneGraph( pScene );
	AddGameEntityKeyValuesToSceneGraph( pScene );

	if ( ShouldDrawRecordedRenderable( RENDER_TOOL_PUPPETS ) )
	{
		CreatePuppets( pScene );
	}
}

void CMovieDoc::DeleteGameElements()
{
	CDisableUndoScopeGuard guard;

	RemoveAllTempEnts();
	RemoveAllOldParticleSystems();
	RemoveAllParticleSystems();
	RemoveAllLights();
	RemoveAllPortals();
	RemoveAllGameEntityKeyValues();
	DestroyAllPuppets();
}

void CMovieDoc::UpdateRecordingVisibility()
{
	if ( IsRecordingGameOrNarration() )
		return;

	CDmeFilmClip *pFilmClip = GetCurrentShot();
	if ( pFilmClip )
	{
		Sim_ChangeClip( pFilmClip, true );
	}
}

MapLoadState_t CMovieDoc::GetMapLoadState()
{
	if ( IsLevelLoading() )
		return MLS_MAP_LOADING;

	const char *pActualMap = enginetools->GetCurrentMap();
	if ( ( !m_bInLevelInit && !enginetools->IsInGame() ) || !pActualMap || !*pActualMap )
		return MLS_NO_MAP_LOADED;

	const char *pDesiredMap = GetMapName();
	if ( pDesiredMap && *pDesiredMap )
	{
		char actualmapbase[ 256 ];
		Q_FileBase( pActualMap, actualmapbase, sizeof( actualmapbase ) );

		char desiredmapbase[ 256 ];
		Q_FileBase( pDesiredMap, desiredmapbase, sizeof( desiredmapbase ) );

		if ( V_strcmp( desiredmapbase, actualmapbase ) != 0 )
			return MLS_WRONG_MAP_LOADED;
	}
	return MLS_MAP_LOADED;
}

void CMovieDoc::UpdateWorldRenderingForMap( bool bMapLoaded )
{
	if ( bMapLoaded )
	{
		enginetools->Command( CFmtStr( "r_drawallrenderables 0; r_drawworld 1; r_skybox 1; r_drawdisp 1; r_drawstaticprops 1; r_drawdetailprops 1; r_drawropes 1; r_drawbeams 1\n" ) );
	}
	else
	{
		enginetools->Command( CFmtStr( "r_drawallrenderables 1; r_drawworld 0; r_skybox 0; r_drawdisp 0; r_drawstaticprops 0; r_drawdetailprops 0; r_drawropes 0; r_drawbeams 0\n" ) );
	}
	enginetools->Execute();
}

void CMovieDoc::Sim_ChangeClip( CDmeFilmClip *clip, bool bForcePuppetCreation /*= false*/, bool bForceConCommands /*= false*/ )
{
	if ( IsLevelLoading() )
		return;

	VPROF_BUDGET( "CMovieDoc::Sim_ChangeClip", VPROF_BUDGETGROUP_TOOLS );

	bool bClipChanged = clip != m_Simulation.m_pPrevious;

	if ( !bForcePuppetCreation && !bClipChanged )
		return;

	DeleteGameElements();

	// Clear out the current operators list to ensure that it is re-built. 
	RecomputeOperators();

	if ( !clip )
	{
		RunConCommands( clip, m_Simulation.m_pPrevious ); // resets m_pPrevious convars
		m_Simulation.m_pPrevious = NULL;
		return;
	}

	if ( m_LayoffState.m_bIsLayingOff && bClipChanged )
	{
		const char *pMovieMapName = m_hCurrentMovie->GetMapName();
		if ( !pMovieMapName || !*pMovieMapName )
		{
			const char *pNewMapName = clip->GetMapName();
			if ( pNewMapName && *pNewMapName )
			{
				char newmapbase[ 256 ];
				Q_FileBase( pNewMapName, newmapbase, sizeof( newmapbase ) );

				const char *pOldMapName = enginetools->GetCurrentMap();
				char oldmapbase[ 256 ];
				Q_FileBase( pOldMapName, oldmapbase, sizeof( oldmapbase ) );

				if ( V_strcmp( oldmapbase, newmapbase ) != 0 )
				{
					LoadLevel( newmapbase );
					return;
				}
			}
		}
	}

	const char *pDesiredMap = GetMapName();
	if ( pDesiredMap && *pDesiredMap )
	{
		UpdateWorldRenderingForMap( GetMapLoadState() == MLS_MAP_LOADED );
	}

	if ( bClipChanged || bForceConCommands )
	{
		RunConCommands( clip, m_Simulation.m_pPrevious );
	}

	m_Simulation.m_pPrevious = clip;

	m_hCurrentCamera = clip->GetCamera();

	if ( !bForcePuppetCreation && !enginetools->IsInGame() )
		return;

	UpdateGameElements( m_hCurrentMovie->GetScene() );
	UpdateGameElements( clip->GetScene() );

	if ( IsRecordingGameOrNarration() )
		return;

	if ( ShouldRebuildThumbnails() || ShouldRebuildThumbnail( clip ) )
	{
		RequestRebuildThumbnail( clip );
	}

	PrefetchClipSounds( m_hCurrentMovie );
	PrefetchClipSounds( clip );
}

struct ScopeHandler_t
{
	ScopeHandler_t( bool &b ) : m_bool( b ) { m_bool = true; }
	~ScopeHandler_t() { m_bool = false; }
private:
	ScopeHandler_t();
	ScopeHandler_t( const ScopeHandler_t& );
	ScopeHandler_t& operator=( const ScopeHandler_t& );
	bool &m_bool;
};

void CMovieDoc::LevelInit( const char *mapname )
{
	ScopeHandler_t scopeHandler( m_bInLevelInit );

	m_bWaitingForLevelLoad = false;

	OnDataChanged( "CMovieDoc::LevelInit", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );

	if ( m_hCurrentMovie.Get() == NULL )
		return;

	// Need to precache pre+post roll sounds before they are queued in OnRecordEntities
	enginetools->PrecacheSound( "tools/ifm/preroll.wav", true ); 
	enginetools->PrecacheSound( "tools/ifm/postroll.wav", true ); 

	if ( m_pShotRecordState )
	{
		enginetools->Execute(); // force execution of playdemo command from OnRecordDemo

		RunConCommands( m_hCurrentMovie );

		OnRecordEntities( mapname, m_pShotRecordState->m_sequenceName, m_pShotRecordState->m_shotName, m_pShotRecordState->m_nRecordFlags );
		delete m_pShotRecordState;
		m_pShotRecordState = NULL;
	}
	else
	{
		RunConCommands( m_hCurrentMovie );

		// force re-creation of puppets
		Sim_ChangeClip( GetCurrentShot(), true, true );

		const char *pDesiredMap = GetMapName();
		if ( pDesiredMap && *pDesiredMap )
		{
			UpdateWorldRenderingForMap( GetMapLoadState() == MLS_MAP_LOADED ); // may still be the wrong map...
		}
	}

	char newmapbase[ 256 ];
	Q_FileBase( mapname, newmapbase, sizeof ( newmapbase ) );

	// make sure all models + sounds are pre-cached - otherwise models not in the .bsp don't draw
	PrecacheModels( m_hCurrentMovie.Get() );
	PrecacheSounds( m_hCurrentMovie.Get() );

	UpdateEntityVisibility();

	ResolveRenderSettings();
	ResolveUISettings();

	if ( sfm_preloadmodels.GetBool() )
	{
		DevMsg( "ModelLoad:  preloading session .mdls\n" );
		float flStart = Plat_FloatTime();
		CUtlVector< CUtlString > vecModels;
		BuildModelList( vecModels ); 
		for ( int i = 0; i < vecModels.Count(); ++i )
		{
			char const *pModelName = vecModels[ i ].String();
			// Ignore brush models
			if ( pModelName && *pModelName && *pModelName != '*' )
			{
				//Msg( "using %s\n", pModelName );
				modelinfoclient->FindOrLoadModel( pModelName );
			}
		}
		float flEnd = Plat_FloatTime();
		DevMsg( "ModelLoad took %.3f msecs\n", 1000.0f * ( flEnd - flStart ) );
	}
}

void CMovieDoc::LevelShutdown()
{
	ScopeHandler_t scopeHandler( m_bInLevelShutdown );

	DeleteGameElements();
}


//-----------------------------------------------------------------------------
// Assigns a shot a name, if it doesn't have one
//-----------------------------------------------------------------------------
void CMovieDoc::AssignShotName( CDmeClip *pShot, CDmeTrack *pTrack )
{
	MakeElementNameUnique( pShot, pTrack->GetClips() );
}


//-----------------------------------------------------------------------------
// Add, remove movie clips
//-----------------------------------------------------------------------------
void CMovieDoc::AddMovieClip( CDmeTrack *pTrack, CDmeClip *pChildClip )
{
	if ( !pTrack || !pChildClip || pTrack->GetClipType() != pChildClip->GetClipType() )
		return;

	{
		CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Clip to Movie", "Add Clip to Movie" );

		// Make room for the clip
		if ( pChildClip->GetClipType() == DMECLIP_FILM )
		{
			pTrack->InsertSpaceInFilmTrack( pChildClip->GetStartTime(), pChildClip->GetEndTime() );

			if ( pTrack->FindNamedClip( pChildClip->GetName() ) )
			{
				AssignShotName( pChildClip, pTrack );
			}
		}

		pTrack->AddClip( pChildClip );

		if ( pChildClip->GetClipType() == DMECLIP_FILM )
		{
			FixupFilmClipOverlaps( pTrack );
		}
	}

	AddClipToSelection( SELECT_MOVIE, false, pChildClip );
}

bool CMovieDoc::RemoveMovieClip( CDmeClip *pParentClip, CDmeClip *pChildClip )
{
	if ( pParentClip && pChildClip )
	{
		CDmeTrack *pTrack = pParentClip->FindTrackForClip( pChildClip ); 
		return pTrack ? pTrack->RemoveClip( pChildClip ) : false;
	}
	return false;
}


//-----------------------------------------------------------------------------
// Removes a clip from a vector of clips 
//-----------------------------------------------------------------------------
static void RemoveClipFromList( CDmeClip *pClipToRemove, CUtlVector< CDmeClip * >& clips )
{
	int c = clips.Count();
	for ( int i = c; --i >= 0; )
	{
		if ( clips[ i ] == pClipToRemove )
		{
			// NOTE: Order preservation is important here
			clips.Remove( i );
		}
	}
}


//-----------------------------------------------------------------------------
// Adds film clips to the movie
//-----------------------------------------------------------------------------
void CMovieDoc::AddFilmClipsToMovie( CDmeClip *pParentClip, CUtlVector< CDmeClip * >& subClips, DmeTime_t time, bool bMaintainGaps )
{
	if ( !pParentClip || !pParentClip->IsSubClipTypeAllowed( DMECLIP_FILM ) )
		return;

	RemoveClipFromList( pParentClip, subClips );

	int c = subClips.Count();
	if ( !c )
		return;

	// Determine where to add the shots
	CDmeTrack *pTrack = pParentClip->GetFilmTrack(); 
	if ( !pTrack )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Clip(s) to Movie" );

	// Assign starting times and names for all clips
	DmeTime_t startTime = time;
	for ( int i = 0; i < c; ++i )
	{
		CDmeClip *pSubClip = subClips[ i ];
		if ( !pSubClip )
			continue;

		Assert( pSubClip->GetClipType() == DMECLIP_FILM );
		pSubClip->SetStartTime( time );
		time += pSubClip->GetDuration();

		if ( pTrack->FindNamedClip( pSubClip->GetName() ) )
		{
			AssignShotName( pSubClip, pTrack );
		}
	}

	if ( pTrack )
	{
		if ( !bMaintainGaps )
		{
			pTrack->InsertSpaceInFilmTrack( startTime, time );
		}
		else
		{
			pTrack->ShiftAllClipsAfter( startTime, time - startTime, false ); 
		}
	}

	for ( int i = 0; i < c; ++i )
	{
		pTrack->AddClip( subClips[i] );
	}

	FixupFilmClipOverlaps( pTrack );

	guard.Release();

	// Select new clip
	AddClipsToSelection( SELECT_MOVIE, false, subClips );
}


//-----------------------------------------------------------------------------
// Remove clips from a movie
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveClipFromMovie( CDmeClip *pClip, CDmeClip *pSubClip, bool bShiftSubsequentItemsLeft /*=true*/ )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Clip" );

	DmeTime_t startTime = pSubClip->GetStartTime();
	DmeTime_t duration = pSubClip->GetDuration();

	RemoveClipFromSelection( SELECT_MOVIE, pSubClip );

	if ( CComicBookController *pComicBookController = CComicBookController::SharedController() )
	{
		pComicBookController->OnMovieMakerShotGotRemoved( pSubClip );
	}

	if ( RemoveMovieClip( pClip, pSubClip ) )
	{
		if ( ( pSubClip->GetClipType() == DMECLIP_FILM ) && bShiftSubsequentItemsLeft )
		{
			CDmeTrack *pTrack = pClip->GetFilmTrack();
			if ( pTrack )
			{
				pTrack->ShiftAllClipsAfter( startTime, -duration );
			}
		}
	}
}

void CMovieDoc::RemoveClipsFromMovie( CDmeClip *pClip, CUtlVector< CDmeClip * >& subClips, bool bShiftSubsequentItemsLeft /*= true*/ )
{
	CAppNotifyScopeGuard notify( "CMovieDoc::RemoveClipsFromMovie", NOTIFY_SETDIRTYFLAG );

	bool bHasFilmClip = false;

	int c = subClips.Count();
	for ( int i = c; --i >= 0; )
	{
		CDmeClip *pSubClip = subClips[ i ];
		RemoveClipFromMovie( pClip, pSubClip, bShiftSubsequentItemsLeft );
		if ( pSubClip->GetClipType() == DMECLIP_FILM )
		{
			bHasFilmClip = true;
		}
	}

	if ( bHasFilmClip )
	{
		CDmeTrack *pTrack = pClip->GetFilmTrack( );
		if ( pTrack )
		{
			CUndoScopeGuard guard( "Overlap Fixup" );
			FixupFilmClipOverlaps( pTrack );
		}
	}
}


//-----------------------------------------------------------------------------
// Removes clips from the film track
//-----------------------------------------------------------------------------
void CMovieDoc::RemoveClipsFromFilmTrack( CDmeTrack *pFilmTrack, CUtlVector< CDmeClip * >& subClips )
{
	if ( !pFilmTrack->IsFilmTrack() )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Remove Clips" );
 	CDisableSelectionChangedScopeGuard selchanged( this );

	int c = subClips.Count();
	for ( int i = c; --i >= 0; )
	{
		CDmeClip *pSubClip = subClips[i];
		DmeTime_t startTime = pSubClip->GetStartTime();
		DmeTime_t duration = pSubClip->GetDuration();

		RemoveClipFromSelection( SELECT_MOVIE, pSubClip );

		if ( pFilmTrack->RemoveClip( pSubClip ) )
		{
			pFilmTrack->ShiftAllClipsAfter( startTime, -duration );
		}
	}

	FixupFilmClipOverlaps( pFilmTrack );
}


//-----------------------------------------------------------------------------
// Inserts a slug into a film track
//-----------------------------------------------------------------------------
void CMovieDoc::InsertSlug( CDmeTrack *pFilmTrack, DmeTime_t startTime, DmeTime_t endTime )
{
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Replace Gap With Slug" );
	CDmeFilmClip *pSlugClip = CreateSlugClip( "slug", startTime, endTime, GetFileId() );
	AddMovieClip( pFilmTrack, pSlugClip );
}
void CMovieDoc::FixupFilmClipOverlaps( CDmeTrack *pFilmTrack )
{
	pFilmTrack->FixOverlaps();

	CDmeTrackGroup *pTrackGroup = GetParentTrackGroup( pFilmTrack );
	Assert( pTrackGroup );
	if ( !pTrackGroup )
		return;

	CDmeClip *pParentClip = pTrackGroup->GetOwnerClip();
	Assert( pParentClip );
	if ( !pParentClip )
		return;

	DmeClipStack_t clipStack;
	pParentClip->BuildClipStack( &clipStack, GetCurrentMovie() );

	CDmeClip *pLastClip = NULL;

	int nClips = pFilmTrack->GetClipCount();
	for ( int i = 0; i < nClips; ++i )
	{
		CDmeClip *pClip = pFilmTrack->GetClip( i );
		Assert( pClip );
		if ( !pClip )
			continue;

		DmeTime_t tStartLocal = pClip->GetStartTime();
		DmeTime_t tFrameLocal = SnapTimeToFrame( clipStack, tStartLocal );
		if ( tFrameLocal != tStartLocal && abs( tFrameLocal - tStartLocal ) <= DMETIME_MINDELTA )
		{
			DmeTime_t tEndLocal = pClip->GetEndTime();
			pClip->SetStartTime( tFrameLocal );
			pClip->SetDuration( tEndLocal - tFrameLocal );
			if ( pLastClip )
			{
				DmeTime_t tEndLastClip = pLastClip->GetEndTime();
				// Only fixup if there wasn't a gap!!!
				if ( tEndLastClip == tStartLocal )
				{
					pLastClip->SetDuration( tFrameLocal - pLastClip->GetStartTime() );
				}
			}
		}

		pLastClip = pClip;
	}

	if ( pLastClip )
	{
		DmeTime_t tEndLocal = pLastClip->GetEndTime();
		DmeTime_t tFrameLocal = SnapTimeToFrame( clipStack, tEndLocal );
		if ( tEndLocal != tFrameLocal && abs( tFrameLocal - tEndLocal ) <= DMETIME_MINDELTA)
		{
			pLastClip->SetDuration( tFrameLocal - pLastClip->GetStartTime() );
		}
	}
}

void CMovieDoc::SetShouldRebuildThumbnails( bool state )
{
	CToolViewportPage *vp = g_pMovieMaker->GetViewport();
	if ( vp == NULL )
		return;

	vp->SetShouldRebuildThumbnails( state );
}

CDmElement *CMovieDoc::GetRootObject()
{
	return m_Session.Root();
}

CDmeFilmClip *CMovieDoc::GetCurrentMovie()
{
	return m_hCurrentMovie.Get();
}

void CMovieDoc::SetCurrentMovie( CDmeFilmClip *pNewMovie, bool bChangeMap /*= false*/ )
{
	// Not undoable
	CAppDisableUndoScopeGuard guard( "CMovieDoc::SetCurrentMovie", 0 );

	CDmeFilmClip *pPreviousClip = GetCurrentMovie();
	DmeTime_t timePreviousClip = GetTime();

	if ( bChangeMap )
	{
		const char *pMapName = pNewMovie->GetMapName();
		if ( !pMapName || !*pMapName )
		{
			if ( CDmeFilmClip *pNewShot = CastElement< CDmeFilmClip >( FindFilmClipAtTime( pNewMovie, timePreviousClip ) ) )
			{
				pMapName = pNewShot->GetMapName();
			}
		}

		char desiredMap[ MAX_PATH ];
		GetRecordingMap( pMapName, desiredMap, sizeof( desiredMap ) );

		char currentMap[ 256 ];
		V_FileBase( enginetools->GetCurrentMap(), currentMap, sizeof ( currentMap ) );
		if ( V_strcmp( desiredMap, currentMap ) != 0 )
		{
			InputMessageBox *pMessageBox = new InputMessageBox( g_pMovieMaker, "Auto-load map", "Auto-load map from new movie?" );
			pMessageBox->DoModal( new KeyValues( "load map", "mapname", desiredMap ) );
		}
	}

	m_hCurrentMovie = pNewMovie;
	m_hClipStack.RemoveAll();
	m_hClipStack.AddClipToTail( m_hCurrentMovie );
	m_Session.Root()->SetValue( "activeClip", pNewMovie );
	RunConCommands( m_hCurrentMovie );

	ClearSelection( SELECT_MOVIE );

	OnFirstFrame();

	g_pMovieMaker->GetTimelinePage()->OnNewClip();
	g_pMovieMaker->GetStoryboardPage()->OnNewClip();

	// Restore the frame from the previous clip
	if ( pPreviousClip )
		JumpToTime( timePreviousClip );
}

CDmeTrack* CMovieDoc::GetCurrentFilmTrack()
{
	CDmeFilmClip *pMovie = GetCurrentMovie();
	if ( !pMovie )
		return NULL;

	return pMovie->GetFilmTrack();
}

CDmeTrackGroup* CMovieDoc::GetCurrentFilmTrackGroup()
{
	CDmeFilmClip *pMovie = GetCurrentMovie();
	if ( !pMovie )
		return NULL;

	return pMovie->GetFilmTrackGroup();
}

void CMovieDoc::PushCurrentClip( CDmeClip *pClip )
{
	ClearSelection( SELECT_MOVIE );

	m_hClipStack.AddClipToTail( pClip );

	OnDataChanged( "CMovieDoc::PushCurrentClip", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
}

void CMovieDoc::PopCurrentClip( bool bNeedOnDataChanged )
{
	if ( m_hClipStack.GetClipCount() < 1 )
	{
		Assert( 0 );
		return;
	}

	ClearSelection( SELECT_MOVIE );

	m_hClipStack.RemoveClip( m_hClipStack.GetClipCount() - 1 );

	if ( bNeedOnDataChanged )
	{
		OnDataChanged( "CMovieDoc::PopCurrentClip", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
	}
}

CDmeClip *CMovieDoc::GetCurrentClip()
{
	if ( m_hClipStack.GetClipCount() <= 0 )
		return NULL;
	return m_hClipStack.GetClip( m_hClipStack.GetClipCount()-1 );
}

int CMovieDoc::GetClipStackDepth()
{
	return m_hClipStack.GetClipCount();
}

bool CMovieDoc::ShouldRebuildThumbnails() const
{
	CToolViewportPage *vp = g_pMovieMaker->GetViewport();
	if ( vp == NULL )
		return false;

	return vp->ShouldRebuildThumbnails();
}

void CMovieDoc::RequestRebuildThumbnail( CDmeFilmClip *clip )
{
	if ( m_ThumbnailRebuild.m_bActive )
		return;

	input()->GetCursorPos( m_ThumbnailRebuild.m_nCursorPos[ 0 ], m_ThumbnailRebuild.m_nCursorPos[ 1 ] );
	m_ThumbnailRebuild.m_bActive = true;
	m_ThumbnailRebuild.m_bFullscreen = g_pMovieMaker->IsFullscreen( );
	m_ThumbnailRebuild.m_bGameInputEnabled = g_pMovieMaker->IsGameInputEnabled( );
	m_ThumbnailRebuild.m_hClip = clip;
	m_ThumbnailRebuild.m_nFrameCount = enginetools->HostFrameCount();
	g_pMovieMaker->SetMode( false, true );
}

void CMovieDoc::PerformRebuildThumbnail()
{
	if ( !enginetools->IsInGame() )
		return;

	if ( !m_ThumbnailRebuild.m_bActive )
		return;

	// Still waiting for frame to change
	if ( m_ThumbnailRebuild.m_nFrameCount == enginetools->HostFrameCount() )
		return;

	m_ThumbnailRebuild.m_nFrameCount = enginetools->HostFrameCount();

	// First time through, take snapshot and NULL out m_hclip
	// Second time through, revert UI state and mark inactive
	// Therefore, it take a couple of frames to get the snapshot
	CDmeFilmClip *clip = m_ThumbnailRebuild.m_hClip;
	if ( !clip )
	{
		g_pMovieMaker->SetMode( m_ThumbnailRebuild.m_bGameInputEnabled, m_ThumbnailRebuild.m_bFullscreen );
		m_ThumbnailRebuild.m_bActive = false;

		// Restore cursor
		input()->SetCursorPos( m_ThumbnailRebuild.m_nCursorPos[ 0 ], m_ThumbnailRebuild.m_nCursorPos[ 1 ] );
		return;
	}

	// Take the SS
	char tgafilename[ 64 ];
	GetThumbnailFileForClip( clip, tgafilename, sizeof( tgafilename ) );
	
	g_pFullFileSystem->CreateDirHierarchy( "dmeclips/", "MOD" );

	// Write the SS
	enginetools->TakeTGAScreenShot( tgafilename, CLIP_BITMAP_W, CLIP_BITMAP_H );

	int infoSlot = FindOrAddClipThumbnailInfo( clip );
	if ( infoSlot != m_ThumbNailInfo.InvalidIndex() )
	{
		ThumbnailInfo_t *info = &m_ThumbNailInfo[ infoSlot ];
		Assert( info );
		info->bitmapChecked = true;
		info->validBitmap = true;
		info->forceRebuild = false;
	}

	m_ThumbnailRebuild.m_hClip = NULL;

	OnDataChanged( "CMovieDoc::PerformRebuildThumbnail", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
}

bool CMovieDoc::GetThumbnailFileForClip( CDmeFilmClip *clip, char *buf, size_t buflen )
{
	Assert( buf );
	if ( !clip )
	{
		buf[ 0 ] = 0;
		return false;
	}

	char idstring[ 64 ];
	UniqueIdToString( clip->GetId(), idstring, sizeof( idstring ) );

	Q_snprintf( buf, buflen, "dmeclips/%s.tga", idstring );
	return true;
}

void CMovieDoc::LayoffMovie( bool bIgnoreFileExistsCheck /*= false*/ )
{
	LayoffMovie( m_LayoffInfo, bIgnoreFileExistsCheck );
}

void CMovieDoc::LayoffMovie( const LayoffInfo_t &info, bool bIgnoreFileExistsCheck /*= false*/ )
{
	if ( !m_hCurrentMovie.Get() )
		return;

	DmeTime_t duration = m_hCurrentMovie->GetDuration();
	if ( duration == DmeTime_t( 0 ) )
		return;

	// If we're not laying off a poster, skip any zero or negative-time layoffs...
	if ( ( info.m_startTime >= info.m_endTime ) && !info.m_bPoster )
		return;
/*
	if ( m_hLayoffProgressDialog.Get() )
	{
		m_hLayoffProgressDialog->DoModal();
	}
	else
	{
		m_hLayoffProgressDialog = new CMovieLayoffProgress( g_pMovieMaker, "MovieRecordProgress", this );
	}
*/
	m_LayoffInfo = info;

	char filenamebase[MAX_PATH];
	Q_StripExtension( GetSessionMovieFilename(), filenamebase, sizeof( filenamebase ) );
	SetSessionMovieFilename( filenamebase );

	m_LayoffState.InitJournalFilename( filenamebase );

	if ( !bIgnoreFileExistsCheck )
	{
		bool bFileExists = false;

		VideoFileType_t videoTarget = GetSessionMovieVideoTarget();
		AudioFileType_t audioTarget = GetSessionMovieAudioTarget();

		if ( videoTarget == VIDEO_FILE_TYPE_AVI || audioTarget == AUDIO_FILE_TYPE_AVI || audioTarget == AUDIO_FILE_TYPE_WAV )
		{
			if ( audioTarget == AUDIO_FILE_TYPE_WAV )
			{
				char wavFilename[ MAX_PATH ];
				V_snprintf( wavFilename, sizeof( wavFilename ), "%s.wav", filenamebase );
				bFileExists = g_pFileSystem->FileExists( wavFilename );
			}

			if ( !bFileExists && ( videoTarget == VIDEO_FILE_TYPE_AVI || audioTarget == AUDIO_FILE_TYPE_AVI ) )
			{
				char aviFilename[ MAX_PATH ];
				V_snprintf( aviFilename, sizeof( aviFilename ), "%s.avi", filenamebase );
				bFileExists = g_pFileSystem->FileExists( aviFilename );
			}
		}

		if ( !bFileExists && ( videoTarget == VIDEO_FILE_TYPE_TGA || videoTarget == VIDEO_FILE_TYPE_PFM ) )
		{
			DmeFramerate_t framerate = GetFrameRate();
			int nStartFrame = info.m_startTime.CurrentFrame( framerate );
			int nEndFrame = info.m_endTime.CurrentFrame( framerate );
			for ( int i = nStartFrame; !bFileExists && i <= nEndFrame; ++i )
			{
				if ( videoTarget == VIDEO_FILE_TYPE_TGA )
				{
					char filename[ MAX_PATH ];
					GenerateLayoffImageFilename( filenamebase, filename, sizeof( filename ), i, "tga" );
					bFileExists = g_pFileSystem->FileExists( filename );
				}
				else if ( videoTarget == VIDEO_FILE_TYPE_PFM )
				{
					char filename[ MAX_PATH ];
					GenerateLayoffImageFilename( filenamebase, filename, sizeof( filename ), i, "pfm" );
					bFileExists = g_pFileSystem->FileExists( filename );
				}
			}
		}

		if ( bFileExists )
		{
			vgui::MessageBox *pDialog = new vgui::MessageBox( "File Exists", "This will overwrite an existing layoff. Continue?", g_pMovieMaker );
			pDialog->SetCommand( new KeyValues( "LayoffMovie" ) );
			pDialog->SetCancelButtonVisible( true );
			pDialog->AddActionSignalTarget( g_pMovieMaker );
			pDialog->DoModal();
			return;
		}
	}

	Warning( "Recordmovie (%.2f) %s\n", GetFrameRate().GetFramesPerSecond(), filenamebase );

	m_Simulation.m_flTimeScale = 1.0f;
	SetGameInputEnabled( false );

	if ( info.m_startTime == info.m_endTime )
	{
		m_bIsRenderingPoster = true;
		m_PosterTime = info.m_endTime;

		DmeTime_t start, end, preRollTime;
		GetPlayTimeRange( start, end );

		preRollTime = info.m_endTime - CLIP_PREROLL_TIME;
		preRollTime.Clamp( start, end );
		JumpToTime( preRollTime, false, true );
		Unpause();
	}
	else
	{
		m_LayoffState.m_bIsLayingOff = true;

		Sim_ChangeClip( NULL ); // forces the JumpToTime to rebuild puppets/particles/etc. and load the correct map

		JumpToTime( info.m_startTime, false, true );
	}

	char cmd[ 256 ];
	if ( GetSessionMovieClearDecals() )
	{
		Q_snprintf( cmd, sizeof( cmd ), "r_cleardecals\n" );
		enginetools->Command( cmd );
	}

//	Q_snprintf( cmd, sizeof( cmd ), "disconnect; hideconsole; map %s\n", mapname );
	Q_snprintf( cmd, sizeof( cmd ), "hideconsole\n" );
	enginetools->Command( cmd );
	enginetools->Execute( );

	UpdateEntityVisibility();
	m_LayoffState.m_bHitFirstLayoffFrame = false;
	m_LayoffState.m_nNumberOfFramesLayedOff = 0;
	m_LayoffState.m_nCurrentLayoffFrame = info.m_startTime.CurrentFrame( GetFrameRate() );
	SetPlayWrapMode( PLAY_ONCE );

	// Allocate a temp buffer for movie frames to go into
	VideoFileType_t videoTarget = GetSessionMovieVideoTarget();
	int nPixels = GetSessionMovieWidth() * GetSessionMovieHeight();
	if ( videoTarget == VIDEO_FILE_TYPE_PFM )
	{
		m_LayoffState.m_pLayoffBuf = ( uint8* )new PixRGBAF[ nPixels ];
	}
	else
	{
		m_LayoffState.m_pLayoffBuf = ( uint8* )new BGR888_t[ nPixels ];
	}
}

bool CMovieDoc::IsLayingOffMovie() const
{
	return m_LayoffState.m_bIsLayingOff;
}


//-----------------------------------------------------------------------------
// Creates trackgroups for recording into
//-----------------------------------------------------------------------------
void CMovieDoc::CreateRecordingTrackgroups( CDmeFilmClip *pFilmClip, const char *pTrackGroupName )
{
	m_hRecordingTrackGroup = pFilmClip->FindOrAddTrackGroup( pTrackGroupName );
	m_hRecordingTrackGroup->SetMinimized( true );
}


//-----------------------------------------------------------------------------
// Gets at special tracks/trackgroups when doing recording
//-----------------------------------------------------------------------------
CDmeTrackGroup *CMovieDoc::GetRecordingTrackGroup( DmeClipType_t clipType )
{
	switch ( clipType )
	{
	case DMECLIP_FILM:
		return m_hRecordingClip->GetFilmTrackGroup( );

	case DMECLIP_SOUND:
	case DMECLIP_FX:
	case DMECLIP_CHANNEL:
		return m_hRecordingTrackGroup;

	default:
		return NULL;
	}
}

//-----------------------------------------------------------------------------
// Is a recording about to begin
//-----------------------------------------------------------------------------
bool CMovieDoc::IsPreparingToRecord() const
{
	return ( m_pShotRecordState != NULL );
}

bool CMovieDoc::IsRecordingGame() const
{
	return m_entityRecordFlags != RECORD_NONE || IsRecordingCamera() || IsRecordingSounds();
}

bool CMovieDoc::IsRecordingWorld() const
{
	return m_entityRecordFlags != RECORD_NONE;
}

bool CMovieDoc::IsRecordingSounds() const
{
	return m_soundRecordMode == RM_RECORDING_GAME;
}

bool CMovieDoc::IsRecordingCamera() const
{
	return m_cameraPosRecordMode == RM_RECORDING_GAME ||
		m_cameraRotRecordMode == RM_RECORDING_GAME ||
		m_cameraFovRecordMode == RM_RECORDING_GAME;
}

bool CMovieDoc::IsRecordingNarration() const
{
	return m_narrationRecordMode == RM_RECORDING_GAME;
}

bool CMovieDoc::IsRecordingGameOrNarration() const
{
	return IsRecordingGame() || IsRecordingNarration();
}

bool CMovieDoc::IsNewMovie()
{
	return m_bNewMovie;
}

bool CMovieDoc::IsValid() const
{
	return m_bValid;
}

void CMovieDoc::SetDocumentFilename( const char *pFullPath )
{
	Assert( pFullPath && Q_IsAbsolutePath( pFullPath ) );

	g_pDataModel->SetFileName( GetFileId(), pFullPath );

	// Assume it's not a new movie any more
	SetDirty( true );
	m_bNewMovie = false;
}

void CMovieDoc::OnFinishedRecordDemoUsingFilmMaker()
{
	Assert( IsRecordingGame() || IsRecordingGameOrNarration() );
	if ( !IsRecordingGame() && !IsRecordingGameOrNarration() )
		return;

	Assert( m_hCurrentMovie.Get() );
	if ( m_hCurrentCamera.Get() == NULL )
	{
		if ( m_hRecordingClip.Get() )
		{
			m_hCurrentCamera = m_hRecordingClip->GetCamera();
		}
	}

	// Disable all recording
	clienttools->EnableRecordingMode( false );

	// This is not undoable.
	// NOTE: Creating this actually ends up forcing a puppet to be created, which is not what we want for basic demo recording, via
	// some big callstack: CDisableUndoScopeGuar::~CDisableUndoScopeGuard() -> CChangeUndoScopeGuard::~CChangeUndoScopeGuard() ->
	// CChangeUndoScopeguard::Release() -> CDataModel::PopNotificationScope() -> CUndoManager::PopNotificationScope() ->
	// CIFMTool::NotifyDataChanged() -> CMovieDoc::OnDataChanged -> CMovieDoc::Sim_ChangeClip() -> CMovieDoc::UpdateGameElements() ->
	// CMovieDoc->CreatePuppets() !
	CAppDisableUndoScopeGuard guard( "CMovieDoc::OnFinishedRecordEntities", NOTIFY_SETDIRTYFLAG );

	// Turns off status sounds
	StopRecordingStatusSounds();

	// these must be set before PrepareToPlayChannels,
	// since stopping sounds causes more record messages to be sent
	m_entityRecordFlags = RECORD_NONE;
	m_soundRecordMode = RM_PLAYING_CLIP;
	m_cameraPosRecordMode = RM_PLAYING_CLIP;
	m_cameraRotRecordMode = RM_PLAYING_CLIP;
	m_cameraFovRecordMode = RM_PLAYING_CLIP;

//	PrepareToPlayChannels();
	m_hRecordingClip->RemoveAllInputs();

//	SetGameInputEnabled( false );

	Pause();

	m_Simulation.m_playbackTime = m_hRecordingClip ? m_hCurrentMovie->FromChildMediaTime( m_hRecordingClip->GetStartTime() ) : m_recordStartTime;
	m_recordStartTime = DmeTime_t( 0 );
	m_bRecordingIntoClip = false;

	m_bViewPlayerCam = false; // stop overriding the camera with the player's view

//	Sim_ChangeClip( m_hRecordingClip, true ); // make sure puppets get created
	Sim_ChangeClip( m_hRecordingClip, false ); // make sure puppets DO NOT get created

	if ( m_hRecordingTrackGroup.Get() )
	{
		m_hRecordingTrackGroup->RemoveEmptyTracks();
		m_hRecordingTrackGroup->SortTracksByType();
		if ( m_hRecordingTrackGroup->GetTrackCount() == 0 )
		{
			m_hRecordingClip->RemoveTrackGroup( m_hRecordingTrackGroup );
		}
	}

	m_hRecordingClip = NULL;
	m_hRecordingTrackGroup = NULL;
	m_hRecordingScene = NULL;

	if ( m_gameFOV != 0 )
	{
		EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
		servertools->SetPlayerFOV( m_gameFOV, ( IClientEntity* )pPlayer );
		m_gameFOV = 0;
	}
}

void CMovieDoc::OnFinishedRecordEntities()
{
	Assert( IsRecordingGame() || IsRecordingGameOrNarration() );
	if ( !IsRecordingGame() && !IsRecordingGameOrNarration() )
		return;

	Assert( m_hCurrentMovie.Get() );

	bool bWasRecordingGame = IsRecordingGame();
	if ( !bWasRecordingGame )
	{
		OnFinishNarration();
		return;
	}

	if ( m_hCurrentCamera.Get() == NULL )
	{
		if ( m_hRecordingClip.Get() )
		{
			m_hCurrentCamera = m_hRecordingClip->GetCamera();
		}
	}

	// Disable all recording
	clienttools->EnableRecordingMode( false );

	// This is not undoable
	CAppDisableUndoScopeGuard guard( "CMovieDoc::OnFinishedRecordEntities", NOTIFY_SETDIRTYFLAG );

	// Turns off status sounds
	StopRecordingStatusSounds();

	// these must be set before PrepareToPlayChannels,
	// since stopping sounds causes more record messages to be sent
	m_entityRecordFlags = RECORD_NONE;
	m_soundRecordMode = RM_PLAYING_CLIP;
	m_cameraPosRecordMode = RM_PLAYING_CLIP;
	m_cameraRotRecordMode = RM_PLAYING_CLIP;
	m_cameraFovRecordMode = RM_PLAYING_CLIP;

	MarkEntitiesForRecording( RECORD_NONE );

	PrepareToPlayChannels();
	m_hRecordingClip->RemoveAllInputs();

	SetGameInputEnabled( false );

	if ( IsRecordingNarration() )
	{
		CDisableNotifyScopeGuard guard;
		OnFinishNarration();	
	}

	Pause();

	m_Simulation.m_playbackTime = m_hRecordingClip ? m_hCurrentMovie->FromChildMediaTime( m_hRecordingClip->GetStartTime() ) : m_recordStartTime;
	m_recordStartTime = DmeTime_t( 0 );
	m_bRecordingIntoClip = false;

	m_bViewPlayerCam = false; // stop overriding the camera with the player's view

	Sim_ChangeClip( m_hRecordingClip, true ); // make sure puppets get created

	if ( m_hRecordingTrackGroup.Get() )
	{
		m_hRecordingTrackGroup->RemoveEmptyTracks();
		m_hRecordingTrackGroup->SortTracksByType();
		if ( m_hRecordingTrackGroup->GetTrackCount() == 0 )
		{
			m_hRecordingClip->RemoveTrackGroup( m_hRecordingTrackGroup );
		}
	}

	m_hRecordingClip = NULL;
	m_hRecordingTrackGroup = NULL;
	m_hRecordingScene = NULL;

	if ( m_gameFOV != 0 )
	{
		EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
		servertools->SetPlayerFOV( m_gameFOV, ( IClientEntity* )pPlayer );
		m_gameFOV = 0;
	}
}

void CMovieDoc::PresentMovie( bool bFromBeginning )
{
	if ( bFromBeginning )
	{
		m_Simulation.m_playbackTime = DmeTime_t( 0 );
	}
	Unpause();
	g_pMovieMaker->SetMode( false, true );
}

static int FindNarrationIndex()
{
	char fn[ MAX_PATH ];
	for ( int i = 1; i < 1000; ++i )
	{
		Q_snprintf( fn, sizeof( fn ), "sound/%s/narration%04i.wav", IFM_SCRATCH_SOUND_DIRECTORY, i );
		if ( !g_pFileSystem->FileExists( fn, "MOD" ) )
			return i;
	}
	return -2;
}

void CMovieDoc::OnRecordNarration( CDmeTrack *pTrack, DmeTime_t recordStartTime, DmeTime_t postRecordResetTime )
{
	if ( !pTrack )
		return;
 
	if ( m_nNarrationFileIndex == -1 )
	{
		char pScratchDir[MAX_PATH];
		Q_snprintf( pScratchDir, sizeof( pScratchDir ), "sound/%s", IFM_SCRATCH_SOUND_DIRECTORY );
		g_pFileSystem->CreateDirHierarchy( pScratchDir, "MOD" );
		m_nNarrationFileIndex = FindNarrationIndex();
	}
	if ( m_nNarrationFileIndex == -2 )
	{
		Warning( "Unable to find a free narration file name in sound/%s/ folder!!!\n", IFM_SCRATCH_SOUND_DIRECTORY );
		return;
	}

	char fn[ MAX_PATH ];
	char fnrelative[ MAX_PATH ];
	Q_snprintf( fnrelative, sizeof( fnrelative ), "%s/narration%04i.wav", IFM_SCRATCH_SOUND_DIRECTORY, m_nNarrationFileIndex );
	Q_snprintf( fn, sizeof( fn ), "sound/%s", fnrelative );
	++m_nNarrationFileIndex;
	
	m_CurrentNarrationFile = fnrelative;
	m_narrationRecordMode = RM_RECORDING_GAME;
	m_narrationStartTime = recordStartTime;
	m_PostNarrationResetTime = postRecordResetTime;
	m_hRecordingNarrationTrack = pTrack;

	enginetools->StartRecordingVoiceToFile( fn, "MOD" );

	Warning( "Starting narration into %s\n", m_CurrentNarrationFile.String() );
}

void CMovieDoc::OnFinishNarration()
{
	if ( m_narrationRecordMode == RM_PLAYING_GAME )
		return;

	CAppDisableUndoScopeGuard guard( "CMovieDoc::OnFinishNarration", NOTIFY_SETDIRTYFLAG );

	enginetools->StopRecordingVoiceToFile();

	Warning( "Finished narration into %s\n", m_CurrentNarrationFile.String() );

	m_narrationRecordMode = RM_PLAYING_GAME;

	// Now assign the sound to the current sequence in the "narration" track
	// FIXME: We should be using GetRecordingTrackGroup, but I'm not sure GetCurrentMovie() == m_hRecordingClip
	// This assertion here will tell me if they are always the same
	CreateGameSoundAtTime( m_hRecordingNarrationTrack, m_CurrentNarrationFile.String(), false, m_narrationStartTime );
	m_CurrentNarrationFile = UTL_INVAL_SYMBOL;
	m_hRecordingNarrationTrack = NULL;
	m_Simulation.m_playbackTime = m_PostNarrationResetTime;

	Pause();
}

void CMovieDoc::QueueShotRecording( const char *pSequenceName, const char *pShotName, RecordingOptionsFlags_t nRecordFlags )
{
	m_pShotRecordState = new ShotRecordState_t;
	Q_strncpy( m_pShotRecordState->m_sequenceName, pSequenceName, sizeof( m_pShotRecordState->m_sequenceName ) );
	Q_strncpy( m_pShotRecordState->m_shotName, pShotName, sizeof( m_pShotRecordState->m_shotName ) );
	m_pShotRecordState->m_nRecordFlags = nRecordFlags;
}

void CMovieDoc::OnRecordDemo( const char *pDemoName, const char *pSequenceName, const char *pShotName, RecordingOptionsFlags_t nRecordFlags )
{
	char cmd[ 256 ];
	Q_snprintf( cmd, sizeof( cmd ), "playdemo %s\n", pDemoName );
	enginetools->Command( cmd );
	QueueShotRecording( pSequenceName, pShotName, nRecordFlags );
}

void CMovieDoc::TeleportPlayerToCamera()
{
	EntitySearchResult pPlayer = clienttools->GetLocalPlayer();

	Vector org;
	QAngle ang;
	float fov;
	if ( GetCameraState( org, ang, fov ) )
	{
		servertools->SnapPlayerToPosition( org, ang, ( IClientEntity* )pPlayer );
		if ( m_bTeleportSetsFOV )
		{
			servertools->SetPlayerFOV( fov, ( IClientEntity* )pPlayer );
		}
	}
}

void CMovieDoc::ResetPlayerRollAndFOV()
{
	EntitySearchResult pPlayer = clienttools->GetLocalPlayer();

	Vector org;
	QAngle ang;
	if ( servertools->GetPlayerPosition( org, ang, ( IClientEntity* )pPlayer ) )
	{
		ang.z = 0.0f; // roll
		servertools->SnapPlayerToPosition( org, ang, ( IClientEntity* )pPlayer );
		servertools->SetPlayerFOV( 90, ( IClientEntity* )pPlayer );
	}
}

bool CMovieDoc::IsThirdPersonCamera() const
{
	bool bRecordingFromThirdPersonCamera = !m_bViewPlayerCam && GetCurrentCameraOrLight() != NULL && IsRecordingGame() && !IsRecordingCamera();
	return !ShouldUsePlayerCamera() || bRecordingFromThirdPersonCamera;
}


//-----------------------------------------------------------------------------
// Returns the map to record with
//-----------------------------------------------------------------------------
void CMovieDoc::GetRecordingMap( const char *pSpecifiedMapName, char *pMapName, int nMapNameLen )
{
	char currentMap[ 256 ];
	Q_FileBase( enginetools->GetCurrentMap(), currentMap, sizeof ( currentMap ) );

	if ( pSpecifiedMapName == NULL || pSpecifiedMapName[ 0 ] == '\0' )
	{
		pSpecifiedMapName = GetMapName();
		if ( pSpecifiedMapName == NULL || pSpecifiedMapName[ 0 ] == '\0' )
		{
			pSpecifiedMapName = currentMap;
		}
	}

	Q_FileBase( pSpecifiedMapName, pMapName, nMapNameLen );
}


//-----------------------------------------------------------------------------
// Called when it's time to start recording
//-----------------------------------------------------------------------------
void CMovieDoc::FindOrCreateRecordingMovie( const char *pSequenceName )
{
	bool bReuseSequence = pSequenceName && Q_strcmp( pSequenceName, m_hCurrentMovie->GetName() ) == 0;
	if ( !bReuseSequence )
	{
		CDmeFilmClip *pMovie = AddFilmClipToClipBin( DmeClipParams_t( pSequenceName && pSequenceName[ 0 ] ? pSequenceName : "sequence", DmeTime_t( 0 ), DmeTime_t( 0 ) ) );
		Assert( pMovie != NULL );
		SetCurrentMovie( pMovie );
	}
}


//-----------------------------------------------------------------------------
// Makes the player FOV match the camera FOV, returns player's prior fov
//-----------------------------------------------------------------------------
void CMovieDoc::MatchPlayerFOVtoCameraFOV( int nRecordFlags )
{
	if ( ( nRecordFlags & RECORD_CAMERA_FOV ) != 0 )
	{
		m_gameFOV = 0.0f;
		return;
	}

	bool bIsRecordingCamera = ( nRecordFlags & ( RECORD_CAMERA_POS | RECORD_CAMERA_ROT | RECORD_CAMERA_FOV ) ) != 0;
	if ( !bIsRecordingCamera && m_bViewPlayerCam )
		return;

	EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
	m_gameFOV = servertools->GetPlayerFOV( ( IClientEntity* )pPlayer );

	// NOTE: GetCameraState uses m_hCurrentCamera, 
	// so OnDocChanged needs to have been called before here
	Vector org;
	QAngle ang;
	float fov;

	if ( GetCameraState( org, ang, fov ) )
	{
		servertools->SetPlayerFOV( fov, ( IClientEntity* )pPlayer );
	}
	else
	{
		Assert( 0 );
	}
}


//-----------------------------------------------------------------------------
// Does a clip have channels?
//-----------------------------------------------------------------------------
static bool DoesClipHaveChannels( CDmeClip *pParentClip )
{
	bool bHasChannels = false;
	int gc = pParentClip ? pParentClip->GetTrackGroupCount() : 0;
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pParentClip->GetTrackGroup(i);
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pClip )
			bHasChannels = (pClip != NULL);	// NOTE: pClip is always NULL, this just avoids a compiler warning
			break;
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}
	return bHasChannels;
}


//-----------------------------------------------------------------------------
// Creates the scene + channels	track to record into
//-----------------------------------------------------------------------------
void CMovieDoc::CreateRecordingSceneAndTracks()
{
	CDmeDag *pScene = m_hRecordingClip->GetScene( true );

	// find unique trackgroup name
	int index = 0;
	index = GenerateUniqueNameIndex( "take", m_hRecordingClip->GetTrackGroups( ), index );
	index = GenerateUniqueNameIndex( "take", pScene->GetChildren(), index );

	char name[ 16 ];
	Q_snprintf( name, sizeof( name ), "take%d", MAX( index, 1 ) );

	// Create trackgroups in clip if they don't already exist
	CreateRecordingTrackgroups( m_hRecordingClip, name );

	m_hRecordingScene = CreateElement< CDmeDag >( name, GetFileId() );

	// set take's transform to be the inverse of the scene's
	matrix3x4_t matrix, invMatrix;
	pScene->GetTransform()->GetTransform( matrix );
	MatrixInvert( matrix, invMatrix );
	m_hRecordingScene->GetTransform()->SetTransform( invMatrix );

	pScene->AddChild( m_hRecordingScene );
}


//-----------------------------------------------------------------------------
// Creates the scene + channels	track to record into
//-----------------------------------------------------------------------------
void CMovieDoc::FindOrCreateRecordingClip( const char *pShotName, int nRecordFlags )
{
	m_hRecordingClip = NULL;
	CDmeTrack *pFilmTrack = m_hCurrentMovie->FindOrCreateFilmTrack();

	// Find the named shot in the track if it already exists
	if ( pShotName && pShotName[0] )
	{
		m_hRecordingClip = CastElement< CDmeFilmClip >( pFilmTrack->FindNamedClip( pShotName ) );
	}
	m_bRecordingIntoClip = ( m_hRecordingClip.Get() != NULL );

	// Create a new shot to record into if we don't already have one
	if ( !m_bRecordingIntoClip )
	{
		m_hRecordingClip = AddFilmClipToClipBin( DmeClipParams_t( pShotName, DMETIME_ZERO, DMETIME_ZERO ) );
		AssignShotName( m_hRecordingClip, pFilmTrack );

 		CUtlVector< CDmeClip* > addClips( 0, 1 );
		addClips.AddToTail( m_hRecordingClip.Get() );

		int c = pFilmTrack->GetClipCount();
		DmeTime_t insertTime = ( c == 0 ) ? m_hCurrentMovie->GetStartInChildMediaTime() :
			pFilmTrack->GetClip( c-1 )->GetEndTime();
		AddFilmClipsToMovie( m_hCurrentMovie, addClips, insertTime );
	}

	// Creates the recording tracks and scene
	CreateRecordingSceneAndTracks();

	// Make sure the clip has a camera; create one if not.
	bool bRecordCamera = ( nRecordFlags & ( RECORD_PLAYERS | RECORD_CAMERA_POS | RECORD_CAMERA_ROT | RECORD_CAMERA_FOV ) ) != 0;
	if ( bRecordCamera && !m_hRecordingClip->GetCamera() )
	{
		DmeCameraParams_t camparams;
		clienttools->GetLocalPlayerEyePosition( camparams.origin, camparams.angles, camparams.fov );
		CDmeCamera *pCamera = AddCamera( camparams );

		matrix3x4_t cam2world;
		AngleMatrix( camparams.angles, camparams.origin, cam2world );
		MoveCameraIntoClip( pCamera, cam2world, m_hRecordingClip );
	}
}


//-----------------------------------------------------------------------------
// Plays, stops preroll + postroll sounds
//-----------------------------------------------------------------------------
void CMovieDoc::PlayRecordingStatusSounds( DmeTime_t preRollTime, DmeTime_t recordClipDuration )
{
	// play preroll sound (beep-beep-beep-bip)
	m_nPrerollSoundGuid = enginetools->StartSound( 0, true, -1, CHAN_STATIC, "tools/ifm/preroll.wav",
		VOL_NORM, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0.0f );
	DmeTime_t duration = DmeTime_t( enginetools->GetSoundDuration( m_nPrerollSoundGuid ) );
	if ( preRollTime != duration )
	{
		Msg( "Starting preroll sound %f seconds before clip start, but the sound's duration is %f!\n", preRollTime.GetSeconds(), duration.GetSeconds() );
	}

	// play postroll sound (boop-boop-boop-bop)
	if ( recordClipDuration != DMETIME_ZERO )
	{
		m_nPostrollSoundGuid = enginetools->StartSound( 0, true, -1, CHAN_STATIC, "tools/ifm/postroll.wav",
			VOL_NORM, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false,
			( preRollTime + recordClipDuration ).GetSeconds() );
	}
}

void CMovieDoc::StopRecordingStatusSounds()
{
	if ( m_nPrerollSoundGuid != -1 )
	{
		enginetools->StopSoundByGuid( m_nPrerollSoundGuid );
		enginetools->StopSoundByGuid( m_nPostrollSoundGuid );
		m_nPrerollSoundGuid = -1;
		m_nPostrollSoundGuid = -1;
	}
}


//-----------------------------------------------------------------------------
// Set up the various recording modes
//-----------------------------------------------------------------------------
void CMovieDoc::ComputeRecordingModes( RecordingOptionsFlags_t nRecordFlags )
{
	bool bRecordCameraPos = ( nRecordFlags & RECORD_CAMERA_POS ) ? true : false;
	bool bRecordCameraRot = ( nRecordFlags & RECORD_CAMERA_ROT ) ? true : false;
	bool bRecordCameraFov = ( nRecordFlags & RECORD_CAMERA_FOV ) ? true : false;
	bool bRecordSounds = ( nRecordFlags & RECORD_SOUNDS ) ? true : false;

	m_entityRecordFlags = nRecordFlags & ( RECORD_ENTITIES | RECORD_EFFECTS | RECORD_PARTICLE_SYSTEMS );

	m_cameraPosRecordMode = bRecordCameraPos ? RM_RECORDING_GAME : RM_PLAYING_CLIP;
	m_cameraRotRecordMode = bRecordCameraRot ? RM_RECORDING_GAME : RM_PLAYING_CLIP;
	m_cameraFovRecordMode = bRecordCameraFov ? RM_RECORDING_GAME : RM_PLAYING_CLIP;
	m_soundRecordMode = bRecordSounds ? RM_RECORDING_GAME : RM_PLAYING_CLIP;
}


//-----------------------------------------------------------------------------
// Creates a narration track
//-----------------------------------------------------------------------------
CDmeTrack *CMovieDoc::CreateNarrationTrack( CDmeFilmClip *pParentClip )
{
	CDmeTrackGroup *pTrackGroup = pParentClip->FindOrAddTrackGroup( "Narration" );
	if ( !pTrackGroup )
		return NULL;

	return pTrackGroup->FindOrAddTrack( "Narration", DMECLIP_SOUND );
}

//-----------------------------------------------------------------------------
// Called when it's time to start recording
//-----------------------------------------------------------------------------
void CMovieDoc::OnRecordEntities( const char *pMapName, const char *pSequenceName, 
	const char *pShotName, RecordingOptionsFlags_t nRecordFlags )
{ 
	Assert( !IsRecordingGame() && !IsRecordingGameOrNarration() );
	if ( IsRecordingGame() || IsRecordingGameOrNarration() || ( nRecordFlags == 0 ) )
		return;

	m_hEffectOwner = HTOOLHANDLE_INVALID;
	m_bEffectViewModel = false;

	CDisableNotifyScopeGuard dataChangedGuard;
	CDisableUndoScopeGuard guard;

	// Only recording narration? Don't bother setting map, etc.
	if ( ( nRecordFlags & RECORD_NARRATION ) == nRecordFlags )
	{
		// Leaves m_playbackTime at whereever it is unless bNarrateFromStart is set
		FindOrCreateRecordingMovie( pSequenceName );
		DmeTime_t postNarrationResetTime = m_Simulation.m_playbackTime;
		PresentMovie( ( nRecordFlags & RECORD_NARRATION_FROM_START ) != 0 );
		CDmeTrack *pTrack = CreateNarrationTrack( m_hCurrentMovie );
		OnRecordNarration( pTrack, m_Simulation.m_playbackTime, postNarrationResetTime );
		Unpause();
		return;
	}

	char desiredMap[ MAX_PATH ];
	GetRecordingMap( pMapName, desiredMap, sizeof(desiredMap) );

	// If the desired map doesn't match, then load it and wait for it to finish loading.
	// This function will be called again once the map is loaded.
	char currentMap[ 256 ];
	Q_FileBase( enginetools->GetCurrentMap(), currentMap, sizeof ( currentMap ) );
	bool bMapChanged = Q_strcmp( desiredMap, currentMap ) != 0;
	if ( ( bMapChanged || !IsLevelLoaded() ) && ( m_pShotRecordState == NULL ) )
	{
		if ( LoadLevel( desiredMap ) )
		{
			QueueShotRecording( pSequenceName, pShotName, nRecordFlags );
		}
		else
		{
			Msg( "Unable to load map '%s'\n", desiredMap );
		}
		return;
	}

	// Enable recording
	clienttools->EnableRecordingMode( true );

	FindOrCreateRecordingMovie( pSequenceName );

	// Set the map name in the current movie
	if ( Q_strcmp( desiredMap, GetMapName() ) != 0 )
	{
		SetMapName( desiredMap );
	}
	// Discover the shot we're recording into 
	FindOrCreateRecordingClip( pShotName, nRecordFlags );

	// Compute the recording mode flags
	ComputeRecordingModes( nRecordFlags );
	
	// start 5 seconds before clip start
	m_Simulation.m_playbackTime = m_hRecordingClip->GetStartTime() - CLIP_PREROLL_TIME; 
	// Necessary to get sound playback to be ok
	m_Simulation.m_prevSoundTime = m_hCurrentMovie->FromChildMediaTime( m_Simulation.m_playbackTime, false );
	m_recordStartTime = DmeTime_t( enginetools->ClientTime() ) - m_Simulation.m_prevSoundTime;
	PlayRecordingStatusSounds( CLIP_PREROLL_TIME, m_hCurrentMovie->FromChildMediaDuration( m_hRecordingClip->GetDuration() ) );

	// NOTE: This has to happen after playback time is set so the narration recording start time is correct
	if ( nRecordFlags & RECORD_NARRATION )
	{
		CDmeTrack *pTrack = CreateNarrationTrack( m_hCurrentMovie );
		OnRecordNarration( pTrack, m_Simulation.m_playbackTime, m_Simulation.m_playbackTime );
	}

	Sim_ChangeClip( m_hRecordingClip, true );
	m_hCurrentCamera = m_hRecordingClip->GetCamera();

	// Store the player FOV prior to recording, slam the FOV to match the camera
	MatchPlayerFOVtoCameraFOV( nRecordFlags );

	// Mark the specific entities we wish to record
	if ( IsRecordingWorld() || IsRecordingCamera() )
	{
		MarkEntitiesForRecording( nRecordFlags );
	}

	Unpause();

	g_pMovieMaker->SetMode( true, true );
}


// the channel path for the scaled animset controls (like fov) is more complicated - it looks like this:
//   fov control -> camera_fov_channel -> fov_rescale exprOp -> scaled_camera_fov_channel -> camera
bool ConvertScaledAnimsetChannelToRecordingChannel( CDmeChannel *pDataChannel )
{
	CDmeExpressionOperator *pExprOp = CastElement< CDmeExpressionOperator >( pDataChannel->GetToElement() );
	if ( !pExprOp )
		return false;

	pExprOp->SetValue( "expr", "value" ); // from "lerp(value, lo, hi)"

	float flMin = pExprOp->GetValue< float >( "lo" );
	float flMax = pExprOp->GetValue< float >( "hi" );
	RemapFloatLogValues( pDataChannel, flMin, flMax - flMin );
	pDataChannel->SetMode( CM_RECORD );

	return true;
}

// the channel path for the scaled animset controls (like fov) is more complicated - it looks like this:
//   fov control -> camera_fov_channel -> fov_rescale exprOp -> scaled_camera_fov_channel -> camera
bool ConvertRecordingChannelToScaledAnimsetChannel( CDmeChannel *pDataChannel )
{
	CDmeExpressionOperator *pExprOp = CastElement< CDmeExpressionOperator >( pDataChannel->GetToElement() );
	if ( !pExprOp )
		return false;

	if ( V_strcmp( pExprOp->GetValueString( "expr" ), "value" ) != 0 )
		return false;

	pExprOp->SetValue( "expr", "lerp(value, lo, hi)" ); // from "value"

	float flMin = pExprOp->GetValue< float >( "lo" );
	float flMax = pExprOp->GetValue< float >( "hi" );
	float flScale = 1.0f / ( flMax - flMin );
	float flBias = -flMin * flScale;
	RemapFloatLogValues( pDataChannel, flBias, flScale );

	return true;
}

// the channel path for the scaled animset controls (like fov) is more complicated - it looks like this:
//   fov control -> camera_fov_channel -> fov_rescale exprOp -> scaled_camera_fov_channel -> camera
void PrepareToPlayAnimSetChannelsClip( CDmeChannelsClip *pChannelsClip )
{
	if ( !pChannelsClip )
		return;

	int nChannels = pChannelsClip->m_Channels.Count();
	for ( int i = 0; i < nChannels; ++i )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
		if ( !pChannel )
			continue;

		if ( pChannel->GetMode() == CM_PASS )
			continue; // this must be the rescale channel, which doesn't need to change

		if ( pChannel->GetMode() == CM_RECORD )
		{
			pChannel->SetMode( CM_PLAY );
			ConvertRecordingChannelToScaledAnimsetChannel( pChannel );
		}
	}
}

void PrepareToPlayChannelsClip( CDmeChannelsClip *pChannelsClip, bool bRemoveConstantValuedChannels = true )
{
	if ( !pChannelsClip )
		return;

	int nChannels = pChannelsClip->m_Channels.Count();
	for ( int ci = 0; ci < nChannels; ++ci )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ ci ];
		pChannel->SetMode( CM_PLAY );

		if ( !bRemoveConstantValuedChannels )
			continue;

		if ( pChannel->GetLog()->IsConstantValued() )
		{
			pChannelsClip->m_Channels.FastRemove( ci );
			--ci;
			--nChannels;
		}
	}
}

void CMovieDoc::PrepareToPlayChannels()
{
	// This is not undoable
	CDisableUndoScopeGuard guard;

	// attach particle systems' control point objects to CDmeGameModels
	int nParticleSystems = m_RecordedParticleSystems.Count();
	for ( int pi = 0; pi < nParticleSystems; ++pi )
	{
		DmeParticleSystemLog_t &log = m_RecordedParticleSystems[ pi ];
		if ( log.m_bIsDestroyed )
			continue;

		int nObjectControlPoints = log.m_hControlPointObjects.Count();
		for ( int i = 0; i < nObjectControlPoints; ++i )
		{
			DmeEntityLog_t *pEntLog = FindEntityLog( log.m_hControlPointObjects[ i ] );
			CDmeGameModel *pGameModel = pEntLog ? CastElement< CDmeGameModel >( pEntLog->hModel ) : NULL;
			log.m_hParticleSystem->SetControlPointObject( i, pGameModel );
		}
	}

	for ( int li = m_entityLog.FirstInorder(); li != m_entityLog.InvalidIndex(); li = m_entityLog.NextInorder( li ) )
	{
		DmeEntityLog_t *log = m_entityLog[ li ];

		bool bRemoveConstantValuedCameraChannels = !log->m_hCameraAnimationSet;

		PrepareToPlayChannelsClip( log->hChannelsClip );
		if ( log->m_hCameraAnimationSet )
		{
			PrepareToPlayAnimSetChannelsClip( log->hCameraChannelsClip );
		}
		else
		{
			PrepareToPlayChannelsClip( log->hCameraChannelsClip, bRemoveConstantValuedCameraChannels );
		}
		PrepareToPlayChannelsClip( log->hMonitorChannelsClip );

		if ( log->hCameraChannelsClip && log->hCameraChannelsClip->m_Channels.Count() == 0 )
		{
			CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
			pTrackGroup->RemoveClip( log->hCameraChannelsClip );
		}

		if ( log->hMonitorChannelsClip && log->hMonitorChannelsClip->m_Channels.Count() == 0 )
		{
			CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
			pTrackGroup->RemoveClip( log->hMonitorChannelsClip );
		}

		if ( log->hChannelsClip && log->hChannelsClip->m_Channels.Count() == 0 )
		{
			CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
			pTrackGroup->RemoveClip( log->hChannelsClip );

			if ( !m_bRecordStationary )
			{
				if ( CDmeDag *pParent = log->hModel->GetParent() )
				{
					pParent->RemoveChild( log->hModel );
				}
			}
		}
	}
	ClearEntityLogs();

	DmeTime_t time = GetTime();
	DmeTime_t seqtime = m_hCurrentMovie->ToChildMediaTime( time );
	DmeTime_t shottime = m_hRecordingClip->ToChildMediaTime( seqtime );

	for ( int i = m_recordingSounds.FirstInorder(); m_recordingSounds.IsValidIndex( i ); i = m_recordingSounds.NextInorder( i ) )
	{
		SoundState_t &soundState = m_recordingSounds[ i ];
		StopPlayingSound( soundState );

		// in retrospect, do we even need to do this?
		// the sound won't play once it's out of the shot anyways,
		// and we might want to have the real duration available in case we lengthen the shot...
		Assert( soundState.hFilmClip == m_hRecordingClip );
		CDmeSoundClip *pSoundClip = soundState.hClip;
		if ( pSoundClip->GetEndTime() > shottime )
		{
			pSoundClip->SetDuration( shottime - pSoundClip->GetStartTime() );
		}
	}
	m_recordingSounds.RemoveAll();

	// Turn all tempents into play mode
	int nCount = m_RecordedTempEntChannels.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		m_RecordedTempEntChannels[i]->SetMode( CM_PLAY );
	}
	m_RecordedTempEntChannels.Purge();

	// Turn the active monitor channel into play mode
	if ( m_pRecordedActiveMonitorChannelsClip )
	{
		PrepareToPlayChannelsClip( m_pRecordedActiveMonitorChannelsClip );
	}
	m_pRecordedActiveMonitorChannelsClip = NULL;

	// Turn all particle systems into play mode
	nCount = m_RecordedOldParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		ShutdownOldParticleSystem( time, i );

		PrepareToPlayChannelsClip( m_RecordedOldParticleSystems[i].m_hChannelsClip );
	}
	m_RecordedOldParticleSystems.Purge();

	// Turn all new particle systems into play mode
	nCount = m_RecordedParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		ShutdownParticleSystem( time, i );

		PrepareToPlayChannelsClip( m_RecordedParticleSystems[i].m_hChannelsClip );
	}
	m_RecordedParticleSystems.Purge();

	// TODO - bound the channelsclip's timeframe to exactly the "visible" time of the light (+epsilon handles)
	nCount = m_recordedFlashlights.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeChannelsClip *pChannelsClip = GetElement< CDmeChannelsClip >( m_recordedFlashlights[ i ] );
		PrepareToPlayChannelsClip( pChannelsClip );
	}
	m_recordedFlashlights.RemoveAll();
}

ConVar *FindConVar( const char *pVarString, char *pName, char *pValue )
{
	V_strcpy( pName, pVarString );
	const char *pWS = strpbrk( pVarString, " \n\t\v\r\f" );
	if ( !pWS )
	{
		Warning( "convar %s has no value - not set\n", pName );
		return NULL;
	}

	V_strncpy( pName, pVarString, pWS - pVarString + 1 );
	while ( iswspace( *++pWS ) )
		;

	if ( pValue )
	{
		V_strcpy( pValue, pWS );
	}

	ConVar *pConVar = ( ConVar * )cvar->FindVar( pName );
	if ( !pConVar )
	{
		Warning( "unknown convar %s\n", pName );
		return NULL;
	}

	return pConVar;
}

void CMovieDoc::RunConCommands( CDmeFilmClip *pClip, CDmeFilmClip *pPrevClip /*= NULL*/ )
{
	if ( pPrevClip )
	{
		int nConVars = pPrevClip->GetConVarCount();
		for ( int i = 0; i < nConVars; ++i )
		{
			const char *pVar = pPrevClip->GetConVar( i );
			char pName[ 256 ], pValue[ 256 ];
			ConVar *pConVar = FindConVar( pVar, pName, pValue );
			if ( !pConVar )
				continue;

			int j = m_prevConVarValues.Find( pConVar );
			if ( j == m_prevConVarValues.InvalidIndex() )
				continue;

			pConVar->SetValue( m_prevConVarValues[ j ].Get() );
		}
	}

	m_prevConVarValues.RemoveAll();

	if ( !pClip )
		return;

	// don't bother doing this for the movie, since we don't currently track the prev movie
	if ( pClip != m_hCurrentMovie )
	{
		int nConVars = pClip->GetConVarCount();
		for ( int i = 0; i < nConVars; ++i )
		{
			const char *pVar = pClip->GetConVar( i );
			char pName[ 256 ], pValue[ 256 ];
			ConVar *pConVar = FindConVar( pVar, pName, pValue );
			if ( !pConVar )
				continue;

			m_prevConVarValues.Insert( pConVar, CUtlString( pConVar->GetString() ) );
			pConVar->SetValue( pValue );
		}
	}

	int nCommands = pClip->GetConCommandCount();
	if ( nCommands == 0 )
		return;

	for ( int i = 0; i < nCommands; ++i )
	{
		const char *pCommand = pClip->GetConCommand( i );
		enginetools->Command( pCommand );
	}
	enginetools->Execute();
}


//-----------------------------------------------------------------------------
// Dme logging methods
//-----------------------------------------------------------------------------
DmeEntityLog_t* CMovieDoc::FindEntityLog( HTOOLHANDLE handle, const char *pModelName /*=NULL*/)
{
	DmeEntityLog_t search( handle );
	ushort index = m_entityLog.Find( &search );
	if ( index == m_entityLog.InvalidIndex() )
		return NULL;

	DmeEntityLog_t *log = m_entityLog[ index ];
	if ( !IsRecordingWorld() || !log->hModel )
		return log;

	// if the pModelName is NULL, and it wasn't NULL before, just use the old name
	const char *pOldModelName = log->hModel->GetValueString( "modelName" );
	bool bModelChanged = pModelName != NULL && ( pOldModelName == NULL || Q_strcmp( pModelName, pOldModelName ) != 0 );
	if ( bModelChanged )
	{
		Msg( "model changed from '%s' to '%s'\n", pOldModelName ? pOldModelName : "<NULL>", pModelName );

		// mark handle as newly created
		m_createdEntities.Insert( handle );

		// mark old log invisible
		CDmeChannel *pVisChannel = FindVisibilityChannel( log->hChannelsClip );
		if ( pVisChannel )
		{
			CDmeChannelsClip *pChannelsClip = log->hChannelsClip;

			// mark visibility log as being invisible at time
			DmeTime_t time = GetTime();
			DmeTime_t seqTime = m_hCurrentMovie->ToChildMediaTime( time, false );
			DmeTime_t shotTime = m_hRecordingClip->ToChildMediaTime( seqTime, false );
			DmeTime_t chanTime = pChannelsClip->ToChildMediaTime( shotTime, false );

			pChannelsClip->SetDuration( shotTime - pChannelsClip->GetStartTime() );

			CDmeBoolLog *pLog = static_cast< CDmeBoolLog* >( pVisChannel->GetLog() );
			pLog->SetKey( chanTime, false );
		}

		// stop recording into this entitylog
		log->hEntity = 0;
		m_entityLog.Reinsert( index );

		return NULL;
	}

	return log;
}

void CleanupModelName( char *pOutStr, int nOutLen, const char *pModelName )
{
	if ( pModelName == NULL )
	{
		Assert( nOutLen > 0 );
		if ( nOutLen > 0 && pOutStr != NULL )
		{
			pOutStr[ 0 ] = '\0';
		}
	}
	else
	{
		static const char *pPrefixStr = "models/";
		static const char *pExtStr = ".mdl";
		static const int nExtLen = Q_strlen( pExtStr );

		const char *pStart = StringAfterPrefix( pModelName, pPrefixStr );
		if ( !pStart )
		{
			pStart = pModelName;
		}

		int nLen = Q_strlen( pStart );
		if ( nLen > nExtLen )
		{
			if ( !V_stricmp( pStart + nLen - nExtLen, pExtStr ) )
			{
				nLen -= nExtLen;
			}
		}

		nLen = MIN( nLen, nOutLen - 1 );

		Q_strncpy( pOutStr, pStart, nLen + 1 );
	}
}

DmeEntityLog_t*	CMovieDoc::AddEntityLoggingElements( HTOOLHANDLE handle, const char *modelname, 
	HTOOLHANDLE hOwner, bool bViewModel, bool bWorldModel, bool bPortalDuplicatedWorldModel, bool bLocalPlayer, bool bThirdPersonCamera, bool bSprite, bool bCamera, 
	bool bPortal, bool bMonitor, bool bGameKeyValues, bool bRecordEntity, const char *pPlayerName )
{
	// This is not undoable
	CDisableUndoScopeGuard guard;

	DmeEntityLog_t *log = new DmeEntityLog_t( handle );
	m_entityLog.Insert( log );

	if ( bCamera && IsRecordingCamera() )
	{
		CDmeCamera *pCurrCamera = m_hRecordingClip->GetCamera();

		const static CUtlSymbolLarge symCamera = g_pDataModel->GetSymbol( "camera" );
		CDmeAnimationSet *pAnimSet = bLocalPlayer ? FindReferringElement< CDmeAnimationSet >( pCurrCamera, symCamera ) : NULL;
		if ( pAnimSet )
		{
			CUtlVector< CDmElement* > origElements( 0, 3 );
			CUtlVector< CDmElement* > copyElements( 0, 3 );

			// copy camera: dmechannelsclip, dmecamera and dmeanimationset
			origElements.AddToTail( pCurrCamera );
			origElements.AddToTail( FindChannelsClip( pCurrCamera ) );
			origElements.AddToTail( pAnimSet );

			CopyElements( origElements, copyElements );

			log->hCamera				= copyElements[ 0 ];
			log->hCameraChannelsClip	= copyElements[ 1 ];
			log->m_hCameraAnimationSet	= copyElements[ 2 ];

			m_hRecordingClip->GetAnimationSets().AddToTail( log->m_hCameraAnimationSet );

			CDmeTrackGroup *pTrackGroup = m_hRecordingClip->FindTrackGroup( STANDARD_CHANNEL_TRACK_GROUP );
			if ( pTrackGroup )
			{
				pTrackGroup->AddClip( log->hCameraChannelsClip, STANDARD_ANIMATIONSET_CHANNELS_TRACK );
			}
		}
		else
		{
			if ( bLocalPlayer )
			{
				CUtlVector< CDmElement* > origElements( 0, 2 );
				CUtlVector< CDmElement* > copyElements( 0, 2 );

				origElements.AddToTail( pCurrCamera );
				if ( CDmeChannelsClip *pChannelsClip = FindChannelsClip( pCurrCamera ) )
				{
					origElements.AddToTail( pChannelsClip );
				}

				CopyElements( origElements, copyElements );

				log->hCamera = copyElements[ 0 ];
				if ( copyElements.Count() > 1 )
				{
					log->hCameraChannelsClip = copyElements[ 1 ];
				}
			}
			else
			{
				log->hCamera = CreateElement< CDmeCamera >( "camera", GetFileId() );
			}

			if ( !log->hCameraChannelsClip )
			{
				// create channelsclip
				log->hCameraChannelsClip = CreateElement< CDmeChannelsClip >( "camera channelsClip", GetFileId() );
			}

			CDmeTrack *pTrack = m_hRecordingTrackGroup->AddClip( log->hCameraChannelsClip, "Cameras" );
			pTrack->SetCollapsed( true );
		}

		const static CUtlSymbolLarge symChildren = g_pDataModel->GetSymbol( "children" );
		CDmeDag *pParent = bLocalPlayer ? FindReferringElement< CDmeDag >( m_hRecordingClip->GetCamera(), symChildren ) : NULL;
		if ( !pParent )
		{
			pParent = m_hRecordingClip->GetScene()->FindOrAddChild( "Cameras" );
		}
		pParent->AddChild( log->hCamera );

		if ( bLocalPlayer )
		{
			m_hRecordingClip->SetCamera( log->hCamera );
		}

		// rename appropriate elements
		char basename[ 256 ] = "camera";
		if ( pPlayerName )
		{
			V_snprintf( basename, sizeof( basename ), "%s camera", pPlayerName );
		}

		int index = 0;
		index = GenerateUniqueNameIndex( basename, pParent->GetChildren(), index );
		index = GenerateUniqueNameIndex( basename, m_hRecordingClip->GetAnimationSets().Get(), index );

		char uniqueName[ 256 ];
		const char *pUniqueName = basename;
		if ( !pPlayerName || index > 1 )
		{
			Q_snprintf( uniqueName, sizeof( uniqueName ), "%s%d", basename, MAX( index, 1 ) );
			pUniqueName = uniqueName;
		}

		log->hCamera->SetName( pUniqueName );
		log->hCameraChannelsClip->SetName( pUniqueName );
		if ( log->m_hCameraAnimationSet )
		{
			log->m_hCameraAnimationSet->SetName( pUniqueName );
		}
	}

	if ( bRecordEntity )
	{
		char name[ 256 ]; 
		char basename[ 256 ];
		if ( InvalidModelName( modelname ) || *modelname == '*' )
		{
			V_strncpy( basename, clienttools->GetClassname( handle ), sizeof( basename ) );
		}
		else
		{
			CleanupModelName( basename, sizeof( basename ), modelname );
		}

		if ( bSprite )
		{
			Q_snprintf( name, sizeof( name ), "%s_GameSprite", basename );
			log->hModel = CreateElement< CDmeGameSprite >( name, GetFileId() );
		}
		else
		{
			Q_snprintf( name, sizeof( name ), "%s_GameModel", basename );
			log->hModel = CreateElement< CDmeGameModel >( name, GetFileId() );

			if ( bPortal )
			{
				Q_snprintf( name, sizeof( name ), "%s_portal", basename );
				log->hPortal = CreateElement< CDmeGamePortal >( name, GetFileId() );
				log->hModel->AddChild( log->hPortal );
			}
			if ( bMonitor )
			{
				Q_snprintf( name, sizeof( name ), "%s_monitor", basename );
				log->hMonitor = CreateElement< CDmeCamera >( name, GetFileId() );

				CDmeDag *pGroup = m_hRecordingScene->FindOrAddChild( "Monitors" );
				pGroup->AddChild( log->hMonitor );
				m_hRecordingClip->AddMonitorCamera( log->hMonitor );

				// create channelsclip
				Q_snprintf( name, sizeof( name ), "%s_ChannelsClip", basename );
				log->hMonitorChannelsClip = CreateElement< CDmeChannelsClip >( name, GetFileId() );
				CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
				CDmeTrack *pTrack = pTrackGroup->AddClip( log->hMonitorChannelsClip, "Monitors" );
				pTrack->SetCollapsed( true );
			}

			if ( bGameKeyValues )
			{
				log->hKeyValues = CreateElement< CDmElement >( "Game Entity KeyValues", GetFileId() );
				log->hModel->SetValue( "Game Entity KeyValues", log->hKeyValues.Get(), true );
			}
		}

		log->hModel->SetValue( "modelName", modelname );
		if ( bViewModel )
		{
			log->hModel->SetValue( "isViewModel", true );
		}
		if ( bWorldModel )
		{
			log->hModel->SetValue( "isWorldModel", true );
		}
		if( bPortalDuplicatedWorldModel )
		{
			log->hModel->SetValue( "portalDuplicatedWorldModel", true );
		}

		char trackName[ 256 ];
		char *pTrackName = "Game Models";
		if ( bSprite )
		{
			pTrackName = "Sprites";
		}
		else if ( modelname[ 0 ] == '*' )
		{
			pTrackName = "Brush Models";
		}
		if ( bMonitor )
		{
			pTrackName = "Monitors";
		}
		bool bPlayer = pPlayerName != NULL && pPlayerName[ 0 ] != '\0';
		bool bAdded = false;
		if ( bPlayer )
		{
			Q_snprintf( trackName, sizeof( trackName ), "player_%s_%s", pPlayerName, "World Models" );
			pTrackName = trackName;

			char groupName[ 256 ];
			Q_snprintf( groupName, sizeof( groupName ), "player_%s", pPlayerName );
			log->hGroup = CreateElement< CDmeDag >( groupName, GetFileId() );
			log->hGroup->SetValue( "firstPersonCamera", bThirdPersonCamera ? DMELEMENT_HANDLE_INVALID : log->hCamera.GetHandle() );

			m_hRecordingScene->AddChild( log->hGroup );
			CDmeDag *pSubGroup = log->hGroup->FindOrAddChild( trackName );
			pSubGroup->AddChild( log->hModel );
			pSubGroup->SetValue( "renderWithFirstPersonCamera", bViewModel );
			bAdded = true;
		}
		else if ( hOwner != HTOOLHANDLE_INVALID )
		{
			DmeEntityLog_t search( hOwner );
			ushort index = m_entityLog.Find( &search );
			if ( index != m_entityLog.InvalidIndex() )
			{
				DmeEntityLog_t *pOwnerLog = m_entityLog[ index ];
				if ( pOwnerLog->hGroup.Get() )
				{
					bool bRenderWithViewModels = bViewModel || pOwnerLog->hModel->GetValue<bool>( "isViewModel" );
					bool bRenderWithWorldModels = bWorldModel || pOwnerLog->hModel->GetValue<bool>( "isWorldModel" );
					Assert( !bRenderWithViewModels || !bRenderWithWorldModels );
					if ( bRenderWithViewModels || bRenderWithWorldModels )
					{
						Q_snprintf( trackName, sizeof( trackName ), "%s_%s", pOwnerLog->hGroup->GetName(), bRenderWithViewModels ? "View Models" : (bPortalDuplicatedWorldModel ? "Portal Duplicated Models" : "World Models") );
						pTrackName = trackName;

						log->hGroup = pOwnerLog->hGroup;
						CDmeDag *pSubGroup = log->hGroup->FindOrAddChild( trackName );
						pSubGroup->AddChild( log->hModel );
						pSubGroup->SetValue( "renderWithFirstPersonCamera", bRenderWithViewModels );
						pSubGroup->SetValue( "portalDuplicatedWorldModel", bPortalDuplicatedWorldModel );
						bAdded = true;
					}
				}
			}
		}

		if ( !bAdded )
		{
			CDmeDag *pGroup = m_hRecordingScene->FindOrAddChild( pTrackName );
			pGroup->AddChild( log->hModel );
		}

		Q_snprintf( name, sizeof( name ), "%s_ChannelsClip", basename );
		log->hChannelsClip = CreateElement<CDmeChannelsClip>( name, GetFileId() );
		CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
		CDmeTrack *pTrack = pTrackGroup->AddClip( log->hChannelsClip, pTrackName );
		pTrack->SetCollapsed( true );
	}

	return log;
}

void LogTimeHelper( CDmeChannelsClip *pChannelsClip, CDmeFilmClip *pClip, CDmeFilmClip *pSequence, DmeTime_t time, bool bRecordingIntoClip )
{
	if ( !pChannelsClip )
		return;

	DmeTime_t dur = time - pSequence->GetStartTime();
	if ( !bRecordingIntoClip && dur > pSequence->GetDuration() )
	{
		pSequence->SetDuration( dur + DmeTime_t::MinTimeDelta() );
	}

	time = pSequence->ToChildMediaTime( time, false );
	dur = time - pClip->GetStartTime();
	if ( !bRecordingIntoClip && dur > pClip->GetDuration() )
	{
		pClip->SetDuration( dur + DmeTime_t::MinTimeDelta() );
	}

	time = pClip->ToChildMediaTime( time, false );
	if ( pChannelsClip->m_Channels.Count() == 0 )
	{
		// on the first time through here, set the start and offset
		pChannelsClip->SetStartTime( time );
		pChannelsClip->SetTimeOffset( time );
	}
//	Assert( time >= pChannelsClip->GetEndTime() );
	if ( time >= pChannelsClip->GetEndTime() )
	{
		pChannelsClip->SetDuration( time - pChannelsClip->GetStartTime() + DmeTime_t::MinTimeDelta() );
	}
}

void CMovieDoc::AddMessageHandler( const char *msg, MOVIEMSGHANDLERFUNC pfn )
{
	int idx = m_MsgHandlers.Find( msg );
	if ( idx == m_MsgHandlers.InvalidIndex() )
	{
		idx = m_MsgHandlers.Insert( msg, pfn );
	}
	m_MsgHandlers[ idx ] = pfn;
}

void CMovieDoc::InitMessageHandlers()
{
	AddMessageHandler( "created", &CMovieDoc::MsgFunc_Created );
	AddMessageHandler( "deleted", &CMovieDoc::MsgFunc_Deleted );
	AddMessageHandler( "entity_state", &CMovieDoc::MsgFunc_EntityState );
	AddMessageHandler( "material_proxy_state", &CMovieDoc::MsgFunc_MaterialProxyState );
	AddMessageHandler( "StartSound", &CMovieDoc::MsgFunc_StartSound );
	AddMessageHandler( "StopSound", &CMovieDoc::MsgFunc_StopSound );
	AddMessageHandler( "TempEntity", &CMovieDoc::MsgFunc_TempEntity );
	AddMessageHandler( "OldParticleSystem_Create", &CMovieDoc::MsgFunc_OldParticleSystemCreate );
	AddMessageHandler( "OldParticleSystem_ActivateEmitter", &CMovieDoc::MsgFunc_OldParticleSystemActivateEmitter );
	AddMessageHandler( "OldParticleSystem_Destroy", &CMovieDoc::MsgFunc_OldParticleSystemDestroy );
	AddMessageHandler( "ParticleSystem_Create", &CMovieDoc::MsgFunc_ParticleSystemCreate );
	AddMessageHandler( "ParticleSystem_StopEmission", &CMovieDoc::MsgFunc_ParticleSystemStopEmission );
	AddMessageHandler( "ParticleSystem_SetControlPointObject", &CMovieDoc::MsgFunc_ParticleSystemSetControlPointObject );
	AddMessageHandler( "ParticleSystem_SetControlPointPosition", &CMovieDoc::MsgFunc_ParticleSystemSetControlPointPosition );
	AddMessageHandler( "ParticleSystem_SetControlPointOrientation", &CMovieDoc::MsgFunc_ParticleSystemSetControlPointOrientation );
	AddMessageHandler( "ParticleSystem_Destroy", &CMovieDoc::MsgFunc_ParticleSystemDestroy );
	AddMessageHandler( "FlashlightState", &CMovieDoc::MsgFunc_FlashlightState );
	AddMessageHandler( "entity_teleported", &CMovieDoc::MsgFunc_EntityTeleported );
	AddMessageHandler( "entity_nointerp", &CMovieDoc::MsgFunc_EntityNoInterp );
	AddMessageHandler( "ParticleSystemUpdated", &CMovieDoc::MsgFunc_ParticleSystemUpdated );
	AddMessageHandler( "EffectsOwner", &CMovieDoc::MsgFunc_EffectsOwner );
	AddMessageHandler( "OnEngineLevelLoadingFinished", &CMovieDoc::MsgFunc_OnEngineLevelLoadingFinished );
	AddMessageHandler( "replay_dlg", &CMovieDoc::MsgFunc_ReplayDialog );
}

void CMovieDoc::MsgFunc_Created( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_Created", VPROF_BUDGETGROUP_TOOLS );

	bool bEnable = ShouldDrawEntity( hEntity, ( EntitySearchResult )msg->GetPtr( "esr" ) );
	clienttools->SetEnabled( hEntity, bEnable );

	if ( IsSuppressingRecording() )
		return;

	bool bShouldRecordEntity = ShouldRecordEntity( hEntity, m_entityRecordFlags );
	bool bShouldRecordCamera = IsRecordingCamera () && ShouldRecordCamera( hEntity );
	clienttools->SetRecording( hEntity, bShouldRecordEntity || bShouldRecordCamera );
	if ( bShouldRecordEntity || bShouldRecordCamera )
	{
		m_createdEntities.Insert( hEntity );
	}
}

void CMovieDoc::MsgFunc_Deleted( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_Deleted", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( !IsRecordingGame() || IsSuppressingRecording() )
		return;

	DmeEntityLog_t search( hEntity );
	ushort index = m_entityLog.Find( &search );
	if ( index == m_entityLog.InvalidIndex() )
	{
//		Warning( "deleting unknown entity %d\n", hEntity );
		return;
	}

	DmeEntityLog_t *pLog = m_entityLog[ index ];
	Assert( pLog );
	if ( pLog == NULL )
		return;

	DmeTime_t time = GetTime();
	LogTimeHelper( pLog->hChannelsClip,	      m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );
	LogTimeHelper( pLog->hCameraChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );
	LogTimeHelper( pLog->hMonitorChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );

	pLog->hModel->SetVisible( false );

	pLog->hEntity = 0;
	m_entityLog.Reinsert( index );
}

void CMovieDoc::MsgFunc_EntityState( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_EntityState", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( IsPaused() )
		return;

	if ( ( !IsRecordingWorld() && !IsRecordingCamera() ) || IsSuppressingRecording() )
		return;

	static HKeySymbol baseEntitySym = KeyValuesSystem()->GetSymbolForString( "baseentity" );
	BaseEntityRecordingState_t *pBaseEntity = (BaseEntityRecordingState_t*)msg->GetPtr( baseEntitySym );
	if ( !pBaseEntity )
		return;

	static HKeySymbol cameraSym = KeyValuesSystem()->GetSymbolForString( "camera" );
	CameraRecordingState_t *pCamera = (CameraRecordingState_t*)msg->GetPtr( cameraSym );
	if ( !pCamera && !IsRecordingWorld() )
		return;

	static HKeySymbol monitorSym = KeyValuesSystem()->GetSymbolForString( "monitor" );
	MonitorRecordingState_t *pMonitor = (MonitorRecordingState_t*)msg->GetPtr( monitorSym );

	static HKeySymbol gameKeyValuesSym = KeyValuesSystem()->GetSymbolForString( "gamekeyvalues" );
	KeyValues *pGameKeyValues = msg->FindKey( gameKeyValuesSym );

	// unchanging state (well, modelname may change, but then we create a new entitylog for it)
	const char *pModelName = pMonitor ? "" : pBaseEntity->m_pModelName;
	if ( InvalidModelName( pModelName ) )
	{
		if ( !pGameKeyValues && !pMonitor && pBaseEntity->m_numEffects == 0 )
			return;

		pModelName = "";
	}

	static HKeySymbol baseAnimSym = KeyValuesSystem()->GetSymbolForString( "baseanimating" );
	static HKeySymbol baseFlexSym = KeyValuesSystem()->GetSymbolForString( "baseflex" );
	static HKeySymbol basePlayerSym = KeyValuesSystem()->GetSymbolForString( "baseplayer" );
	static HKeySymbol localPlayerSym = KeyValuesSystem()->GetSymbolForString( "localplayer" );
	static HKeySymbol playerNameSym = KeyValuesSystem()->GetSymbolForString( "playername" );
	static HKeySymbol viewModelSym = KeyValuesSystem()->GetSymbolForString( "viewmodel" );
	static HKeySymbol worldModelSym = KeyValuesSystem()->GetSymbolForString( "worldmodel" );
	static HKeySymbol spriteSym = KeyValuesSystem()->GetSymbolForString( "sprite" );
	static HKeySymbol portalSym = KeyValuesSystem()->GetSymbolForString( "portal" );

	BaseAnimatingRecordingState_t *pAnimating = (BaseAnimatingRecordingState_t*)msg->GetPtr( baseAnimSym );
	BaseFlexRecordingState_t *pFlex = (BaseFlexRecordingState_t*)msg->GetPtr( baseFlexSym );
	const char *pPlayerName = msg->GetString( playerNameSym );
	bool bBasePlayer = msg->GetInt( basePlayerSym ) != 0;
	bool bLocalPlayer = msg->GetInt( localPlayerSym ) != 0;
	bool bViewModel = msg->GetInt( viewModelSym ) != 0;
	int iWorldModel = msg->GetInt( worldModelSym ); //0 = false, 1 = regular world model, 2 = portal duplicated world model
	SpriteRecordingState_t *pSprite	= (SpriteRecordingState_t*)msg->GetPtr( spriteSym );
	PortalRecordingState_t *pPortal = (PortalRecordingState_t*)msg->GetPtr( portalSym );

	if ( bBasePlayer && ( !pPlayerName || !*pPlayerName ) )
	{
		pPlayerName = "<unnamed>";
	}

	if ( bViewModel )
	{
		EntitySearchResult pPlayer = clienttools->GetLocalPlayer();
		Assert( pPlayer );
		if ( pPlayer )
		{
			pBaseEntity->m_nOwner = clienttools->GetEntIndex( pPlayer );
		}
	}

	DmeEntityLog_t *pOwnerLog = NULL;
	HTOOLHANDLE hOwner = clienttools->GetToolHandleForEntityByIndex( pBaseEntity->m_nOwner );
	if ( hOwner != HTOOLHANDLE_INVALID )
	{
		DmeEntityLog_t search( hOwner );
		ushort index = m_entityLog.Find( &search );
		if ( index != m_entityLog.InvalidIndex() )
		{
			pOwnerLog = m_entityLog[ index ];
		}
	}

	bool bRecordEntity = true;
	if ( pGameKeyValues != NULL )
	{
		bRecordEntity = true;
	}
	else if ( pOwnerLog )
	{
		bRecordEntity = pOwnerLog->hModel.Get() != NULL; // record if owner is being recorded as an entity (and not as just a camera)
	}
	else if ( bBasePlayer )
	{
		bRecordEntity = ( m_entityRecordFlags & RECORD_PLAYERS ) != RECORD_NONE;
	}

	if ( !bRecordEntity && ( !pCamera || !IsRecordingCamera() ) )
		return;

	// find or create entity log
	bool bCreateChannels = false;
	DmeEntityLog_t *log = FindEntityLog( hEntity, pModelName );
	if ( log == NULL )
	{
		bCreateChannels = true;
		bool bThirdPersonCamera = pCamera ? pCamera->m_bThirdPerson : true;
		// NOTE: the !bBasePlayer is there so that the steadycam passes true as a bLocalPlayer
		log = AddEntityLoggingElements( hEntity, pModelName, hOwner, bViewModel, iWorldModel != 0, iWorldModel == 2, bLocalPlayer || !bBasePlayer, bThirdPersonCamera, pSprite != NULL, pCamera != NULL, pPortal != NULL, pMonitor != NULL, pGameKeyValues != NULL, bRecordEntity, pPlayerName );
	}

	if( (pBaseEntity->m_fEffects & EF_NOINTERP) != 0 )
	{
		log->bNoInterp = true;
	}

	DmeTime_t time = GetTime();
	LogTimeHelper( log->hChannelsClip,       m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );
	LogTimeHelper( log->hCameraChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );
	LogTimeHelper( log->hMonitorChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );

	if ( pCamera )
	{
		if ( IsRecordingCamera() )
		{
			// NOTE: This logic makes it so the steadycam passes true in here
			RecordCamera( log, pCamera, bCreateChannels, bLocalPlayer || !bBasePlayer );
		}
		else if ( m_bViewPlayerCam )
		{
			m_hCurrentCamera = NULL;
		}
	}

	if ( bRecordEntity )
	{
		if ( pSprite )
		{
			// TODO: unfortunately, sprites are an oddball case - need to treat this better -jd
			RecordSprite( log, pBaseEntity, pSprite, bCreateChannels );
		}
		else
		{
			RecordBaseEntity( log, pBaseEntity, bCreateChannels );
			if ( pAnimating )
			{
				RecordBaseAnimating( log, pAnimating, bCreateChannels, pBaseEntity->m_bVisible, pBaseEntity->m_bRecordFinalVisibleSample );
			}
			if ( pFlex )
			{
				RecordBaseFlex( log, pFlex, bCreateChannels, pBaseEntity->m_bVisible, pBaseEntity->m_bRecordFinalVisibleSample );
			}
			if ( pMonitor )
			{
				RecordMonitor( log, pMonitor, pBaseEntity, bCreateChannels );
			}
			if ( pPortal )
			{
				RecordPortal( log, pPortal, bCreateChannels );
			}
			if	( pGameKeyValues )
			{
				RecordGameKeyValues( log, pGameKeyValues, bCreateChannels );
			}
		}
	}

	if ( bCreateChannels )
	{
		unsigned short i = m_createdEntities.Find( hEntity );
		if ( i != m_createdEntities.InvalidIndex() )
		{
			CDmeChannel *pVisChannel = FindVisibilityChannel( log->hChannelsClip );
			if ( pVisChannel )
			{
				CDmeChannelsClip *pChannelsClip = log->hChannelsClip;

				// mark visibility log as being invisible at time - 1tms
				DmeTime_t seqTime = m_hCurrentMovie->ToChildMediaTime( time, false );
				DmeTime_t shotTime = m_hRecordingClip->ToChildMediaTime( seqTime, false );
				DmeTime_t chanTime = pChannelsClip->ToChildMediaTime( shotTime, false );

				pChannelsClip->SetStartTime( pChannelsClip->GetStartTime() - DMETIME_MINDELTA );
				pChannelsClip->SetTimeOffset( pChannelsClip->GetTimeOffset() - DMETIME_MINDELTA );
				pChannelsClip->SetDuration( pChannelsClip->GetDuration() + DMETIME_MINDELTA );

				CDmeBoolLog *pLog = static_cast< CDmeBoolLog* >( pVisChannel->GetLog() );
				pLog->SetKey( chanTime - DMETIME_MINDELTA, false );
			}

			m_createdEntities.RemoveAt( i );
		}
	}

	// clear teleported state - already taken care of it...
	log->bTeleported = false;
	log->bNoInterp = false;

	if ( log->m_bViewOverride )
	{
		// Marking entity for teleportation next frame, after having its view overriden
		log->bTeleported = true;
	}

	log->m_bViewOverride = false;
}

float ReadFloat( char *&buf )
{
	float f = *( float* )buf;
	buf += sizeof( float );
	return f;
}

int ReadInt( char *&buf )
{
	int i = *( int* )buf;
	buf += sizeof( int );
	return i;
}

void *ReadPtr( char *&buf)
{
	void *p = *( void** )buf;
	buf += sizeof( void* );
	return p;
}

template < class T >
void RecordValue( const char *pAttrName, CDmeChannelsClip *pChannelsClip, CDmElement *pElement, const T &value )
{
	if ( pElement->HasAttribute( pAttrName ) )
	{
		pElement->SetValue( pAttrName, value );
	}
	else
	{
		CreateRecordingChannel( pAttrName, pChannelsClip, pElement, pAttrName, value );
	}
}

void RecordFromKeyValues( KeyValues *pKV, CDmeMaterial *pMaterial, CDmeChannelsClip *pChannelsClip )
{
	for ( KeyValues *pValue = pKV->GetFirstValue(); pValue; pValue = pValue->GetNextValue() )
	{
		const char *pName = pValue->GetName();
		switch( pValue->GetDataType() )
		{
		case KeyValues::TYPE_INT:
			RecordValue( pName, pChannelsClip, pMaterial, pValue->GetInt() );
			break;
		case KeyValues::TYPE_FLOAT:
			RecordValue( pName, pChannelsClip, pMaterial, pValue->GetFloat() );
			break;
		case KeyValues::TYPE_STRING:
			{
				Vector2D vec2;
				Vector   vec3;
				Vector4D vec4;
				VMatrix matrix;
				float *m = matrix.Base();
				IMaterial *pMat;
				ITexture *pTex;

				const char *pData = pValue->GetString();
				if ( sscanf( pData, "vector2d: %f %f", &vec2.x, &vec2.y ) == 2 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, vec2 );
				}
				else if ( sscanf( pData, "vector3d: %f %f %f", &vec3.x, &vec3.y, &vec3.z ) == 3 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, vec3 );
				}
				else if ( sscanf( pData, "vector4d: %f %f %f %f", &vec4.x, &vec4.y, &vec4.z, &vec4.w ) == 4 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, vec4 );
				}
				else if ( sscanf( pData, "matrix: %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f",
					m, m+1, m+2, m+3, m+4, m+5, m+6, m+7, m+8, m+9, m+10, m+11, m+12, m+13, m+14, m+15 ) == 16 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, matrix );
				}
				else if ( sscanf( pData, "material: %x", &pMat ) == 1 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, pMat->GetName() );
				}
				else if ( sscanf( pData, "texture: %x", &pTex ) == 1 )
				{
					RecordValue( pName, pChannelsClip, pMaterial, pTex->GetName() );
				}
				else
				{
					RecordValue( pName, pChannelsClip, pMaterial, pData );
				}
			}
			break;
		default:
			Assert( 0 );
		}
	}
}

void CMovieDoc::MsgFunc_MaterialProxyState( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_MaterialProxyState", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( !IsRecordingGame() || IsPaused() || IsSuppressingRecording() )
		return;

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		m_materialEvents.AddToTail( std::make_pair( hEntity, msg->MakeCopy() ) );
		return;
	}

	DmeEntityLog_t search( hEntity );
	ushort index = m_entityLog.Find( &search );
	if ( index == m_entityLog.InvalidIndex() )
		return;

	DmeEntityLog_t *log = m_entityLog[ index ];
	Assert( log );
	if ( !log )
		return;

	CDmrElementArray<CDmeMaterial> materials( log->hModel, "materials", true );
	if ( !materials.IsValid() )
		return;

	int nCount = materials.Count();
	CDmeMaterial* pMaterial = NULL;
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeMaterial *pTestMaterial = materials[ i ];
		if ( pTestMaterial && !Q_stricmp( pTestMaterial->GetMaterialName(), msg->GetString( "mtlName", "" ) ) )
		{
			pMaterial = pTestMaterial;
			break;
		}
	}
	// Search the materials list for the specified material
	if ( !pMaterial )
	{
		pMaterial = CreateElement< CDmeMaterial >( "proxy material", log->hModel->GetFileId() );
		materials.AddToTail( pMaterial );
	}

	RecordFromKeyValues( msg, pMaterial, log->hChannelsClip );
}

void CMovieDoc::MsgFunc_EntityTeleported( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_EntityTeleported", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( !IsRecordingGame() || IsPaused() || IsSuppressingRecording() )
		return;

	DmeEntityLog_t search( hEntity );
	ushort index = m_entityLog.Find( &search );
	if ( index == m_entityLog.InvalidIndex() )
		return;

	DmeEntityLog_t *log = m_entityLog[ index ];
	Assert( log );
	if ( !log )
		return;

	EntityTeleportedRecordingState_t *pState = ( EntityTeleportedRecordingState_t* )msg->GetPtr( "state" );
	Assert( pState );

	log->bTeleported = pState->m_bTeleported;
	log->m_bViewOverride = pState->m_bViewOverride;
	log->m_vecOverride = pState->m_vecTo;
	log->m_qaOverride = pState->m_qaTo;
	log->teleportMatrix = pState->m_teleportMatrix;

	if ( log->hCamera.Get() )
	{
		// teleport weapons and viewmodels when player gets message
		for ( unsigned short i = m_entityLog.FirstPreorder(); i != m_entityLog.InvalidIndex(); i = m_entityLog.NextPreorder( i ) )
		{
			DmeEntityLog_t *pSiblingLog = m_entityLog[ i ];
			if ( pSiblingLog->hGroup == log->hGroup )
			{
				pSiblingLog->bTeleported = log->bTeleported;
				pSiblingLog->m_bViewOverride = log->m_bViewOverride;
				pSiblingLog->m_vecOverride = log->m_vecOverride;
				pSiblingLog->m_qaOverride = log->m_qaOverride;
				pSiblingLog->teleportMatrix = log->teleportMatrix;
			}
		}
	}
/*
	Quaternion quat;
	AngleQuaternion( pState->m_qaTo, quat );

	EntityTeleported( log, false, pState->m_vecTo, quat );
*/
}

void CMovieDoc::MsgFunc_EntityNoInterp( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_EntityNoInterp", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( !IsRecordingGame() || IsPaused() || IsSuppressingRecording() )
		return;

	DmeEntityLog_t search( hEntity );
	ushort index = m_entityLog.Find( &search );
	if ( index == m_entityLog.InvalidIndex() )
		return;

	DmeEntityLog_t *log = m_entityLog[ index ];
	Assert( log );
	if ( !log )
		return;

	log->bNoInterp = true;

	if ( log->hCamera.Get() )
	{
		// teleport weapons and viewmodels when player gets message
		for ( unsigned short i = m_entityLog.FirstPreorder(); i != m_entityLog.InvalidIndex(); i = m_entityLog.NextPreorder( i ) )
		{
			DmeEntityLog_t *pSiblingLog = m_entityLog[ i ];
			if ( pSiblingLog->hGroup == log->hGroup )
			{
				pSiblingLog->bNoInterp = true;
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Deal with non-interpolation of position + orientation
//-----------------------------------------------------------------------------
void CMovieDoc::EntityTeleported( DmeEntityLog_t *log, const Vector &currentOrigin, const Quaternion &currentRotation, const Vector *pPreTeleportOrigin, const Quaternion *pPreTeleportQuaternion, LogType_t logType )
{
	//The basic method of handling a teleportion is to have 2 keyframes side by side. The earlier with the pre-teleport value, the later with post-teleport
	CDmeTransform *pTransform = NULL;
	CDmeChannelsClip *pChannelsClip = NULL;

	switch( logType )
	{
	case LOG_ENTITY:
		pTransform = log->hModel->GetTransform();
		pChannelsClip = log->hChannelsClip;
		break;

	case LOG_CAMERA:
		pTransform = log->hCamera->GetTransform();
		pChannelsClip = log->hCameraChannelsClip;
		break;

	case LOG_MONITOR:
		pTransform = log->hMonitor->GetTransform();
		pChannelsClip = log->hMonitorChannelsClip;
		break;
	}

	if ( !pTransform || !pChannelsClip )
		return;

	DmeTime_t time = GetTime();
	DmeTime_t seqTime = m_hCurrentMovie->ToChildMediaTime( time, false );
	DmeTime_t shotTime = m_hRecordingClip->ToChildMediaTime( seqTime, false );
	DmeTime_t chanTime = pChannelsClip->ToChildMediaTime( shotTime, false );

	// Search channelsclip for channels that target transform
	int nCount = pChannelsClip->m_Channels.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeChannel *pChannel = pChannelsClip->m_Channels[i];
		if ( pChannel->GetToElement() != pTransform )
			continue;

		CDmeLog *pLog = pChannel->GetLog();
		CDmeLogLayer *pLogLayer = pLog->GetLayer( pLog->GetTopmostLayer() );
		int nLastKey = pLogLayer->GetKeyCount() - 1;
		
		//make absolutely sure that nLastKey is from a time prior to now
		while( (nLastKey >= 0) && pLogLayer->GetKeyTime( nLastKey ) >= chanTime )
		{
			--nLastKey;
		}

		if ( nLastKey < 0 )
			continue;

		if ( pLogLayer->IsA( "DmeQuaternionLogLayer" ) )
		{
			//add 2 keys. One at the current time with the current rotation, the other as close as possible before the current time with the old rotation
			CDmeQuaternionLogLayer *pQuatLogLayer = static_cast< CDmeQuaternionLogLayer* >( pLogLayer );
			Quaternion preValue = pPreTeleportQuaternion ? *pPreTeleportQuaternion : pQuatLogLayer->GetKeyValue( nLastKey );
			pQuatLogLayer->SetKey( chanTime - DmeTime_t::MinTimeDelta(), preValue, SEGMENT_NOINTERPOLATE ); //drop a key at minimum time delta before now, at previous position, and don't interpolate between then and now
			pQuatLogLayer->SetKey( chanTime, currentRotation ); //drop a key now at the current position where we can pick up interpolation again
		}
		else if ( pLogLayer->IsA( "DmeVector3LogLayer" ) )
		{
			//add 2 keys. One at the current time with the current position, the other as close as possible before the current time with the old position
			CDmeVector3LogLayer *pVectorLogLayer = static_cast< CDmeVector3LogLayer* >( pLogLayer );
			Vector preValue = pPreTeleportOrigin ? *pPreTeleportOrigin : pVectorLogLayer->GetKeyValue( nLastKey );
			pVectorLogLayer->SetKey( chanTime - DmeTime_t::MinTimeDelta(), preValue, SEGMENT_NOINTERPOLATE ); //drop a key at minimum time delta before now, at previous position, and don't interpolate between then and now
			pVectorLogLayer->SetKey( chanTime, currentOrigin ); //drop a key now at the current position where we can pick up interpolation again
		}
		else
		{
			Assert( 0 );
		}
	}
}

//-----------------------------------------------------------------------------
// Handle recording a base entity
//-----------------------------------------------------------------------------
void CMovieDoc::RecordBaseEntity( DmeEntityLog_t *log, BaseEntityRecordingState_t *pState, bool bCreateChannels )
{
	VPROF_BUDGET( "CMovieDoc::RecordBaseEntity", VPROF_BUDGETGROUP_TOOLS );

	int flags = pState->m_fEffects;
	bool bVisible = pState->m_bVisible;
	bool bRecordFinalVisibleSample = pState->m_bRecordFinalVisibleSample;

	const char *pClassName = clienttools->GetClassname( log->hEntity );
	if ( pClassName && V_strstr( pClassName, "GhostAnimating" ) )
	{
		flags &= ~EF_NOINTERP; // turn off NOINTERP for ghosts, since they're recreated whenever they teleport anyways
	}

	Vector origin = pState->m_vecRenderOrigin;
	QAngle angles = pState->m_vecRenderAngles;

	Quaternion quat;
	AngleQuaternion( angles, quat );

	if ( bCreateChannels )
	{
		CDmeTransform *pTransform = log->hModel->GetTransform();
		CreateRecordingChannel( "visible",		log->hChannelsClip, log->hModel, "visible",		bVisible ); 
		CreateRecordingChannel( "flags",		log->hChannelsClip, log->hModel, "flags",		flags );
		CreateRecordingChannel( "root_pos",		log->hChannelsClip, pTransform,  "position",	origin );
		CreateRecordingChannel( "root_rot",  	log->hChannelsClip, pTransform,  "orientation",	quat );

		CDmAttribute *pEffectsAttr = NULL;
		if ( pState->m_numEffects > 0 )
		{
			pEffectsAttr = log->hModel->AddAttribute( "effects", AT_ELEMENT_ARRAY );
		}
		for ( int i = 0; i < pState->m_numEffects; ++i )
		{
			EffectRecordingState_t &effect = pState->m_pEffects[ i ];

			char name[ 256 ];
			V_snprintf( name, sizeof( name ), "effect_%d", i );
			CDmElement *pEffect = CreateElement< CDmElement >( name, log->hModel->GetFileId() );
			CDmrElementArray<>( pEffectsAttr ).AddToTail( pEffect );

			pEffect->SetValue( "material", effect.m_pMaterialName );
			pEffect->SetValue( "attachment", effect.m_nAttachment );
			pEffect->SetValue( "viewmodel", !effect.m_bThirdPerson );

			V_snprintf( name, sizeof( name ), "visible_%d", i );
			CreateRecordingChannel( name, log->hChannelsClip, pEffect, "visible", effect.m_bVisible );

			V_snprintf( name, sizeof( name ), "color_%d", i );
			CreateRecordingChannel( name, log->hChannelsClip, pEffect, "color", effect.m_Color );

			V_snprintf( name, sizeof( name ), "scale_%d", i );
			CreateRecordingChannel( name, log->hChannelsClip, pEffect, "scale", effect.m_Scale );

			V_snprintf( name, sizeof( name ), "attachmentPos_%d", i );
			CreateRecordingChannel( name, log->hChannelsClip, pEffect, "attachmentPos", effect.m_vecAttachment );
		}
	}
	else
	{
		Assert( log->hModel->IsA< CDmeGameModel >() );
		CDmeGameModel *pModel = CastElement< CDmeGameModel >( log->hModel.Get() );

		// set base entity state
		pModel->SetVisible( bVisible );
		pModel->SetFlags( flags );

		// NOTE: This is necessary to allow puppets to hold the last position before they became invisible
		// Otherwise they will interpolate to possibly bogus states that should never have been
		// seen in the game because they were invisible at the time
		if ( bVisible || bRecordFinalVisibleSample )
		{
			CDmeTransform *pTransform = log->hModel->GetTransform();
			pTransform->SetPosition( origin );
			pTransform->SetOrientation( quat );

			CDmAttribute *pEffectsAttr = log->hModel->GetAttribute( "effects" );
			if ( pEffectsAttr )
			{
				CDmrElementArray<> effects( pEffectsAttr );
				for ( int i = 0; i < pState->m_numEffects; ++i )
				{
					EffectRecordingState_t &effect = pState->m_pEffects[ i ];
					CDmElement *pEffect = effects[ i ];

					pEffect->SetValue( "visible", effect.m_bVisible );
					pEffect->SetValue( "color", effect.m_Color );
					pEffect->SetValue( "scale", effect.m_Scale );
					pEffect->SetValue( "attachmentPos", effect.m_vecAttachment );
				}
			}

			if ( log->bNoInterp )
			{
				EntityTeleported( log, origin, quat, NULL, NULL, LOG_ENTITY );
			}
			else if ( log->bTeleported )
			{
				// calculate pre-teleportation values for origin and angles
				matrix3x4_t invTeleportMatrix;
				MatrixInvert( log->teleportMatrix, invTeleportMatrix );

				Vector preTeleportOrigin;
				VectorTransform( origin, invTeleportMatrix, preTeleportOrigin );
				QAngle preTeleportAngles = TransformAnglesToWorldSpace( angles, invTeleportMatrix );
				Quaternion preTeleportQuat;
				AngleQuaternion( preTeleportAngles, preTeleportQuat );

				EntityTeleported( log, origin, quat, &preTeleportOrigin, &preTeleportQuat, LOG_ENTITY );
			}
		}
	}
}

void CreateBoneChannels( DmeEntityLog_t *log, CBoneList *pBoneList )
{
	VPROF_BUDGET( "CMovieDoc::CreateBoneChannels", VPROF_BUDGETGROUP_TOOLS );

	// get model info
	const char *pModelName = log->hModel->GetValueString( "modelName" );
	const model_t *model = modelinfoclient->FindOrLoadModel( pModelName );
	if ( model == NULL )
	{
		Msg( "LogBones: unable to find model %s for entity %x\n", pModelName, log->hEntity );
		return;
	}
	studiohdr_t *hdr = modelinfoclient->GetStudiomodel( model );

	Assert( log->hModel->IsA< CDmeGameModel >() );
	CDmeGameModel *pDmeGameModel = CastElement< CDmeGameModel >( log->hModel );

	// create, connect and cache each bone's pos and rot channels
	char name[ 256 ];
	int bn = pBoneList->m_nBones;
	Assert( bn == hdr->numbones );
	pDmeGameModel->AddBones( hdr, 0, bn );
	for ( int bi = 0; bi < bn; ++bi )
	{
		const char *pBoneName = hdr->pBone( bi )->pszName();
		CDmeTransform *pTransform = pDmeGameModel->GetBone( bi );
		Q_snprintf( name, sizeof( name ), "%s_p", pBoneName );
		CreateRecordingChannel( name, log->hChannelsClip, pTransform, "position",	 pBoneList->m_vecPos [ bi ] );
		Q_snprintf( name, sizeof( name ), "%s_o", pBoneName );
		CreateRecordingChannel( name, log->hChannelsClip, pTransform, "orientation", pBoneList->m_quatRot[ bi ] );
	}
}

void CMovieDoc::RecordBaseAnimating( DmeEntityLog_t *log, BaseAnimatingRecordingState_t *pAnimating, bool bCreateChannels, bool bIsVisible, bool bRecordFinalVisibleSample )
{
	VPROF_BUDGET( "CMovieDoc::RecordBaseAnimating", VPROF_BUDGETGROUP_TOOLS );

	CBoneList *pBoneList = pAnimating->m_pBoneList;

	if ( bCreateChannels )
	{
		CreateRecordingChannel( "skin",		log->hChannelsClip, log->hModel, "skin", pAnimating->m_nSkin );
		CreateRecordingChannel( "body",		log->hChannelsClip, log->hModel, "body", pAnimating->m_nBody );
		CreateRecordingChannel( "sequence",	log->hChannelsClip, log->hModel, "sequence", pAnimating->m_nSequence );
		if ( pBoneList )
		{
			CreateBoneChannels( log, pBoneList );
		}
	}
	else if ( bIsVisible || bRecordFinalVisibleSample )
	{
		// NOTE: The visibility check is necessary to allow puppets to hold the 
		// last position before they became invisible. Otherwise they will interpolate 
		// to possibly bogus states that should never have been seen in the game because
		// they were invisible at the time

		Assert( log->hModel->IsA< CDmeGameModel >() );
		CDmeGameModel *pModel = CastElement< CDmeGameModel >( log->hModel.Get() );

		pModel->SetSkin( pAnimating->m_nSkin );
		pModel->SetBody( pAnimating->m_nBody );
		pModel->SetSequence( pAnimating->m_nSequence );

		if ( pBoneList )
		{
			Assert( uint( pBoneList->m_nBones ) == pModel->NumBones() );

			uint bn = MIN( uint( pBoneList->m_nBones ), pModel->NumBones() );

#ifdef _DEBUG
			// get model info
			const char *pModelName = log->hModel->GetValueString( "modelName" );
			const model_t *model = modelinfoclient->FindOrLoadModel( pModelName );
			if ( model == NULL )
			{
				Msg( "LogBones: unable to find model %s for entity %x\n", pModelName, log->hEntity );
				return;
			}
			else
			{
				studiohdr_t *hdr = modelinfoclient->GetStudiomodel( model );
				Assert( bn == uint( hdr->numbones ) );
			}
#endif // _DEBUG

			for ( uint bi = 0; bi < bn; ++bi )
			{
				pModel->SetBone( bi, pBoneList->m_vecPos[ bi ], pBoneList->m_quatRot[ bi ] );
			}
		}
	}
}

void CMovieDoc::RecordBaseFlex( DmeEntityLog_t *log, BaseFlexRecordingState_t *pFlex, bool bCreateChannels, bool bIsVisible, bool bRecordFinalVisibleSample )
{
	VPROF_BUDGET( "CMovieDoc::RecordBaseFlex", VPROF_BUDGETGROUP_TOOLS );

	Assert( log->hModel->IsA< CDmeGameModel >() );
	CDmeGameModel *pModel = CastElement< CDmeGameModel >( log->hModel.Get() );

	Vector vViewTarget;
	matrix3x4_t rootXform;
	pModel->GetTransform()->GetTransform( rootXform );
	VectorITransform( pFlex->m_vecViewTarget, rootXform, vViewTarget );

	if ( bCreateChannels )
	{
		pModel->SetNumFlexWeights( pFlex->m_nFlexCount );

		const char *pModelName = log->hModel->GetValueString( "modelName" );
		char basename[ 256 ];
		CleanupModelName( basename, sizeof( basename ), pModelName );

		// get model info
		studiohdr_t *hdr = NULL;
		const model_t *model = modelinfoclient->FindOrLoadModel( pModelName );
		if ( model ) 
		{
			hdr = modelinfoclient->GetStudiomodel( model );
		}

		CDmAttribute *pViewTargetDagAttr = pModel->AddAttributeElement< CDmeDag >( "viewTargetDag" );
		Assert( pViewTargetDagAttr );
		if ( pViewTargetDagAttr )
		{
			CDmeDag *pViewTargetDag = pViewTargetDagAttr->GetValueElement< CDmeDag >();
			if ( !pViewTargetDag )
			{
				pViewTargetDag = CreateElement< CDmeDag >( "viewTarget", pModel->GetFileId() );
				pViewTargetDag->GetTransform()->SetName( "viewTarget" );
				pViewTargetDagAttr->SetValue( pViewTargetDag );
			}

			CreateRecordingChannel( "viewTarget", log->hChannelsClip, pViewTargetDag->GetTransform(), "position", vViewTarget );
		}

		char name[256];
		for ( uint fi = 0; fi < uint( pFlex->m_nFlexCount ); ++fi )
		{
			// create, connect and cache flex channel
			const char *globalName = clienttools->GetGlobalFlexControllerName( fi );
			if ( globalName && globalName[ 0 ] )
			{
				CDmeGlobalFlexControllerOperator *pFlexController = pModel->AddGlobalFlexController( globalName, fi );

				Q_snprintf( name, sizeof( name ), "flex %d [%s]", fi, globalName );
				CreateRecordingChannel( name, log->hChannelsClip, pFlexController, "flexWeight", pFlex->m_pDestWeight[ fi ] );
			}
		}
	}
	else if ( bIsVisible || bRecordFinalVisibleSample )
	{
		// NOTE: The visibility check is necessary to allow puppets to hold the 
		// last position before they became invisible. Otherwise they will interpolate 
		// to possibly bogus states that should never have been seen in the game because
		// they were invisible at the time

#ifdef _DEBUG
		if ( uint( pFlex->m_nFlexCount ) != pModel->NumFlexWeights() )
		{
			const char *pModelName = pModel->GetValueString( "modelName" );
			Msg( "entity %s with %d flexes getting a message with %d flexes\n",
				pModelName, pModel->NumFlexWeights(), pFlex->m_nFlexCount );
			return;
		}
#endif _DEBUG

		uint nFlexControllers = pModel->NumGlobalFlexControllers();
		for ( uint fi = 0; fi < nFlexControllers; ++fi )
		{
			CDmeGlobalFlexControllerOperator *pFlexController = pModel->GetGlobalFlexController( fi );
			int nGlobalIndex = pFlexController->GetGlobalIndex();

			Assert( nGlobalIndex < pFlex->m_nFlexCount );
			if ( nGlobalIndex >= pFlex->m_nFlexCount )
				continue;

			pFlexController->SetWeight( pFlex->m_pDestWeight[ nGlobalIndex ] );
		}

		CDmeDag *pViewTargetDag = pModel->GetValueElement< CDmeDag >( "viewTargetDag" );
		Assert( pViewTargetDag );
		if ( pViewTargetDag )
		{
			CDmeTransform *pTransform = pViewTargetDag->GetTransform();
			Assert( pTransform );
			if ( pTransform )
			{
				pTransform->SetPosition( vViewTarget );
			}
		}
	}
}

enum RemovalFilter_t
{
	RF_CHANNELSCLIP,
	RF_TRACK,
	RF_TRACKGROUP,
};

void RemoveChannelsClipIfEmpty( CDmeChannelsClip *pChannelsClip, RemovalFilter_t filter )
{
	if ( !pChannelsClip )
		return;

	if ( pChannelsClip->m_Channels.Count() > 0 )
		return;

	CDmeTrack *pTrack = GetParentTrack( pChannelsClip );
	pTrack->RemoveClip( pChannelsClip );

	if ( filter == RF_CHANNELSCLIP )
		return;

	if ( pTrack->GetClipCount() > 0 )
		return;

	CDmeTrackGroup *pTrackGroup = GetParentTrackGroup( pTrack );
	pTrackGroup->RemoveTrack( pTrack );

	if ( filter == RF_TRACK )
		return;
	Assert( filter == RF_TRACKGROUP );

	if ( pTrackGroup->GetTrackCount() > 0 )
		return;

	CDmeFilmClip *pClip = GetParentClip( pTrackGroup );
	pClip->RemoveTrackGroup( pTrackGroup );
}

template < class T >
CDmeChannel *PrepareRecordingChannel( const char *pName, CDmeChannelsClip *pChannelsClip, CDmElement *pElement, const char *pAttrName, const T &value )
{
	CDmeChannel *pChannel = FindChannel( pChannelsClip, pElement, pAttrName );
	if ( !pChannel )
		return CreateRecordingChannel( pName, pChannelsClip, pElement, pAttrName, value );

	pChannel->SetMode( CM_RECORD );
	pChannel->SetValueOnInput( value );
	return pChannel;
}

CDmeChannel *FindPreScaledChannel( CDmeChannelsClip *pChannelsClip, const char *pAttrName, CDmElement *pElement )
{
	CDmeChannel *pScaledChannel = FindChannel( pChannelsClip, pElement, pAttrName );
	if ( !pScaledChannel )
		return NULL;

	CDmeExpressionOperator *pExprOp = CastElement< CDmeExpressionOperator >( pScaledChannel->GetFromElement() );
	if ( !pExprOp )
		return NULL;

	return FindChannel( pChannelsClip, pExprOp, "value" );
}

void CMovieDoc::RecordCamera( DmeEntityLog_t *log, CameraRecordingState_t *pCamera, bool bCreateChannels, bool bLocalPlayer )
{
	VPROF_BUDGET( "CMovieDoc::RecordCamera", VPROF_BUDGETGROUP_TOOLS );

	if ( log->m_bViewOverride )
	{
		pCamera->m_vecEyePosition = log->m_vecOverride;
		pCamera->m_vecEyeAngles = log->m_qaOverride;
	}

	matrix3x4_t angToWorld, worldToParent, parentToWorld, localMatrix;
	log->hCamera->GetParentWorldMatrix( parentToWorld );
	MatrixInvert( parentToWorld, worldToParent );
	AngleMatrix( pCamera->m_vecEyeAngles, pCamera->m_vecEyePosition, angToWorld );
	ConcatTransforms( worldToParent, angToWorld, localMatrix );
	Vector eyepos;
	QAngle eyeang;
	MatrixAngles( localMatrix, eyeang, eyepos );

	Quaternion eyequat;
	AngleQuaternion( eyeang, eyequat );

	Assert( log->hCamera.Get() != NULL );
	CDmeTransform *pTransform = log->hCamera->GetTransform();

	bool bRecordingPos = m_cameraPosRecordMode == RM_RECORDING_GAME || !bLocalPlayer;
	bool bRecordingRot = m_cameraRotRecordMode == RM_RECORDING_GAME || !bLocalPlayer;
	bool bRecordingFov = m_cameraFovRecordMode == RM_RECORDING_GAME || !bLocalPlayer;

	if ( bCreateChannels )
	{
		CDmeTransform *pTransform = log->hCamera->GetTransform();

		if ( bRecordingPos )
		{
			PrepareRecordingChannel( "eyepos", log->hCameraChannelsClip, pTransform, "position", eyepos );
		}

		if ( bRecordingRot )
		{
			PrepareRecordingChannel( "angles", log->hCameraChannelsClip, pTransform, "orientation", eyequat );
		}

		if ( bRecordingFov )
		{
			bool bConvertedFromAnimSet = false;
			if ( log->m_hCameraAnimationSet )
			{
				CDmeChannel *pPreScaledChannel = FindPreScaledChannel( log->hCameraChannelsClip, "fieldOfView", log->hCamera );
				if ( pPreScaledChannel )
				{
					ConvertScaledAnimsetChannelToRecordingChannel( pPreScaledChannel );
					pPreScaledChannel->SetValueOnInput( pCamera->m_flFOV );
					bConvertedFromAnimSet = true;
				}
			}
			if ( !bConvertedFromAnimSet )
			{
				PrepareRecordingChannel( "fov", log->hCameraChannelsClip, log->hCamera, "fieldOfView", pCamera->m_flFOV );
			}
		}

		if( bLocalPlayer )
		{
			CreateRecordingChannel( "eyeIsPortalled", log->hCameraChannelsClip, log->hCamera, "eyeIsPortalled", pCamera->m_bPlayerEyeIsPortalled );
		}
	}
	else
	{
		if ( log->m_hCameraAnimationSet )
		{
			if ( bRecordingPos || bRecordingRot )
			{
				CDmElement *pControl = log->m_hCameraAnimationSet->FindControl( "transform" );
				CDmeTransformControl *pTransformControl = CastElement< CDmeTransformControl >( pControl );
				if ( pTransformControl )
				{
					if ( bRecordingPos )
					{
						pTransformControl->SetPosition( eyepos );
					}

					if ( bRecordingRot )
					{
						pTransformControl->SetOrientation( eyequat );
					}
				}
			}

			if ( bRecordingFov )
			{
				CDmElement *pFOVControl = log->m_hCameraAnimationSet->FindControl( "fieldOfView" );
				pFOVControl->SetValue( "value", pCamera->m_flFOV );
			}
		}
		else
		{
			if ( bRecordingPos )
			{
				pTransform->SetPosition( eyepos );
			}

			if ( bRecordingRot )
			{
				pTransform->SetOrientation( eyequat );
			}

			if ( bRecordingFov )
			{
				log->hCamera->SetFOVx( pCamera->m_flFOV );
			}
		}

		if( bLocalPlayer )
		{
			log->hCamera->SetValue( "eyeIsPortalled", pCamera->m_bPlayerEyeIsPortalled );
		}

		if ( log->bNoInterp )
		{
			EntityTeleported( log, eyepos, eyequat, NULL, NULL, LOG_CAMERA );
		}
		else if ( log->bTeleported )
		{
			// calculate pre-teleportation values for origin and angles
			matrix3x4_t invTeleportMatrix;
			MatrixInvert( log->teleportMatrix, invTeleportMatrix );

			Vector preTeleportOrigin;
			VectorTransform( pCamera->m_vecEyePosition, invTeleportMatrix, preTeleportOrigin );

			QAngle preTeleportAngles = TransformAnglesToWorldSpace( pCamera->m_vecEyeAngles, invTeleportMatrix );
			Quaternion preTeleportQuat;
			AngleQuaternion( preTeleportAngles, preTeleportQuat );

			EntityTeleported( log, eyepos, eyequat, &preTeleportOrigin, &preTeleportQuat, LOG_CAMERA );
		}
	}
}


//-----------------------------------------------------------------------------
// Record the monitor state 
//-----------------------------------------------------------------------------
void CMovieDoc::RecordMonitor( DmeEntityLog_t *log, MonitorRecordingState_t *pMonitor, BaseEntityRecordingState_t *pBaseEntity, bool bCreateChannels )
{
	VPROF_BUDGET( "CMovieDoc::RecordMonitor", VPROF_BUDGETGROUP_TOOLS );

	// Create the active monitor channel
	if ( !m_pRecordedActiveMonitorChannelsClip )
	{
		// Create the channels clip, add it to the recording clip
		m_pRecordedActiveMonitorChannelsClip = CreateElement<CDmeChannelsClip>( "ActiveMonitor_ChannelsClip", GetFileId() );
		LogTimeHelper( m_pRecordedActiveMonitorChannelsClip, m_hRecordingClip, m_hCurrentMovie, GetTime(), m_bRecordingIntoClip );
		CreateRecordingChannel( "activeMonitor", m_pRecordedActiveMonitorChannelsClip, m_hRecordingClip, "activeMonitor", -1 );
	}

	Quaternion eyequat;
	AngleQuaternion( pBaseEntity->m_vecRenderAngles, eyequat );

	if ( bCreateChannels )
	{
		CDmeTransform *pTransform = log->hMonitor->GetTransform();

		CreateRecordingChannel( "eyepos", log->hMonitorChannelsClip, pTransform, "position", pBaseEntity->m_vecRenderOrigin );
		CreateRecordingChannel( "angles", log->hMonitorChannelsClip, pTransform, "orientation", eyequat );
		CreateRecordingChannel( "fov", log->hMonitorChannelsClip, log->hMonitor, "fieldOfView", pMonitor->m_flFOV );
	}
	else
	{
		// set monitor state
		Assert( log->hMonitor.Get() != NULL );
		CDmeTransform *pTransform = log->hMonitor->GetTransform();
		 
		pTransform->SetPosition( pBaseEntity->m_vecRenderOrigin );
		pTransform->SetOrientation( eyequat );
		log->hMonitor->SetFOVx( pMonitor->m_flFOV );

		if ( log->bNoInterp )
		{
			EntityTeleported( log, pBaseEntity->m_vecRenderOrigin, eyequat, NULL, NULL, LOG_MONITOR );
		}
		else if ( log->bTeleported )
		{
			// calculate pre-teleportation values for origin and angles
			matrix3x4_t invTeleportMatrix;
			MatrixInvert( log->teleportMatrix, invTeleportMatrix );

			Vector preTeleportOrigin;
			VectorTransform( pBaseEntity->m_vecRenderOrigin, invTeleportMatrix, preTeleportOrigin );

			QAngle preTeleportAngles = TransformAnglesToWorldSpace( pBaseEntity->m_vecRenderAngles, invTeleportMatrix );
			Quaternion preTeleportQuat;
			AngleQuaternion( preTeleportAngles, preTeleportQuat );

			EntityTeleported( log, pBaseEntity->m_vecRenderOrigin, eyequat, &preTeleportOrigin, &preTeleportQuat, LOG_MONITOR );
		}
	}

	Assert( m_pRecordedActiveMonitorChannelsClip );
	LogTimeHelper( m_pRecordedActiveMonitorChannelsClip, m_hRecordingClip, m_hCurrentMovie, GetTime(), m_bRecordingIntoClip );
	if ( m_hRecordingClip->GetMonitorCamera() == log->hMonitor )
	{
		if ( !pMonitor->m_bActive )
		{
			m_hRecordingClip->SelectMonitorCamera( NULL );
		}
	}
	else
	{
		if ( pMonitor->m_bActive )
		{
			m_hRecordingClip->SelectMonitorCamera( log->hMonitor );
		}
	}
}


//-----------------------------------------------------------------------------
// Record the portal state 
//-----------------------------------------------------------------------------
void CMovieDoc::RecordPortal( DmeEntityLog_t *log, PortalRecordingState_t *pPortal, bool bCreateChannels )
{
	VPROF_BUDGET( "CMovieDoc::RecordPortal", VPROF_BUDGETGROUP_TOOLS );

	if ( bCreateChannels )
	{
		CreateRecordingChannel( "staticAmount",				log->hChannelsClip, log->hPortal, "staticAmount",	pPortal->m_fStaticAmount );
		CreateRecordingChannel( "secondaryStaticAmount",	log->hChannelsClip, log->hPortal, "secondaryStaticAmount",	pPortal->m_fSecondaryStaticAmount );
		CreateRecordingChannel( "openAmount",				log->hChannelsClip, log->hPortal, "openAmount",		pPortal->m_fOpenAmount );
		CreateRecordingChannel( "halfWidth",				log->hChannelsClip, log->hPortal, "halfWidth",		pPortal->m_fHalfWidth );
		CreateRecordingChannel( "halfHeight",				log->hChannelsClip, log->hPortal, "halfHeight",		pPortal->m_fHalfHeight );
		CreateRecordingChannel( "portalId",					log->hChannelsClip, log->hPortal, "portalId",		pPortal->m_nPortalId );
		CreateRecordingChannel( "linkedPortalId",			log->hChannelsClip, log->hPortal, "linkedPortalId",	pPortal->m_nLinkedPortalId );
		CreateRecordingChannel( "isPortal2",				log->hChannelsClip, log->hPortal, "isPortal2",		pPortal->m_bIsPortal2 );
		CreateRecordingChannel( "portalType",				log->hChannelsClip, log->hPortal, "portalType",		pPortal->m_portalType );
	}
	else
	{
		// set portal state
		Assert( log->hPortal->IsA< CDmeGamePortal >() );
		CDmeGamePortal *pGamePortal = CastElement< CDmeGamePortal >( log->hPortal );
		pGamePortal->m_flStaticAmount = pPortal->m_fStaticAmount;
		pGamePortal->m_flSecondaryStaticAmount = pPortal->m_fSecondaryStaticAmount;
		pGamePortal->m_flOpenAmount = pPortal->m_fOpenAmount;
		pGamePortal->m_flHalfWidth = pPortal->m_fHalfWidth;
		pGamePortal->m_flHalfHeight = pPortal->m_fHalfHeight;
		pGamePortal->m_nPortalId = pPortal->m_nPortalId;
		pGamePortal->m_nLinkedPortalId = pPortal->m_nLinkedPortalId;
		pGamePortal->m_bIsPortal2 = pPortal->m_bIsPortal2;
		pGamePortal->m_PortalType = pPortal->m_portalType;
	}
}

void CreateKeyValueRecordingChannels( KeyValues *pKeyValues, CDmeChannelsClip *pChannelsClip, CDmElement *pElement )
{
	for( KeyValues *pKVIter = pKeyValues->GetFirstSubKey(); pKVIter != NULL; pKVIter = pKVIter->GetNextKey() )
	{
		const char *szName = pKVIter->GetName();
		switch( pKVIter->GetDataType() )
		{
		case KeyValues::TYPE_NONE:
			{
				//add sub-keys
				CDmElement *pChild = CreateElement<CDmElement>( szName, pChannelsClip->GetFileId() );
				pElement->SetValue( szName, pChild, true );
				
				CreateKeyValueRecordingChannels( pKVIter, pChannelsClip, pChild ); //recurse in
				break;
			}

		case KeyValues::TYPE_STRING:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetString() );
				break;
			}

		/*case KeyValues::TYPE_WSTRING:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetWString() );
				break;
			}*/

		case KeyValues::TYPE_INT:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetInt() );
				break;
			}

		/*case KeyValues::TYPE_UINT64:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetUint64() );
				break;
			}*/

		case KeyValues::TYPE_FLOAT:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetFloat() );
				break;
			}

		case KeyValues::TYPE_COLOR:
			{
				CreateRecordingChannel( szName, pChannelsClip, pElement, szName, pKVIter->GetColor() );
				break;
			}

		default:
			AssertMsg( false, "Unhandled type" );
		};
	}
}


void RecordKeyValues( KeyValues *pKeyValues, CDmElement *pElement )
{
	for( KeyValues *pKVIter = pKeyValues->GetFirstSubKey(); pKVIter != NULL; pKVIter = pKVIter->GetNextKey() )
	{
		const char *szName = pKVIter->GetName();
		switch( pKVIter->GetDataType() )
		{
		case KeyValues::TYPE_NONE:
			{
				//recurse sub-keys
				CDmAttribute *pChildAttr = pElement->GetAttribute( szName, AT_ELEMENT );
				if( pChildAttr )
				{
					RecordKeyValues( pKVIter, pChildAttr->GetValueElement<CDmElement>() );
				}

				break;
			}

		case KeyValues::TYPE_STRING:
			{
				pElement->SetValue( szName, pKVIter->GetString(), false  );
				break;
			}

		/*case KeyValues::TYPE_WSTRING:
			{
				pElement->SetValue( szName, pKVIter->GetWString(), false  );
				break;
			}*/

		case KeyValues::TYPE_INT:
			{
				pElement->SetValue( szName, pKVIter->GetInt(), false );
				break;
			}

		/*case KeyValues::TYPE_UINT64:
			{
				pElement->SetValue( szName, pKVIter->GetUint64(), false );
				break;
			}*/

		case KeyValues::TYPE_FLOAT:
			{
				pElement->SetValue( szName, pKVIter->GetFloat(), false );
				break;
			}

		case KeyValues::TYPE_COLOR:
			{
				pElement->SetValue( szName, pKVIter->GetColor(), false );
				break;
			}

		default:
			AssertMsg( false, "Unhandled type" );
		};
	}
}

void CMovieDoc::RecordGameKeyValues( DmeEntityLog_t *log, KeyValues *pGameKeyValues, bool bCreateChannels )
{
	VPROF_BUDGET( "CMovieDoc::RecordGameKeyValues", VPROF_BUDGETGROUP_TOOLS );
	
	if ( bCreateChannels )
	{
		CreateKeyValueRecordingChannels( pGameKeyValues, log->hChannelsClip, log->hKeyValues );
	}
	else
	{
		RecordKeyValues( pGameKeyValues, log->hKeyValues );
	}
}

void ReconstructGameKeyValues( KeyValues *pKVWrite, CDmElement *pElement )
{
	for( CDmAttribute *pAttributeIterator = pElement->FirstAttribute(); pAttributeIterator != NULL; pAttributeIterator = pAttributeIterator->NextAttribute() )
	{
		switch( pAttributeIterator->GetType() )
		{
		case AT_ELEMENT:
			{
				//recurse into more attributes
				CDmElement *pChildElement = pAttributeIterator->GetValueElement<CDmElement>();
				if( pChildElement )
				{
					KeyValues *pChildKV = pKVWrite->FindKey( pAttributeIterator->GetName(), true );
					ReconstructGameKeyValues( pChildKV, pChildElement );
				}
				break;
			}


		case AT_STRING:
			{
				pKVWrite->SetString( pAttributeIterator->GetName(), pAttributeIterator->GetValueString() );
				break;
			}

		case AT_INT:
			{
				pKVWrite->SetInt( pAttributeIterator->GetName(), pAttributeIterator->GetValue<int>() );
				break;
			}

		case AT_FLOAT:
			{
				pKVWrite->SetFloat( pAttributeIterator->GetName(), pAttributeIterator->GetValue<float>() );
				break;
			}

		case AT_COLOR:
			{
				pKVWrite->SetColor( pAttributeIterator->GetName(), pAttributeIterator->GetValue<Color>() );
				break;
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Update game portal state
//-----------------------------------------------------------------------------
void CMovieDoc::UpdateGameKeyValueState( )
{
	KeyValues *pGameKeyValuesMessage = new KeyValues( "Game Entity KeyValues" );
	int nCount = m_GameEntityKeyValues.Count();
	matrix3x4_t *pEntityToWorld = (matrix3x4_t*)_alloca( nCount * sizeof(matrix3x4_t) );

	for ( int i = 0; i < nCount; ++i )
	{
		GameEntityKeyValuesRecords_t &kvRecord = m_GameEntityKeyValues[ i ];
		CDmElement *pGameEntityKeyValues = GetElement< CDmElement >( kvRecord.kvElement );
		if ( !pGameEntityKeyValues )
			continue;

		// Check for visibility
		bool bIsVisible = true;

		// Compute a matrix that goes from portal to root in the scene
		matrix3x4_t dagToParent, temp;
		SetIdentityMatrix( pEntityToWorld[i] );
		CDmeDag* pCurrent = GetElement< CDmeDag >( kvRecord.parentDag );
		bool bSetGameModel = false;
		CDmeDag *pOwnerGameModel = NULL;
		while ( pCurrent )
		{
			if ( !pCurrent->IsVisible() )
			{
				bIsVisible = false;
				break;
			}

			pCurrent->GetTransform()->GetTransform( dagToParent );
			ConcatTransforms( pEntityToWorld[i], dagToParent, temp );
			MatrixCopy( temp, pEntityToWorld[i] );
			
			const static CUtlSymbolLarge symChildren = g_pDataModel->GetSymbol( "children" );
			pCurrent = FindReferringElement<CDmeDag>( pCurrent, symChildren );
			if ( !bSetGameModel )
			{
				bSetGameModel = true;
				pOwnerGameModel = CastElement<CDmeGameModel>( pCurrent );
			}
		}

		if ( !bIsVisible )
			continue;

		KeyValues *kv = pGameKeyValuesMessage->CreateNewKey( );
		kv->SetPtr( "worldTransform", &pEntityToWorld[i] );

		ReconstructGameKeyValues( kv, pGameEntityKeyValues );
	}

	clienttools->PostToolMessage( pGameKeyValuesMessage );
	pGameKeyValuesMessage->deleteThis();
}

void CMovieDoc::RecordSprite( DmeEntityLog_t *log, BaseEntityRecordingState_t *pBaseEntity, SpriteRecordingState_t *pSprite, bool bCreateChannels )
{
	VPROF_BUDGET( "CMovieDoc::RecordSprite", VPROF_BUDGETGROUP_TOOLS );

	// copies from base entity
	Quaternion quat;
	AngleQuaternion( pBaseEntity->m_vecRenderAngles, quat );

	if ( bCreateChannels )
	{
		CDmeTransform *pTransform = log->hModel->GetTransform();
		CreateRecordingChannel( "visible",		log->hChannelsClip, log->hModel, "visible",		pBaseEntity->m_bVisible );
		CreateRecordingChannel( "root_pos",		log->hChannelsClip, pTransform,  "position",	pBaseEntity->m_vecRenderOrigin );
		CreateRecordingChannel( "root_rot",		log->hChannelsClip, pTransform,  "orientation",	quat );

		CreateRecordingChannel( "frame",		log->hChannelsClip, log->hModel, "frame",		pSprite->m_flFrame );
		CreateRecordingChannel( "rendermode",	log->hChannelsClip, log->hModel, "rendermode",	pSprite->m_nRenderMode );
		CreateRecordingChannel( "renderfx",		log->hChannelsClip, log->hModel, "renderfx",	pSprite->m_nRenderFX );
		CreateRecordingChannel( "renderscale",	log->hChannelsClip, log->hModel, "renderscale",	pSprite->m_flRenderScale );
		CreateRecordingChannel( "proxyRadius",	log->hChannelsClip, log->hModel, "proxyRadius",	pSprite->m_flProxyRadius );
		CreateRecordingChannel( "color",		log->hChannelsClip, log->hModel, "color",		pSprite->m_Color );
	}
	else
	{
		// set sprite state
		Assert( log->hModel->IsA< CDmeGameSprite >() );
		CDmeGameSprite *pModel = CastElement< CDmeGameSprite >( log->hModel );

		pModel->SetState( pBaseEntity->m_bVisible, pSprite->m_flFrame, pSprite->m_nRenderMode, pSprite->m_flProxyRadius,
			pSprite->m_nRenderFX, pSprite->m_flRenderScale, pBaseEntity->m_vecRenderOrigin, quat, pSprite->m_Color );
	}
}


//-----------------------------------------------------------------------------
// Fixup keyvalues for particle system recording
//-----------------------------------------------------------------------------
void CMovieDoc::FixupParticleSystemEntKeyValues( KeyValues *msg )
{
	// NOTE: This has to be done now because we actually create the
	// particle systems after the particle systems have completed rendering.
	// At that time, the entity to which they were attached may have been
	// deleted, so we can no longer resolve the entindex into a toolhandle.
	for ( KeyValues *pSubKey = msg->GetFirstSubKey(); pSubKey; pSubKey = pSubKey->GetNextKey() )
	{
		if ( pSubKey->GetDataType() == KeyValues::TYPE_NONE )
		{
			FixupParticleSystemEntKeyValues( pSubKey );
			continue;
		}

		// PTR-typed keys are entindices
		if ( pSubKey->GetDataType() == KeyValues::TYPE_PTR )
		{
			int nEntIndex = (int)pSubKey->GetPtr();
			const char *pName = pSubKey->GetName();
			if ( nEntIndex <= 0 )
			{
				msg->SetPtr( pName, NULL );
				continue;
			}

			int nWeaponIndex = clienttools->GetOwningWeaponEntIndex( nEntIndex );
			if ( nWeaponIndex >= 0 )
			{
				nEntIndex = nWeaponIndex;
			}

			CDmeDag *pGameModel = FindGameModel( nEntIndex );
			msg->SetPtr( pName, pGameModel );
		}
	}
}


//-----------------------------------------------------------------------------
// Particle system recording
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_OldParticleSystemCreate( HTOOLHANDLE hEntity, KeyValues *msg )
{
	if ( ( m_entityRecordFlags & RECORD_EFFECTS ) == 0 || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_OldParticleSystemCreate", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	// Create the game temp ent, and add it to the scene graph
	const char *pName = msg->GetString( "name", "" );
	int nSize = Q_strlen(pName) + 50;
	char *pParticleSystemName = (char*)_alloca( nSize );
	Q_snprintf( pParticleSystemName, nSize, "ParticleSystem %s", pName );
	CDmeParticleSystem *pParticleSystem = CreateElement< CDmeParticleSystem >( pParticleSystemName, GetFileId() );

	CDmeDag *pGroup = m_hRecordingScene->FindOrAddChild( "Effects" );
	pGroup->AddChild( pParticleSystem );

	// Create the channels clip, add it to the recording clip
	char pChannelsClipName[512];
	Q_snprintf( pChannelsClipName, sizeof(pChannelsClipName), "%s_ChannelsClip", pParticleSystemName );
	CDmeChannelsClip *pClip = CreateElement< CDmeChannelsClip >( pChannelsClipName, GetFileId() );

	DmeTime_t time = DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );

	pClip->SetStartTime( time - DmeTime_t::MinTimeDelta() );
	pClip->SetTimeOffset( time - DmeTime_t::MinTimeDelta() );	// Makes it so we can record emitter start times using recording time
	pClip->SetDuration( DmeTime_t( 0.003f ) );

	CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
	CDmeTrack *pTrack = pTrackGroup->AddClip( pClip, "Effects" );
	pTrack->SetCollapsed( true );

	// Create a channel, add it to the channels clip
	CDmeChannel *pChannel = CreateElement< CDmeChannel >( "time channel", GetFileId() );
	pChannel->SetMode( CM_OFF );
	pChannel->CreateLog( AT_FLOAT );
	pChannel->SetOutput( pParticleSystem, "simulationTime" );
	pClip->m_Channels.AddToTail( pChannel );

	// Populate the log with some data!
	CDmeTypedLog< float > *pLog = CastElement< CDmeTypedLog< float > >( pChannel->GetLog() );
	DmeTime_t keytime = time - DmeTime_t( 30.0f );
	pLog->InsertKey( keytime, keytime.GetSeconds() );

	// Add to list of recorded tempent channels so we can turn them to play mode
	Assert( FindOldParticleSystemById( msg->GetInt( "id" ) ) < 0 );
	   
	int i = m_RecordedOldParticleSystems.AddToTail( );
	DmeOldParticleSystemLog_t &log = m_RecordedOldParticleSystems[i];
	log.m_hParticleSystem = pParticleSystem;
	log.m_nId = msg->GetInt( "id" );
	log.m_bIsDestroyed = false;
	log.m_hChannelsClip = pClip;
	log.m_hSimulationTimeLog = pLog;

	// Create an entry for each emitter
	KeyValues *pEmitterKeys; 
	for ( pEmitterKeys = msg->GetFirstTrueSubKey(); pEmitterKeys; pEmitterKeys = pEmitterKeys->GetNextTrueSubKey() )
	{
		int j = log.m_EmitterLogs.AddToTail();
		DmeParticleEmitterLog_t& emitterLog = log.m_EmitterLogs[j];
		emitterLog.m_emissionStartTime = time;
		emitterLog.m_emissionTotalTime = DmeTime_t( 0 );
		emitterLog.m_bIsActive = pEmitterKeys->GetInt( "active" ) != 0;
		emitterLog.m_pKeyValues = pEmitterKeys->MakeCopy();
		FixupParticleSystemEntKeyValues( emitterLog.m_pKeyValues );		
	}

}

int CMovieDoc::FindOldParticleSystemById( int id )
{
	int nCount = m_RecordedOldParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !m_RecordedOldParticleSystems[i].m_bIsDestroyed && (m_RecordedOldParticleSystems[i].m_nId == id) )
			return i;
	}
	return -1;
}

void CMovieDoc::MsgFunc_OldParticleSystemActivateEmitter( HTOOLHANDLE hEntity, KeyValues *msg )
{
	if ( ( m_entityRecordFlags & RECORD_EFFECTS ) == 0 || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_OldParticleSystemActivateEmitter", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	int i = FindOldParticleSystemById( msg->GetInt( "id" ) );
	if ( i < 0 )
		return;

	bool bActive = msg->GetInt( "active" ) != 0;
    int nEmitter = msg->GetInt( "emitter" );

	DmeOldParticleSystemLog_t &log = m_RecordedOldParticleSystems[i];
	Assert( nEmitter < log.m_EmitterLogs.Count() );
	DmeParticleEmitterLog_t &emitterLog = log.m_EmitterLogs[ nEmitter ];
	if ( emitterLog.m_bIsActive != bActive )
	{
		emitterLog.m_bIsActive = bActive;

		DmeTime_t time = DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime;
		time = m_hCurrentMovie->ToChildMediaTime( time, false );
		time = m_hRecordingClip->ToChildMediaTime( time, false );

		if ( bActive )
		{
			emitterLog.m_emissionStartTime = time;
		}
		else
		{
			CreateParticleEmitter( log.m_hParticleSystem, emitterLog, time );
		}
	}
}


void CMovieDoc::CreateParticleEmitter( CDmeParticleSystem *pParticleSystem, DmeParticleEmitterLog_t &log, DmeTime_t time )
{
	DmeTime_t duration = time - log.m_emissionStartTime;

	// FIXME: This seems to be tying implementational details of the CDmeSpriteEmitter
	// into the moviedoc; making it tricky moving forward to make generic particle systems
	// but I don't know how to handle starting + stopping emitters any other way.

	// Compute the number of particles it actually emitted
	int nTotalCount = log.m_pKeyValues->GetInt( "count" );
	if ( nTotalCount == 0 )
		return;

	DmeTime_t totalDuration( log.m_pKeyValues->GetFloat( "duration" ) );
	DmeTime_t emissionDt = ( totalDuration >= DmeTime_t( 0 ) ) ? totalDuration / (float)nTotalCount : DmeTime_t( 1.0f ) / (float)nTotalCount;

	int nCountEmitted;
	DmeTime_t emissionDelay;
	if ( emissionDt != DmeTime_t( 0 ) )
	{
		nCountEmitted = ( int )( log.m_emissionTotalTime.GetSeconds() / emissionDt.GetSeconds() );
		emissionDelay = log.m_emissionTotalTime - nCountEmitted * emissionDt;
	}
	else
	{
		emissionDelay = DmeTime_t( 0 );
		nCountEmitted = ( log.m_emissionTotalTime > DmeTime_t( 0 ) ) ? nTotalCount : 0;
	}

	if ( ( totalDuration >= DmeTime_t( 0 ) ) && ( nCountEmitted >= nTotalCount ) )
		return;

	// Compute how many to emit
	int nCountToEmit;
	if ( emissionDt != DmeTime_t( 0 ) )
	{
		nCountToEmit = (int)( ( duration - emissionDelay ).GetSeconds() / emissionDt.GetSeconds() );
	}
	else
	{
		nCountToEmit = nTotalCount - nCountEmitted;
	}

	log.m_emissionTotalTime += duration;
	if ( nCountToEmit == 0 )
		return;

	CDmeEmitter *pEmitter = GetElement<CDmeEmitter>( g_pDataModel->CreateElement( log.m_pKeyValues->GetName(), log.m_pKeyValues->GetName(), GetFileId() ) );
	if ( !pEmitter )
	{
		Warning( "CMovieDoc::CreateParticleEmitter: Unknown emitter type %s\n", log.m_pKeyValues->GetName() );
		return;
	}

	KeyValues *pEmitterValues = log.m_pKeyValues->MakeCopy();
	pEmitterValues->SetFloat( "startTime", ( log.m_emissionStartTime + emissionDelay ).GetSeconds() );
	pEmitterValues->SetInt( "count", nCountToEmit );
	pEmitterValues->SetFloat( "duration", ( nCountToEmit * emissionDt ).GetSeconds() );
	pEmitter->LoadFromKeyValues( pEmitterValues );
	pEmitterValues->deleteThis();

	pEmitter->Resolve(); // HACK - this is needed to allow us to query the MaxParticleLifetime of the emitter to know how long to make the channelsclip

	pParticleSystem->AddEmitter( pEmitter );
}

void CMovieDoc::ShutdownOldParticleSystem( DmeTime_t engineTime, int nIndex )
{
	DmeOldParticleSystemLog_t &log = m_RecordedOldParticleSystems[nIndex];
	if ( log.m_bIsDestroyed )
		return;

	log.m_bIsDestroyed = true;

	DmeTime_t time = m_hCurrentMovie->ToChildMediaTime( engineTime, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );

	// Create a simulation time log that is 10 seconds afterwards to allow 30 sec of roll
	DmeTime_t keytime = time + DmeTime_t( 30.0f );
	log.m_hSimulationTimeLog->InsertKey( keytime, keytime.GetSeconds() );

	int nEmitterCount = log.m_EmitterLogs.Count();
	for ( int i = 0; i < nEmitterCount; ++i )
	{
		DmeParticleEmitterLog_t &emitterLog = log.m_EmitterLogs[i];
		if ( emitterLog.m_bIsActive )
		{
			emitterLog.m_bIsActive = false;
			CreateParticleEmitter( log.m_hParticleSystem, emitterLog, time );
		}
		emitterLog.m_pKeyValues->deleteThis();
		emitterLog.m_pKeyValues = NULL;
	}

	DmeTime_t duration = time - log.m_hChannelsClip->GetStartTime();
	float flMaxParticleLifetime = log.m_hParticleSystem->MaxParticleLifetime();
	if ( flMaxParticleLifetime != FLT_MAX )
	{
		if ( flMaxParticleLifetime > duration.GetSeconds() )
		{
			duration.SetSeconds( flMaxParticleLifetime ); // make sure that emitters have time to kill their particles
		}
	}
	log.m_hChannelsClip->SetDuration( duration + DmeTime_t::MinTimeDelta() );
}


void CMovieDoc::MsgFunc_OldParticleSystemDestroy( HTOOLHANDLE hEntity, KeyValues *msg )
{
	if ( ( m_entityRecordFlags & RECORD_EFFECTS ) == 0 || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_OldParticleSystemDestroy", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	int i = FindOldParticleSystemById( msg->GetInt( "id" ) );
	if ( i >= 0 )
	{
		ShutdownOldParticleSystem( DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime, i );
	}
}


//-----------------------------------------------------------------------------
// New-style particle system recording
//-----------------------------------------------------------------------------
int CMovieDoc::FindParticleSystemById( int id )
{
	int nCount = m_RecordedParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		if ( !m_RecordedParticleSystems[i].m_bIsDestroyed && (m_RecordedParticleSystems[i].m_nId == id) )
			return i;
	}
	return -1;
}

CDmeGameParticleSystem *CreateParticleSystem( CDmeDag *pParentDag, CDmeTrackGroup *pTrackGroup, const char *pName, const char *pParticleSystemType, DmeTime_t tStart, DmeTime_t tEmissionDuration, DmeTime_t tRenderDuration,
											 CDmeDag **ppParticleSystemParent /*=NULL*/, CDmeChannelsClip **ppChannelsClip /*=NULL*/, CDmeChannel **ppSimChannel /*=NULL*/ )
{
	CDmeTrack *pTrack = pTrackGroup->FindOrAddTrack( "Particle Systems", DMECLIP_CHANNEL );
	pTrack->SetCollapsed( true );

	// Create the game temp ent, and add it to the scene graph
	CDmeGameParticleSystem *pParticleSystem = CreateElement< CDmeGameParticleSystem >( pName, pParentDag->GetFileId() );
	CDmeDag* pParticleSystemParent = CreateElement< CDmeDag >( pName, pParentDag->GetFileId() );
	pParticleSystemParent->AddChild( pParticleSystem );
	pParentDag->AddChild( pParticleSystemParent );
	pParticleSystem->SetParticleSystemType( pParticleSystemType );

	// Create the channels clip, add it to the recording clip
	char pChannelsClipName[512];
	Q_snprintf( pChannelsClipName, sizeof( pChannelsClipName ), "%s_ChannelsClip", pName );
	CDmeChannelsClip *pChannelsClip = CreateElement< CDmeChannelsClip >( pChannelsClipName, pTrackGroup->GetFileId() );

	DmeTime_t tStop = tStart + tEmissionDuration;
	DmeTime_t tEnd  = tStart + tRenderDuration;

	pParticleSystem->SetStartTime( tStart );
	pParticleSystem->SetEmissionStopTime( tStop );
	pParticleSystem->SetEndTime( tEnd );

	DmeTime_t dt = 2 * DmeTime_t::MinTimeDelta();
	pChannelsClip->SetStartTime( tStart - dt );
	pChannelsClip->SetTimeOffset( tStart - dt );
	pChannelsClip->SetDuration( tEnd - tStart + 2 * dt );

	pTrack->AddClip( pChannelsClip );

	// Create a channel, add it to the channels clip
	CDmeChannel *pSimChannel = CreateElement< CDmeChannel >( "time channel", pTrackGroup->GetFileId() );
	pSimChannel->SetMode( CM_PLAY );
	pSimChannel->CreateLog( AT_TIME );
	pSimChannel->SetOutput( pParticleSystem, "simulationTime" );
	pChannelsClip->m_Channels.AddToTail( pSimChannel );

	// Populate the log with some data!
	CDmeTypedLog< DmeTime_t > *pLog = CastElement< CDmeTypedLog< DmeTime_t > >( pSimChannel->GetLog() );
	DmeTime_t keytime = tStart - DmeTime_t( 30.0f );
	pLog->InsertKey( keytime, keytime );
	keytime = tEnd + DmeTime_t( 30.0f );
	pLog->InsertKey( keytime, keytime );

	if ( ppParticleSystemParent )
	{
		*ppParticleSystemParent = pParticleSystemParent;
	}
	if ( ppChannelsClip )
	{
		*ppChannelsClip = pChannelsClip;
	}
	if ( ppSimChannel )
	{
		*ppSimChannel = pSimChannel;
	}

	return pParticleSystem;
}

void CMovieDoc::MsgFunc_ParticleSystemCreate( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemCreate", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemCreatedState_t *pCreated = (ParticleSystemCreatedState_t*)msg->GetPtr( stateSym );
	if ( !pCreated )
		return;

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		Msg( "Failed to record particle system '%s' creation outside of edit phase!\n", pCreated->m_pName );
		return;
	}

	// This is not undoable
	CDisableUndoScopeGuard guard;

	CDmeDag* pParticleSystemGroup = m_hRecordingScene->FindOrAddChild( "Particle Systems" );
	CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
	DmeTime_t tStart = DmeTime_t( pCreated->m_flTime ) - m_recordStartTime;
	tStart = m_hCurrentMovie->ToChildMediaTime( tStart, false );
	tStart = m_hRecordingClip->ToChildMediaTime( tStart, false );
	CDmeDag *pParticleSystemParent = NULL;
	CDmeChannelsClip *pChannelsClip = NULL;
	CDmeChannel *pSimChannel = NULL;
	CDmeGameParticleSystem *pParticleSystem = CreateParticleSystem( pParticleSystemGroup, pTrackGroup, pCreated->m_pName, pCreated->m_pName, tStart, DMETIME_ZERO, DmeTime_t( 0.03f ),
																	&pParticleSystemParent, &pChannelsClip, &pSimChannel );
	pSimChannel->SetMode( CM_OFF );

	// create visibility channel, and mark it as transitioning to visible at the recorded time
	CDmeChannel *pVisChannel = CreateRecordingChannel( "visible channel", pChannelsClip, pParticleSystem, "visible", true );

	// Add to list of recorded particle system channels so we can turn them to play mode
	Assert( FindParticleSystemById( pCreated->m_nParticleSystemId ) < 0 );

	int i = m_RecordedParticleSystems.AddToTail( );
	DmeParticleSystemLog_t &log = m_RecordedParticleSystems[i];
	log.m_hParticleSystemParent = pParticleSystemParent;
	log.m_hParticleSystem = pParticleSystem;
	log.m_nId = pCreated->m_nParticleSystemId;
	log.m_bIsDestroyed = false;
	log.m_hChannelsClip = pChannelsClip;
	log.m_hSimulationTimeLog = CastElement< CDmeTimeLog >( pSimChannel->GetLog() );
	log.m_hVisibleLog		 = CastElement< CDmeBoolLog >( pVisChannel->GetLog() );
}


void CMovieDoc::ShutdownParticleSystem( DmeTime_t engineTime, int nIndex )
{
	DmeParticleSystemLog_t &log = m_RecordedParticleSystems[nIndex];
	if ( log.m_bIsDestroyed )
		return;

	log.m_bIsDestroyed = true;

	log.m_hParticleSystem->SetVisible( false );

	DmeTime_t time = m_hCurrentMovie->ToChildMediaTime( engineTime, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	log.m_hParticleSystem->SetEndTime( time );
	if ( log.m_hParticleSystem->GetEmissionStopTime() == log.m_hParticleSystem->GetStartTime() )
	{
		log.m_hParticleSystem->SetEmissionStopTime( time ); // if the particle system hasn't stopped emitting, stop it now
	}

	log.m_hVisibleLog->InsertKey( time, false );

	// Create a simulation time log that is 10 seconds afterwards to allow 30 sec of roll
	DmeTime_t keytime = time + DmeTime_t( 30.0f );
	log.m_hSimulationTimeLog->InsertKey( keytime, keytime );

	DmeTime_t duration = time - log.m_hChannelsClip->GetStartTime();
	log.m_hChannelsClip->SetDuration( duration + DmeTime_t::MinTimeDelta() );
}

void CMovieDoc::MsgFunc_ParticleSystemDestroy( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemDestroy", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemDestroyedState_t *pDestroyed = (ParticleSystemDestroyedState_t*)msg->GetPtr( stateSym );
	if ( !pDestroyed )
		return;

	int i = FindParticleSystemById( pDestroyed->m_nParticleSystemId );
	if ( i < 0 )
		return;

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		DmeParticleSystemLog_t &log = m_RecordedParticleSystems[ i ];
		Msg( "Failed to record particle system '%s' destruction outside of edit phase!\n", log.m_hParticleSystem.Get() ? log.m_hParticleSystem->GetName() : "<NULL>" );
		return;
	}

	// This is not undoable
	CDisableUndoScopeGuard guard;

	ShutdownParticleSystem( DmeTime_t( pDestroyed->m_flTime ) - m_recordStartTime, i );
}

void CMovieDoc::MsgFunc_ParticleSystemStopEmission( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemStopEmission", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemStopEmissionState_t *pStopEmission = (ParticleSystemStopEmissionState_t*)msg->GetPtr( stateSym );
	if ( !pStopEmission )
		return;

	int i = FindParticleSystemById( pStopEmission->m_nParticleSystemId );
	if ( i < 0 )
		return;

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		DmeParticleSystemLog_t &log = m_RecordedParticleSystems[ i ];
		Msg( "Failed to record particle system '%s' stop emission outside of edit phase!\n", log.m_hParticleSystem.Get() ? log.m_hParticleSystem->GetName() : "<NULL>" );
		return;
	}

	// This is not undoable
	CDisableUndoScopeGuard guard;

	DmeTime_t time = DmeTime_t( pStopEmission->m_flTime ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	m_RecordedParticleSystems[i].m_hParticleSystem->SetEmissionStopTime( time );
}

void CMovieDoc::MsgFunc_ParticleSystemSetControlPointObject( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemSetControlPointObject", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemSetControlPointObjectState_t *pState = (ParticleSystemSetControlPointObjectState_t*)msg->GetPtr( stateSym );
	if ( !pState )
		return;

	int i = FindParticleSystemById( pState->m_nParticleSystemId );
	if ( i < 0 )
		return;

	DmeParticleSystemLog_t &log = m_RecordedParticleSystems[i];
	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		Msg( "Failed to record particle system '%s' set control point object outside of edit phase!\n", log.m_hParticleSystem.Get() ? log.m_hParticleSystem->GetName() : "<NULL>" );
		return;
	}


	// This is not undoable
	CDisableUndoScopeGuard guard;

	while ( log.m_hControlPointObjects.Count() <= pState->m_nControlPoint )
	{
		log.m_hControlPointObjects.AddToTail( HTOOLHANDLE_INVALID );
	}

	log.m_hControlPointObjects[ pState->m_nControlPoint ] = clienttools->GetToolHandleForEntityByIndex( pState->m_nObject );
}

void CMovieDoc::MsgFunc_ParticleSystemSetControlPointPosition( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemSetControlPointPosition", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemSetControlPointPositionState_t *pPosition = (ParticleSystemSetControlPointPositionState_t*)msg->GetPtr( stateSym );
	if ( !pPosition )
		return;

	int i = FindParticleSystemById( pPosition->m_nParticleSystemId );
	if ( i < 0 )
		return;

	DmeParticleSystemLog_t &log = m_RecordedParticleSystems[ i ];
	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		Msg( "Failed to record particle system '%s' set control point position outside of edit phase!\n", log.m_hParticleSystem.Get() ? log.m_hParticleSystem->GetName() : "<NULL>" );
		return;
	}

	// This is not undoable
	CDisableUndoScopeGuard guard;

	CDmeTransform *pTransform = log.m_hParticleSystem->FindOrAddControlPoint( pPosition->m_nControlPoint );
    while ( log.m_hControlPointPosLog.Count() <= pPosition->m_nControlPoint )
	{
		int j = log.m_hControlPointPosLog.AddToTail( );
		log.m_hControlPointPosLog[j] = NULL;
	}
	pTransform->SetPosition( pPosition->m_vecPosition );

	if ( !log.m_hControlPointPosLog[ pPosition->m_nControlPoint ] )
	{
		char pChannelName[ 256 ];
		Q_snprintf( pChannelName, sizeof(pChannelName), "%s pos", pTransform->GetName() );
		CDmeChannel *pChannel = CreateElement< CDmeChannel >( pChannelName, GetFileId() );
		pChannel->SetMode( CM_OFF );
		pChannel->CreateLog( AT_VECTOR3 );
		pChannel->SetOutput( pTransform, "position" );
		log.m_hChannelsClip->m_Channels.AddToTail( pChannel );
		log.m_hControlPointPosLog[pPosition->m_nControlPoint] = CastElement< CDmeTypedLog< Vector > >( pChannel->GetLog() );

		// Set the pivot if we're creating control point 0
		if ( pPosition->m_nControlPoint == 0 )
		{
			matrix3x4_t particleSystemToParent, parentToParticleSystem;
			log.m_hParticleSystemParent->GetTransform()->GetTransform( particleSystemToParent );
			MatrixSetColumn( pPosition->m_vecPosition, 3, particleSystemToParent );
			log.m_hParticleSystemParent->GetTransform()->SetTransform( particleSystemToParent );
			MatrixInvert( particleSystemToParent, parentToParticleSystem );
			log.m_hParticleSystem->GetTransform()->SetTransform( parentToParticleSystem );
		}
	}
	DmeTime_t time = DmeTime_t( pPosition->m_flTime ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	log.m_hControlPointPosLog[ pPosition->m_nControlPoint ]->InsertKey( time, pPosition->m_vecPosition );
}

void CMovieDoc::MsgFunc_ParticleSystemSetControlPointOrientation( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemSetControlPointOrientation", VPROF_BUDGETGROUP_TOOLS );

	if ( ( m_entityRecordFlags & RECORD_PARTICLE_SYSTEMS ) == 0 || IsSuppressingRecording() )
		return;

	static HKeySymbol stateSym = KeyValuesSystem()->GetSymbolForString( "state" );
	ParticleSystemSetControlPointOrientationState_t *pOrientation = (ParticleSystemSetControlPointOrientationState_t*)msg->GetPtr( stateSym );
	if ( !pOrientation )
		return;

	int i = FindParticleSystemById( pOrientation->m_nParticleSystemId );
	if ( i < 0 )
		return;

	DmeParticleSystemLog_t &log = m_RecordedParticleSystems[i];
	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		Msg( "Failed to record particle system '%s' set control point orientation outside of edit phase!\n", log.m_hParticleSystem.Get() ? log.m_hParticleSystem->GetName() : "<NULL>" );
		return;
	}

	// This is not undoable
	CDisableUndoScopeGuard guard;

	CDmeTransform *pTransform = log.m_hParticleSystem->FindOrAddControlPoint( pOrientation->m_nControlPoint );
	while ( log.m_hControlPointOrientLog.Count() <= pOrientation->m_nControlPoint )
	{
		int j = log.m_hControlPointOrientLog.AddToTail( );
		log.m_hControlPointOrientLog[j] = NULL;
	}
	pTransform->SetOrientation( pOrientation->m_qOrientation );

	if ( !log.m_hControlPointOrientLog[pOrientation->m_nControlPoint] )
	{
		char pChannelName[ 256 ];
		Q_snprintf( pChannelName, sizeof(pChannelName), "%s rot", pTransform->GetName() );
		CDmeChannel *pChannel = CreateElement< CDmeChannel >( pChannelName, GetFileId() );
		pChannel->SetMode( CM_OFF );
		pChannel->CreateLog( AT_QUATERNION );
		pChannel->SetOutput( pTransform, "orientation" );
		log.m_hChannelsClip->m_Channels.AddToTail( pChannel );
		log.m_hControlPointOrientLog[pOrientation->m_nControlPoint] = CastElement< CDmeTypedLog< Quaternion > >( pChannel->GetLog() );

		// Set the pivot if we're creating control point 0
		if ( pOrientation->m_nControlPoint == 0 )
		{
			Vector vecPosition;
			matrix3x4_t particleSystemToParent, parentToParticleSystem;
			log.m_hParticleSystemParent->GetTransform()->GetTransform( particleSystemToParent );
			MatrixGetColumn( particleSystemToParent, 3, vecPosition );
			QuaternionMatrix( pOrientation->m_qOrientation, particleSystemToParent );
			MatrixSetColumn( vecPosition, 3, particleSystemToParent );
			log.m_hParticleSystemParent->GetTransform()->SetTransform( particleSystemToParent );
			MatrixInvert( particleSystemToParent, parentToParticleSystem );
			log.m_hParticleSystem->GetTransform()->SetTransform( parentToParticleSystem );
		}
	}
	DmeTime_t time = DmeTime_t( pOrientation->m_flTime ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	log.m_hControlPointOrientLog[ pOrientation->m_nControlPoint ]->InsertKey( time, pOrientation->m_qOrientation );
}


//-----------------------------------------------------------------------------
// Called by other tools if they edit the particle system definitions
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_ParticleSystemUpdated( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_ParticleSystemUpdated", VPROF_BUDGETGROUP_TOOLS );

	// Update the particle definition
	void *pBufData = msg->GetPtr( "definitionBits" );
	int nLen = msg->GetInt( "definitionSize" );
	CUtlBuffer buf( pBufData, nLen, CUtlBuffer::READ_ONLY );

	if ( !g_pParticleSystemMgr->ReadParticleConfigFile( buf, true ) )
	{
		Error( "SFM failed to handle a ParticleSystemUpdated message. DMX probably ran out of memory.\n" );
		return;
	}

	// If another tool changes the shared particle system definitions,
	// then re-run the frame to get the changes to appear. This allows 
	// tools like PET to see a paused scene auto-update while changes are being made
	if ( IsLayingOffMovie() || IsRenderingPoster() )
		return;

	// This will cause the operators to run and the scene to adopt the changes
	RenderFrameBegin();
}


//-----------------------------------------------------------------------------
// Sound recording
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_StartSound( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_StartSound", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( ( m_soundRecordMode != RM_RECORDING_GAME ) || IsSuppressingRecording() )
		return;

	// if we're still in OnRecordEntities, m_hRecordingScene hasn't been set yet
	// we should only get these messages for preroll and postroll sounds
	if ( m_hRecordingScene.Get() == NULL )
		return;

	int guid = msg->GetInt( "guid" );

	// Don't record preroll/postroll sounds
	if ( m_nPrerollSoundGuid == guid || m_nPostrollSoundGuid == guid )
		return;

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		// sounds can stop during rendering, so cache that event until we begin the edit phase again
		m_kvSoundEvents.AddToTail( msg->MakeCopy() );
		return;
	}

	const char *soundname = msg->GetString( "soundname" );

//	Msg( "StartSound %d %s\n", guid, soundname );

//	int speakerent	= msg->GetInt( "speakerentity" );			// if playing through a speaker/tv/monitor, entity (npc) that lip-syncs based on this sound
//	int soundsource	= msg->GetInt( "soundsource" );				// entity that emitted the sound -1=player, 0=world, 1=player(singleplayer), i=entityindex
//	bool followSrc	= msg->GetInt( "updatepositions" ) != 0;	// track the soundsource entity

	Vector org;
	org.x = msg->GetFloat( "originx" );
	org.y = msg->GetFloat( "originy" );
	org.z = msg->GetFloat( "originz" );

	Vector dir;
	dir.x = msg->GetFloat( "directionx" );
	dir.y = msg->GetFloat( "directiony" );
	dir.z = msg->GetFloat( "directionz" );

	if ( msg->GetInt( "pitch" ) == 0 )
	{
		bool isstatic = msg->GetInt( "staticsound" ) != 0;
		int channel = msg->GetInt( "entchannel" );
		float volume = msg->GetFloat( "fvol" );
		int level = msg->GetInt( "soundlevel" );
		int pitch = msg->GetInt( "pitch" );
		DmeTime_t offset( msg->GetFloat( "delay" ) );
		Msg( "skipping %s sound \"%s\" channel=%d volume=%f level=%d pitch=%d offset=%f origin=<%f %f %f>\n",
			isstatic ? "static" : "dynamic", soundname,	channel, volume, level, pitch, offset, org.x, org.y, org.z );
		return;
	}

	CDmeGameSound *pDmeSound = CreateElement< CDmeGameSound >( soundname, GetFileId() );
	Assert( pDmeSound );

	pDmeSound->m_SoundName	= soundname;
	pDmeSound->m_Volume		= msg->GetFloat( "fvol" );
	pDmeSound->m_Level		= msg->GetInt( "soundlevel" );
	pDmeSound->m_Pitch		= msg->GetInt( "pitch" );
	pDmeSound->m_IsStatic	= msg->GetInt( "staticsound" ) != 0;
	pDmeSound->m_Channel	= msg->GetInt( "entchannel" );
	pDmeSound->m_Flags		= msg->GetInt( "flags" );
	pDmeSound->m_Origin		= org;
	pDmeSound->m_Direction	= dir;

	DmeTime_t duration( enginetools->GetSoundDuration( guid ) );
	if ( !enginetools->IsLoopingSound( guid ) )
	{
		duration += DmeTime_t( msg->GetFloat( "delay" ) );
	}

	DmeTime_t time = DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );

	CDmeSoundClip *pClip = CreateElement< CDmeSoundClip >( soundname, GetFileId() );
	pClip->m_Sound = pDmeSound;
	DmeTime_t startTime = time;
	DmeTime_t delay = DmeTime_t( msg->GetFloat( "delay" ) );

	if ( delay > DmeTime_t( 0 ) )
	{
		startTime += delay;
		delay = DmeTime_t( 0 );
	}
	pClip->SetStartTime( startTime );
	pClip->SetTimeOffset( delay ); // a negative delay means start the sound in the past (i.e., skip ahead a bit)
	pClip->SetDuration( duration );

	char trackName[ 100 ];
	Q_snprintf( trackName, sizeof( trackName ), "%s", pDmeSound->m_Channel == CHAN_VOICE ? "Game Voices" : "Game Sounds" );
	CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_SOUND );
	CDmeTrack *pTrack = pTrackGroup->AddClip( pClip, trackName );
	pTrack->SetCollapsed( true );

	m_recordingSounds.Insert( SoundState_t( guid, pClip, m_hRecordingClip ) );
}

void CMovieDoc::MsgFunc_StopSound( HTOOLHANDLE hEntity, KeyValues *msg )
{
	// NOTE: At the moment, we will receive StopSound messages for
	// sounds emitted by the IFM but we will *not* receive StartSound messages
	// for IFM-emitted sounds. Because of the m_recordingSounds.Find check below,
	// at the moment, this will work. If the code changes, we may have to do
	// more engine plumbing to suppress the StopSound message.

	// This is not undoable
	CDisableUndoScopeGuard guard;

	if ( ( m_soundRecordMode != RM_RECORDING_GAME ) || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_StopSound", VPROF_BUDGETGROUP_TOOLS );

	if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
	{
		// sounds can stop during rendering, so cache that event until we begin the edit phase again
		m_kvSoundEvents.AddToTail( msg->MakeCopy() );
		return;
	}

	int guid = msg->GetInt( "guid" );

	int index = m_recordingSounds.Find( SoundState_t( guid, NULL, NULL ) );
	if ( index == m_recordingSounds.InvalidIndex() )
		return;

	CDmeSoundClip *pClip = m_recordingSounds[ index ].hClip;
	DmeTime_t time = DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	pClip->SetDuration( time - pClip->GetStartTime() );

	m_recordingSounds.RemoveAt( index );
}


//-----------------------------------------------------------------------------
// Specifies owner of temp entity messages
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_EffectsOwner( HTOOLHANDLE hEntity, KeyValues *msg ) 
{
	if ( ( m_entityRecordFlags & RECORD_EFFECTS ) == 0 || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_EffectsOwner", VPROF_BUDGETGROUP_TOOLS );
	m_hEffectOwner = hEntity;
	m_bEffectViewModel = msg->GetBool( "viewModel", false );
}


void CMovieDoc::MsgFunc_OnEngineLevelLoadingFinished( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_OnEngineLevelLoadingFinished", VPROF_BUDGETGROUP_TOOLS );

	LevelInit( g_pMovieMaker->MapName() );
}


//-----------------------------------------------------------------------------
// Replay dialog messages
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_ReplayDialog( HTOOLHANDLE hEntity, KeyValues *msg )
{
}

CDmeGameTempEnt *CreateTempEnt( CDmeDag *pParent, CDmeTrackGroup *pTrackGroup, const char *pName, DmeTime_t time, CDmeChannel **ppActiveChannel /*=NULL*/ )
{
	// Create the game temp ent, and add it to the scene graph
	CDmeGameTempEnt *pDmeTempEnt = CreateElement< CDmeGameTempEnt >( pName, pParent->GetFileId() );
	Assert( pDmeTempEnt );
	pDmeTempEnt->AddAttribute( "active", AT_BOOL );

	pParent->AddChild( pDmeTempEnt );

	// Create the channels clip, add it to the recording clip
	char pChannelsClipName[512];
	Q_snprintf( pChannelsClipName, sizeof(pChannelsClipName), "%s_ChannelsClip", pName );
	CDmeChannelsClip *pClip = CreateElement< CDmeChannelsClip >( pChannelsClipName, pTrackGroup->GetFileId() );

	pClip->SetStartTime( time - DmeTime_t::MinTimeDelta() );
	pClip->SetDuration( DmeTime_t( 0.003f ) );
	CDmeTrack *pTrack = pTrackGroup->AddClip( pClip, "Effects" );
	pTrack->SetCollapsed( true );

	// Create a channel, add it to the channels clip
	char pChannelName[ 256 ];
	Q_snprintf( pChannelName, sizeof(pChannelName), "%s channel", pName );

	CDmeChannel *pChannel = CreateElement< CDmeChannel >( pChannelName, pTrackGroup->GetFileId() );
	pChannel->SetMode( CM_PLAY );
	pChannel->CreateLog( AT_BOOL );
	pChannel->SetOutput( pDmeTempEnt, "active" );
	pClip->m_Channels.AddToTail( pChannel );

	// Populate the log with some data!
	CDmeTypedLog< bool > *pLog = CastElement< CDmeTypedLog< bool > >( pChannel->GetLog() );
	pLog->InsertKey( DmeTime_t( 0 ), false );
	pLog->InsertKey( DmeTime_t::MinTimeDelta(), true );

	if ( ppActiveChannel )
	{
		*ppActiveChannel = pChannel;
	}

	return pDmeTempEnt;
}

//-----------------------------------------------------------------------------
// Temp entity messages
//-----------------------------------------------------------------------------
void CMovieDoc::MsgFunc_TempEntity( HTOOLHANDLE hEntity, KeyValues *msg )
{
	if ( ( m_entityRecordFlags & RECORD_EFFECTS ) == 0 || IsSuppressingRecording() )
		return;

	VPROF_BUDGET( "CMovieDoc::MsgFunc_TempEntity", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	CDmeDag *pScene = m_hRecordingScene;
	if ( m_hEffectOwner != HTOOLHANDLE_INVALID )
	{
		DmeEntityLog_t *pLog = FindEntityLog( m_hEffectOwner, NULL );
		if ( pLog && pLog->hGroup )
		{
			char pTrackName[ 256 ];
			Q_snprintf( pTrackName, sizeof( pTrackName ), "%s_%s", pLog->hGroup->GetName(), m_bEffectViewModel ? "View Models" : "World Models" );
			pScene = pLog->hGroup->FindOrAddChild( pTrackName );
		}
	}
	CDmeDag *pGroup = pScene->FindOrAddChild( "Effects" );

	DmeTime_t time = DmeTime_t( msg->GetFloat( "time" ) ) - m_recordStartTime;
	time = m_hCurrentMovie->ToChildMediaTime( time, false );
	time = m_hRecordingClip->ToChildMediaTime( time, false );
	time = time + DmeTime_t( msg->GetFloat( "delay" ) );

	CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );

	CDmeChannel *pActiveChannel = NULL;
	CDmeGameTempEnt *pDmeTempEnt = CreateTempEnt( pGroup, pTrackGroup, msg->GetString( "name" ), time, &pActiveChannel );
	Assert( pDmeTempEnt );
    pDmeTempEnt->LoadFromKeyValues( msg );
	pActiveChannel->SetMode( CM_OFF );

	// Add to list of recorded tempent channels so we can turn them to play mode
	m_RecordedTempEntChannels.AddToTail( pActiveChannel );
}

void CMovieDoc::MsgFunc_FlashlightState( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::MsgFunc_FlashlightState", VPROF_BUDGETGROUP_TOOLS );

	// This is not undoable
	CDisableUndoScopeGuard guard;

	static HKeySymbol entIndexSym = KeyValuesSystem()->GetSymbolForString( "entindex" );
	int entIndex =  msg->GetInt( entIndexSym );

//	static HKeySymbol flashlightHandleSym = KeyValuesSystem()->GetSymbolForString( "flashlightHandle" );
//	ClientShadowHandle_t handle = ( ClientShadowHandle_t )msg->GetInt( flashlightHandleSym );

	static HKeySymbol flashlightStateSym = KeyValuesSystem()->GetSymbolForString( "flashlightState" );
	FlashlightState_t *pFlashlight = ( FlashlightState_t* )msg->GetPtr( flashlightStateSym );

	if ( !IsRecordingGame() || IsPaused() || IsSuppressingRecording() )
		return;

	DmeTime_t time = GetTime();

	ushort i = m_recordedFlashlights.Find( entIndex );
	if ( i == m_recordedFlashlights.InvalidIndex() )
	{
		if ( !pFlashlight )
			return;

		CDmeProjectedLight *pProjectedLight = CreateElement< CDmeProjectedLight >( "flashlight", GetFileId() );
		CDmeDag* pLightGroup = m_hRecordingScene->FindOrAddChild( "Lights" );
		pLightGroup->AddChild( pProjectedLight );
		CDmeChannelsClip *pChannelsClip = CreateElement< CDmeChannelsClip >( "flashlightChannelsClip", GetFileId() );

		LogTimeHelper( pChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );

		CDmeTrackGroup *pTrackGroup = GetRecordingTrackGroup( DMECLIP_CHANNEL );
		CDmeTrack *pTrack = pTrackGroup->AddClip( pChannelsClip, "Lights" );
		pTrack->SetCollapsed( true );

		m_recordedFlashlights.Insert( entIndex, pChannelsClip->GetHandle() );

		Vector vecColor( pFlashlight->m_Color[ 0 ], pFlashlight->m_Color[ 1 ], pFlashlight->m_Color[ 2 ] );
		float flIntensity = MAX( vecColor[ 0 ], MAX( vecColor[ 1 ], vecColor[ 2 ] ) );
		vecColor *= 255.9f / flIntensity;
		Color color( vecColor.x, vecColor.y, vecColor.z );

		CDmeTransform *pTransform = pProjectedLight->GetTransform();

		CDmeChannel *pVisChannel = CreateRecordingChannel( "visible", pChannelsClip, pProjectedLight, "visible", true );
		CreateRecordingChannel( "position",						pChannelsClip, pTransform,      "position",						pFlashlight->m_vecLightOrigin );
		CreateRecordingChannel( "orientation",					pChannelsClip, pTransform,      "orientation",					pFlashlight->m_quatOrientation );
		CreateRecordingChannel( "minDistance",					pChannelsClip, pProjectedLight, "minDistance",					pFlashlight->m_NearZ );
		CreateRecordingChannel( "maxDistance",					pChannelsClip, pProjectedLight, "maxDistance",					pFlashlight->m_FarZ );
		CreateRecordingChannel( "horizontalFOV",				pChannelsClip, pProjectedLight, "horizontalFOV",				pFlashlight->m_fHorizontalFOVDegrees );
		CreateRecordingChannel( "verticalFOV",					pChannelsClip, pProjectedLight, "verticalFOV",					pFlashlight->m_fVerticalFOVDegrees );
		CreateRecordingChannel( "constantAttenuation",			pChannelsClip, pProjectedLight, "constantAttenuation",			pFlashlight->m_fConstantAtten );
		CreateRecordingChannel( "linearAttenuation",			pChannelsClip, pProjectedLight, "linearAttenuation",			pFlashlight->m_fLinearAtten );
		CreateRecordingChannel( "quadraticAttenuation",			pChannelsClip, pProjectedLight, "quadraticAttenuation",			pFlashlight->m_fQuadraticAtten );
		CreateRecordingChannel( "ambientIntensity",				pChannelsClip, pProjectedLight, "ambientIntensity",				pFlashlight->m_Color[ 3 ] );
		CreateRecordingChannel( "intensity",					pChannelsClip, pProjectedLight, "intensity",					flIntensity );
//		CreateRecordingChannel( "radius",						pChannelsClip, pProjectedLight, "radius",						0.0f );
		CreateRecordingChannel( "color",						pChannelsClip, pProjectedLight, "color",						color );
		CreateRecordingChannel( "texture",						pChannelsClip, pProjectedLight, "texture",						pFlashlight->m_pSpotlightTexture ? pFlashlight->m_pSpotlightTexture->GetName() : "" );


		CreateRecordingChannel( "castsShadows",					pChannelsClip, pProjectedLight, "castsShadows",					pFlashlight->m_bEnableShadows );
		CreateRecordingChannel( "shadowSlopeScaleDepthBias",	pChannelsClip, pProjectedLight, "shadowSlopeScaleDepthBias",	pFlashlight->m_flShadowSlopeScaleDepthBias );
		CreateRecordingChannel( "shadowAtten",					pChannelsClip, pProjectedLight, "shadowAtten",					pFlashlight->m_flShadowAtten );
		CreateRecordingChannel( "drawShadowFrustum",			pChannelsClip, pProjectedLight, "drawShadowFrustum",			pFlashlight->m_bDrawShadowFrustum );
		CreateRecordingChannel( "shadowFilterSize",				pChannelsClip, pProjectedLight, "shadowFilterSize",				pFlashlight->m_flShadowFilterSize );
		CreateRecordingChannel( "shadowDepthBias",				pChannelsClip, pProjectedLight, "shadowDepthBias",				pFlashlight->m_flShadowDepthBias );
		CreateRecordingChannel( "noiseStrength",				pChannelsClip, pProjectedLight, "noiseStrength",				pFlashlight->m_flNoiseStrength );

		CreateRecordingChannel( "uberlight",					pChannelsClip, pProjectedLight, "uberlight",					pFlashlight->m_bUberlight );
		CreateRecordingChannel( "nearEdge",						pChannelsClip, pProjectedLight, "nearEdge",						pFlashlight->m_uberlightState.m_fNearEdge );
		CreateRecordingChannel( "farEdge",						pChannelsClip, pProjectedLight, "farEdge",						pFlashlight->m_uberlightState.m_fFarEdge );
		CreateRecordingChannel( "cutOn",						pChannelsClip, pProjectedLight, "cutOn",						pFlashlight->m_uberlightState.m_fCutOn );
		CreateRecordingChannel( "cutOff",						pChannelsClip, pProjectedLight, "cutOff",						pFlashlight->m_uberlightState.m_fCutOff );
		CreateRecordingChannel( "width",						pChannelsClip, pProjectedLight, "width",						pFlashlight->m_uberlightState.m_fWidth );
		CreateRecordingChannel( "edgeWidth",					pChannelsClip, pProjectedLight, "edgeWidth",					pFlashlight->m_uberlightState.m_fWedge );
		CreateRecordingChannel( "height",						pChannelsClip, pProjectedLight, "height",						pFlashlight->m_uberlightState.m_fHeight );
		CreateRecordingChannel( "edgeHeight",					pChannelsClip, pProjectedLight, "edgeHeight",					pFlashlight->m_uberlightState.m_fHedge );
		CreateRecordingChannel( "roundness",					pChannelsClip, pProjectedLight, "roundness",					pFlashlight->m_uberlightState.m_fRoundness );
//		CreateRecordingChannel( "shearX",						pChannelsClip, pProjectedLight, "shearX",						pFlashlight->m_uberlightState.m_fShearx );
//		CreateRecordingChannel( "shearY",						pChannelsClip, pProjectedLight, "shearY",						pFlashlight->m_uberlightState.m_fSheary );

 		CreateRecordingChannel( "volumetricIntensity",			pChannelsClip, pProjectedLight, "volumetricIntensity",			pFlashlight->m_flVolumetricIntensity );

		if ( pVisChannel )
		{
			// mark flashlight's visible (on) log as being invisible (off) before current time
			DmeTime_t seqTime = m_hCurrentMovie->ToChildMediaTime( time, false );
			DmeTime_t shotTime = m_hRecordingClip->ToChildMediaTime( seqTime, false );
			DmeTime_t chanTime = pChannelsClip->ToChildMediaTime( shotTime, false );

			pChannelsClip->SetStartTime( pChannelsClip->GetStartTime() - DMETIME_MINDELTA );
			pChannelsClip->SetDuration( pChannelsClip->GetDuration() + DMETIME_MINDELTA );

			CDmeBoolLog *pLog = static_cast< CDmeBoolLog* >( pVisChannel->GetLog() );
			pLog->SetKey( chanTime - DMETIME_MINDELTA, false );
		}
	}
	else
	{
		CDmeChannelsClip *pChannelsClip = GetElement< CDmeChannelsClip >( m_recordedFlashlights[ i ] );
		Assert( pChannelsClip && pChannelsClip->m_Channels.Count() > 0 );
		CDmeChannel *pChannel = pChannelsClip->m_Channels[ 0 ];
		CDmeProjectedLight *pProjectedLight = CastElement< CDmeProjectedLight >( pChannel->GetToElement() );

		LogTimeHelper( pChannelsClip, m_hRecordingClip, m_hCurrentMovie, time, m_bRecordingIntoClip );

		if ( !pFlashlight )
		{
			pProjectedLight->SetValue( "visible", false );
		}
		else
		{
			Vector vecColor( pFlashlight->m_Color[ 0 ], pFlashlight->m_Color[ 1 ], pFlashlight->m_Color[ 2 ] );
			float flIntensity = MAX( vecColor[ 0 ], MAX( vecColor[ 1 ], vecColor[ 2 ] ) );
			vecColor *= 255 / flIntensity;
			Color color( vecColor.x, vecColor.y, vecColor.z );

			CDmeTransform *pTransform = pProjectedLight->GetTransform();

			pProjectedLight->SetValue( "visible",					true );
			pTransform     ->SetValue( "position",					pFlashlight->m_vecLightOrigin );
			pTransform     ->SetValue( "orientation",				pFlashlight->m_quatOrientation );
			pProjectedLight->SetValue( "minDistance",				pFlashlight->m_NearZ );
			pProjectedLight->SetValue( "maxDistance",				pFlashlight->m_FarZ );
			pProjectedLight->SetValue( "horizontalFOV",				pFlashlight->m_fHorizontalFOVDegrees );
			pProjectedLight->SetValue( "verticalFOV",				pFlashlight->m_fVerticalFOVDegrees );
			pProjectedLight->SetValue( "constantAttenuation",		pFlashlight->m_fConstantAtten );
			pProjectedLight->SetValue( "linearAttenuation",			pFlashlight->m_fLinearAtten );
			pProjectedLight->SetValue( "quadraticAttenuation",		pFlashlight->m_fQuadraticAtten );
			pProjectedLight->SetValue( "ambientIntensity",			pFlashlight->m_Color[ 3 ] );
			pProjectedLight->SetValue( "intensity",					flIntensity );
			pProjectedLight->SetValue( "color",						color );
			pProjectedLight->SetValue( "texture",					pFlashlight->m_pSpotlightTexture ? pFlashlight->m_pSpotlightTexture->GetName() : "" );
			pProjectedLight->SetValue( "castsShadows",				pFlashlight->m_bEnableShadows );
			pProjectedLight->SetValue( "shadowSlopeScaleDepthBias",pFlashlight->m_flShadowSlopeScaleDepthBias );
			pProjectedLight->SetValue( "shadowAtten",				pFlashlight->m_flShadowAtten );
			pProjectedLight->SetValue( "drawShadowFrustum",			pFlashlight->m_bDrawShadowFrustum );
			pProjectedLight->SetValue( "shadowFilterSize",			pFlashlight->m_flShadowFilterSize );
			pProjectedLight->SetValue( "shadowDepthBias",			pFlashlight->m_flShadowDepthBias );

			pProjectedLight->SetValue( "uberlight",					pFlashlight->m_bUberlight );
			pProjectedLight->SetValue( "nearEdge",					pFlashlight->m_uberlightState.m_fNearEdge );
			pProjectedLight->SetValue( "farEdge",					pFlashlight->m_uberlightState.m_fFarEdge );
			pProjectedLight->SetValue( "cutOn",						pFlashlight->m_uberlightState.m_fCutOn );
			pProjectedLight->SetValue( "cutOff",					pFlashlight->m_uberlightState.m_fCutOff );
			pProjectedLight->SetValue( "shearX",					pFlashlight->m_uberlightState.m_fShearx );
			pProjectedLight->SetValue( "shearY",					pFlashlight->m_uberlightState.m_fSheary );
			pProjectedLight->SetValue( "width",						pFlashlight->m_uberlightState.m_fWidth );
			pProjectedLight->SetValue( "edgeWidth",					pFlashlight->m_uberlightState.m_fWedge );
			pProjectedLight->SetValue( "height",					pFlashlight->m_uberlightState.m_fHeight );
			pProjectedLight->SetValue( "edgeHeight",				pFlashlight->m_uberlightState.m_fHedge );
			pProjectedLight->SetValue( "roundness",					pFlashlight->m_uberlightState.m_fRoundness );

 			pProjectedLight->SetValue( "volumetricIntensity",		pFlashlight->m_flVolumetricIntensity );
		}
	}
}

//-----------------------------------------------------------------------------
// Delegate messages to callbacks
//-----------------------------------------------------------------------------
void CMovieDoc::ProcessMessage( HTOOLHANDLE hEntity, KeyValues *msg )
{
	VPROF_BUDGET( "CMovieDoc::ProcessMessage", VPROF_BUDGETGROUP_TOOLS );
	const char *msgtype = msg->GetName();
	int handler = m_MsgHandlers.Find( msgtype );
	if ( handler == m_MsgHandlers.InvalidIndex() )
		return;

	MOVIEMSGHANDLERFUNC func = m_MsgHandlers[ handler ];
	if ( !func )
	{
		Warning( "No handler installed for '%s'\n", msgtype );
		return;
	}

	(this->*func)( hEntity, msg );
}


//-----------------------------------------------------------------------------
// Creates a sound at a particular time
//-----------------------------------------------------------------------------
CDmeSoundClip* CMovieDoc::CreateGameSoundAtTime( CDmeTrack *pTrack, const char *pSoundName, bool bIsGameSound, DmeTime_t time )
{
	if ( !pTrack || ( pTrack->GetClipType() != DMECLIP_SOUND ) )
		return NULL;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add game sound" );

	const char *pWavFile = pSoundName;
	CSoundParameters params;
	if ( bIsGameSound )
	{
		if ( !g_pSoundEmitterSystem->GetParametersForSound( pSoundName, params, GENDER_NONE ) )
			return NULL;
		pWavFile = params.soundname;
	}

	// Validate audio cache for this sound
	enginetools->ValidateSoundCache( CFmtStr( "sound\\%s", PSkipSoundChars( pWavFile ) ) );

	// Get the sound duration 
	int guid = enginetools->StartSound( 0, true, -1, CHAN_STATIC, pWavFile, 
		VOL_NORM, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
	DmeTime_t duration( enginetools->GetSoundDuration( guid ) );
	enginetools->StopSoundByGuid( guid );

	CDmeGameSound *pDmeSound = CreateElement< CDmeGameSound >( pSoundName, GetFileId() );
	Assert( pDmeSound );
	pDmeSound->m_GameSoundName = bIsGameSound ? pSoundName : NULL;
	pDmeSound->m_SoundName	= pWavFile;
	pDmeSound->m_Volume		= bIsGameSound ? params.volume : VOL_NORM;
	pDmeSound->m_Level		= bIsGameSound ? params.soundlevel : SNDLVL_NONE;
	pDmeSound->m_Pitch		= bIsGameSound ? params.pitch : PITCH_NORM;
	pDmeSound->m_IsStatic	= true;
	pDmeSound->m_Channel	= CHAN_STATIC;
	pDmeSound->m_Flags		= 0;
	pDmeSound->m_Origin		= vec3_origin;
	pDmeSound->m_Direction	= vec3_origin;

	CDmeSoundClip *pSubClip = CreateElement< CDmeSoundClip >( pSoundName, GetFileId() );
	pSubClip->m_Sound = pDmeSound;
	pSubClip->SetStartTime( time );
	pSubClip->SetTimeOffset( bIsGameSound ? DmeTime_t( -params.delay_msec / 1000.0f ) : DmeTime_t( 0 ) );
	pSubClip->SetDuration( duration );
		
	pTrack->AddClip( pSubClip );

	return pSubClip;
}


//-----------------------------------------------------------------------------
// Causes the operator lists to be recomputed
//-----------------------------------------------------------------------------
void CMovieDoc::RecomputeOperators()
{
	m_bRecomputeOperators = true;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any updates required by the recording manager, including 
// updates to the modification layer.
//-----------------------------------------------------------------------------
void CMovieDoc::UpdateRecordingManager()
{
	int recordingLayerIndex = 0;
	bool updateLogs = false;

	while ( CRecordingLayer *pRecordingLayer = g_pChannelRecordingMgr->ProcessModificationLayer( recordingLayerIndex ) )
	{
		// If any modification layer processing is done the logs should be updated
		updateLogs = true;

		CDisableUndoScopeGuard undosg;
		CDmeTimeSelection *pTimeSelection = CreateElement< CDmeTimeSelection >( "tempTimeSelection", GetFileId() );

		if ( pTimeSelection )
		{
			g_pChannelRecordingMgr->GetTimeSelection( *pTimeSelection );

			if ( pRecordingLayer->m_ProceduralType == PROCEDURAL_PRESET_PASTE )
			{
				CDisableUndoScopeGuard undosg;
				// Get the clipboard samples for the active recording layer, this will come from the recording 
				// layer if it has previously stored values, otherwise it will actually come from the clipboard.
				CUtlVector< KeyValues * > list;
				g_pChannelRecordingMgr->GetPasteClipboardData( list );

				if ( list.Count() > 0 )
				{
					bool bReverse = ( ( pRecordingLayer->m_OperationFlags & RECORD_OPERATION_FLAG_REVERSE ) > 0 );
					bool bReveal = ( ( pRecordingLayer->m_OperationFlags & RECORD_OPERATION_FLAG_REVEAL ) > 0 );
					bool bRebaseTime = ( ( pRecordingLayer->m_OperationFlags & RECORD_OPERATION_FLAG_REBASE_TIME ) > 0 );
					DmeTime_t rebaseTime = bRebaseTime ? pRecordingLayer->m_OriginalTimes[ TS_LEFT_FALLOFF ] : DMETIME_INVALID;
					PasteSamplesFromKeyValues( pTimeSelection, &pRecordingLayer->m_BaseTimes, rebaseTime, list, true, bReverse, bReveal, pRecordingLayer->m_flIntensity, false );
				}
			}
			else if ( pRecordingLayer->m_ProceduralType == PROCEDURAL_PRESET_REVEAL )
			{
				g_pChannelRecordingMgr->SetProceduralTarget( PROCEDURAL_PRESET_REVEAL, g_pMovieMaker->GetDocument()->GetSnapshotArray() );
			}
			else if ( CreateProceduralPresetData( pRecordingLayer->m_ProceduralType, pRecordingLayer->m_pPresetValuesDict, pRecordingLayer->m_tHeadShotTime, pTimeSelection, pRecordingLayer->m_RandomSeed ) )
			{
				CUtlVector< KeyValues * > &list = GetProceduralPresetData( pRecordingLayer->m_ProceduralType );
				g_pChannelRecordingMgr->SetProceduralTarget( pRecordingLayer->m_ProceduralType, list, pRecordingLayer->m_RandomSeed );
			}
			else
			{
				g_pChannelRecordingMgr->SetProceduralTarget( pRecordingLayer->m_ProceduralType, NULL );
			}

			DestroyElement( pTimeSelection );
		}

		g_pChannelRecordingMgr->CompleteModificationProcessing();
	}

	if ( updateLogs )	
	{
		g_pMovieMaker->FirePreviewChangedListeners( (EPreviewChangeType)( PCL_RESAMPLE_LOGS | PCL_FLAG_TIME_SELECTION ) , "CMovieDoc::UpdateRecordingManager()" );
	}

}


//-----------------------------------------------------------------------------
// Called before the client renders a frame
//-----------------------------------------------------------------------------
void CMovieDoc::BuildOperatorList( DmeTime_t time, DmeTime_t sampleTime )
{
	VPROF_BUDGET( "CMovieDoc::BuildOperatorList", VPROF_BUDGETGROUP_TOOLS );

	PuppetCollision_MarkDirty();

	{
		// clear time metric used to choose the best time, in case of multiple channelsclips referencing the same channel
		int nChannels = m_CurrentOperators.Count();
		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeChannel *pChannel = GetElement< CDmeChannel >( m_CurrentOperators[ i ] );
			if ( pChannel )
			{
				pChannel->ClearTimeMetric();
				continue;
			}
		}
	}

	bool bRebuildOperators = false;
	{
		CUtlVector< DmElementHandle_t > operators;

		// Add any operators for recording channels, too
		CUtlRBTree< CDmeFilmClip *, int > shotList( 0, 0, DefLessFunc( CDmeFilmClip * ) );

		int nCount = g_pChannelRecordingMgr->GetLayerRecordingChannelCount();
		if ( nCount > 0 )
		{
			if ( !m_bInLayerRecording )
			{
				bRebuildOperators = true;
				m_bInLayerRecording = true;
			}

			for ( int i = 0 ; i < nCount; ++i )
			{
				CDmeChannel *ch = g_pChannelRecordingMgr->GetLayerRecordingChannel( i );
				if ( !ch || ( ch->GetMode() != CM_RECORD ) )
					continue;

				CDmeOperator *pChannel = CastElement< CDmeOperator >( ch );
				if ( !pChannel )
					continue;

				CDmeFilmClip *filmClipForRecordingChannelsClip = FindAncestorReferencingElement_R< CDmeFilmClip >( ch );
				if ( filmClipForRecordingChannelsClip && shotList.Find( filmClipForRecordingChannelsClip ) == shotList.InvalidIndex() )
				{
					shotList.Insert( filmClipForRecordingChannelsClip );
					DmeTime_t localTime       = m_hCurrentMovie->ToChildMediaTime( time, false );
					DmeTime_t localSampleTime = m_hCurrentMovie->ToChildMediaTime( sampleTime, false );
					SetClipRenderTime( filmClipForRecordingChannelsClip, localTime, localSampleTime, operators, true );
				}

				Assert( operators.Find( pChannel->GetHandle() ) != operators.InvalidIndex() );
			}
		}
		else
		{
			if ( m_bInLayerRecording )
			{
				m_bInLayerRecording = false;
				bRebuildOperators = true;
			}

			SetClipRenderTime( m_hCurrentMovie, time, sampleTime, operators, false );
			shotList.Insert( m_hCurrentMovie.Get() );
		}

		Assert( shotList.Count() >= 1 );

		operators.AddMultipleToTail( m_TransformManipulatorChannels.Count(), m_TransformManipulatorChannels.Base() );

		if ( m_bRecomputeOperators || ( operators.Count() != m_CurrentOperators.Count() ) )
		{
			m_bRecomputeOperators = false;
			bRebuildOperators = true;
		}
		else if ( !bRebuildOperators )
		{
			int nOperators = operators.Count();
			for ( int i = 0; i < nOperators; ++i )
			{
				if ( operators[ i ] != m_CurrentOperators[ i ] )
				{
					bRebuildOperators = true;
					break;
				}
			}
		}
		m_CurrentOperators.Swap( operators );
	}

	if ( bRebuildOperators )
	{
		VPROF_BUDGET( "CMovieDoc::BuildOperatorList: rebuild operators", VPROF_BUDGETGROUP_TOOLS );

		CUtlVector< IDmeOperator * > operators;
		int nChannels = m_CurrentOperators.Count();
		operators.EnsureCapacity( nChannels );

		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeOperator *pChannel = GetElement< CDmeOperator >( m_CurrentOperators[ i ] );
			if ( pChannel )
			{
				operators.AddToTail( pChannel );
			}
		}

		// FIXME - copy these operators into the appropriate filmclip and kill this method!
		// Grab the GlobalFlexControlOperators that weren't in any filmclip
		GetGameModelOperatorsForClip_R( m_hCurrentMovie, time, sampleTime, operators );

		{
			VPROF_BUDGET( "CMovieDoc::BuildOperatorList: set operators", VPROF_BUDGETGROUP_TOOLS );


			g_pDmElementFramework->SetOperators( operators );
		}
	}
}

void CMovieDoc::GetGameModelOperators_R( CDmeDag *scene, CUtlVector< IDmeOperator * > &operators )
{
	if ( !scene )
		return;

	CDmeGameModel *gm = CastElement< CDmeGameModel >( scene );
	if ( gm )
	{
		gm->AppendGlobalFlexControllerOperators( operators );
		return; // we assume that there are no gamemodels below other gamemodels
	}

	int nChildren = scene->GetChildCount();
	for ( int i = 0; i < nChildren; ++i )
	{
		CDmeDag *pChild = scene->GetChild( i );
		GetGameModelOperators_R( pChild, operators );
	}
}

void CMovieDoc::GetGameModelOperatorsForClip_R( CDmeFilmClip *pFilmClip, DmeTime_t time, DmeTime_t sampleTime, CUtlVector< IDmeOperator * > &operators )
{
	if ( !pFilmClip )
		return;

	CDmeDag *pScene = pFilmClip->GetScene();
	if ( pScene )
	{
		GetGameModelOperators_R( pScene, operators );
	}

	bool bClampTime = !m_bRecordingIntoClip; // during recording into a clip, we're recording before and after the clip's timeframe

	DmeTime_t localTime = pFilmClip->ToChildMediaTime( time, bClampTime );
	DmeTime_t localSampleTime = pFilmClip->ToChildMediaTime( sampleTime, bClampTime );

	// Now do it recursively

	// if we're recording into a clip, we know that the entire clip hierarchy that we care about is m_hCurrentMovie + m_hRecordingClip
	if ( m_bRecordingIntoClip )
	{
		if ( pFilmClip == m_hCurrentMovie )
		{
			GetGameModelOperatorsForClip_R( m_hRecordingClip, localTime, localSampleTime, operators );
		}
	}
	else
	{
		CDmeFilmClip *pSubClip = FindFilmClipAtTime( pFilmClip, time );
		GetGameModelOperatorsForClip_R( pSubClip, localTime, localSampleTime, operators );
	}
}

//-----------------------------------------------------------------------------
// Sets the render time for all channels on a clip
//-----------------------------------------------------------------------------
void CMovieDoc::SetClipRenderTime( CDmeClip *pClip, DmeTime_t time, DmeTime_t sampleTime, CUtlVector< DmElementHandle_t > &operators, bool bForceNoClampTime )
{
	if ( !pClip || pClip->IsMute() )
		return;


	bool bClampTime = !m_bRecordingIntoClip && !bForceNoClampTime; // during recording into a clip, we're recording before and after the clip's timeframe

	DmeTime_t localTime = pClip->ToChildMediaTime( time, bClampTime );
	DmeTime_t localSampleTime = pClip->ToChildMediaTime( sampleTime, bClampTime );

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
		
			if ( pTrackGroup->IsMute() || pTrack->IsMute() || pChannelsClip->IsMute() )
				continue;

			DmeTime_t curr  = pChannelsClip->ToChildMediaTime( localSampleTime, false );
			DmeTime_t start = pChannelsClip->GetStartInChildMediaTime();
			DmeTime_t end   = pChannelsClip->GetEndInChildMediaTime();

			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int k = 0; k < nChannels; ++k )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ k ];
				if ( !pChannel )
					continue;

				if ( bForceNoClampTime )
				{
					pChannel->SetCurrentTime( curr );
				}
				else
				{
					pChannel->SetCurrentTime( curr, start, end );
				}
				operators.AddToTail( pChannel->GetHandle() );
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}

	if ( pClip->GetClipType() == DMECLIP_FILM )
	{
		CDmeFilmClip *pFilmClip = static_cast< CDmeFilmClip* >( pClip );

		int nOperatorStart = operators.Count();

		pFilmClip->CollectOperators( operators );

		CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			pAnimSet->CollectOperators( operators );
		}

		int nOperatorEnd = operators.Count();

		// FIXME - we really need to figure out our scheme for referencing into the time hierarchy...
		// run through operators, and set temporary time attribute on all expression operators
		for ( int i = nOperatorStart; i < nOperatorEnd; ++i )
		{
			CDmeExpressionOperator *pExprOp = GetElement< CDmeExpressionOperator >( operators[ i ] );
			if ( pExprOp )
			{
				CDmAttribute *pTimeAttr = pExprOp->GetAttribute( "time" );
				if ( !pTimeAttr )
				{
					pTimeAttr = pExprOp->AddAttribute( "time", AT_FLOAT );
					Assert( pTimeAttr );
					if ( !pTimeAttr )
						continue;

					pTimeAttr->AddFlag( FATTRIB_DONTSAVE );
				}
				pTimeAttr->SetValue( localTime.GetSeconds() );
			}
		}
	}

	// Now do it recursively

	// if we're recording into a clip, we know that the entire clip hierarchy that we care about is m_hCurrentMovie + m_hRecordingClip
	if ( m_bRecordingIntoClip )
	{
		if ( pClip == m_hCurrentMovie )
		{
			SetClipRenderTime( m_hRecordingClip, localTime, localSampleTime, operators, bForceNoClampTime );
		}
	}
	else
	{
		CDmeTrackGroup *pFilmTrackGroup = pClip->GetFilmTrackGroup();
		if ( pFilmTrackGroup && pFilmTrackGroup->IsMute() )
			return;

		CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
		if ( pFilmTrack && !pFilmTrack->IsMute() )
		{
			CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
			SetClipRenderTime( pSubClip, localTime, localSampleTime, operators, bForceNoClampTime );
		}
	}

	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		if ( !pTrackGroup || pTrackGroup->IsMute() )
			continue;

		CUtlVector< CDmeClip * > subClips;
		pTrackGroup->FindClipsAtTime( DMECLIP_UNKNOWN, localTime, DMESKIP_MUTED, subClips );
		int nCount = subClips.Count();
		for ( int j = 0; j < nCount; ++j )
		{
			SetClipRenderTime( subClips[j], localTime, localSampleTime, operators, bForceNoClampTime );
		}
	}
}

//------------------------------------------------------------------------------

void CMovieDoc::ReplaceLogsWithSingleSampleAtTime( CDmeClip *pClip, DmeTime_t time )
{
	if ( !pClip )
		return;

	DmeTime_t localTime = pClip->ToChildMediaTime( time, false );
	int gc = pClip->GetTrackGroupCount();

	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )

		DmeTime_t currentTime  = pChannelsClip->ToChildMediaTime( localTime, false );

		int nChannels = pChannelsClip->m_Channels.Count();
		for ( int k = 0; k < nChannels; ++k )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ k ];
			if ( !pChannel )
				continue;
			CDmAttribute *pChannelAttribute = pChannel->GetToAttribute();
			if( !pChannelAttribute || pChannelAttribute->GetType() == AT_TIME )
				continue;
			pChannel->ClearAndAddSampleAtTime( currentTime );
		}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}

	// Now do it recursively
	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( pFilmTrack )
	{
		CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
		ReplaceLogsWithSingleSampleAtTime( pSubClip, localTime );
	}

	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		if ( !pTrackGroup )
			continue;

		CUtlVector< CDmeClip * > subClips;
		pTrackGroup->FindClipsAtTime( DMECLIP_UNKNOWN, localTime, DMESKIP_NONE, subClips );
		int nCount = subClips.Count();
		for ( int j = 0; j < nCount; ++j )
		{
			ReplaceLogsWithSingleSampleAtTime( subClips[j], localTime );
		}
	}
}

//------------------------------------------------------------------------------


// Tweak src rect to crop in if aspect is substantially different from native
void CMovieDoc::CorrectLayoffAspect( const Rect_t *destRect, Rect_t *srcRect )
{
	// Destination aspect to match
	float flDestAspect = destRect->width / (float) destRect->height;
	float flSrcAspect = srcRect->width / (float) srcRect->height;

	// If destination aspect is taller than source
	if ( flDestAspect < flSrcAspect )
	{
		int nNewSrcWidth = (int) (flDestAspect * srcRect->height);
		int nWidthOffset = (int) ( (float) ( srcRect->width - nNewSrcWidth ) / 2.0f );

		srcRect->x += nWidthOffset;
		srcRect->width = nNewSrcWidth;
	}
	else // destination aspect is wider than source
	{
		int nNewSrcHeight = (int) ( ( srcRect->width / flDestAspect ) + 0.5f );
		int nHeightOffset = (int) ( (float) ( srcRect->height - nNewSrcHeight ) / 2.0f );

		srcRect->y += nHeightOffset;
		srcRect->height = nNewSrcHeight;
	}
}


//-----------------------------------------------------------------------------
// Lays off a single frame of the engine
// If this is used for stereo rendering, the left frame needs to be passed
// in first because it is the one that allocates the TGA on disk
//-----------------------------------------------------------------------------
void CMovieDoc::LayoffFrame( int nFrame, bool bStereoLeft )
{
	VideoFileType_t videoTarget = GetSessionMovieVideoTarget();
	if ( videoTarget == VIDEO_FILE_TYPE_NONE )
		return;

	if ( !IsLayingOffMovie() )
		return;

	Rect_t srcRect = { 0, 0, 0, 0 };
	g_pMovieMaker->GetLayoffSize( &srcRect.width, &srcRect.height );

	Rect_t dstRect;
	dstRect.x = 0;
	dstRect.y = 0;
	dstRect.width = GetSessionMovieWidth();
	dstRect.height = GetSessionMovieHeight();

	CorrectLayoffAspect( &dstRect, &srcRect );

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->ReadPixelsAndStretch( &srcRect, &dstRect, (unsigned char*)m_LayoffState.m_pLayoffBuf, 
		IMAGE_FORMAT_BGR888, dstRect.width * ImageLoader::SizeInBytes( IMAGE_FORMAT_BGR888 ) );

	AVIHandle_t h = enginetools->GetRecordingAVIHandle();
	if ( h != AVIHANDLE_INVALID )
	{
		g_pAVI->AppendMovieFrame( h, ( BGR888_t* )m_LayoffState.m_pLayoffBuf );
	}

	// caching out to video?
	if ( videoTarget == VIDEO_FILE_TYPE_H264 )
	{
		if ( !g_pVideoCacheCtrl->CmdAddFrameToEncodeSession( m_LayoffState.m_VideoCacheSession, m_LayoffState.m_VideoCacheSessionParms.m_nCurrentFrameNo, 
				(unsigned char*) m_LayoffState.m_pLayoffBuf, m_LayoffState.m_VideoCacheSessionParms.m_VideoFrameImageSize ) )
		{
			Assert( false );
				
		}
		m_LayoffState.m_VideoCacheSessionParms.m_nCurrentFrameNo++;
	}

	if ( videoTarget == VIDEO_FILE_TYPE_TGA )
	{
		char pFilename[MAX_PATH];
		GenerateLayoffImageFilename( GetSessionMovieFilename(), pFilename, sizeof( pFilename ), nFrame, "tga" );

		// In the stereo case, we'll assemble stereo pairs on disk (not in memory)
		if ( GetSessionMovieStereoscopic() )
		{
			if ( GetSessionMovieStereoSingleFile() )
			{
				// Default to right offset
				int nXOrigin = 0;

				// Write out a double-wide dummy file if this is the left image
				if ( bStereoLeft )
				{
					// Open and fill the dummy file with Half-Life orange...
					if ( !TGAWriter::WriteDummyFileNoAlloc( pFilename, GetSessionMovieWidth() * 2, GetSessionMovieHeight(), IMAGE_FORMAT_BGR888 ) )
					{
						Warning( "Couldn't write dummy file.\n" );
						EndLayoff();
						return;
					}

					nXOrigin = GetSessionMovieWidth();
				}

				// Write out rect to existing TGA file
				if ( !TGAWriter::WriteRectNoAlloc( (unsigned char*)m_LayoffState.m_pLayoffBuf, pFilename, nXOrigin, 0, GetSessionMovieWidth(), GetSessionMovieHeight(), GetSessionMovieWidth(), IMAGE_FORMAT_BGR888 ) )
				{
					Warning( "Couldn't write stereo-pair image.\n" );
					EndLayoff();
					return;
				}
			}
			else // Separate left-right image pairs
			{
				char pPathName[MAX_PATH];
				V_ExtractFilePath( pFilename, pPathName, sizeof( pPathName ) );					// Path
				char pFileBase[128];
				V_FileBase( pFilename, pFileBase, sizeof( pFileBase ) );						// Base name (no extension)

				V_strncat( pPathName, bStereoLeft ? "left\\" : "right\\", sizeof( pPathName ) );// Concatenate left/right subdirectory

				// Ensure that this directory exists
				g_pFileSystem->CreateDirHierarchy( pPathName );

				V_strncpy( pFilename, pPathName, sizeof( pFilename ) );							// Replace filename with pathname
				V_strncat( pFilename, pFileBase, sizeof( pFilename ) );							// Tack file base back on
				V_strncat( pFilename, ".tga", sizeof( pFilename ) );							// Put file extension back on

				m_LayoffState.m_writeBuffer.Clear();
				if ( !TGAWriter::WriteToBuffer( (unsigned char*)m_LayoffState.m_pLayoffBuf, m_LayoffState.m_writeBuffer, GetSessionMovieWidth(), GetSessionMovieHeight(), IMAGE_FORMAT_BGR888, IMAGE_FORMAT_BGR888 ) )
				{
					Warning( "Couldn't write movie snapshot.\n" );
					EndLayoff();
					return;
				}

				if ( !g_pFileSystem->WriteFile( pFilename, NULL, m_LayoffState.m_writeBuffer ) )
				{
					Warning( "Couldn't write movie snapshot.\n" );
					EndLayoff();
					return;
				}
			}
		}
		else // typical monoscopic case
		{
			m_LayoffState.m_writeBuffer.Clear();
			if ( !TGAWriter::WriteToBuffer( (unsigned char*)m_LayoffState.m_pLayoffBuf, m_LayoffState.m_writeBuffer, GetSessionMovieWidth(), GetSessionMovieHeight(), IMAGE_FORMAT_BGR888, IMAGE_FORMAT_BGR888 ) )
			{
				Warning( "Couldn't write movie snapshot.\n" );
				EndLayoff();
				return;
			}

			if ( !g_pFileSystem->WriteFile( pFilename, NULL, m_LayoffState.m_writeBuffer ) )
			{
				Warning( "Couldn't write movie snapshot.\n" );
				EndLayoff();
				return;
			}
		}
	}

	if ( ( videoTarget == VIDEO_FILE_TYPE_PFM ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
	{
		CMatRenderContextPtr pRenderContext( materials );

		g_pMovieMaker->PushFinalResult();

		char pFilename[MAX_PATH];
		GenerateLayoffImageFilename( GetSessionMovieFilename(), pFilename, sizeof( pFilename ), nFrame, "pfm" );

#if 0
		FloatBitMap_t fbm( m_LayoffInfo.m_nWidth, m_LayoffInfo.m_nHeight );

		pRenderContext->ReadPixels( x, y, m_LayoffInfo.m_nWidth, m_LayoffInfo.m_nHeight, (uint8 *) &(fbm.Pixel(0,0,0,0)), IMAGE_FORMAT_RGBA32323232F ); // This format is tied to AccumSampleFormat in movie maker

		g_pMovieMaker->PopFinalResult();

		if ( !fbm.WritePFM( pFilename ) )
#else
		pRenderContext->ReadPixels( 0, 0, GetSessionMovieWidth(), GetSessionMovieHeight(), m_LayoffState.m_pLayoffBuf, IMAGE_FORMAT_RGBA32323232F ); // This format is tied to AccumSampleFormat in movie maker

		g_pMovieMaker->PopFinalResult();

		if ( FileHandle_t f = g_pFullFileSystem->Open( pFilename, "wb" ) )
		{
			g_pFullFileSystem->FPrintf( f, "PF\n%d %d\n-1.000000\n", GetSessionMovieWidth(), GetSessionMovieHeight() );

			const int nPixels = GetSessionMovieWidth() * GetSessionMovieHeight();
			uint8 *pPixel = m_LayoffState.m_pLayoffBuf;
			for ( int i = 0; i < nPixels; ++i )
			{
				g_pFullFileSystem->Write( pPixel, 3 * sizeof( float ), f );
				pPixel += 4 * sizeof( float );
			}

			g_pFullFileSystem->Close( f );
		}
		else
#endif
		{
			Warning( "Couldn't write movie snapshot.\n" );
			EndLayoff();
			return;
		}
	}
}

//  For showing shadow depth textures
static ConVar r_flashlightdrawdepth( "r_flashlightdrawdepth", "0" );

void CMovieDoc::SetupRenderFlags( int &flags )
{
	flags = RENDERVIEW_DRAWVIEWMODEL | RENDERVIEW_SUPPRESSMONITORRENDERING;
	if ( m_bDrawHUD || r_flashlightdrawdepth.GetBool() )
	{
		flags |= RENDERVIEW_DRAWHUD;
	}
}

//-----------------------------------------------------------------------------
// Called to draw film clips' screen-space overlays
//-----------------------------------------------------------------------------
void CMovieDoc::RenderOverlaysFromClip( CDmeFilmClip *pFilmClip, DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect )
{
	CDmeFilmClip *pSubClip = FindFilmClipAtTime( pFilmClip, time );
	if ( pSubClip )
	{
		DmeTime_t shotTime = pFilmClip->ToChildMediaTime( time );
		RenderOverlaysFromClip( pSubClip, shotTime, currentRect, totalRect );
	}

	pFilmClip->DrawOverlay( time, currentRect, totalRect );
}

//-----------------------------------------------------------------------------
// Called to perform screen-space effects
//-----------------------------------------------------------------------------
void CMovieDoc::RenderEffectsFromClip( CDmeFilmClip *pFilmClip, DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect )
{
	time = pFilmClip->ToChildMediaTime( time );

	CDmeFilmClip *pSubClip = FindFilmClipAtTime( pFilmClip, time );
	if ( pSubClip )
	{
		RenderEffectsFromClip( pSubClip, time, currentRect, totalRect );
	}

	CUtlVector< CDmeClip * > list;
	pFilmClip->FindClipsAtTime( DMECLIP_FX, time, DMESKIP_MUTED, list );

	int nCount = list.Count();
	for ( int i = nCount; --i >= 0; )
	{
		CDmeFXClip *pClip = CastElement< CDmeFXClip >( list[i] );
		if ( !pClip )
			continue;

		// Always pass in these textures so that the effects can choose to use them or not...
		ITexture *pTextures[CDmeFXClip::MAX_FX_INPUT_TEXTURES] = { g_pMovieMaker->GetLDRResultTexture(), g_pMovieMaker->GetTempTexture(), g_pMovieMaker->GetBlurTexture() };

		pClip->ApplyEffect( time, currentRect, totalRect, pTextures );
	}
}


//-----------------------------------------------------------------------------
// Sets up state for overlays and effects rendering
//-----------------------------------------------------------------------------
void CMovieDoc::SetupStateForEffects( Rect_t &currentRect )
{
	CMatRenderContextPtr pRenderContext( materials );
	g_pMovieMaker->PushFinalResult();
	pRenderContext->Viewport( 0, 0, currentRect.width, currentRect.height );

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
	
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
 	pRenderContext->Scale( 1, -1, 1 );
	pRenderContext->Ortho( 0, 0, currentRect.width, currentRect.height, -1.0f, 1.0f );

	pRenderContext->CullMode(MATERIAL_CULLMODE_CW);

	// Makes more materials work as overlays
	pRenderContext->SetNumBoneWeights( 0 );
	pRenderContext->BindLightmapPage( MATERIAL_SYSTEM_LIGHTMAP_PAGE_WHITE );
}

//-----------------------------------------------------------------------------
// Cleans up state after overlay and effects rendering
//-----------------------------------------------------------------------------
void CMovieDoc::CleanupStateForEffects( void )
{
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->CullMode( MATERIAL_CULLMODE_CCW );

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();

	g_pMovieMaker->PopFinalResult();
}

//-----------------------------------------------------------------------------
// Called to perform screen-space effects
//-----------------------------------------------------------------------------
void CMovieDoc::RenderEffects( DmeTime_t time, Rect_t &currentRect, Rect_t &totalRect )
{
	SetupStateForEffects( currentRect );

	// FIXME: We can remove this if we had a way of forcing depth test
	// to be off, or forcing the zcompare func to always accept.
	// This will be possible after the Dx10 port is done.
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->ClearBuffers( false, true, false );

	// Overlays first, then clips
	RenderOverlaysFromClip( GetCurrentMovie(), time, currentRect, totalRect );
	RenderEffectsFromClip(  GetCurrentMovie(), time, currentRect, totalRect );

	CleanupStateForEffects();
}


//-----------------------------------------------------------------------------
// Returns true if there is a slug or no film clip at the current time
// Returns false if it finds film
//-----------------------------------------------------------------------------
bool CMovieDoc::SlugOrNoClip( DmeTime_t time )
{
 	CDmeFilmClip *pClip = FindFilmClipAtTime( GetCurrentMovie(), time );
	return ( !pClip || !Q_strcmp( "slug", pClip->GetName() ) );
}


//-----------------------------------------------------------------------------
// Returns true if any clips at fTime have an opaque overlay (alpha >= 1.0f)
// Returns false if the max overlay alpha is less than 1.0f
//-----------------------------------------------------------------------------
bool CMovieDoc::OpaqueOverlay( DmeTime_t time )
{
	CDmeFilmClip *pClip = GetCurrentMovie();
	if ( !pClip )
		return false;

	CDmeFilmClip *pSubClip = FindFilmClipAtTime( pClip, time, true );
	if ( pSubClip && pSubClip->GetOverlayMaterial() && pSubClip->HasOpaqueOverlay() )
		return true;

	// Continue on to effect clips...
	int nClips, i;
	CUtlVector< CDmeClip * > list;

	// Run through list of Effect clips, finding maximum alpha (opacity)
	pClip->FindClipsAtTime( DMECLIP_FX, time, DMESKIP_MUTED, list );
	nClips = list.Count();
	for ( i = 0; i < nClips; ++i )
	{
		CDmeMaterialOverlayFXClip *pClip = CastElement< CDmeMaterialOverlayFXClip >( list[i] );
		if ( !pClip )
			continue;

		if ( pClip->HasOpaqueOverlay() )
			return true;
	}

	return false; // If we got here, we didn't find an opaque overlay, so return false...
}


//-----------------------------------------------------------------------------
// Renders the active monitor
//-----------------------------------------------------------------------------
void CMovieDoc::RenderMonitor( int nCurSample, int nNumTotalSamples )
{
	CDmeFilmClip *pShot = GetCurrentShot();
	if ( !pShot )
		return;

	CDmeCamera *pMonitorCamera = pShot->GetMonitorCamera();
	if ( !pMonitorCamera )
		return;

	KeyValues *pTextureMsg = new KeyValues( "QueryMonitorTexture" );
	clienttools->PostToolMessage( pTextureMsg );
	ITexture *pMonitorTexture = (ITexture*)pTextureMsg->GetPtr( "texture", NULL );
	pTextureMsg->deleteThis();

	if ( !pMonitorTexture )
		return;

	CViewSetup monitorView;
	int w = pMonitorTexture->GetActualWidth();
	int h = pMonitorTexture->GetActualHeight();

	SetupSampleView( pMonitorCamera, 0, 0, w, h, nNumTotalSamples == 1 ? -1 : nCurSample, monitorView, false, false, false );

	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->PushRenderTargetAndViewport( pMonitorTexture, 0, 0, w, h );

	// Tell the engine to tell the client to render the view (sans viewmodel)
	enginetools->SetMainView( monitorView.origin, monitorView.angles );
	enginetools->RenderView( monitorView, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, RENDERVIEW_SUPPRESSMONITORRENDERING );

	pRenderContext->PopRenderTargetAndViewport();
}

void CMovieDoc::UpdateSpotlight( DmeTime_t time, int nCurSample, int nNumTotalSamples )
{
	CDisableUndoScopeGuard sg;

	int nLights = m_Lights.Count();
	if ( nLights > 0 )
	{
		g_pDmElementFramework->BeginEdit();

		for ( int i=0; i < nLights; i++ )
		{
			CDmeProjectedLight *pProjectedLight = m_Lights[ i ].m_hLight; //GetElement< CDmeProjectedLight >( m_Lights[i] );
			if ( !pProjectedLight )
				continue;

			pProjectedLight->SetValue( "jitterSeed", nCurSample == 0 ? 0.0f : (float) rand() / (float) VALVE_RAND_MAX );
			pProjectedLight->SetValue( "flashlightTime", time.GetSeconds() );
			pProjectedLight->SetValue( "positionJitter", nNumTotalSamples == 1 ? Vector2D(0,0) : GetJitter( nCurSample, nNumTotalSamples ) );

			float fHalton = 0.0f;
			if ( nCurSample == 0 )
				fHalton = g_Halton.GetElement(0);
			else
				fHalton = g_Halton.NextValue();

			pProjectedLight->SetValue( "planeOffset", fHalton );

			// HACK - only set animationTime if there are no channels driving it
			// delete all this code when all uses of animated spotlight textures have animationTime channels - jd
			CDmAttribute *pAnimationTimeAttr = pProjectedLight->GetAttribute( "animationTime" );
			CUtlVector< CDmeChannel* > channels;
			FindAncestorsReferencingElement( pProjectedLight, channels );
			bool bAnimationTimeDrivenByChannels = false;
			int nChannels = channels.Count();
			for ( int i = 0; i < nChannels; ++i )
			{
				CDmeChannel *pChannel = channels[ i ];
				if ( pChannel->GetToAttribute() == pAnimationTimeAttr )
				{
					bAnimationTimeDrivenByChannels = true;
					break;
				}
			}

			if ( !bAnimationTimeDrivenByChannels )
			{
				pProjectedLight->SetValue( "animationTime", time );
			}
		}
	}
}


void CMovieDoc::ForceFocalPlaneDrawing( bool bEnable )
{
	m_bForceFocalPlaneDrawing = bEnable;
}

void CMovieDoc::SetShowTransformManipulatorDepthPlane( bool bShow )
{
	m_bShowTransformManipulatorDepthPlane = bShow;
}

bool CMovieDoc::IsUpdatingFocalPlane() const
{
	return m_bForceFocalPlaneDrawing;
}

void CMovieDoc::SetMovingFocalPlane( bool bMoving, CDmeCamera *pCamera )
{
	if ( bMoving && pCamera )
	{
		if ( !m_bMovingFocalPlane )
		{	
			m_nFocalPlaneDragTime = timeGetTime();
			m_flFocalPlaneDistance = pCamera->GetFocalDistance();
		}
		m_bMovingFocalPlane = true;
	}
	else
	{
		m_bMovingFocalPlane = false;
	}
}

float CMovieDoc::MoveFocalPlane( int nPixelsMoved, CDmeCamera *pCamera )
{
	if ( !m_bMovingFocalPlane || !pCamera )
		return 0.0f;

	int nCurrentTime = timeGetTime();
	float flDeltaTime = (float) ( nCurrentTime - m_nFocalPlaneDragTime );
	m_nFocalPlaneDragTime = nCurrentTime;

	// Magically tuned for the scale of our worlds...
	float flDelta = -( ( (float) nPixelsMoved) * flDeltaTime * 0.01f );
	m_flFocalPlaneDistance = m_flFocalPlaneDistance + flDelta;
	pCamera->SetFocalDistance( m_flFocalPlaneDistance );
	
	return flDelta;
}

static ConVar sfm_drawstereofrustrum( "sfm_drawstereofrustrum", "0", 0, "show left and right eye views when drawing camera frustrum" );

// When in work camera, draw wireframe frustum of shot camera
void CMovieDoc::ShowCameraFrustum()
{
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return;

	if ( IsSessionShowingCameraFrustum() && m_bWorkCameraActive )
	{
		// Get current camera, not work camera...that's the point of this function
		CDmeCamera *pCamera = const_cast< CDmeCamera* >( m_hCurrentCamera.Get() );
		if ( !pCamera )
			return;

		float flFocalDist = pCamera->GetFocalDistance();
		float flZeroParallaxDist = pCamera->GetZeroParallaxDistance();
		float flEyeSeparation = pCamera->GetEyeSeparation();
		float flNearZ = pCamera->GetNearZ();
		float flFarZ = pCamera->GetFarZ();

		matrix3x4_t matViewMatrix;									// Determine camera location and frame of reference
		Vector vViewDirection, vViewLeft, vViewUp, vPosition, vLeftEye, vRightEye;
		pCamera->GetAbsTransform( matViewMatrix );
		MatrixGetColumn( matViewMatrix, 0, vViewDirection );
		MatrixGetColumn( matViewMatrix, 1, vViewLeft );
		MatrixGetColumn( matViewMatrix, 2, vViewUp );
		MatrixGetColumn( matViewMatrix, 3, vPosition );
		vViewDirection.NormalizeInPlace();
		vViewLeft.NormalizeInPlace();
		vViewUp.NormalizeInPlace();

		vLeftEye  = vPosition + ( flEyeSeparation * 0.5f ) * vViewLeft;
		vRightEye = vPosition - ( flEyeSeparation * 0.5f ) * vViewLeft;

		int width, height;											// Compute screen aspect
		g_pMovieMaker->GetPreviewSize( &width, &height );
		float flAspect = width / (float) height;

		float fovX = pCamera->GetFOVx();							// Compute horizontal and vertical FOV
		float fovY = CalcFovY( fovX, flAspect / ( 4.0f / 3.0f ) );
		float fHalfAngleRadiansX = DEG2RAD( 0.5f * fovX );
		float tX = tan( fHalfAngleRadiansX ) * (flAspect / ( 4.0f / 3.0f ));
		float fHalfAngleRadiansY = DEG2RAD( 0.5f * fovY );
		float tY = tan( fHalfAngleRadiansY );

		float fHalfNearWidth = tX * flNearZ;
		float fHalfFarWidth = tX * flFarZ;
		float fHalfFocalWidth = tX * flFocalDist;
		float fHalfZeroParallaxWidth = tX * flZeroParallaxDist;
		float fHalfNearHeight = tY * flNearZ;
		float fHalfFarHeight = tY * flFarZ;
		float fHalfFocalHeight = tY * flFocalDist;
		float fHalfZeroParallaxHeight = tY * flZeroParallaxDist;

		Vector vFarTopRight = vPosition + vViewDirection * flFarZ - vViewLeft * fHalfFarWidth + vViewUp * fHalfFarHeight;
		Vector vFarBottomRight = vPosition + vViewDirection * flFarZ - vViewLeft * fHalfFarWidth - vViewUp * fHalfFarHeight;
		Vector vFarTopLeft = vPosition + vViewDirection * flFarZ + vViewLeft * fHalfFarWidth + vViewUp * fHalfFarHeight;
		Vector vFarBottomLeft = vPosition + vViewDirection * flFarZ + vViewLeft * fHalfFarWidth - vViewUp * fHalfFarHeight;

		Vector vNearTopRight = vPosition + vViewDirection * flNearZ - vViewLeft * fHalfNearWidth + vViewUp * fHalfNearHeight;
		Vector vNearBottomRight = vPosition + vViewDirection * flNearZ - vViewLeft * fHalfNearWidth - vViewUp * fHalfNearHeight;
		Vector vNearTopLeft = vPosition + vViewDirection * flNearZ + vViewLeft * fHalfNearWidth + vViewUp * fHalfNearHeight;
		Vector vNearBottomLeft = vPosition + vViewDirection * flNearZ + vViewLeft * fHalfNearWidth - vViewUp * fHalfNearHeight;

		Vector vFocalTopRight = vPosition + vViewDirection * flFocalDist - vViewLeft * fHalfFocalWidth + vViewUp * fHalfFocalHeight;
		Vector vFocalBottomRight = vPosition + vViewDirection * flFocalDist - vViewLeft * fHalfFocalWidth - vViewUp * fHalfFocalHeight;
		Vector vFocalTopLeft = vPosition + vViewDirection * flFocalDist + vViewLeft * fHalfFocalWidth + vViewUp * fHalfFocalHeight;
		Vector vFocalBottomLeft = vPosition + vViewDirection * flFocalDist + vViewLeft * fHalfFocalWidth - vViewUp * fHalfFocalHeight;

		Vector vZeroParallaxTopRight = vPosition + vViewDirection * flZeroParallaxDist - vViewLeft * fHalfZeroParallaxWidth + vViewUp * fHalfZeroParallaxHeight;
		Vector vZeroParallaxBottomRight = vPosition + vViewDirection * flZeroParallaxDist - vViewLeft * fHalfZeroParallaxWidth - vViewUp * fHalfZeroParallaxHeight;
		Vector vZeroParallaxTopLeft = vPosition + vViewDirection * flZeroParallaxDist + vViewLeft * fHalfZeroParallaxWidth + vViewUp * fHalfZeroParallaxHeight;
		Vector vZeroParallaxBottomLeft = vPosition + vViewDirection * flZeroParallaxDist + vViewLeft * fHalfZeroParallaxWidth - vViewUp * fHalfZeroParallaxHeight;

		debugoverlay->AddLineOverlay( vPosition, vFarTopRight,    255, 255, 255, false, 0 );						// White frustum edges
		debugoverlay->AddLineOverlay( vPosition, vFarBottomRight, 255, 255, 255, false, 0 );
		debugoverlay->AddLineOverlay( vPosition, vFarTopLeft,     255, 255, 255, false, 0 );
		debugoverlay->AddLineOverlay( vPosition, vFarBottomLeft,  255, 255, 255, false, 0 );

		debugoverlay->AddLineOverlay( vFarTopRight,    vFarBottomRight, 207, 255, 182, false, 0 );					// Green far plane
		debugoverlay->AddLineOverlay( vFarBottomRight, vFarBottomLeft,  207, 255, 182, false, 0 );
		debugoverlay->AddLineOverlay( vFarBottomLeft,  vFarTopLeft,     207, 255, 182, false, 0 );
		debugoverlay->AddLineOverlay( vFarTopLeft,     vFarTopRight,    207, 255, 182, false, 0 );
		
		debugoverlay->AddLineOverlay( vNearTopRight,    vNearBottomRight, 168, 217, 243, false, 0 );				// Blue near plane
		debugoverlay->AddLineOverlay( vNearBottomRight, vNearBottomLeft,  168, 217, 243, false, 0 );
		debugoverlay->AddLineOverlay( vNearBottomLeft,  vNearTopLeft,     168, 217, 243, false, 0 );
		debugoverlay->AddLineOverlay( vNearTopLeft,     vNearTopRight,    168, 217, 243, false, 0 );

		debugoverlay->AddLineOverlay( vFocalTopRight,    vFocalBottomRight, 250, 192, 206, false, 0 );				// Pink Focal plane
		debugoverlay->AddLineOverlay( vFocalBottomRight, vFocalBottomLeft,  250, 192, 206, false, 0 );
		debugoverlay->AddLineOverlay( vFocalBottomLeft,  vFocalTopLeft,     250, 192, 206, false, 0 );
		debugoverlay->AddLineOverlay( vFocalTopLeft,     vFocalTopRight,    250, 192, 206, false, 0 );

		debugoverlay->AddLineOverlay( vZeroParallaxTopRight,    vZeroParallaxBottomRight, 248, 205, 131, false, 0 );// Orange zero parallax plane
		debugoverlay->AddLineOverlay( vZeroParallaxBottomRight, vZeroParallaxBottomLeft,  248, 205, 131, false, 0 );
		debugoverlay->AddLineOverlay( vZeroParallaxBottomLeft,  vZeroParallaxTopLeft,     248, 205, 131, false, 0 );
		debugoverlay->AddLineOverlay( vZeroParallaxTopLeft,     vZeroParallaxTopRight,    248, 205, 131, false, 0 );

		if ( sfm_drawstereofrustrum.GetBool() )
		{
			// Extrapolate from each eye out through the corners of the zero parallax rectangle
			Vector vTopRight    = vZeroParallaxTopRight    - vLeftEye;
			Vector vBottomRight = vZeroParallaxBottomRight - vLeftEye;
			Vector vTopLeft     = vZeroParallaxTopLeft     - vLeftEye;
			Vector vBottomLeft  = vZeroParallaxBottomLeft  - vLeftEye;
			vTopRight.NormalizeInPlace();
			vBottomRight.NormalizeInPlace();
			vTopLeft.NormalizeInPlace();
			vBottomLeft.NormalizeInPlace();
			vTopRight    = vLeftEye + flFarZ * vTopRight;
			vBottomRight = vLeftEye + flFarZ * vBottomRight;
			vTopLeft     = vLeftEye + flFarZ * vTopLeft;
			vBottomLeft  = vLeftEye + flFarZ * vBottomLeft;

			debugoverlay->AddLineOverlay( vTopRight,    vLeftEye,  89, 123, 200, false, 0 ); // Left Eye
			debugoverlay->AddLineOverlay( vBottomRight, vLeftEye,  89, 123, 200, false, 0 );
			debugoverlay->AddLineOverlay( vBottomLeft,  vLeftEye,  89, 123, 200, false, 0 );
			debugoverlay->AddLineOverlay( vTopLeft,     vLeftEye,  89, 123, 200, false, 0 );

			vTopRight    = vZeroParallaxTopRight    - vRightEye;
			vBottomRight = vZeroParallaxBottomRight - vRightEye;
			vTopLeft     = vZeroParallaxTopLeft     - vRightEye;
			vBottomLeft  = vZeroParallaxBottomLeft  - vRightEye;
			vTopRight.NormalizeInPlace();
			vBottomRight.NormalizeInPlace();
			vTopLeft.NormalizeInPlace();
			vBottomLeft.NormalizeInPlace();
			vTopRight    = vRightEye + flFarZ * vTopRight;
			vBottomRight = vRightEye + flFarZ * vBottomRight;
			vTopLeft     = vRightEye + flFarZ * vTopLeft;
			vBottomLeft  = vRightEye + flFarZ * vBottomLeft;

			debugoverlay->AddLineOverlay( vTopRight,    vRightEye, 201, 108, 87, false, 0 );// Right Eye
			debugoverlay->AddLineOverlay( vBottomRight, vRightEye, 201, 108, 87, false, 0 );
			debugoverlay->AddLineOverlay( vBottomLeft,  vRightEye, 201, 108, 87, false, 0 );
			debugoverlay->AddLineOverlay( vTopLeft,     vRightEye, 201, 108, 87, false, 0 );
		}
	}
}



// Draws focal plane of camera if camera has it turned on
void CMovieDoc::ShowFocalPlane()
{
	CDmElement *pRenderSettings = GetRenderSettings();
	if ( !pRenderSettings )
		return;

	if ( IsSessionShowingFocalPlane() || m_bForceFocalPlaneDrawing )
	{
		const CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
		if ( !pCamera )
			return;

		float flFocalDist = pCamera->GetFocalDistance();

		matrix3x4_t matViewMatrix;									// Determine camera location and frame of reference
		Vector vViewDirection, vViewLeft, vViewUp, vPosition;
		pCamera->GetAbsTransform( matViewMatrix );
		MatrixGetColumn( matViewMatrix, 0, vViewDirection );
		MatrixGetColumn( matViewMatrix, 1, vViewLeft );
		MatrixGetColumn( matViewMatrix, 2, vViewUp );
		MatrixGetColumn( matViewMatrix, 3, vPosition );
		vViewDirection.NormalizeInPlace();
		vViewLeft.NormalizeInPlace();
		vViewUp.NormalizeInPlace();

		const float flOuterSize = 10000.0f;
		Vector vFocalCenter      = vPosition + vViewDirection * flFocalDist + (vViewDirection * 0.02f);	// Just beyond focal plane
		Vector vOuterTopLeft     = vFocalCenter + vViewLeft * flOuterSize + vViewUp * flOuterSize;
		Vector vOuterBottomLeft  = vFocalCenter + vViewLeft * flOuterSize - vViewUp * flOuterSize;
		Vector vOuterTopRight    = vFocalCenter - vViewLeft * flOuterSize + vViewUp * flOuterSize;
		Vector vOuterBottomRight = vFocalCenter - vViewLeft * flOuterSize - vViewUp * flOuterSize;

		// Full focal plane, very faint
		debugoverlay->AddTriangleOverlay( vOuterTopLeft, vOuterTopRight, vOuterBottomLeft, 245, 173, 255, 20, false, 0 );
		debugoverlay->AddTriangleOverlay( vOuterTopRight, vOuterBottomRight, vOuterBottomLeft, 245, 173, 255, 20, false, 0 );

		const float flInnerSize = 12.0f;
		vFocalCenter -= vViewDirection * 0.02f;															// Exactly at focal plane
		Vector vTopLeft     = vFocalCenter + vViewLeft * flInnerSize + vViewUp * flInnerSize;
		Vector vBottomLeft  = vFocalCenter + vViewLeft * flInnerSize - vViewUp * flInnerSize;
		Vector vTopRight    = vFocalCenter - vViewLeft * flInnerSize + vViewUp * flInnerSize;
		Vector vBottomRight = vFocalCenter - vViewLeft * flInnerSize - vViewUp * flInnerSize;

		// The legendary pink quad
		debugoverlay->AddTriangleOverlay( vTopLeft,  vTopRight,    vBottomLeft, 245, 173, 255, 50, false, 0 );
		debugoverlay->AddTriangleOverlay( vTopRight, vBottomRight, vBottomLeft, 245, 173, 255, 50, false, 0 );

		// Black cross-hair over central pink quad
		vFocalCenter -= vViewDirection * 0.02f;															// Just in front of focal plane
		Vector vTopMiddle    = vFocalCenter + vViewUp   * flInnerSize;
		Vector vBottomMiddle = vFocalCenter - vViewUp   * flInnerSize;
		Vector vRightMiddle  = vFocalCenter - vViewLeft * flInnerSize;
		Vector vLeftMiddle   = vFocalCenter + vViewLeft * flInnerSize;
		debugoverlay->AddLineOverlay( vTopMiddle, vBottomMiddle, 0, 0, 0, false, 0 );
		debugoverlay->AddLineOverlay( vRightMiddle, vLeftMiddle, 0, 0, 0, false, 0 );
	}
}

#define ColorExpand( c ) c.r(), c.g(), c.b(), c.a()

// Draws focal plane of camera if camera has it turned on
void CMovieDoc::ShowTransformManipulatorDepthPlane()
{
	if ( !m_bShowTransformManipulatorDepthPlane )
		return;

	const CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	if ( !pCamera )
		return;

	matrix3x4_t matViewMatrix;									// Determine camera location and frame of reference
	pCamera->GetAbsTransform( matViewMatrix );

	Vector vViewDirection, vViewLeft, vViewUp;
	MatrixGetColumn( matViewMatrix, 0, vViewDirection );
	MatrixGetColumn( matViewMatrix, 1, vViewLeft );
	MatrixGetColumn( matViewMatrix, 2, vViewUp );
	vViewDirection.NormalizeInPlace();
	vViewLeft.NormalizeInPlace();
	vViewUp.NormalizeInPlace();

	Vector vPosition = g_pMovieMaker->GetViewport()->GetViewportArea()->GetPivotPointWorldSpace();

	const float flOuterSize = 10000.0f;
	Vector vFocalCenter      = vPosition;
	Vector vOuterTopLeft     = vFocalCenter + vViewLeft * flOuterSize + vViewUp * flOuterSize;
	Vector vOuterBottomLeft  = vFocalCenter + vViewLeft * flOuterSize - vViewUp * flOuterSize;
	Vector vOuterTopRight    = vFocalCenter - vViewLeft * flOuterSize + vViewUp * flOuterSize;
	Vector vOuterBottomRight = vFocalCenter - vViewLeft * flOuterSize - vViewUp * flOuterSize;

	// Light blueish
	Color clr( 216, 244, 250, 20 );

	// Full focal plane, very faint
	debugoverlay->AddTriangleOverlay( vOuterTopLeft, vOuterTopRight, vOuterBottomLeft, ColorExpand( clr ), false, 0 );
	debugoverlay->AddTriangleOverlay( vOuterTopRight, vOuterBottomRight, vOuterBottomLeft, ColorExpand( clr ), false, 0 );

	const float flInnerSize = 12.0f;
	vFocalCenter -= vViewDirection * 0.02f;															// Exactly at focal plane
	Vector vTopLeft     = vFocalCenter + vViewLeft * flInnerSize + vViewUp * flInnerSize;
	Vector vBottomLeft  = vFocalCenter + vViewLeft * flInnerSize - vViewUp * flInnerSize;
	Vector vTopRight    = vFocalCenter - vViewLeft * flInnerSize + vViewUp * flInnerSize;
	Vector vBottomRight = vFocalCenter - vViewLeft * flInnerSize - vViewUp * flInnerSize;

	clr[3] = 128;

	// The legendary pink quad
	debugoverlay->AddTriangleOverlay( vTopLeft,  vTopRight,    vBottomLeft, ColorExpand( clr ), false, 0 );
	debugoverlay->AddTriangleOverlay( vTopRight, vBottomRight, vBottomLeft, ColorExpand( clr ), false, 0 );

	// Black cross-hair over central pink quad
	vFocalCenter -= vViewDirection * 0.02f;															// Just in front of focal plane
	Vector vTopMiddle    = vFocalCenter + vViewUp   * flInnerSize;
	Vector vBottomMiddle = vFocalCenter - vViewUp   * flInnerSize;
	Vector vRightMiddle  = vFocalCenter - vViewLeft * flInnerSize;
	Vector vLeftMiddle   = vFocalCenter + vViewLeft * flInnerSize;
	debugoverlay->AddLineOverlay( vTopMiddle, vBottomMiddle, 0, 0, 0, false, 0 );
	debugoverlay->AddLineOverlay( vRightMiddle, vLeftMiddle, 0, 0, 0, false, 0 );
}

bool CMovieDoc::ShouldShowResultToUser( int nCurSample, int nNumTotalSamples )
{
	// Typical case with many more samples...
	if ( ( (nCurSample == (1*nNumTotalSamples/8)) && (nNumTotalSamples > 32) ) ||  // Wait a little longer if we have a low number of samples
		 ( (nCurSample == (2*nNumTotalSamples/8)) && (nNumTotalSamples > 32) ) ||
		 (nCurSample == (3*nNumTotalSamples/8))	|| (nCurSample == (4*nNumTotalSamples/8))	||
		 (nCurSample == (5*nNumTotalSamples/8))	|| (nCurSample == (6*nNumTotalSamples/8))	||
		 (nCurSample == (7*nNumTotalSamples/8))	|| (nCurSample == (  nNumTotalSamples-1)) || ( nCurSample == 0 ))
	{
		return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Update the world to screen matrix with the current camera settings
//-----------------------------------------------------------------------------
void CMovieDoc::UpdateWorldToScreenMatrix()
{
	const CDmeDag *pCamera = GetCurrentCameraOrLight();
	if ( pCamera )
	{	
		CDmeFilmClip *pClip = GetCurrentShot();
		Assert( pClip );
		if ( pClip )
		{

			bool bClampTime = false;
			DmeTime_t time = GetTime();
			DmeTime_t sampleTime = time;
			DmeTime_t localSampleTime = pClip->ToChildMediaTime( sampleTime, bClampTime );

			CUtlVector< CDmeChannel* > channelList;
			CUtlVector< CDmeOperator* > operatorList;
			pCamera->FindRelevantOperators( channelList, operatorList );
			int nCount = channelList.Count();
			for ( int iChannel = 0; iChannel < nCount; ++iChannel )
			{
				CDmeChannel *pChannel = channelList[ iChannel ];

				CDmeChannelsClip *pChannelsClip = FindAncestorReferencingElement< CDmeChannelsClip >( pChannel );

				DmeTime_t curr  = pChannelsClip->ToChildMediaTime( localSampleTime, false );
				DmeTime_t start = pChannelsClip->GetStartInChildMediaTime();
				DmeTime_t end   = pChannelsClip->GetEndInChildMediaTime();

				pChannel->SetCurrentTime( curr, start, end );
				pChannel->Play();
			}

			int nOperators = operatorList.Count();
			for ( int iOperator = 0; iOperator < nOperators; ++iOperator )
			{
				operatorList[ iOperator ]->Operate();
			}
		}
	}

	int flags;
	SetupRenderFlags( flags );

	int w, h;
	g_pMovieMaker->GetPreviewSize( &w, &h );

	CViewSetup viewSetupFor2dUIElements;
	SetupSampleView( 0, 0, w, h, -1, viewSetupFor2dUIElements, flags, false, true, false );

	if ( m_bWorkCameraActive && GetWorkCamera()->m_bOrtho )
	{
		OrthoOverrideView( viewSetupFor2dUIElements, true );
	}

	// Cache off the one used for vgui ScreenTransform functions
	VMatrix worldToScreen;
	enginetools->GetWorldToScreenMatrixForView( viewSetupFor2dUIElements, &worldToScreen );
	g_pMovieMaker->SetCachedWorldToScreenMatrix( worldToScreen );
}


//-----------------------------------------------------------------------------
// Called to render a frame of the engine
//-----------------------------------------------------------------------------
bool CMovieDoc::RenderInteractiveFrame( DmeTime_t frameTime, int nCurSample, int nNumTotalSamples, bool bEngineCameraEffects )
{
	VPROF_BUDGET( "CMovieDoc::RenderInteractiveFrame", VPROF_BUDGETGROUP_TOOLS );

	int flags, w, h, layoffWidth, layoffHeight;
	SetupRenderFlags( flags );
	CViewSetup viewSetup;
	static bool bStereoFlipLeft = true;

	// If we can't see the engine window, do nothing
	if ( ( !g_pMovieMaker->IsEngineWindowVisible() && !m_bCacheFullSceneState ) )
		return false;

	g_pMovieMaker->GetPreviewSize( &w, &h );
	g_pMovieMaker->GetLayoffSize( &layoffWidth, &layoffHeight );
	Rect_t effectRect = { 0, 0, layoffWidth, layoffHeight };
	bool bShowResultToUser = true;

	// If there is a black slug or no clip at all at the current time, render black image...
	if ( SlugOrNoClip( frameTime ) && !IsGameInputEnabled() )
	{
		g_pMovieMaker->ClearToBlack();
	}
	else
	{
		if ( !OpaqueOverlay( frameTime ) )
		{
			RenderMonitor( nCurSample, nNumTotalSamples );

			const CDmeCamera *pCurrentCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
			float flToneMapScale = pCurrentCamera ? pCurrentCamera->GetToneMapScale() * GetSessionToneMapScale(): 1.0f;
			float flAOBias = pCurrentCamera ? pCurrentCamera->GetAOBias() : 0.0005f;
			float flAOStrength = pCurrentCamera ? pCurrentCamera->GetAOStrength() : 1.0f;
			float flAORadius = pCurrentCamera ? pCurrentCamera->GetAORadius() : 15.0f;

			g_pMovieMaker->BeginRenderingSample( nCurSample, 0, 0, w, h, flToneMapScale );			// Push RT

			// Draw 3D UI widgets using debug overlay
			ShowFocalPlane();
			ShowTransformManipulatorDepthPlane();
			ShowCameraFrustum();

			CViewSetup viewSetupFor2dUIElements;
			viewSetupFor2dUIElements = viewSetup;

			// We can alternate left/right
			bool bDoingStereoFlip = IsSessionStereoFlipEnabled() && !IsSessionProgressiveRefinementEnabled();

			SetupSampleView( 0, 0, w, h, nNumTotalSamples == 1 ? -1 : nCurSample, viewSetup, flags, bEngineCameraEffects, false, bDoingStereoFlip ? bStereoFlipLeft : false );
			SetupSampleView( 0, 0, w, h, nNumTotalSamples == 1 ? -1 : nCurSample, viewSetupFor2dUIElements, flags, false, true, bDoingStereoFlip ? bStereoFlipLeft : false );
			bStereoFlipLeft = !bStereoFlipLeft;

			// If the engine is doing camera effects, we need to put different position/orientation and shutter time info into viewSetup
			if ( bEngineCameraEffects && pCurrentCamera )
			{
				viewSetup.m_nMotionBlurMode = MOTION_BLUR_DISABLE;//MOTION_BLUR_SFM; Turn this back on when we have a compelling solution

				DmeTime_t shutterSpeed = g_pMovieMaker->GetRecordingState() == AS_RECORD ? DMETIME_ZERO : pCurrentCamera->GetShutterSpeed();
				DmeTime_t halfShutterSpeed = shutterSpeed / 2.0f;
				viewSetup.m_flShutterTime = shutterSpeed.GetSeconds();

				CDmeFilmClip *pShot = FindFilmClipAtTime( m_hCurrentMovie, frameTime );

				float fov;
				GetCameraState( viewSetup.m_vShutterOpenPosition,  viewSetup.m_shutterOpenAngles,  fov, pShot, frameTime - halfShutterSpeed );
				GetCameraState( viewSetup.m_vShutterClosePosition, viewSetup.m_shutterCloseAngles, fov, pShot, frameTime + halfShutterSpeed );
			}

		
			if ( m_bWorkCameraActive )
			{
				CDmeCamera *pWorkCamera = GetWorkCamera();
				Assert( pWorkCamera );

				if ( pWorkCamera && pWorkCamera->m_bOrtho )
				{
					OrthoOverrideView( viewSetup, false );
					OrthoOverrideView( viewSetupFor2dUIElements, true );
				}
			}

			VMatrix worldToScreen;
			// Cache off the one used for vgui ScreenTransform functions
			enginetools->GetWorldToScreenMatrixForView( viewSetupFor2dUIElements, &worldToScreen );
            g_pMovieMaker->SetCachedWorldToScreenMatrix( worldToScreen );

			// Feed spotlight shadow jitter seed down to renderer
			UpdateSpotlight( frameTime, nCurSample, nNumTotalSamples );

			// Tell the engine to tell the client to render the view (sans viewmodel)
			enginetools->SetMainView( viewSetup.origin, viewSetup.angles );

			if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
			{
				// Draw Front-facing World-Space Normal-Depth image
				g_pMovieMaker->BeginRenderingSample( nCurSample, 0, 0, w, h, flToneMapScale, SFM_RTT_FRONT_ND_IMAGE );	// Push RT
				viewSetup.m_bDrawWorldNormal = true;
				viewSetup.m_bCullFrontFaces  = false;
				enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );	// Need to clear depth?  Weird interaction with blended primitives?
				g_pMovieMaker->EndRendering();																			// Pop RT

				// Process ND images to get screen space ambient occlusion buffer
				float fJitterHash = nCurSample == 0 ? 0.0f : (float) rand() / (float) VALVE_RAND_MAX;
				g_pMovieMaker->ComputeAmbientOcclusion( 0, 0, w, h, fJitterHash, viewSetup, flAOBias, flAOStrength, flAORadius, GetSessionShowAmbientOcclusion(), GetSessionAmbientOcclusionMode() );

				if ( !GetSessionShowAmbientOcclusion() )
				{
					// For normal rendering, temp texture contains LDR AO image
					CMatRenderContextPtr pRenderContext( materials );
					pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, g_pMovieMaker->GetPaddedTempTexture() );
				}
			}

			if ( !GetSessionShowAmbientOcclusion() )
			{
				viewSetup.m_bDrawWorldNormal = viewSetup.m_bCullFrontFaces = false;
				enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );
			}

			// Turn off AO texture
			if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
			{
				CMatRenderContextPtr pRenderContext( materials );
				pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, NULL );
			}

			// Show our running result to the user now?
			bShowResultToUser = ShouldShowResultToUser( nCurSample, nNumTotalSamples );

			g_pMovieMaker->EndRendering();															// Pop RT

			// Resolve the accumulation buffer samples for display this frame
			float fBloomScale = pCurrentCamera ? pCurrentCamera->GetBloomScale() : 0.28f;
			float fBloomWidth = pCurrentCamera ? pCurrentCamera->GetBloomWidth() : 9.0f;
			fBloomScale = GetSessionShowAmbientOcclusion() ? 0.0f : fBloomScale;
			g_pMovieMaker->ResolveSamples( nCurSample, frameTime, 0, 0, w, h, bShowResultToUser, false, false, fBloomScale, fBloomWidth );
		}
	}

	// Render screen-space overlays and effects
	if ( bShowResultToUser )
	{
		RenderEffects( frameTime, effectRect, effectRect );
		g_pMovieMaker->CopyFinalResultToLDRResult();
	}

	return bShowResultToUser;
}

void CMovieDoc::ReadPixelsFromLDRResultTexture( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat )
{
	g_pMovieMaker->PushLDRResult();

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->ReadPixels( x, y, width, height, data, dstFormat );

	g_pMovieMaker->PopLDRResult();
}

bool CMovieDoc::IsRenderingPoster() const
{
	return m_bIsRenderingPoster;
}

//-----------------------------------------------------------------------------
// Called to render a frame of the engine
//-----------------------------------------------------------------------------
void CMovieDoc::RenderPosterTile( const RenderPosterInfo_t& info )
{
	int flags;
	SetupRenderFlags( flags );
	CViewSetup viewSetup;

	// Check for tiles with non-positive area and just return
	if ( ( info.m_nViewportWidth <= 0 ) || ( info.m_nViewportHeight <=0 ) )
		return;

	RenderMonitor( info.m_nSample, info.m_nNumTotalSamples );

	int w, h;
	g_pMovieMaker->GetPreviewSize( &w, &h );
	const CDmeCamera *pCurrentCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	float flTonemapScale = pCurrentCamera ? pCurrentCamera->GetToneMapScale() * GetSessionToneMapScale(): 1.0f;
	float flAOBias = pCurrentCamera ? pCurrentCamera->GetAOBias() : 0.0005f;
	float flAOStrength = pCurrentCamera ? pCurrentCamera->GetAOStrength() : 1.0f;
	float flAORadius = pCurrentCamera ? pCurrentCamera->GetAORadius() : 15.0f;

	g_pMovieMaker->BeginRenderingSample( info.m_nSample, 0, 0, info.m_nViewportWidth, info.m_nViewportHeight, flTonemapScale );

	// Initialize view setup for this sample
	SetupPosterSampleView( info, viewSetup, flags );

	// Tell the engine to tell the client to render the view (sans viewmodel)
	enginetools->SetMainView( viewSetup.origin, viewSetup.angles );

	if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
	{
		// Draw Front-facing World-Space Normal-Depth image
		g_pMovieMaker->BeginRenderingSample( info.m_nSample, 0, 0, w, h, flTonemapScale, SFM_RTT_FRONT_ND_IMAGE );	// Push RT
		viewSetup.m_bDrawWorldNormal = true;
		viewSetup.m_bCullFrontFaces  = false;
		enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );	// Need to clear depth?  Weird interaction with blended primitives?
		g_pMovieMaker->EndRendering();																			// Pop RT

		// Process ND images to get screen space ambient occlusion buffer
		float fJitterHash = info.m_nSample == 0 ? 0.0f : (float) rand() / (float) VALVE_RAND_MAX;
		g_pMovieMaker->ComputeAmbientOcclusion( 0, 0, w, h, fJitterHash, viewSetup, flAOBias, flAOStrength, flAORadius, GetSessionShowAmbientOcclusion(), GetSessionAmbientOcclusionMode() );

		if ( !GetSessionShowAmbientOcclusion() )
		{
			// For normal rendering, temp texture contains LDR AO image
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, g_pMovieMaker->GetPaddedTempTexture() );
		}
	}

	if ( !GetSessionShowAmbientOcclusion() )
	{
		viewSetup.m_bDrawWorldNormal = viewSetup.m_bCullFrontFaces = false;
		enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );
	}

	// Turn off AO texture
	if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
	{
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, NULL );
	}

	// Resolve the accumulation buffer samples for display this frame
	float fBloomScale = pCurrentCamera ? pCurrentCamera->GetBloomScale() : 0.28f;
	float fBloomWidth = pCurrentCamera ? pCurrentCamera->GetBloomWidth() : 9.0f;
	fBloomScale = GetSessionShowAmbientOcclusion() ? 0.0f : fBloomScale;
	bool bFeather = GetSessionAmbientOcclusionMode() != AOMODE_DISABLED; // Posters need to feather if doing any AO modes
	g_pMovieMaker->ResolveSamples( info.m_nSample, info.m_time, 0, 0, w, h, true, false, bFeather, fBloomScale, fBloomWidth );

	// Pop the target
	g_pMovieMaker->EndRendering();
}



//-----------------------------------------------------------------------------
// Called to render a frame of the engine
//-----------------------------------------------------------------------------
void CMovieDoc::RenderLayoffFrame( DmeTime_t time, int nCurSample, int nNumTotalSamples, bool bEngineCameraEffects, bool bStereoLeft )
{
	RenderMonitor( nCurSample, nNumTotalSamples );

	int flags;
	SetupRenderFlags( flags );
	CViewSetup viewSetup;

	// FIXME: Using the preview size here is something of a hack to get layoff working again.
	// We're actually going to stretch down from the preview size to layoff size during frame capture
	int w, h;
	g_pMovieMaker->GetPreviewSize( &w, &h );

	const CDmeCamera *pCurrentCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	float flTonemapScale = pCurrentCamera ? pCurrentCamera->GetToneMapScale() * GetSessionToneMapScale(): 1.0f;
	float flAOBias = pCurrentCamera ? pCurrentCamera->GetAOBias() : 0.0005f;
	float flAOStrength = pCurrentCamera ? pCurrentCamera->GetAOStrength() : 1.0f;
	float flAORadius = pCurrentCamera ? pCurrentCamera->GetAORadius() : 15.0f;

	g_pMovieMaker->BeginRenderingSample( nCurSample, 0, 0, w, h, flTonemapScale );

	// Initialize view setup for this sample
	SetupSampleView( 0, 0, w, h, nCurSample, viewSetup, flags, bEngineCameraEffects, false, bStereoLeft );

	// If the engine is doing camera effects, we need to put different position/orientation and shutter time info into viewSetup
	if ( bEngineCameraEffects && pCurrentCamera )
	{
		viewSetup.m_nMotionBlurMode = MOTION_BLUR_DISABLE;//MOTION_BLUR_SFM; Turn this back on when we have a compelling solution

		DmeTime_t shutterSpeed = pCurrentCamera->GetShutterSpeed();
		DmeTime_t halfShutterSpeed = shutterSpeed / 2.0f;
		viewSetup.m_flShutterTime = shutterSpeed.GetSeconds();

		CDmeFilmClip *pShot = FindFilmClipAtTime( m_hCurrentMovie, time );

		float fov;
		GetCameraState( viewSetup.m_vShutterOpenPosition,  viewSetup.m_shutterOpenAngles,  fov, pShot, time - halfShutterSpeed );
		GetCameraState( viewSetup.m_vShutterClosePosition, viewSetup.m_shutterCloseAngles, fov, pShot, time + halfShutterSpeed );
	}

	// Tell the engine to tell the client to render the view (sans viewmodel)
	enginetools->SetMainView( viewSetup.origin, viewSetup.angles );

	if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
	{
		// Draw Front-facing World-Space Normal-Depth image
		g_pMovieMaker->BeginRenderingSample( nCurSample, 0, 0, w, h, flTonemapScale, SFM_RTT_FRONT_ND_IMAGE );	// Push RT
		viewSetup.m_bDrawWorldNormal = true;
		viewSetup.m_bCullFrontFaces  = false;
		enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );	// Need to clear depth?  Weird interaction with blended primitives?
		g_pMovieMaker->EndRendering();																			// Pop RT

		// Process ND images to get screen space ambient occlusion buffer
		float fJitterHash = nCurSample == 0 ? 0.0f : (float) rand() / (float) VALVE_RAND_MAX;
		g_pMovieMaker->ComputeAmbientOcclusion( 0, 0, w, h, fJitterHash, viewSetup, flAOBias, flAOStrength, flAORadius, GetSessionShowAmbientOcclusion(), GetSessionAmbientOcclusionMode() );

		if ( !GetSessionShowAmbientOcclusion() )
		{
			// For normal rendering, temp texture contains LDR AO image
			CMatRenderContextPtr pRenderContext( materials );
			pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, g_pMovieMaker->GetPaddedTempTexture() );
		}
	}

	if ( !GetSessionShowAmbientOcclusion() )
	{
		viewSetup.m_bDrawWorldNormal = viewSetup.m_bCullFrontFaces = false;
		enginetools->RenderView( viewSetup, VIEW_CLEAR_COLOR | VIEW_CLEAR_DEPTH, flags );
	}

	// Turn off AO texture
	if ( ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED ) && ( g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) )
	{
		CMatRenderContextPtr pRenderContext( materials );
		pRenderContext->SetTextureRenderingParameter( TEXTURE_RENDERPARM_AMBIENT_OCCLUSION, NULL );
	}

	// Resolve the accumulation buffer samples for display this frame
	float fBloomScale = pCurrentCamera ? pCurrentCamera->GetBloomScale() : 0.28f;
	float fBloomWidth = pCurrentCamera ? pCurrentCamera->GetBloomWidth() : 9.0f;
	fBloomScale = GetSessionShowAmbientOcclusion() ? 0.0f : fBloomScale;

	g_pMovieMaker->ResolveSamples( nCurSample, time, 0, 0, w, h, true, GetSessionMovieVideoTarget() == VIDEO_FILE_TYPE_PFM, false, fBloomScale, fBloomWidth );

	// Pop the target
	g_pMovieMaker->EndRendering();
}


//-----------------------------------------------------------------------------
// Update game portal state
//-----------------------------------------------------------------------------
void CMovieDoc::UpdateGamePortalState( )
{
	KeyValues *pPortals = new KeyValues( "portals" );

	int nCount = m_Portals.Count();
	matrix3x4_t *pPortalToWorld = (matrix3x4_t*)_alloca( nCount * sizeof(matrix3x4_t) );

	for ( int i = 0; i < nCount; ++i )
	{
		CDmeGamePortal *pPortal = GetElement< CDmeGamePortal >( m_Portals[ i ] );
		if ( !pPortal )
			continue;

		// Check for visibility
		bool bIsVisible = true;

		// Compute a matrix that goes from portal to root in the scene
		matrix3x4_t dagToParent, temp;
		SetIdentityMatrix( pPortalToWorld[i] );
		CDmeDag* pCurrent = pPortal;
		bool bSetGameModel = false;
		CDmeDag *pOwnerGameModel = NULL;
		while ( pCurrent )
		{
			if ( !pCurrent->IsVisible() )
			{
				bIsVisible = false;
				break;
			}

			pCurrent->GetTransform()->GetTransform( dagToParent );
			ConcatTransforms( pPortalToWorld[i], dagToParent, temp );
			MatrixCopy( temp, pPortalToWorld[i] );

			const static CUtlSymbolLarge symChildren = g_pDataModel->GetSymbol( "children" );
			pCurrent = FindReferringElement<CDmeDag>( pCurrent, symChildren );
			if ( !bSetGameModel )
			{
				bSetGameModel = true;
				pOwnerGameModel = CastElement<CDmeGameModel>( pCurrent );
			}
		}

		if ( !bIsVisible )
			continue;

		// Create a message for the game to parse
		IClientRenderable *pOwnerRenderable = FindPuppetFromGameModel( pOwnerGameModel );
		KeyValues *kv = pPortals->CreateNewKey( );
		kv->SetFloat( "openAmount", pPortal->m_flOpenAmount );
		kv->SetFloat( "staticAmount", pPortal->m_flStaticAmount );
		kv->SetFloat( "secondaryStaticAmount", pPortal->m_flSecondaryStaticAmount );
		kv->SetInt( "portalId", pPortal->m_nPortalId );
		kv->SetInt( "linkedPortalId", pPortal->m_nLinkedPortalId );
		kv->SetBool( "isPortal2", pPortal->m_bIsPortal2 );
		kv->SetPtr( "portalToWorld", &pPortalToWorld[i] );
		kv->SetPtr( "clientRenderable", pOwnerRenderable );
		kv->SetFloat( "halfWidth", pPortal->m_flHalfWidth );
		kv->SetFloat( "halfHeight", pPortal->m_flHalfHeight );
		kv->SetString( "portalType", pPortal->m_PortalType );
	}

	clienttools->PostToolMessage( pPortals );
	pPortals->deleteThis();
}


//-----------------------------------------------------------------------------
// Sets up puppet visibility
//-----------------------------------------------------------------------------
void CMovieDoc::SetupPuppetVisibility()
{
	for ( int i = m_puppets.FirstInorder(); i != m_puppets.InvalidIndex(); i = m_puppets.NextInorder( i ) )
	{
		CDmeDag *pDag = m_puppets.Key( i );
		Assert( pDag );
		if ( !pDag )
			continue;

		CDmePuppet *pPuppet = m_puppets.Element( i );
		Assert( pPuppet );
		if ( !pPuppet )
			continue;

		bool bShowHiddenGroups = false;
		CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
		if ( pController )
		{	
			bShowHiddenGroups = pController->IsShowingHiddenControls();
		}

		bool bVisible = true;
		for ( ; bVisible && pDag; pDag = pDag->GetParent() )
		{
			bVisible = pDag->IsVisible();
		}

		pPuppet->SetVisible( bVisible );
		pPuppet->MarkDirty();
	}
}

//-----------------------------------------------------------------------------
// Sets up everything needed for rendering
//-----------------------------------------------------------------------------
void CMovieDoc::SetupRenderState( DmeTime_t time, DmeTime_t sampleTime )
{
	CDisableUndoScopeGuard guard;

	VPROF_BUDGET( "CMovieDoc::SetupRenderState", VPROF_BUDGETGROUP_TOOLS );

	// Update the recording manager, this processes pending changes to the modification layer.
	UpdateRecordingManager();

	// Builds the list of operators to update this frame, and sets time on the channels
	BuildOperatorList( time, sampleTime );

	{
		VPROF_BUDGET( "g_pDmElementFramework->Operate()", VPROF_BUDGETGROUP_TOOLS );
		g_pDmElementFramework->Operate( false );
	}

	{
		VPROF_BUDGET( "g_pDmElementFramework->Resolve()", VPROF_BUDGETGROUP_TOOLS );
		g_pDmElementFramework->Resolve();
	}

	// update puppets
	SetupPuppetVisibility();

	// NOTE: This must occur after puppets are marked dirty
	// because it accesses state in the puppets
	int nCount = m_OldParticleSystems.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeParticleSystem *pParticleSystem = GetElement< CDmeParticleSystem >( m_OldParticleSystems[ i ] );
		if ( pParticleSystem )
		{
			pParticleSystem->Simulate( );
		}
	}

	
	// Determine if the manipulator is currently being dragged and 
	// if the is the first update since is started being dragged.
	static bool bIsManipulating = false;
	bool bStartedManipulation = false;
	if ( g_pMovieMaker->IsTransformBeingDragged() != bIsManipulating )
	{
		bIsManipulating = g_pMovieMaker->IsTransformBeingDragged();
		bStartedManipulation = bIsManipulating;
	}

	// New-style particle systems
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	nCount = m_ParticleSystems.Count();
	CDmeGameParticleSystem::StartSimulation( nCount, m_Simulation.m_bTimeJumped || m_Simulation.m_bScrubbing, bIsManipulating );
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeGameParticleSystem *pParticleSystem = GetElement< CDmeGameParticleSystem >( m_ParticleSystems[ i ] );
		if ( pParticleSystem )
		{
			if ( bStartedManipulation && pController )
			{						
				CUtlVector< CDmeOperator* > operatorList( 0, 32 );
				pParticleSystem->FindAllRelevantOperatorsForSystem( operatorList );
				if ( pController->AreAnyControlsForOperatorsSelected( operatorList ) )
				{
					pParticleSystem->SetManipulated();
				}
			}
			pParticleSystem->Simulate();
		}
	}
	CDmeGameParticleSystem::EndSimulation( );

	// Communicate portal state to the client
	UpdateGamePortalState();

	UpdateGameKeyValueState();

	// Make sure the light state is current
	UpdateGameLightState();
}

void CMovieDoc::VGui_PreRender( int paintMode )
{
	VPROF_BUDGET( "CMovieDoc::VGui_PreRender", VPROF_BUDGETGROUP_TOOLS );

	if ( paintMode & PAINT_UIPANELS  )
	{
		// this is kind of ugly, but we know these changes are from playing through the clip, and not from actual edits
		CDisableUndoScopeGuard guard;

		g_pDmElementFramework->BeginEdit();

		int i;
		// NOTE: This must occur right after begin edit.
		// Copy auto-computed render bounds 
		int nCount = m_OldParticleSystems.Count();
		for ( i = 0; i < nCount; ++i )
		{
			CDmeParticleSystem *pParticleSystem = GetElement< CDmeParticleSystem >( m_OldParticleSystems[ i ] );
			if ( pParticleSystem )
			{
				pParticleSystem->ApplyEditModeChanges();
			}
		}
	}
}


void CMovieDoc::OnSnapToVideoSize( int nVideoHeight, int nVideoWidth )
{
	g_pMovieMaker->OnSnapToVideoSize( nVideoHeight, nVideoWidth );
}

void CMovieDoc::RefreshEngineWindow()
{
	m_bRefreshEngineWindow = true;
}

void CMovieDoc::RenderFrameEnd()
{
	VPROF_BUDGET( "CMovieDoc::RenderFrameEnd", VPROF_BUDGETGROUP_TOOLS );

	if ( m_Simulation.m_bStopPreviewAtFrameEnd )
	{
		FinishPreviewing();
	}
	CheckSnapSoundReset();
}


//-----------------------------------------------------------------------------
// Composites frames for layoff
//-----------------------------------------------------------------------------
void CMovieDoc::CompositeAndLayoffFrame( int nFrame, bool bStereoLeft )
{
	int nSamplesPerTimeStep = 1;
	int nNumTotalSamples = 1;
	ComputeSampleCounts( &nSamplesPerTimeStep, &nNumTotalSamples );

	// Perfect sort particles when laying off
//	bool bIsPerfectSorting = g_pParticleSystemMgr->IsPerfectSortingEnabled();
//	g_pParticleSystemMgr->EnablePerfectSorting( true );

	// Run through the frames...
	DmeFramerate_t framerate = GetFrameRate();
	DmeTime_t frameTime( nFrame, framerate );

	int w, h, layoffWidth, layoffHeight;
	g_pMovieMaker->GetPreviewSize( &w, &h );
	g_pMovieMaker->GetLayoffSize( &layoffWidth, &layoffHeight );
	Rect_t effectRect = { 0, 0, layoffWidth, layoffHeight };

	if ( SlugOrNoClip( frameTime ) )
	{
		g_pMovieMaker->ClearToBlack();
	}
	else
	{
		// If the overlay or an effect won't be obliterating the 3D rendered image...
		if ( !OpaqueOverlay( frameTime ) )
		{
			DmeTime_t timeStepSize = GetShutterSpeed();
			DmeTime_t remainderStepSize( DmeTime_t( 1, framerate ) - timeStepSize );

			int nMotionBlurTimeSteps = NumMotionBlurTimeSteps();
			DmeTime_t curSampleTime = frameTime;
			if ( IsSessionMotionBlurEnabled() )
			{
				timeStepSize /= ( float )nMotionBlurTimeSteps;
				curSampleTime -= timeStepSize * ( (float)nMotionBlurTimeSteps - 1.0f ) / 2.0f;
			}

			// Iterate over all of the samples
			int nCurSample = 0;
			for ( int nTimeStep = 0; nTimeStep < nMotionBlurTimeSteps; ++nTimeStep )
			{
				for ( int nSubSample = 0; nSubSample < nSamplesPerTimeStep; ++nSubSample, ++nCurSample )
				{
					// let all the engine-simulated tempents move _only_ on the first subsample
					float timestep = 0.0f;
					if ( nSubSample == 0 )
					{
						timestep = nTimeStep == 0 ? remainderStepSize.GetSeconds() : timeStepSize.GetSeconds();
					}

					enginetools->SetClientFrameTime( timestep );

					UpdateSpotlight( frameTime, nCurSample, nNumTotalSamples );

					SetupRenderState( frameTime, curSampleTime );

					bool bEngineCameraEffects = IsSessionEngineCameraEffectsEnabled() && !IsSessionProgressiveRefinementEnabled();
					RenderLayoffFrame( curSampleTime, nCurSample, nNumTotalSamples, bEngineCameraEffects, bStereoLeft );
				}

				curSampleTime += timeStepSize;

			} // each timestep

		}
		else
		{
			// Even if we can't see the underlying 3D scene due to an opaque overlay,
			// we need to let any channels (such as opacity) in the effects update properly
			float timeStepSize = DmeTime_t( 1, framerate ).GetSeconds();
			if ( IsSessionMotionBlurEnabled() )
			{
				timeStepSize /= ( float )nSamplesPerTimeStep;
			}
			enginetools->SetClientFrameTime( timeStepSize );
			SetupRenderState( frameTime, frameTime );
		}

	} // Real film clip (not a slug or empty space)

	RenderEffects( frameTime, effectRect, effectRect );		// Render screen-space effects
	g_pMovieMaker->CopyFinalResultToLDRResult();

	g_pMovieMaker->PushLDRResult();
	LayoffFrame( nFrame, bStereoLeft );						// Add this frame to the movie
	g_pMovieMaker->PopLDRResult();

	m_nCurrentSample = 0;

	// Restore sorting state
//	g_pParticleSystemMgr->EnablePerfectSorting( bIsPerfectSorting );
}

//-----------------------------------------------------------------------------
// Begin executing the engine in a mode that causes it to cache the results of
// certain per-frame operations such as sun glows can be cached once and re-used
//-----------------------------------------------------------------------------
void CMovieDoc::CacheFullSceneState()
{
	m_bCacheFullSceneState = true;
}

//-----------------------------------------------------------------------------
// End executing the engine in a mode that causes it to use the cached results of
// certain per-frame operations such as sun glows
//-----------------------------------------------------------------------------
void CMovieDoc::UncacheFullSceneState()
{
	m_bCacheFullSceneState = false;
}



//-----------------------------------------------------------------------------
// Composites frames for the poster
//-----------------------------------------------------------------------------
void CMovieDoc::CompositeAndLayoffPoster( int nWidth, int nHeight, DmeTime_t frameTime, bool bQuickThumbnail )
{
	if ( !GetCurrentCameraOrLight() )
		return;

	BGR888_t *pPosterTileBuf = NULL;

	char fileName[256];
	Q_snprintf( fileName, sizeof( fileName ), "%s.tga", GetSessionMovieFilename() );

	// Previewing isn't allowed during poster making
	FinishPreviewing();

	// These are the size of tiles we have to work with in MovieMaker
	// We must piece together the desired poster from these tiles
	// They have slop under the covers, but we treat them as "LayoffSize" here
	int nTileWidth, nTileHeight;
	g_pMovieMaker->GetLayoffSize( &nTileWidth, &nTileHeight );

	DmeTime_t timeStepSize = GetShutterSpeed() / NumMotionBlurTimeSteps();
	DmeTime_t curSampleTime = frameTime - timeStepSize * ( NumMotionBlurTimeSteps() - 1.0f ) / 2.0f;

	int nSamplesPerTimeStep = 1;
	int nNumTotalSamples = 1;

	// First, we need to render a decent image and compute a low resolution glow texture
	if ( !bQuickThumbnail )
	{
		ComputeSampleCounts( &nSamplesPerTimeStep, &nNumTotalSamples );

		// Perfect sort particles when laying off
		//bool bIsPerfectSorting = g_pParticleSystemMgr->IsPerfectSortingEnabled();
		//g_pParticleSystemMgr->EnablePerfectSorting( true );

		// Cache the full scene state (such as sun glows, water textures etc)
		CacheFullSceneState();

		if ( g_pMovieMaker->GetHDRMode() != HDR_TYPE_NONE )
		{
			// Don't bother with bloom buffer if we're showing ambient occlusino
			if ( !GetSessionShowAmbientOcclusion() )
			{
				// This turns off bloom for the poster tiles
				m_bIsRenderingPoster = false;

				// Accumulate an image to subsequently glow (assume motion blur and depth of field)...
				for( int nCurSample=0; nCurSample < nNumTotalSamples; nCurSample++)
				{
					enginetools->SetClientFrameTime( ( nCurSample % nSamplesPerTimeStep ) == 0 ? timeStepSize.GetSeconds() : 0.0f );
					SetupRenderState( frameTime, curSampleTime );
					RenderInteractiveFrame( frameTime, nCurSample, nNumTotalSamples, false );
					
					if ( ( nCurSample % nSamplesPerTimeStep ) == 0 )
					{
						curSampleTime += timeStepSize;
					}
				}

				// At this point, MovieMaker has a cached 1/4-sized glow image (in m_AccumBuffHalfSize0)

				// This turns off bloom for the poster tiles
				m_bIsRenderingPoster = true;
			}
		}
		else
		{
			enginetools->SetClientFrameTime( frameTime.GetSeconds() );
			SetupRenderState( frameTime, frameTime );
			RenderInteractiveFrame( frameTime, 0, 1, false );
		}

		//g_pParticleSystemMgr->EnablePerfectSorting( bIsPerfectSorting );
	}

	// Compute aspect ratios of poster and offscreen surfaces
	RenderPosterInfo_t info;
	info.m_time = frameTime;
	info.m_nTotalWidth = nWidth;
	info.m_nTotalHeight =  nHeight;
	info.m_flPosterAspect = nWidth / (float)nHeight;
	info.m_flTileAspect = nTileWidth / (float)nTileHeight;

	float flPosterWidthInTiles  = nWidth  / (float)nTileWidth;
	float flPosterHeightInTiles = nHeight / (float)nTileHeight;

	if ( !bQuickThumbnail )
	{
		int nBufSize = nTileWidth * nTileHeight;

		// If we're doing any AO modes, we need to feather using the guardbanded image
		if ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED )
		{
			int nGuardBandWidth, nGuardBandHeight;
			g_pMovieMaker->GetGuardbandSize( &nGuardBandWidth, &nGuardBandHeight );
			nBufSize = ( nTileWidth + 2*nGuardBandWidth ) * ( nTileHeight + 2*nGuardBandHeight );
		}

		// Allocate space for TGA data
		pPosterTileBuf = new BGR888_t[ nBufSize ];

		// Open and fill the file with black
		if ( !TGAWriter::WriteDummyFileNoAlloc( fileName, nWidth, nHeight, IMAGE_FORMAT_BGR888 ) )
		{
			Warning( "Couldn't write dummy file.\n" );
			delete[] pPosterTileBuf;
			UncacheFullSceneState();
			return;
		}
	}

	// Times for poster rendering (different number of samples than glow buffer above)
	timeStepSize = GetShutterSpeed() / (float) NumMotionBlurTimeSteps();
	curSampleTime = frameTime - timeStepSize * ( NumMotionBlurTimeSteps() - 1.0f ) / 2.0f;

	// Perfect sort particles when laying off
	//bool bIsPerfectSorting = g_pParticleSystemMgr->IsPerfectSortingEnabled();
	//g_pParticleSystemMgr->EnablePerfectSorting( true );

	// Run through the tiles...
	bool bUseProgressiveRefinement = IsSessionProgressiveRefinementEnabled();
	bool bUseMotionBlur = bUseProgressiveRefinement && IsSessionMotionBlurEnabled();
	CMatRenderContextPtr pRenderContext( materials );
	for ( int nYTile=0; nYTile < ( (int) (flPosterHeightInTiles + 1.0f)); nYTile++ )
	{
		for ( int nXTile=0; nXTile < ( (int) (flPosterWidthInTiles + 1.0f)); nXTile++ )
		{
			if ( bUseMotionBlur && !bQuickThumbnail )
			{
				curSampleTime = frameTime - timeStepSize * ( NumMotionBlurTimeSteps() - 1.0f ) / 2.0f;
			}

			info.m_nViewportX = nXTile * nTileWidth;
			info.m_nViewportY = nYTile * nTileHeight;

			// Floating point offcenter projection frustum
			info.m_flLeft   = info.m_nViewportX / (float)nWidth;
			info.m_flTop    = info.m_nViewportY / (float)nHeight;
			info.m_flRight  = 1.0f;	// Optionally overwritten below by slop tiles
			info.m_flBottom = 1.0f;	// Optionally overwritten below by slop tiles

			// Integer viewport dimensions
			if ( nXTile < ( (int) flPosterWidthInTiles) )		// If we're not in the right column (where the slop goes)
			{
				info.m_nViewportWidth = nTileWidth;
				info.m_flRight = (nXTile + 1) * nTileWidth / (float) nWidth;
			}
			else
			{
				info.m_nViewportWidth = nWidth - nTileWidth * ((int) flPosterWidthInTiles);
			}

			if ( nYTile < ( (int) flPosterHeightInTiles) )		// If we're not in the bottom row (where the slop goes)
			{
				info.m_nViewportHeight = nTileHeight;
				info.m_flBottom = (nYTile + 1) * nTileHeight / (float) nHeight;
			}
			else
			{
				info.m_nViewportHeight = nHeight - nTileHeight * ((int) flPosterHeightInTiles);
			}

			info.m_nNumTotalSamples = bQuickThumbnail ? 1 : nNumTotalSamples;

			// Iterate over all of the samples
			for( int nCurSample=0; nCurSample < info.m_nNumTotalSamples; nCurSample++ )
			{
				bool bSimulate = nCurSample == 0; // always simulate on the first sample
				if ( bUseMotionBlur && !bQuickThumbnail )
				{
					// Every IFM_POSTER_SAMPLES_PER_TIME_STEP-th sample, increment the sample time
					if ( ( ( nCurSample % nSamplesPerTimeStep ) == 0) && ( nCurSample != 0 ) )
					{
						curSampleTime += timeStepSize;			// Step to next time step
						bSimulate = true;
					}
				}
				enginetools->SetClientFrameTime( bSimulate ? timeStepSize.GetSeconds() : 0.0f );

				UpdateSpotlight( frameTime, nCurSample, info.m_nNumTotalSamples );

				// Determine which clip is active at the frame time
				SetupRenderState( frameTime, curSampleTime );

				// Debugging
//				Msg( "Offcenter poster tile: %f %f %f %f\n", info.m_flLeft, info.m_flRight, info.m_flTop, info.m_flBottom );

				// Render offcenter projection into appropriate viewport of tile
				info.m_nSample = nCurSample;
				RenderPosterTile( info );

			} // End iterating over samples
			
			// Render screen-space effects
			Rect_t effectRect = { info.m_nViewportX, info.m_nViewportY, info.m_nViewportWidth, info.m_nViewportHeight };
			Rect_t totalRect = { 0, 0, info.m_nTotalWidth, info.m_nTotalHeight };

			if ( g_pMovieMaker->GetHDRMode() != HDR_TYPE_NONE )
			{
				// Render appropriate subrect from glow texture onto the layoff result
				const CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
				float flBloomScale = pCamera ? pCamera->GetBloomScale() : 0.28f;
				float flBloomWidth = pCamera ? pCamera->GetBloomWidth() : 9.0f;
				flBloomScale = GetSessionShowAmbientOcclusion() ? 0.0f : flBloomScale;
				g_pMovieMaker->CompositeGlowSubrect( effectRect, totalRect, flBloomScale, flBloomWidth );
			}

			RenderEffects( info.m_time, effectRect, totalRect );

			if ( !bQuickThumbnail )
			{
				// If we're using any AO mode, we need to work at the guardband-padded resolution using the 720p 8888 PaddedTemp texture
				if ( GetSessionAmbientOcclusionMode() != AOMODE_DISABLED )
				{
					int nGuardBandWidth, nGuardBandHeight;
					g_pMovieMaker->GetGuardbandSize( &nGuardBandWidth, &nGuardBandHeight );
					Rect_t paddedRect = { 0, 0, info.m_nViewportWidth + 2*nGuardBandWidth, info.m_nViewportHeight + 2*nGuardBandHeight };

					// If we have a non-trivial viewport
					if ( ( info.m_nViewportWidth > 0 ) && ( info.m_nViewportHeight > 0 ) )
					{
						g_pMovieMaker->CopyFeatheredPosterResultToPaddedTemp();
						g_pMovieMaker->PushPaddedTempTexture();

						pRenderContext->ReadPixelsAndStretch( &paddedRect, &paddedRect, (unsigned char*)pPosterTileBuf, 
							IMAGE_FORMAT_BGR888, ( nTileWidth + 2*nGuardBandWidth ) * ImageLoader::SizeInBytes( IMAGE_FORMAT_BGR888 ) );
						g_pMovieMaker->PopPaddedTempTexture();

						// Write out rect to existing TGA file
						if ( !TGAWriter::WriteRectNoAllocFeather( (unsigned char*)pPosterTileBuf, fileName, 
							nXTile * nTileWidth, nYTile * nTileHeight, info.m_nViewportWidth, info.m_nViewportHeight,
							nGuardBandWidth, nGuardBandHeight, nTileWidth + 2*nGuardBandWidth, IMAGE_FORMAT_BGR888 ) )
						{
							Warning( "Couldn't write poster tile.\n" );
							UncacheFullSceneState();
							return;
						}
					}
				}
				else // Not doing any AO/feathering, just laying down 720p tiles next to each other using the 720p 8888 LDRResult texture
				{
					// Src from center 720p region
					Rect_t srcRect = { 0, 0, info.m_nViewportWidth, info.m_nViewportHeight };
					g_pMovieMaker->GetGuardbandSize( &srcRect.x, &srcRect.y );

					Rect_t dstRect = { 0, 0, info.m_nViewportWidth, info.m_nViewportHeight };

					g_pMovieMaker->CopyFinalResultToLDRResult();
					g_pMovieMaker->PushLDRResult();
					pRenderContext->ReadPixelsAndStretch( &srcRect, &dstRect, (unsigned char*)pPosterTileBuf, 
						IMAGE_FORMAT_BGR888, nTileWidth * ImageLoader::SizeInBytes( IMAGE_FORMAT_BGR888 ) );
					g_pMovieMaker->PopLDRResult();

					// Write out rect to existing TGA file
					if ( !TGAWriter::WriteRectNoAlloc( (unsigned char*)pPosterTileBuf, fileName, 
						nXTile * nTileWidth, nYTile * nTileHeight, info.m_nViewportWidth, info.m_nViewportHeight, nTileWidth, IMAGE_FORMAT_BGR888 ) )
					{
						Warning( "Couldn't write poster tile.\n" );
						UncacheFullSceneState();
						return;
					}
				}

			} // !bQuickThumbnail

		} // End x tiles

	} // End y tiles

	if ( !bQuickThumbnail )
	{
		delete[] pPosterTileBuf;
	}

	// Restore particle sorting state
	//g_pParticleSystemMgr->EnablePerfectSorting( bIsPerfectSorting );

	// Uncache the full scene state (such as sun glows, water textures etc)
	UncacheFullSceneState();

	m_bIsRenderingPoster = false;
	UpdateEntityVisibility();
	Pause();

	m_nCurrentSample = 0;
}

void CMovieDoc::StopUpdatingEngineWindow()
{
	m_bUpdateEngineWindow = false;
}

void CMovieDoc::StartUpdatingEngineWindow()
{
	m_bUpdateOnNextFrame = true;
}

bool CMovieDoc::ShouldUpdateEngineWindow()
{
	return m_bUpdateEngineWindow;
}


//-----------------------------------------------------------------------------
// Deterimines autofocus depth by casting a ray into the world
// Returns depth in inches
//-----------------------------------------------------------------------------
void CMovieDoc::SetAutoFocusDepth( float fX, float fY )
{   
	matrix3x4_t matViewMatrix;
	CTraceFilterHitAll traceFilter;
	Vector vViewDirection, vViewLeft, vViewUp;
	CBaseTrace tr;
	Ray_t ray;

	// Grab the position and orientation of the camera in world/view space
	CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	if ( !pCamera )
		return;

	pCamera->GetAbsTransform( matViewMatrix );	// Grab the transformation matrix
	MatrixGetColumn( matViewMatrix, 0, vViewDirection );
	MatrixGetColumn( matViewMatrix, 1, vViewLeft );
	MatrixGetColumn( matViewMatrix, 2, vViewUp );

	// Compute screen aspect
	int width, height;
	g_pMovieMaker->GetPreviewSize( &width, &height );
	float flAspect = width / (float) height;
 
	// Compute horizontal and vertical FOV
	float fovX = pCamera->GetFOVx();
	float fovY = CalcFovY( fovX, flAspect );

	float fZNear = pCamera->GetNearZ();

	// Compute half-width and half-height
	float fHalfAngleRadians = fovX * ( 0.5f * M_PI / 180.0f );
	float fHalfWidth = tan( fHalfAngleRadians ) * fZNear;
	fHalfAngleRadians = fovY * ( 0.5f * M_PI / 180.0f );
	float fHalfHeight = tan( fHalfAngleRadians ) * fZNear;

	// Find point on front plane which corresponds to picked point on screen using basis of camera orientation
	Vector vEyePoint;
	MatrixGetColumn( matViewMatrix, 3, vEyePoint );
	Vector vNearIntersect =  vEyePoint + fZNear * vViewDirection +
							(-vViewLeft * (fX * 2.0f - 1.0f) * fHalfWidth) +
							(-vViewUp *   (fY * 2.0f - 1.0f) * fHalfHeight);

//	Warning( "Half Width& Height: %1.3f, %1.3f\n", fHalfWidth, fHalfHeight );

//	Vector vScreenMidpoint =  vEyePoint + fZNear * vViewDirection;
//	Warning( "Eye Point (%1.3f, %1.3f, %1.3f)\n", vEyePoint.x, vEyePoint.y, vEyePoint.z );
//	Warning( "Screen Midpoint (%1.3f, %1.3f, %1.3f)\n", vScreenMidpoint.x, vScreenMidpoint.y, vScreenMidpoint.z );

	// Trace direction from the eye through the intersection point on the near plane
	Vector vTraceDirection = vNearIntersect - vEyePoint;
	vTraceDirection.NormalizeInPlace();

	// Initialize the ray to trace
	Vector vRayEnd = vEyePoint + 5000.0f * vTraceDirection;
	ray.Init( vEyePoint, vRayEnd );

	// Trace the ray against opaque world and prop geometry
	enginetools->TraceRay( ray, MASK_OPAQUE | CONTENTS_HITBOX, &traceFilter, &tr );

	// If we hit something
	if ( tr.fraction < 1.0f )
	{
		Vector vViewRay = tr.endpos - vEyePoint;
		float flDistance = vViewRay.Length();

		CAppUndoScopeGuard sg( NOTIFY_SETDIRTYFLAG, "Set Camera Focal Distance" );
		pCamera->SetFocalDistance( flDistance );	// Set the focal distance
		
		m_bCameraDirty = true;

		int nFeet = (int) (flDistance / 12.0f);
		float flInches = flDistance - 12.0f * nFeet;
		Warning( "Focal Distance: %d' %1.2f''\n", nFeet, flInches );
	}
}

int CMovieDoc::NumMotionBlurTimeSteps( CDmeCamera *pCamera /* = NULL */ )
{
	if ( !IsSessionMotionBlurEnabled() )
		return 1;

	// Map {0, 1, 2, 3, 4} to {8, 16, 32, 64, 128 }
	return (int) pow(2.0f, GetMotionBlurQuality( pCamera )+3 );
}

void CMovieDoc::ComputeSampleCounts( int *pNSamplesPerTimeStep, int *pNTotalSamples, CDmeCamera *pCamera /* = NULL */ )
{
	*pNSamplesPerTimeStep = *pNTotalSamples = 1;

	if ( !IsSessionProgressiveRefinementEnabled() )
		return;

	if ( IsSessionMotionBlurEnabled() )
	{
		*pNTotalSamples *= NumMotionBlurTimeSteps( pCamera );
	}

	if ( IsSessionDepthOfFieldEnabled() )
	{
		*pNTotalSamples *= s_DoFQualityToSamples[GetDepthOfFieldQuality( pCamera )];
		*pNSamplesPerTimeStep *= s_DoFQualityToSamples[GetDepthOfFieldQuality( pCamera )];
	}

	if ( IsSessionAntialiasingEnabled() )
	{
		*pNTotalSamples *= SFM_SUBPIXEL_JITTER_SAMPLES;
		*pNSamplesPerTimeStep *= SFM_SUBPIXEL_JITTER_SAMPLES;
	}
}


int CMovieDoc::GetTotalSamples( void )
{
	int nSamplesPerTimeStep, nTotalSamples;
	ComputeSampleCounts( &nSamplesPerTimeStep, &nTotalSamples );
	return nTotalSamples;
}

int CMovieDoc::GetCurrentSample( void )
{
	return clamp( m_nCurrentSample, 0, GetTotalSamples() );
}


void CMovieDoc::PrintCurrentTimeAndDate( char *pBuf, int sizeOfBuf )
{
	struct tm localTime;
	Plat_GetLocalTime( &localTime );

	static char *months[] = { "JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC" };
	_snprintf( pBuf, sizeOfBuf, "%02d %s %4d %02d:%02d:%02d", localTime.tm_mday, months[localTime.tm_mon], localTime.tm_year+1900, localTime.tm_hour, localTime.tm_min, localTime.tm_sec );
}

void CMovieDoc::SetSessionSettingEngineSyncedToFixedFPS( bool bSync )
{
	m_appSettings.m_bSyncEngineFramerate = bSync;

	// If currently playing update the engine frame sync mode immediately,
	// if this is not done toggling the sync during playback will not 
	// have an effect until playback is stopped and restarted.
	if ( m_Simulation.m_bPaused == false )
	{
		SetEngineFrameSync( bSync );
	}
}

bool CMovieDoc::GetSessionSettingEngineSyncedToFixedFPS() const
{
	return m_appSettings.m_bSyncEngineFramerate;
}

bool CMovieDoc::IsEngineSyncedToFixedFPS() const
{
	// Don't do this stuff during movie layoff, either
	if ( IsLayingOffMovie() )
	{
		return false;
	}

	if ( IsRenderingPoster() )
	{
		return false;
	}

	return GetSessionSettingEngineSyncedToFixedFPS(); 
}

void LeftJustifyString( const char *pString, char *pBuf, int nBufLen )
{
	int nStrLen = V_strlen( pString );
	V_strncpy( pBuf, pString, nBufLen );
	for ( int i = nStrLen; i < nBufLen - 1; ++i )
	{
		pBuf[ i ] = ' ';
	}
	pBuf[ nBufLen - 1 ] = '\0';
}

void DebugPrintElementToFile( FileHandle_t hFile, CDmElement *pElement )
{
	if ( !pElement )
		return;

	g_pFileSystem->FPrintf( hFile, "%s\n", pElement->GetTypeString() );
	for ( CDmAttribute *pAttr = pElement->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
	{
		if ( pAttr->IsFlagSet( FATTRIB_HIDDEN ) )
			continue;

		DmAttributeType_t type = pAttr->GetType();
		if ( type == AT_ELEMENT || type == AT_ELEMENT_ARRAY )
			continue;

		char buf[ 64 ];
		g_pFileSystem->FPrintf( hFile, "\t%s:\t%s\n", pAttr->GetName(), pAttr->GetValueAsString( buf, sizeof( buf ) ) );
	}
}

//-----------------------------------------------------------------------------
// Called before the client renders a frame
//-----------------------------------------------------------------------------
void CMovieDoc::RenderFrameBegin()
{
	VPROF_BUDGET( "CMovieDoc::RenderFrameBegin", VPROF_BUDGETGROUP_TOOLS );
		  
	// Get simulation time.
	DmeTime_t renderTime = GetTime();

	CPixHelper pixhelper( "SFM engine viewport" );

	// Not in game? We still want to do the overlay materials + effects
	if ( IsLevelLoading() || !enginetools->IsInGame() )
	{
		int w, h, layoffWidth, layoffHeight;
		g_pMovieMaker->GetPreviewSize( &w, &h );
		g_pMovieMaker->GetLayoffSize( &layoffWidth, &layoffHeight );
		g_pMovieMaker->ClearToBlack();

		if ( !SlugOrNoClip( renderTime ) )
		{
			SetupRenderState( renderTime, renderTime );   

			Rect_t effectRect = { 0, 0, layoffWidth, layoffHeight };
			RenderEffects( renderTime, effectRect, effectRect );		// Render screen-space effects
		}
		return;
	}

	if ( m_LayoffState.m_bIsLayingOff )
	{
		DmeFramerate_t framerate = GetFrameRate();
		DmeTime_t frameTime( m_LayoffState.m_nCurrentLayoffFrame, framerate );

		// Previewing isn't allowed during layoff
		FinishPreviewing();

		// We need to do special stuff the first frame of layoff
		if ( !m_LayoffState.m_bHitFirstLayoffFrame )
		{
			Unpause();

			OnLayoffFirstFrame();
			m_LayoffState.m_bHitFirstLayoffFrame = true;
		}

		CDmeFilmClip *pClip = FindFilmClipAtTime( m_hCurrentMovie, frameTime );

		// Maintain the progress dialog
		bool bSkipFrame = false;
		int nSamplesPerTimeStepThisFrame, nSamplesThisFrame;
		ComputeSampleCounts( &nSamplesPerTimeStepThisFrame, &nSamplesThisFrame );
		if ( m_LayoffInfo.m_bRenderOnlySelectedClips )
		{
			CUtlVector< CDmeFilmClip* > selected;
			GetSelectedClips( SELECT_MOVIE, selected );
			bSkipFrame = selected.Find( pClip ) < 0;
		}
		m_LayoffState.m_nSamplesLayedOff += ( bSkipFrame || SlugOrNoClip( frameTime ) ) ? 1 : nSamplesThisFrame;
		float flProgress = m_LayoffState.m_nSamplesLayedOff / ( float )m_LayoffState.m_nTotalSamplesToLayOff;
		m_hLayoffProgressDialog->SetProgressFraction( flProgress );

		if ( bSkipFrame )
		{
			g_pMovieMaker->ClearToBlack();
			m_nCurrentSample = 0;
			m_LayoffState.m_fLastLayoffFrameTime = enginetools->GetRealTime();
			++m_LayoffState.m_nCurrentLayoffFrame;
			return;
		}

		Sim_ChangeClip( pClip );

		if ( m_bWaitingForLevelLoad )
		{
			g_pMovieMaker->ClearToBlack();
			m_nCurrentSample = 0;
			m_LayoffState.m_fLastLayoffFrameTime = enginetools->GetRealTime();
			return;
		}

		// If we need an image, render all frames we need to render
		VideoFileType_t videoTarget = GetSessionMovieVideoTarget();
		if ( videoTarget != VIDEO_FILE_TYPE_NONE )
		{
			// If stereoscopic, all an extra time (left first!
			if ( GetSessionMovieStereoscopic() )
			{
				CompositeAndLayoffFrame( m_LayoffState.m_nCurrentLayoffFrame, true );
			}

			CompositeAndLayoffFrame( m_LayoffState.m_nCurrentLayoffFrame, false );
		}

		float fCurrentTime = enginetools->GetRealTime();

		// Append to journal file
		if ( videoTarget != VIDEO_FILE_TYPE_NONE )
		{
			int nSamplesPerTimeStep = 1;
			int nNumTotalSamples = 1;
			ComputeSampleCounts( &nSamplesPerTimeStep, &nNumTotalSamples, pClip->GetCamera() );

			char shotname[ 17 ];
			LeftJustifyString( pClip->GetName(), shotname, sizeof( shotname ) );

			char mapname[ 25 ];
			LeftJustifyString( GetMapName(), mapname, sizeof( mapname ) );

			FileHandle_t hJournalFile = g_pFileSystem->Open( m_LayoffState.m_pJournalFileName.String(), "a" );
			g_pFileSystem->FPrintf( hJournalFile, "%6d%7.3f%7.0f %s %s%5d %5d %5d\n",
				m_LayoffState.m_nCurrentLayoffFrame, fCurrentTime - m_LayoffState.m_fLastLayoffFrameTime, fCurrentTime - m_LayoffState.m_fLayoffStartTime,
				shotname, mapname, nSamplesPerTimeStep, nNumTotalSamples / nSamplesPerTimeStep, nNumTotalSamples );

			// TODO - loop effects clips on sequence and shot, and print them out, with all their attributes
// 			CUtlVector< CDmeClip* > fxclips;
// 
// 			pClip->FindClipsIntersectingTime( DMECLIP_FX, pClip->GetStartTime(), pClip->GetEndTime(), DMESKIP_MUTED, fxclips );
// 
// 			DmeTime_t tStart = m_hCurrentMovie->FromChildMediaTime( pClip->GetStartTime() );
// 			DmeTime_t tEnd   = m_hCurrentMovie->FromChildMediaTime( pClip->GetEndTime() );
// 			m_hCurrentMovie->FindClipsIntersectingTime( DMECLIP_FX, tStart, tEnd, DMESKIP_MUTED, fxclips );
// 
// 			for ( int i = 0; i < fxclips.Count(); ++i )
// 			{
// 				DebugPrintElementToFile( hJournalFile, fxclips[ i ] );
// 			}

			g_pFileSystem->Close( hJournalFile );
		}

		m_LayoffState.m_fLastLayoffFrameTime = fCurrentTime;

		++m_LayoffState.m_nCurrentLayoffFrame;
		++m_LayoffState.m_nNumberOfFramesLayedOff;

		DmeTime_t nextFrameTime( m_LayoffState.m_nCurrentLayoffFrame, framerate );
		CDmeFilmClip *pNextClip = FindFilmClipAtTime( m_hCurrentMovie, nextFrameTime );
		if ( ( nextFrameTime >= m_LayoffInfo.m_endTime ) || !pNextClip )
		{
			EndLayoff();
			Pause();

			if ( videoTarget != VIDEO_FILE_TYPE_NONE )
			{
				FileHandle_t hJournalFile = g_pFileSystem->Open( m_LayoffState.m_pJournalFileName.String(), "a" );
				g_pFileSystem->FPrintf( hJournalFile, "finished rendering %d frames\n", m_LayoffState.m_nNumberOfFramesLayedOff );
				g_pFileSystem->Close( hJournalFile );
			}
		}
		return;
	}

	if ( m_bIsRenderingPoster )
	{
		float singleframe = DmeTime_t( 1, GetFrameRate() ).GetSeconds();
		float dt = ( m_PosterTime - renderTime ).GetSeconds();
		if ( fabs( dt ) <= singleframe / 2.0f )
		{
			CompositeAndLayoffPoster( GetSessionMovieWidth(), GetSessionMovieHeight(), m_PosterTime, false );
			JumpToTime( m_PosterTime );
		}
		else
		{
			enginetools->SetClientFrameTime( MIN( singleframe, dt ) );
 		}
		return;
	}

	// must be doing interactive rendering
	if ( !ShouldUpdateEngineWindow() && !m_bUpdateOnNextFrame ) 
		return;

	// If previewing, slam simulation time with the preview time
	if ( m_Simulation.m_bPreviewing )
	{
		renderTime = m_Simulation.m_previewTime;
	}
	else
	{
		PerformRebuildThumbnail();
	}

	bool bDoProgressiveRefinement = IsSessionProgressiveRefinementEnabled();
	bool bUseMotionBlur			  = IsSessionMotionBlurEnabled();

	if ( IsSessionShowingFocalPlane() || m_bForceFocalPlaneDrawing || m_bShowTransformManipulatorDepthPlane )
	{
		bDoProgressiveRefinement = false;
		bUseMotionBlur = false;
	}

	if ( ShouldUsePlayerCamera() || 
		 IsRecordingGame() || 
		 IsScrubbing() || 
		 IsPreviewing() || 
		 !bDoProgressiveRefinement ||
		( m_lastRenderTime != renderTime ) || 
		m_bCameraDirty || 
		m_bRefreshEngineWindow || 
		m_bUpdateOnNextFrame ||
		m_bWorkCameraActive )
	{
		m_nCurrentSample = 0;									// Always draw the zeroth DoF/AA sample at current time

		bool bEngineCameraEffects = IsSessionEngineCameraEffectsEnabled();

		SetupRenderState( renderTime, renderTime );
		RenderInteractiveFrame( renderTime, m_nCurrentSample, 1, bEngineCameraEffects );

		bool comicCreatorNeedsUpdate = (!ShouldUsePlayerCamera() && !IsRecordingGame() && !m_bWorkCameraActive) && (m_bCameraDirty || m_bRefreshEngineWindow );
		if ( comicCreatorNeedsUpdate )
		{
			if ( CComicBookController *pComicBookController = CComicBookController::SharedController() )
			{
//				Msg( "interactive render available\n" );
 				pComicBookController->OnLDRResultWritten( 0 , 1 );
			}
		}

		int nSamplesPerTimeStep, nTotalSamples;
		ComputeSampleCounts( &nSamplesPerTimeStep, &nTotalSamples );
		if ( nTotalSamples == 1 )
		{
			m_nCurrentSample = 1; // if we're only rendering 1 sample anyways, we're now done
		}

		m_bRefreshEngineWindow = false;
		m_bCameraDirty = false;
	}
	else  // accumulation / non-scrubbing case 
	{
		DmeTime_t timeStepSize = GetShutterSpeed() / (float) NumMotionBlurTimeSteps();

		int nSamplesPerTimeStep, nTotalSamples;
		ComputeSampleCounts( &nSamplesPerTimeStep, &nTotalSamples );

		bool bSimulate = m_nCurrentSample == 0; // always simulate the first sample

		// Every IFM_SAMPLES_PER_TIME_STEP-th sample, set the current sample time
		if ( ( m_nCurrentSample % nSamplesPerTimeStep ) == 0 )
		{
			if ( m_nCurrentSample == 0 )
			{
				m_curSampleTime = renderTime;

				if ( bUseMotionBlur ) 
				{
					// Initial time sample (half of the shutter time back from renderTime)
					m_curSampleTime = renderTime - timeStepSize * ( NumMotionBlurTimeSteps() - 1.0f ) / 2.0f;
				}
				else
				{
					m_curSampleTime = renderTime;
				}
			}
			else if ( bUseMotionBlur )									// Every IFM_SAMPLES_PER_TIME_STEP-th sample...
			{
				m_curSampleTime += timeStepSize;						// Step to next time step
				bSimulate = true;
			}
		}

		if ( m_nCurrentSample < nTotalSamples )							// If we haven't already accumulated our final frame of samples
		{
			enginetools->SetClientFrameTime( bSimulate ? timeStepSize.GetSeconds() : 0.0f );
			SetupRenderState( renderTime, m_curSampleTime );
			bool bLDRResultWritten = RenderInteractiveFrame( renderTime, m_nCurrentSample, nTotalSamples, false );
			if ( bLDRResultWritten )
			{
				if ( CComicBookController *pComicBookController = CComicBookController::SharedController() )
				{
 					// Msg( "render available: %d / %d\n", m_nCurrentSample, nTotalSamples );
 					pComicBookController->OnLDRResultWritten( m_nCurrentSample, nTotalSamples );
				}
			}
		}

		m_nCurrentSample++;												// Increment sample for next time through...

	} // end accumulation / non-scrubbing case 

	m_lastRenderTime = renderTime;

	if ( !ShouldUpdateEngineWindow() && m_bUpdateOnNextFrame )
	{
		m_bUpdateOnNextFrame = false;
		m_bUpdateEngineWindow = true;
	}

} // CMovieDoc::RenderFrameBegin()



//-----------------------------------------------------------------------------
// Setup view for a single sample into a particular poster tile
//-----------------------------------------------------------------------------
void CMovieDoc::SetupPosterSampleView( const RenderPosterInfo_t& info, CViewSetup& viewSetup, int &nDrawFlags )
{
	const CDmeCamera *pCamera = CastElement< CDmeCamera >( GetCurrentCameraOrLight() );
	Assert( pCamera );
	if ( !pCamera )
		return;

	matrix3x4_t matAbsTransform;
	pCamera->GetAbsTransform( matAbsTransform );
	Vector vecEyePos;
	QAngle qEyeAngles;
	MatrixAngles( matAbsTransform, qEyeAngles, vecEyePos );

	int nGuardBandWidth, nGuardBandHeight;
	g_pMovieMaker->GetGuardbandSize( &nGuardBandWidth, &nGuardBandHeight );

	viewSetup.zNear = MAX( 1, pCamera->GetNearZ() ); // don't let zNear go below 1 inch
	viewSetup.zFar = pCamera->GetFarZ();
	viewSetup.x = 0;
	viewSetup.y = 0;
	viewSetup.width  = info.m_nViewportWidth  + 2 * nGuardBandWidth;
	viewSetup.height = info.m_nViewportHeight + 2 * nGuardBandHeight;

	float flFOVRadians = DEG2RAD( pCamera->GetFOVx() );
	flFOVRadians = ExpandFOVForGuardband( flFOVRadians, nGuardBandWidth / ( 0.5f * info.m_nTotalWidth ) );
	float t = tan( 0.5f * flFOVRadians ) * ( info.m_flTileAspect / ( 4.0f / 3.0f ) );
	viewSetup.fov = RAD2DEG( 2.0f * atan( t ) );

	// If the poster is less wide or the same as the offscreen aspect
	// Adjust viewSetup.fov as a function of fovY, which remains fixed
	if ( info.m_flPosterAspect <= info.m_flTileAspect )
	{
		float fovY = CalcFovY( viewSetup.fov, info.m_flTileAspect );
		viewSetup.fov = CalcFovX( fovY, info.m_flPosterAspect );
	}

	viewSetup.m_flAspectRatio = info.m_flPosterAspect;

	viewSetup.fovViewmodel = viewSetup.fov + GetViewModelFOVOffset();
	viewSetup.zNearViewmodel = 1;
	viewSetup.zFarViewmodel = viewSetup.zFar;

	viewSetup.m_bOrtho = false; 
	viewSetup.m_bRenderToSubrectOfLargerScreen = true;

	viewSetup.origin = vecEyePos;

	// Set up for an off-center projection matrix since we want to render a poster
	viewSetup.m_bOffCenter			= true;
	viewSetup.m_flOffCenterBottom	= 1.0f - info.m_flBottom;
	viewSetup.m_flOffCenterTop		= 1.0f - info.m_flTop;
	viewSetup.m_flOffCenterLeft		= info.m_flLeft;
	viewSetup.m_flOffCenterRight	= info.m_flRight;

	float flGuardBandVert  = nGuardBandHeight / (float) info.m_nTotalHeight;
	float flGuardBandHoriz = nGuardBandWidth  / (float) info.m_nTotalWidth;

	SetupDOFMatrixSkewView( pCamera, info.m_nSample, viewSetup );

	// Squeeze these in a bit to account for the guard band that surrounds the entire poster
	viewSetup.m_flOffCenterBottom	=   viewSetup.m_flOffCenterBottom							  / (1.0f + 2.0f * flGuardBandVert);
	viewSetup.m_flOffCenterTop		= ( viewSetup.m_flOffCenterTop + 2.0f * flGuardBandVert )	  / (1.0f + 2.0f * flGuardBandVert);
	viewSetup.m_flOffCenterLeft		=   viewSetup.m_flOffCenterLeft								  / (1.0f + 2.0f * flGuardBandHoriz);
	viewSetup.m_flOffCenterRight	= ( viewSetup.m_flOffCenterRight + 2.0f * flGuardBandHoriz	) / (1.0f + 2.0f * flGuardBandHoriz);

	// Only have the engine do bloom and tone mapping if not HDR
	viewSetup.m_bDoBloomAndToneMapping = g_pMovieMaker->GetHDRMode() == HDR_TYPE_NONE;

	viewSetup.m_nMotionBlurMode = MOTION_BLUR_DISABLE;
	viewSetup.m_bHDRTarget = g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT;
	viewSetup.m_bCacheFullSceneState = m_bCacheFullSceneState;
}

Vector2D CMovieDoc::GetJitter( const int nSample, const int nNumSamples )
{
	switch ( MAX(1, nNumSamples) )
	{
		case 1:
		case 2:
		case 4:
			return g_vJitterTable4[nSample % 4];
		case 8:
			return g_vJitterTable8[nSample % 8];
		case 16:
			return g_vJitterTable16[nSample % 16];
		case 32:
			return g_vJitterTable32[nSample % 32];
		case 64:
			return g_vJitterTable64[nSample % 64];
		case 128:
			return g_vJitterTable128[nSample % 128];
		case 256:
			return g_vJitterTable256[nSample % 256];
		case 512:
			return g_vJitterTable512[nSample % 512];
		default:
		case 1024:
			return g_vJitterTable1024[nSample % 1024];
	}
}

Vector2D CMovieDoc::DepthOfFieldJitter( const int nSample )
{
	int nSamplesPerTimeStep = 1;
	int nNumTotalSamples = 1;
	ComputeSampleCounts( &nSamplesPerTimeStep, &nNumTotalSamples );

	int nDoFSample = IsSessionAntialiasingEnabled() ? nSample / SFM_SUBPIXEL_JITTER_SAMPLES : nSample;
	return GetJitter( nDoFSample, nNumTotalSamples );
}


void CMovieDoc::SetupDOFMatrixSkewView( const CDmeCamera *pCamera, int nSample, CViewSetup& viewSetup )
{
	Vector vViewLeft, vViewUp;
	matrix3x4_t matViewMatrix;
	pCamera->GetAbsTransform( matViewMatrix );

	MatrixGetColumn( matViewMatrix, 1, vViewLeft );
	MatrixGetColumn( matViewMatrix, 2, vViewUp );

	// Be sure these are normalized
	vViewLeft.NormalizeInPlace();
	vViewUp.NormalizeInPlace();

	if ( IsSessionAntialiasingEnabled() && !IsSessionDepthOfFieldEnabled() )		// AA jitter but no DoF
	{
		Vector2D vAAJitter = g_vJitterTable4[nSample % SFM_SUBPIXEL_JITTER_SAMPLES];
		const float fHalfPixelRadius = 0.65;
		viewSetup.m_flOffCenterBottom += (vAAJitter.y / (float) viewSetup.height) * fHalfPixelRadius;
		viewSetup.m_flOffCenterTop    += (vAAJitter.y / (float) viewSetup.height) * fHalfPixelRadius;
		viewSetup.m_flOffCenterLeft   += (vAAJitter.x / (float) viewSetup.width)  * fHalfPixelRadius;
		viewSetup.m_flOffCenterRight  += (vAAJitter.x / (float) viewSetup.width)  * fHalfPixelRadius;
	}

	if ( IsSessionDepthOfFieldEnabled() )											// DoF (independent of AA jitter)
	{
		// Try to match the amount of blurriness from legacy fulcrum method
		const float flDoFHack = 0.0008f;
		Vector2D vDoFJitter = DepthOfFieldJitter( nSample ) * pCamera->GetAperture() * flDoFHack;

		float fov43 = pCamera->GetFOVx();
		float fHalfAngleRadians43 = DEG2RAD( 0.5f * fov43 );
		float t = tan( fHalfAngleRadians43 ) * (viewSetup.m_flAspectRatio / ( 4.0f / 3.0f ));

		float flZFocalWidth = t * pCamera->GetFocalDistance() * 2.0f;									// Width of Viewport at Focal plane
		Vector2D vFocalZJitter = vDoFJitter * flZFocalWidth;

		viewSetup.m_flOffCenterBottom += vDoFJitter.y;
		viewSetup.m_flOffCenterTop    += vDoFJitter.y;
		viewSetup.m_flOffCenterLeft   += vDoFJitter.x;
		viewSetup.m_flOffCenterRight  += vDoFJitter.x;

		viewSetup.origin += vViewLeft * vFocalZJitter.x - vViewUp * vFocalZJitter.y * (1.0f / viewSetup.m_flAspectRatio);

		Vector2D vAAJitter = g_vJitterTable32[nSample % 32];										// Jitter in addition to DoF offset
		const float fHalfPixelRadius = 0.6f;
		viewSetup.m_flOffCenterBottom += (vAAJitter.y / (float) viewSetup.height) * fHalfPixelRadius;
		viewSetup.m_flOffCenterTop    += (vAAJitter.y / (float) viewSetup.height) * fHalfPixelRadius;
		viewSetup.m_flOffCenterLeft   += (vAAJitter.x / (float) viewSetup.width)  * fHalfPixelRadius;
		viewSetup.m_flOffCenterRight  += (vAAJitter.x / (float) viewSetup.width)  * fHalfPixelRadius;
	}

	QAngle angles;
	MatrixAngles( matViewMatrix, angles );
	viewSetup.angles = angles;
}


// Set the off-center projection parameters for stereo pair rendering
void CMovieDoc::SetupStereoOffcenterView( const CDmeCamera *pCamera, CViewSetup& viewSetup, bool bStereoLeft )
{
	Vector vViewLeft;
	matrix3x4_t matViewMatrix;
	pCamera->GetAbsTransform( matViewMatrix );

	// Left Vector
	MatrixGetColumn( matViewMatrix, 1, vViewLeft );
	vViewLeft.NormalizeInPlace();

	// Interocular separation
	float flHalfEyeSeparation = pCamera->GetEyeSeparation() / 2.0f;

	float fHalfAngleRadians43 = DEG2RAD( 0.5f * pCamera->GetFOVx() );
	float t = tan( fHalfAngleRadians43 ) * ( viewSetup.m_flAspectRatio / ( 4.0f / 3.0f ) );

	float flZeroParallaxWidth = t * pCamera->GetZeroParallaxDistance() * 2.0f;		// Width of Viewport at zero parallax distance

	viewSetup.m_bOffCenter = true;

	// 0..1 frustum offset needed for offcenter matrix routine
	float flViewportOffset = flHalfEyeSeparation / flZeroParallaxWidth;				// Negative skew relative to eye translation

	if ( bStereoLeft )
	{
		viewSetup.m_flOffCenterLeft += flViewportOffset;
		viewSetup.m_flOffCenterRight += flViewportOffset;
		viewSetup.origin += vViewLeft * flHalfEyeSeparation;
	}
	else
	{
		viewSetup.m_flOffCenterLeft -= flViewportOffset;
		viewSetup.m_flOffCenterRight -= flViewportOffset;
		viewSetup.origin -= vViewLeft * flHalfEyeSeparation;
	}
}


//-----------------------------------------------------------------------------
// Setup view for a single sample for rendering
//-----------------------------------------------------------------------------
void CMovieDoc::SetupSampleView( const CDmeDag *pCameraOrLight, int x, int y, int w, int h, int nSample, CViewSetup& viewSetup, bool bEngineCameraEffects, bool bExactFOV, bool bStereoLeft )
{
	// start with camera defaults in case they're not set
	float flFOVx = 30.0f;
	float flNearZ = 3.0f;
	float flFarZ = 16384.0f * 1.73205080757f;

	const CDmeCamera *pCamera = CastElement< CDmeCamera >( pCameraOrLight );
	if ( pCamera )
	{
		flFOVx = pCamera->GetFOVx();
		flNearZ = pCamera->GetNearZ();
		flFarZ = pCamera->GetFarZ();
	}
	else if ( const CDmeProjectedLight *pLight = CastElement< CDmeProjectedLight >( pCameraOrLight ) )
	{
		flFOVx = pLight->GetFOVx();
	}

	viewSetup.zNear = MAX( 1, flNearZ ); // don't let zNear go below 1 inch
	viewSetup.zFar = flFarZ;
	viewSetup.x = x;
	viewSetup.y = y;
	viewSetup.width = w;
	viewSetup.height = h;
	viewSetup.m_flAspectRatio = (float)viewSetup.width / (float)viewSetup.height;

	matrix3x4_t absMatrix;
	pCameraOrLight->GetAbsTransform( absMatrix );
	Vector vecPosition;	
	QAngle qAngle;
	MatrixAngles( absMatrix, qAngle, vecPosition );

	float flFOVRadians = DEG2RAD( flFOVx );
	if ( !bExactFOV )
	{
		flFOVRadians = ExpandFOVForGuardband( flFOVRadians );
	}
	float t = tan( 0.5f * flFOVRadians ) * ( viewSetup.m_flAspectRatio / ( 4.0f / 3.0f ) );
	viewSetup.fov = RAD2DEG( 2.0f * atan( t ) );

	viewSetup.fovViewmodel = viewSetup.fov + GetViewModelFOVOffset();
	viewSetup.zNearViewmodel = 1;
	viewSetup.zFarViewmodel = viewSetup.zFar;

	viewSetup.m_bOrtho = false; 
	viewSetup.m_bRenderToSubrectOfLargerScreen = true;

	viewSetup.origin = vecPosition;

	if ( !IsRenderingPoster() )
	{
		// Set up a non-skewed off-center projection matrix to start with...  (Posters already have this set up)
		viewSetup.m_bOffCenter				= true;
		viewSetup.m_flOffCenterBottom		= 0.0f;
		viewSetup.m_flOffCenterTop			= 1.0f;
		viewSetup.m_flOffCenterLeft			= 0.0f;
		viewSetup.m_flOffCenterRight		= 1.0f;
	}

	// Off-center view for stereo pairs
	bool bDoStereoFlip = IsSessionStereoFlipEnabled() && !IsSessionProgressiveRefinementEnabled();
	bool bLayingOffStereoMovie = IsLayingOffMovie() && !IsRenderingPoster() && GetSessionMovieStereoscopic();
	if ( pCamera && ( bDoStereoFlip || bLayingOffStereoMovie ) )
	{
		SetupStereoOffcenterView( pCamera, viewSetup, bStereoLeft );
	}

	if ( !pCamera || nSample < 0 )
	{
		viewSetup.angles = qAngle;
	}
	else
	{
		SetupDOFMatrixSkewView( pCamera, nSample, viewSetup );
	}

	// Only have the engine do bloom and tone mapping if not HDR
	viewSetup.m_bDoBloomAndToneMapping = g_pMovieMaker->GetHDRMode() == HDR_TYPE_NONE;

	viewSetup.m_nMotionBlurMode = MOTION_BLUR_DISABLE;

	// Turn DoF on when we have an implementation which matches the accumulation buffer style
	viewSetup.m_bDoDepthOfField = false;//(g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT ) && bEngineCameraEffects;

	viewSetup.m_bHDRTarget = g_pMovieMaker->GetHDRMode() == HDR_TYPE_FLOAT;
	viewSetup.m_bCacheFullSceneState = m_bCacheFullSceneState;

	if ( viewSetup.m_bDoDepthOfField )
	{
		viewSetup.m_flNearBlurDepth	= 20.0f;									// Temporary hack
		viewSetup.m_flNearFocusDepth = pCamera->GetFocalDistance();
		viewSetup.m_flFarFocusDepth = pCamera->GetFocalDistance();
		viewSetup.m_flFarBlurDepth = viewSetup.m_flFarFocusDepth + 700.0f;		// Temporary hack
		viewSetup.m_flNearBlurRadius = pCamera->GetAperture() * 20.0f / 2.8f;	// In pixels	// Temporary hack
		viewSetup.m_flFarBlurRadius	= pCamera->GetAperture() * 6.0f / 2.8f;		// In pixels	// Temporary hack
		viewSetup.m_nDoFQuality = 3;			// (0, 1 or 2)
	}
}

void CMovieDoc::SetupSampleView( int x, int y, int w, int h, int nSample, CViewSetup& viewSetup, int &nDrawFlags, bool bEngineCameraEffects, bool bExactFOV, bool bStereoLeft )
{
	bool bUsePlayerCamera = ShouldUsePlayerCamera();
	if ( bUsePlayerCamera )
	{
		enginetools->GetPlayerView( viewSetup, x, y, w, h );
		viewSetup.fov = RAD2DEG( ExpandFOVForGuardband( DEG2RAD( viewSetup.fov ) ) );
		viewSetup.fovViewmodel = viewSetup.fov + GetViewModelFOVOffset();
		nDrawFlags |= RENDERVIEW_DRAWVIEWMODEL | RENDERVIEW_DRAWHUD;
		return;
	}
	SetupSampleView( GetCurrentCameraOrLight(), x, y, w, h, nSample, viewSetup, bEngineCameraEffects, bExactFOV, bStereoLeft );
}


//-----------------------------------------------------------------------------
// Should we use the player camera?
//-----------------------------------------------------------------------------
bool CMovieDoc::ShouldUsePlayerCamera() const
{
	return ( !m_bForceToolCamera && IsGameInputEnabled() ) || m_bViewPlayerCam || !GetCurrentCameraOrLight();
}

bool CMovieDoc::ShouldDrawRecordedRenderable( ToolRenderFlags_t flag )
{
	if ( IsGameInputEnabled() )
		return true;

	return ( GetSessionDrawToolRenderablesMask() & flag ) != 0;
}

bool CMovieDoc::ShouldDrawGameRenderable( GameRenderFlags_t flag )
{
	if ( IsGameInputEnabled() )
		return true;

	return ( GetSessionDrawGameRenderablesMask() & flag ) != 0;
}

bool CMovieDoc::ShouldDrawPuppets()
{
	return !IsGameInputEnabled() || m_bDrawPuppetsInGame;
}

void CMovieDoc::SetDrawRecordedRenderablesInTool( ToolRenderFlags_t nMask, bool bEnable )
{
	ToolRenderFlags_t flags = GetSessionDrawToolRenderablesMask();
	if ( bEnable )
	{
		flags |= nMask;
	}
	else
	{
		flags &= ~nMask;
	}
	SetSessionDrawToolRenderablesMask( flags );

	UpdateRecordingVisibility();

	m_bCameraDirty = true;
}

void CMovieDoc::SetDrawGameRenderablesInTool( GameRenderFlags_t nMask, bool bEnable )
{
	GameRenderFlags_t flags = GetSessionDrawGameRenderablesMask();
	if ( bEnable )
	{
		flags |= nMask;
	}
	else
	{
		flags &= ~nMask;
	}
	SetSessionDrawGameRenderablesMask( flags );

	UpdateEntityVisibility();

	m_bCameraDirty = true;
}

void CMovieDoc::SetDrawPuppetsInGame( bool bDrawPuppetsInGame )
{
	m_bDrawPuppetsInGame = bDrawPuppetsInGame;

	m_bCameraDirty = true;
}

void CMovieDoc::SetDrawHUD( bool bDrawHUD )
{
	m_bDrawHUD = bDrawHUD;

	m_bCameraDirty = true;
}

bool CMovieDoc::GetDrawHUD()
{
	return m_bDrawHUD;
}

void CMovieDoc::SetViewThroughPlayerCamera( bool bViewPlayerCam )
{
	m_bViewPlayerCam = bViewPlayerCam;
}

void CMovieDoc::SetRecordStationaryEnts( bool bRecordStationary )
{
	m_bRecordStationary = bRecordStationary;	
}

void CMovieDoc::SetTeleportSetsFOV( bool bTeleportSetsFOV )
{
	m_bTeleportSetsFOV = bTeleportSetsFOV;
}

bool CMovieDoc::GetTeleportSetsFOV( )
{
	return m_bTeleportSetsFOV;
}

bool CMovieDoc::IsLightingEnabled() const
{
	return m_bLightingEnabled;
}

void CMovieDoc::EnableLighting( bool bEnable )
{
	m_bLightingEnabled = bEnable;

	ConVarRef mat_fullbright( "mat_fullbright" );
	mat_fullbright.SetValue( m_bLightingEnabled ? 0 : 1 );

	UpdateRecordingVisibility();

	m_bCameraDirty = true;
}

void CMovieDoc::SetTriggerTempEntsOnDeactivate( bool bTriggerOnDeactivate )
{
	m_bTriggerTempEntsOnDeactivate = bTriggerOnDeactivate;
}

bool CMovieDoc::ShouldTriggerTempEntsOnDeactivate() const
{
	return ( m_bTriggerTempEntsOnDeactivate || IsScrubbing() ) && !m_LayoffState.m_bIsLayingOff;
}

void CMovieDoc::SetForceToolCamera( bool bForce )
{
	m_bForceToolCamera = bForce;
}

bool CMovieDoc::GetForceToolCamera() const
{
	return m_bForceToolCamera;
}

bool CMovieDoc::ShouldDrawEntity( HTOOLHANDLE handle, EntitySearchResult sr )
{
	if ( GetMapLoadState() != MLS_MAP_LOADED )
		return false;

	const char *pClassName = clienttools->GetClassname( handle );
	if ( !Q_strcmp( pClassName, "class C_RopeKeyframe" ) )
		return ShouldDrawGameRenderable( RENDER_GAME_ROPES );

	if ( !Q_strcmp( pClassName, "class C_LightGlow" ) || !Q_strcmp( pClassName, "class C_SpotlightEnd" ) )
		return ShouldDrawGameRenderable( RENDER_GAME_BEAMS );

	if ( IsOrIsOwnedByPlayer( ( void* )sr ) )
		return ShouldDrawGameRenderable( RENDER_GAME_PLAYERS );

	if ( IsOrIsOwnedByNPC( ( void* )sr ) )
		return ShouldDrawGameRenderable( RENDER_GAME_NPCS );

	// FIXME: Hack to get reflective glass to always appear.
	// Probably want to eventually figure out a way to make it be a puppet
	if ( !Q_stricmp( pClassName, "class C_FuncReflectiveGlass" ) )
		return true;

	return ShouldDrawGameRenderable( RENDER_GAME_OTHER_ENTITIES );
}

void CMovieDoc::UpdateEntityVisibility()
{
	if ( !clienttools )
		return;

	ConVarRef r_drawopaqueworld( "r_drawopaqueworld" );
	ConVarRef r_drawtranslucentworld( "r_drawtranslucentworld" );
	if ( ShouldDrawGameRenderable( RENDER_GAME_WORLD_BRUSHES ) )
	{
		r_drawopaqueworld.SetValue( true );
		r_drawtranslucentworld.SetValue( true );
	}
	else
	{
		r_drawopaqueworld.SetValue( false );
		r_drawtranslucentworld.SetValue( false );
	}

	ConVarRef r_drawstaticprops( "r_drawstaticprops" );
	if ( ShouldDrawGameRenderable( RENDER_GAME_WORLD_PROPS ) )
	{
		r_drawstaticprops.SetValue( true );
	}
	else
	{
		r_drawstaticprops.SetValue( false );
	}

	for ( EntitySearchResult sr = clienttools->FirstEntity(); sr != NULL; sr = clienttools->NextEntity( sr ) )
	{
		if ( !sr )
			continue;

		HTOOLHANDLE handle = clienttools->AttachToEntity( sr );
		bool bEnable = ShouldDrawEntity( handle, sr );
		clienttools->SetEnabled( handle, bEnable );
	}

	bool bEnableParticleSystems = ShouldDrawGameRenderable( RENDER_GAME_PARTICLE_SYSTEMS );
	clienttools->EnableParticleSystems( bEnableParticleSystems );

	m_bCameraDirty = true;
}


//-----------------------------------------------------------------------------
// override engine view/camera
//-----------------------------------------------------------------------------
bool CMovieDoc::SetupEngineView( Vector &origin, QAngle &angles, float &fov )
{
	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pCamera = GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	if ( !pCamera )
		return false;

	if ( !IsRecordingGame() )
		return false;

	bool bSuccess = false;

	if ( m_cameraFovRecordMode == RM_PLAYING_CLIP )
	{
		fov = pFOVXAttr->GetValue< float >();
		bSuccess = true;
	}

	matrix3x4_t matAbsTransform;
	pCamera->GetAbsTransform( matAbsTransform );
	if ( m_cameraPosRecordMode == RM_PLAYING_CLIP )
	{
		MatrixGetColumn( matAbsTransform, 3, origin );
		bSuccess = true;
	}

	if ( m_cameraRotRecordMode == RM_PLAYING_CLIP )
	{
		MatrixAngles( matAbsTransform, angles );
		bSuccess = true;
	}

	return bSuccess;
}

bool CMovieDoc::SetupAudioState( AudioState_t &audioState )
{
	bool bRecordingFromThirdPersonCamera = GetCurrentCameraOrLight() != NULL && IsRecordingGame() && !IsRecordingCamera();
	if ( ShouldUsePlayerCamera() && !bRecordingFromThirdPersonCamera )
		return false;

	float fov;
	if ( !GetCameraState( audioState.m_Origin, audioState.m_Angles, fov ) )
		return false;

	int nContents = enginetools->GetPointContents( audioState.m_Origin );
	audioState.m_bIsUnderwater = ( nContents & MASK_WATER ) != 0;
	return true;
}

void CMovieDoc::OnServerPreSetupVisibility()
{
	if ( ShouldUsePlayerCamera() )
		return;

	Vector org;
	QAngle ang;
	float fov;
	if ( !GetCameraState( org, ang, fov ) )
		return;

	servertools->AddOriginToPVS( org );
}

//-----------------------------------------------------------------------------
// Purpose: This occurs during rendering, but before vgui draws
// because vgui does messages/simulation during rendering, we need to be able to allow edits during that phase
// We could revisit this at some time.
// Input  :  - 
//-----------------------------------------------------------------------------
void CMovieDoc::VGui_PreSimulate()
{
	{
		// this is kind of ugly, but we know these changes are from playing through the clip, and not from actual edits
		CDisableUndoScopeGuard guard;

		if ( g_pDmElementFramework->GetPhase() != PH_EDIT )
		{
			g_pDmElementFramework->BeginEdit();
		}

		int i;
		// NOTE: This must occur right after begin edit.
		// Copy auto-computed render bounds 
		int nCount = m_OldParticleSystems.Count();
		for ( i = 0; i < nCount; ++i )
		{
			CDmeParticleSystem *pParticleSystem = GetElement< CDmeParticleSystem >( m_OldParticleSystems[ i ] );
			if ( pParticleSystem )
			{
				pParticleSystem->ApplyEditModeChanges();
			}
		}
	}

	// sounds can stop during rendering, so process the cached stop messages now
	int nSoundEvents = m_kvSoundEvents.Count();
	for ( int i = 0; i < nSoundEvents; ++i )
	{
		KeyValues *msg = m_kvSoundEvents[ i ];
		if ( Q_strcmp( msg->GetName(), "StartSound" ) == 0 )
		{
			MsgFunc_StartSound( 0, msg );
		}
		else
		{
			Assert( Q_strcmp( msg->GetName(), "StopSound" ) == 0 );
			MsgFunc_StopSound( 0, msg );
		}
		msg->deleteThis();
	}
	m_kvSoundEvents.RemoveAll();

	int nMaterialEvents = m_materialEvents.Count();
	for ( int i = 0; i < nMaterialEvents; ++i )
	{
		HTOOLHANDLE hEntity = m_materialEvents[ i ].first;
		KeyValues *pMsg = m_materialEvents[ i ].second;
		MsgFunc_MaterialProxyState( hEntity, pMsg );
		pMsg->deleteThis();
	}
	m_materialEvents.RemoveAll();

	if ( !enginetools->IsInGame() )
		return;

	// If we can't see the engine window, do nothing
	if ( !g_pMovieMaker->IsEngineWindowVisible() )
		return;

	// Make sure the client .dll root panel is at the proper point before doing the "SolveTraverse" calls
	vgui::VPANEL root = enginevgui->GetPanel( PANEL_CLIENTDLL );
	if ( root != 0 )
	{
		bool bEnabled;
		int x, y, w, h;
		MovieMaker_GetViewport( bEnabled, x, y, w, h );

		if ( bEnabled )
		{
			vgui::ipanel()->SetPos( root, 0, 0 );
			vgui::ipanel()->SetSize( root, w, h );
		}
	}
}


//-----------------------------------------------------------------------------
// Update sounds during playback
//-----------------------------------------------------------------------------
void CMovieDoc::PlaybackSounds( CUtlRBTree< SoundState_t > &playingSounds, CDmeFilmClip *pFilmClip, CDmeTrack *pTrack, DmeTime_t time, bool bResetSound, float flScale, float flVolume /* = 1.0*/)
{
	if ( pFilmClip->IsMute() )
		return;

	flVolume *= pTrack->GetVolume();

	int nSoundClips = pTrack->GetClipCount();
	for ( int i = 0; i < nSoundClips; ++i )
	{
		CDmeSoundClip *pClip = ( CDmeSoundClip* )pTrack->GetClip( i );
		Assert( pClip );
		if ( pClip == NULL || pClip->IsMute() )
			continue;

		CDmeGameSound *pSound = CastElement< CDmeGameSound >( pClip->m_Sound.GetElement() );
		if ( !pSound )
			continue;

		if ( time < pClip->GetStartTime() || time >= pClip->GetEndTime() )
			continue;

		float flFadedVolume = flVolume * pClip->GetVolumeFade( time ) * pSound->m_Volume;

		int id = pSound->GetValue< int >( "engineid" );
		if ( id != 0 )
		{
			CDmAttribute *pOldVolumeAttr = pSound->GetAttribute( "oldvolume", AT_FLOAT );
			if ( pOldVolumeAttr && flFadedVolume != pOldVolumeAttr->GetValue< float >() )
			{
				SetSoundVolume( id, pSound, flFadedVolume );

				CDisableUndoScopeGuard guard;
				pOldVolumeAttr->SetValue( flFadedVolume );
			}

			// jd: should I also remove it from m_playingSounds if it's using a different pFilmClip?
			// it seems like otherwise, we'll get a frame of audio stutter across pFilmClip boundaries,
			// since this soundstate will differ from the m_playingSounds's soundstate,
			// and so its sound will be stopped, only to be restarted next frame
			playingSounds.Insert( SoundState_t( id, pClip, pFilmClip ) );
			continue;
		}

		if ( bResetSound && Q_strstr( pSound->GetName(), ".mp3" ) != NULL )
			continue; // don't reset .mp3 sounds - perf is terrible

		DmeTime_t delay = -( ( time - pClip->GetStartTime() ) + pClip->GetTimeOffset() );
		delay /= ( flScale != 0.0f ) ? flScale : 1.0f;
		int guid = StartPlayingSound( pSound, delay, flScale * pClip->GetTimeScale(), flFadedVolume );
		playingSounds.Insert( SoundState_t( guid, pClip, pFilmClip ) );

		{
			// disable undo setting the engineid, since otherwise something may undo it for us
			CDisableUndoScopeGuard guard;
			CDmAttribute *pAttribute = pSound->SetValue( "engineid", guid );
			pAttribute->AddFlag( FATTRIB_DONTSAVE | FATTRIB_USERDEFINED | FATTRIB_HIDDEN );

			CDmAttribute *pOldVolumeAttr = pSound->SetValue( "oldvolume", flFadedVolume );
			pOldVolumeAttr->AddFlag( FATTRIB_DONTSAVE | FATTRIB_USERDEFINED | FATTRIB_HIDDEN );
		}
	}
}

void CMovieDoc::PlaybackSounds( CUtlRBTree< SoundState_t > &playingSounds, CDmeFilmClip *pFilmClip, DmeTime_t time, bool bResetSound, float flScale, float flVolume /* = 1.0 */ )
{
	VPROF_BUDGET( "CMovieDoc::PlaybackSounds", VPROF_BUDGETGROUP_TOOLS );

	if ( time < pFilmClip->GetStartTime() || time >= pFilmClip->GetEndTime() )
		return;

	if ( pFilmClip->IsMute() )
		return;

	// Reset sounds if we've got a scaled time clip
	flScale *= pFilmClip->GetTimeFrame()->GetTimeScale();

	DmeTime_t localtime = pFilmClip->ToChildMediaTime( time );

	int gc = pFilmClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pFilmClip->GetTrackGroup( i );
		if ( !pTrackGroup || pTrackGroup->IsMute() )
			continue;

		float flTGpVolume = pTrackGroup->GetVolume() * flVolume;
		int nTracks = pTrackGroup->GetTrackCount( );
		for ( int i = 0; i < nTracks; ++i )
		{
			CDmeTrack *pSoundTrack = pTrackGroup->GetTrack( i );
			Assert( pSoundTrack );
			if ( !pSoundTrack || ( pSoundTrack->GetClipType() != DMECLIP_SOUND ) )
				continue;

			if ( !pSoundTrack->IsMute() )
			{
				PlaybackSounds( playingSounds, pFilmClip, pSoundTrack, localtime, bResetSound, flScale, flTGpVolume );
			}
		}
	}

	CDmeTrackGroup *pFilmTrackGroup = pFilmClip->GetFilmTrackGroup( );
	if ( pFilmTrackGroup && pFilmTrackGroup->IsMute() )
		return;

	CDmeTrack *pFilmTrack = pFilmClip->GetFilmTrack( );
	if ( pFilmTrack && !pFilmTrack->IsMute() )
	{
		int nFilmClips = pFilmTrack->GetClipCount();
		for ( int ci = 0; ci < nFilmClips; ++ci )
		{
			CDmeFilmClip *pCurFilmClip = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( ci ) );
			PlaybackSounds( playingSounds, pCurFilmClip, localtime, bResetSound, flScale, pCurFilmClip->GetVolume() * flVolume );
		}
	}
}


//-----------------------------------------------------------------------------
// Think during playback
//-----------------------------------------------------------------------------
void CMovieDoc::SoundThink()
{
	VPROF_BUDGET( "CMovieDoc::SoundThink", VPROF_BUDGETGROUP_TOOLS );

	DmeTime_t time = GetPreviewTime();
	DmeTime_t dt = time - m_Simulation.m_prevSoundTime;
	m_Simulation.m_prevSoundTime = time;

	// sounds
	bool bResetSound = IsPreviewing() || IsScrubbing() || ( dt == DmeTime_t( 0 ) ) || ( m_Simulation.m_flTimeScale != 1.0f ) || IsRenderingPoster();
	if ( bResetSound )
	{
		for ( int i = m_playingSounds.FirstInorder(); m_playingSounds.IsValidIndex( i ); i = m_playingSounds.NextInorder( i ) )
		{
			StopPlayingSound( m_playingSounds[ i ] );
		}
		m_playingSounds.RemoveAll();
	}

	if ( IsRenderingPoster() )
		return;

	if ( dt != DmeTime_t( 0 ) || IsScrubbing() || IsPreviewing() )
	{
		DmeTime_t soundtime = time;
		if ( dt < DmeTime_t( 0 ) )
		{
			soundtime += dt;
		}

		MEM_ALLOC_CREDIT_CLASS();

		CUtlRBTree< SoundState_t > soundsToPlay( 0, 0, SoundState_t::less_clip );

		CDmeFilmClip *pCurFilmClip = m_hCurrentMovie.Get();
		PlaybackSounds( soundsToPlay, pCurFilmClip, soundtime, bResetSound, 1.0f, pCurFilmClip->GetVolume());

		for ( int i = m_playingSounds.FirstInorder(); m_playingSounds.IsValidIndex( i ); i = m_playingSounds.NextInorder( i ) )
		{
			SoundState_t &sound = m_playingSounds[ i ];
			if ( soundsToPlay.Find( sound ) == soundsToPlay.InvalidIndex() )
			{
				StopPlayingSound( sound );
			}
		}

		m_playingSounds.Swap( soundsToPlay );
	}

	// Continue "stepping" until we render at least the next frame (which means sounds got a chance to play)
	if ( m_Simulation.m_bStepping && 
		enginetools->HostFrameCount() > m_Simulation.m_nSteppingStartFrame + 2 ) 
	{
		m_Simulation.m_bStepping = false;
	}
}

void CMovieDoc::BuildSoundListForClip_R( CUtlSymbolTable &list, CDmeFilmClip *pFilmClip )
{
	if ( !pFilmClip || pFilmClip->IsMute() )
		return;

	int gc = pFilmClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pFilmClip->GetTrackGroup( i );
		if ( !pTrackGroup || pTrackGroup->IsMute() )
			continue;

		int nTracks = pTrackGroup->GetTrackCount( );
		for ( int j = 0; j < nTracks; ++j )
		{
			CDmeTrack *pSoundTrack = pTrackGroup->GetTrack( j );
			Assert( pSoundTrack );
			if ( !pSoundTrack || ( pSoundTrack->GetClipType() != DMECLIP_SOUND ) )
				continue;

			if ( pSoundTrack->IsMute() )
				continue;

			int nSoundClips = pSoundTrack->GetClipCount();
			for ( int k = 0; k < nSoundClips; ++k )
			{
				CDmeSoundClip *pClip = ( CDmeSoundClip* )pSoundTrack->GetClip( k );
				Assert( pClip );
				if ( pClip == NULL || pClip->IsMute() )
					continue;

				CDmeGameSound *pSound = CastElement< CDmeGameSound >( pClip->m_Sound.GetElement() );
				if ( !pSound )
					continue;

				list.AddString( pSound->m_SoundName );
			}
		}
	}

	CDmeTrackGroup *pFilmTrackGroup = pFilmClip->GetFilmTrackGroup( );
	if ( pFilmTrackGroup && pFilmTrackGroup->IsMute() )
		return;

	CDmeTrack *pFilmTrack = pFilmClip->GetFilmTrack( );
	if ( pFilmTrack && !pFilmTrack->IsMute() )
	{
		int nFilmClips = pFilmTrack->GetClipCount();
		for ( int ci = 0; ci < nFilmClips; ++ci )
		{
			CDmeFilmClip *pCurFilmClip = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( ci ) );
			BuildSoundListForClip_R( list, pCurFilmClip );
		}
	}
}


void CMovieDoc::PrefetchClipSounds( CDmeFilmClip *pClip )
{
	if ( !sfm_prefetchsounds.GetBool() )
		return;

	CUtlSymbolTable list;
	BuildSoundListForClip_R( list, pClip );

	for ( int i = 0; i < list.GetNumStrings(); ++i )
	{
		char const *pSoundName = list.String( i );
		enginetools->PrefetchSound( pSoundName );
	}
}

void CMovieDoc::BuildModelList_R( CUtlSymbolTable &list, CDmeDag *pDag )
{		  
	if ( !pDag )
		return;

	if ( pDag->IsA< CDmeGameModel >() || 
		 pDag->IsA< CDmeGameSprite >() )
	{
		char path[ MAX_PATH ];
		Q_strncpy( path, pDag->GetValueString( "modelName" ), sizeof( path ) );
		Q_FixSlashes( path );
		Q_strlower( path );

		list.AddString( path );
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		BuildModelList_R( list, pDag->GetChild( i ));
	}
}

void CMovieDoc::BuildModelList_R( CUtlSymbolTable &list, CDmeFilmClip *pClip )
{
	if ( !pClip )
		return;
	BuildModelList_R( list, pClip->GetScene() );

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	int c = pFilmTrack->GetClipCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeFilmClip *pSubClip = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( i ) );
		BuildModelList_R( list, pSubClip );
	}
}

void CMovieDoc::BuildModelList( CUtlVector< CUtlString > &list )
{
	CUtlSymbolTable table;

	CDmeClip *pCurrentMovie = GetCurrentMovie();
	CDmeTrack *pFilmTrack = pCurrentMovie->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	int c = pFilmTrack->GetClipCount();
	for ( int i = 0; i < c; ++i )
	{
		CDmeFilmClip *pSubClip = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( i ) );
		BuildModelList_R( table, pSubClip );
	}

	for ( int i = 0; i < table.GetNumStrings(); ++i )
	{
		list.AddToTail( CUtlString( table.String( i ) ) );
	}
}

//-----------------------------------------------------------------------------
// Create puppets
//-----------------------------------------------------------------------------
void CMovieDoc::CreatePuppets( CDmeDag *pDag, CDmeCamera *pFirstPersonCamera /*=NULL*/, bool bRenderWithFirstPersonCamera /*= false*/, bool bPortalDuplicatedWorldModel /*= false*/ )
{
	VPROF_BUDGET( "CMovieDoc::CreatePuppets", VPROF_BUDGETGROUP_TOOLS );

	if ( !pDag )
		return;

	if ( CDmeCamera *pCamera = pDag->GetValueElement< CDmeCamera >( "firstPersonCamera" ) )
	{
		pFirstPersonCamera = pCamera;
	}

	if ( pDag->HasAttribute( "renderWithFirstPersonCamera", AT_BOOL ) )
	{
		bRenderWithFirstPersonCamera = pDag->GetValue< bool >( "renderWithFirstPersonCamera" );
	}

	if ( pDag->HasAttribute( "portalDuplicatedWorldModel", AT_BOOL ) )
	{
		bPortalDuplicatedWorldModel = pDag->GetValue< bool >( "portalDuplicatedWorldModel" );
	}

	if ( pDag->IsA< CDmeGameModel >() || pDag->IsA< CDmeGameSprite >() )
	{
		const char *pModelName = pDag->GetValueString( "modelName" );
		if ( !InvalidModelName( pModelName ) || pDag->GetAttribute( "effects" ) )
		{
			CDmePuppet *pPuppet = new CDmePuppet( pDag, pFirstPersonCamera, bRenderWithFirstPersonCamera, bPortalDuplicatedWorldModel );

			pPuppet->AttachToEngine( true );
			m_puppets.Insert( pDag, pPuppet );
		}
	}

	int nChild = pDag->GetChildCount();
	for ( int i = 0; i < nChild; ++i )
	{
		CreatePuppets( pDag->GetChild( i ), pFirstPersonCamera, bRenderWithFirstPersonCamera, bPortalDuplicatedWorldModel );
	}
}


//-----------------------------------------------------------------------------
// Destroy puppets
//-----------------------------------------------------------------------------
void CMovieDoc::DestroyAllPuppets( )
{
	VPROF_BUDGET( "CMovieDoc::DestroyAllPuppets", VPROF_BUDGETGROUP_TOOLS );

	for ( int i = m_puppets.FirstInorder(); i != m_puppets.InvalidIndex(); i = m_puppets.NextInorder( i ) )
	{
		CDmePuppet *pPuppet = m_puppets.Element( i );
		Assert( pPuppet );
		if ( !pPuppet )
			continue;

		pPuppet->AttachToEngine( false );
		delete pPuppet;
	}
	m_puppets.RemoveAll();
}


//-----------------------------------------------------------------------------
// Gets all puppets
//-----------------------------------------------------------------------------
int CMovieDoc::GetPuppetCount() const
{
	return m_puppets.Count();
}

//-----------------------------------------------------------------------------
// Builds a puppet list
//-----------------------------------------------------------------------------
int CMovieDoc::GetPuppets( CDmePuppet **ppPuppets, int nArrayLen ) const
{
	int n = 0;
	for ( int i = m_puppets.FirstInorder(); i != m_puppets.InvalidIndex(); i = m_puppets.NextInorder( i ) )
	{
		if ( n >= nArrayLen )
			break;

		CDmePuppet *pPuppet = m_puppets.Element( i );
		Assert( pPuppet );
		if ( !pPuppet )
			continue;

		ppPuppets[ n++ ] = pPuppet;
	}
	return n;
}


//-----------------------------------------------------------------------------
// Finds a puppet that refers to a particular game model
//-----------------------------------------------------------------------------
CDmePuppet *CMovieDoc::FindPuppetFromGameModel( CDmeDag *pDag ) const
{
	int i = m_puppets.Find( pDag );
	if ( i == m_puppets.InvalidIndex() )
		return NULL;

	return m_puppets.Element( i );
}


CDmeChannelsClip *CMovieDoc::GetChannelsClipForCamera( CDmeFilmClip *pFilmClip, CDmeCamera *pCamera )
{
	if ( pCamera == NULL )
		return NULL;

	int gc = pFilmClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pFilmClip->GetTrackGroup( i );
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_TYPE_START( CDmeChannelsClip, pTrackGroup, pTrack, pChannelsClip )
			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int i = 0; i < nChannels; ++i )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
				if ( pChannel && ( pChannel->GetToElement() == pCamera || pChannel->GetToElement() == pCamera->GetTransform() ) )
					return pChannelsClip;
			}
		DMETRACKGROUP_FOREACH_CLIP_TYPE_END()
	}
	return NULL;
}

bool CMovieDoc::GetCameraState( Vector& org, QAngle& ang, float &fov, CDmeFilmClip *pShot, DmeTime_t time )
{
	CDmAttribute *pFOVXAttr, *pFOVYAttr;
	CDmeDag *pCameraOrLight = GetCurrentCameraOrLight( pFOVXAttr, pFOVYAttr );
	if ( !pCameraOrLight )
		return false;

	matrix3x4_t xform;
	pCameraOrLight->GetLocalMatrix( xform );
	MatrixAngles( xform, ang, org );

	fov = pFOVXAttr->GetValue< float >();

	CDmeCamera *pCamera = CastElement< CDmeCamera >( pCameraOrLight );
	if ( pShot && time.IsValid() && pCamera && !m_bWorkCameraActive )
	{
		CDmeChannelsClip *pChannelsClip = GetChannelsClipForCamera( pShot, pCamera );
		if ( pChannelsClip )
		{
			// get the camera state directly from the channels
			DmeTime_t shottime = m_hCurrentMovie->ToChildMediaTime( time );
			DmeTime_t channeltime = pShot->ToChildMediaTime( shottime );
			DmeTime_t logtime = pChannelsClip->ToChildMediaTime( channeltime );

			int nChannels = pChannelsClip->m_Channels.Count();
			for ( int i = 0; i < nChannels; ++i )
			{
				CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
				CDmeLog *pLog = pChannel->GetLog();
				const char *pToAttr = pChannel->GetValueString ( "toAttribute" );
				if ( Q_strcmp( pToAttr, "fieldOfView" ) == 0 )
				{
					Assert( pLog->IsA< CDmeFloatLog >() );
					CDmeFloatLog *pFovLog = CastElement< CDmeFloatLog >( pLog );
					fov = pFovLog->GetValue( logtime );
				}
				else if ( Q_strcmp( pToAttr, "position" ) == 0 )
				{
					if ( pChannel->GetToElement() != pCamera->GetTransform() )
						continue;

					Assert( pLog->IsA< CDmeVector3Log >() );
					CDmeVector3Log *pPosLog = CastElement< CDmeVector3Log >( pLog );
					org = pPosLog->GetValue( logtime );
				}
				else if ( Q_strcmp( pToAttr, "orientation" ) == 0 )
				{
					if ( pChannel->GetToElement() != pCamera->GetTransform() )
						continue;

					Assert( pLog->IsA< CDmeQuaternionLog >() );
					CDmeQuaternionLog *pRotLog = CastElement< CDmeQuaternionLog >( pLog );
					Quaternion quat = pRotLog->GetValue( logtime );
					QuaternionAngles( quat, ang );
				}
			}
		}
	}

	matrix3x4_t p2w;
	pCameraOrLight->GetParentWorldMatrix( p2w );

	ang = TransformAnglesToWorldSpace( ang, p2w );

	Vector tmp;
	VectorTransform( org, p2w, tmp );
	org = tmp;

	return true;
}

void CMovieDoc::UpdateWorkCameraHierarchy( bool bFireChangeListeners /*= true*/ )
{
	CDmeCamera *pWorkCamera = GetWorkCamera();
	Assert( pWorkCamera );
	if ( pWorkCamera == NULL )
		return;

	CDmeDag *pWorkCameraParent = GetWorkCameraParent();
	CDmeDag *pCurrent = pWorkCamera->GetParent();

	if ( pWorkCameraParent != pCurrent )
	{
		CDisableUndoScopeGuard undosg;
		m_hWorkCamera->OnAttachToDmeDag( pWorkCameraParent );

		if ( bFireChangeListeners )
		{
			if ( CAnimationSetEditor *pController = g_pMovieMaker->GetAnimationSetEditor() )
			{
				pController->OnControlsAddedOrRemoved();
			}
		}
	}
}


CDmeDag *CMovieDoc::GetWorkCameraParent()
{
	if ( m_bWorkCameraActive && !m_bWorkCameraFrozen && !IsOrtho() )
	{
		return g_pMovieMaker->GetAnimationSetController()->GetWorkCameraParent();
	}
	
	return NULL;
}

void CMovieDoc::FreezeWorkCamera()
{
	m_bWorkCameraFrozen = true;
	UpdateWorkCameraHierarchy( false );
}

void CMovieDoc::UnFreezeWorkCamera()
{
	m_bWorkCameraFrozen = false;
	UpdateWorkCameraHierarchy( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : iUserData - 
//			guid - 
//			info - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CMovieDoc::GetSoundSpatialization( int iUserData, int guid, SpatializationInfo_t& info )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : scale - 
//-----------------------------------------------------------------------------
void CMovieDoc::StartThrowWithScale( float scale )
{
	if ( IsRecordingGameOrNarration() )
	{
		Warning( "Can't throw while recording\n" );
		return;
	}

	m_Simulation.m_flTimeScale = scale;
	Unpause();
}

bool CMovieDoc::IsSuppressingRecording() const
{
	return m_bSuppressRecording;
}

void CMovieDoc::SetSuppressingRecording( bool state )
{
	m_bSuppressRecording = state;
}

bool CMovieDoc::IsSuppressingSelectionChanged() const
{
	return m_bSuppressSelectionChanged;
}

void CMovieDoc::SetSuppressingSelectionChanged( bool state )
{
	m_bSuppressSelectionChanged = state;
}

// bestSnap is necessary to differentiate which of min and max are the correct snap value, when they're equally distant from current
static bool FindBestSnapTime( DmeTime_t current, DmeTime_t test, DmeTime_t& bestSnap, DmeTime_t& minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime )
{
	if ( test < minSnapTime || test > maxSnapTime )
		return false;

	DmeTime_t diff = abs( current - test );
	if ( diff >= minDiff )
		return false;

	bestSnap = test;
	minDiff = diff;
	return true;
}

const char *CMovieDoc::GetLastSnapReason()
{
	return m_szLastSnapReason;
}

bool CMovieDoc::EstimateMediaRange( CDmeClip *pClip, DmeTime_t &localStartTime, DmeTime_t &localEndTime )
{
	if ( !pClip )
		return false;

	localEndTime = DmeTime_t::MinTime();
	localStartTime = DmeTime_t::MaxTime();

	CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
	if ( pFilmTrack )
	{
		int c = pFilmTrack->GetClipCount();
		for ( int i = 0; i < c; ++i )
		{
			CDmeClip *pSubClip = pFilmTrack->GetClip( i );
			if ( pSubClip->GetEndTime() > localEndTime )
			{
				localEndTime = pSubClip->GetEndTime();
			}
			if ( pSubClip->GetStartTime() < localStartTime )
			{
				localStartTime = pSubClip->GetStartTime();
			}
		}
	}

	int gc = pClip->GetTrackGroupCount();
	for ( int i = 0; i < gc; ++i )
	{
		CDmeTrackGroup *pTrackGroup = pClip->GetTrackGroup( i );
		if ( !pTrackGroup )
			continue;

		DMETRACKGROUP_FOREACH_CLIP_START( pTrackGroup, pTrack, pSubClip )
			if ( pSubClip->GetEndTime() > localEndTime )
			{
				localEndTime = pSubClip->GetEndTime();
			}
			if ( pSubClip->GetStartTime() < localStartTime )
			{
				localStartTime = pSubClip->GetStartTime();
			}
		DMETRACKGROUP_FOREACH_CLIP_END()
	}

	CDmeChannelsClip *pChannelsClip = CastElement< CDmeChannelsClip >( pClip );
	if ( pChannelsClip )
	{
		int nChannels = pChannelsClip->m_Channels.Count();
		for ( int i = 0; i < nChannels; ++i )
		{
			CDmeChannel *pChannel = pChannelsClip->m_Channels[ i ];
			if ( !pChannel )
				continue;
			CDmeLog *pLog = pChannel->GetLog();
			if ( !pLog )
				continue;

			if ( pLog->GetBeginTime() < localStartTime )
			{
				localStartTime = pLog->GetBeginTime();
			}
			if ( pLog->GetEndTime() > localEndTime )
			{
				localEndTime = pLog->GetEndTime();
			}
		}
	}

	CDmeSoundClip *pSoundClip = CastElement< CDmeSoundClip >( pClip );
	if ( pSoundClip )
	{
		CDmeSound *pSound = pSoundClip->m_Sound;
		if ( pSound )
		{
			DmeTime_t duration( enginetools->GetSoundDuration( pSound->m_SoundName ) );
			if ( duration > localEndTime )
			{
				localEndTime = duration;
			}
			if ( DMETIME_ZERO < localStartTime )
			{
				localStartTime = DMETIME_ZERO;
			}
		}
	}

	return localEndTime != DmeTime_t::MinTime() && localStartTime != DmeTime_t::MaxTime();
}

DmeTime_t CMovieDoc::SnapMediaOffset( CDmeClip *pClip, CDmeClip *pSubClip, DmeTime_t actualMediaStartTime, DmeTime_t maxdiff, bool snapToCurrentTimeAllowed )
{
	char saveReason[ 128 ];
	Q_strncpy( saveReason, m_szLastSnapReason, sizeof( saveReason ) );

	SnapLocationFlags_t snaploc = SNAP_PARENT | SNAP_SELECTED | SNAP_FILMCLIPS;
	if ( snapToCurrentTimeAllowed )
	{
		snaploc |= SNAP_HEAD;
	}
	DmeTime_t t = FindSnapTime( pClip, actualMediaStartTime, maxdiff, snaploc );

	// No extra snap, restore reason
	if ( t == actualMediaStartTime )
	{
		Q_strncpy( m_szLastSnapReason, saveReason, sizeof( m_szLastSnapReason ) );
	}
		
	return t;
}

void CMovieDoc::SnapToSubClip( CDmeClip *pSubClip, DmeTime_t time, DmeTime_t &bestTime, DmeTime_t &minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping, bool bSnapToStart, bool bSnapToEnd, char *&pSnapOut )
{
	if ( !pSubClip )
		return;

	static char snapReason[ 256 ];

	if ( bSnapToStart && FindBestLocalSnapTime( time, pSubClip->GetStartTime(), bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping ) )
	{
		Q_snprintf( snapReason, sizeof( snapReason ), "'%s' start [ %.3f ]", pSubClip->GetName(), pSubClip->GetStartTime().GetSeconds() );
		pSnapOut = snapReason;
	}
	if ( bSnapToEnd && FindBestLocalSnapTime( time, pSubClip->GetEndTime(), bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping ) )
	{
		Q_snprintf( snapReason, sizeof( snapReason ), "'%s' end [ %.3f ]", pSubClip->GetName(), pSubClip->GetEndTime().GetSeconds() );
		pSnapOut = snapReason;
	}
}

DmeTime_t CMovieDoc::FindSnapTime( CDmeClip *pClip, DmeTime_t localTime, DmeTime_t &minDiff, SnapLocationFlags_t snapLocation, DmeTime_t dragStart /*= DMETIME_INVALID*/ )
{
	return FindSnapTime( pClip, localTime, minDiff, localTime - minDiff, localTime + minDiff, snapLocation, dragStart );
}

DmeTime_t CMovieDoc::SnapTimeToFrame( const DmeClipStack_t &clipStack, DmeTime_t localTime, RoundStyle_t /*rounding = ROUND_NEAREST*/ ) const
{
	DmeTime_t globalTime = clipStack.FromChildMediaTime( localTime, false );
	DmeTime_t globalFrame = SnapTimeToFrame( globalTime );
	return clipStack.ToChildMediaTime( globalFrame, false );
}

DmeTime_t CMovieDoc::SnapTimeToFrame( DmeTime_t globalTime, RoundStyle_t rounding /*=ROUND_NEAREST*/ ) const
{
	return globalTime.TimeAtCurrentFrame( GetFrameRate(), rounding );
}
DmeTime_t CMovieDoc::SnapLocalTimeToFrame( DmeTime_t localTime, RoundStyle_t rounding /*=ROUND_NEAREST*/ ) const
{
	return SnapTimeToFrame( m_hClipStack, localTime, rounding );
}

bool CMovieDoc::FindBestLocalSnapTime( DmeTime_t current, DmeTime_t test, DmeTime_t& bestSnap, DmeTime_t& minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping )
{
	DmeTime_t snap = bestSnap;
	DmeTime_t diff = minDiff;
	if ( !FindBestSnapTime( current, test, snap, diff, minSnapTime, maxSnapTime ) )
		return false;

	if ( bIsFrameSnapping && snap != SnapLocalTimeToFrame( snap ) )
		return false;

	bestSnap = snap;
	minDiff = diff;
	return true;
}

bool CMovieDoc::FindBestLocalSnapTime( DmeTime_t current, DmeTime_t test, DmeTime_t& bestSnap, DmeTime_t& minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, bool bIsFrameSnapping, char *&pSnapOut, char *pSnapIn )
{
	if ( FindBestLocalSnapTime( current, test, bestSnap, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping ) )
	{
		pSnapOut = pSnapIn;
		return true;
	}
	return false;
}

DmeTime_t CMovieDoc::FindSnapTime( CDmeClip *pClip, DmeTime_t localTime, DmeTime_t &minDiff, DmeTime_t minSnapTime, DmeTime_t maxSnapTime, SnapLocationFlags_t snapLocation, DmeTime_t dragStart /*= DMETIME_INVALID*/ )
{
	bool bIsFrameSnapping = IsUsingFrameSnapping() && ( snapLocation & SNAP_FRAME ) != 0;

	// Snapping is disabled.
	if ( !IsUsingSnapping() || !pClip )
	{
		if ( !bIsFrameSnapping )
			return localTime;

		return SnapLocalTimeToFrame( localTime );
	}

	char *pSnapReason = "";

	DmeTime_t bestTime = localTime;

	Assert( pClip == GetCurrentClip() );

	if ( snapLocation & SNAP_PARENT )
	{
		FindBestLocalSnapTime( localTime, pClip->GetStartInChildMediaTime(), bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ start ]" );
		FindBestLocalSnapTime( localTime, pClip->GetEndInChildMediaTime(),   bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ end ]" );
	}

	if ( snapLocation & SNAP_HEAD )
	{
		FindBestLocalSnapTime( localTime, GetCurrentMediaTime(), bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ current ]" );
	}

	if ( snapLocation & SNAP_ZERO )
	{
		FindBestLocalSnapTime( localTime, ToCurrentMediaTime( DmeTime_t( 0 ), false ), bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ zero ]" );
	}

	if ( snapLocation & SNAP_ORIGINAL )
	{
		FindBestLocalSnapTime( localTime, dragStart, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ original ]" );
	}

	if ( snapLocation & SNAP_TIMESELECTION )
	{
		DmeLog_TimeSelection_t	params;
		g_pMovieMaker->GetActiveTimeSelectionParams( params );
		for ( int i = 0; i < TS_TIME_COUNT; ++i )
		{
			DmeTime_t localTimeSelectionTime = ToCurrentMediaTime( params.m_nTimes[ i ], false );
			if ( localTimeSelectionTime == dragStart )
				continue;

			FindBestLocalSnapTime( localTime, localTimeSelectionTime, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ time selection ]" );
		}
	}

	if ( snapLocation & SNAP_SELECTED )
	{
		CUtlVector< CDmeClip * > selected;
		GetSelectedClips( SELECT_MOVIE, selected );

		int nSelected = selected.Count();
		for ( int i = 0; i < nSelected; ++i )
		{
			CDmeClip *pSubClip = selected[ i ];
			if ( pSubClip->IsA< CDmeFilmClip >() )
				continue; // skip selected film clips - if you want to snap to film clips, set that option

			SnapToSubClip( pSubClip, localTime, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, true, true, pSnapReason );
		}
	}

	if ( snapLocation & SNAP_FILMCLIPS )
	{
		CDmeTrack *pFilmTrack = pClip->GetFilmTrack();
		if ( pFilmTrack )
		{
			CDmeClip *pSubClip = pFilmTrack->FindFilmClipAtTime( localTime );
			if ( pSubClip )
			{
				SnapToSubClip( pSubClip, localTime, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, true, true, pSnapReason );
			}
			else
			{
				CDmeClip *pPrevSubClip, *pNextSubClip;
				pFilmTrack->FindAdjacentFilmClips( localTime, pPrevSubClip, pNextSubClip );
				SnapToSubClip( pPrevSubClip, localTime, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, false, true, pSnapReason );
				SnapToSubClip( pNextSubClip, localTime, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, true, false, pSnapReason );
			}
		}
	}

	if ( snapLocation & SNAP_BOOKMARKS )
	{
		CClipEditorTimelinePage *pPage = g_pMovieMaker->GetTimelinePage();
		if ( pPage )
		{
			CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
			CDmeFilmClip *pFilmClip = pPage->GetBookmarks( pBookmarks );
			if ( pBookmarks )
			{
				int nBookmarks = pBookmarks->Count();
				for ( int i = 0; i < nBookmarks; ++i )
				{
					CDmeBookmark *pBookmark = ( *pBookmarks )[ i ];
					DmeTime_t time = pBookmark->GetTime();
					time = pPage->FromBookmarkLocalTime( time, pFilmClip );

					FindBestLocalSnapTime( localTime, time, bestTime, minDiff, minSnapTime, maxSnapTime, bIsFrameSnapping, pSnapReason, "[ bookmark ]" );
				}
			}
		}
	}

	RememberSnap( pSnapReason );

	if ( !bIsFrameSnapping )
		return bestTime;

	return SnapLocalTimeToFrame( bestTime );
}

void CMovieDoc::PlaySnapSound()
{
	enginetools->StartSound( 0, true, -1, CHAN_STATIC, IFM_SNAP_SOUND, 
		0.2f, SNDLVL_NONE, vec3_origin, vec3_origin, 0, PITCH_NORM, false, 0 );
}

void CMovieDoc::RememberSnap( const char *reason )
{
	int fc = enginetools->HostFrameCount();
	bool bFirstSnapThisFrame = m_nLastSnapFrame != fc;
	if ( bFirstSnapThisFrame || reason[0] )
	{
		Q_strncpy( m_szLastSnapReason, reason, sizeof( m_szLastSnapReason ) );
	}
	m_nLastSnapFrame = fc;
}

void CMovieDoc::CheckSnapSoundReset()
{
	if ( Q_stricmp( m_szLastSnapReason, m_szPrevSnapReason ) )
	{
		Q_strncpy( m_szPrevSnapReason, m_szLastSnapReason, sizeof( m_szPrevSnapReason ) );
		if ( m_szLastSnapReason[ 0 ] )
		{
			PlaySnapSound();
		}
	}
}


void CMovieDoc::SetUsingFrameSnapping( bool state )
{
	m_bFrameSnapping = state;
}

bool CMovieDoc::IsUsingFrameSnapping() const
{
	return m_bFrameSnapping;
}

void CMovieDoc::SetUsingSnapping( bool state )
{
	m_bSnapping = state;
}

bool CMovieDoc::IsUsingSnapping() const
{
	return m_bSnapping;
}

void CMovieDoc::SetTimeDisplayMode( TimeDisplayMode_t timeMode )
{
	CNotifyScopeGuard notify( "Set Time Display Mode", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
	m_timeDisplayMode = timeMode;
}

void CMovieDoc::NextTimeDisplayMode()
{
	CNotifyScopeGuard notify( "Next Time Display Mode", NOTIFY_SOURCE_APPLICATION, NOTIFY_CHANGE_OTHER );
	m_timeDisplayMode = ( TimeDisplayMode_t )( ( m_timeDisplayMode + 1 ) % TDM_LAST );
}

float CMovieDoc::GetSnapPixels() const
{
	return 4.0f;
}

bool CMovieDoc::IsGameInputEnabled() const
{
	return g_pMovieMaker ? g_pMovieMaker->IsGameInputEnabled() : true;
}

void CMovieDoc::SetGameInputEnabled( bool state )
{
	if ( g_pMovieMaker )
	{
		return g_pMovieMaker->SetMode( state, g_pMovieMaker->IsFullscreen() );
	}
}

void CMovieDoc::PositionModelFacingCamera( CDmeGameModel *gameModel )
{
	const CDmeDag *cam = GetCurrentCameraOrLight();
	if ( !cam )
	{
		Warning( "Can't PositionCameraFacingModel, no current camera\n" );
		return;
	}

	CDmeTransform *modelTransform = gameModel->GetTransform();
	if ( !modelTransform )
		return;

	Vector posCamera;
	QAngle angCamera;

	matrix3x4_t matrix;
	cam->GetAbsTransform( matrix );
	MatrixAngles( matrix, angCamera, posCamera );

	// Offset from model
	Vector fwd;
	AngleVectors( angCamera, &fwd, NULL, NULL );
	fwd.z = 0.0f;
	VectorNormalize( fwd );

	int offset = 25.0f;

	// More forward by offset
	Vector		posModel;
	QAngle		angModel;

	// Look along model, but at eye level (guestimate)
	VectorMA( posCamera, offset, fwd, posModel );
	posModel -= Vector( 0, 0, 64.0f );

	// Now look back at the model
	fwd = -fwd;

	// Point the model back at the camera
	VectorAngles( fwd, angModel );

	// Compute the transform for the model
	AngleMatrix( angModel, posModel, matrix );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Move Model" );

	modelTransform->SetTransform( matrix );
}


void CMovieDoc::PositionCameraFacingModel( CDmeGameModel *gameModel )
{
	CDmeDag *cam = GetCurrentCameraOrLight();
	if ( !cam )
	{
		Warning( "Can't PositionCameraFacingModel, no current camera\n" );
		return;
	}

	CDmeTransform *txform = gameModel->GetTransform();
	if ( !txform )
		return;

	Vector		posModel;
	QAngle		angModel;
	matrix3x4_t matrix;
	txform->GetTransform( matrix );
	MatrixAngles( matrix, angModel, posModel );

	// Offset from model
	Vector fwd;
	AngleVectors( angModel, &fwd, NULL, NULL );
	fwd.z = 0.0f;
	VectorNormalize( fwd );

	int offset = 25.0f;

	// More forward by offset
	Vector posCamera;
	QAngle angCamera;

	// Look along model, but at eye level (guestimate)
	VectorMA( posModel, offset, fwd, posCamera );
	posCamera += Vector( 0, 0, 64.0f );

	// Now look back at the model
	fwd = -fwd;

	// Point the model back at the camera
	VectorAngles( fwd, angCamera );

	// Compute the transform for the model
	AngleMatrix( angCamera, posCamera, matrix );

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Move Camera" );

	cam->SetAbsTransform( matrix );
}

// dual pistol has shell_l and shell_r (and muzzle_flash_l and muzzle_flash_r) attachments, instead of shell (and muzzle_flash) - all weapons (except minigun) have flashlight attachment
// minigun_fire is the sound of continuous firing, whereas all other weapons' sounds are of a single shot (even automatic weapons, like the smg and assualt rifle)
// for shell and muzzle flash attachments, x is the primary axis, but for the flashlight attachment, z is the primary axis

struct weaponinfo_t
{
	char *pModelName;
	char *pSoundPath;
	char *pShellPSName;
	char *pFlashPSName;
};

weaponinfo_t g_fireWeaponEffectInfo[] =
{	// pModelName				pSoundPath																pShellPSName					pFlashPSName
	{ "w_autoshot_m4super.mdl",	")weapons/auto_shotgun/gunfire/auto_shotgun_fire_1.wav",				"weapon_shell_casing_shotgun",	"weapon_muzzle_flash_autoshotgun", },
	{ "w_grenade_launcher.mdl",	")weapons/grenade_launcher/grenadefire/grenade_launcher_fire_1.wav",	"weapon_shell_casing_rifle",	"", },
	{ "w_sniper_mini14.mdl",	")weapons/hunting_rifle/gunfire/hunting_rifle_fire_1.wav",				"weapon_shell_casing_rifle",	"weapon_muzzle_flash_huntingrifle", },
	{ "w_pistol_A.mdl",			")weapons/pistol/gunfire/pistol_fire.wav",								"weapon_shell_casing_9mm",		"weapon_muzzle_flash_pistol", },
	{ "w_desert_eagle.mdl",		")weapons/magnum/gunfire/magnum_shoot.wav",								"weapon_shell_casing_9mm",		"weapon_muzzle_flash_autoshotgun", },
	{ "w_shotgun.mdl",			")weapons/shotgun/gunfire/shotgun_fire_1.wav",							"weapon_shell_casing_shotgun",	"weapon_muzzle_flash_autoshotgun", },
	{ "w_rifle_m16a2.mdl",		")weapons/hunting_rifle/gunfire/hunting_rifle_fire_1.wav",				"weapon_shell_casing_rifle",	"weapon_muzzle_flash_assaultrifle", },
	{ "w_rifle_ak47.mdl",		")weapons/rifle_ak47/gunfire/rifle_fire_1.wav",							"weapon_shell_casing_rifle",	"weapon_muzzle_flash_smg", },
	{ "w_desert_rifle.mdl",		")weapons/rifle_desert/gunfire/rifle_fire_1.wav",						"weapon_shell_casing_rifle",	"weapon_muzzle_flash_assaultrifle", },
	{ "w_rifle_sg552.mdl",		")weapons/sg552/gunfire/sg552-1.wav",									"weapon_shell_casing_rifle",	"weapon_muzzle_flash_assaultrifle", },
	{ "w_pumpshotgun_A.mdl",	")weapons/shotgun_chrome/gunfire/shotgun_fire_1.wav",					"weapon_shell_casing_shotgun",	"weapon_muzzle_flash_autoshotgun", },
	{ "w_shotgun_spas.mdl",		")weapons/auto_shotgun_spas/gunfire/shotgun_fire_1.wav",				"weapon_shell_casing_shotgun",	"weapon_muzzle_flash_autoshotgun", },
	{ "w_smg_uzi.mdl",			")weapons/SMG/gunfire/smg_fire_1.wav",									"weapon_shell_casing_9mm",		"weapon_muzzle_flash_smg", },
	{ "w_smg_mp5.mdl",			")weapons/mp5Navy/gunfire/mp5-1.wav",									"weapon_shell_casing_9mm",		"weapon_muzzle_flash_smg", },
	{ "w_smg_a.mdl",			")weapons/SMG_silenced/gunfire/smg_fire_1.wav",							"weapon_shell_casing_9mm",		"weapon_muzzle_flash_smg", },
	{ "w_sniper_awp.mdl",		")weapons/awp/gunfire/awp1.wav",										"weapon_shell_casing_rifle",	"weapon_muzzle_flash_huntingrifle", },
	{ "w_sniper_military.mdl",	")weapons/sniper_military/gunfire/sniper_military_fire_1.wav",			"weapon_shell_casing_rifle",	"weapon_muzzle_flash_huntingrifle", },
	{ "w_sniper_scout.mdl",		")weapons/scout/gunfire/scout_fire-1.wav",								"weapon_shell_casing_rifle",	"weapon_muzzle_flash_huntingrifle", },

//	{ "w_pistol_A_dual.mdl",	")weapons/pistol/gunfire/pistol_fire.wav",								"weapon_shell_casing_9mm",		"weapon_muzzle_flash_pistol", },
	{ "w_pistol_A_dual.mdl",	")weapons/pistol/gunfire/pistol_dual_fire.wav",							"weapon_shell_casing_9mm",		"weapon_muzzle_flash_pistol", },
};

int FindFireWeaponEffectIndex( const char *pModelName )
{
	for ( int i = 0; i < ARRAYSIZE( g_fireWeaponEffectInfo ); ++i )
	{
		if ( V_stristr( pModelName, g_fireWeaponEffectInfo[ i ].pModelName ) )
			return i;
	}
	return -1;
}

bool CMovieDoc::GetAttachment( CDmeGameModel *pGameModel, const char *pAttachmentName, matrix3x4_t &matLocalAttachment )
{
	// TODO - after Karl's change, this should all happen through the game model, *not* through the puppet (which may not even exist)
	CDmePuppet *pPuppet = FindPuppetFromGameModel( pGameModel );
	if ( !pPuppet )
		return false;

	int nAttachment = pPuppet->LookupAttachment( pAttachmentName );
	if ( nAttachment <= 0 )
		return false;

	matrix3x4_t matWorldAttachment;
	if ( !pPuppet->GetAttachment( nAttachment, matWorldAttachment ) )
		return false;

	matrix3x4_t matParent2World;
	pGameModel->GetAbsTransform( matParent2World );

	matrix3x4_t matWorld2Parent;
	MatrixInvert( matParent2World, matWorld2Parent );

	ConcatTransforms( matWorld2Parent, matWorldAttachment, matLocalAttachment );

	return true;
}

void CMovieDoc::AddFireWeaponEffects( CDmeGameModel *pGameModel, bool bDual /*= false*/, bool bLeft /*= false*/ )
{
	int nWeaponInfoIndex = FindFireWeaponEffectIndex( pGameModel->GetModelName() );
	if ( nWeaponInfoIndex < 0 )
		return;

	weaponinfo_t &weaponinfo = g_fireWeaponEffectInfo[ nWeaponInfoIndex ];

	const char *pFlashAttachmentName = bDual ? ( bLeft ? "muzzle_flash_l" : "muzzle_flash_r" ) : "muzzle_flash";
	matrix3x4_t matLocalFlashAttachment;
	if ( !GetAttachment( pGameModel, pFlashAttachmentName, matLocalFlashAttachment ) )
		return;

	const char *pShellAttachmentName = bDual ? ( bLeft ? "shell_l" : "shell_r" ) : "shell";
	matrix3x4_t matLocalShellAttachment;
	if ( !GetAttachment( pGameModel, pShellAttachmentName, matLocalShellAttachment ) )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Add Fire Weapon Effects" );

	CDmeFilmClip *pFilmClip = FindAncestorReferencingElement_R< CDmeFilmClip >( pGameModel );

	CDmeDag *pParent = pGameModel->GetParent();
	CDmeDag *pGroup = CreateElement< CDmeDag >( "fire_weapon_effects", pParent->GetFileId() );
	matrix3x4_t matModel;
	pGameModel->GetTransform()->GetTransform( matModel );
	pGroup->GetTransform()->SetTransform( matModel );
	pParent->AddChild( pGroup );

	CDmeTrackGroup *pTrackGroup = pFilmClip->FindOrAddTrackGroup( "fire_weapon_effects" );

	DmeTime_t tStart = pFilmClip->ToChildMediaTime( m_hCurrentMovie->ToChildMediaTime( GetTime() ) );

	bool bAddMuzzleFlashAndTracers = *weaponinfo.pFlashPSName != '\0';

	// tracer PS
	if ( bAddMuzzleFlashAndTracers )
	{
		DmeTime_t tEmissionDuration = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 0.0f ) ) ); // completely made up
		DmeTime_t tRenderDuration   = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 1.0f ) ) ); // completely made up

		CDmeDag *pParentDag = NULL;
		CDmeGameParticleSystem *pTracerPS = CreateParticleSystem( pGroup, pTrackGroup, "weapon_tracers", "weapon_tracers", tStart, tEmissionDuration, tRenderDuration, &pParentDag );
		pParentDag->GetTransform()->SetTransform( matLocalFlashAttachment );

		CDmeTransform *pTracerCP0 = pTracerPS->FindOrAddControlPoint( 0 );
		pTracerCP0->SetPosition( vec3_origin );
		CDmeTransform *pTracerCP1 = pTracerPS->FindOrAddControlPoint( 1 );
		pTracerCP1->SetPosition( Vector( 600.0f, 0.0f, 0.0f ) );
	}

	// muzzle flash PS
	if ( bAddMuzzleFlashAndTracers )
	{
		DmeTime_t tEmissionDuration = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 0.0f ) ) ); // completely made up
		DmeTime_t tRenderDuration   = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 0.5f ) ) ); // completely made up

		CDmeDag *pParentDag = NULL;
		CDmeGameParticleSystem *pFlashPS = CreateParticleSystem( pGroup, pTrackGroup, weaponinfo.pFlashPSName, weaponinfo.pFlashPSName, tStart, tEmissionDuration, tRenderDuration, &pParentDag );
		pParentDag->GetTransform()->SetTransform( matLocalFlashAttachment );

		CDmeTransform *pFlashCP0 = pFlashPS->FindOrAddControlPoint( 0 );
		pFlashCP0->SetPosition( vec3_origin );
	}

	// eject brass PS
	{
		DmeTime_t tEmissionDuration = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 0.0f ) ) ); // completely made up
		DmeTime_t tRenderDuration   = pFilmClip->ToChildMediaDuration( m_hCurrentMovie->ToChildMediaDuration( DmeTime_t( 3.0f ) ) ); // completely made up

		CDmeDag *pParentDag = NULL;
		CDmeGameParticleSystem *pFlashPS = CreateParticleSystem( pGroup, pTrackGroup, weaponinfo.pShellPSName, weaponinfo.pShellPSName, tStart, tEmissionDuration, tRenderDuration, &pParentDag );
		pParentDag->GetTransform()->SetTransform( matLocalShellAttachment );

		CDmeTransform *pFlashCP0 = pFlashPS->FindOrAddControlPoint( 0 );
		pFlashCP0->SetPosition( vec3_origin );
	}

	// dlight TE
	if ( bAddMuzzleFlashAndTracers )
	{
		Vector pos;
// 		MatrixPosition( matLocalFlashAttachment, pos );
		VectorTransform( Vector( 1.0f, 1.0f, 0.0f ), matLocalFlashAttachment, pos ); // moving the dlight up and forward, so it lights the gun

		CDmeGameTempEnt *pDLightTE = CreateTempEnt( pGroup, pTrackGroup, "TE_DynamicLight", tStart + DMETIME_MINDELTA );
		pDLightTE->SetValue< int >( "te", 0 ); // TE_DYNAMIC_LIGHT = 0
		pDLightTE->SetValue< float >( "duration", 250.0f );
		pDLightTE->SetValue< float >( "originx", pos.x );
		pDLightTE->SetValue< float >( "originy", pos.y );
		pDLightTE->SetValue< float >( "originz", pos.z );
		pDLightTE->SetValue< float >( "radius", 105.0f );
		pDLightTE->SetValue< float >( "decay", 2100.0f );
		pDLightTE->SetValue< Color >( "color", Color( 255, 192, 64, 0 ) );
		pDLightTE->SetValue< int >( "exponent", 5 );
		pDLightTE->SetValue< int >( "lightindex", 0x40000005 ); // LIGHT_INDEX_MUZZLEFLASH = 0x40000000, and for some reason index 5 beyond that appears to work most reliably
	}

	// sound
	{
		matrix3x4_t matModelToWorld, matGlobalFlashAttachment;
		pGameModel->GetAbsTransform( matModelToWorld );
		ConcatTransforms( matModelToWorld, matLocalFlashAttachment, matGlobalFlashAttachment );
		Vector pos;
		MatrixPosition( matGlobalFlashAttachment, pos );
		Vector dir;
		VectorTransform( Vector( 1.0f, 0.0f, 0.0f ), matGlobalFlashAttachment, dir );
		dir -= pos;

		char soundName[ 256 ];
		V_FileBase( weaponinfo.pSoundPath, soundName, sizeof( soundName ) );

		CDmeGameSound *pDmeSound = CreateElement< CDmeGameSound >( soundName, pTrackGroup->GetFileId() );
		Assert( pDmeSound );
		pDmeSound->m_GameSoundName	= weaponinfo.pSoundPath;
		pDmeSound->m_SoundName		= weaponinfo.pSoundPath;
		pDmeSound->m_Volume			= 0.75f;
		pDmeSound->m_Level			= 150;
		pDmeSound->m_Pitch			= 100;
		pDmeSound->m_IsStatic		= false;
		pDmeSound->m_Channel		= 1;
		pDmeSound->m_Flags			= 0;
		pDmeSound->m_Origin			= pos;
		pDmeSound->m_Direction		= dir;

		DmeTime_t duration( enginetools->GetSoundDuration( weaponinfo.pSoundPath ) );

		CDmeTrack *pSoundTrack = pTrackGroup->FindOrAddTrack( "sound", DMECLIP_SOUND );
 		CDmeSoundClip *pSoundClip = CreateElement< CDmeSoundClip >( soundName, pTrackGroup->GetFileId() );
		pSoundClip->m_Sound = pDmeSound;
 		pSoundClip->SetStartTime( tStart );
 		pSoundClip->SetDuration( duration );
 		pSoundTrack->AddClip( pSoundClip );
	}
}

CDmeCamera *CMovieDoc::CreateEditorCameraForShot( CDmeFilmClip *shot )
{
	if ( !shot->GetCamera() )
	{
		DmeCameraParams_t camparams;
		DmeTime_t time( 0 );
		if ( !GetCameraState( camparams.origin, camparams.angles, camparams.fov, shot, time ) )
		{
			camparams.origin.Init();
			camparams.angles.Init();
			camparams.fov = 75.0f;
		}
		
		CDmeCamera *cam = AddCamera( camparams );
		if ( cam )
		{
			matrix3x4_t cam2world;
			AngleMatrix( camparams.angles, camparams.origin, cam2world );
			MoveCameraIntoClip( cam, cam2world, shot );
		}
	}

	Assert( shot->GetCamera() );
	return shot->GetCamera();
}

void ApplyInverseTransform( CDmeTransform *pTransform, Vector &pos, Quaternion &quat )
{
	if ( !pTransform )
		return;

	Quaternion sceneQuat = pTransform->GetOrientation();
	Vector sceneVec = pTransform->GetPosition();
	if ( sceneQuat == quat_identity && sceneVec == vec3_origin )
		return;

	QuaternionConjugate( sceneQuat, sceneQuat );
	sceneVec = -sceneVec;

	matrix3x4_t matrix;
	QuaternionMatrix( sceneQuat, sceneVec, matrix );
	Vector preTransform = pos;
	VectorTransform( pos, matrix, pos );

	QuaternionMult( quat, sceneQuat, quat );
}

CDmeGameModel *CMovieDoc::CreateEditorGameModel( 
	CDmeFilmClip *shot, 
	studiohdr_t *hdr, 
	const char *basename, 
	const char *modelname,
	bool bCreateAtCamera
)
{
	Vector org( 0.0f, 0.0f, 0.0f );
    Quaternion orientation( 0, 0, 0, 1 );

	if ( bCreateAtCamera )
	{
		DmeCameraParams_t camparams;
		QAngle ang;
		if ( GetCameraState( camparams.origin, camparams.angles, camparams.fov, shot, DmeTime_t( 0 ) ) )
		{
			org = camparams.origin;
			ang = camparams.angles;
		}
		else
		{
			CViewSetup viewSetup;
			enginetools->GetPlayerView( viewSetup, 0, 0, 640, 480 );
			org = viewSetup.origin;
			ang = viewSetup.angles;
		}

		// Position the model facing the camera
		Vector fwd;
		AngleVectors( ang, &fwd, NULL, NULL );
		fwd.z = 0.0f;
		VectorNormalize( fwd );

		float flDistX = MAX( fabs(hdr->hull_min.x), fabs(hdr->hull_min.x) );
		float flDistY = MAX( fabs(hdr->hull_min.y), fabs(hdr->hull_min.y) );
		float flDist = sqrt( flDistX * flDistX + flDistY * flDistY ) + 20;
		VectorMA( org, flDist, fwd, org );

		float flMidPoint = ( hdr->hull_min.z + hdr->hull_max.z ) / 2 ;
		org.z -= flMidPoint;
		fwd *= -1.0f;

		VectorAngles( fwd, ang );
		AngleQuaternion( ang, orientation );

		CDmeDag *pScene = shot->GetScene( true );
		ApplyInverseTransform( pScene->GetTransform(), org, orientation );
	}

	CDmeGameModel *gameModel = m_Session.CreateEditorGameModel( hdr, org, orientation );

	CDmrStringArray flexNamesArray( gameModel, "flexnames", true );
	flexNamesArray.EnsureCount( MAXSTUDIOFLEXCTRL );

	for ( LocalFlexController_t fi = LocalFlexController_t(0); fi < hdr->numflexcontrollers; ++fi )
	{
		mstudioflexcontroller_t *pFlex = hdr->pFlexcontroller( fi );
		if ( pFlex->localToGlobal == -1 )
		{
			pFlex->localToGlobal = clienttools->FindGlobalFlexcontroller( pFlex->pszName() );
		}

		flexNamesArray.Set( pFlex->localToGlobal, pFlex->pszName() );
	}

	// Ensure capacity for full flexweights array
	gameModel->SetNumFlexWeights( MAXSTUDIOFLEXCTRL );

	return gameModel;
}

CDmeFilmClip *CMovieDoc::CreateNewFilmClipInBin()
{
	DmeClipParams_t params( "clip", DmeTime_t( 0 ), DEFAULT_SEQUENCE_DURATION );

	CDmeFilmClip *newClip = AddFilmClipToClipBin( params );
	Assert( newClip );
	if ( !newClip )
		return NULL;

	// Add a new camera
	CopyCurrentCameraIntoShot( newClip );

	return newClip;
}

void CMovieDoc::SetTransformManipulatorChannels( CUtlVector< DmElementHandle_t > &channels )
{
	m_TransformManipulatorChannels = channels;
}

void CMovieDoc::CutOrCopyControlSetSamplesToClipboard( bool cutSamples /*vs copy only if false*/, CDmeTimeSelection *ts )
{
	CUtlVector< KeyValues * > list;
	CopySamplesToKeyValues( cutSamples, ts, list );
	if ( list.Count() > 0 )
	{
		g_pDataModel->SetClipboardData( list, (IClipboardCleanup *)this );
	}
}

void CMovieDoc::DeleteSamples( CDmeTimeSelection *pTimeSelection, bool bAddSamplesAtSelectionBoundary /*= true*/ )
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	DmeTime_t tCurrent = GetTime();
	DmeTime_t tsTimes[ TS_TIME_COUNT ];
	GetBoundedTimeSelectionTimes( tCurrent, pTimeSelection, tsTimes );

	CUndoScopeGuard sg( "Delete Samples", "Delete Samples" );

	bool bTransformChanged = false;

	bool bInfinite[ 2 ];
	pTimeSelection->GetInfinite( bInfinite );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];
		CDmeChannelsClip *pChannelsClip = plp->m_hOwner;
		if ( !pChannelsClip )
			continue;

		DmeClipStack_t clipStack;
		pChannelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), pShot );

		DmeTime_t cutTimes[ TS_TIME_COUNT ];

		for ( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
		{
			cutTimes[ tsType ] = clipStack.ToChildMediaTime( tsTimes[ tsType ], false );
		}

		for ( int nChannel = 0; nChannel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++nChannel )
		{
			CDmeChannel *pChannel = plp->GetSelectedChannel( nChannel );
			if ( !pChannel )
				continue;

			CDmeLog *pLog = pChannel->GetLog();
			if ( !pLog || pLog->IsEmpty() || pLog->GetNumLayers() != 1 )
				continue;

			bool bIsTransform = IsTransformControl( plp->m_hControl );

			LogComponents_t nComponentFlags = plp->GetLogComponentFlagsForChannel( nChannel );

			// Fully infinite time selection and all components means we can wipe entire log out...
			if ( bInfinite[ 0 ] && 
				 bInfinite[ 1 ] && 
				 ( nComponentFlags == LOG_COMPONENTS_ALL ) )
			{
				pLog->ClearKeys();

				bTransformChanged |= bIsTransform;

				continue;
			}

			if ( bAddSamplesAtSelectionBoundary )
			{
				// TODO - all operations that work on time selection should work on [start,end), NOT [start,end]
				if ( !bInfinite[ 0 ] )
				{
					pLog->InsertKeyAtTime( cutTimes[ TS_LEFT_HOLD ] - DMETIME_MINDELTA );
				}
				if ( !bInfinite[ 1 ] )
				{
					pLog->InsertKeyAtTime( cutTimes[ TS_RIGHT_HOLD ] + DMETIME_MINDELTA );
				}

				bTransformChanged |= bIsTransform;
			}

			bool bKeysRemoved = true;

			// Remove everything in the time selection from the logs
			if ( bIsTransform &&
				nComponentFlags != LOG_COMPONENTS_ALL )
			{
				bKeysRemoved = pLog->MaskKeyRange( cutTimes[ TS_LEFT_HOLD ], cutTimes[ TS_RIGHT_HOLD ], nComponentFlags, bInfinite[ 0 ], bInfinite[ 1 ] ); 
			}
			else
			{
				bKeysRemoved = pLog->RemoveKeys( cutTimes[ TS_LEFT_HOLD ], cutTimes[ TS_RIGHT_HOLD ] );
			}

			if ( bKeysRemoved )
			{
				pLog->RemoveRedundantKeys( false );

				bTransformChanged |= bIsTransform;
			}
		}
	}

	if ( bTransformChanged )
	{
		g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  DeleteSamples\n");
	}
}

CUtlVector< KeyValues * > &CMovieDoc::GetProceduralPresetData( int nPresetType )
{
	if ( nPresetType == m_nProceduralPresetDataType )
	{
		return m_ProceduralPresetData;
	}

	Assert( !"GetProceduralPresetData:  Mismatched type" );

	ReleaseClipboardData( m_ProceduralPresetData );
	m_ProceduralPresetData.Purge();
	return m_ProceduralPresetData;
}

int DmeTimeComparisonFuncForQSort( const DmeTime_t *a, const DmeTime_t *b )
{
	return *a < *b ? -1 : *a > *b ? 1 : 0;
}

void CMovieDoc::GetBoundedTimeSelectionTimes( DmeTime_t curtime, CDmeTimeSelection *pTS, DmeTime_t times[ TS_TIME_COUNT ], bool bAlsoCompareCurrentShotStartAndEnd /*=false*/ )
{
	DmeTime_t minTime, maxTime;
	GetMinAndMaxLogSampleTimesFromControls( bAlsoCompareCurrentShotStartAndEnd || pTS->IsFullyInfinite(), &minTime, &maxTime );

	for ( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
	{
		times[ tsType ] = pTS->GetAbsTime( curtime, tsType );
	}

	if ( pTS->IsInfinite( 0 ) )
	{
		times[ TS_LEFT_FALLOFF ] = times[ TS_LEFT_HOLD ] = minTime;
	}
	if ( pTS->IsInfinite( 1 ) )
	{
		times[ TS_RIGHT_FALLOFF ] = times[ TS_RIGHT_HOLD ] = maxTime;
	}
}

bool CMovieDoc::CreateProceduralPresetData( int nPresetType, AttributeDict_t *pPresetValuesDict, DmeTime_t tHeadShotTime, CDmeTimeSelection *ts /*= NULL*/, int randomSeed /*= 0*/ )
{
	// Check to see if this is a procedural type
	// which has data, if not just return.
	switch ( nPresetType )
	{
		case PROCEDURAL_PRESET_PASTE:		
		case PROCEDURAL_PRESET_INOUT:
		case PROCEDURAL_PRESET_JITTER:
		case PROCEDURAL_PRESET_SMOOTH:
		case PROCEDURAL_PRESET_SPLINE:
		case PROCEDURAL_PRESET_STAGGER:
		case PROCEDURAL_PRESET_SHARPEN:
		case PROCEDURAL_PRESET_SOFTEN:
		case PROCEDURAL_PRESET_HOLD:
		case PROCEDURAL_PRESET_RELEASE:
		case PROCEDURAL_PRESET_STEADY:
			break;

		case PROCEDURAL_PRESET_NOT: // needs to be here for animated presets - if none animated, then the list will be empty
			if ( !pPresetValuesDict )
				return false;
			break;
		default:
			return false;
	}


	ReleaseClipboardData( m_ProceduralPresetData );
	m_ProceduralPresetData.Purge();
	m_nProceduralPresetDataType = nPresetType;

	CDmeProceduralPresetSettings *ps = GetSettingsElement< CDmeProceduralPresetSettings >( "proceduralPresets" );
	if ( !ps )
		return false;

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return false;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return false;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return false;

	if ( ts == NULL )
	{
		ts = GetSettingsElement< CDmeTimeSelection >( "timeSelection" );
		if ( !ts )
			return false;
	}

	DmeTime_t curtime = GetTime();

	DmeTime_t tsTimes[ TS_TIME_COUNT ]; 
	GetBoundedTimeSelectionTimes( curtime, ts, tsTimes );

	CDisableUndoScopeGuard sg;

	int nIterations = 1;
	CUtlVector< KeyValues * > clipBoardList;
	switch ( nPresetType )
	{
		default:
			break;
		case PROCEDURAL_PRESET_PASTE:
			{
				// Get the paste data from the active channel or from the clipboard
				// if the active channel doesn't have its own paste data.
				g_pChannelRecordingMgr->GetPasteClipboardData( clipBoardList );
			}
			break;
		case PROCEDURAL_PRESET_JITTER:
			{
				nIterations = ps->m_nJitterIterations;
			}
			break;
		case PROCEDURAL_PRESET_SMOOTH:
			{
				nIterations = ps->m_nSmoothIterations;
			}
			break;
		case PROCEDURAL_PRESET_SHARPEN:
			{
				nIterations = ps->m_nSharpenIterations;
			}
			break;
		case PROCEDURAL_PRESET_SOFTEN:
			{
				nIterations = ps->m_nSoftenIterations;
			}
			break;
	}

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeChannelsClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), shot );

		DmeTime_t cutTimes[ TS_TIME_COUNT ];
		
		for ( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
		{
			cutTimes[ tsType ] = clipStack.ToChildMediaTime( tsTimes[ tsType ], false );
		}

		AnimationControlAttributes_t *pPresetValue = NULL;
		if ( nPresetType == PROCEDURAL_PRESET_NOT )
		{
			int faderIndex = pPresetValuesDict->Find( plp->m_hControl );
			if ( faderIndex != pPresetValuesDict->InvalidIndex() )
			{
				pPresetValue = &( pPresetValuesDict->Element( faderIndex ) );
			}
			if ( !pPresetValue )
				continue; // this control isn't in the preset, and so doesn't change
		}

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			const CDmAttribute *pPresetValues = NULL;
			const CDmAttribute *pPresetTimes  = NULL;
			if ( pPresetValue && nPresetType == PROCEDURAL_PRESET_NOT )
			{
				int nControlType = IsTransformControl( plp->m_hControl ) ? channel + ANIM_CONTROL_TXFORM_POSITION : channel;
				pPresetValues = pPresetValue->m_pValueAttribute[ nControlType ];
				pPresetTimes  = pPresetValue->m_pTimesAttribute[ nControlType ];

				if ( !pPresetTimes )
					continue; // this is a static control, and doesn't get procedural data
			}


			CDmeLog *log = ch->GetLog();

			bool bIsEmpty = !log || log->IsEmpty() || log->GetNumLayers() <= 0;
			bool bAllowEmpty = false;
			if ( nPresetType == PROCEDURAL_PRESET_PASTE )
			{
				bAllowEmpty = true;
			}

			if ( bIsEmpty && !bAllowEmpty )
				continue;

			if ( !log )
			{
				log = ch->CreateLog( AT_FLOAT );
			}

			Assert( log );

			LayerSelectionData_t *data = new LayerSelectionData_t;

			KeyValues *pData = new KeyValues( "ControlLayers" );
			pData->SetPtr( "LayerData", reinterpret_cast< void * >( data ) );
	
			int nStartingLayerCount = log->GetNumLayers();

			// This is the layer we're gathering data from
			CDmeLogLayer *srcLayer = log->GetLayer( 0 );


			// If the modification layer is active, get the values from the
			// modification log layer instead of the base log layer.
			if ( g_pChannelRecordingMgr->IsModificationLayerActive() )
			{
				if ( ch->GetRecordLayerIndex() < 0 )
				{
					g_pChannelRecordingMgr->AddChannelToRecordingLayer( ch );
				}

				int modBaseLayer = g_pChannelRecordingMgr->GetModificationBaseLayer( ch->GetRecordLayerIndex() );
				srcLayer = log->GetLayer( modBaseLayer );
			}

			Assert( srcLayer );
			if ( !srcLayer )
			{
				continue;
			}
			
			// Create working layers
			CDmeLogLayer *layerStart = log->AddNewLayer();
			LayerSelectionData_t::DataLayer_t layer( 0.0f, layerStart );
			data->m_vecData.AddToTail( layer );

			DmeLog_TimeSelection_t resample;
			resample.m_tHeadPosition = curtime;
			resample.m_nTimes[ 0 ] = DMETIME_ZERO;
			resample.m_nTimes[ 1 ] = DMETIME_ZERO;
			resample.m_nTimes[ 2 ] = ( cutTimes[ TS_RIGHT_FALLOFF ] - cutTimes[ TS_LEFT_FALLOFF ] );
			resample.m_nTimes[ 3 ] = ( cutTimes[ TS_RIGHT_FALLOFF ] - cutTimes[ TS_LEFT_FALLOFF ] );

			resample.m_flIntensity = 1.0f;
			resample.m_nResampleInterval = ts ? ts->GetResampleInterval() : GetFrameRate().GetTimePerFrame();

			// Some presets care about falloff region being preserved
			switch ( nPresetType )
			{
			default:
				break;
			case PROCEDURAL_PRESET_PASTE:
			case PROCEDURAL_PRESET_INOUT:
			case PROCEDURAL_PRESET_STAGGER:
			case PROCEDURAL_PRESET_SHARPEN:
			case PROCEDURAL_PRESET_SOFTEN:
			case PROCEDURAL_PRESET_HOLD:
			case PROCEDURAL_PRESET_RELEASE:
			case PROCEDURAL_PRESET_STEADY:
			case PROCEDURAL_PRESET_SPLINE:
			case PROCEDURAL_PRESET_NOT:
				{
					resample.m_nTimes[ TS_LEFT_HOLD ] = cutTimes[ TS_LEFT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ];
					resample.m_nTimes[ TS_RIGHT_HOLD ] = cutTimes[ TS_RIGHT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ];
				}
				break;
			}

			// Stagger preserves original samples
			if ( ShouldPresetPreserveSamples( nPresetType ) )
			{
				layerStart->CopyPartialLayer( srcLayer, cutTimes[ TS_LEFT_FALLOFF ], cutTimes[ TS_RIGHT_FALLOFF ], true );
			}
			else
			{
				layerStart->ExplodeLayer( srcLayer, cutTimes[ TS_LEFT_FALLOFF ], cutTimes[ TS_RIGHT_FALLOFF ], true, resample.m_nResampleInterval );
			}

			// Make sure layer has sample points at the time selection falloff/hold points
			layerStart->InsertKeyFromLayer( DMETIME_ZERO,						srcLayer, cutTimes[ TS_LEFT_FALLOFF ] );
			layerStart->InsertKeyFromLayer( cutTimes[ TS_LEFT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ],	srcLayer, cutTimes[ TS_LEFT_HOLD ] );
			layerStart->InsertKeyFromLayer( cutTimes[ TS_RIGHT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ],		srcLayer, cutTimes[ TS_RIGHT_HOLD ] );
			layerStart->InsertKeyFromLayer( cutTimes[ TS_RIGHT_FALLOFF ] - cutTimes[ TS_LEFT_FALLOFF ],			srcLayer, cutTimes[ TS_RIGHT_FALLOFF ] );

			data->m_hOwner = channelsClip;
			data->m_hShot = shot;
			data->m_hLog = log;
			data->m_hChannel = ch;
			data->m_DataType = layerStart->GetDataType();
			data->m_nTimes[ TS_LEFT_FALLOFF ]  = cutTimes[ TS_LEFT_FALLOFF ];
			data->m_nTimes[ TS_LEFT_HOLD ]	   = cutTimes[ TS_LEFT_HOLD ];
			data->m_nTimes[ TS_RIGHT_HOLD ]	   = cutTimes[ TS_RIGHT_HOLD ];
			data->m_nTimes[ TS_RIGHT_FALLOFF ] = cutTimes[ TS_RIGHT_FALLOFF ];

			DmAttributeType_t attType = log->GetDataType();

			for ( int i = 0; i < nIterations; ++i )
			{
				float flFrac = ( float )( i + 1 ) / ( float )nIterations;

				CDmeLogLayer *layerTarget = log->AddNewLayer();
				LayerSelectionData_t::DataLayer_t targetLayer( flFrac, layerTarget );
				data->m_vecData.AddToTail( targetLayer );


				// Seed the random number generator so that it produces consistent results for each log, 
				// allowing the modification layer to reproduce the correct result after time changes.
				random.SetSeed( (int)log + randomSeed );

				// This stuff will fill in the layerTarget, samples should match 1 for 1
				switch ( nPresetType )
				{
				default:
					Assert( 0 );
					break;
				case PROCEDURAL_PRESET_PASTE:
					{
						KeyValues *kv = FindLayerInPasteData( clipBoardList, log, ch );
						LayerSelectionData_t *data = kv ? reinterpret_cast< LayerSelectionData_t * >( kv->GetPtr( "LayerData" ) ) : NULL;
						if ( data )
						{
							// Get the paste layer and build a new layer that has samples where the resampled base layer has samples...
							CDmeLogLayer *sourceLayer = data->m_vecData[ 0 ].m_hData.Get();
							if ( sourceLayer && sourceLayer->GetKeyCount() > 0 )
							{
								DmeLog_TimeSelection_t clipBoardParams;
								clipBoardParams.m_nTimes[ TS_LEFT_FALLOFF ]  = data->m_nTimes[ TS_LEFT_FALLOFF ]; 
								clipBoardParams.m_nTimes[ TS_LEFT_HOLD ]	 = data->m_nTimes[ TS_LEFT_HOLD ];	  
								clipBoardParams.m_nTimes[ TS_RIGHT_HOLD ]	 = data->m_nTimes[ TS_RIGHT_HOLD ];	  
								clipBoardParams.m_nTimes[ TS_RIGHT_FALLOFF ] = data->m_nTimes[ TS_RIGHT_FALLOFF ];

								CDmeLogLayer *scratchLayer = log->AddNewLayer();
								log->PasteAndRescaleSamples( layerStart, sourceLayer, scratchLayer, clipBoardParams, resample, false, false );
								log->RemoveLayerFromTail();

								// Build out final layer based on scratchpad layer
								log->BuildCorrespondingLayer( layerStart, scratchLayer, layerTarget );
								g_pDataModel->DestroyElement( scratchLayer->GetHandle() );
							}
						}

						// If there was no data copied into the target layer from the clipboard copy the 
						// start layer to effectively do nothing, but still have a valid operation.
						if ( layerTarget->GetKeyCount() == 0 )
						{
							layerTarget->CopyLayer( layerStart );
						}
					}
					break;
				case PROCEDURAL_PRESET_INOUT:
					{
						log->FilterUsingTimeSelection( random, 1.0f, resample, FILTER_INOUT, false, false, layerStart, layerTarget );
					}
					break;
				case PROCEDURAL_PRESET_JITTER:
					{
						log->FilterUsingTimeSelection( random, ps->GetJitterScale( attType ), resample, FILTER_JITTER, false, false, layerStart, layerTarget );
					}
					break;
				case PROCEDURAL_PRESET_SMOOTH:
					{
						log->FilterUsingTimeSelection( random, ps->GetSmoothScale( attType ), resample, FILTER_SMOOTH, false, false, layerStart, layerTarget );
					}
					break;
				case PROCEDURAL_PRESET_SPLINE:
					{
						CUtlVector< DmeTime_t > splineKeyTimes;
						if ( CClipEditorTimelinePage *pPage = g_pMovieMaker->GetTimelinePage() )
						{
							CDmaElementArray< CDmeBookmark > *pBookmarks = NULL;
							CDmeFilmClip *pFilmClip = pPage->GetBookmarks( pBookmarks );
							if ( pBookmarks )
							{
								int nBookmarks = pBookmarks->Count();
								splineKeyTimes.EnsureCapacity( nBookmarks );
								for ( int i = 0; i < nBookmarks; ++i )
								{
									CDmeBookmark *pBookmark = pBookmarks->Get( i );
									if ( !pBookmark )
										continue;

									DmeTime_t tGlobal = pPage->FromBookmarkLocalTime( pBookmark->GetTime(), pFilmClip );
									DmeTime_t tLocal = clipStack.ToChildMediaTime( tGlobal, false );
									splineKeyTimes.AddToTail( tLocal - cutTimes[ TS_LEFT_FALLOFF ] );
								}
								splineKeyTimes.Sort( DmeTimeComparisonFuncForQSort );
							}
						}
						log->GenerateSplineUsingTimeSelection( resample, splineKeyTimes, layerStart, layerTarget );
					}
					break;

				case PROCEDURAL_PRESET_NOT: // needs to be here for animated presets - if none animated, then the list will be empty
					{
						DmeTime_t tLogTimeHead = channelsClip->ToChildMediaTime( tHeadShotTime, false );
						DmeTime_t tLogTimeOffset = tLogTimeHead - cutTimes[ TS_LEFT_FALLOFF ];
						log->CopySamplesFromPreset( resample, pPresetValues, pPresetTimes, tLogTimeOffset, channelsClip, layerStart, layerTarget ); // preset samples are in shot time, not log time
					}
					break;

				case PROCEDURAL_PRESET_STAGGER:
					{
						DmeTime_t stagger = DmeTime_t( random.RandomInt( -ps->m_staggerInterval.GetTenthsOfMS(), ps->m_staggerInterval.GetTenthsOfMS() ) );
						if ( stagger < DMETIME_ZERO )
						{
							// Compute avail time
							DmeTime_t avail = resample.m_nTimes[ TS_LEFT_HOLD ] - resample.m_nTimes[ TS_LEFT_FALLOFF ];
							if ( -stagger > avail )
							{
								stagger = -avail;
							}
						}
						else if ( stagger > DMETIME_ZERO )
						{
							// Compute avail time
							DmeTime_t avail = resample.m_nTimes[ TS_RIGHT_FALLOFF ] - resample.m_nTimes[ TS_RIGHT_HOLD ];
							if ( stagger > avail )
							{
								stagger = avail;
							}
						}
						
						log->StaggerUsingTimeSelection( resample, stagger, layerStart, layerTarget );
					}
					break;
				case PROCEDURAL_PRESET_SHARPEN:
				case PROCEDURAL_PRESET_SOFTEN:
					{
						float flScale = ps->GetSharpenScale( attType );
						int nFilterType = FILTER_SHARPEN;
						if ( nPresetType == PROCEDURAL_PRESET_SOFTEN )
						{
							flScale = ps->GetSoftenScale( attType );
							nFilterType = FILTER_SOFTEN;
						}
						log->FilterUsingTimeSelection( random, flScale, resample, nFilterType, false, true, layerStart, layerTarget );
					}
					break;

				case PROCEDURAL_PRESET_HOLD:
				case PROCEDURAL_PRESET_RELEASE:
					{
						bool bHold = nPresetType == PROCEDURAL_PRESET_HOLD;
						log->HoldOrReleaseUsingTimeSelection( resample, bHold, layerStart, layerTarget );
					}
					break;
				case PROCEDURAL_PRESET_STEADY:
					{
						log->SteadyUsingTimeSelection( resample, layerStart, layerTarget );
					}
					break;
				}

				Assert( layerStart->GetKeyCount() == layerTarget->GetKeyCount() );

				// Prepare for next layer (copy target into new layer which is source, remove both source and target, etc.)
				layerStart = layerTarget;
				int iLayerCount = log->GetNumLayers();
				log->RemoveLayer( iLayerCount - 2 );
				// At this point, the old layerTarget is the only layer left that's new
			}
			
			// Disconnect the last layerTarget
			log->RemoveLayerFromTail();
			
			int nEndingLayerCount = log->GetNumLayers();
			if ( nStartingLayerCount != nEndingLayerCount )
			{
				Warning( "Layer count mismatch in CreateProceduralPresetData [%d expecting %d]\n", nEndingLayerCount, nStartingLayerCount );
			}

			Assert( data->m_vecData.Count() == nIterations + 1 );
			m_ProceduralPresetData.AddToTail( pData );
		}
	}

	return true;
}

void CMovieDoc::CopySamplesToKeyValues( bool cutSamples /*vs copy only if false*/, CDmeTimeSelection *ts, CUtlVector< KeyValues * >& list, bool bAddSamplesAtSelectionBoundary /*= true*/ )
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	const char *undodesc = cutSamples ? "Cut samples" : "Copy Samples";

	g_pDataModel->StartUndo( undodesc, undodesc );

	DmeTime_t curtime = GetTime();

	DmeTime_t tsTimes[ TS_TIME_COUNT ]; 
	GetBoundedTimeSelectionTimes( curtime, ts, tsTimes );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeChannelsClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), shot );

		DmeTime_t cutTimes[ TS_TIME_COUNT ];

		for ( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
		{
			cutTimes[ tsType ] = clipStack.ToChildMediaTime( tsTimes[ tsType ], false );
		}

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log || log->IsEmpty() || log->GetNumLayers() != 1 )
				continue;

			CDisableUndoScopeGuard sg;

			LayerSelectionData_t *data = new LayerSelectionData_t;

			KeyValues *pData = new KeyValues( "ControlLayers" );
			pData->SetPtr( "LayerData", reinterpret_cast< void * >( data ) );

			// Create a layer to copy data into
			CDmeLogLayer *layer = log->AddNewLayer();

			// This is the layer we're gathering data from
			CDmeLogLayer *srcLayer = log->GetLayer( 0 );

			// Copy all samples inside the selection
			layer->CopyPartialLayer( srcLayer, cutTimes[ TS_LEFT_FALLOFF ], cutTimes[ TS_RIGHT_FALLOFF ], true );

			// If there is no hold area such that the hold start and end are the same, move the
			// hold end over by one unit so that a sample will still be inserted.
			DmeTime_t dstHoldStartTime = cutTimes[ TS_LEFT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ];
			DmeTime_t dstHoldEndTime = cutTimes[ TS_RIGHT_HOLD ] - cutTimes[ TS_LEFT_FALLOFF ];
			DmeTime_t dstEndTime = cutTimes[ TS_RIGHT_FALLOFF ] - cutTimes[ TS_LEFT_FALLOFF ];
			if ( ( dstHoldEndTime <= dstHoldStartTime ) && ( dstHoldEndTime < dstEndTime ) )
			{
				dstHoldEndTime = dstHoldStartTime + DMETIME_MINDELTA;
			}

			// Make sure layer has sample points at the time selection falloff/hold points.
			layer->InsertKeyFromLayer( DMETIME_ZERO,		srcLayer, cutTimes[ TS_LEFT_FALLOFF ] );
			layer->InsertKeyFromLayer( dstHoldStartTime,	srcLayer, cutTimes[ TS_LEFT_HOLD ] );
			layer->InsertKeyFromLayer( dstHoldEndTime,		srcLayer, cutTimes[ TS_RIGHT_HOLD ] );
			layer->InsertKeyFromLayer( dstEndTime,			srcLayer, cutTimes[ TS_RIGHT_FALLOFF ] );

			data->m_hOwner = channelsClip;
			data->m_hShot = shot;
			data->m_hLog = log;
			data->m_hChannel = ch;
			data->m_DataType = layer->GetDataType();

			// Throw the layer into here
			LayerSelectionData_t::DataLayer_t l( 0.0f, layer );
			data->m_vecData.AddToTail( l );

			data->m_nTimes[ TS_LEFT_FALLOFF ]  = cutTimes[ TS_LEFT_FALLOFF ];
			data->m_nTimes[ TS_LEFT_HOLD ]	   = cutTimes[ TS_LEFT_HOLD ];
			data->m_nTimes[ TS_RIGHT_HOLD ]	   = cutTimes[ TS_RIGHT_HOLD ];
			data->m_nTimes[ TS_RIGHT_FALLOFF ] = cutTimes[ TS_RIGHT_FALLOFF ];

			// Disconnect layer from log
			log->RemoveLayerFromTail();

			list.AddToTail( pData );

			sg.Release();

			// This is back in the "undo" scope guard
			if ( cutSamples )
			{
				if ( bAddSamplesAtSelectionBoundary )
				{
					// TODO - all operations that work on time selection should work on [start,end), NOT [start,end]
					log->InsertKeyAtTime( cutTimes[ TS_LEFT_HOLD ] - DMETIME_MINDELTA );
					log->InsertKeyAtTime( cutTimes[ TS_RIGHT_HOLD ] + DMETIME_MINDELTA );
				}

				// Remove everything in the time selection from the logs
				bool bKeysRemoved = log->RemoveKeys( cutTimes[ TS_LEFT_HOLD ], cutTimes[ TS_RIGHT_HOLD ] );
				if ( bKeysRemoved )
				{
					log->RemoveRedundantKeys( false );
				}
			}
		}
	}

	if ( !cutSamples )
	{
		g_pDataModel->AbortUndoableOperation();
	}
	else
	{
		g_pDataModel->FinishUndo();
		g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  CutSamples\n" );
	}
}

void CMovieDoc::PasteControlSetSamplesFromClipboard( CDmeTimeSelection *ts, bool createRecordingLayer, bool bReverse, float intensity /*=-1.0f*/ )
{
	// Now paste in the new samples and resample time as needed
	CUtlVector< KeyValues * > list;
	g_pDataModel->GetClipboardData( list );
	if ( list.Count() == 0 )
		return;

	if ( createRecordingLayer )
	{		
		PasteSamplesFromKeyValuesInLayer( ts, list, true, bReverse, true, intensity, false );
	}
	else
	{
		PasteSamplesFromKeyValues( ts, NULL, DMETIME_INVALID, list, true, bReverse, false, intensity, false );
	}
}


void CMovieDoc::PasteSamplesFromKeyValuesInLayer( CDmeTimeSelection *ts, CUtlVector< KeyValues * >& list, bool blendFalloff, bool bReverse, bool bRebaseTime, float intensity, bool updatePreview /*= true */ )
{
	// If a modification layer has not been started, start one with the provided time selection.
	DmeTime_t curtime = GetTime();
	DmeLog_TimeSelection_t params;
	params.m_nTimes[ TS_LEFT_FALLOFF ]		= ts->GetAbsFalloff( curtime, 0 );
	params.m_nTimes[ TS_LEFT_HOLD ]			= ts->GetAbsHold( curtime, 0 );
	params.m_nTimes[ TS_RIGHT_HOLD ]		= ts->GetAbsHold( curtime, 1 );
	params.m_nTimes[ TS_RIGHT_FALLOFF ]		= ts->GetAbsFalloff( curtime, 1 );
	params.m_nFalloffInterpolatorTypes[ 0 ] = ts->GetFalloffInterpolatorType( 0 );
	params.m_nFalloffInterpolatorTypes[ 1 ] = ts->GetFalloffInterpolatorType( 1 );
	params.m_flThreshold					= ts->GetThreshold();
	params.m_bAttachedMode					= ts->IsRelative();
	params.m_flIntensity					= intensity;
	params.m_bInfinite[ 0 ] = ts->IsInfinite( 0 );
	params.m_bInfinite[ 1 ] = ts->IsInfinite( 1 );

	g_pChannelRecordingMgr->StartModificationLayer( &params );

	DmeTime_t rebaseTime = bRebaseTime ? params.m_nTimes[ TS_LEFT_FALLOFF ] : DMETIME_INVALID;
	
	// Add a recording layer for the paste operation and then conduct the paste operation.
	int nOperationFlags = RECORD_OPERATION_FLAG_PRESET | RECORD_OPERATION_FLAG_REVEAL;
	nOperationFlags |= bReverse ? RECORD_OPERATION_FLAG_REVERSE : 0;
	nOperationFlags |= bRebaseTime ? RECORD_OPERATION_FLAG_REBASE_TIME : 0;
	g_pChannelRecordingMgr->StartLayerRecording( "Paste samples", NULL, DMETIME_INVALID, PROCEDURAL_PRESET_PASTE, nOperationFlags );
	PasteSamplesFromKeyValues( ts, NULL, rebaseTime, list, true, bReverse, true, intensity, false );
	g_pChannelRecordingMgr->CopyClipboardDataForRecordingLayer( list );
	g_pChannelRecordingMgr->FinishLayerRecording( ts->GetThreshold() );
	g_pMovieMaker->OnLayerRecordingFinished();
	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  Paste Samples from clipboard \n" );
}


void CMovieDoc::PasteSamplesFromKeyValues( CDmeTimeSelection *ts, TimeSelection_t *pBaseTimes, DmeTime_t rebaseTime, CUtlVector< KeyValues * >& list, bool blendFalloff, bool bReverse, bool bReveal, float intensity, bool updatePreview /*= true */ )
{

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	// Now paste in the new samples and resample time as needed
	if ( list.Count() == 0 )
		return;

	DmeTime_t curtime = GetTime();

	// We have to force this back to the current time since "previewing" can change the timestamp stored in CDmeChannels
	CUtlVector< DmElementHandle_t > dummy;
	SetClipRenderTime( GetCurrentMovie(), curtime, curtime, dummy, false );

	CAppUndoScopeGuard *pGuard = NULL;
	if ( updatePreview )
	{
		pGuard = new CAppUndoScopeGuard( NOTIFY_SETDIRTYFLAG, "Paste Samples" );
	}

	DmeLog_TimeSelection_t	params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );
	if ( intensity != -1.0f )
	{
		params.m_flIntensity = intensity;
	}

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeChannelsClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), shot );

		DmeLog_TimeSelection_t logSpaceParams = params;
		clipStack.ToChildMediaTime( logSpaceParams.m_nTimes );

		TimeSelection_t logSpaceBaseTimes = logSpaceParams.m_nTimes;
		if ( pBaseTimes )
		{
			logSpaceBaseTimes = *pBaseTimes;
			clipStack.ToChildMediaTime( logSpaceBaseTimes );
		}

		if ( rebaseTime != DMETIME_INVALID )
		{
			DmeTime_t logBaseOffset = clipStack.ToChildMediaTime( rebaseTime, false );
			for ( int i = 0; i < TS_TIME_COUNT; ++i )
			{
				logSpaceBaseTimes[ i ] -= logBaseOffset;
			}
		}
			

		DmeTime_t cutTimes[ TS_TIME_COUNT ];

		for ( int tsType = 0; tsType < TS_TIME_COUNT; ++tsType )
		{
			cutTimes[ tsType ] = clipStack.ToChildMediaTime( params.m_nTimes[ tsType ], false );
		}

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log )
				continue;

			CDisableUndoScopeGuard noundo;

			KeyValues *kv = FindLayerInPasteData( list, log, ch );
			if ( !kv )
				continue;

			if ( Q_stricmp( kv->GetName(), "ControlLayers" ) )
				continue;
			LayerSelectionData_t *data = reinterpret_cast< LayerSelectionData_t * >( kv->GetPtr( "LayerData" ) );
			if ( !data )
				continue;

			CDmeLogLayer *sourceLayer = data->m_vecData[ 0 ].m_hData.Get();
			if ( !sourceLayer || sourceLayer->GetKeyCount() <= 0 )
				continue;

			CDmeLogLayer *destLayer = NULL;

			if ( g_pChannelRecordingMgr->IsRecordingLayerActive() )
			{
				// Add the channel to the recording layer if it is not already assigned to it. It will
				// already be assigned if the modification layer is re-applying the recording layer.
				if ( ch->GetRecordLayerIndex() < 0 )
				{
					g_pChannelRecordingMgr->AddChannelToRecordingLayer( ch );
				}
				destLayer = log->GetLayer( log->GetTopmostLayer() );
			}
			else
			{
				// This operation is undoable
				CEnableUndoScopeGuard sg;
				destLayer = log->AddNewLayer();
			}

			if ( !destLayer )
			{
				Assert( 0 );
				continue;
			}

			DmeLog_TimeSelection_t clipBoardParams;
			clipBoardParams.m_nTimes[ TS_LEFT_FALLOFF ]  = data->m_nTimes[ TS_LEFT_FALLOFF ]; 
			clipBoardParams.m_nTimes[ TS_LEFT_HOLD ]	 = data->m_nTimes[ TS_LEFT_HOLD ];	  
			clipBoardParams.m_nTimes[ TS_RIGHT_HOLD ]	 = data->m_nTimes[ TS_RIGHT_HOLD ];	  
			clipBoardParams.m_nTimes[ TS_RIGHT_FALLOFF ] = data->m_nTimes[ TS_RIGHT_FALLOFF ];

			// Restrict components
			logSpaceParams.m_nComponentFlags = plp->GetLogComponentFlagsForChannel( channel );
			if ( logSpaceParams.m_nComponentFlags != LOG_COMPONENTS_ALL )
			{
				logSpaceParams.m_flThreshold = 0.0f;
			}

			if ( bReveal )
			{	
				if ( logSpaceBaseTimes == logSpaceParams.m_nTimes )
				{
					log->RevealUsingTimeSelection( logSpaceParams, sourceLayer );
				}
				else
				{
					log->RecaleAndRevealUsingTimeSelection( logSpaceParams, logSpaceBaseTimes, sourceLayer );
				}
			}
			else
			{
				log->PasteAndRescaleSamples( sourceLayer, clipBoardParams, logSpaceParams, blendFalloff, bReverse );

				if ( intensity != -1.0f )
				{
					log->BlendLayersUsingTimeSelection( logSpaceParams );
				}
			}

			if ( g_pChannelRecordingMgr->IsRecordingLayerActive() == false )
			{
				// This operation is undoable
				CEnableUndoScopeGuard sg;
				log->FlattenLayers( logSpaceParams.m_flThreshold, 0 );
			}
		}
	}

	if ( updatePreview )
	{
		g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "PreviewUpdate:  Paste Samples\n" );
	}

	if ( pGuard )
	{
		delete pGuard;
	}
}

void CMovieDoc::ReleaseClipboardData( CUtlVector< KeyValues * >& list )
{
	// Called to release clipboard data
	DestroyLayerData( list );
}

//-----------------------------------------------------------------------------
// Purpose: Make room for pasted samples
//  Uses old l/r hold and new l/r hold times only to shift samples before/after these times as needed
// Input  : &oldTS -
//			&newTS - 
//-----------------------------------------------------------------------------
void CMovieDoc::MakeRoomForSamples( CDmeTimeSelection *oldts, CDmeTimeSelection *newts )
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return;

	DmeTime_t curtime = GetTime();

	DmeTime_t oldTimes[ TS_TIME_COUNT ];
	DmeTime_t newTimes[ TS_TIME_COUNT ];
	GetBoundedTimeSelectionTimes( curtime, oldts, oldTimes );
	GetBoundedTimeSelectionTimes( curtime, newts, newTimes );

	DmeTime_t cmt = ToCurrentMediaTime( curtime, false );
	DmeTime_t channelscliptime = shot->ToChildMediaTime( cmt, false );

	DmeTime_t leftShift = newTimes[ TS_LEFT_FALLOFF ] - oldTimes[ TS_LEFT_FALLOFF ];
	DmeTime_t rightShift = newTimes[ TS_RIGHT_FALLOFF ] - oldTimes[ TS_RIGHT_FALLOFF ];

	// If both fully infinite, then nothing to do here
	if ( leftShift == DMETIME_ZERO && rightShift == DMETIME_ZERO )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Make Room For Samples" );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), shot );

		DmeTime_t oldStartTime = clipStack.ToChildMediaTime( oldTimes[ TS_LEFT_FALLOFF ], false );
		DmeTime_t oldEndTime = clipStack.ToChildMediaTime( oldTimes[ TS_RIGHT_FALLOFF ], false );

		DmeTime_t newStartTime = clipStack.ToChildMediaTime( newTimes[ TS_LEFT_FALLOFF ], false );
		DmeTime_t newEndTime = clipStack.ToChildMediaTime( newTimes[ TS_RIGHT_FALLOFF ], false );

		DmeTime_t logLeftShift = clipStack.ToChildMediaDuration( leftShift );
		DmeTime_t logRightShift = clipStack.ToChildMediaDuration( rightShift );

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log || log->IsEmpty() )
				continue;

			CDmeLogLayer *pBaseLayer = log->GetLayer( 0 );
			if ( !pBaseLayer )
				continue;

			pBaseLayer->InsertKeyFromLayer( oldStartTime, pBaseLayer, oldStartTime );
			pBaseLayer->InsertKeyFromLayer( oldEndTime, pBaseLayer, oldEndTime );

			LogComponents_t nLogComponentFlags = plp->GetLogComponentFlagsForChannel( channel );
			bool bPreservePartialComponents = ( nLogComponentFlags != LOG_COMPONENTS_ALL );

			// If we are doing a partial component operation, mask out the values from the other components since we won't be removing them below
			if ( bPreservePartialComponents )
			{
				// We need to build a new layer which contains all of the samples at the old times for the masked off components and all of the samples time shifted for the new components, yeah!
				CDmeLogLayer *pNewBaseLayer = log->AddNewLayer();
				pNewBaseLayer->MakeRoomForSamplesMaskedSubcomponents( pBaseLayer, oldStartTime, oldEndTime, logLeftShift, logRightShift, nLogComponentFlags );
				// Remove the original base layer and destroy it
				log->RemoveLayer( 0 );
				g_pDataModel->DestroyElement( pBaseLayer->GetHandle() );
			}
			else
			{

				int keyCount = pBaseLayer->GetKeyCount();
				for ( int key = 0; key < keyCount; ++key )
				{
					DmeTime_t keyTime = pBaseLayer->GetKeyTime( key );
					DmeTime_t newKeyTime = keyTime;

					if ( keyTime <= oldStartTime )
					{
						newKeyTime += logLeftShift;
					}
					else if ( keyTime >= oldEndTime )
					{
						newKeyTime += logRightShift;
					}
					else
					{
						pBaseLayer->RemoveKey( key );
						--key; --keyCount;
						continue;
					}

					if ( newKeyTime != keyTime )
					{
						pBaseLayer->SetKeyTime( key, newKeyTime );
					}
				}
			}
		}
	}
}

void CMovieDoc::FilterSamples( int filterMode )
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	// We have to force this back to the current time since "previewing" can change the timestamp stored in CDmeChannels
	CUtlVector< DmElementHandle_t > dummy;
	SetClipRenderTime( GetCurrentMovie(), GetTime(), GetTime(), dummy, false );

	CDisableNotifyScopeGuard notify;
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Filter Samples" );

	DmeLog_TimeSelection_t	params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeChannelsClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), shot );

		DmeLog_TimeSelection_t logSpaceParams = params;
		clipStack.ToChildMediaTime( logSpaceParams.m_nTimes );

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log )
				continue;

			if ( log->IsEmpty() )
				continue;

			// Add the "write" layer
			log->AddNewLayer();

			// The "addnewlayer/flatten" undo operations will over the filtering
			{
				CDisableUndoScopeGuard sg;
				log->FilterUsingTimeSelection( random, logSpaceParams, filterMode, true, true );
			}

			log->FlattenLayers( logSpaceParams.m_flThreshold, CDmeLog::FLATTEN_NODISCONTINUITY_FIXUP );
		}
	}

	guard.Release();
	notify.Release();

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Filter Samples" );
}

int DmeTime_LessFunc( const DmeTime_t *pA, const DmeTime_t *pB )
{
	return pA->GetTenthsOfMS() - pB->GetTenthsOfMS();
}

void CMovieDoc::ResampleAtBookmarks()
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CDmeFilmClip *pMovie = GetCurrentMovie();
	if ( !pMovie )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	DmeLog_TimeSelection_t params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	CDmeBookmarkSet *pBookmarkSet = pShot->GetActiveBookmarkSet();
	if ( !pBookmarkSet )
		return;

	CDmaElementArray< CDmeBookmark > &bookmarks = pBookmarkSet->GetBookmarks();
	int nBookmarks = bookmarks.Count();
	CUtlVector< DmeTime_t > globalBookmarkTimes( 0, nBookmarks );
	CUtlVector< DmeTime_t > localBookmarkTimes( 0, nBookmarks );
	for ( int i = 0; i < nBookmarks; ++i )
	{
		CDmeBookmark *pBookmark = bookmarks[ i ];
		if ( !pBookmark )
			continue;

		DmeTime_t time = pBookmark->GetTime();
		time = pShot->FromChildMediaTime( time, false );
		time = pMovie->FromChildMediaTime( time, false );

		if ( time < params.m_nTimes[1] || time > params.m_nTimes[2] )
			continue;

		globalBookmarkTimes.AddToTail( time );
	}

	nBookmarks = globalBookmarkTimes.Count();
	if ( nBookmarks <= 0 )
		return;

	globalBookmarkTimes.Sort( DmeTime_LessFunc );
	localBookmarkTimes.AddMultipleToTail( nBookmarks );

	CDisableNotifyScopeGuard notify;
	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Resample At Bookmarks" );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeChannelsClip *channelsClip = plp->m_hOwner;
		if ( !channelsClip )
			continue;

		DmeClipStack_t clipStack;
		channelsClip->BuildClipStack( &clipStack, GetCurrentMovie(), pShot );
		for ( int bi = 0; bi < nBookmarks; ++bi )
		{
			localBookmarkTimes[ bi ] = clipStack.ToChildMediaTime( globalBookmarkTimes[ bi ], false );
		}

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log )
				continue;

			if ( log->IsEmpty() )
				continue;

			log->InsertKeyAtTime( localBookmarkTimes[ 0 ] );
			for ( int bi = 1; bi < nBookmarks; ++bi )
			{
				log->InsertKeyAtTime( localBookmarkTimes[ bi ] );
				log->RemoveKeys( localBookmarkTimes[ bi - 1 ] + DMETIME_MINDELTA, localBookmarkTimes[ bi ] - DMETIME_MINDELTA );
			}
		}
	}

	guard.Release();
	notify.Release();

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Resample At Bookmarks" );
}

CDmAttribute *CMovieDoc::GetSnapshotArray()
{
	CDmElement *settings = m_Session.GetSettings();
	if ( !settings )
		return NULL;

	CDmAttribute *pSnapshotArray = NULL;

	// Make sure we have a snapshot destination bucket
	if ( !settings->HasAttribute( "snapshot" ) )
	{
		pSnapshotArray = settings->AddAttributeElementArray< CDmeLogLayer >( "snapshot" );
		pSnapshotArray->AddFlag( FATTRIB_DONTSAVE );
	}
	else
	{
		pSnapshotArray = settings->GetAttribute( "snapshot", AT_ELEMENT_ARRAY );
	}
	return pSnapshotArray;
}

void CMovieDoc::ResimplifySamples()
{
	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	CAppUndoScopeGuard guard( NOTIFY_SETDIRTYFLAG, "Simplify Samples" );

	// Only used for getting the "threshold" setting
	DmeLog_TimeSelection_t	params;
	g_pMovieMaker->GetActiveTimeSelectionParams( params );

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log || log->IsEmpty() )
				continue;

			log->RemoveRedundantKeys( params.m_flThreshold, false );
		}
	}

	guard.Release();

	g_pMovieMaker->FirePreviewChangedListeners( PCL_RESAMPLE_LOGS, "Resimplify Samples" );
}

bool CMovieDoc::HasSnapshot()
{
	CDmrElementArray<> snapshotArray = GetSnapshotArray();
	return snapshotArray.IsValid() && ( snapshotArray.Count() > 0 );
}


void CMovieDoc::SnapshotSamples()
{
	// Snapshotting is not undoable
	CDisableUndoScopeGuard guard;

	CDmElement *settings = m_Session.GetSettings();
	if ( !settings )
		return;

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return;

	CDmeFilmClip *pShot = pController->GetAnimationSetClip();
	if ( !pShot )
		return;

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return;

	CDmrElementArray<> snapshotArray( GetSnapshotArray() );
	if ( !snapshotArray.IsValid() )
		return;

	// Wipe previous snapshot
	snapshotArray.RemoveAll();

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log || ( log->GetNumLayers() <= 0 ) )
				continue;

			CDmeLogLayer *pBaseLayer = log->GetLayer( 0 );
			if ( pBaseLayer == NULL )
				continue;

			// If the layer is empty, get the default attribute from the from element.
			CDmAttribute *pDefaultAttr = NULL;
			if ( pBaseLayer->GetKeyCount() <= 0 )
			{
				CDmElement* pElement = ch->GetFromElement();
				if ( pElement )
				{
					pDefaultAttr = pElement->GetAttribute( "defaultValue" );
				}

				if ( pDefaultAttr == NULL )
					continue;
			}

			// Create a new layer
			CDmeLogLayer *snapshotLayer = log->AddNewLayer();
			if ( !snapshotLayer )
			{
				Assert( snapshotLayer );
				continue;
			}

			log->RemoveLayerFromTail();

			if ( ( pBaseLayer->GetKeyCount() <= 0 ) && ( pDefaultAttr != NULL ) )
			{
				snapshotLayer->SetKey( DMETIME_ZERO, pDefaultAttr );
			}
			else
			{
				snapshotLayer->CopyLayer( pBaseLayer );
			}
			snapshotLayer->SetValue( "origLog", log->GetHandle() );
			snapshotArray.AddToTail( snapshotLayer );
		}
	}
}


KeyValues *CMovieDoc::FindLayerInPasteData( const CUtlVector< KeyValues * > &list, CDmeLog *log, CDmeChannel *ch )
{
	int c = list.Count();
	for ( int i = 0; i  < c; ++i )
	{
		CDisableUndoScopeGuard noundo;

		KeyValues *kv = list[ i ];
		Assert( kv );

		if ( Q_stricmp( kv->GetName(), "ControlLayers" ) )
			continue;

		LayerSelectionData_t *data = reinterpret_cast< LayerSelectionData_t * >( kv->GetPtr( "LayerData" ) );
		if ( !data )
			continue;

		CDmeChannel *check = data->m_hChannel;
		if ( !check )
			continue;

		CDmeLog *chLog = check->GetLog();
		if ( chLog == log )
			return kv;
	}

	// Fallback
	for ( int i = 0; i  < c; ++i )
	{
		CDisableUndoScopeGuard noundo;

		KeyValues *kv = list[ i ];
		Assert( kv );

		if ( Q_stricmp( kv->GetName(), "ControlLayers" ) )
			continue;

		LayerSelectionData_t *data = reinterpret_cast< LayerSelectionData_t * >( kv->GetPtr( "LayerData" ) );
		if ( !data )
			continue;

		CDmeChannel *check = data->m_hChannel;
		if ( !check )
			continue;

		CDmeLog *chLog = ch->GetLog();
		if ( chLog && !Q_stricmp( check->GetName(), ch->GetName() ) )
			return kv;
	}

	return NULL;
}

CDmeLogLayer *CMovieDoc::FindLayerInSnapshot( const CDmrElementArray<CDmElement>& snapshotArray, CDmeLog *origLog )
{
	if ( !snapshotArray.IsValid() )
		return NULL;

	int c = snapshotArray.Count();
	for ( int i = 0; i < c; ++i )
	{
		CDmeLogLayer *layer = CastElement< CDmeLogLayer >( snapshotArray[ i ] );
		if ( !layer )
			continue;

		CDmeLog *pLog = layer->GetValueElement< CDmeLog >( "origLog" );
		if ( !pLog )
		{
			Assert( 0 );
			continue;
		}

		if ( pLog == origLog )
			return layer;
	}

	return NULL;
}


bool CMovieDoc::GetMinAndMaxLogSampleTimesFromControls( bool bAlsoCompareCurrentShotStartAndEnd, DmeTime_t *pflMinTime, DmeTime_t *pflMaxTime )
{
	Assert( pflMinTime );
	Assert( pflMaxTime );

	if ( !pflMinTime || !pflMaxTime )
		return false;

	*pflMinTime = DMETIME_MAXTIME;
	*pflMaxTime = DMETIME_MINTIME;

	CAnimationSetControl *pController = g_pMovieMaker->GetAnimationSetController();
	if ( !pController )
		return false;

	CDmeFilmClip *shot = pController->GetAnimationSetClip();
	if ( !shot )
		return false;

	DmeTime_t curtime = GetTime();

	CUtlLinkedList< LogPreview_t* > &selectedControls = pController->GetSelectedControlList();
	if ( selectedControls.Count() <= 0 )
		return false;

	for ( int i = selectedControls.Head(); i != selectedControls.InvalidIndex(); i = selectedControls.Next( i ) )
	{
		LogPreview_t *plp = selectedControls[ i ];

		CDmeClip *channelsClip = plp->m_hOwner.Get();
		if ( !channelsClip )
			continue;

		DmeTime_t cmt = ToCurrentMediaTime( curtime, false );
		DmeTime_t channelscliptime = shot->ToChildMediaTime( cmt, false );
		DmeTime_t logtime = channelsClip->ToChildMediaTime( channelscliptime, false );

		DmeTime_t tLogToGlobal = curtime - logtime;

		if ( bAlsoCompareCurrentShotStartAndEnd )
		{
			// Factor in shot time, it's already in global time frame
			DmeTime_t shotStart = shot->GetTimeFrame()->GetStartTime();
			DmeTime_t shotEnd = shotStart + shot->GetTimeFrame()->GetDuration();

			if ( shotStart < *pflMinTime )
			{
				*pflMinTime = shotStart;
			}
			if ( shotEnd > *pflMaxTime )
			{
				*pflMaxTime = shotEnd;
			}
		}

		for ( int channel = 0; channel < LOG_PREVIEW_MAX_CHANNEL_COUNT; ++channel )
		{
			CDmeChannel *ch = plp->GetSelectedChannel( channel );
			if ( !ch )
				continue;

			CDmeLog *log = ch->GetLog();
			if ( !log )
				continue;

			int numLayers = log->GetNumLayers();
			for ( int layer = 0; layer < numLayers; ++layer )
			{
				CDmeLogLayer *pLayer = log->GetLayer( layer );
				if ( !pLayer )
					continue;

				int numKeys = pLayer->GetKeyCount();
				if ( numKeys == 0 )
					continue;

				int firstKey = 0;
				int lastKey = numKeys - 1;

				// Convert to global time
				DmeTime_t firstKeyTime = pLayer->GetKeyTime( firstKey ) + tLogToGlobal;
				DmeTime_t lastKeyTime = pLayer->GetKeyTime( lastKey ) + tLogToGlobal;

				if ( firstKeyTime < *pflMinTime )
				{
					*pflMinTime = firstKeyTime;
				}
				if ( lastKeyTime > *pflMaxTime )
				{
					*pflMaxTime = lastKeyTime;
				}
			}
		}
	}

	if ( DMETIME_MAXTIME == *pflMinTime ||
		DMETIME_MINTIME == *pflMaxTime )
	{
		return false;
	}
	return true;
}

//-----------------------------------------------------------------------------
// Sets up puppet visibility
//-----------------------------------------------------------------------------
void CMovieDoc::OnAnimationSetFilmClipChanged( CDmeFilmClip *pFilmClip )
{
	for ( int i = m_puppets.FirstInorder(); i != m_puppets.InvalidIndex(); i = m_puppets.NextInorder( i ) )
	{
		CDmePuppet *pPuppet = m_puppets.Element( i );
		Assert( pPuppet );
		if ( !pPuppet )
			continue;

		pPuppet->SetBeingManipulated( false );
	}

	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
		if ( !pGameModel )
			continue;

		CDmePuppet *pPuppet = FindPuppetFromGameModel( pGameModel );
		if ( pPuppet )
		{
			pPuppet->SetBeingManipulated( true );
		}
	}
}



bool CMovieDoc::IsOrtho() const
{
	const CDmeCamera *pWork = GetWorkCamera();
	if ( pWork && pWork->m_bOrtho )
		return true;
	return false;
}

CDmeTransform *CMovieDoc::GetOrthoTransform()
{
	return m_OrthoTransform;
}

void CMovieDoc::CreateOrthoPickingRay( float x, float y, int w, int h, Vector &org, Vector &fwd )
{
	CDmeCamera *pWork = GetWorkCamera();
	Assert( pWork );
	Assert( pWork->m_bOrtho );

	// Compute ortho extents
	CViewSetup view;
	view.x = 0;
	view.y = 0;
	g_pMovieMaker->GetPreviewSize( &view.width, &view.height );

	OrthoOverrideView( view, true );

	// Get view direction and up, right vectors
	Vector up, right;
	AngleVectors( pWork->GetOrthoAbsAngles(), &fwd, &right, &up );

	// Compute 0->1 deflection on x and y axes
	float midx, midy;

	midx = (float)(w - 1) * 0.5f;
	midy = (float)(h - 1) * 0.5f;

	float dx = ((float)x - midx) / midx;
	float dy = ((float)y - midy) / midy;

	// Invert Y offset
	dy = -dy;

	// Now scale deflection by half of the viewport size in world units
	dx *= ( view.m_OrthoRight - view.m_OrthoLeft ) * 0.5f;
	dy *= ( view.m_OrthoBottom - view.m_OrthoTop ) * 0.5f;

	// Now apply the x and y deflections to the origin
	org = pWork->GetOrthoAbsOrigin();
	for ( int i = 0; i < 3; ++i )
	{
		org[ i ] += ( dx * right[ i ] + dy * up[ i ] );
	}
}

char const *AxisToString( EOrthoAxes axis )
{
	switch ( axis )
	{
	default:
		break;
	case AXIS_X:
		return "X";
	case AXIS_Y:
		return "Y";
	case AXIS_Z:
		return "Z";
	case AXIS_X_NEG:
		return "-X";
	case AXIS_Y_NEG:
		return "-Y";
	case AXIS_Z_NEG:
		return "-Z";
	}

	return "?";
}

void CMovieDoc::SetOrthoCamera()
{
	CDmeCamera *pWork = GetWorkCamera();
	if ( !pWork )
		return;

	bool bWasActive = pWork->m_bOrtho;

	pWork->m_bOrtho = true;
	UpdateWorkCameraHierarchy();

	if ( !bWasActive )
	{
		// Set up the scale and try and pan image, too
		SetupInitialOrtho( pWork );
		// Entering ortho switches us into work camera
		if ( !m_bWorkCameraActive )
		{
			SetWorkCameraActive( true );
		}
	}

	UpdateOrthoTransform();
}

void CMovieDoc::UpdateOrthoTransform()
{
	CDmeCamera *pWork = GetWorkCamera();
	if ( !pWork )
		return;
	pWork->OrthoUpdate();

	const matrix3x4_t &orthoM = pWork->GetOrthoTransform();
	if ( !m_OrthoTransform )
	{
		m_OrthoTransform = CreateElement< CDmeTransform >( "ortho", DMFILEID_INVALID );
		Assert( m_OrthoTransform.Get() );
	}
	m_OrthoTransform->SetTransform( orthoM );
}

static ConVar sfm_track_cameradist( "sfm_track_cameradist", "0", 0 );

void CMovieDoc::OrthoOverrideView( CViewSetup &view, bool bExactFOV )
{
	CDmeCamera *pWork = GetWorkCamera();
	if ( !pWork )
		return;

	view.m_bOrtho = true;

	if ( sfm_track_cameradist.GetBool() )
	{
		CAnimationSetControl *asc = g_pMovieMaker->GetAnimationSetController();
		if ( asc )
		{
			CAnimSetGroupAnimSetTraversal traversal( asc->GetAnimationSetClip() );
			CDmeAnimationSet *pAnimSet = traversal.Next();
			CDmeGameModel *pGameModel = pAnimSet ? pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" ) : NULL;
			CDmePuppet *pPuppet = pGameModel ? FindPuppetFromGameModel( pGameModel ) : NULL;
			if ( pPuppet )
			{
				Vector modelOrg = pPuppet->GetRenderOrigin();
				Vector camOrigin = pWork->GetOrthoAbsOrigin();

				Vector delta = modelOrg - camOrigin;
				float len = delta.Length();

				static float prevLen = -1.0f;

				if ( len != prevLen )
				{
					prevLen = len;
					Msg( "camera is %f units from object\n", len );
				}
			}
		}
	}

	view.m_bOrtho = true;
	view.origin = pWork->GetOrthoAbsOrigin();
	view.angles = pWork->GetOrthoAbsAngles();

	view.fov = 90;
	view.fovViewmodel = 75;

	int nGuardBandWidth, nGuardBandHeight;
	g_pMovieMaker->GetGuardbandSize( &nGuardBandWidth, &nGuardBandHeight );

	int nLayoffWidth, nLayoffHeight;
	g_pMovieMaker->GetLayoffSize( &nLayoffWidth, &nLayoffHeight );

	nGuardBandWidth *= 2;
	nGuardBandHeight *= 2;

	float w = view.width;
	float h = view.height;

	if ( bExactFOV )
	{
		// The layoff target has been shrunk by this ratio to fit the viewport, 
		//  so we need to account for this in setting up the picking matrix, too
		float wRatio = (float) nLayoffWidth / ( float )( nLayoffWidth + nGuardBandWidth );
		float hRatio = (float) nLayoffHeight / ( float )( nLayoffHeight + nGuardBandHeight );

		w *= wRatio;
		h *= hRatio;
	}

	w *= ( pWork->m_flScale[ pWork->m_nAxis ] * 0.5f );
	h *= ( pWork->m_flScale[ pWork->m_nAxis ] * 0.5f );

	view.m_OrthoLeft   = -w;
	view.m_OrthoTop    = -h;
	view.m_OrthoRight  = w;
	view.m_OrthoBottom = h;
}

bool CMovieDoc::TraceGameModel( CDmeGameModel *pGameModel, const Vector &start, const Vector &end, struct IFMTraceResult_t &result )
{
	result.Clear();

	CDmePuppet *puppet = FindPuppetFromGameModel( pGameModel );
	if ( !puppet )
		return false;

	return puppet->Trace( start, end, result );
}

bool CMovieDoc::TraceAnimationSetPuppet( const Vector &start, const Vector &end, struct IFMTraceResult_t &result )
{
	result.Clear();

	IFMTraceResult_t closest;

	// Need to get the bbox of the selected model, too
	CAnimationSetControl *asc = g_pMovieMaker->GetAnimationSetController();
	if ( !asc )
		return false;

	CDmeFilmClip *pFilmClip = asc->GetAnimationSetClip();
	if ( !pFilmClip )
		return false;

	CAnimSetGroupAnimSetTraversal traversal( pFilmClip );
	while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
	{
		CDmeDag *gameModel = pAnimSet->GetValueElement< CDmeDag >( "gameModel" );
		if ( !gameModel )
			continue;

		CDmePuppet *puppet = FindPuppetFromGameModel( gameModel );
		if ( !puppet )
			continue;

		if ( puppet->Trace( start, end, result ) && result.m_flFraction < closest.m_flFraction )
		{
			closest = result;
			closest.m_hModel = gameModel->GetHandle();
			closest.m_pPuppet = puppet;
		}
	}

	result = closest;
	return result.m_flFraction < 1.0f;
}


bool CMovieDoc::TraceScenePuppet( const Vector &start, const Vector &end, struct IFMTraceResult_t &result, CUtlVector< CDmeDag *> *pSelectionList /*=NULL*/, CUtlVector< CDmeDag * > *pSkipList /*=NULL*/ )
{
	result.Clear();

	IFMTraceResult_t closest;

	for ( int i = m_puppets.FirstInorder(); i != m_puppets.InvalidIndex(); i = m_puppets.NextInorder( i ) )
	{
		CDmePuppet *pPuppet = m_puppets.Element( i );

		if ( pPuppet )
		{
			CDmeDag *pModel = pPuppet->GetDmeModel();
			if ( pModel )
			{
				// If an selection list is provided, skip the puppet 
				// if its model is not found in the selection list.
				if ( pSelectionList )
				{
					if ( pSelectionList->Find( pModel ) == pSelectionList->InvalidIndex() )
						continue;
				}

				if ( pSkipList )
				{
					if ( pSkipList->Find( pModel ) != pSkipList->InvalidIndex() )
						continue;
				}

				if ( pPuppet->Trace( start, end, result ) && result.m_flFraction < closest.m_flFraction )
				{
					closest = result;
					closest.m_hModel = pModel->GetHandle();
					closest.m_pPuppet = pPuppet;
				}
			}
		}
	}

	result = closest;
	return result.m_flFraction < 1.0f;
}


bool CMovieDoc::GetPuppetBBox( Vector &minv, Vector &maxv )
{
	minv.Init( FLT_MAX, FLT_MAX, FLT_MAX );
	maxv.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );

	bool bFound = false;
	CAnimationSetControl *asc = g_pMovieMaker->GetAnimationSetController();
	if ( asc )
	{
		CAnimSetGroupAnimSetTraversal traversal( asc->GetAnimationSetClip() );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
			if ( !pGameModel )
				continue;

			CDmePuppet *pPuppet = FindPuppetFromGameModel( pGameModel );
			if ( !pPuppet )
				continue;

			bFound = true;

			Vector mins, maxs;
			pPuppet->GetRenderBounds( mins, maxs );
			Vector modelOrg = pPuppet->GetRenderOrigin();

			// Put bounds into abs space
			mins += modelOrg;
			maxs += modelOrg;

			VectorMin( mins, minv, minv );
			VectorMax( maxs, maxv, maxv );
		}
	}
	return bFound;
}

void CMovieDoc::SetupInitialOrtho( CDmeCamera *pOrtho )
{
	pOrtho->m_bOrtho = true;
	UpdateWorkCameraHierarchy();

	for ( int i = 0; i < AXIS_COUNT; ++i )
	{
		pOrtho->m_flScale[ i ] = 1.0f;
	}
	pOrtho->m_bWasBehindFrustum = true;

	Vector mins, maxs;
	if ( !GetPuppetBBox( mins, maxs ) )
		return;

	Vector modelOrg = 0.5f * ( mins + maxs );

	// Take distance to current CDmePuppet and the bbox and compute ortho scale which will provide the approx same screen space coverage
	int w, h;
	g_pMovieMaker->GetPreviewSize( &w, &h );


	// Get the view matrix of the perspective camera in order to get the right and up vectors, these vectors will be 
	// used to determine which components of puppet bounding box will be factored into the extents calculation. This is
	// necessary because it is possible for the box to be much larger along one axis, but if that axis is parallel to 
	// to the camera's view direction it does not effect how much space the box takes up on screen.
	VMatrix viewMatrix;
	pOrtho->GetViewMatrix( viewMatrix );
	Vector up = viewMatrix.GetUp();
	Vector right = -viewMatrix.GetLeft();

	Vector boxExtents;
	boxExtents.x = maxs.x - mins.x;
	boxExtents.y = maxs.y - mins.y;
	boxExtents.z = maxs.z - mins.z;
	float flMaxExtent = MAX(fabs(right.Dot(boxExtents)), fabs(up.Dot(boxExtents)));


	// Find min/max extents
	int minx = INT_MAX;
	int maxx = INT_MIN;
	int miny = INT_MAX;
	int maxy = INT_MIN;

	float verts[] =
	{
		mins.x, mins.y, mins.z, mins.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, mins.y, maxs.z,
		maxs.x, maxs.y, mins.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, mins.x, maxs.y, mins.z,
		mins.x, mins.y, maxs.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, maxs.y, mins.z,
		maxs.x, mins.y, maxs.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, maxs.x, mins.y, mins.z,
		mins.x, mins.y, maxs.z, maxs.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, maxs.x, maxs.y, mins.z,
		mins.x, maxs.y, maxs.z, maxs.x, maxs.y, maxs.z,
	};

	const VMatrix &worldToScreen = g_pMovieMaker->GetCachedWorldToScreenMatrix();

	bool bBehind = false;
	for ( int i = 0; i < ARRAYSIZE( verts ); i += 3 )
	{
		int checkx, checky;
		float *v = verts + i;

		Vector vec( *v, *(v + 1), *(v + 2 ) );
		if ( ScreenTransformToPanelFromMatrix( worldToScreen, vec, w, h, checkx, checky ) )
		{
			bBehind = true;
		}

		if ( checkx < minx )
		{
			minx = checkx;
		}
		if ( checkx > maxx )
		{
			maxx = checkx;
		}

		if ( checky < miny )
		{
			miny = checky;
		}
		if ( checky > maxy )
		{
			maxy = checky;
		}
	}

	if ( bBehind )
		return;

	int nPixelExtents = MAX(maxx - minx, maxy - miny);
	if ( nPixelExtents <= 0 )
		return;

	for ( int i = 0; i < AXIS_COUNT; ++i )
	{
		pOrtho->m_flScale[ i ] = flMaxExtent / (float)nPixelExtents;
	}
	pOrtho->m_flDistance = flMaxExtent * 0.5f * 1.41421f + 16.0f;
	pOrtho->m_bWasBehindFrustum = false;

	// Could also bias the initial origin based on the center of the pixel extents
	int centerx, centery;
	if ( !ScreenTransformToPanelFromMatrix( worldToScreen, modelOrg, w, h, centerx, centery ) )
	{
		// If not behind, then try and offset ortho view
		int xoffset = centerx - ( w / 2 );
		int yoffset = centery - ( h / 2 );

		float flXOffset = (float)xoffset * pOrtho->m_flScale[ AXIS_X ];
		float flYOffset = (float)yoffset * pOrtho->m_flScale[ AXIS_X ];

		int nSaveAxis = pOrtho->m_nAxis;
		for ( int axis = 0; axis < AXIS_COUNT; ++axis )
		{
			Vector up, right;
			pOrtho->m_nAxis = axis;
			pOrtho->OrthoUpdate();
			AngleVectors( pOrtho->GetOrthoAbsAngles(), NULL, &right, &up );

			Vector org = modelOrg;
			Assert( org.IsValid() );

			for ( int i = 0; i < 3; ++i )
			{
				org[ i ] += ( -flXOffset * right[ i ] + flYOffset * up[ i ] );
			}

			Assert( org.IsValid() );
			pOrtho->m_vecLookAt[ axis ] = org;
		}
		pOrtho->m_nAxis = nSaveAxis;
	}

	pOrtho->OrthoUpdate();
}

static bool ComputeScreenSpaceExtents( const VMatrix &worldToScreen, const Vector &mins, const Vector &maxs, int w, int h, int &xmin, int &xmax, int &ymin, int &ymax )
{
	xmin = INT_MAX;
	xmax = INT_MIN;
	ymin = INT_MAX;
	ymax = INT_MIN;

	float verts[] =
	{
		mins.x, mins.y, mins.z, mins.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, mins.y, maxs.z,
		maxs.x, maxs.y, mins.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, mins.x, maxs.y, mins.z,
		mins.x, mins.y, maxs.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, maxs.y, mins.z,
		maxs.x, mins.y, maxs.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, maxs.x, mins.y, mins.z,
		mins.x, mins.y, maxs.z, maxs.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, maxs.x, maxs.y, mins.z,
		mins.x, maxs.y, maxs.z, maxs.x, maxs.y, maxs.z,
	};

	bool bBehind = false;
	for ( int i = 0; i < ARRAYSIZE( verts ); i += 3 )
	{
		int checkx, checky;
		float *v = verts + i;

		Vector vec( *v, *(v + 1), *(v + 2 ) );
		if ( ScreenTransformToPanelFromMatrix( worldToScreen, vec, w, h, checkx, checky ) )
		{
			bBehind = true;
		}

		if ( checkx < xmin )
		{
			xmin = checkx;
		}
		if ( checkx > xmax )
		{
			xmax = checkx;
		}

		if ( checky < ymin )
		{
			ymin = checky;
		}
		if ( checky > ymax )
		{
			ymax = checky;
		}

	}

	return bBehind;
}

static int SignScale( int delta )
{
	if ( delta > 0 )
		return 1;
	if ( delta < 0 )
		return -1;
	return 0;
}

void CMovieDoc::ClearOrthoCamera()
{
	CDmeCamera *pWork = GetWorkCamera();
	if ( !pWork )
		return;

	if ( pWork->m_bOrtho )
	{
		// Msg( "Clearing ortho\n" );
		pWork->m_bOrtho = false;
		UpdateWorkCameraHierarchy();
		// Reset scale
		for ( int i = 0 ; i < AXIS_COUNT; ++i )
		{
			pWork->m_flScale[ i ] = 1.0f;
		}

		if ( m_bWorkCameraActive )
		{

			Vector mins, maxs;
			if ( GetPuppetBBox( mins, maxs ) )
			{
				Vector modelOrg = 0.5f * ( mins + maxs );

				int w, h;
				g_pMovieMaker->GetPreviewSize( &w, &h );
				// figure out the angular deflection required to have the center remain where it is
				int halfw = w / 2;
				int halfh = h / 2;

				// This is based on the orthographic view
				const VMatrix &worldToScreen = g_pMovieMaker->GetCachedWorldToScreenMatrix();

				float fovX = pWork->GetFOVx();

				float zNear = pWork->GetNearZ();
				float zFar = pWork->GetFarZ();

				float flAspectRatio = (float)w / (float)h;

				VMatrix projection;
				MatrixBuildPerspectiveX( projection, fovX, flAspectRatio, zNear, zFar );

				int minx, maxx, miny, maxy;
				if ( !ComputeScreenSpaceExtents( worldToScreen, mins, maxs, w, h, minx, maxx, miny, maxy ) )
				{
					VMatrix invProj;
					MatrixInverseGeneral( projection, invProj );

					// Build test points
					float f0 = (float)( minx - halfw ) / (float)halfw;
					float f1 = (float)( maxx - halfw ) / (float)halfw;
					float f2 = (float)( miny - halfh ) / (float)halfh;
					float f3 = (float)( maxy - halfh ) / (float)halfh;

					// Do this at near plane
					Vector tp0( f0, 0.0f, 0.0f );
					Vector tp1( f1, 0.0f, 0.0f );
					Vector tp2( 0.0f, f2, 0.0f );
					Vector tp3( 0.0f, f3, 0.0f );

					// Transform the two points by the screen to world matrix

					Vector extents[ 4 ];
					invProj.V3Mul( tp0, extents[ 0 ] ); // left edge
					invProj.V3Mul( tp1, extents[ 1 ] ); // right edge
					invProj.V3Mul( tp2, extents[ 2 ] ); // bottom edge
					invProj.V3Mul( tp3, extents[ 3 ] ); // top edge

					Vector vDistanceX = extents[ 1 ] - extents[ 0 ];
					Vector vDistanceY = extents[ 2 ] - extents[ 3 ];
					float distx = vDistanceX.Length();
					float disty = vDistanceY.Length();
					float dist = MAX(distx, disty);
	
					Vector cameraOrg = pWork->GetOrthoAbsOrigin();
					QAngle cameraAngles = pWork->GetOrthoAbsAngles();

					Vector fwd, up, right;
					AngleVectors( cameraAngles, &fwd, &right, &up );

					// Use the up and right vectors of the ortho camera to determine which axises of the bounding
					// box should be considered when calculating area of the bounding box on screen.
					Vector boxExtents;
					boxExtents.x = maxs.x - mins.x;
					boxExtents.y = maxs.y - mins.y;
					boxExtents.z = maxs.z - mins.z;
					float flMaxExtent = MAX(fabs(right.Dot(boxExtents)), fabs(up.Dot(boxExtents)));
					

					// Now fix up the distance to get the proper projected distance
					float flDistance = 0.0f;
					if ( dist > 0.001f )
					{
						flDistance = zNear * flMaxExtent / ( dist * sqrt( 2.0f ) );
					}

					cameraOrg = cameraOrg - fwd * flDistance;

					CDisableUndoScopeGuard guard;

					matrix3x4_t mat;
					AngleMatrix( cameraAngles, cameraOrg, mat );
					pWork->GetTransform()->SetTransform( mat );

					// Now figure out where the center of the objects is
					int centerx, centery;
					if ( !ScreenTransformToPanelFromMatrix( worldToScreen, modelOrg, w, h, centerx, centery ) )
					{
						int prevAngDeltaX = INT_MAX;
						int prevAngDeltaY = INT_MAX;

						// HACK HACK:  So I think we can still "solve" for a suitable angle, but this just does an iterative search until we start diverging rather than converging from a good angle.
						// Probably we'll want to revisit this at some point.
						while ( true )
						{
							CViewSetup vs;
							SetupSampleView( pWork, 0, 0, w, h, -1, vs, false, false, false );

							// Build this transform
							VMatrix wToS;
							enginetools->GetWorldToScreenMatrixForView( vs, &wToS );

							// Now transform the modelOrg based on the current txform
							int modelx, modely;
							if ( !ScreenTransformToPanelFromMatrix( wToS, modelOrg, w, h, modelx, modely ) )
							{
								int dx = modelx - centerx;
								int dy = modely - centery;

								// Compute magnitude of error on each axis
								int absdx = abs( dx );
								int absdy = abs( dy );

								// Diverging on both axes
								if ( absdx >= prevAngDeltaX && absdy >= prevAngDeltaY )
									 break;

								// Perfect
								if ( modelx == centerx && modely == centery )
									 break;

								float degStep = 0.1f;

								float flAngleYaw = 0.0f;
								// If not diverging on one axis
								if ( absdx <= prevAngDeltaX )
								{
									flAngleYaw = SignScale( dx ) * degStep;
								}

								float flAnglePitch = 0.0f;
								if ( absdy <= prevAngDeltaY )
								{
									flAnglePitch = SignScale( dy ) * degStep;
								}

								QAngle deflection( flAnglePitch, -flAngleYaw, 0.0f );

								Vector camDir;
								QAngle originalAngles = cameraAngles;
								AngleVectors( cameraAngles, &camDir );
								Vector outdir;
								VectorRotate( camDir, deflection, outdir );
								VectorAngles( outdir, cameraAngles );

								// Detect and fix the case where the camera is looking directly down and gets flipped...
								if ( cameraAngles.y >= ( originalAngles.y + 179.8f ) && ( cameraAngles.y < 359.0f ) )
								{
									QAngle deflection( 0.0f, 180.0f, 0.0f );
									camDir = outdir;
									VectorRotate( camDir, deflection, outdir );
									VectorAngles( outdir, cameraAngles );
								}
								
								// Msg( "Testing %f %f %f [dx %d dy %d]\n", VectorExpand( cameraAngles ), dx, dy );

								AngleMatrix( cameraAngles, cameraOrg, mat );
								pWork->GetTransform()->SetTransform( mat );

								if ( absdx < prevAngDeltaX )
								{
									prevAngDeltaX = absdx;
								}
								if ( absdy < prevAngDeltaY )
								{
									prevAngDeltaY = absdy;
								}
							}
							else
							{
								break;
							}
						}
					}
				}
			}
		}
	}
}

void CMovieDoc::LatchWorkCamera()
{
	if ( !m_bWorkCameraActive )
		return;

	CDmeCamera *pWorkCamera = m_hWorkCamera;
	if ( !pWorkCamera )
		return;

	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	if ( !pShot )
		return;

	CUndoScopeGuard guard( "Latch Camera" );
	pShot->LatchWorkCamera( pWorkCamera );
	if ( pWorkCamera->m_bOrtho )
	{
		SetWorkCameraActive( true );
	}
}

void CMovieDoc::OnPreviousWorkCamera()
{
	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	if ( !pShot )
		return;

	pShot->PreviousWorkCamera();
	JumpToWorkCamera( pShot );
}

void CMovieDoc::OnNextWorkCamera()
{
	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	if ( !pShot )
		return;

	pShot->NextWorkCamera();
	JumpToWorkCamera( pShot );
}

void CMovieDoc::JumpToWorkCamera( CDmeFilmClip *pShot )
{
	CDmeCamera *entry = pShot->GetCurrentCameraStackEntry();
	if ( !entry )
		return;

	CDmeCamera *pWorkCamera = m_hWorkCamera;
	if ( !pWorkCamera )
		return;

	SetWorkCameraActive( true );

	CUndoScopeGuard guard( "Change Camera" );

	entry->ToCamera( pWorkCamera );
}

void CMovieDoc::UpdateWorkCamera()
{
	if ( !m_bWorkCameraActive )
		return;

	CDmeCamera *pWorkCamera = m_hWorkCamera;
	if ( !pWorkCamera )
		return;

	CDmeFilmClip *pShot = g_pMovieMaker->GetAnimationSetController()->GetAnimationSetClip();
	if ( !pShot )
		return;

	CUndoScopeGuard guard( "Update Camera" );
	pShot->UpdateWorkCamera( pWorkCamera );
	if ( pWorkCamera->m_bOrtho )
	{
		SetWorkCameraActive( true );
	}
}

bool CMovieDoc::GetCameraTransform( matrix3x4_t &matAbsTransform )
{
	const CDmeDag *pCam = GetCurrentCameraOrLight();
	if ( !pCam )
		return false;

	if ( IsOrtho() )
	{
		CDmeTransform *ortho = GetOrthoTransform();
		ortho->GetTransform( matAbsTransform );
		return true;
	}

	pCam->GetAbsTransform( matAbsTransform );
	return true;
}


void CMovieDoc::OnElementCreated( CDmElement *pElement )
{
	// if we don't have a video cache controller, we can't make a remote material, so just
	// leave it alone then.  
	if ( pElement == NULL || g_pVideoCacheCtrl == NULL )
		return;

	CDmeFilmClip* pClip = CastElement< CDmeFilmClip >( pElement );
	if ( pClip == NULL )
		return;
	
	CRemoteVideoMaterial* pNewRemoteMaterial = new CRemoteVideoMaterial( g_pVideoCacheCtrl );
	pClip->AssignRemoteVideoMaterial( pNewRemoteMaterial );
}

/*
void CMovieDoc::ReloadSharedPresets()
{
	CDmElement *pSharedPresetGroupSettings = GetSharedPresetGroupSettings();
	if ( !pSharedPresetGroupSettings )
		return;

	CDmeFilmClip *pSession = GetCurrentMovie();
	if ( !pSession )
		return;

	CDmeTrack *pFilmTrack = pSession->GetFilmTrack();
	if ( !pFilmTrack )
		return;

	CUtlRBTree< CUtlSymbolLarge > filenameBases( 0, 100 );

	int nShots = pFilmTrack->GetClipCount();
	for ( int si = 0; si < nShots; ++si )
	{
		CDmeFilmClip *pShot = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( si ) );
		if ( !pShot )
			continue;

		CAnimSetGroupAnimSetTraversal traversal( pShot );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
			if ( !pGameModel )
				continue;

			const char *pModelName = pGameModel->GetModelName();

			char filenameBase[ MAX_PATH ];
			CDmePresetGroupInfo::FilenameBaseForModelName( pModelName, filenameBase, sizeof( filenameBase ) );

			CUtlSymbolLarge symFilenameBase = g_pDataModel->GetSymbol( filenameBase );
			filenameBases.InsertIfNotFound( symFilenameBase );
		}
	}

	CDmrElementArray< CDmePresetGroupInfo > sharedPresetGroupInfos( pSharedPresetGroupSettings, "presetGroupInfos" );
	sharedPresetGroupInfos.RemoveAll();

	for ( unsigned short idx = filenameBases.FirstInorder(); idx != filenameBases.InvalidIndex(); idx = filenameBases.NextInorder( idx ) )
	{
		CUtlSymbolLarge symFilenameBase = filenameBases[ idx ];
		/ *CDmePresetGroupInfo *pPresetGroupInfo =* /
		CDmePresetGroupInfo::FindOrCreatePresetGroupInfo( symFilenameBase.String(), sharedPresetGroupInfos );
	}

	for ( int si = 0; si < nShots; ++si )
	{
		CDmeFilmClip *pShot = CastElement< CDmeFilmClip >( pFilmTrack->GetClip( si ) );
		if ( !pShot )
			continue;

		CAnimSetGroupAnimSetTraversal traversal( pShot );
		while ( CDmeAnimationSet *pAnimSet = traversal.Next() )
		{
			CDmeGameModel *pGameModel = pAnimSet->GetValueElement< CDmeGameModel >( "gameModel" );
			if ( !pGameModel )
				continue;

			const char *pModelName = pGameModel->GetModelName();

			char filenameBase[ MAX_PATH ];
			CDmePresetGroupInfo::FilenameBaseForModelName( pModelName, filenameBase, sizeof( filenameBase ) );

			CUtlSymbolLarge symFilenameBase = g_pDataModel->GetSymbol( filenameBase );
			CDmePresetGroupInfo *pPresetGroupInfo = CDmePresetGroupInfo::FindPresetGroupInfo( symFilenameBase.String(), sharedPresetGroupInfos );
			if ( !pPresetGroupInfo )
				continue;

			// TODO - replace any matching preset groups in this animationset with the presetgroupinfo's versions
		}
	}
}
*/
