//===== Copyright © 2005-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "tier0/platform.h"
#include "mathlib/mathlib.h"
#include "tier2/tier2.h"
#include "tier1/appinstance.h"
#include "socketlib/socketlib.h"
#include "tier1/utlmap.h"
#include "videocache/videocachecommands.h"
#include "Color.h"

#include "tier0/memdbgon.h"


#define ZeroVar( var )  V_memset( &var, 0, sizeof( var) )
#define Vprintf( ... )  if ( g_bVerbose ) { printf( __VA_ARGS__ ); }
#define Eprintf( ... )  if ( g_bShowErrs ) { printf( __VA_ARGS__ ); }


#ifdef DBGFLAG_ASSERT

#define AssertExit( _exp )		Assert( _exp )
#define AssertExitF( _exp )		Assert( _exp )

#else

#define AssertExit( _exp )		if ( !( _exp ) ) return;
#define AssertExitF( _exp )		if ( !( _exp ) ) return false;

#endif


#define SAFE_DELETE( var )  if ( var != NULL ) { delete var; var = NULL; }
#define SAFE_DELETE_ARRAY( var )  if ( var != NULL ) { delete[] var; var = NULL; }


const int cMaxVidCacheConnections = 2;

CSocketConnection	   *g_IPCConnection = NULL;

RemoteVideoSessionId_t	g_SessionID = REMOTE_SESSION_ID_NONE;

CVideoCacheSessionInfo  g_SessionFrameInfo;


bool g_bRunning = true;
bool g_bVerbose = false;
bool g_bShowErrs = true;


bool  g_LogEncodedFrames = false;
bool  g_LogDecodedFrames = false;
char *g_DecodedFrameOutDir = NULL;
int   g_DecodedFrameSequenceCount = 0;
char *g_EncodedFrameOutDir = NULL;
int   g_EncodedFrameSequenceCount = 0;


// Use to detect if there is another instance of this app running
CSingleAppInstance  g_ThisAppInstance( VIDEO_CACHE_APP_MUTEX_NAME );
// used to signal other applications that we are ready 
CThreadEvent g_AppStateEvent( VIDEO_CACHE_APP_SIGNAL_EVENT_NAME, false, true );



// Forward declares

bool InitVideoServerMode();
void ProcessNetworkMessage( const MessageHeader_t& header, const byte* message, void* userContext );
void mainServerLoop();
void PrintArgSummary();

void SLErrorMsg( const char* callFunc, CSocketConnection* theConnection );

bool WriteBufferToBMPFile( const char *fileName, void *pixeBuffer, int pixelBufferSize, BITMAPINFOHEADER *infoHeader );


#include <QTML.h>
#include <Movies.h>


struct CConnectionInfo;


// ------------------------------------------------------------------------
// For QuickTime and testing
// ------------------------------------------------------------------------


void TestQuickTimeMovieDecoding();
bool SetupQuicktime();
void ShutdownQuicktime();

void TestQuickTimeMovieEncoding();
void GenerateTestFrame( DWORD *vBuffer, int vWidth, int vHeight, int frame, float theTime );

struct  Color_t
{
	public:
	byte		r, g, b, a;
	DWORD		GetRawColor()   { return  *( (DWORD*) &r );  }
};



ServerVideoHandle_t	g_LastServerHandleIssued = INVALID_VIDEO_HANDLE;


float g_fStrobeStart = 0.0f;
float g_QTTimeUsed = 0.0f;

int nErrorMessagesEmitted = 0;
int nMaxErrorMessages = -1;

//   kQTUsePlatformDefaultGammaLevel = 0,  /* When decompressing into this PixMap, gamma-correct to the platform's standard gamma. */
//   kQTUseSourceGammaLevel        = -1L,  /* When decompressing into this PixMap, don't perform gamma-correction. */
//   kQTCCIR601VideoGammaLevel     = 0x00023333 /* 2.2, standard television video gamma.*/

Fixed cEncodeGamma = 0x00028000;
Fixed cDecodeGamma = 0x0001CCCC;


inline void AssignGamma( PixMapHandle  thePixMap, Fixed theGamma )
{
	Assert( thePixMap != NULL );
	
	OSErr Status = QTSetPixMapHandleGammaLevel( thePixMap, theGamma);
	Assert( Status == noErr );
	Status = QTSetPixMapHandleRequestedGammaLevel( thePixMap, theGamma );
	Assert( Status == noErr );
}


// ------------------------------------------------------------------------
// CCachedVideoFile
// Wraps up the caching of a single movie file using QuickTime
// Provides methods to extract specific frames and send them via TCP
// ------------------------------------------------------------------------
class CCachedQTVideoFile
{
	public:
		CCachedQTVideoFile();
		CCachedQTVideoFile( const char *theQTMovieFileName );
		~CCachedQTVideoFile();
		
		void				CacheQTFile( const char *theQTMovieFileName );
		const char*			GetCachedQTFileName()	{ return m_pFileName; }

		bool				GetQTMovieSingleFrame( float targetTime );
		
		bool				SendFrameToRemoteConnection( CConnectionInfo *theConnection, float targetTime, ServerVideoHandle_t serverHandle );
		void				WriteCurrentFrameToBMPFile( const char* theBMPFileName );
		
		float				GetQTMovieDuration()	{ return m_QTMovieDurationinSec; }
		bool				IsActive()				{ return m_bActive; }
		
		int					GetFrameWidth()			{ return (int) m_QTMovieRect.right; }
		int					GetFrameHeight()		{ return (int) m_QTMovieRect.bottom; }
		int					GetFrameDataSize()		{ return m_BitMapDataSize; }
		
	private:
		// disable copy constructor and copy assignment
		CCachedQTVideoFile& operator= ( CCachedQTVideoFile &rhs );
							CCachedQTVideoFile( CCachedQTVideoFile &rhs );
	
		void				Initialize();
		void				OpenQTMovie( const char *theQTMovieFileName );
		void				SetQTFileName( const char *theQTMovieFileName );
		
		void				GetErrorFrame();
		
		bool				m_bActive;
		char*				m_pFileName;
		
		// QuickTime Stuff
		Movie				m_QTMovie;
		TimeValue			m_QTMovieDuration;
		float				m_QTMovieDurationinSec;
		Rect				m_QTMovieRect;
		GWorldPtr			m_MovieGWorld;
		
		// our Frame buffer stuff
		BITMAPINFO			m_BitmapInfo;
		void*				m_BitMapData;
		int					m_BitMapDataSize;
		
		bool				m_bIsErrorFrame;
		float				m_nLastFrameTime;


};


// ------------------------------------------------------------------------
// CQTVideoFileComposer
// Class to manages to creation of a video file from a series of
// supplied bitmap images.
//
// At this time, the time interval between frames must be the same for all
// frames of the movie
// ------------------------------------------------------------------------
class CQTVideoFileComposer
{
	public:
		CQTVideoFileComposer();
		~CQTVideoFileComposer();

		bool				CreateNewMovie( const char *fileName );
		void				SetMovieValues( int width, int height, int timeIntervalFPS );
		void				SetSourceImageValues( int srcWidth, int srcHeight, eVideoFrameFormat_t srcImageFormat );

		void				AppendVideoFrameToMedia( int frameNo, void *ImageBuffer );
	
		void				BeginMovieCreation();
		void				EndMovieCreation();
		void				SaveMovieToFile();
		
		int					GetFrameBufferSize()	{ return m_SrcImageSize; }
	
	private:
		// disable copy constructor and copy assignment
		CQTVideoFileComposer( CQTVideoFileComposer &rhs );
		CQTVideoFileComposer&		operator= ( CQTVideoFileComposer &rhs );

		// Current State of Movie Creation;
		bool				m_bMovieCreated;
		bool				m_bMovieConfigured;
		bool				m_bSourceConfigured;
		bool				m_bComposingMovie;
		bool				m_bMovieCompleted;

		// parameters of the movie to create;		
		int					m_MovieFrameWidth;
		int					m_MovieFrameHeight;
		int					m_MovieRecordFPS;

		char			   *m_FileName;
		

		int					m_SrcImageWidth;
		int					m_SrcImageHeight;
		int					m_SrcImageSize;
		int					m_ScrImageMaxCompressedSize;
		byte*				m_SrcImageBuffer;
		Handle				m_SrcImageCompressedBuffer;
		OSType				m_SrcPixelFormat;
		int					m_SrcBytesPerPixel;

		// parameters used by QuickTime
		Rect				m_SrcImgRect;
		GWorldPtr			m_theSrcGWorld;
		short				m_ResRefNum;			// QuickTime Movie Resource Ref number
		Movie				m_theMovie;
		Track				m_theTrack;
		Media				m_theMedia;

};



// ------------------------------------------------------------------------
// the current encoding session
// ------------------------------------------------------------------------
CQTVideoFileComposer*		g_pCurEncoder = NULL;
ServerVideoHandle_t			g_hEncodeSession = INVALID_VIDEO_HANDLE;
CVideoEncodeSessionParams	g_EncodeSessionParams;




// ------------------------------------------------------------------------
// global list of cached video files.  Maps unique server handle to
// the corresponding CCachedQTVideoFile object
// ------------------------------------------------------------------------
CUtlMap< ServerVideoHandle_t, CCachedQTVideoFile*, int >	g_VideoMap;

// Utility function for map used in g_VideoMap
static bool ServerVideoHandleLessFunc( const ServerVideoHandle_t &nArg0, const ServerVideoHandle_t &nArg1 )
{
	return ( nArg0 < nArg1 );
}



// ------------------------------------------------------------------------
// CConnectionInfo - object to manage an individual TCP connection
// ------------------------------------------------------------------------
struct CConnectionInfo
{
	public:
		CSocketConnection      *m_theConnection;
		int						m_EndPointIndex;
		CSocketMessageBuilder  *m_theDataPump;
		
		CConnectionInfo( CSocketConnection* theCon, int theIdx, CSocketMessageBuilder *theDataPump ) :
			m_theConnection( theCon ),
			m_EndPointIndex( theIdx ),
			m_theDataPump( theDataPump )
		{
		}

};



// ------------------------------------------------------------------------
// main() - where it all began...
// ------------------------------------------------------------------------
void main( int argc, char **argv )
{
	// allow only one copy this program to be running
	if ( g_ThisAppInstance.CheckForOtherRunningInstances() )
	{
		Plat_MessageBox( "SFM VideoCache", "Another Instance of the SFM VideoCache is already running!" );
		return;
	}

	InitCommandLineProgram( argc, argv );
	int nCurArg = 1;
	bool bRunServer = false;
	bool bDecodeTest = false;
	bool bEncodeTest = false;

	while ( ( nCurArg < argc ) )
	{
		char *nextParam = ( nCurArg < ( argc -1 ) ) ? argv[nCurArg+1] : NULL;
		bool nextParamData = ( nextParam != NULL && nextParam[0] != '-' );
		
		if ( V_stricmp( argv[nCurArg], "-decodetest" ) == 0 )
		{
			bDecodeTest = true;
		}
	
		if ( V_stricmp( argv[nCurArg], "-encodetest" ) == 0 )
		{
			bEncodeTest = true;
		}
	
		if ( V_stricmp( argv[nCurArg], "-server" ) == 0 )
		{	
			bRunServer = true;
		}
		
		if ( V_stricmp( argv[nCurArg], "-v" ) == 0 )
		{
			g_bVerbose = true;		
		}
		
		if ( V_stricmp( argv[nCurArg], "-?" ) == 0 )
		{
			PrintArgSummary();
		}
		
		if ( V_stricmp( argv[nCurArg], "-logdecode" ) == 0 )
		{
			g_LogDecodedFrames = true;
			g_DecodedFrameOutDir = ( nextParamData ) ? nextParam : NULL;
		}
		
		if ( V_stricmp( argv[nCurArg], "-logencode" ) == 0 )
		{
			g_LogEncodedFrames = true;
			g_EncodedFrameOutDir = ( nextParamData ) ? nextParam : NULL;
		}
		
			
		nCurArg++;
		if ( nextParamData ) nCurArg++;
	}
	argc -= ( nCurArg - 1 );
	argv += ( nCurArg - 1 );

	if ( bDecodeTest )
	{
		TestQuickTimeMovieDecoding();
	}

	if ( bEncodeTest )
	{
		TestQuickTimeMovieEncoding();
	}

	if ( !bRunServer && !bDecodeTest && !bEncodeTest )
	{
		// command line parameters after the options can be grabbed here
		// example for editing - a program which has one mandatory argument
		PrintArgSummary();
		printf( " the Argument is %s\n", argv[1] );
	}

	// Startup a TCP Server service and cache videos....
	if ( bRunServer )
	{
		g_VideoMap.SetLessFunc( ServerVideoHandleLessFunc );
		
		// run the server if we init ok
		if ( SetupQuicktime() && InitVideoServerMode() )
		{
			mainServerLoop();
		}			
			
		SocketLibShutdown();
		ShutdownQuicktime();
	}
	
}



void PrintArgSummary()
{
	printf( "VideoCache command line summary\n\n" );
	printf( "    -server	        Runs SFM VideoCaching server (normal usage)\n" );
	printf( "    -decodetest        Runs QuickTime H.264 Movie Frame Extraction Test\n" );
	printf( "    -encodetest        Runs QuickTime H.264 Movie Creation from frame sequence Test\n" );
	printf( "    -logdecode [path]  Output .BMP of decoded frames [to specifed path]\n" );
	printf( "    -logencode [path]  Output .BMP of encoded frames [to specifed path]\n" );
	printf( "    -v                 Display verbose event information\n" );
	printf( "    -?                 Prints this summary\n" );


}


// ------------------------------------------------------------------------
// 
// ------------------------------------------------------------------------
bool InitVideoServerMode()
{
	Vprintf( "InitVideoServerMode called\n" );

	SocketLibInit();

	AssertExitF( g_IPCConnection == NULL );

	g_IPCConnection = new CSocketConnection();
	g_IPCConnection->Init( CT_SERVER, SP_TCP );
	
	Vprintf ( "Listening for connection on port %d \n", (int) cSFMVidCachePort );
	if ( g_IPCConnection->Listen( cSFMVidCachePort, cMaxVidCacheConnections ) != SOCKET_SUCCESS ) return false;
	
	Vprintf ( "Listen returned code '%s' \n",  g_IPCConnection->GetLastErrorString() );
	
	// init list of cached video files
	g_VideoMap.RemoveAll();
	
	return true;

}


// ------------------------------------------------------------------------
// 
// ------------------------------------------------------------------------
void mainServerLoop()
{
	g_bRunning = true;
	
	int  nBytesReceved = 0;
	int  nRecvBufSize = 16 * 1024;
	byte* pRecvBuf = new byte[ nRecvBufSize ];

	SocketErrorCode_t status;
	SocketState_t	  state;

	Vprintf( " main app loop started \n ");
	CSocketMessageBuilder	DataPump;
	
	// signal other apps that we are in business
	g_AppStateEvent.Set();
	
	while ( g_bRunning )
	{
		// Sleep for 5ms to keep CPU usage low* to throttle down the rate at which we operate..	
		// sadly we are limited to waiting until the next thread quantum no matter what
		// need to replace this with a blocking socket
		ThreadSleep( 5 );

		// Can we accept any connections?
		int  nEndpointIdx = INVALID_ENDPOINT_INDEX;

		status = g_IPCConnection->TryAcceptIncomingConnection( &nEndpointIdx );
		if ( status == SOCKET_ERR_NO_INCOMING_CONNECTIONS )
		{
			// nobody wants to connect...
		}
		else if ( status == SOCKET_SUCCESS )
		{
			// attempt to establish a connection?
			Vprintf("* Connection Established on Endpoint %d\n", nEndpointIdx );
		}
		else if ( status == SOCKET_ERR_NO_AVAILABLE_ENDPOINTS )
		{
			// all our connections are in use?
			SLErrorMsg( "TryAcceptIncomingConnection - out of endpoints?", g_IPCConnection );
		}
		else
		{
			SLErrorMsg( "TryAcceptIncomingConnection", g_IPCConnection );
		}
		
		// now strobe through all the connected endpoints, and see if anything is happening...
		for ( int nEndpointIdx = 0; nEndpointIdx < cMaxVidCacheConnections; nEndpointIdx++ )
		{
			g_fStrobeStart = Plat_FloatTime();
			g_QTTimeUsed = 0.0f;
			
			state = g_IPCConnection->GetEndpointSocketState( nEndpointIdx );
			
			if ( state == SSTATE_CONNECTED )
			{
				bool bCanRead = false;
				status = g_IPCConnection->CanReadFromEndpoint( nEndpointIdx, &bCanRead );
				
				if ( status != SOCKET_SUCCESS )
				{
					SLErrorMsg( "CanReadFromEndpoint", g_IPCConnection );
				}
				
				if ( bCanRead )
				{
					// Vprintf( "Attempting read on endpoint %d \n", nEndpointIdx );
					nBytesReceved = 0;
					status = g_IPCConnection->ReadFromEndpoint( nEndpointIdx, pRecvBuf, nRecvBufSize, &nBytesReceved );
				
					if ( status == SOCKET_SUCCESS )
					{
						// Vprintf(" Success on read of %d bytes\n", nBytesReceved );
					
						if ( nBytesReceved > 0 )
						{
							// parse incoming message in RecvBuf...
							
							CConnectionInfo	ConInfo( g_IPCConnection, nEndpointIdx, &DataPump );
							DataPump.FeedData( pRecvBuf, nBytesReceved, &ProcessNetworkMessage, &ConInfo );
							
						}
						else 
						{
							// Empty data?  Shouldn't happen
							Eprintf( "error, empty data received\n" );
							Assert( false );
						}
					}
					else
					{
						SLErrorMsg( "ReadFromEndpoint", g_IPCConnection );
					
					}
				}
				else
				{
					// assume nothing in the buffer...
					// Vprintf("canRead on endpoint %d = false, state = connected\n", nEndpointIdx );
				}
			}
		}
		
		
	}
	
	// signal other apps that we are gone
	g_AppStateEvent.Reset();

	return;
}



 eVidCacheError_t CheckSessionId( CVidCmd *pCmd )
 {
	if ( g_SessionID == REMOTE_SESSION_ID_NONE ) 
	{
		return cVCE_NoChacheSession;
	}
	
	if ( g_SessionID != pCmd->GetSessionID() )
	{
		return cVCE_InvalidSessionID;		
	}
 
	return cVCE_NoErr;
 }
 
 
bool CheckVideoFrameSize( int width, int height )
{
	if ( width < cMinVideoFrameWidth || width > cMaxVideoFrameWidth ||
		 height < cMinVideoFrameHeight || height > cMaxVideoFrameHeight )
	{
		return false;
	}		 
	return true;
}

bool checkVideoFrameFormat( eVideoFrameFormat_t theFormat )
{
	return ( theFormat > cVFF_Undefined && theFormat < cVFF_Count );
};



 
 
// ------------------------------------------------------------------------
// 
// ------------------------------------------------------------------------
void ProcessNetworkMessage( const MessageHeader_t& header, const byte* message, void* userContext )
{
	// extract command from received TCP message...
	
	int msgSize = header.m_nLength;
	CConnectionInfo* ConInfo = ( CConnectionInfo* ) userContext;
	
	if ( msgSize < sizeof(CVidCmd) )
	{
		Vprintf ( "Error - unable to identify incoming msg packet, size = %d bytes\n", msgSize );
		return;		
	}
	
	CVidCmd* pCmd = ( CVidCmd* )	message;
	
	Vprintf( "Remote Command Received: " );
	
	switch ( pCmd->m_Command )
	{
		// request ack from video cache app
		case cVCC_Ping:
		{
			Vprintf( "PING\n");
			
			CVidCacheCmdAck	AckMsg;
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( &AckMsg, sizeof( AckMsg ) ),  SOCKET_SUCCESS ) ;
			
			break;
		}
		
		// request video cache app shutdown
		case cVCC_Quit:
		{
			// Don't send response packet because receiver may have already disconnected ....
			Vprintf( "QUIT\n" );
			g_bRunning = false;
			break;
		}

		// Received acknowledgment of previous communication
		case cVCC_Ack:
		{
			Vprintf( "ACK\n");
			break;
		}

		// Request to begin a caching session...
		case cVCC_BeginCacheSession:
		{
			Vprintf( "Begin Video Cache Session\n");
		
			CVidCacheCmdBeginCacheSession *theCmd = (CVidCacheCmdBeginCacheSession*) pCmd;

			CVideoCacheSessionInfo *theInfo = (CVideoCacheSessionInfo*) &(theCmd[1]);

			// Make sure we haven't already began a session			
			bool success = ( g_SessionID == REMOTE_SESSION_ID_NONE );	
			RemoteVideoSessionId_t id = ( success) ? ++g_SessionID : REMOTE_SESSION_ID_NONE;
			eVidCacheError_t err = ( success ) ? cVCE_NoErr : cVCE_CacheSessionOpen;
			
			// check session info
			
			if ( success )
			{
				if ( !CheckVideoFrameSize( theInfo->m_nFrameWidth, theInfo->m_nFrameHeight )  || !checkVideoFrameFormat( theInfo->m_FrameFormat ) )
				{
					success = false;
					err = cVCE_BadFormatData;				
				}
			}
			
			// Send acknowledgment
			CVidCacheCmdBeginCacheSessionResult	AckMsg( theCmd->GetLocalId(), id, success, err );
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, &AckMsg, sizeof(AckMsg) ),  SOCKET_SUCCESS ) ;

			// record video cache settings			
			if ( success)
			{
				g_SessionFrameInfo = *theInfo;
			}
			
			break;			
		}

		case cVCC_BeginCacheSessionResult:
		{
			// should never receive this command
			Vprintf( "*cVCC_BeginCacheSessionResult*\n");
			break;
		}
		
		// End cache session request
		case cVCC_EndCacheSession:
		{
			Vprintf( "End Video Cache Session\n");
		
			CVidCacheCmdEndCacheSession *theCmd = (CVidCacheCmdEndCacheSession*) pCmd;
			
			eVidCacheError_t err = CheckSessionId( theCmd );
			if ( err == cVCE_NoErr )
			{
				g_SessionID = REMOTE_SESSION_ID_NONE;		// can safely close session
				ZeroVar( g_SessionFrameInfo );
			}
			
			CVidCacheCmdAck  AckMsg( err );
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, &AckMsg, sizeof(AckMsg) ),  SOCKET_SUCCESS ) ;
			break;			
		}


		// Request to cache a file:		i0 = Local Id, i1 = FileNameLen,  [filename string]
		case cVCC_CacheFile:
		{
			Vprintf( "CACHE VIDEO FILE\n");
			CVidCacheCmdCacheFile* theCmd = (CVidCacheCmdCacheFile*) pCmd;
			
			int localHandle = theCmd->GetLocalId();
			int VidStrLen = theCmd->GetFileNameBufferLen();
			
			eVidCacheError_t err = CheckSessionId( pCmd );
			if ( err == cVCE_NoErr )
			{
				if ( VidStrLen < 2 || msgSize != (int) sizeof( CVidCacheCmdCacheFile ) + VidStrLen )
				{
					Eprintf( "Error in length of file name to cache\n " );
					err = cVCE_InvalidFileName;
				}
			}
			
			// no errors in the packet, so try and process the request
				
			char *VidFileName = (char*) message + sizeof( CVidCmd );
			bool success = false;
			bool found = false;
			bool created = false;
			ServerVideoHandle_t	 serverHandle = INVALID_VIDEO_HANDLE;
			CCachedQTVideoFile *pVidFile = NULL;

			if ( err == cVCE_NoErr )
			{
				// see if the file is cached already...
				for (int i = g_VideoMap.FirstInorder(); i != g_VideoMap.InvalidIndex(); i = g_VideoMap.NextInorder( i ) )
				{
					pVidFile =  g_VideoMap.Element( i );
					if ( pVidFile != NULL )
					{
						// file already cached?
						if ( V_stricmp( pVidFile->GetCachedQTFileName(), VidFileName ) == 0 )
						{
							serverHandle = g_VideoMap.Key( i );
							found = true;
							Vprintf( "Video File Already in Cache\n" );
							break;
						}
					}
				}
				
				if ( found == false )
				{
					Vprintf( "Caching Video file: %s\n", VidFileName );
					pVidFile = new CCachedQTVideoFile( VidFileName );
					if ( !pVidFile->IsActive() )
					{
						// unexpected error, don't use
						delete pVidFile;
						pVidFile = NULL;
						Vprintf( "Cache File Request Failed\n" );
					}
					else
					{
						// Add to global list
						created = true;
						g_LastServerHandleIssued++;
						serverHandle = g_LastServerHandleIssued;
						g_VideoMap.Insert( serverHandle, pVidFile );
						Vprintf( "File Successfully Cached\n" );
					}
				}
				success = created || found;
			}

			// Send our response...		
			CVidCacheCmdCacheFileResult		AckMsg( localHandle, success, err, serverHandle );

			int packetSize = sizeof( AckMsg );
			if ( success ) packetSize+= sizeof( CVideoFrameInfo );

			VerifyEquals( ConInfo->m_theDataPump->BeginSendPartialDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, packetSize, &AckMsg, sizeof(AckMsg) ) , SOCKET_SUCCESS );
			
			if ( success )
			{
				CVideoFrameInfo	videoInfo( pVidFile->GetQTMovieDuration(), pVidFile->GetFrameWidth(), pVidFile->GetFrameHeight() );
				Assert( videoInfo.m_nBitmapImageBytes == pVidFile->GetFrameDataSize() );
				
				VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, &videoInfo, sizeof(videoInfo) ),  SOCKET_SUCCESS );
				
				Vprintf("Video file Server Handle Returned = %d\n", serverHandle );
			}

			break;
		}
		
		// Cache file Result Status:	i0 = Local Id, i1 = Success bool, u2 = Server Handle, [BitMap Header]
		case cVCC_CacheFileResult:
		{
			Vprintf( "*cVCC_CacheFileResult* Unexpected\n");
			break;
		}
		
		// Request to stop using a file (no longer needed):  u0 = Server Handle
		case cVCC_UncacheFile:
		{
			Vprintf( "*cVCC_UnCacheFile*\n");
			
			CVidCacheCmdUncacheFile *theCmd = (CVidCacheCmdUncacheFile*) pCmd;
			ServerVideoHandle_t	 serverHandle = theCmd->GetServerHandle();

			bool success = false;
			int vidIdx = g_VideoMap.Find( serverHandle );
			if ( vidIdx != g_VideoMap.InvalidIndex() )
			{
				Eprintf( "Recevied Command to unchache unknown video file, handle = %d\n", serverHandle );
			}
			else
			{
				CCachedQTVideoFile* pVidFile =  g_VideoMap.Element( vidIdx );
				g_VideoMap.Remove( vidIdx );
				
				SAFE_DELETE( pVidFile );
			}
			
			// send back acknowledgment			
			CVidCacheCmdAck	AckMsg( success	);
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( &AckMsg, sizeof( AckMsg ) ),  SOCKET_SUCCESS ) ;
			
			break;
		}
		
		// Request to unload all cached files (no longer needed)
		case cVCC_UncacheAllFiles:
		{
			Vprintf( "*cVCC_UnCacheFile*\n");
			break;
		}
		
		case cVCC_RequestFrame:
		{
			Vprintf( "cVCC_RequestFrame\n");
			CVidCacheCmdRequestFrame* theCmd = (CVidCacheCmdRequestFrame*) pCmd;
			float frameTime = theCmd->GetFrameTime();
			ServerVideoHandle_t	 serverHandle = theCmd->GetServerHandle();
			Vprintf( "Requests Frame: Video # %d, Time T=%f\n", serverHandle, frameTime );
			
			bool sendfail = true;
			
			int vidIdx = g_VideoMap.Find( serverHandle );
			if ( vidIdx != g_VideoMap.InvalidIndex() )
			{
				CCachedQTVideoFile* pVidFile =  g_VideoMap.Element( vidIdx );
				sendfail = !pVidFile->SendFrameToRemoteConnection( ConInfo, frameTime, serverHandle );
			}
			
			if ( sendfail )
			{
				// report failure to the requester
				CVidCacheCmdRequestFrameResult	AckMsg( serverHandle, frameTime, false );
				VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, &AckMsg, sizeof(AckMsg) ),  SOCKET_SUCCESS ) ;
			}
			break;
		}
		case cVCC_RequestFrameResult:
		{
			Vprintf( "*cVCC_RequestFrameResult*  ?? \n");
			break;
		}
		
		
		// Begin a session to encode a movie:  i0 = Local Id, i1 = FileNameLen, [Video Encode Session Parameters] [filename string] 
		case cVCC_BeginEncodingSession:
		{
			Vprintf( "ENCODE VIDEO TO A FILE\n");
			CVidCacheCmdBeginEncodingSession* theCmd = (CVidCacheCmdBeginEncodingSession*) pCmd;
			
			int localHandle = theCmd->GetLocalId();
			int VidStrLen = theCmd->GetFileNameBufferLen();

			// command packet valid?			
			if ( VidStrLen < 2 || msgSize != (int) ( sizeof( CVidCacheCmdBeginEncodingSession ) + sizeof( CVideoEncodeSessionParams ) + VidStrLen ) )
			{
				Eprintf( "Error in length of cache file name\n " );
				Assert( false );
				break;
			}
			
			// Get additional Parameters
			CVideoEncodeSessionParams *theParams = (CVideoEncodeSessionParams*) ( (char*) message + sizeof( CVidCmd ) );
			char* VidFileName = (char*) message + sizeof( CVidCmd ) + sizeof( CVideoEncodeSessionParams );
			ServerVideoHandle_t	 serverHandle = INVALID_VIDEO_HANDLE;
			
			if ( g_pCurEncoder != NULL )
			{
				Eprintf( "Error - Already encoding a movie\n " );
				Assert( false );
				break;
			}
			
			g_pCurEncoder = new CQTVideoFileComposer();
			g_EncodeSessionParams = *theParams;

			bool  success = false;
			
			if ( g_pCurEncoder->CreateNewMovie( VidFileName ) )
			{
				g_pCurEncoder->SetMovieValues( theParams->m_VideoFrameImageWidth, theParams->m_VideoFrameImageHeight, theParams->m_VideoFPSRate  );

				g_pCurEncoder->SetSourceImageValues( theParams->m_VideoFrameImageWidth, theParams->m_VideoFrameImageHeight, theParams->m_VideoFrameFormat );
				
				g_pCurEncoder->BeginMovieCreation();
				
				success = true;
				g_LastServerHandleIssued++;
				g_hEncodeSession = g_LastServerHandleIssued;
			}
			
			// Send our response...		
			CVidCacheCmdBeginEncodingResult		AckMsg( localHandle, success, g_hEncodeSession );

			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( ConInfo->m_theConnection, ConInfo->m_EndPointIndex, &AckMsg, sizeof(AckMsg) ) , SOCKET_SUCCESS );
				
			Vprintf("Video file Encoding Session Handle Returned = %d\n", serverHandle );
			
			if ( success == false )
			{
				SAFE_DELETE( g_pCurEncoder );
				g_hEncodeSession = INVALID_VIDEO_HANDLE;
			}
			
			break;
		}

	
		case cVCC_BeginEncodingResult:
		{
			// should never receive this command
			Vprintf( "*cVCC_BeginEncodingResult*\n");
			break;
		}
		
		case cVCC_EncodeFrame:
		{
			Vprintf( "Append Frame to Movie being Encoded\n");
			
			CVidCacheCmdEncodeFrame *theCmd = (CVidCacheCmdEncodeFrame*) pCmd;
			ServerVideoHandle_t serverHandle = theCmd->GetServerHandle();
			int frameNum = theCmd->GetFrameNumber();
			bool succces = false;
			
			while( true )
			{
				if ( g_pCurEncoder == NULL ) 
				{
					Eprintf( "Received command to append frame to video while no encoding session was active" );
					break;
				}
				
				if ( g_hEncodeSession != theCmd->GetServerHandle() )
				{
					Eprintf( "Recevied command had wrong encode session handle\n" );
					break;
				}

				int imgBufSize = msgSize - sizeof( CVidCacheCmdEncodeFrame );
				if ( imgBufSize != g_pCurEncoder->GetFrameBufferSize() )
				{
					Eprintf( "ERROR - Expected Image data buffer of %d bytes, received %d bytes instead\n", g_pCurEncoder->GetFrameBufferSize(), imgBufSize );
					break;
				}
			

				void *pImageBuffer = (void*) &(theCmd[1]);
				
				g_pCurEncoder->AppendVideoFrameToMedia( theCmd->GetFrameNumber(), pImageBuffer );
				
				succces = true;
				break;
			}
			
			// send back acknowledgment			
			CVidCacheCmdEncodeFrameResult	AckMsg( serverHandle, frameNum, succces	);
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( &AckMsg, sizeof( AckMsg ) ),  SOCKET_SUCCESS ) ;
			
			break;
		}
		
		case cVCC_EncodeFrameResult:
		{
			// should never receive this command
			Vprintf( "*cVCC_EncodeFrameResult*\n");
			break;
		}
		

		// End an encoding sessions:		u0 = Server Handle		
		case cVCC_EndEncodingSession:
		{
			Vprintf( "End Encoding session\n" );
		
			CVidCacheCmdEndEncodingSession *theCmd = (CVidCacheCmdEndEncodingSession*) pCmd;
			ServerVideoHandle_t serverHandle = theCmd->GetServerHandle();
		
			if ( g_pCurEncoder == NULL ) 
			{
				Eprintf( "Received command to end encoding sessions when no encoding session was active" );
				break;
			}
			
			if ( g_hEncodeSession != theCmd->GetServerHandle() )
			{
				Eprintf( "Recevied command had wrong encode session handle\n" );
				break;
			}

			g_pCurEncoder->EndMovieCreation();
			g_pCurEncoder->SaveMovieToFile();
			
			CVidCacheCmdEndEncodingResult AckMsg( serverHandle, true );
			VerifyEquals( ConInfo->m_theDataPump->SendDataPacket( &AckMsg, sizeof( AckMsg ) ),  SOCKET_SUCCESS ) ;
		
		}
		
		// Result of encoding session end:	u0 = Server Handle, i1 = Success bool
		case cVCC_EndEncodingResult:
		{
			// should never receive this command
			Vprintf( "*cVCC_EndEncodingResult*\n");
			break;
		}
		
		
		default:
		{
			Eprintf("  Unknown Message received.  type = %d  overall size = %d \n", pCmd->m_Command, msgSize );
			break;
		}
	}
	
	float totalTime = Plat_FloatTime() - g_fStrobeStart;
	Vprintf ( "Total Time to process command  = %.2f ms   (%.2f QuickTime,  %.2f non-QT)\n", totalTime * 1000.0f, g_QTTimeUsed * 1000.0f, ( totalTime - g_QTTimeUsed ) * 1000.0f );

}




// ------------------------------------------------------------------------
// Error message handler for TCP server
// ------------------------------------------------------------------------
void SLErrorMsg( const char* callFunc, CSocketConnection* theConnection )
{
	nErrorMessagesEmitted++;

	if ( nMaxErrorMessages < 0 || nErrorMessagesEmitted <= nMaxErrorMessages )
	{
		Eprintf( "ERR - The Function %s returned %s - %s \n", callFunc, theConnection->GetLastErrorString(), theConnection->GetLastSystemErrorString() );
	}
}






// ------------------------------------------------------------------------
// functions to initialize and shut down QuickTime services
// ------------------------------------------------------------------------
bool SetupQuicktime()
{
	OSErr status;

    status = InitializeQTML( 0 ); 
    
    // if -2903 then quicktime not installed on this system
    if ( status == qtmlDllLoadErr )
    {
		Plat_MessageBox( "VideoCache ERROR", "ERROR: QuickTime is not installed on this system.  It is needed in order for the SFM Video Cache service to run" );
		return false;
    }
    
    if ( status == noErr )
    {
		status = EnterMovies();           // Initialize QuickTime Movie Toolbox
		Assert( status == noErr );
    }
    
	return ( status == noErr );
}



void ShutdownQuicktime()
{

       ExitMovies();                               // Terminate QuickTime  
       TerminateQTML();                            // Terminate QTML  
}




// ------------------------------------------------------------------------
// 
// todo - load entire movie into RAM
// 	
// EXTERN_API( OSErr )
// LoadMovieIntoRam( 
//   Movie       theMovie,
//   TimeValue   time,
//   TimeValue   duration,
//   long        flags);
//   
//   see http://www.mailinglistarchive.com/quicktime-api@lists.apple.com/msg00622.html
// 
// Preload is obvious; it corresponds to LoadMovieIntoRam. Cache hint is not so obvious; what it does is keep movie data in RAM after 
// it has been played (for looping). This corresponds to the keepInRam option to LoadMovieIntoRam.
// 
// If you use keepInRam, be sure to call LoadMovieIntoRam with the unkeepInRam and flushFromRam options when you're done with the movie, 
// so that the memory used will be freed.
// 
// Note that in MoviePlayer, you could only set preload options per-track (there was a “Movie” category, but you could not set preload 
// options for it). So this actually corresponds to LoadTrackIntoRam. I find LoadMovieIntoRam more useful for my situation; obviously, 
// you should use whichever one of LoadMovieIntoRam, LoadTrackIntoRam, or LoadMediaIntoRam is appropriate for yours.
// 
// Preloading all of a movie is very expensive, especially if the movie is large (MacBreak takes about 20 seconds to load — that's forever 
// in user time). Use it only if you have to, and show a progress indicator if you do. If you can, preload sections at a time — I might, 
// for example, load 30 seconds every 1 second starting from file open.
// 
// Third, I suggest making sure that your QTMovieView is set to preserve aspect ratio. I don't know whether aspect ratio distortion has a
//  negative effect on QT performance — especially if the movie is being scaled anyway — but having this turned on can't hurt.
// ------------------------------------------------------------------------
CCachedQTVideoFile::CCachedQTVideoFile()
{
	Initialize();
}

CCachedQTVideoFile::CCachedQTVideoFile( const char* theQTMovieFileName )
{
	Initialize();
	CacheQTFile( theQTMovieFileName );
}


void CCachedQTVideoFile::Initialize()
{
	m_bActive	= false;
	m_pFileName = NULL;
	m_QTMovie	= NULL;
	m_MovieGWorld = NULL;
	
	m_QTMovieDuration = 0;
	m_QTMovieDurationinSec = 0.0f;
	
	ZeroMemory( &m_QTMovieRect, sizeof( m_QTMovieRect ) );
	ZeroMemory( &m_BitmapInfo, sizeof( m_BitmapInfo ) );
	
	m_BitMapData = NULL;
	m_BitMapDataSize = 0;
	m_bIsErrorFrame = false;
	m_nLastFrameTime = -11.1f;

}

CCachedQTVideoFile::~CCachedQTVideoFile()
{

	if ( m_BitMapData != NULL )
	{
		free( m_BitMapData );
	}

	if ( m_QTMovie )
	{
		DisposeMovie( m_QTMovie );
		m_QTMovie = NULL;
	
	}

	SetQTFileName( NULL );
}


// ------------------------------------------------------------------------
// 
// ------------------------------------------------------------------------
void CCachedQTVideoFile::SetQTFileName( const char* theQTMovieFileName )
{
	// delete old filename
	if ( m_pFileName != NULL )
	{
		delete[] m_pFileName;
		m_pFileName = NULL;
	}
	
	if ( theQTMovieFileName != NULL )
	{
		int sLen = V_strlen( theQTMovieFileName );
		AssertMsg( sLen > 0 && sLen < 255, "Bad FileName" );
		m_pFileName = new char[ sLen + 1 ];
		V_strcpy( m_pFileName, theQTMovieFileName );
	}
		
}


void CCachedQTVideoFile::CacheQTFile( const char* theQTMovieFileName )
{
	Assert ( !m_bActive && theQTMovieFileName != NULL );

	OpenQTMovie( theQTMovieFileName );

}


// ------------------------------------------------------------------------
// 
// ------------------------------------------------------------------------
void CCachedQTVideoFile::OpenQTMovie( const char* theQTMovieFileName )
{

    short	theFile = 0; 
    FSSpec	sfFile; 
    char	fullPath[256];
	OSErr	status = 0;
     
    // Set graphics port 
    SetGWorld ( (CGrafPtr) GetNativeWindowPort( nil ), nil ); 

	SetQTFileName( theQTMovieFileName );
     
    strcpy ( fullPath, theQTMovieFileName);         // Copy full pathname  
    c2pstr ( fullPath );                            // Convert to Pascal string  
     
    status = FSMakeFSSpec( 0, 0L, (const unsigned char *)&fullPath[0], &sfFile );      // Make file-system specification record
    Assert( status == noErr );
     
    status = OpenMovieFile( &sfFile, &theFile, fsRdPerm) ;  // Open movie file 
    Assert( status == noErr );
    if ( status != noErr )
    {
		CloseMovieFile( theFile );
		SetQTFileName( NULL );
		Initialize();			// to-do  make a de_init function()
		m_bActive = false;
		return;
    }
    
    status = NewMovieFromFile ( &m_QTMovie, theFile, nil, nil, newMovieActive, nil);   // Get movie from file 
    Assert( status == noErr );
     
    status = CloseMovieFile (theFile);                     // Close movie file  
    Assert( status == noErr );

	// Now we need to extract the time info from the QT Movie 
	// Duration scale = 600 per second...
	m_QTMovieDuration = GetMovieDuration( m_QTMovie );
	m_QTMovieDurationinSec = float ( m_QTMovieDuration / 600.0 );

	// what size do we set the output rect to?
	// GetMovieBox( m_QTMovie, &m_QTMovieRect );

	m_QTMovieRect.top = 0;
	m_QTMovieRect.left = 0;
	m_QTMovieRect.right = g_SessionFrameInfo.m_nFrameWidth;
	m_QTMovieRect.bottom = g_SessionFrameInfo.m_nFrameHeight;
	

	// Sanity check...
	Assert( m_QTMovieRect.top == 0 && m_QTMovieRect.left == 0 && m_QTMovieRect.right >= 64 && m_QTMovieRect.right <= 1920 && 
			m_QTMovieRect.bottom >= 48 && m_QTMovieRect.bottom <= 1200 && m_QTMovieRect.right % 4 == 0 );

	// Setup a bitmap to store frames...
	
	// compute image buffer size	
	m_BitMapDataSize = 4 *  m_QTMovieRect.right * m_QTMovieRect.bottom;
	
	// Initialize bitmap info
	ZeroMemory( &m_BitmapInfo, sizeof( m_BitmapInfo ) );
	m_BitmapInfo.bmiHeader.biSize = sizeof( m_BitmapInfo.bmiHeader );
	m_BitmapInfo.bmiHeader.biWidth = (LONG) m_QTMovieRect.right;
	m_BitmapInfo.bmiHeader.biHeight = -1 * (LONG) m_QTMovieRect.bottom;
	m_BitmapInfo.bmiHeader.biPlanes = 1;
	m_BitmapInfo.bmiHeader.biBitCount = 32;
	m_BitmapInfo.bmiHeader.biCompression = BI_RGB;
	m_BitmapInfo.bmiHeader.biSizeImage = m_BitMapDataSize; 
	// the rest of the fields should be 0

	// create buffer to hold a single frame
	m_BitMapData = malloc( m_BitMapDataSize );
	
	// Setup the QuiuckTime Graphics World for the Movie
	status = QTNewGWorld( &m_MovieGWorld, k32BGRAPixelFormat, &m_QTMovieRect, nil, nil, 0 );
	Assert( status == noErr );

	SetMovieGWorld( m_QTMovie, m_MovieGWorld, nil );		

	m_bActive = true;

}



bool CCachedQTVideoFile::GetQTMovieSingleFrame( float targetTime )
{

	AssertMsg( m_bActive, "Frame Requested on Inactive Movie" );
	if ( !m_bActive ) return false;

	// Is it an invalid frame time?
	if ( targetTime < 0.0f || targetTime >= m_QTMovieDurationinSec + ( 1.0f / 600.0f ) )
	{
		GetErrorFrame();
		return false;
	}

	// did the movie frame time change?
	if ( targetTime == m_nLastFrameTime )
	{
		return true;
	}
	
	// Set the gamma correction
	PixMapHandle  thePixMap = GetGWorldPixMap( m_MovieGWorld );
	Assert( thePixMap != NULL );
	
// 	Fixed oldGamma = QTGetPixMapHandleGammaLevel( thePixMap );
// 	Fixed oldReqGamma = QTGetPixMapHandleRequestedGammaLevel( thePixMap );
	
	// AssignGamma( thePixMap, cDecodeGamma );
	
	OSErr Status = QTSetPixMapHandleRequestedGammaLevel( thePixMap, cDecodeGamma );
	NOTE_UNUSED( Status );
	Assert( Status == noErr );
	
// 	Fixed newGamma = QTGetPixMapHandleGammaLevel( thePixMap );
// 	Fixed newReqGamma = QTGetPixMapHandleGammaLevel( thePixMap );
	
	// Move the QT Movie to the desired frame
	SetMovieTimeValue( m_QTMovie, (TimeValue) ( targetTime * 600.0f + 0.49f ) );
	MoviesTask( m_QTMovie, 0 );		// Should this be 1ms and not 0?

// 	Fixed ActualGamma = QTGetPixMapHandleGammaLevel( thePixMap );
// 	Fixed ActualReqGamma = QTGetPixMapHandleRequestedGammaLevel( thePixMap );
// 	Vprintf( "    gamma:  old = %8.8x  set to = %8.8x  new = %8.8x  actual = %8.8x\n", oldGamma, cDecodeGamma, newGamma, ActualGamma );
// 	Vprintf( "Req gamma:  old = %8.8x  set to = %8.8x  new = %8.8x  actual = %8.8x\n", oldReqGamma, cDecodeGamma, newReqGamma, ActualReqGamma );

	// Now grab the frame...
	
	HDC theHDC = (HDC) GetPortHDC( (GrafPtr) m_MovieGWorld );
	HBITMAP theHBITMAP = (HBITMAP) GetPortHBITMAP( (GrafPtr) m_MovieGWorld );

	// create the bitmapinfo header information
	BITMAP bmp; 
	if ( !GetObject( theHBITMAP, sizeof(BITMAP), (LPSTR)&bmp) )
	{
		Assert( false );
		GetErrorFrame();
		return false;
	}

	Assert( bmp.bmWidth == m_QTMovieRect.right );
	Assert( bmp.bmBitsPixel == 32 );

	BITMAPINFO		tempInfo;
	V_memcpy( &tempInfo, &m_BitmapInfo, sizeof( tempInfo ) );

	// Retrieve the pixel bits (no color table) 
	if ( !GetDIBits( theHDC, theHBITMAP, 0, (WORD) bmp.bmHeight, m_BitMapData, &tempInfo, DIB_RGB_COLORS)) 
	{
		AssertMsg( false, "writeBMP::GetDIB error" );
		return false;
	}

	// are we logging out the results?
	if ( g_LogDecodedFrames )
	{
		char basefileName[ FILENAME_MAX ];
		char fileName2[ FILENAME_MAX ];
		
		V_FileBase( m_pFileName, basefileName, FILENAME_MAX );
		
		int  frameNo = (int) ( targetTime * 24.0f + 0.49f ) ;
		
		if ( g_DecodedFrameOutDir )
		{
			V_snprintf( fileName2, FILENAME_MAX, "%s\\%s-frame%4.4d.bmp", g_DecodedFrameOutDir, basefileName, frameNo );
		}
		else
		{
			V_snprintf( fileName2, FILENAME_MAX, "%s-frame%4.4d.bmp", basefileName, frameNo );
		}
		
		WriteCurrentFrameToBMPFile( fileName2 );
	}


	// Assert tempInfo and m_BitMapInfo agree

	m_bIsErrorFrame = false;
	m_nLastFrameTime = targetTime;
	
	return true;

}


bool CCachedQTVideoFile::SendFrameToRemoteConnection( CConnectionInfo* theConnection, float targetTime, ServerVideoHandle_t serverHandle )
{
	float startTime = Plat_FloatTime();

	if ( !GetQTMovieSingleFrame( targetTime ) )
	{
		Eprintf(" error in SendFrameToRemoteConnection->GetQTMovieSingleFrame\n" );
		return false;
	}
	g_QTTimeUsed = Plat_FloatTime() - startTime;
	
	// send the receive cached frame header
	CVidCacheCmdRequestFrameResult	AckMsg( serverHandle, targetTime, true );
	CVideoFrameInfo theHdr( targetTime, m_QTMovieRect.right, m_QTMovieRect.bottom );
	Assert( theHdr.m_nBitmapImageBytes == m_BitMapDataSize );

	uint32 totalSize = sizeof( AckMsg ) + sizeof( theHdr ) + m_BitMapDataSize;

	// Send the command packet, followed by the bitmap header
	VerifyEquals( theConnection->m_theDataPump->BeginSendPartialDataPacket( totalSize, &AckMsg, sizeof( AckMsg ) ), SOCKET_SUCCESS );
	VerifyEquals( theConnection->m_theDataPump->SendDataPacket( &theHdr, sizeof( theHdr ) ), SOCKET_SUCCESS );
	
	// send the actual bitmap bits
	VerifyEquals( theConnection->m_theDataPump->SendDataPacket( m_BitMapData, m_BitMapDataSize ), SOCKET_SUCCESS );

	Vprintf( "Image Sent: %dx%d (%d bytes)\n", m_QTMovieRect.right, m_QTMovieRect.bottom, totalSize );

	return true;

}



void CCachedQTVideoFile::WriteCurrentFrameToBMPFile( const char *theBMPFileName )
{
	Assert( theBMPFileName != NULL && V_strlen( theBMPFileName ) > 0 );
	Assert( m_bActive );
	
	WriteBufferToBMPFile( theBMPFileName, m_BitMapData, m_BitMapDataSize, &m_BitmapInfo.bmiHeader );

}



bool WriteBufferToBMPFile( const char *fileName, void *pixeBuffer, int pixelBufferSize, BITMAPINFOHEADER *infoHeader )
{
	Assert( fileName != NULL && V_strlen( fileName ) > 0 && infoHeader != NULL );

	bool success = false;
	
	// Create the .BMP file. 
	HANDLE theFile = INVALID_HANDLE_VALUE;
	theFile = CreateFile( fileName, GENERIC_READ | GENERIC_WRITE, (DWORD) 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, (HANDLE) NULL ); 
	if ( theFile == INVALID_HANDLE_VALUE )
	{
		Assert( false );
		goto error_out;
	}

	// Setup file header
	BITMAPFILEHEADER	hdr;

	hdr.bfType = 0x4d42; // 0x42 = "B" 0x4d = "M" 
	hdr.bfSize = (DWORD) ( sizeof( BITMAPFILEHEADER ) + sizeof( BITMAPINFOHEADER ) + pixelBufferSize );   	// Compute the size of the entire file. 
	hdr.bfReserved1 = 0; 
	hdr.bfReserved2 = 0; 
	hdr.bfOffBits = (DWORD) sizeof( BITMAPFILEHEADER ) + sizeof( BITMAPINFOHEADER ) ; 

	DWORD bytesWritten = 0;

	// Copy the BITMAPFILEHEADER into the .BMP file. 
	if ( !WriteFile( theFile, (LPVOID) &hdr, sizeof( BITMAPFILEHEADER ), &bytesWritten, NULL ) ) 
	{
		AssertMsg( false, ( "Error occured writing data to file %s\n", fileName ) );
		goto error_out;
	}
	Assert( bytesWritten == sizeof(hdr) );

	// Copy the BITMAPINFOHEADER into the .BMP file. 
	if ( !WriteFile( theFile, (LPVOID) infoHeader, sizeof( BITMAPINFOHEADER ), &bytesWritten, NULL ) ) 
	{
		AssertMsg( false, ( "Error occured writing data to file %s\n", fileName ) );
		goto error_out;
	}
	Assert( bytesWritten == sizeof( BITMAPINFOHEADER ) );

	// Write the pixel data into the .bmp file
	if ( !WriteFile( theFile, pixeBuffer, pixelBufferSize, &bytesWritten, NULL ) )
	{
		AssertMsg( false, ( "Error occured writing data to file %s\n", fileName ) );
		goto error_out;
	}
	Assert( bytesWritten == (DWORD) pixelBufferSize );
	
	success = true;

error_out:
	// close file and we are done
	if ( theFile != INVALID_HANDLE_VALUE )
	{
		if ( !CloseHandle( theFile ) )
		{
			Assert( false );
		}
	}

	return success;
}



void CCachedQTVideoFile::GetErrorFrame()
{
	if ( m_bIsErrorFrame ) return;

	// generate Error pattern;
	
	DWORD* pixels = (DWORD*) m_BitMapData;
	for ( int i = 0; i < ( m_BitMapDataSize >> 2 ); i++ )
	{
		pixels[i] = 0xFFFF00FF;
	}
	
	m_bIsErrorFrame = true;
}







// ------------------------------------------------------------------------
// CQTVideoFileComposer - Class to encapsulate the creation of a QuickTime
//   Movie from a sequence of uncompressed images and (future) audio samples
// ------------------------------------------------------------------------
CQTVideoFileComposer::CQTVideoFileComposer() :
	m_bMovieCreated( false ),
	m_bMovieConfigured( false ),
	m_bSourceConfigured( false ),
	m_bComposingMovie( false ),
	m_bMovieCompleted( false ),

	m_MovieFrameWidth( 0 ),
	m_MovieFrameHeight( 0 ),
	m_MovieRecordFPS( 0 ),
	m_FileName( NULL),
	
	m_SrcImageWidth( 0 ),
	m_SrcImageHeight( 0 ),
	m_ScrImageMaxCompressedSize( 0 ),
	m_SrcImageBuffer( NULL ),
	m_SrcImageCompressedBuffer( NULL ),
	m_SrcPixelFormat( 0 ),
	
	m_theSrcGWorld( NULL ),
	m_ResRefNum( 0 ),
	m_theMovie( NULL ),
	m_theTrack( NULL),
	m_theMedia( NULL )
{
	MacSetRect( &m_SrcImgRect, 0, 0, 0, 0 );
}




CQTVideoFileComposer::~CQTVideoFileComposer()
{
	if ( m_bComposingMovie )
	{
		Assert( false );
		EndMovieCreation();
	}

	SAFE_DELETE_ARRAY( m_FileName );
	SAFE_DELETE_ARRAY( m_SrcImageBuffer );
	
	if ( m_SrcImageCompressedBuffer != NULL )	
	{
		DisposeHandle( m_SrcImageCompressedBuffer );
		m_SrcImageCompressedBuffer = NULL;
	}
	
	if ( m_theSrcGWorld != NULL )
	{
		DisposeGWorld( m_theSrcGWorld );
		m_theSrcGWorld = NULL;
	}
	
}




bool CQTVideoFileComposer::CreateNewMovie( const char *fileName )
{
	AssertExitF( !m_bMovieCreated );

    FSSpec	sfFile; 
    char	fullPath[256];
	OSErr	status = 0;

	// create zero-byte windows file, so that CreateMovieFile Won't fail.
 	HANDLE hstat = CreateFile( fileName, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
 	AssertExitF( hstat != INVALID_HANDLE_VALUE );
 	CloseHandle( hstat );

	Sleep( 10 );	// let the filesystem update its buffers
     
	ZeroVar( fullPath );
	strcpy( fullPath, fileName );
    c2pstr ( fullPath );                            // Convert to Pascal string  
     
    status = FSMakeFSSpec( 0, 0L, (const unsigned char *)&fullPath[0], &sfFile );      // Make file-system specification record
    Assert( status == noErr );
	
	// todo - change movie type?
	OSType movieType = FOUR_CHAR_CODE('TVOD');

	status = CreateMovieFile( &sfFile, movieType, smCurrentScript,  createMovieFileDeleteCurFile | createMovieFileDontCreateResFile, &m_ResRefNum, &m_theMovie );
	m_bMovieCreated = ( status == noErr );

	return m_bMovieCreated;
}



void CQTVideoFileComposer::SetMovieValues( int width, int height, int timeIntervalFPS )
{
	AssertExit( m_bMovieCreated && !m_bMovieConfigured );
	AssertExit( width >= 16 && height >= 16 && timeIntervalFPS >= 1 && width <= 4096 && height <= 4096 );

	m_MovieFrameWidth = width;
	m_MovieFrameHeight = height;

	m_MovieRecordFPS = timeIntervalFPS;

	m_theTrack = NewMovieTrack( m_theMovie, FixRatio( width, 1 ), FixRatio( height, 1 ), kNoVolume );
	AssertExit( GetMoviesError() == noErr );
	
	m_theMedia = NewTrackMedia( m_theTrack, VideoMediaType, m_MovieRecordFPS, NULL, 0 );
	AssertExit( GetMoviesError() == noErr );

	m_bMovieConfigured = true;
}

void CQTVideoFileComposer::SetSourceImageValues( int srcWidth, int srcHeight, eVideoFrameFormat_t srcImageFormat )
{
	AssertExit( m_bMovieCreated && !m_bSourceConfigured );
	AssertExit( srcWidth >= 16 && srcHeight >= 16 && srcWidth <= 4096 && srcHeight <= 4096 );
	AssertExit( srcImageFormat > cVFF_Undefined && srcImageFormat < cVFF_Count );

	m_SrcPixelFormat = ( srcImageFormat == cVFF_R8G8B8A8_32Bit ) ? k32BGRAPixelFormat :
					   ( srcImageFormat == cVFF_R8G8B8_24Bit ) ? k24BGRPixelFormat : 0;
	m_SrcBytesPerPixel =  ( srcImageFormat == cVFF_R8G8B8A8_32Bit ) ? 4 :
					      ( srcImageFormat == cVFF_R8G8B8_24Bit ) ? 3 : 0;

	m_SrcImageWidth = srcWidth;
	m_SrcImageHeight = srcHeight;
	m_SrcImageSize = srcWidth * srcHeight * m_SrcBytesPerPixel;
	AssertExit( m_SrcImageSize > 0 );
	
	MacSetRect( &m_SrcImgRect, 0, 0, m_SrcImageWidth, m_SrcImageHeight );
	
	// Setup the QuiuckTime Graphics World for incoming frames of video
	OSErr status = QTNewGWorld( &m_theSrcGWorld, m_SrcPixelFormat, &m_SrcImgRect, nil, nil, 0 );
	Assert( status == noErr );


	PixMapHandle  thePixMap = GetGWorldPixMap( m_theSrcGWorld );
	Assert( thePixMap != NULL );

//	AssignGamma( thePixMap, cEncodeGamma );
	
	OSErr Status = QTSetPixMapHandleGammaLevel( thePixMap, cEncodeGamma);
	NOTE_UNUSED( Status );
	Assert( Status == noErr );
	
	status = GetMaxCompressionSize(	thePixMap, &m_SrcImgRect, 0, codecMaxQuality, kH264CodecType, 
									(CompressorComponent)anyCodec, (long*) &m_ScrImageMaxCompressedSize );
	AssertExit( status == noErr );
	AssertExit( m_ScrImageMaxCompressedSize > 0 );

	// allocated buffers for the uncompressed and compressed images
	m_SrcImageBuffer = new byte[ m_SrcImageSize ];

	m_SrcImageCompressedBuffer = NewHandle( m_ScrImageMaxCompressedSize );

	m_bSourceConfigured = true;
}


void CQTVideoFileComposer::BeginMovieCreation()
{
	AssertExit( m_bMovieCreated && m_bMovieConfigured && m_bSourceConfigured && !m_bComposingMovie );
	
	OSErr status = BeginMediaEdits( m_theMedia );
	AssertExit( status == noErr );
	
	m_bComposingMovie = true;
}


void CQTVideoFileComposer::AppendVideoFrameToMedia( int frameNo, void *ImageBuffer )
{
	AssertExit( m_bComposingMovie && !m_bMovieCompleted );
	AssertExit( ImageBuffer != NULL );
	
	if ( g_LogEncodedFrames )
	{
	
		char basefileName[ FILENAME_MAX ];
		char fileName2[ FILENAME_MAX ];
		
		V_FileBase( m_FileName, basefileName, FILENAME_MAX );
		
		int  frameNo = g_EncodedFrameSequenceCount ;
		
		if ( g_EncodedFrameOutDir )
		{
			V_snprintf( fileName2, FILENAME_MAX, "%s\\%s-ENCframe%4.4d.bmp", g_EncodedFrameOutDir, basefileName, frameNo );
		}
		else
		{
			V_snprintf( fileName2, FILENAME_MAX, "%s-ENCframe%4.4d.bmp", basefileName, frameNo );
		}
		
		g_EncodedFrameSequenceCount++;
		
		BITMAPINFOHEADER theHeader;
		ZeroVar( theHeader );
		
		theHeader.biSize = sizeof( theHeader );
		theHeader.biWidth = m_MovieFrameWidth;
		theHeader.biHeight = -1 * m_MovieFrameHeight;
		theHeader.biPlanes = 1;
		theHeader.biBitCount = m_SrcBytesPerPixel * 8;
		theHeader.biCompression = BI_RGB;
		
		WriteBufferToBMPFile( fileName2, ImageBuffer, m_SrcImageSize, &theHeader );
	
	}

	PixMapHandle  thePixMap = GetGWorldPixMap( m_theSrcGWorld );
	Assert( thePixMap != NULL );

	// AssignGamma( thePixMap, cEncodeGamma );
	OSErr Status = QTSetPixMapHandleGammaLevel( thePixMap, cEncodeGamma);
	NOTE_UNUSED( Status );
	Assert( Status == noErr );
	
	LockPixels( thePixMap );

	// Get the HBITMAP of our GWorld
	HBITMAP theHBITMAP = (HBITMAP) GetPortHBITMAP( (GrafPtr) m_theSrcGWorld );

	// retrieve the bitmap info header information
	BITMAP bmp; 
	if ( !GetObject( theHBITMAP, sizeof(BITMAP), (LPSTR)&bmp) )
	{
		Assert( false );
	}

	AssertExit( bmp.bmWidth == m_SrcImageWidth && bmp.bmHeight == m_SrcImageHeight && bmp.bmBitsPixel == 8 * m_SrcBytesPerPixel );

	// copy our frame into the bitmap
	
	int  srcStride = m_SrcImageWidth * m_SrcBytesPerPixel;
	
	for ( int y = 0; y < m_SrcImageHeight; y++ )
	{
		byte *pDest = (byte*) ( ( (byte*)bmp.bmBits ) + bmp.bmWidthBytes * y );
		byte *pSrc  = ( (byte*) ImageBuffer )  + srcStride * y;
		memcpy( pDest, pSrc, srcStride );
	}

	// allocate a handle which CompressImage will resize...
	CodecType	 theCodec = kH264CodecType;
	ImageDescriptionHandle theImageDesc = (ImageDescriptionHandle) NewHandle(4);

	// compress the single image
 	OSErr status = CompressImage( thePixMap, &m_SrcImgRect, codecMaxQuality,
 								  theCodec, theImageDesc, *m_SrcImageCompressedBuffer );
	AssertExit( status == noErr );

	status = AddMediaSample( m_theMedia, m_SrcImageCompressedBuffer, 0,	(**theImageDesc).dataSize, 1 ,	
								(SampleDescriptionHandle) theImageDesc, 1,	0, NULL );
	Assert( status == noErr );

	// free up dynamic resources
	UnlockPixels( thePixMap );
	DisposeHandle( (Handle) theImageDesc );
}


	
void CQTVideoFileComposer::EndMovieCreation()
{
	AssertExit( m_bComposingMovie && !m_bMovieCompleted );

	OSErr status = InsertMediaIntoTrack( m_theTrack, 0, 0, GetMediaDuration( m_theMedia ), fixed1 );
	Assert( status == noErr );
	
	short resID = movieInDataForkResID;
	
	status =  AddMovieResource( m_theMovie, m_ResRefNum, &resID, NULL );
	Assert( status == noErr );

	// free our resources
	DisposeHandle( m_SrcImageCompressedBuffer );
	m_SrcImageCompressedBuffer = NULL;
	
	DisposeGWorld( m_theSrcGWorld );
	m_theSrcGWorld = NULL;
	
	m_bMovieCompleted = true;
}

void CQTVideoFileComposer::SaveMovieToFile() 
{
	AssertExit( m_bMovieCompleted );

	// todo: check on Disposing of theMovie and theMedia
	if ( m_ResRefNum != 0 )
	{
		CloseMovieFile( m_ResRefNum );
		Assert( GetMoviesError() == noErr );
		m_ResRefNum = 0;
	}
	
// 	if ( m_theMovie != NULL )
// 	{
// 		DisposeMovie( m_theMovie );
// 		OSErr status = GetMoviesError();
// 		Assert( status == noErr );
// 		m_theMovie = NULL;
// 	}
// 	
// 	if ( m_theMedia != NULL )
// 	{
// 		DisposeTrackMedia( m_theMedia );
// 		OSErr status = GetMoviesError();
// 		Assert( status == noErr );
// 		m_theMedia = NULL;
// 		m_theTrack = NULL;
// 	}

	m_bComposingMovie = false;


}
	
	



void TestQuickTimeMovieDecoding()
{
	if ( !SetupQuicktime() )
	{
		return;
	}
	
	char*   testMovieFile = "D:\\sfm\\main\\content\\tf_movies\\elements\\sessions\\mtt_spy.cache\\40e9c337-8037-4d95-bf83-7396801ac607.mov";
	
	CCachedQTVideoFile*	theMovie = new CCachedQTVideoFile( testMovieFile );

	theMovie->GetQTMovieSingleFrame( 0.0f );
	theMovie->WriteCurrentFrameToBMPFile( "d:\\testQT-001.bmp" );

	theMovie->GetQTMovieSingleFrame( theMovie->GetQTMovieDuration() / 2.0f );
	theMovie->WriteCurrentFrameToBMPFile( "d:\\testQT-002.bmp" );

	theMovie->GetQTMovieSingleFrame( theMovie->GetQTMovieDuration() );
	theMovie->WriteCurrentFrameToBMPFile( "d:\\testQT-003.bmp" );

	theMovie->GetQTMovieSingleFrame( theMovie->GetQTMovieDuration() * 0.6666667f );
	theMovie->WriteCurrentFrameToBMPFile( "d:\\testQT-004.bmp" );

	theMovie->GetQTMovieSingleFrame( theMovie->GetQTMovieDuration() * 0.3333333f );
	theMovie->WriteCurrentFrameToBMPFile( "d:\\testQT-005.bmp" );
	
	delete theMovie;

	ShutdownQuicktime();

}





// Encoding unit test
void TestQuickTimeMovieEncoding()
{
	Vprintf( "Running H.264 Encoding test\n" );

	if ( !SetupQuicktime() )
	{
		return;
	}

	// video parameters
	int		sWidth = 1280;
	int		sHeight = 720;

	// can't support resizing.. right now..
	int		vWidth = sWidth;
	int		vHeight = sHeight;
	
	int		vFPS = 24;
	int		vDuration = 10;
	
	char	*vOutputFile = "d:\\testmovie2.mov";
	
	DWORD	*sBuffer = new DWORD[ sWidth * sHeight ];
	
	CQTVideoFileComposer	*newMovie = new CQTVideoFileComposer();
	
	Vprintf( "Creating test movie file %s \nSource Resolution = %d x %d\nMovie Resolution = %d x %d\nDuration %d seconds at %d FPS  ( %d frames)\n", vOutputFile, sWidth, sHeight, vWidth, vHeight, vDuration, vFPS, vDuration*vFPS );
	
	newMovie->CreateNewMovie( vOutputFile );
	newMovie->SetMovieValues( vWidth,  vHeight, vFPS );
	newMovie->SetSourceImageValues( sWidth, sHeight, cVFF_R8G8B8A8_32Bit );
	
	newMovie->BeginMovieCreation();
	
	int	 numMovieFrames = vDuration * vFPS;
	
	for ( int frame = 0; frame < numMovieFrames; frame++ )
	{
		Vprintf( "." );
	
		float  theTime = (float) frame / (float) vFPS;
		
		GenerateTestFrame( sBuffer, sWidth, sHeight, frame, theTime );
		newMovie->AppendVideoFrameToMedia( frame, sBuffer );
	}

	Vprintf( "!" );
	newMovie->EndMovieCreation();
	newMovie->SaveMovieToFile();
	
	delete newMovie;

	Vprintf( "\n" );

	ShutdownQuicktime();
	
}


inline void GenBox( DWORD *vBuffer, const int &vWidth, const int &vHeight, const int &x1, const int &y1, const int &x2, const int &y2, const DWORD &boxColor )
{
	for ( int y = y1; y <= y2; y++ )
	{
		for ( int x = x1; x <= x2; x++ )
		{
			vBuffer[ y * vWidth + x ] = boxColor;
		}
	}
}



Color_t VTLeft[] = {	{ 240, 10, 10, 255 },		// red
						{ 220, 20, 230, 255 } ,
						{ 15, 235, 10, 255  } ,		// green
						{ 146, 45, 80, 255 } ,
						{ 22,  238, 250, 255 } ,
						{ 230, 240, 20, 255 } ,
						{ 18, 12, 234, 255 } ,		// blue
						{ 95, 160, 178, 255 } };



// generate a test video frame
// background color - left side clicks, right side lerps
// spinning line moves around
// boxes move
// need state?
void GenerateTestFrame( DWORD *vBuffer, int vWidth, int vHeight, int frame, float theTime )
{
	int x, y;

	
	
	// reset background color

	// left half
	int  i = (int) ( theTime / 2.0f );
	
	int col = VTLeft[ i % 8 ].GetRawColor();
	
	for  ( y = 0; y < vHeight; y++ )
	{
		for ( x = 0; x < vWidth / 2; x++ )
		{
			vBuffer[ y * vWidth + x ] = col;
		}
	}
	
	// right half
	col = Color( int( 128 + 127 * sin( theTime ) ), int( 255 * cos ( theTime ) ), int( 128 - 127 * cos( theTime) ) ).GetRawColor();
	
	for  ( y = 0; y < vHeight; y++ )
	{
		for ( x = vWidth / 2; x < vWidth;  x++ )
		{
			vBuffer[ y * vWidth + x ] = col;
		}
	}

	// box objects...
	int w = vWidth * 0.125f;
	x = w + ( ( frame * 2 ) % ( vWidth - 2*w ) );
	int h = vHeight * 0.25f;
	y = vHeight / 2;
	
	GenBox( vBuffer, vWidth, vHeight, x, y, x+w, y+h, 0xFF00FF00 );
}



