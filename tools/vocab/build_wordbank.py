#!/usr/bin/env python3
"""Build the embedded Gaokao word bank blob + LVGL font symbol list.

Inputs (tools/vocab/):
  gaokao3500.raw.txt   verbatim 3-line list: word / [ipa] / meaning
  gaokao_kyle.jsonl    GaoZhong book (sentences) used only for example sentences

Outputs:
  components/brookesia_app_words/data/wordbank.vwb      (packed, gzip -> .vwb.gz)
  tools/vocab/font_symbols.txt                          (charset for lv_font_conv)
  tools/vocab/wordbank_stats.json
"""
import gzip
import json
import os
import re
import struct
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
RAW = os.path.join(ROOT, 'tools', 'vocab', 'gaokao3500.raw.txt')
KYLE = os.path.join(ROOT, 'tools', 'vocab', 'gaokao_kyle.jsonl')
OUT_DIR = os.path.join(ROOT, 'examples', 'esp-idf', '03_esp-brookesia', 'components',
                       'brookesia_app_words', 'data')
OUT_BIN = os.path.join(OUT_DIR, 'wordbank.vwb')
SYMBOLS = os.path.join(ROOT, 'tools', 'vocab', 'font_symbols.txt')
STATS = os.path.join(ROOT, 'tools', 'vocab', 'wordbank_stats.json')

# Extra UI strings that are not part of the word data; added to the font subset
# so the whole interface can be rendered with one CJK font.
UI_STRINGS = """
背单词高考考纲词汇学习复习拼写听音中译英英译中选择设置词本首页返回退出继续下一步
今日任务新词待复习已掌握学习中正确率连续天进度开始快速全部详情例句助记发音播放中
网络已连接未连接信号强度密码加入正在连接失败成功下载词库地址恢复默认每日目标保存
关于版本内存容量剩余个数首字母词性难度提示答对答错了正确答案再试一次跳过不认识认识
没有更多记录清空确认取消删除小时分钟秒上周本月总用时今日学习量掌握度复习计划
没有网络请先设置无线局域网无法播放音频解码等待加载中请稍候联网获取智能助记正在生成
原始词库条目共条内置高考纲核心已下载词书切换当前词书来源内置文件网络
""".replace('\n', '')

def cjk(s):
    return [ch for ch in s if '\u4e00' <= ch <= '\u9fff']


def load_sentences():
    out = {}
    with open(KYLE, encoding='utf-8') as f:
        for line in f:
            try:
                o = json.loads(line)
            except Exception:
                continue
            hw = (o.get('headWord') or '').strip().lower()
            if not hw:
                continue
            content = o.get('content', {}).get('word', {}).get('content', {})
            sents = content.get('sentence', {}).get('sentences') or []
            best = None
            for s in sents:
                en = (s.get('sContent') or '').strip()
                cn = (s.get('sCn') or '').strip()
                if len(en) < 6 or not cn:
                    continue
                if len(en) > 120:
                    continue
                if best is None or len(en) < len(best[0]):
                    best = (en, cn)
            if best and hw not in out:
                out[hw] = best
    return out


def parse_raw():
    text = open(RAW, encoding='utf-8-sig').read().replace('\r\n', '\n')
    pat = re.compile(r'(?m)^([^\n\[\]]{1,80})[ \t]*\n(\[[^\]\n]{0,80}\])[ \t]*\n')
    marks = list(pat.finditer(text))
    recs = []
    for i, m in enumerate(marks):
        word = m.group(1).strip()
        ipa = m.group(2).strip()
        end = marks[i + 1].start() if i + 1 < len(marks) else len(text)
        meaning = re.sub(r'\s+', ' ', text[m.end():end]).strip()
        recs.append([word, ipa, meaning])
    return recs


def clean_word(raw):
    w = raw.replace('（', ' (').strip()
    # Drop trailing parenthetical annotations: "pay (paid, paid)" -> "pay"
    if ' (' in w:
        w = w.split(' (')[0]
    w = w.replace('--', '-').strip(' .=,;')
    return w


def clean_ipa(raw):
    s = raw.strip()
    if s.startswith('[') and s.endswith(']'):
        s = s[1:-1]
    s = s.replace('(US)', '').replace('(美)', '')
    s = re.sub(r'\s+', ' ', s).strip()
    return s


def clean_meaning(raw):
    s = re.sub(r'\s+', ' ', raw).strip()
    s = s.replace('  ', ' ')
    return s


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    recs = parse_raw()
    sents = load_sentences()

    seen = set()
    entries = []
    for word, ipa, meaning in recs:
        w = clean_word(word)
        if not w or not re.search(r'[A-Za-z]', w):
            continue
        if not meaning or len(cjk(meaning)) == 0:
            continue
        key = w.lower()
        if key in seen:
            continue
        seen.add(key)
        p = clean_ipa(ipa)
        d = clean_meaning(meaning)
        ex_en, ex_cn = sents.get(key, ('', ''))
        entries.append((w, p, d, ex_en, ex_cn))

    # Stable alphabetical order; the session shuffles with its own PRNG.
    entries.sort(key=lambda e: (e[0].lower(), e[0]))

    pool = bytearray()
    index = []
    for w, p, d, ex_en, ex_cn in entries:
        offs = []
        for s in (w, p, d, ex_en, ex_cn):
            offs.append(len(pool))
            pool += s.encode('utf-8') + b'\x00'
        index.append(offs)

    import zlib
    count = len(entries)
    index_bytes = b''.join(struct.pack('<5I', *o) for o in index)
    crc = zlib.crc32(bytes(pool)) & 0xFFFFFFFF
    blob = bytearray()
    blob += struct.pack('<4sHBBII', b'VWB2', count, 5, 2, len(pool), crc)
    blob += index_bytes
    blob += pool
    assert len(blob) == 16 + 20 * count + len(pool)

    open(OUT_BIN, 'wb').write(bytes(blob))
    with open(OUT_BIN + '.gz', 'wb') as raw_out:
        with gzip.GzipFile(filename='', mode='wb', fileobj=raw_out, compresslevel=9, mtime=0) as f:
            f.write(bytes(blob))

    # Font subset: every character that can appear on screen.
    chars = set()
    for w, p, d, ex_en, ex_cn in entries:
        chars |= set(w) | set(p) | set(d) | set(ex_en) | set(ex_cn)
    chars |= set(UI_STRINGS)
    chars |= set(' 0123456789.,:;!?()[]/-—·…\'"%%+&*=<>#@')
    chars |= set('ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz')
    chars = {c for c in chars if c.isprintable() and c != '\t'}
    ordered = ''.join(sorted(chars))
    open(SYMBOLS, 'w', encoding='utf-8').write(ordered)

    # Phonetic characters are rendered from Segoe UI because the CJK face has
    # no IPA glyphs; export them separately so the font build can merge faces.
    ipa_chars = set()
    for entry in entries:
        ipa_chars |= {c for c in entry[1] if ord(c) > 127 and not ('\u4e00' <= c <= '\u9fff')}
    open(os.path.join(os.path.dirname(SYMBOLS), 'ipa_symbols.txt'), 'w', encoding='utf-8').write(
        ''.join(sorted(ipa_chars)))

    # A second, much smaller subset for 24 px UI text (headings, buttons).
    ui = set(UI_STRINGS) | set(' 0123456789.,:;!?()[]/-+%')
    ui |= set('ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz')
    ui = {c for c in ui if c.isprintable()}
    open(os.path.join(os.path.dirname(SYMBOLS), 'ui_symbols.txt'), 'w', encoding='utf-8').write(''.join(sorted(ui)))

    stats = {
        'entries': count,
        'blob_bytes': len(blob),
        'gzip_bytes': os.path.getsize(OUT_BIN + '.gz'),
        'pool_bytes': len(pool),
        'with_sentence': sum(1 for e in entries if e[3]),
        'unique_chars': len(chars),
        'cjk_chars': len(cjk(ordered)),
        'max_meaning': max(len(e[2]) for e in entries),
        'avg_meaning': round(sum(len(e[2]) for e in entries) / count, 1),
    }
    json.dump(stats, open(STATS, 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
    print(json.dumps(stats, ensure_ascii=False, indent=2))
    print('sample:', entries[0], entries[len(entries) // 2])


if __name__ == '__main__':
    main()
