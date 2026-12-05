//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "ifmrenderable.h"
#include "toolutils/enginetools_int.h"
#include "engine/iclientleafsystem.h"
#include "toolframework/itoolentity.h"

//-----------------------------------------------------------------------------
// EHandles
//-----------------------------------------------------------------------------
void CIFMRenderable::SetRefEHandle( const CBaseHandle &handle )	
{ 
	m_RefEHandle = handle; 
}

const CBaseHandle& CIFMRenderable::GetRefEHandle() const		
{ 
	return m_RefEHandle; 
}

//-----------------------------------------------------------------------------
// Color modulation
//-----------------------------------------------------------------------------
void CIFMRenderable::GetColorModulation( float* color )
{
	Assert(color);
	color[0] = color[1] = color[2] = 1.0f;
}


//-----------------------------------------------------------------------------
// Attachments
//-----------------------------------------------------------------------------
bool CIFMRenderable::GetAttachment( int number, Vector &origin, QAngle &angles )
{
	origin = GetRenderOrigin();
	angles = GetRenderAngles();
	return true;
}

bool CIFMRenderable::GetAttachment( int number, matrix3x4_t &matrix )
{
	MatrixCopy( RenderableToWorldTransform(), matrix );
	return true;
}

	
//-----------------------------------------------------------------------------
// Other methods
//-----------------------------------------------------------------------------
void CIFMRenderable::GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType )
{
	GetRenderBounds( mins, maxs );
}

ClientShadowHandle_t CIFMRenderable::GetShadowHandle() const
{
	return CLIENTSHADOW_INVALID_HANDLE;
}

ClientRenderHandle_t& CIFMRenderable::RenderHandle()
{
	return m_hRenderHandle;
}

void CIFMRenderable::GetRenderBoundsWorldspace( Vector& absMins, Vector& absMaxs )
{
	Vector mins, maxs;
	GetRenderBounds( mins, maxs );

	// FIXME: Should I just use a sphere here?
	// Another option is to pass the OBB down the tree; makes for a better fit
	// Generate a world-aligned AABB
	const QAngle& angles = GetRenderAngles();
	const Vector& origin = GetRenderOrigin();
	if ( angles == vec3_angle )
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

const matrix3x4_t &CIFMRenderable::RenderableToWorldTransform()
{
	static matrix3x4_t mat;
	AngleMatrix( GetRenderAngles(), GetRenderOrigin(), mat );
	return mat;
}

bool CIFMRenderable::IsVisible() const
{
	return m_bVisible;
}

void CIFMRenderable::SetVisible( bool bVisible /*= true*/ )
{
	bool changed = m_bVisible != bVisible;
	m_bVisible = bVisible;

	if ( changed )
	{
		if ( bVisible )
		{
			RenderableTranslucencyType_t nType = modelinfoclient->ComputeTranslucencyType( GetModel(), GetSkin(), GetBody() );
			clienttools->AddClientRenderable( this, false, nType );
		}
		else
		{
			clienttools->RemoveClientRenderable( this );
		}
	}

}