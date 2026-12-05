//============ Copyright (c) Valve Corporation, All rights reserved. ============

#ifndef COMICALIGNMENT_H
#define COMICALIGNMENT_H

enum TextDirection_t
{
	Backward = 0,
	Forward
};

enum Cycle_t
{
	NoCycle = 0,
	Cycle
};

enum VerticalAlignment_t
{
	Top_VerticalAlignment = 0,
	Middle_VerticalAlignment,
	Bottom_VerticalAlignment
};

enum HorizontalAlignment_t
{
	Left_HorizontalAlignment = 0,
	Center_HorizontalAlignment,
	Right_HorizontalAlignment,
	Justified_HorizontalAlignment
};

enum WrapMode_t
{
	WrapMode_Word = 0,
	WrapMode_Char,
	WrapMode_WordChar
};

#endif // COMICALIGNMENT_H
