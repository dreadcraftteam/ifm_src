//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "unitlib/unitlib.h"
#include "sfmobjects/grapheditor.h"
#include "tier1/FmtStr.h"



//-----------------------------------------------------------------------------
// Determine if the specified quaternions are reasonable close on a per 
// component basis.
//-----------------------------------------------------------------------------
bool QuaternionsAreEqual( const Quaternion &quatA, const Quaternion &quatB )
{
	const float tolerance = 0.1f;

	Quaternion quatC;
	QuaternionAlign( quatA, quatB, quatC );

	if ( fabs( quatA.x - quatC.x ) > tolerance ) return false;
	if ( fabs( quatA.y - quatC.y ) > tolerance ) return false;
	if ( fabs( quatA.z - quatC.z ) > tolerance ) return false;
	if ( fabs( quatA.w - quatC.w ) > tolerance ) return false;

	return true;
}

//-----------------------------------------------------------------------------
// Convert a Euler angle to a quaternion using x,y,z rotation
//-----------------------------------------------------------------------------
Quaternion EulerToQuaternionRefXYZ( const Vector &vAngle )
{
	Quaternion quat;

	float sx, cx, sy, cy, sz, cz; 
	SinCos( vAngle.x * 0.5f, &sx, &cx );
	SinCos( vAngle.y * 0.5f, &sy, &cy );
	SinCos( vAngle.z * 0.5f, &sz, &cz );

	Quaternion qX( sx,  0,  0, cx );
	Quaternion qY( 0,  sy,  0, cy );
	Quaternion qZ( 0,   0, sz, cz );

	Quaternion qXY;
	QuaternionMult( qY, qX, qXY );
	QuaternionMult( qZ, qXY, quat );

	return quat;
}


//-----------------------------------------------------------------------------
// Test conversion of quaternions constructed from an axis and rotation at 
// multiple angles.
//-----------------------------------------------------------------------------
void TestEulerQuaternionAxis( const Vector &axis )
{
	Vector unitAxis = axis.Normalized();
	Vector testRotation = vec3_origin;
	Vector testAbsRotation = vec3_origin;
	
	// Test quaternion -> Euler -> quaternion
	for ( int i = -360; i <= 360; ++i )
	{
		Quaternion qAxis;
		AxisAngleQuaternion( unitAxis, (float)i, qAxis );
		QuaternionToEuler( qAxis, testRotation, testAbsRotation );

		Quaternion qResult;
		EulerToQuaternion( testRotation, qResult );
		Shipping_Assert( QuaternionsAreEqual( qAxis, qResult ) );
	}
}



//-----------------------------------------------------------------------------
// Perform basic Quaternion to Euler and Euler to Quaternion tests
//-----------------------------------------------------------------------------
void TestEulerQuaternionConversion()
{
	const float flTol = 0.001f;
	const float PIOver2 = M_PI_F * 0.5f;

	Vector testRotation = Vector( 0, 0, 0 );
	Vector testAbsRotation = Vector( 0, 0, 0 );

	Vector xAxis( 1, 0, 0 );
	Vector yAxis( 0, 1, 0 );
	Vector zAxis( 0, 0, 1 );

	Quaternion qResult;

	// Test some particularly problematic cases
	Quaternion qX;
	AxisAngleQuaternion( xAxis, 90.0f, qX );
	QuaternionToEuler( qX, testRotation, testAbsRotation );
	EulerToQuaternion( testRotation, qResult );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.x, flTol  ) );
	Shipping_Assert( QuaternionsAreEqual( qX, qResult ) );

	Quaternion qY;
	AxisAngleQuaternion( yAxis, 90.0f, qY );
	QuaternionToEuler( qY, testRotation, testAbsRotation );
	EulerToQuaternion( testRotation, qResult );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.y, flTol ) );
	Shipping_Assert( QuaternionsAreEqual( qY, qResult ) );

	Quaternion qZ;
	AxisAngleQuaternion( zAxis, 90.0f, qZ );
	QuaternionToEuler( qZ, testRotation, testAbsRotation );
	EulerToQuaternion( testRotation, qResult );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.z, flTol ) );
	Shipping_Assert( QuaternionsAreEqual( qZ, qResult ) );

	Quaternion qXY;
	QuaternionMult( qY, qX, qXY );
	QuaternionToEuler( qXY, testRotation, testAbsRotation );
	EulerToQuaternion( testRotation, qResult );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.y, flTol ) );
	Shipping_Assert( QuaternionsAreEqual( qXY, qResult ) );

	Quaternion qYZ;
	QuaternionMult( qZ, qY, qYZ );
	QuaternionToEuler( qYZ, testRotation, testAbsRotation );
	EulerToQuaternion( testRotation, qResult );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.y, flTol ) );
	Shipping_Assert( CloseEnough( PIOver2, testRotation.z, flTol ) );
	Shipping_Assert( QuaternionsAreEqual( qYZ, qResult ) );

	// Test constructing a quaternions by axis angle and 
	// converting them to Euler and back to quaternion.
	TestEulerQuaternionAxis( xAxis );
	TestEulerQuaternionAxis( yAxis );
	TestEulerQuaternionAxis( zAxis );
	TestEulerQuaternionAxis( Vector( 0, 1, 1 ) );
	TestEulerQuaternionAxis( Vector( 1, 0, 1 ) );
	TestEulerQuaternionAxis( Vector( 1, 1, 0 ) );
	TestEulerQuaternionAxis( Vector( 1, 1, 1 ) );
	TestEulerQuaternionAxis( Vector( 1, -1, 1 ) );
	TestEulerQuaternionAxis( Vector( -1, -1, 1 ) );
	TestEulerQuaternionAxis( Vector( -1, 1, -1 ) );


	// Test converting for Euler to Quaternion and back to Euler.
	float xStep = M_PI_F / 180.0f;
	float yStep = M_PI_F / 100.0f;
	float zStep = M_PI_F / 333.0f;

	Vector eulerRot = vec3_origin;
	Vector eulerRotAbs = vec3_origin;

	for ( int i = 0; i < 2100; ++i )
	{
		if ( i == 700 )
		{
			xStep = -xStep;
			yStep = -yStep;
			zStep = -zStep;
		}

		// Construct the quaternion using the test reference method
		Quaternion qRefXYZ = EulerToQuaternionRefXYZ( eulerRot );
		
		// Make sure AngleQuaternion provides the same result 
		// (i.e. uses the same rotation order )
		Quaternion qRadAngle;
		RadianEuler radEuler( eulerRot.x, eulerRot.y, eulerRot.z );
		AngleQuaternion( radEuler, qRadAngle );
		Shipping_Assert( QuaternionsAreEqual( qRefXYZ, qRadAngle ) );
		
		// Make sure the curve editing method gives the same approximate result,
		// note that it may differ some due to the Y offset added to prevent
		// singularity cases in converting from the quaternion back to Euler.
		Quaternion qRot;
		EulerToQuaternion( eulerRot, qRot );
		Shipping_Assert( QuaternionsAreEqual( qRefXYZ, qRot ) );

		// Now convert back to Euler. Note that we set input to the result we want because the 
		//  algorithm tries to construct the value the is closest to the input value, this is 
		// normally used to improve the continuity of the log data, but here it is used to guide 
		// the algorithm to give us the particular result we want, since there are many.
		Vector rotResult = eulerRot;
		Vector rotResultAbs = eulerRotAbs;
		QuaternionToEuler( qRot, rotResult, rotResultAbs );
		
		Shipping_Assert( CloseEnough( rotResultAbs.x, eulerRotAbs.x, 0.01f ) );
		Shipping_Assert( CloseEnough( rotResultAbs.y, eulerRotAbs.y, 0.05f ) );
		Shipping_Assert( CloseEnough( rotResultAbs.z, eulerRotAbs.z, 0.01f ) );

		eulerRotAbs.x += xStep;
		eulerRotAbs.y += yStep;
		eulerRotAbs.z += zStep;	

		eulerRot.x += xStep;
		eulerRot.y += yStep;
		eulerRot.z += zStep;	
		eulerRot.x = ( eulerRot.x >  M_PI_F ) ? ( eulerRot.x - ( M_PI_F * 2.0f ) ) : eulerRot.x;
		eulerRot.y = ( eulerRot.y >  M_PI_F ) ? ( eulerRot.y - ( M_PI_F * 2.0f ) ) : eulerRot.y;
		eulerRot.z = ( eulerRot.z >  M_PI_F ) ? ( eulerRot.z - ( M_PI_F * 2.0f ) ) : eulerRot.z;
		eulerRot.x = ( eulerRot.x < -M_PI_F ) ? ( eulerRot.x + ( M_PI_F * 2.0f ) ) : eulerRot.x;
		eulerRot.y = ( eulerRot.y < -M_PI_F ) ? ( eulerRot.y + ( M_PI_F * 2.0f ) ) : eulerRot.y;
		eulerRot.z = ( eulerRot.z < -M_PI_F ) ? ( eulerRot.z + ( M_PI_F * 2.0f ) ) : eulerRot.z;
	}


}

void GraphEditorTests( DmFileId_t fileid )
{
	CDisableUndoScopeGuard disableUndoSG;

	CGraphEditor graphEditor;
	CDmeGraphEditorState *pEditorState = CreateElement< CDmeGraphEditorState >( "testGraphEditorState", fileid );
	graphEditor.SetStateElement( pEditorState );

	CDmeChannel *pPosChannel = CreateElement< CDmeChannel >( "testPosChannel", fileid );
	pPosChannel->CreateLog( AT_VECTOR3 );
	pPosChannel->SetMode( CM_PLAY );

	CDmeChannel *pRotChannel = CreateElement< CDmeChannel >( "testRotChannel", fileid );
	pRotChannel->CreateLog( AT_QUATERNION );
	pRotChannel->SetMode( CM_PLAY );

	DmeFramerate_t framerate( 30 );
	DmeClipStack_t clipstack;
	CDmeGraphEditorCurve *pPosCurve = pEditorState->AddCurve( pPosChannel, framerate, false, clipstack );
	CDmeGraphEditorCurve *pRotCurve = pEditorState->AddCurve( pRotChannel, framerate, false, clipstack );

	// Verify that the curves were correctly added and that find works
	Shipping_Assert( pEditorState->FindCurve( pPosChannel ) == pPosCurve );
	Shipping_Assert( pEditorState->FindCurve( pRotChannel ) == pRotCurve );



}


DEFINE_TESTCASE_NOSUITE( DmxTestCurveEdit )
{
	Msg( "Running curve editing tests...\n" );

	DmFileId_t fileId = g_pDataModel->FindOrCreateFileId( "<DmxTestCurveEdit>" );

	// Run some basic tests on the Euler angle to quaternion conversion
	TestEulerQuaternionConversion();

	// Run the tests on the graph editor functionality
	GraphEditorTests( fileId );


	g_pDataModel->ClearUndo();
	g_pDataModel->RemoveFileId( fileId );
}