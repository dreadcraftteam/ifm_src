#
# This is an example python script which uses the Valve Python modules
# It uses the raw DMX interface directly
#

import sys

#
# Print something in python without it being prefixed with a space
#
def nospace(x):
	sys.stdout.softspace = 0
	return x

#
# Dump all of the attributes on a given element
#
def DumpAttrs( element ):
	print " * Element", element.GetName(), nospace( "(" ), element.GetTypeString(), ") Has", element.AttributeCount(), "Attrs"
	attr = element.FirstAttribute()
	i = 0
	while attr != None:
		print "   +", i, element.GetName(), nospace( "." ), nospace( attr.GetName() ), nospace( "(" ), attr.GetTypeString(), ")"
		attr = attr.NextAttribute()
		i = i + 1

#
# NOTE: There was a name change so the valve module is called 'vs'
#       Before it was called 'dmx' so this is an easy way to not
#       Modify these instructions
#

import vs as dmx

#
# Turn Off Undo
# There are other undo models which are meant for interactive apps
# Undo is generally defined by the app, so usually this won't be necessary
# Have to save in a variable though... when variable is destroyed scope guard quits
#
undo = dmx.CDisableUndoScopeGuard()

#
# Example... load a file
# Do some DMX stuff...
#

root = dmx.g_pDataModel.RestoreFromFile( "c:/foo.dmx" )

print dmx.g_pDataModel.GetFileName( root.GetFileId() ), " FileId:      ", root.GetFileId()
print dmx.g_pDataModel.GetFileName( root.GetFileId() ), " Root Element:", root.GetName(), nospace( "(" ), root.GetTypeString(), ")"

DumpAttrs( root )

#
# Add a new "float" attribute to the root element
#
fAttr = root.AddAttribute( "testFloat", dmx.AT_FLOAT )
fAttr.SetValue( 5.5 )
print " *", fAttr.GetName(), "=", fAttr.GetValue()

#
# Add a new "int" attribute to the root element
#
iAttr = root.AddAttribute( "testInt", dmx.AT_INT )
iAttr.SetValue( 5.6 )
print " *", iAttr.GetName(), "=", iAttr.GetValue()

#
# Add a new "bool" attribute to the root element
#
bAttr = root.AddAttribute( "testBool", dmx.AT_BOOL )
bAttr.SetValue( True )
print " *", bAttr.GetName(), "=", bAttr.GetValue()

#
# Add a new "Vector" attribute to the root element
#
vAttr = root.AddAttribute( "testVector", dmx.AT_VECTOR3 )
vAttr.SetValue( dmx.Vector( 1.2, 3.4, 4.5 ) )
print " *", vAttr.GetName(), "=", vAttr.GetValue()
v = vAttr.GetValue();
v[ 0 ] = 11
print " **: ", v[ 0 ], v[ 1 ], v[ 2 ]

#
# Add a new "Vector2D" attribute to the root element
#
v2Attr = root.AddAttribute( "testVector2D", dmx.AT_VECTOR2 )
v2Attr.SetValue( dmx.Vector2D( 1.2, 3.4 ) )
print " *", v2Attr.GetName(), "=", v2Attr.GetValue()

#
# Add a new "Vector4D" attribute to the root element
#
v4Attr = root.AddAttribute( "testVector4D", dmx.AT_VECTOR4 )
v4Attr.SetValue( dmx.Vector4D( 1.2, 3.4, 5.6, 7.8 ) )
print " *", v4Attr.GetName(), "=", v4Attr.GetValue()

#
# Add a new "Vector4D" attribute to the root element
#
cAttr = root.AddAttribute( "testColor", dmx.AT_COLOR )
cAttr.SetValue( dmx.Color( 64, 128, 192 ) )
print " *", cAttr.GetName(), "=", cAttr.GetValue()

#
# Add a new "DmeTime_t" attribute to the root element
#
tAttr = root.AddAttribute( "testTime", dmx.AT_TIME )
tAttr.SetValue( dmx.DmeTime_t( 15, dmx.DmeFramerate_t( 30 ) ) )			# Frame 15 @ 30 fps
print " *", tAttr.GetName(), "=", tAttr.GetValue()				# Tenths Of A Millisecond...
print " *", tAttr.GetName(), "=", tAttr.GetValue().GetSeconds(), "sec"		# In Seconds

#
# Add a new "CUtlString" attribute to the root element
#
sAttr = root.AddAttribute( "testString", dmx.AT_STRING )
sAttr.SetValue( "Wonk!" )
print " *", sAttr.GetName(), "=", sAttr.GetValue()

#
# Add a new "QAngle" attribute to the root element
#
qaAttr = root.AddAttribute( "testQAngle", dmx.AT_QANGLE )
qaAttr.SetValue( dmx.QAngle( 10.0, 20.0, 30.0 ) )
print " *", qaAttr.GetName(), "=", qaAttr.GetValue()

#
# Add a new "Quaternion" attribute to the root element
#
qAttr = root.AddAttribute( "testQuaternion", dmx.AT_QUATERNION )
qAttr.SetValue( dmx.Quaternion( dmx.RadianEuler( dmx.QAngle( 10.0, 20.0, 30.0 ) ) ) )
print " *", qAttr.GetName(), "=", qAttr.GetValue()

#
# Add a new "VMatrix" attribute to the root element
#
mAttr = root.AddAttribute( "testMatrix", dmx.AT_VMATRIX )
mAttr.SetValue( dmx.VMatrix( 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 ) )
print " *", mAttr.GetName(), "=", mAttr.GetValue()

#
# Create a new element
#

nElement = dmx.g_pDataModel.GetElement( dmx.g_pDataModel.CreateElement( "DmeTransform", "testTransform", root.GetFileId() ) )

print " * nElement:", nElement
#
# Add a new "Element" attribute to the root element
#
eAttr = root.AddAttribute( "testElement", dmx.AT_ELEMENT )
eAttr.SetValue( nElement )
print " *", eAttr.GetName(), "=", eAttr.GetValue()

#
# Add a new "IntArray" attribute to the root element
#
iaAttr = root.AddAttribute( "testIntArray", dmx.AT_INT_ARRAY )
print iaAttr
iaAttr.SetCount( 12 )
assert iaAttr.Count() == 12
iaAttr[ 0 ] = 1
iaAttr[ 6 ] = 6
iaAttr[ 7 ] = 7
iaAttr[ 8 ] = 8
iaAttr[ 11 ] = 23

print " * Initial:", iaAttr.Count()
for i in range( iaAttr.Count() ):
	print "iaAttr[", i, "] = ", iaAttr[ i ]

iaAttr.__delitem__( 7 )


print " * __delitem__(7) Count::", iaAttr.Count()

for i in range( iaAttr.Count() ):
	print "iaAttr[", i, "] = ", iaAttr[ i ]
iaAttr.remove( 7 )

print " * remove(7) Count::", iaAttr.Count()
for i in range( iaAttr.Count() ):
	print "iaAttr[", i, "] = ", iaAttr[ i ]

iaAttr.append( 25 )

print " * append(25) Count::", iaAttr.Count()
for i in range( iaAttr.Count() ):
	print "iaAttr[", i, "] = ", iaAttr[ i ]

iaAttr.insert( 6, 666 )

print " * insert(6, 666) Count::", iaAttr.Count()
for i in range( iaAttr.Count() ):
	print "iaAttr[", i, "] = ", iaAttr[ i ]

#print " *", iaAttr.GetName(), "=", iaAttr.GetValue()[ 0 ], iaAttr.GetValue()[ 1 ]

#
# Save to a new file
#
# dmx.g_pDataModel.SaveToFile( "c:/bar.dmx", None, "keyvalues2", dmx.g_pDataModel.GetFileFormat( root.GetFileId() ), root )

#
# Unload the file... DMX complains about Leaked elements if you don't
#
dmx.g_pDataModel.UnloadFile( root.GetFileId() )
