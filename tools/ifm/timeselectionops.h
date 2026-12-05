//====== Copyright © 1996-2007, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef TIMESELECTIONOPS_H
#define TIMESELECTIONOPS_H

#ifdef _WIN32
#pragma once
#endif

#include "mousedragoperation.h"
#include "animsettimelineoverlaypanel.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
class CDmeTimeSelection;
class CMovieDoc;


//-----------------------------------------------------------------------------
// Time selection operation class types
//-----------------------------------------------------------------------------
enum TimeOpClass_t
{
	TIME_OP_CLASS_INVALID = 0,
	TIME_OP_CLASS_BASE,
	TIME_OP_CLASS_SELECTION,
	TIME_OP_CLASS_MODIFY,
	TIME_OP_CLASS_MOVE
};

// Does the operation scale the time selection areas
enum TimeOpScaleBehavior_t
{
	TIME_OP_SCALE_NO = 0,
	TIME_OP_SCALE_YES,
};

// Does the operation allow dragging a hold edge past the next falloff or opposite hold edge
enum TimeOpConstrainHoldBehavior_t
{
	TIME_OP_CONSTRAIN_HOLD_NO = 0,
	TIME_OP_CONSTRAIN_HOLD_YES,
};

enum TimeOpSnapToInfiniteEdge_t
{
	TIME_OP_SNAP_TO_INFINITE_EDGE_NO = 0,
	TIME_OP_SNAP_TO_INFINITE_EDGE_YES,
};
//-----------------------------------------------------------------------------
// Time operation types
//-----------------------------------------------------------------------------
enum TimeOpType_t
{
	OPTYPE_NONE = -1,

	OPTYPE_FIRST_SPLITTER = 0,
	OPTYPE_LEFTFALLOFF = OPTYPE_FIRST_SPLITTER,
	OPTYPE_LEFTHOLD,
	OPTYPE_RIGHTHOLD,
	OPTYPE_RIGHTFALLOFF,
	OPTYPE_LAST_SPLITTER = OPTYPE_RIGHTFALLOFF,

	OPTYPE_FIRST_MAINTAIN,
	OPTYPE_LEFTFALLOFF_MAINTAIN = OPTYPE_FIRST_MAINTAIN,
	OPTYPE_HOLD_MAINTAIN,
	OPTYPE_RIGHTFALLOFF_MAINTAIN,
	OPTYPE_LAST_MAINTAIN = OPTYPE_RIGHTFALLOFF_MAINTAIN,

	OPTYPE_ENTIRE_SELECTION,

	OPTYPE_COUNT = OPTYPE_ENTIRE_SELECTION
};

char const *GetTimeOpString( TimeOpType_t op );

//-----------------------------------------------------------------------------
// An operation which controls where the time selection is
//-----------------------------------------------------------------------------
class CBaseTimeSelectionOperation : public CMouseDragOperation
{
	typedef CMouseDragOperation BaseClass;

public:
	CBaseTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel );
	virtual ~CBaseTimeSelectionOperation();
	virtual const char *GetUndoDesc();
	virtual const char *GetName();
	virtual void ConvertMousePos( int& mx, int& my );
	CDmeTimeSelection *GetTimeSelection();

	void SetSnapToInfiniteEdge( TimeOpSnapToInfiniteEdge_t eSnap );

	static CBaseTimeSelectionOperation *AllocateOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOpionPanel, TimeOpClass_t classType, TimeOpType_t opType, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold );
	static DmeTime_t AddDeltaTimeClamped( DmeTime_t time, DmeTime_t delta, DmeTime_t minTime, DmeTime_t maxTime );

	virtual bool IsTimeMoveOperation() const { return false; }

protected:

	CMovieDoc		*GetDocument();

	void			RememberOriginalTimeSelectionParams();
	void			SnapHeadPositionToTime();

	ITimeSelectionOperationPanel	*m_pTimeSelectionOperationPanel;
	CUtlString						m_UndoDescription;

	struct OrigTimeSelectionParams_t
	{
		OrigTimeSelectionParams_t() : m_bActive( false ), m_tOriginalTime( DMETIME_ZERO ), m_bWasAttached( false ) { }

		bool		m_bActive;
		DmeTime_t	m_tOriginalTime;
		bool		m_bWasAttached;
	};

	OrigTimeSelectionParams_t		m_TimeSelectionParams;
	TimeOpSnapToInfiniteEdge_t m_eSnapToInfiniteEdge;
};


//-----------------------------------------------------------------------------
// An operation which controls where the time selection is
//-----------------------------------------------------------------------------
class CTimeSelectionOperation : public CBaseTimeSelectionOperation
{
	typedef CBaseTimeSelectionOperation BaseClass;

public:
	CTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel );
	virtual ~CTimeSelectionOperation();
	
	virtual void PreDrag();
	virtual bool StartDrag( int startx, int starty );
	virtual void ContinueDrag( CMouseDragOperation::Params_t& params );
	virtual void AbortDrag();
	virtual void FinishDrag();
	virtual bool DragWithStationaryMouse() { return true; }

private:
	TimeSelectionDrag_t				m_TimeSelectionDrag;
};


//-----------------------------------------------------------------------------
// An operation which modifies the time selection region
//-----------------------------------------------------------------------------
class CModifyTimeSelectionOperation : public CBaseTimeSelectionOperation
{
	typedef CBaseTimeSelectionOperation BaseClass;

public:
	CModifyTimeSelectionOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel, TimeOpType_t type, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold );
	virtual ~CModifyTimeSelectionOperation();
	
	virtual bool StartDrag( int startx, int starty );
	virtual void ContinueDrag( CMouseDragOperation::Params_t& params );
	virtual void AbortDrag();
	virtual void FinishDrag();
	virtual void GetActivityDesc( char *pBuf, size_t nSize );

	TimeOpType_t GetOpType() const { return m_OpType; }

protected:
	void PerformPreview( bool bEnable );
	int GetEdgeForOperation( TimeOpType_t operation, bool bInfinite[ 2 ] );

protected:
	CDmeHandle< CDmeTimeSelection > m_SaveParams;
	TimeOpType_t	m_OpType;

private:
	
	enum ModifyMask_t
	{
		MODIFY_MASK_LEFT_FALLOFF	= 0x1,
		MODIFY_MASK_LEFT_HOLD		= 0x2,
		MODIFY_MASK_RIGHT_HOLD		= 0x4,
		MODIFY_MASK_RIGHT_FALLOFF	= 0x8,
	};

	int				m_InitialOffset;
	int				m_nMaintainModifyMask;
	DmeTime_t		m_tMinClampTime;
	DmeTime_t		m_tMaxClampTime;
	bool			m_bPerformPreview;
	TimeOpScaleBehavior_t			m_eScale;
	TimeOpConstrainHoldBehavior_t	m_eConstrainHold;

	bool			m_bShouldSnapTimeSelectionToBoundary;
};


//-----------------------------------------------------------------------------
// An operation which moves samples in time
//-----------------------------------------------------------------------------
class CTimeMoveOperation : public CModifyTimeSelectionOperation
{
	typedef CModifyTimeSelectionOperation BaseClass;

public:
	CTimeMoveOperation( const char *pUndoDesc, ITimeSelectionOperationPanel *pTimeSelectionOperationPanel, TimeOpType_t type, TimeOpScaleBehavior_t scale, TimeOpConstrainHoldBehavior_t constrainHold );
	virtual ~CTimeMoveOperation();
	
	virtual void PreDrag();
	virtual bool StartDrag( int startx, int starty );
	virtual void ContinueDrag( CMouseDragOperation::Params_t& params );
	virtual void FinishDrag();

	virtual bool IsTimeMoveOperation() const { return true; }

private:	
	CUtlVector< KeyValues * >		m_SavedSettings;
	DmeTime_t						m_tsTimes[ TS_TIME_COUNT ];
};


#endif // TIMESELECTIONOPS_H

