import os
import bpy

# path of the blend file being exported relative to the working directory.
# Exporters expect the working directory to be the project root so this
# starts with assets/. Derived from bpy.data.filepath instead of sys.argv so
# it also works when exporting from a running blender instance
def source_filename() -> str:
    return os.path.relpath(bpy.data.filepath)

def rom_filename(library_path: str) -> str:
    input_filename = source_filename()
    image_path = os.path.normpath(os.path.join(os.path.dirname(input_filename), library_path[2:]))
    # paths use \ on windows but rom paths always use /
    image_path = image_path.replace('\\', '/')

    assets_index = image_path.index('assets/')
    return 'rom:/' + image_path[assets_index + len('assets/'):-len('.blend')]

# converts the absolute path of a .wav file in assets/ to the
# path of the .wav64 file the makefile generates from it
def rom_sound_filename(filepath: str) -> str:
    relative = os.path.relpath(filepath, 'assets').replace('\\', '/')

    if relative.startswith('../') or os.path.isabs(relative):
        raise Exception(f"{filepath} is not inside of assets/")

    without_ext, ext = os.path.splitext(relative)

    if ext != '.wav':
        raise Exception(f"{filepath} is not a .wav file")

    if not os.path.isfile(filepath):
        raise Exception(f"{filepath} does not exist")

    return f"rom:/{without_ext}.wav64"
