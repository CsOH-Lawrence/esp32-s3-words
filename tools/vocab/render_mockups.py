"""Render design mockups of the Words UI at the exact 480x480 layout used by
words_app.cpp. These are previews, not device screenshots."""
import json
import os
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "deliverables"
OUT.mkdir(exist_ok=True)

W = H = 480
CBg, CCard, CInk, CMuted = (242, 244, 248), (255, 255, 255), (17, 24, 39), (107, 114, 128)
CPrimary, COk, COkBg, CBad, CBadBg = (37, 99, 235), (21, 128, 61), (220, 252, 231), (185, 28, 28), (254, 226, 226)
CLine, CChip = (229, 231, 235), (232, 238, 252)

F_CJK = "C:/Windows/Fonts/Deng.ttf"
F_EN = "C:/Windows/Fonts/arialbd.ttf"
F_ENS = "C:/Windows/Fonts/arial.ttf"

_fonts = {}


def font(path, size):
    key = (path, size)
    if key not in _fonts:
        _fonts[key] = ImageFont.truetype(path, size)
    return _fonts[key]


def canvas():
    img = Image.new("RGB", (W, H), CBg)
    return img, ImageDraw.Draw(img)


def card(d, xywh, color=CCard, radius=16):
    d.rounded_rectangle(xywh, radius=radius, fill=color)


def text(d, x, y, s, f, color=CInk, width=None, align="left"):
    if width is None:
        d.text((x, y), s, font=f, fill=color)
        return y + f.size
    words, lines, cur = s.split("\n"), [], ""
    for word in words:
        for ch in word:
            probe = cur + ch
            if d.textlength(probe, font=f) > width and cur:
                lines.append(cur)
                cur = ch
            else:
                cur = probe
        lines.append(cur)
        cur = ""
    y2 = y
    for line in lines:
        if align == "center":
            d.text((x + (width - d.textlength(line, font=f)) / 2, y2), line, font=f, fill=color)
        else:
            d.text((x, y2), line, font=f, fill=color)
        y2 += int(f.size * 1.45)
    return y2


def button(d, xywh, label, bg, fg, f=None, radius=12, border=None):
    x, y, w, h = xywh
    d.rounded_rectangle((x, y, x + w, y + h), radius=radius, fill=bg,
                        outline=border, width=1 if border else 0)
    f = f or font(F_CJK, 18)
    tw = d.textlength(label, font=f)
    d.text((x + (w - tw) / 2, y + (h - f.size) / 2 - 2), label, font=f, fill=fg)


def load_words():
    data = json.loads((ROOT / "tools/vocab/gk3500_v2.json").read_text(encoding="utf-8"))
    want = {"abandon", "ability", "abstract", "accompany", "accurate", "achieve"}
    out = {}
    for row in data:
        key = row["w"].split(" (")[0].split("（")[0].strip().lower()
        if key in want:
            out.setdefault(key, row)
    return out


def sentences():
    result = {}
    path = ROOT / "tools/vocab/gaokao_kyle.jsonl"
    if not path.exists():
        return result
    for line in path.read_text(encoding="utf-8").splitlines():
        try:
            o = json.loads(line)
        except Exception:
            continue
        hw = (o.get("headWord") or "").strip().lower()
        s = o.get("content", {}).get("word", {}).get("content", {}).get("sentence", {}).get("sentences") or []
        if hw and s and hw not in result:
            result[hw] = (s[0].get("sContent", ""), s[0].get("sCn", ""))
    return result


def screen_home(words):
    img, d = canvas()
    d.text((20, 12), "高考 3500", font=font(F_CJK, 24), fill=CInk)
    d.text((300, 16), "共 3851 词", font=font(F_CJK, 18), fill=CMuted)
    card(d, (16, 52, 464, 212))
    d.text((32, 64), "今日任务", font=font(F_CJK, 18), fill=CMuted)
    d.text((32, 94), "新词", font=font(F_CJK, 18), fill=CMuted)
    d.text((32, 114), "20", font=font(F_EN, 34), fill=CInk)
    d.text((166, 94), "待复习", font=font(F_CJK, 18), fill=CMuted)
    d.text((166, 114), "35", font=font(F_EN, 34), fill=CPrimary)
    d.text((316, 94), "12/55", font=font(F_CJK, 18), fill=CMuted)
    d.rounded_rectangle((32, 170, 448, 178), radius=4, fill=CLine)
    d.rounded_rectangle((32, 170, 32 + 416 * 12 / 55, 178), radius=4, fill=CPrimary)
    button(d, (16, 228, 448, 60), "开始学习", CPrimary, (255, 255, 255), font(F_CJK, 24))
    button(d, (16, 296, 448, 36), "只复习不学新词", CCard, CInk, radius=10)
    for i, (value, label, color) in enumerate([("128", "已掌握", COk), ("420", "学习中", CPrimary), ("3", "连续天数", (180, 83, 9))]):
        x = 16 + i * 154
        card(d, (x, 344, x + 140, 404), radius=14)
        tw = d.textlength(value, font=font(F_EN, 24))
        d.text((x + (140 - tw) / 2, 350), value, font=font(F_EN, 24), fill=color)
        lw = d.textlength(label, font=font(F_CJK, 18))
        d.text((x + (140 - lw) / 2, 378), label, font=font(F_CJK, 18), fill=CMuted)
    button(d, (16, 424, 140, 44), "学习", CPrimary, (255, 255, 255), font(F_CJK, 24))
    button(d, (170, 424, 140, 44), "词本", CCard, CInk, font(F_CJK, 24))
    button(d, (324, 424, 140, 44), "设置", CCard, CInk, font(F_CJK, 24))
    return img


def screen_question(words):
    img, d = canvas()
    d.text((16, 14), "英译中", font=font(F_CJK, 18), fill=CPrimary)
    d.rounded_rectangle((96, 24, 376, 32), radius=4, fill=CLine)
    d.rounded_rectangle((96, 24, 96 + 280 * 5 / 20, 32), radius=4, fill=CPrimary)
    d.text((386, 14), "5/20", font=font(F_CJK, 18), fill=CMuted)
    d.text((446, 10), "✕", font=font(F_ENS, 18), fill=CInk)
    card(d, (16, 50, 464, 250))
    word = "abandon"
    tw = d.textlength(word, font=font(F_EN, 34))
    d.text(((W - tw) / 2, 108), word, font=font(F_EN, 34), fill=CInk)
    sub = "选择正确的中文释义"
    sw = d.textlength(sub, font=font(F_CJK, 18))
    d.text(((W - sw) / 2, 190), sub, font=font(F_CJK, 18), fill=CMuted)
    opts = ["v. 放弃，遗弃", "n. 能力；才能", "a. 能干的", "v. 吸收"]
    for i, opt in enumerate(opts):
        x = 16 + (i % 2) * 232
        y = 256 + (i // 2) * 94
        button(d, (x, y, 216, 86), opt, CCard, CInk, radius=12, border=CLine)
    return img


def screen_answer(words, sents):
    img, d = canvas()
    d.text((16, 14), "英译中", font=font(F_CJK, 18), fill=CPrimary)
    d.rounded_rectangle((96, 24, 376, 32), radius=4, fill=CLine)
    d.rounded_rectangle((96, 24, 96 + 280 * 6 / 20, 32), radius=4, fill=CPrimary)
    d.text((386, 14), "6/20", font=font(F_CJK, 18), fill=CMuted)
    card(d, (16, 50, 464, 386))
    d.text((32, 62), "回答正确", font=font(F_CJK, 18), fill=COk)
    d.text((32, 86), "abandon", font=font(F_EN, 30), fill=CInk)
    d.text((32, 124), "/ə\u02c8bændən/", font=font("C:/Windows/Fonts/segoeui.ttf", 18), fill=CMuted)
    y = text(d, 32, 152, "v. 放弃，舍弃，遗弃", font(F_CJK, 18), CInk, width=416)
    ex, cn = sents.get("abandon", ("He abandoned the plan.", "他放弃了这个计划。"))
    y = text(d, 32, y + 6, ex, font(F_CJK, 18), CMuted, width=416)
    text(d, 32, y + 2, cn, font(F_CJK, 18), CMuted, width=416)
    button(d, (16, 392, 140, 56), "发音", CCard, CInk, font(F_CJK, 24))
    button(d, (170, 392, 140, 56), "AI 助记", CChip, CPrimary, font(F_CJK, 24))
    button(d, (324, 392, 140, 56), "继续", CPrimary, (255, 255, 255), font(F_CJK, 24))
    return img


def screen_spell(words):
    img, d = canvas()
    d.text((16, 14), "拼写", font=font(F_CJK, 18), fill=CPrimary)
    d.rounded_rectangle((96, 24, 376, 32), radius=4, fill=CLine)
    d.rounded_rectangle((96, 24, 96 + 280 * 12 / 20, 32), radius=4, fill=CPrimary)
    d.text((386, 14), "12/20", font=font(F_CJK, 18), fill=CMuted)
    card(d, (16, 50, 464, 190))
    text(d, 32, 62, "n. 能力；才能", font(F_CJK, 18), CInk, width=416)
    text(d, 32, 104, "根据释义拼写单词", font(F_CJK, 18), CMuted, width=416)
    button(d, (144, 146, 192, 32), "提示首字母", CChip, CPrimary, radius=10)
    card(d, (16, 196, 464, 470))
    d.rounded_rectangle((32, 204, 448, 250), radius=10, fill=(250, 251, 253), outline=CPrimary, width=2)
    d.text((44, 212), "abil", font=font(F_ENS, 22), fill=CInk)
    button(d, (32, 254, 416, 42), "提交", CPrimary, (255, 255, 255), font(F_CJK, 24))
    rows = ["qwertyuiop", "asdfghjkl", "zxcvbnm"]
    ky = 300
    for r, keys in enumerate(rows):
        kw = 40
        total = len(keys) * (kw + 2)
        x = (W - total) / 2 + (r * 12)
        for k in keys:
            d.rounded_rectangle((x, ky, x + kw, ky + 40), radius=6, fill=(255, 255, 255), outline=CLine)
            tw = d.textlength(k, font=font(F_ENS, 16))
            d.text((x + (kw - tw) / 2, ky + 10), k, font=font(F_ENS, 16), fill=CInk)
            x += kw + 2
        ky += 44
    return img


def screen_settings(words):
    img, d = canvas()
    d.text((20, 12), "设置", font=font(F_CJK, 24), fill=CInk)
    button(d, (384, 8, 80, 36), "完成", CPrimary, (255, 255, 255), font(F_CJK, 24))
    y = 52
    rows = [
        ("无线网络", "已连接 Home-5G (-52 dBm)", "扫描"),
        ("当前词库", "高考 3500 · 3851 词", "下载"),
        ("下载地址", "cdn.jsdelivr.net/gh/pluto0x0/…", "修改"),
        ("每日新词", "20", "+"),
        ("发音音量", "70", "+"),
        ("AI 助记", "开", "-"),
        ("学习进度", "已掌握 128 · 学习中 420", "重置"),
    ]
    for title, value, action in rows:
        card(d, (16, y, 464, y + 66), radius=14)
        d.text((32, y + 10), title, font=font(F_CJK, 18), fill=CInk)
        d.text((32, y + 36), value, font=font(F_CJK, 18), fill=CMuted)
        button(d, (352, y + 14, 96, 38), action, CChip if action != "重置" else CBadBg,
               CPrimary if action != "重置" else CBad)
        y += 74
    return img


def main():
    words = load_words()
    sents = sentences()
    screens = {
        "words-01-home.png": screen_home(words),
        "words-02-question.png": screen_question(words),
        "words-03-answer.png": screen_answer(words, sents),
        "words-04-spell.png": screen_spell(words),
        "words-05-settings.png": screen_settings(words),
    }
    for name, img in screens.items():
        img.save(OUT / name)
    # contact sheet
    sheet = Image.new("RGB", (W * 3 + 40, H * 2 + 30), (229, 231, 235))
    order = ["words-01-home.png", "words-02-question.png", "words-03-answer.png",
             "words-04-spell.png", "words-05-settings.png"]
    for i, name in enumerate(order):
        img = screens[name]
        x = 10 + (i % 3) * (W + 10)
        yy = 10 + (i // 3) * (H + 10)
        sheet.paste(img, (x, yy))
    sheet.save(OUT / "words-screens.png")
    print("saved:", ", ".join(screens), "and words-screens.png")


if __name__ == "__main__":
    main()
