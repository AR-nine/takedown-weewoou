#pragma once
/* Guest VAs in the supported image. Names describe observed roles, not
 * recovered SDK symbols. Every field is little endian in guest RAM.
 * Objects owned by the game must not be dereferenced by presentation. */
enum TdFrameVA {
    TD_MAIN_LOOP = 0x00156400, /* 1564A0 loop -> tick, 1D9420 present */
    TD_MAIN_FRAME_TICK = 0x000165F0,
    TD_FRAME_STATE = 0x004A71A0,
    /* Frame + 2E1D0 -> mode, virtual slot +8 updates. At 17241
     * slot +C draws via 1A6A0, 20B30, 1AD00 or 134D0. */
    TD_FRAME_RENDER = 0x000171A0,
    TD_FRAME_UPDATE = 0x00017060, /* returns to 16BB8 */
    TD_RACE_ENABLED = 0x004D53BC, TD_WORLD_READY = 0x004A4B90, /* u8 */
    TD_RACE_WORLD = 0x0060EA00,
    TD_STEP_WORLD = 0x001AA720,
    /* Traffic manager = world + 4DE0 (EBX), -> 1A6B40 -> 1A9170. */
    TD_TRAFFIC_TICK = 0x001A20F0,
    /* Vehicle manager = world + 3C910 (EAX), -> 111CD0 -> 1135E0
     * -> 1066A0 velocity, 106500 impulse. */
    TD_STEP_VEHICLES = 0x00110AF0,
    TD_CONTACTS = 0x001135E0,
    /* Render entry depends on the view. Both 1AE2A0 and 1AE2F0
     * enter this dispatcher. 3FA20 -> 1ADA40 is the reflection pass. */
    TD_RENDER_WORLD = 0x001AE340,
    TD_RENDER_SECTORS = 0x001AD7A0,
    TD_SECTOR_LIST = 0x001AD510,
    TD_RENDER_ATOMICS = 0x000303D0, /* 31E10 / 31E70 -> 31AB0 */
    TD_DRAW_INDEXED = 0x001D7D10,
    TD_PLAYER_SLOT = 0x0064B38C, /* u32 car VA, +204 -> transform */
    /* 169D0 sets ESI, 1354A0 passes EAX to 1CA530.
     * 17060 also brackets the world step with FC710 / FC990. */
    TD_AUDIO_MANAGER = 0x0040B310,
    TD_AUDIO_TICK = 0x001354A0,
    TD_AUDIO_UPDATE = 0x000170B0,
    TD_AUDIO_DISPATCH = 0x001CA530
};
enum TdFrameOffset {
    TD_WORLD_TRAFFIC = 0x4DE0, TD_WORLD_VEHICLES = 0x3C910,
    TD_CAR_MATRIX = 0x204, TD_MATRIX_FORWARD = 32,
    TD_AUDIO_OBJECTS = 0x520, TD_AUDIO_COUNT = 0x528,
    TD_AUDIO_LIST = 0x2DDC, /* linked nodes: next +0, payload +8 */
    TD_SECTOR_GRID = 0x1C4, TD_SECTOR_RECORD_SIZE = 0x90,
    TD_SECTOR_PRIM = 0x80, TD_SECTOR_COUNT = 0x84,
    TD_SECTOR_INDICES = 0x88, TD_SECTOR_NEXT = 0x8C
};
