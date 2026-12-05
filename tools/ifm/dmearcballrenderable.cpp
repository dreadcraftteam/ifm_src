//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "DmeArcBallRenderable.h"
#include "toolutils/enginetools_int.h"
#include "moviemaker.h"
#include "dme_controls/RecordingState.h"
#include "engine/ivdebugoverlay.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMesh.h"
#include "worldsize.h"
#include "collisionutils.h"
#include "moviemaker.h"
#include "MovieDoc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define NUM_VERTS 64


ConVar sfm_axisdepthtest( "sfm_axisdepthtest", "0", 0, "Set to 1 to make transform axis preview use z-buffering." );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDmeArcBallHelper::CDmeArcBallHelper()
{
	m_TranslucentSingleColor.Init( "debug/debugtranslucentsinglecolor", TEXTURE_GROUP_OTHER );
	m_ConstraintAxis = -1;
	SetIdentityMatrix( m_Axes );
	m_flLineLength = 32.0f;
	m_flLineWidth = 1.0f;
	m_bRebuild = true;

	m_bIsVisible = false;
	m_bDragging = false;
	// 3d position of drag start click
	m_vecDown.Init();
	m_vecNow.Init();

	SetIdentityMatrix( m_viewToWorld );
}

CDmeArcBallHelper::~CDmeArcBallHelper()
{
	m_TranslucentSingleColor.Shutdown();
}

void CDmeArcBallHelper::Init( const matrix3x4_t& axes, const matrix3x4_t& viewToWorld, float lineLength, float lineWidth )
{
	if ( memcmp( &axes, &m_Axes, sizeof( matrix3x4_t ) ) )
	{
		m_bRebuild = true;
		MatrixCopy( axes, m_Axes );
	}

	MatrixCopy( viewToWorld, m_viewToWorld );

	if ( m_flLineLength != lineLength )
	{
		m_bRebuild = true;
		m_flLineLength = lineLength;
	}

	if ( m_flLineWidth != lineWidth )
	{
		m_bRebuild = true;
		m_flLineWidth = lineWidth;
	}

	CheckRebuild();
}

void CDmeArcBallHelper::SetPosition( const Vector &position )
{
	MatrixSetColumn( position, 3, m_Axes );
	m_bRebuild = true;
	CheckRebuild();
}

void CDmeArcBallHelper::SetVisible( bool bVisible )
{
	m_bIsVisible = bVisible;
}

bool CDmeArcBallHelper::IsVisible() const
{
	return m_bIsVisible;
}

void CDmeArcBallHelper::SetConstraintAxis( int nAxis )
{
	// Lock it 
	if ( m_bDragging )
		return;

	if ( m_whichAxes == NoAxes )
	{
		m_ConstraintAxis = -1;
	}
	else
	{
		m_ConstraintAxis = nAxis;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *verts - 
//			id0 - 
//			id1 - 
//			id2 - 
//			id3 - 
// Output : static
//-----------------------------------------------------------------------------
static void DrawIndexedQuad( Vector *verts, int id0, int id1, int id2, int id3 )
{
	CMatRenderContextPtr pRenderContext( materials );

	CMeshBuilder meshBuilder;
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	meshBuilder.Begin( pMesh, MATERIAL_TRIANGLE_STRIP, 2 );

	meshBuilder.Position3fv( verts[id0].Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 0>();

	meshBuilder.Position3fv( verts[id1].Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 0>();

	meshBuilder.Position3fv( verts[id3].Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 0>();

	meshBuilder.Position3fv( verts[id2].Base() );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 0>();

	meshBuilder.End();
	pMesh->Draw();
}

void CDmeArcBallHelper::CheckRebuild()
{
	if ( !m_bRebuild )
		return;

	m_bRebuild = false;

	float width[2];
	width[ 0 ] = m_flLineLength;
	width[ 1 ] = m_flLineLength * 1.5f;

	float ang = 0.0f;
	float angStep = 360.0f / (float)(NUM_VERTS-1);

	CUtlVector< Vector >& dest = m_Verts;
	dest.RemoveAll();

	int i;
	for ( i = 0; i < NUM_VERTS; ++i, ang += angStep )
	{
		float flRadians = DEG2RAD( ang );

		float ca = cos( flRadians );
		float sa = sin( flRadians );

		Vector p1, p2;

		p1.x = (width[ 0 ] * ca);
		p1.y = (width[ 0 ] * sa);

		p2 = p1;

		p1.z = -m_flLineWidth;
		p2.z = m_flLineWidth;
		
		dest.AddToTail( p1 );
		dest.AddToTail( p2 );

		p1.z = 0.0f;
		p2.z = 0.0f;

		p1.x = (( width[ 0 ] - m_flLineWidth ) * ca);
		p1.y = (( width[ 0 ] - m_flLineWidth ) * sa);

		dest.AddToTail( p1 );

		p2.x = (( width[ 0 ] + m_flLineWidth ) * ca);
		p2.y = (( width[ 0 ] + m_flLineWidth ) * sa);

		dest.AddToTail( p2 );
	}

	for ( int axis = 0; axis < 3; ++axis )
	{
		m_FinalVerts[ axis ].Purge();
		m_FinalVerts[ axis ].EnsureCount( dest.Count() );
		
		/*
		Quaternion delta;
		GetDelta( &delta );
		matrix3x4_t deltaMatrix;
		AngleMatrix( delta, deltaMatrix );

		matrix3x4_t txform;
		ConcatTransforms( m_Axes, deltaMatrix, txform );
		*/

		matrix3x4_t rotate;
		RadianEuler rot;
		switch ( axis )
		{
		default:
		case AXIS_X:
			rot.Init( 0, M_PI * 0.5f, 0 );
			break;
		case AXIS_Y:
			rot.Init( M_PI * 0.5f, 0, 0 );
			break;
		case AXIS_Z:
			rot.Init( 0, 0 , 0);
			break;
		}

		AngleMatrix( rot, vec3_origin, rotate );

		matrix3x4_t final;
		ConcatTransforms( m_Axes, rotate, final );

		for ( i = 0; i < dest.Count(); ++i )
		{
			VectorTransform( dest[ i ], final, m_FinalVerts[ axis ][ i ] );
		}
	}
}



//-----------------------------------------------------------------------------
// Purpose: creates a wire frame box of the specified size and color
//-----------------------------------------------------------------------------
void CreateBoxMesh( IMesh *pMesh, float flDim, Color color )
{
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINES, 8, 24 );

	uchar *col = ( uchar* )&color;

	// Top vertices
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( flDim, flDim, flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( flDim, -flDim, flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( -flDim, -flDim, flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( -flDim, flDim, flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

	// Bottom vertices
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( flDim, flDim, -flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( flDim, -flDim, -flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( -flDim, -flDim, -flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();
	meshBuilder.Color4ubv( col );
	meshBuilder.Position3f( -flDim, flDim, -flDim );
	meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR, 0>();

	// Top
	meshBuilder.FastIndex( 0 );
	meshBuilder.FastIndex( 1 );
	meshBuilder.FastIndex( 1 );
	meshBuilder.FastIndex( 2 );
	meshBuilder.FastIndex( 2 );
	meshBuilder.FastIndex( 3 );
	meshBuilder.FastIndex( 3 );
	meshBuilder.FastIndex( 0 );

	// Bottom
	meshBuilder.FastIndex( 4 );
	meshBuilder.FastIndex( 5 );
	meshBuilder.FastIndex( 5 );
	meshBuilder.FastIndex( 6 );
	meshBuilder.FastIndex( 6 );
	meshBuilder.FastIndex( 7 );
	meshBuilder.FastIndex( 7 );
	meshBuilder.FastIndex( 4 );

	// Sides
	meshBuilder.FastIndex( 0 );
	meshBuilder.FastIndex( 4 );
	meshBuilder.FastIndex( 1 );
	meshBuilder.FastIndex( 5 );
	meshBuilder.FastIndex( 2 );
	meshBuilder.FastIndex( 6 );
	meshBuilder.FastIndex( 3 );
	meshBuilder.FastIndex( 7 );

	meshBuilder.End();
}

//-----------------------------------------------------------------------------
// Draw
//-----------------------------------------------------------------------------
void CDmeArcBallHelper::Render()
{
	// Only show this if we are in recording mode or curve editing mode
	RecordingState_t recordingState = g_pMovieMaker->GetRecordingState();
	if ( ( recordingState != AS_RECORD ) && ( recordingState != AS_CURVEEDIT ) )
		return;

	bool bBeingDragged = g_pMovieMaker->IsTransformBeingDragged();
	
	Color ArcColor[3][2] = 
	{
		{ Color( 255, 255,  0, 255 ), Color( 255,   0,   0, 255 ) },
		{ Color( 255, 255,  0, 255 ), Color( 0,   255,   0, 255 ) },
		{ Color( 255, 255,  0, 255 ), Color( 0,     0, 255, 255 ) },
	};

	int i;

	if ( m_ConstraintAxis != -1 && !m_bDragging )
	{
		for ( int axis = 0; axis < 3; ++axis )
		{
			int slot = m_ConstraintAxis == axis ? 0 : 1;

			if ( bBeingDragged && slot )
				continue;
			
			Color clr = ArcColor[ axis ][ slot ];
			if ( bBeingDragged )
			{
				clr[3] = 63;
			}

			Color clr2;
			clr2 = clr;
			clr2[ 3 ] *= 0.5f;

			CMatRenderContextPtr pRenderContext( materials );

			pRenderContext->Bind( m_TranslucentSingleColor );
			m_TranslucentSingleColor->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, sfm_axisdepthtest.GetBool() ? 0 : 1 );
			

			int c = m_FinalVerts[ axis ].Count();

			int numSegs = c / 4;

			for ( i = 0; i < numSegs - 1; ++i )
			{
				int base = 4 * i;
				int base2 = 4 * ( i + 1 );

				m_TranslucentSingleColor->ColorModulate( clr[0] * ( 1.0f/255.0f ), clr[1] * ( 1.0f/255.0f ), clr[2] * ( 1.0f/255.0f ) );
				m_TranslucentSingleColor->AlphaModulate( clr[3] * ( 1.0f/255.0f ) );

				DrawIndexedQuad( m_FinalVerts[ axis ].Base(), base, base + 2, base2 + 2, base2 );
				DrawIndexedQuad( m_FinalVerts[ axis ].Base(), base + 2, base + 1, base2 + 1, base2 + 2 );

				m_TranslucentSingleColor->ColorModulate( clr2[0] * ( 1.0f/255.0f ), clr2[1] * ( 1.0f/255.0f ), clr2[2] * ( 1.0f/255.0f ) );
				m_TranslucentSingleColor->AlphaModulate( clr2[3] * ( 1.0f/255.0f ) );

				DrawIndexedQuad( m_FinalVerts[ axis ].Base(), base + 1, base + 3, base2 + 3, base2 + 1);
				DrawIndexedQuad( m_FinalVerts[ axis ].Base(), base + 3, base, base2, base2 + 3 );
			}
		}
	}

	if ( m_bDragging )
	{
		Vector position;
		MatrixPosition( m_Axes, position );

		// Determine the difference between the view with which the arc ball was initialized
		// and the view it is currently being rendered with and offset the position accordingly.
		Vector offsetPosition = position;

		CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
		if ( pDoc )
		{
			matrix3x4_t viewToWorld;
			pDoc->GetCameraTransform( viewToWorld );

			matrix3x4_t worldToView;
			matrix3x4_t viewOffset;
			MatrixInvert( m_viewToWorld, worldToView );
			MatrixMultiply( viewToWorld, worldToView, viewOffset );
			Vector3DMultiplyPosition( VMatrix( viewOffset ), position, offsetPosition );
		}



		CMatRenderContextPtr pRenderContext( materials );
		m_TranslucentSingleColor->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, sfm_axisdepthtest.GetBool() ? 0 : 1 );

		// Start position box
		{			
			matrix3x4_t mStart;
			SetIdentityMatrix( mStart );
			PositionMatrix( m_vecDown + offsetPosition, mStart );

			m_TranslucentSingleColor->ColorModulate( 1.0f, 1.0f, 1.0f );
			m_TranslucentSingleColor->AlphaModulate( 0.5f );
			pRenderContext->PushMatrix();
			pRenderContext->MultMatrix( mStart );
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_TranslucentSingleColor );
			CreateBoxMesh( pMesh, m_flLineWidth, Color( 255, 255, 255, 255 ) );
			pMesh->Draw();
			pRenderContext->PopMatrix();
		}

		// Current position box
		{		
			matrix3x4_t mCurrent;
			SetIdentityMatrix( mCurrent );
			PositionMatrix( m_vecNow + offsetPosition, mCurrent );

			m_TranslucentSingleColor->ColorModulate( 0.0f, 1.0f, 1.0f );
			m_TranslucentSingleColor->AlphaModulate( 1.0f );
			pRenderContext->PushMatrix();
			pRenderContext->MultMatrix( mCurrent );
			IMesh *pMesh = pRenderContext->GetDynamicMesh( true, NULL, NULL, m_TranslucentSingleColor );
			CreateBoxMesh( pMesh, m_flLineWidth, Color( 255, 255, 255, 255 ) );
			pMesh->Draw();
			pRenderContext->PopMatrix();
		}

	}

	return;
}

int CDmeArcBallHelper::ComputeConstraintAxis( const Vector& traceOrigin, const Vector& traceForward )
{
	Vector axes[ 3 ];
	Vector pos;
	MatrixGetColumn( m_Axes, 0, axes[ 0 ] );
	MatrixGetColumn( m_Axes, 1, axes[ 1 ] );
	MatrixGetColumn( m_Axes, 2, axes[ 2 ] );
	MatrixGetColumn( m_Axes, 3, pos );

	Vector pointOnSphere;
	ComputeClosesPointOnSphere( traceOrigin, traceForward, &pointOnSphere );

	// Save the trace position relative to the sphere origin
	m_LastTrace = pointOnSphere - pos;

	// Now see which axis plane it's closest to
	float bestDist = FLT_MAX;
	int bestAxis = 0;

	for ( int axis = 0; axis < 3; ++axis )
	{
		Vector v = pointOnSphere - pos;
		float distance = fabs( axes[ axis ].Dot( v ) );
		if ( distance < bestDist )
		{
			bestAxis = axis;
			bestDist = distance;
		}
	}

	return bestAxis;
}

void CDmeArcBallHelper::ComputeClosesPointOnSphere( const Vector& traceOrigin, const Vector& traceForward, Vector *pvecOutput )
{
	Assert( pvecOutput );

	Vector org;
	MatrixGetColumn( m_Axes, 3, org );

	float i1, i2;

	int intersects = IntersectInfiniteRayWithSphere(
		traceOrigin,
		traceForward,
		org,
		m_flLineLength,
		&i1,
		&i2 );

	if ( !intersects )
	{
		// Find the closest point along the trace ray to the center of the sphere.
		Vector pointOnLine;
		CalcClosestPointOnLine( org, traceOrigin, traceOrigin + traceForward * MAX_TRACE_LENGTH, pointOnLine );

		// Construct a plane which bisects the sphere and it oriented facing the trace origin.
		Vector planeNormal = traceOrigin - org;
		VectorNormalize( planeNormal );
		float planeDist = planeNormal.Dot( org );
		
		// Find the intersection point of the trace ray withe the plane.
		float param = IntersectRayWithPlane( traceOrigin, traceForward, planeNormal, planeDist );
		Vector pointOnPlane = traceOrigin + traceForward  * param;

		// Lerp between the point on the line and the point on the plane based 
		// on the distance of the point on the line from the surface of the sphere. 
		float dist = pointOnLine.DistTo( org ) - m_flLineLength;
		float factor = dist < 1.0f ? 1.0f : 1.0f / dist;
		Vector pointNearestSphere;
		VectorLerp( pointOnPlane, pointOnLine, factor, pointNearestSphere );

		// Find the point on the surface of the sphere in the direction of the point on the line nearest the sphere.
		Vector delta = pointNearestSphere - org;
		delta.NormalizeInPlace();
		delta *= m_flLineLength;
		*pvecOutput = org + delta;
		return;
	}

	// Find closes point
	float closest = MIN( i1, i2 );
	*pvecOutput = traceOrigin + closest * traceForward;
}

void CDmeArcBallHelper::ConstrainToAxis( const Vector& pos, int nAxis, Vector *pvecOutput )
{
	matrix3x4_t &matrix = m_bDragging ? m_Start : m_Axes;

	Vector vOrg;
	Vector vAxis;
	MatrixGetColumn( matrix, 3, vOrg );
	switch ( nAxis )
	{
	default:
	case AXIS_X:
        MatrixGetColumn( matrix, 0, vAxis );
		break;
	case AXIS_Y:
		MatrixGetColumn( matrix, 1, vAxis );
		break;
	case AXIS_Z:
		MatrixGetColumn( matrix, 2, vAxis );
		break;
	}

	// Project the point onto the plane of the axis
	Vector v = pos;
	float distance = vAxis.Dot( v );
	Vector onPlane;

	onPlane = pos - distance * vAxis;
	Vector delta = onPlane;
	delta.NormalizeInPlace();

	*pvecOutput = delta * m_flLineLength;
}

void CDmeArcBallHelper::StartDrag()
{
	if ( m_bDragging )
		return;
	m_bDragging = true;
	m_vecDown = m_LastTrace;
	MatrixCopy( m_Axes, m_Start );

	if ( m_ConstraintAxis != -1 )
	{
		ConstrainToAxis( m_LastTrace, m_ConstraintAxis, &m_vecDown );
	}
	m_vecNow = m_vecDown;
	m_Delta = quat_identity;
}

void CDmeArcBallHelper::EndDrag()
{
	if ( !m_bDragging )
		return;
	m_bDragging = false;
}

void CDmeArcBallHelper::Update( AxisSet_t whichAxes, const Vector& traceOrigin, const Vector& traceForward )
{
	m_whichAxes = whichAxes;

	int contraintAxis = ComputeConstraintAxis( traceOrigin, traceForward );
	SetConstraintAxis( contraintAxis );

	if ( !m_bDragging )
	{
		return;
	}

	m_bRebuild = true;

	m_vecNow = m_LastTrace;
	if ( m_ConstraintAxis != -1 )
	{
		ConstrainToAxis( m_LastTrace, m_ConstraintAxis, &m_vecNow );
	}

	// Now we have two points on the sphere, from these we can compute a delta quaternion and
	// rotate the matrix by that. Note that the vecDown / vecNow positions are in local space, 
	// and are effectively vectors, hence the origin of the sphere does not need to be subtracted.
	Vector p1 = m_vecDown;
	Vector p2 = m_vecNow;

	p1.NormalizeInPlace();
	p2.NormalizeInPlace();

	Vector cross;
	cross = p1.Cross( p2 );
	float dot = p1.Dot( p2 );

	float sa = VectorNormalize( cross );
	float ca = dot;
	
	float flAngle = RAD2DEG( atan2( sa, ca ) );

	AxisAngleQuaternion( cross, flAngle, m_Delta );
}

void CDmeArcBallHelper::GetDelta( Quaternion *pQuat )
{
	*pQuat = m_Delta;
}
