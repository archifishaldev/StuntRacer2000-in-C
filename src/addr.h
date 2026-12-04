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

/* ----- from world.h ----- */

#define TRACK 0x5444Cu /* track buffer */
#define MODELS 0x2B8CCu /* 256 model pointers */
#define SIN 0x51F44u /* sine, 4096 = 1.0, &5A0 entries per turn, indexed by byte offset */
#define COS 0x524E4u
#define PROBE_Z 0x23CA0u /* minus the probe height */
#define PROBE_TYPE 0x23CA4u /* 1 = nothing, 0 = surface, negative = special */
#define PROBE_H 0x23CA8u /* surface height */
#define PROBE_N 0x23CACu /* handler calls + 1 */

/* ----- from model.c ----- */

#define M_TYPE 0x24FB4u
#define M_CAM_NEG 0x24FB8u
#define M_COUNTER 0x24FC8u
#define M_VIEW 0x24DDCu
#define M_NEAR 0x25454u
#define M_CULL 0x25458u
#define M_NVERT 0x25468u
#define M_FAR 0x2546Cu
#define M_MATRIX 0x25594u
#define M_ANGLES 0x255C4u
#define M_FACES 0x255D0u
#define M_COLOUR 0x255ECu
#define M_CAM 0x255F8u
#define M_DIST 0x25604u
#define M_ELL_X 0x25F60u
#define M_ELL_Y 0x25F64u
#define M_BALL 0x25EA4u
#define M_SCALE 0x26270u
#define M_SHIFT 0x26274u
#define VERTS 0x4AFF8u
#define VERT1 0x4AFE8u
#define FACEV 0x4A764u
#define PROJ 0x4B888u
#define PTAB 0x4BB5Cu
#define L_USED 0x23224u
#define L_MAX 0x23228u
#define L_HEAD 0x2322Cu
#define L_MIN 0x23230u
#define L_MINNODE 0x23234u
#define L_BUF 0x23238u
#define S_NOSKY 0x2499Cu
#define S_FRAME 0x249A4u
#define S_LIST 0x249A8u
#define S_COUNT 0x249ACu
#define S_SKY 0x249C0u
#define S_SKY_LEVEL 0x249C4u
#define S_FILL 0x249D0u
#define S_SCREEN 0x249E0u
#define S_TIMER 0x249E4u
#define S_CAMERA 0x249FCu
#define S_CULLED 0x24A10u
#define S_SORTED 0x24DD4u
#define S_VIEW_SRC 0x230DCu
#define S_POS 0x24E70u
#define S_RAW 0x24E7Cu

/* ----- from view.c ----- */

#define V_BASE 0x5ACBCu
#define V_SCREEN 0x5ACE4u
#define V_PTS 0x5ACE8u
#define V_BANK 0x5AD78u
#define V_SPLIT 0x5AD7Cu
#define V_DASH 0x5AD80u
#define V_RADAR 0x5B11Cu
#define V_R4 0x5BA40u
#define V_R5 0x5BA44u
#define V_DOT 0x5BA48u
#define V_WARN 0x5BA4Cu
#define V_SKY 0x5BA54u
#define V_CAR 0x5BF58u
#define R_ANGLES 0x5D2B4u
#define R_POS 0x5D16Cu
#define R_MATRIX 0x5D32Cu
#define V_CARS 0x5D808u
#define NCARS 0x5C9CCu

/* ----- from car.c ----- */

#define G_CAR 0x5BF58u /* car being updated */
#define G_AI 0x5BF68u /* r1 of the call: 1 for computer cars */
#define G_MODE 0x5C9D0u /* copy of [&5ACC4]: 0..3, game mode */
#define G_LOOP 0x5C500u /* extra substeps left, -1 when none */
#define G_RETRY 0x5C4FCu /* set (to a PC value) after a probe retry */
#define G_PROBE 0x5ACE8u /* probe point and wheel offsets */
#define P_LEFT 0x5C638u /* (type, height) under each probe point */
#define P_RIGHT 0x5C640u
#define P_CENTRE 0x5C648u

/* ----- from poly.c ----- */

#define P_SCREEN 0xC68Cu
#define P_W 0xC690u
#define P_H 0xC694u
#define P_TOP 0xC698u
#define P_BOTTOM 0xC69Cu
#define P_PTS 0xC6A0u
#define P_COLOUR 0xC6A4u
#define EDGE_L 0xB824u
#define EDGE_R 0xB828u

/* ----- from hud.c ----- */

#define H_BASE 0x70C28u /* the screen base, bank 0 */
#define H_SCREEN 0x70C18u /* the bank being drawn */
#define NUMBER 0x708D8u /* one-character string for the small font */

/* ----- from game.c ----- */

#define PRIZE 0x5A7BCu /* Ka%: the prize money for places 1-3 */

/* ----- from race.c ----- */

#define C_COLLIDED 0x5ACACu

/* ----- from load.c ----- */

#define TRAILER 0x5A84Cu /* the last 336 bytes of the track file */

/* ----- from runimage.c ----- */

#define SCREEN_BASE 0x5ACBCu
#define BANK 0x5AD78u

/* ----- addresses not yet named: rename as their meaning is found ----- */

#define A_0C048 0x0C048u
#define A_2437C 0x2437Cu
#define A_2438C 0x2438Cu
#define A_24390 0x24390u
#define A_24394 0x24394u
#define A_24398 0x24398u
#define A_2439C 0x2439Cu
#define A_243A0 0x243A0u
#define A_243A8 0x243A8u
#define A_243AC 0x243ACu
#define A_243B4 0x243B4u
#define A_24480 0x24480u
#define A_249B0 0x249B0u
#define A_255C8 0x255C8u
#define A_255CC 0x255CCu
#define A_25B58 0x25B58u
#define A_25B5C 0x25B5Cu
#define A_25B60 0x25B60u
#define A_25B64 0x25B64u
#define A_25B68 0x25B68u
#define A_25B6C 0x25B6Cu
#define A_25B70 0x25B70u
#define A_25E0C 0x25E0Cu
#define A_25E10 0x25E10u
#define A_25E20 0x25E20u
#define A_25FF8 0x25FF8u
#define A_25FFC 0x25FFCu
#define A_26004 0x26004u
#define A_26C5C 0x26C5Cu
#define A_29CF8 0x29CF8u
#define A_29D28 0x29D28u
#define A_2B49C 0x2B49Cu
#define A_2B4A0 0x2B4A0u
#define A_2B4A4 0x2B4A4u
#define A_2B4A8 0x2B4A8u
#define A_2B4AC 0x2B4ACu
#define A_2B574 0x2B574u
#define A_2B578 0x2B578u
#define A_2B57C 0x2B57Cu
#define A_2B634 0x2B634u
#define A_2B638 0x2B638u
#define A_2B63C 0x2B63Cu
#define A_3CA60 0x3CA60u
#define A_4AFF0 0x4AFF0u
#define A_56C40 0x56C40u
#define A_56C44 0x56C44u
#define A_59438 0x59438u
#define A_5943C 0x5943Cu
#define A_59440 0x59440u
#define A_59444 0x59444u
#define A_5A5D8 0x5A5D8u
#define A_5A851 0x5A851u
#define A_5A85B 0x5A85Bu
#define A_5A860 0x5A860u
#define A_5A88C 0x5A88Cu
#define A_5ACA4 0x5ACA4u
#define A_5ACA8 0x5ACA8u
#define A_5ACC4 0x5ACC4u
#define A_5ACD0 0x5ACD0u
#define A_5ACD8 0x5ACD8u
#define A_5ACDC 0x5ACDCu
#define A_5ACE0 0x5ACE0u
#define A_5AE20 0x5AE20u
#define A_5AE24 0x5AE24u
#define A_5AE28 0x5AE28u
#define A_5AF04 0x5AF04u
#define A_5AFF8 0x5AFF8u
#define A_5B9D4 0x5B9D4u
#define A_5B9D8 0x5B9D8u
#define A_5B9DC 0x5B9DCu
#define A_5B9E4 0x5B9E4u
#define A_5B9EC 0x5B9ECu
#define A_5B9F0 0x5B9F0u
#define A_5B9F4 0x5B9F4u
#define A_5B9F8 0x5B9F8u
#define A_5B9FC 0x5B9FCu
#define A_5BA00 0x5BA00u
#define A_5BA04 0x5BA04u
#define A_5C9C4 0x5C9C4u
#define A_5C9C8 0x5C9C8u
#define A_5CE7C 0x5CE7Cu
#define A_5CF48 0x5CF48u
#define A_5CF4C 0x5CF4Cu
#define A_5D15C 0x5D15Cu
#define A_5D170 0x5D170u
#define A_5D174 0x5D174u
#define A_5D178 0x5D178u
#define A_5D17C 0x5D17Cu
#define A_5D180 0x5D180u
#define A_5D2B8 0x5D2B8u
#define A_5D2BC 0x5D2BCu
#define A_5D7AC 0x5D7ACu
#define A_5E34C 0x5E34Cu
#define A_6C254 0x6C254u
#define A_6E9B0 0x6E9B0u
#define A_6E9B4 0x6E9B4u
#define A_6E9E8 0x6E9E8u
#define A_6E9F0 0x6E9F0u
#define A_6E9F4 0x6E9F4u
#define A_6ECE0 0x6ECE0u
#define A_6ED0C 0x6ED0Cu
#define A_6ED10 0x6ED10u
#define A_6ED14 0x6ED14u
#define A_6ED24 0x6ED24u
#define A_6EE14 0x6EE14u
#define A_6F00C 0x6F00Cu
#define A_6F014 0x6F014u
#define A_6F040 0x6F040u
#define A_6F04C 0x6F04Cu
#define A_6F050 0x6F050u
#define A_6F054 0x6F054u
#define A_6F058 0x6F058u
#define A_6F188 0x6F188u
#define A_6F198 0x6F198u
#define A_6F72C 0x6F72Cu
#define A_6F730 0x6F730u
#define A_6F738 0x6F738u
#define A_6F73C 0x6F73Cu
#define A_6FB18 0x6FB18u
#define A_6FB34 0x6FB34u
#define A_6FB4C 0x6FB4Cu
#define A_6FB50 0x6FB50u
#define A_6FB54 0x6FB54u
#define A_6FB6C 0x6FB6Cu
#define A_6FB84 0x6FB84u
#define A_6FB9C 0x6FB9Cu
#define A_6FBB4 0x6FBB4u
#define A_6FBCC 0x6FBCCu
#define A_6FBE4 0x6FBE4u
#define A_6FBFC 0x6FBFCu
#define A_6FC18 0x6FC18u
#define A_6FC1C 0x6FC1Cu
#define A_6FC20 0x6FC20u
#define A_6FC24 0x6FC24u
#define A_6FC34 0x6FC34u
#define A_6FC38 0x6FC38u
#define A_6FC3C 0x6FC3Cu
#define A_6FC48 0x6FC48u
#define A_6FC54 0x6FC54u
#define A_6FC58 0x6FC58u
#define A_6FC5C 0x6FC5Cu
#define A_6FC60 0x6FC60u
#define A_6FC61 0x6FC61u
#define A_6FC6C 0x6FC6Cu
#define A_6FC80 0x6FC80u
#define A_6FCA0 0x6FCA0u
#define A_6FCA4 0x6FCA4u
#define A_6FCC4 0x6FCC4u
#define A_6FCC8 0x6FCC8u
#define A_701AC 0x701ACu
#define A_701B0 0x701B0u
#define A_701B4 0x701B4u
#define A_701B8 0x701B8u
#define A_701BC 0x701BCu
#define A_70260 0x70260u
#define A_703E8 0x703E8u
#define A_703EC 0x703ECu
#define A_703F4 0x703F4u
#define A_703F8 0x703F8u
#define A_703FC 0x703FCu
#define A_70400 0x70400u
#define A_70404 0x70404u
#define A_70408 0x70408u
#define A_70410 0x70410u
#define A_70414 0x70414u
#define A_7041C 0x7041Cu
#define A_70420 0x70420u
#define A_70424 0x70424u
#define A_70458 0x70458u
#define A_7045C 0x7045Cu
#define A_70460 0x70460u
#define A_70464 0x70464u
#define A_7046C 0x7046Cu
#define A_708DC 0x708DCu
#define A_708E0 0x708E0u
#define A_708E4 0x708E4u
#define A_70B34 0x70B34u
#define A_70B3C 0x70B3Cu
#define A_70B44 0x70B44u
#define A_70B48 0x70B48u
#define A_70B49 0x70B49u
#define A_70B4C 0x70B4Cu
#define A_70B4D 0x70B4Du
#define A_70B68 0x70B68u
#define A_70B6C 0x70B6Cu
#define A_70B70 0x70B70u
#define A_70B74 0x70B74u
#define A_70B78 0x70B78u
#define A_70B7C 0x70B7Cu
#define A_70B80 0x70B80u
#define A_70B88 0x70B88u
#define A_70BE8 0x70BE8u
#define A_70C1C 0x70C1Cu
#define A_70C30 0x70C30u
#define A_70C54 0x70C54u
#define A_70D8C 0x70D8Cu
#define A_70F6C 0x70F6Cu
#define A_71088 0x71088u
#define A_7108C 0x7108Cu
#define A_71090 0x71090u
#define A_71098 0x71098u
#define A_710E4 0x710E4u
#define A_710EC 0x710ECu
#define A_715D4 0x715D4u
#define A_71A54 0x71A54u
#define A_73AB4 0x73AB4u
#define A_73AB8 0x73AB8u
#define A_7503C 0x7503Cu
#define A_75044 0x75044u
#define A_75048 0x75048u
#define A_7504C 0x7504Cu
#define A_75050 0x75050u
#define A_7505C 0x7505Cu
#define A_75060 0x75060u
#define A_75064 0x75064u
#define A_75070 0x75070u
#define A_75090 0x75090u
#define A_750A8 0x750A8u
#define A_750C0 0x750C0u
#define A_750D8 0x750D8u
#define A_751F0 0x751F0u
#define A_753E4 0x753E4u
#define A_753E8 0x753E8u
#define A_753EC 0x753ECu
#define A_75B0C 0x75B0Cu
#define A_7BCCC 0x7BCCCu
#define A_7BCD4 0x7BCD4u
#define A_7BCD8 0x7BCD8u
#define A_7BCF0 0x7BCF0u
#define A_7BD08 0x7BD08u
#define A_7BD0C 0x7BD0Cu
#define A_7BD10 0x7BD10u
#define A_7BD14 0x7BD14u
#define A_7BD2C 0x7BD2Cu
#define A_7BD44 0x7BD44u
#define A_7BD5C 0x7BD5Cu
#define A_7BD74 0x7BD74u
#define A_7BD8C 0x7BD8Cu
#define A_7BDA4 0x7BDA4u
#define A_7BDBC 0x7BDBCu
#define A_7BDD4 0x7BDD4u
#define A_7BDD8 0x7BDD8u
#define A_7BDDC 0x7BDDCu
#define A_7BDE0 0x7BDE0u
#define A_7BDE4 0x7BDE4u
#define A_7BDE8 0x7BDE8u
#define A_7BDEC 0x7BDECu
#define A_7BDF0 0x7BDF0u
#define A_7BDF4 0x7BDF4u
#define A_7BE04 0x7BE04u
#define A_7BE14 0x7BE14u
#define A_7BE18 0x7BE18u
#define A_7BE1C 0x7BE1Cu
#define A_4A74C 0x4A74Cu
#define A_5A5DC 0x5A5DCu
#define A_60098 0x60098u
#define A_6E05C 0x6E05Cu
#define A_6F068 0x6F068u
#define A_6FC40 0x6FC40u
#define A_6FC4C 0x6FC4Cu
#define A_6FCA8 0x6FCA8u
#define A_715D8 0x715D8u
#define A_74928 0x74928u
#define A_7499C 0x7499Cu
#define A_75CCC 0x75CCCu
#define A_7BD09 0x7BD09u
#define A_7BD0D 0x7BD0Du
#define A_7BD11 0x7BD11u

/* ----- module load addresses ----- */

#define CODE_POLY 0x08F00u
#define CODE_CODE 0x23028u
#define CODE_DASHBD1 0x61058u
#define CODE_DASHBD2 0x68C44u
#define CODE_CAR 0x5AC9Cu
#define CODE_CONTROL 0x6DE54u

#endif
