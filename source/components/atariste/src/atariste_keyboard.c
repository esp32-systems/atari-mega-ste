// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      atariste_keyboard.c
//      Purpose :   The keys, joysticks and mouse, for the keyboard's processor.
//      Date :      25th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      A key is sent as its position on an ST's keyboard, so the ROM's language decides what it is.
//
//      PC key          ST key              PC key          ST key
//      Page Up         HELP                F11, F12        ( and ) of the keypad
//      End             UNDO                Either Alt      ALTERNATE
//
//      The cursor keys and Right Ctrl can be a joystick instead.
//

#include <string.h>
#include "common_module.h"
#include "atariste_machine.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"

#define LEFT_SHIFT      (0x2A)
#define FIRE            (0x80)
#define SCAN_CODES      (128)

static const uint8_t keyMap[][2] = {
    { KEY_ESC,0x01 },{ KEY_1,0x02 },{ KEY_2,0x03 },{ KEY_3,0x04 },{ KEY_4,0x05 },{ KEY_5,0x06 },{ KEY_6,0x07 },{ KEY_7,0x08 },
    { KEY_8,0x09 },{ KEY_9,0x0A },{ KEY_0,0x0B },{ KEY_MINUS,0x0C },{ KEY_EQUAL,0x0D },{ KEY_BACKSPACE,0x0E },{ KEY_TAB,0x0F },
    { KEY_Q,0x10 },{ KEY_W,0x11 },{ KEY_E,0x12 },{ KEY_R,0x13 },{ KEY_T,0x14 },{ KEY_Y,0x15 },{ KEY_U,0x16 },{ KEY_I,0x17 },
    { KEY_O,0x18 },{ KEY_P,0x19 },{ KEY_LEFTBRACE,0x1A },{ KEY_RIGHTBRACE,0x1B },{ KEY_ENTER,0x1C },{ KEY_LEFTCTRL,0x1D },
    { KEY_RIGHTCTRL,0x1D },{ KEY_A,0x1E },{ KEY_S,0x1F },{ KEY_D,0x20 },{ KEY_F,0x21 },{ KEY_G,0x22 },{ KEY_H,0x23 },
    { KEY_J,0x24 },{ KEY_K,0x25 },{ KEY_L,0x26 },{ KEY_SEMICOLON,0x27 },{ KEY_APOSTROPHE,0x28 },{ KEY_GRAVE,0x29 },
    { KEY_LEFTSHIFT,LEFT_SHIFT },{ KEY_BACKSLASH,0x2B },{ KEY_HASHTILDE,0x2B },{ KEY_Z,0x2C },{ KEY_X,0x2D },{ KEY_C,0x2E },
    { KEY_V,0x2F },{ KEY_B,0x30 },{ KEY_N,0x31 },{ KEY_M,0x32 },{ KEY_COMMA,0x33 },{ KEY_DOT,0x34 },{ KEY_SLASH,0x35 },
    { KEY_RIGHTSHIFT,0x36 },{ KEY_LEFTALT,0x38 },{ KEY_RIGHTALT,0x38 },{ KEY_SPACE,0x39 },{ KEY_CAPSLOCK,0x3A },
    { KEY_F1,0x3B },{ KEY_F2,0x3C },{ KEY_F3,0x3D },{ KEY_F4,0x3E },{ KEY_F5,0x3F },{ KEY_F6,0x40 },{ KEY_F7,0x41 },
    { KEY_F8,0x42 },{ KEY_F9,0x43 },{ KEY_F10,0x44 },{ KEY_HOME,0x47 },{ KEY_UP,0x48 },{ KEY_KPMINUS,0x4A },{ KEY_LEFT,0x4B },
    { KEY_RIGHT,0x4D },{ KEY_KPPLUS,0x4E },{ KEY_DOWN,0x50 },{ KEY_INSERT,0x52 },{ KEY_DELETE,0x53 },{ KEY_102ND,0x60 },
    { KEY_END,0x61 },{ KEY_PAGEUP,0x62 },{ KEY_F11,0x63 },{ KEY_F12,0x64 },{ KEY_KPSLASH,0x65 },{ KEY_KPASTERISK,0x66 },
    { KEY_KP7,0x67 },{ KEY_KP8,0x68 },{ KEY_KP9,0x69 },{ KEY_KP4,0x6A },{ KEY_KP5,0x6B },{ KEY_KP6,0x6C },{ KEY_KP1,0x6D },
    { KEY_KP2,0x6E },{ KEY_KP3,0x6F },{ KEY_KP0,0x70 },{ KEY_KPDOT,0x71 },{ KEY_KPENTER,0x72 },
};

static const uint8_t stickKeys[][2] = {
    { KEY_UP,1 },{ KEY_DOWN,2 },{ KEY_LEFT,4 },{ KEY_RIGHT,8 },{ KEY_RIGHTCTRL,FIRE }
};

static bool isDown[SCAN_CODES];                                                     // As the ST was told
static uint8_t pads[2],held[2];                                                     // Joysticks, and what control.py holds
static bool keysAreStick = false;
static int mouseX = 0,mouseY = 0,mouseButtons = 0;

int KEYGetKeysAreStick(void) { return keysAreStick; }
void KEYSetKeysAreStick(int on) { keysAreStick = on != 0; }

// *******************************************************************************************
//
//                                          Typing
//
// *******************************************************************************************

//
//      The unshifted and shifted characters of the keys from 0x02, on a UK keyboard. A space is none.
//
static const char plain[] = "1234567890-=\b\tqwertyuiop[]\n asdfghjkl;'` #zxcvbnm,./";
static const char shifted[] = "!\" $%^&*()_+  QWERTYUIOP{}  ASDFGHJKL:@  ~ZXCVBNM<>?";

#define TYPE_FRAMES     (3)                                                         // A key is down, then up for 2

static char typing[512];
static int typeAt = -1,typeFrame = 0;                                               // -1 : not typing

void KEYType(const char *text) {
    strncpy(typing,text,sizeof(typing) - 1);
    typeAt = typeFrame = 0;
}
bool KEYIsTyping(void) { return typeAt >= 0; }

static void _PressTyped(bool *down) {
    if (typeAt < 0) return;
    const char c = typing[typeAt];
    if (c == '\0') { typeAt = -1;return; }
    if (typeFrame < TYPE_FRAMES) {
        const char *p = strchr(plain,c),*s = strchr(shifted,c);
        if (c == ' ') down[0x39] = true;
        else if (c == 27) down[0x01] = true;
        else if (p != NULL) down[p - plain + 2] = true;
        else if (s != NULL) { down[s - shifted + 2] = true;down[LEFT_SHIFT] = true; }
    }
    if (++typeFrame == TYPE_FRAMES + 2) { typeFrame = 0;typeAt++; }
}

// *******************************************************************************************
//
//                                      What is pressed
//
// *******************************************************************************************

void KEYSetJoystick(int port,uint8_t bits) { pads[port & 1] = bits; }
void KEYHoldJoystick(int port,uint8_t bits) { held[port & 1] = bits; }
void KEYSetMouse(int x,int y,int buttons) { mouseX += x;mouseY += y;mouseButtons = buttons; }

/**
 * @brief      Tell the keyboard's processor what has changed.
 */
void KEYUpdate(void) {
    bool down[SCAN_CODES] = { false };
    uint8_t stick = 0;
    for (unsigned i = 0;i < sizeof(keyMap) / 2;i++) if (KBDIsUSBKeyDown(keyMap[i][0])) down[keyMap[i][1]] = true;
    if (keysAreStick) for (unsigned i = 0;i < sizeof(stickKeys) / 2;i++) if (KBDIsUSBKeyDown(stickKeys[i][0])) stick |= stickKeys[i][1];
    if (keysAreStick) down[0x48] = down[0x50] = down[0x4B] = down[0x4D] = false;
    if (keysAreStick) down[0x1D] = KBDIsUSBKeyDown(KEY_LEFTCTRL);
    _PressTyped(down);
    if (down[LEFT_SHIFT] && !isDown[LEFT_SHIFT]) { IKBDKey(&ste.ikbd,LEFT_SHIFT,true);isDown[LEFT_SHIFT] = true; } // (Before what it is with)
    for (int i = 0;i < SCAN_CODES;i++) if (down[i] != isDown[i]) { isDown[i] = down[i];IKBDKey(&ste.ikbd,i,down[i]); }
    IKBDJoystick(&ste.ikbd,0,pads[0] | held[0]);
    IKBDJoystick(&ste.ikbd,1,pads[1] | held[1] | stick);
    IKBDMouse(&ste.ikbd,mouseX,mouseY,mouseButtons);
    mouseX = mouseY = 0;
}

// *******************************************************************************************
//
//                                    The STE's joypad sockets
//
// *******************************************************************************************

//
//      A pad (a Jaguar's is the same) has 4 rows, and $FF9202 says which are looked at : a bit for each, 0 for yes,
//      the first pad's lowest. A row has 4 bits in $FF9202, and 2 in $FF9200, all 0 when pressed. In the first row the
//      4 are the directions, and the 2 are PAUSE and A. The others have 4 of the keypad's, and B, C or OPTION.
//
#define PAD_ROWS        (4)

static uint32_t stePads[2],heldPads[2];                                             // PAD_ bits, and what control.py holds

void KEYSetPad(int n,uint32_t bits) { stePads[n & 1] = bits; }
void KEYHoldPad(int n,uint32_t bits) { heldPads[n & 1] = bits; }

/**
 * @brief      What $FF9202 reads, or with buttons $FF9200, for the rows that are asked for.
 */
uint16_t KEYReadPad(uint16_t select,bool buttons) {
    static const uint32_t pair[PAD_ROWS][2] = { { PAD_PAUSE,PAD_A },{ 0,PAD_B },{ 0,PAD_C },{ 0,PAD_OPTION } };
    uint16_t pressed = 0;
    for (int n = 0;n < 2;n++) {
        const uint32_t bits = stePads[n] | heldPads[n];
        for (int row = 0;row < PAD_ROWS;row++) {
            if (select & (1 << (n * PAD_ROWS + row))) continue;
            if (buttons) pressed |= (((bits & pair[row][0]) ? 1 : 0) | ((bits & pair[row][1]) ? 2 : 0)) << (n * 2);
            else pressed |= ((bits >> (row * 4)) & 0xF) << (8 + n * 4);
        }
    }
    return ~pressed;
}
