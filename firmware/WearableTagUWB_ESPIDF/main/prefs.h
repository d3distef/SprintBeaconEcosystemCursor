#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Initialize preferences (NVS)
bool prefs_init(void);

// Get/set paired flag
bool prefs_get_paired(void);
void prefs_set_paired(bool paired);

// Get/set UWB network
bool prefs_get_uwb_network(char* network, size_t len);
void prefs_set_uwb_network(const char* network);

// Get/set UWB addresses
bool prefs_get_uwb_my_addr(char* addr, size_t len);
void prefs_set_uwb_my_addr(const char* addr);

bool prefs_get_uwb_anchor_addr(char* addr, size_t len);
void prefs_set_uwb_anchor_addr(const char* addr);
