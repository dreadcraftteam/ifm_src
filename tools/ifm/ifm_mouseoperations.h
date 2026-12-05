//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef IFM_MOUSEOPERATIONS_H
#define IFM_MOUSEOPERATIONS_H
#ifdef _WIN32
#pragma once
#endif

#include "MovieDoc.h"
#include "MouseDragOperation.h"
#include "datamodel/dmehandle.h"

class CRollStickHelper;
class CClipEditorTimelinePage;
class IUpdateClip;
class CDmeClip;
class CDmeFilmClip;
class CInOutThumb;

class CEdgeOperation : public CMouseDragOperation
{
	typedef CMouseDragOperation BaseClass;
public:
	enum OpType_t
	{
		IN_ROLL = 0,
		IN_STICK,
		IN_SCALE,
		OUT_ROLL,
		OUT_STICK,
		OUT_SCALE,
		CLIP_ROLL,
		CLIP_RSR,
		CLIP_SCALE,
		IN_CREATE_GAP,    // from in thumb, pushes clips to right
		OUT_CREATE_GAP,   // from out thumb, pushes clips to left
	};

	enum PreviewLocation_t
	{
		PREVIEW_START,
		PREVIEW_HEAD,
		PREVIEW_END,
		PREVIEW_LOCATION_ENUM_COUNT,
	};
	static PreviewLocation_t CyclePreviewLocation( PreviewLocation_t pl )
	{
		return PreviewLocation_t( ( int( pl ) + 1 ) % PREVIEW_LOCATION_ENUM_COUNT);
	}

	CEdgeOperation( OpType_t opType, const char *undodesc, CClipEditorTimelinePage *page, IUpdateClip *update, CDmeTrackGroup *pTrackGroup );
	~CEdgeOperation();
	virtual const char *GetUndoDesc();
	virtual const char *GetName();
	
	void SetPrevClip( CDmeClip *clip );
	void SetNextClip( CDmeClip *clip );
	void SetClip( CDmeClip *clip );

	DmeClipType_t GetSubclipType();
	OpType_t GetOperationType() const { return m_OpType; }

	virtual bool StartDrag( int startx, int starty );
	virtual void ContinueDrag( CMouseDragOperation::Params_t& params );
	virtual void AbortDrag();
	virtual void FinishDrag();

	virtual int		ClampX( int x );

protected:

	CRollStickHelper& GetRollStickHelper();

	virtual void GetActivityDesc( char *pBuf, size_t nSize );

private:
	// Start previewing a drag operation
	void StartPreviewing( CMovieDoc *pDoc, CDmeClip *pOwnerClip, CDmeClip *pClip );

	bool					IsRollType( OpType_t ot ) const;
	bool					IsInType( OpType_t ot ) const;
	bool					IsOutType( OpType_t ot ) const;
	bool					IsCreateGapType( OpType_t ot ) const;

	// Returns the track group this operation is operating on
	CDmeTrackGroup *GetTrackGroup();

	// Checks to see if this track group is the film track group
	bool IsFilmTrackGroup();

	// Called when a drag of a film clip starts
	void StartDragFilmClip( DmeTime_t minTime, DmeTime_t maxTime );

	// Rolls before and after clips (for RRR/RSR)
	void RollAdjacentClips( CDmeClip *pPrevClip, CDmeClip *pNextClip );

	// Performs the roll/stick/scale
	void PerformRollStickScale( CDmeClip *pClip );

	// Called to update an in-drag operation for a film clip
	void ContinueInDragFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip, bool bSnappedToHead );

	// Called to update an out-drag operation for a film clip
	void ContinueOutDragFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip );

	// Rolls associated clips so they remain in the same relative time
	void ContinueRollStickRollFilmClip( CDmeFilmClip *pOwnerFilmClip, CDmeClip *pClip, CDmeClip *pPrevClip, CDmeClip *pNextClip );

	OpType_t				m_OpType;
	CClipEditorTimelinePage	*m_pPage;
	CRollStickHelper		*m_pRollStickHelper;
	IUpdateClip				*m_pUpdate;
	CDmeClip				*m_pPrevClip;
	CDmeClip				*m_pNextClip;
	CDmeClip				*m_pClip;

	const char				*m_pUndo;

	DmeTime_t				m_lastTimeShift;
	DmeTime_t				m_ClickDeltaTime;
	DmeTime_t				m_InitialClipTime;
	int						m_nStartHeadPosition;
	DmeTime_t				m_InitialDocTime;
	CDmeHandle<CDmeTrackGroup> m_hTrackGroup;
	PreviewLocation_t		m_PreviewLocation;
};

class CInOutOperation : public CMouseDragOperation
{
	typedef CMouseDragOperation BaseClass;
public:
	enum OpType_t
	{
		ROLL_STICK = 0,
		ROLL_ROLL,
		STICK_STICK,
		STICK_ROLL,
		SCALE_SCALE
	};

	CInOutOperation( OpType_t opType, const char *undodesc, CClipEditorTimelinePage *page, IUpdateClip *update, CInOutThumb *thumb );
	~CInOutOperation();

	virtual const char *GetUndoDesc();
	virtual const char *GetName();

	OpType_t GetOperationType() const { return m_OpType; }

	void			SetPrevClip( CDmeClip *clip );
	void			SetNextClip( CDmeClip *clip );

	virtual bool StartDrag( int startx, int starty );
	virtual void ContinueDrag( CMouseDragOperation::Params_t& params );
	virtual void AbortDrag();
	virtual void FinishDrag();

protected:

	void		ClampXMinToPreviousStart( int startx );
	void		ClampXMaxToNextEnd( int startx );

	CRollStickHelper& GetRollStickHelper();

private:
	bool						m_bPreviouslyAbove;
	OpType_t					m_OpType;
	CClipEditorTimelinePage		*m_pPage;
	CRollStickHelper			*m_pRollStickHelper;
	IUpdateClip					*m_pUpdate;
	CInOutThumb					*m_pThumb;
	CDmeClip					*m_pPrevClip;
	CDmeClip					*m_pNextClip;
	DmeTime_t					m_ClickDeltaTime;

	const char					*m_pUndo;
};
#endif // IFM_MOUSEOPERATIONS_H
