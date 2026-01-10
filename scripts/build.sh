#!/bin/bash
# build.sh - Build DOOM WebAssembly
#
# Prerequisites:
#   - Emscripten SDK (emsdk) installed and activated
#   - Run: source /path/to/emsdk/emsdk_env.sh
#   - Or install via apt: sudo apt-get install emscripten
#
# Usage:
#   ./scripts/build.sh

set -e

# Color output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

echo -e "${GREEN}=== DOOM WebAssembly Build ===${NC}"

# Check for emcc
if ! command -v emcc &> /dev/null; then
    echo -e "${RED}Error: emcc not found!${NC}"
    echo "Please install Emscripten:"
    echo "  Option 1: apt: sudo apt-get install emscripten"
    echo "  Option 2: emsdk:"
    echo "    git clone https://github.com/emscripten-core/emsdk.git"
    echo "    cd emsdk && ./emsdk install latest && ./emsdk activate latest"
    echo "    source emsdk_env.sh"
    exit 1
fi

echo -e "${GREEN}Using emcc: $(which emcc)${NC}"
emcc --version | head -1

# Get script directory and project root
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"

# Directory paths
SRC_DIR="$PROJECT_ROOT/src"
WEB_DIR="$PROJECT_ROOT/web"
DOOMGENERIC_DIR="$PROJECT_ROOT/third_party/doomgeneric/doomgeneric"
ASSETS_DIR="$PROJECT_ROOT/assets"
BUILD_DIR="$PROJECT_ROOT/build"
DOCS_DIR="$PROJECT_ROOT/docs"

echo -e "${GREEN}Project root: $PROJECT_ROOT${NC}"

# Create build and output directories
mkdir -p "$BUILD_DIR"
mkdir -p "$DOCS_DIR"

# Apply patch to fix true/false redefinition conflict with Emscripten
echo -e "${GREEN}Applying patches to doomgeneric...${NC}"
DOOMTYPE_FILE="$DOOMGENERIC_DIR/doomtype.h"
if [ -f "$DOOMTYPE_FILE" ]; then
    # Check if patch is already applied
    if ! grep -q "#undef true" "$DOOMTYPE_FILE"; then
        echo "Patching doomtype.h to fix true/false macro conflicts..."
        sed -i '/typedef enum/i \
// Undefine true\/false if they are already defined as macros (e.g., by stdbool.h or Emscripten)\
#ifdef true\
#undef true\
#endif\
#ifdef false\
#undef false\
#endif\
' "$DOOMTYPE_FILE"
        echo -e "${GREEN}Patch applied successfully${NC}"
    else
        echo "Patch already applied"
    fi
fi

# Patch i_sound.c to exclude SDL_mixer.h for Emscripten builds
I_SOUND_FILE="$DOOMGENERIC_DIR/i_sound.c"
if [ -f "$I_SOUND_FILE" ]; then
    if ! grep -q "__EMSCRIPTEN__" "$I_SOUND_FILE"; then
        echo "Patching i_sound.c to exclude SDL_mixer.h for Emscripten..."
        sed -i 's/#if defined(FEATURE_SOUND) && !defined(__DJGPP__)/#if defined(FEATURE_SOUND) \&\& !defined(__DJGPP__) \&\& !defined(__EMSCRIPTEN__)/' "$I_SOUND_FILE"
        echo -e "${GREEN}i_sound.c patch applied successfully${NC}"
    else
        echo "i_sound.c patch already applied"
    fi
fi

# Check for WAD file
WAD_FILE="$ASSETS_DIR/freedoom/iwad.wad"
if [ ! -f "$WAD_FILE" ]; then
    echo -e "${YELLOW}WAD file not found at $WAD_FILE${NC}"
    echo "Attempting to download FreeDoom..."
    
    mkdir -p "$ASSETS_DIR/freedoom"
    cd "$ASSETS_DIR/freedoom"
    
    wget -q https://github.com/freedoom/freedoom/releases/download/v0.13.0/freedoom-0.13.0.zip
    unzip -q freedoom-0.13.0.zip
    cp freedoom-0.13.0/freedoom1.wad iwad.wad
    rm -rf freedoom-0.13.0 freedoom-0.13.0.zip
    
    cd "$PROJECT_ROOT"
    
    if [ ! -f "$WAD_FILE" ]; then
        echo -e "${RED}Error: Failed to obtain WAD file${NC}"
        exit 1
    fi
    echo -e "${GREEN}FreeDoom downloaded successfully${NC}"
fi

# Source files from doomgeneric
DOOM_SOURCES=$(find "$DOOMGENERIC_DIR" -maxdepth 1 -name "*.c" \
    ! -name "doomgeneric_*.c" \
    ! -name "i_sdl*.c" \
    ! -name "i_allegro*.c" \
    -printf "%p ")

# Our platform source files (including sound module)
PLATFORM_SOURCES="$SRC_DIR/doomgeneric_web.c $SRC_DIR/web_input_queue.c $SRC_DIR/i_websound.c"

echo -e "${GREEN}Compiling DOOM...${NC}"

# Build without MODULARIZE for simpler integration
# Main runs automatically when the script is loaded
# FEATURE_SOUND enables the sound system
emcc -O2 \
    -DDOOMGENERIC_RESX=320 \
    -DDOOMGENERIC_RESY=200 \
    -DFEATURE_SOUND=1 \
    -I"$DOOMGENERIC_DIR" \
    -I"$SRC_DIR" \
    -sALLOW_MEMORY_GROWTH=1 \
    -sINITIAL_MEMORY=67108864 \
    -sUSE_PTHREADS=0 \
    -sUSE_SDL=2 \
    -sEXIT_RUNTIME=0 \
    -sEXPORTED_FUNCTIONS='["_web_push_key_event","_web_has_key_event","_web_get_screen_buffer_ptr","_web_get_screen_w","_web_get_screen_h","_web_is_doom_initialized","_web_clear_input"]' \
    -sEXPORTED_RUNTIME_METHODS='["ccall","cwrap","FS"]' \
    -sFORCE_FILESYSTEM=1 \
    -sERROR_ON_UNDEFINED_SYMBOLS=0 \
    -Wl,--no-gc-sections \
    --preload-file "$WAD_FILE@/wad/iwad.wad" \
    -o "$BUILD_DIR/doom.js" \
    $DOOM_SOURCES $PLATFORM_SOURCES

echo -e "${GREEN}Build completed!${NC}"

# Copy files to docs
echo -e "${GREEN}Copying files to docs/...${NC}"

cp "$BUILD_DIR/doom.js" "$DOCS_DIR/"
cp "$BUILD_DIR/doom.wasm" "$DOCS_DIR/"
cp "$BUILD_DIR/doom.data" "$DOCS_DIR/"
cp "$WEB_DIR/index.html" "$DOCS_DIR/"
cp "$WEB_DIR/app.js" "$DOCS_DIR/"
cp "$WEB_DIR/style.css" "$DOCS_DIR/"

# Create .nojekyll for GitHub Pages
touch "$DOCS_DIR/.nojekyll"

echo -e "${GREEN}=== Build Successful ===${NC}"
echo ""
echo "Output files in: $DOCS_DIR/"
ls -lh "$DOCS_DIR/"
echo ""
echo "To test locally:"
echo "  cd $DOCS_DIR && python3 -m http.server 8080"
echo "  Open http://localhost:8080 in your browser"
