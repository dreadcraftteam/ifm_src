//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// SWIG: ipc
//
//=============================================================================


#ifndef IPC_I
#define IPC_I


%include "../swig_common/swig_common.i"
%valve_module( ipc, "Classes for IPC (Interprocess Communication)" )

%{
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include "tier1/utlbuffer.h"
#include "cguid.h"
#include "rpc.h"
#include "valve_ipc_win32.h"
#include "../ipc.h"     // Compile happens in subdir
%}

%warnfilter(401) Client;

%include "ipc.h"


#endif // IPC_I
