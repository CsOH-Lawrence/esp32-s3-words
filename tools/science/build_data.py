"""Build a small, indexed, individually compressed offline science library."""
from pathlib import Path
import json, re, struct, zlib, html

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'examples/esp-idf/03_esp-brookesia/components/brookesia_app_science'
OUT.mkdir(parents=True,exist_ok=True)
(OUT/'data').mkdir(exist_ok=True)
formulas=[]
def f(category,title,formula,variables,notes,example):
    formulas.append(dict(category=category,title=title,formula=formula,variables=variables,notes=notes,example=example))

f('运动与物质','速度','v = s / t','v：速度，单位 m/s。\ns：路程，单位 m。\nt：时间，单位 s。','匀速直线运动可直接使用；平均速度用总路程除以总时间，不能直接平均各段速度。','走过 120 m，用时 60 s，平均速度为 2 m/s。')
f('运动与物质','速度单位换算','1 m/s = 3.6 km/h','m：米；s：秒。\nkm：千米；h：小时。','1 km = 1000 m；1 h = 3600 s。','72 km/h = 20 m/s。')
f('运动与物质','密度','rho = m / V','rho：密度，单位 kg/m^3。\nm：质量，单位 kg。\nV：体积，单位 m^3。','同种物质的密度与温度、状态有关。水的密度在初中计算中常取 1000 kg/m^3。','质量 0.2 kg，体积 0.0001 m^3，密度为 2000 kg/m^3。')
f('运动与物质','密度单位换算','1 g/cm^3 = 1000 kg/m^3','g：克；cm：厘米。\nkg：千克；m：米。','1 cm^3 = 0.000001 m^3；1 g = 0.001 kg。','铁的密度约 7.9 g/cm^3，即 7900 kg/m^3。')
f('力与压强','重力','G = m g','G：重力，单位 N。\nm：质量，单位 kg。\ng：重力与质量之比，近地面约 9.8 N/kg。','初中题目常取 g = 10 N/kg，以题目给定值为准。g 随地点略有变化。','质量 5 kg，取 g = 10 N/kg，则重力为 50 N。')
f('力与压强','二力平衡','F1 = F2','F1、F2：作用在同一物体上的两个力的大小，单位 N。','平衡还必须满足方向相反、作用在同一直线上。物体处于静止或匀速直线运动状态。','物体在水平地面静止且只受重力与支持力，则支持力等于重力。')
f('力与压强','压强','p = F / S','p：压强，单位 Pa。\nF：垂直压在表面上的压力，单位 N。\nS：受力面积，单位 m^2。','1 Pa = 1 N/m^2。压力不一定等于重力；面积必须是实际受力面积。','200 N 压在 0.02 m^2 上，压强为 10000 Pa。')
f('力与压强','液体压强','p = rho g h','p：液体产生的压强，单位 Pa。\nrho：液体密度，单位 kg/m^3。\ng：常取 9.8 或 10 N/kg。\nh：距液面竖直深度，单位 m。','用于静止、密度近似不变的液体；这里不包含液面上方的大气压。','水深 0.5 m，取 g = 10 N/kg，液体压强为 5000 Pa。')
f('力与压强','大气压常用值','p0 = 1.01325 * 10^5 Pa','p0：标准大气压；Pa：帕斯卡。','这是标准值。实际大气压随海拔、天气变化；初中常近似取 1.01 * 10^5 Pa。','标准大气压下，纯水的沸点约为 100 摄氏度。')
f('浮力与机械','阿基米德原理','F浮 = rho液 g V排','F浮：浮力，单位 N。\nrho液：液体密度，单位 kg/m^3。\ng：重力与质量之比。\nV排：排开液体的体积，单位 m^3。','V排是浸入液体部分的体积，不一定等于物体总体积；也可用于气体。','排开水 0.002 m^3，取 g = 10 N/kg，浮力为 20 N。')
f('浮力与机械','称重法求浮力','F浮 = G - F示','G：物体在空气中测得的重力，单位 N。\nF示：浸入液体后测力计示数，单位 N。','物体静止，不接触容器底或侧壁；通常忽略空气浮力。','空气中读数 5 N，浸水后读数 3 N，浮力为 2 N。')
f('浮力与机械','漂浮与悬浮','F浮 = G','F浮：浮力；G：重力，单位均为 N。','物体静止且只受浮力和重力时成立。漂浮时部分露出液面；悬浮时完全浸没。','重 8 N 的木块漂浮在水上，所受浮力为 8 N。')
f('浮力与机械','杠杆平衡','F1 L1 = F2 L2','F1：动力；F2：阻力，单位 N。\nL1：动力臂；L2：阻力臂，单位 m。','力臂是支点到力的作用线的垂直距离，不一定等于杠杆长度。','阻力 60 N，阻力臂 0.2 m，动力臂 0.6 m，则动力为 20 N。')
f('浮力与机械','理想滑轮组','F = G / n;  s = n h','F：绳端拉力，单位 N。\nG：物体重力，单位 N。\nn：承担动滑轮及重物的绳子段数。\ns：绳端移动距离；h：物体上升高度，单位 m。','忽略动滑轮重力与摩擦。若计动滑轮重力，应将分子换成物体与动滑轮的总重力。','n = 3，G = 90 N，则 F = 30 N；物体升高 1 m，绳端移动 3 m。')
f('功与能','机械功','W = F s','W：功，单位 J。\nF：力，单位 N。\ns：沿该力方向移动的距离，单位 m。','本式用于力与位移同方向且力恒定。力垂直于位移时不做功。','水平拉力 20 N，使物体沿力的方向移动 3 m，做功 60 J。')
f('功与能','功率','P = W / t','P：功率，单位 W（瓦）。\nW：功，单位 J。\nt：时间，单位 s。','公式中的 W 是功的符号，单位中的 W 是瓦，注意区分。功率表示做功快慢。','10 s 做功 200 J，功率为 20 W。')
f('功与能','匀速运动功率','P = F v','P：功率，单位 W。\nF：牵引力，单位 N。\nv：沿牵引力方向的速度，单位 m/s。','力和速度同方向；初中常用于匀速直线运动。','牵引力 500 N，速度 4 m/s，功率为 2000 W。')
f('功与能','机械效率','eta = W有用 / W总 * 100%','eta：机械效率，没有单位。\nW有用：有用功；W总：总功，单位 J。','总功等于有用功加额外功。实际机械效率小于 100%。','有用功 80 J，总功 100 J，机械效率为 80%。')
f('热学','吸热与放热','Q = c m |t2 - t1|','Q：吸收或放出的热量大小，单位 J。\nc：比热容，单位 J/(kg*摄氏度)。\nm：质量，单位 kg。\nt1、t2：初温和末温，单位摄氏度。','适用于没有发生物态变化的升温或降温。水的比热容常取 4200 J/(kg*摄氏度)。','1 kg 水升温 10 摄氏度，吸热 42000 J。')
f('热学','燃料放热','Q放 = m q','Q放：完全燃烧放出的热量，单位 J。\nm：燃料质量，单位 kg。\nq：热值，单位 J/kg。','燃料须完全燃烧。气体热值若用 J/m^3 表示，则用 Q放 = V q。热值需查表或按题目给定。','0.1 kg 燃料的热值为 3 * 10^7 J/kg，完全燃烧放热 3 * 10^6 J。')
f('热学','热效率','eta = Q吸 / Q放 * 100%','eta：热效率，没有单位。\nQ吸：有效吸收的热量。\nQ放：燃料放出的热量，单位均为 J。','有一部分能量会传给环境，不能全部被目标物体吸收。','燃料放热 10000 J，水吸热 6000 J，效率为 60%。')
f('电学','电流','I = Q / t','I：电流，单位 A。\nQ：通过导体横截面的电荷量，单位 C。\nt：时间，单位 s。','这里 Q 表示电荷量，不是热量；电荷量的单位 C 叫库仑。','10 s 通过 20 C 电荷，电流为 2 A。')
f('电学','欧姆定律','I = U / R','I：电流，单位 A。\nU：导体两端电压，单位 V。\nR：电阻，单位 ohm（欧姆）。','用于欧姆导体，温度等条件保持不变。电阻由材料、长度、横截面积、温度等决定。','电压 6 V，电阻 3 ohm，电流为 2 A。')
f('电学','串联电路','I = I1 = I2\nU = U1 + U2\nR = R1 + R2','I：总电流；I1、I2：各处电流，单位 A。\nU、U1、U2：电压，单位 V。\nR、R1、R2：电阻，单位 ohm。','电流只有一条路径；串联电阻越多，总电阻越大。','2 ohm 与 4 ohm 串联，总电阻为 6 ohm。')
f('电学','并联电路','U = U1 = U2\nI = I1 + I2\n1/R = 1/R1 + 1/R2','U：各支路公共电压，单位 V。\nI：总电流；I1、I2：支路电流，单位 A。\nR：等效电阻；R1、R2：支路电阻，单位 ohm。','两支路时，R = R1*R2/(R1+R2)。并联总电阻小于任何一个支路电阻。','3 ohm 与 6 ohm 并联，总电阻为 2 ohm。')
f('电学','电功','W = U I t','W：电功或消耗的电能，单位 J。\nU：电压，单位 V。\nI：电流，单位 A。\nt：时间，单位 s。','用于电压、电流恒定的情况。电能可以转化为热能、机械能、光能等。','电压 12 V，电流 2 A，工作 10 s，消耗电能 240 J。')
f('电学','电功率','P = U I','P：电功率，单位 W。\nU：电压，单位 V。\nI：电流，单位 A。','额定功率是在额定电压下的功率；实际功率要用实际电压、电流计算。','6 V 电压下通过 0.5 A 电流，功率为 3 W。')
f('电学','纯电阻功率','P = I^2 R = U^2 / R','P：功率，单位 W。\nI：电流，单位 A。\nR：电阻，单位 ohm。\nU：电压，单位 V。','由欧姆定律推导，用于纯电阻电路。不能直接把电动机全部输入功率当成 I^2 R。','10 ohm 电阻接在 10 V 电源上，功率为 10 W。')
f('电学','焦耳定律','Q热 = I^2 R t','Q热：电流产生的热量，单位 J。\nI：电流，单位 A。\nR：电阻，单位 ohm。\nt：通电时间，单位 s。','电动机等非纯电阻用电器也有电阻发热，但产生的热量不等于全部消耗的电能。','2 A 电流流过 3 ohm 电阻 5 s，产生热量 60 J。')
f('电学','电能单位','1 kWh = 3.6 * 10^6 J','kWh：千瓦时，俗称一度电。\nJ：焦耳。','电能 = 功率 * 时间；功率用 kW，时间用 h，所得电能单位为 kWh。','功率 0.5 kW 的电器工作 2 h，耗电 1 kWh。')
f('电学','电能表读数','W电 = N / K','W电：消耗电能，单位 kWh。\nN：转盘转数或指示灯闪烁次数。\nK：电能表常数，单位 r/kWh 或 imp/kWh。','K 以电能表标注为准。计算功率时要统一时间单位。','K = 1600 imp/kWh，闪烁 160 次，消耗电能 0.1 kWh。')
f('光与声','光速常量','c = 299792458 m/s','c：真空中的光速。\nm/s：米每秒。','这是定义值；初中常近似取 3 * 10^8 m/s。光在水、玻璃中的速度较小。','光在真空传播 1 s，路程约 3 * 10^8 m。')
f('光与声','回声测距','s = v t / 2','s：人到反射面的距离，单位 m。\nv：声速，单位 m/s。\nt：发声到听到回声的时间，单位 s。','声音往返一次，路程为距离的两倍。15 摄氏度空气中的声速约 340 m/s；声速随介质、温度变化。','回声延迟 2 s，取声速 340 m/s，距离为 340 m。')
f('光与声','光的反射','反射角 = 入射角','两角均相对于法线测量，常用单位为度。\n法线：过入射点并垂直于反射面的直线。','入射光线、反射光线、法线在同一平面内；入射和反射光线分居法线两侧。','入射光线与镜面成 30 度，则入射角、反射角均为 60 度。')
f('光与声','平面镜成像','像距 = 物距','物距：物体到镜面的垂直距离。\n像距：像到镜面的垂直距离。','像与物等大，关于镜面对称，所成的是虚像。','人距镜面 1 m，像距镜面 1 m，人与像相距 2 m。')
f('光与声','凸透镜成像规律','u > 2f：倒立缩小实像\nu = 2f：倒立等大实像\nf < u < 2f：倒立放大实像\nu < f：正立放大虚像','u：物距；f：焦距，单位可统一用 cm。','物体在焦点时不能在光屏上得到清晰的像。实像可用光屏承接；虚像不能。','照相机通常利用倒立缩小的实像；放大镜利用正立放大的虚像。')

from chemistry_content import load_content, compound_text, reaction_text, write_sources
chemistry=load_content()
reactions=chemistry["reactions"]
write_sources(chemistry)

names='氢 氦 锂 铍 硼 碳 氮 氧 氟 氖 钠 镁 铝 硅 磷 硫 氯 氩 钾 钙 钪 钛 钒 铬 锰 铁 钴 镍 铜 锌 镓 锗 砷 硒 溴 氪 铷 锶 钇 锆 铌 钼 锝 钌 铑 钯 银 镉 铟 锡 锑 碲 碘 氙 铯 钡 镧 铈 镨 钕 钷 钐 铕 钆 铽 镝 钬 铒 铥 镱 镥 铪 钽 钨 铼 锇 铱 铂 金 汞 铊 铅 铋 钋 砹 氡 钫 镭 锕 钍 镤 铀 镎 钚 镅 锔 锫 锎 锿 镄 钔 锘 铹 鈩 𨧀 𨭎 𨨏 𨭆 䥑 鐽 錀 鎶 鿭 鈇 镆 鉝 鿬 鿫'.split()
names[103:]='𬬻 𬭊 𬭳 𬭛 𬭶 鿏 𫟼 𬬭 鿔 鿭 𫓧 镆 𫟷 鿬 鿫'.split()
data=json.loads((ROOT/'data/science/pubchem-elements.json').read_text('utf-8'))['Table']
rows=[dict(zip(data['Columns']['Column'],r['Cell'])) for r in data['Row']]
assert len(rows)==len(names)==118
weights={}
source=(ROOT/'data/science/ciaaw-2024.html').read_text('utf-8')
for row in re.findall(r'<tr[^>]*>(.*?)</tr>',source,re.S):
    cells=[html.unescape(re.sub('<[^>]+>','',s)).strip() for s in re.findall(r'<td[^>]*>(.*?)</td>',row,re.S)]
    if len(cells)>=4 and cells[0].isdigit() and re.search(r'\d',cells[3]): weights[int(cells[0])]=cells[3].replace('\xa0',' ').strip()
assert weights[3].startswith('6.94') and len(weights)>80
categories={'Nonmetal':'非金属','Noble gas':'稀有气体','Alkali metal':'碱金属','Alkaline earth metal':'碱土金属','Metalloid':'类金属','Halogen':'卤素','Transition metal':'过渡金属','Post-transition metal':'金属','Lanthanide':'镧系','Actinide':'锕系'}
states={'Solid':'固态','Liquid':'液态','Gas':'气态','Expected to be a Solid':'预测为固态','Expected to be a Gas':'预测为气态'}
groups=[[1,18],[1,2,13,14,15,16,17,18],[1,2,13,14,15,16,17,18],list(range(1,19)),list(range(1,19))]
positions={};n=1
for period,gs in enumerate(groups,1):
    for g in gs:positions[n]=(period,g,period-1,g-1);n+=1
for start,period in [(55,6),(87,7)]:
    positions[start]=(period,1,period-1,0);positions[start+1]=(period,2,period-1,1)
    for i in range(15):positions[start+2+i]=(period,0,period+2,i+2)
    for i in range(15):positions[start+17+i]=(period,i+4,period-1,i+3)
configs={};elements=[]
# Representative isotope mass numbers, explicitly versioned to IUPAC's 2022 table.
isotopes={43:97,61:145,84:209,85:210,86:222,87:223,88:226,89:227,93:237,94:244,95:243,96:247,97:247,98:251,99:252,100:257,101:258,102:259,103:262,104:267,105:268,106:269,107:270,108:269,109:277,110:281,111:282,112:285,113:286,114:290,115:290,116:293,117:294,118:294}
for row in rows:
    z=int(row['AtomicNumber']);symbol=row['Symbol'];conf=row['ElectronConfiguration']
    core=re.search(r'\[([A-Za-z]+)\]',conf)
    orbitals=dict(configs[core[1]]) if core else {}
    for ns,count in re.findall(r'([1-7][spdf])(\d+)',conf):orbitals[ns]=int(count)
    assert sum(orbitals.values())==z,(z,conf,orbitals)
    configs[symbol]=orbitals
    shells=[sum(c for ns,c in orbitals.items() if ns[0]==str(k)) for k in range(1,8)]
    while shells and shells[-1]==0:shells.pop()
    mask=sum(1<<i for i,l in enumerate('spdf') if any(l in ns and c for ns,c in orbitals.items()))
    readable=re.sub(r'([1-7][spdf])(\d+)',r'\1^\2 ',conf).strip()
    name=names[z-1]
    period,group,y,x=positions[z]
    mass=weights.get(z)
    mass_text=('相对原子质量（标准原子量）\n'+mass.replace('±','+/-')+'\n无单位；这里是简化值及其不确定度。天然同位素组成会影响原子量。') if mass else ('没有标准原子量\nIUPAC 2022 表列同位素质量数：['+str(isotopes[z])+']\n方括号内是指定同位素的质量数，不是天然平均相对原子质量。')
    compounds_text=compound_text(chemistry,z)
    reactions_text=reaction_text(chemistry,z)
    info=f'原子序数 Z = {z}\n原子核含 {z} 个质子；中性原子含 {z} 个电子。\n周期：{period}；'+(f'族：{group}。' if group else '属于镧系或锕系。')+'\n类别：'+categories.get(row['GroupBlock'],row['GroupBlock'])+'。\n常温状态：'+states.get(row['StandardState'],row['StandardState'])+'。'
    if z>=104:info=info.split('常温状态：')[0]+'宏观状态：尚无可靠的直接测量；超重元素实验数据有限。'
    configtext=readable+'\n\n中性原子的基态排布。方括号代表前一个稀有气体的内层电子；^ 后为该亚层电子数。\n各层电子数：'+', '.join(map(str,shells))+'。'
    if z>=104:configtext+='\n超重元素的排布可能依赖理论预测，实验数据有限。'
    elements.append(dict(z=z,symbol=symbol,name=name,official_name=names[z-1],english=row['Name'],period=period,group=group,row=y,col=x,mask=mask,config=readable,shells=shells,fields=[info,mass_text,configtext,compounds_text,reactions_text]))

records=[]
for a in formulas:records.append([a['variables'],a['notes'],a['example']])
for e in elements:records.append(e['fields'])
raw_records=['\x1f'.join(r).encode('utf-8') for r in records]
dictionary=b''.join(raw_records[::10])[-16384:]
packed=[]
for raw in raw_records:
    compressor=zlib.compressobj(9,zdict=dictionary)
    packed.append(compressor.compress(raw)+compressor.flush())
dictionary_packed=zlib.compress(dictionary,9)
offset=24+12*len(records)+len(dictionary_packed);index=[]
for original,b in zip(records,packed):
    raw='\x1f'.join(original).encode('utf-8');assert len(raw)<131072
    index.append(struct.pack('<III',offset,len(b),len(raw)));offset+=len(b)
blob=struct.pack('<4sIIIII',b'SCI2',2,len(records),offset,len(dictionary_packed),len(dictionary))+b''.join(index)+dictionary_packed+b''.join(packed)
(OUT/'data/science.sci').write_bytes(blob)
(OUT/'science_blob.inc').write_text(','.join(str(b) for b in blob),encoding='ascii')
def q(s):return json.dumps(s,ensure_ascii=False)
meta=['// Generated by tools/science/build_data.py.','const FormulaMeta formulas[] = {']
for a in formulas:meta.append('{'+','.join(q(a[k]) for k in ('category','title','formula'))+'},')
meta+=['};','const ElementMeta elements[] = {']
for e in elements:meta.append('{'+','.join([q(e['name']),q(e['symbol'])]+[str(e[k]) for k in ('row','col','mask')])+'},')
meta+=['};']
(OUT/'science_meta.inc').write_text('\n'.join(meta)+'\n',encoding='utf-8')
ui='物理公式化学元素周期表返回目录符号单位适用条件例题电子排布电子云轨道形状示意非真实照片各层原子序数相对质量常见化合物常见反应资料说明来源未能读取资料使用内置资料左右上下滑动浏览左端右端镧锕系全部力与压强浮力与机械运动与物质功与能热学电学光与声轨道类型点越密出现概率越高这不是电子运行轨迹这里只示意单个轨道的角分布不代表该元素全部电子的精确电子云只开放该原子已占据的亚层初中常用中文解释其他编号元素当前物理约定以题目给定数值为准读库失败内置资料暂不可用球形哑铃四叶分布多瓣分布精确数值请按题目采用参考资料来源共条个'
alltext=json.dumps(dict(formulas=formulas,elements=elements,reactions=reactions),ensure_ascii=False)+ui
base=set((ROOT/'tools/vocab/font_symbols.txt').read_text('utf-8'))|set(chr(i) for i in range(32,127))|set('弧')
# Only display names are used on the device; rare official names remain in export.
displaytext=''.join(''.join(r) for r in records)+''.join(a['category']+a['title']+a['formula'] for a in formulas)+''.join(e['name']+e['symbol'] for e in elements)+ui
if (OUT/'science_app.cpp').exists():displaytext+=(OUT/'science_app.cpp').read_text('utf-8')
from study import generate
generate(OUT,chemistry,elements)
for filename in ('study_core.hpp','study_panel.hpp','study_data.inc'):
    displaytext+=(OUT/filename).read_text('utf-8')
displaytext+="时间到，点击关闭选择英文错题本"
extra=sorted(set(displaytext)-base-set('\n\r\t\x1e'),key=ord)
(ROOT/'data/science/extra-glyphs.txt').write_text(''.join(extra),encoding='utf-8')
export=dict(version=2,chemistry=chemistry,sources=['https://pubchem.ncbi.nlm.nih.gov/rest/pug/periodictable/JSON','https://ciaaw.org/abridged-atomic-weights.htm','https://openstax.org/books/chemistry-2e/pages/6-3-development-of-quantum-theory'],formulas=formulas,elements=elements,reactions=reactions)
export['sources'].append('https://iupac.org/wp-content/uploads/2022/07/IUPAC_Periodic_Table-04May22_CRA.pdf')
(ROOT/'data/science/library.json').write_text(json.dumps(export,ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
print(f'{len(formulas)} formulas; {len(elements)} elements; {len(reactions)} reactions; database {len(blob)} bytes; extra glyphs {len(extra)}')
