//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "avimaterials.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/materialsystemutil.h"
#include "toolutils/enginetools_int.h"
#include "bitmap/imageformat.h"
#include "vtf/vtf.h"
#include "tier1/keyvalues.h"
#include "tier1/utllinkedlist.h"
#include "moviemaker.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vfw.h>


//-----------------------------------------------------------------------------
// Contains a single AVI material
//-----------------------------------------------------------------------------
class CAVIMaterial : public ITextureRegenerator
{
public:
	// Initializes, shuts down the material
	bool Init( const char *pMaterialName, const char *pFileName, const char *pPathID );
	void Shutdown();

	// Inherited from ITextureRegenerator
	virtual void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect );
	virtual void Release();

private:
	// Initializes, shuts down the procedural texture
	void CreateProceduralTexture( const char *pTextureName );
	void DestroyProceduralTexture();

	// Initializes, shuts down the procedural material
	void CreateProceduralMaterial( const char *pMaterialName );
	void DestroyProceduralMaterial();

	CMaterialReference m_Material;
	CTextureReference m_Texture;
	IAVIFile *m_pAVIFile;
};


//-----------------------------------------------------------------------------
// Initializes the material
//-----------------------------------------------------------------------------
bool CAVIMaterial::Init( const char *pMaterialName, const char *pFileName, const char *pPathID )
{
	// Determine the full path name of the AVI
	char pAVIFileName[ 512 ];
	char pFullAVIFileName[ 512 ];
	Q_snprintf( pAVIFileName, sizeof( pAVIFileName ), "%s", pFileName );
	Q_SetExtension( pAVIFileName, ".avi", sizeof( pAVIFileName ) );
	g_pFileSystem->RelativePathToFullPath( pAVIFileName, pPathID, pFullAVIFileName, sizeof( pFullAVIFileName ) );

	HRESULT hr = AVIFileOpen( &m_pAVIFile, pFullAVIFileName, OF_READ, NULL );
	if ( hr != AVIERR_OK ) 
		return false;

	CreateProceduralTexture( pMaterialName );
	CreateProceduralMaterial( pMaterialName );

	return true;
}

void CAVIMaterial::Shutdown()
{
	if ( m_pAVIFile )
	{
		AVIFileRelease( m_pAVIFile );
		m_pAVIFile = NULL;
	}
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the procedural texture
//-----------------------------------------------------------------------------
void CAVIMaterial::CreateProceduralTexture( const char *pTextureName )
{
	AVIFILEINFO info;
	AVIFileInfo( m_pAVIFile, &info, sizeof(info) );
	m_Texture.InitProceduralTexture( pTextureName, "avi", info.dwWidth, info.dwHeight, 
		IMAGE_FORMAT_RGB888, TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOCOMPRESS | TEXTUREFLAGS_PROCEDURAL );
}

void CAVIMaterial::DestroyProceduralTexture()
{
	m_Texture.Shutdown();
}


//-----------------------------------------------------------------------------
// Initializes, shuts down the procedural material
//-----------------------------------------------------------------------------
void CAVIMaterial::CreateProceduralMaterial( const char *pMaterialName )
{
	KeyValues *pVMTKeyValues = new KeyValues( "UnlitGeneric" );
	pVMTKeyValues->SetString( "$basetexture", m_Texture->GetName() );
	m_Material.Init( materials->CreateMaterial( pMaterialName, pVMTKeyValues ) );
	pVMTKeyValues->deleteThis();
}

void CAVIMaterial::DestroyProceduralMaterial()
{
	m_Material.Shutdown();
}


//-----------------------------------------------------------------------------
// Manager to create/destroy avi materials
//-----------------------------------------------------------------------------
class CAVIMaterialManager : public IAVIMaterialManager 
{
public:
	// Inherited from IAVIMaterialManager
	virtual AVIMaterial_t CreateAVIMaterial( const char *pFileName, const char *pPathID );
	virtual void DestroyAVIMaterial( AVIMaterial_t hMaterial );
	virtual void SetTime( AVIMaterial_t hMaterial, float flTime );
	virtual IMaterial* GetMaterial( AVIMaterial_t hMaterial );

private:
	CUtlLinkedList< CAVIMaterial, AVIMaterial_t > m_AVIMaterials;
};


//-----------------------------------------------------------------------------
// Singleton
//-----------------------------------------------------------------------------
static CAVIMaterialManager s_AVIMaterialManager;
extern IAVIMaterialManager *g_pAVIMateralManager = &s_AVIMaterialManager;


//-----------------------------------------------------------------------------
// Create/destroy an AVI material
//-----------------------------------------------------------------------------
AVIMaterial_t CAVIMaterialManager::CreateAVIMaterial( const char *pFileName, const char *pPathID )
{
	return AVIMATERIAL_INVALID;
}

void CAVIMaterialManager::DestroyAVIMaterial( AVIMaterial_t hMaterial )
{
}


//-----------------------------------------------------------------------------
// Sets the time for an AVI material
//-----------------------------------------------------------------------------
void CAVIMaterialManager::SetTime( AVIMaterial_t hMaterial, float flTime )
{
}


//-----------------------------------------------------------------------------
// Gets the IMaterial associated with an AVI material
//-----------------------------------------------------------------------------
IMaterial* CAVIMaterialManager::GetMaterial( AVIMaterial_t hMaterial )
{
	return NULL;
}


