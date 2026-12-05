//====== Copyright (c) 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef CDMEPUPPET_H
#define CDMEPUPPET_H
#ifdef _WIN32
#pragma once
#endif

#include "engine/ishadowmgr.h"
#include "iclientunknown.h"
#include "iclientrenderable.h"
#include "engine/ivmodelrender.h"
#include "bone_setup.h"
#include "bone_accessor.h"
#include "datamodel/dmehandle.h"
#include "materialsystem/materialsystemutil.h"
#include "engine/ivmodelinfo.h"

struct studiohdr_t;
class CMovieDoc;
class CDmeDag;
class CDmeCamera;
class CStudioHdr;
class CDmePuppetCollide;
class CJiggleBones;
struct IFMTraceResult_t;

namespace vgui
{
	class Panel;
}

class CDmePuppet : public IClientUnknown, public IClientRenderable 
{
public:
	CDmePuppet( CDmeDag *pModel, CDmeCamera *pFirstPersonCamera = NULL, bool bRenderWithFirstPersonCamera = false, bool bPortalDuplicatedWorldModel = false );
	virtual ~CDmePuppet();

// IClientUnknown implementation.
public:
	virtual void SetRefEHandle( const CBaseHandle &handle );
	virtual const CBaseHandle& GetRefEHandle() const;

	virtual IClientUnknown*		GetIClientUnknown()		{ return this; }
	virtual ICollideable*		GetCollideable();
	virtual IClientRenderable*	GetClientRenderable()	{ return this; }
	virtual IClientNetworkable*	GetClientNetworkable()	{ return 0; }
	virtual IClientEntity*		GetIClientEntity()		{ return 0; }
	virtual C_BaseEntity*		GetBaseEntity()			{ return 0; }
	virtual IClientThinkable*	GetClientThinkable()	{ return 0; }
	virtual IClientModelRenderable*	GetClientModelRenderable()	{ return 0; }
	virtual IClientAlphaProperty*	GetClientAlphaProperty()	{ return 0; }

	virtual const Vector &			GetRenderOrigin();
	virtual const QAngle &			GetRenderAngles();
	virtual bool					ShouldDraw();
	virtual bool					ShouldRenderInFastReflections() { return true; }
	virtual uint8					OverrideAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	virtual uint8					OverrideShadowAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	virtual RenderableTranslucencyType_t ComputeTranslucencyType();
	virtual void					OnThreadedDrawSetup() {}
	virtual int                     GetRenderFlags( void );
	virtual ClientShadowHandle_t	GetShadowHandle() const;
	virtual ClientRenderHandle_t&	RenderHandle();

	// Get the body parameter
	virtual int						GetSkin() { return m_skin; }
	virtual int						GetBody() { return m_body; }

	virtual const model_t*			GetModel( ) const;
	virtual int						DrawModel( int flags, const RenderableInstance_t &instance );

	virtual bool					LODTest()				{ return true; }
	virtual bool					EvaluateBones( int nMaxBones, int boneMask, DmeTime_t globalTime = DMETIME_INVALID );
	virtual bool					SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	virtual void					SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	virtual bool					UsesFlexDelayedWeights() { return true; }
	virtual void					DoAnimationEvents() {}
	virtual IPVSNotify*				GetPVSNotifyInterface() { return NULL; }
	virtual void					GetRenderBoundsWorldspace( Vector& absMins, Vector& absMaxs ) { DefaultRenderBoundsWorldspace( this, absMins, absMaxs ); }
	virtual void	GetColorModulation( float* color );
	virtual void	GetRenderBounds( Vector& mins, Vector& maxs );
	virtual bool	ShouldReceiveProjectedTextures( int flags ); 
	virtual bool	GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const { return false; }
	virtual bool	GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const	{ return false; }
	virtual void	GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	virtual bool	IsShadowDirty( );
	virtual void	MarkShadowDirty( bool bDirty );
	virtual IClientRenderable *GetShadowParent();
	virtual IClientRenderable *FirstShadowChild();
	virtual IClientRenderable *NextShadowPeer();
	virtual ShadowType_t ShadowCastType();
	virtual void CreateModelInstance();
	virtual ModelInstanceHandle_t GetModelInstance();
	virtual const matrix3x4_t &RenderableToWorldTransform();
	virtual int LookupAttachment( const char *pAttachmentName );
	virtual	bool GetAttachment( int number, Vector &origin, QAngle &angles );
	virtual bool GetAttachment( int number, matrix3x4_t &matrix );
	virtual float *GetRenderClipPlane();
	virtual void RecordToolMessage() {}
	virtual bool ShouldDrawForSplitScreenUser( int nSlot ) { return true; }

	
	virtual bool IgnoresZBuffer( void ) const { return false; }

// CDmePuppet stuff
public:

	int		DrawWireFrame( struct DrawModelInfo_t& info, matrix3x4_t *pBoneToWorld, const Vector &modelOrigin, const Vector &color );
	void	DrawWireFrameVGui( vgui::Panel *parent );

	void	UpdateModel();
	void	UpdateRenderOriginAngles();
	void	UpdateWorldOriginAngles();
	void	UpdateGameModelState();
	void	BuildTransformations( Vector *pos, Quaternion *q, const matrix3x4_t &cameraTransform, int boneMask, CBoneBitList &boneComputed, DmeTime_t globalTime = DMETIME_INVALID );

	void	AttachToEngine( bool bAttach );

	const char	*GetModelName() const { return m_pModelName; }
	CStudioHdr *GetModelPtr() const;
	void OnNewModel( model_t *pModel );

	CDmeDag		*GetDmeModel() {  return m_hDmeModel; }

	int			GetSequence() const;

	class CBoneCache				*GetBoneCache();
	// Call this if SetupBones() has already been called this frame but you need to move the
	// entity and rerender.
	void							InvalidateBoneCache();
	bool							IsBoneCacheValid() const;	// Returns true if the bone cache is considered good for this frame.
	void							GetCachedBoneMatrix( int boneIndex, matrix3x4_t &out );


	// Wrappers for CBoneAccessor.
	const matrix3x4_t&				GetBone( int iBone ) const;
	matrix3x4_t&					GetBoneForWrite( int iBone );

	void							SetVisible( bool bVisible );
	void							MarkDirty();
	CDmeCamera						*GetFirstPersonCamera();

	void	SetBeingManipulated( bool bState );
	bool	IsBeingManipulated() const;

	bool Trace( const Vector &start, const Vector &end, struct IFMTraceResult_t &result );
	char const *GetBoneName( int nBoneIndex ) const;

	void GetDefaultViewTargetPosition( Vector &position );

	void ResetJiggleBoneState();

protected:

	// Jiggle bone data 
	struct JiggleBoneData_t 
	{
		int			m_BoneIndex;
		DmeTime_t	m_UpdateTime;	
		matrix3x4_t	m_LocalMatrix;
	};

	bool ShouldDrawShadow();

	// Debugging..
	void DrawJoints();

	// Creates the shadow (if it doesn't already exist) based on shadow cast type
	void CreateShadow();

	// Removes the shadow
	void DestroyShadow();

	void UpdateMaterialVars( const CUtlVector< DmElementHandle_t > &materials, CUtlVector< DmElementHandle_t > *pOldMaterials = NULL );

	void LockStudioHdr();
	void UnlockStudioHdr();

	void ComputeWorldBounds( Vector &mins, Vector &maxs );
	bool ComputeBoundsFromHitBoxes( Vector *pMins, Vector *pMaxs );
	void GetIllumToWorldMatrix( matrix3x4_t &illumToWorldMatrix );

	void TransformAABBFromRefPoseToWorld( Vector &mins, Vector &maxs );
	void GetWorldToRenderMatrix( matrix3x4_t &matrix );
	void GetRenderToWorldMatrix( matrix3x4_t &matrix );
	void TransformFromWorldToRenderSpace( Vector &org );
	void TransformFromRenderToWorldSpace( Vector &org );

	float					GetFlexController( LocalFlexController_t iFlex );
	float					GetFlexController( char const *pszName );
	LocalFlexController_t	LookupFlexController( const char *szName );

	void					SetupViewTarget( const matrix3x4_t *pBoneToWorld );
	bool					GetAttachment( int i, const matrix3x4_t *pBoneToWorld, matrix3x4_t &matrix );
	bool					GetAttachment( int i, const matrix3x4_t *pBoneToWorld, Vector &origin, QAngle &angles );

	void					InitFlexLookups();
	void					InitFlex( LocalFlexController_t& flex, char const *name );

	void					SetupCachedMateralState();

	void					DrawEffect( const Color &color, float flScale, const char *pMaterialName, const Vector &vecAttachmentPos );

	void					DrawPortalGunEffects(); // HACK to get portal gun's effects to all draw

	JiggleBoneData_t		*FindOrAddJiggleBoneEntry( int boneIndex );

	// Is bone cache valid
	// bone transformation matrix
	CBaseHandle				m_RefEHandle;	// Reference ehandle. Used to generate ehandles off this entity.
	unsigned long			m_iMostRecentModelBoneCounter;
	int						m_iPrevBoneMask;
	int						m_iAccumulatedBoneMask;

	CBoneAccessor			*m_pBoneAccessor;

	float					*m_flFlexDelayedWeight;

	ClientRenderHandle_t	m_hRenderHandle;
	int						m_visHandle;

	CDmeHandle< CDmeCamera >m_pFirstPersonCamera;
	CDmeHandle< CDmeDag >	m_hDmeModel;

	const char				*m_pModelName;
	model_t					*m_pModel;
	Vector					m_vecRenderOrigin; // origin passed to game - typically includes root bone
	QAngle					m_angRenderAngles; // angles passed to game - typically includes root bone
	Vector					m_vecWorldOrigin; // internal origin - includes transform, but no bones
	QAngle					m_angWorldAngles; // internal angles - includes transform, but no bones
	ModelInstanceHandle_t	m_ModelInstance;
	int						m_nSequence;
	mutable CStudioHdr		*m_pStudioHdr;
	CDmePuppetCollide		*m_pCollide;

	int						m_skin;
	int						m_body;

	bool					m_bDirtyShadow : 1;
	bool					m_bDrawnShadowLastTime : 1;
	bool					m_bIsVisible : 1;
	bool					m_bIsViewModel : 1;
	bool					m_bRenderWithFirstPersonCamera : 1;
	bool					m_bBeingManipulated : 1; // If being manipulated in animation set, then we'll force bbox computations on
	bool					m_bPortalDuplicatedWorldModel : 1;

	// Shadow data
	ClientShadowHandle_t			m_ShadowHandle;


	CUtlVector< matrix3x4a_t, CUtlMemoryAligned< matrix3x4a_t, 16 > > m_CachedBoneData; // never access this directly. Use m_BoneAccessor.
	
	CUtlVector< DmElementHandle_t > m_cachedMaterialState;

	CUtlVector< float >		m_FlexWeights;

	LocalFlexController_t	m_FlexControllerEyesUpDown;
	LocalFlexController_t	m_FlexControllerEyesRightLeft;

	CMaterialReference			m_WireFrame;

	static GetTriangles_Output_t		s_Triangles;


	CJiggleBones *m_pJiggleBones;
	CUtlVector< JiggleBoneData_t > m_JiggleBoneData;
};


//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Determine the color modulation amount
//-----------------------------------------------------------------------------
inline void	CDmePuppet::GetColorModulation( float* color )
{
	Assert(color);
	color[0] = color[1] = color[2] = 1.0f;
}


//-----------------------------------------------------------------------------
// Should this object be able to have shadows cast onto it?
//-----------------------------------------------------------------------------
inline bool CDmePuppet::ShouldReceiveProjectedTextures( int flags ) 
{
	return ( flags & SHADOW_FLAGS_FLASHLIGHT ) != 0;
}

inline void CDmePuppet::GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType )
{
	GetRenderBounds( mins, maxs );
}

inline ClientShadowHandle_t CDmePuppet::GetShadowHandle() const
{
	return m_ShadowHandle;
}

inline ClientRenderHandle_t& CDmePuppet::RenderHandle()
{
	return m_hRenderHandle;
}

inline bool CDmePuppet::IsShadowDirty( )
{
	return m_bDirtyShadow;
}

inline void CDmePuppet::MarkShadowDirty( bool bDirty )
{
	m_bDirtyShadow = bDirty;
}

inline IClientRenderable *CDmePuppet::GetShadowParent()
{
	return NULL;
}

inline IClientRenderable *CDmePuppet::FirstShadowChild()
{
	return NULL;
}

inline IClientRenderable *CDmePuppet::NextShadowPeer()
{
	return NULL;
}


#endif // CDMEPUPPET_H
