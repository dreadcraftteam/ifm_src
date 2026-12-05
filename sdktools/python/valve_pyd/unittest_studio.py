import vs

#
#
#
def GetSrcBoneTransform( studiohdr, nBoneIndex ):
	if ( studiohdr == None ):
		return None

	if ( nBoneIndex >= studiohdr.numbones ):
		return None

	boneName = studiohdr.pBone( nBoneIndex ).pszName().lower()

	for nSrcBoneTransformIndex in range( studiohdr.NumSrcBoneTransforms() ):
		srcTransform = studiohdr.SrcBoneTransform( nSrcBoneTransformIndex )

		if ( srcTransform.pszName().lower() == boneName ):
			return srcTransform

	return None


#
#
#
def PrintBones( studiohdr ):
	print " * BONES:", studiohdr.numbones

	for nBoneIndex in range( studiohdr.numbones ):
		bone = studiohdr.pBone( nBoneIndex )

		if ( bone == None ):
			continue

		print '   + Bone', nBoneIndex, bone.pszName()

		if ( bone.parent >= 0 ):
			print '     - Parent', bone.parent, '(', studiohdr.pBone( bone.parent ).pszName(), ')'

		print '     - Pos: ', bone.pos
		print '     - Quat:', bone.quat
		print '     - Rot: ', bone.rot	# Seems to be same as the Quat just as an Euler...

		srcTransform = GetSrcBoneTransform( studiohdr, nBoneIndex )
		if ( srcTransform != None ):
			print '     - PreTransform: ', srcTransform.pretransform
			print '     - PostTransform:', srcTransform.posttransform

			# NOTE: This is what studio.h says... but doing the operations doesn't seem to work
			#       I must be doing it wrong...  Not sure... anyway, the data is there
			#
			# Src bone transforms are transformations that will convert .dmx or .smd-based animations into .mdl-based animations
			# NOTE: The operation you should apply is: pretransform * bone transform * posttransform
			#
			bm = vs.mathlib.matrix3x4_t()
			vs.mathlib.QuaternionMatrix( bone.quat, bone.pos, bm )

			tm = vs.mathlib.matrix3x4_t()
			vs.mathlib.MatrixMultiply( srcTransform.pretransform, bm, tm )
			vs.mathlib.MatrixMultiply( tm, srcTransform.posttransform, bm )

			q = vs.mathlib.Quaternion()
			p = vs.mathlib.Vector()

			vs.mathlib.MatrixAngles( bm, q, p )

			# This isn't matching Maya's values so, this isn't quite right
			print '     - Pos: ', p
			print '     - Quat:', q

#
# Filename has to be relative to %VPROJECT%
#
mdlHandle = vs.g_pMDLCache.FindMDL( 'models/player/demo.mdl' );
if ( mdlHandle != vs.MDLHANDLE_INVALID ):
	studiohdr = vs.g_pMDLCache.GetStudioHdr( mdlHandle )

	if ( studiohdr != None ):
		print " * MDL:", studiohdr.pszName()
		PrintBones( studiohdr )
	else:
	     	print "Couldn't Get studiohdr"

	vs.g_pMDLCache.Release( mdlHandle )
else:
	print "Couldn't Get MDL Handle"
