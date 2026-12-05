//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: header for IFM video cache system controller
//
// $Header: $
// $NoKeywords: $
//===========================================================================//

#ifndef VIDEOCACHECTRL_H
#define VIDEOCACHECTRL_H

#ifdef _WIN32
#pragma once
#endif

#include "materialsystem/itexture.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/materialsystemutil.h"

#include "videocache/videomaterialdefs.h"
#include "videocache/videocachecommands.h"


// -----------------------------------------------------------------------
// Forward declares
// -----------------------------------------------------------------------
class IProcess;
class CSocketConnection;
class CSocketMessageBuilder;
class CIFMVideoCacheController;

// -----------------------------------------------------------------------
// Global Functions
// -----------------------------------------------------------------------
void InitVideoCacheSystem();
void ShutdownVideoCacheSystem();


class CRemoteVideoFrameMaterial :  public ITextureRegenerator
{
	public:
		CRemoteVideoFrameMaterial( CIFMVideoCacheController *videoController, int width, int height, eVideoFrameFormat_t format );
		~CRemoteVideoFrameMaterial();
	
 		// Inherited from ITextureRegenerator
 		virtual void	RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect );
 		virtual void	Release();

		// called by CQTRemoteMaterial, doesn't actually have to match IRemoteVideoMaterial interface
		
		bool			IsInitialized()						{ return ( m_pVideoCacheController != NULL ); }
		bool			IsCachedVideoAvailable()			{ return m_bCachedVideoConnected; }
		
		bool			TryConnectToCachedVideoFile( const char* videoFileName, ServerVideoHandle_t &videoHandle, float &videoDuratin );
		bool			DisconnectFromCachedVideo( ServerVideoHandle_t videoHandle );
		
		bool			SyncRequestCachedVideoFrame( ServerVideoHandle_t videoHandle, float theTime );

		IMaterial	   *GetVideoFrameMaterial()			{ return m_Material; }
		int				GetVideoFrameWidth()			{ return m_VideoFrameWidth; }
		int				GetVideoFrameHeight()			{ return m_VideoFrameHeight; }
		int				GetVideoFrameBufferSize()		{ return m_VideoFrameBufferSize; }
		byte		   *GetVideoFrameBuffer()			{ return m_VideoFrameBuffer; }
		
		eVideoFrameFormat_t GetVideoFrameBufferFormat()	{ return m_VideoFrameBufferFormat; }
		
		bool			GetVideoFrameTextureCoordRange( float &maxU, float &maxV );

		void			UpdateTextureBits();

	private:
		void			Reset();
		void			ResizeVideoBuffer( int newSize = -1 );
		int				GetPixelBytes( eVideoFrameFormat_t theFormat );
		
		// Initializes, shuts down the procedural texture
		void			CreateProceduralTexture( const char *pTextureName );
		void			DestroyProceduralTexture();

		// Initializes, shuts down the procedural material
		void			CreateProceduralMaterial( const char *pMaterialName );
		void			DestroyProceduralMaterial();
	
	
	
		CIFMVideoCacheController   *m_pVideoCacheController;		// the interface to the remote video cache/server
		bool						m_bCachedVideoConnected;		// indicates we have a working video connection at the moment

		int							m_VideoFrameWidth;				// width of the returned video images in pixels
		int							m_VideoFrameHeight;				// height of the returned video images in pixels
		byte					   *m_VideoFrameBuffer;				// buffer which holds the most recently accessed frame of video
		int							m_VideoFrameBufferSize;			// size of one frame of uncompressed video (bytes, 32-bit pixels)
		eVideoFrameFormat_t			m_VideoFrameBufferFormat;		// format the video frames are transmitted in

		CMaterialReference			m_Material;						// Ref to Material used for rendering the video frame
		CTextureReference			m_Texture;						// Ref to the renderable texture which contains the most recent video frame (in a sub-rect)

		KeyValues					*m_pVMTKeyValues;				// Keyvalues for the material

		float						m_TexCordU;						// Max U texture coordinate of the texture sub-rect which holds the video frame
		float						m_TexCordV;						// Max V texture coordinate of the texture sub-rect which holds the video frame

		char						m_TextureName[128];
		char						m_MaterialName[128];

};





class CIFMVideoCacheController
{
	public:
	
		CIFMVideoCacheController();
		~CIFMVideoCacheController();

		// connection control functions
		bool				StartupVideoCacheService();										// launches the remote video cache app
		bool				EstablishCacheConnection();										// establishes TCP connection with the video cache app
		bool				BeginVideoCacheSession( int videoWidth, int videoHeight );		// starts a cache session using a fixed image resolution
		bool				EndVideoCacheSession();											// ends the cache session (allows for changing of resolution in next session)
		bool				ShutdownVideoCacheService( bool shutdownService = true );		// closes the TCP connection and terminates the video cache app

		bool				IsVideoCacheAppRunning();				// checks to see if the video cache app is running on the system
		bool				IsVideoCacheAppReady();					// checks to see if the video cache app is running AND listening to commands 
		bool				IsVideoCacheConnected();				// checks to see if the TCP connection to the video cache app is working

		void				UpdateVideoCacheConnection();									// "heartbeat" function - check to see if TCP connection is lost (and attempts reconnect)
	
		bool				CmdConnectToRemoteVideoFile( const char *vidFileName, int localId, bool *success, ServerVideoHandle_t *serverHandle, float *videoDuration, float *videoFPS );
		bool				CmdDisconnectFromRemoteVideoFile( ServerVideoHandle_t serverHandle );
		bool				CmdRequestVideoFrame( ServerVideoHandle_t serverHandle, float frameTime );

		bool				CmdBeginEncodingSession( const char *vidFileName, int localId, ServerVideoHandle_t *serverHandle, CVideoEncodeSessionParams *SessionParams );
		bool				CmdAddFrameToEncodeSession( ServerVideoHandle_t serverHandle, int frameNo, byte *frameBuffer, int bufferLen );
		bool				CmdEndEncodingSession( ServerVideoHandle_t serverHandle );

		IMaterial		   *GetRemoteVideoMaterial();
		bool				GetRemoteVideoFrameSize( int &width, int &height );
		bool				GetRemoteVideoFrameTextureCoordRange( float &maxU, float &maxV );
		void			   *GetRemoteVideoFrameBuffer();
		int					GetRemoteVideoFrameBufferSize();
		eVideoFrameFormat_t	GetRemoteVideoFrameBufferFormat();
		
	private:
		void				SetExpectedFrameSize( int newSize );

		bool				IsVideoFileNameValid( const char *fileName );
	
		bool				m_bVideoCacheRunning;					// indicates the video cache service is running on the users machine
		bool				m_bWaitingForVideoCacheOnline;			// indicates the video cache has started but has not signalled that it is initialized yet
		bool				m_bVideoCacheConnected;					// indicates we have a valid TCP connection to video cache
		bool				m_bVideoCacheSessionActive;				// indicates we are in a video caching session

		IProcess		   *m_pVidCacheAppProcess;
		
		CRemoteVideoFrameMaterial	*m_pVideoFrameMaterial;

		CSocketConnection		*m_pIPCConnection;
		CSocketMessageBuilder	*m_pDataPump;

		RemoteVideoSessionId_t	m_ActiveCacheSession;

		ServerVideoHandle_t	m_CurrentVideoFrameHandle;
		float				m_CurrentVideoFrameTime;
		
		int					m_nCacheProcessLaunchAttempts;
		double				m_fLaunchTime;

		// constants to control video cache app behavior
		static const int	cMAXCacheLaunchAttempts = 3;			// Max number of times to attempt to launch the Video Cache APP Process

		static const int	cMINLaunchAttemptIntervalMS = 200;		// Minimum time in MS that must elapse between video cache launch attempts
		static const int	cMSDelayToAllowCacheInit = 80;			// Minimum time in MS that must pass before checking to see if the Video Cache app is running

		static const int	cMSDelayToAllowCacheReady = 300;		// Minimum time in MS that must pass before checking to see if the Video Cache app is ready to communicate

		static const int	cIPCTimeoutMSValue = 400000;			// timeout value in MS for hearing back from the video cache app
																	// in Debug use a large number because you may be in the debugger
																	// in release, set it to 100ms or less
																	
		static const int	cMaxNonVideoBufferSize = 512;			// size of receive buffer for a command excluding actual video data																	

};

// static const int	cMinVideoFrameWidth = 16;				// Minimum video frame width supported
// static const int	cMinVideoFrameHeight = 16;				// Minimum video frame height supported
// static const int	cMaxVideoFrameWidth = 2048;				// Maximum video frame width supported
// static const int	cMaxVideoFrameHeight = 2048;			// Maximum video frame height supported

extern CIFMVideoCacheController*  g_pVideoCacheCtrl;


#endif // VIDEOCACHECTRL_H