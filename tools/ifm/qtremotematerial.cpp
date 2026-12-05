//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"		// must be before class header file

#include "filesystem.h"
#include "tier1/strtools.h"
#include "tier1/utllinkedlist.h"
#include "tier1/keyvalues.h"
#include "vtf/vtf.h"
#include "pixelwriter.h"
#include "tier3/tier3.h"
#include "qtremotematerial.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


// useful Macros
#define ZeroVar( var )  V_memset( &var, 0, sizeof( var) )

#ifdef DBGFLAG_ASSERT
	#define AssertExit( _exp )		Assert( _exp )
	#define AssertExitF( _exp )		Assert( _exp )
#else
	#define AssertExit( _exp )		if ( !( _exp ) ) return;
	#define AssertExitF( _exp )		if ( !( _exp ) ) return false;
#endif

#define AssertPtr( _ptr )		Assert( _ptr != NULL )

#define SAFE_DELETE( var )			if ( var != NULL ) { delete var; var = NULL; }
#define SAFE_DELETE_ARRAY( var )	if ( var != NULL ) { delete[] var; var = NULL; }
#define SAFE_RELEASE( var )			if ( var != NULL ) { var->Release(); var = NULL; }

// debugging control

#define DEBUG_REMOTE_TIMES	1

//-----------------------------------------------------------------------------
// CRemoteVideoMaterial - constructor
//-----------------------------------------------------------------------------
CRemoteVideoMaterial::CRemoteVideoMaterial( CIFMVideoCacheController *videoController ) :
	m_pVideoCacheController( videoController ),
	m_VideoFileName( NULL )
{
	Assert( videoController != NULL );
	Reset();
}


//-----------------------------------------------------------------------------
// CRemoteVideoMaterial - destructor
//-----------------------------------------------------------------------------
CRemoteVideoMaterial::~CRemoteVideoMaterial()
{
	Reset();
}


//-----------------------------------------------------------------------------
// Release() - For destroying ourselves via the IRemoteVideo Interface
//-----------------------------------------------------------------------------
void CRemoteVideoMaterial::Release()
{
	// invoke the destructor
	this->~CRemoteVideoMaterial();
}

//-----------------------------------------------------------------------------
// Reset()
//-----------------------------------------------------------------------------
void CRemoteVideoMaterial::Reset()
{
	SetFileName( NULL );
	m_bCachedVideoConnected = false;
	m_bVideoCacheHandle = INVALID_VIDEO_HANDLE;

	m_VideoDuration = VIDEO_TIME_UNINITALIZED;
	m_VideoFPS = VIDEO_TIME_UNINITALIZED;
	m_CurrentVideoFrameTime = VIDEO_TIME_UNINITALIZED;
}


void CRemoteVideoMaterial::SetFileName( const char *theFileName )
{
	// destroy existing filename
	SAFE_DELETE( m_VideoFileName );
	
	// allocate & copy new filename if one is supplied
	if ( theFileName != NULL )
	{
		int theLen = V_strlen( theFileName );
		if ( theLen > 0 )
		{
			m_VideoFileName = (char*) malloc( theLen+1 );
			V_strncpy( m_VideoFileName, theFileName, theLen+1 );
		}
	}
}


//-----------------------------------------------------------------------------
// IsRemoteVideoAvailable() - checks to see if connecting to a remote video
//   can be successful
//-----------------------------------------------------------------------------
bool CRemoteVideoMaterial::IsRemoteVideoAvailable()
{
	return ( m_pVideoCacheController == NULL ) ? false : m_pVideoCacheController->IsVideoCacheConnected();
}


//-----------------------------------------------------------------------------
// ConnectToRemoteVideo() - does the work of connecting us up to a remotely
//   stored video source
//-----------------------------------------------------------------------------
bool CRemoteVideoMaterial::ConnectToRemoteVideo( const char* videoFileName )
{
	
	// do we have a valid controller and video file?
	if ( m_pVideoCacheController == NULL || videoFileName == NULL || V_strlen( videoFileName ) < 1 )
	{
		Assert( false );
		// Nope... Make sure we are reset
		if ( m_bCachedVideoConnected )
		{
			DisconnectFromRemoteVideo();
		}
		return false;
	}

	// are we receiving a request that is a duplicate of our current connection?
	// if so, just keep the existing connection
	if ( m_bCachedVideoConnected && V_stricmp( m_VideoFileName, videoFileName) == 0 )
	{
		return true;
	}
	
	// are we already connected to a video?  Then disconnect it, and try to setup the new connection
	if ( m_bCachedVideoConnected )
	{
		DisconnectFromRemoteVideo();
	}

	// is remote video even available at the moment?
	if ( IsRemoteVideoAvailable() )
	{
		SetFileName( videoFileName );
		m_pVideoCacheController->CmdConnectToRemoteVideoFile( m_VideoFileName, (int) this, &m_bCachedVideoConnected, &m_bVideoCacheHandle, &m_VideoDuration, &m_VideoFPS );
	}

	// were we unable to connect to the requested video file? 
	if ( !m_bCachedVideoConnected || m_bVideoCacheHandle == INVALID_VIDEO_HANDLE )
	{
		// so we go into deactivated mode.
		Reset();
		return false;
	}

	// we have successfully connected to the remote video
	return true;
}


//-----------------------------------------------------------------------------
// GetRemoteVideoFrame() - request a frame of video from the remote source
//-----------------------------------------------------------------------------
bool CRemoteVideoMaterial::GetRemoteVideoFrame( float theTime )
{
	// do we have a working connection?
	if ( m_pVideoCacheController == NULL || !m_bCachedVideoConnected )
	{
		return false;
	}

	// is the time value out of bounds?
	if ( theTime < 0.0f || theTime > m_VideoDuration )
	{
		return false;
	}

	// are they re-requesting the same frame as last time?
	if ( theTime ==  m_CurrentVideoFrameTime )
	{
		return true;		// report success (re-use existing buffers)
	}

#ifdef DEBUG_REMOTE_TIMES
	float startTime = Plat_FloatTime();
#endif

	// Ask the cache for the desired frame
	bool success = m_pVideoCacheController->CmdRequestVideoFrame( m_bVideoCacheHandle, theTime );

#ifdef DEBUG_REMOTE_TIMES
	float endTime = Plat_FloatTime();
	Msg( "Video Frame Request took %.4f ms\n", (endTime - startTime) * 1000.0f );
#endif 
	
	m_CurrentVideoFrameTime = ( success ) ? theTime : VIDEO_TIME_UNINITALIZED;
	
	return success;
}


//-----------------------------------------------------------------------------
// DisconnectFromRemoteVideo() - ends the connection to the remote video source
//-----------------------------------------------------------------------------
bool CRemoteVideoMaterial::DisconnectFromRemoteVideo()
{
	Assert( m_bCachedVideoConnected );

	// tell the controller we are done with this file
	if ( m_bCachedVideoConnected )
	{
		m_pVideoCacheController->CmdDisconnectFromRemoteVideoFile( m_bVideoCacheHandle );
	}

	Reset();

	return true;
}


//-----------------------------------------------------------------------------
// methods to get info on the material containing a frame of video
//-----------------------------------------------------------------------------
IMaterial* CRemoteVideoMaterial::GetRemoteVideoFrameMaterial()
{
	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoMaterial() : NULL;
}


bool CRemoteVideoMaterial::GetRemoteVideoFrameSize( int &width, int &height )
{
	width = 0; 
	height = 0;

	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoFrameSize( width, height ) : false;
}

bool CRemoteVideoMaterial::GetRemoteVideoFrameTextureCoordRange( float &maxU, float &maxV )
{
	maxU = 0.0f;
	maxV = 0.0f;
	
	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoFrameTextureCoordRange( maxU, maxV ) : false;
}

//-----------------------------------------------------------------------------
// methods to get info on the raw data buffer containing a frame of video
//-----------------------------------------------------------------------------
void *CRemoteVideoMaterial::GetRemoteVideoFrameBuffer()
{
	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoFrameBuffer() : NULL;
}

int CRemoteVideoMaterial::GetRemoteVideoFrameBufferSize()
{
	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoFrameBufferSize() : 0;
}

eVideoFrameFormat_t CRemoteVideoMaterial::GetRemoteVideoFrameBufferFormat()
{
	return ( m_bCachedVideoConnected ) ? m_pVideoCacheController->GetRemoteVideoFrameBufferFormat() : cVFF_Undefined;
}

























