/*
 * script.h - frame-indexed input/capture script for unattended oracle runs.
 *
 * One command per line, keyed by the guest's presented-frame (Flip) count:
 *   <flip> key  <VK>          tap: WM_KEYDOWN now, WM_KEYUP two flips later
 *   <flip> down <VK>          WM_KEYDOWN
 *   <flip> up   <VK>          WM_KEYUP
 *   <flip> click <x> <y>      left click at framebuffer pixel (x, y)
 *   <flip> rclick <x> <y>     right click at framebuffer pixel (x, y)
 *   <flip> move <x> <y>       move the mouse to framebuffer pixel (x, y)
 *   <flip> shot <name>        save the front buffer as user\shots\<name>.bmp
 *   <flip> quit               terminate the host
 * VK is a name (ESCAPE, RETURN, SPACE, UP, DOWN, LEFT, RIGHT, TAB, BACK, SHIFT, CONTROL,
 * F1..F12, A..Z, 0..9) or a hex code such as 0x26. '#' starts a comment.
 * Input is delivered as window messages to the guest WndProc (0x004199E0), which is the
 * same path real keyboard and mouse input takes.
 */
#ifndef SCRIPT_H
#define SCRIPT_H

int  script_load(const char *path);
void script_on_flip(unsigned long flip);

#endif
