// SPDX-License-Identifier: MIT
// Copyright (c) 2026 sensus-oss. See LICENSE-hud.txt.
// Frame builders and channel constants from elliotnash/sensus-hud-research
// tile/probe/probe.c at 449ab1e2edd4bc0977f11618faa64983d9c50bf7.
// Adapted for one fixed key per supported direction. No cycling, demo payload,
// mass deletion of picture slots or road names. One worker owns the builders.
#pragma once
namespace windshield {
namespace wire {
static_assert(sizeof(DWORD)==4 && sizeof(unsigned short)==2,"IHU frame layout");
/* ------------------------------------------------------------ names + layout */
static const wchar_t QUEUE_NAME[]    = L"UI_FUNCDB_QUEUE_FUNCTION_14";
static const wchar_t SYNC_NAME[]     = L"UI_FUNCDB_QUEUE_SYNC_FUNCTION_14";
static const wchar_t FUNCWAIT_NAME[] = L"UI_FUNCDB_SERVER_FUNCWAIT_14";

static const wchar_t WAKE[] = L"EVHANDLER_EVNAME_DIMMANAGER.EXE";
#define OFF_WRITE  0x08u
#define OFF_READ   0x0Cu
#define OFF_SYNC   0x10u
#define OFF_DATA   0x14u
#define SIZE_MARK  0x10410u
#define CAP_BYTES  0x10400u
#define MAP_BYTES  SIZE_MARK
#define ERR_ALREADY_EXISTS 183u
#define SEQ_BASE   0x0000D870u
#define KEY_CROSS  0x00000001u
/* ambRoadNum: 0 draws the keyed glyph on the HUD (we want to SEE it), 2 blanks the HUD pictograph */
#define AMB_SHOW 0u
/* ------------------------------------------------------------ RE-derived WIRE FORMATS.
 * These byte layouts are what DimManager's FunctionDB server accepts (reverse-engineered and
 * byte-verified on-car); only the format is reused here - the sequencing/timing is our own.
 * Only the current distance is supplied by the app. */

/* A captured guide (funcID 0x000E000D): ManeuverIcon + ThreeImagesArea + RoadNumberIcon +
 * ExitNumberIcon + LaneInfo, kept by value. We override only the key + maneuver scalars (and zero the
 * lane count). The 0x1E37.... presence-markers are a foreign heap address the receiver treats as
 * present/absent and never dereferences, so replaying them is safe. ThreeImagesArea.imageID (word 86)
 * is baked = 6, the family that rasterises via injection. */
static const DWORD GUIDE[] = {
  0x000E000D,0x1E37DD30,0x00000003,0x00000001,0x00000007,0x0000000A,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000001,0x00000001,0x00000001,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000001,0x0000B3BB,0xFFFFFFFF,0x00000001,0x00001011,
  0x00000004,0x00000001,0x00000000,0x00000000,0x00000002,0x00000013,0x00000001,0xFFFFFFFF,
  0x00000000,0x00000000,0x0000000F,0x00000013,0x1E37DF70,0x00000002,0x00000006,0x0000000C,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000001,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x1E37E030,0x00000005,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x7FFFFFFF,
  0x000000FF,0x000000FF,0x000000FF,0x000000FF,0x000000FF,0x000000FF,0x000000FF,0x000000FF,
  0x000000FF,0x00000000,0x00007FFF,0x00007FFF,0xFFFFFFFF,0x7FFFFFFF,0x000000FF,0x000000FF,
  0x000000FF,0x000000FF,0x000000FF,0x000000FF,0x7FFFFFFF,0x000000FF,0x000000FF,0x000000FF,
  0x000000FF,0x000000FF,0x000000FF,0x00000000,0x00000000,0x1E37E1A0,0x00000005,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x1E37E2A0,0x00000120,0x00000055,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000003,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000040,0x00000004,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000004,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000001,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,
};
#define GUIDE_WORDS (DWORD)(sizeof GUIDE / sizeof GUIDE[0])
/* ManeuverIcon word offsets into a guide (verified against the capture) */
#define W_CROSSNO   67u
#define W_ROUTESEQ  68u
#define W_SYMTYPE   70u
#define W_CONNDIR   71u
#define W_ROUTEDIR  72u
#define W_CROSSDSP  76u
#define W_LANECNT   292u
#define W_LANEARR   297u                               /* available[16], route[16], highlight[16] = 48 words */

/* A captured TbTArea (funcID 0x000E0004). With Header actId->0 and numberOfItems->0 DimManager reads it
 * as a DEACTIVATE of the TBT screen (its hide path), so the HUD/DIM leave the nav layout. Used only for
 * end-nav; the arrow/neutral frames are built below. */
static const DWORD DEACT_BASE[] = {
  0x000E0004,0x16A416F0,0x00000001,0x00000001,0x0000000A,0x16A45A00,0x00000001,0x00000002,
  0x00000003,0x00000004,0x00000005,0x00000006,0x00000007,0x00000008,0x00000009,0x0000000A,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000001,
  0x00000001,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000001,0x00000001,
  0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,0x00000001,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x0000000C,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x0000000C,
  0x00610043,0x0063006C,0x006C0075,0x00740061,0x006E0069,0x20260067,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,
  0x00000000,0x00000000,0x00000000,0x00000000,0xFFFFFFFF,0xFFFFFFFF,0x00000000,0xFFFFFFFF,
  0x00000000,
};
#define DEACT_WORDS (DWORD)(sizeof DEACT_BASE / sizeof DEACT_BASE[0])

/* TbTArea item template (the factory layout): three text items (Next:, distance, road), five keyed glyph
 * items (type 0x2X), one filler, one combined text item. IT_TYPE has the glyph items; IT_TYPE_NEUTRAL
 * zeroes them (text, no glyph). */
#define ITEMS 10
static const DWORD IT_ID[16]          = { 1,2,3,4,5,6,7,8,9,10, 0,0,0,0,0,0 };
static const DWORD IT_TYPE[16]        = { 1,1,1,0x21,0x26,0x27,0,1,0x2A,0x2C, 0,0,0,0,0,0 };
static const DWORD IT_ALIGN[16]       = { 0,0,0,1,1,1,1,1,1,1, 0,0,0,0,0,0 };
static const DWORD IT_TRUN[16]        = { 1,1,1,1,1,1,1,1,1,1, 0,0,0,0,0,0 };
#define NAME_NEXT 0
#define NAME_DIST 1
#define NAME_ROAD 2
#define NAME_BOTH 7                                    /* the HUD's own combined text banner (itemID 8) */

/* ------------------------------------------------------------ text packing (ASCII -> UTF-16LE NString) */
static int ascii_u16(unsigned short *out, int cap, const char *s)
{
  int n = 0;
  while (n < cap - 1 && s[n]) { out[n] = (unsigned short)(unsigned char)s[n]; n++; }
  out[n] = 0;
  return n;
}
static void put_name(DWORD *b, int *w, const unsigned short *s, int n)
{
  int i; DWORD cur = 0;
  b[(*w)++] = (DWORD)n;
  for (i = 0; i < n; i++) { if (i & 1) b[(*w)++] = cur | ((DWORD)s[i] << 16); else cur = s[i]; }
  if (n & 1) b[(*w)++] = cur;
}

/* ------------------------------------------------------------ frame builders */
static DWORD build_guide(DWORD *g, DWORD routeSeq, DWORD crossNo, DWORD sym, DWORD rdir, DWORD cdir, DWORD cdsp)
{
  DWORD i; int k;
  for (i = 0; i < GUIDE_WORDS; i++) g[i] = GUIDE[i];
  g[W_CROSSNO]  = crossNo;
  g[W_ROUTESEQ] = routeSeq;
  g[W_SYMTYPE]  = sym;
  g[W_CONNDIR]  = cdir;
  g[W_ROUTEDIR] = rdir;
  g[W_CROSSDSP] = cdsp;
  g[W_LANECNT]  = 0;
  for (k = 0; k < 48; k++) g[W_LANEARR + k] = 0;
  return GUIDE_WORDS;
}

/* build one TbTArea. it_type = IT_TYPE (keyed glyph) or IT_TYPE_NEUTRAL (no glyph). crossNo = the keyed
 * (routeSeq,crossNo) or CROSS_NEUTRAL for the unconditional show. combined adds the HUD text banner (id8). */
static DWORD build_tbt(DWORD *a, DWORD routeSeq, DWORD crossNo, const char *dist, const char *road,
                       const DWORD *it_type, DWORD ambNo, int combined)
{
  static unsigned short names16[16][180];
  static char both[240];
  int len[16], i, w = 0;

  for (i = 0; i < 16; i++) { len[i] = 0; names16[i][0] = 0; }
  len[NAME_NEXT] = ascii_u16(names16[NAME_NEXT], 180, "Next:");
  len[NAME_DIST] = ascii_u16(names16[NAME_DIST], 180, dist);
  len[NAME_ROAD] = ascii_u16(names16[NAME_ROAD], 180, road);
  if (combined) {
    int o = 0; const char *p;
    for (p = dist; *p && o < 239; p++) both[o++] = *p;
    if (dist[0] && road[0] && o < 239) both[o++] = ' ';
    for (p = road; *p && o < 239; p++) both[o++] = *p;
    both[o] = 0;
    len[NAME_BOTH] = ascii_u16(names16[NAME_BOTH], 180, both);
  }

  a[w++] = 0x000E0004;                                 /* funcID = TbTArea */
  a[w++] = 1;                                           /* Header presence marker */
  a[w++] = 1;                                           /* tbtTypeActivationIdentifier: show */
  a[w++] = 1;                                           /* tbtTypeDeActivationIdentifier */
  a[w++] = ITEMS;                                       /* numberOfItems */
  a[w++] = 1;                                           /* Item presence marker */
  for (i = 0; i < 16; i++) a[w++] = IT_ID[i];
  for (i = 0; i < 16; i++) a[w++] = it_type[i];
  for (i = 0; i < 16; i++) a[w++] = IT_ALIGN[i];
  for (i = 0; i < 16; i++) a[w++] = IT_TRUN[i];
  for (i = 0; i < 16; i++) a[w++] = 0;                  /* select */
  for (i = 0; i < 16; i++) a[w++] = (DWORD)len[i];      /* value = each name's char count */
  for (i = 0; i < 16; i++) put_name(a, &w, names16[i], len[i]);
  a[w++] = routeSeq;                                   /* trailer: routeSeqNo */
  a[w++] = crossNo;                                    /* tbtInfoCrossNo */
  a[w++] = 0xFFFFFFFF;                                 /* notGuideTbtInfoNo */
  a[w++] = ambNo;                                       /* ambRoadNum */
  a[w++] = 1;                                           /* isApproachingTbT */
  return (DWORD)w;
}

static DWORD build_deact(DWORD *d)
{
  DWORD i;
  for (i = 0; i < DEACT_WORDS; i++) d[i] = DEACT_BASE[i];
  d[2] = 0;                                              /* Header actId 1 -> 0  */
  d[4] = 0;                                              /* numberOfItems 10 -> 0 */
  return DEACT_WORDS;
}

struct Frame {
    DWORD data[512];
    DWORD size;
    static_assert(GUIDE_WORDS<=512 && DEACT_WORDS<=512,"frame buffer");
    // Reserve separate keys. A repeated key must always mean the very same glyph.
    static DWORD key(unsigned dir) { return SEQ_BASE + dir/2; }
    void prepare(unsigned dir) {
        size=build_guide(data,key(dir),KEY_CROSS,1,dir,0,dir/2);
    }
    void arrow(unsigned dir,unsigned meters) {
        char label[16]; unsigned i=sizeof label;
        label[--i]=0; label[--i]='m'; label[--i]=' ';
        do { label[--i]=char('0'+meters%10); meters/=10; } while(meters);
        size=build_tbt(data,key(dir),KEY_CROSS,label+i,"",IT_TYPE,AMB_SHOW,1);
    }
    void clear() { size=build_deact(data); }
};
enum : unsigned { MappingSize=MAP_BYTES,Capacity=CAP_BYTES,Write=OFF_WRITE/4,Read=OFF_READ/4,
                  State=OFF_SYNC/4,Data=OFF_DATA/4,Existing=ERR_ALREADY_EXISTS };
#undef OFF_WRITE
#undef OFF_READ
#undef OFF_SYNC
#undef OFF_DATA
#undef SIZE_MARK
#undef CAP_BYTES
#undef MAP_BYTES
#undef ERR_ALREADY_EXISTS
#undef SEQ_BASE
#undef KEY_CROSS
#undef AMB_SHOW
#undef GUIDE_WORDS
#undef W_CROSSNO
#undef W_ROUTESEQ
#undef W_SYMTYPE
#undef W_CONNDIR
#undef W_ROUTEDIR
#undef W_CROSSDSP
#undef W_LANECNT
#undef W_LANEARR
#undef DEACT_WORDS
#undef ITEMS
#undef NAME_NEXT
#undef NAME_DIST
#undef NAME_ROAD
#undef NAME_BOTH
} // wire
} // windshield
