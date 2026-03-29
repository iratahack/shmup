#ifndef SHMUP_H
#define SHMUP_H

#include <stdint.h>
#include "SMSlib.h"

// Sprite dimensions
#define SPRITE_WIDTH 32
#define SPRITE_HEIGHT 32

// Ship movement speeds (now used as max velocity)
#define SHIP_X_SPEED 2
#define SHIP_Y_SPEED 2
#define SHIP_X_SPEED_FAST (SHIP_X_SPEED * 2)
#define SHIP_Y_SPEED_FAST (SHIP_Y_SPEED * 2)

// Ship acceleration/deceleration (fixed-point with 4x scale factor for 0.25 increments)
#define SHIP_ACCEL 1        // 0.25 pixels/frame² (1/4 with scale)
#define SHIP_DECEL 2        // 0.5 pixels/frame² (2/4 with scale)
#define VELOCITY_SCALE 4    // Divisor for fixed-point math

// Input mechanics
#define DOUBLE_TAP_WINDOW 20

// Projectile system
#define MAX_MISSILE 5
#define MISSILE_SPEED 8

// Fuel system
#define MAX_FUEL 100
#define FUEL_BURN_NORMAL_FRAMES 60  // 1 fuel per second at 60 Hz
#define FUEL_BURN_DOUBLE_FRAMES 20  // 3 fuel per 60 frames = 3 per second at 60 Hz
#define FUEL_DIGIT_BASE_TILE 0x126  // Start of digit tiles in sprite space
#define FUEL_DIGIT_TILE_STRIDE 2    // Spacing between consecutive digit tiles (reserved space)

// Platform-specific color macros
#ifdef TARGET_GG
#define SET_FIRE_COLOR_PRESSED() GG_setSpritePaletteColor(1, RGB(15, 15, 15))
#define SET_FIRE_COLOR_RELEASED() GG_setSpritePaletteColor(1, RGB(15, 0, 0))
#else
#define SET_FIRE_COLOR_PRESSED() SMS_setSpritePaletteColor(1, 0x3f)
#define SET_FIRE_COLOR_RELEASED() SMS_setSpritePaletteColor(1, 0x10)
#endif

// Screen dimensions
#ifdef TARGET_GG
// Game Gear visible screen: 160x144
#define SCREEN_WIDTH 160
#define SCREEN_HEIGHT 144
// GG tilemap window is offset 6 columns right and 3 rows down from the VDP map origin
#define TEXT_X_OFFSET 6
#define TEXT_Y_OFFSET 3
#else
// Master System screen: 256x192
#define SCREEN_WIDTH 256
#define SCREEN_HEIGHT 192
#define TEXT_X_OFFSET 0
#define TEXT_Y_OFFSET 0
#endif

// Pixel offsets for the visible area (tile offsets * 8)
#define SCREEN_X_OFFSET (TEXT_X_OFFSET * 8)
#define SCREEN_Y_OFFSET (TEXT_Y_OFFSET * 8)

// SMS_setBGScrollY takes unsigned char, but the VDP tilemap is 224px tall (not 256),
// so negative int8_t values must not be cast directly — use modular reduction instead.
#ifdef TARGET_GG
#define SET_SCROLL_Y(y) SMS_setBGScrollY((uint8_t)((y) < 0 ? 224 + (y) : (y)))
#endif

// Missile structure
typedef struct Missile
{
    uint8_t spriteID;
    uint8_t x;
    uint8_t y;
#ifdef TARGET_GG
    uint8_t spawnX;         // screen X at time of firing
    int8_t capturedScrollX; // scrollX at time of firing
    int8_t capturedScrollY; // scrollY at last frame (incremental delta tracking)
#endif
} Missile;

// External symbol declarations
extern uint8_t SpriteNextFree;
extern uint8_t SpriteTableY[];
extern uint8_t SpriteTableXN[];
extern const uint8_t spritePalette[];
extern const uint8_t shipSprite[];
extern const uint8_t leftShip[];
extern const uint8_t rightShip[];
extern const uint8_t missile[];
extern uint8_t timer;  // Declared in sms_crt0

#endif // SHMUP_H
