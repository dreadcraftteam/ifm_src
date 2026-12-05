//===== Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
// Purpose: 
//
//=============================================================================


// Valve includes
#include "datacache/imdlcache.h"
#include "istudiorender.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialproxyfactory.h"
#include "materialsystem/imesh.h"
#include "materialsystem/materialsystem_config.h"
#include "materialsystem/materialsystemutil.h"
#include "mathlib/mathlib.h"
#include "mathlib/camera.h"
#include "renderparm.h"
#include "tier1/convar.h"
#include "tier1/keyvalues.h"


// Local includes
#include "matsyswin.h"


// Last include
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// FIXME: This should be moved into studiorender
//-----------------------------------------------------------------------------
//----------------------------------------------------------------------------
// ConVar's
//----------------------------------------------------------------------------
static ConVar r_showenvcubemap		( "r_showenvcubemap", "0", FCVAR_CHEAT );
static ConVar r_eyegloss			( "r_eyegloss", "1", FCVAR_ARCHIVE ); // wet eyes
static ConVar r_eyemove				( "r_eyemove", "1", FCVAR_ARCHIVE ); // look around
static ConVar r_eyeshift_x			( "r_eyeshift_x", "0", FCVAR_ARCHIVE ); // eye X position
static ConVar r_eyeshift_y			( "r_eyeshift_y", "0", FCVAR_ARCHIVE ); // eye Y position
static ConVar r_eyeshift_z			( "r_eyeshift_z", "0", FCVAR_ARCHIVE ); // eye Z position
static ConVar r_eyesize				( "r_eyesize", "0", FCVAR_ARCHIVE ); // adjustment to iris textures
static ConVar r_nohw				( "r_nohw", "0", FCVAR_CHEAT );
static ConVar r_nosw				( "r_nosw", "0", FCVAR_CHEAT );
static ConVar r_teeth				( "r_teeth", "1" );
static ConVar r_drawentities		( "r_drawentities", "1", FCVAR_CHEAT );
static ConVar r_flex				( "r_flex", "1" );
static ConVar r_eyes				( "r_eyes", "1" );
static ConVar r_skin				( "r_skin","0", FCVAR_CHEAT );
static ConVar r_maxmodeldecal		( "r_maxmodeldecal", "50" );
static ConVar r_modelwireframedecal ( "r_modelwireframedecal", "0", FCVAR_CHEAT );
static ConVar r_eyeglintlodpixels	( "r_eyeglintlodpixels", "0" );
static ConVar r_rootlod				( "r_rootlod", "0" );
static ConVar mat_normals			( "mat_normals", "0", FCVAR_CHEAT );
static ConVar mat_softwareskin		( "mat_softwareskin", "0", FCVAR_CHEAT );
static ConVar mat_bumpmap			( "mat_bumpmap", "1" );						// Normal mapping
static ConVar mat_displacementmap	( "mat_displacementmap", "1" );
static ConVar mat_specular			( "mat_specular", "1" );
static ConVar mat_parallaxmap		( "mat_parallaxmap", "0" );


//=============================================================================
// DummyMaterialProxyFactory
//=============================================================================
class DummyMaterialProxyFactory : public IMaterialProxyFactory
{
public:
	virtual IMaterialProxy *CreateProxy( const char *proxyName )	{ return NULL; }
	virtual void DeleteProxy( IMaterialProxy *pProxy )				{}
	virtual CreateInterfaceFn GetFactory()							{ return NULL; }
};
DummyMaterialProxyFactory	g_DummyMaterialProxyFactory;


//----------------------------------------------------------------------------
// TODO: Make static member of CMatSysWin
//----------------------------------------------------------------------------
static void ReleaseMaterialSystemObjects( int /* nChangeFlags */ )
{
	// TODO: Release studio model
}


//----------------------------------------------------------------------------
// TODO: Make static member of CMatSysWin
//----------------------------------------------------------------------------
static void RestoreMaterialSystemObjects( int /* nChangeFlags */ )
{
	// TODO: Restore studio model
}


//=============================================================================
// CMatSysWin
//=============================================================================
//----------------------------------------------------------------------------
// Material System Window Interface
//----------------------------------------------------------------------------
class CMatSysWin : public IMatSysWin
{
public:
	CMatSysWin( long hWnd, int nWidth, int nHeight );
	virtual ~CMatSysWin();

	virtual void BeginDraw();
	virtual void EndDraw();
	virtual void OnSize( int nWidth, int nHeight );
	virtual Camera_t &Camera();

	virtual void SetBackgroundColor( const Color &cBackgroundColor )
	{
		m_cBackgroundColorRed = cBackgroundColor.r();
		m_cBackgroundColorGreen = cBackgroundColor.r();
		m_cBackgroundColorBlue = cBackgroundColor.r();
	}

	virtual Color GetBackgroundColor() const
	{
		return Color( m_cBackgroundColorRed, m_cBackgroundColorGreen, m_cBackgroundColorBlue );
	}

	virtual void SetDrawGroundPlane( bool bDrawGroundPlane )
	{
		m_bDrawGroundPlane = bDrawGroundPlane;
	}

	virtual bool GetDrawGroundPlane() const
	{
		return m_bDrawGroundPlane;
	}

	virtual void SetDrawAxis( bool bDrawGroundPlane )
	{
		m_bDrawAxis = bDrawGroundPlane;
	}

	virtual bool GetDrawAxis() const
	{
		return m_bDrawAxis;
	}

	virtual void SetAxisLength( float flAxisLength )
	{
		m_flAxisLength = flAxisLength;
	}

	virtual float GetDrawAxisLength() const
	{
		return m_flAxisLength;
	}

protected:
	// User modifiable stuff
	Camera_t m_Camera;

	unsigned char m_cBackgroundColorRed;
	unsigned char m_cBackgroundColorGreen;
	unsigned char m_cBackgroundColorBlue;
	bool m_bDrawGroundPlane;
	bool m_bDrawAxis;
	float m_flAxisLength;

	// Internal stuff
	void *m_hWnd;
	int m_nWidth;
	int m_nHeight;
	float m_flAspectRatio;

	StudioRenderConfig_t m_studioRenderConfig;
	StudioRenderConfig_t m_savedStudioRenderConfig;
	ITexture *m_pSavedCubemap;
	CUtlVector< Vector > m_ambientLightColors;

	void UpdateStudioRenderConfig();
	void RestoreStudioRenderConfig() const;
	void SetupLighting();
	void DrawGroundPlane();
	void DrawAxis();

	// static stuff
	static bool sm_bInit;
	static int sm_nMatSysWinCount;
	static IMaterial *sm_pMatHlmvFloor;
	static IMaterial *sm_pMatAxis;
	static ITexture *sm_pTexEditorCubemap;

	void StaticCTOR();
	static void StaticDTOR();
};


//----------------------------------------------------------------------------
// Statics
//----------------------------------------------------------------------------
bool CMatSysWin::sm_bInit;
int CMatSysWin::sm_nMatSysWinCount = 0;
IMaterial *CMatSysWin::sm_pMatHlmvFloor = NULL;
IMaterial *CMatSysWin::sm_pMatAxis = NULL;
ITexture *CMatSysWin::sm_pTexEditorCubemap = NULL;


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
CMatSysWin::CMatSysWin( long hWnd, int nWidth, int nHeight )
: m_hWnd( reinterpret_cast< void * >( hWnd ) )
, m_pSavedCubemap( NULL )
{
	OnSize( nWidth, nHeight );	// Sets m_nWidth, m_nHeight & m_flAspectRatio

	StaticCTOR();	// Sets sm_bInit, sm_pMatHlmvFloor & 

	g_pMaterialSystem->AddView( m_hWnd );

	m_cBackgroundColorRed = 63;
	m_cBackgroundColorGreen = 63;
	m_cBackgroundColorBlue = 63;
	m_bDrawGroundPlane = true;
	m_bDrawAxis = true;
	m_flAxisLength = 10.0f;

	// Initialize ambient light to nothing
	// TODO: Allow use to change it
	const int nCount = g_pStudioRender->GetNumAmbientLightSamples();
	m_ambientLightColors.SetCount( nCount );
	for ( int i = 0; i < nCount; i++ )
	{
		m_ambientLightColors[i][0] = 0.3f;
		m_ambientLightColors[i][1] = 0.3f;
		m_ambientLightColors[i][2] = 0.3f;
	}

}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::StaticCTOR()
{
	if ( !sm_bInit )
	{
		// Not sure what this is doing
		g_pMaterialSystem->SetMaterialProxyFactory( &g_DummyMaterialProxyFactory );
		sm_bInit = true;
	}

	if ( !sm_pMatAxis )
	{
		KeyValues *pVMTKeyValues = new KeyValues( "wireframe" );
		pVMTKeyValues->SetInt( "$model", 1 );
		pVMTKeyValues->SetInt( "$vertexcolor", 1 );
		pVMTKeyValues->SetInt( "$ignorez", 1 );
		// CreateMaterial calls AddRef already
		sm_pMatAxis = g_pMaterialSystem->CreateMaterial( "__matsyswinAxis", pVMTKeyValues );
	}
	else
	{
		sm_pMatAxis->AddRef();
	}

	if ( !sm_pMatHlmvFloor )
	{
		// FindMaterial does not call AddRef
		sm_pMatHlmvFloor = g_pMaterialSystem->FindMaterial( "hlmv/floor", TEXTURE_GROUP_OTHER, true );
	}
	sm_pMatHlmvFloor->AddRef();

	if ( !sm_pTexEditorCubemap )
	{
		// FindTexture does not call AddRef
		sm_pTexEditorCubemap = g_pMaterialSystem->FindTexture( "editor/cubemap", TEXTURE_GROUP_OTHER, true );
	}
	sm_pTexEditorCubemap->AddRef();

	g_pMaterialSystem->CacheUsedMaterials();

	if ( sm_nMatSysWinCount == 0 )
	{
		g_pMaterialSystem->AddReleaseFunc( ReleaseMaterialSystemObjects );
		g_pMaterialSystem->AddRestoreFunc( RestoreMaterialSystemObjects );
	}

	sm_nMatSysWinCount++;
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
CMatSysWin::~CMatSysWin()
{
	g_pMaterialSystem->RemoveView( m_hWnd );

	StaticDTOR();
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::StaticDTOR()
{
	sm_pMatHlmvFloor->DecrementReferenceCount();
	sm_pTexEditorCubemap->DecrementReferenceCount();
	sm_pMatAxis->DecrementReferenceCount();

	sm_nMatSysWinCount--;
	Assert( sm_nMatSysWinCount >= 0 );

	if ( sm_nMatSysWinCount == 0 )
	{
		g_pMaterialSystem->RemoveReleaseFunc( ReleaseMaterialSystemObjects );
		g_pMaterialSystem->RemoveRestoreFunc( RestoreMaterialSystemObjects );
	}
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::BeginDraw()
{
	UpdateStudioRenderConfig();

	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	pRenderContext->SetIntRenderingParameter( INT_RENDERPARM_WRITE_DEPTH_TO_DESTALPHA, 0 );
	pRenderContext->SetFlashlightMode( false );

	m_pSavedCubemap = pRenderContext->GetLocalCubemap();
	pRenderContext->BindLocalCubemap( sm_pTexEditorCubemap );

	g_pMaterialSystem->SetView( m_hWnd );
	g_pMaterialSystem->BeginFrame( 0 );
	g_pStudioRender->BeginFrame();

	pRenderContext->Viewport( 0, 0, m_nWidth, m_nHeight );

	pRenderContext->ClearColor3ub( m_cBackgroundColorRed, m_cBackgroundColorGreen, m_cBackgroundColorBlue );
	pRenderContext->ClearBuffers( true, true );

	matrix3x4_t mViewMatrix;
	VMatrix mProjectionMatrix;

	ComputeViewMatrix( &mViewMatrix, m_Camera );
	ComputeProjectionMatrix( &mProjectionMatrix, m_Camera.m_flZNear, m_Camera.m_flZFar, m_Camera.m_flFOVX, m_flAspectRatio );

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadMatrix( mViewMatrix );

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadMatrix( mProjectionMatrix );

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	SetupLighting();

	if ( m_bDrawGroundPlane )
	{
		DrawGroundPlane();
	}

	if ( m_bDrawAxis )
	{
		DrawAxis();
	}
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::EndDraw()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );

	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();

	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();

	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();

	g_pStudioRender->EndFrame();
    g_pMaterialSystem->SwapBuffers();
	g_pMaterialSystem->EndFrame();

	pRenderContext->BindLocalCubemap( m_pSavedCubemap );

	RestoreStudioRenderConfig();
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::OnSize( int nWidth, int nHeight )
{
	m_nWidth = nWidth;
	m_nHeight = nHeight;
	m_flAspectRatio = static_cast< float >( m_nWidth ) / static_cast< float >( m_nHeight );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
Camera_t &CMatSysWin::Camera()
{
	return m_Camera;
}


//----------------------------------------------------------------------------
// This is a hack for now... lights should be configurable by the user
// This just sets up a headlight on the camera and no ambient light
//----------------------------------------------------------------------------
void CMatSysWin::SetupLighting()
{
	LightDesc_t light[2];

	light[0].m_Type = MATERIAL_LIGHT_DIRECTIONAL;
	light[0].m_Attenuation0 = 1.0f;
	light[0].m_Attenuation1 = 0.0;
	light[0].m_Attenuation2 = 0.0;
	light[0].m_Color = Vector( 0.8, 0.8f, 0.8f );
	light[0].m_Direction = Vector( -1.0f, 0.0f, 0.0f );
//	light[0].m_Range = 2000;
	light[0].m_Range = 0;	// Infinite

	matrix3x4a_t mat;
	AngleMatrix( m_Camera.m_angles, mat );
	light[0].m_Direction = Vector( mat.m_flMatVal[0][0], mat.m_flMatVal[1][0], mat.m_flMatVal[2][0] );

	g_pStudioRender->SetLocalLights( 1, light );

	g_pStudioRender->SetAmbientLightColors( m_ambientLightColors.Base() );
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::UpdateStudioRenderConfig()
{
	g_pStudioRender->GetCurrentConfig( m_savedStudioRenderConfig );

	memset( &m_studioRenderConfig, 0, sizeof( m_studioRenderConfig ) );

	m_studioRenderConfig.bEyeMove = !!r_eyemove.GetInt();
	m_studioRenderConfig.fEyeShiftX = r_eyeshift_x.GetFloat();
	m_studioRenderConfig.fEyeShiftY = r_eyeshift_y.GetFloat();
	m_studioRenderConfig.fEyeShiftZ = r_eyeshift_z.GetFloat();
	m_studioRenderConfig.fEyeSize = r_eyesize.GetFloat();	
	if( mat_softwareskin.GetInt() )
	{
		m_studioRenderConfig.bSoftwareSkin = true;
	}
	else
	{
		m_studioRenderConfig.bSoftwareSkin = false;
	}
	m_studioRenderConfig.bNoHardware = !!r_nohw.GetInt();
	m_studioRenderConfig.bNoSoftware = !!r_nosw.GetInt();
	m_studioRenderConfig.bTeeth = !!r_teeth.GetInt();
	m_studioRenderConfig.drawEntities = r_drawentities.GetInt();
	m_studioRenderConfig.bFlex = !!r_flex.GetInt();
	m_studioRenderConfig.bEyes = !!r_eyes.GetInt();
	m_studioRenderConfig.bWireframe = false;
	m_studioRenderConfig.bDrawNormals = mat_normals.GetBool();
	m_studioRenderConfig.skin = r_skin.GetInt();
	m_studioRenderConfig.maxDecalsPerModel = r_maxmodeldecal.GetInt();
	m_studioRenderConfig.bWireframeDecals = r_modelwireframedecal.GetInt() != 0;
	
	m_studioRenderConfig.fullbright = false;
	m_studioRenderConfig.bSoftwareLighting = false;

	m_studioRenderConfig.bShowEnvCubemapOnly = r_showenvcubemap.GetBool();
	m_studioRenderConfig.fEyeGlintPixelWidthLODThreshold = r_eyeglintlodpixels.GetFloat();

	g_pStudioRender->UpdateConfig( m_studioRenderConfig );
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void CMatSysWin::RestoreStudioRenderConfig() const
{
	g_pStudioRender->UpdateConfig( m_savedStudioRenderConfig );
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CMatSysWin::DrawGroundPlane()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->Bind( sm_pMatHlmvFloor );

	static Vector tMap( 0, 0, 0 );
	static Vector dxMap( 1, 0, 0 );
	static Vector dyMap( 0, 1, 0 );

	Vector deltaPos( 0.0f, 0.0f, 0.0f );
	QAngle deltaAngles( 0.0f, 0.0f, 0.0f );

//	g_pStudioModel->GetMovement( g_pStudioModel->m_prevGroundCycles, deltaPos, deltaAngles );

	IMesh* pMesh = pRenderContext->GetDynamicMesh();
	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );

	float scale = 10.0;
	float dist=-100.0f;

	float dpdd = scale / dist;

	tMap.x = tMap.x + dxMap.x * deltaPos.x * dpdd + dxMap.y * deltaPos.y * dpdd;	
	tMap.y = tMap.y + dyMap.x * deltaPos.x * dpdd + dyMap.y * deltaPos.y * dpdd;

	while (tMap.x < 0.0) tMap.x +=  1.0;
	while (tMap.x > 1.0) tMap.x += -1.0;
	while (tMap.y < 0.0) tMap.y +=  1.0;
	while (tMap.y > 1.0) tMap.y += -1.0;

	VectorYawRotate( dxMap, -deltaAngles.y, dxMap );
	VectorYawRotate( dyMap, -deltaAngles.y, dyMap );

	// ARRGHHH, this is right but I don't know what I've done
	meshBuilder.Position3f( -dist, dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (-dxMap.x - dyMap.x) * scale, tMap.y + (dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( dist, dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (dxMap.x - dyMap.x) * scale, tMap.y + (-dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( dist, -dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (dxMap.x + dyMap.x) * scale, tMap.y + (-dxMap.y - dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( -dist, -dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x - (dxMap.x - dyMap.x) * scale, tMap.y - (-dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 255 );
	meshBuilder.AdvanceVertex();

	// draw underside
	meshBuilder.Position3f( -dist, dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (-dxMap.x - dyMap.x) * scale, tMap.y + (dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 128 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( -dist, -dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x - (dxMap.x - dyMap.x) * scale, tMap.y - (-dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 128 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( dist, -dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (dxMap.x + dyMap.x) * scale, tMap.y + (-dxMap.y - dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 128 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( dist, dist, 0 );
	meshBuilder.TexCoord2f( 0, tMap.x + (dxMap.x - dyMap.x) * scale, tMap.y + (-dxMap.y + dyMap.y) * scale );
	meshBuilder.Color4ub( 128, 128, 128, 128 );
	meshBuilder.AdvanceVertex();

	meshBuilder.End();
	pMesh->Draw();
}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void CMatSysWin::DrawAxis()
{
	CMatRenderContextPtr pRenderContext( g_pMaterialSystem );
	pRenderContext->Bind( sm_pMatAxis );

	IMesh *pMesh = pRenderContext->GetDynamicMesh();

	CMeshBuilder meshBuilder;
	meshBuilder.Begin( pMesh, MATERIAL_LINES, 3 );

	meshBuilder.Position3f( 0.0f, 0.0f, 0.0f );
	meshBuilder.Color4ub( 255, 0, 0, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( m_flAxisLength, 0.0f, 0.0f );
	meshBuilder.Color4ub( 255, 0, 0, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 0.0f, 0.0f, 0.0f );
	meshBuilder.Color4ub( 0, 255, 0, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 0.0f, m_flAxisLength, 0.0f );
	meshBuilder.Color4ub( 0, 255, 0, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 0.0f, 0.0f, 0.0f );
	meshBuilder.Color4ub( 0, 0, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.Position3f( 0.0f, 0.0f, m_flAxisLength );
	meshBuilder.Color4ub( 0, 0, 255, 255 );
	meshBuilder.AdvanceVertex();

	meshBuilder.End();
	pMesh->Draw();
}


//=============================================================================
// IMatSysWin
//=============================================================================
//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
IMatSysWin *IMatSysWin::Create( long hWnd, int nWidth, int nHeight )
{
	return new CMatSysWin( hWnd, nWidth, nHeight );
}


//----------------------------------------------------------------------------
//
//----------------------------------------------------------------------------
void IMatSysWin::Destroy( IMatSysWin *pIMatSysWin )
{
	if ( pIMatSysWin )
	{
		delete pIMatSysWin;
	}
}

