@echo off
setlocal

rem usage: generate_entity.bat [entity_name]

set "name=%~1"
if not defined name set /p "name=Entity name: "

rem ubuntu is the non root user created in the Dockerfile's base image
docker run --rm -v "%~dp0.:/spellcraft" --user ubuntu dockerhub.lambertjamesd.com/spellcraft python3 tools/generate_entity.py "%name%"
