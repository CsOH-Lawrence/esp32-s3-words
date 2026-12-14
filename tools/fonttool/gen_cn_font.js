// Generate the CJK font subset used by the vocabulary app.
// Requires: npm install lv_font_conv (see tools/fonttool/package.json)
const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');

const root = path.resolve(__dirname, '..', '..');
const symbolsFile = path.join(root, 'tools', 'vocab', 'font_symbols.txt');
const outDir = path.join(root, 'examples', 'esp-idf', '03_esp-brookesia',
  'components', 'brookesia_app_words', 'fonts');
const fontPath = process.env.CN_FONT || 'C:/Windows/Fonts/Deng.ttf';
const ipaFontPath = process.env.IPA_FONT || 'C:/Windows/Fonts/segoeui.ttf';
const requested = new Set(process.argv.slice(2).map(Number));
if ([...requested].some(size => ![24, 28, 32].includes(size))) {
  throw new Error('Supported font sizes: 24 28 32');
}
const wanted = size => !requested.size || requested.has(size);

const symbols = [...new Set([
  ...Array.from(fs.readFileSync(symbolsFile, 'utf8')),
  ...Array.from({ length: 95 }, (_, i) => String.fromCharCode(i + 32)),
  ...Array.from('弧'), // math editor: radians
])].filter(c => c.codePointAt(0) > 31);
fs.mkdirSync(outDir, { recursive: true });

function build(size, chars, name, extra) {
  const args = [
    cli,
    '--font', fontPath,
    '--size', String(size),
    '--bpp', '4',
    '--format', 'lvgl',
    '--lv-font-name', name,
    '--lv-include', 'lvgl.h',
    '--no-kerning',
    // Uncompressed: lv_font_conv 1.5.3's RLE stream does not decode correctly
    // under LVGL 9.4 (every glyph came out as a block of bars), and the size
    // difference is ~100 KB on a 6 MB partition.
    '--no-compress',
    '--symbols', chars.join(''),
  ];
  if (extra && extra.chars.length) {
    // Merge the IPA glyphs from a second face; the CJK font has none.
    args.push('--font', extra.path, '--symbols', extra.chars.join(''));
  }
  args.push('-o', path.join(outDir, name + '.c'));
  const r = spawnSync(process.execPath, args, { encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
  if (r.stdout) process.stdout.write(r.stdout);
  if (r.stderr) process.stderr.write(r.stderr);
  if (r.status !== 0) process.exit(r.status || 1);

  const outFile = path.join(outDir, name + '.c');
  const text = fs.readFileSync(outFile, 'utf8');
  if (!text.includes('.bitmap_format = 0,')) {
    throw new Error('expected an uncompressed font in ' + outFile);
  }

  console.log(name, 'glyphs:', chars.length, 'bytes:', fs.statSync(outFile).size);
}

const cli = path.join(__dirname, 'node_modules', 'lv_font_conv', 'lv_font_conv.js');
const ipaFile = path.join(root, 'tools', 'vocab', 'ipa_symbols.txt');
const ipaChars = fs.existsSync(ipaFile)
  ? Array.from(fs.readFileSync(ipaFile, 'utf8')).filter(c => c.codePointAt(0) > 31)
  : [];
const ipaSet = new Set(ipaChars);
const textChars = symbols.filter(c => !ipaSet.has(c));
// Full vocabulary/IPA coverage at both reading sizes. The 24 px UI subset below
// must not be used for arbitrary definitions, phonetics, or example sentences.
for (const size of [28, 32]) {
  if (wanted(size)) build(size, textChars, `font_cn_${size}`, { path: ipaFontPath, chars: ipaChars });
}

const uiFile = path.join(root, 'tools', 'vocab', 'ui_symbols.txt');
if (wanted(24) && fs.existsSync(uiFile)) {
  // Include changing status captions and punctuation, not just the original menu.
  const captions = '完成第天新词待复习已掌握学习中连续天数回答正确再接再厉·词' +
    '已就绪（可保存下载词库）未分区，下载仅存内存' +
    '词库来源：公开高考3500词表，例句来自开源词书';
  const ui = [...new Set(Array.from(fs.readFileSync(uiFile, 'utf8') + captions))]
    .filter(c => c.codePointAt(0) > 31);
  build(24, ui, 'font_cn_24');
}
