//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef IFMRENDERABLE_H
#define IFMRENDERABLE_H
#ifdef _WIN32
#pragma once
#endif

#include "iclientunknown.h"
#include "iclientrenderable.h"
#include "basehandle.h"
#include "engine/ivmodelinfo.h"

class CIFMRenderable : public IClientRenderable, public IClientUnknown
{
	typedef IClientRenderable BaseClass;

public:
	CIFMRenderable() : 
		m_hRenderHandle( INVALID_CLIENT_RENDER_HANDLE ), 
		m_bVisible( false )
	{
	}

	~CIFMRenderable()
	{
		SetVisible( false );
	}

	virtual void SetRefEHandle( const CBaseHandle &handle );
	virtual const CBaseHandle& GetRefEHandle() const;
	virtual IClientUnknown*		GetIClientUnknown()		{ return this; }
	virtual ICollideable*		GetCollideable()		{ return 0; }
	virtual IClientRenderable*	GetClientRenderable()	{ return this; }
	virtual IClientNetworkable*	GetClientNetworkable()	{ return 0; }
	virtual IClientEntity*		GetIClientEntity()		{ return 0; }
	virtual C_BaseEntity*		GetBaseEntity()			{ return 0; }
	virtual IClientThinkable*	GetClientThinkable()	{ return 0; }
	virtual IClientModelRenderable*	GetClientModelRenderable()	{ return 0; }
	virtual IClientAlphaProperty*	GetClientAlphaProperty()	{ return 0; }
//	virtual const Vector &		GetRenderOrigin()	{ return vec3_origin; }
//	virtual const QAngle &		GetRenderAngles() { return vec3_angle; }
	virtual bool				ShouldDraw()		{ return false; }
	virtual RenderableTranslucencyType_t ComputeTranslucencyType( void )	{ return RENDERABLE_IS_OPAQUE; } 
	virtual int                 GetRenderFlags( void ) { return 0; }
	virtual ClientShadowHandle_t	GetShadowHandle() const;
	virtual ClientRenderHandle_t&	RenderHandle();
	virtual int					GetBody()				{ return 0; }
	virtual int					GetSkin()				{ return 0; }
	virtual const model_t*		GetModel( ) const		{ return NULL; }
//	virtual int					DrawModel( int flags, const RenderableInstance_t &instance );
	virtual bool				LODTest()				{ return true; }
	virtual bool				SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime ) { return true; }
	virtual void				SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights )	{}
	virtual bool				UsesFlexDelayedWeights() { return false; }
	virtual void				DoAnimationEvents() {}
	virtual IPVSNotify*			GetPVSNotifyInterface() { return NULL; }
	virtual void				GetRenderBoundsWorldspace( Vector& absMins, Vector& absMaxs );
	virtual void				GetColorModulation( float* color );
//	virtual void				GetRenderBounds( Vector& mins, Vector& maxs );
	virtual bool				ShouldReceiveProjectedTextures( int flags ) { return false; }
	virtual bool				GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const { return false; }
	virtual bool				GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const	{ return false; }
	virtual void				GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	virtual bool				IsShadowDirty( ) { return false; }
	virtual void				MarkShadowDirty( bool bDirty )  {}
	virtual IClientRenderable *GetShadowParent() { return NULL; }
	virtual IClientRenderable *FirstShadowChild(){ return NULL; }
	virtual IClientRenderable *NextShadowPeer()  { return NULL; }
	virtual ShadowType_t ShadowCastType()		 { return SHADOWS_NONE; }
	virtual void CreateModelInstance()			 {}
	virtual ModelInstanceHandle_t GetModelInstance() { return MODEL_INSTANCE_INVALID; }
	virtual const matrix3x4_t &RenderableToWorldTransform();
	virtual int LookupAttachment( const char *pAttachmentName ) { return -1; }
	virtual	bool GetAttachment( int number, Vector &origin, QAngle &angles );
	virtual bool GetAttachment( int number, matrix3x4_t &matrix );
	virtual float *GetRenderClipPlane() { return NULL; }
	virtual void	OnThreadedDrawSetup() {}
	virtual void RecordToolMessage() {}
	virtual bool ShouldDrawForSplitScreenUser( int nSlot ) { return true; } 
	virtual bool IgnoresZBuffer( void ) const { return false; }

	// Add/remove to engine from drawing
	bool IsVisible() const;
	void SetVisible( bool bVisible = true );

protected:
	Vector m_vecRenderOrigin;
	QAngle m_angRenderAngles;

private:

	bool m_bVisible;

	// Reference ehandle. Used to generate ehandles off this entity.
	CBaseHandle m_RefEHandle;	
	ClientRenderHandle_t m_hRenderHandle;
};

#endif // IFMRENDERABLE_H
