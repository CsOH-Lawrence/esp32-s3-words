import json,re
from chemistry_content import species

def generate(out,content,elements):
    def quote(s):return json.dumps(s,ensure_ascii=False)
    rows=[];questions=[]
    def quiz(t,ask,options,why,z):
        assert len(set(options))==4 and 1<=z<=118
        questions.append('{%d,{%s,{%s},%s,%d}},'%(t,quote(ask),','.join(map(quote,options)),quote(why),z))
    for i,e in enumerate(elements[:36]):
        opts=[elements[(i+d)%36]['symbol'] for d in (0,1,9,17)]
        quiz(0,e['name']+'的元素符号是？',opts,f"原子序数 {i+1}，{e['name']}的符号为 {opts[0]}。",i+1)
    for f,s,z,n,why in [('NaCl','Na',11,1,'氯为 -1'),('MgO','Mg',12,2,'氧为 -2'),('Al2O3','Al',13,3,'三个氧合计 -6'),('CO2','C',6,4,'两个氧合计 -4'),('FeCl2','Fe',26,2,'两个氯合计 -2'),('FeCl3','Fe',26,3,'三个氯合计 -3'),('CuO','Cu',29,2,'氧为 -2'),('K2O','K',19,1,'氧为 -2，两个钾平分 +2'),('SO2','S',16,4,'两个氧合计 -4'),('CaCl2','Ca',20,2,'两个氯合计 -2')]:
        quiz(1,f+' 中 '+s+' 的化合价是？',['+'+str(k) for k in [n]+[j for j in range(1,5) if j!=n]],why+'，各元素化合价代数和为零。',z)
    for ion,z,group in [('Na+',11,'NaCl NaOH Na2CO3 NaNO3 Na2SO4 NaHCO3'),('Ca2+',20,'CaCl2 Ca(OH)2 CaCO3 CaSO4 Ca(HCO3)2'),('Ba2+',56,'BaSO4 BaCl2'),('Ag+',47,'AgCl AgNO3'),('K+',19,'KCl KOH KNO3'),('Mg2+',12,'MgCl2 Mg(OH)2 MgSO4'),('Cu2+',29,'CuSO4 CuCl2 Cu(OH)2 Cu(NO3)2'),('Fe2+',26,'FeCl2 FeSO4 Fe(OH)2'),('Fe3+',26,'FeCl3 Fe(OH)3'),('Al3+',13,'AlCl3 Al(OH)3 Al2(SO4)3'),('Zn2+',30,'ZnCl2 ZnSO4 Zn(OH)2')]:
        for f in group.split():
            c=content['compounds'][f]
            anion=next(a for a in ['Cl-','OH-','HCO3-','CO3 2-','SO4 2-','NO3-'] if a.split()[0].rstrip('-') in f)
            note=c['name']+'。'+c.get('note','')
            for r in content['reactions']:
                if f in species(r['equation']):
                    note+='\n'+r['equation']+'\n'+r['explain'];break
            label=c['solubility']
            rows.append('{'+','.join(map(quote,[ion,anion,f,label,note]))+','+str(z)+'},')
            quiz(2,f+' 常温水中按本表如何分类？',[label]+[k for k in ['易溶','微溶','难溶','可溶'] if k!=label],note,z)
    for r in content['reactions']:
        eq=r['equation'];z=r['elements'][0]
        m=re.match(r'([234])([A-Z].*)',eq)
        if m and len(eq)<55:
            quiz(4,'最简整数配平，? 填几？\n?'+m[2],[m[1]]+[v for v in '1234' if v!=m[1]],'按两侧各元素原子数相等配平。\n'+eq,z)
        cond=r['condition']
        if cond in ['点燃','通电','高温','加热'] and len(eq)<50:
            quiz(3,'本库中该反应的条件是？\n'+eq,[cond,'冷却结晶','过滤','静置分层'],r['explain'].rstrip('。')+'。条件为'+cond+'。',z)
    assert any(q.startswith('{3,') for q in questions)
    (out/'study_data.inc').write_text('inline const Salt table[]={\n'+'\n'.join(rows)+'\n};\nstruct Raw {const char *ask,*opt[4],*why;int z;}; struct Item {int topic; Raw quiz;};\ninline constexpr Item bank[]={\n'+'\n'.join(questions)+'\n};\n',encoding='utf-8')
    print(len(rows),'salts',len(questions),'questions')
