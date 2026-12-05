//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose:
//
//=============================================================================

#ifndef VALVEIPC_H
#define VALVEIPC_H

#ifdef SWIG
#define SWIG_DOC( x ) %feature( "docstring" ) x
#else // SWIG
#define SWIG_DOC( x )
#endif // SWIG


class CValveIpcClient;


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
SWIG_DOC( \
	"IPC (Inter-Process Communication) Client Class\n" \
	"\n" \
	"USAGE:\n" \
	"\n" \
	"import vs.ipc\n" \
	"ipc = vs.ipc.Client( \"ENGINE_IPC_SERVER\" )\n" \
	"ipc.ExecuteCommand( \"bot\" )\n" \
	"\n" \
	"NOTE: Start the game with +\"sv_cheats 1\" +ipc_console_enable\n" \
	)
class Client : public CValveIpcClientUtl
{
public:
	Client( const char *szServerName );
	SWIG_DOC( "Create a client to talk to the specified server, e.g. ENGINE_IPC_SERVER" )

	virtual ~Client();

	PyObject *ExecuteCommand( const char *pCommand );
	SWIG_DOC( "Send the specified command to the server." )
};


#endif // VALVEIPC_H
