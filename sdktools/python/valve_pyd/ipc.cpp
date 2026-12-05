//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Example functions which get exposes in python
//
// NOTE: Uses SWIG and SWIG reads header files, so functions need to be
//		 declared in the header and the header needs to be processed by
//		 a swig.i file
//
//=============================================================================


// Windows headers
#include <Windows.h>


// Python headers
#include <Python.h>


// Valve headers
#include "tier1/utlbuffer.h"
#include "valve_ipc_win32.h"


// Local headers
#include "ipc.h"


// Last include file
#include "memdbgon.h"


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
Client::Client( const char *szServerName )
: CValveIpcClientUtl( szServerName )
{
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
Client::~Client()
{
	Disconnect();
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Client::ExecuteCommand( const char *pCommand )
{
	CUtlBuffer cmd;
	cmd.PutString( pCommand );
	CUtlBuffer res;
	res.SetBufferType( true, false );
	res.EnsureCapacity( 2 * MAX_PATH );
	res.PutChar( '\0' );
	res.SeekPut( CUtlBuffer::SEEK_HEAD, 0 );

	if ( !m_hClientPipe )
	{
		Connect();
	}

	if ( !CValveIpcClientUtl::ExecuteCommand( cmd, res ) )
		return Py_None;

	return PyString_FromString( reinterpret_cast< char * >( res.Base() ) );
}
