//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "cbase.h"
#include "sfm_utils.h"
#include "movieobjects/dmetransform.h"
#include "movieobjects/dmegamemodel.h"

CDmeTransform *GetParentTransform( CDmeTransform *pTransform )
{
	CUtlVector< CDmeDag* > dags( 0, 4 );
	FindAncestorsReferencingElement( pTransform, dags );
	int nDags = dags.Count();
	for ( int i = nDags - 1; i >= 0; --i )
	{
		if ( dags[ i ]->IsA< CDmeGameModel >() )
		{
			dags.FastRemove( i );
		}
	}
	Assert( dags.Count() == 1 ); // we *really* don't expect to see transforms shared between dags
	if ( dags.Count() < 1 )
		return NULL;

	CDmeDag *pDag = dags[ 0 ];
	dags.RemoveAll();

	FindAncestorsReferencingElement( pDag, dags );
	Assert( dags.Count() == 1 ); // we're not supporting multiply referenced dags in skeletons
	if ( dags.Count() < 1 )
		return NULL; // even the root dag has the gamemodel as its parent

	CDmeDag *pParentDag = dags[ 0 ];
	return pParentDag->GetTransform();
}
