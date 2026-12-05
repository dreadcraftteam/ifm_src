//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "sfmobjects/sfmscriptmgr.h"
#include "movieobjects/dmerigconstraintoperators.h"
#include "movieobjects/dmeanimationset.h"
#include "movieobjects/dmerig.h"
#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmegamemodel.h"
#include "python/2.5/Python.h"
#include "python/valvePython/valvePython.h"
#include "tier2/fileutils.h"
#include "tier1/fmtstr.h"

#include "python/2.5/swig_runtime.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define PY_NONE_REF Py_INCREF(Py_None), Py_None

struct ScriptKeyword_t
{
	int		value;
	char	name[ 32 ];
};

struct ScriptElementTypeInfo_t
{
	CUtlSymbolLarge			nElementType;
	swig_type_info		*pElementInfo;
};

const unsigned int ELEMENT_TYPE_TABLE_SIZE = 1021;
ScriptElementTypeInfo_t g_ElementTypeTable[ ELEMENT_TYPE_TABLE_SIZE ];

#define CAST_ELEMENT_TO_PY_OBJECT( A ) CastElementToPyObject( ( A ), (void*)( A ) )


//-------------------------------------------------------------------------------------------------
// Lookup the swig python type info for the specified element type
//-------------------------------------------------------------------------------------------------
swig_type_info *LookupSwigElementType( CUtlSymbolLarge elementType )
{
	static bool tableInitialized = false;
	if ( tableInitialized == false )
	{
		for ( int iEntry = 0; iEntry < ELEMENT_TYPE_TABLE_SIZE; ++iEntry )
		{
			g_ElementTypeTable[ iEntry ].nElementType = UTL_INVAL_SYMBOL_LARGE;
			g_ElementTypeTable[ iEntry ].pElementInfo = NULL;
		}
		tableInitialized = true;
	}

	int hash = elementType % ELEMENT_TYPE_TABLE_SIZE;
	int index = hash;
	ScriptElementTypeInfo_t *pEntry = g_ElementTypeTable + index;

	// Search for the entry with the correct id starting at the current location. If an
	// empty location is found before a match it means an element of this type has not 
	// yet been encountered, add an entry for the element in the empty location.
	while ( pEntry->nElementType != elementType )
	{
		if ( pEntry->nElementType == UTL_INVAL_SYMBOL_LARGE )
		{
			const char *pTypeString = elementType.String();
			char typeName[ MAX_PATH ];
			V_snprintf( typeName, sizeof( typeName ), "_p_C%s", pTypeString );
			pEntry->pElementInfo = SWIG_MangledTypeQuery( typeName );
			if ( pEntry->pElementInfo )
			{
				pEntry->nElementType = elementType;
			}
			else
			{
				// If this assert is hit, it means the swig type query could 
				// not find the object of the specified type, perhaps the 
				// python vs lib needs to be rebuilt for a new object?
				Assert( pEntry->pElementInfo );
			}
		}
		else
		{
			index = ( index + 1 ) % ELEMENT_TYPE_TABLE_SIZE;

			// If the index equals the original hash, every position 
			// in the table has been searched and is full.
			if ( index == hash )
			{
				// This means the table is full, make it bigger.
				Assert( index != hash );
				return NULL;
			}
		}	
	}

	Assert( pEntry->pElementInfo != NULL );
	return pEntry->pElementInfo;
}


//-------------------------------------------------------------------------------------------------
// Construct a python object for the provided element 
//-------------------------------------------------------------------------------------------------
PyObject *CastElementToPyObject( CDmElement *pElement, void* pBaseObject )
{	
	if ( pElement == NULL )
		return PY_NONE_REF;

	PyObject *pResult = NULL;

	CUtlSymbolLarge elementType = pElement->GetType();
	swig_type_info *pTypeInfo = LookupSwigElementType( elementType );

	if ( pTypeInfo )
	{
		pResult = SWIG_NewPointerObj( pBaseObject, pTypeInfo, 0 );
	}

	Assert( pResult );
	return pResult;
}


//-------------------------------------------------------------------------------------------------
// Attempt to convert the provided python object into a DmeElement pointer of the specified type
//-------------------------------------------------------------------------------------------------
template< class ELEMENT_TYPE >
ELEMENT_TYPE *CastPyObjectToElement( PyObject *pyObject )
{
	if ( pyObject == NULL )
		return NULL;

	CUtlSymbolLarge elementType = ELEMENT_TYPE::GetStaticTypeSymbol();
	swig_type_info *pTypeInfo = LookupSwigElementType( elementType );

	void *pElement = NULL;
	int result = SWIG_ConvertPtr( pyObject, &pElement, pTypeInfo, 0 | 0 );

	if ( !SWIG_IsOK( result ) ) 
	{
		Assert( SWIG_IsOK( result ) );	
		return NULL;
	}

	ELEMENT_TYPE *pTypedElement = reinterpret_cast< ELEMENT_TYPE * >( pElement );

	Assert( pTypedElement );
	return pTypedElement;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Report a python warning which will have line module information about the location of 
// the error.
//-------------------------------------------------------------------------------------------------
void ScriptError( const char *pchErrorMessage )
{
	PyErr_WarnEx( PyExc_RuntimeWarning, pchErrorMessage, 1 );
}


//-------------------------------------------------------------------------------------------------
// Purpose: Register the python script module with the specified name.
//-------------------------------------------------------------------------------------------------
void RegisterSfmScriptModule()
{
	CValvePythonCommand::Register( "sfm" );

	PyRun_SimpleString(
		CFmtStrN< 2048 >(
		"import sfm\n"
		"class StdoutCatcher:\n"
		"\tdef write(self, str):\n"
		"\t\tsfm.Msg(str)\n"
		"class StderrCatcher:\n"
		"\tdef write(self, str):\n"
		"\t\tsfm.ErrMsg(str)\n"
		"sys.stdout = StdoutCatcher()\n"
		"sys.stderr = StderrCatcher()\n" )
	);

	// Append the sfm script paths to the system path so that import command will find the files.
	PyObject *pathList = PySys_GetObject( "path" );

	if ( (pathList != NULL) && PyList_Check( pathList ) )
	{
		char sfmScriptsPath[ 1024 ];
		GetModSubdirectory( "..\\sdktools\\python\\sfm", sfmScriptsPath, sizeof(sfmScriptsPath) );
		
		PyObject *pyStr = PyString_FromString( sfmScriptsPath );
		if ( pyStr )
		{
			if ( PyList_Append( pathList, pyStr )  )
				PyErr_Print();
			Py_DECREF( pyStr );
		}
	}
}


//-------------------------------------------------------------------------------------------------
// Purpose: Add the controls and dag nodes specified in the provided list to the current selection.
//-------------------------------------------------------------------------------------------------
void SelectByName( const CUtlVector< CUtlString > &args, int start = 0, bool error = true )
{
	int nArgs = args.Count();
	for ( int i = start; i < nArgs; ++i )
	{
		const char *pName = args[ i ].String();
		if ( g_pScriptMgr->Select( pName ) == false )
		{
			if ( error )
			{
				ScriptError( CFmtStr( "Could not select '%s'", pName ) );
			}
		}
	}
}


//-------------------------------------------------------------------------------------------------
// SelectDag -- Command which adds the specified dag node to the current selection
//-------------------------------------------------------------------------------------------------
PYTHON_COMMAND( SelectDag, METH_VARARGS, "Add a dag node to the selection" )
{	
	PyObject *obj0 = 0;
	if ( !PyArg_ParseTuple( pArgs, "O:SelectDag", &obj0 ) ) 
		return PY_NONE_REF;

	CDmElement *pElement = CastPyObjectToElement< CDmElement >( obj0 );
	if ( pElement )
	{	
		CDmeDag *pDag = CastElement< CDmeDag >( pElement );
		if ( pDag )
		{
			g_pScriptMgr->Context().AddToSelection( pDag, CSFMScriptContext::SELECT_ADD );
		}
		else
		{
			ScriptError( CFmtStr( "Element '%s' is not a dag", pElement->GetName() ) );
		}
	}
	else
	{
		ScriptError( "Invalid element for selection" );
	}

	return PY_NONE_REF;
}



//-------------------------------------------------------------------------------------------------
// CFindDagCommand -- Find the dag within the current or specified animation set. The the animation
// set may be specified in the form "AnimationSetName:DagName" or the just "DagName" may be used
// to find the dag in the current animation set.
//-------------------------------------------------------------------------------------------------
class CFindDagCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CFindDagCommand()
	: BaseClass( "FindDag", METH_VARARGS, "Find the dag within the current or specified animation set with the specified name", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() < 2 )
			return PY_NONE_REF;
		
		CDmeDag *pDag = g_pScriptMgr->FindDag( args[ 1 ].String() );
		return CAST_ELEMENT_TO_PY_OBJECT( pDag );
	}

	virtual void SetDefaults() {}
};

BEGIN_PY_PARAMETERS( CFindDagCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CFindDagCommand );



//-------------------------------------------------------------------------------------------------
// CSelectCommand -- Command to add one or more dag nodes to the current selection
//-------------------------------------------------------------------------------------------------
class CSelectCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CSelectCommand() 
	: BaseClass( "Select", METH_VARARGS | METH_KEYWORDS, "Select one or more dag nodes", &m_ParameterMap )
	, m_bRemove( false )
	, m_bToggle( false )
	, m_bError( true )
	{

	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Assert( args.Count() >= 2 );
		if ( args.Count() < 2 )
		{
			ScriptError( "At least one node must be specified for selection" );
			return PY_NONE_REF;
		}

		CSFMScriptContext::SelectMode_t selectionMode = CSFMScriptContext::SELECT_ADD;

		if ( m_bRemove )
		{
			selectionMode = CSFMScriptContext::SELECT_REMOVE;
		}
		else if ( m_bToggle )
		{
			selectionMode = CSFMScriptContext::SELECT_TOGGLE;
		}

		for ( int i = 1; i < args.Count(); ++i )
		{
			if ( g_pScriptMgr->Select( args[ i ].String(), selectionMode ) == false )
			{
				if ( m_bError )
				{	
					ScriptError( CFmtStr("Failed to select '%s'", args[ i ].String() ) );
				}
			}
		}
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bRemove = false;
		m_bToggle = false;
		m_bError  = true;
	}


private:

	bool		m_bRemove;
	bool		m_bToggle;
	bool		m_bError;
};

BEGIN_PY_PARAMETERS( CSelectCommand )
	DEFINE_PY_PARAMETER( m_bRemove,	PY_FIELD_BOOLEAN,	"r",	 "Remove the dag from the selection" ),
	DEFINE_PY_PARAMETER( m_bToggle,	PY_FIELD_BOOLEAN,	"tgl", 	 "Toggle selection, remove if in selection, add if not in selection" ),
	DEFINE_PY_PARAMETER( m_bError,  PY_FIELD_BOOLEAN,	"error", "Error if the specified selection does not exist" )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CSelectCommand );


//-------------------------------------------------------------------------------------------------
// CSelectAllCommand -- Command to add all of dag nodes in the animation set to the current 
// selection.
//-------------------------------------------------------------------------------------------------
class CSelectAllCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CSelectAllCommand() 
	: BaseClass( "SelectAll", METH_VARARGS, "Select all of the dag nodes in the animation set", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() >= 2 )
		{
			if ( g_pScriptMgr->SelectAnimSet( args[ 1 ].String() ) == false )
			{
				ScriptError( CFmtStr( "Failed to select objects from animation set '%s'", args[ 1 ].String() ) );
			}
		}
		else
		{
			if ( g_pScriptMgr->SelectAnimSet() == false )
			{
				ScriptError( "Failed to select all objects in active animation set" );
			}
		}
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CSelectAllCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CSelectAllCommand );



//-------------------------------------------------------------------------------------------------
// CClearSelectionCommand -- Command to clear the current selection
//-------------------------------------------------------------------------------------------------
class CClearSelectionCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CClearSelectionCommand() 
	: BaseClass( "ClearSelection", METH_VARARGS, "Clear the current selection, removing all currently selected dag nodes", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		g_pScriptMgr->Context().ClearSelection();
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CClearSelectionCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CClearSelectionCommand );


//-------------------------------------------------------------------------------------------------
// CPushSelectionCommand -- Push the current selection onto the stack
//-------------------------------------------------------------------------------------------------
class CPushSelectionCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CPushSelectionCommand()
		: BaseClass( "PushSelection", METH_VARARGS, "Push the current selection on to the stack, so that it may be restored later.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		g_pScriptMgr->Context().PushSelection();
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CPushSelectionCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CPushSelectionCommand );


//-------------------------------------------------------------------------------------------------
// CPopSelectionCommand -- Pop the current selection onto the stack
//-------------------------------------------------------------------------------------------------
class CPopSelectionCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CPopSelectionCommand()
		: BaseClass( "PopSelection", METH_VARARGS, "Pop the current selection off of the stack and restore the previously pushed selection.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		g_pScriptMgr->Context().PopSelection();
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CPopSelectionCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CPopSelectionCommand );


//-------------------------------------------------------------------------------------------------
// CBeginRigCommand -- Command to find or create a rig group and make it the current rig 
// group, causing all following AddToRig() commands to add elements to this group.
//-------------------------------------------------------------------------------------------------
class CBeginRigCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CBeginRigCommand() 
	: BaseClass( "BeginRig", METH_VARARGS, "Start a rig and make it the active rig", &m_ParameterMap )
	, m_bAppend( false )
	{

	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Assert( args.Count() >= 2 );
		if ( args.Count() < 2 )
		{
			ScriptError( "Rig name must be sepecified" );
			return PY_NONE_REF;
		}

		CDmeRig *pRig = g_pScriptMgr->Context().BeginRig( args[ 1 ].String(), m_bAppend );
		if ( pRig == NULL )
		{
			ScriptError(  CFmtStr( "Unable to create rig '%s'.", args[ 1 ].String() ) );
			return PY_NONE_REF;
		}

		return CAST_ELEMENT_TO_PY_OBJECT( pRig );
	}

	virtual void SetDefaults() 
	{ 
		m_bAppend = false;
	}

private:

	bool m_bAppend;
};

BEGIN_PY_PARAMETERS( CBeginRigCommand )
	DEFINE_PY_PARAMETER( m_bAppend,	PY_FIELD_BOOLEAN,	"append",	"Flag specifying if appending elements to an existing rig is allowed" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CBeginRigCommand );



//-------------------------------------------------------------------------------------------------
// CEndRigCommand -- Command to finish the current rig, making it no longer the current rig
//-------------------------------------------------------------------------------------------------
class CEndRigCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CEndRigCommand() : BaseClass( "EndRig", METH_VARARGS, "End the currently active rig", &m_ParameterMap ) { }

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;
		g_pScriptMgr->Context().EndRig();
		return PY_NONE_REF;
	}

	virtual void SetDefaults() { }
};


BEGIN_PY_PARAMETERS( CEndRigCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CEndRigCommand );


//-------------------------------------------------------------------------------------------------
// CGetCurrentRigCommand -- Returns the currently active rig 
//-------------------------------------------------------------------------------------------------
class CGetCurrentRigCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CGetCurrentRigCommand() : BaseClass( "GetCurrentRig", METH_VARARGS, "End the currently active rig", &m_ParameterMap ) { }

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;
		
		CDmeRig *pCurrentRig = g_pScriptMgr->Context().CurrentRig();
		return CAST_ELEMENT_TO_PY_OBJECT( pCurrentRig );
	}

	virtual void SetDefaults() { }
};


BEGIN_PY_PARAMETERS( CGetCurrentRigCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetCurrentRigCommand );



//-------------------------------------------------------------------------------------------------
// CGetCurrentShotCommand -- Command to get the currently selected shot
//-------------------------------------------------------------------------------------------------
class CGetCurrentShotCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CGetCurrentShotCommand()
	: BaseClass( "GetCurrentShot", METH_VARARGS, "Get the currently selected shot.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;
		
		CDmeFilmClip *pShot = g_pScriptMgr->Context().Shot();
		if ( pShot)
		{
			return CAST_ELEMENT_TO_PY_OBJECT( pShot );
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CGetCurrentShotCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetCurrentShotCommand )


//-------------------------------------------------------------------------------------------------
// CGetCurrentAnimationSet -- Command to get the currently active animation set 
//-------------------------------------------------------------------------------------------------
class CGetCurrentAnimationSetCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CGetCurrentAnimationSetCommand()
	: BaseClass( "GetCurrentAnimationSet", METH_VARARGS, "Get the currently active selected animation set.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;
		
		CDmeAnimationSet *pAnimSet = g_pScriptMgr->Context().ActiveAnimationSet();
		if ( pAnimSet )		
		{
			return CAST_ELEMENT_TO_PY_OBJECT( pAnimSet );
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CGetCurrentAnimationSetCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetCurrentAnimationSetCommand )


//-------------------------------------------------------------------------------------------------
// CUsingAnimationSetCommand -- Command to set the current default animation set
//-------------------------------------------------------------------------------------------------
class CUsingAnimationSetCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CUsingAnimationSetCommand()
	: BaseClass( "UsingAnimationSet", METH_VARARGS, "Specify an animation set to be assumed for commands in which an animation set is not explicitly specified.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() < 2 )
		{
			ScriptError( "Missing animation set name" );
			return PY_NONE_REF;
		}

		if ( g_pScriptMgr->SetActiveAnimationSet( args[ 1 ].String() ) == false )
		{
			ScriptError(  CFmtStr( "Unable to find animation set '%s'", args[ 1 ].String() ) );
		}
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CUsingAnimationSetCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CUsingAnimationSetCommand )



//-------------------------------------------------------------------------------------------------
// CreateAnimationSetCommand -- Command to create an animation set for the specified dag node
//-------------------------------------------------------------------------------------------------
class CCreateAnimationSetCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CCreateAnimationSetCommand() 
	: BaseClass( "CreateAnimationSet", METH_VARARGS | METH_KEYWORDS, "Create an animation set for the specified element", &m_ParameterMap )
	, m_pTarget( NULL )
	{
		
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeAnimationSet *pAnimationSet = NULL;

		CDmElement *pElement = CastPyObjectToElement< CDmElement >( m_pTarget );
		if ( pElement == NULL )
		{
			ScriptError( "Target specified for CreateAnimationSet is not an element." );
			return PY_NONE_REF;
		}
		
		CDmeDag *pDag = CastElement< CDmeDag >( pElement );
		if ( pDag == NULL )
		{
			ScriptError( CFmtStr( "Provided element %s is of type %s, which is not a dag node.", pElement->GetName(), pElement->GetTypeString() ) );
			return PY_NONE_REF;
		}

		if ( args.Count() > 1 )
		{
			pAnimationSet = g_pScriptMgr->CreateDagAnimationSet( pDag, args[ 1 ].Get() );
		}
		else
		{
			ScriptError( "A name must be specified for the animation set." );
		}

		return CAST_ELEMENT_TO_PY_OBJECT( pAnimationSet );
	}

	virtual void SetDefaults()
	{
		m_pTarget = NULL;
	}

private:

	PyObject	*m_pTarget;
};

BEGIN_PY_PARAMETERS( CCreateAnimationSetCommand )
	DEFINE_PY_PARAMETER( m_pTarget,	PY_FIELD_OBJECT, "target", "Element for which animation set is to be created" )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CCreateAnimationSetCommand );



//-------------------------------------------------------------------------------------------------
// CreateModelCommand -- Command to create a model referencing the specified mdl
//-------------------------------------------------------------------------------------------------
class CCreateModelCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CCreateModelCommand() 
	: BaseClass( "CreateModel", METH_VARARGS, "Create a CDmeGameModel referencing the specified mdl", &m_ParameterMap )
	{

	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{

		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() < 2 )
		{
			ScriptError( "Missing model file name" );
			return PY_NONE_REF;
		}

		CDmeGameModel *pGameModel = g_pScriptMgr->CreateGameModel( args[ 1 ].String() );
		return CAST_ELEMENT_TO_PY_OBJECT( pGameModel );
	}

	virtual void SetDefaults()
	{
		m_pTarget = NULL;
	}

private:

	PyObject	*m_pTarget;
};

BEGIN_PY_PARAMETERS( CCreateModelCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CCreateModelCommand );






//-------------------------------------------------------------------------------------------------
// CFirstSelectedDagCommand -- Command to get the first control in the currently active 
// selection list.
//-------------------------------------------------------------------------------------------------
class CFirstSelectedDagCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CFirstSelectedDagCommand()
	: BaseClass( "FirstSelectedDag", METH_VARARGS, "Get the first dag node in the current selection.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pDagNode = g_pScriptMgr->Context().GetFirstSelectedDag();
		return CAST_ELEMENT_TO_PY_OBJECT( pDagNode );
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CFirstSelectedDagCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CFirstSelectedDagCommand )



//-------------------------------------------------------------------------------------------------
// CNextSelectedContolCommand -- Command to get the next control in the currently active selection 
// list.
//-------------------------------------------------------------------------------------------------
class CNextSelectedDagCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CNextSelectedDagCommand()
	: BaseClass( "NextSelectedDag", METH_VARARGS, "Get the next selected control in the current selection.", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pDagNode = g_pScriptMgr->Context().GetNextSelectedDag();
		return CAST_ELEMENT_TO_PY_OBJECT( pDagNode );
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CNextSelectedDagCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CNextSelectedDagCommand )


//-------------------------------------------------------------------------------------------------
// CSetOperationMode -- Command to set the current channel operation mode
//-------------------------------------------------------------------------------------------------
class CSetOperationModeCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

	static const int NUM_CHANNEL_MODES = 4;
	static const ScriptKeyword_t s_ChannelTable[ NUM_CHANNEL_MODES ];

public:
	CSetOperationModeCommand() 
	: BaseClass( "SetOperationMode", METH_VARARGS, "Set the current channel operation mode", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() < 2 )
		{
			Msg( "Insufficient arguments to '%s' command\n", GetName() );
			return PY_NONE_REF;
		}

		const char *modeName = args[ 1 ].String();
		for ( int i = 0; i < NUM_CHANNEL_MODES; ++i )
		{
			if ( V_stricmp( s_ChannelTable[ i ].name, modeName ) == 0 )
			{
				g_pScriptMgr->Context().SetChannelMode( (ChannelMode_t)s_ChannelTable[ i ].value );
				return PY_NONE_REF;
			}
		}

		Msg( "Invalid mode '%s' specified for command '%s'", modeName, GetName() );
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CSetOperationModeCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CSetOperationModeCommand );

const ScriptKeyword_t CSetOperationModeCommand::s_ChannelTable[ NUM_CHANNEL_MODES ] =
{
	{ CM_OFF,		 "Off"		},
	{ CM_PASS,		 "Pass"		},
	{ CM_RECORD,	 "Record"	},
	{ CM_PLAY,		 "Play"		},
};


//-------------------------------------------------------------------------------------------------
// Interpolation key word table
//-------------------------------------------------------------------------------------------------
static const ScriptKeyword_t INTERPOLATION_TYPE_TABLE[] =
{			
	{ INTERPOLATE_LINEAR_INTERP,	"Linear"	},
	{ INTERPOLATE_EASE_IN,			"EaseIn"	},						
	{ INTERPOLATE_EASE_OUT,			"EaseOut"	},				
	{ INTERPOLATE_EASE_INOUT,		"EaseInOut"	}
};

int FindInterpolationType( const char *name )
{
	int nTypes = ARRAYSIZE( INTERPOLATION_TYPE_TABLE );

	for ( int iType = 0; iType < nTypes; ++iType )
	{
		if ( V_stricmp( name, INTERPOLATION_TYPE_TABLE[ iType ].name ) == 0 )
			return INTERPOLATION_TYPE_TABLE[ iType ].value;
	}
	
	ScriptError(  CFmtStr( "Unknown interpolation type '%s'", name ) );
	return -1;
}


//-------------------------------------------------------------------------------------------------
// CTimeSelectShot -- Command to change the time selection to be used within the script.
//-------------------------------------------------------------------------------------------------
class CTimeSelectShotCommand :  public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CTimeSelectShotCommand() 
	: BaseClass( "TimeSelectShot", METH_VARARGS | METH_KEYWORDS, "Specify a new time selection relative to the active shot", &m_ParameterMap )
	, m_LeftFalloff( 0 )
	, m_LeftHold( 0 )
	, m_RightHold( 0 )
	, m_RightFalloff( 0 )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		int leftFalloffType = FindInterpolationType( m_LeftFalloffType.String() );
		if ( leftFalloffType < 0 )
			return PY_NONE_REF;

		int rightFalloffType = FindInterpolationType( m_RightFalloffType.String() );
		if ( rightFalloffType < 0 )
			return PY_NONE_REF;

		g_pScriptMgr->Context().TimeSelectShot( m_LeftFalloff, m_LeftHold, m_RightHold, m_RightFalloff, leftFalloffType, rightFalloffType );
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_LeftFalloff  		= 0;
		m_LeftHold     		= 0;
		m_RightHold    		= 0;
		m_RightFalloff 		= 0;
		m_LeftFalloffType	= "Linear";
		m_RightFalloffType	= "Linear";
	}

private:

	float		m_LeftFalloff;
	float		m_LeftHold;
	float		m_RightHold;
	float		m_RightFalloff;
	CUtlString	m_LeftFalloffType;
	CUtlString	m_RightFalloffType;
};

BEGIN_PY_PARAMETERS( CTimeSelectShotCommand )
	DEFINE_PY_ARGUMENT( m_LeftFalloff,			PY_FIELD_FLOAT,		0,				"Left falloff time" ),
	DEFINE_PY_ARGUMENT( m_LeftHold,				PY_FIELD_FLOAT,		1,				"Left hold time" ),
	DEFINE_PY_ARGUMENT( m_RightHold,			PY_FIELD_FLOAT,		2,				"Right hold time" ),
	DEFINE_PY_ARGUMENT( m_RightFalloff,			PY_FIELD_FLOAT,		3,				"Right falloff time" ),
	DEFINE_PY_PARAMETER( m_LeftFalloffType, 	PY_FIELD_UTLSTRING, "interpIn",		"Left falloff interpolation type" ),
	DEFINE_PY_PARAMETER( m_RightFalloffType,	PY_FIELD_UTLSTRING,	"interpOut",	"Right falloff interpolation type" )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CTimeSelectShotCommand );


//-------------------------------------------------------------------------------------------------
// CTimeSelectFrames -- Command to change the time selection to be used within the script.
//-------------------------------------------------------------------------------------------------
class CTimeSelectFramesCommand :  public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CTimeSelectFramesCommand() 
	: BaseClass( "TimeSelectFrames", METH_VARARGS | METH_KEYWORDS, "Specify a new time selection with frame numbers relative to the shot", &m_ParameterMap )
	, m_LeftFalloff( 0 )
	, m_LeftHold( 0 )
	, m_RightHold( 0 )
	, m_RightFalloff( 0 )
	, m_LeftFalloffType()
	, m_RightFalloffType()
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( typedArgs.Count() < 4 )
		{
			ScriptError( "Missing arguments, all four time arguments must be provided" );
			return PY_NONE_REF;
		}

		int leftFalloffType = FindInterpolationType( m_LeftFalloffType.String() );
		if ( leftFalloffType < 0 )
			return PY_NONE_REF;

		int rightFalloffType = FindInterpolationType( m_RightFalloffType.String() );
		if ( rightFalloffType < 0 )
			return PY_NONE_REF;


		g_pScriptMgr->Context().TimeSelectFrames( m_LeftFalloff, m_LeftHold, m_RightHold, m_RightFalloff, leftFalloffType, rightFalloffType );
		
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_LeftFalloff		= 0;
		m_LeftHold			= 0;
		m_RightHold			= 0;
		m_RightFalloff		= 0;
		m_LeftFalloffType	= "Linear";
		m_RightFalloffType	= "Linear";
	}

private:

	int			m_LeftFalloff;
	int			m_LeftHold;
	int			m_RightHold;
	int			m_RightFalloff;
	CUtlString	m_LeftFalloffType;
	CUtlString	m_RightFalloffType;
	
};


BEGIN_PY_PARAMETERS( CTimeSelectFramesCommand )
	DEFINE_PY_ARGUMENT( m_LeftFalloff,			PY_FIELD_INTEGER,   0,				"Left falloff time" ),
	DEFINE_PY_ARGUMENT( m_LeftHold,				PY_FIELD_INTEGER,	1,				"Left hold time" ),
	DEFINE_PY_ARGUMENT( m_RightHold,			PY_FIELD_INTEGER,	2,				"Right hold time" ),
	DEFINE_PY_ARGUMENT( m_RightFalloff,			PY_FIELD_INTEGER,	3,				"Right falloff time" ),
	DEFINE_PY_PARAMETER( m_LeftFalloffType, 	PY_FIELD_UTLSTRING, "interpIn",		"Left falloff interpolation type" ),
	DEFINE_PY_PARAMETER( m_RightFalloffType,	PY_FIELD_UTLSTRING,	"interpOut",	"Right falloff interpolation type" )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CTimeSelectFramesCommand );


//-------------------------------------------------------------------------------------------------
// CSetCurrentFrameCommand -- Command to set the current frame for script operations which are time
// dependent.
//-------------------------------------------------------------------------------------------------
class CSetCurrentFrameCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CSetCurrentFrameCommand() 
	: BaseClass( "SetCurrentFrame", METH_VARARGS, "Set the current time for script operation to the specified frame relative to the start of the shot", &m_ParameterMap )
	, m_Frame( 0 )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Msg( "SetCurrentFrame( %i )\n", m_Frame );
	
		g_pScriptMgr->Context().SetCurrentFrame( m_Frame );
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_Frame = 0;
	}

private:

	int m_Frame;
};

BEGIN_PY_PARAMETERS( CSetCurrentFrameCommand )
	DEFINE_PY_ARGUMENT( m_Frame,		PY_FIELD_INTEGER,   0,				"Frame number" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CSetCurrentFrameCommand );



//-------------------------------------------------------------------------------------------------
// CGetCurrentFrameCommand -- Command to get the current frame on which script operations will
// occur. 
//-------------------------------------------------------------------------------------------------
class CGetCurrentFrameCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBasePythonCommand BaseClass;
public:
	CGetCurrentFrameCommand() 
	: BaseClass( "GetCurrentFrame", METH_VARARGS, "Return the shot relative frame number corresponding to the current time", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		int currentFrame = g_pScriptMgr->Context().GetCurrentFrame();

		Msg( "GetCurrentFrame() returned: %i\n", currentFrame );

		PyObject *frame = PyInt_FromLong( currentFrame );
		return frame;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CGetCurrentFrameCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetCurrentFrameCommand );


//-------------------------------------------------------------------------------------------------
// CParentCommand -- Command to make the primary dag node of the selection the parent of all other
// dag nodes in the current selection.
//-------------------------------------------------------------------------------------------------
class CParentCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CParentCommand() 
	: BaseClass( "Parent", METH_VARARGS | METH_KEYWORDS, "Make primary selection the parent of all other selected dag nodes", &m_ParameterMap )
	, m_bWorld( false )
	, m_bMaintainWorldPos( true )
	, m_nLogMode( REPARENT_LOGS_NONE )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		bool success = false;

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();	
			SelectByName( args, 1 );
			success = g_pScriptMgr->ParentDags( m_bMaintainWorldPos, m_bWorld, (ReParentLogMode_t)( m_nLogMode ) );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			success = g_pScriptMgr->ParentDags( m_bMaintainWorldPos, m_bWorld, (ReParentLogMode_t)( m_nLogMode ) );
		}

		if ( success == false )
		{
			ScriptError( "Parent operation failed, requires at least two dag nodes to be selected" );
		}
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{	
		m_bWorld			= false;
		m_bMaintainWorldPos	= true;
		m_nLogMode			= REPARENT_LOGS_NONE;
	}

private:
	bool	m_bWorld;
	bool	m_bMaintainWorldPos;
	int		m_nLogMode;
};

BEGIN_PY_PARAMETERS( CParentCommand )
	DEFINE_PY_PARAMETER( m_bWorld,				PY_FIELD_BOOLEAN,   "world",			"Parent the selected nodes to the world (unparent)." ),
	DEFINE_PY_PARAMETER( m_bMaintainWorldPos,	PY_FIELD_BOOLEAN,	"maintainWorldPos",	"Maintain the world space positions of the children." ),
	DEFINE_PY_PARAMETER( m_nLogMode,			PY_FIELD_INTEGER,	"logMode",			"Specification of how logs on the child dag are to be updated." ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CParentCommand );



//-------------------------------------------------------------------------------------------------
// CResampleLogsCommand -- Re-samples the transform logs for the currently selected dag nodes
//-------------------------------------------------------------------------------------------------
class CGenerateSamplesCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CGenerateSamplesCommand() 
	: BaseClass( "GenerateSamples", METH_VARARGS | METH_KEYWORDS, "Resample the position and orientation of the selected dag nodes and store in the logs for each node", &m_ParameterMap )
	, m_bPosition( false )
	, m_bRotation( false )
	, m_bWorld( false )
	, m_pParentDag( NULL )
	{
		
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pParentDag = CastPyObjectToElement< CDmeDag >( m_pParentDag );

		if ( pParentDag == NULL )
		{
			pParentDag = g_pScriptMgr->FindDag( m_Parent );
		}

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();	
			SelectByName( args, 1 );
			g_pScriptMgr->GenerateLogSamples( pParentDag, m_bPosition, m_bRotation, m_bWorld );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			g_pScriptMgr->GenerateLogSamples( pParentDag, m_bPosition, m_bRotation, m_bWorld);
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bPosition = true;
		m_bRotation = true;
		m_bWorld = false;
		m_Parent = "";
		m_pParentDag = NULL;
	}

private:

	bool		m_bPosition;
	bool		m_bRotation;
	bool		m_bWorld;
	CUtlString	m_Parent;
	PyObject	*m_pParentDag;
};

BEGIN_PY_PARAMETERS( CGenerateSamplesCommand )
	DEFINE_PY_PARAMETER( m_pParentDag,	PY_FIELD_OBJECT,	"parent",	"Generate samples using the specified node as the parent" ),
	DEFINE_PY_PARAMETER( m_bPosition,	PY_FIELD_BOOLEAN,	"pos",		"Generate position values" ),
	DEFINE_PY_PARAMETER( m_bRotation,	PY_FIELD_BOOLEAN,	"rot",		"Generate rotation values" ),
	DEFINE_PY_PARAMETER( m_bWorld,		PY_FIELD_BOOLEAN, 	"world",	"Generate samples in world space, ignoring the any parent" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGenerateSamplesCommand );



//-------------------------------------------------------------------------------------------------
// Transform space key word table
//-------------------------------------------------------------------------------------------------
static const ScriptKeyword_t TRANSFORM_SPACE_TYPE_TABLE[] =
{			
	{ TS_WORLD_SPACE,		"World"		},
	{ TS_LOCAL_SPACE,		"Parent"	},						
	{ TS_OBJECT_SPACE,		"Object"	},				
	{ TS_REFERENCE_SPACE,	"RefObject"	}
};

int FindTransformSpaceType( const char *name )
{
	int nTypes = ARRAYSIZE( TRANSFORM_SPACE_TYPE_TABLE );

	for ( int iType = 0; iType < nTypes; ++iType )
	{
		if ( V_stricmp( name, TRANSFORM_SPACE_TYPE_TABLE[ iType ].name ) == 0 )
			return TRANSFORM_SPACE_TYPE_TABLE[ iType ].value;
	}

	ScriptError( CFmtStr( "Unknown interpolation type '%s'", name ) );
	return -1;
}


//-------------------------------------------------------------------------------------------------
// CGetPositionCommand -- Command to get the average position of the selected dag nodes
//-------------------------------------------------------------------------------------------------
class CGetPositionCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBasePythonCommand BaseClass;
public:
	CGetPositionCommand() 
	: BaseClass( "GetPosition", METH_VARARGS | METH_KEYWORDS, "Get dag node position", &m_ParameterMap )
	, m_pReferenceObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{
		if ( g_pScriptMgr == NULL )
		return PY_NONE_REF;

		Vector position = vec3_origin;
		CDmeDag *pReferenceDag = CastPyObjectToElement< CDmeDag >( m_pReferenceObj );

		int space = FindTransformSpaceType( m_Space.String() );
		if ( space >= 0 )
		{
			if ( args.Count() > 1 )
			{
				g_pScriptMgr->Context().PushSelection();	
				SelectByName( args, 1 );
				g_pScriptMgr->GetDagPosition( position, (TransformSpace_t)space, pReferenceDag );
				g_pScriptMgr->Context().PopSelection();
			}
			else
			{
				g_pScriptMgr->GetDagPosition( position, (TransformSpace_t)space, pReferenceDag );			
			}
		}

		// Create python list to return the position
		PyObject *list = PyList_New( 3 );
		PyList_SET_ITEM( list, 0, PyFloat_FromDouble( position.x ) );
		PyList_SET_ITEM( list, 1, PyFloat_FromDouble( position.y ) );
		PyList_SET_ITEM( list, 2, PyFloat_FromDouble( position.z ) );

		return list;
	}

	virtual void SetDefaults()
	{
		m_Space	= "World";
		m_pReferenceObj = NULL;
	}


private:
	CUtlString	m_Space;
	PyObject	*m_pReferenceObj;
};

BEGIN_PY_PARAMETERS( CGetPositionCommand )
	DEFINE_PY_PARAMETER( m_Space,			PY_FIELD_UTLSTRING,	"space",		"Space in which the move is to occur" ),
	DEFINE_PY_PARAMETER( m_pReferenceObj,	PY_FIELD_OBJECT,	"refObject",	"Dag node to be used for reference space mode" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetPositionCommand );



//-------------------------------------------------------------------------------------------------
// CGetRotationCommand -- Command to get the average position of the selected dag nodes
//-------------------------------------------------------------------------------------------------
class CGetRotationCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBasePythonCommand BaseClass;
public:
	CGetRotationCommand() 
	: BaseClass( "GetRotation", METH_VARARGS | METH_KEYWORDS, "Get dag node position", &m_ParameterMap )
	, m_pReferenceObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Vector rotation = vec3_origin;
		CDmeDag *pReferenceDag = CastPyObjectToElement< CDmeDag >( m_pReferenceObj );

		int space = FindTransformSpaceType( m_Space.String() );
		if ( space >= 0 )
		{
			if ( args.Count() > 1 )
			{
				g_pScriptMgr->Context().PushSelection();	
				SelectByName( args, 1 );
				g_pScriptMgr->GetDagRotation( rotation, (TransformSpace_t)space, pReferenceDag );
				g_pScriptMgr->Context().PopSelection();
			}
			else
			{
				g_pScriptMgr->GetDagRotation( rotation, (TransformSpace_t)space, pReferenceDag );			
			}
		}

		// Create python list to return the position
		PyObject *list = PyList_New( 3 );
		PyList_SET_ITEM( list, 0, PyFloat_FromDouble( rotation.x ) );
		PyList_SET_ITEM( list, 1, PyFloat_FromDouble( rotation.y ) );
		PyList_SET_ITEM( list, 2, PyFloat_FromDouble( rotation.z ) );

		return list;
	}

	virtual void SetDefaults()
	{
		m_Space		= "World";
		m_pReferenceObj	= NULL;
	}


private:
	CUtlString	m_Space;
	PyObject	*m_pReferenceObj;
};

BEGIN_PY_PARAMETERS( CGetRotationCommand )
	DEFINE_PY_PARAMETER( m_Space,			PY_FIELD_UTLSTRING,	"space",		"Space in which the move is to occur" ),
	DEFINE_PY_PARAMETER( m_pReferenceObj,	PY_FIELD_OBJECT,	"refObject",	"Dag node to be used for reference space mode" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CGetRotationCommand );


//-------------------------------------------------------------------------------------------------
// CMoveCommand -- Command to move the selected dag nodes
//-------------------------------------------------------------------------------------------------
class CMoveCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CMoveCommand() 
	: BaseClass( "Move", METH_VARARGS | METH_KEYWORDS, "Move the currently selected dag nodes", &m_ParameterMap )
	, m_bRelative( false )
	, m_bOffsetMode( false )
	, m_Offset( vec3_origin )
	, m_pReferenceObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pReferenceDag = CastPyObjectToElement< CDmeDag >( m_pReferenceObj );
		int space = FindTransformSpaceType( m_Space.String() );

		if ( space >= 0 )
		{
			if ( args.Count() > 1 )
			{
				g_pScriptMgr->Context().PushSelection();	
				SelectByName( args, 1 );
				g_pScriptMgr->MoveDags( m_Offset, (TransformSpace_t)space, m_bRelative, m_bOffsetMode, pReferenceDag );
				g_pScriptMgr->Context().PopSelection();
			}
			else
			{
				g_pScriptMgr->MoveDags( m_Offset, (TransformSpace_t)space, m_bRelative, m_bOffsetMode, pReferenceDag );
			}
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bRelative		= false;
		m_bOffsetMode	= false;
		m_Offset		= vec3_origin;
		m_Space			= "World";
		m_pReferenceObj = NULL;
	}

private:

	bool		m_bRelative;
	bool		m_bOffsetMode;
	Vector		m_Offset;
	CUtlString	m_Space;
	PyObject	*m_pReferenceObj;
};

BEGIN_PY_PARAMETERS( CMoveCommand )
	DEFINE_PY_ARGUMENT( m_Offset.x,			PY_FIELD_FLOAT,		0,				"Amount to move along X" ),
	DEFINE_PY_ARGUMENT( m_Offset.y,			PY_FIELD_FLOAT,		1,				"Amount to move along Y" ),
	DEFINE_PY_ARGUMENT( m_Offset.z,			PY_FIELD_FLOAT,		2,				"Amount to move along Z" ),
	DEFINE_PY_PARAMETER( m_bRelative,		PY_FIELD_BOOLEAN,   "relative",		"Move the nodes relative to their current position" ),
	DEFINE_PY_PARAMETER( m_bOffsetMode,		PY_FIELD_BOOLEAN,	"offsetMode",	"Apply the move as an offset over the time selection instead of an absolute value" ),
	DEFINE_PY_PARAMETER( m_Space,			PY_FIELD_UTLSTRING,	"space",		"Space in which the move is to occur" ),
	DEFINE_PY_PARAMETER( m_pReferenceObj,	PY_FIELD_OBJECT,	"refObject",	"Dag node to be used for reference space mode" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CMoveCommand );



//-------------------------------------------------------------------------------------------------
// CRotateCommmand -- Command to move the selected dag nodes
//-------------------------------------------------------------------------------------------------
class CRotateCommmand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CRotateCommmand() 
	: BaseClass( "Rotate", METH_VARARGS | METH_KEYWORDS, "Rotate the currently selected dag nodes", &m_ParameterMap )
	, m_bRelative( false )
	, m_bOffsetMode( false )
	, m_Rotation( vec3_origin )
	, m_pReferenceObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pReferenceDag = CastPyObjectToElement< CDmeDag >( m_pReferenceObj );
		int space = FindTransformSpaceType( m_Space.String() );
		if ( space < 0 )
			return PY_NONE_REF;
		
		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();	
			SelectByName( args, 1 );
			g_pScriptMgr->RotateDags( m_Rotation, (TransformSpace_t)space, m_bRelative, m_bOffsetMode, pReferenceDag );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			g_pScriptMgr->RotateDags( m_Rotation, (TransformSpace_t)space, m_bRelative, m_bOffsetMode, pReferenceDag );
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bRelative		= false;
		m_bOffsetMode	= false;
		m_Rotation		= vec3_origin;
		m_Space			= "World";
		m_pReferenceObj	= NULL;
	}

private:

	bool		m_bRelative;
	bool		m_bOffsetMode;
	Vector		m_Rotation;
	CUtlString	m_Space;
	PyObject	*m_pReferenceObj;
};

BEGIN_PY_PARAMETERS( CRotateCommmand )
	DEFINE_PY_ARGUMENT( m_Rotation.x,		PY_FIELD_FLOAT,		0,				"Amount to move rotate around X" ),
	DEFINE_PY_ARGUMENT( m_Rotation.y,		PY_FIELD_FLOAT,		1,				"Amount to move rotate around Y" ),
	DEFINE_PY_ARGUMENT( m_Rotation.z,		PY_FIELD_FLOAT,		2,				"Amount to move rotate around Z" ),
	DEFINE_PY_PARAMETER( m_bRelative,		PY_FIELD_BOOLEAN,   "relative",		"Move the nodes relative to their current position" ),
	DEFINE_PY_PARAMETER( m_bOffsetMode,		PY_FIELD_BOOLEAN,	"offsetMode",	"Apply the move as an offset over the time selection instead of an absolute value" ),
	DEFINE_PY_PARAMETER( m_Space,			PY_FIELD_UTLSTRING,	"space",		"Space in which the move is to occur" ),
	DEFINE_PY_PARAMETER( m_pReferenceObj,	PY_FIELD_OBJECT,	"refObject",	"Dag node to be used for reference space mode" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CRotateCommmand );


//-------------------------------------------------------------------------------------------------
// CSetDefaultCommand -- Make the current position and orientation of the selected node the default
// position of those nodes.
//-------------------------------------------------------------------------------------------------
class CSetDefaultCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CSetDefaultCommand() 
	: BaseClass( "SetDefault", METH_VARARGS | METH_KEYWORDS, "Set the default position and orientation of the currently selected nodes", &m_ParameterMap )
	, m_bPosition( true )
	, m_bRotation( true )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();	
			SelectByName( args, 1 );
			g_pScriptMgr->SetDagTransformDefaults( m_bPosition, m_bRotation );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			g_pScriptMgr->SetDagTransformDefaults( m_bPosition, m_bRotation );
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bPosition = true;
		m_bRotation = true;
	}

private:

	bool	m_bPosition;
	bool	m_bRotation;
};

BEGIN_PY_PARAMETERS( CSetDefaultCommand )
	DEFINE_PY_PARAMETER( m_bPosition,	PY_FIELD_BOOLEAN,   "pos",	"Flag indicating if the position default should be set" ),
	DEFINE_PY_PARAMETER( m_bRotation,	PY_FIELD_BOOLEAN,   "rot",	"Flag indicating if the rotation default should be set" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CSetDefaultCommand );


//-------------------------------------------------------------------------------------------------
// CReferencePoseCommand -- Returns the selected dag nodes to their reference pose position
//-------------------------------------------------------------------------------------------------
class CReferencePoseCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CReferencePoseCommand() 
	: BaseClass( "SetReferencePose", METH_VARARGS, "Move the currently selected dag nodes to their reference pose position", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

      if ( args.Count() > 1 )
      {
         g_pScriptMgr->Context().PushSelection();	
         SelectByName( args, 1 );
         g_pScriptMgr->SetReferencePose();
         g_pScriptMgr->Context().PopSelection();
      }
      else
      {
		   g_pScriptMgr->SetReferencePose();
      }
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CReferencePoseCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CReferencePoseCommand );



//-------------------------------------------------------------------------------------------------
// CRemoveConstraintsCommand -- Removes all constraints from the currently selected dag nodes
//-------------------------------------------------------------------------------------------------
class CRemoveConstraintsCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CRemoveConstraintsCommand() 
		: BaseClass( "RemoveConstraints", METH_VARARGS, "Remove all constraints from the selected dag nodes", &m_ParameterMap )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

      if ( args.Count() > 1 )
      {
         g_pScriptMgr->Context().PushSelection();	
         SelectByName( args, 1 );
         g_pScriptMgr->RemoveConstraints();
         g_pScriptMgr->Context().PopSelection();
      }
      else
      {
		   g_pScriptMgr->RemoveConstraints();
      }
		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
	}
};

BEGIN_PY_PARAMETERS( CRemoveConstraintsCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CRemoveConstraintsCommand );



//-------------------------------------------------------------------------------------------------
// CRigHandleCommand -- Command to create a rig handle
//-------------------------------------------------------------------------------------------------
class CRigHandleCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CRigHandleCommand() 
	: BaseClass( "CreateRigHandle", METH_VARARGS | METH_KEYWORDS, "Create a rig handle", &m_ParameterMap )
	{
		m_Pos = vec3_origin;
		m_Rot = vec3_origin;
		m_Group = "";
		m_bPosControl = true;
		m_bRotControl = true;
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Assert( args.Count() >= 2 );
		if ( args.Count() < 2 )
		{
			ScriptError( "Missing arguments, rig handle name must be specified" );
			return PY_NONE_REF;
		}

		const char *handleName = args[ 1 ].String();

		Quaternion q;
		AngleQuaternion( RadianEuler( DEG2RAD( m_Rot.x ), DEG2RAD( m_Rot.y ), DEG2RAD( m_Rot.z ) ), q );
		CDmeRigHandle *pHandle = g_pScriptMgr->CreateRigHandle( handleName, m_Group.String(), m_Pos, q, m_bPosControl, m_bRotControl );
		return CAST_ELEMENT_TO_PY_OBJECT( pHandle );
	}

	virtual void SetDefaults()
	{
		m_Pos = vec3_origin;
		m_Rot = vec3_origin;
		m_Group = "";
		m_bPosControl = true;
		m_bRotControl = true;
	}

	CUtlString	m_Group;
	Vector		m_Pos;
	Vector		m_Rot;
	bool		m_bPosControl;
	bool		m_bRotControl;
};

BEGIN_PY_PARAMETERS( CRigHandleCommand )
	DEFINE_PY_PARAMETER( m_Pos,			PY_FIELD_VECTOR,		"pos",			"Rig handle position" ),
	DEFINE_PY_PARAMETER( m_Rot,			PY_FIELD_VECTOR,		"rot",			"Rig handle rotation (pitch, yaw, roll)" ),
	DEFINE_PY_PARAMETER( m_Group,		PY_FIELD_UTLSTRING,		"group",		"Animation Set Group Name" ),
	DEFINE_PY_PARAMETER( m_bPosControl,	PY_FIELD_BOOLEAN,		"posControl",	"Create a position control and channel for the handle" ),
	DEFINE_PY_PARAMETER( m_bRotControl,	PY_FIELD_BOOLEAN,		"rotControl",	"Create a rotation control and channel for the handle" ),
END_PY_PARAMETERS()

PYTHON_COMMAND_EXTENDED( CRigHandleCommand );


//-------------------------------------------------------------------------------------------------
// CCreateAttachmentHandleCommand -- Command to create a dag node for the specified attachment 
// point
//-------------------------------------------------------------------------------------------------
class CCreateAttachmentHandleCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CCreateAttachmentHandleCommand()
	: BaseClass( "CreateAttachmentHandle", METH_VARARGS, "Create a dag node for an attachment point", &m_ParameterMap )
	{
		
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Assert( args.Count() >= 2 );
		if ( args.Count() < 2 )
		{
			ScriptError( "Missing arguments, attachment handle name must be specified" );
			return PY_NONE_REF;
		}

		CDmeDag *pDag = g_pScriptMgr->CreateAttachmentHandle( args[ 1 ].String() );

		return CAST_ELEMENT_TO_PY_OBJECT( pDag );
	}

	virtual void SetDefaults()
	{

	}
};

BEGIN_PY_PARAMETERS( CCreateAttachmentHandleCommand  )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CCreateAttachmentHandleCommand );


//-------------------------------------------------------------------------------------------------
// CBaseConstraintCommand -- Command for creating a constraint, derived classes define the type of
// constraint to be created.
//-------------------------------------------------------------------------------------------------
class CBaseConstraintCommand : public CBasePythonCommand
{
	typedef CBasePythonCommand BaseClass;
public:
	DECLARE_PY_PARAMETER_DESC();

	CBaseConstraintCommand( EConstraintType eType, char const *pchCommandName, char const *pConstraintHelpText, pydatamap_t *pParameterMap ) 
	: BaseClass( pchCommandName, METH_VARARGS | METH_KEYWORDS, pConstraintHelpText, pParameterMap )
	, m_ContstraintType( eType )
	, m_bMaintainOffset( false )
	, m_bCreateControls( true )
	, m_Weight( 1.0f )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;
		
		CDmeConstraintTarget* pConstraintTarget = NULL;

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();		
			SelectByName( args, 1 );
			pConstraintTarget = g_pScriptMgr->CreateConstraint( m_Name.String(), m_Group.String(), m_ContstraintType, m_bMaintainOffset, m_Weight, m_bCreateControls, true );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			pConstraintTarget = g_pScriptMgr->CreateConstraint( m_Name.String(), m_Group.String(), m_ContstraintType, m_bMaintainOffset, m_Weight, m_bCreateControls, true );		
		}

		return CAST_ELEMENT_TO_PY_OBJECT( pConstraintTarget );
	}

	virtual void SetDefaults()
	{
		m_bMaintainOffset = false;
		m_bCreateControls = true;
		m_Weight = 1.0f;
		m_Group = "";
		m_Name = "";
	}

protected:
	EConstraintType m_ContstraintType;
	bool			m_bMaintainOffset;
	bool			m_bCreateControls;
	float			m_Weight;
	CUtlString		m_Group;
	CUtlString		m_Name;
};

BEGIN_PY_PARAMETERS( CBaseConstraintCommand )
	DEFINE_PY_PARAMETER( m_Name,			PY_FIELD_UTLSTRING,	"name",			"Constraint Name" ),
	DEFINE_PY_PARAMETER( m_Group,			PY_FIELD_UTLSTRING,	"group",		"Animation Set Group Name" ),
	DEFINE_PY_PARAMETER( m_bMaintainOffset,	PY_FIELD_BOOLEAN,	"mo",			"Maintain Offset" ),
	DEFINE_PY_PARAMETER( m_Weight,			PY_FIELD_FLOAT,		"w",			"Weight" ),
	DEFINE_PY_PARAMETER( m_bCreateControls,	PY_FIELD_BOOLEAN,	"controls",		"Create weight controls and channels" )
END_PY_PARAMETERS()


//-------------------------------------------------------------------------------------------------
// CPointConstraintCommand -- Command for creating a point constraint
//-------------------------------------------------------------------------------------------------
class CPointConstraintCommand : public CBaseConstraintCommand
{
public:
	CPointConstraintCommand() 
		: CBaseConstraintCommand( CT_POINT, "PointConstraint", "Create point constraint", &m_ParameterMap )
	{
	}
};

PYTHON_COMMAND_EXTENDED( CPointConstraintCommand );


//-------------------------------------------------------------------------------------------------
// COrientConstraintCommand -- Command for creating an orientation constraint
//-------------------------------------------------------------------------------------------------
class COrientConstraintCommand : public CBaseConstraintCommand
{
public:
	COrientConstraintCommand() 
	: CBaseConstraintCommand( CT_ORIENT, "OrientConstraint", "Create orientation constraint", &m_ParameterMap )
	{
	}
};

PYTHON_COMMAND_EXTENDED( COrientConstraintCommand );


//-------------------------------------------------------------------------------------------------
// CParentConstraintCommand -- Command for creating a parent constraint
//-------------------------------------------------------------------------------------------------
class CParentConstraintCommand : public CBaseConstraintCommand
{
public:
	CParentConstraintCommand() 
		: CBaseConstraintCommand( CT_PARENT, "ParentConstraint", "Create parent constraint", &m_ParameterMap )
	{
	}
};

PYTHON_COMMAND_EXTENDED( CParentConstraintCommand );


//-------------------------------------------------------------------------------------------------
// CAimConstraintCommand -- Command for creating an aim constraint
//-------------------------------------------------------------------------------------------------
class CAimConstraintCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:

	CAimConstraintCommand() 
	: BaseClass( "AimConstraint", METH_VARARGS | METH_KEYWORDS, "Create an aim constraint", &m_ParameterMap  )
	, m_bMaintainOffset( false )
	, m_bCreateControls( true )
	, m_Weight( 1.0f )
	, m_WorldUpVector( vec3_origin )
	, m_pReferenceObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		int space = FindTransformSpaceType( m_WorldUpSpace.String() );
		if ( space < 0 )
			return PY_NONE_REF;

		TransformSpace_t transformSpace = static_cast< TransformSpace_t >( space );
		CDmeDag *pReferenceDag = CastPyObjectToElement< CDmeDag >( m_pReferenceObj );

		CDmeConstraintTarget* pConstraintTarget = NULL;
		
		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();		
			SelectByName( args, 1 );
			pConstraintTarget = g_pScriptMgr->CreateAimConstraint( m_Name.String(), m_Group.String(), m_bMaintainOffset, m_Weight, m_bCreateControls, m_WorldUpVector, transformSpace, pReferenceDag );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			pConstraintTarget = g_pScriptMgr->CreateAimConstraint( m_Name.String(), m_Group.String(), m_bMaintainOffset, m_Weight, m_bCreateControls, m_WorldUpVector, transformSpace, pReferenceDag );		
		}

		return CAST_ELEMENT_TO_PY_OBJECT( pConstraintTarget );
	}

	virtual void SetDefaults()
	{
		m_bMaintainOffset = false;
		m_bCreateControls = true;
		m_Weight = 1.0f;
		m_WorldUpVector = Vector( 0, 0, 1 );
		m_WorldUpSpace = "World";
		m_Group = "";
		m_Name = "";
		m_pReferenceObj = NULL;
	}

private:
	bool			m_bMaintainOffset;
	bool			m_bWorldSpaceUp;
	bool			m_bCreateControls;
	float			m_Weight;
	Vector			m_WorldUpVector;
	CUtlString		m_WorldUpSpace;
	CUtlString		m_Group;
	CUtlString		m_Name;
	PyObject		*m_pReferenceObj;

};


BEGIN_PY_PARAMETERS( CAimConstraintCommand )
	DEFINE_PY_PARAMETER( m_Name,			PY_FIELD_UTLSTRING,	"name",			"Constraint Name" ),
	DEFINE_PY_PARAMETER( m_Group,			PY_FIELD_UTLSTRING,	"group",		"Animation Set Group Name" ),
	DEFINE_PY_PARAMETER( m_bMaintainOffset,	PY_FIELD_BOOLEAN,	"mo",			"Maintain Offset" ),
	DEFINE_PY_PARAMETER( m_Weight,			PY_FIELD_FLOAT,		"w",			"Weight" ),
	DEFINE_PY_PARAMETER( m_WorldUpVector,	PY_FIELD_VECTOR,	"wu",			"World up vector" ),
	DEFINE_PY_PARAMETER( m_WorldUpSpace,	PY_FIELD_UTLSTRING,	"wuSpace",		"World up space" ),
	DEFINE_PY_PARAMETER( m_pReferenceObj,	PY_FIELD_OBJECT,	"refObject",	"Dag node to specify the space world up vector" ),
	DEFINE_PY_PARAMETER( m_bCreateControls,	PY_FIELD_BOOLEAN,	"controls",		"Create weight controls and channels" )
END_PY_PARAMETERS()

PYTHON_COMMAND_EXTENDED( CAimConstraintCommand );



//-------------------------------------------------------------------------------------------------
// CIKConstraintCommmand 
//-------------------------------------------------------------------------------------------------
class CIKConstraintCommand : public CBaseConstraintCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBaseConstraintCommand BaseClass;
public:
	CIKConstraintCommand() 
	: BaseClass( CT_IK, "IKConstraint", "Create 2-bone IK Constraint", &m_ParameterMap )
	, m_PoleVector( 0, 1, 0 )
	, m_pPoleVectorTargetObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pPoleVectorTarget = CastPyObjectToElement< CDmeDag >( m_pPoleVectorTargetObj );
		CDmeConstraintTarget *pConstraintTarget = NULL;

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();		
			SelectByName( args, 1 );
			pConstraintTarget = g_pScriptMgr->CreateIKConstraint( m_Name.String(), m_Group.String(), m_bMaintainOffset, m_bCreateControls, m_PoleVector, pPoleVectorTarget );
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			pConstraintTarget = g_pScriptMgr->CreateIKConstraint( m_Name.String(), m_Group.String(), m_bMaintainOffset, m_bCreateControls, m_PoleVector, pPoleVectorTarget );		
		}

		return CAST_ELEMENT_TO_PY_OBJECT( pConstraintTarget );
	}

	virtual void SetDefaults()
	{
		BaseClass::SetDefaults();
		m_PoleVector = Vector( 0, 1, 0 );
		m_pPoleVectorTargetObj = NULL;
	}

private:

	Vector		m_PoleVector;
	PyObject	*m_pPoleVectorTargetObj;

};

BEGIN_PY_PARAMETERS( CIKConstraintCommand )
	DEFINE_PY_PARAMETER( m_PoleVector,			 PY_FIELD_VECTOR,		"poleVector",	"World space pole vector" ),
	DEFINE_PY_PARAMETER( m_pPoleVectorTargetObj, PY_FIELD_OBJECT,		"pvTarget",		"Pole vector target vector" ),
END_PY_PARAMETERS()

PYTHON_COMMAND_EXTENDED( CIKConstraintCommand );



//-------------------------------------------------------------------------------------------------
// CCreateDagCommand -- Command to create a dag node
//-------------------------------------------------------------------------------------------------
class CCreateDagCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CCreateDagCommand()
	: BaseClass( "CreateDag", METH_VARARGS | METH_KEYWORDS, "Create a dag node and transform controls in the specified animation set", &m_ParameterMap )
	, m_Pos( vec3_origin )
	, m_Rot( vec3_origin )
	, m_pParentObj( NULL )
	, m_pAnimSetObj( NULL )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		Assert( args.Count() >= 2 );
		if ( args.Count() < 2 )
		{
			ScriptError( "Missing arguments, dag node name must be specified" );
			return PY_NONE_REF;
		}

		const char *pName = args[ 1 ].String();
		CDmeAnimationSet *pAnimSet = CastPyObjectToElement< CDmeAnimationSet >( m_pAnimSetObj );
		
		Quaternion orientation;
		AngleQuaternion( RadianEuler( DEG2RAD( m_Rot.x ), DEG2RAD( m_Rot.y ), DEG2RAD( m_Rot.z ) ), orientation );

		CDmeDag *pDag = g_pScriptMgr->CreateDag( pName, m_Pos, orientation, pAnimSet );

		return CAST_ELEMENT_TO_PY_OBJECT( pDag );
	}

	virtual void SetDefaults()
	{
		m_pAnimSetObj = NULL;
	}

private:

	Vector		m_Pos;
	Vector		m_Rot;
	PyObject	*m_pParentObj;
	PyObject	*m_pAnimSetObj;
};

BEGIN_PY_PARAMETERS( CCreateDagCommand )
	DEFINE_PY_PARAMETER( m_Pos,				PY_FIELD_VECTOR,	"pos",		"Dag position" ),
	DEFINE_PY_PARAMETER( m_Rot,				PY_FIELD_VECTOR,	"rot",		"Rag rotation (pitch, yaw, roll)" ),
	DEFINE_PY_PARAMETER( m_pAnimSetObj,		PY_FIELD_OBJECT,	"animSet",	"Animation set to which the dag is to be added." ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CCreateDagCommand );



//-------------------------------------------------------------------------------------------------
// CPrintDagOperator -- Print an ordered list of the operators for the selected dag node
//-------------------------------------------------------------------------------------------------
class CPrintDagOperatorsCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();
	typedef CBasePythonCommand BaseClass;

public:
	CPrintDagOperatorsCommand() 
	: BaseClass( "PrintDagOperators", METH_VARARGS | METH_KEYWORDS, "Print an ordered list of operators for the selected dag node", &m_ParameterMap )
	, m_bLocal( false )
	{
	}

	virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs  )
	{
		if ( g_pScriptMgr == NULL )
			return PY_NONE_REF;

		CDmeDag *pDag = NULL;

		if ( args.Count() > 1 )
		{
			g_pScriptMgr->Context().PushSelection();	
			SelectByName( args, 1 );
			pDag = g_pScriptMgr->Context().GetFirstSelectedDag();
			g_pScriptMgr->Context().PopSelection();
		}
		else
		{
			pDag = g_pScriptMgr->Context().GetFirstSelectedDag();
		}

		if ( pDag )
		{
			CUtlVector< CDmeOperator* > operatorList;
			if ( m_bLocal )
			{
				pDag->FindLocalOperators( operatorList );
			}
			else
			{
				pDag->FindRelevantOperators( operatorList );
			}

			Msg( "Operators for dag node '%s': \n", pDag->GetName() );
			for ( int i = 0; i < operatorList.Count(); ++i )
			{
				Msg( " %s\n", operatorList[ i ]->GetName() );
			}
		}

		return PY_NONE_REF;
	}

	virtual void SetDefaults()
	{
		m_bLocal = false;
	}

private:

	bool m_bLocal;
};

BEGIN_PY_PARAMETERS( CPrintDagOperatorsCommand )
DEFINE_PY_PARAMETER( m_bLocal,			PY_FIELD_BOOLEAN,		"local",	"local only" ),
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CPrintDagOperatorsCommand );




//-------------------------------------------------------------------------------------------------
// Purpose: Command to print to the console
//-------------------------------------------------------------------------------------------------
PYTHON_COMMAND( Msg, METH_VARARGS, "Redirects stdout" )
{
	char *pchMsg = NULL;
	if ( !PyArg_ParseTuple(pArgs, "s", &pchMsg) ) 
		return PY_NONE_REF;
	Msg("%s", pchMsg); 

	Py_INCREF(Py_None);
	return Py_None;
}


//-------------------------------------------------------------------------------------------------
// Purpose: Command to print to the console
//-------------------------------------------------------------------------------------------------
PYTHON_COMMAND( ErrMsg, METH_VARARGS, "Redirects stderr" )
{
	char *pchMsg = NULL;
	if ( !PyArg_ParseTuple(pArgs, "s", &pchMsg) ) 
		return PY_NONE_REF;
	Warning("%s", pchMsg); 

	if ( g_pScriptMgr )
	{
		g_pScriptMgr->AppendErrorMessage( pchMsg );
	}

	Py_INCREF(Py_None);
	return Py_None;
}
