#!/bin/sh
set -eu
planet_scripts_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$planet_scripts_dir/unreal_environment.py" launch "$@"
