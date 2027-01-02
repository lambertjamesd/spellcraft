import bpy
import os.path

# lets the file browser store paths relative to the blend file. Blender only
# has this option starting in 4.5
_FILEPATH_OPTIONS = {"PATH_SUPPORTS_BLEND_RELATIVE"} if bpy.app.version >= (4, 5, 0) else set()

def _sound_name_from_path(filepath: str) -> str:
    # paths saved on windows can use \\
    return os.path.splitext(os.path.basename(filepath.replace("\\", "/")))[0]

def _on_sound_filepath_update(self, context):
    # a name that was typed in by hand is never replaced
    if self.name and self.name != self.auto_name:
        return

    self.auto_name = _sound_name_from_path(self.filepath)
    self.name = self.auto_name

# the defaults match what most sounds in the c code use
class ArmSoundProperties(bpy.types.PropertyGroup):
    name: bpy.props.StringProperty(
        name="Name",
        description="Play this sound by adding a pose marker named sound:<name> to an action",
        default="",
    )
    # the last name generated from filepath, used to tell if name was changed by hand
    auto_name: bpy.props.StringProperty(default="", options={"HIDDEN"})
    filepath: bpy.props.StringProperty(
        name="File",
        description="A .wav file inside of assets/",
        subtype="FILE_PATH",
        options=_FILEPATH_OPTIONS,
        update=_on_sound_filepath_update,
    )

    # matches struct audio_3d_args in src/audio/audio.h
    max_volume: bpy.props.FloatProperty(
        name="Max Volume",
        description="The loudest the volume will get",
        default=1, min=0, max=1,
        options=set(),
    )
    min_range: bpy.props.FloatProperty(
        name="Min Range",
        description="No falloff of the audio until this range",
        default=20, min=0,
        options=set(),
    )
    decade_distance: bpy.props.FloatProperty(
        name="Decade Distance",
        description="The distance it takes, after min range, for the volume to drop to 1/10",
        default=30, min=0.01,
        options=set(),
    )
    pitch_shift: bpy.props.FloatProperty(
        name="Pitch Shift",
        description="Playback speed multiplier",
        default=1, min=0.01, soft_max=4,
        options=set(),
    )
    priority: bpy.props.IntProperty(
        name="Priority",
        description="Higher priority sounds replace lower priority ones when too many are playing",
        default=1, min=-0x8000, max=0x7FFF,
        options=set(),
    )

class ArmAnimProperties(bpy.types.PropertyGroup):
    event_attack: bpy.props.BoolProperty(name="Attack", default=False)
    event_step: bpy.props.BoolProperty(name="Step", default=False)
    event_can_recast: bpy.props.BoolProperty(name="Can recast", default=False)
    sounds: bpy.props.CollectionProperty(type=ArmSoundProperties)

def _is_armature_selected(context) -> bool:
    return context.object is not None and context.object.type == "ARMATURE"

class OBJECT_OT_arm_sound_add(bpy.types.Operator):
    bl_idname = "object.arm_sound_add"
    bl_label = "Add sound"
    bl_description = "Add a sound that actions can play using sound:<name> pose markers"
    bl_options = {"REGISTER", "UNDO"}

    @classmethod
    def poll(cls, context):
        return _is_armature_selected(context)

    def execute(self, context):
        context.object.arm_anim.sounds.add()
        return {"FINISHED"}

class OBJECT_OT_arm_sound_remove(bpy.types.Operator):
    bl_idname = "object.arm_sound_remove"
    bl_label = "Remove sound"
    bl_description = "Remove this sound"
    bl_options = {"REGISTER", "UNDO"}

    index: bpy.props.IntProperty(options={"HIDDEN"})

    @classmethod
    def poll(cls, context):
        return _is_armature_selected(context)

    def execute(self, context):
        sounds = context.object.arm_anim.sounds

        if self.index < 0 or self.index >= len(sounds):
            return {"CANCELLED"}

        sounds.remove(self.index)
        return {"FINISHED"}

class OBJECT_PT_arm_anim(bpy.types.Panel):
    bl_idname = "OBJECT_PT_arm_anim"
    bl_label = "Armature animation"
    bl_space_type = "PROPERTIES"
    bl_region_type = "WINDOW"
    bl_context = "object"
    bl_options = {"DEFAULT_CLOSED"}

    @classmethod
    def poll(cls, context):
        return _is_armature_selected(context)

    def draw(self, context):
        layout = self.layout
        arm_anim = context.object.arm_anim

        layout.prop(arm_anim, "event_attack")
        layout.prop(arm_anim, "event_step")
        layout.prop(arm_anim, "event_can_recast")

        layout.label(text="Sounds")

        for index, sound in enumerate(arm_anim.sounds):
            box = layout.box()
            row = box.row()
            row.prop(sound, "name")
            row.operator("object.arm_sound_remove", text="", icon="X").index = index
            box.prop(sound, "filepath")

            col = box.column(align=True)
            col.prop(sound, "max_volume")
            col.prop(sound, "min_range")
            col.prop(sound, "decade_distance")
            col.prop(sound, "pitch_shift")
            col.prop(sound, "priority")

        layout.operator("object.arm_sound_add", icon="ADD")

def register():
    bpy.utils.register_class(ArmSoundProperties)
    bpy.utils.register_class(ArmAnimProperties)
    bpy.types.Object.arm_anim = bpy.props.PointerProperty(type=ArmAnimProperties)
    bpy.utils.register_class(OBJECT_OT_arm_sound_add)
    bpy.utils.register_class(OBJECT_OT_arm_sound_remove)
    bpy.utils.register_class(OBJECT_PT_arm_anim)

def unregister():
    bpy.utils.unregister_class(OBJECT_PT_arm_anim)
    bpy.utils.unregister_class(OBJECT_OT_arm_sound_remove)
    bpy.utils.unregister_class(OBJECT_OT_arm_sound_add)
    del bpy.types.Object.arm_anim
    bpy.utils.unregister_class(ArmAnimProperties)
    bpy.utils.unregister_class(ArmSoundProperties)
