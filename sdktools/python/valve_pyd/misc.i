//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
//
//
//=============================================================================


#ifndef MISC_I
#define MISC_I

%include "../swig_common/swig_common.i"
%valve_module( misc, "Stuff that isn't bug enough to be in a seprate module" )

%{
#include "filesystem.h"
#include "Color.h"
%}

//
// Color.h
//

%ignore Color::operator[]( int );
%ignore Color::operator[]( int ) const;
%ignore Color::operator=( const Color & );

%extend Color {
	PyObject *__str__()
	{
		return PyString_FromFormat( "< %d, %d, %d, %d >", $self->r(), $self->g(), $self->b(), $self->a() );
	}
}

%include "Color.h"


//
// Filesystem used to be in its own but conflicted with Hamish's filesystem.py
//

// There are some isssues with Debug builds, do ignore this for now
%ignore AsyncRead;
%immutable FileAsyncRequest_t::pszFilename;
%immutable FileAsyncRequest_t::pData;
%immutable FileAsyncRequest_t::pszPathID;
%immutable g_pFullFileSystem;

%import "appframework.i"

%include "filesystem.h"

%extend IFileSystem
{
	PyObject *RelativePathToFullPath( const char *szRelPath, const char *szPathID = NULL )
	{
		char szFullPath[ MAX_PATH ];

		if ( g_pFullFileSystem->RelativePathToFullPath( szRelPath, szPathID, szFullPath, sizeof( szFullPath ) ) )
		{
			return PyString_FromString( szFullPath );
		}

		return PyString_FromString( szRelPath );
	}

	PyObject *FullPathToRelativePath( const char *szFullPath )
	{
		char szRelPath[ MAX_PATH ];

		if ( g_pFullFileSystem->FullPathToRelativePath( szFullPath, szRelPath, sizeof( szRelPath ) ) )
		{
			return PyString_FromString( szRelPath );
		}

		return PyString_FromString( szFullPath );
	}
}

%pythoncode %{
import os

def RelativePathToFullPath( relPath ):
	return os.path.normpath( g_pFullFileSystem.RelativePathToFullPath( relPath ) )

def FullPathToRelativePath( fullPath ):
	return os.path.normpath( g_pFullFileSystem.FullPathToRelativePath( fullPath ) )
%}

#endif // MISC_I
