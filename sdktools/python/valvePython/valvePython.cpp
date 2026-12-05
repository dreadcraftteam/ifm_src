//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose: Valve Python Library
//
//=============================================================================


// Valve includes
#include "appframework/tier3app.h"
#include "ValvePython/ValvePython.h"
#include "tier1/fmtstr.h"
#include "filesystem.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Statics
//-----------------------------------------------------------------------------
CValvePythonCommand *CValvePythonCommand::s_pFirstFactory = NULL;
CUtlVector< PyMethodDef > CValvePythonCommand::s_pyMethodDefs;

//-----------------------------------------------------------------------------
// Macros to get quoted string of the Python version used to compile lib
//-----------------------------------------------------------------------------
#define _QUOTEME( x ) #x
#define QUOTEME( x ) _QUOTEME( x )
#define PY_DOT_VER QUOTEME( PY_MAJOR_VERSION ## . ## PY_MINOR_VERSION )


//-----------------------------------------------------------------------------
// Call instead of Py_Initialize(), it will call Py_Initialize() after doing
// a sanity check and possible repair of the PYTHONHOME environment variable
//-----------------------------------------------------------------------------
void Valve_Py_Initialize()
{
	char szPath0[ MAX_PATH ];
	char szPath1[ MAX_PATH ];
	char szPythonHome[ MAX_PATH ];

	const char *pszWikiURL = "https://intranet.valvesoftware.com/wiki/index.php/Debugging_For_Artists_and_Animators";

	size_t nCount = 0;

	// First check to see if PYTHONHOME makes sense, if it does, do nothing all set
	if ( getenv_s< MAX_PATH >( &nCount, szPythonHome, "PYTHONHOME" ) == 0 && nCount > 0 )
	{
		Q_FixSlashes( szPythonHome );
		Q_ComposeFileName( szPythonHome, "Lib\\site-packages\\sitecustomize.py", szPath0, sizeof( szPath0 ) );
		if ( g_pFullFileSystem->FileExists( szPath0 ) )
		{
			goto exit_ok;
		}
	}

	// PYTHONHOME wasn't set or made no sense...
	// See if VTOOLS is set, if it is then things should be easy to find
	if ( getenv_s< MAX_PATH >( &nCount, szPath0, "VTOOLS" ) == 0 && nCount > 0 )
	{
		Q_FixSlashes( szPath0 );
		Q_ComposeFileName( szPath0, "python\\" PY_DOT_VER "\\Lib\\site-packages\\sitecustomize.py", szPath1, sizeof( szPath1 ) );
		if ( g_pFullFileSystem->FileExists( szPath1 ) )
		{
			Q_ComposeFileName( szPath0, "python\\" PY_DOT_VER, szPath1, sizeof( szPath1 ) );
			if ( g_pFullFileSystem->FileExists( szPath1 ) )
			{
				_fullpath( szPythonHome, szPath1, sizeof( szPythonHome ) );
				Py_SetPythonHome( szPythonHome );
				Warning( "Invalid PYTHONHOME, deduced from %s as %s\nSee Wiki To Fix: %s\n",
					"VTOOLS", szPythonHome, pszWikiURL );
				goto exit_ok;
			}
		}
	}

	// Using VTOOLS failed miserably, see if we can manage to guess using VPROJECT
	const char *ppszVPROJECT_TEST_DIRS[] =
	{
		"..\\..\\..\\tools\\python\\" PY_DOT_VER,
		"..\\..\\tools\\python\\" PY_DOT_VER
	};

	if ( getenv_s< MAX_PATH >( &nCount, szPath0, "VPROJECT" ) == 0 && nCount > 0 )
	{
		Q_FixSlashes( szPath0 );

		for ( int i = 0; i < ARRAYSIZE( ppszVPROJECT_TEST_DIRS ); ++i )
		{
			Q_ComposeFileName( szPath0, ppszVPROJECT_TEST_DIRS[ i ], szPath1, sizeof( szPath1 ) );
			Q_ComposeFileName( szPath1, "\\Lib\\site-packages\\sitecustomize.py", szPythonHome, sizeof( szPythonHome ) );
			if ( g_pFullFileSystem->FileExists( szPythonHome ) && g_pFullFileSystem->FileExists( szPath1 ) )
			{
				_fullpath( szPythonHome, szPath1, sizeof( szPythonHome ) );
				Py_SetPythonHome( szPythonHome );
				Warning( "Invalid PYTHONHOME, deduced from %s as %s\nSee Wiki To Fix: %s\n",
					"VPROJECT", szPythonHome, pszWikiURL );
				goto exit_ok;
			}
		}
	}

	// VPROJECT... no go... Do the same thing by asking FileSystem
	g_pFullFileSystem->RelativePathToFullPath( ".", "GAME", szPath0, sizeof( szPath0 ) );
	Q_StripFilename( szPath0 );

	for ( int i = 0; i < ARRAYSIZE( ppszVPROJECT_TEST_DIRS ); ++i )
	{
		Q_ComposeFileName( szPath0, ppszVPROJECT_TEST_DIRS[ i ], szPath1, sizeof( szPath1 ) );
		Q_ComposeFileName( szPath1, "\\Lib\\site-packages\\sitecustomize.py", szPythonHome, sizeof( szPythonHome ) );
		if ( g_pFullFileSystem->FileExists( szPythonHome ) && g_pFullFileSystem->FileExists( szPath1 ) )
		{
			_fullpath( szPythonHome, szPath1, sizeof( szPythonHome ) );
			Py_SetPythonHome( szPythonHome );
			Warning( "Invalid PYTHONHOME, deduced from %s as %s\nSee Wiki To Fix: %s\n",
				"Valve:FileSystem", szPythonHome, pszWikiURL );
			goto exit_ok;
		}
	}

	// Filesystem ... no go, look for it by examing directories on the PATH
	if ( getenv_s( &nCount, NULL, 0, "PATH" ) == 0 && nCount > 0 )
	{
		char *pszPATH = reinterpret_cast< char * >( stackalloc( nCount * sizeof( char ) ) );
		if ( pszPATH && getenv_s( &nCount, pszPATH, nCount, "PATH" ) == 0 && nCount )
		{
			CUtlVector< char * > outStrings;
			Q_SplitString( pszPATH, ";", outStrings );
			for ( int i = 0; i < outStrings.Count(); ++i )
			{
				Q_FixSlashes( outStrings[ i ] );
				Q_ComposeFileName( outStrings[ i ], "..\\python\\" PY_DOT_VER "\\Lib\\site-packages\\sitecustomize.py", szPath0, sizeof( szPath0 ) );
				if ( g_pFullFileSystem->FileExists( szPath0 ) )
				{
					Q_ComposeFileName( outStrings[ i ], "..\\python\\" PY_DOT_VER, szPath0, sizeof( szPath0 ) );
					if ( g_pFullFileSystem->FileExists( szPath0 ) )
					{
						_fullpath( szPythonHome, szPath0, sizeof( szPythonHome ) );
						Py_SetPythonHome( szPythonHome );
						Warning( "Invalid PYTHONHOME, deduced from %s as %s\nSee Wiki To Fix: %s\n",
							"PATH", szPythonHome, pszWikiURL );
						goto exit_ok;
					}
				}
			}
		}
	}

	Warning( "Invalid PYTHONHOME, couldn't deduce\nSee Wiki To Fix: %s\n",
		pszWikiURL );

exit_ok:
	Py_Initialize();
}


//-----------------------------------------------------------------------------
// Sets things up so python will print to Valve's "Spew" system
//-----------------------------------------------------------------------------
void PythonToSpew()
{
	PyRun_SimpleString(
		"import vp\n"
		"vp.PythonToSpew()\n" );
}


//-----------------------------------------------------------------------------
// Registers all PYTHON_COMMAND's in this DLL
//-----------------------------------------------------------------------------
void CValvePythonCommand::Register( char *pModuleName )
{
	s_pyMethodDefs.RemoveAll();

	for( CValvePythonCommand *pValvePythonCommand = s_pFirstFactory; pValvePythonCommand; pValvePythonCommand = pValvePythonCommand->m_pNextFactory )
	{
		pValvePythonCommand->Register( s_pyMethodDefs );
	}

	// Add NULL Terminator
	PyMethodDef &pyMethodDef = s_pyMethodDefs[ s_pyMethodDefs.AddToTail() ];
	pyMethodDef.ml_name = NULL;
	pyMethodDef.ml_meth = NULL;
	pyMethodDef.ml_flags = 0;
	pyMethodDef.ml_doc = NULL;

	Py_InitModule( pModuleName, s_pyMethodDefs.Base() );
}


//-----------------------------------------------------------------------------
// Adds the PYTHON_COMMAND for this class instance to the passed list
//-----------------------------------------------------------------------------
void CValvePythonCommand::Register( CUtlVector< PyMethodDef > &pyMethodDefs )
{
	PyMethodDef &pyMethodDef = pyMethodDefs[ pyMethodDefs.AddToTail() ];

	pyMethodDef.ml_name = m_name.Get();
	pyMethodDef.ml_meth = m_pMeth;
	pyMethodDef.ml_flags = m_nFlags;
	pyMethodDef.ml_doc = m_doc.Get();
}


//-----------------------------------------------------------------------------
// Statics
//-----------------------------------------------------------------------------
CValvePythonSubModule *CValvePythonSubModule::s_pFirstFactory = NULL;

//-----------------------------------------------------------------------------
// Registers all Python Sub Modules in the DLL
//-----------------------------------------------------------------------------
void CValvePythonSubModule::Register( PyObject *pPackage )
{
	for( CValvePythonSubModule *pValvePythonSubModule = s_pFirstFactory; pValvePythonSubModule; pValvePythonSubModule = pValvePythonSubModule->m_pNextFactory )
	{
		char *pModuleName = const_cast< char * >( pValvePythonSubModule->m_name.Get() );

		CUtlString pydName( "_" );
		pydName += pModuleName;

		PyObject *pModule = PyImport_AddModule( pydName.Get() );
		if ( !pModule )
			continue;

		if( PyModule_AddObject( pPackage, const_cast< char * >( pModuleName ), pModule ) )
			continue;

		Py_INCREF( pModule );

		pValvePythonSubModule->m_pInitFunc();
	}
}


//-----------------------------------------------------------------------------
// Registers all Python Sub Modules in the DLL
//-----------------------------------------------------------------------------
void CValvePythonSubModule::FullRegister( PyObject *pPackage )
{
	// This expects that all of the sub modules are linked into the current binary module
	// and called _<module>.
	// This does a PyImport_AddModule() because the modules should already exist
	// Then it adds the module to the specified package's dictionary

	for( CValvePythonSubModule *pValvePythonSubModule = s_pFirstFactory; pValvePythonSubModule; pValvePythonSubModule = pValvePythonSubModule->m_pNextFactory )
	{
		char *pModuleName = const_cast< char * >( pValvePythonSubModule->m_name.Get() );

		CUtlString pydName( "_" );
		pydName += pModuleName;

		char *pPydName = pydName.Get();

		// Import the _<module>.pyd module that swig makes
		// but all of the .pyd's are actually compiled into a giant .pyd file
		PyObject *pPydModule = PyImport_AddModule( pPydName );
		if ( !pPydModule )
			continue;

		if( PyModule_AddObject( pPackage, const_cast< char * >( pydName.Get() ), pPydModule ) )
			continue;

		Py_INCREF( pPydModule );

		pValvePythonSubModule->m_pInitFunc();
	}

	const char *pPyPackageName = PyModule_GetName( pPackage );

	if ( !pPyPackageName )
	{
		Warning( "Couldn't Get Package Name For SubModule Import\n" );
		return;
	}

	PyObject *pPackageDict = PyModule_GetDict( pPackage );

	// This imports the <module>.py file portion
	// Note this is the equivalent of from <package>.<module> import *
	for( CValvePythonSubModule *pValvePythonSubModule = s_pFirstFactory; pValvePythonSubModule; pValvePythonSubModule = pValvePythonSubModule->m_pNextFactory )
	{
		char *pModuleName = const_cast< char * >( pValvePythonSubModule->m_name.Get() );

		CUtlString pyName( pPyPackageName );
		pyName += ".";
		pyName += pModuleName;

		char *pPyName = pyName.Get();

		// import the <module>.py part
		PyObject *pModule = PyImport_ImportModule( pPyName );
		if ( !pModule )
			continue;

		PyObject *pPyModDict = PyModule_GetDict( pModule );
		if ( PyDict_Merge( pPackageDict, pPyModDict, false ) != 0 )
		{
			Warning( "Couldn't import * from %s into %s\n", pPyName, pPyPackageName );
		}
	}
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
CreateInterfaceFn ValvePythonAppFactory( const char *pGetAppFactory /*= "GetAppFactory" */ )
{
	PyObject *pModule = PyImport_ImportModule( "AppFactory" );
	if ( !pModule )
		return NULL;

	PyObject *pFunc = PyObject_GetAttrString( pModule, const_cast< char * >( pGetAppFactory ) );
	Py_DECREF( pModule );

	if ( !pFunc )
		return NULL;

	if ( !PyCallable_Check( pFunc ) )
	{
		Py_DECREF( pFunc );
		return NULL;
	}

	PyObject *pArgs = Py_BuildValue( "()" );
	if ( !pArgs )
	{
		Py_DECREF( pFunc );
		return NULL;
	}

	PyObject *pReturn = PyObject_CallObject( pFunc, pArgs );
	Py_DECREF( pFunc );
	Py_DECREF( pArgs );

	if ( !pReturn )
		return NULL;

	CreateInterfaceFn factory = NULL;

	if ( PyCObject_Check( pReturn ) )
	{
		factory = reinterpret_cast< CreateInterfaceFn >( PyCObject_AsVoidPtr( pReturn ) );
	}
	else if ( PyLong_Check( pReturn ) )
	{
		factory = reinterpret_cast< CreateInterfaceFn >( PyLong_AsVoidPtr( pReturn ) );
	}
	else if ( PyInt_Check( pReturn ) )
	{
		factory = reinterpret_cast< CreateInterfaceFn >( PyLong_AsVoidPtr( PyLong_FromLong( PyInt_AsLong( pReturn ) ) ) );
	}
	else if ( PyUnicode_Check( pReturn ) )
	{
		factory = reinterpret_cast< CreateInterfaceFn >( PyLong_AsVoidPtr( PyLong_FromUnicode( PyUnicode_AS_UNICODE( pReturn ), PyUnicode_GET_SIZE( pReturn ), 0 ) ) );
	}
	else if ( PyString_Check( pReturn ) )
	{
		factory = reinterpret_cast< CreateInterfaceFn >( PyLong_AsVoidPtr( PyLong_FromString( PyString_AsString( pReturn ), NULL, 0 ) ) );
	}

	Py_DECREF( pReturn );

	return factory;
}


//-----------------------------------------------------------------------------
// Should be called from the init method of all Valve python modules to
// connect the DLL pointers up
//-----------------------------------------------------------------------------
bool ValvePythonInitNoDataModel( CreateInterfaceFn pInFactory /* = NULL */ )
{
	CreateInterfaceFn pFactory = pInFactory ? pInFactory : ValvePythonAppFactory();

	if ( pFactory )
	{
		MathLib_Init( 2.2f, 2.2f, 0.0f, 2.0f, false, false, false, false );

		ConnectTier1Libraries( &pFactory, 1 );
		ConnectTier2Libraries( &pFactory, 1 );
		ConnectTier3Libraries( &pFactory, 1 );

		if ( !g_pFullFileSystem )
		{
			Warning( "ValvePython: Missing Required Valve DLL Interface!\n" );
			return false;
		}
	}
	else
	{
		Warning( "ValvePython: No AppFactory For Initialization\n" );
		return false;
	}

	return true;
}

// Support for extended command types
static Vector PyParse_Vector3( PyObject *pVec )
{
	Vector v;
	v.Init( 0, 0, 0 );
	if ( pVec )
	{
		for ( int i = 0; i < 3; ++i )
		{
			PyObject *item = PyList_GetItem( pVec, i );
			if ( !item )
				break;

			v[ i ] = PyFloat_AsDouble( item );
		}
	}
	return v;
}

static Quaternion PyParse_Quaternion( PyObject *pVec )
{
	Quaternion q;
	q.Init( 0, 0, 0, 1 );
	if ( pVec )
	{
		for ( int i = 0; i < 4; ++i )
		{
			PyObject *item = PyList_GetItem( pVec, i );
			if ( !item )
				break;

			q[ i ] = PyFloat_AsDouble( item );
		}
	}
	return q;
}



CBasePythonCommand::CBasePythonCommand( const char *pchCommandName, int nFlags, char const *pchHelpText, pydatamap_t *pDataMap ) :
	m_pchCommandName( pchCommandName ),
	m_nFlags( nFlags ),
	m_pchBaseHelpText( pchHelpText ),
	m_pDataMap( pDataMap )
{
	InitParameters();
}

void CBasePythonCommand::InitParameters()
{
	m_HelpText = m_pchBaseHelpText;

	pydatamap_t *map = m_pDataMap;
	while ( map )
	{
		Assert( map );
		for ( int i = 0; i < map->dataNumFields; ++i )
		{
			const pytypedescription_t *td = &map->dataDesc[ i ];
			if ( td->type == PY_FIELD_VOID )
				continue;

			m_HelpText += ", ";
			m_HelpText += td->parameter_name;
			m_HelpText += "='";
			m_HelpText += td->help;
			m_HelpText += "'";
		}

		map = map->baseMap;
	}
}

pytypedescription_t *CBasePythonCommand::FindParameter( char const *pchName )
{
	pydatamap_t *map = m_pDataMap;
	while ( map )
	{
		for ( int i = 0; i < map->dataNumFields; ++i )
		{
			if ( !map->dataDesc[ i ].parameter_name )
				continue;

			if ( !Q_stricmp( map->dataDesc[ i ].parameter_name, pchName ) )
				return &map->dataDesc[ i ];
		}

		map = map->baseMap;
	}

	return NULL;
}

pytypedescription_t *CBasePythonCommand::FindArgument( int index )
{
	pydatamap_t *map = m_pDataMap;
	while ( map )
	{
		for ( int i = 0; i < map->dataNumFields; ++i )
		{
			if ( !map->dataDesc[ i ].parameter_name )
				continue;

			if ( map->dataDesc[ i ].argument_index == index )
				return &map->dataDesc[ i ];
		}

		map = map->baseMap;
	}

	return NULL;
}

char const *CBasePythonCommand::GetName() const
{
	return m_pchCommandName;
}

char const *CBasePythonCommand::GetDoc() const
{
	return m_HelpText.String();
}

int CBasePythonCommand::GetFlags() const
{
	return m_nFlags;
}

CUtlString CBasePythonCommand::BuildAutoGeneratedField( char const *pchParameterName, char const *pchPrefix, int *pCounter )
{
	CUtlString str;

	pytypedescription_t *param = FindParameter( pchParameterName );
	if ( !param )
	{
		str = CFmtStr( "%s%d", pchPrefix, ++(*pCounter) );
	}
	else
	{
		const byte *pSrc = ((const byte *)this + param->offset);
		str = *(CUtlString *)pSrc;
	}
	return str;
}

PyObject *CBasePythonCommand::DispatchRaw( PyObject *pSelf, PyObject *pArgs, PyObject *pKeywords )
{
	CUtlVector< int > typedArgs;
	CUtlVector< CUtlString > args;

	SetDefaults();

	ProcessArguments( pArgs, pKeywords, args, typedArgs );

	PyObject *retval = Dispatch( args, typedArgs );

	if ( retval )
	{
		return retval;
	}
	else
	{
		Py_INCREF(Py_None);
		return Py_None;
	}
}

void CBasePythonCommand::ProcessArguments( PyObject *pArgs, PyObject *pKeywords, CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
{
	typedArgs.Purge();
	args.Purge();
	args.AddToTail( CUtlString( m_pchCommandName ) );

	int c = PyTuple_Size( pArgs );
	typedArgs.EnsureCapacity( c );
	args.EnsureCapacity( c );

	for ( int i = 0; i < c; ++i )
	{
		PyObject *arg = PyTuple_GetItem( pArgs, i );
	
		// See if there is a specification for the argument with this index.
		pytypedescription_t *td = FindArgument( i );
		if ( td )
		{
			ExtractParameter( "", td, arg );
			typedArgs.AddToTail( i );
		}
		else
		{
			args.AddToTail( CUtlString( PyString_AsString( arg ) ) );
		}	
	}
	
	// Now process optional parameters

	if ( pKeywords && pKeywords->ob_type != NULL )
	{
		PyObject *key, *value;
		int next = 0;
		while ( PyDict_Next( pKeywords, &next, &key, &value ) ) 
		{
			char const *name = "";
			if ( PyArg_Parse( key, "s", &name ) )
			{
				// Look it up in the datamap
				pytypedescription_t *td = FindParameter( name );
				if ( !td )
				{
					Msg( "Undefined parameter %s specified\n", name );
					continue;
				}

				ExtractParameter( name, td, value );
			}
		}
	}
	
}

void CBasePythonCommand::ExtractParameter( char const *pchName, pytypedescription_t *pTypeDescription, PyObject *pValue )
{
	byte *pDest = ((byte *)this + pTypeDescription->offset);

	switch ( pTypeDescription->type )
	{
	default:
		Assert( 0 );
		break;
	case PY_FIELD_VOID:
		break;
	case PY_FIELD_BOOLEAN:
		{
			*(bool *)pDest = PyInt_AsLong( pValue ) ? true : false;
		}
		break;
	case PY_FIELD_CHARACTER:
		{
			*(char *)pDest = PyInt_AsLong( pValue ) & 0xff;
		}
		break;
	case PY_FIELD_UTLSTRING:
		{
			*(CUtlString *)pDest = PyString_AsString( pValue );
		}
		break;
	case PY_FIELD_SHORT:
		{
			*(short *)pDest = PyInt_AsLong( pValue ) & 0xffff;
		}
		break;
	case PY_FIELD_INTEGER:
		{
			*(int *)pDest = PyInt_AsLong( pValue );
		}
		break;
	case PY_FIELD_FLOAT:
		{
			*(float *)pDest = PyFloat_AsDouble( pValue );
		}
		break;
	case PY_FIELD_VECTOR:
		{
			Vector vec = PyParse_Vector3( pValue );
			*(Vector *)pDest = vec;
		}
		break;
	case PY_FIELD_QUATERNION:
		{
			Quaternion q = PyParse_Quaternion( pValue );
			*(Quaternion *)pDest = q;
		}
		break;
	case PY_FIELD_VMATRIX:
		{
			Assert( !"TBD:  PY_FIELD_VMATRIX" );
		}
		break;
	case PY_FIELD_MATRIX3X4:
		{
			Assert( !"TBD:  PY_FIELD_MATRIX3X4" );
		}
		break;
	case PY_FIELD_OBJECT:
		{
			*(PyObject**)(pDest) = pValue;
		}
		break;
	}
}

BEGIN_PY_PARAMETERS_NO_BASE( CBasePythonCommand )
END_PY_PARAMETERS();
