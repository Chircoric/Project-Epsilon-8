# SPDX-License-Identifier: AGPL-3.0-only
# Copyright (C) 2026 Chircoric
# Reproduce en Blender lo que hace el motor con los huesos de rotula (Skeleton.cpp, kDrivenBones): cada patella_<lado> gira la
# mitad que su calf_<lado> respecto al reposo, en el marco del muslo. Se llama tras cada cambio de pose.
import bpy
from mathutils import Quaternion


def rotula(arm, factor=0.5):
    for lado in ("l", "r"):
        rot = arm.pose.bones.get(f"patella_{lado}")
        if rot is None:
            continue
        muslo, pierna = arm.pose.bones[f"thigh_{lado}"], arm.pose.bones[f"calf_{lado}"]
        Lp = muslo.matrix.inverted() @ pierna.matrix
        Lr = muslo.bone.matrix_local.inverted() @ pierna.bone.matrix_local
        D = (Lp.to_3x3() @ Lr.to_3x3().inverted()).to_quaternion()
        mitad = Quaternion().slerp(D, factor).to_matrix()
        rel = (muslo.bone.matrix_local.inverted() @ rot.bone.matrix_local).to_3x3()
        rot.matrix_basis = (rel.inverted() @ mitad @ rel).to_4x4()
    bpy.context.view_layer.update()
