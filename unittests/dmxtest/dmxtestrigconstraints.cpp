//====== Copyright © 1996-2008, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "unitlib/unitlib.h"
#include "datamodel/dmelement.h"
#include "movieobjects/movieobjects.h"
#include "datamodel/dmelementfactoryhelper.h"
#include "datamodel/idatamodel.h"

#include "movieobjects/dmedag.h"
#include "movieobjects/dmetransform.h"


#include "movieobjects/dmerighandle.h"
#include "movieobjects/dmerigconstraintoperators.h"
#include "tier1/FmtStr.h"
// Embed python
#include "python/2.5/Python.h"
#include "python/valvePython/valvePython.h"


class CRigTester
{
public:

	void Init();
	void Shutdown();

	void Run();

private:

	void RunPointConstraint();
	void RunOrientConstraint();
	void RunAimConstraint();
	void RunIKConstraint();
	void RunParentConstraint();

	void OperateAndCheckPosition( CDmeDag *pBone, const Vector &expectedSlavePosition, const Quaternion &expectedSlaveOrientation );
	void RunPointConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights );
	void RunOrientConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights );
	void RunAimConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights );
	void RunParentConstraintTest( CDmeDag *pRoot, CDmeDag *pBone, Vector handleOffset, QAngle handleRot, Vector vecExpectedBonePos );

	void RunIKConstraintTest( const Vector &endEffector, CDmeDag *pHip, CDmeDag *pKnee, CDmeDag *pFoot, CDmeDag *pPoleVectorTarget, const Vector &footPos, const Vector &kneePos );

	CUtlVector< CDmeHandle< CDmeRigHandle > > m_Handles;
	CUtlVector< CDmeDag * >      m_HandlesAsDmeDags;
	CUtlVector< IDmeOperator * > m_Operators;

	CDmeRigPointConstraintOperator	 *m_pPointConstraint;
	CDmeRigOrientConstraintOperator	 *m_pOrientConstraint;
	CDmeRigAimConstraintOperator	 *m_pAimConstraint;
	CDmeRigIKConstraintOperator		 *m_pIKConstraint;
	CDmeRigParentConstraintOperator	 *m_pParentConstraint;

	DmFileId_t					m_FileId;
	int							m_nElementCount;
};

struct HandleInfo_t
{
	char const *pchName;
	Vector		worldPos;
	QAngle		worldAng;
};

static HandleInfo_t g_pInfo[] =
{
	{ "handle1", Vector( 100, 0, 0 ), QAngle( 0, 0, 0 ) },
	{ "handle2", Vector( 0, 100, 0 ), QAngle( 0, 30, 0 ) },
	{ "handle3", Vector( 0, 0, 100 ), QAngle( 0, 60, 0 ) },
};

void CRigTester::Init()
{
	m_FileId = g_pDataModel->FindOrCreateFileId( "<DmxTestDmeRigConstraints>" );
	m_nElementCount = g_pDataModel->GetAllocatedElementCount();
	Shipping_Assert( m_nElementCount == 0 );

	g_pDmElementFramework->BeginEdit();

	for ( int i = 0; i < ARRAYSIZE( g_pInfo ); ++i )
	{
		HandleInfo_t &info = g_pInfo[ i ];

		CDmeRigHandle *pHandle = CreateElement<CDmeRigHandle>( info.pchName, m_FileId );
		Shipping_Assert( pHandle );

		matrix3x4_t m;
		SetIdentityMatrix( m );
		AngleMatrix( info.worldAng, info.worldPos, m );
		pHandle->SetAbsTransform( m );

		CDmeHandle< CDmeRigHandle > h;
		h = pHandle;
		g_pDataModel->DontAutoDelete( pHandle->GetHandle() );
		m_Handles.AddToTail( h );
		m_HandlesAsDmeDags.AddToTail( static_cast< CDmeDag * >( pHandle ) );
	}
}

void CRigTester::Shutdown()
{
	for ( int i = 0 ; i < m_Handles.Count(); ++i )
	{
		DestroyElement( m_Handles[ i ] );
	}

	Shipping_Assert( g_pDataModel->GetAllocatedElementCount() == m_nElementCount );
	g_pDataModel->RemoveFileId( m_FileId );
}

void CRigTester::OperateAndCheckPosition( CDmeDag *pBone, const Vector &expectedSlavePosition, const Quaternion &expectedSlaveOrientation )
{
	g_pDmElementFramework->SetOperators( m_Operators );
	g_pDmElementFramework->Operate( false );
	g_pDmElementFramework->Resolve();

	g_pDmElementFramework->BeginEdit();

	matrix3x4_t abs;
	pBone->GetAbsTransform( abs );

	Vector p;
	Quaternion q;

	MatrixAngles( abs, q, p );

	Shipping_Assert( VectorsAreEqual( p, expectedSlavePosition, 0.01f ) );

	float flAngDiff = QuaternionAngleDiff( q, expectedSlaveOrientation );
	Shipping_Assert( flAngDiff <= 0.001f );
}

void CRigTester::RunPointConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights )
{
	Shipping_Assert( nCount <= ARRAYSIZE( g_pInfo ) );

	Vector bonePos;
	bonePos.Init( 500, 500, 500 );
	Quaternion boneOrientation;
	boneOrientation.Init( 0, 0, 0, 1 );

	matrix3x4_t abs;
	SetIdentityMatrix( abs );
	PositionMatrix( bonePos, abs );
	pBone->SetAbsTransform( abs );

	float flWeightSum = 0.0f;

	m_pPointConstraint->ClearHandles();

	Vector checkPos( 0, 0, 0 );

	m_pPointConstraint->SetSlave( pBone );

	for ( int i = 0; i < nCount; ++i )
	{
		checkPos += ( flHandleWeights[ i ] * g_pInfo[ i ].worldPos );
		flWeightSum += flHandleWeights[ i ];
	}

	checkPos *= 1.0f / flWeightSum;
	if ( !bPreserveOffset )
	{
		bonePos = checkPos;
	}

	// Now hook it up
	m_pPointConstraint->AddHandles( nCount, m_HandlesAsDmeDags.Base(), flHandleWeights, bPreserveOffset, NULL );

	OperateAndCheckPosition( pBone, bonePos, boneOrientation );
}

void CRigTester::RunPointConstraint()
{
	m_Operators.RemoveAll();
	// Now create the operator
	m_pPointConstraint = CreateElement<CDmeRigPointConstraintOperator>( "pointconstraint", m_FileId );
	Shipping_Assert( m_pPointConstraint );
	m_Operators.AddToTail( m_pPointConstraint );
	m_pPointConstraint->SetMode( RM_FORWARD );

	CDmeDag *pBone = CreateElement<CDmeDag>( "bip_01_pelvis", m_FileId );
	Shipping_Assert( pBone );
	matrix3x4_t I;
	SetIdentityMatrix( I );
	pBone->SetAbsTransform( I );
	
	// These are the tests that we run w/o any log data

	for ( int iPreserve = 0; iPreserve <= 1; ++iPreserve )
	{
		bool bPreserveOffset = iPreserve ? true : false;
		// Run Tests
		float flTest1[] = { 1.0f };
		RunPointConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest1 ), flTest1 );
		float flTest2[] = { 1.0f, 1.0f };
		RunPointConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest2 ), flTest2 );
		// Now change weights
		float flTest3[] = { 0.25f, 0.75f };
		RunPointConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest3 ), flTest3 );
		// Now all three with weights != 1.0f sum
		float flTest4[] = { 0.25f, 1.0f, 5.0f };
		RunPointConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest4 ), flTest4 );
	}

	DestroyElement( pBone );
	DestroyElement( m_pPointConstraint );
	m_pPointConstraint = NULL;
}

void CRigTester::RunOrientConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights )
{
	Shipping_Assert( nCount <= ARRAYSIZE( g_pInfo ) );

	Vector bonePos;
	bonePos.Init( 500, 500, 500 );
	Quaternion boneOrientation;
	QAngle boneAng( 0, 45, 0 );
	AngleQuaternion( boneAng, boneOrientation );

	matrix3x4_t abs;
	AngleMatrix( boneOrientation, bonePos, abs );
	pBone->SetAbsTransform( abs );

	float flWeightSum = 0.0f;

	m_pOrientConstraint->ClearHandles();

	// HACK we're doing the math with Euler angles here, but the actual code uses
	//  a weighted average of quaternions
	QAngle checkAng( 0, 0, 0 );

	m_pOrientConstraint->SetSlave( pBone );

	for ( int i = 0; i < nCount; ++i )
	{
	
		checkAng += ( flHandleWeights[ i ] * g_pInfo[ i ].worldAng );
		flWeightSum += flHandleWeights[ i ];
	}

	checkAng *= 1.0f / flWeightSum;
	if ( !bPreserveOffset )
	{
		AngleQuaternion( checkAng, boneOrientation );
	}

	// Now hook it up
	m_pOrientConstraint->AddHandles( nCount, m_HandlesAsDmeDags.Base(), flHandleWeights, bPreserveOffset, NULL );

	OperateAndCheckPosition( pBone, bonePos, boneOrientation );
}

void CRigTester::RunOrientConstraint()
{
	m_Operators.RemoveAll();
	// Now create the operator
	m_pOrientConstraint = CreateElement<CDmeRigOrientConstraintOperator>( "orientconstraint", m_FileId );
	Shipping_Assert( m_pOrientConstraint );
	m_Operators.AddToTail( m_pOrientConstraint );
	m_pOrientConstraint->SetMode( RM_FORWARD );

	CDmeDag *pBone = CreateElement<CDmeDag>( "bip_01_pelvis", m_FileId );
	Shipping_Assert( pBone );
	matrix3x4_t I;
	SetIdentityMatrix( I );
	pBone->SetAbsTransform( I );

	// These are the tests that we run w/o any log data

	for ( int iPreserve = 0; iPreserve <= 1; ++iPreserve )
	{
		bool bPreserveOffset = iPreserve ? true : false;
		// Run Tests
		float flTest1[] = { 1.0f };
		RunOrientConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest1 ), flTest1 );
		float flTest2[] = { 1.0f, 1.0f };
		RunOrientConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest2 ), flTest2 );
		// Now change weights
		float flTest3[] = { 0.25f, 0.75f };
		RunOrientConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest3 ), flTest3 );
		// Now all three with weights != 1.0f sum
		float flTest4[] = { 0.25f, 1.0f, 5.0f };
		RunOrientConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest4 ), flTest4 );
	}

	DestroyElement( pBone );
	DestroyElement( m_pOrientConstraint );
	m_pOrientConstraint = NULL;
}

void CRigTester::RunAimConstraintTest( bool bPreserveOffset, CDmeDag *pBone, int nCount, float *flHandleWeights )
{
	Shipping_Assert( nCount <= ARRAYSIZE( g_pInfo ) );

	Vector bonePos;
	bonePos.Init( 500, 500, 500 );
	Quaternion boneOrientation;
	QAngle boneAng( 0, 0, 0 );
	AngleQuaternion( boneAng, boneOrientation );

	matrix3x4_t abs;
	AngleMatrix( boneOrientation, bonePos, abs );
	pBone->SetAbsTransform( abs );

	float flWeightSum = 0.0f;

	m_pAimConstraint->ClearHandles();

	Vector checkPos( 0, 0, 0 );

	m_pAimConstraint->SetSlave( pBone );

	for ( int i = 0; i < nCount; ++i )
	{
		checkPos += ( flHandleWeights[ i ] * g_pInfo[ i ].worldPos );
		flWeightSum += flHandleWeights[ i ];
	}

	checkPos *= 1.0f / flWeightSum;

	Vector forward = checkPos - bonePos;
	forward.NormalizeInPlace();

	if ( !bPreserveOffset )
	{
		QuaternionLookAt( forward, Vector( 0, 0, 1 ), boneOrientation );
	}

	m_pAimConstraint->AddHandles( nCount, m_HandlesAsDmeDags.Base(), flHandleWeights, bPreserveOffset, NULL );
	m_pAimConstraint->SetUpVector( Vector( 0, 0, 1 ), bPreserveOffset, NULL );

	OperateAndCheckPosition( pBone, bonePos, boneOrientation );
}

void CRigTester::RunAimConstraint()
{
	m_Operators.RemoveAll();
	// Now create the operator
	m_pAimConstraint = CreateElement<CDmeRigAimConstraintOperator>( "aimconstraint", m_FileId );
	Shipping_Assert( m_pAimConstraint );
	m_Operators.AddToTail( m_pAimConstraint );
	m_pAimConstraint->SetMode( RM_FORWARD );

	CDmeDag *pBone = CreateElement<CDmeDag>( "bip_01_pelvis", m_FileId );
	Shipping_Assert( pBone );
	matrix3x4_t I;
	SetIdentityMatrix( I );
	pBone->SetAbsTransform( I );

	// These are the tests that we run w/o any log data

	for ( int iPreserve = 0; iPreserve <= 1; ++iPreserve )
	{
		bool bPreserveOffset = iPreserve ? true : false;
		// Run Tests
		float flTest1[] = { 1.0f };
		RunAimConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest1 ), flTest1 );
		float flTest2[] = { 1.0f, 1.0f };
		RunAimConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest2 ), flTest2 );
		// Now change weights
		float flTest3[] = { 0.25f, 0.75f };
		RunAimConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest3 ), flTest3 );
		// Now all three with weights != 1.0f sum
		float flTest4[] = { 0.25f, 1.0f, 5.0f };
		RunAimConstraintTest( bPreserveOffset, pBone, ARRAYSIZE( flTest4 ), flTest4 );
	}

	DestroyElement( pBone );
	DestroyElement( m_pAimConstraint );
	m_pAimConstraint = NULL;
}

void CRigTester::RunIKConstraintTest( const Vector &endEffector, CDmeDag *pHip, CDmeDag *pKnee, CDmeDag *pFoot, CDmeDag *pPoleVectorTarget, const Vector &footPos, const Vector &kneePos )
{
	m_pIKConstraint->SetJoints( pHip, pKnee, pFoot );

	m_pIKConstraint->ClearHandles();
	float flWeight = 1.0f;
	m_pIKConstraint->AddHandles( 1, m_HandlesAsDmeDags.Base(), &flWeight, true, NULL );
	m_pIKConstraint->SetPoleVectorTarget( pPoleVectorTarget );
	m_pIKConstraint->Setup( false );

	// Now hook it up
	m_Handles[ 0 ]->SetAbsPosition( endEffector );
	m_Handles[ 0 ]->SetAbsOrientation( Quaternion( 0, 0, 0, 1 ) );

	matrix3x4_t absFoot, absKnee, absHip;
	pFoot->GetAbsTransform( absFoot );
	pKnee->GetAbsTransform( absKnee );
	pHip->GetAbsTransform( absHip );

	Vector p[3];
	QAngle ang[3];

	MatrixAngles( absFoot, ang[0], p[0] );
	MatrixAngles( absKnee, ang[1], p[1] );
	MatrixAngles( absHip, ang[2], p[2] );
	g_pDmElementFramework->SetOperators( m_Operators );
	g_pDmElementFramework->Operate( false );
	g_pDmElementFramework->Resolve();

	g_pDmElementFramework->BeginEdit();

	
	pFoot->GetAbsTransform( absFoot );
	pKnee->GetAbsTransform( absKnee );
	pHip->GetAbsTransform( absHip );

	MatrixAngles( absFoot, ang[0], p[0] );
	MatrixAngles( absKnee, ang[1], p[1] );
	MatrixAngles( absHip, ang[2], p[2] );
	
	Vector localp[3];
	QAngle localang[3];
	matrix3x4_t localx[ 3 ];
	pFoot->GetTransform()->GetTransform( localx[ 0 ] );
	pKnee->GetTransform()->GetTransform( localx[ 1 ] );
	pHip->GetTransform()->GetTransform( localx[ 2 ] );

	MatrixAngles( localx[ 0 ], localang[0], localp[0] );
	MatrixAngles( localx[ 1 ], localang[1], localp[1] );
	MatrixAngles( localx[ 2 ], localang[2], localp[2] );

	// Studio_IK stops the leg at 1 degree shy of straight, which over 200 units of bones, would give about a 2 unit offset in knee pos
	Shipping_Assert( VectorsAreEqual( p[ 0 ], footPos, 0.25f ) );
	Shipping_Assert( VectorsAreEqual( p[ 1 ], kneePos, 2.0f ) );
}

void CRigTester::RunIKConstraint()
{

	m_Operators.RemoveAll();
	// Now create the operator
	m_pIKConstraint = CreateElement<CDmeRigIKConstraintOperator>( "ikconstraint", m_FileId );
	Shipping_Assert( m_pIKConstraint );
	m_Operators.AddToTail( m_pIKConstraint );
	m_pIKConstraint->SetMode( RM_FORWARD );

	CUtlVector< CDmeDag * >	bones;
	CDmeDag *pPrev = NULL;
	for ( int i = 0; i < 3; ++i )
	{
		CDmeDag *pBone = CreateElement<CDmeDag>( CFmtStr( "bone%d", i ), m_FileId );
		Shipping_Assert( pBone );
		matrix3x4_t I;
		SetIdentityMatrix( I );
		Vector bonePos;
		bonePos.Init( i * 100, 0, 0 );
		PositionMatrix( bonePos, I );

		if ( pPrev )
		{
			pPrev->AddChild( pBone );
		}

		pBone->SetAbsTransform( I );

		bones.AddToTail( pBone );

		pPrev = pBone;
	}

	CDmeRigHandle *pPoleVectorHandle = CreateElement<CDmeRigHandle>( "poleVectorHandle", m_FileId );
	Shipping_Assert( pPoleVectorHandle );
	g_pDataModel->DontAutoDelete( pPoleVectorHandle->GetHandle() );

	CDmeDag *pDags[ 1 ];
	pDags[ 0 ] = pPoleVectorHandle;

	// These are the tests that we run w/o any log data

	// Default rig setup
	/*
                         polev (100,0,100)
                         |
                         |
			foot ----- knee ------ hip
			200,0,0    100,0,0      0,0,0			  
	*/

	Vector endEffector = Vector( 150, 0, 0 );
	Vector expectedFootPos = Vector( 150, 0, 0 );
	
	Vector expectedKneePos( 75, 0, sqrt( 100.0f * 100.0f - 75.0f * 75.0f ) );
	Vector poleVectorPos( 100, 0, 100 );

	pPoleVectorHandle->SetAbsPosition( poleVectorPos );

	// Test 1
	/*
                         polev (100,0,100)
                         |
                        knee
                      /     \
                     /       \
			ee/foot -- knee ---- hip
			150,0,0    75,0,66.14  0,0,0			  
	*/

	RunIKConstraintTest( endEffector, bones[ 0 ], bones[ 1 ], bones[ 2 ], pPoleVectorHandle, expectedFootPos, expectedKneePos );
	Vector pv = poleVectorPos;
	Vector kp = expectedKneePos;

	for ( float ang = 0; ang < 360; ang += 1 )
	{
		Vector xAxis( 1, 0, 0 );
		Quaternion q;
		AxisAngleQuaternion( xAxis, ang, q );

		VectorRotate( pv, q, poleVectorPos );

		pPoleVectorHandle->SetAbsPosition( poleVectorPos );

		VectorRotate( kp, q, expectedKneePos );

		RunIKConstraintTest( endEffector, bones[ 0 ], bones[ 1 ], bones[ 2 ], pPoleVectorHandle, expectedFootPos, expectedKneePos );
	}

	// Test 3
	/*
                         polev (100,0,100)
                         |
                         |
	ee+-+-+-+-foot ----- knee ------ hip
	300,0,0	  200,0,0    100,0,0      0,0,0			  
	*/
	endEffector = Vector( 300, 0, 0 );
	expectedFootPos.Init( 200, 0, 0 );
	pPoleVectorHandle->SetAbsPosition( Vector( 100, 0, 100 ) );
	expectedKneePos.Init( 100, 0, 0 );

	bones[ 0 ]->GetTransform()->SetOrientation( Quaternion( 0, 0, 0, 1 ) );
	bones[ 1 ]->GetTransform()->SetOrientation( Quaternion( 0, 0, 0, 1 ) );
	bones[ 1 ]->GetTransform()->SetPosition( Vector( 100, 0, 0 ) );
	bones[ 2 ]->GetTransform()->SetOrientation( Quaternion( 0, 0, 0, 1 ) );
	bones[ 2 ]->GetTransform()->SetPosition( Vector( 100, 0, 0 ) );
	RunIKConstraintTest( endEffector, bones[ 0 ], bones[ 1 ], bones[ 2 ], pPoleVectorHandle, expectedFootPos, expectedKneePos );

	for ( int i = 0; i < bones.Count(); ++i )
	{
		DestroyElement( bones[ i ] );
	}
	DestroyElement( m_pIKConstraint );
	m_pIKConstraint = NULL;

	DestroyElement( pPoleVectorHandle );
	pPoleVectorHandle = NULL;

}

void CRigTester::RunParentConstraintTest( CDmeDag *pRoot, CDmeDag *pBone, Vector handleOffset, QAngle handleRot, Vector vecExpectedBonePos )
{
	m_pParentConstraint->ClearHandles();

	m_pParentConstraint->SetSlave( m_Handles[ 0 ] );

	matrix3x4_t handle;
	m_Handles[ 0 ]->GetAbsTransform( handle );
	Vector hExpectedPos;
	Quaternion hExpectedOrientation;
	MatrixAngles( handle, hExpectedOrientation, hExpectedPos );

	// Now hook it up
	float flWeight = 1.0f;
	m_pParentConstraint->AddHandles( 1, &pBone, &flWeight, true, NULL );

	matrix3x4_t boneM;
	pBone->GetAbsTransform( boneM );

	matrix3x4_t boneInvM;
	MatrixInvert( boneM, boneInvM );

	matrix3x4_t offset;
	ConcatTransforms( boneInvM, handle, offset );

	

	OperateAndCheckPosition( m_Handles[ 0 ], hExpectedPos, hExpectedOrientation );

	// Now rotate root bone by 90 degrees
	matrix3x4_t rootM;
	pRoot->GetTransform()->GetTransform( rootM );
	
	Vector rootP;
	Quaternion rootAng;

	MatrixAngles( rootM, rootAng, rootP );

	AngleQuaternion( QAngle( -90, 0, 0 ), rootAng );

	AngleMatrix( rootAng, rootP, rootM );

	pRoot->GetTransform()->SetTransform( rootM );

	pBone->GetAbsTransform( rootM );
	ConcatTransforms( rootM, offset, handle );
	MatrixAngles( handle, hExpectedOrientation, hExpectedPos );
	OperateAndCheckPosition( m_Handles[ 0 ], hExpectedPos, hExpectedOrientation );
}

void CRigTester::RunParentConstraint()
{
	m_Operators.RemoveAll();
	// Now create the operator
	m_pParentConstraint = CreateElement<CDmeRigParentConstraintOperator>( "parent", m_FileId );
	Shipping_Assert( m_pParentConstraint );
	m_Operators.AddToTail( m_pParentConstraint );
	m_pParentConstraint->SetMode( RM_FORWARD );

	CUtlVector< CDmeDag * >	bones;
	CDmeDag *pPrev = NULL;
	for ( int i = 0; i < 3; ++i )
	{
		CDmeDag *pBone = CreateElement<CDmeDag>( CFmtStr( "bone%d", i ), m_FileId );
		Shipping_Assert( pBone );
		matrix3x4_t I;
		SetIdentityMatrix( I );
		Vector bonePos;
		bonePos.Init( i * 100, 0, 0 );
		PositionMatrix( bonePos, I );

		if ( pPrev )
		{
			pPrev->AddChild( pBone );
		}

		pBone->SetAbsTransform( I );

		bones.AddToTail( pBone );

		pPrev = pBone;
	}

	// Default rig setup
	/*
	foot ----- knee ------ hip
	200,0,0    100,0,0      0,0,0			  
	*/

	// Handle 1 position 
	// 300, 0, 0, orientation 0, 0, 0
	m_Handles[ 0 ]->SetAbsPosition( Vector( 300, 0, 0 ) );
	m_Handles[ 0 ]->SetAbsOrientation( Quaternion( 0, 0, 0, 1 ) );
	CDmeDag *pHip = bones[ 0 ];
	CDmeDag *pFoot = bones[ 2 ];

	Vector offset( 100, 0, 0 );
	QAngle rot( -90, 0, 0 );

	// should move the handle to
	// 200, 0, 0 with rot -90, 0, 0 so looking straight up

	// So foot should end up at
	// 200, 0, 0, with rot -90, 0, 0
	RunParentConstraintTest( pHip, pFoot, offset, rot, Vector( 200, 0, 0 ) );

	for ( int i = 0; i < bones.Count(); ++i )
	{
		DestroyElement( bones[ i ] );
	}
	DestroyElement( m_pParentConstraint );
	m_pParentConstraint = NULL;
}

void CRigTester::Run()
{
	RunPointConstraint();
	RunOrientConstraint();
	RunAimConstraint();
	RunIKConstraint();
	RunParentConstraint();
}

class CConsoleCommand : public CBasePythonCommand
{
	DECLARE_PY_PARAMETER_DESC();

	typedef CBasePythonCommand BaseClass;
public:
	CConsoleCommand() :
	  BaseClass( "console", METH_VARARGS, "Dispatch string to command console", &m_ParameterMap )
	  {
	  }

	  virtual PyObject *Dispatch( CUtlVector< CUtlString > &args, CUtlVector< int > &typedArgs )
	  {
		  Assert( args.Count() == 2 );
		  Msg( "python: '%s'\n", args[ 1 ].String() );
		  return NULL;
	  }

	  virtual void SetDefaults()
	  {
	  }
};


BEGIN_PY_PARAMETERS( CConsoleCommand )
END_PY_PARAMETERS();

PYTHON_COMMAND_EXTENDED( CConsoleCommand );

DEFINE_TESTCASE_NOSUITE( DmxTestDmeRigConstraints )
{
	Msg( "Running rig constraint tests...\n" );
	CDisableUndoScopeGuard sg;

	CRigTester tester;
	tester.Init();
	tester.Run();
	tester.Shutdown();
}