//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================

#ifndef INFOPAGE_H
#define INFOPAGE_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"
#include "datamodel/dmehandle.h"
#include "tier1/utlrbtree.h"

class CDmeClip;
class CMovieDoc;
namespace vgui
{
	class TextImage;
	class IScheme;
	class ComboBox;
	class ListPanel;
	class RichText;
	class Splitter;
};

class CInfoTreeView;
class CInfoPageLeftPane;
class CInfoPageRightPane;
class CInfoPage;
struct InstanceEntry_t;

class CElementTypeCounts
{
public:
	CElementTypeCounts();
	~CElementTypeCounts();

	CUtlSymbolLarge	m_TypeID;
	int			m_nCount;
	CUtlVector< DmElementHandle_t > m_Instances;
	vgui::TextImage		*m_pDesc;

	void UpdateText();
		
	static bool Less( CElementTypeCounts *const &lhs, CElementTypeCounts *const &rhs );
};

class CInfoPageLeftPane : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CInfoPageLeftPane, vgui::EditablePanel );
public:
	CInfoPageLeftPane( CInfoPage *info, vgui::Panel *parent, const char *panelName);
	~CInfoPageLeftPane();

	void Refresh( CDmeClip *pClip );

protected:
	virtual void Paint();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	MESSAGE_FUNC_CHARPTR( OnFilterChanged, "TextChanged", text );
	MESSAGE_FUNC( OnTreeViewItemSelected, "TreeViewItemSelected" );

	virtual void OnTick();

private:
	void SetText( char const *pDesc );
	void GatherElementTypes( const CDmElement *pCurrent );
	void PurgeCounts();

	void BuildInstanceList( CUtlVector< InstanceEntry_t > &list );

	CUtlRBTree< CElementTypeCounts *, int > m_TypeCounts; 

	struct RefrehHelper_t
	{
		RefrehHelper_t() : 
			m_bRefreshing( false ),
			m_nMemory( 0 ),
			m_Visited( 0, 0, DefLessFunc( DmElementHandle_t ) )
		{
		}

		bool							m_bRefreshing;
		int								m_nMemory;
		CUtlRBTree< DmElementHandle_t, unsigned int > m_Visited;
		CUtlVector< DmElementHandle_t >	m_WorkItems;
	};

	RefrehHelper_t			m_Refresh;


	CInfoPage				*m_pInfoPage;
	vgui::TextImage			*m_pInfo;

	CDmeHandle< CDmeClip >	m_hClip;

	CUtlString				m_sCurrentFilter;
	// Combo box to select Dags, Lights, Other... etc.
	vgui::ComboBox			*m_pFilter;
	// Based on combo box, this is a list of the instances of the object of type
	CInfoTreeView			*m_pInstances;

	friend class CInfoTreeView;
};

class CInfoPageRightPane :	public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CInfoPageRightPane, vgui::EditablePanel );
public:
	CInfoPageRightPane( CInfoPage *info, vgui::Panel *parent, const char *panelName);
	~CInfoPageRightPane();

	void Refresh( CDmeClip *pClip );

	void UpdateInfo( CDmElement *pElement );

protected:

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

private:

	CInfoPage				*m_pInfoPage;
	CDmeHandle< CDmElement > m_hElement;
	// For selected item in instances (or possibly multiple selections) this shows info and has buttons to flip the instance list
	vgui::RichText			*m_pInstanceInfo;
};

class CInfoPage	: public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CInfoPage, vgui::EditablePanel );
public:
	CInfoPage( vgui::Panel *parent, const char *pchName );
	virtual ~CInfoPage();

	CInfoPageLeftPane *GetLeftPane();
	CInfoPageRightPane *GetRightPanel();

	MESSAGE_FUNC_PARAMS( OnDataChanged, "DataChanged", params );

protected:
	MESSAGE_FUNC_PARAMS( OnDocumentChanged, "DocumentChanged", data );
	MESSAGE_FUNC( OnSelectedClipChanged, "SelectedClipChanged" );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
    void FullRefresh();
private:

	CMovieDoc				*m_pDoc;
	CDmeHandle< CDmeClip >	m_hClip;

	vgui::Splitter			*m_pVerticalSplitter;
	CInfoPageLeftPane		*m_pLeftPane;
	CInfoPageRightPane		*m_pRightPane;
};

#endif // INFOPAGE_H
