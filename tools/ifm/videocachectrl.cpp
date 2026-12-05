//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: IFM video cache system controller
//
// 
// 
//===========================================================================//


#include "cbase.h"

#include "tier0/platform.h"
#include "mathlib/mathlib.h"
#include "tier2/tier2.h"
#include "socketlib/socketlib.h"
#include "tier0/threadtools.h"

#include "vstdlib/iprocessutils.h"


#include "videocachectrl.h"
#include "tier1/appinstance.h"
#include "tier0/icommandline.h"
#include "tier1/keyvalues.h"

#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"

#include "materialsystem/materialsystemutil.h"
#include "videocache/iremotevideomaterial.h"

#include "tier0/memdbgon.h"



//-----------------------------------------------------------------------------
// Useful functions & macros
//-----------------------------------------------------------------------------

#define ZeroVar( var )  V_memset( &var, 0, sizeof( var) )

#ifdef DBGFLAG_ASSERT
	#define AssertExit( _exp )		Assert( _exp )
	#define AssertExitF( _exp )		Assert( _exp )
#else
	#define AssertExit( _exp )		if ( !( _exp ) ) return;
	#define AssertExitF( _exp )		if ( !( _exp ) ) return false;
#endif

#define AssertPtr( _ptr )		Assert( _ptr != NULL )
#define AssertNull( _ptr )		Assert( _ptr == NULL )

#define SAFE_DELETE( var )  if ( var != NULL ) { delete var; var = NULL; }
#define SAFE_DELETE_ARRAY( var )  if ( var != NULL ) { delete[] var; var = NULL; }

#define SAFE_RELEASE( var )  if ( var != NULL ) { var->Release(); var = NULL; }

//-----------------------------------------------------------------------------
// Computes a power of two at least as big as the passed-in number
//-----------------------------------------------------------------------------
static inline int ComputeGreaterPowerOfTwo( int n )
{
	int i = 1;
	while ( i < n )
	{
		i <<= 1;
	}
	return i;
}


//-----------------------------------------------------------------------------
// Global Functions & Objects
//-----------------------------------------------------------------------------


CIFMVideoCacheController*  g_pVideoCacheCtrl = NULL;			// the Remote Video Cache Controller


// Init the Remote Video Cache Controller
void InitVideoCacheSystem()
{
	AssertNull( g_pVideoCacheCtrl );
	
	if ( CommandLine()->FindParm( "-qtvideo" ) )
	{
		if ( g_pVideoCacheCtrl == NULL )
		{
			g_pVideoCacheCtrl = new CIFMVideoCacheController();
		}
	}	

}


// Shutdown the Remote Video Cache Controller
void ShutdownVideoCacheSystem()
{
	SAFE_DELETE( g_pVideoCacheCtrl );
}


// ===========================================================================
// CIFMVideoCacheController methods
// ===========================================================================
CIFMVideoCacheController::CIFMVideoCacheController() :
	m_bVideoCacheRunning( false ),
	m_bVideoCacheConnected( false ),
	m_bVideoCacheSessionActive( false ),
	m_bWaitingForVideoCacheOnline( false ),
	m_pVidCacheAppProcess( NULL ),
	m_pVideoFrameMaterial( NULL ),
	m_pIPCConnection( NULL ),
	m_pDataPump( NULL ),
	m_ActiveCacheSession( REMOTE_SESSION_ID_NONE ),
	m_nCacheProcessLaunchAttempts( 0 ),
	m_fLaunchTime( -1.0 ),
	m_CurrentVideoFrameHandle( INVALID_VIDEO_HANDLE ),
	m_CurrentVideoFrameTime( VIDEO_TIME_UNINITALIZED )
{

}


CIFMVideoCacheController::~CIFMVideoCacheController()
{
	// shutdown sequence
	if ( m_bVideoCacheSessionActive )
	{
		EndVideoCacheSession();
	}

	if ( m_bVideoCacheRunning )
	{
		ShutdownVideoCacheService( true );
	}

	// move these to shutdown functions?

	if ( m_pIPCConnection )
	{
		m_pIPCConnection->Cleanup();
		delete m_pIPCConnection;
		m_pIPCConnection = NULL;
	}

	SAFE_RELEASE( m_pVidCacheAppProcess )

	SAFE_DELETE( m_pDataPump );
	
	SAFE_DELETE( m_pVideoFrameMaterial );
	
}

// checks to see if the video cache app is running on the system
bool CIFMVideoCacheController::IsVideoCacheAppRunning()
{
	return CSingleAppInstance::CheckForRunningInstance( VIDEO_CACHE_APP_MUTEX_NAME );
}

// checks to see if the video cache app is running AND listening to commands 
bool CIFMVideoCacheController::IsVideoCacheAppReady()
{
#ifdef PLATFORM_WINDOWS
	return ( CThreadEvent::CheckNamedEvent( VIDEO_CACHE_APP_SIGNAL_EVENT_NAME, 0 ) == TT_EventSignaled );
#endif 
}

// checks to see if we have a TCP connection to the video cache app
bool CIFMVideoCacheController::IsVideoCacheConnected()
{
	if ( !IsVideoCacheAppReady() || m_pIPCConnection == NULL || m_pDataPump == NULL )
	{
		m_bVideoCacheConnected = false;
	}
	else
	{
		m_bVideoCacheConnected = false;
		VerifyEquals( m_pIPCConnection->PollClientConnectionState( &m_bVideoCacheConnected ), SOCKET_SUCCESS );
	}
	
	return m_bVideoCacheConnected;
}

// check the filename of the video file for validity
bool CIFMVideoCacheController::IsVideoFileNameValid( const char *fileName )
{
	if ( fileName == NULL ) return false;
	int n = V_strlen( fileName );
	if ( n < 1 || n >= MAX_PATH ) return false;
	
	return true;
}



// ------------------------------------------------------------------------
// StartupVideoCacheService() - launches the video cache app and determines
//  if it is running.  This function can be called repeatedly and has logic
//  to throttle the rate of launch attempts and wait for the video cache app
//  to signal that it is alive
// ------------------------------------------------------------------------
bool CIFMVideoCacheController::StartupVideoCacheService()
{
	// check to see if the cache service is already running
	m_bVideoCacheRunning = IsVideoCacheAppRunning();

	// if the cache is running already...
	if ( m_bVideoCacheRunning )
	{
		// see if we are waiting for it to go ready		
		m_bWaitingForVideoCacheOnline = !IsVideoCacheAppReady();
		return true;
	}
	
	// reset state
	m_bWaitingForVideoCacheOnline = false;
	SAFE_RELEASE( m_pVidCacheAppProcess )

	// we can attempt to launch the videocache app only so many times
	if ( m_nCacheProcessLaunchAttempts < cMAXCacheLaunchAttempts )
	{
		// we can only attempt to launch every so often
		// so if we launched recently, make sure we gave it enough to time
		// to get running on its own
		if ( m_nCacheProcessLaunchAttempts > 0 )
		{
			uint  TimeSinceLaunchMS = (uint) ( ( Plat_FloatTime() - m_fLaunchTime ) * 1000.0 );
			if ( TimeSinceLaunchMS < cMINLaunchAttemptIntervalMS )
			{
				// give it some time for a previous attempt to succeedd
				ThreadSleep( cMINLaunchAttemptIntervalMS - TimeSinceLaunchMS );
			}
		}
	
		// did a previous attempt launch in the meantime?
		if ( !IsVideoCacheAppRunning() )
		{
			// launch the app
			m_nCacheProcessLaunchAttempts++;
			m_pVidCacheAppProcess = g_pProcessUtils->StartProcess( "videocache.exe -server", STARTPROCESS_NOAUTOKILL, NULL );
			m_fLaunchTime = Plat_FloatTime();

			if ( m_pVidCacheAppProcess != NULL )
			{
				ThreadSleep( cMSDelayToAllowCacheInit );		// give the video cache app a moment to get running
			}
			
			// did we fail in our launch attempt
			if ( m_pVidCacheAppProcess == NULL || m_pVidCacheAppProcess->IsComplete() )
			{
				SAFE_RELEASE( m_pVidCacheAppProcess )
			}	
		}

		m_bVideoCacheRunning = IsVideoCacheAppRunning();
		m_bWaitingForVideoCacheOnline = !IsVideoCacheAppReady();
		
	}
	
	return m_bVideoCacheRunning;
}

// ------------------------------------------------------------------------
// EstablishCacheConnection() - establishes a TCP connection with the video
//   cache app.  If the app isn't running, it will attempt to launch it
// ------------------------------------------------------------------------
bool CIFMVideoCacheController::EstablishCacheConnection()
{
	Assert( m_pIPCConnection == NULL && m_pDataPump == NULL );
	
	// logic to launch the cache app, if its not there (and retry if we lost it?)
	if ( m_bVideoCacheRunning == false )
	{
		if ( !StartupVideoCacheService() ) return false;
	}
	
	// we must have successfully launched the video cache app, but are still waiting for it to get ready?
	if ( m_bWaitingForVideoCacheOnline )
	{
		if ( !IsVideoCacheAppReady() )
		{
			uint  TimeSinceLaunchMS = (uint) ( ( Plat_FloatTime() - m_fLaunchTime ) * 1000.0 );
			if ( TimeSinceLaunchMS < cMSDelayToAllowCacheReady )
			{
				ThreadSleep( cMSDelayToAllowCacheReady - TimeSinceLaunchMS );		// give the video cache app a moment to get ready
			}
		}
		
		m_bWaitingForVideoCacheOnline = !IsVideoCacheAppReady();
		// if still not ready, we exit
		if ( m_bWaitingForVideoCacheOnline ) return false;
	}
	
	// clean up any previous connection objects
	SAFE_DELETE( m_pDataPump );
	if ( m_pIPCConnection )
	{
		m_pIPCConnection->Cleanup();
		SAFE_DELETE( m_pIPCConnection );
	}

	m_bVideoCacheConnected = false;
	// only attempt to establish the TCP connection *IF* the video cache app signals ready	
	if ( IsVideoCacheAppReady () )
	{
		// Create new connection
		m_pIPCConnection = new CSocketConnection();
		
		// init the sockets
		if ( m_pIPCConnection->Init( CT_CLIENT, SP_TCP ) ==  SOCKET_SUCCESS )
		{
			// Establish connection asynchronously	
			if ( m_pIPCConnection->ConnectToServer( "127.0.0.1" , cSFMVidCachePort ) == SOCKET_SUCCESS )
			{
				// setup a new message builder to handle our packet protocol
				m_pDataPump = new CSocketMessageBuilder;
				m_pDataPump->AssignConnection( m_pIPCConnection, 0 );

				m_bVideoCacheConnected = true;
			}
		}
		// cleanup in case we failed
		if ( !m_bVideoCacheConnected )
		{
			SAFE_DELETE( m_pIPCConnection );
		}
	}
	
	return m_bVideoCacheConnected;
}


// ------------------------------------------------------------------------
// BeginVideoCacheSession() - starts a video caching session with the 
//    video cache app.  The frame size is global for all videos cached
//    during the session
// ------------------------------------------------------------------------
bool CIFMVideoCacheController::BeginVideoCacheSession( int videoWidth, int videoHeight )
{
	Assert( videoHeight >= cMinVideoFrameHeight && videoWidth >= cMinVideoFrameWidth );
	Assert( videoHeight <= cMaxVideoFrameHeight && videoWidth <= cMaxVideoFrameWidth );
	Assert( m_bVideoCacheSessionActive == false );

	SAFE_DELETE( m_pVideoFrameMaterial );
	m_CurrentVideoFrameHandle = INVALID_VIDEO_HANDLE;
	m_CurrentVideoFrameTime = VIDEO_TIME_UNINITALIZED;

	// if we don't have a working TCP connection, try to (re-)establish it
	if ( !IsVideoCacheConnected() )
	{
		if ( !EstablishCacheConnection() ) return false;
	}

	// Tell the video cache we are beginning a session
	CVidCacheCmdBeginCacheSession BeginCacheMsg( (int) this );
	// tell it the size and format we want the video in
	CVideoCacheSessionInfo VideoInfo( videoWidth, videoHeight, cVFF_R8G8B8A8_32Bit );

	// Send over our request to cache the file
	int totalSize = sizeof( BeginCacheMsg ) + sizeof( VideoInfo );
	VerifyEquals( m_pDataPump->BeginSendPartialDataPacket( totalSize, &BeginCacheMsg, sizeof( BeginCacheMsg ) ), SOCKET_SUCCESS );
	VerifyEquals( m_pDataPump->SendDataPacket( &VideoInfo, sizeof( VideoInfo ) ), SOCKET_SUCCESS );
	
	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}

	CVidCacheCmdBeginCacheSessionResult* pResponse = (CVidCacheCmdBeginCacheSessionResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();
	
	NOTE_UNUSED( responseLen );
	Assert( responseLen == sizeof(CVidCacheCmdBeginCacheSessionResult) );

	// did we get a command back other than what we were expecting?
	if ( pResponse->GetCommand() != cVCC_BeginCacheSessionResult || pResponse->GetSuccess() == false )
	{
		Assert( false );
		return false;
	}

	// Create the remote material to hold the frames
	m_ActiveCacheSession = pResponse->GetSessionID();
	
	m_pVideoFrameMaterial = new CRemoteVideoFrameMaterial( this, videoWidth, videoHeight, cVFF_R8G8B8A8_32Bit );
	
	m_bVideoCacheSessionActive = ( m_pVideoFrameMaterial != NULL );

	// adjust our receive buffer	
	if ( m_pVideoFrameMaterial != NULL )
	{
		SetExpectedFrameSize( m_pVideoFrameMaterial->GetVideoFrameBufferSize() );	
	}

	
	return m_bVideoCacheSessionActive;
}


// ------------------------------------------------------------------------
// EndVideoCacheSession() - ends a video caching session with the 
//    video cache app. 
// ------------------------------------------------------------------------
bool CIFMVideoCacheController::EndVideoCacheSession()
{
	AssertExitF( m_bVideoCacheSessionActive );
	
	// Tell the video cache we are ending the session
	
	
	// Reset the video frame
	SAFE_DELETE( m_pVideoFrameMaterial );
	m_CurrentVideoFrameHandle = INVALID_VIDEO_HANDLE;
	m_CurrentVideoFrameTime = VIDEO_TIME_UNINITALIZED;
	m_ActiveCacheSession =  REMOTE_SESSION_ID_NONE;
	
	SetExpectedFrameSize( 0 );

	return true;

}


// ------------------------------------------------------------------------
// UpdateVideoCacheConnection() - "heartbeat" function
//   All it does right now is attempt to re-establish a lost TCP connection
// ------------------------------------------------------------------------
void CIFMVideoCacheController::UpdateVideoCacheConnection()
{
	if ( !IsVideoCacheConnected() )
	{
		EstablishCacheConnection();
	}
}


// -----------------------------------------------------------------------
// CIFMVideoCacheController::CmdConnectToRemoteVideoFile - tell our remote
//   video cache that we want it to cache and decode frames from the specified file
//
//   This is a blocking operation, so we wait on the response, which 
//       will tell us the details of the image frames it will send us
//       for this particular file
// -----------------------------------------------------------------------
bool CIFMVideoCacheController::CmdConnectToRemoteVideoFile( const char *vidFileName, int localId, bool *success, ServerVideoHandle_t *serverHandle, float *duration, float *videoFPS )
{
	// reset all results
	*success = false;
	*serverHandle = INVALID_VIDEO_HANDLE;
	*duration = VIDEO_TIME_UNINITALIZED;
	*videoFPS = VIDEO_TIME_UNINITALIZED;

	// verify everything we can
	if ( IsVideoCacheConnected() == false || IsVideoFileNameValid( vidFileName ) == false )
	{
		Assert( false );
		return false;
	}

	// Send over our request to cache the file	
	CVidCacheCmdCacheFile CacheMsg( localId, m_ActiveCacheSession, vidFileName );
	
	int vidFileNameLen = CacheMsg.GetFileNameBufferLen();
	int totalSize = sizeof( CacheMsg ) + vidFileNameLen;
	
	VerifyEquals( m_pDataPump->BeginSendPartialDataPacket( totalSize, &CacheMsg, sizeof( CacheMsg ) ), SOCKET_SUCCESS );
	VerifyEquals( m_pDataPump->SendDataPacket( vidFileName, vidFileNameLen ), SOCKET_SUCCESS );
	
	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}
	
	CVidCacheCmdCacheFileResult* pResponse = (CVidCacheCmdCacheFileResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();
	
	NOTE_UNUSED( responseLen );
	Assert( responseLen == sizeof(CVidCacheCmdCacheFileResult) ||  
	        responseLen == sizeof(CVidCacheCmdCacheFileResult) + sizeof(CVideoFrameInfo) );

	// did we get a command back other than what we were expecting?
	if ( pResponse->GetCommand() != cVCC_CacheFileResult )
	{
		Assert( false );
		return false;
	}

	// Were we unable to cache this file? or was it not the video file we asked for?
	if ( !pResponse->GetSuccess() || pResponse->GetLocalId() != localId )
	{
		return false;
	}
	
	// Fill out the info on the cached video file
	*serverHandle = (ServerVideoHandle_t) pResponse->GetServerHandle();
	
	// Get the info on the images it will be sending us
	CVideoFrameInfo* bmpInfo = (CVideoFrameInfo*) &pResponse[1];
	*duration = bmpInfo->m_nImageTime;
	*success = true;
	
	return true; 
}


bool CIFMVideoCacheController::CmdDisconnectFromRemoteVideoFile( ServerVideoHandle_t serverHandle )
{
	if ( IsVideoCacheConnected() == false || serverHandle == INVALID_VIDEO_HANDLE )
	{
		Assert(false);
		return false;
	}
	
	// todo - send stop caching message to video cache
	
	return true;
}


bool CIFMVideoCacheController::CmdRequestVideoFrame( ServerVideoHandle_t serverHandle, float frameTime )
{
	if ( IsVideoCacheConnected() == false || serverHandle == INVALID_VIDEO_HANDLE )
	{
		Assert(false);
		return false;
	}
	
	// compose the request frame message
	CVidCacheCmdRequestFrame  RequestMsg( serverHandle, frameTime );
	
	VerifyEquals( m_pDataPump->SendDataPacket( &RequestMsg, sizeof( RequestMsg ) ), SOCKET_SUCCESS );

	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}
	
	CVidCacheCmdRequestFrameResult *pResponse = (CVidCacheCmdRequestFrameResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();
	Assert( responseLen == sizeof(CVidCacheCmdRequestFrameResult) ||  
	        responseLen > sizeof(CVidCacheCmdRequestFrameResult) + sizeof(CVideoFrameInfo) );

	// did we get a command back other than what we were expecting?
	if ( pResponse->GetCommand() != cVCC_RequestFrameResult )
	{
		Assert( false );
		return false;
	}
	
	if ( pResponse->GetSuccess() == false || pResponse->GetServerHandle() != serverHandle )
	{
	//	Assert( false );
	//   could get here on image time out of bounds...
		return false;
	}
	
	// check bitmap image parameters
	CVideoFrameInfo *bmpInfo = (CVideoFrameInfo*) &pResponse[1];
	if ( bmpInfo->m_nBitMapWidth != m_pVideoFrameMaterial->GetVideoFrameWidth() ||
	     bmpInfo->m_nBitmapHeight != m_pVideoFrameMaterial->GetVideoFrameHeight() ||
	      bmpInfo->m_nBitmapImageBytes != m_pVideoFrameMaterial->GetVideoFrameBufferSize() || 
		 responseLen != sizeof(CVidCacheCmdRequestFrameResult) + sizeof(CVideoFrameInfo) + bmpInfo->m_nBitmapImageBytes )
	{
		Assert( false );
		return false;
	}
	
	// copy received bytes into material
	V_memcpy( m_pVideoFrameMaterial->GetVideoFrameBuffer(), (byte*) &bmpInfo[1], bmpInfo->m_nBitmapImageBytes );

	// tell it to regenerate the video card texture
	m_pVideoFrameMaterial->UpdateTextureBits();

	return true;
}



bool CIFMVideoCacheController::ShutdownVideoCacheService( bool shutdownService )
{
	Assert( m_bVideoCacheRunning );

	if ( !m_bVideoCacheConnected || m_pIPCConnection == NULL || m_pDataPump == NULL ) return false;
	
	if ( m_bVideoCacheSessionActive && shutdownService )
	{
		CVidCmd	QuitMsg( cVCC_Quit );

		VerifyEquals( m_pDataPump->SendDataPacket( &QuitMsg, sizeof( QuitMsg ) ), SOCKET_SUCCESS );
	}

	SAFE_DELETE ( m_pVideoFrameMaterial );

	m_bVideoCacheSessionActive = false;
	
	return true;

}



void CIFMVideoCacheController::SetExpectedFrameSize( int newSize )
{
	Assert ( newSize > 0 && newSize < 64 * 1024 * 1024 );

	if ( !m_bVideoCacheConnected ) return;
	
	m_pDataPump->SetMaxExpectedMsgSize( newSize + cMaxNonVideoBufferSize );

}


bool CIFMVideoCacheController::CmdBeginEncodingSession( const char *vidFileName, int localId, ServerVideoHandle_t *serverHandle, CVideoEncodeSessionParams *SessionParams )
{
	// init default return values
	*serverHandle = INVALID_VIDEO_HANDLE;
	
	// sanity checks
	Assert( m_bVideoCacheRunning && m_pIPCConnection != NULL && m_pDataPump != NULL );
	if ( !m_bVideoCacheConnected || m_pIPCConnection == NULL || m_pDataPump == NULL ) return false;
	
	if ( vidFileName == NULL || V_strlen( vidFileName ) < 2 ) return false;
	
	// compose the begin encoding session method
	CVidCacheCmdBeginEncodingSession  EncodeMsg( localId, vidFileName );

	int vidFileNameLen = EncodeMsg.GetFileNameBufferLen();
	int totalSize = sizeof( EncodeMsg ) + sizeof ( *SessionParams )  + vidFileNameLen;

	VerifyEquals( m_pDataPump->BeginSendPartialDataPacket( totalSize, &EncodeMsg, sizeof( EncodeMsg ) ), SOCKET_SUCCESS );
	VerifyEquals( m_pDataPump->SendDataPacket( SessionParams, sizeof( *SessionParams ) ), SOCKET_SUCCESS );
	VerifyEquals( m_pDataPump->SendDataPacket( vidFileName, vidFileNameLen ), SOCKET_SUCCESS );

	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}
	
	CVidCacheCmdBeginEncodingResult* pResponse = (CVidCacheCmdBeginEncodingResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();

	// did we get a command back other than what we were expecting?
	if ( responseLen != sizeof( CVidCacheCmdBeginEncodingResult )  || pResponse->GetCommand() != cVCC_BeginEncodingResult )
	{
		Assert( false );
		return false;
	}

	// Fill out the info on the cached video file
	*serverHandle =  pResponse->GetServerHandle();
	
	return true;
}


bool CIFMVideoCacheController::CmdAddFrameToEncodeSession( ServerVideoHandle_t serverHandle, int frameNo, byte *frameBuffer, int bufferLen )
{
	// sanity checks
	Assert( m_bVideoCacheRunning && m_pIPCConnection != NULL && m_pDataPump != NULL );
	if ( !m_bVideoCacheConnected || m_pIPCConnection == NULL || m_pDataPump == NULL ) return false;

	if ( frameBuffer == NULL || bufferLen <= 0 ) return false;

	CVidCacheCmdEncodeFrame	EncodeMsg( serverHandle, frameNo );
	int totalSize = sizeof( EncodeMsg ) + bufferLen;

	VerifyEquals( m_pDataPump->BeginSendPartialDataPacket( totalSize, &EncodeMsg, sizeof( EncodeMsg ) ), SOCKET_SUCCESS );
	VerifyEquals( m_pDataPump->SendDataPacket( frameBuffer, bufferLen), SOCKET_SUCCESS );
	
	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}
	
	CVidCacheCmdEncodeFrameResult* pResponse = (CVidCacheCmdEncodeFrameResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();

	// did we get a command back other than what we were expecting?
	if ( responseLen != sizeof( CVidCacheCmdEncodeFrameResult )  || pResponse->GetCommand() != cVCC_EncodeFrameResult )
	{
		Assert( false );
		return false;
	}

	if ( pResponse->GetServerHandle() != serverHandle || pResponse->GetFrameNumber() != frameNo )
	{
		Assert( false );
		return false;
	}
	
	return pResponse->GetSuccess();
}


bool CIFMVideoCacheController::CmdEndEncodingSession( ServerVideoHandle_t serverHandle )
{
	Assert( m_bVideoCacheRunning && m_pIPCConnection != NULL && m_pDataPump != NULL );
	if ( !m_bVideoCacheConnected || m_pIPCConnection == NULL || m_pDataPump == NULL ) return false;

	CVidCacheCmdEndEncodingSession	StopEncodeMsg( serverHandle );
	VerifyEquals( m_pDataPump->SendDataPacket( &StopEncodeMsg, sizeof( StopEncodeMsg ) ), SOCKET_SUCCESS );

	// now wait on a response
	// to do - change this for non-debugging
	if ( !m_pDataPump->WaitForIncomingMessage( cIPCTimeoutMSValue ) )
	{
		return false;	
	}

	CVidCacheCmdEndEncodingResult* pResponse = (CVidCacheCmdEndEncodingResult*) m_pDataPump->GetIncomingMessageData();
	uint32 responseLen = m_pDataPump->GetIncomingMessageLen();

	// did we get a command back other than what we were expecting?
	if ( responseLen != sizeof( CVidCacheCmdEndEncodingResult )  || pResponse->GetCommand() != cVCC_EndEncodingResult )
	{
		Assert( false );
		return false;
	}

	if ( pResponse->GetServerHandle() != serverHandle )
	{
		Assert( false );
		return false;
	}

	return pResponse->GetSuccess();
}



// ============================================================================
// methods to access material containing video frame
// ============================================================================
IMaterial* CIFMVideoCacheController::GetRemoteVideoMaterial()
{
	return ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameMaterial() : NULL;
}


bool CIFMVideoCacheController::GetRemoteVideoFrameSize( int &width, int &height )
{
	width = ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameWidth() : 0;
	height = ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameHeight() : 0;
	
	return m_bVideoCacheSessionActive;
}


bool CIFMVideoCacheController::GetRemoteVideoFrameTextureCoordRange( float &maxU, float &maxV )
{
	return ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameTextureCoordRange( maxU, maxV ) : false;
}

// ============================================================================
// methods to access raw video frame buffer
// ============================================================================
void* CIFMVideoCacheController::GetRemoteVideoFrameBuffer()
{
	return ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameBuffer() : NULL;
}


int CIFMVideoCacheController::GetRemoteVideoFrameBufferSize()
{
	return ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameBufferSize() : 0;
}


eVideoFrameFormat_t	CIFMVideoCacheController::GetRemoteVideoFrameBufferFormat()
{
	return ( m_bVideoCacheSessionActive ) ? m_pVideoFrameMaterial->GetVideoFrameBufferFormat() : cVFF_Undefined;
}







// ============================================================================


// ============================================================================
CRemoteVideoFrameMaterial::CRemoteVideoFrameMaterial( CIFMVideoCacheController *videoController, int width, int height, eVideoFrameFormat_t format ) : 
	m_pVideoCacheController( videoController ),
	m_VideoFrameBuffer( NULL ),
	m_VideoFrameBufferSize( 0 ),
	m_pVMTKeyValues( NULL )
{
	AssertPtr( m_pVideoCacheController );
	Assert( width >= cMinVideoFrameWidth && height >= cMinVideoFrameHeight &&
		    width <= cMaxVideoFrameWidth && height <= cMaxVideoFrameHeight );
	Assert( format > cVFF_Undefined && format < cVFF_Count );
	
	Reset();

	m_VideoFrameWidth = width;
	m_VideoFrameHeight = height;
	m_VideoFrameBufferFormat = format;

	ResizeVideoBuffer();
	
 	V_snprintf( m_MaterialName, sizeof(m_MaterialName), "RemoteVideoMaterial_%8.8x", (uint32) this );
 	V_snprintf( m_TextureName, sizeof(m_TextureName), "RemoteVideoTexture_%8.8x", (uint32) this );
 	
 	CreateProceduralTexture( m_TextureName );
 	CreateProceduralMaterial( m_MaterialName );
	
}


CRemoteVideoFrameMaterial::~CRemoteVideoFrameMaterial()
{
	Reset();
}
	
// ============================================================================
// Inherited from ITextureRegenerator
// ============================================================================
void CRemoteVideoFrameMaterial::RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect )
{
	AssertExit( pVTFTexture != NULL );
	
	// Error condition
	if ( ( pVTFTexture->FrameCount() > 1 ) || ( pVTFTexture->FaceCount() > 1 ) || ( pVTFTexture->MipCount() > 1 ) || ( pVTFTexture->Depth() > 1 ) )
	{
		memset( pVTFTexture->ImageData(), 0xAA, pVTFTexture->ComputeTotalSize() );
		return;
	}
	
	// do we not have a video to install, or a video buffer that is too big?
	if ( m_VideoFrameBuffer == NULL /* || m_VideoFrameBufferSize < pVTFTexture->ComputeMipSize( 0 ) */ )
	{
		memset( pVTFTexture->ImageData(), 0xCC, pVTFTexture->ComputeTotalSize() );
		return;
	}

	// Need to verify we have compatible formats

	// simplest of image copies, one line at a time
	BYTE	*ImageData = pVTFTexture->ImageData();
	BYTE	*SrcData = m_VideoFrameBuffer;
	int stride = pVTFTexture->RowSizeInBytes( 0 );
	int rowSize = m_VideoFrameWidth * 4;
	
	// copy the rows of data
	for ( int y = 0; y < m_VideoFrameHeight; y++ )
	{
		memcpy( ImageData, SrcData, rowSize);
		ImageData+= stride;
		SrcData+= rowSize;
	}

}


// ============================================================================
// Inherited from ITextureRegenerator
// ============================================================================
void CRemoteVideoFrameMaterial::Release()
{
	// invoke the destructor
	this->~CRemoteVideoFrameMaterial();
}




// ============================================================================
// sets the material to the initialized, but not set-up state
// ============================================================================
void CRemoteVideoFrameMaterial::Reset()
{
	m_bCachedVideoConnected = false;

	m_VideoFrameWidth	= 0;
	m_VideoFrameHeight	= 0;
	m_VideoFrameBufferFormat = cVFF_Undefined;
	
	m_TexCordU = 0.0f;
	m_TexCordV = 0.0f;
	
	DestroyProceduralMaterial();
	DestroyProceduralTexture();
	ResizeVideoBuffer( 0 );
	
	if ( m_pVMTKeyValues != NULL )
	{
		m_pVMTKeyValues->deleteThis();
		m_pVMTKeyValues = NULL;
	}
	
	memset( m_TextureName, 0, sizeof (m_TextureName) );
	memset( m_MaterialName, 0, sizeof (m_MaterialName) );

}

// ============================================================================
// changes the size of the video receive buffer
// ============================================================================
void CRemoteVideoFrameMaterial::ResizeVideoBuffer( int newSize )
{
	if ( newSize == -1 )
	{
		newSize = m_VideoFrameWidth * m_VideoFrameHeight * GetPixelBytes( m_VideoFrameBufferFormat );
	}

	// no change
	if ( newSize == m_VideoFrameBufferSize )
	{
		return;
	}

	// destroy existing video frame buffer
	SAFE_DELETE_ARRAY( m_VideoFrameBuffer );

	// if we are not resetting, allocate buffer
	if ( newSize > 0 )
	{
		m_VideoFrameBufferSize = newSize;
		m_VideoFrameBuffer = new byte[ m_VideoFrameBufferSize ];
	}
	else
	{
		m_VideoFrameBufferSize = 0;
	}
}




// ============================================================================
// Initializes, shuts down the procedural texture
// ============================================================================
void CRemoteVideoFrameMaterial::CreateProceduralTexture( const char *pTextureName )
{
	Assert( m_VideoFrameWidth >= cMinVideoFrameWidth && m_VideoFrameHeight >= cMinVideoFrameHeight &&
			m_VideoFrameWidth <= cMaxVideoFrameWidth && m_VideoFrameHeight <= cMaxVideoFrameHeight);
	Assert( pTextureName );

	// Choose power-of-two textures which are at least as big as the AVI
	int nWidth  = ComputeGreaterPowerOfTwo( m_VideoFrameWidth ); 
	int nHeight = ComputeGreaterPowerOfTwo( m_VideoFrameHeight ); 
	
	// initialize the procedural texture as 32-it RGBA, w/o mipmaps
	m_Texture.InitProceduralTexture( pTextureName, "VideoCacheTextures", nWidth, nHeight, 
		IMAGE_FORMAT_RGBA8888, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP |
		TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY );
		
	// Use this to get the updated frame from the remote connection		
	m_Texture->SetTextureRegenerator( this, false );
	
	// compute the texcoords
	int nTextureWidth = m_Texture->GetActualWidth();
	int nTextureHeight = m_Texture->GetActualHeight();
	
	m_TexCordU = ( nTextureWidth > 0 ) ? (float) m_VideoFrameWidth / (float) nTextureWidth : 0.0f;
	m_TexCordV = ( nTextureHeight > 0 ) ? (float) m_VideoFrameHeight / (float) nTextureHeight : 0.0f;

}


void CRemoteVideoFrameMaterial::DestroyProceduralTexture()
{
	if ( m_Texture != NULL )
	{
		// DO NOT Call release on the Texture Regenerator, as it will destroy this object!  bad bad bad
		// instead we tell it to assign a NULL regenerator and flag it to not call release
		m_Texture->SetTextureRegenerator( NULL, false );
		// Texture, texture go away...
		m_Texture.Shutdown( true );
	}
}


// ============================================================================
// Initializes, shuts down the procedural material
// ============================================================================
void CRemoteVideoFrameMaterial::CreateProceduralMaterial( const char *pMaterialName )
{
	// create keyvalues if necessary
	if ( m_pVMTKeyValues == NULL )
	{
		KeyValues *m_pVMTKeyValues = new KeyValues( "UnlitGeneric" );
		{
			m_pVMTKeyValues->SetString( "$basetexture", m_Texture->GetName() );
			m_pVMTKeyValues->SetInt( "$nofog", 1 );
			m_pVMTKeyValues->SetInt( "$spriteorientation", 3 );
			m_pVMTKeyValues->SetInt( "$translucent", 1 );
		}
	}

	m_Material.Init( pMaterialName, m_pVMTKeyValues );
	m_Material->Refresh();

}

void CRemoteVideoFrameMaterial::DestroyProceduralMaterial()
{
	if ( m_Material != NULL )
	{
		m_Material.Shutdown( true );
	}
}



bool CRemoteVideoFrameMaterial::GetVideoFrameTextureCoordRange( float &maxU, float &maxV )
{
	bool valid = ( m_Texture != NULL );
	maxU = valid ? m_TexCordU : 1.0f;
	maxV = valid ? m_TexCordV : 1.0f;
	
	return valid;
}


void CRemoteVideoFrameMaterial::UpdateTextureBits()
{
	// reconstruct the texture bits
	if ( m_Texture )
	{
		m_Texture->Download();
	}
}


int CRemoteVideoFrameMaterial::GetPixelBytes( eVideoFrameFormat_t theFormat )
{
	if ( theFormat <= cVFF_Undefined || theFormat >= cVFF_Count ) 
	{
		Assert( false );
		return 0;
	}
	
	switch ( theFormat )
	{
		case cVFF_R8G8B8A8_32Bit: return 4;
		case cVFF_R8G8B8_24Bit: return 3;
	}

	return 0;
}

