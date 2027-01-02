import bpy
import struct

from . import filename

# matches enum animation_trigger_type in src/render/animation_clip.h
ANIMATION_TRIGGER_SOUND = 0

SOUND_MARKER_PREFIX = 'sound:'

class SoundTrigger():
    def __init__(self, frame: int, sound_index: int):
        self.frame: int = frame
        self.sound_index: int = sound_index

# returns the sound names in a marker or an empty list if it isn't a sound
# marker. Both sound:a;b and sound:a;sound:b play a and b
def parse_sound_marker(marker_text: str) -> list[str]:
    marker_text = marker_text.strip()

    if not marker_text.startswith(SOUND_MARKER_PREFIX):
        return []

    names = [part.strip().removeprefix(SOUND_MARKER_PREFIX).strip() for part in marker_text.split(';')]

    return [name for name in names if name]

def _find_sounds(obj: bpy.types.Object, name: str) -> list:
    return [sound for sound in obj.arm_anim.sounds if sound.name.strip() == name]

def _pack_sound(obj: bpy.types.Object, sound) -> bytes:
    if not sound.filepath:
        raise Exception(f"sound '{sound.name}' on {obj.name} doesn't have a file")

    filepath = bpy.path.abspath(sound.filepath.replace('\\', '/'), library=obj.library)

    try:
        rom_path = filename.rom_sound_filename(filepath).encode()
    except Exception as e:
        raise Exception(f"sound '{sound.name}' on {obj.name}: {e}")

    if len(rom_path) > 255:
        raise Exception(f"sound '{sound.name}' on {obj.name} has a path that is too long")

    # the last 2 bytes pad out struct audio_3d_args in src/audio/audio.h
    return bytes([len(rom_path)]) + rom_path + struct.pack(
        '>ffffhxx',
        sound.max_volume,
        sound.min_range,
        sound.decade_distance,
        sound.pitch_shift,
        sound.priority,
    )

# collects the sounds used by the actions of an armature. Sounds that
# no action uses are left out so they don't take up memory
class SoundTable():
    def __init__(self, obj: bpy.types.Object):
        self.obj: bpy.types.Object = obj
        self._index_by_name: dict[str, int] = {}
        self._packed: list[bytes] = []

    # returns None if the sound belongs to a different armature
    def _find_index(self, name: str, source: str) -> int | None:
        if name in self._index_by_name:
            return self._index_by_name[name]

        matches = _find_sounds(self.obj, name)

        if len(matches) > 1:
            raise Exception(f"{source} uses sound '{name}' but {self.obj.name} has {len(matches)} sounds with that name")

        if len(matches) == 0:
            # an action is exported for every armature it is compatible with
            # so the sound may only be meant for one of the others
            if any(obj.type == 'ARMATURE' and _find_sounds(obj, name) for obj in bpy.data.objects):
                print(f"{source} skipping sound '{name}', it isn't defined on {self.obj.name}")
                return None

            raise Exception(f"{source} uses sound '{name}' but it isn't defined on {self.obj.name}")

        result = len(self._packed)
        self._packed.append(_pack_sound(self.obj, matches[0]))
        self._index_by_name[name] = result
        return result

    def extract_triggers(self, action: bpy.types.Action, frame_start: int, frame_count: int) -> list[SoundTrigger]:
        result: list[SoundTrigger] = []

        for marker in action.pose_markers:
            names = parse_sound_marker(marker.name)

            if not names:
                continue

            source = f"{action.name}@{marker.frame}"
            frame = marker.frame - frame_start

            # a marker on the last frame plays when the animation finishes
            if frame_count == 0 or frame < 0 or frame > frame_count:
                print(f"{source} skipping '{marker.name}', it is outside of the animation")
                continue

            for name in names:
                index = self._find_index(name, source)

                if index is not None:
                    result.append(SoundTrigger(frame, index))

        # the animator expects triggers to be in order
        result.sort(key=lambda x: x.frame)

        return result

    def write_sounds(self, file):
        file.write(struct.pack('>H', len(self._packed)))

        for packed in self._packed:
            file.write(packed)

def write_triggers(file, triggers: list[SoundTrigger]):
    file.write(struct.pack('>H', len(triggers)))

    for trigger in triggers:
        file.write(struct.pack('>HHH', trigger.frame, ANIMATION_TRIGGER_SOUND, trigger.sound_index))
