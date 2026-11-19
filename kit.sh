#!/usr/bin/env sh
# kit: host tasks for esp32-kit-framework (./kit.sh help). Sets up .venv on first use.
set -e
root="$(cd "$(dirname "$0")" && pwd)"
py="$root/.venv/bin/python"
[ -x "$root/.venv/Scripts/python.exe" ] && py="$root/.venv/Scripts/python.exe"
if [ ! -x "$py" ]; then
  echo "Setting up the host Python in .venv"
  host="$(command -v python3 || command -v python)"
  "$host" -m venv "$root/.venv"
  py="$root/.venv/bin/python"
  [ -x "$root/.venv/Scripts/python.exe" ] && py="$root/.venv/Scripts/python.exe"
  "$py" -m pip install -q --disable-pip-version-check -r "$root/requirements.txt"
fi
PYTHONPATH="$root/tools${PYTHONPATH:+:$PYTHONPATH}" exec "$py" -m kitfw "$@"
