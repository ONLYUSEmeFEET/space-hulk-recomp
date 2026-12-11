/*
 * ddshim.h - DirectDraw (DX1-era interfaces) emulated on system memory + GDI presentation.
 */
#ifndef DDSHIM_H
#define DDSHIM_H

#include <stdint.h>

/* Map a client-area point of the game window into framebuffer pixels of the current mode. */
void ddshim_map_client_to_fb(int cx, int cy, int *fx, int *fy);
/* Map framebuffer pixels back to a client-area point. */
void ddshim_map_fb_to_client(int fx, int fy, int *cx, int *cy);
/* Re-present the current front buffer (WM_PAINT / WM_SIZE). */
void ddshim_repaint(void);
/* Save the current front buffer as an indexed BMP (8-bit) or 24-bit BMP (16-bit mode). */
int ddshim_save_front_bmp(const char *path);
/* Number of Flip() calls presented so far. */
unsigned long ddshim_flip_count(void);
/* Current emulated display mode; returns 0 if SetDisplayMode has been called, -1 otherwise. */
int ddshim_mode_size(int *w, int *h);
/* 64-bit FNV-1a hash of the current front buffer pixels and 256-entry RGB palette. */
uint64_t ddshim_hash_front(void);

#endif
