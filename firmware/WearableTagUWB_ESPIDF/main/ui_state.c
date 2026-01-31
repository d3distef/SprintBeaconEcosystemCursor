#include "ui_state.h"
#include "st7789.h"
#include "fontx.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <stdio.h>

static const char *TAG = "ui_state";

static TFT_t* tft_dev = NULL;
static FontxFile* font = NULL;
static ui_screen_t current_screen = UI_SCREEN_HOME;
static run_state_t run_state = RUN_STATE_DISARMED;
static uint8_t selected_user = 0;
static bool is_paired = false;
static uint32_t elapsed_ms = 0;
static uint16_t splits_count = 0;
static float last_accel = 0.0f;
static float peak_accel = 0.0f;
static uint32_t final_time_ms = 0;
static uint32_t peak_time_ms = 0;
static bool screen_dirty = true;
static uint32_t last_screen_change_ms = 0;

void ui_state_init(TFT_t* dev, FontxFile* font_ptr)
{
    tft_dev = dev;
    font = font_ptr;
    current_screen = UI_SCREEN_HOME;
    run_state = RUN_STATE_DISARMED;
    screen_dirty = true;
}

void ui_state_set_screen(ui_screen_t screen)
{
    if (screen != current_screen) {
        current_screen = screen;
        screen_dirty = true;
        last_screen_change_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
        ESP_LOGI(TAG, "Screen changed to %d", screen);
    }
}

ui_screen_t ui_state_get_screen(void)
{
    return current_screen;
}

void ui_state_set_run_state(run_state_t state)
{
    run_state = state;
    screen_dirty = true;
}

run_state_t ui_state_get_run_state(void)
{
    return run_state;
}

void ui_state_set_user(uint8_t user)
{
    selected_user = user;
    screen_dirty = true;
}

uint8_t ui_state_get_user(void)
{
    return selected_user;
}

void ui_state_set_paired(bool paired)
{
    is_paired = paired;
    screen_dirty = true;
}

void ui_state_set_elapsed_ms(uint32_t ms)
{
    elapsed_ms = ms;
    screen_dirty = true;
}

void ui_state_set_splits(uint16_t splits)
{
    splits_count = splits;
    screen_dirty = true;
}

void ui_state_set_accel(float last, float peak)
{
    last_accel = last;
    peak_accel = peak;
    screen_dirty = true;
}

void ui_state_set_results(uint32_t final_time, uint16_t splits, float peak, uint32_t peak_t)
{
    final_time_ms = final_time;
    splits_count = splits;
    peak_accel = peak;
    peak_time_ms = peak_t;
    screen_dirty = true;
}

static void draw_home_screen(void)
{
    lcdFillScreen(tft_dev, BLACK);
    
    char buf[64];
    uint16_t y = 20;
    
    // Title
    lcdSetFontDirection(tft_dev, 0);
    strcpy(buf, "Sprint Tag");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    // Status
    snprintf(buf, sizeof(buf), "State: %s", 
             run_state == RUN_STATE_DISARMED ? "DISARMED" :
             run_state == RUN_STATE_ARMED_COUNTDOWN ? "COUNTDOWN" :
             run_state == RUN_STATE_ARMED_RUNNING ? "RUNNING" : "WAIT_RESET");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 20;
    
    // User
    snprintf(buf, sizeof(buf), "User: %d", selected_user);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 20;
    
    // Paired status
    snprintf(buf, sizeof(buf), "Paired: %s", is_paired ? "YES" : "NO");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, is_paired ? GREEN : RED);
    
    lcdDrawFinish(tft_dev);
}

static void draw_user_select_screen(void)
{
    lcdFillScreen(tft_dev, BLACK);
    
    char buf[32];
    uint16_t y = 20;
    
    lcdSetFontDirection(tft_dev, 0);
    strcpy(buf, "Select User:");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    // Draw 10 user buttons (0-9)
    for (int i = 0; i < 10; i++) {
        uint16_t x = 10 + (i % 5) * 45;
        uint16_t btn_y = 60 + (i / 5) * 40;
        uint16_t color = (i == selected_user) ? GREEN : GRAY;
        
        snprintf(buf, sizeof(buf), "%d", i);
        lcdDrawFillRect(tft_dev, x, btn_y, x + 35, btn_y + 30, color);
        lcdDrawString(tft_dev, font, x + 10, btn_y + 10, (uint8_t*)buf, BLACK);
    }
    
    lcdDrawFinish(tft_dev);
}

static void draw_arm_screen(void)
{
    lcdFillScreen(tft_dev, BLACK);
    
    char buf[64];
    uint16_t y = 50;
    
    lcdSetFontDirection(tft_dev, 0);
    strcpy(buf, "Ready to ARM");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, YELLOW);
    y += 40;
    
    snprintf(buf, sizeof(buf), "User: %d", selected_user);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    strcpy(buf, "Tap to send ARM");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, CYAN);
    
    lcdDrawFinish(tft_dev);
}

static void draw_running_screen(void)
{
    lcdFillScreen(tft_dev, BLACK);
    
    char buf[64];
    uint16_t y = 20;
    
    lcdSetFontDirection(tft_dev, 0);
    
    // Elapsed time
    uint32_t seconds = elapsed_ms / 1000;
    uint32_t minutes = seconds / 60;
    seconds %= 60;
    uint32_t centis = (elapsed_ms % 1000) / 10;
    snprintf(buf, sizeof(buf), "%02lu:%02lu.%02lu", minutes, seconds, centis);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, GREEN);
    y += 40;
    
    // Splits
    snprintf(buf, sizeof(buf), "Splits: %d", splits_count);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    // Accel
    snprintf(buf, sizeof(buf), "Accel: %.2fg", last_accel);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    snprintf(buf, sizeof(buf), "Peak: %.2fg", peak_accel);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, YELLOW);
    
    lcdDrawFinish(tft_dev);
}

static void draw_results_screen(void)
{
    lcdFillScreen(tft_dev, BLACK);
    
    char buf[64];
    uint16_t y = 20;
    
    lcdSetFontDirection(tft_dev, 0);
    strcpy(buf, "RESULTS");
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, CYAN);
    y += 40;
    
    // Final time
    uint32_t seconds = final_time_ms / 1000;
    uint32_t minutes = seconds / 60;
    seconds %= 60;
    uint32_t centis = (final_time_ms % 1000) / 10;
    snprintf(buf, sizeof(buf), "Time: %02lu:%02lu.%02lu", minutes, seconds, centis);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, GREEN);
    y += 30;
    
    // Splits
    snprintf(buf, sizeof(buf), "Splits: %d", splits_count);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, WHITE);
    y += 30;
    
    // Peak accel
    snprintf(buf, sizeof(buf), "Peak: %.2fg", peak_accel);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, YELLOW);
    y += 30;
    
    // Peak time
    seconds = peak_time_ms / 1000;
    minutes = seconds / 60;
    seconds %= 60;
    snprintf(buf, sizeof(buf), "Peak@: %02lu:%02lu", minutes, seconds);
    lcdDrawString(tft_dev, font, 10, y, (uint8_t*)buf, YELLOW);
    
    lcdDrawFinish(tft_dev);
}

void ui_state_update(void)
{
    if (!screen_dirty) {
        return;
    }
    
    screen_dirty = false;
    
    switch (current_screen) {
        case UI_SCREEN_HOME:
            draw_home_screen();
            break;
        case UI_SCREEN_USER_SELECT:
            draw_user_select_screen();
            break;
        case UI_SCREEN_ARM:
            draw_arm_screen();
            break;
        case UI_SCREEN_RUNNING:
            draw_running_screen();
            break;
        case UI_SCREEN_RESULTS:
            draw_results_screen();
            break;
        default:
            break;
    }
}

void ui_state_handle_touch(uint16_t x, uint16_t y)
{
    // Ignore touches for 250ms after screen change
    uint32_t now_ms = xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (now_ms - last_screen_change_ms < 250) {
        return;
    }
    
    switch (current_screen) {
        case UI_SCREEN_HOME:
            // Tap anywhere to go to user select
            ui_state_set_screen(UI_SCREEN_USER_SELECT);
            break;
            
        case UI_SCREEN_USER_SELECT:
            // Check if tap is on a user button
            if (y >= 60 && y <= 130) {
                int col = (x - 10) / 45;
                int row = (y - 60) / 40;
                if (col >= 0 && col < 5 && row >= 0 && row < 2) {
                    int user = row * 5 + col;
                    if (user >= 0 && user < 10) {
                        ui_state_set_user(user);
                        ui_state_set_screen(UI_SCREEN_ARM);
                    }
                }
            }
            break;
            
        case UI_SCREEN_ARM:
            // Tap to request ARM - this triggers identity+ARM send in uwb_task
            // (handled via screen state check)
            break;
            
        default:
            break;
    }
}
