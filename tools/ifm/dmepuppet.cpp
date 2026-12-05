//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "DmePuppet.h"
#include "engine/ivmodelinfo.h"
#include "model_types.h"
#include "datacache/imdlcache.h"
#include "toolutils/enginetools_int.h"
#include "toolframework/ienginetool.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "MovieDoc.h"
#include "ivrenderview.h"
#include "movieobjects/dmeclip.h"
#include "movieobjects/dmetransform.h"
#include "movieobjects/dmedag.h"
#include "movieobjects/dmegamemodel.h"
#include "movieobjects/dmecamera.h"
#include "movieobjects/dmematerial.h"
#include "engine/iclientleafsystem.h"
#include "engine/ivdebugoverlay.h"
#include "tier3/tier3.h"
#include "dmepuppetcollide.h"
#include "tier2/renderutils.h"
#include "collisionutils.h"

#include "materialsystem/imesh.h"

#include "vgui/isurface.h"
#include "jigglebones.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern IVModelRender *modelrender;
extern IVRenderView *render;

static unsigned long	g_iModelBoneCounter = 0;
GetTriangles_Output_t		CDmePuppet::s_Triangles;

void InvalidateBoneCaches()
{
	++g_iModelBoneCounter;
}

bool ScreenTransformToPanel( const Vector& point, int w, int h, int &x, int &y );

//-----------------------------------------------------------------------------
// Helper functions.
//-----------------------------------------------------------------------------
void DefaultRenderBoundsWorldspace( IClientRenderable *pRenderable, Vector &absMins, Vector &absMaxs )
{
	Vector mins, maxs;
	pRenderable->GetRenderBounds( mins, maxs );

	// FIXME: Should I just use a sphere here?
	// Another option is to pass the OBB down the tree; makes for a better fit
	// Generate a world-aligned AABB
	const QAngle& angles = pRenderable->GetRenderAngles();
	const Vector& origin = pRenderable->GetRenderOrigin();
	if (angles == vec3_angle)
	{
		VectorAdd( mins, origin, absMins );
		VectorAdd( maxs, origin, absMaxs );
	}
	else
	{
		matrix3x4_t	boxToWorld;
		AngleMatrix( angles, origin, boxToWorld );
		TransformAABB( boxToWorld, mins, maxs, absMins, absMaxs );
	}

	Assert( absMins.IsValid() && absMaxs.IsValid() );
}

Vector LocalToWorldSpace( CDmeDag *pDag, const Vector &pos, const CDmeGameModel *pGameModel = NULL )
{
	matrix3x4_t xform;
	pDag->GetLocalMatrix( xform );

	Vector vec;
	VectorTransform( pos, xform, vec );

	const static CUtlSymbolLarge symChildren = g_pDataModel->GetSymbol( "children" );
	while ( pDag = FindReferringElement< CDmeDag >( pDag, symChildren ) )
	{
		pDag->GetLocalMatrix( xform );
		Vector out;
		VectorTransform( vec, xform, out );
		vec = out;
		if ( pDag == pGameModel )
			break;
	}

	return vec;
}

void DrawAxis( const Vector &center, float radius )
{
	debugoverlay->AddLineOverlay( center + Vector( radius, 0, 0 ), center - Vector( radius, 0, 0 ), 255, 0, 0, false, 0.0f );
	debugoverlay->AddLineOverlay( center + Vector( 0, radius, 0 ), center - Vector( 0, radius, 0 ), 0, 255, 0, false, 0.0f );
	debugoverlay->AddLineOverlay( center + Vector( 0, 0, radius ), center - Vector( 0, 0, radius ), 0, 0, 255, false, 0.0f );
}

void DrawWireframeBox( const Vector &mins, const Vector &maxs )
{
	CMatRenderContextPtr pRenderContext( materials );
	static CMaterialReference matref;
	if ( !matref.IsValid() )
	{
		matref.Init( "debug/debugwireframe", TEXTURE_GROUP_OTHER );
		matref->ColorModulate( 1.0f, 1.0f, 1.0f );
		matref->AlphaModulate( 1.0f );
//		matref->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, true );
	}

	pRenderContext->Bind( matref );

	float verts[] =
	{
		mins.x, mins.y, mins.z, mins.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, mins.y, maxs.z,
		maxs.x, maxs.y, mins.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, mins.x, maxs.y, mins.z,
		mins.x, mins.y, maxs.z, mins.x, maxs.y, maxs.z,
		maxs.x, mins.y, mins.z, maxs.x, maxs.y, mins.z,
		maxs.x, mins.y, maxs.z, maxs.x, maxs.y, maxs.z,

		mins.x, mins.y, mins.z, maxs.x, mins.y, mins.z,
		mins.x, mins.y, maxs.z, maxs.x, mins.y, maxs.z,
		mins.x, maxs.y, mins.z, maxs.x, maxs.y, mins.z,
		mins.x, maxs.y, maxs.z, maxs.x, maxs.y, maxs.z,
	};

	CMeshBuilder meshBuilder;
	IMesh *pMesh = pRenderContext->GetDynamicMesh();
	meshBuilder.Begin( pMesh, MATERIAL_LINES, 12 );

	for ( int i = 0; i < ARRAYSIZE( verts ); i += 3 )
	{
		meshBuilder.Position3fv( verts + i );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS, 0>();
	}

	meshBuilder.End();
	pMesh->Draw();
}

//-----------------------------------------------------------------------------
//
// DmePuppet starts here
//
//-----------------------------------------------------------------------------
CDmePuppet::CDmePuppet( CDmeDag *pModel, CDmeCamera *pFirstPersonCamera /*= NULL*/, bool bRenderWithFirstPersonCamera /*= false*/, bool bPortalDuplicatedWorldModel /*= false*/ ) :
	m_pFirstPersonCamera( pFirstPersonCamera ),
	m_bRenderWithFirstPersonCamera( bRenderWithFirstPersonCamera ),
	m_hDmeModel( pModel ), 
	m_visHandle( 0 ), 
	m_skin( 0 ), 
	m_body( 0 ), 
	m_FlexControllerEyesUpDown( LocalFlexController_t(-1) ),
	m_FlexControllerEyesRightLeft( LocalFlexController_t(-1) ),
	m_bBeingManipulated( false ),
	m_bPortalDuplicatedWorldModel( bPortalDuplicatedWorldModel )
{
	m_WireFrame.Init( "debug/debugwireframe", "editor" );

	VPROF_BUDGET( "CDmePuppet::CDmePuppet", VPROF_BUDGETGROUP_TOOLS );

	m_pStudioHdr = NULL;
	m_ShadowHandle = CLIENTSHADOW_INVALID_HANDLE;
	m_hRenderHandle = INVALID_CLIENT_RENDER_HANDLE;
	m_pModel = NULL;
	m_ModelInstance = MODEL_INSTANCE_INVALID;
	m_nSequence = -1;
	m_bDirtyShadow = false;
	m_bDrawnShadowLastTime = false;
	m_pCollide = new CDmePuppetCollide( this );

	m_flFlexDelayedWeight = NULL;

	m_iMostRecentModelBoneCounter = 0xFFFFFFFF;
	m_iPrevBoneMask = 0;
	m_iAccumulatedBoneMask = 0;

	m_pBoneAccessor = new CBoneAccessor( m_CachedBoneData.Base() );
	m_pJiggleBones = NULL;

	m_pModelName			= m_hDmeModel->GetValueString( "modelName" );
	m_bIsViewModel			= m_hDmeModel->GetValue< bool >( "isViewModel" );
	m_bIsVisible			= true;
	UpdateModel();
}

CDmePuppet::~CDmePuppet()
{
	DestroyShadow();
	modelrender->DestroyInstance( m_ModelInstance );
	delete m_pBoneAccessor;
	delete m_pJiggleBones;
	if ( m_pStudioHdr )
	{
		UnlockStudioHdr();
		delete m_pStudioHdr;
	}
	delete[] m_flFlexDelayedWeight;
	delete m_pCollide;
	// TODO - free m_visHandle

	m_WireFrame.Shutdown();
}

ICollideable* CDmePuppet::GetCollideable()
{
	return m_pCollide;
}

void CDmePuppet::AttachToEngine( bool bAttach )
{
	VPROF_BUDGET( "CDmePuppet::AttachToEngine", VPROF_BUDGETGROUP_TOOLS );

	m_pCollide->AttachToEngine( bAttach );
	if ( bAttach )
	{
		RenderableTranslucencyType_t nType = modelinfoclient->ComputeTranslucencyType( GetModel(), GetSkin(), GetBody() );
		clienttools->AddClientRenderable( this, m_bIsViewModel, nType );

		// Has to happen after it's been added to the engine since 
		// that's when the RefEHandle is valid
		UpdateRenderOriginAngles();
	}
	else
	{
		clienttools->RemoveClientRenderable( this );
	}
}

void CDmePuppet::GetWorldToRenderMatrix( matrix3x4_t &matrix )
{
	matrix3x4_t worldMatrix, renderMatrix, inverseRenderMatrix;
	AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, worldMatrix );
	AngleMatrix( m_angRenderAngles, m_vecRenderOrigin, renderMatrix );
	MatrixInvert( renderMatrix, inverseRenderMatrix );
	ConcatTransforms( inverseRenderMatrix, worldMatrix, matrix );
}

void CDmePuppet::GetRenderToWorldMatrix( matrix3x4_t &matrix )
{
	matrix3x4_t worldMatrix, renderMatrix, inverseWorldMatrix;
	AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, worldMatrix );
	AngleMatrix( m_angRenderAngles, m_vecRenderOrigin, renderMatrix );
	MatrixInvert( worldMatrix, inverseWorldMatrix );
	ConcatTransforms( inverseWorldMatrix, renderMatrix, matrix );
}

static ConVar sfm_userootbonefororigin( "sfm_userootbonefororigin", "1", 0, "Use the root bone of a model as the origin for rendering, culling, shadows, etc." );

void CDmePuppet::TransformFromWorldToRenderSpace( Vector &org )
{
	if ( sfm_userootbonefororigin.GetBool() && m_hDmeModel->GetChildCount() > 0 )
	{
		matrix3x4_t worldMatrix, renderMatrix;
		AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, worldMatrix );
		AngleMatrix( m_angRenderAngles, m_vecRenderOrigin, renderMatrix );

		Vector temp;
		VectorITransform( org, worldMatrix, temp );
		VectorTransform( temp, renderMatrix, org );
	}
}

void CDmePuppet::TransformFromRenderToWorldSpace( Vector &org )
{
	if ( sfm_userootbonefororigin.GetBool() && m_hDmeModel->GetChildCount() > 0 )
	{
		matrix3x4_t worldMatrix, renderMatrix;
		AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, worldMatrix );
		AngleMatrix( m_angRenderAngles, m_vecRenderOrigin, renderMatrix );

		Vector temp;
		VectorITransform( org, renderMatrix, temp );
		VectorTransform( temp, worldMatrix, org );
	}
}

void CDmePuppet::UpdateWorldOriginAngles()
{
	matrix3x4_t xform;
	m_hDmeModel->GetAbsTransform( xform );
	MatrixPosition( xform, m_vecWorldOrigin );
	MatrixAngles( xform, m_angWorldAngles );
}

void CDmePuppet::UpdateRenderOriginAngles()
{
	UpdateWorldOriginAngles();

	Vector vecOldOrigin = m_vecRenderOrigin;
	QAngle vecOldAngles = m_angRenderAngles;

	if ( sfm_userootbonefororigin.GetBool() && m_hDmeModel->GetChildCount() > 0 )
	{
		CDmeDag *pRoot = m_hDmeModel->GetChild( 0 );

		matrix3x4_t xform;
		pRoot->GetAbsTransform( xform );
//		MatrixPosition( xform, m_vecRenderOrigin );
		MatrixAngles( xform, m_angRenderAngles );

		Vector mins, maxs;
		ComputeWorldBounds( mins, maxs );

		m_hDmeModel->GetAbsTransform( xform );
		VectorTransform( ( mins + maxs ) * 0.5f, xform, m_vecRenderOrigin );
	}
	else
	{
		m_vecRenderOrigin = m_vecWorldOrigin;
		m_angRenderAngles = m_angWorldAngles;
	}

	if ( (m_ShadowHandle != CLIENTSHADOW_INVALID_HANDLE) && !IsShadowDirty() )
	{
		if ( ( vecOldOrigin != m_vecRenderOrigin ) || ( vecOldAngles != m_angRenderAngles ) )
		{
			clienttools->AddToDirtyShadowList( m_ShadowHandle );
			MarkShadowDirty( true );
		}
	}
	clienttools->MarkRenderToTextureShadowDirty( m_ShadowHandle );
}

void CDmePuppet::UpdateModel()
{
	VPROF_BUDGET( "CDmePuppet::UpdateModel", VPROF_BUDGETGROUP_TOOLS );

	Assert( m_pModelName );
	if ( !*m_pModelName )
		return;

	const model_t *model = modelinfoclient->FindOrLoadModel( m_pModelName );
	if ( m_pModel != model )
	{
		//m_pModel = ( model_t* )model;
		OnNewModel( ( model_t* )model );
	}
}

const Vector &CDmePuppet::GetRenderOrigin( void )
{
	return m_vecRenderOrigin;
}

const QAngle &CDmePuppet::GetRenderAngles( void )
{
	return m_angRenderAngles;
}

const matrix3x4_t &CDmePuppet::RenderableToWorldTransform()
{
	static matrix3x4_t xform;
	m_hDmeModel->GetAbsTransform( xform );
	return xform;
}

//-----------------------------------------------------------------------------
// Necessary to use when manually tweaking logs
//-----------------------------------------------------------------------------
bool CDmePuppet::ComputeBoundsFromHitBoxes( Vector *pMins, Vector *pMaxs )
{
	// NOTE: since it's a render bounds, this is expected to be in the space
	// of RenderOrigin/RenderAngles.
	CStudioHdr *pStudioHdr = GetModelPtr();
	if (!pStudioHdr)
		return false;

	mstudiohitboxset_t *set = pStudioHdr->pHitboxSet( 0 );
	if ( !set || !set->numhitboxes )
		return false;

	// FIXME: Use a bone cache to make this faster
	// so we're not setting up bones so often
	matrix3x4a_t hitboxbones[MAXSTUDIOBONES];
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument(); 
	SetupBones( hitboxbones, MAXSTUDIOBONES, BONE_USED_BY_HITBOX, pDoc ? pDoc->GetTime().GetSeconds() : 0.0f );

	// Compute a box in render space that surrounds this entity
	pMins->Init( FLT_MAX, FLT_MAX, FLT_MAX );
	pMaxs->Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );

	matrix3x4_t renderableToWorld = RenderableToWorldTransform();
	matrix3x4_t worldToRenderable, hitboxToRenderable;
	MatrixInvert( renderableToWorld, worldToRenderable );

	Vector vecBoxAbsMins, vecBoxAbsMaxs;
	for ( int i = 0; i < set->numhitboxes; i++ )
	{
		mstudiobbox_t *pbox = set->pHitbox(i);

		ConcatTransforms( worldToRenderable, hitboxbones[pbox->bone], hitboxToRenderable );
		TransformAABB( hitboxToRenderable, pbox->bbmin, pbox->bbmax, vecBoxAbsMins, vecBoxAbsMaxs );

		VectorMin( *pMins, vecBoxAbsMins, *pMins );
		VectorMax( *pMaxs, vecBoxAbsMaxs, *pMaxs );
	}
	return true;
}

void CDmePuppet::GetRenderBounds( Vector& mins, Vector& maxs )
{
	ComputeWorldBounds( mins, maxs );

	if ( sfm_userootbonefororigin.GetBool() && m_hDmeModel->GetChildCount() > 0 )
	{
		matrix3x4_t world2render;
		GetWorldToRenderMatrix( world2render );

		TransformAABB( world2render, mins, maxs, mins, maxs );
	}
}

void CDmePuppet::TransformAABBFromRefPoseToWorld( Vector &mins, Vector &maxs )
{
	if ( sfm_userootbonefororigin.GetBool() && m_hDmeModel->GetChildCount() > 0 )
	{
		// TODO - convert out of ref pose model space first (skipping now, since it's generally close to identity)

		CDmeDag *pRoot = m_hDmeModel->GetChild( 0 );

		matrix3x4_t xform;

		// Despite the functions name it actually converts the bounding box from the space of the root (the first child)
		// of the model to the space of the model, not to world space. So, if the parent of the first child of the model
		// is overridden to be something other than the model, we must construct the transform that converts from the
		// space of the first child to the space of the model, which we do by going through world space.
		if ( pRoot->HasOverrideParent() )
		{
			matrix3x4_t mRootAbsTransform;
			matrix3x4_t mModelAbsTransform;
			pRoot->GetAbsTransform( mRootAbsTransform );
			m_hDmeModel->GetAbsTransform( mModelAbsTransform );

			matrix3x4_t mWorldToModel;
			MatrixInvert( mModelAbsTransform, mWorldToModel );

			ConcatTransforms( mWorldToModel, mRootAbsTransform, xform );
		}
		else
		{
			pRoot->GetLocalMatrix( xform );
		}

		TransformAABB( xform, mins, maxs, mins, maxs );
	}
}

void CDmePuppet::ComputeWorldBounds( Vector& mins, Vector& maxs )
{
	mins = Vector( -16, -16, 0 );
	maxs = Vector( 16, 16, 72 );

	if ( !m_pModel )
		return;

	int nModelType = modelinfoclient->GetModelType( m_pModel );
	if ( nModelType == mod_brush )
	{
		modelinfoclient->GetModelRenderBounds( GetModel(), mins, maxs );
		TransformAABBFromRefPoseToWorld( mins, maxs );
		return;
	}

	if ( nModelType == mod_studio )
	{
		UpdateGameModelState();

		// Compute bounds from hitboxes if requested
		CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( m_hDmeModel );
		if ( pGameModel && ( pGameModel->ShouldComputeBounds() || IsBeingManipulated() ) )
		{
			if ( ComputeBoundsFromHitBoxes( &mins, &maxs ) )
				return;
		}

		CStudioHdr *pStudioHdr = GetModelPtr();
		if ( !pStudioHdr || !pStudioHdr->SequencesAvailable() || GetSequence() == -1 )
		{
			modelinfoclient->GetModelRenderBounds( GetModel(), mins, maxs );
			TransformAABBFromRefPoseToWorld( mins, maxs );
			return;
		}

		if ( !VectorCompare( vec3_origin, pStudioHdr->view_bbmin() ) || !VectorCompare( vec3_origin, pStudioHdr->view_bbmax() ) )
		{
			// clipping bounding box
			VectorCopy ( pStudioHdr->view_bbmin(), mins);
			VectorCopy ( pStudioHdr->view_bbmax(), maxs);
		}
		else
		{
			// movement bounding box
			VectorCopy ( pStudioHdr->hull_min(), mins);
			VectorCopy ( pStudioHdr->hull_max(), maxs);
		}

		mstudioseqdesc_t &seqdesc = pStudioHdr->pSeqdesc( GetSequence() );

		VectorMin( seqdesc.bbmin, mins, mins );
		VectorMax( seqdesc.bbmax, maxs, maxs );

		TransformAABBFromRefPoseToWorld( mins, maxs );

		if ( !sfm_userootbonefororigin.GetBool() && pGameModel && ( pGameModel->ShouldComputeBounds() || IsBeingManipulated() ) )
		{
			CDmeTransform *pTransform = pGameModel->GetBone( 0 );
			if ( pTransform )
			{
//				Msg( "growing bounding box for %s\nfrom: %f %f %f  - %f %f %f\n",
//					GetModelName(), mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z );
				// since we often animate the root bone, rather than the toplevel transform
				// I'm growing the bbox to include the bounds around both (yes, this is a HACK)
				// this is unfortunately going to be very large for many animations...
				matrix3x4_t bonematrix, invbonematrix;
				QuaternionMatrix( pTransform->GetOrientation(), pTransform->GetPosition(), bonematrix );
				MatrixInvert( bonematrix, invbonematrix );
				Vector bonemins, bonemaxs;
				TransformAABB( bonematrix, mins, maxs, bonemins, bonemaxs );
				VectorMin( bonemins, mins, mins );
				VectorMax( bonemaxs, maxs, maxs );
//				Msg( "to:   %f %f %f  - %f %f %f\n", mins.x, mins.y, mins.z, maxs.x, maxs.y, maxs.z );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// What type of shadow to create?
//-----------------------------------------------------------------------------
inline ShadowType_t CDmePuppet::ShadowCastType()
{
	if ( !ShouldDrawShadow() )
		return SHADOWS_NONE;

	int modelType = modelinfoclient->GetModelType( m_pModel );
	return (modelType == mod_studio) ? SHADOWS_RENDER_TO_TEXTURE : SHADOWS_NONE;
}


//-----------------------------------------------------------------------------
// EHandles
//-----------------------------------------------------------------------------
void CDmePuppet::SetRefEHandle( const CBaseHandle &handle )	
{ 
	m_RefEHandle = handle; 
}

const CBaseHandle& CDmePuppet::GetRefEHandle() const		
{
	return m_RefEHandle; 
}


//-----------------------------------------------------------------------------
// should draw shadow
//-----------------------------------------------------------------------------
bool CDmePuppet::ShouldDrawShadow()
{
	int nEffects = m_hDmeModel->GetValue< int >( "flags" );
	if ( nEffects & EF_NOSHADOW )
		return false;

	return g_pMovieMaker->GetDocument()->ShouldDrawPuppets() && m_bIsVisible && !m_bIsViewModel;
}

//-----------------------------------------------------------------------------
// Creates the shadow (if it doesn't already exist) based on shadow cast type
//-----------------------------------------------------------------------------
void CDmePuppet::CreateShadow()
{
	VPROF_BUDGET( "CDmePuppet::CreateShadow", VPROF_BUDGETGROUP_TOOLS );

	if ( GetRefEHandle() == INVALID_EHANDLE_INDEX )
		return;
	 
	ShadowType_t shadowType = ShadowCastType();
	if (shadowType == SHADOWS_NONE)
	{
		DestroyShadow();
	}
	else
	{
		if (m_ShadowHandle == CLIENTSHADOW_INVALID_HANDLE)
		{
			int flags = SHADOW_FLAGS_SHADOW;
			if (shadowType != SHADOWS_SIMPLE)
				flags |= SHADOW_FLAGS_USE_RENDER_TO_TEXTURE;
			if (shadowType == SHADOWS_RENDER_TO_TEXTURE_DYNAMIC)
				flags |= SHADOW_FLAGS_ANIMATING_SOURCE;
			m_ShadowHandle = clienttools->CreateShadow( GetRefEHandle(), flags);
		}
	}
}


//-----------------------------------------------------------------------------
// Removes the shadow
//-----------------------------------------------------------------------------
void CDmePuppet::DestroyShadow()
{
	// NOTE: This will actually cause the shadow type to be recomputed
	// if the entity doesn't immediately go away
	if (m_ShadowHandle != CLIENTSHADOW_INVALID_HANDLE)
	{
		clienttools->DestroyShadow(m_ShadowHandle);
		m_ShadowHandle = CLIENTSHADOW_INVALID_HANDLE;
		m_bDirtyShadow = false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : int
//-----------------------------------------------------------------------------
int CDmePuppet::GetSequence() const
{
	return m_nSequence;
}

const matrix3x4_t& CDmePuppet::GetBone( int iBone ) const
{
	return m_pBoneAccessor->GetBone( iBone );
}

matrix3x4_t& CDmePuppet::GetBoneForWrite( int iBone )
{
	return m_pBoneAccessor->GetBoneForWrite( iBone );
}

void CDmePuppet::InvalidateBoneCache()
{
	m_iMostRecentModelBoneCounter = g_iModelBoneCounter - 1;
}

void CDmePuppet::SetVisible( bool bVisible )
{
	m_bIsVisible = bVisible;
}

void CDmePuppet::MarkDirty()
{
	VPROF_BUDGET( "CDmePuppet::MarkDirty", VPROF_BUDGETGROUP_TOOLS );

	UpdateRenderOriginAngles();

	InvalidateBoneCache();

	clienttools->MarkClientRenderableDirty( this );
}


//-----------------------------------------------------------------------------
// Purpose:	move position and rotation transforms into global matrices
//-----------------------------------------------------------------------------
void CDmePuppet::BuildTransformations( Vector *pos, Quaternion *q, const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed, DmeTime_t globalTime )
{
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
	{
		return;
	}

	bool bEvaluateProceduralBones = true;
	CDmeGameModel *pModel = static_cast< CDmeGameModel* >( m_hDmeModel.Get() );
	if ( pModel )
	{
		bEvaluateProceduralBones = pModel->ShouldEvaluateProceduralBones();
	}

	DmeFramerate_t framerate( 24 );
	if ( globalTime == DMETIME_INVALID )
	{
		CMovieDoc *pMovieDoc = g_pMovieMaker->GetDocument();
		if ( pMovieDoc )
		{
			globalTime = pMovieDoc->GetTime();
			framerate = pMovieDoc->GetFrameRate();
		}
	}

	// Iterate through the bones and look for any dag nodes that have overridden parents, these cannot be calculated using 
	// standard method even if it looked at the overridden parent because it relies on the bones being ordered by dependency 
	// so all of a bones ancestors are computed before it. Since the override parent changes the ancestors the ordering would 
	// have to be updated, instead we explicitly compute the whole chain for any bone with an overridden parent. This is not
	// the most efficient way possible, but it is the simplest and overridden parents are expected to be an exceptional case.
	CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( pGameModel )
	{
		int nNumModelBones = pGameModel->NumBones();
		for ( int iBone = 0; iBone < nNumModelBones; ++iBone )
		{
			CDmeTransform *pTransform = pGameModel->GetBone( iBone );
			if ( pTransform == NULL )
				continue;

			CDmeDag *pDag = pTransform->GetDag();
			if ( pDag == NULL )
				continue;
			
			const CDmeDag *pOverrideParent = pDag->GetOverrideParent();
			if ( pOverrideParent )
			{
				pDag->GetAbsTransform( GetBoneForWrite( iBone ) );
	
				// Mark the bone as being updated so that it is not re-computed
				boneComputed.Set( iBone );
			}
		}
	}

	int nNumBones = hdr->numbones();
	for ( int iBone = 0; iBone < nNumBones; ++iBone ) 
	{
		mstudiobone_t *pbone = hdr->pBone( iBone );

		// Only update bones reference by the bone mask.
		if ( !( pbone->flags & boneMask ) )
			continue;

		// skip bones that the IK has already setup
		if (boneComputed.IsBoneMarked( iBone ))
		{
			// dummy operation, just used to verify in debug that this should have happened
			GetBoneForWrite( iBone );
			continue;
		}

		matrix3x4_t bonematrix;
		QuaternionMatrix( q[iBone], pos[iBone], bonematrix );

		Assert( fabs( pos[iBone].x ) < 100000 );
		Assert( fabs( pos[iBone].y ) < 100000 );
		Assert( fabs( pos[iBone].z ) < 100000 );


		if ( bEvaluateProceduralBones && ( pbone->flags & BONE_ALWAYS_PROCEDURAL ) )
		{
			if ( pbone->proctype == STUDIO_PROC_JIGGLE )
			{			
				JiggleBoneData_t *pJiggleBoneData = FindOrAddJiggleBoneEntry( iBone );
				if ( m_pJiggleBones == NULL )
				{
					m_pJiggleBones = new CJiggleBones;
				}

				// get jiggle properties from QC data
				const mstudiojigglebone_t *pJiggleInfo = (mstudiojigglebone_t *)pbone->pProcedure();
		
				if ( ( m_pJiggleBones == NULL ) || ( pJiggleBoneData == NULL ) || ( pJiggleInfo == NULL ) )
					continue;


				if ( ( pJiggleBoneData->m_UpdateTime == globalTime ) || ( pJiggleBoneData->m_UpdateTime > globalTime ) )
				{
					ConcatTransforms( GetBone( pbone->parent ), pJiggleBoneData->m_LocalMatrix, GetBoneForWrite( iBone ) );
					pJiggleBoneData->m_UpdateTime = globalTime;
				}
				else
				{			
					// If the last time update time is invalid or more than 1 second before the current time make it
					// one second before the update time, limiting the number of iterations that will be performed.
					if ( ( pJiggleBoneData->m_UpdateTime == DMETIME_INVALID ) || ( pJiggleBoneData->m_UpdateTime < ( globalTime - DmeTime_t( 10000 ) ) ) )
					{
						pJiggleBoneData->m_UpdateTime = globalTime - DmeTime_t( 10000 );
					}

					// Compute desired world space bone orientation
					matrix3x4_t goalMatrix;
					matrix3x4_t parentMatrix;

					if ( pbone->parent == -1) 
					{
						parentMatrix = cameraTransform;
					} 
					else 
					{
						parentMatrix = GetBone( pbone->parent );
					}
					ConcatTransforms( parentMatrix, bonematrix, goalMatrix );


					// If the time step is too large ( > 0.5 seconds ) the jiggle bone calculation made within BuildJiggleTransforms() 
					// resets, which in some cases results in a solution that is not the same as the resting solution, this 
					// means that the jiggle bone will then continue to move over subsequent frames to reach the 
					// resting solution. To avoid this problem we perform a number of smaller time step calculations.
					
					// BuildJiggleTransforms() clamps any time steps greater than 0.0333 seconds, so we want to use an interval that is 
					// less than that, but is not going to create too many samples, so we use the frame rate and determine how many equal 
					// steps the frame time must be broken into in order to stay within the allowed time range. Note the extra DmeTime( 1 ) 
					// is added to the frame interval to avoid rounding issues that would result in an extra iteration with a time of 1.
					DmeTime_t frameTime = framerate.GetTimePerFrame();
					int framesPerStep = ( frameTime.GetTenthsOfMS() + 332 ) / 333;
					DmeTime_t stepInterval = ( frameTime / framesPerStep ) + DmeTime_t( 1 );
					DmeTime_t stepTime = pJiggleBoneData->m_UpdateTime;
					int nInterations = Ceil2Int( ( globalTime - pJiggleBoneData->m_UpdateTime ) / stepInterval );

					matrix3x4_t &boneWorldMatrix = GetBoneForWrite( iBone );

					for ( int iStep = 0; iStep < nInterations; ++iStep )
					{					
						stepTime = MIN( stepTime + stepInterval, globalTime );
						float timeSeconds = stepTime.GetSeconds();

						// do jiggle physics and compute the world space matrix
						m_pJiggleBones->BuildJiggleTransformations( iBone, timeSeconds, pJiggleInfo, goalMatrix, boneWorldMatrix );
					}

					// Compute the local space matrix of the bone, and store it so that it may be used in subsequent
					// updates when the time has not changed but the parent of the bone may still have moved.
					matrix3x4_t invParentMatrix;
					MatrixInvert( parentMatrix, invParentMatrix );
					ConcatTransforms( invParentMatrix, boneWorldMatrix, pJiggleBoneData->m_LocalMatrix );

					// Update the last the the jiggle bone was updated
					pJiggleBoneData->m_UpdateTime = globalTime;
				}
			}
			else
			{
				CalcProceduralBone( hdr, iBone, *m_pBoneAccessor );
			}
		} 
		else if ( pbone->parent == -1) 
		{
			ConcatTransforms( cameraTransform, bonematrix, GetBoneForWrite( iBone ) );
		} 
		else 
		{
			ConcatTransforms( GetBone( pbone->parent ), bonematrix, GetBoneForWrite( iBone ) );
		}
	
	} // for i bone
	
}

LocalFlexController_t CDmePuppet::LookupFlexController( const char *szName )
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	if (!pStudioHdr)
		return LocalFlexController_t(0);

	for (LocalFlexController_t iFlex = LocalFlexController_t(0); iFlex < pStudioHdr->numflexcontrollers(); iFlex++)
	{
		if (stricmp( szName, pStudioHdr->pFlexcontroller( iFlex )->pszName() ) == 0)
		{
			return iFlex;
		}
	}
	return LocalFlexController_t(-1);
}

float CDmePuppet::GetFlexController( char const *pszName )
{
	return GetFlexController( LookupFlexController( pszName ) );
}

float CDmePuppet::GetFlexController( LocalFlexController_t iFlex )
{
	if ( iFlex == (byte)-1 )
		return 0.0f;

	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr )
		return 0.0f;

	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( !pModel )
		return 0.0f;

	if ( iFlex < 0 || iFlex >= pStudioHdr->numflexcontrollers() )
		return 0.0f;

	// Look up flex controller
	mstudioflexcontroller_t *pflex = pStudioHdr->pFlexcontroller(iFlex);
	Assert( pflex->localToGlobal >= 0 );
	Assert( pflex->localToGlobal < m_FlexWeights.Count() );
	// Look up weight from global mapping array (m_FlexWeights is based on GlobalFlexControllers)
	float flValue = m_FlexWeights[ pflex->localToGlobal ];
	if (pflex->min != pflex->max)
	{
		flValue = flValue * (pflex->max - pflex->min) + pflex->min;
	}
	return flValue;
}

static ConVar sfm_norescale( "sfm_norescale", "0", 0, "Turn off flex controller rescaling in DmePuppets (backward compat hack)." );

void CDmePuppet::SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights )
{
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return;

	if ( hdr->numflexcontrollers() == 0 )
		return;

	if ( hdr->pFlexcontroller( LocalFlexController_t(0) )->localToGlobal == -1 )
	{
		for ( LocalFlexController_t fi = LocalFlexController_t(0); fi < hdr->numflexcontrollers(); ++fi )
		{
			mstudioflexcontroller_t *pFlex = hdr->pFlexcontroller( fi );
			if ( pFlex->localToGlobal == -1 )
			{
				pFlex->localToGlobal = clienttools->FindGlobalFlexcontroller( pFlex->pszName() );
			}
		}
	}

	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( !pModel )
		return;

	if ( m_FlexWeights.Count() <= 0 )
		return;

	float	rescaled[ MAXSTUDIOFLEXDESC ];
	Q_memcpy( rescaled, m_FlexWeights.Base(), m_FlexWeights.Count() * sizeof( float ) );

	if ( !sfm_norescale.GetBool() )
	{
		// get the networked flexweights and convert them from 0..1 to real dynamic range
		for ( LocalFlexController_t i = LocalFlexController_t(0); i < hdr->numflexcontrollers(); ++i )
		{
			mstudioflexcontroller_t *pflex = hdr->pFlexcontroller( i );
			// rescale
			rescaled[ pflex->localToGlobal ] = rescaled[ pflex->localToGlobal ] * ( pflex->max - pflex->min ) + pflex->min;
		}
	}

	Assert( nFlexWeightCount == hdr->numflexdesc() );
	hdr->RunFlexRules( rescaled, pFlexWeights );

	float d = 1.0;
	if ( enginetools->ClientFrameTime() != 0 )
	{
		d = ExponentialDecay( 0.8, 0.033, enginetools->ClientFrameTime() );
	}
	for ( int i = 0; i < hdr->numflexdesc(); i++)
	{
		m_flFlexDelayedWeight[i] = m_flFlexDelayedWeight[i] * d + pFlexWeights[i] * (1 - d);
		pFlexDelayedWeights[i] = m_flFlexDelayedWeight[i];
	}

	SetupViewTarget( pBoneToWorld );
}

void ClampViewVector( Vector &local, float flMaxEyeDeflection )
{
	if ( local.x < flMaxEyeDeflection )
	{
		local.x = 0;
		float d = local.LengthSqr();
		if ( d > 0.0f )
		{
			d = sqrtf( ( 1.0f - flMaxEyeDeflection * flMaxEyeDeflection ) / ( local.y*local.y + local.z*local.z ) );
			local.x = flMaxEyeDeflection;
			local.y = local.y * d;
			local.z = local.z * d;
		}
		else
		{
			local.x = 1.0;
		}
	}
}

static ConVar sfm_drawviewtarget( "sfm_drawviewtarget", "0", 0, "Draw viewtarget for dmepuppets" );

// interpolates between a and b, but at the rate unbiased by their relative length (but still not quite constant angular speed)
void NormalizedVectorlerp( const Vector &a, const Vector &b, float t, Vector &out )
{
	float alen = a.Length();
	float blen = b.Length();
	float s = alen * t / Lerp( t, blen, alen );
	VectorLerp( a, b, s, out );
}

void CDmePuppet::SetupViewTarget( const matrix3x4_t *pBoneToWorld )
{

	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( !pModel )
		return;

	Vector viewTarget = vec3_origin;
	Vector dagViewTarget = vec3_origin;

	int iEyeAttachment = LookupAttachment( "eyes" );
	if ( iEyeAttachment > 0 )
	{
		matrix3x4_t attToWorld;
		GetAttachment( iEyeAttachment, pBoneToWorld, attToWorld );

        Vector local( 32.0f, 0.0f, 0.0f );
		if ( CDmeDag *pViewTargetDag = pModel->GetValueElement< CDmeDag >( "viewTargetDag" ) )
		{
			viewTarget = dagViewTarget = LocalToWorldSpace( pViewTargetDag, vec3_origin, NULL );
			Vector tmp;
			VectorITransform( viewTarget, attToWorld, tmp );

			float flLocalBlend = pModel->GetValue< float >( "localViewTargetFactor" );
			NormalizedVectorlerp( tmp, local, flLocalBlend, local );

			// FIXME: clamp distance to something based on eyeball distance
			if (local.x < 6)
			{
				local.x = 6;
			}
		}

		float flDist = VectorNormalize( local );

		float flConvergenceDegrees = pModel->GetValue< float >( "eyes_convergence" );
		if ( flConvergenceDegrees != 0.0f )
		{
			float flConvergenceAngle = DEG2RAD( flConvergenceDegrees );

			float flEyeSeparation = 2.5f;

			int iLeftEyeAttachment = LookupAttachment( "lefteye" );
			int iRightEyeAttachment = LookupAttachment( "righteye" );
			if ( iLeftEyeAttachment > 0 && iRightEyeAttachment > 0 )
			{
				QAngle dummy;
				Vector leftEyePos, rightEyePos;
				GetAttachment( iLeftEyeAttachment, leftEyePos, dummy );
				GetAttachment( iRightEyeAttachment, rightEyePos, dummy );

				flEyeSeparation = leftEyePos.DistTo( rightEyePos );
			}

			float flCurrentAngle = atan2( flEyeSeparation, flDist );
			float flNewAngle = clamp( flCurrentAngle + flConvergenceAngle, 0.001f, 0.5f * M_PI - 0.0001f );

			flDist = flEyeSeparation / tan( flNewAngle );
		}

		// check to see if the eye is aiming outside the max eye deflection
		CStudioHdr *pStudioHdr = GetModelPtr();
		ClampViewVector( local, pStudioHdr->MaxEyeDeflection() );

		// calculate animated eye deflection
		Vector eyeDeflect;
		QAngle eyeAng( 0, 0, 0 );
		if ( m_FlexControllerEyesUpDown != (LocalFlexController_t)-1 )
		{
			eyeAng.x = GetFlexController( m_FlexControllerEyesUpDown );
		}
		if ( m_FlexControllerEyesRightLeft != (LocalFlexController_t)-1 )
		{
			eyeAng.y = GetFlexController( m_FlexControllerEyesRightLeft );
		}

		// debugoverlay->AddTextOverlay( m_vecOrigin + Vector( 0, 0, 64 ), 0, 0, "%.2f %.2f", eyeAng.x, eyeAng.y );

		AngleVectors( eyeAng, &eyeDeflect );
		eyeDeflect.x = 0;

		if ( !pModel->HasAttribute( "localViewTargetFactor" ) )
		{
			// reduce deflection the more the eye is off center
			// FIXME: this angles make no damn sense
			eyeDeflect = eyeDeflect * (local.x * local.x);
		}
		else
		{
			// allow the eye flex controllers to reach the full eye space, even when the viewTarget isn't centered
			eyeDeflect *= 2.0f;
		}
		local = local + eyeDeflect;
		VectorNormalize( local );

		// check to see if the eye is aiming outside the max eye deflection
		ClampViewVector( local, pStudioHdr->MaxEyeDeflection() );

		local = local * flDist;
		VectorTransform( local, attToWorld, viewTarget );
	}


	modelrender->SetViewTarget( GetModelPtr(), GetBody(), viewTarget );

	if ( g_pMovieMaker->GetDocument()->IsSessionShowingViewTargets() )
	{
		DrawAxis( dagViewTarget, 3 );
	}

	if ( sfm_drawviewtarget.GetBool() )
	{
		DrawAxis( viewTarget, 3 );

		int iLeftEyeAttachment = LookupAttachment( "lefteye" );
		int iRightEyeAttachment = LookupAttachment( "righteye" );
		if ( iLeftEyeAttachment > 0 && iRightEyeAttachment > 0 )
		{
			QAngle dummy;
			Vector leftEyePos, rightEyePos;
			GetAttachment( iLeftEyeAttachment,  pBoneToWorld, leftEyePos,  dummy );
			GetAttachment( iRightEyeAttachment, pBoneToWorld, rightEyePos, dummy );

			debugoverlay->AddLineOverlay( leftEyePos,  viewTarget, 255, 255, 255, false, 0.0f );
			debugoverlay->AddLineOverlay( rightEyePos, viewTarget, 255, 255, 255, false, 0.0f );
		}
	}
	
}


//-----------------------------------------------------------------------------
// Purpose: Get the default view target position in world space for the current
// pose of the model.
//-----------------------------------------------------------------------------
void CDmePuppet::GetDefaultViewTargetPosition( Vector &viewTarget )
{
	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( !pModel )
		return;

	viewTarget = vec3_origin;

	int iEyeAttachment = LookupAttachment( "eyes" );
	if ( iEyeAttachment > 0 )
	{
		matrix3x4_t attToWorld;
		GetAttachment( iEyeAttachment, attToWorld );

		Vector local( 32.0f, 0.0f, 0.0f );
		VectorTransform( local, attToWorld, viewTarget );
	}
}


bool CDmePuppet::EvaluateBones( int nMaxBones, int boneMask, DmeTime_t globalTime )
{
	MDLCACHE_CRITICAL_SECTION();

	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return false;

	UpdateWorldOriginAngles();

	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( !pModel )
		return true;

	UpdateGameModelState();

	int numbones = pModel->NumBones();
	if ( !numbones )
		return true;

	// Grab all of the flexweights
	const CUtlVector< float >& flex = pModel->GetFlexWeights();
	int c = flex.Count();
	if ( m_FlexWeights.Count() != c )
	{
		while ( m_FlexWeights.Count() < c )
		{
			m_FlexWeights.AddToTail( 0.0f );
		}
	}

	for ( int i = 0; i < c; ++i )
	{
		m_FlexWeights[ i ] = flex[ i ];
	}

	Vector pos[ MAXSTUDIOBONES ];
	Quaternion q[ MAXSTUDIOBONES ];
	AssertOnce( numbones == hdr->numbones() );

	int bi;

	for ( bi = 0; bi < numbones; ++bi )
	{
		CDmeTransform *pTransform = pModel->GetBone( bi );
		Assert( pTransform );
		if ( pTransform )
		{
			pos[ bi ] = pTransform->GetPosition();
			q  [ bi ] = pTransform->GetOrientation();
		}
		else
		{
			pos[ bi ].Init( 0.0f, 0.0f, 0.0f );
			q[ bi ].Init( 0.0f, 0.0f, 0.0f, 1.0f );
		}
	}

	for ( ; bi < hdr->numbones(); ++bi )
	{
		pos[ bi ].Init( 0.0f, 0.0f, 0.0f );
		q[ bi ].Init( 0.0f, 0.0f, 0.0f, 1.0f );
	}

	// Setup our transform based on render angles and origin.
	matrix3x4_t parentTransform;
	AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, parentTransform );

	CBoneBitList boneComputed;
	BuildTransformations( pos, q, parentTransform, BONE_USED_BY_ANYTHING, boneComputed, globalTime );

	return true;
}


bool CDmePuppet::SetupBones( 
	matrix3x4a_t *pBoneToWorldOut, 
	int nMaxBones, 
	int boneMask, 
	float currentTime )
{
	VPROF_BUDGET( "CDmePuppet::SetupBones", VPROF_BUDGETGROUP_TOOLS );

	DmeTime_t movieTime = DMETIME_ZERO;
	CMovieDoc *pDoc = g_pMovieMaker->GetDocument();
	if ( pDoc )
	{
		movieTime = pDoc->GetTime();
	}

	if ( EvaluateBones( nMaxBones, boneMask ) == false )
		return false;


	// Do they want to get at the bone transforms? If it's just making sure an aiment has 
	// its bones setup, it doesn't need the transforms yet.
	if ( pBoneToWorldOut )
	{
		if ( nMaxBones >= m_CachedBoneData.Count() )
		{
			memcpy( pBoneToWorldOut, m_CachedBoneData.Base(), sizeof( matrix3x4_t ) * m_CachedBoneData.Count() );
		}
		else
		{
			Warning( "SetupBones: invalid bone array size (%d - needs %d)\n", nMaxBones, m_CachedBoneData.Count() );
			return false;
		}
	}

	return true;
}

const model_t *CDmePuppet::GetModel( ) const
{
	return m_pModel;
}

//-----------------------------------------------------------------------------
// Purpose: return a pointer to an updated studiomdl cache cache
//-----------------------------------------------------------------------------
CStudioHdr *CDmePuppet::GetModelPtr() const
{ 
	if ( !m_pStudioHdr && GetModel() )
	{
		const_cast<CDmePuppet *>(this)->LockStudioHdr();
	}
	return m_pStudioHdr;
}

void CDmePuppet::CreateModelInstance()
{
	if ( m_ModelInstance == MODEL_INSTANCE_INVALID )
	{
		m_ModelInstance = modelrender->CreateInstance( this );
	}
}

ModelInstanceHandle_t CDmePuppet::GetModelInstance()
{ 
	return m_ModelInstance; 
}

bool CDmePuppet::ShouldDraw()
{
	if ( !g_pMovieMaker->GetDocument()->ShouldDrawPuppets() )
		return false;

	if ( !m_bIsVisible )
		return false;

	const CDmeCamera *pCurrentCamera = CastElement< CDmeCamera >( g_pMovieMaker->GetDocument()->GetCurrentCameraOrLight() );
	if ( !m_pFirstPersonCamera || m_pFirstPersonCamera != pCurrentCamera )
		return !m_bRenderWithFirstPersonCamera;

	return true;
}

RenderableTranslucencyType_t CDmePuppet::ComputeTranslucencyType()
{
	int modelType = modelinfoclient->GetModelType( GetModel() );
	if ( modelType == mod_sprite )
		return RENDERABLE_IS_TRANSLUCENT;
	if ( modelinfoclient->IsTranslucent( GetModel() ) )
		return modelinfoclient->IsTranslucentTwoPass( GetModel() ) ? RENDERABLE_IS_TWO_PASS : RENDERABLE_IS_TRANSLUCENT;

	// FIXME: We need to call OnTranslucencyTypeChanged() any time the materials array changes
	const CDmrElementArray< CDmeMaterial > materials( m_hDmeModel, "materials" );
	if ( materials.IsValid() )
	{
		int nCount = materials.Count();
		for ( int i = 0; i < nCount; ++i )
		{
			CDmeMaterial *pMaterial = materials[ i ];
			if ( !pMaterial )
				continue;

			IMaterial *pGameMaterial = pMaterial->GetCachedMTL();
			if ( !pGameMaterial )
				continue;

			if ( pGameMaterial->IsTranslucent() )
				return RENDERABLE_IS_TRANSLUCENT;

			if ( pMaterial->HasAttribute( "$cloakfactor" ) )
				return RENDERABLE_IS_TRANSLUCENT; // hack to make the cloak effect render correctly again
		}
	}

	return RENDERABLE_IS_OPAQUE;
}

int CDmePuppet::GetRenderFlags( void )
{
	int nRet = 0;
	if ( modelinfoclient->IsUsingFBTexture( GetModel(), GetSkin(), GetBody(), NULL ) )
	{
		// I have no idea why it asks for both or if it even needs to. Just cloning the logic that was there for the new interface.
		nRet |= ERENDERFLAGS_NEEDS_POWER_OF_TWO_FB | ERENDERFLAGS_NEEDS_FULL_FB;
	}
	return nRet;
}

void CDmePuppet::InitFlexLookups()
{
	InitFlex( m_FlexControllerEyesUpDown, "eyes_updown" );
	InitFlex( m_FlexControllerEyesRightLeft, "eyes_rightleft" );
}

void CDmePuppet::InitFlex( LocalFlexController_t& flex, char const *name )
{
	flex = LookupFlexController( name );
}

void CDmePuppet::UpdateGameModelState()
{
	CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
	if ( pModel )
	{
		bool bTranslucencyChanged = false;
		int nSkin = MAX( 0, pModel->GetSkin() );
		if ( m_skin != nSkin )
		{
			m_skin = nSkin;
			bTranslucencyChanged = true;
		}
		int nBody = MAX( 0, pModel->GetBody() );
		if ( m_body != nBody )
		{
			m_body = nBody;
			bTranslucencyChanged = true;
		}
		m_nSequence = MAX( 0, pModel->GetSequence() );
		if ( bTranslucencyChanged )
		{
			RenderableTranslucencyType_t nType = modelinfoclient->ComputeTranslucencyType( GetModel(), GetSkin(), GetBody() );
			clienttools->SetTranslucencyType( this, nType );
		}
	}
}

void GetGameMaterialState( CDmeMaterial *pMaterial, IMaterial *pGameMaterial )
{
	Assert( pMaterial && pGameMaterial );
	if ( !pMaterial || !pGameMaterial )
		return;

	for ( CDmAttribute *pAttr = pMaterial->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
	{
		const char *pAttrName = pAttr->GetName();
		if ( !pAttrName || *pAttrName != '$' || !Q_stricmp( "$flags", pAttrName) || !Q_stricmp( "$flags2", pAttrName) )
			continue;

		bool bFound = false;
		IMaterialVar *pVar = pGameMaterial->FindVar( pAttrName, &bFound, false );
		if ( !pVar || !bFound )
			continue;

		switch ( pAttr->GetType() )
		{
		case AT_INT:
			pAttr->SetValue( pVar->GetIntValue() );
			break;
		case AT_FLOAT:
			pAttr->SetValue( pVar->GetFloatValue() );
			break;
		case AT_VECTOR2:
			{
				Vector2D vec;
				pVar->GetVecValue( vec.Base(), 2 );
				pAttr->SetValue( vec );
			}
			break;
		case AT_VECTOR3:
			{
				Vector vec;
				pVar->GetVecValue( vec.Base(), 3 );
				pAttr->SetValue( vec );
			}
			break;
		case AT_VECTOR4:
			{
				Vector4D vec;
				pVar->GetVecValue( vec.Base(), 4 );
				pAttr->SetValue( vec );
			}
			break;
		case AT_VMATRIX:
			pAttr->SetValue( pVar->GetMatrixValue() );
			break;
		case AT_STRING:
			pAttr->SetValue( pVar->GetStringValue() );
			break;
		}
	}
}

void SetGameMaterialState( CDmeMaterial *pMaterial, IMaterial *pGameMaterial )
{
	Assert( pMaterial && pGameMaterial );
	if ( !pMaterial || !pGameMaterial )
		return;

	for ( CDmAttribute *pAttr = pMaterial->FirstAttribute(); pAttr; pAttr = pAttr->NextAttribute() )
	{
		const char *pAttrName = pAttr->GetName();
		if ( !pAttrName || *pAttrName != '$' || !Q_stricmp( "$flags", pAttrName) || !Q_stricmp( "$flags2", pAttrName) )
			continue;

		bool bFound = false;
		IMaterialVar *pVar = pGameMaterial->FindVar( pAttrName, &bFound, false );
		if ( !pVar || !bFound )
			continue;

		switch ( pAttr->GetType() )
		{
		case AT_INT:
			pVar->SetIntValue( pAttr->GetValue< int >() );
			break;
		case AT_FLOAT:
			pVar->SetFloatValue( pAttr->GetValue< float >() );
			break;
		case AT_VECTOR2:
			{
				const Vector2D &vec = pAttr->GetValue< Vector2D >();
				pVar->SetVecValue( vec.x, vec.y );
			}
			break;
		case AT_VECTOR3:
			{
				const Vector &vec = pAttr->GetValue< Vector >( );
				pVar->SetVecValue( vec.x, vec.y, vec.z );
			}
			break;
		case AT_VECTOR4:
			{
				const Vector4D &vec = pAttr->GetValue< Vector4D >( );
				pVar->SetVecValue( vec.x, vec.y, vec.z, vec.w );
			}
			break;
		case AT_VMATRIX:
			pVar->SetMatrixValue( pAttr->GetValue< VMatrix >( ) );
			break;
		case AT_STRING:
			pVar->SetStringValue( pAttr->GetValueString() );
			break;
		}
	}
}

void CDmePuppet::UpdateMaterialVars( const CUtlVector< DmElementHandle_t > &materials, CUtlVector< DmElementHandle_t > *pOldMaterials /*= NULL*/ )
{
	int nCount = materials.Count();
	for ( int i = 0; i < nCount; ++i )
	{
		CDmeMaterial *pMaterial = GetElement< CDmeMaterial >( materials[ i ] );
		if ( !pMaterial )
			continue;

		IMaterial *pGameMaterial = pMaterial->GetCachedMTL();
		if ( !pGameMaterial )
			continue;

		if ( pOldMaterials )
		{
			Assert( i < pOldMaterials->Count() );
			if ( i < pOldMaterials->Count() )
			{
				GetGameMaterialState( GetElement< CDmeMaterial >( pOldMaterials->Element( i ) ), pGameMaterial );
			}
		}

		SetGameMaterialState( pMaterial, pGameMaterial );
	}
}

void CDmePuppet::DrawJoints()
{
	matrix3x4a_t pBones[MAXSTUDIOBONES];
	SetupBones( pBones, MAXSTUDIOBONES, BONE_USED_BY_ANYTHING, g_pMovieMaker->GetDocument()->GetTime().GetSeconds() );

	CDmeGameModel *pModel = static_cast< CDmeGameModel* >( m_hDmeModel.Get() );
	int nBoneCount = pModel->NumBones();

	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity( );

	for ( int i = 0; i < nBoneCount; ++i )
	{
		RenderAxes( pBones[i], 5.0f, false );
	}

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();
}

void CDmePuppet::GetIllumToWorldMatrix( matrix3x4_t &illumToWorldMatrix )
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr )
	{
		Assert( 0 );
		SetIdentityMatrix( illumToWorldMatrix );
		return;
	}

	int nAttachmentIndex = pStudioHdr->IllumPositionAttachmentIndex();
	if ( nAttachmentIndex <= 0 )
	{
		AngleMatrix( m_angWorldAngles, m_vecWorldOrigin, illumToWorldMatrix );
	}
	else
	{
		GetAttachment( nAttachmentIndex, illumToWorldMatrix );
	}
}

static ConVar sfm_drawpuppetbbox( "sfm_drawpuppetbbox", "0", 0 );
static ConVar sfm_drawpuppetwireframe( "sfm_drawpuppetwireframe", "0", 0 );
static ConVar sfm_drawpuppetbones( "sfm_drawpuppetbones", "0", 0 );
static ConVar sfm_drawpuppetmodels( "sfm_drawpuppetmodels", "1", 0 );

int CDmePuppet::DrawModel( int flags, const RenderableInstance_t &instance )
{
	VPROF_BUDGET( "CDmePuppet::DrawModel", VPROF_BUDGETGROUP_TOOLS );

	if ( ( flags & STUDIO_SHADOWDEPTHTEXTURE ) == 0 )
	{
		bool bShouldDrawShadow = ShouldDrawShadow();
		if ( m_bDrawnShadowLastTime != bShouldDrawShadow )
		{
			DestroyShadow();
			if ( bShouldDrawShadow )
			{
				CreateShadow();
			}
			m_bDrawnShadowLastTime = bShouldDrawShadow;
		}
	}

	if ( !ShouldDraw() )
		return 0;


	const CDmeCamera *pCurrentCamera = CastElement< CDmeCamera >( g_pMovieMaker->GetDocument()->GetCurrentCameraOrLight() );
	if ( m_pFirstPersonCamera && m_pFirstPersonCamera == pCurrentCamera )
	{
		KeyValues *pPortalInfo = new KeyValues( "query CPortalRenderer" );
		pPortalInfo->SetInt( "IsRenderingPortal", 0 );
		clienttools->PostToolMessage( pPortalInfo );
		int iPortalDepth = pPortalInfo->GetInt( "IsRenderingPortal" );
		bool bFlipFirstDepthLogic = m_pFirstPersonCamera->GetValue<bool>( "eyeIsPortalled" );
		pPortalInfo->deleteThis();		

		if( !m_bPortalDuplicatedWorldModel )
		{
			bool bRenderingPortal = bFlipFirstDepthLogic ? (iPortalDepth != 1) : (iPortalDepth != 0);
			if( !(m_bRenderWithFirstPersonCamera ^ bRenderingPortal) )
				return 0;
		}
		else
		{
			if( !bFlipFirstDepthLogic )
			{
				if( iPortalDepth == 1 )
					return 0;
			}
			else
			{
				if( iPortalDepth == 0 )
					return 0;
			}
		}
	}

	if ( sfm_drawpuppetbbox.GetBool() )
	{
		Vector mins, maxs;
		GetRenderBoundsWorldspace( mins, maxs );
		DrawWireframeBox( mins, maxs );
	}

	const CDmrElementArray< CDmElement > materials( m_hDmeModel, "materials" );
	if ( materials.IsValid() )
	{
		// HACK - this is necessary because I'm using elements as a generic storage class,
		// instead of keyvalues, and we're trying to change attributes in the draw phase
		// realistically, we're never making use of the edit/operate/render phase mechanism, so it's not that big a deal
		g_pDmElementFramework->BeginEdit();

		UpdateMaterialVars( materials.Get(), &m_cachedMaterialState );
	}

	UpdateGameModelState();

	m_pModelName = m_hDmeModel->GetValueString( "modelName" );
	UpdateModel();

	// FIXME: Hack!!!
	InvalidateBoneCaches();

	int nRetVal = 0;

	int modelType = modelinfoclient->GetModelType( GetModel() );
	switch ( modelType )
	{
	case mod_sprite:
		{
			CDmeGameSprite *pModel = CastElement< CDmeGameSprite >( m_hDmeModel );
			if ( !pModel )
				break;

			float scale = pModel->GetScale();
			float frame = pModel->GetFrame();
			Color color = pModel->GetColor();
			int rendermode = pModel->GetRenderMode();
			int renderfx = pModel->GetRenderFX();
			float flProxyRadius = pModel->GetProxyRadius();

			if ( rendermode > kRenderNone || rendermode < 0 || renderfx > kRenderFxMax || renderfx < 0 )
			{
				Assert( 0 );
				break;
			}

			UpdateRenderOriginAngles();

			clienttools->DrawSprite( this, scale, frame, rendermode, renderfx, color, flProxyRadius, &m_visHandle );

			nRetVal = 1;
			break;
		}

	case mod_brush:
		{
			bool sort = ( flags & STUDIO_TRANSPARENCY ) != 0;

			render->DrawBrushModel( NULL, // Not an IClientEntity
									(model_t *)GetModel(), 
									GetRenderOrigin(), 
									GetRenderAngles(), 
									sort );

			nRetVal = 1;
			break;
		}

	case mod_studio:
		{
			CDmeGameModel *pModel = CastElement< CDmeGameModel >( m_hDmeModel );
			if ( !pModel )
				break;

			Vector vecLightingOrigin;
			Vector *pLightingOrigin = NULL;

			CDmAttribute *pAttr = pModel->GetAttribute( "illumPositionDag" );
			if ( pAttr )
			{
				CDmeDag *pDag = pAttr->GetValueElement< CDmeDag >();
				if ( !pDag )
				{
					pDag = pModel->GetChildCount() > 0 ? pModel->GetChild( 0 ) : NULL;
				}

				if ( pDag )
				{
					vecLightingOrigin = LocalToWorldSpace( pDag, vec3_origin, pModel );
					pLightingOrigin = &vecLightingOrigin;
				}
			}
			else
			{
				bool bModelHasIllumPositionAttachment = GetModelPtr()->IllumPositionAttachmentIndex() > 0; // apparently, attachment indices are 1-based
				if ( !bModelHasIllumPositionAttachment && ( pModel->ShouldComputeBounds() || IsBeingManipulated() ) )
				{
					Vector vecMins, vecMaxs;
					GetRenderBounds( vecMins, vecMaxs );
					VectorAdd( vecMins, vecMaxs, vecLightingOrigin );
					vecLightingOrigin *= 0.5f;

					pLightingOrigin = &vecLightingOrigin;
				}
			}

			ModelRenderInfo_t sInfo;
			sInfo.flags = flags;
			sInfo.pRenderable = this;
			sInfo.instance = GetModelInstance();
			sInfo.entity_index = -1;
			sInfo.pModel = GetModel();
			sInfo.origin = GetRenderOrigin();
			sInfo.angles = GetRenderAngles();
			sInfo.skin = m_skin;
			sInfo.body = m_body;
			sInfo.hitboxset = 0;
			sInfo.pModelToWorld = NULL;
			sInfo.pLightingOffset = NULL;
			sInfo.pLightingOrigin = pLightingOrigin;

			if ( sfm_drawpuppetmodels.GetBool() )
			{
				nRetVal = modelrender->DrawModelEx( sInfo );
			}

			if ( sfm_drawpuppetwireframe.GetBool() )
			{
				DrawModelInfo_t dmi = { 0 };
				dmi.m_pStudioHdr = (studiohdr_t *)m_pStudioHdr->GetRenderHdr();
				MDLHandle_t cacheHandle = modelinfoclient->GetCacheHandle( m_pModel );
				dmi.m_pHardwareData = g_pMDLCache->GetHardwareData( cacheHandle );
				dmi.m_Skin = m_skin;
				dmi.m_Body = m_body;

				DrawWireFrame( dmi, &m_pBoneAccessor->GetBoneForWrite( 0 ), GetRenderOrigin(), Vector( 0.0, 1.0, 1.0 ) );
			}

			if ( sfm_drawpuppetbones.GetBool() )
			{
				DrawJoints();
			}
			break;
		}
	}

	CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( m_hDmeModel );
	CDmAttribute *pEffectsAttr = pGameModel ? pGameModel->GetAttribute( "effects" ) : NULL;
	if ( pEffectsAttr )
	{
		CDmrElementArray<> effects( pEffectsAttr );
		int nEffects = effects.Count();
		for ( int i = 0; i < nEffects; ++i )
		{
			CDmElement *pEffect = effects[ i ];
			if ( !pEffect->GetValue< bool >( "visible" ) )
				continue;

			Vector vecAttachmentPos;
			int nAttachment = pEffect->GetValue< int >( "attachment" );
			if ( nAttachment <= 0 )
			{
				vecAttachmentPos = pEffect->GetValue< Vector >( "attachmentPos" );
			}
			else
			{
				QAngle temp;
				GetAttachment( nAttachment, vecAttachmentPos, temp );
			}

			DrawEffect( pEffect->GetValue< Color >( "color" ), pEffect->GetValue< float >( "scale" ),
				pEffect->GetValueString( "material" ), vecAttachmentPos );
		}
	}
	else
	{
		// HACK - remove this once the tv spot is out
		if ( V_strstr( GetModelName(), "v_portalgun" ) )
		{
			DrawPortalGunEffects();
		}
	}

	// reset material state
	if ( materials.IsValid() )
	{
		UpdateMaterialVars( m_cachedMaterialState );
	}

	return 0;
}

void CDmePuppet::DrawEffect( const Color &color, float flScale, const char *pMaterialName, const Vector &vecAttachmentPos )
{
	CMaterialReference hMaterial;
	hMaterial.Init( pMaterialName, TEXTURE_GROUP_CLIENT_EFFECTS );

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->Bind( hMaterial, this );

	clienttools->DrawSprite( vecAttachmentPos, flScale, flScale, *( color32* )&color );
}

#if 1
// This is all a big hack to allow Lars to layoff some footage for the tv spot this week
// I'll do the right thing for all ents (mainly weapons) with attached sprites later

#define PORTALGUN_BEAM_SPRITE "sprites/grav_beam.vmt"
#define PORTALGUN_BEAM_SPRITE_NOZ "sprites/grav_beam_noz.vmt"
#define PORTALGUN_GLOW_SPRITE "sprites/glow04_noz"
#define PORTALGUN_ENDCAP_SPRITE "sprites/grav_flare"
#define PORTALGUN_GRAV_ACTIVE_GLOW "sprites/grav_light"
#define PORTALGUN_PORTAL1_FIRED_LAST_GLOW "sprites/bluelight"
#define PORTALGUN_PORTAL2_FIRED_LAST_GLOW "sprites/orangelight"
#define PORTALGUN_PORTAL_MUZZLE_GLOW_SPRITE "sprites/portalgun_effects"
#define PORTALGUN_PORTAL_TUBE_BEAM_SPRITE "sprites/portalgun_effects"

struct PortalEffect_t
{
	float m_Alpha;
	float m_Scale;
	Vector m_Color;
	char *m_pAttachmentName;
	char *m_pMaterialName;
};

#define SPRITE_SCALE 128.0f

PortalEffect_t g_portalEffects[] =
{
	{ 128.0f, 0.018f * SPRITE_SCALE, Vector(255,255,255), "Body_light", PORTALGUN_GRAV_ACTIVE_GLOW }, // PORTALGUN_GRAVLIGHT
//	{ 128.0f, 0.03f  * SPRITE_SCALE, Vector(255,255,255), "Body_light", PORTALGUN_GRAV_ACTIVE_GLOW }, // PORTALGUN_GRAVLIGHT_WORLD
//	{ 128.0f, 0.018f * SPRITE_SCALE, Vector( 64, 160, 255 ), "Body_light", PORTALGUN_PORTAL1_FIRED_LAST_GLOW }, // PORTALGUN_PORTAL1LIGHT
//	{ 128.0f, 0.03f  * SPRITE_SCALE, Vector( 64, 160, 255 ), "Body_light", PORTALGUN_PORTAL1_FIRED_LAST_GLOW }, // PORTALGUN_PORTAL1LIGHT_WORLD
//	{ 128.0f, 0.018f * SPRITE_SCALE, Vector( 255, 160, 32 ), "Body_light", PORTALGUN_PORTAL2_FIRED_LAST_GLOW }, // PORTALGUN_PORTAL2LIGHT
//	{ 128.0f, 0.03f  * SPRITE_SCALE, Vector( 255, 160, 32 ), "Body_light", PORTALGUN_PORTAL2_FIRED_LAST_GLOW }, // PORTALGUN_PORTAL2LIGHT_WORLD

	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm1_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW1
	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm1_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW2
	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm2_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW3
	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm2_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW4
	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm3_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW5
	{ 24.0f, 0.05f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm3_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW6
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm1_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW1_WORLD
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm1_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW2_WORLD
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm2_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW3_WORLD
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm2_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW4_WORLD
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm3_attach1", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW5_WORLD
// 	{ 24.0f, 0.1f * SPRITE_SCALE, Vector( 255, 128, 0 ), "Arm3_attach2", PORTALGUN_GLOW_SPRITE }, // PORTALGUN_GLOW6_WORLD
/*
	{ 128.0f, 0.02f * SPRITE_SCALE, Vector(255,255,255), "Arm1_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP1
	{ 128.0f, 0.02f * SPRITE_SCALE, Vector(255,255,255), "Arm2_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP2
	{ 128.0f, 0.02f * SPRITE_SCALE, Vector(255,255,255), "Arm3_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP3
// 	{ 128.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Arm1_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP1_WORLD
// 	{ 128.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Arm2_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP2_WORLD
// 	{ 128.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Arm3_attach3", PORTALGUN_ENDCAP_SPRITE }, // PORTALGUN_ENDCAP3_WORLD
*/
	{ 64.0f, 0.025f * SPRITE_SCALE, Vector(255,255,255), "Inside_effects", PORTALGUN_PORTAL_MUZZLE_GLOW_SPRITE }, // PORTALGUN_MUZZLE_GLOW
//	{ 64.0f, 0.025f * SPRITE_SCALE, Vector(255,255,255), "Inside_effects", PORTALGUN_PORTAL_MUZZLE_GLOW_SPRITE }, // PORTALGUN_MUZZLE_GLOW_WORLD

	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point1", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM1
	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point2", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM2
	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point3", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM3
	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point4", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM4
	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point5", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM5
// 	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point1", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM1_WORLD
// 	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point2", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM2_WORLD
// 	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point3", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM3_WORLD
// 	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point4", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM4_WORLD
// 	{ 255.0f, 0.04f * SPRITE_SCALE, Vector(255,255,255), "Beam_point5", PORTALGUN_PORTAL_TUBE_BEAM_SPRITE }, // PORTALGUN_TUBE_BEAM5_WORLD
};

void CDmePuppet::DrawPortalGunEffects()
{
	int nEffects = ARRAYSIZE( g_portalEffects );
	for ( int i = 0; i < nEffects; ++i )
	{
		PortalEffect_t &effect = g_portalEffects[ i ];

		Color color;
		if ( effect.m_Color.x == 255.0f && effect.m_Color.y == 255.0f && effect.m_Color.z == 255.0f )
		{
			CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( m_hDmeModel );
			if ( pGameModel && pGameModel->GetValue< bool >( "blue" ) )
			{
				color.SetColor( 64, 160, 255, effect.m_Alpha );
			}
			else
			{
				color.SetColor( 255, 160, 32, effect.m_Alpha );
			}
		}
		else
		{
			color.SetColor( effect.m_Color.x, effect.m_Color.y, effect.m_Color.z, effect.m_Alpha );
		}

		int nAttachment = LookupAttachment( effect.m_pAttachmentName );
		if ( nAttachment <= 0 )
			continue;

		Vector vecAttachment;
		QAngle temp;
		GetAttachment( nAttachment, vecAttachment, temp );

		DrawEffect( color, effect.m_Scale, effect.m_pMaterialName, vecAttachment );
	}
}

#endif


void CDmePuppet::LockStudioHdr()
{
	VPROF_BUDGET( "CDmePuppet::LockStudioHdr", VPROF_BUDGETGROUP_TOOLS );

	const model_t *mdl = GetModel();
	if (mdl)
	{
		MDLHandle_t hStudioHdr = modelinfoclient->GetCacheHandle( mdl );
		if ( hStudioHdr != MDLHANDLE_INVALID )
		{
			const studiohdr_t *pStudioHdr = mdlcache->LockStudioHdr( hStudioHdr );
			CStudioHdr *pStudioHdrContainer = NULL;
			if ( !m_pStudioHdr )
			{
				if ( pStudioHdr )
				{
					pStudioHdrContainer = new CStudioHdr;
					pStudioHdrContainer->Init( pStudioHdr, mdlcache );
				}
			}
			else
			{
				pStudioHdrContainer = m_pStudioHdr;
			}

			Assert( ( pStudioHdr == NULL && pStudioHdrContainer == NULL ) || pStudioHdrContainer->GetRenderHdr() == pStudioHdr );

			if ( pStudioHdrContainer && pStudioHdrContainer->GetVirtualModel() )
			{
				MDLHandle_t hVirtualModel = (MDLHandle_t)pStudioHdrContainer->GetRenderHdr()->virtualModel;
				mdlcache->LockStudioHdr( hVirtualModel );
			}
			m_pStudioHdr = pStudioHdrContainer; // must be last to ensure virtual model correctly set up
		}
	}
}

void CDmePuppet::UnlockStudioHdr()
{
	VPROF_BUDGET( "CDmePuppet::UnlockStudioHdr", VPROF_BUDGETGROUP_TOOLS );

	if ( m_pStudioHdr )
	{
		const model_t *mdl = GetModel();
		if (mdl)
		{
			mdlcache->UnlockStudioHdr( modelinfoclient->GetCacheHandle( mdl ) );
			if ( m_pStudioHdr->GetVirtualModel() )
			{
				MDLHandle_t hVirtualModel = (MDLHandle_t)m_pStudioHdr->GetRenderHdr()->virtualModel;
				mdlcache->UnlockStudioHdr( hVirtualModel );
			}
		}
	}
}

void CDmePuppet::SetupCachedMateralState()
{
	VPROF_BUDGET( "CDmePuppet::SetupCachedMateralState", VPROF_BUDGETGROUP_TOOLS );

	m_cachedMaterialState.RemoveAll();
	const CDmrElementArray< CDmElement > materials( m_hDmeModel, "materials" );
	if ( materials.IsValid() )
	{
		int nMaterials = materials.Count();
		for ( int i = 0; i < nMaterials; ++i )
		{
			CDmeMaterial *pCachedMaterial = CastElement< CDmeMaterial >( materials[ i ]->Copy( TD_SHALLOW ) );
			if ( pCachedMaterial )
			{
				pCachedMaterial->SetFileId( DMFILEID_INVALID, TD_SHALLOW );
				m_cachedMaterialState.AddToTail( pCachedMaterial->GetHandle() );
			}
		}
	}
}

void CDmePuppet::OnNewModel( model_t *pModel )
{
	VPROF_BUDGET( "CDmePuppet::OnNewModel", VPROF_BUDGETGROUP_TOOLS );

	if ( CDmeGameModel *pGameModel = CastElement< CDmeGameModel >( m_hDmeModel ) )
	{
		char fullpath[ 256 ];
		g_pFullFileSystem->RelativePathToFullPath( pGameModel->GetModelName(), "GAME", fullpath, sizeof( fullpath ) );
		CDmAttribute *pAttr = pGameModel->AddAttribute( "fullpath", AT_STRING );
		pAttr->RemoveFlag( FATTRIB_READONLY );
		pAttr->SetValue( fullpath );
		pAttr->AddFlag( FATTRIB_READONLY | FATTRIB_DONTSAVE );
	}

	m_pCollide->SetModel( NULL, NULL, NULL );

	if ( m_pModel )
	{
		UnlockStudioHdr();
		delete m_pStudioHdr;
		m_pStudioHdr = NULL;
	}

	model_t *save = m_pModel;
	m_pModel = pModel;

	// Deal with brush models
	if ( m_pModel && modelinfoclient->GetModelType( m_pModel ) == mod_brush )
	{
		DestroyShadow();
		m_nSequence = 0;
		CreateShadow();
		SetupCachedMateralState();
		return;
	}

	LockStudioHdr();

	CStudioHdr *hdr = GetModelPtr();
	if ( hdr == NULL )
	{
		// Not ready to change it yet
		m_pModel = save;
		return;
	}

	DestroyShadow();

	delete[] m_flFlexDelayedWeight;
	m_flFlexDelayedWeight = NULL;

	if ( !GetModel() )
		return;

	int modelType = modelinfoclient->GetModelType( GetModel() );
	if ( modelType != mod_studio )
		return;

	if ( hdr->numflexdesc() )
	{
		m_flFlexDelayedWeight = new float[ hdr->numflexdesc() ];

		for ( int i = 0; i < hdr->numflexdesc(); i++ )
		{
			m_flFlexDelayedWeight[ i ] = 0.0;
		}
	}

	InitFlexLookups();

	InvalidateBoneCache();

	// Make sure m_CachedBones has space.
	if ( m_CachedBoneData.Count() != hdr->numbones() )
	{
		m_CachedBoneData.SetSize( hdr->numbones() );
		for ( int i=0; i < hdr->numbones(); i++ )
		{
			SetIdentityMatrix( m_CachedBoneData[i] );
		}
	}

	// Recreate accesor
	delete m_pBoneAccessor;
	m_pBoneAccessor = new CBoneAccessor( m_CachedBoneData.Base() );

	// Reset the jiggle bone data 
	delete m_pJiggleBones;
	m_pJiggleBones = new CJiggleBones;
	m_JiggleBoneData.RemoveAll();


	// redundant, but shadows need this for computing renderbounds
	CDmeGameModel *pGameModel = static_cast< CDmeGameModel* >( m_hDmeModel.Get() );
	m_nSequence = pGameModel ? pGameModel->GetSequence() : -1;

	CreateShadow();

	m_pCollide->SetModel( m_pModelName, m_pModel, hdr );

	SetupCachedMateralState();
}


//-----------------------------------------------------------------------------
// Attachments
//-----------------------------------------------------------------------------
int CDmePuppet::LookupAttachment( const char *pAttachmentName )
{
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr )
		return -1;

	// NOTE: Currently, the network uses 0 to mean "no attachment" 
	// thus the client must add one to the index of the attachment
	// UNDONE: Make the server do this too to be consistent.
	return Studio_FindAttachment( hdr, pAttachmentName ) + 1;
}

bool CDmePuppet::GetAttachment( int i, matrix3x4_t &matrix )
{
	CStudioHdr *hdr = GetModelPtr();
	if ( !hdr || (i < 1) || (hdr->GetNumAttachments() < i) )
	{
		AngleMatrix( GetRenderAngles(), GetRenderOrigin(), matrix );
		return false;
	}

	// FIXME - this fails to deal with clip stack/hierarchy
	SetupBones( NULL, 0, BONE_USED_BY_ATTACHMENT, g_pMovieMaker->GetDocument()->GetTime().GetSeconds() );

	const mstudioattachment_t &pattachment = hdr->pAttachment( i - 1 );
	int iBone = hdr->GetAttachmentBone( i - 1 );
	if ( (pattachment.flags & ATTACHMENT_FLAG_WORLD_ALIGN) == 0 )
	{
		ConcatTransforms( GetBone( iBone ), pattachment.local, matrix ); 
	}
	else
	{
		Vector vecLocalBonePos, vecWorldBonePos;
		MatrixGetColumn( pattachment.local, 3, vecLocalBonePos );
		VectorTransform( vecLocalBonePos, GetBone( iBone ), vecWorldBonePos );

		SetIdentityMatrix( matrix );
		MatrixSetColumn( vecWorldBonePos, 3, matrix );
	}
	return true;
}

bool CDmePuppet::GetAttachment( int i, Vector &origin, QAngle &angles )
{
	matrix3x4_t matrix;
	bool bRetVal = GetAttachment( i, matrix );
	MatrixAngles( matrix, angles, origin );
	return bRetVal;
}

bool CDmePuppet::GetAttachment( int i, const matrix3x4_t *pBoneToWorld, matrix3x4_t &matrix )
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr || ( i < 1 ) || ( i >= pStudioHdr->GetNumAttachments() ) )
	{
		AngleMatrix( GetRenderAngles(), GetRenderOrigin(), matrix );
		return false;
	}

	const mstudioattachment_t &pattachment = pStudioHdr->pAttachment( i - 1 );
	int iBone = pStudioHdr->GetAttachmentBone( i - 1 );
	if ( ( pattachment.flags & ATTACHMENT_FLAG_WORLD_ALIGN ) == 0 )
	{
		ConcatTransforms( pBoneToWorld[ iBone ], pattachment.local, matrix ); 
	}
	else
	{
		Vector vecLocalBonePos, vecWorldBonePos;
		MatrixGetColumn( pattachment.local, 3, vecLocalBonePos );
		VectorTransform( vecLocalBonePos, pBoneToWorld[ iBone ], vecWorldBonePos );

		SetIdentityMatrix( matrix );
		MatrixSetColumn( vecWorldBonePos, 3, matrix );
	}
	return true;
}

bool CDmePuppet::GetAttachment( int i, const matrix3x4_t *pBoneToWorld, Vector &origin, QAngle &angles )
{
	matrix3x4_t matrix;
	bool bRetVal = GetAttachment( i, pBoneToWorld, matrix );
	MatrixAngles( matrix, angles, origin );
	return bRetVal;
}

// Rendering clip plane, should be 4 floats, return value of NULL indicates a disabled render clip plane
float *CDmePuppet::GetRenderClipPlane()
{
	return NULL;
}

void CDmePuppet::SetBeingManipulated( bool bState )
{
	m_bBeingManipulated = bState;
}

bool CDmePuppet::IsBeingManipulated() const
{
	return m_bBeingManipulated;
}

bool CDmePuppet::Trace( const Vector &start, const Vector &end, struct IFMTraceResult_t &result )
{
	result.m_flFraction = 1.0f;
	
	if ( m_pStudioHdr == NULL )
		return false;

	Ray_t ray;
	ray.Init( start, end );

	/*
	// Before updating the triangles an performing an exact trace, 
	// test to see if the ray intersects the bounding box.
	Vector vMin, vMax;
	GetRenderBounds( vMin, vMax );
	
	BoxTraceInfo_t boxTraceInfo;
	if ( IntersectRayWithBox( ray.m_Start, ray.m_Delta, vMin, vMax, 0.00001f, &boxTraceInfo ) == false )
		return false;
		*/

	DrawModelInfo_t dmi = { 0 };
	dmi.m_pStudioHdr = (studiohdr_t *)m_pStudioHdr->GetRenderHdr();
	MDLHandle_t cacheHandle = modelinfoclient->GetCacheHandle( m_pModel );
	dmi.m_pHardwareData = g_pMDLCache->GetHardwareData( cacheHandle );
	dmi.m_Skin = m_skin;
	dmi.m_Body = m_body;
	dmi.m_HitboxSet = 0;

	// FIXME: should this rebuild the skeleton or rely on the "cached" one???

	studiorender->GetTriangles( dmi, &m_pBoneAccessor->GetBoneForWrite( 0 ), s_Triangles );

	CMeshBuilder meshBuilder;

	double closestMissSqr = FLT_MAX;
	Vector closestMiss( 0, 0, 0 );
	CUtlVector< int	> closestBones;

	int batchID;
	for( batchID = 0; batchID < s_Triangles.m_MaterialBatches.Count(); batchID++ )
	{
		GetTriangles_MaterialBatch_t &materialBatch = s_Triangles.m_MaterialBatches[batchID];

		CUtlVector< Vector > worldVerts;
		worldVerts.EnsureCapacity( materialBatch.m_Verts.Count() );

		int vertID;
		// Send the vertices down to the hardware.
		for( vertID = 0; vertID < materialBatch.m_Verts.Count(); vertID++ )
		{
			GetTriangles_Vertex_t &vert = materialBatch.m_Verts[vertID];

			const Vector &pos = vert.m_Position;
			Vector skinnedPos( 0.0f, 0.0f, 0.0f );
			int k;
			for( k = 0; k < vert.m_NumBones; k++ )
			{
				const matrix3x4_t &poseToWorld = s_Triangles.m_PoseToWorld[ vert.m_BoneIndex[k] ];
				Vector tmp;
				VectorTransform( pos, poseToWorld, tmp );
				skinnedPos += vert.m_BoneWeight[k] * tmp;
			}

			worldVerts.AddToTail( skinnedPos );
		}

		int i;
		// Each triplet of indices is a triangle.
		for( i = 0; i < materialBatch.m_TriListIndices.Count(); i += 3 )
		{
			Vector *pt[ 3 ];
			for ( int j = 0 ; j < 3; ++j )
			{
				pt[ j ] = &worldVerts[ materialBatch.m_TriListIndices[ i + j ] ];
			}

			float frac = IntersectRayWithTriangle( ray, *pt[ 0 ], *pt[ 1 ], *pt[ 2 ], false );
			if ( frac == -1.0f )
			{
				// Find distance of each point to ray
				for ( int j = 0 ; j < 3; ++j )
				{
					float dSqr = CalcDistanceSqrToLine( *pt[ j ], start, end );
					if ( dSqr < closestMissSqr )
					{
						closestMissSqr = dSqr;
						closestMiss = *pt[ j ];
						closestBones.RemoveAll();
						GetTriangles_Vertex_t &vert = materialBatch.m_Verts[ materialBatch.m_TriListIndices[  i + j ] ];
						for ( int k = 0; k < vert.m_NumBones; ++k )
						{
							int bone = vert.m_BoneIndex[ k ];
							if ( closestBones.Find( bone ) == closestBones.InvalidIndex() )
							{
								closestBones.AddToTail( bone );
							}
						}
					}
				}
			}
			else if ( frac < result.m_flFraction )
			{
				// Update result
				result.m_BoneIndices.RemoveAll();
				result.m_flFraction = frac;
				result.m_Point = ray.m_Start + frac * ray.m_Delta;
				for ( int j = 0 ; j < 3; ++j )
				{
					result.m_Triangle[ j ] = *pt[ j ];
				
					GetTriangles_Vertex_t &vert = materialBatch.m_Verts[ materialBatch.m_TriListIndices[ i + j ] ];
					for ( int k = 0; k < vert.m_NumBones; ++k )
					{
						int bone = vert.m_BoneIndex[ k ];
						if ( result.m_BoneIndices.Find( bone ) == result.m_BoneIndices.InvalidIndex() )
						{
							result.m_BoneIndices.AddToTail( bone );
						}
					}
				}
			}
		}
	}

	if ( result.m_flFraction < 1.0f )
	{
		return true;
	}

	// Fill in closest point
	Assert( closestMissSqr != FLT_MAX );

	result.m_Point = closestMiss;
	result.m_BoneIndices.CopyArray( closestBones.Base(), closestBones.Count() );

	return false;
}


int CDmePuppet::DrawWireFrame( DrawModelInfo_t& info, 
							matrix3x4_t *pBoneToWorld, const Vector &modelOrigin, const Vector &color )
{
	studiorender->GetTriangles( info, pBoneToWorld, s_Triangles );

	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	CMeshBuilder meshBuilder;

	int batchID;
	for( batchID = 0; batchID < s_Triangles.m_MaterialBatches.Count(); batchID++ )
	{
		GetTriangles_MaterialBatch_t &materialBatch = s_Triangles.m_MaterialBatches[batchID];

		pRenderContext->Bind( m_WireFrame );
		IMesh *pBuildMesh = pRenderContext->GetDynamicMesh( false );
		meshBuilder.Begin( pBuildMesh, MATERIAL_TRIANGLES, materialBatch.m_Verts.Count(), 
			materialBatch.m_TriListIndices.Count() );

		int vertID;
		// Send the vertices down to the hardware.
		for( vertID = 0; vertID < materialBatch.m_Verts.Count(); vertID++ )
		{
			GetTriangles_Vertex_t &vert = materialBatch.m_Verts[vertID];
			const Vector &pos = vert.m_Position;
			const Vector &normal = vert.m_Normal;
			const Vector4D &tangentS = vert.m_TangentS;
			Vector skinnedPos( 0.0f, 0.0f, 0.0f );
			Vector skinnedNormal( 0.0f, 0.0f, 0.0f );
			Vector4D skinnedTangentS( 0.0f, 0.0f, 0.0f, vert.m_TangentS[3] );
			int k;
			for( k = 0; k < vert.m_NumBones; k++ )
			{
				const matrix3x4_t &poseToWorld = s_Triangles.m_PoseToWorld[ vert.m_BoneIndex[k] ];
				Vector tmp;
				VectorTransform( pos, poseToWorld, tmp );
				skinnedPos += vert.m_BoneWeight[k] * tmp;
				VectorRotate( normal, poseToWorld, tmp );
				skinnedNormal += vert.m_BoneWeight[k] * tmp;
				VectorRotate( tangentS.AsVector3D(), poseToWorld, tmp );
				skinnedTangentS.AsVector3D() += vert.m_BoneWeight[k] * tmp;
			}

			meshBuilder.Position3fv( &skinnedPos.x );
			meshBuilder.Normal3fv( &skinnedNormal.x );
			meshBuilder.TexCoord2fv( 0, &vert.m_TexCoord.x );
			meshBuilder.UserData( &skinnedTangentS.x );
			meshBuilder.Color3fv( color.Base() );
			meshBuilder.AdvanceVertexF<VTX_HAVEALL, 1>();
		}

		int i;
		// Set the indices down to the hardware.
		// Each triplet of indices is a triangle.
		for( i = 0; i < materialBatch.m_TriListIndices.Count(); i++ )
		{
			meshBuilder.FastIndex( materialBatch.m_TriListIndices[i] );
		}
		meshBuilder.End();
		pBuildMesh->Draw();
	}
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();

	return 0;
}

void CDmePuppet::DrawWireFrameVGui( Panel *parent )
{
	int w, h;
	parent->GetSize( w, h );

	DrawModelInfo_t dmi = { 0 };
	dmi.m_pStudioHdr = (studiohdr_t *)m_pStudioHdr->GetRenderHdr();
	MDLHandle_t cacheHandle = modelinfoclient->GetCacheHandle( m_pModel );
	dmi.m_pHardwareData = g_pMDLCache->GetHardwareData( cacheHandle );
	dmi.m_Skin = m_skin;
	dmi.m_Body = m_body;
	dmi.m_HitboxSet = 0;

	studiorender->GetTriangles( dmi, &m_pBoneAccessor->GetBoneForWrite( 0 ), s_Triangles );

	CMeshBuilder meshBuilder;

	int batchID;
	for( batchID = 0; batchID < s_Triangles.m_MaterialBatches.Count(); batchID++ )
	{
		GetTriangles_MaterialBatch_t &materialBatch = s_Triangles.m_MaterialBatches[batchID];

		int vertID;
		CUtlVector< Vector > verts;
		verts.EnsureCapacity( materialBatch.m_Verts.Count() );

		// Send the vertices down to the hardware.
		for( vertID = 0; vertID < materialBatch.m_Verts.Count(); vertID++ )
		{
			GetTriangles_Vertex_t &vert = materialBatch.m_Verts[vertID];
			const Vector &pos = vert.m_Position;
			Vector skinnedPos( 0.0f, 0.0f, 0.0f );
			int k;
			for( k = 0; k < vert.m_NumBones; k++ )
			{
				const matrix3x4_t &poseToWorld = s_Triangles.m_PoseToWorld[ vert.m_BoneIndex[k] ];
				Vector tmp;
				VectorTransform( pos, poseToWorld, tmp );
				skinnedPos += vert.m_BoneWeight[k] * tmp;
			}

			verts.AddToTail( skinnedPos );
		}

		int i;
		// Set the indices down to the hardware.
		// Each triplet of indices is a triangle.
		for( i = 0; i < materialBatch.m_TriListIndices.Count(); i+= 3 )
		{
			bool bValid = true;

			Vector2D tri [ 3 ];
			for ( int j = 0; j < 3; ++j )
			{
				Vector test = verts[ materialBatch.m_TriListIndices[ i + j ] ];
				int x, y;
				if ( !ScreenTransformToPanel( test, w, h, x, y ) )
				{
					tri[ j ].x = x;
					tri[ j ].y = y;
				}
				else
				{
					bValid = false;
				}
			}

			if ( !bValid )
				continue;

			surface()->DrawSetColor( Color( 100, 255, 100, 255 ) );
			for ( int j = 0; j < 3; ++j )
			{
				int n = ( j + 1 ) % 3;
				surface()->DrawLine( 
					tri[ j ][ 0 ], tri[ j ][ 1 ],
					tri[ n ][ 0 ], tri[ n ][ 1 ] );
			}
		}
	}
}

char const *CDmePuppet::GetBoneName( int nBoneIndex ) const
{
	CStudioHdr *pStudioHdr = GetModelPtr();
	if ( !pStudioHdr )
		return NULL;

	if ( nBoneIndex < 0 || nBoneIndex >= pStudioHdr->numbones() )
		return NULL;

	const mstudiobone_t *pbone = pStudioHdr->pBone( nBoneIndex );
	return pbone->pszName();
}



//-----------------------------------------------------------------------------
// Clear the stored jiggle bone data so that it will be re-built the next time
// the jiggle bones are computed.
//-----------------------------------------------------------------------------
void CDmePuppet::ResetJiggleBoneState()
{
	delete m_pJiggleBones;
	m_pJiggleBones = NULL;
	m_JiggleBoneData.RemoveAll();
}


//-----------------------------------------------------------------------------
// Find the jiggle bone data entry for the specified bone or create an entry
// if one does not exist.
//-----------------------------------------------------------------------------
CDmePuppet::JiggleBoneData_t *CDmePuppet::FindOrAddJiggleBoneEntry( int boneIndex )
{
	if ( boneIndex < 0 )
		return NULL;

	JiggleBoneData_t *pJiggleBoneEntry = NULL;

	// Search the list for a jiggle bone entry with the specified bone index
	int nNumJiggleBones = m_JiggleBoneData.Count();
	for ( int i = 0; i < nNumJiggleBones; ++i )
	{
		if ( m_JiggleBoneData[ i ].m_BoneIndex == boneIndex )
		{
			pJiggleBoneEntry = &m_JiggleBoneData[ i ];
			break;
		}
	}

	// If an entry was not found, create a new one.
	if ( pJiggleBoneEntry == NULL )
	{
		int entryIndex = m_JiggleBoneData.AddToTail();
		pJiggleBoneEntry = &m_JiggleBoneData[ entryIndex ];
		pJiggleBoneEntry->m_BoneIndex = boneIndex;
		pJiggleBoneEntry->m_UpdateTime = DMETIME_INVALID;
		SetIdentityMatrix( pJiggleBoneEntry->m_LocalMatrix );		
	}

	return pJiggleBoneEntry;
}




