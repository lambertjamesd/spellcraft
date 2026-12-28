#!/bin/bash

# usage: ./generate_entity.sh [entity_name]

name="$1"

if [ -z "$name" ]; then
    read -r -p "Entity name: " name
fi

root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

docker run --rm -v "$root:/spellcraft" --user "$(id -u):$(id -g)" dockerhub.lambertjamesd.com/spellcraft python3 tools/generate_entity.py "$name"
