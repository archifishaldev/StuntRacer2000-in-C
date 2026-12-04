/* addr.h -- named addresses in the game's memory image */

/* Addresses of the race's state, shared by the translated routines. They are
 * 1998 logical addresses; mem.h maps them to the 1994 layout.
 */
#ifndef SR_ADDR_H
#define SR_ADDR_H

#define R_SLOT 0x6F728u
#define R_RADAR 0x6F734u
#define R_R4 0x6F740u
#define R_R5 0x6F744u
#define R_FROZEN 0x75054u
#define R_ACTIVE 0x75024u
#define R_P1 0x6FB0Cu
#define R_P2 0x6FB10u
#define R_VIEW 0x6FC14u
#define R_DIST1 0x708B8u
#define R_DIST2 0x708BCu
#define R_CARS 0x6ECF0u
#define R_P1_STREAM 0x75068u  /* the stream slot each player records into */
#define R_P2_STREAM 0x7506Cu
#define R_DASH 0x6FC44u
#define R_PLAYERS 0x701A4u  /* 1 or 2 human players */
#define R_FRAMES 0x75058u  /* frames since the start */
#define R_BITS 0x75074u  /* control bits for each car this frame */
#define R_LIVE 0x75040u  /* 0 while a replay plays */
#define R_STATE 0x6FC8Cu
#define R_LAPS 0x6FC30u  /* laps done, per player */
#define R_LAP_TIME 0x70418u  /* frames in the current lap, per player */
#define R_BEST 0x71094u  /* best lap in frames, per player */
#define R_GATES 0x71084u  /* 8 bytes per player: &FF for each checkpoint passed */

#endif
