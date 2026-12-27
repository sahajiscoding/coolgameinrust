#!/usr/bin/env bash
set -e
cd "$(dirname "$0")/.."

UE_ROOT="${UE_ROOT:-$HOME/UnrealEngine}"
EDITOR_CMD="$UE_ROOT/Engine/Binaries/Linux/UnrealEditor-Cmd"

if [ "$(uname)" = "Darwin" ]; then
  UE_ROOT="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.4}"
  EDITOR_CMD="$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd"
fi

if [ ! -x "$EDITOR_CMD" ]; then
  echo ""
  echo "Unreal Editor commandlet not found at:"
  echo "  $EDITOR_CMD"
  echo ""
  echo "Install Unreal Engine 5.4, or set UE_ROOT to your engine folder:"
  echo "  UE_ROOT=/path/to/UE_5.4 ./Scripts/GenerateProject.sh"
  echo ""
  echo "ALTERNATIVE: open NeonVelocity.uproject in the editor, then in the"
  echo "Python console run:  exec(open('Scripts/GenerateNeonCity.py').read())"
  exit 1
fi

echo "Generating NEON VELOCITY content with: $EDITOR_CMD"
"$EDITOR_CMD" "$PWD/NeonVelocity.uproject" -run=pythonscript -script="$PWD/Scripts/GenerateNeonCity.py" -unattended -nopause -nosplash

echo ""
echo "Done. If the log above says DONE, open NeonVelocity.uproject and press Play."
