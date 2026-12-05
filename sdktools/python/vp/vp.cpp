//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose: Main Valve Python Module
//          Initializes all Valve DLLs
//			Any other Python modules that need Valve DLLs should import
//			this module (vp) first
//
//=============================================================================


// Windows includes
#define WIN32_LEAN_AND_MEAN
#include <windows.h>


// Python includes
#include <Python.h>


// Valve includes
#include "inputsystem/iinputsystem.h"
#include "appframework/tier3app.h"
#include "filesystem_init.h"
#include "filesystem.h"
#include "datacache/idatacache.h"
#include "datacache/imdlcache.h"
#include "datamodel/idatamodel.h"
#include "datamodel/dmelement.h"
#include "dmserializers/idmserializers.h"
#include "istudiorender.h"
#include "vphysics_interface.h"
#include "movieobjects/idmemakefileutils.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystem_config.h"
#include "p4lib/ip4.h"
#include <vgui/IVGui.h>


#include "ValvePython/ValvePython.h"


// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


//-----------------------------------------------------------------------------
//
// Python App to initialize Valve DLLs
//
//-----------------------------------------------------------------------------
class CValvePythonApp : public CSteamAppSystemGroup
{
	typedef CSteamAppSystemGroup BaseClass;

public:
	CValvePythonApp()
	: m_pAppFactory( NULL )
	, m_bShaderAPI( false )
	{}

	CreateInterfaceFn Factory() { return GetFactory(); }

	// Methods of IAppSystemGroup
	virtual bool Create();
	virtual bool PreInit();
	virtual int Startup();
	virtual int Main() { return 1; }
	void Shutdown();
	virtual void PostShutdown();
	virtual void Destroy() {}

	virtual const char *GetAppName() { return "Python"; }
	virtual bool AppUsesReadPixels() { return false; }

	bool GetShaderAPI() const { return m_bShaderAPI; }

	// The vp module only uses it's own app factory when started up and no other app factory already has things registered
	CreateInterfaceFn m_pAppFactory;

protected:
	HWND Create3DWindow( char const *pTitle, bool bWindowed, int nWidth, int nHeight );

	// Need shaderapi
	bool m_bShaderAPI;
};


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CValvePythonApp::Create()
{
	AppSystemInfo_t appSystems[] = 
	{
		{ "inputsystem.dll",		INPUTSYSTEM_INTERFACE_VERSION },
		{ "materialsystem.dll",		MATERIAL_SYSTEM_INTERFACE_VERSION },
		{ "vstdlib.dll",			PROCESS_UTILS_INTERFACE_VERSION },
		{ "studiorender.dll",		STUDIO_RENDER_INTERFACE_VERSION },
		{ "vphysics.dll",			VPHYSICS_INTERFACE_VERSION },
		{ "datacache.dll",			DATACACHE_INTERFACE_VERSION },
		{ "datacache.dll",			MDLCACHE_INTERFACE_VERSION },
		{ "datacache.dll",			STUDIO_DATA_CACHE_INTERFACE_VERSION },
		{ "p4lib.dll",				P4_INTERFACE_VERSION },
		{ "", "" }	// Required to terminate the list
	};

	AddSystem( GetDefaultDmeMakefileUtils(), DMEMAKEFILE_UTILS_INTERFACE_VERSION );

	AddSystems( appSystems );

	IMaterialSystem *pMaterialSystem = reinterpret_cast< IMaterialSystem * >( FindSystem( MATERIAL_SYSTEM_INTERFACE_VERSION ) );
	if ( !pMaterialSystem )
	{
		Error( "No MaterialSystem" );
		return false;
	}

	const char *pszShaderAPI = "shaderapiempty.dll";

	PyObject *pBuiltInMod = PyImport_ImportModule( "__main__" );
	if ( pBuiltInMod )
	{
		PyObject *pBuiltInDict = PyModule_GetDict( pBuiltInMod );
		if ( pBuiltInDict )
		{
			PyObject *pValveShaderAPI = PyDict_GetItemString( pBuiltInDict, "__valve_shaderapi__" );
			if ( pValveShaderAPI && PyInt_Check( pValveShaderAPI ) && PyInt_AsLong( pValveShaderAPI ) != 0 )
			{
				m_bShaderAPI = true;
				pszShaderAPI = "shaderapidx9.dll";
			}
		}
	}

	pMaterialSystem->SetShaderAPI( pszShaderAPI );

	return true;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
bool CValvePythonApp::PreInit()
{
	CreateInterfaceFn pFactory = GetFactory();

	if ( !ValvePythonInit( pFactory ) )
		return false;

	if ( !SetupSearchPaths( NULL, false, true ) )
	{
		Warning( "ValvePython: SetupSearchPaths Failed\n" );
		return false;
	}

	if ( g_pInputSystem )
	{
		g_pInputSystem->EnableMessagePump( false );
	}

	return true;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
int CValvePythonApp::Startup()
{
	if ( BaseClass::Startup() < 0 )
		return -1;

	if ( g_pMaterialSystem )
	{
		g_pMaterialSystem->ModInit();

		// Create an invisible window for materialsystem
		if ( m_bShaderAPI )
		{
			MaterialVideoMode_t mode;
			g_pMaterialSystem->GetDisplayMode( mode );

			void *hWnd = Create3DWindow( "Valve3DWindow", true, mode.m_Width, mode.m_Height );

			MaterialSystem_Config_t config;
			config = g_pMaterialSystem->GetCurrentConfigForVideoCard();
			config.SetFlag( MATSYS_VIDCFG_FLAGS_WINDOWED, true );
			config.SetFlag( MATSYS_VIDCFG_FLAGS_RESIZING, true );
//			config.m_nAASamples = 1;

			/*
			//
			// Enable this code to limit the size of the offscreen buffer
			// otherwise the buffer will be as big as the user's screen
			//

			config.SetFlag( MATSYS_VIDCFG_FLAGS_LIMIT_WINDOWED_SIZE, true );
			// Limit the window size to a width of 1/3 the width of the screen and the full height
			const int nLimitWidth = max( 512, mode.m_Width / 3 );
			const int nLimitHeight = max( 512, mode.m_Height );
			config.m_WindowedSizeLimitWidth = nLimitWidth;
			config.m_WindowedSizeLimitHeight = nLimitHeight;
			// Store them someplace because doesn't appear a way to query from materialsystem or shaderapi once you set
			*/

			if ( !g_pMaterialSystem->SetMode( hWnd, config ) )
			{
				Error( "Cannot configure materialsystem\n" );
				return -1;
			}

			g_pMaterialSystem->OverrideConfig( config, false );
		}
	}

	if ( g_pDataCache )
	{
		g_pDataCache->SetSize( 64 * 1024 * 1024 );
	}

	return 0;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CValvePythonApp::Shutdown()
{
	if ( g_pMaterialSystem )
	{
		g_pMaterialSystem->ModShutdown();
	}

	BaseClass::Shutdown();
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CValvePythonApp::PostShutdown()
{
	ShutdownDataModel();
	DisconnectDataModel();

	DisconnectTier3Libraries();
	DisconnectTier2Libraries();
	DisconnectTier1Libraries();
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
HWND CValvePythonApp::Create3DWindow( char const *pTitle, bool bWindowed, int nWidth, int nHeight )
{
	WNDCLASSEX wc;
	memset( &wc, 0, sizeof( wc ) );
	wc.cbSize		 = sizeof( wc );
	wc.style         = CS_OWNDC | CS_DBLCLKS;
	wc.lpfnWndProc   = DefWindowProc;
	wc.hInstance     = (HINSTANCE)GetAppInstance();
	wc.lpszClassName = "Valve001";
	wc.hIcon		 = NULL;
	wc.hIconSm		 = wc.hIcon;

	RegisterClassEx( &wc );

	// Note, it's hidden
	DWORD style = WS_POPUP | WS_CLIPSIBLINGS;

	if ( bWindowed )
	{
		// Give it a frame
		style |= WS_OVERLAPPEDWINDOW;
		style &= ~WS_THICKFRAME;
	}

	// Never a max box
	style &= ~WS_MAXIMIZEBOX;

	RECT windowRect;
	windowRect.top		= 0;
	windowRect.left		= 0;
	windowRect.right	= nWidth;
	windowRect.bottom	= nHeight;

	// Compute rect needed for that size client area based on window style
	AdjustWindowRectEx( &windowRect, style, FALSE, 0 );

	// Create the window
	HWND hWnd = CreateWindow( wc.lpszClassName, pTitle, style, 0, 0, 
		windowRect.right - windowRect.left, windowRect.bottom - windowRect.top, 
		NULL, NULL, (HINSTANCE)GetAppInstance(), NULL );

	if (!hWnd)
		return NULL;

	int nCenterX;
	int nCenterY;

	nCenterX = ( GetSystemMetrics(SM_CXSCREEN) - nWidth) / 2;
	nCenterY = ( GetSystemMetrics(SM_CYSCREEN) - nHeight) / 2;
	nCenterX = ( nCenterX < 0 ) ? 0: nCenterX;
	nCenterY = ( nCenterY < 0 ) ? 0: nCenterY;

	SetWindowPos( hWnd, NULL, nCenterX, nCenterY, 0, 0,
		SWP_NOSIZE | SWP_NOZORDER /* | SWP_SHOWWINDOW | SWP_DRAWFRAME*/ );

	return hWnd;
}


//-----------------------------------------------------------------------------
// Static instance of Python App
//-----------------------------------------------------------------------------
DEFINE_WINDOWED_STEAM_APPLICATION_OBJECT( CValvePythonApp );


//-----------------------------------------------------------------------------
// Python DLL initialization function.  Must be named the same name
// as the module with the prefix "init".
//-----------------------------------------------------------------------------
PyMODINIT_FUNC
initvp(void)
{
	// Set up the app instance
	// Apparently, Python cannot return the current hinstance?
	SetAppInstance( GetModuleHandle( NULL ) );

	// Tell ApplicationFramework to use VPROJECT to find dlls
	FileSystem_UseVProjectBinDir( true );

	// Register all Python commands in this module
	CValvePythonCommand::Register( "vp" );

	// Register shutdown function for exit
	PyObject *pVpMod = PyImport_ImportModule( "vp" );
	PyObject *pAtExitMod = PyImport_ImportModule( "atexit" );
	if ( pVpMod && pAtExitMod )
	{
		PyObject *pVpDict = PyModule_GetDict( pVpMod );
		PyObject *pAtExitDict = PyModule_GetDict( pAtExitMod );
		if ( pVpDict && pAtExitDict )
		{
			PyObject *pVpAtExit = PyDict_GetItemString( pVpDict, "AtExit" );
			PyObject *pAtExitRegister = PyDict_GetItemString( pAtExitDict, "register" );
			if ( pVpAtExit && PyCallable_Check( pVpAtExit ) && pAtExitRegister && PyCallable_Check( pAtExitRegister ) )
			{
				PyObject *pArgs = PyTuple_New( 1 );
				PyTuple_SetItem( pArgs, 0, pVpAtExit );
				PyObject_CallObject( pAtExitRegister, pArgs );
			}
		}
	}
}



//-----------------------------------------------------------------------------
// Do we need to shutdown the app system?
//-----------------------------------------------------------------------------
bool s_bShutdown = false;


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PYTHON_COMMAND( GetAppFactory, METH_NOARGS, "Get the AppSystems Factory" )
{
	if ( __s_ApplicationObject.m_pAppFactory )
		return PyCObject_FromVoidPtr( __s_ApplicationObject.m_pAppFactory, NULL );

	// See if Maya already has an appFactory to use
	CreateInterfaceFn factory = ValvePythonAppFactory( "GetMayaAppFactory" );
	if ( factory )
	{
		__s_ApplicationObject.m_pAppFactory = factory;
		ValvePythonInit( factory );
	}
	else
	{
		s_bShutdown = true;

		__s_ApplicationObject.m_pAppFactory = __s_ApplicationObject.Factory();
		__s_SteamApplicationObject.Startup();

	}

	return PyCObject_FromVoidPtr( __s_ApplicationObject.m_pAppFactory, NULL );
}


//-----------------------------------------------------------------------------
// Any Python commands can go here... nothing yet but a simple example
//-----------------------------------------------------------------------------
PYTHON_COMMAND( Help, METH_VARARGS, "Print help about the vp module" )
{
	Msg( "vp - ValvePython module is meant as the main python module\n"
		"that loads the Valve DLLs.  Currently no commands are defined\n"
		"but any command can be added that uses the Valve libs\n\n" );

	return Py_BuildValue( "i", 0 );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static PyObject *s_pPySpewFunc = NULL;
enum SpewRedirect_t
{
	kNone,
	kSpewToPython,
	kPythonToSpew
};
static SpewRedirect_t s_nSpewRedirectType = kNone;
static int s_nLoggingListenerPushCount = 0;

//-----------------------------------------------------------------------------
// Function called at python shutdown (atexit)
//-----------------------------------------------------------------------------
PYTHON_COMMAND( AtExit, METH_VARARGS, "Called by python to shutdown things atexit" )
{
	if ( s_bShutdown )
	{
		__s_SteamApplicationObject.Shutdown();
		s_bShutdown = false;
	}

	if ( s_pPySpewFunc )
	{
		Py_DecRef( s_pPySpewFunc );
		s_pPySpewFunc = NULL;
	}

	Py_RETURN_NONE;
}

class CPythonLoggingListener : public ILoggingListener
{
public:
	virtual void Log( const LoggingContext_t *pContext, const tchar *pMessage )
	{
#ifdef _DEBUG
		Plat_DebugString( pMessage );
#endif

		if ( s_pPySpewFunc && PyCallable_Check( s_pPySpewFunc ) )
		{
			PyObject *pMsgObj = PyString_FromString( pMessage );
			PyObject *pArgs = PyTuple_New( 1 );
			PyTuple_SetItem( pArgs, 0, pMsgObj );
			PyObject_CallObject( s_pPySpewFunc, pArgs );
		}
		else
		{
			printf( "%s", pMessage );
		}
	}
};

static CPythonLoggingListener s_PythonLoggingListener;
static CNonFatalLoggingResponsePolicy s_NonFatalLoggingResponsePolicy;

//-----------------------------------------------------------------------------
// Helper Python Function To Redirect Python IO to Spew, Whatever Spew might be
//-----------------------------------------------------------------------------
PYTHON_COMMAND( Msg, METH_VARARGS, "Sends passed string to Valve's spew function" )
{
	char *pchMsg = NULL;

	if ( !PyArg_ParseTuple( pArgs, "s", &pchMsg ) ) 
		return NULL;

	if ( s_nLoggingListenerPushCount > 0 )
	{
		printf( "%s", pchMsg );
	}
	else
	{
		Msg( "%s", pchMsg );
	}

	Py_RETURN_NONE;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PYTHON_COMMAND( PythonToSpew, METH_VARARGS, "Redirect python stdout to Valve's spew function.  NOTE: Removes any previous SpewToPython connection" )
{
	if ( s_nSpewRedirectType == kSpewToPython )
	{
		Msg( "Warning: PythonToSpew called by SpewToPython already redirecting spew to Python\n" );
	}

	s_nSpewRedirectType = kPythonToSpew;

	// Forget the user specified python spew function
	if ( s_pPySpewFunc )
	{
		Py_DecRef( s_pPySpewFunc );
		s_pPySpewFunc = NULL;
	}

	if ( s_nLoggingListenerPushCount > 0 )
	{
		-- s_nLoggingListenerPushCount;

		// Restore saved logging state if this is the last balanced call to PythonToSpew()
		if ( s_nLoggingListenerPushCount == 0 )
		{	
			LoggingSystem_PopLoggingState();
		}
	}

	// Redirect python stdout & stderr to Valve spew function
	PyRun_SimpleString(
		"import vp\n"
		"import sys\n"
		"class StdoutCatcher:\n"
		"\tdef write(self, str):\n"
		"\t\tvp.Msg(str)\n"
		"class StderrCatcher:\n"
		"\tdef write(self, str):\n"
		"\t\tvp.Msg(str)\n"
		"sys.stdout = StdoutCatcher()\n"
		"sys.stderr = StderrCatcher()\n" );

	Py_RETURN_NONE;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PYTHON_COMMAND( SpewToPython, METH_VARARGS, "Redirect Valve's spew output to a python function.  NOTE: Removes any previous PythonToSpew connection" )
{
	PyObject *pPySpewFunc = NULL;

	if ( !PyArg_ParseTuple( pArgs, "O:GrabSpew", &pPySpewFunc ) )
		return NULL;

	if ( !PyCallable_Check( pPySpewFunc ) )
		return NULL;

	if ( s_nSpewRedirectType == kPythonToSpew )
	{
		Msg( "Warning: SpewToPython called but PythonToSpew already redirecting Python stdout to Valve spew\n" );
	}

	s_nSpewRedirectType = kSpewToPython;

	// Restore python stdout & stderr to what they were when python started
	PyRun_SimpleString(
		"import sys\n"
		"sys.stdout = sys.__stdout__\n"
		"sys.stderr = sys.__stderr__\n" );

	// Set up the user specified python spew function
	Py_IncRef( pPySpewFunc );
	if ( s_pPySpewFunc )
	{
		Py_DecRef( s_pPySpewFunc );
	}

	s_pPySpewFunc = pPySpewFunc;

	// Save the old Valve spew function and install the python spew function
	if ( s_nLoggingListenerPushCount == 0 )
	{
		LoggingSystem_PushLoggingState();
		LoggingSystem_RegisterLoggingListener( &s_PythonLoggingListener );
		LoggingSystem_SetLoggingResponsePolicy( &s_NonFatalLoggingResponsePolicy );
	}
	
	++ s_nLoggingListenerPushCount;

	Py_RETURN_NONE;
}


//-----------------------------------------------------------------------------
// Returns True if Valve ShaderAPI graphics are enabled, False otherwise
//-----------------------------------------------------------------------------
PYTHON_COMMAND( GetShaderAPI, METH_NOARGS, "Returns True if Valve ShaderAPI graphics are enabled, False otherwise" )
{
	return PyBool_FromLong( __s_ApplicationObject.GetShaderAPI() );
}