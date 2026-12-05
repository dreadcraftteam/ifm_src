//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef DMECOMICLAYER_H
#define DMECOMICLAYER_H

#ifdef _WIN32
#pragma once
#endif

#include "datamodel/dmelement.h"
#include "datamodel/dmattributevar.h"
#include "dmecomicmetaobject.h"

class CDmeComicPage;
class CCairoContext;

class CDmeComicLayer : public CDmeComicMetaObject
{
	DEFINE_ELEMENT( CDmeComicLayer, CDmeComicMetaObject );

public:

	virtual bool IsAComicLayer();
	
	virtual CDmeComicPage *GetPage();
	virtual CDmeComicLayer *GetLayer();

	virtual CDmaElementArray< CDmeComicMetaObject > &GetObjects();
	virtual void AddObject( CDmeComicMetaObject *object, int nInsertBeforeLayer = -1 );
	virtual bool RemoveObject( CDmeComicMetaObject *object); 
	virtual int FindObject( CDmeComicMetaObject *pObject );

	void PaintToCairoContext( CCairoContext *context, float scaleFactor = 1.0, bool drawToScreen = true, bool isDragging = false );

protected:

private:
	CDmaElementArray< CDmeComicMetaObject > m_Objects;

};


#endif // DMECOMICLAYER_H