//======= Copyright © 1996-2007, Valve Corporation, All rights reserved. ======
//
// Purpose: Python animEngine interface
//
//=============================================================================


#include <iostream>

// Python includes
#include <Python.h>


// Local includes
#include "pyAnimEngine.h"
#include "utilEngine.h"


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *Load( const char *pFileName )
{
	EtInt nCurveCount = 0;
	EtChannel *pEtChannel = engineAnimReadCurves( pFileName, &nCurveCount );
	if ( !pEtChannel )
		Py_RETURN_NONE;

	PyObject *pCurveList = PyList_New( 0 );
	if ( !pCurveList )
		Py_RETURN_NONE;

	while ( pEtChannel )
	{
		PyObject *pCurve = ToPython( pEtChannel );
		if ( pCurve && PyObject_IsTrue( pCurve ) )
		{
			PyList_Append( pCurveList, pCurve );
		}

		// DEBUG
		std::cout << " * " << pEtChannel->channel << " @ 7.6 = " << engineAnimEvaluate( pEtChannel->curve, 7.6 ) << std::endl;

		pEtChannel = pEtChannel->next;
	}

	engineAnimFreeChannelList( pEtChannel );

	return pCurveList;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
PyObject *ToPython( EtChannel *pEtChannel )
{
	if ( !pEtChannel )
		Py_RETURN_NONE;

	EtCurve *pEtCurve = pEtChannel->curve;
	if ( !pEtCurve || pEtCurve->numKeys <= 0 )
		Py_RETURN_NONE;

	PyObject *pAnimCurveMod = PyImport_ImportModule( "animCurve" );
	if ( !pAnimCurveMod )
		Py_RETURN_NONE;

	PyObject *pAnimCurveClass = PyObject_GetAttrString( pAnimCurveMod, "AnimCurve" );
	if ( !pAnimCurveClass )
		Py_RETURN_NONE;

	PyObject *pCurve = PyObject_CallObject( pAnimCurveClass, NULL );

	if ( pCurve )
	{
		PyObject_SetAttrString( pCurve, "m_name", PyString_FromString( reinterpret_cast< char * >( pEtChannel->channel ) ) );
		PyObject_SetAttrString( pCurve, "m_bWeighted", PyInt_FromLong( pEtCurve->isWeighted ) );
		PyObject_SetAttrString( pCurve, "m_bStatic", PyInt_FromLong( pEtCurve->isStatic ) );
		PyObject_SetAttrString( pCurve, "m_preInfinity", PyInt_FromLong( pEtCurve->preInfinity ) );
		PyObject_SetAttrString( pCurve, "m_postInfinity", PyInt_FromLong( pEtCurve->postInfinity ) );

		PyObject *pAddKey = PyObject_GetAttrString( pCurve, "AddKey" );

		if ( pAddKey )
		{
			const EtKey *const pKeyEnd = pEtCurve->keyList + pEtCurve->numKeys;
			for ( const EtKey *pKey = pEtCurve->keyList; pKey < pKeyEnd; ++pKey )
			{
				PyObject_CallFunction( pAddKey, "f, f, f, f, f, f",
					pKey->time,
					pKey->value,
					pKey->inTanX,
					pKey->inTanY,
					pKey->outTanX,
					pKey->outTanY );
			}

			Py_DECREF( pAddKey );
		}
	}

	Py_DECREF( pAnimCurveClass );

	return pCurve;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
EtChannel *FromPython( PyObject *pPyCurve )
{
	PyObject *pm_name = PyObject_GetAttrString( pPyCurve, "m_name" );
	if ( !pm_name || pm_name == Py_None )
	{
		PyErr_Clear();
		return NULL;
	}

	PyObject *pm_keys = PyObject_GetAttrString( pPyCurve, "m_keys" );
	if ( !pm_keys || pm_keys == Py_None )
	{
		PyErr_Clear();
		Py_DECREF( pm_name );
		return NULL;
	}


	PyObject *pm_bWeighted = PyObject_GetAttrString( pPyCurve, "m_bWeighted" );
	if ( !pm_bWeighted || pm_bWeighted == Py_None )
	{
		PyErr_Clear();
		Py_DECREF( pm_name );
		Py_DECREF( pm_keys );
		return NULL;
	}

	PyObject *pm_bStatic = PyObject_GetAttrString( pPyCurve, "m_bStatic" );
	if ( !pm_bStatic || pm_bStatic == Py_None )
	{
		PyErr_Clear();
		Py_DECREF( pm_name );
		Py_DECREF( pm_keys );
		Py_DECREF( pm_bWeighted );
		return NULL;
	}

	PyObject *pm_preInfinity = PyObject_GetAttrString( pPyCurve, "m_preInfinity" );
	if ( !pm_preInfinity || pm_preInfinity == Py_None )
	{
		PyErr_Clear();
		Py_DECREF( pm_name );
		Py_DECREF( pm_keys );
		Py_DECREF( pm_bWeighted );
		Py_DECREF( pm_bStatic );
		return NULL;
	}

	PyObject *pm_postInfinity = PyObject_GetAttrString( pPyCurve, "m_postInfinity" );
	if ( !pm_postInfinity || pm_postInfinity == Py_None )
	{
		PyErr_Clear();
		Py_DECREF( pm_name );
		Py_DECREF( pm_keys );
		Py_DECREF( pm_bWeighted );
		Py_DECREF( pm_bStatic );
		Py_DECREF( pm_preInfinity );
		return NULL;
	}

	const int nKeyCount = PyDict_Size( pm_keys );

	EtChannel *pEtChannel = NULL;

	if ( nKeyCount > 0 )
	{
		pEtChannel = reinterpret_cast< EtChannel * >( engineUtilAllocate( sizeof( EtChannel ) ) );
		if ( pEtChannel != kEngineNULL )
		{
			EtCurve *pEtCurve = reinterpret_cast< EtCurve * >( engineUtilAllocate( sizeof( EtCurve ) + ( ( nKeyCount - 1 ) * sizeof( EtKey ) ) ) );
			if ( pEtCurve != kEngineNULL )
			{
				pEtChannel->channel = engineUtilAllocate( static_cast< EtInt >( strlen( PyString_AsString( pm_name ) ) + 1 ) );
				engineUtilCopyString( reinterpret_cast< EtByte * >( PyString_AsString( pm_name ) ), pEtChannel->channel );
				pEtChannel->curve = pEtCurve;
				pEtChannel->next = kEngineNULL;

				pEtCurve->numKeys = nKeyCount;
				pEtCurve->isWeighted = PyInt_AsLong( pm_bWeighted ) != 0;
				pEtCurve->isStatic = PyInt_AsLong( pm_bStatic ) != 0;

				// Initialize the curve computation cache
				pEtCurve->lastKey = kEngineNULL;
				pEtCurve->lastIndex = -1;
				pEtCurve->lastInterval = -1;
				pEtCurve->isStep = kEngineFALSE;
				pEtCurve->isStepNext = kEngineFALSE;

				PyObject *pPyKeyList = PyDict_Keys( pm_keys );
				if ( pPyKeyList && pPyKeyList != Py_None )
				{
					if ( PyList_Sort( pPyKeyList ) == 0 )
					{
						const Py_ssize_t nKeyCount = PyList_Size( pPyKeyList );
						for ( Py_ssize_t nKeyIndex = 0; nKeyIndex < nKeyCount; ++nKeyIndex )
						{
							EtKey *pEtKey = pEtCurve->keyList + nKeyIndex;
							memset( pEtKey, 0, sizeof( EtKey ) );

							PyObject *pPyVal = PyDict_GetItem( pm_keys, PyList_GetItem( pPyKeyList, nKeyIndex ) );
							if ( !pPyVal || pPyVal == Py_None )
								continue;

							PyObject *pTime = PyObject_GetAttrString( pPyVal, "m_flTime" );
							pEtKey->time = PyFloat_AsDouble( pTime );
							Py_DECREF( pTime );

							PyObject *pValue = PyObject_GetAttrString( pPyVal, "m_flValue" );
							pEtKey->value = PyFloat_AsDouble( pValue );
							Py_DECREF( pValue );

							PyObject *pInTanX = PyObject_GetAttrString( pPyVal, "m_flInTanX" );
							pEtKey->inTanX = PyFloat_AsDouble( pInTanX );
							Py_DECREF( pInTanX );

							PyObject *pInTanY = PyObject_GetAttrString( pPyVal, "m_flInTanY" );
							pEtKey->inTanY = PyFloat_AsDouble( pInTanY );
							Py_DECREF( pInTanY );

							PyObject *pOutTanX = PyObject_GetAttrString( pPyVal, "m_flOutTanX" );
							pEtKey->outTanX = PyFloat_AsDouble( pOutTanX );
							Py_DECREF( pOutTanX );

							PyObject *pOutTanY = PyObject_GetAttrString( pPyVal, "m_flOutTanY" );
							pEtKey->outTanY = PyFloat_AsDouble( pOutTanY );
							Py_DECREF( pOutTanY );
						}
					}

					Py_DECREF( pPyKeyList );
				}
			}
			else
			{
				engineUtilFree( reinterpret_cast< EtByte * >( pEtChannel ) );
				pEtChannel = NULL;
			}
		}
	}

	Py_DECREF( pm_name );
	Py_DECREF( pm_keys );
	Py_DECREF( pm_bWeighted );
	Py_DECREF( pm_bStatic );
	Py_DECREF( pm_preInfinity );
	Py_DECREF( pm_postInfinity );

	return pEtChannel;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
float Eval( PyObject *pPyCurve, float flTime )
{
	// TODO: Cache the Maya animEngine version of the curve

	EtChannel *pEtChannel = FromPython( pPyCurve );
	if ( !pEtChannel )
		return 0.0f;

	EtCurve *pEtCurve = pEtChannel->curve;
	if ( !pEtCurve )
		return 0.0f;

	const float flValue = engineAnimEvaluate( pEtCurve, flTime );

	engineAnimFreeChannelList( pEtChannel );

	return flValue;
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
float Derv( PyObject *pPyCurve, float flTime )
{
	// TODO: Cache the Maya animEngine version of the curve

	EtChannel *pEtChannel = FromPython( pPyCurve );
	if ( !pEtChannel )
		return 0.0f;

	EtCurve *pEtCurve = pEtChannel->curve;
	if ( !pEtCurve )
		return 0.0f;

	const float flValue = engineAnimDerivative( pEtCurve, flTime );

	engineAnimFreeChannelList( pEtChannel );

	return flValue;
}