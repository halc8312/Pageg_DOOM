#!/bin/bash
# clean.sh - Clean DOOM WebAssembly build artifacts
#
# Usage:
#   ./scripts/clean.sh

set -e

# Get script directory and project root
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

echo "Cleaning build artifacts..."

# Remove build directory
rm -rf "$PROJECT_ROOT/build"

# Remove generated files from docs (but keep .nojekyll)
rm -f "$PROJECT_ROOT/docs/doom.js"
rm -f "$PROJECT_ROOT/docs/doom.wasm"
rm -f "$PROJECT_ROOT/docs/doom.data"
rm -f "$PROJECT_ROOT/docs/index.html"
rm -f "$PROJECT_ROOT/docs/app.js"
rm -f "$PROJECT_ROOT/docs/style.css"

echo "Clean completed!"
