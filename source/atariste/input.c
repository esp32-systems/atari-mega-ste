// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys that aren't the ST's, the mouse, and the joysticks.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Win             All of the borders, or not
//      Print Screen    The menu
//      Ctrl-Escape     Restart
//      Ctrl-F12        Turbo, on or off
//

#include "atariste.h"
#include "atariste_machine.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define FIRE            (0x80)
#define USUAL_MOUSE     (50)                                                        // Mice now send more for the same movement.

static volatile bool bordersWanted = false,resetWanted = false,turboWanted = false;
static int stePads = 0;                                                             // The gamepads are in the STE's sockets
#define BOTH_PORTS      (2)
static int firstPort = 1,mouseSpeed = USUAL_MOUSE;

int INPGetMouseSpeed(void) { return mouseSpeed; }
void INPSetMouseSpeed(int n) { mouseSpeed = n; }
int INPGetSTEPads(void) { return stePads; }
void INPSetSTEPads(int on) { stePads = on != 0; }
int INPGetFirstPort(void) { return firstPort; }
void INPSetFirstPort(int n) { firstPort = (n >= 0 && n <= BOTH_PORTS) ? n : 1; }

/**
 * @brief      A key has gone down or up. (This is in the keyboard's task.)
 */
static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {
    if (!isDown || MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    DBGKeyPressed(code);
    if (DBGIsStopped()) return;                                                     // They are the debugger's.
    #endif
    const bool ctrl = (modifiers & 0x11) != 0;
    if (code == KEY_LEFTMETA || code == KEY_RIGHTMETA) bordersWanted = true;
    if (code == KEY_ESC && ctrl) resetWanted = true;
    if (code == KEY_F12 && ctrl) turboWanted = true;
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

void INPRestart(bool isCold) {
    if (!TOSUse()) LOG("There is no ROM for it : %s is still used",TOSGetName());
    STEReset(isCold);
}

static uint8_t _Pad(int n) {
    const HIDGAMEPAD *p = HIDReadGamepad(n);
    if (p == NULL || !p->connected) return 0;
    return (p->dy < 0 ? 1 : 0) | (p->dy > 0 ? 2 : 0) | (p->dx < 0 ? 4 : 0) | (p->dx > 0 ? 8 : 0) | ((p->a || p->b || p->x || p->y) ? FIRE : 0);
}

/**
 * @brief      The same, as an STE's joypad : the bottom button is A, the right one B, the left or top one C.
 */
static uint32_t _STEPad(int n) {
    const HIDGAMEPAD *p = HIDReadGamepad(n);
    if (p == NULL || !p->connected) return 0;
    const uint16_t b = p->buttons;
    return (_Pad(n) & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) | ((b & HIDPAD_A) ? PAD_A : 0) | ((b & HIDPAD_B) ? PAD_B : 0) |
           ((b & (HIDPAD_X | HIDPAD_Y)) ? PAD_C : 0) | ((b & HIDPAD_MENU) ? PAD_PAUSE : 0) | ((b & HIDPAD_VIEW) ? PAD_OPTION : 0);
}

/**
 * @brief      How far the mouse has gone since the last time, slowed : what is left over is kept for the next.
 */
static int _Moved(int32_t now,int32_t *last,int *left) {
    *left += (now - *last) * mouseSpeed;*last = now;
    const int moved = *left / 100;
    *left -= moved * 100;
    return moved;
}

/**
 * @brief      A port's gamepad : 0 the first, 1 the second. The first has both ports, if that was chosen and there is no second.
 */
static int _PadFor(int port) {
    const HIDGAMEPAD *second = HIDReadGamepad(1);
    if (firstPort == BOTH_PORTS) return (port == 1 || second == NULL || !second->connected) ? 0 : 1;
    return (port == firstPort) ? 0 : 1;
}

void INPUpdate(void) {
    static int32_t lastX = 0,lastY = 0;
    static int leftX = 0,leftY = 0;
    static bool wasMouse = false;
    for (int port = 0;port < 2;port++) KEYSetJoystick(port,stePads ? 0 : _Pad(_PadFor(port)));
    for (int i = 0;i < 2;i++) KEYSetPad(i,stePads ? _STEPad(i) : 0);
    int32_t x = 0,y = 0,buttons = 0;
    const bool isMouse = HIDGetMouseMovement(&x,&y);
    HIDGetMouseStatus(NULL,NULL,&buttons);
    buttons = (buttons & 1) | ((buttons & 4) >> 1) | ((buttons & 2) << 1);      // Here 2 is the right one, and 4 the middle one.
    if (isMouse && !wasMouse) { lastX = x;lastY = y; }
    wasMouse = isMouse;
    if (isMouse) {
        const int moveX = _Moved(x,&lastX,&leftX),moveY = _Moved(y,&lastY,&leftY);
        KEYSetMouse(moveX,moveY,((buttons & 1) ? 2 : 0) | ((buttons & 2) ? 1 : 0));
    }
    if (bordersWanted) { bordersWanted = false;VIDSetBorders(!VIDGetBorders()); }
    if (turboWanted) { turboWanted = false;STESetTurbo(!STEGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(false); }
}
