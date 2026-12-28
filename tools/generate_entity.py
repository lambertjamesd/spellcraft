#!/usr/bin/env python3
"""Generates the boilerplate for a new entity.

Usage: python3 tools/generate_entity.py entity_name

Creates src/entities/<name>.c and .h and registers the entity in the scene
definition and entity spawner. Anything that already exists is left as is.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

SCENE_DEFINITION = ROOT / 'src/scene/scene_definition.h'
ENTITY_SPAWNER = ROOT / 'src/entity/entity_spawner.c'
ENTITIES_LOCATION = ROOT / 'src/entities'

VALID_NAME = re.compile(r'[A-Za-z_][A-Za-z0-9_]*')


def generate_header_file(name: str) -> str:
    include_guard = f'__ENTITIES_{name.upper()}_H__'
    return f'''#ifndef {include_guard}
#define {include_guard}

#include "../math/vector3.h"
#include "../entity/entity_id.h"
#include "../scene/scene_definition.h"

struct {name} {{
    vector3_t position;
}};

typedef struct {name} {name}_t;

void {name}_init({name}_t* {name}, struct {name}_definition* definition, entity_id entity_id);
void {name}_destroy({name}_t* {name}, struct {name}_definition* definition);
void {name}_common_init();
void {name}_common_destroy();

#endif
'''


def generate_c_file(name: str) -> str:
    return f'''#include "{name}.h"

void {name}_init({name}_t* {name}, struct {name}_definition* definition, entity_id entity_id) {{
    {name}->position = definition->position;
}}

void {name}_destroy({name}_t* {name}, struct {name}_definition* definition) {{

}}

void {name}_common_init() {{

}}

void {name}_common_destroy() {{

}}
'''


def generate_definition(name: str) -> str:
    return f'''struct {name}_definition {{
    struct Vector3 position;
}};
'''


def read_text(path: Path) -> str:
    # newline='' keeps the existing line endings
    with open(path, encoding='utf-8', newline='') as file:
        return file.read()


def write_text(path: Path, contents: str):
    with open(path, 'w', encoding='utf-8', newline='') as file:
        file.write(contents)


def apply_edit(contents: str, search: str, replacement: str, checker: str | None = None) -> str:
    """Inserts replacement on the line before search unless it is already there."""
    if (checker or replacement) in contents:
        return contents

    insert_point = contents.find(search)

    if insert_point == -1:
        sys.exit(f"error: could not find '{search}'")

    before = contents[:insert_point]
    indent = before[len(before.rstrip(' \t')):]

    return before + replacement + '\n' + indent + contents[insert_point:]


def write_new_file(path: Path, contents: str):
    if path.exists():
        print(f'skipped {path.relative_to(ROOT)}, it already exists')
        return

    write_text(path, contents)
    print(f'created {path.relative_to(ROOT)}')


def main():
    if len(sys.argv) != 2:
        sys.exit('usage: generate_entity.py entity_name')

    name = sys.argv[1].strip()

    if not VALID_NAME.fullmatch(name):
        sys.exit(f"error: '{name}' is not a valid entity name, use only letters, numbers, and underscores")

    # the Makefile leaves these file names out of the game's sources
    if name.endswith('_test') or name in ('main', 'fields', 'inventory_mapping'):
        sys.exit(f"error: '{name}' can't be used, the Makefile excludes {name}.c from the game build")

    # make all edits before writing so a missing insert point changes nothing
    spawner = read_text(ENTITY_SPAWNER)
    spawner = apply_edit(spawner, '// include_list insert point', f'#include "../entities/{name}.h"')
    spawner = apply_edit(spawner, '// scene_entity_definitions insert point', f'ENTITY_DEFINITION({name}),')

    scene = read_text(SCENE_DEFINITION)
    scene = apply_edit(
        scene,
        '// definition insert point',
        generate_definition(name),
        f'struct {name}_definition {{',
    )
    scene = apply_edit(scene, '// type enum insert point', f'ENTITY_TYPE_{name},')

    write_text(ENTITY_SPAWNER, spawner)
    write_text(SCENE_DEFINITION, scene)
    write_new_file(ENTITIES_LOCATION / f'{name}.c', generate_c_file(name))
    write_new_file(ENTITIES_LOCATION / f'{name}.h', generate_header_file(name))


if __name__ == '__main__':
    main()
