#include <sms.h>
#include <stdio.h>
#include <intrinsic.h>
#include <stdint.h>
#include "SMSlib.h"
#include "shmup.h"

static const uint8_t missileMetaSprite[] = {0, 0, 0x24,
                                            14, 0, 0x24,
                                            METASPRITE_END};
static const uint8_t shipMetaSprite[] = {8, 0, 0x00,
                                         16, 0, 0x02,
                                         0, 16, 0x04,
                                         8, 16, 0x06,
                                         16, 16, 0x08,
                                         24, 16, 0x0a,
                                         METASPRITE_END};
static const uint8_t shipTilesCenter[] = {0x00, 0x02, 0x04, 0x06, 0x08, 0x0a, 0xff};
static const uint8_t shipTilesLeft[] = {0x0c, 0x0e, 0x10, 0x12, 0x14, 0x16, 0xff};
static const uint8_t shipTilesRight[] = {0x18, 0x1a, 0x1c, 0x1e, 0x20, 0x22, 0xff};

#ifdef TARGET_GG
// GG palettes are 16 entries of 12-bit color (format: ----BBBBGGGGRRRR, 4 bits per channel).
// These mirror the SMS palette below, scaled from 2-bit (0-3) to 4-bit (0-15) per channel.
static const int16_t pal1[] = {
    RGB(0, 0, 0), RGB(15, 0, 0), RGB(0, 10, 0), RGB(0, 10, 10),
    RGB(10, 0, 0), RGB(10, 0, 10), RGB(10, 10, 0), RGB(10, 10, 10),
    RGB(5, 5, 5), RGB(5, 5, 15), RGB(5, 15, 5), RGB(5, 15, 15),
    RGB(15, 5, 5), RGB(15, 5, 15), RGB(15, 15, 5), RGB(15, 15, 15)};
#else
// SMS palettes are 16 entries of 6-bit colour (format: --BBGGRR, 2 bits per channel).
// pal1 is loaded as the BG palette; spritePalette (from the asset converter) as the sprite palette.
static const uint8_t pal1[] = {0x00, 0x03, 0x08, 0x28, 0x02, 0x22, 0x0A, 0x2A,
                               0x15, 0x35, 0x1D, 0x3D, 0x17, 0x37, 0x1F, 0x3F};
#endif

#ifdef TARGET_GG
static int8_t scrollX = 0;
static int8_t scrollY = 0;
#endif

// Load digit tiles from the default charset into sprite tile space for fuel display
static void loadDigitTilesToSpriteSpace(void)
{
    // The devkitSMS charset (1bpp monochrome) is loaded by SMS_autoSetUpTextRenderer()
    // Charset starts at ASCII 0x20 (space = 32)
    // Digits '0'-'9' are ASCII 48-57, so they're at indices (48-32)=16 through (57-32)=25
    // Each 1bpp tile is 8 bytes
    // Byte offset for digit '0' = 16 * 8 = 128
    
    extern const unsigned char devkitSMS_font__tiles__1bpp[];
    
    uint8_t digit;
    uint16_t tileIndex;
    
    // Load 10 digit tiles (0-9) from charset into sprite tile space
    // For 8x16 sprites, stride by 2 to skip odd positions: 0x126, 0x128, 0x12A, etc.
    // Each digit tile is 8 bytes and maps to a single tile index in VRAM
    for (digit = 0; digit < 10; digit++)
    {
        tileIndex = FUEL_DIGIT_BASE_TILE + (digit * FUEL_DIGIT_TILE_STRIDE);
        // Load 8x8 digit tile data from the charset to sprite tile space
        SMS_load1bppTiles(&devkitSMS_font__tiles__1bpp[128 + (digit * 8)], tileIndex, 
                          8,
                          0,
                          15);
    }
}

static void updateFuelDisplay(uint8_t fuelAmount, uint8_t sprite0, uint8_t sprite1, uint8_t sprite2)
{
    uint8_t hundreds = fuelAmount / 100;
    uint8_t tens = (fuelAmount % 100) / 10;
    uint8_t units = fuelAmount % 10;
    
    // Use double-spaced tile indices for 8x16 sprites
    SMS_updateSpriteImage(sprite0, FUEL_DIGIT_BASE_TILE + (hundreds * FUEL_DIGIT_TILE_STRIDE));
    SMS_updateSpriteImage(sprite1, FUEL_DIGIT_BASE_TILE + (tens * FUEL_DIGIT_TILE_STRIDE));
    SMS_updateSpriteImage(sprite2, FUEL_DIGIT_BASE_TILE + (units * FUEL_DIGIT_TILE_STRIDE));
}

#ifdef TARGET_GG
static inline int try_scroll_left(uint8_t speed)
{
    if (scrollX < 0x30)
    {
        scrollX += speed;
        INLINE_SMS_setBGScrollX(scrollX);
        return 1;
    }
    return 0;
}
static inline int try_scroll_right(uint8_t speed)
{
    if (scrollX > -0x30)
    {
        scrollX -= speed;
        INLINE_SMS_setBGScrollX(scrollX);
        return 1;
    }
    return 0;
}

static inline int try_scroll_up(uint8_t speed)
{
    if (scrollY > -0x18)
    {
        scrollY -= speed;
        SET_SCROLL_Y(scrollY);
        return 1;
    }
    return 0;
}
static inline int try_scroll_down(uint8_t speed)
{
    if (scrollY < 0x18)
    {
        scrollY += speed;
        SET_SCROLL_Y(scrollY);
        return 1;
    }
    return 0;
}
#endif

void main(void)
{
    // Ship sprite positioning (centered on screen)
    static uint8_t spriteX = SCREEN_X_OFFSET + (SCREEN_WIDTH - SPRITE_WIDTH) / 2;
    static uint8_t spriteY = SCREEN_Y_OFFSET + (SCREEN_HEIGHT - SPRITE_HEIGHT) / 2;
    static uint8_t shipSpriteID;  // SMSlib sprite ID for the ship
    
    // Missile management system
    static Missile missiles[MAX_MISSILE];  // Array of active/inactive missiles
    static uint8_t freeQueue[MAX_MISSILE];  // Queue of available missile slots
    static uint8_t freeHead = 0;  // Head pointer for missile allocation
    static uint8_t freeTail = 0;  // Tail pointer for missile deallocation
    static uint8_t freeCount = 0;  // Count of available missile slots
    static uint8_t i;  // Loop counter
    
    // Input handling for double-tap speed boost
    static uint8_t lastDirectionalTapFrame = 0;  // Frame of last directional input
    static uint8_t hasDirectionalTap = 0;  // Flag for detecting double-tap
    static uint8_t doubleSpeedMode = 0;  // Flag for 2x speed mode
    
    // Fuel system variables
    static uint8_t fuel = MAX_FUEL;
    static uint8_t fuelBurnCounter = 0;
    static uint8_t fuelSpriteID[3];  // Three sprite IDs for hundreds, tens, and units

    SMS_init();
    SMS_setSpriteMode(SPRITEMODE_TALL);

    // Link z88dk interrupts to SMSlib ISRs.
    // SMS_isr handles the vblank (raster) interrupt; SMS_nmi_isr handles the Pause button (NMI).
    add_raster_int(SMS_isr);
#ifndef TARGET_GG
    // GG has no NMI/Pause button.
    add_pause_int(SMS_nmi_isr);
#endif

    // Use tiles 256-511 for sprites, leaving tiles 0-255 for backgrounds/text.
    SMS_useFirstHalfTilesforSprites(0);
    // Load the built-in font into VRAM, mapping tile indices to ASCII codes (tile = char - 32).
    SMS_autoSetUpTextRenderer();

#ifdef TARGET_GG
    INLINE_SMS_setBGScrollX(scrollX);
    SET_SCROLL_Y(scrollY);
    GG_loadBGPalette(pal1);
    GG_loadSpritePalette(spritePalette);
    SMS_loadTiles(shipSprite, 0x100, 32 * 12);
    SMS_loadTiles(leftShip, 0x10c, 32 * 12);
    SMS_loadTiles(rightShip, 0x118, 32 * 12);
    SMS_loadTiles(missile, 0x124, 32 * 2);
#else
    SMS_loadBGPalette(pal1);
    SMS_loadSpritePalette(spritePalette);
    SMS_loadTiles(shipSprite, 0x100, 32 * 12);
    SMS_loadTiles(leftShip, 0x10c, 32 * 12);
    SMS_loadTiles(rightShip, 0x118, 32 * 12);
    SMS_loadTiles(missile, 0x124, 32 * 2);
#endif

    // Load digit tiles (0-9) from charset to sprite space
    loadDigitTilesToSpriteSpace();
    
    fuelSpriteID[0] = SMS_reserveSprite();  // Hundreds digit
    fuelSpriteID[1] = SMS_reserveSprite();  // Tens digit
    fuelSpriteID[2] = SMS_reserveSprite();  // Units digit

    SMS_setNextTileatXY(TEXT_X_OFFSET, TEXT_Y_OFFSET + 0);
    printf("Hello world!");

    SMS_setNextTileatXY(TEXT_X_OFFSET, TEXT_Y_OFFSET + 1);
    SMS_print("Is it working?");

    SMS_printatXY(TEXT_X_OFFSET, TEXT_Y_OFFSET + 2, "I hope so.");

    SMS_printatXY(TEXT_X_OFFSET, TEXT_Y_OFFSET + 3, "Use control pad to move sprite.");

#ifndef TARGET_GG
    // VDP type detection is SMS-only.
    SMS_setNextTileatXY(TEXT_X_OFFSET, TEXT_Y_OFFSET + 4);
    printf("VDP type: %s", SMS_VDPType() != VDP_PAL ? "NTSC" : "PAL");
#endif

    shipSpriteID = SpriteNextFree;
    SMS_addMetaSprite(spriteX, spriteY, shipMetaSprite);

    for (i = 0; i < MAX_MISSILE; i++)
    {
        missiles[i].spriteID = SMS_reserveSprite();
        SMS_updateSpriteImage(missiles[i].spriteID, 0x124);     // missile tile (top half)
        SMS_reserveSprite();                                    // reserve adjacent sprite for bottom half
        SMS_updateSpriteImage(missiles[i].spriteID + 1, 0x124); // missile tile (bottom half)

        missiles[i].y = 0xe0;                                   // Inactive
        freeQueue[i] = i;
        freeCount++;
    }
    // freeTail remains 0, pointing to the head of the free missile queue

    // Initialize fuel sprite positions (bottom right corner, 3-digit display)
    SMS_updateSpritePosition(fuelSpriteID[0], (uint8_t)(SCREEN_WIDTH + (TEXT_X_OFFSET * 8) - 24), (uint8_t)(SCREEN_HEIGHT + (TEXT_Y_OFFSET * 8)- 8));
    SMS_updateSpritePosition(fuelSpriteID[1], (uint8_t)(SCREEN_WIDTH + (TEXT_X_OFFSET * 8) - 16), (uint8_t)(SCREEN_HEIGHT + (TEXT_Y_OFFSET * 8)- 8));
    SMS_updateSpritePosition(fuelSpriteID[2], (uint8_t)(SCREEN_WIDTH + (TEXT_X_OFFSET * 8) - 8), (uint8_t)(SCREEN_HEIGHT + (TEXT_Y_OFFSET * 8)- 8));

    // Initialize fuel display with current fuel amount
    updateFuelDisplay(fuel, fuelSpriteID[0], fuelSpriteID[1], fuelSpriteID[2]);

    for (;;)
    {
        // static so these retain their values across iterations without using heap allocation.
        static uint16_t keyStatus, lastKey;
        static uint16_t directionalNow, directionalPrev;
        static uint8_t ySpeed, xSpeed;
        static int8_t vx = 0, vy = 0;  // Velocity with fixed-point (scaled by 4)
        static const uint8_t *shipImg;
        static uint8_t fuelBurnFrames;
        static int8_t maxVx, maxVy;  // Max velocity based on mode
        static int8_t accelX, accelY;  // Current acceleration/deceleration

        // Halt until the next interrupt (vblank at ~60 Hz), synchronising the loop to the display.
        __asm__("halt");

        // Copy the sprite buffer to the Sprite Attribute Table in VRAM.
        // Must be called during vblank (right after halt) to avoid tearing.
        SMS_copySpritestoSAT();

        keyStatus = SMS_getKeysStatus();

#ifndef TARGET_GG
        // Check for reset pressed (SMS only — GG has no reset button).
        if (keyStatus & RESET_KEY)
        {
            SMS_displayOff();
            SMS_zeroSpritePalette();
            SMS_zeroBGPalette();
            intrinsic_di();
            __asm__("rst $00");
            // Never reach here
        }
#endif

        // Extract directional input bits for this frame and previous frame
        directionalNow = (uint16_t)(keyStatus & (PORT_A_KEY_UP | PORT_A_KEY_DOWN | PORT_A_KEY_LEFT | PORT_A_KEY_RIGHT));
        directionalPrev = (uint16_t)(lastKey & (PORT_A_KEY_UP | PORT_A_KEY_DOWN | PORT_A_KEY_LEFT | PORT_A_KEY_RIGHT));

        // Detect a new directional tap on the D-pad as a whole (0 -> any direction)
        // Enable double-speed if player taps direction twice within DOUBLE_TAP_WINDOW frames
        if (directionalNow && !directionalPrev)
        {
            if (hasDirectionalTap && (uint8_t)(timer - lastDirectionalTapFrame) <= DOUBLE_TAP_WINDOW)
                doubleSpeedMode = 1;
            hasDirectionalTap = 1;
            lastDirectionalTapFrame = timer;
        }

        // Exit double-speed mode when no directional input
        if (!directionalNow)
            doubleSpeedMode = 0;

        ySpeed = doubleSpeedMode ? SHIP_Y_SPEED_FAST : SHIP_Y_SPEED;
        xSpeed = doubleSpeedMode ? SHIP_X_SPEED_FAST : SHIP_X_SPEED;
        
        // Set max velocities based on mode (scaled by VELOCITY_SCALE for fixed-point math)
        maxVx = (int8_t)(xSpeed * VELOCITY_SCALE);
        maxVy = (int8_t)(ySpeed * VELOCITY_SCALE);

        // Fuel consumption: depletes at 1 fuel/sec (normal) or 3 fuel/sec (double-speed)
        if (fuel > 0)
        {
            // Set burn rate based on movement mode (60Hz frame rate)
            fuelBurnFrames = doubleSpeedMode ? FUEL_BURN_DOUBLE_FRAMES : FUEL_BURN_NORMAL_FRAMES;
            fuelBurnCounter++;
            
            // Consume fuel when the burn interval expires
            if (fuelBurnCounter >= fuelBurnFrames)
            {
                fuelBurnCounter = 0;
                uint8_t fuelBurn = doubleSpeedMode ? 3 : 1;  // 3x consumption in double-speed
                fuel = (fuel >= fuelBurn) ? fuel - fuelBurn : 0;  // Prevent underflow
            }
        }
        
        // Update fuel display
        updateFuelDisplay(fuel, fuelSpriteID[0], fuelSpriteID[1], fuelSpriteID[2]);

        // Movement processing: only allowed when fuel > 0
        // Default to center-facing sprite; changes if moving left/right
        shipImg = shipTilesCenter;
        if (fuel > 0)
        {
            // Vertical velocity: accelerate if button pressed, decelerate otherwise
            if (keyStatus & PORT_A_KEY_UP)
            {
                // Accelerate upward (negative velocity)
                accelY = -SHIP_ACCEL;
                vy = (vy - SHIP_ACCEL < -maxVy) ? -maxVy : vy - SHIP_ACCEL;
            }
            else if (keyStatus & PORT_A_KEY_DOWN)
            {
                // Accelerate downward (positive velocity)
                accelY = SHIP_ACCEL;
                vy = (vy + SHIP_ACCEL > maxVy) ? maxVy : vy + SHIP_ACCEL;
            }
            else
            {
                // Decelerate toward zero
                if (vy > 0)
                    vy = (vy > SHIP_DECEL) ? vy - SHIP_DECEL : 0;
                else if (vy < 0)
                    vy = (vy < -SHIP_DECEL) ? vy + SHIP_DECEL : 0;
            }
            
            // Horizontal velocity: accelerate if button pressed, decelerate otherwise
            if (keyStatus & PORT_A_KEY_LEFT)
            {
                // Accelerate leftward (negative velocity)
                vx = (vx - SHIP_ACCEL < -maxVx) ? -maxVx : vx - SHIP_ACCEL;
                shipImg = shipTilesLeft;
            }
            else if (keyStatus & PORT_A_KEY_RIGHT)
            {
                // Accelerate rightward (positive velocity)
                vx = (vx + SHIP_ACCEL > maxVx) ? maxVx : vx + SHIP_ACCEL;
                shipImg = shipTilesRight;
            }
            else
            {
                // Decelerate toward zero
                if (vx > 0)
                    vx = (vx > SHIP_ACCEL) ? vx - SHIP_ACCEL : 0;
                else if (vx < 0)
                    vx = (vx < -SHIP_ACCEL) ? vx + SHIP_ACCEL : 0;
            }
            
            // Apply velocity to position (divide by VELOCITY_SCALE to convert from fixed-point)
            static int8_t deltaY, deltaX;
            deltaY = vy / VELOCITY_SCALE;
            deltaX = vx / VELOCITY_SCALE;
            
            // Update Y position with clamping
            if (deltaY < 0)
            {
                if (spriteY > SCREEN_Y_OFFSET)
                    spriteY = (spriteY + deltaY < SCREEN_Y_OFFSET) ? SCREEN_Y_OFFSET : spriteY + deltaY;
#ifdef TARGET_GG
                else if (deltaY < 0)
                    try_scroll_up(-deltaY);
#endif
            }
            else if (deltaY > 0)
            {
                static uint8_t maxY;
                maxY = (uint8_t)(SCREEN_Y_OFFSET + SCREEN_HEIGHT - SPRITE_HEIGHT);
                if (spriteY < maxY)
                    spriteY = (spriteY + deltaY > maxY) ? maxY : spriteY + deltaY;
#ifdef TARGET_GG
                else if (deltaY > 0)
                    try_scroll_down(deltaY);
#endif
            }
            
            // Update X position with clamping
            if (deltaX < 0)
            {
                if (spriteX > SCREEN_X_OFFSET)
                {
                    spriteX = (spriteX + deltaX < SCREEN_X_OFFSET) ? SCREEN_X_OFFSET : spriteX + deltaX;
                }
#ifdef TARGET_GG
                else if (deltaX < 0 && try_scroll_left(-deltaX))
                    shipImg = shipTilesLeft;
#endif
            }
            else if (deltaX > 0)
            {
                static uint8_t maxX;
                maxX = (uint8_t)(SCREEN_X_OFFSET + SCREEN_WIDTH - SPRITE_WIDTH);
                if (spriteX < maxX)
                {
                    spriteX = (spriteX + deltaX > maxX) ? maxX : spriteX + deltaX;
                }
#ifdef TARGET_GG
                else if (deltaX > 0 && try_scroll_right(deltaX))
                    shipImg = shipTilesRight;
#endif
            }
        }
        else
        {
            // No fuel: decelerate to a complete stop
            if (vy > 0)
                vy = (vy > SHIP_DECEL) ? vy - SHIP_DECEL : 0;
            else if (vy < 0)
                vy = (vy < -SHIP_DECEL) ? vy + SHIP_DECEL : 0;
            
            if (vx > 0)
                vx = (vx > SHIP_ACCEL) ? vx - SHIP_ACCEL : 0;
            else if (vx < 0)
                vx = (vx < -SHIP_ACCEL) ? vx + SHIP_ACCEL : 0;
        }
        SMS_updateMetaSpriteImage(shipSpriteID, shipImg);

        // XOR with the previous frame's status: bits that differ are keys that changed state.
        lastKey ^= keyStatus;

        // Fire button handling: allocate and launch missile if available
        if (lastKey & PORT_A_KEY_1)
        {
            if (keyStatus & PORT_A_KEY_1)
            {
                SET_FIRE_COLOR_PRESSED();  // Visual feedback for press
                // Launch missile if one is available in the free queue
                if (freeCount > 0)
                {
                    static uint8_t slot;
                    
                    // Allocate missile from the front of the free queue
                    slot = freeQueue[freeHead];
                    if (++freeHead >= MAX_MISSILE)
                        freeHead = 0;  // Wrap around
                    freeCount--;
#ifdef TARGET_GG
                    missiles[slot].spawnX = spriteX + 8;
                    missiles[slot].capturedScrollX = scrollX;
                    missiles[slot].capturedScrollY = scrollY;
#endif
                    missiles[slot].x = spriteX + 8;  // Launch from ship center
                    missiles[slot].y = (spriteY + 7) - 1;  // Account for SMSlib's y-1 convention
                }
            }
            else
                SET_FIRE_COLOR_RELEASED();  // Visual feedback for release
        }

        // Button 2: alternate palette color (for future feature implementation)\n        if (lastKey & PORT_A_KEY_2)
        {
#ifdef TARGET_GG
            if (keyStatus & PORT_A_KEY_2)
                GG_setSpritePaletteColor(1, RGB(15, 15, 5));  // Pressed
            else
                GG_setSpritePaletteColor(1, RGB(15, 0, 0));  // Released
#else
            if (keyStatus & PORT_A_KEY_2)
                SMS_setSpritePaletteColor(1, 0x0f);  // Pressed
            else
                SMS_setSpritePaletteColor(1, 0x10);  // Released
#endif
        }

        lastKey = keyStatus;

#ifndef TARGET_GG
        // GG has no Pause/NMI button.
        if (SMS_queryPauseRequested())
        {
            // 6 tiles × 2 bytes per tilemap entry = 12 bytes needed to save the area.
            static unsigned char buffer[12];

            SMS_resetPauseRequest();

            // Save the 6×1 tile area where "PAUSED" will be printed, then restore it on unpause.
            SMS_saveTileMapArea(13, 12, buffer, 6, 1);
            SMS_printatXYwithAttr(13, 12, "PAUSED", TILE_PRIORITY);

            // Loop until pause is requested again (unpause)
            while (!SMS_queryPauseRequested())
                __asm__("halt");

            SMS_resetPauseRequest();
            SMS_loadTileMapArea(13, 12, buffer, 6, 1);
        }
#endif
        SMS_updateMetaSpritePosition(shipSpriteID, spriteX, spriteY, shipMetaSprite);

        // Update all active missiles (0xe0 is the inactive marker)
        for (i = 0; i < MAX_MISSILE; i++)
        {
            if (missiles[i].y != 0xe0)  // Only process active missiles
            {
                missiles[i].y -= MISSILE_SPEED;  // Move missile upward
#ifdef TARGET_GG
                // For Game Gear: apply dynamic scrolling offsets to keep missile positioned correctly
                missiles[i].x = missiles[i].spawnX + (scrollX - missiles[i].capturedScrollX);
                // Y scroll is cumulative since missiles move autonomously each frame
                // Subtract because positive scroll offset means world moves down (objects move up on screen)
                missiles[i].y -= scrollY - missiles[i].capturedScrollY;
                missiles[i].capturedScrollY = scrollY;  // Track current scroll for next frame delta
#endif
                // Deactivate missile if it went off-screen (0xe0-0xef is inactive zone for SAT)
                if (missiles[i].y > 0xe0 && missiles[i].y < 0xf0)
                {
                    missiles[i].y = 0xe0;  // Mark as inactive
                    // Return missile to the free queue
                    freeQueue[freeTail] = i;
                    if (++freeTail >= MAX_MISSILE)
                        freeTail = 0;  // Wrap around
                    freeCount++;
                }
            }
            SMS_updateMetaSpritePosition(missiles[i].spriteID, missiles[i].x, missiles[i].y, missileMetaSprite);
        }
    }
}
