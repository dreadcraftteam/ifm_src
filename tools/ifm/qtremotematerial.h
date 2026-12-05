//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
//  QtRemoteMaterial.h
// 
//  Purpose: 
//
//=============================================================================

#pragma once

#ifndef QTREMOTEMATERIAL_H
#define QTREMOTEMATERIAL_H

#include "materialsystem/materialsystemutil.h"
#include "videocache/iremotevideomaterial.h"

#include "videocache/videocachecommands.h"
#include "../tools/ifm/videocachectrl.h"


//-----------------------------------------------------------------------------
// Class used to access a remotely served video
//   Individual frames are served up in either a ready to render material
//   or a raw pixel buffer
//-----------------------------------------------------------------------------
class CRemoteVideoMaterial : public IRemoteVideoMaterial 
{
	public:
		CRemoteVideoMaterial( CIFMVideoCacheController *videoController );
		~CRemoteVideoMaterial();

		// inherited from IRemoteVideoMaterial
		
		virtual void				Release();
		
		virtual bool				IsInitialized()						{ return ( m_pVideoCacheController != NULL ); }
		virtual	bool				IsRemoteVideoAvailable();
		virtual bool				IsConnectedToRemoteVideo()			{ return m_bCachedVideoConnected; }	

		virtual bool				ConnectToRemoteVideo( const char* videoFileName );
		virtual bool				GetRemoteVideoFrame( float theTime );
		virtual bool				DisconnectFromRemoteVideo();

		virtual const char		   *GetRemoteVideoFileName()			{ return m_VideoFileName; }
		virtual float				GetRemoteVideoDuration()			{ return m_VideoDuration; }
		virtual float				GetRemoteVideoFPS()					{ return m_VideoFPS; }
		virtual float				GetLastFrameTime()					{ return m_CurrentVideoFrameTime; }

		virtual IMaterial		   *GetRemoteVideoFrameMaterial();
		virtual bool				GetRemoteVideoFrameSize( int &width, int &height );
		virtual bool				GetRemoteVideoFrameTextureCoordRange( float &maxU, float &maxV );

		virtual void			   *GetRemoteVideoFrameBuffer();
		virtual int					GetRemoteVideoFrameBufferSize();
		virtual eVideoFrameFormat_t	GetRemoteVideoFrameBufferFormat();

	private:
		void						Reset();
		void						SetFileName( const char *theFileName );

		CIFMVideoCacheController   *m_pVideoCacheController;		// the interface to the remote video cache/server

		char					   *m_VideoFileName;					// video file to access/connect to
		
		ServerVideoHandle_t			m_bVideoCacheHandle;				// handle on the remote cache of the selected video file 
		
		bool						m_bCachedVideoConnected;			// indicates we have a working video connection at the moment, and m_pVideoCacheController is not NULL
		
		float						m_VideoDuration;					// duration of the video file in seconds
		float						m_VideoFPS;							// FPS the remote video is encoded at
		float						m_CurrentVideoFrameTime;			// playback time value for the current video frame
	
};


#endif	// QTREMOTEMATERIAL_H
