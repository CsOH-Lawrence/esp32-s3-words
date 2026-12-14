const fs=require('fs'),path=require('path'),{spawnSync}=require('child_process');
const root=path.resolve(__dirname,'../..');
const chars=fs.readFileSync(path.join(root,'data/science/extra-glyphs.txt'),'utf8');
const out=path.join(root,'examples/esp-idf/03_esp-brookesia/components/brookesia_app_science/font_science_extra_28.c');
const run=spawnSync(process.execPath,[path.join(root,'tools/fonttool/node_modules/lv_font_conv/lv_font_conv.js'),
 '--font',path.join(root,'.tools/science-font/NotoSansCJKsc-Regular.otf'),'--symbols',chars,'--size','28','--bpp','4','--format','lvgl','--lv-font-name','font_science_extra_28',
 '--lv-include','lvgl.h','--no-kerning','--no-compress','-o',out],{encoding:'utf8'});
process.stdout.write(run.stdout||'');process.stderr.write(run.stderr||'');process.exitCode=run.status;
