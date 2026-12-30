#!/bin/sh

# resolve the folder that contains this script without changing the caller's
# working directory: relative catalog and file arguments on the command line
# must still be resolved from the directory the user ran the command in
APP_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

# with a bundled Firebird 5 runtime (see src/CMakeLists.txt, install rules):
# the client library *and* the embedded engine (plugins/libEngine13.so,
# firebird.msg, intl) must come from the same runtime folder. lib holds the
# bundled TagLib shared library (and resolves through the binary's RUNPATH too).
if [ -d "$APP_DIR/firebird/lib" ]; then
  export LD_LIBRARY_PATH="$APP_DIR/lib:$APP_DIR/firebird/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export FIREBIRD="$APP_DIR/firebird"
else
  export LD_LIBRARY_PATH="$APP_DIR/lib:$APP_DIR/firebird${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
  export FIREBIRD="$APP_DIR"
fi
exec "$APP_DIR/vvv" "$@"
