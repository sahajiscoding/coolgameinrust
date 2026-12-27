#!/usr/bin/env bash
# Build + package NEON VELOCITY (Linux or macOS Shipping) and zip it for the launcher updater.
# Usage:  bash Scripts/BuildGame.sh [Linux|Mac] [platform-tag]
# Optional env: UE_ROOT (default ~/UnrealEngine or /Users/Shared/Epic Games/UE_5.4)
set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/NeonVelocity.uproject"

case "$(uname -s)" in
  Darwin) DEFAULT_PLATFORM="Mac";  DEFAULT_TAG="macos-$(uname -m | sed 's/x86_64/x86_64/;s/arm64/aarch64/')" ;;
  *)      DEFAULT_PLATFORM="Linux"; DEFAULT_TAG="linux-x86_64" ;;
esac

PLATFORM="${1:-$DEFAULT_PLATFORM}"
PLATFORM_TAG="${2:-$DEFAULT_TAG}"

UE_ROOT="${UE_ROOT:-}"
if [ -z "$UE_ROOT" ]; then
  for cand in "$HOME/UnrealEngine" "/Users/Shared/Epic Games/UE_5.4" "/opt/UnrealEngine"; do
    if [ -d "$cand/Engine/Build/BatchFiles" ]; then UE_ROOT="$cand"; break; fi
  done
fi
RUN_UAT="$UE_ROOT/Engine/Build/BatchFiles/RunUAT.sh"
[ -f "$RUN_UAT" ] || { echo "RunUAT.sh not found (UE_ROOT=$UE_ROOT). Install UE 5.4 or set UE_ROOT."; exit 1; }

ARCHIVE_DIR="$PROJECT_ROOT/Build/Package/$PLATFORM_TAG"
ZIP_DIR="$PROJECT_ROOT/dist-game"
mkdir -p "$ZIP_DIR"
ZIP_PATH="$ZIP_DIR/NeonVelocity-$PLATFORM_TAG.zip"
rm -f "$ZIP_PATH"

echo "Building $PLATFORM Shipping -> $ARCHIVE_DIR"
"$RUN_UAT" BuildCookRun \
  -project="$PROJECT_FILE" \
  -noP4 -platform="$PLATFORM" -clientconfig=Shipping \
  -build -cook -stage -pak -archive \
  -archivedirectory="$ARCHIVE_DIR"

echo "Zipping -> $ZIP_PATH"
(cd "$ARCHIVE_DIR" && zip -qr "$ZIP_PATH" .)
echo "Done: $ZIP_PATH"
