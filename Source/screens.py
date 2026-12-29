"""Display names and UV rectangles measured in the user's Zibo and LevelUp cockpits.
Coordinates have lower-left origin. Bounds are [left, bottom, right, top) at 2048.
The build uses this one table to generate both the native crops and the selector."""
# id, Chinese name, category, Zibo rectangle and optionally a LevelUp-specific one
DISPLAYS = [
 ('capt','机长 PFD',0,(15,6,511,504)),
 ('fo','副驾 PFD',0,(15,518,512,1016)),
 ('nd','机长 ND',0,(530,9,1010,497)),
 ('ndfo','副驾 ND',0,(530,521,1010,1009)),
 ('upper','上 DU · 发动机',0,(1039,23,1516,490)),
 ('lower','下 DU · 系统',0,(1544,1,2046,506)),
 ('cdu','左 CDU',1,(1,1030,550,1500)),
 ('cdufo','右 CDU',1,(550,1030,1099,1500)),
 ('isfd','备用 ISFD',1,(1034,737,1322,1024)),
 ('clock','机长时钟',1,(1028,513,1249,734)),
 ('clockfo','副驾时钟',1,(1255,513,1476,734)),
 ('efb','机载平板 EFB',1,(1148,1450,2042,2040),(1149,1436,2029,2036)),
 ('mcp','MCP 数字窗',1,(1703,865,2044,1022)),
 ('xpdr','ATC 应答机',2,(1429,785,1558,862)),
 ('com1','VHF 1',2,(1721,731,2045,782)),
 ('com2','VHF 2',2,(1721,623,2045,674)),
 ('com3','VHF 3',2,(1723,1171,2042,1222)),
 ('nav1','NAV 1',2,(1721,677,2045,728)),
 ('nav2','NAV 2',2,(1721,569,2045,620)),
 ('mmr1','MMR 1',2,(1422,1045,1634,1141)),
 ('mmr2','MMR 2',2,(1142,1044,1359,1142)),
 ('adf1','ADF 1',2,(1707,1096,2032,1147)),
 ('adf2','ADF 2',2,(1707,1040,2032,1091)),
 ('elec','电气读数',3,(1397,867,1698,1023)),
 ('irs','IRS 读数',3,(1566,785,2046,864)),
 ('press','增压读数',3,(1711,514,2047,564)),
 ('hgs','HGS 显示',3,(660,1832,914,2048)),
]
def generate(out):
 import json,re
 assert len(DISPLAYS)<=31 and len(set(d[0] for d in DISPLAYS))==len(DISPLAYS)
 entries=[]
 labels=[]
 for key,label,group,bounds,*lu in DISPLAYS:
    assert re.fullmatch('[a-z][a-z0-9]{0,11}',key)
    other=lu[0] if lu else bounds
    for x,y,r,t in (bounds,other):
        assert 0<=x<r<=2048 and 0<=y<t<=2048
        assert (r-x)*2<=1800 and (t-y)*2<=1220
    def pos(b):
        return '{'+','.join(map(str,b))+'}'
    entries.append('    {"'+key+'",'+pos(bounds)+','+pos(other)+'},')
    x,y,r,t=bounds
    labels.append([key,label,group,r-x,t-y])
 (out/'screens.inc').write_text('\n'.join(entries)+'\n','ascii')
 (out/'count.h').write_text('#define SCREEN_COUNT %d\n'%len(entries),'ascii')
 return json.dumps(labels,ensure_ascii=False,separators=(',',':'))
