//======= Copyright © 1996-2009, Valve Corporation, All rights reserved. ======
//
// Rewrite of the swig getattr stuff to first query datamodel
//
//=============================================================================


#ifndef DME_GETATTR_I
#define DME_GETATTR_I

%{
#include "datamodel/dmelement.h"
PyObject *NewSwigDmElement( CDmElement *pDmElement );
%}

%pythoncode %{
'''
Rewrite the _swig_getattr & _swig_setattr functions to do spiffy things
with CDmElement's
'''

_old_swig_getattr = _swig_getattr
_old_swig_setattr = _swig_setattr

def _swig_getattr(self,class_type,name):
	"""Interface python's . member access interface to Datamodel
	
	If self is a datamodel element and the named attribute exists
	as a datamodel attribute the value of the attribute is returned
	if it's a non-array attribute type.  If it's an array attribute
	type the array itself is returned.
	
	If self is not a datamodel element, the request is passed through
	to swig's normal handling routine
	"""
	
	if isinstance( self, datamodel.CDmElement ):
		try:
			dmAttribute = self.GetAttribute( name )
			if dmAttribute.IsArray():
				return dmAttribute
			else:
				return dmAttribute.GetValue()
		except:
			pass					
	return _old_swig_getattr(self, class_type, name)	

def _swig_setattr(self,class_type,name,value):
	"""Interface python's . member assignment interface to Datamodel
	
	If self is a datamodel element and the named attribute exists
	as a datamodel attribute, SetValue is called with the passed value
	
	TODO: There are likely better ways to handle array/slice assignment
	
	If self is not a datamodel attribute the request is passed to swig's
	normal handling routine
	"""
	
	if isinstance( self, datamodel.CDmElement ):
		try:
			dmAttribute = self.GetAttribute( name )
			dmAttribute.SetValue( value )
			return
		except:
			pass
	return _old_swig_setattr(self, class_type, name, value)	

%}

%typemap(out) CDmElement * {
        $result = NewSwigDmElement( $1 );
}

#endif // DME_GETATTR_I