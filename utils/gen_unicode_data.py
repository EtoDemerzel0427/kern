#!/usr/bin/env python3
"""Writes lib/std/unicode_data.kn: the Unicode properties std::format needs.

For every code point: its Grapheme_Cluster_Break, Extended_Pictographic and
Indic_Conjunct_Break (UAX #29, for extended grapheme clusters), whether
C++ estimates its width as 2 ([format.string.std]), whether the debug
format escapes it by its General_Category (Separator or Other) and whether
it has Grapheme_Extend ([format.string.escaped]).

The data is Python's unicodedata, which is built from the Unicode
Character Database; Python 3.15 has Unicode 17.0 and the functions for
grapheme clusters. Grapheme_Extend is not in unicodedata: it is
Grapheme_Cluster_Break=Extend without Emoji_Modifier (UAX #29 defines
Extend as the two together), which is checked against ICU when ICU is
there.

Usage: python3.15 utils/gen_unicode_data.py > lib/std/unicode_data.kn
"""

import sys
import unicodedata as ucd

if not hasattr(ucd, "iter_graphemes"):
    sys.exit("needs Python 3.15 or later (unicodedata with grapheme clusters)")

GCB = ["Other", "Control", "LF", "CR", "Extend", "Prepend", "SpacingMark",
       "L", "V", "T", "ZWJ", "LV", "LVT", "Regional_Indicator"]
INCB = {"None": 0, "Linker": 1, "Consonant": 2, "Extend": 3}
EMOJI_MODIFIERS = range(0x1F3FB, 0x1F400)

# [format.string.std]: East_Asian_Width W or F, and three blocks.
WIDE_BLOCKS = [(0x4DC0, 0x4DFF), (0x1F300, 0x1F5FF), (0x1F900, 0x1F9FF)]

LEAF = 16   # code points in a leaf block
MID = 32    # leaf blocks in a middle block


def properties(c):
    ch = chr(c)
    gcb = GCB.index(ucd.grapheme_cluster_break(ch))
    wide = (ucd.east_asian_width(ch) in ("W", "F")
            or any(lo <= c <= hi for lo, hi in WIDE_BLOCKS))
    escape = ucd.category(ch)[0] in "ZC" and c != 0x20
    grapheme_extend = GCB[gcb] == "Extend" and c not in EMOJI_MODIFIERS
    return (gcb
            | ucd.extended_pictographic(ch) << 4
            | INCB[ucd.indic_conjunct_break(ch)] << 5
            | wide << 7
            | escape << 8
            | grapheme_extend << 9)


def check_with_icu(props):
    """Grapheme_Extend and the rest against ICU, if it is there."""
    import ctypes
    import ctypes.util
    import glob
    paths = glob.glob("/opt/homebrew/opt/icu4c/lib/libicuuc.*.dylib") + \
        glob.glob("/usr/lib/*/libicuuc.so.*")
    if not paths:
        print("ICU not found: not checked", file=sys.stderr)
        return
    icu = ctypes.CDLL(paths[0])
    version = None
    for v in range(60, 100):
        if hasattr(icu, f"u_hasBinaryProperty_{v}"):
            version = v
    has = getattr(icu, f"u_hasBinaryProperty_{version}")
    has.restype = ctypes.c_byte
    value = getattr(icu, f"u_getIntPropertyValue_{version}")
    getversion = getattr(icu, f"u_getUnicodeVersion_{version}")
    info = (ctypes.c_uint8 * 4)()
    getversion(info)
    if f"{info[0]}.{info[1]}" != ".".join(ucd.unidata_version.split(".")[:2]):
        print(f"ICU has Unicode {info[0]}.{info[1]}: not checked", file=sys.stderr)
        return
    GRAPHEME_EXTEND, EXTENDED_PICTOGRAPHIC = 11, 64
    GRAPHEME_CLUSTER_BREAK, EAST_ASIAN_WIDTH = 0x1012, 0x1004
    # ICU's numbering of Grapheme_Cluster_Break and East_Asian_Width.
    icu_gcb = ["Other", "Control", "CR", "Extend", "L", "LF", "LV", "LVT", "T",
               "V", "SpacingMark", "Prepend", "Regional_Indicator", "E_Base",
               "E_Base_GAZ", "E_Modifier", "Glue_After_Zwj", "ZWJ"]
    icu_eaw = ["N", "A", "H", "F", "Na", "W"]
    INDIC_CONJUNCT_BREAK, GENERAL_CATEGORY = 0x101A, 0x1005
    icu_incb = ["None", "Consonant", "Extend", "Linker"]
    # Cn, Zs, Zl, Zp, Cc, Cf, Co, Cs.
    icu_escaped = {0, 12, 13, 14, 15, 16, 17, 18}
    for c in range(0x110000):
        p = props[c]
        assert bool(p >> 9 & 1) == bool(has(c, GRAPHEME_EXTEND)), hex(c)
        assert bool(p >> 4 & 1) == bool(has(c, EXTENDED_PICTOGRAPHIC)), hex(c)
        assert GCB[p & 15] == icu_gcb[value(c, GRAPHEME_CLUSTER_BREAK)], hex(c)
        assert ucd.east_asian_width(chr(c)) == icu_eaw[value(c, EAST_ASIAN_WIDTH)], hex(c)
        assert (p >> 5 & 3) == INCB[icu_incb[value(c, INDIC_CONJUNCT_BREAK)]], hex(c)
        assert bool(p >> 8 & 1) == (value(c, GENERAL_CATEGORY) in icu_escaped and c != 0x20), hex(c)
    print(f"checked against ICU {version}", file=sys.stderr)


def main():
    props = [properties(c) for c in range(0x110000)]
    check_with_icu(props)

    classes = sorted(set(props))
    assert len(classes) <= 256
    class_of = {p: i for i, p in enumerate(classes)}

    leaves, mids, top = {}, {}, []
    leaf_ids = []
    for b in range(0, 0x110000, LEAF):
        block = tuple(class_of[p] for p in props[b:b + LEAF])
        leaf_ids.append(leaves.setdefault(block, len(leaves)))
    for b in range(0, len(leaf_ids), MID):
        top.append(mids.setdefault(tuple(leaf_ids[b:b + MID]), len(mids)))
    assert len(mids) <= 256 and len(leaves) <= 65536

    # The lookup, as unicode.kn does it.
    leaf_list = [x for block in leaves for x in block]
    mid_list = [x for block in mids for x in block]
    for c in range(0x110000):
        leaf = mid_list[top[c // (LEAF * MID)] * MID + c // LEAF % MID]
        assert classes[leaf_list[leaf * LEAF + c % LEAF]] == props[c]

    def emit(kind, name, values, per_line, fmt):
        print(f"constexpr array<{kind}, {len(values)}> {name} = {{")
        lines = [", ".join(fmt(v) for v in values[i:i + per_line])
                 for i in range(0, len(values), per_line)]
        print("    " + ",\n    ".join(lines))
        print("};")
        print()

    size = len(top) + 2 * len(mid_list) + len(leaf_list) + 2 * len(classes)
    print(f"""// Generated by utils/gen_unicode_data.py from Unicode {ucd.unidata_version}. Do not edit.
//
// The properties of every code point that std::format needs (unicode.kn),
// in a three-level table of {size} bytes: unicode_top[c >> 9] picks a block
// of 32 in unicode_mid, whose entry (c >> 4) % 32 picks a block of 16 in
// unicode_leaf, whose entry c % 16 is the code point's class, an index
// into unicode_class. The bits of a class:
//   0-3  Grapheme_Cluster_Break: 0 Other, 1 Control, 2 LF, 3 CR, 4 Extend,
//        5 Prepend, 6 SpacingMark, 7 L, 8 V, 9 T, 10 ZWJ, 11 LV, 12 LVT,
//        13 Regional_Indicator
//   4    Extended_Pictographic
//   5-6  Indic_Conjunct_Break: 0 None, 1 Linker, 2 Consonant, 3 Extend
//   7    estimated width 2 ([format.string.std])
//   8    General_Category Separator or Other, and not U+0020: escaped by
//        the debug format ([format.string.escaped])
//   9    Grapheme_Extend
""")
    emit("uint16_t", "unicode_class", classes, 8, lambda v: f"0x{v:03x}")
    emit("uint8_t", "unicode_top", top, 16, str)
    emit("uint16_t", "unicode_mid", mid_list, 16, str)
    emit("uint8_t", "unicode_leaf", leaf_list, 16, str)


main()
