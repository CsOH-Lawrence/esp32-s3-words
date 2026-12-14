"""Assemble reviewed chemistry entries; all device text is authored, not copied."""
from pathlib import Path
import json
import re

SEPARATOR = '\x1e'
ROOT = Path(__file__).resolve().parents[2]


def load_content():
    sources, compounds, mappings, exceptions = {}, {}, {}, {}
    parts = [json.loads((ROOT / 'data/science' / name).read_text('utf-8')) for name in
             ('compounds_light.json', 'compounds_heavy.json', 'reactions_secondary.json')]
    for part in parts:
        for source in part.get('sources', []):
            assert source['id'] not in sources or sources[source['id']]['url'] == source['url'], source['id']
            sources[source['id']] = source
        for entry in part.get('compounds', []) + part.get('extra_compounds', []):
            assert all(entry.get(k) for k in ('formula', 'name', 'elements', 'solubility', 'source_ids')), entry
            if entry['formula'] in compounds:
                # Element-specific reference data takes precedence over reaction glossaries.
                existing = compounds[entry['formula']]
                existing['source_ids'] = list(dict.fromkeys(existing['source_ids'] + entry['source_ids']))
            else:
                compounds[entry['formula']] = entry
        for z, formulas in part.get('element_compounds', {}).items():
            mappings[z] = list(dict.fromkeys(mappings.get(z, []) + formulas))
        exceptions.update(part.get('exceptions', {}))
    reactions = parts[2]['reactions']
    for entry in list(compounds.values()) + reactions:
        assert all(key in sources for key in entry['source_ids']), entry
    for z, formulas in mappings.items():
        assert len(formulas) == len(set(formulas)), z
        for formula in formulas:
            assert formula in compounds and int(z) in compounds[formula]['elements'], (z, formula)
    stable = set(range(1, 83)) - {43, 61}
    for z in stable:
        assert len(mappings.get(str(z), [])) >= 2 or str(z) in exceptions, z
    # Every compound appearing in an equation has an explicit water annotation.
    for reaction in reactions:
        assert reaction['level'] in ('初中', '高中') and reaction['topic']
        for formula in species(reaction['equation']):
            if len(set(re.findall(r'[A-Z][a-z]?', formula))) > 1:
                assert formula in compounds, ('Missing reaction compound', formula, reaction['equation'])
    return dict(sources=list(sources.values()), compounds=compounds,
                element_compounds=mappings, exceptions=exceptions, reactions=reactions)


def species(equation):
    return list(dict.fromkeys(re.sub(r'^\d+', '', term.strip())
                             for term in re.split(r'\+|<=>|->', equation)))


def compound_text(content, z):
    header = '约20–25摄氏度水中定性分类；随温度和形态变化。水解、遇水反应不等于普通溶解。'
    entries = []
    if str(z) in content['exceptions']:
        entries.append('收录说明\n' + content['exceptions'][str(z)])
    for formula in content['element_compounds'].get(str(z), []):
        entry = content['compounds'][formula]
        entries.append(f"{formula}  {entry['name']}\n水中：{entry['solubility']}。\n{entry.get('note', '')}")
    if not entries:
        entries = ['该元素没有稳定同位素，不属于本次“非放射性元素至少两种化合物”的扩充范围。']
    return SEPARATOR.join([header] + entries)


def reaction_text(content, z):
    header = '按初中、高中分类；<=> 表示可逆。沉淀和气体现象见说明。'
    entries = []
    for reaction in content['reactions']:
        if z not in reaction['elements']:
            continue
        annotations = [formula + '：' + content['compounds'][formula]['solubility']
                       for formula in species(reaction['equation']) if formula in content['compounds']]
        entries.append(f"【{reaction['level']}·{reaction['topic']}】\n{reaction['equation']}\n"
                       f"条件：{reaction['condition']}。\n{reaction['explain']}\n"
                       '水中性质：' + '；'.join(annotations) + '。')
    if not entries:
        entries = ['该元素没有收录常规中学代表反应。代表化合物中的少见物质属于拓展资料。']
    return SEPARATOR.join([header] + entries)


def write_sources(content):
    lines = ['# 中学化学扩展资料来源', '',
             '水中性质为定性标签，通常按常温。不同晶型、水合状态、温度和浓度可能改变结果。', '',
             '## 来源索引', '']
    for source in content['sources']:
        lines += [f"- **{source['id']}**：[ {source['title']} ]({source['url']})。{source.get('scope', '')}"]
    lines += ['', '## 化合物逐项来源', '', '| 化学式 | 名称 | 水中性质 | 来源编号 |', '| --- | --- | --- | --- |']
    for formula, entry in content['compounds'].items():
        lines.append(f"| {formula} | {entry['name']} | {entry['solubility']} | {', '.join(entry['source_ids'])} |")
    lines += ['', '## 反应逐项来源', '']
    lines += [f"- {r['equation']}（{r['level']}，{r['topic']}）：{', '.join(r['source_ids'])}" for r in content['reactions']]
    (ROOT / 'data/science/chemistry-sources.md').write_text('\n'.join(lines) + '\n', 'utf-8')
