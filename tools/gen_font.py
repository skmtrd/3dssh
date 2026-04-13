#!/usr/bin/env python3
"""
3DS ターミナル用ビットマップフォント生成
HackGen35ConsoleNF: 半角(6×12) + 全角(12×12)
"""
from PIL import Image, ImageDraw, ImageFont
import os

CELL_W  = 6
CELL_H  = 12
CELL_W2 = CELL_W * 2   # 全角セル幅 12px
THRESHOLD = 80

# ── 半角グリフマップ ──────────────────────────────────────────
CHAR_MAP = {}
for cp in range(0x20, 0x7F):
    CHAR_MAP[cp] = cp - 0x20  # 0-94

special_narrow = [
    # Box drawing
    0x2500,0x2501,0x2502,0x2503,
    0x250C,0x250D,0x250E,0x250F,0x2510,0x2511,0x2512,0x2513,
    0x2514,0x2515,0x2516,0x2517,0x2518,0x2519,0x251A,0x251B,
    0x251C,0x251D,0x251E,0x251F,0x2520,0x2521,0x2522,0x2523,
    0x2524,0x2525,0x2526,0x2527,0x2528,0x2529,0x252A,0x252B,
    0x252C,0x252D,0x252E,0x252F,0x2530,0x2531,0x2532,0x2533,
    0x2534,0x2535,0x2536,0x2537,0x2538,0x2539,0x253A,0x253B,
    0x253C,0x253D,0x253E,0x253F,
    0x2550,0x2551,
    0x2554,0x2557,0x255A,0x255D,
    0x2560,0x2563,0x2566,0x2569,0x256C,
    # Block elements
    0x2580,0x2581,0x2582,0x2583,0x2584,0x2585,0x2586,0x2587,0x2588,
    0x2589,0x258A,0x258B,0x258C,0x258D,0x258E,0x258F,0x2590,
    0x2591,0x2592,0x2593,0x2594,0x2595,
    # Simple arrows
    0x2190,0x2191,0x2192,0x2193,0x2194,0x2195,
    # Double/bold arrows
    0x21D0,0x21D1,0x21D2,0x21D3,0x21D4,0x21D5,
    # Misc arrows
    0x21B5,0x21AA,0x21A9,0x2934,0x2935,
    # Math
    0x00B1,0x00D7,0x00F7,0x00B0,0x00B7,
    0x2260,0x2264,0x2265,0x221E,0x2248,0x2261,
    0x00B2,0x00B3,0x00BC,0x00BD,0x00BE,
    0x2207,0x2202,0x2211,0x220F,0x221A,
    0x2208,0x2209,0x2229,0x222A,0x2282,0x2283,
    # Punctuation / misc
    0x2022,0x2023,0x2024,0x2025,0x2026,
    0x2018,0x2019,0x201C,0x201D,
    0x2013,0x2014,
    0x00A9,0x00AE,0x2122,
    0x00AB,0x00BB,
    # Geometric shapes
    0x25A0,0x25A1,0x25AA,0x25AB,
    0x25B2,0x25B3,0x25B6,0x25B7,
    0x25BC,0x25BD,0x25C0,0x25C1,
    0x25CB,0x25CF,0x25C6,0x25C7,
    0x25E6,
    # Check/cross/star
    0x2713,0x2714,0x2717,0x2718,
    0x2605,0x2606,0x2764,
    # Dingbats
    *range(0x2700, 0x27C0),
    # Miscellaneous Technical (⏵ U+23F5 等を含む)
    *range(0x2300, 0x2400),
    # Enclosed Alphanumerics ①②③
    *range(0x2460, 0x2500),
    # Supplemental Arrows
    *range(0x27F0, 0x2800),
    *range(0x2900, 0x2980),
    # Letterlike / Number Forms / Currency
    *range(0x2100, 0x2200),
    *range(0x20A0, 0x20D0),
    # Superscript / Subscript
    *range(0x2070, 0x20A0),
    # Braille patterns (進捗バー等で使われる)
    *range(0x2800, 0x2900),
    # Misc Math Symbols
    *range(0x27C0, 0x2800),
    *range(0x2980, 0x2A00),
    *range(0x2A00, 0x2B00),
    # Geometric Shapes + Extended
    *range(0x25A0, 0x2600),
    *range(0x2B00, 0x2C00),   # Misc Symbols and Arrows / Geometric Shapes Extended
    # Misc Symbols
    *range(0x2600, 0x2700),
    # Powerline + Nerd Font PUA (全範囲)
    *range(0xE000, 0xE100),   # Pomicons + extra
    *range(0xE0A0, 0xE0D5),   # Powerline
    *range(0xE200, 0xE2A9),   # Nerd Fonts Extra
    *range(0xE700, 0xE800),   # Devicons (拡張含む)
    # Font Awesome (全体)
    *range(0xF000, 0xF400),
    # Octicons
    *range(0xF400, 0xF500),
    # Material Design Icons
    *range(0xF500, 0xF700),
    # More Nerd Font
    *range(0xF700, 0xF900),
    # Braille (used by some tools)
    # Latin extended
    0x00C0,0x00C1,0x00C2,0x00C3,0x00C4,0x00C5,0x00C6,
    0x00C7,0x00C8,0x00C9,0x00CA,0x00CB,
    0x00CC,0x00CD,0x00CE,0x00CF,
    0x00D0,0x00D1,0x00D2,0x00D3,0x00D4,0x00D5,0x00D6,0x00D8,
    0x00D9,0x00DA,0x00DB,0x00DC,0x00DD,0x00DE,0x00DF,
    0x00E0,0x00E1,0x00E2,0x00E3,0x00E4,0x00E5,0x00E6,
    0x00E7,0x00E8,0x00E9,0x00EA,0x00EB,
    0x00EC,0x00ED,0x00EE,0x00EF,
    0x00F0,0x00F1,0x00F2,0x00F3,0x00F4,0x00F5,0x00F6,0x00F8,
    0x00F9,0x00FA,0x00FB,0x00FC,0x00FD,0x00FE,0x00FF,
]
idx = 95
for cp in special_narrow:
    if cp not in CHAR_MAP:
        CHAR_MAP[cp] = idx
        idx += 1
NGLYPHS = idx
print(f"Narrow glyphs: {NGLYPHS}")

# ── 全角グリフマップ ──────────────────────────────────────────
WIDE_CHAR_MAP = {}
wide_chars = []
wide_chars += list(range(0x3041, 0x3097))   # ひらがな
wide_chars += list(range(0x30A0, 0x30FF))   # カタカナ
wide_chars += list(range(0x4E00, 0x9FA6))   # CJK統合漢字 (約20,000字)
wide_chars += list(range(0x3000, 0x3040))   # CJK記号・句読点全域
wide_chars += list(range(0xFF00, 0xFFEF))  # 全角英数・記号全域
wide_chars += [
    0x25A1,0x25CB,0x25C6,                   # □○◆
    0x2018,0x2019,0x201C,0x201D,            # curly quotes
]
wide_idx = 0
for cp in wide_chars:
    if cp not in WIDE_CHAR_MAP:
        WIDE_CHAR_MAP[cp] = wide_idx
        wide_idx += 1
NGLYPHS_WIDE = wide_idx
print(f"Wide glyphs:   {NGLYPHS_WIDE}")

# ── フォント読み込み ─────────────────────────────────────────
def load_font(path, size):
    if os.path.exists(path):
        try:
            f = ImageFont.truetype(path, size)
            print(f"Font: {path} @ {size}px")
            return f
        except Exception as e:
            print(f"  skip {path}: {e}")
    return None

# 半角: Terminus (クリアなピクセルフォント)
font_narrow = (
    load_font(os.path.expanduser('~/Library/Fonts/TerminusTTF-4.49.3.ttf'), CELL_H) or
    load_font('/System/Library/Fonts/Menlo.ttc', CELL_H) or
    ImageFont.load_default()
)

# 全角: HackGen35 (日本語対応)
font_wide = (
    load_font(os.path.expanduser('~/Library/Fonts/HackGen35ConsoleNF-Regular.ttf'), CELL_H) or
    font_narrow
)

# 追加フォールバック: Apple Symbols (macOS システムフォント、記号カバレッジ広い)
font_symbols = (
    load_font('/System/Library/Fonts/Apple Symbols.ttf', CELL_H) or
    load_font('/Library/Fonts/Arial Unicode.ttf', CELL_H) or
    None
)
if font_symbols:
    print(f"  Apple Symbols loaded as fallback")

font = font_narrow  # render_glyph のデフォルト

def render_glyph(ch, w, h, fnt):
    img = Image.new('L', (w, h), 0)
    draw = ImageDraw.Draw(img)
    try:
        bbox = fnt.getbbox(ch)
        if bbox and bbox[2] > bbox[0]:
            cw = bbox[2] - bbox[0]
            ch2 = bbox[3] - bbox[1]
            ox = max(0, (w - cw) // 2) - bbox[0]
            oy = max(0, (h - ch2) // 2) - bbox[1]
            draw.text((ox, oy), ch, font=fnt, fill=255)
        else:
            draw.text((0, 0), ch, font=fnt, fill=255)
    except Exception:
        pass
    return img

# Terminus の .notdef（グリフ未定義）パターン = 外枠の □
# このパターンが返ってきた場合は「グリフなし」とみなしてフォールバックする
_notdef_img = render_glyph(chr(0xFFFF), CELL_W, CELL_H, font_narrow)
_notdef_px = list(_notdef_img.getdata())
TERMINUS_NOTDEF = []
for _row in range(CELL_H):
    _b = 0
    for _col in range(CELL_W):
        if _notdef_px[_row * CELL_W + _col] >= THRESHOLD:
            _b |= (1 << (CELL_W - 1 - _col))
    TERMINUS_NOTDEF.append(_b)

# ── 半角グリフ生成 (Terminus → HackGen35 → Apple Symbols フォールバック) ──
def render_rows(cp, fnt):
    img = render_glyph(chr(cp), CELL_W, CELL_H, fnt)
    pixels = list(img.getdata())
    rows = []
    for row in range(CELL_H):
        byte = 0
        for col in range(CELL_W):
            if pixels[row * CELL_W + col] >= THRESHOLD:
                byte |= (1 << (CELL_W - 1 - col))
        rows.append(byte)
    return rows

glyph_bitmaps = [[0] * CELL_H for _ in range(NGLYPHS)]
empty_cps = set()
for cp, atlas_idx in CHAR_MAP.items():
    rows = render_rows(cp, font_narrow)
    # 空グリフ または Terminus の notdef パターン → HackGen35 にフォールバック
    if cp > 0x7E and (all(b == 0 for b in rows) or rows == TERMINUS_NOTDEF):
        rows = render_rows(cp, font_wide)
    if all(b == 0 for b in rows) and cp > 0x7E and font_symbols:
        rows = render_rows(cp, font_symbols)
    if all(b == 0 for b in rows) and cp > 0x7E:
        empty_cps.add(cp)
    else:
        glyph_bitmaps[atlas_idx] = rows

# 空グリフはテーブルから除外 (font_glyph_index が '?' にフォールバックする)
for cp in empty_cps:
    del CHAR_MAP[cp]
print(f"  narrow: {len(CHAR_MAP)} glyphs ({len(empty_cps)} empty excluded)")

# ── Shinonome BDF パーサー ────────────────────────────────────
def jis208_to_unicode(enc):
    row = (enc >> 8) & 0xFF
    col = enc & 0xFF
    try:
        return ord(bytes([row | 0x80, col | 0x80]).decode('euc-jp'))
    except Exception:
        return None

def parse_shinonome_bit(filepath, cell_w, cell_h):
    """Shinonome .bit ファイル（@/. 形式）を解析 → {unicode: [row_bits, ...]}"""
    glyphs = {}
    try:
        with open(filepath, 'r', encoding='latin-1') as f:
            lines = f.readlines()
    except Exception as e:
        print(f"Shinonome load failed: {e}")
        return glyphs
    encoding = None
    bitmap_rows = []
    in_bitmap = False
    for line in lines:
        s = line.rstrip()
        if s.startswith('ENCODING '):
            encoding = int(s.split()[1])
        elif s == 'BITMAP':
            in_bitmap = True; bitmap_rows = []
        elif s.startswith('ENDCHAR'):
            if in_bitmap and encoding is not None:
                cp = jis208_to_unicode(encoding)
                if cp is not None:
                    rows = []
                    for i in range(cell_h):
                        bits = 0
                        if i < len(bitmap_rows):
                            for pos, ch in enumerate(bitmap_rows[i]):
                                if ch == '@' and pos < cell_w:
                                    bits |= (1 << (cell_w - 1 - pos))
                        rows.append(bits)
                    glyphs[cp] = rows
            in_bitmap = False; encoding = None; bitmap_rows = []
        elif in_bitmap:
            bitmap_rows.append(s)
    return glyphs

SHINONOME_BIT = '/tmp/shinonome-font/12/kanjic/font_src.bit'
shinonome = parse_shinonome_bit(SHINONOME_BIT, CELL_W2, CELL_H)
print(f"Shinonome glyphs loaded: {len(shinonome)}")

# ── 全角グリフ生成 (Shinonome優先 / HackGen35フォールバック) ──
WIDE_SCALE = 4
RW2 = CELL_W2 * WIDE_SCALE
RH2 = CELL_H  * WIDE_SCALE
font_wide_big = (
    load_font(os.path.expanduser('~/Library/Fonts/HackGen35ConsoleNF-Regular.ttf'), RH2) or
    font_narrow
)

wide_bitmaps = [[0] * CELL_H for _ in range(NGLYPHS_WIDE)]
shinon_used = hackgen_used = 0
for cp, atlas_idx in WIDE_CHAR_MAP.items():
    if cp in shinonome:
        wide_bitmaps[atlas_idx] = shinonome[cp][:]
        shinon_used += 1
    else:
        img_big = render_glyph(chr(cp), RW2, RH2, font_wide_big)
        img_small = img_big.resize((CELL_W2, CELL_H), Image.LANCZOS)
        pixels = list(img_small.getdata())
        for row in range(CELL_H):
            word = 0
            for col in range(CELL_W2):
                if pixels[row * CELL_W2 + col] >= THRESHOLD:
                    word |= (1 << (CELL_W2 - 1 - col))
            wide_bitmaps[atlas_idx][row] = word
        hackgen_used += 1
print(f"  Shinonome: {shinon_used}  HackGen35 fallback: {hackgen_used}")

# ── デバッグ PNG (半角) ─────────────────────────────────────
DS = 4
ATLAS_COLS = 16
atlas_rows = (NGLYPHS + ATLAS_COLS - 1) // ATLAS_COLS
pw = ATLAS_COLS * CELL_W * DS
ph = atlas_rows * CELL_H * DS
preview = Image.new('RGB', (pw, ph), (0x1e,0x1e,0x2e))
pdraw = ImageDraw.Draw(preview)
for gi in range(NGLYPHS):
    col = gi % ATLAS_COLS; row = gi // ATLAS_COLS
    bx = col*CELL_W*DS; by = row*CELL_H*DS
    for r in range(CELL_H):
        bits = glyph_bitmaps[gi][r]
        for c in range(CELL_W):
            if bits & (1 << (CELL_W-1-c)):
                pdraw.rectangle([bx+c*DS,by+r*DS,bx+c*DS+DS-2,by+r*DS+DS-2],fill=(0xcd,0xd6,0xf4))
preview.save('tools/font_preview.png')

# ── デバッグ PNG (全角) ─────────────────────────────────────
ATLAS_COLS_W = 8
atlas_rows_w = (NGLYPHS_WIDE + ATLAS_COLS_W - 1) // ATLAS_COLS_W
pw2 = ATLAS_COLS_W * CELL_W2 * DS
ph2 = atlas_rows_w * CELL_H * DS
preview2 = Image.new('RGB', (pw2, ph2), (0x1e,0x1e,0x2e))
pdraw2 = ImageDraw.Draw(preview2)
for gi in range(NGLYPHS_WIDE):
    col = gi % ATLAS_COLS_W; row = gi // ATLAS_COLS_W
    bx = col*CELL_W2*DS; by = row*CELL_H*DS
    for r in range(CELL_H):
        bits = wide_bitmaps[gi][r]
        for c in range(CELL_W2):
            if bits & (1 << (CELL_W2-1-c)):
                pdraw2.rectangle([bx+c*DS,by+r*DS,bx+c*DS+DS-2,by+r*DS+DS-2],fill=(0xf3,0x8b,0xa8))
preview2.save('tools/font_wide_preview.png')
print("Preview: tools/font_preview.png + tools/font_wide_preview.png")

# ── C ファイル出力 ──────────────────────────────────────────
os.makedirs('source', exist_ok=True)
with open('source/font_data.c', 'w') as f:
    f.write('/* Auto-generated by tools/gen_font.py -- do not edit */\n')
    f.write('#include "font_atlas.h"\n\n')
    f.write(f'const int FONT_NGLYPHS      = {NGLYPHS};\n')
    f.write(f'const int FONT_WIDE_NGLYPHS = {NGLYPHS_WIDE};\n')
    f.write(f'const int FA_CELL_W         = {CELL_W};\n')
    f.write(f'const int FA_CELL_H         = {CELL_H};\n\n')

    # 半角グリフ
    f.write(f'const uint8_t font_glyphs[{NGLYPHS}][{CELL_H}] = {{\n')
    for gi in range(NGLYPHS):
        row_strs = ', '.join(f'0x{b:02x}' for b in glyph_bitmaps[gi])
        f.write(f'    {{ {row_strs} }},\n')
    f.write('};\n\n')

    # 全角グリフ (uint16_t)
    f.write(f'const uint16_t font_wide_glyphs[{NGLYPHS_WIDE}][{CELL_H}] = {{\n')
    for gi in range(NGLYPHS_WIDE):
        row_strs = ', '.join(f'0x{b:04x}' for b in wide_bitmaps[gi])
        f.write(f'    {{ {row_strs} }},\n')
    f.write('};\n\n')

    # 半角 Unicode マップ
    pairs = sorted(CHAR_MAP.items())
    f.write(f'const int FONT_UNICODE_MAP_LEN = {len(pairs)};\n')
    f.write(f'const uint32_t font_unicode_cps[{len(pairs)}] = {{\n    ')
    f.write(', '.join(str(cp) for cp, _ in pairs))
    f.write('\n};\n')
    f.write(f'const uint16_t font_unicode_idx[{len(pairs)}] = {{\n    ')
    f.write(', '.join(str(i) for _, i in pairs))
    f.write('\n};\n\n')

    # 全角 Unicode マップ
    wpairs = sorted(WIDE_CHAR_MAP.items())
    f.write(f'const int FONT_WIDE_MAP_LEN = {len(wpairs)};\n')
    f.write(f'const uint32_t font_wide_cps[{len(wpairs)}] = {{\n    ')
    f.write(', '.join(str(cp) for cp, _ in wpairs))
    f.write('\n};\n')
    f.write(f'const uint16_t font_wide_idx[{len(wpairs)}] = {{\n    ')
    f.write(', '.join(str(i) for _, i in wpairs))
    f.write('\n};\n')

print("Written: source/font_data.c")
