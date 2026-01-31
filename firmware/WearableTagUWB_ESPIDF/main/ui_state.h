#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "st7789.h"
#include "fontx.h"

// UI Screens
typedef enum {
    UI_SCREEN_HOME,
    UI_SCREEN_USER_SELECT,
    UI_SCREEN_ARM,
    UI_SCREEN_RUNNING,
    UI_SCREEN_RESULTS
} ui_screen_t;

// Run State (matches Arduino sketch)
typedef enum {
    RUN_STATE_DISARMED,
    RUN_STATE_ARMED_COUNTDOWN,
    RUN_STATE_ARMED_RUNNING,
    RUN_STATE_WAIT_RESET
} run_state_t;

// Initialize UI state machine
void ui_state_init(TFT_t* dev, FontxFile* font);

// Set current screen
void ui_state_set_screen(ui_screen_t screen);

// Get current screen
ui_screen_t ui_state_get_screen(void);

// Set run state
void ui_state_set_run_state(run_state_t state);

// Get run state
run_state_t ui_state_get_run_state(void);

// Set selected user (0-9)
void ui_state_set_user(uint8_t user);

// Get selected user
uint8_t ui_state_get_user(void);

// Set paired status
void ui_state_set_paired(bool paired);

// Update UI (call periodically, ~10Hz)
void ui_state_update(void);

// Handle touch event
void ui_state_handle_touch(uint16_t x, uint16_t y);

// Set elapsed time (ms) for RUNNING screen
void ui_state_set_elapsed_ms(uint32_t ms);

// Set splits count
void ui_state_set_splits(uint16_t splits);

// Set acceleration values
void ui_state_set_accel(float last, float peak);

// Set final results
void ui_state_set_results(uint32_t final_time_ms, uint16_t splits, float peak_accel, uint32_t peak_time_ms);
