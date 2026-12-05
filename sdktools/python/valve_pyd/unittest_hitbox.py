import vs as dmx
dm = dmx.g_pDataModel

undo = dmx.CDisableUndoScopeGuard()

fileId = dm.FindOrCreateFileId( "c:/foo.dmx" )

root = dmx.CreateElement( "DmElement", "dmeHitboxRoot", fileId )

hitboxSetsAttr = root.AddAttribute( "hitboxsets", dmx.datamodel.AT_ELEMENT_ARRAY )

print "* SetsAttr:",hitboxSetsAttr

hitboxSetNames = [ 'one', 'two' ]
hitboxNames = [ 'foo', 'bar' ]

for hitboxSetName in hitboxSetNames:
	print "WONK:", hitboxSetName

for hitboxSetName in hitboxSetNames:
	print "WINK:",hitboxSetName
	newHitboxSet = dmx.CreateElement( 'DmeHitboxSet', hitboxSetName, fileId )

	hitboxSetsAttr.AddToTail( newHitboxSet )

	hitboxesAttr = newHitboxSet.GetListAttr()
	if hitboxesAttr != None:
		for hitboxName in hitboxNames:
			newHitbox = dmx.CreateElement( 'DmeHitbox', hitboxName, fileId )
			print newHitbox

			newHitbox.SetValue( "groupName", "Example Group Name" )				# Set Attribute From Element
			newHitbox.GetAttribute( "boneName" ).SetValue( "Example Parent Bone Name" )	# Or... Find Attribute On Element & Set It
			newHitbox.SetValue( "minBounds", dmx.Vector( -1, -1, -1 ) )
			newHitbox.SetValue( "maxBounds", dmx.Vector(  1,  1,  1 ) )
			newHitbox.SetValue( "surfaceProperty", "metal" )
			newHitbox.SetValue( "renderColor", dmx.Color( 255, 128, 128, 64 ) )

			hitboxesAttr.AddToTail( newHitbox )

dm.SaveToFile( dm.GetFileName( fileId ), None, "keyvalues2", "model", root )
dm.UnloadFile( root.GetFileId() )

#
# Load the result
#

root = dm.RestoreFromFile( "c:/foo.dmx" )

hitboxSets= root.GetAttribute( "hitboxsets" )
if hitboxSets != None:
	print " * hitboxsets:", hitboxSets.Count()
	for hitboxSet in hitboxSets:
		print " * HitboxSet:", hitboxSet.GetName()

		hitboxes = hitboxSet.GetListAttr()
		if hitboxes == None:
			continue;

		for hitbox in hitboxes:
			print "   + Hitbox:", hitbox.GetName()
			print "     - Group Id:        ", hitbox.GetAttribute( "groupId" ).GetValue()
			print "     - Bone Name:       ", hitbox.GetAttribute( "boneName" ).GetValue()
			print "     - Min Bounds:      ", hitbox.GetAttribute( "minBounds" ).GetValue()
			print "     - Max Bounds:      ", hitbox.GetAttribute( "maxBounds" ).GetValue()
			print "     - Surface Property:", hitbox.GetAttribute( "surfaceProperty" ).GetValue()
			print "     - Render Color:    ", hitbox.GetAttribute( "renderColor" ).GetValue()
else:
	print "Can't Find", root.GetName(), "\"hitboxsets\" attribute"

dm.UnloadFile( root.GetFileId() )

