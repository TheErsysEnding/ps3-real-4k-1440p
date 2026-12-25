import os
import struct
import math
from PIL import Image, ImageDraw, ImageFont, ImageFilter

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "pkg_assets")
os.makedirs(OUT_DIR, exist_ok=True)

def load_font(size, bold=True):
    candidates = [
        r"C:\Windows\Fonts\segoeuib.ttf" if bold else r"C:\Windows\Fonts\segoeui.ttf",
        r"C:\Windows\Fonts\arialbd.ttf" if bold else r"C:\Windows\Fonts\arial.ttf",
    ]
    for p in candidates:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()

def make_glow_bg(w, h):
    # Smooth obsidian background with warm ember orange + cool indigo glow
    small_w, small_h = max(160, w // 4), max(88, h // 4)
    img = Image.new("RGB", (small_w, small_h), (10, 12, 18))
    px = img.load()
    for y in range(small_h):
        fy = y / max(1, small_h - 1)
        for x in range(small_w):
            fx = x / max(1, small_w - 1)
            r = 10 + (1.0 - fy) * 8
            g = 12 + (1.0 - fy) * 9
            b = 18 + (1.0 - fy) * 14

            dx1, dy1 = (fx - 0.22) * 1.6, (fy - 0.25) * 1.4
            g1 = math.exp(-(dx1 * dx1 + dy1 * dy1) * 3.8)
            r += g1 * 125
            g += g1 * 52
            b += g1 * 10

            dx2, dy2 = (fx - 0.85) * 1.5, (fy - 0.80) * 1.4
            g2 = math.exp(-(dx2 * dx2 + dy2 * dy2) * 3.8)
            r += g2 * 18
            g += g2 * 45
            b += g2 * 95

            px[x, y] = (min(255, int(r)), min(255, int(g)), min(255, int(b)))
    return img.resize((w, h), Image.Resampling.BICUBIC).convert("RGBA")

def build_icon0():
    # Render at 2x (640x352) then downsample to 320x176 for razor-sharp anti-aliasing
    W, H = 640, 352
    img = make_glow_bg(W, H)

    # Subtle glossy border frame
    overlay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(overlay)
    d.rounded_rectangle([18, 18, W - 18, H - 18], radius=34, fill=(14, 18, 28, 150), outline=(255, 148, 36, 220), width=5)

    # Soft orange glow behind badge
    glow = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.rounded_rectangle([54, 48, 250, 144], radius=24, fill=(255, 138, 30, 140))
    glow = glow.filter(ImageFilter.GaussianBlur(18))
    img = Image.alpha_composite(img, glow)
    img = Image.alpha_composite(img, overlay)

    d = ImageDraw.Draw(img)
    # Bright orange TEE pill
    d.rounded_rectangle([56, 52, 244, 140], radius=22, fill=(255, 138, 30, 255))
    f_tee = load_font(56, bold=True)
    bbox = d.textbbox((0, 0), "TEE", font=f_tee)
    tw, th = bbox[2] - bbox[0], bbox[3] - bbox[1]
    d.text((56 + (188 - tw) // 2 - bbox[0], 52 + (88 - th) // 2 - bbox[1] - 2), "TEE", font=f_tee, fill=(10, 12, 18, 255))

    # "4K / 1440p" big bold title
    f_big = load_font(62, bold=True)
    d.text((266, 62), "4K / 1440p", font=f_big, fill=(255, 245, 232, 255))

    # Subtitle
    f_sub = load_font(34, bold=True)
    d.text((58, 168), "HYBRID RAM PATCHER", font=f_sub, fill=(255, 193, 69, 255))

    # Bottom feature pills (alpha-composited cleanly over dark card)
    pill_layer = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    pd = ImageDraw.Draw(pill_layer)
    f_pill = load_font(20, bold=True)
    pills = [
        ("1440p 50Hz", (255, 138, 30, 48), (255, 178, 86, 255)),
        ("4K 24Hz",    (250, 204, 21, 48), (255, 224, 102, 255)),
        ("720p 120Hz", (52, 211, 153, 48), (96, 238, 185, 255)),
        ("93Hz",       (192, 132, 252, 48), (216, 180, 254, 255)),
    ]
    px = 52
    for text, bg, fg in pills:
        bb = pd.textbbox((0, 0), text, font=f_pill)
        pw = (bb[2] - bb[0]) + 26
        pd.rounded_rectangle([px, 238, px + pw, 286], radius=14, fill=bg, outline=fg, width=3)
        pd.text((px + 13 - bb[0], 238 + (48 - (bb[3] - bb[1])) // 2 - bb[1] - 1), text, font=f_pill, fill=fg)
        px += pw + 12
    img = Image.alpha_composite(img, pill_layer)

    final = img.resize((320, 176), Image.Resampling.LANCZOS).convert("RGBA")
    final.save(os.path.join(OUT_DIR, "ICON0.PNG"), "PNG", optimize=True)
    print("[+] Generated ICON0.PNG (320x176)")

def build_pic1():
    W, H = 1920, 1080
    img = make_glow_bg(W, H)
    d = ImageDraw.Draw(img)

    # Subtle dark vignette so XMB white icons remain super legible
    vig = Image.new("RGBA", (W, H), (8, 10, 16, 110))
    img = Image.alpha_composite(img, vig)
    d = ImageDraw.Draw(img)

    # Bottom-right watermark card
    d.rounded_rectangle([1260, 860, 1844, 1014], radius=24, fill=(16, 20, 30, 205), outline=(255, 138, 30, 170), width=3)
    f_t = load_font(38, bold=True)
    f_s = load_font(22, bold=False)
    d.text((1300, 886), "TEE 4K / 1440p / 120Hz Patcher", font=f_t, fill=(248, 250, 255, 255))
    d.text((1300, 944), "Evilnat 4.93  |  100% RAM-Only  |  4K24 · 1440p50 · 720p120 · 1080p93", font=f_s, fill=(255, 193, 69, 255))

    img.convert("RGB").save(os.path.join(OUT_DIR, "PIC1.PNG"), "PNG", optimize=True)
    print("[+] Generated PIC1.PNG (1920x1080)")

def build_param_sfo():
    # Exact Sony PSF 1.1 format matching xml-to-sfo / SfoBuilder.cs
    UTF8 = 0x0204
    INT32 = 0x0404

    def s_entry(key, val, maxlen):
        payload = val.encode("utf-8") + b"\x00"
        assert len(payload) <= maxlen, f"{key} exceeds maxlen {maxlen}"
        return (key, UTF8, payload, maxlen)

    def i_entry(key, val):
        return (key, INT32, struct.pack("<I", val), 4)

    entries = [
        s_entry("APP_VER",        "01.20", 8),
        i_entry("ATTRIBUTE",      0),
        i_entry("BOOTABLE",       1),
        s_entry("CATEGORY",       "HG", 4),
        s_entry("LICENSE",        "Homebrew RAM-only 1440p/4K Hybrid Patcher for PS3 CFW. No flash writes.", 512),
        i_entry("PARENTAL_LEVEL", 0),
        s_entry("PS3_SYSTEM_VER", "04.7500", 8),
        i_entry("RESOLUTION",     63),
        i_entry("SOUND_FORMAT",   279),
        s_entry("TITLE",          "TEE 4K/1440p/120Hz Patcher", 128),
        s_entry("TITLE_ID",       "TEEH00001", 16),
        s_entry("VERSION",        "01.00", 8),
    ]
    entries.sort(key=lambda e: e[0])

    header_size = 0x14
    index_size = 0x10 * len(entries)
    key_table = bytearray()
    key_offsets = []
    for k, _, _, _ in entries:
        key_offsets.append(len(key_table))
        key_table.extend(k.encode("ascii") + b"\x00")
    while len(key_table) % 4 != 0:
        key_table.append(0)

    key_table_start = header_size + index_size
    data_table_start = key_table_start + len(key_table)

    data_table = bytearray()
    data_offsets = []
    for _, _, payload, maxlen in entries:
        data_offsets.append(len(data_table))
        data_table.extend(payload)
        data_table.extend(b"\x00" * (maxlen - len(payload)))

    out = bytearray()
    out.extend(struct.pack("<IIIII", 0x46535000, 0x00000101, key_table_start, data_table_start, len(entries)))
    for i, (_, typ, payload, maxlen) in enumerate(entries):
        out.extend(struct.pack("<HHIII", key_offsets[i], typ, len(payload), maxlen, data_offsets[i]))
    out.extend(key_table)
    out.extend(data_table)

    sfo_path = os.path.join(OUT_DIR, "PARAM.SFO")
    with open(sfo_path, "wb") as f:
        f.write(out)
    print(f"[+] Generated PARAM.SFO ({len(out)} bytes)")

if __name__ == "__main__":
    build_icon0()
    build_pic1()
    build_param_sfo()
