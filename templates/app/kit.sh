#!/usr/bin/env sh
# APP_TITLE: runs esp32-kit-framework's kit tool on this app (./kit.sh help).
KIT_PROJECT="$(cd "$(dirname "$0")" && pwd)"
export KIT_PROJECT
exec "KIT_FRAMEWORK_SH/kit.sh" "$@"
