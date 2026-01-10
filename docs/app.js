/**
 * app.js - DOOM WebAssembly Application
 * 
 * Handles:
 * - WASM module loading and initialization
 * - Canvas rendering from DOOM's screen buffer
 * - Keyboard input handling (PC)
 * - Touch/virtual joystick controls (mobile)
 * - WAD file loading and replacement
 * - UI state management
 * 
 * Note: This version works with non-modularized emscripten output.
 * The DOOM main() function runs automatically when the script loads.
 */

'use strict';

// =============================================================================
// CONSTANTS
// =============================================================================

const DOOM_SCREEN_WIDTH = 320;
const DOOM_SCREEN_HEIGHT = 200;

// DOOM key codes (must match web_platform.h)
const DOOM_KEYS = {
    RIGHTARROW: 0xae,
    LEFTARROW: 0xac,
    UPARROW: 0xad,
    DOWNARROW: 0xaf,
    STRAFE_L: 0xa0,
    STRAFE_R: 0xa1,
    USE: 0xa2,
    FIRE: 0xa3,
    ESCAPE: 27,
    ENTER: 13,
    TAB: 9,
    RSHIFT: 0xb6,
    RCTRL: 0x9d,
    RALT: 0xb8,
    F1: 0xbb,
    F2: 0xbc,
    F3: 0xbd,
    F4: 0xbe,
    F5: 0xbf,
    F6: 0xc0,
    F7: 0xc1,
    F8: 0xc2,
    F9: 0xc3,
    F10: 0xc4,
    F11: 0xd7,
    F12: 0xd8,
    BACKSPACE: 0x7f,
    PAUSE: 0xff,
    EQUALS: 0x3d,
    MINUS: 0x2d
};

// Keyboard mapping: browser keyCode/key -> DOOM key
const KEY_MAP = {
    // Arrow keys
    'ArrowUp': DOOM_KEYS.UPARROW,
    'ArrowDown': DOOM_KEYS.DOWNARROW,
    'ArrowLeft': DOOM_KEYS.LEFTARROW,
    'ArrowRight': DOOM_KEYS.RIGHTARROW,
    // WASD
    'KeyW': DOOM_KEYS.UPARROW,
    'KeyS': DOOM_KEYS.DOWNARROW,
    'KeyA': DOOM_KEYS.LEFTARROW,
    'KeyD': DOOM_KEYS.RIGHTARROW,
    // Action keys
    'Space': DOOM_KEYS.USE,
    'KeyE': DOOM_KEYS.USE,
    'ControlLeft': DOOM_KEYS.FIRE,
    'ControlRight': DOOM_KEYS.FIRE,
    'ShiftLeft': DOOM_KEYS.RSHIFT,
    'ShiftRight': DOOM_KEYS.RSHIFT,
    'AltLeft': DOOM_KEYS.RALT,
    'AltRight': DOOM_KEYS.RALT,
    // Menu/navigation
    'Escape': DOOM_KEYS.ESCAPE,
    'Enter': DOOM_KEYS.ENTER,
    'Tab': DOOM_KEYS.TAB,
    'Backspace': DOOM_KEYS.BACKSPACE,
    // Function keys
    'F1': DOOM_KEYS.F1,
    'F2': DOOM_KEYS.F2,
    'F3': DOOM_KEYS.F3,
    'F4': DOOM_KEYS.F4,
    'F5': DOOM_KEYS.F5,
    'F6': DOOM_KEYS.F6,
    'F7': DOOM_KEYS.F7,
    'F8': DOOM_KEYS.F8,
    'F9': DOOM_KEYS.F9,
    'F10': DOOM_KEYS.F10,
    'F11': DOOM_KEYS.F11,
    'F12': DOOM_KEYS.F12,
    // Other
    'Equal': DOOM_KEYS.EQUALS,
    'Minus': DOOM_KEYS.MINUS,
    // Number keys and letters for weapons/cheats
    'Digit1': 49,
    'Digit2': 50,
    'Digit3': 51,
    'Digit4': 52,
    'Digit5': 53,
    'Digit6': 54,
    'Digit7': 55,
    'Digit8': 56,
    'Digit9': 57,
    'Digit0': 48,
    // Lowercase letters
    'KeyQ': 113,
    'KeyR': 114,
    'KeyT': 116,
    'KeyY': 121,
    'KeyU': 117,
    'KeyI': 105,
    'KeyO': 111,
    'KeyP': 112,
    'KeyF': 102,
    'KeyG': 103,
    'KeyH': 104,
    'KeyJ': 106,
    'KeyK': 107,
    'KeyL': 108,
    'KeyZ': 122,
    'KeyX': 120,
    'KeyC': 99,
    'KeyV': 118,
    'KeyB': 98,
    'KeyN': 110,
    'KeyM': 109
};

// =============================================================================
// GLOBAL STATE
// =============================================================================

let canvas = null;          // Game canvas
let ctx = null;             // Canvas 2D context
let imageData = null;       // ImageData for rendering
let doomInitialized = false;
let gameStarted = false;
let renderLoopId = null;

// Track pressed keys to avoid duplicates
const pressedKeys = new Set();

// Mobile control state
let isMobile = false;
let joystickActive = false;
let joystickPointerId = null;
let joystickStartX = 0;
let joystickStartY = 0;
let currentJoystickKeys = new Set();

// Active touch buttons (pointerId -> buttonId)
const activeTouchButtons = new Map();

// =============================================================================
// UTILITY FUNCTIONS
// =============================================================================

/**
 * Get the base URL for loading resources.
 * Handles GitHub Pages subpath deployment.
 */
function getBaseUrl() {
    const path = window.location.pathname;
    // If running from a subpath (e.g., /repo-name/), include it
    // Remove trailing file name if present
    const basePath = path.substring(0, path.lastIndexOf('/') + 1) || '/';
    return window.location.origin + basePath;
}

/**
 * Show an error message to the user.
 */
function showError(message) {
    console.error('[DOOM]', message);
    const errorEl = document.getElementById('error');
    if (errorEl) {
        errorEl.textContent = message;
        errorEl.classList.remove('hidden');
    }
    const statusEl = document.getElementById('status');
    if (statusEl) {
        statusEl.classList.add('hidden');
    }
}

/**
 * Update status message.
 */
function showStatus(message) {
    console.log('[DOOM]', message);
    const statusEl = document.getElementById('status');
    if (statusEl) {
        statusEl.textContent = message;
        statusEl.classList.remove('hidden');
        statusEl.classList.add('loading');
    }
}

/**
 * Hide status message.
 */
function hideStatus() {
    const statusEl = document.getElementById('status');
    if (statusEl) {
        statusEl.classList.add('hidden');
        statusEl.classList.remove('loading');
    }
}

/**
 * Detect if running on a mobile device.
 */
function detectMobile() {
    return /Android|webOS|iPhone|iPad|iPod|BlackBerry|IEMobile|Opera Mini/i.test(navigator.userAgent)
        || (navigator.maxTouchPoints && navigator.maxTouchPoints > 2);
}

/**
 * Calculate optimal canvas size based on viewport.
 */
function calculateCanvasSize() {
    const viewportWidth = window.innerWidth;
    const viewportHeight = window.innerHeight;
    
    let availableHeight = viewportHeight;
    
    // On mobile, reserve space for controls at the bottom
    if (isMobile) {
        availableHeight -= 170; // Space for joystick/buttons
    }
    
    // Calculate integer scale factor
    const scaleX = Math.floor(viewportWidth / DOOM_SCREEN_WIDTH);
    const scaleY = Math.floor(availableHeight / DOOM_SCREEN_HEIGHT);
    const scale = Math.max(1, Math.min(scaleX, scaleY));
    
    return {
        width: DOOM_SCREEN_WIDTH * scale,
        height: DOOM_SCREEN_HEIGHT * scale,
        scale: scale
    };
}

// =============================================================================
// CANVAS RENDERING
// =============================================================================

/**
 * Initialize the canvas for rendering.
 */
function initCanvas() {
    canvas = document.getElementById('doom-canvas');
    if (!canvas) {
        showError('Canvas element not found');
        return false;
    }
    
    // Set internal resolution
    canvas.width = DOOM_SCREEN_WIDTH;
    canvas.height = DOOM_SCREEN_HEIGHT;
    
    // Get 2D context with fallback for iOS Safari compatibility
    // iOS Safari may return null when desynchronized option is used
    ctx = canvas.getContext('2d', {
        alpha: false,
        desynchronized: true,
        willReadFrequently: false
    });
    
    // Fallback: try without desynchronized option for iOS Safari compatibility
    if (!ctx) {
        console.log('[DOOM] Falling back to standard canvas context (iOS Safari compatibility)');
        ctx = canvas.getContext('2d', {
            alpha: false
        });
    }
    
    // Final fallback: basic context request
    if (!ctx) {
        console.log('[DOOM] Falling back to basic canvas context');
        ctx = canvas.getContext('2d');
    }
    
    if (!ctx) {
        showError('Failed to get canvas 2D context');
        return false;
    }
    
    // Disable image smoothing for pixel-perfect rendering
    ctx.imageSmoothingEnabled = false;
    ctx.webkitImageSmoothingEnabled = false;
    ctx.mozImageSmoothingEnabled = false;
    ctx.msImageSmoothingEnabled = false;
    
    // Create ImageData for rendering
    imageData = ctx.createImageData(DOOM_SCREEN_WIDTH, DOOM_SCREEN_HEIGHT);
    
    // Set display size
    resizeCanvas();
    
    return true;
}

/**
 * Resize canvas to fit viewport.
 */
function resizeCanvas() {
    if (!canvas) return;
    
    const size = calculateCanvasSize();
    canvas.style.width = size.width + 'px';
    canvas.style.height = size.height + 'px';
}

/**
 * Render a frame from DOOM's screen buffer to the canvas.
 */
function renderFrame() {
    if (!ctx || !imageData || typeof Module === 'undefined') return;
    
    // Check if DOOM is initialized
    if (!Module._web_is_doom_initialized || !Module._web_is_doom_initialized()) {
        return;
    }
    
    // Get screen buffer pointer
    const bufferPtr = Module._web_get_screen_buffer_ptr();
    if (!bufferPtr) return;
    
    // Get buffer as Uint8Array view
    const screenWidth = Module._web_get_screen_w();
    const screenHeight = Module._web_get_screen_h();
    const bufferSize = screenWidth * screenHeight * 4;
    
    const buffer = new Uint8Array(Module.HEAPU8.buffer, bufferPtr, bufferSize);
    
    // Copy to ImageData (DOOM uses BGRA, Canvas uses RGBA)
    const pixels = imageData.data;
    for (let i = 0; i < bufferSize; i += 4) {
        pixels[i]     = buffer[i + 2]; // R <- B
        pixels[i + 1] = buffer[i + 1]; // G <- G
        pixels[i + 2] = buffer[i];     // B <- R
        pixels[i + 3] = 255;           // A
    }
    
    // Draw to canvas
    ctx.putImageData(imageData, 0, 0);
}

/**
 * Main render loop.
 */
function renderLoop() {
    renderFrame();
    renderLoopId = requestAnimationFrame(renderLoop);
}

// =============================================================================
// INPUT HANDLING
// =============================================================================

/**
 * Send a key event to DOOM.
 */
function sendKeyEvent(doomKey, pressed) {
    if (typeof Module === 'undefined' || !Module._web_push_key_event) return;
    Module._web_push_key_event(doomKey, pressed ? 1 : 0);
}

/**
 * Handle keyboard events.
 */
function handleKeyDown(event) {
    // Don't handle if target is an input element
    if (event.target.tagName === 'INPUT' || event.target.tagName === 'TEXTAREA') return;
    
    const code = event.code;
    const doomKey = KEY_MAP[code];
    
    if (doomKey !== undefined) {
        // Prevent default browser behavior
        event.preventDefault();
        
        // Only send if not already pressed (avoid key repeat)
        if (!pressedKeys.has(code)) {
            pressedKeys.add(code);
            sendKeyEvent(doomKey, true);
        }
    }
}

function handleKeyUp(event) {
    const code = event.code;
    const doomKey = KEY_MAP[code];
    
    if (doomKey !== undefined) {
        event.preventDefault();
        pressedKeys.delete(code);
        sendKeyEvent(doomKey, false);
    }
}

/**
 * Clear all pressed keys (useful when losing focus).
 */
function clearAllKeys() {
    for (const code of pressedKeys) {
        const doomKey = KEY_MAP[code];
        if (doomKey !== undefined) {
            sendKeyEvent(doomKey, false);
        }
    }
    pressedKeys.clear();
    
    // Clear joystick keys
    for (const key of currentJoystickKeys) {
        sendKeyEvent(key, false);
    }
    currentJoystickKeys.clear();
}

/**
 * Initialize keyboard event listeners.
 */
function initKeyboardInput() {
    document.addEventListener('keydown', handleKeyDown, { passive: false });
    document.addEventListener('keyup', handleKeyUp, { passive: false });
    
    // Clear keys when window loses focus
    window.addEventListener('blur', clearAllKeys);
    
    // Prevent context menu on right-click
    if (canvas) {
        canvas.addEventListener('contextmenu', e => e.preventDefault());
    }
}

// =============================================================================
// MOBILE TOUCH CONTROLS
// =============================================================================

/**
 * Initialize mobile touch controls.
 */
function initMobileControls() {
    isMobile = detectMobile();
    
    const mobileControls = document.getElementById('mobile-controls');
    const menuButton = document.getElementById('menu-button');
    
    if (isMobile) {
        if (mobileControls) mobileControls.classList.remove('hidden');
        if (menuButton) menuButton.classList.remove('hidden');
        
        initJoystick();
        initActionButtons();
        initMenuButton();
        initEnterButton();
    }
}

/**
 * Initialize virtual joystick.
 */
function initJoystick() {
    const joystickArea = document.getElementById('joystick-area');
    const joystickBase = document.getElementById('joystick-base');
    const joystickStick = document.getElementById('joystick-stick');
    
    if (!joystickArea || !joystickBase || !joystickStick) return;
    
    const maxDistance = 40; // Maximum joystick displacement
    const threshold = 15;   // Dead zone threshold
    
    function updateJoystick(clientX, clientY) {
        const rect = joystickBase.getBoundingClientRect();
        const centerX = rect.left + rect.width / 2;
        const centerY = rect.top + rect.height / 2;
        
        let dx = clientX - centerX;
        let dy = clientY - centerY;
        
        // Limit to max distance
        const distance = Math.sqrt(dx * dx + dy * dy);
        if (distance > maxDistance) {
            dx = (dx / distance) * maxDistance;
            dy = (dy / distance) * maxDistance;
        }
        
        // Update stick position
        joystickStick.style.transform = `translate(${dx}px, ${dy}px)`;
        
        // Determine which keys to press/release
        const newKeys = new Set();
        
        if (distance > threshold) {
            // Up (negative Y)
            if (dy < -threshold) newKeys.add(DOOM_KEYS.UPARROW);
            // Down (positive Y)
            if (dy > threshold) newKeys.add(DOOM_KEYS.DOWNARROW);
            // Left (negative X)
            if (dx < -threshold) newKeys.add(DOOM_KEYS.LEFTARROW);
            // Right (positive X)
            if (dx > threshold) newKeys.add(DOOM_KEYS.RIGHTARROW);
        }
        
        // Release keys that are no longer active
        for (const key of currentJoystickKeys) {
            if (!newKeys.has(key)) {
                sendKeyEvent(key, false);
            }
        }
        
        // Press new keys
        for (const key of newKeys) {
            if (!currentJoystickKeys.has(key)) {
                sendKeyEvent(key, true);
            }
        }
        
        currentJoystickKeys = newKeys;
    }
    
    function resetJoystick() {
        joystickStick.style.transform = 'translate(0, 0)';
        
        // Release all joystick keys
        for (const key of currentJoystickKeys) {
            sendKeyEvent(key, false);
        }
        currentJoystickKeys.clear();
    }
    
    // Touch/pointer events
    joystickArea.addEventListener('pointerdown', (e) => {
        if (joystickActive) return;
        
        e.preventDefault();
        joystickActive = true;
        joystickPointerId = e.pointerId;
        joystickArea.setPointerCapture(e.pointerId);
        
        updateJoystick(e.clientX, e.clientY);
    }, { passive: false });
    
    joystickArea.addEventListener('pointermove', (e) => {
        if (!joystickActive || e.pointerId !== joystickPointerId) return;
        
        e.preventDefault();
        updateJoystick(e.clientX, e.clientY);
    }, { passive: false });
    
    joystickArea.addEventListener('pointerup', (e) => {
        if (e.pointerId !== joystickPointerId) return;
        
        e.preventDefault();
        joystickActive = false;
        joystickPointerId = null;
        resetJoystick();
    }, { passive: false });
    
    joystickArea.addEventListener('pointercancel', (e) => {
        if (e.pointerId !== joystickPointerId) return;
        
        joystickActive = false;
        joystickPointerId = null;
        resetJoystick();
    }, { passive: false });
}

/**
 * Initialize action buttons.
 */
function initActionButtons() {
    const buttons = [
        { id: 'btn-fire', key: DOOM_KEYS.FIRE },
        { id: 'btn-use', key: DOOM_KEYS.USE, alsoSendEnter: true },
        { id: 'btn-run', key: DOOM_KEYS.RSHIFT },
        { id: 'btn-strafe', key: DOOM_KEYS.RALT }
    ];
    
    buttons.forEach(({ id, key, alsoSendEnter }) => {
        const btn = document.getElementById(id);
        if (!btn) return;
        
        btn.addEventListener('pointerdown', (e) => {
            e.preventDefault();
            btn.setPointerCapture(e.pointerId);
            btn.classList.add('pressed');
            activeTouchButtons.set(e.pointerId, id);
            sendKeyEvent(key, true);
            // Also send ENTER for menu selection compatibility
            if (alsoSendEnter) {
                sendKeyEvent(DOOM_KEYS.ENTER, true);
            }
        }, { passive: false });
        
        btn.addEventListener('pointerup', (e) => {
            e.preventDefault();
            btn.classList.remove('pressed');
            activeTouchButtons.delete(e.pointerId);
            sendKeyEvent(key, false);
            // Also release ENTER
            if (alsoSendEnter) {
                sendKeyEvent(DOOM_KEYS.ENTER, false);
            }
        }, { passive: false });
        
        btn.addEventListener('pointercancel', (e) => {
            btn.classList.remove('pressed');
            activeTouchButtons.delete(e.pointerId);
            sendKeyEvent(key, false);
            // Also release ENTER
            if (alsoSendEnter) {
                sendKeyEvent(DOOM_KEYS.ENTER, false);
            }
        }, { passive: false });
    });
}

/**
 * Initialize menu button.
 */
function initMenuButton() {
    const menuButton = document.getElementById('menu-button');
    if (!menuButton) return;
    
    menuButton.addEventListener('click', () => {
        sendKeyEvent(DOOM_KEYS.ESCAPE, true);
        setTimeout(() => sendKeyEvent(DOOM_KEYS.ESCAPE, false), 50);
    });
}

/**
 * Initialize ENTER button for menu navigation on mobile.
 */
function initEnterButton() {
    const enterButton = document.getElementById('btn-enter');
    if (!enterButton) return;
    
    // Show the button on mobile
    enterButton.classList.add('mobile-visible');
    
    enterButton.addEventListener('pointerdown', (e) => {
        e.preventDefault();
        enterButton.setPointerCapture(e.pointerId);
        enterButton.classList.add('pressed');
        sendKeyEvent(DOOM_KEYS.ENTER, true);
    }, { passive: false });
    
    enterButton.addEventListener('pointerup', (e) => {
        e.preventDefault();
        enterButton.classList.remove('pressed');
        sendKeyEvent(DOOM_KEYS.ENTER, false);
    }, { passive: false });
    
    enterButton.addEventListener('pointercancel', (e) => {
        enterButton.classList.remove('pressed');
        sendKeyEvent(DOOM_KEYS.ENTER, false);
    }, { passive: false });
}

// =============================================================================
// WAD FILE HANDLING
// =============================================================================

/**
 * Load a WAD file into the virtual filesystem.
 */
async function loadWadFile(file) {
    showStatus('Loading WAD file...');
    
    try {
        if (typeof Module === 'undefined' || !Module.FS) {
            showError('DOOM not yet initialized');
            return false;
        }
        
        const buffer = await file.arrayBuffer();
        const data = new Uint8Array(buffer);
        
        // Ensure /wad directory exists
        try {
            Module.FS.mkdir('/wad');
        } catch (e) {
            // Directory may already exist
        }
        
        // Write file to virtual filesystem
        Module.FS.writeFile('/wad/iwad.wad', data);
        
        showStatus('WAD loaded! Restart to use the new WAD.');
        return true;
    } catch (error) {
        showError('Failed to load WAD file: ' + error.message);
        return false;
    }
}

/**
 * Initialize WAD file input handlers.
 */
function initWadInputs() {
    const wadInputs = [
        document.getElementById('wad-input'),
        document.getElementById('wad-input-menu')
    ];
    
    wadInputs.forEach(input => {
        if (!input) return;
        
        input.addEventListener('change', async (e) => {
            const file = e.target.files[0];
            if (!file) return;
            
            // Check file extension
            if (!file.name.toLowerCase().endsWith('.wad')) {
                showError('Please select a WAD file');
                return;
            }
            
            await loadWadFile(file);
        });
    });
}

// =============================================================================
// MODULE LOADING
// =============================================================================

/**
 * Configure the Module object before DOOM loads.
 */
function setupModule() {
    const baseUrl = getBaseUrl();
    
    // Configure the global Module object
    window.Module = {
        // Locate WASM and data files
        locateFile: (path) => {
            return baseUrl + path;
        },
        
        // Print output
        print: (text) => {
            console.log('[DOOM]', text);
        },
        
        // Print errors
        printErr: (text) => {
            console.error('[DOOM ERROR]', text);
        },
        
        // Called when module is ready
        onRuntimeInitialized: () => {
            console.log('[DOOM] Runtime initialized');
            doomInitialized = true;
            hideStatus();
            
            // Start rendering once DOOM is initialized
            if (!renderLoopId) {
                renderLoop();
            }
            
            // Show game screen
            showGameScreen();
        },
        
        // Don't exit on abort
        onAbort: (what) => {
            showError('DOOM aborted: ' + what);
        }
    };
}

/**
 * Load the DOOM script.
 */
function loadDoomScript() {
    showStatus('Loading DOOM...');
    
    const baseUrl = getBaseUrl();
    const script = document.createElement('script');
    script.src = baseUrl + 'doom.js';
    script.async = true;
    
    script.onerror = () => {
        showError('Failed to load doom.js - check that build was successful');
    };
    
    document.body.appendChild(script);
}

// =============================================================================
// GAME LIFECYCLE
// =============================================================================

/**
 * Show the start screen.
 */
function showStartScreen() {
    const startScreen = document.getElementById('start-screen');
    const gameScreen = document.getElementById('game-screen');
    const menuOverlay = document.getElementById('menu-overlay');
    
    if (startScreen) startScreen.classList.remove('hidden');
    if (gameScreen) gameScreen.classList.add('hidden');
    if (menuOverlay) menuOverlay.classList.add('hidden');
}

/**
 * Show the game screen.
 */
function showGameScreen() {
    const startScreen = document.getElementById('start-screen');
    const gameScreen = document.getElementById('game-screen');
    
    if (startScreen) startScreen.classList.add('hidden');
    if (gameScreen) gameScreen.classList.remove('hidden');
    
    // Focus canvas
    setTimeout(() => {
        if (canvas) canvas.focus();
    }, 100);
}

/**
 * Start the game.
 */
function startGame() {
    if (gameStarted) return;
    gameStarted = true;
    
    showStatus('Starting DOOM...');
    
    // Initialize canvas if needed
    if (!canvas) {
        if (!initCanvas()) return;
    }
    
    // Setup module and load DOOM
    setupModule();
    loadDoomScript();
}

/**
 * Restart the game (reload page).
 */
function restartGame() {
    window.location.reload();
}

// =============================================================================
// MENU HANDLING
// =============================================================================

function initMenu() {
    const menuOverlay = document.getElementById('menu-overlay');
    const resumeButton = document.getElementById('resume-button');
    const restartButton = document.getElementById('restart-button');
    
    if (resumeButton) {
        resumeButton.addEventListener('click', () => {
            if (menuOverlay) menuOverlay.classList.add('hidden');
            if (canvas) canvas.focus();
        });
    }
    
    if (restartButton) {
        restartButton.addEventListener('click', restartGame);
    }
}

// =============================================================================
// INITIALIZATION
// =============================================================================

/**
 * Initialize the application.
 */
function init() {
    console.log('[DOOM] Initializing...');
    
    // Detect mobile
    isMobile = detectMobile();
    console.log('[DOOM] Mobile device:', isMobile);
    
    // Initialize canvas
    if (!initCanvas()) {
        return;
    }
    
    // Handle window resize
    window.addEventListener('resize', () => {
        resizeCanvas();
    });
    
    // Initialize keyboard input
    initKeyboardInput();
    
    // Initialize mobile controls
    initMobileControls();
    
    // Initialize WAD file inputs
    initWadInputs();
    
    // Initialize menu
    initMenu();
    
    // Show start screen
    showStartScreen();
    
    // Set up start button
    const startButton = document.getElementById('start-button');
    if (startButton) {
        startButton.addEventListener('click', () => {
            startGame();
        });
    }
}

// Start when DOM is ready
if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', init);
} else {
    init();
}
